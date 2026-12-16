#include "face_engine.h"

#include <QDir>
#include <QFileInfo>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <numeric>
#include <onnxruntime_cxx_api.h>

namespace faceorg {

namespace {
constexpr int DET_INPUT_SIZE = 640;
constexpr int REC_INPUT_SIZE = 112;
constexpr int EMBEDDING_DIM = 512;

// Standard InsightFace ArcFace 112x112 5-point reference landmarks
constexpr std::array<std::pair<double, double>, 5> ARCFACE_REF = {{
    {38.2946, 51.6963},
    {73.5318, 51.5014},
    {56.0252, 71.7366},
    {41.5493, 92.3655},
    {70.7299, 92.2041}
}};

struct RawDetection {
    float x1, y1, x2, y2;
    float score;
    std::array<QPointF, 5> kps;
};

float compute_iou(const RawDetection &a, const RawDetection &b)
{
    const float xx1 = std::max(a.x1, b.x1);
    const float yy1 = std::max(a.y1, b.y1);
    const float xx2 = std::min(a.x2, b.x2);
    const float yy2 = std::min(a.y2, b.y2);
    const float w = std::max(0.0f, xx2 - xx1);
    const float h = std::max(0.0f, yy2 - yy1);
    const float inter = w * h;
    const float area_a = std::max(0.0f, a.x2 - a.x1) * std::max(0.0f, a.y2 - a.y1);
    const float area_b = std::max(0.0f, b.x2 - b.x1) * std::max(0.0f, b.y2 - b.y1);
    const float uni = area_a + area_b - inter;
    return (uni > 1e-6f) ? (inter / uni) : 0.0f;
}

std::vector<RawDetection> apply_nms(std::vector<RawDetection> dets, float nms_thresh)
{
    std::sort(dets.begin(), dets.end(), [](const RawDetection &a, const RawDetection &b) {
        return a.score > b.score;
    });

    std::vector<RawDetection> kept;
    std::vector<bool> suppressed(dets.size(), false);

    for (size_t i = 0; i < dets.size(); ++i) {
        if (suppressed[i]) {
            continue;
        }
        kept.push_back(dets[i]);
        for (size_t j = i + 1; j < dets.size(); ++j) {
            if (!suppressed[j] && compute_iou(dets[i], dets[j]) > nms_thresh) {
                suppressed[j] = true;
            }
        }
    }
    return kept;
}

// Compute 2D similarity transform mapping dst(112x112) -> src(original) for inverse bilinear sampling:
//   sx = a * dx - b * dy + tx
//   sy = b * dx + a * dy + ty
struct Similarity2D {
    double a = 1.0;
    double b = 0.0;
    double tx = 0.0;
    double ty = 0.0;
    bool valid = false;
};

Similarity2D estimate_similarity_dst_to_src(const std::array<QPointF, 5> &src_pts)
{
    double mean_dx = 0.0, mean_dy = 0.0;
    double mean_sx = 0.0, mean_sy = 0.0;
    for (int i = 0; i < 5; ++i) {
        mean_dx += ARCFACE_REF[i].first;
        mean_dy += ARCFACE_REF[i].second;
        mean_sx += src_pts[i].x();
        mean_sy += src_pts[i].y();
    }
    mean_dx /= 5.0;
    mean_dy /= 5.0;
    mean_sx /= 5.0;
    mean_sy /= 5.0;

    double denom = 0.0;
    double num_a = 0.0;
    double num_b = 0.0;
    for (int i = 0; i < 5; ++i) {
        const double dx = ARCFACE_REF[i].first - mean_dx;
        const double dy = ARCFACE_REF[i].second - mean_dy;
        const double sx = src_pts[i].x() - mean_sx;
        const double sy = src_pts[i].y() - mean_sy;
        denom += dx * dx + dy * dy;
        num_a += dx * sx + dy * sy;
        num_b += dx * sy - dy * sx;
    }

    Similarity2D sim;
    if (denom < 1e-6) {
        return sim;
    }
    sim.a = num_a / denom;
    sim.b = num_b / denom;
    sim.tx = mean_sx - (sim.a * mean_dx - sim.b * mean_dy);
    sim.ty = mean_sy - (sim.b * mean_dx + sim.a * mean_dy);
    sim.valid = true;
    return sim;
}

} // namespace

struct FaceEngine::Impl {
    Ort::Env env{ORT_LOGGING_LEVEL_WARNING, "FaceOrganizer"};
    std::unique_ptr<Ort::Session> det_session;
    std::unique_ptr<Ort::Session> rec_session;

