#pragma once

#include <QImage>
#include <QPointF>
#include <QRect>
#include <QString>
#include <array>
#include <memory>
#include <vector>

namespace faceorg {

struct DetectedFace {
    QRect bbox;
    std::array<QPointF, 5> landmarks;
    float score = 0.0f;
    float quality = 0.0f;
    std::vector<float> embedding; // 512-dim L2-normalized
};

class FaceEngine {
public:
    FaceEngine();
    ~FaceEngine();

    FaceEngine(const FaceEngine &) = delete;
    FaceEngine &operator=(const FaceEngine &) = delete;

    bool initialize(const QString &models_dir, QString *error_out = nullptr);
    bool is_initialized() const;
    QString last_error() const;

    // Detect faces and extract 512-dim L2-normalized ArcFace embeddings
    std::vector<DetectedFace> detect_and_embed(const QImage &image,
                                               float score_threshold = 0.50f,
                                               float nms_threshold = 0.40f) const;

    // Standalone helpers (also unit-testable)
    static QImage align_face_112(const QImage &rgb_image, const std::array<QPointF, 5> &landmarks);
    static void l2_normalize(std::vector<float> &vec);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace faceorg
