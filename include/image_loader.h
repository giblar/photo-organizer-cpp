#pragma once

#include <QImage>
#include <QSize>
#include <QString>
#include <QStringList>

namespace faceorg {

struct LoadedImageInfo {
    QImage image;
    int original_width = 0;
    int original_height = 0;
    QString taken_at; // ISO-8601 string
    bool preview_unavailable = false;
    QString error_message;
};

class ImageLoader {
public:
    static bool is_supported_file(const QString &file_path);
    static bool is_raw_file(const QString &file_path);
    static QStringList supported_extensions();

    // Read-only image load. If max_dimension > 0, scales down while preserving aspect ratio.
    static LoadedImageInfo load_image(const QString &file_path, int max_dimension = 0);

    // Lightweight read-only EXIF DateTimeOriginal extraction for JPEG (fallback to file mtime).
    static QString extract_taken_at(const QString &file_path);

private:
    static LoadedImageInfo load_raw_preview(const QString &file_path, int max_dimension);
    static LoadedImageInfo load_standard_image(const QString &file_path, int max_dimension);
    static QString parse_jpeg_exif_date(const QString &file_path);
};

} // namespace faceorg
