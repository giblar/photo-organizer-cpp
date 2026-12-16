#include "app_controller.h"
#include "app_paths.h"
#include "database.h"
#include "indexer.h"
#include "photo_image_provider.h"
#include "thumbnail_cache.h"

#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <iostream>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("FaceOrganizer"));
    app.setOrganizationName(QStringLiteral("FaceOrganizer"));
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    faceorg::AppPaths::ensure_directories();

    const QString db_path = faceorg::AppPaths::database_path();
    faceorg::Database db(db_path, QStringLiteral("main_ui"));
    if (!db.open()) {
        std::cerr << "Failed to open SQLite database at "
                  << db_path.toStdString() << ": "
                  << db.last_error().toStdString() << std::endl;
        return -1;
    }

    faceorg::ThumbnailCache cache(faceorg::AppPaths::thumbs_dir(),
                                  faceorg::AppPaths::faces_dir(),
                                  256);

    faceorg::Indexer indexer(db_path, faceorg::AppPaths::models_dir(), &cache);
    faceorg::AppController controller(&db, &cache, &indexer);

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("photo"), new faceorg::PhotoImageProvider(db_path, &cache));
    engine.rootContext()->setContextProperty(QStringLiteral("appController"), &controller);

    const QUrl url(QStringLiteral("qrc:/FaceOrganizer/src/main.qml"));
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreated,
                     &app, [url](QObject *obj, const QUrl &obj_url) {
                         if (!obj && url == obj_url) {
                             QCoreApplication::exit(-1);
                         }
                     },
                     Qt::QueuedConnection);
    engine.load(url);

    return app.exec();
}
