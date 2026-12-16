#pragma once

#include <QImage>
#include <QRect>
#include <QString>
#include <cstdint>

namespace faceorg {

class ThumbnailCache {
public:
    ThumbnailCache(const QString &thumbs_dir,
                   const QString &faces_dir,
                   int thumbnail_size = 256,
                   int64_t max_cache_bytes = 512LL * 1024LL * 1024LL);

    void set_thumbnail_size(int size);
    int thumbnail_size() const;

    void set_max_cache_bytes(int64_t bytes);
    int64_t max_cache_bytes() const;

    // Cache key: SHA256(path + mtime + file_size) (D-04)
    QString thumb_path_for(const QString &source_path, int64_t mtime, int64_t file_size) const;
    bool has_thumb(const QString &source_path, int64_t mtime, int64_t file_size) const;
    bool save_thumb(const QString &source_path, int64_t mtime, int64_t file_size, const QImage &image);
    QImage load_thumb(const QString &source_path, int64_t mtime, int64_t file_size) const;

    // Face crop thumbnails keyed by face_id
    QString face_crop_path(int64_t face_id) const;
    bool save_face_crop(int64_t face_id, const QImage &source_image, const QRect &bbox);
    QImage load_face_crop(int64_t face_id) const;

    // LRU eviction if thumbs_dir exceeds max_cache_bytes (E-11)
    void enforce_lru_limit();

private:
    QString thumbs_dir_;
    QString faces_dir_;
    int thumbnail_size_;
    int64_t max_cache_bytes_;
};

} // namespace faceorg
