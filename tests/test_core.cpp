#include "cluster_engine.h"
#include "database.h"
#include "face_engine.h"
#include "image_loader.h"
#include "indexer.h"
#include "thumbnail_cache.h"

#include <QDir>
#include <QFile>
#include <QImage>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest/QtTest>
#include <cmath>
#include <vector>

using namespace faceorg;

namespace {
std::vector<float> make_unit_vec(int seed_axis, float jitter = 0.0f)
{
    std::vector<float> v(512, 0.0f);
    v[seed_axis % 512] = 1.0f;
    v[(seed_axis + 1) % 512] = jitter;
    FaceEngine::l2_normalize(v);
    return v;
}
} // namespace

class FaceOrganizerTest : public QObject {
    Q_OBJECT

private slots:
    void test_database_crud_and_filters()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());

        Database db(tmp.filePath("test.db"), "test_crud");
        QVERIFY(db.open());

        PhotoRecord p1;
        p1.path = "/photos/a.jpg";
        p1.filename = "a.jpg";
        p1.folder = "/photos";
        p1.file_size = 1000;
        p1.mtime = 100;
        p1.width = 800;
        p1.height = 600;
        p1.taken_at = "2026-01-01T10:00:00Z";
        p1.face_scanned = true;
        p1.has_faces = true;
        const int64_t id1 = db.upsert_photo(p1);
        QVERIFY(id1 > 0);

        PhotoRecord p2 = p1;
        p2.path = "/photos/sub/b.jpg";
        p2.filename = "b.jpg";
        p2.folder = "/photos/sub";
        p2.file_size = 2000;
        p2.taken_at = "2026-01-02T10:00:00Z";
        const int64_t id2 = db.upsert_photo(p2);
        QVERIFY(id2 > 0);

        PhotoRecord p3 = p1;
        p3.path = "/photos/c.jpg";
        p3.filename = "c.jpg";
        p3.file_size = 500;
        p3.taken_at = "2026-01-03T10:00:00Z";
        p3.has_faces = false;
        const int64_t id3 = db.upsert_photo(p3);
        QVERIFY(id3 > 0);

        // Create two persons
        const int64_t alice = db.create_person("Alice", 0);
        const int64_t bob = db.create_person("Bob", 0);
        QVERIFY(alice > 0 && bob > 0);

        // Photo 1 has Alice & Bob; Photo 2 has Alice & Unknown; Photo 3 has no faces
        FaceRecord f1;
        f1.photo_id = id1;
        f1.bbox_x = 10; f1.bbox_y = 20; f1.bbox_w = 100; f1.bbox_h = 100;
        f1.embedding = make_unit_vec(1);
        f1.person_id = alice;
        f1.quality = 0.9;
        const int64_t fid1 = db.insert_face(f1);
        QVERIFY(fid1 > 0);

        FaceRecord f2 = f1;
        f2.embedding = make_unit_vec(2);
        f2.person_id = bob;
        const int64_t fid2 = db.insert_face(f2);
        QVERIFY(fid2 > 0);

        FaceRecord f3 = f1;
        f3.photo_id = id2;
        f3.person_id = alice;
        const int64_t fid3 = db.insert_face(f3);
        QVERIFY(fid3 > 0);

        FaceRecord f4 = f1;
        f4.photo_id = id2;
        f4.person_id = 0; // Unknown
        const int64_t fid4 = db.insert_face(f4);
        QVERIFY(fid4 > 0);

        // Embedding BLOB round-trip check
        const auto all_faces = db.get_all_faces_with_embeddings();
        QCOMPARE(all_faces.size(), 4);
        QCOMPARE(all_faces[0].embedding.size(), size_t(512));
        QVERIFY(std::abs(all_faces[0].embedding[1] - 1.0f) < 1e-5f);

        // Filter: Together AND (Alice AND Bob) -> only Photo 1
        GalleryFilter f_and;
        f_and.root_folder = "/photos";
        f_and.person_ids = {alice, bob};
        f_and.mode = MultiPersonMode::And;
        const auto res_and = db.query_photos(f_and);
        QCOMPARE(res_and.size(), 1);
        QCOMPARE(res_and[0].id, id1);

        // Filter: Together OR (Alice OR Bob) -> Photo 1 and Photo 2
        GalleryFilter f_or = f_and;
        f_or.mode = MultiPersonMode::Or;
        const auto res_or = db.query_photos(f_or);
        QCOMPARE(res_or.size(), 2);

        // Filter: UnknownFaces -> Photo 2
        GalleryFilter f_unk;
        f_unk.root_folder = "/photos";
        f_unk.bucket = FilterBucket::UnknownFaces;
        const auto res_unk = db.query_photos(f_unk);
        QCOMPARE(res_unk.size(), 1);
        QCOMPARE(res_unk[0].id, id2);

        // Filter: NoFaces -> Photo 3
        GalleryFilter f_nf;
        f_nf.root_folder = "/photos";
        f_nf.bucket = FilterBucket::NoFaces;
        const auto res_nf = db.query_photos(f_nf);
        QCOMPARE(res_nf.size(), 1);
        QCOMPARE(res_nf[0].id, id3);

        // Rename, Merge, Split
        QVERIFY(db.rename_person(alice, "Alice Updated"));
        QCOMPARE(db.list_persons("updated").size(), 1);

        QVERIFY(db.merge_persons(alice, bob));
        QCOMPARE(db.get_faces_for_person(alice).size(), 3);

        const int64_t split_pid = db.split_person(alice, {fid2}, "Bob Split");
        QVERIFY(split_pid > 0);
        QCOMPARE(db.get_faces_for_person(alice).size(), 2);
        QCOMPARE(db.get_faces_for_person(split_pid).size(), 1);
    }

    void test_cluster_engine_dbscan()
    {
        std::vector<ClusterFaceItem> items;
        int64_t fid = 1;

        // Cluster A: 6 faces around axis 10
        for (int i = 0; i < 6; ++i) {
            items.push_back({fid++, 0, false, 0.85, make_unit_vec(10, 0.02f * i)});
        }
        // Cluster B: 5 faces around axis 50
        for (int i = 0; i < 5; ++i) {
            items.push_back({fid++, 0, false, 0.80, make_unit_vec(50, 0.02f * i)});
        }
        // 2 isolated noise points
        items.push_back({fid++, 0, false, 0.90, make_unit_vec(120)});
        items.push_back({fid++, 0, false, 0.90, make_unit_vec(240)});
        // 1 low-quality face (should be excluded into Unknown)
        items.push_back({fid++, 0, false, 0.20, make_unit_vec(10, 0.01f)});

        const ClusterResult res = ClusterEngine::cluster_faces(items, 0.35f, 5, 0.45);
        QCOMPARE(res.new_clusters.size(), size_t(2));
        QCOMPARE(res.unknown_face_ids.size(), size_t(3));
    }

    void test_image_loader_and_cache_readonly()
    {
        QTemporaryDir src_dir;
        QTemporaryDir cache_dir;
        QVERIFY(src_dir.isValid() && cache_dir.isValid());

        const QString jpg_path = src_dir.filePath("sample.jpg");
        QImage img(400, 300, QImage::Format_RGB888);
        img.fill(QColor(60, 120, 200));
        QVERIFY(img.save(jpg_path, "JPEG", 90));

        const QFileInfo before_fi(jpg_path);
        const qint64 before_size = before_fi.size();
        const qint64 before_mtime = before_fi.lastModified().toMSecsSinceEpoch();

        auto loaded = ImageLoader::load_image(jpg_path, 256);
        QVERIFY(!loaded.image.isNull());
        QCOMPARE(loaded.original_width, 400);
        QCOMPARE(loaded.original_height, 300);
        QVERIFY(loaded.image.width() <= 256);

        ThumbnailCache cache(cache_dir.filePath("thumbs"), cache_dir.filePath("faces"), 256);
        QVERIFY(cache.save_thumb(jpg_path, before_mtime, before_size, loaded.image));
        QVERIFY(cache.has_thumb(jpg_path, before_mtime, before_size));
        QVERIFY(!cache.load_thumb(jpg_path, before_mtime, before_size).isNull());

        // C-01 verification: source folder has ONLY the original file and was untouched
        QCOMPARE(QDir(src_dir.path()).entryList(QDir::Files).size(), 1);
        const QFileInfo after_fi(jpg_path);
        QCOMPARE(after_fi.size(), before_size);
        QCOMPARE(after_fi.lastModified().toMSecsSinceEpoch(), before_mtime);

        // E-03 verification: corrupt image handled gracefully
        const QString bad_path = src_dir.filePath("corrupt.jpg");
        QFile bad(bad_path);
        QVERIFY(bad.open(QIODevice::WriteOnly));
        bad.write("not a valid jpeg");
        bad.close();

        auto bad_loaded = ImageLoader::load_image(bad_path, 256);
        QVERIFY(bad_loaded.image.isNull());
        QVERIFY(bad_loaded.preview_unavailable);
    }

    void test_face_engine_models()
    {
        const QString models_dir = QDir(QStringLiteral(SOURCE_MODELS_DIR)).absolutePath();
        if (!QFileInfo::exists(QDir(models_dir).filePath("det_10g.onnx"))) {
            QSKIP("buffalo_l ONNX models not present; skipping ONNX inference test");
        }

        FaceEngine engine;
        QString err;
        QVERIFY2(engine.initialize(models_dir, &err), qPrintable(err));
        QVERIFY(engine.is_initialized());

        // Run inference on a blank synthetic image (should detect 0 faces without crashing)
        QImage blank(640, 480, QImage::Format_RGB888);
        blank.fill(Qt::gray);
        const auto faces = engine.detect_and_embed(blank);
        QCOMPARE(faces.size(), size_t(0));
    }
};

QTEST_MAIN(FaceOrganizerTest)
#include "test_core.moc"