    std::string det_input_name;
    std::vector<std::string> det_output_names;
    std::string rec_input_name;
    std::string rec_output_name;

    bool initialized = false;
    QString last_error;
};

FaceEngine::FaceEngine()
    : impl_(std::make_unique<Impl>())
{
}

FaceEngine::~FaceEngine() = default;

bool FaceEngine::initialize(const QString &models_dir, QString *error_out)
{
    impl_->initialized = false;
    impl_->last_error.clear();

    const QString det_path = QDir(models_dir).filePath(QStringLiteral("det_10g.onnx"));
    const QString rec_path = QDir(models_dir).filePath(QStringLiteral("w600k_r50.onnx"));

    if (!QFileInfo::exists(det_path) || !QFileInfo::exists(rec_path)) {
        impl_->last_error = QStringLiteral("Missing ONNX models in %1 (expected det_10g.onnx and w600k_r50.onnx)")
                                .arg(models_dir);
        if (error_out) *error_out = impl_->last_error;
        return false;
    }

    try {
        Ort::SessionOptions opts;
        opts.SetIntraOpNumThreads(0); // let ORT pick optimal CPU thread count
        opts.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);

#ifdef Q_OS_WIN
        const std::wstring det_w = det_path.toStdWString();
        const std::wstring rec_w = rec_path.toStdWString();
        impl_->det_session = std::make_unique<Ort::Session>(impl_->env, det_w.c_str(), opts);
        impl_->rec_session = std::make_unique<Ort::Session>(impl_->env, rec_w.c_str(), opts);
#else
        const std::string det_s = det_path.toStdString();
        const std::string rec_s = rec_path.toStdString();
        impl_->det_session = std::make_unique<Ort::Session>(impl_->env, det_s.c_str(), opts);
        impl_->rec_session = std::make_unique<Ort::Session>(impl_->env, rec_s.c_str(), opts);
#endif

        Ort::AllocatorWithDefaultOptions allocator;

        impl_->det_input_name = impl_->det_session->GetInputNameAllocated(0, allocator).get();
        impl_->det_output_names.clear();
        const size_t det_out_count = impl_->det_session->GetOutputCount();
        impl_->det_output_names.reserve(det_out_count);
        for (size_t i = 0; i < det_out_count; ++i) {
            impl_->det_output_names.emplace_back(
                impl_->det_session->GetOutputNameAllocated(i, allocator).get());
        }

        impl_->rec_input_name = impl_->rec_session->GetInputNameAllocated(0, allocator).get();
        impl_->rec_output_name = impl_->rec_session->GetOutputNameAllocated(0, allocator).get();

        impl_->initialized = true;
        return true;
    } catch (const Ort::Exception &ex) {
        impl_->last_error = QString::fromUtf8(ex.what());
        if (error_out) *error_out = impl_->last_error;
        return false;
    }
}

bool FaceEngine::is_initialized() const
{
    return impl_->initialized;
}

QString FaceEngine::last_error() const
{
    return impl_->last_error;
}

void FaceEngine::l2_normalize(std::vector<float> &vec)
{
    double sum_sq = 0.0;
    for (float v : vec) {
        sum_sq += static_cast<double>(v) * static_cast<double>(v);
    }
    const double norm = std::sqrt(sum_sq);
    if (norm > 1e-12) {
        const float inv = static_cast<float>(1.0 / norm);
        for (float &v : vec) {
            v *= inv;
        }
    }
}

