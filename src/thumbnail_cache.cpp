#include "thumbnail_cache.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <algorithm>
#include <vector>

namespace faceorg {

ThumbnailCache::ThumbnailCache(const QString &thumbs_dir,
                               const QString &faces_dir,
                               int thumbnail_size,
                               int64_t max_cache_bytes)
    : thumbs_dir_(thumbs_dir)
    , faces_dir_(faces_dir)
    , thumbnail_size_(thumbnail_size)
    , max_cache_bytes_(max_cache_bytes)
{
    QDir().mkpath(thumbs_dir_);
    QDir().mkpath(faces_dir_);
}

void ThumbnailCache::set_thumbnail_size(int size)
{
    if (size >= 64 && size <= 1024) {
        thumbnail_size_ = size;
    }
}

int ThumbnailCache::thumbnail_size() const
{
    return thumbnail_size_;
}

void ThumbnailCache::set_max_cache_bytes(int64_t bytes)
{
    if (bytes >= 16LL * 1024LL * 1024LL) {
        max_cache_bytes_ = bytes;
    }
}

int64_t ThumbnailCache::max_cache_bytes() const
{
    return max_cache_bytes_;
}

QString ThumbnailCache::thumb_path_for(const QString &source_path, int64_t mtime, int64_t file_size) const
{
    const QString key = QStringLiteral("%1|%2|%3|%4")
                            .arg(source_path)
                            .arg(mtime)
                            .arg(file_size)
                            .arg(thumbnail_size_);
    const QByteArray hash = QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha256).toHex();
    return QDir(thumbs_dir_).filePath(QString::fromLatin1(hash) + QStringLiteral(".jpg"));
}

bool ThumbnailCache::has_thumb(const QString &source_path, int64_t mtime, int64_t file_size) const
{
    return QFileInfo::exists(thumb_path_for(source_path, mtime, file_size));
}

bool ThumbnailCache::save_thumb(const QString &source_path, int64_t mtime, int64_t file_size, const QImage &image)
{
    if (image.isNull()) {
        return false;
    }

    QImage thumb = image;
    if (thumb.width() > thumbnail_size_ || thumb.height() > thumbnail_size_) {
        thumb = thumb.scaled(thumbnail_size_, thumbnail_size_, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }

    const QString out_path = thumb_path_for(source_path, mtime, file_size);
    const QString tmp_path = out_path + QStringLiteral(".tmp");
    if (!thumb.save(tmp_path, "JPEG", 85)) {
        QFile::remove(tmp_path);
        return false;
    }
    QFile::remove(out_path);
    return QFile::rename(tmp_path, out_path);
}

QImage ThumbnailCache::load_thumb(const QString &source_path, int64_t mtime, int64_t file_size) const
{
    const QString path = thumb_path_for(source_path, mtime, file_size);
    if (!QFileInfo::exists(path)) {
        return QImage();
    }
    return QImage(path);
}

QString ThumbnailCache::face_crop_path(int64_t face_id) const
{
    return QDir(faces_dir_).filePath(QStringLiteral("face_%1.jpg").arg(face_id));
}

bool ThumbnailCache::save_face_crop(int64_t face_id, const QImage &source_image, const QRect &bbox)
{
    if (source_image.isNull() || bbox.width() <= 0 || bbox.height() <= 0) {
        return false;
    }

    // Add 25% margin around face bbox for natural portrait crop
    const int margin_x = bbox.width() / 4;
    const int margin_y = bbox.height() / 4;
    const QRect padded = bbox.adjusted(-margin_x, -margin_y, margin_x, margin_y)
                             .intersected(source_image.rect());
    if (padded.isEmpty()) {
        return false;
    }

    QImage crop = source_image.copy(padded);
    if (crop.width() > 160 || crop.height() > 160) {
        crop = crop.scaled(160, 160, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }

    const QString out_path = face_crop_path(face_id);
    return crop.save(out_path, "JPEG", 88);
}

QImage ThumbnailCache::load_face_crop(int64_t face_id) const
{
    const QString path = face_crop_path(face_id);
    if (!QFileInfo::exists(path)) {
        return QImage();
    }
    return QImage(path);
}

void ThumbnailCache::enforce_lru_limit()
{
    QDir dir(thumbs_dir_);
    const QFileInfoList entries = dir.entryInfoList(QStringList() << QStringLiteral("*.jpg"), QDir::Files);

    int64_t total_bytes = 0;
    struct CacheEntry {
        QString path;
        int64_t size;
        qint64 mtime;
    };
    std::vector<CacheEntry> items;
    items.reserve(entries.size());

    for (const QFileInfo &fi : entries) {
        total_bytes += fi.size();
        items.push_back({fi.absoluteFilePath(), fi.size(), fi.lastModified().toMSecsSinceEpoch()});
    }

    if (total_bytes <= max_cache_bytes_) {
        return;
    }

    // Evict oldest files first until below 85% of max_cache_bytes_
    std::sort(items.begin(), items.end(), [](const CacheEntry &a, const CacheEntry &b) {
        return a.mtime < b.mtime;
    });

    const int64_t target_bytes = (max_cache_bytes_ * 85) / 100;
    for (const auto &item : items) {
        if (total_bytes <= target_bytes) {
            break;
        }
        if (QFile::remove(item.path)) {
            total_bytes -= item.size;
        }
    }
}

} // namespace faceorg
