#pragma once

#include "database.h"
#include "face_model.h"
#include "indexer.h"
#include "person_model.h"
#include "photo_model.h"
#include "thumbnail_cache.h"

#include <QObject>
#include <QSet>
#include <QString>
#include <QVariantList>

namespace faceorg {

class AppController : public QObject {
    Q_OBJECT

    Q_PROPERTY(QString currentFolder READ current_folder NOTIFY currentFolderChanged)
    Q_PROPERTY(bool driveOffline READ drive_offline NOTIFY driveOfflineChanged)
    Q_PROPERTY(bool indexing READ indexing NOTIFY indexingStateChanged)
    Q_PROPERTY(bool paused READ paused NOTIFY indexingStateChanged)
    Q_PROPERTY(int indexStage READ index_stage NOTIFY indexingStateChanged)
    Q_PROPERTY(int progressCurrent READ progress_current NOTIFY progressChanged)
    Q_PROPERTY(int progressTotal READ progress_total NOTIFY progressChanged)
    Q_PROPERTY(QString currentFile READ current_file NOTIFY progressChanged)
    Q_PROPERTY(QString statusText READ status_text NOTIFY indexingStateChanged)
    Q_PROPERTY(QString warningBanner READ warning_banner NOTIFY warningBannerChanged)

    Q_PROPERTY(QString filterBucket READ filter_bucket WRITE set_filter_bucket NOTIFY filterChanged)
    Q_PROPERTY(QString filterMode READ filter_mode WRITE set_filter_mode NOTIFY filterChanged)
    Q_PROPERTY(QString sortField READ sort_field WRITE set_sort_field NOTIFY filterChanged)
    Q_PROPERTY(bool sortDesc READ sort_desc WRITE set_sort_desc NOTIFY filterChanged)
    Q_PROPERTY(QString personSearch READ person_search WRITE set_person_search NOTIFY personSearchChanged)
    Q_PROPERTY(int selectedPersonCount READ selected_person_count NOTIFY filterChanged)

    Q_PROPERTY(QString themeName READ theme_name WRITE set_theme_name NOTIFY themeNameChanged)
    Q_PROPERTY(QString language READ language WRITE set_language NOTIFY languageChanged)
    Q_PROPERTY(int thumbnailSize READ thumbnail_size WRITE set_thumbnail_size NOTIFY thumbnailSizeChanged)

    Q_PROPERTY(int totalPhotos READ total_photos NOTIFY statsChanged)
    Q_PROPERTY(int scannedPhotos READ scanned_photos NOTIFY statsChanged)
    Q_PROPERTY(int missingPhotos READ missing_photos NOTIFY statsChanged)
    Q_PROPERTY(int totalFaces READ total_faces NOTIFY statsChanged)
    Q_PROPERTY(int unknownFaces READ unknown_faces NOTIFY statsChanged)
    Q_PROPERTY(int noFacePhotos READ no_face_photos NOTIFY statsChanged)
    Q_PROPERTY(int totalPersons READ total_persons NOTIFY statsChanged)

    Q_PROPERTY(QObject *photoModel READ photo_model CONSTANT)
    Q_PROPERTY(QObject *personModel READ person_model CONSTANT)
    Q_PROPERTY(QObject *previewFacesModel READ preview_faces_model CONSTANT)
    Q_PROPERTY(QObject *splitFacesModel READ split_faces_model CONSTANT)

public:
    AppController(Database *db, ThumbnailCache *cache, Indexer *indexer, QObject *parent = nullptr);

    QString current_folder() const { return current_folder_; }
    bool drive_offline() const { return drive_offline_; }
    bool indexing() const { return indexing_; }
    bool paused() const { return paused_; }
    int index_stage() const { return index_stage_; }
    int progress_current() const { return progress_current_; }
    int progress_total() const { return progress_total_; }
    QString current_file() const { return current_file_; }
    QString status_text() const { return status_text_; }
    QString warning_banner() const { return warning_banner_; }

    QString filter_bucket() const { return filter_bucket_; }
    void set_filter_bucket(const QString &bucket);

    QString filter_mode() const { return filter_mode_; }
    void set_filter_mode(const QString &mode);

