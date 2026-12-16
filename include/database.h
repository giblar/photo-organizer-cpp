#pragma once

#include <QByteArray>
#include <QSqlDatabase>
#include <QString>
#include <QVector>
#include <cstdint>
#include <optional>
#include <vector>

namespace faceorg {

struct PhotoRecord {
    int64_t id = 0;
    QString path;
    QString filename;
    QString folder;
    int64_t file_size = 0;
    int64_t mtime = 0;
    int width = 0;
    int height = 0;
    QString taken_at;
    QString indexed_at;
    bool has_faces = false;
    bool face_scanned = false;
    bool missing = false;
    bool preview_unavailable = false;
};

struct FaceRecord {
    int64_t id = 0;
    int64_t photo_id = 0;
    int bbox_x = 0;
    int bbox_y = 0;
    int bbox_w = 0;
    int bbox_h = 0;
    std::vector<float> embedding;
    int64_t person_id = 0; // 0 = NULL (Unknown)
    QString person_name;
    double quality = 0.0;
};

struct PersonRecord {
    int64_t id = 0;
    QString name; // empty if unnamed -> UI renders "Person #N"
    int64_t representative_face_id = 0;
    QString created_at;
    int photo_count = 0;
    int face_count = 0;
};

enum class FilterBucket {
    All,
    UnknownFaces,
    NoFaces
};

enum class MultiPersonMode {
    And,
    Or
};

enum class PhotoSortField {
    Date,
    Filename,
    Size
};

struct GalleryFilter {
    QString root_folder;
    FilterBucket bucket = FilterBucket::All;
    QVector<int64_t> person_ids;
    MultiPersonMode mode = MultiPersonMode::And;
    PhotoSortField sort_field = PhotoSortField::Date;
    bool sort_desc = true;
};

struct LibraryStats {
    int total_photos = 0;
    int scanned_photos = 0;
    int missing_photos = 0;
    int total_faces = 0;
    int unknown_faces = 0;
    int no_face_photos = 0;
    int total_persons = 0;
};

class Database {
public:
    explicit Database(const QString &db_path, const QString &connection_name = QStringLiteral("main"));
    ~Database();

    Database(const Database &) = delete;
    Database &operator=(const Database &) = delete;

    bool open();
    void close();
    bool is_open() const;
    QString last_error() const;

    bool begin_transaction();
    bool commit_transaction();
    bool rollback_transaction();

    // Meta / Settings
    QString get_meta(const QString &key, const QString &default_value = QString()) const;
    bool set_meta(const QString &key, const QString &value);

    // Photos
    std::optional<PhotoRecord> get_photo_by_id(int64_t photo_id) const;
    std::optional<PhotoRecord> get_photo_by_path(const QString &path) const;
    int64_t upsert_photo(const PhotoRecord &photo);
    bool mark_photo_face_scanned(int64_t photo_id, bool has_faces);
    bool mark_photo_missing(int64_t photo_id, bool missing);
    bool mark_unseen_photos_missing(const QString &root_folder, const QVector<int64_t> &seen_ids);
    QVector<PhotoRecord> get_unscanned_photos(const QString &root_folder) const;
    QVector<PhotoRecord> query_photos(const GalleryFilter &filter) const;

    // Faces
    int64_t insert_face(const FaceRecord &face);
    bool delete_faces_for_photo(int64_t photo_id);
    QVector<FaceRecord> get_faces_for_photo(int64_t photo_id) const;
    QVector<FaceRecord> get_faces_for_person(int64_t person_id) const;
    QVector<FaceRecord> get_all_faces_with_embeddings() const;
    bool assign_face_to_person(int64_t face_id, int64_t person_id);
    bool clear_auto_clusters_keep_named();
    bool reset_all_clusters();

    // Persons
    int64_t create_person(const QString &name, int64_t representative_face_id);
    bool rename_person(int64_t person_id, const QString &new_name);
    bool merge_persons(int64_t target_person_id, int64_t source_person_id);
    int64_t split_person(int64_t source_person_id, const QVector<int64_t> &face_ids, const QString &new_name = QString());
    bool update_person_representative_face(int64_t person_id);
    bool delete_empty_persons();
    QVector<PersonRecord> list_persons(const QString &search_query = QString()) const;

    // Stats
    LibraryStats get_stats(const QString &root_folder = QString()) const;

    static QByteArray serialize_embedding(const std::vector<float> &embedding);
    static std::vector<float> deserialize_embedding(const QByteArray &blob);

private:
    bool init_schema();
    bool migrate_schema(int current_version);

    QString db_path_;
    QString connection_name_;
    QSqlDatabase db_;
    mutable QString last_error_;
};

} // namespace faceorg
