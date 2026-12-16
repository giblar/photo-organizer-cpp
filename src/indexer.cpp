#include "indexer.h"

#include "cluster_engine.h"
#include "database.h"
#include "face_engine.h"
#include "image_loader.h"

#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFileInfo>
#include <cmath>

namespace faceorg {

Indexer::Indexer(const QString &db_path,
                 const QString &models_dir,
                 ThumbnailCache *cache,
                 QObject *parent)
    : QObject(parent)
    , db_path_(db_path)
    , models_dir_(models_dir)
    , cache_(cache)
{
}

Indexer::~Indexer()
{
    stop();
}

bool Indexer::is_running() const
{
    return running_.load();
}

bool Indexer::is_paused() const
{
    return paused_.load();
}

Indexer::Stage Indexer::current_stage() const
{
    return static_cast<Stage>(stage_.load());
}

void Indexer::start_indexing(const QString &root_folder)
{
    stop();
    stop_requested_.store(false);
    paused_.store(false);
    running_.store(true);

    worker_thread_ = QThread::create([this, root_folder]() {
        run_pipeline(root_folder, false, 0.35f, 5);
    });
    connect(worker_thread_, &QThread::finished, this, [this]() {
        running_.store(false);
        paused_.store(false);
        stage_.store(static_cast<int>(Stage::Idle));
        emit stateChanged(false, false, static_cast<int>(Stage::Idle), QString());
        emit finished();
    });
    worker_thread_->start();
}

void Indexer::start_recluster(float eps, int min_samples)
{
    stop();
    stop_requested_.store(false);
    paused_.store(false);
    running_.store(true);

    worker_thread_ = QThread::create([this, eps, min_samples]() {
        run_pipeline(QString(), true, eps, min_samples);
    });
    connect(worker_thread_, &QThread::finished, this, [this]() {
        running_.store(false);
        paused_.store(false);
        stage_.store(static_cast<int>(Stage::Idle));
        emit stateChanged(false, false, static_cast<int>(Stage::Idle), QString());
        emit finished();
    });
    worker_thread_->start();
}

void Indexer::pause()
{
    if (!running_.load()) {
        return;
    }
    paused_.store(true);
    emit stateChanged(true, true, stage_.load(), QStringLiteral("Paused"));
}

void Indexer::resume()
{
    if (!running_.load()) {
        return;
    }
    {
        QMutexLocker lock(&pause_mutex_);
        paused_.store(false);
    }
    pause_cond_.wakeAll();
    emit stateChanged(true, false, stage_.load(), QStringLiteral("Resuming..."));
}

void Indexer::stop()
{
    stop_requested_.store(true);
    {
        QMutexLocker lock(&pause_mutex_);
        paused_.store(false);
    }
    pause_cond_.wakeAll();

    if (worker_thread_) {
        worker_thread_->wait();
        delete worker_thread_;
        worker_thread_ = nullptr;
    }
    running_.store(false);
    stage_.store(static_cast<int>(Stage::Idle));
}

bool Indexer::check_pause_or_stop()
{
    if (stop_requested_.load()) {
        return false;
    }
    if (paused_.load()) {
        QMutexLocker lock(&pause_mutex_);
        while (paused_.load() && !stop_requested_.load()) {
            pause_cond_.wait(&pause_mutex_, 200);
        }
    }
    return !stop_requested_.load();
}

void Indexer::run_pipeline(const QString &root_folder, bool recluster_only, float eps, int min_samples)
{
    Database db(db_path_, QStringLiteral("indexer_worker"));
    if (!db.open()) {
        emit warningMessage(QStringLiteral("Failed to open database: %1").arg(db.last_error()));
        return;
    }

    QElapsedTimer ui_throttle;
    ui_throttle.start();

    if (!recluster_only) {
        // Check if source folder is reachable (E-04)
        QDir root_dir(root_folder);
        if (root_folder.isEmpty() || !root_dir.exists()) {
            emit driveOffline(root_folder);
            return;
        }

        // ---------------- STAGE 1: Recursive Scan + Thumbnails ----------------
        stage_.store(static_cast<int>(Stage::Scanning));
        emit stateChanged(true, false, static_cast<int>(Stage::Scanning),
                          QStringLiteral("Stage 1: Scanning files & generating thumbnails..."));

        QStringList files;
        QDirIterator it(root_folder, QDir::Files | QDir::Readable, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            if (!check_pause_or_stop()) {
                return;
            }
            const QString file_path = it.next();
            if (ImageLoader::is_supported_file(file_path)) {
                files.push_back(file_path);
            }
        }

        const int total_files = files.size();
        emit progressChanged(static_cast<int>(Stage::Scanning), 0, total_files, QString());

        QVector<int64_t> seen_ids;
        seen_ids.reserve(total_files);

        constexpr int BATCH_SIZE = 25;
        int in_batch = 0;
        bool in_tx = false;

        for (int i = 0; i < total_files; ++i) {
            if (!check_pause_or_stop()) {
                if (in_tx) db.commit_transaction();
                return;
            }

            const QString &file_path = files[i];
            QFileInfo fi(file_path);
            const int64_t fsize = fi.size();
            const int64_t mtime = fi.lastModified().toSecsSinceEpoch();

            // F-04: Skip already-indexed unchanged files
            auto existing = db.get_photo_by_path(file_path);
            if (existing.has_value()
                && existing->mtime == mtime
                && existing->file_size == fsize
                && !existing->missing
                && (existing->preview_unavailable || cache_->has_thumb(file_path, mtime, fsize))) {
                seen_ids.push_back(existing->id);
            } else {
                if (!in_tx) {
                    db.begin_transaction();
                    in_tx = true;
                }

                auto loaded = ImageLoader::load_image(file_path, cache_->thumbnail_size());
                if (!loaded.image.isNull()) {
                    cache_->save_thumb(file_path, mtime, fsize, loaded.image);
                }

                PhotoRecord rec;
                rec.path = file_path;
                rec.filename = fi.fileName();
                rec.folder = QDir::cleanPath(fi.absolutePath());
                rec.file_size = fsize;
                rec.mtime = mtime;
                rec.width = loaded.original_width;
                rec.height = loaded.original_height;
                rec.taken_at = loaded.taken_at.isEmpty()
                                   ? fi.lastModified().toUTC().toString(Qt::ISODate)
                                   : loaded.taken_at;
                rec.preview_unavailable = loaded.preview_unavailable;

                const int64_t pid = db.upsert_photo(rec);
                if (pid > 0) {
                    seen_ids.push_back(pid);
                }
                in_batch++;
            }

            if (in_batch >= BATCH_SIZE) {
                if (in_tx) {
                    db.commit_transaction();
                    in_tx = false;
                }
                in_batch = 0;
                emit libraryUpdated();
            }

            if (ui_throttle.elapsed() >= 80 || i + 1 == total_files) {
                emit progressChanged(static_cast<int>(Stage::Scanning), i + 1, total_files, fi.fileName());
                ui_throttle.restart();
            }
        }

        if (in_tx) {
            db.commit_transaction();
        }

        // F-06 / E-02: Mark missing files under root_folder
        db.mark_unseen_photos_missing(root_folder, seen_ids);
        cache_->enforce_lru_limit();
        emit libraryUpdated();

        // ---------------- STAGE 2: Face Detection + Embedding ----------------
        const auto unscanned = db.get_unscanned_photos(root_folder);
        if (!unscanned.isEmpty()) {
            stage_.store(static_cast<int>(Stage::DetectingFaces));
            emit stateChanged(true, false, static_cast<int>(Stage::DetectingFaces),
                              QStringLiteral("Stage 2: Detecting faces & extracting embeddings..."));

            FaceEngine engine;
            QString engine_err;
            if (!engine.initialize(models_dir_, &engine_err)) {
                emit warningMessage(
                    QStringLiteral("Face models not loaded (%1). Run scripts/download_models.sh to enable face clustering.")
                        .arg(engine_err));
                return;
            }

            const int total_unscanned = unscanned.size();
            emit progressChanged(static_cast<int>(Stage::DetectingFaces), 0, total_unscanned, QString());

            for (int i = 0; i < total_unscanned; ++i) {
                if (!check_pause_or_stop()) {
                    return;
                }

                const PhotoRecord &photo = unscanned[i];
                auto loaded = ImageLoader::load_image(photo.path, 1600);
                if (loaded.image.isNull()) {
                    db.mark_photo_face_scanned(photo.id, false);
                    continue;
                }

                const auto detections = engine.detect_and_embed(loaded.image);

                const double scale_x = (loaded.image.width() > 0 && photo.width > 0)
                                           ? static_cast<double>(photo.width) / loaded.image.width()
                                           : 1.0;
                const double scale_y = (loaded.image.height() > 0 && photo.height > 0)
                                           ? static_cast<double>(photo.height) / loaded.image.height()
                                           : 1.0;

                db.begin_transaction();
                db.delete_faces_for_photo(photo.id);
                for (const auto &det : detections) {
                    FaceRecord fr;
                    fr.photo_id = photo.id;
                    fr.bbox_x = static_cast<int>(std::round(det.bbox.x() * scale_x));
                    fr.bbox_y = static_cast<int>(std::round(det.bbox.y() * scale_y));
                    fr.bbox_w = static_cast<int>(std::round(det.bbox.width() * scale_x));
                    fr.bbox_h = static_cast<int>(std::round(det.bbox.height() * scale_y));
                    fr.embedding = det.embedding;
                    fr.quality = det.quality;

                    const int64_t face_id = db.insert_face(fr);
                    if (face_id > 0) {
                        cache_->save_face_crop(face_id, loaded.image, det.bbox);
                    }
                }
                db.mark_photo_face_scanned(photo.id, !detections.empty());
                db.commit_transaction();

                if (ui_throttle.elapsed() >= 100 || i + 1 == total_unscanned) {
                    emit progressChanged(static_cast<int>(Stage::DetectingFaces),
                                         i + 1, total_unscanned, photo.filename);
                    ui_throttle.restart();
                }
            }
            emit libraryUpdated();
        }
    }

    // ---------------- CLUSTERING: Cosine DBSCAN ----------------
    if (!check_pause_or_stop()) {
        return;
    }

    stage_.store(static_cast<int>(Stage::Clustering));
    emit stateChanged(true, false, static_cast<int>(Stage::Clustering),
                      QStringLiteral("Clustering faces (DBSCAN)..."));
    emit progressChanged(static_cast<int>(Stage::Clustering), 0, 1, QStringLiteral("DBSCAN"));

    // Preserve named persons while re-clustering unnamed / newly detected faces
    db.clear_auto_clusters_keep_named();

    const auto all_faces = db.get_all_faces_with_embeddings();
    std::vector<ClusterFaceItem> cluster_items;
    cluster_items.reserve(all_faces.size());

    for (const auto &f : all_faces) {
        ClusterFaceItem item;
        item.face_id = f.id;
        item.existing_person_id = f.person_id;
        item.existing_person_named = (f.person_id > 0 && !f.person_name.trimmed().isEmpty());
        item.quality = f.quality;
        item.embedding = f.embedding;
        cluster_items.push_back(std::move(item));
    }

    const ClusterResult res = ClusterEngine::cluster_faces(cluster_items, eps, min_samples, 0.45);

    db.begin_transaction();
    for (const auto &[face_id, pid] : res.assigned_to_existing) {
        db.assign_face_to_person(face_id, pid);
    }
    for (const auto &cluster : res.new_clusters) {
        const int64_t new_pid = db.create_person(QString(), cluster.representative_face_id);
        if (new_pid > 0) {
            for (int64_t fid : cluster.face_ids) {
                db.assign_face_to_person(fid, new_pid);
            }
            db.update_person_representative_face(new_pid);
        }
    }
    for (int64_t fid : res.unknown_face_ids) {
        db.assign_face_to_person(fid, 0);
    }
    db.delete_empty_persons();
    db.commit_transaction();

    emit progressChanged(static_cast<int>(Stage::Clustering), 1, 1, QStringLiteral("Done"));
    emit libraryUpdated();
}

} // namespace faceorg