    QString sort_field() const { return sort_field_; }
    void set_sort_field(const QString &field);

    bool sort_desc() const { return sort_desc_; }
    void set_sort_desc(bool desc);

    QString person_search() const { return person_search_; }
    void set_person_search(const QString &query);

    int selected_person_count() const { return selected_person_ids_.size(); }

    QString theme_name() const { return theme_name_; }
    void set_theme_name(const QString &theme);

    QString language() const { return language_; }
    void set_language(const QString &lang);

    int thumbnail_size() const { return thumbnail_size_; }
    void set_thumbnail_size(int size);

    int total_photos() const { return stats_.total_photos; }
    int scanned_photos() const { return stats_.scanned_photos; }
    int missing_photos() const { return stats_.missing_photos; }
    int total_faces() const { return stats_.total_faces; }
    int unknown_faces() const { return stats_.unknown_faces; }
    int no_face_photos() const { return stats_.no_face_photos; }
    int total_persons() const { return stats_.total_persons; }

    QObject *photo_model() { return &photo_model_; }
    QObject *person_model() { return &person_model_; }
    QObject *preview_faces_model() { return &preview_faces_model_; }
    QObject *split_faces_model() { return &split_faces_model_; }

    // Actions callable from QML
    Q_INVOKABLE void selectFolder();
    Q_INVOKABLE void openFolder(const QString &folder_path);
    Q_INVOKABLE void rescanCurrentFolder();
    Q_INVOKABLE void pauseIndexing();
    Q_INVOKABLE void resumeIndexing();
    Q_INVOKABLE void stopIndexing();
    Q_INVOKABLE void reclusterFaces(double eps = 0.35, int minSamples = 5);
    Q_INVOKABLE void clearWarning();

    Q_INVOKABLE void togglePersonFilter(qint64 personId);
    Q_INVOKABLE void selectSinglePersonFilter(qint64 personId);
    Q_INVOKABLE void clearPersonFilters();

    Q_INVOKABLE bool renamePerson(qint64 personId, const QString &newName);
    Q_INVOKABLE bool mergePersons(qint64 targetPersonId, qint64 sourcePersonId);
    Q_INVOKABLE bool splitPerson(qint64 sourcePersonId, const QVariantList &faceIds, const QString &newName = QString());

    Q_INVOKABLE void loadFacesForPhoto(qint64 photoId);
    Q_INVOKABLE void loadFacesForPerson(qint64 personId);

    Q_INVOKABLE void openInFileManager(const QString &filePath) const;
    Q_INVOKABLE QString formatFileSize(qint64 bytes) const;

    void refresh_all();

signals:
    void currentFolderChanged();
    void driveOfflineChanged();
    void indexingStateChanged();
    void progressChanged();
    void warningBannerChanged();
    void filterChanged();
    void personSearchChanged();
    void themeNameChanged();
    void languageChanged();
    void thumbnailSizeChanged();
    void statsChanged();

private:
    void refresh_photos();
    void refresh_persons();
    void refresh_stats();

    Database *db_;
    ThumbnailCache *cache_;
    Indexer *indexer_;

    PhotoModel photo_model_;
    PersonModel person_model_;
    FaceModel preview_faces_model_;
    FaceModel split_faces_model_;

    QString current_folder_;
    bool drive_offline_ = false;
    bool indexing_ = false;
    bool paused_ = false;
    int index_stage_ = 0;
    int progress_current_ = 0;
    int progress_total_ = 0;
    QString current_file_;
    QString status_text_;
    QString warning_banner_;

    QString filter_bucket_ = QStringLiteral("all"); // "all", "unknown", "no_faces"
    QString filter_mode_ = QStringLiteral("AND");   // "AND" (default), "OR"
    QString sort_field_ = QStringLiteral("date");   // "date", "filename", "size"
    bool sort_desc_ = true;
    QString person_search_;
    QSet<int64_t> selected_person_ids_;

    QString theme_name_ = QStringLiteral("dark");   // "dark", "light", "midnight"
    QString language_ = QStringLiteral("en");       // "en", "id"
    int thumbnail_size_ = 256;

    LibraryStats stats_;
};

} // namespace faceorg
