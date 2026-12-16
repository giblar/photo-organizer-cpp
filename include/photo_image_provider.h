#pragma once

#include "thumbnail_cache.h"

#include <QImage>
#include <QQuickImageProvider>
#include <QString>

namespace faceorg {

class PhotoImageProvider : public QQuickImageProvider {
public:
    PhotoImageProvider(const QString &db_path, ThumbnailCache *cache);

    QImage requestImage(const QString &id, QSize *size, const QSize &requested_size) override;

private:
    static QImage make_placeholder(const QString &label, const QSize &requested_size);

    QString db_path_;
    ThumbnailCache *cache_;
};

} // namespace faceorg