QImage FaceEngine::align_face_112(const QImage &rgb_image, const std::array<QPointF, 5> &landmarks)
{
    QImage src = (rgb_image.format() == QImage::Format_RGB888)
                     ? rgb_image
                     : rgb_image.convertToFormat(QImage::Format_RGB888);

    const Similarity2D sim = estimate_similarity_dst_to_src(landmarks);
    QImage out(REC_INPUT_SIZE, REC_INPUT_SIZE, QImage::Format_RGB888);
    out.fill(Qt::black);

    if (!sim.valid || src.isNull()) {
        return out;
    }

    const int sw = src.width();
    const int sh = src.height();

    for (int y = 0; y < REC_INPUT_SIZE; ++y) {
        uchar *dst_line = out.scanLine(y);
        for (int x = 0; x < REC_INPUT_SIZE; ++x) {
            const double sx = sim.a * x - sim.b * y + sim.tx;
            const double sy = sim.b * x + sim.a * y + sim.ty;

            const int x0 = static_cast<int>(std::floor(sx));
            const int y0 = static_cast<int>(std::floor(sy));
            const int x1 = x0 + 1;
            const int y1 = y0 + 1;

            if (x0 < 0 || y0 < 0 || x1 >= sw || y1 >= sh) {
                const int cx = std::clamp(static_cast<int>(std::round(sx)), 0, sw - 1);
                const int cy = std::clamp(static_cast<int>(std::round(sy)), 0, sh - 1);
                const uchar *p = src.constScanLine(cy) + cx * 3;
                dst_line[x * 3 + 0] = p[0];
                dst_line[x * 3 + 1] = p[1];
                dst_line[x * 3 + 2] = p[2];
                continue;
            }

            const double fx = sx - x0;
            const double fy = sy - y0;
            const double w00 = (1.0 - fx) * (1.0 - fy);
            const double w10 = fx * (1.0 - fy);
            const double w01 = (1.0 - fx) * fy;
            const double w11 = fx * fy;

            const uchar *row0 = src.constScanLine(y0);
            const uchar *row1 = src.constScanLine(y1);
            const uchar *p00 = row0 + x0 * 3;
            const uchar *p10 = row0 + x1 * 3;
            const uchar *p01 = row1 + x0 * 3;
            const uchar *p11 = row1 + x1 * 3;

            for (int c = 0; c < 3; ++c) {
                const double val = w00 * p00[c] + w10 * p10[c] + w01 * p01[c] + w11 * p11[c];
                dst_line[x * 3 + c] = static_cast<uchar>(std::clamp(std::round(val), 0.0, 255.0));
            }
        }
    }

    return out;
}

