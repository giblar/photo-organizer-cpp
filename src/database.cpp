#include "database.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <cstring>

namespace faceorg {

namespace {
constexpr int CURRENT_SCHEMA_VERSION = 2;

QString now_iso_utc()
{
    return QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
}

QString normalize_prefix(const QString &folder)
{
    if (folder.isEmpty()) {
        return QString();
    }
    QString clean = QDir::cleanPath(folder);
    if (!clean.endsWith(QLatin1Char('/'))) {
        clean.append(QLatin1Char('/'));
    }
    return clean;
}
} // namespace

Database::Database(const QString &db_path, const QString &connection_name)
    : db_path_(db_path)
    , connection_name_(connection_name)
{
}

Database::~Database()
{
    close();
}

bool Database::open()
{
    if (db_.isValid() && db_.isOpen()) {
        return true;
    }

    QFileInfo fi(db_path_);
    if (!fi.dir().exists()) {
        QDir().mkpath(fi.dir().absolutePath());
    }

    if (QSqlDatabase::contains(connection_name_)) {
        db_ = QSqlDatabase::database(connection_name_);
    } else {
        db_ = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection_name_);
    }
    db_.setDatabaseName(db_path_);

    if (!db_.open()) {
        last_error_ = db_.lastError().text();
        return false;
    }

    QSqlQuery pragma(db_);
    pragma.exec(QStringLiteral("PRAGMA journal_mode = WAL;"));
    pragma.exec(QStringLiteral("PRAGMA synchronous = NORMAL;"));
    pragma.exec(QStringLiteral("PRAGMA foreign_keys = ON;"));
    pragma.exec(QStringLiteral("PRAGMA busy_timeout = 5000;"));

    return init_schema();
}

void Database::close()
{
    if (db_.isValid()) {
        if (db_.isOpen()) {
            db_.close();
        }
        db_ = QSqlDatabase();
        QSqlDatabase::removeDatabase(connection_name_);
    }
}

bool Database::is_open() const
{
    return db_.isValid() && db_.isOpen();
}

QString Database::last_error() const
{
    return last_error_;
}

bool Database::begin_transaction()
{
    if (!db_.transaction()) {
        last_error_ = db_.lastError().text();
        return false;
    }
    return true;
}

bool Database::commit_transaction()
{
    if (!db_.commit()) {
        last_error_ = db_.lastError().text();
        return false;
    }
    return true;
}

bool Database::rollback_transaction()
{
    if (!db_.rollback()) {
        last_error_ = db_.lastError().text();
        return false;
    }
    return true;
}

