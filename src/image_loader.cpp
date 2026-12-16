#include "image_loader.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QRegularExpression>
#include <QtEndian>
#include <libraw/libraw.h>
#include <memory>

namespace faceorg {

namespace {
QImage scale_if_needed(const QImage &img, int max_dimension)
{
    if (img.isNull() || max_dimension <= 0) {
        return img;
    }
    if (img.width() <= max_dimension && img.height() <= max_dimension) {
        return img;
    }
    return img.scaled(max_dimension, max_dimension, Qt::KeepAspectRatio, Qt::SmoothTransformation);
}

QString format_exif_datetime(const QString &raw)
{
    // EXIF format: "YYYY:MM:DD HH:MM:SS"
    QDateTime dt = QDateTime::fromString(raw.trimmed(), QStringLiteral("yyyy:MM:dd HH:mm:ss"));
    if (dt.isValid()) {
        return dt.toString(Qt::ISODate);
    }
    return QString();
}
} // namespace

QStringList ImageLoader::supported_extensions()
{
    return {
        QStringLiteral("jpg"),
        QStringLiteral("jpeg"),
        QStringLiteral("png"),
        QStringLiteral("webp"),
        QStringLiteral("bmp"),
        QStringLiteral("tif"),
        QStringLiteral("tiff"),
        QStringLiteral("raf"),
        QStringLiteral("cr2"),
        QStringLiteral("nef"),
        QStringLiteral("arw"),
        QStringLiteral("dng"),
        QStringLiteral("orf"),
        QStringLiteral("rw2")
    };
}

bool ImageLoader::is_raw_file(const QString &file_path)
{
    const QString ext = QFileInfo(file_path).suffix().toLower();
    return ext == QStringLiteral("raf")
        || ext == QStringLiteral("cr2")
        || ext == QStringLiteral("nef")
        || ext == QStringLiteral("arw")
        || ext == QStringLiteral("dng")
        || ext == QStringLiteral("orf")
        || ext == QStringLiteral("rw2");
}

bool ImageLoader::is_supported_file(const QString &file_path)
{
    const QString ext = QFileInfo(file_path).suffix().toLower();
    return supported_extensions().contains(ext);
}

QString ImageLoader::parse_jpeg_exif_date(const QString &file_path)
{
    QFile file(file_path);
    if (!file.open(QIODevice::ReadOnly)) {
        return QString();
    }

    // Read only first 128 KB (EXIF APP1 header lives at the beginning of JPEG)
    const QByteArray head = file.read(128 * 1024);
    if (head.size() < 20) {
        return QString();
    }

    // Search for EXIF ASCII timestamp "YYYY:MM:DD HH:MM:SS"
    static const QRegularExpression re(
        QStringLiteral("(19|20)\\d{2}:[01]\\d:[0-3]\\d [0-2]\\d:[0-5]\\d:[0-5]\\d"));
    const QString latin = QString::fromLatin1(head);
    auto it = re.globalMatch(latin);
    QString first_match;
    QString last_match;
    while (it.hasNext()) {
        const QString m = it.next().captured(0);
        if (first_match.isEmpty()) {
            first_match = m;
        }
        last_match = m;
    }
    // DateTimeOriginal typically appears after ModifyDate in EXIF IFD
    const QString chosen = !last_match.isEmpty() ? last_match : first_match;
    return chosen.isEmpty() ? QString() : format_exif_datetime(chosen);
}

QString ImageLoader::extract_taken_at(const QString &file_path)
{
    const QString ext = QFileInfo(file_path).suffix().toLower();
    if (ext == QStringLiteral("jpg") || ext == QStringLiteral("jpeg")) {
        const QString exif_date = parse_jpeg_exif_date(file_path);
        if (!exif_date.isEmpty()) {
            return exif_date;
        }
    }

    QFileInfo fi(file_path);
    if (fi.exists()) {
        return fi.lastModified().toUTC().toString(Qt::ISODate);
    }
    return QString();
}

LoadedImageInfo ImageLoader::load_raw_preview(const QString &file_path, int max_dimension)
{
    LoadedImageInfo info;

    auto raw = std::make_unique<LibRaw>();
#ifdef Q_OS_WIN
    const std::wstring wpath = file_path.toStdWString();
    int ret = raw->open_file(wpath.c_str());
#else
    const QByteArray encoded = QFile::encodeName(file_path);
    int ret = raw->open_file(encoded.constData());
#endif
    if (ret != LIBRAW_SUCCESS) {
        info.preview_unavailable = true;
        info.error_message = QStringLiteral("LibRaw open_file failed: %1").arg(libraw_strerror(ret));
        return info;
    }

    // Extract timestamp from RAW metadata if available
    if (raw->imgdata.other.timestamp > 0) {
        info.taken_at = QDateTime::fromSecsSinceEpoch(raw->imgdata.other.timestamp, Qt::UTC)
                            .toString(Qt::ISODate);
    } else {
        info.taken_at = extract_taken_at(file_path);
    }

    info.original_width = raw->imgdata.sizes.width;
    info.original_height = raw->imgdata.sizes.height;

    // C-05: Extract embedded JPEG preview ONLY (never full RAW decode)
    ret = raw->unpack_thumb();
    if (ret != LIBRAW_SUCCESS) {
        info.preview_unavailable = true;
        info.error_message = QStringLiteral("Embedded preview unavailable: %1").arg(libraw_strerror(ret));
        return info;
    }

    int errcode = 0;
    libraw_processed_image_t *thumb = raw->dcraw_make_mem_thumb(&errcode);
    if (!thumb) {
        info.preview_unavailable = true;
        info.error_message = QStringLiteral("Failed to build memory thumb: %1").arg(libraw_strerror(errcode));
        return info;
    }

    QImage img;
    if (thumb->type == LIBRAW_IMAGE_JPEG) {
        img.loadFromData(thumb->data, static_cast<int>(thumb->data_size), "JPEG");
    } else if (thumb->type == LIBRAW_IMAGE_BITMAP && thumb->bits == 8 && thumb->colors == 3) {
        img = QImage(thumb->data, thumb->width, thumb->height, thumb->width * 3, QImage::Format_RGB888).copy();
    }

    LibRaw::dcraw_clear_mem(thumb);

    if (img.isNull()) {
        info.preview_unavailable = true;
        info.error_message = QStringLiteral("Failed to decode embedded preview");
        return info;
    }

    // Apply orientation if LibRaw reports flip
    const int flip = raw->imgdata.sizes.flip;
    if (flip == 3) {
        img = img.transformed(QTransform().rotate(180));
    } else if (flip == 5) {
        img = img.transformed(QTransform().rotate(270));
    } else if (flip == 6) {
        img = img.transformed(QTransform().rotate(90));
    }

    if (info.original_width <= 0 || info.original_height <= 0) {
        info.original_width = img.width();
        info.original_height = img.height();
    }

    info.image = scale_if_needed(img, max_dimension);
    return info;
}

LoadedImageInfo ImageLoader::load_standard_image(const QString &file_path, int max_dimension)
{
    LoadedImageInfo info;

    QImageReader reader(file_path);
    reader.setAutoTransform(true);

    const QSize orig_size = reader.size();
    if (orig_size.isValid()) {
        info.original_width = orig_size.width();
        info.original_height = orig_size.height();
        if (max_dimension > 0
            && (orig_size.width() > max_dimension || orig_size.height() > max_dimension)) {
            reader.setScaledSize(orig_size.scaled(max_dimension, max_dimension, Qt::KeepAspectRatio));
        }
    }

    QImage img = reader.read();
    if (img.isNull()) {
        info.preview_unavailable = true;
        info.error_message = reader.errorString();
        return info;
    }

    if (info.original_width <= 0 || info.original_height <= 0) {
        info.original_width = img.width();
        info.original_height = img.height();
    }

    info.image = scale_if_needed(img, max_dimension);
    info.taken_at = extract_taken_at(file_path);
    return info;
}

LoadedImageInfo ImageLoader::load_image(const QString &file_path, int max_dimension)
{
    if (!QFileInfo::exists(file_path)) {
        LoadedImageInfo info;
        info.preview_unavailable = true;
        info.error_message = QStringLiteral("File does not exist");
        return info;
    }

    if (is_raw_file(file_path)) {
        return load_raw_preview(file_path, max_dimension);
    }
    return load_standard_image(file_path, max_dimension);
}

} // namespace faceorg