std::vector<DetectedFace> FaceEngine::detect_and_embed(const QImage &image,
                                                       float score_threshold,
                                                       float nms_threshold) const
{
    std::vector<DetectedFace> results;
    if (!impl_->initialized || image.isNull() || image.width() <= 0 || image.height() <= 0) {
        return results;
    }

    QImage rgb = (image.format() == QImage::Format_RGB888)
                     ? image
                     : image.convertToFormat(QImage::Format_RGB888);

    const int orig_w = rgb.width();
    const int orig_h = rgb.height();
    const float det_scale = std::min(static_cast<float>(DET_INPUT_SIZE) / orig_w,
                                     static_cast<float>(DET_INPUT_SIZE) / orig_h);
    const int new_w = std::max(1, static_cast<int>(std::round(orig_w * det_scale)));
    const int new_h = std::max(1, static_cast<int>(std::round(orig_h * det_scale)));

    QImage resized = rgb.scaled(new_w, new_h, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    if (resized.format() != QImage::Format_RGB888) {
        resized = resized.convertToFormat(QImage::Format_RGB888);
    }

    // Prepare 1x3x640x640 CHW input tensor normalized (px - 127.5) / 128.0
    const size_t plane_size = static_cast<size_t>(DET_INPUT_SIZE) * DET_INPUT_SIZE;
    std::vector<float> det_input(3 * plane_size, -127.5f / 128.0f);

    for (int y = 0; y < new_h; ++y) {
        const uchar *line = resized.constScanLine(y);
        const size_t row_off = static_cast<size_t>(y) * DET_INPUT_SIZE;
        for (int x = 0; x < new_w; ++x) {
            const float r = (static_cast<float>(line[x * 3 + 0]) - 127.5f) / 128.0f;
            const float g = (static_cast<float>(line[x * 3 + 1]) - 127.5f) / 128.0f;
            const float b = (static_cast<float>(line[x * 3 + 2]) - 127.5f) / 128.0f;
            det_input[0 * plane_size + row_off + x] = r;
            det_input[1 * plane_size + row_off + x] = g;
            det_input[2 * plane_size + row_off + x] = b;
        }
    }

    Ort::MemoryInfo mem_info = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    const std::array<int64_t, 4> det_shape = {1, 3, DET_INPUT_SIZE, DET_INPUT_SIZE};
    Ort::Value det_tensor = Ort::Value::CreateTensor<float>(
        mem_info, det_input.data(), det_input.size(), det_shape.data(), det_shape.size());

    const char *det_in_names[] = {impl_->det_input_name.c_str()};
    std::vector<const char *> det_out_names;
    det_out_names.reserve(impl_->det_output_names.size());
    for (const auto &n : impl_->det_output_names) {
        det_out_names.push_back(n.c_str());
    }

    std::vector<Ort::Value> det_outputs;
    try {
        det_outputs = impl_->det_session->Run(
            Ort::RunOptions{nullptr},
            det_in_names, &det_tensor, 1,
            det_out_names.data(), det_out_names.size());
    } catch (const Ort::Exception &) {
        return results;
    }

    // Match SCRFD outputs dynamically by (num_anchors, last_dim)
    struct StrideOutputs {
        const float *scores = nullptr;
        const float *bboxes = nullptr;
        const float *kps = nullptr;
    };
    const std::array<int, 3> strides = {8, 16, 32};
    std::array<StrideOutputs, 3> by_stride;

    for (const auto &out_val : det_outputs) {
        auto info = out_val.GetTensorTypeAndShapeInfo();
        auto shape = info.GetShape();
        if (shape.size() < 2) {
            continue;
        }
        const int64_t rows = shape[shape.size() - 2];
        const int64_t cols = shape[shape.size() - 1];
        const float *data = out_val.GetTensorData<float>();

        for (size_t s_idx = 0; s_idx < strides.size(); ++s_idx) {
            const int grid = DET_INPUT_SIZE / strides[s_idx];
            const int64_t expected_rows = static_cast<int64_t>(grid) * grid * 2;
            if (rows == expected_rows) {
                if (cols == 1) by_stride[s_idx].scores = data;
                else if (cols == 4) by_stride[s_idx].bboxes = data;
                else if (cols == 10) by_stride[s_idx].kps = data;
            }
        }
    }

    std::vector<RawDetection> proposals;
    for (size_t s_idx = 0; s_idx < strides.size(); ++s_idx) {
        const auto &so = by_stride[s_idx];
        if (!so.scores || !so.bboxes || !so.kps) {
            continue;
        }
        const int stride = strides[s_idx];
        const int grid = DET_INPUT_SIZE / stride;
        int anchor_idx = 0;
        for (int gy = 0; gy < grid; ++gy) {
            for (int gx = 0; gx < grid; ++gx) {
                const float cx = static_cast<float>(gx * stride);
                const float cy = static_cast<float>(gy * stride);
                for (int a = 0; a < 2; ++a, ++anchor_idx) {
                    const float score = so.scores[anchor_idx];
                    if (score < score_threshold) {
                        continue;
                    }
                    const float *bb = so.bboxes + anchor_idx * 4;
                    const float *kp = so.kps + anchor_idx * 10;

                    RawDetection d;
                    d.score = score;
                    d.x1 = (cx - bb[0] * stride) / det_scale;
                    d.y1 = (cy - bb[1] * stride) / det_scale;
                    d.x2 = (cx + bb[2] * stride) / det_scale;
                    d.y2 = (cy + bb[3] * stride) / det_scale;
                    for (int k = 0; k < 5; ++k) {
                        d.kps[k] = QPointF((cx + kp[k * 2 + 0] * stride) / det_scale,
                                           (cy + kp[k * 2 + 1] * stride) / det_scale);
                    }
                    proposals.push_back(d);
                }
            }
        }
    }

    const auto kept = apply_nms(std::move(proposals), nms_threshold);
    if (kept.empty()) {
        return results;
    }

    // Run ArcFace r50 on each aligned face
    const size_t rec_plane = static_cast<size_t>(REC_INPUT_SIZE) * REC_INPUT_SIZE;
    std::vector<float> rec_input(3 * rec_plane);
    const std::array<int64_t, 4> rec_shape = {1, 3, REC_INPUT_SIZE, REC_INPUT_SIZE};
    const char *rec_in_names[] = {impl_->rec_input_name.c_str()};
    const char *rec_out_names[] = {impl_->rec_output_name.c_str()};

    for (const auto &d : kept) {
        const int x1 = std::clamp(static_cast<int>(std::floor(d.x1)), 0, orig_w - 1);
        const int y1 = std::clamp(static_cast<int>(std::floor(d.y1)), 0, orig_h - 1);
        const int x2 = std::clamp(static_cast<int>(std::ceil(d.x2)), x1 + 1, orig_w);
        const int y2 = std::clamp(static_cast<int>(std::ceil(d.y2)), y1 + 1, orig_h);
        const QRect bbox(x1, y1, x2 - x1, y2 - y1);

        QImage aligned = align_face_112(rgb, d.kps);
        for (int y = 0; y < REC_INPUT_SIZE; ++y) {
            const uchar *line = aligned.constScanLine(y);
            const size_t row_off = static_cast<size_t>(y) * REC_INPUT_SIZE;
            for (int x = 0; x < REC_INPUT_SIZE; ++x) {
                rec_input[0 * rec_plane + row_off + x] = (static_cast<float>(line[x * 3 + 0]) - 127.5f) / 127.5f;
                rec_input[1 * rec_plane + row_off + x] = (static_cast<float>(line[x * 3 + 1]) - 127.5f) / 127.5f;
                rec_input[2 * rec_plane + row_off + x] = (static_cast<float>(line[x * 3 + 2]) - 127.5f) / 127.5f;
            }
        }

        Ort::Value rec_tensor = Ort::Value::CreateTensor<float>(
            mem_info, rec_input.data(), rec_input.size(), rec_shape.data(), rec_shape.size());

        try {
            auto rec_outputs = impl_->rec_session->Run(
                Ort::RunOptions{nullptr},
                rec_in_names, &rec_tensor, 1,
                rec_out_names, 1);

            if (rec_outputs.empty()) {
                continue;
            }
            const auto out_info = rec_outputs[0].GetTensorTypeAndShapeInfo();
            const size_t count = static_cast<size_t>(out_info.GetElementCount());
            if (count != EMBEDDING_DIM) {
                continue;
            }

            DetectedFace face;
            face.bbox = bbox;
            face.landmarks = d.kps;
            face.score = d.score;

            // Quality blends detection confidence and minimum face pixel dimension (E-06)
            const float min_side = static_cast<float>(std::min(bbox.width(), bbox.height()));
            const float size_factor = std::clamp(min_side / 64.0f, 0.0f, 1.0f);
            face.quality = d.score * (0.5f + 0.5f * size_factor);

            face.embedding.resize(EMBEDDING_DIM);
            std::memcpy(face.embedding.data(),
                        rec_outputs[0].GetTensorData<float>(),
                        EMBEDDING_DIM * sizeof(float));
            l2_normalize(face.embedding);

            results.push_back(std::move(face));
        } catch (const Ort::Exception &) {
            continue;
        }
    }

    return results;
}

} // namespace faceorg