bool Database::init_schema()
{
    QSqlQuery q(db_);

    const QStringList base_ddl = {
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS meta ("
            "  key TEXT PRIMARY KEY,"
            "  value TEXT"
            ");"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS photos ("
            "  id INTEGER PRIMARY KEY,"
            "  path TEXT UNIQUE NOT NULL,"
            "  filename TEXT NOT NULL,"
            "  folder TEXT NOT NULL,"
            "  file_size INTEGER,"
            "  mtime INTEGER,"
            "  width INTEGER,"
            "  height INTEGER,"
            "  taken_at TEXT,"
            "  indexed_at TEXT,"
            "  has_faces BOOLEAN DEFAULT 0,"
            "  face_scanned BOOLEAN DEFAULT 0,"
            "  missing BOOLEAN DEFAULT 0,"
            "  preview_unavailable BOOLEAN DEFAULT 0"
            ");"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS persons ("
            "  id INTEGER PRIMARY KEY,"
            "  name TEXT,"
            "  representative_face_id INTEGER,"
            "  created_at TEXT"
            ");"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS faces ("
            "  id INTEGER PRIMARY KEY,"
            "  photo_id INTEGER REFERENCES photos(id) ON DELETE CASCADE,"
            "  bbox_x INTEGER, bbox_y INTEGER, bbox_w INTEGER, bbox_h INTEGER,"
            "  embedding BLOB NOT NULL,"
            "  person_id INTEGER REFERENCES persons(id) ON DELETE SET NULL,"
            "  quality REAL"
            ");")
    };

    for (const QString &sql : base_ddl) {
        if (!q.exec(sql)) {
            last_error_ = q.lastError().text();
            return false;
        }
    }

    int version = get_meta(QStringLiteral("schema_version"), QStringLiteral("0")).toInt();
    if (version == 0) {
        // Fresh DB or v1 DB without meta entry; ensure v2 columns and indexes exist
        if (!migrate_schema(1)) {
            return false;
        }
    } else if (version < CURRENT_SCHEMA_VERSION) {
        if (!migrate_schema(version)) {
            return false;
        }
    }

    return true;
}

bool Database::migrate_schema(int current_version)
{
    QSqlQuery q(db_);
    if (current_version < 2) {
        // Check existing columns on photos table for safe v1 -> v2 migration
        QSet<QString> columns;
        if (q.exec(QStringLiteral("PRAGMA table_info(photos);"))) {
            while (q.next()) {
                columns.insert(q.value(1).toString());
            }
        }
        if (!columns.contains(QStringLiteral("face_scanned"))) {
            q.exec(QStringLiteral("ALTER TABLE photos ADD COLUMN face_scanned BOOLEAN DEFAULT 0;"));
        }
        if (!columns.contains(QStringLiteral("missing"))) {
            q.exec(QStringLiteral("ALTER TABLE photos ADD COLUMN missing BOOLEAN DEFAULT 0;"));
        }
        if (!columns.contains(QStringLiteral("preview_unavailable"))) {
            q.exec(QStringLiteral("ALTER TABLE photos ADD COLUMN preview_unavailable BOOLEAN DEFAULT 0;"));
        }

        const QStringList indexes = {
            QStringLiteral("CREATE INDEX IF NOT EXISTS idx_photos_folder ON photos(folder);"),
            QStringLiteral("CREATE INDEX IF NOT EXISTS idx_photos_taken_at ON photos(taken_at);"),
            QStringLiteral("CREATE INDEX IF NOT EXISTS idx_photos_face_scanned ON photos(face_scanned);"),
            QStringLiteral("CREATE INDEX IF NOT EXISTS idx_faces_photo_id ON faces(photo_id);"),
            QStringLiteral("CREATE INDEX IF NOT EXISTS idx_faces_person_id ON faces(person_id);")
        };
        for (const QString &idx : indexes) {
            if (!q.exec(idx)) {
                last_error_ = q.lastError().text();
                return false;
            }
        }
        set_meta(QStringLiteral("schema_version"), QString::number(CURRENT_SCHEMA_VERSION));
    }
    return true;
}

QString Database::get_meta(const QString &key, const QString &default_value) const
{
    QSqlQuery q(db_);
    q.prepare(QStringLiteral("SELECT value FROM meta WHERE key = :k;"));
    q.bindValue(QStringLiteral(":k"), key);
    if (q.exec() && q.next()) {
        return q.value(0).toString();
    }
    return default_value;
}

bool Database::set_meta(const QString &key, const QString &value)
{
    QSqlQuery q(db_);
    q.prepare(QStringLiteral(
        "INSERT INTO meta (key, value) VALUES (:k, :v) "
        "ON CONFLICT(key) DO UPDATE SET value = excluded.value;"));
    q.bindValue(QStringLiteral(":k"), key);
    q.bindValue(QStringLiteral(":v"), value);
    if (!q.exec()) {
        last_error_ = q.lastError().text();
        return false;
    }
    return true;
}

static PhotoRecord photo_from_query(const QSqlQuery &q)
{
    PhotoRecord r;
    r.id = q.value(0).toLongLong();
    r.path = q.value(1).toString();
    r.filename = q.value(2).toString();
    r.folder = q.value(3).toString();
    r.file_size = q.value(4).toLongLong();
    r.mtime = q.value(5).toLongLong();
    r.width = q.value(6).toInt();
    r.height = q.value(7).toInt();
    r.taken_at = q.value(8).toString();
    r.indexed_at = q.value(9).toString();
    r.has_faces = q.value(10).toBool();
    r.face_scanned = q.value(11).toBool();
    r.missing = q.value(12).toBool();
    r.preview_unavailable = q.value(13).toBool();
    return r;
}

std::optional<PhotoRecord> Database::get_photo_by_id(int64_t photo_id) const
{
    QSqlQuery q(db_);
    q.prepare(QStringLiteral(
        "SELECT id, path, filename, folder, file_size, mtime, width, height, "
        "taken_at, indexed_at, has_faces, face_scanned, missing, preview_unavailable "
        "FROM photos WHERE id = :id;"));
    q.bindValue(QStringLiteral(":id"), static_cast<qlonglong>(photo_id));
    if (q.exec() && q.next()) {
        return photo_from_query(q);
    }
    return std::nullopt;
}

std::optional<PhotoRecord> Database::get_photo_by_path(const QString &path) const
{
    QSqlQuery q(db_);
    q.prepare(QStringLiteral(
        "SELECT id, path, filename, folder, file_size, mtime, width, height, "
        "taken_at, indexed_at, has_faces, face_scanned, missing, preview_unavailable "
        "FROM photos WHERE path = :path;"));
    q.bindValue(QStringLiteral(":path"), path);
    if (q.exec() && q.next()) {
        return photo_from_query(q);
    }
    return std::nullopt;
}

int64_t Database::upsert_photo(const PhotoRecord &photo)
{
    QSqlQuery q(db_);
    q.prepare(QStringLiteral(
        "INSERT INTO photos (path, filename, folder, file_size, mtime, width, height, "
        "taken_at, indexed_at, has_faces, face_scanned, missing, preview_unavailable) "
        "VALUES (:path, :filename, :folder, :file_size, :mtime, :width, :height, "
        ":taken_at, :indexed_at, :has_faces, :face_scanned, :missing, :preview_unavailable) "
        "ON CONFLICT(path) DO UPDATE SET "
        "filename = excluded.filename, "
        "folder = excluded.folder, "
        "file_size = excluded.file_size, "
        "mtime = excluded.mtime, "
        "width = excluded.width, "
        "height = excluded.height, "
        "taken_at = excluded.taken_at, "
        "indexed_at = excluded.indexed_at, "
        "face_scanned = CASE WHEN photos.mtime = excluded.mtime AND photos.file_size = excluded.file_size THEN photos.face_scanned ELSE 0 END, "
        "missing = 0, "
        "preview_unavailable = excluded.preview_unavailable;"));

    q.bindValue(QStringLiteral(":path"), photo.path);
    q.bindValue(QStringLiteral(":filename"), photo.filename);
    q.bindValue(QStringLiteral(":folder"), photo.folder);
    q.bindValue(QStringLiteral(":file_size"), static_cast<qlonglong>(photo.file_size));
    q.bindValue(QStringLiteral(":mtime"), static_cast<qlonglong>(photo.mtime));
    q.bindValue(QStringLiteral(":width"), photo.width);
    q.bindValue(QStringLiteral(":height"), photo.height);
    q.bindValue(QStringLiteral(":taken_at"), photo.taken_at);
    q.bindValue(QStringLiteral(":indexed_at"), photo.indexed_at.isEmpty() ? now_iso_utc() : photo.indexed_at);
    q.bindValue(QStringLiteral(":has_faces"), photo.has_faces ? 1 : 0);
    q.bindValue(QStringLiteral(":face_scanned"), photo.face_scanned ? 1 : 0);
    q.bindValue(QStringLiteral(":missing"), photo.missing ? 1 : 0);
    q.bindValue(QStringLiteral(":preview_unavailable"), photo.preview_unavailable ? 1 : 0);

    if (!q.exec()) {
        last_error_ = q.lastError().text();
        return 0;
    }

    auto existing = get_photo_by_path(photo.path);
    return existing ? existing->id : 0;
}

bool Database::mark_photo_face_scanned(int64_t photo_id, bool has_faces)
{
    QSqlQuery q(db_);
    q.prepare(QStringLiteral("UPDATE photos SET face_scanned = 1, has_faces = :hf WHERE id = :id;"));
    q.bindValue(QStringLiteral(":hf"), has_faces ? 1 : 0);
    q.bindValue(QStringLiteral(":id"), static_cast<qlonglong>(photo_id));
    if (!q.exec()) {
        last_error_ = q.lastError().text();
        return false;
    }
    return true;
}

bool Database::mark_photo_missing(int64_t photo_id, bool missing)
{
    QSqlQuery q(db_);
    q.prepare(QStringLiteral("UPDATE photos SET missing = :m WHERE id = :id;"));
    q.bindValue(QStringLiteral(":m"), missing ? 1 : 0);
    q.bindValue(QStringLiteral(":id"), static_cast<qlonglong>(photo_id));
    if (!q.exec()) {
        last_error_ = q.lastError().text();
        return false;
    }
    return true;
}

bool Database::mark_unseen_photos_missing(const QString &root_folder, const QVector<int64_t> &seen_ids)
{
    QSet<int64_t> seen_set(seen_ids.begin(), seen_ids.end());
    const QString prefix = normalize_prefix(root_folder);
    const QString clean_root = QDir::cleanPath(root_folder);

    QSqlQuery q(db_);
    q.prepare(QStringLiteral(
        "SELECT id, missing FROM photos WHERE folder = :root OR folder LIKE :prefix;"));
    q.bindValue(QStringLiteral(":root"), clean_root);
    q.bindValue(QStringLiteral(":prefix"), prefix + QStringLiteral("%"));

    if (!q.exec()) {
        last_error_ = q.lastError().text();
        return false;
    }

    QVector<int64_t> to_mark_missing;
    while (q.next()) {
        const int64_t id = q.value(0).toLongLong();
        const bool already_missing = q.value(1).toBool();
        if (!seen_set.contains(id) && !already_missing) {
            to_mark_missing.push_back(id);
        }
    }

    if (to_mark_missing.isEmpty()) {
        return true;
    }

    begin_transaction();
    QSqlQuery upd(db_);
    upd.prepare(QStringLiteral("UPDATE photos SET missing = 1 WHERE id = :id;"));
    for (int64_t id : to_mark_missing) {
        upd.bindValue(QStringLiteral(":id"), static_cast<qlonglong>(id));
        upd.exec();
    }
    return commit_transaction();
}

QVector<PhotoRecord> Database::get_unscanned_photos(const QString &root_folder) const
{
    QVector<PhotoRecord> out;
    QSqlQuery q(db_);

    if (root_folder.isEmpty()) {
        q.prepare(QStringLiteral(
            "SELECT id, path, filename, folder, file_size, mtime, width, height, "
            "taken_at, indexed_at, has_faces, face_scanned, missing, preview_unavailable "
            "FROM photos WHERE face_scanned = 0 AND missing = 0 AND preview_unavailable = 0 "
            "ORDER BY id ASC;"));
    } else {
        const QString clean_root = QDir::cleanPath(root_folder);
        const QString prefix = normalize_prefix(root_folder);
        q.prepare(QStringLiteral(
            "SELECT id, path, filename, folder, file_size, mtime, width, height, "
            "taken_at, indexed_at, has_faces, face_scanned, missing, preview_unavailable "
            "FROM photos WHERE face_scanned = 0 AND missing = 0 AND preview_unavailable = 0 "
            "AND (folder = :root OR folder LIKE :prefix) "
            "ORDER BY id ASC;"));
        q.bindValue(QStringLiteral(":root"), clean_root);
        q.bindValue(QStringLiteral(":prefix"), prefix + QStringLiteral("%"));
    }

    if (q.exec()) {
        while (q.next()) {
            out.push_back(photo_from_query(q));
        }
    } else {
        last_error_ = q.lastError().text();
    }
    return out;
}

QVector<PhotoRecord> Database::query_photos(const GalleryFilter &filter) const
{
    QVector<PhotoRecord> out;
    QString sql = QStringLiteral(
        "SELECT p.id, p.path, p.filename, p.folder, p.file_size, p.mtime, p.width, p.height, "
        "p.taken_at, p.indexed_at, p.has_faces, p.face_scanned, p.missing, p.preview_unavailable "
        "FROM photos p ");

    QStringList where_clauses;

    if (!filter.root_folder.isEmpty()) {
        where_clauses.push_back(QStringLiteral("(p.folder = :root OR p.folder LIKE :prefix)"));
    }

    if (filter.bucket == FilterBucket::NoFaces) {
        where_clauses.push_back(QStringLiteral("p.face_scanned = 1 AND p.has_faces = 0"));
    } else if (filter.bucket == FilterBucket::UnknownFaces) {
        where_clauses.push_back(QStringLiteral(
            "EXISTS (SELECT 1 FROM faces f WHERE f.photo_id = p.id AND f.person_id IS NULL)"));
    } else if (!filter.person_ids.isEmpty()) {
        QStringList placeholders;
        for (int i = 0; i < filter.person_ids.size(); ++i) {
            placeholders.push_back(QStringLiteral(":pid%1").arg(i));
        }
        const QString in_list = placeholders.join(QStringLiteral(", "));
        if (filter.mode == MultiPersonMode::Or || filter.person_ids.size() == 1) {
            where_clauses.push_back(QStringLiteral(
                "EXISTS (SELECT 1 FROM faces f WHERE f.photo_id = p.id AND f.person_id IN (%1))")
                                        .arg(in_list));
        } else {
            where_clauses.push_back(QStringLiteral(
                "(SELECT COUNT(DISTINCT f.person_id) FROM faces f "
                " WHERE f.photo_id = p.id AND f.person_id IN (%1)) = :pid_count")
                                        .arg(in_list));
        }
    }

    if (!where_clauses.isEmpty()) {
        sql += QStringLiteral("WHERE ") + where_clauses.join(QStringLiteral(" AND ")) + QLatin1Char(' ');
    }

    QString order_col;
    switch (filter.sort_field) {
    case PhotoSortField::Date:
        order_col = QStringLiteral("COALESCE(NULLIF(p.taken_at, ''), p.indexed_at)");
        break;
    case PhotoSortField::Filename:
        order_col = QStringLiteral("p.filename COLLATE NOCASE");
        break;
    case PhotoSortField::Size:
        order_col = QStringLiteral("p.file_size");
        break;
    }
    sql += QStringLiteral("ORDER BY %1 %2, p.id DESC;")
               .arg(order_col, filter.sort_desc ? QStringLiteral("DESC") : QStringLiteral("ASC"));

    QSqlQuery q(db_);
    q.prepare(sql);

    if (!filter.root_folder.isEmpty()) {
        q.bindValue(QStringLiteral(":root"), QDir::cleanPath(filter.root_folder));
        q.bindValue(QStringLiteral(":prefix"), normalize_prefix(filter.root_folder) + QStringLiteral("%"));
    }

    if (filter.bucket == FilterBucket::All && !filter.person_ids.isEmpty()) {
        for (int i = 0; i < filter.person_ids.size(); ++i) {
            q.bindValue(QStringLiteral(":pid%1").arg(i), static_cast<qlonglong>(filter.person_ids[i]));
        }
        if (filter.mode == MultiPersonMode::And && filter.person_ids.size() > 1) {
            q.bindValue(QStringLiteral(":pid_count"), filter.person_ids.size());
        }
    }

    if (q.exec()) {
        while (q.next()) {
            out.push_back(photo_from_query(q));
        }
    } else {
        last_error_ = q.lastError().text();
    }
    return out;
}

QByteArray Database::serialize_embedding(const std::vector<float> &embedding)
{
    QByteArray blob(static_cast<int>(embedding.size() * sizeof(float)), Qt::Uninitialized);
    if (!embedding.empty()) {
        std::memcpy(blob.data(), embedding.data(), embedding.size() * sizeof(float));
    }
    return blob;
}

std::vector<float> Database::deserialize_embedding(const QByteArray &blob)
{
    if (blob.isEmpty() || (blob.size() % static_cast<int>(sizeof(float)) != 0)) {
        return {};
    }
    const size_t count = static_cast<size_t>(blob.size()) / sizeof(float);
    std::vector<float> out(count);
    std::memcpy(out.data(), blob.constData(), count * sizeof(float));
    return out;
}

int64_t Database::insert_face(const FaceRecord &face)
{
    QSqlQuery q(db_);
    q.prepare(QStringLiteral(
        "INSERT INTO faces (photo_id, bbox_x, bbox_y, bbox_w, bbox_h, embedding, person_id, quality) "
        "VALUES (:photo_id, :bx, :by, :bw, :bh, :emb, :pid, :quality);"));
    q.bindValue(QStringLiteral(":photo_id"), static_cast<qlonglong>(face.photo_id));
    q.bindValue(QStringLiteral(":bx"), face.bbox_x);
    q.bindValue(QStringLiteral(":by"), face.bbox_y);
    q.bindValue(QStringLiteral(":bw"), face.bbox_w);
    q.bindValue(QStringLiteral(":bh"), face.bbox_h);
    q.bindValue(QStringLiteral(":emb"), serialize_embedding(face.embedding));
    if (face.person_id > 0) {
        q.bindValue(QStringLiteral(":pid"), static_cast<qlonglong>(face.person_id));
    } else {
        q.bindValue(QStringLiteral(":pid"), QVariant(QMetaType::fromType<qlonglong>()));
    }
    q.bindValue(QStringLiteral(":quality"), face.quality);

    if (!q.exec()) {
        last_error_ = q.lastError().text();
        return 0;
    }
    return q.lastInsertId().toLongLong();
}

bool Database::delete_faces_for_photo(int64_t photo_id)
{
    QSqlQuery q(db_);
    q.prepare(QStringLiteral("DELETE FROM faces WHERE photo_id = :pid;"));
    q.bindValue(QStringLiteral(":pid"), static_cast<qlonglong>(photo_id));
    if (!q.exec()) {
        last_error_ = q.lastError().text();
        return false;
    }
    return true;
}

QVector<FaceRecord> Database::get_faces_for_photo(int64_t photo_id) const
{
    QVector<FaceRecord> out;
    QSqlQuery q(db_);
    q.prepare(QStringLiteral(
        "SELECT f.id, f.photo_id, f.bbox_x, f.bbox_y, f.bbox_w, f.bbox_h, "
        "COALESCE(f.person_id, 0), COALESCE(pr.name, ''), f.quality "
        "FROM faces f LEFT JOIN persons pr ON f.person_id = pr.id "
        "WHERE f.photo_id = :pid ORDER BY f.id ASC;"));
    q.bindValue(QStringLiteral(":pid"), static_cast<qlonglong>(photo_id));

    if (q.exec()) {
        while (q.next()) {
            FaceRecord f;
            f.id = q.value(0).toLongLong();
            f.photo_id = q.value(1).toLongLong();
            f.bbox_x = q.value(2).toInt();
            f.bbox_y = q.value(3).toInt();
            f.bbox_w = q.value(4).toInt();
            f.bbox_h = q.value(5).toInt();
            f.person_id = q.value(6).toLongLong();
            f.person_name = q.value(7).toString();
            f.quality = q.value(8).toDouble();
            out.push_back(std::move(f));
        }
    } else {
        last_error_ = q.lastError().text();
    }
    return out;
}

QVector<FaceRecord> Database::get_faces_for_person(int64_t person_id) const
{
    QVector<FaceRecord> out;
    QSqlQuery q(db_);
    q.prepare(QStringLiteral(
        "SELECT f.id, f.photo_id, f.bbox_x, f.bbox_y, f.bbox_w, f.bbox_h, "
        "COALESCE(f.person_id, 0), COALESCE(pr.name, ''), f.quality "
        "FROM faces f LEFT JOIN persons pr ON f.person_id = pr.id "
        "WHERE f.person_id = :pid ORDER BY f.quality DESC, f.id ASC;"));
    q.bindValue(QStringLiteral(":pid"), static_cast<qlonglong>(person_id));

    if (q.exec()) {
        while (q.next()) {
            FaceRecord f;
            f.id = q.value(0).toLongLong();
            f.photo_id = q.value(1).toLongLong();
            f.bbox_x = q.value(2).toInt();
            f.bbox_y = q.value(3).toInt();
            f.bbox_w = q.value(4).toInt();
            f.bbox_h = q.value(5).toInt();
            f.person_id = q.value(6).toLongLong();
            f.person_name = q.value(7).toString();
            f.quality = q.value(8).toDouble();
            out.push_back(std::move(f));
        }
    } else {
        last_error_ = q.lastError().text();
    }
    return out;
}

QVector<FaceRecord> Database::get_all_faces_with_embeddings() const
{
    QVector<FaceRecord> out;
    QSqlQuery q(db_);
    q.prepare(QStringLiteral(
        "SELECT f.id, f.photo_id, f.bbox_x, f.bbox_y, f.bbox_w, f.bbox_h, "
        "f.embedding, COALESCE(f.person_id, 0), COALESCE(pr.name, ''), f.quality "
        "FROM faces f LEFT JOIN persons pr ON f.person_id = pr.id "
        "ORDER BY f.id ASC;"));

    if (q.exec()) {
        while (q.next()) {
            FaceRecord f;
            f.id = q.value(0).toLongLong();
            f.photo_id = q.value(1).toLongLong();
            f.bbox_x = q.value(2).toInt();
            f.bbox_y = q.value(3).toInt();
            f.bbox_w = q.value(4).toInt();
            f.bbox_h = q.value(5).toInt();
            f.embedding = deserialize_embedding(q.value(6).toByteArray());
            f.person_id = q.value(7).toLongLong();
            f.person_name = q.value(8).toString();
            f.quality = q.value(9).toDouble();
            out.push_back(std::move(f));
        }
    } else {
        last_error_ = q.lastError().text();
    }
    return out;
}

bool Database::assign_face_to_person(int64_t face_id, int64_t person_id)
{
    QSqlQuery q(db_);
    q.prepare(QStringLiteral("UPDATE faces SET person_id = :pid WHERE id = :fid;"));
    if (person_id > 0) {
        q.bindValue(QStringLiteral(":pid"), static_cast<qlonglong>(person_id));
    } else {
        q.bindValue(QStringLiteral(":pid"), QVariant(QMetaType::fromType<qlonglong>()));
    }
    q.bindValue(QStringLiteral(":fid"), static_cast<qlonglong>(face_id));
    if (!q.exec()) {
        last_error_ = q.lastError().text();
        return false;
    }
    return true;
}

bool Database::clear_auto_clusters_keep_named()
{
    begin_transaction();
    QSqlQuery q(db_);
    if (!q.exec(QStringLiteral(
            "UPDATE faces SET person_id = NULL "
            "WHERE person_id IN (SELECT id FROM persons WHERE name IS NULL OR TRIM(name) = '');"))) {
        last_error_ = q.lastError().text();
        rollback_transaction();
        return false;
    }
    if (!q.exec(QStringLiteral("DELETE FROM persons WHERE name IS NULL OR TRIM(name) = '';"))) {
        last_error_ = q.lastError().text();
        rollback_transaction();
        return false;
    }
    return commit_transaction();
}

bool Database::reset_all_clusters()
{
    begin_transaction();
    QSqlQuery q(db_);
    if (!q.exec(QStringLiteral("UPDATE faces SET person_id = NULL;"))
        || !q.exec(QStringLiteral("DELETE FROM persons;"))) {
        last_error_ = q.lastError().text();
        rollback_transaction();
        return false;
    }
    return commit_transaction();
}

int64_t Database::create_person(const QString &name, int64_t representative_face_id)
{
    QSqlQuery q(db_);
    q.prepare(QStringLiteral(
        "INSERT INTO persons (name, representative_face_id, created_at) "
        "VALUES (:name, :rep, :created_at);"));
    if (name.trimmed().isEmpty()) {
        q.bindValue(QStringLiteral(":name"), QVariant(QMetaType::fromType<QString>()));
    } else {
        q.bindValue(QStringLiteral(":name"), name.trimmed());
    }
    if (representative_face_id > 0) {
        q.bindValue(QStringLiteral(":rep"), static_cast<qlonglong>(representative_face_id));
    } else {
        q.bindValue(QStringLiteral(":rep"), QVariant(QMetaType::fromType<qlonglong>()));
    }
    q.bindValue(QStringLiteral(":created_at"), now_iso_utc());

    if (!q.exec()) {
        last_error_ = q.lastError().text();
        return 0;
    }
    return q.lastInsertId().toLongLong();
}

bool Database::rename_person(int64_t person_id, const QString &new_name)
{
    QSqlQuery q(db_);
    q.prepare(QStringLiteral("UPDATE persons SET name = :name WHERE id = :id;"));
    if (new_name.trimmed().isEmpty()) {
        q.bindValue(QStringLiteral(":name"), QVariant(QMetaType::fromType<QString>()));
    } else {
        q.bindValue(QStringLiteral(":name"), new_name.trimmed());
    }
    q.bindValue(QStringLiteral(":id"), static_cast<qlonglong>(person_id));
    if (!q.exec()) {
        last_error_ = q.lastError().text();
        return false;
    }
    return true;
}

bool Database::merge_persons(int64_t target_person_id, int64_t source_person_id)
{
    if (target_person_id <= 0 || source_person_id <= 0 || target_person_id == source_person_id) {
        return false;
    }

    begin_transaction();
    QSqlQuery q(db_);
    q.prepare(QStringLiteral("UPDATE faces SET person_id = :target WHERE person_id = :source;"));
    q.bindValue(QStringLiteral(":target"), static_cast<qlonglong>(target_person_id));
    q.bindValue(QStringLiteral(":source"), static_cast<qlonglong>(source_person_id));
    if (!q.exec()) {
        last_error_ = q.lastError().text();
        rollback_transaction();
        return false;
    }

    q.prepare(QStringLiteral("DELETE FROM persons WHERE id = :source;"));
    q.bindValue(QStringLiteral(":source"), static_cast<qlonglong>(source_person_id));
    if (!q.exec()) {
        last_error_ = q.lastError().text();
        rollback_transaction();
        return false;
    }

    update_person_representative_face(target_person_id);
    return commit_transaction();
}

int64_t Database::split_person(int64_t source_person_id, const QVector<int64_t> &face_ids, const QString &new_name)
{
    if (source_person_id <= 0 || face_ids.isEmpty()) {
        return 0;
    }

    begin_transaction();
    const int64_t new_person_id = create_person(new_name, face_ids.first());
    if (new_person_id <= 0) {
        rollback_transaction();
        return 0;
    }

    QSqlQuery q(db_);
    q.prepare(QStringLiteral("UPDATE faces SET person_id = :new_pid WHERE id = :fid AND person_id = :src_pid;"));
    for (int64_t fid : face_ids) {
        q.bindValue(QStringLiteral(":new_pid"), static_cast<qlonglong>(new_person_id));
        q.bindValue(QStringLiteral(":fid"), static_cast<qlonglong>(fid));
        q.bindValue(QStringLiteral(":src_pid"), static_cast<qlonglong>(source_person_id));
        if (!q.exec()) {
            last_error_ = q.lastError().text();
            rollback_transaction();
            return 0;
        }
    }

    update_person_representative_face(new_person_id);
    update_person_representative_face(source_person_id);
    delete_empty_persons();

    if (!commit_transaction()) {
        return 0;
    }
    return new_person_id;
}

bool Database::update_person_representative_face(int64_t person_id)
{
    QSqlQuery q(db_);
    q.prepare(QStringLiteral(
        "SELECT id FROM faces WHERE person_id = :pid ORDER BY quality DESC, id ASC LIMIT 1;"));
    q.bindValue(QStringLiteral(":pid"), static_cast<qlonglong>(person_id));
    int64_t rep_id = 0;
    if (q.exec() && q.next()) {
        rep_id = q.value(0).toLongLong();
    }

    QSqlQuery upd(db_);
    upd.prepare(QStringLiteral("UPDATE persons SET representative_face_id = :rep WHERE id = :pid;"));
    if (rep_id > 0) {
        upd.bindValue(QStringLiteral(":rep"), static_cast<qlonglong>(rep_id));
    } else {
        upd.bindValue(QStringLiteral(":rep"), QVariant(QMetaType::fromType<qlonglong>()));
    }
    upd.bindValue(QStringLiteral(":pid"), static_cast<qlonglong>(person_id));
    return upd.exec();
}

bool Database::delete_empty_persons()
{
    QSqlQuery q(db_);
    if (!q.exec(QStringLiteral(
            "DELETE FROM persons WHERE id NOT IN "
            "(SELECT DISTINCT person_id FROM faces WHERE person_id IS NOT NULL);"))) {
        last_error_ = q.lastError().text();
        return false;
    }
    return true;
}

QVector<PersonRecord> Database::list_persons(const QString &search_query) const
{
    QVector<PersonRecord> out;
    QSqlQuery q(db_);

    QString sql = QStringLiteral(
        "SELECT pr.id, COALESCE(pr.name, ''), COALESCE(pr.representative_face_id, 0), "
        "COALESCE(pr.created_at, ''), "
        "COUNT(DISTINCT f.photo_id) AS photo_cnt, "
        "COUNT(f.id) AS face_cnt "
        "FROM persons pr "
        "LEFT JOIN faces f ON f.person_id = pr.id ");

    if (!search_query.trimmed().isEmpty()) {
        sql += QStringLiteral(
            "WHERE LOWER(COALESCE(pr.name, 'Person #' || pr.id)) LIKE :q ");
    }

    sql += QStringLiteral(
        "GROUP BY pr.id "
        "HAVING face_cnt > 0 "
        "ORDER BY (CASE WHEN pr.name IS NOT NULL AND TRIM(pr.name) != '' THEN 0 ELSE 1 END) ASC, "
        "photo_cnt DESC, pr.id ASC;");

    q.prepare(sql);
    if (!search_query.trimmed().isEmpty()) {
        q.bindValue(QStringLiteral(":q"), QStringLiteral("%%1%").arg(search_query.trimmed().toLower()));
    }

    if (q.exec()) {
        while (q.next()) {
            PersonRecord p;
            p.id = q.value(0).toLongLong();
            p.name = q.value(1).toString();
            p.representative_face_id = q.value(2).toLongLong();
            p.created_at = q.value(3).toString();
            p.photo_count = q.value(4).toInt();
            p.face_count = q.value(5).toInt();
            out.push_back(std::move(p));
        }
    } else {
        last_error_ = q.lastError().text();
    }
    return out;
}

LibraryStats Database::get_stats(const QString &root_folder) const
{
    LibraryStats s;
    QSqlQuery q(db_);

    QString where;
    if (!root_folder.isEmpty()) {
        where = QStringLiteral(" WHERE (folder = :root OR folder LIKE :prefix)");
    }

    auto bind_folder = [&](QSqlQuery &qry) {
        if (!root_folder.isEmpty()) {
            qry.bindValue(QStringLiteral(":root"), QDir::cleanPath(root_folder));
            qry.bindValue(QStringLiteral(":prefix"), normalize_prefix(root_folder) + QStringLiteral("%"));
        }
    };

    q.prepare(QStringLiteral(
        "SELECT COUNT(*), "
        "SUM(CASE WHEN face_scanned = 1 THEN 1 ELSE 0 END), "
        "SUM(CASE WHEN missing = 1 THEN 1 ELSE 0 END), "
        "SUM(CASE WHEN face_scanned = 1 AND has_faces = 0 THEN 1 ELSE 0 END) "
        "FROM photos") + where + QLatin1Char(';'));
    bind_folder(q);
    if (q.exec() && q.next()) {
        s.total_photos = q.value(0).toInt();
        s.scanned_photos = q.value(1).toInt();
        s.missing_photos = q.value(2).toInt();
        s.no_face_photos = q.value(3).toInt();
    }

    QSqlQuery fq(db_);
    fq.exec(QStringLiteral(
        "SELECT COUNT(*), SUM(CASE WHEN person_id IS NULL THEN 1 ELSE 0 END) FROM faces;"));
    if (fq.next()) {
        s.total_faces = fq.value(0).toInt();
        s.unknown_faces = fq.value(1).toInt();
    }

    QSqlQuery pq(db_);
    pq.exec(QStringLiteral(
        "SELECT COUNT(DISTINCT person_id) FROM faces WHERE person_id IS NOT NULL;"));
    if (pq.next()) {
        s.total_persons = pq.value(0).toInt();
    }

    return s;
}

} // namespace faceorg
