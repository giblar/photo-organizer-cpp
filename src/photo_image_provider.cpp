#include "photo_image_provider.h"

#include "database.h"
#include "image_loader.h"

#include <QColor>
#include <QFont>
#include <QPainter>
#include <QThread>

namespace faceorg {

PhotoImageProvider::PhotoImageProvider(const QString &db_path, ThumbnailCache *cache)
    : QQuickImageProvider(QQuickImageProvider::Image, QQmlImageProviderBase::ForceAsynchronousImageLoading)
    , db_path_(db_path)
    , cache_(cache)
{
}

QImage PhotoImageProvider::make_placeholder(const QString &label, const QSize &requested_size)
{
    const int w = (requested_size.width() > 0) ? requested_size.width() : 256;
    const int h = (requested_size.height() > 0) ? requested_size.height() : 256;
    QImage img(w, h, QImage::Format_ARGB32);
    img.fill(QColor(36, 39, 58));

    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QColor(165, 173, 203));
    QFont font = p.font();
    font.setPixelSize(qMax(12, w / 16));
    p.setFont(font);
    p.drawText(img.rect().adjusted(8, 8, -8, -8), Qt::AlignCenter | Qt::TextWordWrap, label);
    return img;
}

QImage PhotoImageProvider::requestImage(const QString &id, QSize *size, const QSize &requested_size)
{
    // Strip optional cache-buster query string (?v=...)
    const QString clean_id = id.section(QLatin1Char('?'), 0, 0);
    const QStringList parts = clean_id.split(QLatin1Char('/'));
    if (parts.size() < 2) {
        QImage ph = make_placeholder(QStringLiteral("Invalid image"), requested_size);
        if (size) *size = ph.size();
        return ph;
    }

    const QString kind = parts[0];
    bool ok = false;
    const int64_t item_id = parts[1].toLongLong(&ok);
    if (!ok || item_id <= 0) {
        QImage ph = make_placeholder(QStringLiteral("No image"), requested_size);
        if (size) *size = ph.size();
        return ph;
    }

    if (kind == QStringLiteral("face")) {
        QImage face = cache_->load_face_crop(item_id);
        if (face.isNull()) {
            face = make_placeholder(QStringLiteral("Face"), requested_size);
        }
        if (size) *size = face.size();
        return face;
    }

    // Per-thread SQLite connection for thread-safe async image loading
    const QString conn_name = QStringLiteral("img_provider_%1")
                                  .arg(reinterpret_cast<quintptr>(QThread::currentThreadId()));
    Database db(db_path_, conn_name);
    if (!db.open()) {
        QImage ph = make_placeholder(QStringLiteral("DB error"), requested_size);
        if (size) *size = ph.size();
        return ph;
    }

    auto photo = db.get_photo_by_id(item_id);
    if (!photo.has_value()) {
        QImage ph = make_placeholder(QStringLiteral("Not found"), requested_size);
        if (size) *size = ph.size();
        return ph;
    }

    if (photo->missing) {
        QImage ph = make_placeholder(QStringLiteral("File missing"), requested_size);
        if (size) *size = ph.size();
        return ph;
    }

    if (photo->preview_unavailable) {
        QImage ph = make_placeholder(QStringLiteral("Preview unavailable"), requested_size);
        if (size) *size = ph.size();
        return ph;
    }

    if (kind == QStringLiteral("thumb")) {
        QImage img = cache_->load_thumb(photo->path, photo->mtime, photo->file_size);
        if (img.isNull()) {
            auto loaded = ImageLoader::load_image(photo->path, cache_->thumbnail_size());
            if (!loaded.image.isNull()) {
                cache_->save_thumb(photo->path, photo->mtime, photo->file_size, loaded.image);
                img = loaded.image;
            }
        }
        if (img.isNull()) {
            img = make_placeholder(QStringLiteral("Preview unavailable"), requested_size);
        }
        if (size) *size = img.size();
        return img;
    }

    if (kind == QStringLiteral("full")) {
        const int max_dim = (requested_size.isValid() && requested_size.width() > 0)
                                ? qMax(requested_size.width(), requested_size.height())
                                : 2048;
        auto loaded = ImageLoader::load_image(photo->path, max_dim);
        QImage img = loaded.image;
        if (img.isNull()) {
            img = make_placeholder(QStringLiteral("Preview unavailable"), requested_size);
        }
        if (size) *size = img.size();
        return img;
    }

    QImage ph = make_placeholder(QStringLiteral("Unknown"), requested_size);
    if (size) *size = ph.size();
    return ph;
}

} // namespace faceorg
