#include "app_controller.h"

#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QProcess>
#include <QUrl>

namespace faceorg {

AppController::AppController(Database *db, ThumbnailCache *cache, Indexer *indexer, QObject *parent)
    : QObject(parent)
    , db_(db)
    , cache_(cache)
    , indexer_(indexer)
{
    // Load persisted preferences from SQLite meta table
    current_folder_ = db_->get_meta(QStringLiteral("last_folder"));
    theme_name_ = db_->get_meta(QStringLiteral("theme"), QStringLiteral("dark"));
    language_ = db_->get_meta(QStringLiteral("language"), QStringLiteral("en"));
    thumbnail_size_ = db_->get_meta(QStringLiteral("thumbnail_size"), QStringLiteral("256")).toInt();
    if (thumbnail_size_ < 128 || thumbnail_size_ > 512) {
        thumbnail_size_ = 256;
    }
    cache_->set_thumbnail_size(thumbnail_size_);

    if (!current_folder_.isEmpty() && !QDir(current_folder_).exists()) {
        drive_offline_ = true;
    }

    connect(indexer_, &Indexer::progressChanged, this,
            [this](int stage, int cur, int tot, const QString &file) {
                index_stage_ = stage;
                progress_current_ = cur;
                progress_total_ = tot;
                current_file_ = file;
                emit progressChanged();
            });

    connect(indexer_, &Indexer::stateChanged, this,
            [this](bool running, bool paused, int stage, const QString &status) {
                indexing_ = running;
                paused_ = paused;
                index_stage_ = stage;
                status_text_ = status;
                emit indexingStateChanged();
            });

    connect(indexer_, &Indexer::libraryUpdated, this, [this]() {
        refresh_all();
    });

    connect(indexer_, &Indexer::warningMessage, this, [this](const QString &msg) {
        warning_banner_ = msg;
        emit warningBannerChanged();
    });

    connect(indexer_, &Indexer::driveOffline, this, [this](const QString &) {
        drive_offline_ = true;
        emit driveOfflineChanged();
    });

    refresh_all();
}

void AppController::selectFolder()
{
    const QString start_dir = (!current_folder_.isEmpty() && QDir(current_folder_).exists())
                                  ? current_folder_
                                  : QDir::homePath();
    const QString chosen = QFileDialog::getExistingDirectory(
        nullptr,
        language_ == QStringLiteral("id")
            ? QStringLiteral("Pilih Folder Foto (Read-Only)")
            : QStringLiteral("Select Photo Folder (Read-Only)"),
        start_dir,
        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);

    if (!chosen.isEmpty()) {
        openFolder(chosen);
    }
}

void AppController::openFolder(const QString &folder_path)
{
    const QString clean = QDir::cleanPath(folder_path);
    if (clean.isEmpty()) {
        return;
    }

    current_folder_ = clean;
    db_->set_meta(QStringLiteral("last_folder"), current_folder_);
    drive_offline_ = !QDir(current_folder_).exists();
    warning_banner_.clear();

    emit currentFolderChanged();
    emit driveOfflineChanged();
    emit warningBannerChanged();

    selected_person_ids_.clear();
    filter_bucket_ = QStringLiteral("all");
    emit filterChanged();

    refresh_all();
    if (!drive_offline_) {
        indexer_->start_indexing(current_folder_);
    }
}

void AppController::rescanCurrentFolder()
{
    if (current_folder_.isEmpty()) {
        return;
    }
    drive_offline_ = !QDir(current_folder_).exists();
    emit driveOfflineChanged();
    if (!drive_offline_) {
        warning_banner_.clear();
        emit warningBannerChanged();
        indexer_->start_indexing(current_folder_);
    }
}

void AppController::pauseIndexing()
{
    indexer_->pause();
}

void AppController::resumeIndexing()
{
    indexer_->resume();
}

void AppController::stopIndexing()
{
    indexer_->stop();
}

void AppController::reclusterFaces(double eps, int minSamples)
{
    indexer_->start_recluster(static_cast<float>(eps), minSamples);
}

void AppController::clearWarning()
{
    warning_banner_.clear();
    emit warningBannerChanged();
}

void AppController::set_filter_bucket(const QString &bucket)
{
    if (filter_bucket_ == bucket) {
        return;
    }
    filter_bucket_ = bucket;
    if (bucket != QStringLiteral("all")) {
        selected_person_ids_.clear();
        person_model_.set_selected_ids(selected_person_ids_);
    }
    emit filterChanged();
    refresh_photos();
}

void AppController::set_filter_mode(const QString &mode)
{
    const QString upper = (mode.toUpper() == QStringLiteral("OR"))
                              ? QStringLiteral("OR")
                              : QStringLiteral("AND");
    if (filter_mode_ == upper) {
        return;
    }
    filter_mode_ = upper;
    emit filterChanged();
    refresh_photos();
}

void AppController::set_sort_field(const QString &field)
{
    if (sort_field_ == field) {
        return;
    }
    sort_field_ = field;
    emit filterChanged();
    refresh_photos();
}

void AppController::set_sort_desc(bool desc)
{
    if (sort_desc_ == desc) {
        return;
    }
    sort_desc_ = desc;
    emit filterChanged();
    refresh_photos();
}

void AppController::set_person_search(const QString &query)
{
    if (person_search_ == query) {
        return;
    }
    person_search_ = query;
    emit personSearchChanged();
    refresh_persons();
}

void AppController::set_theme_name(const QString &theme)
{
    if (theme_name_ == theme) {
        return;
    }
    theme_name_ = theme;
    db_->set_meta(QStringLiteral("theme"), theme_name_);
    emit themeNameChanged();
}

void AppController::set_language(const QString &lang)
{
    if (language_ == lang) {
        return;
    }
    language_ = lang;
    db_->set_meta(QStringLiteral("language"), language_);
    emit languageChanged();
}

void AppController::set_thumbnail_size(int size)
{
    if (thumbnail_size_ == size || size < 128 || size > 512) {
        return;
    }
    thumbnail_size_ = size;
    cache_->set_thumbnail_size(size);
    db_->set_meta(QStringLiteral("thumbnail_size"), QString::number(size));
    emit thumbnailSizeChanged();
}

void AppController::togglePersonFilter(qint64 personId)
{
    filter_bucket_ = QStringLiteral("all");
    if (selected_person_ids_.contains(personId)) {
        selected_person_ids_.remove(personId);
    } else {
        selected_person_ids_.insert(personId);
    }
    person_model_.set_selected_ids(selected_person_ids_);
    emit filterChanged();
    refresh_photos();
}

void AppController::selectSinglePersonFilter(qint64 personId)
{
    filter_bucket_ = QStringLiteral("all");
    selected_person_ids_.clear();
    if (personId > 0) {
        selected_person_ids_.insert(personId);
    }
    person_model_.set_selected_ids(selected_person_ids_);
    emit filterChanged();
    refresh_photos();
}

void AppController::clearPersonFilters()
{
    selected_person_ids_.clear();
    filter_bucket_ = QStringLiteral("all");
    person_model_.set_selected_ids(selected_person_ids_);
    emit filterChanged();
    refresh_photos();
}

bool AppController::renamePerson(qint64 personId, const QString &newName)
{
    const bool ok = db_->rename_person(personId, newName);
    if (ok) {
        refresh_persons();
    }
    return ok;
}

bool AppController::mergePersons(qint64 targetPersonId, qint64 sourcePersonId)
{
    const bool ok = db_->merge_persons(targetPersonId, sourcePersonId);
    if (ok) {
        selected_person_ids_.remove(sourcePersonId);
        refresh_all();
    }
    return ok;
}

bool AppController::splitPerson(qint64 sourcePersonId, const QVariantList &faceIds, const QString &newName)
{
    QVector<int64_t> ids;
    ids.reserve(faceIds.size());
    for (const QVariant &v : faceIds) {
        const int64_t fid = v.toLongLong();
        if (fid > 0) {
            ids.push_back(fid);
        }
    }
    const int64_t created_id = db_->split_person(sourcePersonId, ids, newName);
    if (created_id > 0) {
        refresh_all();
        return true;
    }
    return false;
}

void AppController::loadFacesForPhoto(qint64 photoId)
{
    preview_faces_model_.set_faces(db_->get_faces_for_photo(photoId));
}

void AppController::loadFacesForPerson(qint64 personId)
{
    split_faces_model_.set_faces(db_->get_faces_for_person(personId));
}

void AppController::openInFileManager(const QString &filePath) const
{
    QFileInfo fi(filePath);
    const QString folder = fi.exists() ? fi.absolutePath() : QFileInfo(filePath).path();

#ifdef Q_OS_WIN
    const QString native = QDir::toNativeSeparators(filePath);
    QProcess::startDetached(QStringLiteral("explorer.exe"),
                            {QStringLiteral("/select,%1").arg(native)});
#else
    // Prefer freedesktop FileManager1 ShowItems via dbus-send so the exact file is highlighted
    const QString file_url = QUrl::fromLocalFile(fi.absoluteFilePath()).toString();
    const bool dbus_ok = QProcess::startDetached(
        QStringLiteral("dbus-send"),
        {
            QStringLiteral("--session"),
            QStringLiteral("--dest=org.freedesktop.FileManager1"),
            QStringLiteral("--type=method_call"),
            QStringLiteral("/org/freedesktop/FileManager1"),
            QStringLiteral("org.freedesktop.FileManager1.ShowItems"),
            QStringLiteral("array:string:%1").arg(file_url),
            QStringLiteral("string:")
        });
    if (!dbus_ok) {
        QProcess::startDetached(QStringLiteral("xdg-open"), {folder});
    }
#endif
}

QString AppController::formatFileSize(qint64 bytes) const
{
    if (bytes < 1024) return QStringLiteral("%1 B").arg(bytes);
    if (bytes < 1024 * 1024) return QStringLiteral("%1 KB").arg(bytes / 1024.0, 0, 'f', 1);
    if (bytes < 1024LL * 1024 * 1024) return QStringLiteral("%1 MB").arg(bytes / (1024.0 * 1024.0), 0, 'f', 1);
    return QStringLiteral("%1 GB").arg(bytes / (1024.0 * 1024.0 * 1024.0), 0, 'f', 2);
}

void AppController::refresh_all()
{
    refresh_stats();
    refresh_persons();
    refresh_photos();
}

void AppController::refresh_photos()
{
    GalleryFilter f;
    f.root_folder = current_folder_;

    if (filter_bucket_ == QStringLiteral("unknown")) {
        f.bucket = FilterBucket::UnknownFaces;
    } else if (filter_bucket_ == QStringLiteral("no_faces")) {
        f.bucket = FilterBucket::NoFaces;
    } else {
        f.bucket = FilterBucket::All;
    }

    for (int64_t pid : selected_person_ids_) {
        f.person_ids.push_back(pid);
    }
    f.mode = (filter_mode_ == QStringLiteral("OR")) ? MultiPersonMode::Or : MultiPersonMode::And;

    if (sort_field_ == QStringLiteral("filename")) {
        f.sort_field = PhotoSortField::Filename;
    } else if (sort_field_ == QStringLiteral("size")) {
        f.sort_field = PhotoSortField::Size;
    } else {
        f.sort_field = PhotoSortField::Date;
    }
    f.sort_desc = sort_desc_;

    photo_model_.set_photos(db_->query_photos(f));
}

void AppController::refresh_persons()
{
    person_model_.set_persons(db_->list_persons(person_search_));
    person_model_.set_selected_ids(selected_person_ids_);
}

void AppController::refresh_stats()
{
    stats_ = db_->get_stats(current_folder_);
    emit statsChanged();
}

} // namespace faceorg
