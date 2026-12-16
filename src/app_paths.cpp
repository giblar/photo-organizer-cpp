#include "app_paths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

namespace faceorg {

QString AppPaths::data_dir()
{
#ifdef Q_OS_WIN
    QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (base.isEmpty()) {
        base = QDir::homePath() + QStringLiteral("/AppData/Roaming/photo-organizer");
    } else {
        QDir dir(base);
        dir.cdUp();
        base = dir.filePath(QStringLiteral("photo-organizer"));
    }
    return QDir::cleanPath(base);
#else
    QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (base.isEmpty()) {
        base = QDir::homePath() + QStringLiteral("/.local/share");
    }
    return QDir::cleanPath(base + QStringLiteral("/photo-organizer"));
#endif
}

QString AppPaths::database_path()
{
    return QDir(data_dir()).filePath(QStringLiteral("faceorganizer.db"));
}

QString AppPaths::thumbs_dir()
{
    return QDir(data_dir()).filePath(QStringLiteral("thumbs"));
}

QString AppPaths::faces_dir()
{
    return QDir(data_dir()).filePath(QStringLiteral("faces"));
}

QString AppPaths::config_path()
{
    return QDir(data_dir()).filePath(QStringLiteral("config.json"));
}

QString AppPaths::models_dir()
{
    const QString app_dir = QCoreApplication::applicationDirPath();
    const QStringList candidates = {
        QDir(app_dir).filePath(QStringLiteral("models/buffalo_l")),
        QDir(app_dir).filePath(QStringLiteral("../models/buffalo_l")),
        QDir::current().filePath(QStringLiteral("models/buffalo_l")),
        QDir(data_dir()).filePath(QStringLiteral("models/buffalo_l"))
    };

    for (const QString &candidate : candidates) {
        const QString clean = QDir::cleanPath(candidate);
        if (QFileInfo::exists(QDir(clean).filePath(QStringLiteral("det_10g.onnx")))
            && QFileInfo::exists(QDir(clean).filePath(QStringLiteral("w600k_r50.onnx")))) {
            return clean;
        }
    }
    return QDir::cleanPath(QDir::current().filePath(QStringLiteral("models/buffalo_l")));
}

void AppPaths::ensure_directories()
{
    QDir().mkpath(data_dir());
    QDir().mkpath(thumbs_dir());
    QDir().mkpath(faces_dir());
}

} // namespace faceorg
