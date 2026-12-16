#pragma once

#include "thumbnail_cache.h"

#include <QMutex>
#include <QObject>
#include <QString>
#include <QThread>
#include <QWaitCondition>
#include <atomic>

namespace faceorg {

class Indexer : public QObject {
    Q_OBJECT
public:
    enum class Stage {
        Idle = 0,
        Scanning = 1,
        DetectingFaces = 2,
        Clustering = 3
    };
    Q_ENUM(Stage)

    Indexer(const QString &db_path,
            const QString &models_dir,
            ThumbnailCache *cache,
            QObject *parent = nullptr);
    ~Indexer() override;

    void start_indexing(const QString &root_folder);
    void start_recluster(float eps = 0.35f, int min_samples = 5);
    void pause();
    void resume();
    void stop();

    bool is_running() const;
    bool is_paused() const;
    Stage current_stage() const;

signals:
    void progressChanged(int stage, int current, int total, const QString &currentFile);
    void stateChanged(bool running, bool paused, int stage, const QString &statusText);
    void libraryUpdated();
    void warningMessage(const QString &message);
    void driveOffline(const QString &folder);
    void finished();

private:
    void run_pipeline(const QString &root_folder, bool recluster_only, float eps, int min_samples);
    bool check_pause_or_stop();

    QString db_path_;
    QString models_dir_;
    ThumbnailCache *cache_;

    QThread *worker_thread_ = nullptr;
    std::atomic<bool> running_{false};
    std::atomic<bool> paused_{false};
    std::atomic<bool> stop_requested_{false};
    std::atomic<int> stage_{static_cast<int>(Stage::Idle)};

    mutable QMutex pause_mutex_;
    QWaitCondition pause_cond_;
};

} // namespace faceorg
