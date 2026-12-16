# Architecture

## Overview
FaceOrganizer is a read-only, cross-platform desktop photo organizer built with C++17 and Qt 6.4+ QML. It indexes personal photo libraries into a local SQLite database in the app data directory, extracts embedded JPEG previews from Fujifilm RAF files via LibRaw, runs InsightFace `buffalo_l` (SCRFD + ArcFace r50) via ONNX Runtime for face detection and 512-dim embeddings, and clusters faces with cosine DBSCAN.

## Folder Layout
- `include/`        C++ headers (models, database, image loader, face engine, clustering, indexer, controller)
- `src/`            C++ implementation files and `src/qml/` QML UI components
- `tests/`          Qt Test / CTest unit and integration tests
- `scripts/`        Model download scripts (`download_models.sh`, `download_models.ps1`)
- `models/`         ONNX models (`buffalo_l/det_10g.onnx`, `buffalo_l/w600k_r50.onnx`; not committed)
- `third_party/`    ONNX Runtime binaries (not committed)
- `docs/`           Additional documentation

## Modules

### AppPaths (`include/app_paths.h`, `src/app_paths.cpp`)
- **Responsibility**: Resolve cross-platform app data directory (`~/.local/share/photo-organizer/` on Linux, `%APPDATA%/photo-organizer/` on Windows), database path, thumbnail cache dir, face crop dir, and config file.
- **Key classes / functions**: `AppPaths::data_dir()`, `AppPaths::database_path()`, `AppPaths::thumbs_dir()`, `AppPaths::faces_dir()`, `AppPaths::models_dir()`.
- **Dependencies**: `Qt6::Core`.

### Database (`include/database.h`, `src/database.cpp`)
- **Responsibility**: SQLite persistence via `Qt6::Sql` (`QSQLITE`), WAL mode, crash-safe transactions, schema migration, photo/face/person CRUD, gallery filter queries (single person, multi-person AND/OR, Unknown, No Faces, sort), person rename/merge/split.
- **Key classes / functions**: `Database`, `PhotoRecord`, `FaceRecord`, `PersonRecord`, `GalleryFilter`.
- **Dependencies**: `Qt6::Sql`, `AppPaths`.

### ImageLoader & ThumbnailCache (`include/image_loader.h`, `include/thumbnail_cache.h`, `include/photo_image_provider.h`)
- **Responsibility**: Read-only image decoding (JPEG/PNG/WebP/BMP/TIFF via `QImageReader`; Fujifilm `.RAF` embedded JPEG preview via `LibRaw`), EXIF date extraction, thumbnail & face-crop disk cache keyed by `SHA256(path + mtime + size)` with configurable LRU eviction, and async `QQuickImageProvider` (`image://photo/...`).
- **Key classes / functions**: `ImageLoader`, `ThumbnailCache`, `PhotoImageProvider`.
- **Dependencies**: `Qt6::Gui`, `Qt6::Quick`, `libraw_r`.

### FaceEngine (`include/face_engine.h`, `src/face_engine.cpp`)
- **Responsibility**: ONNX Runtime C++ inference for InsightFace `buffalo_l` (`det_10g.onnx` SCRFD detector with 5-point landmarks + `w600k_r50.onnx` ArcFace r50 512-dim L2-normalized embeddings with Umeyama 112x112 alignment). CPU execution provider by default.
- **Key classes / functions**: `FaceEngine`, `DetectedFace`.
- **Dependencies**: ONNX Runtime 1.26.0, `Qt6::Gui`.

### ClusterEngine (`include/cluster_engine.h`, `src/cluster_engine.cpp`)
- **Responsibility**: Cosine-distance DBSCAN (`eps = 0.35`, `min_samples = 5`) over L2-normalized 512-dim embeddings using O(N) memory row-by-row dot products, filtering low-quality faces into the "Unknown" bucket, and assigning new faces to existing named persons when within threshold.
- **Key classes / functions**: `ClusterEngine`, `ClusterInput`, `ClusterResult`.
- **Dependencies**: C++17 standard library.

### Indexer (`include/indexer.h`, `src/indexer.cpp`)
- **Responsibility**: Two-stage background indexing worker with pause/resume/cancel. Stage 1 scans recursively (read-only), skips unchanged files (`mtime + size`), marks missing files, extracts metadata, and generates thumbnails. Stage 2 runs `FaceEngine` on unscanned photos, saves face crops, stores embeddings, and triggers `ClusterEngine`.
- **Key classes / functions**: `Indexer`.
- **Dependencies**: `Qt6::Core`, `Database`, `ImageLoader`, `ThumbnailCache`, `FaceEngine`, `ClusterEngine`.

### Qt Models & AppController (`include/photo_model.h`, `include/person_model.h`, `include/face_model.h`, `include/app_controller.h`)
- **Responsibility**: Expose gallery photos, people clusters, and face lists to QML (`QAbstractListModel`). `AppController` coordinates native folder selection (`QFileDialog`), indexing lifecycle, filtering/sorting, cluster rename/merge/split, native OS file manager reveal (`dbus-send`/`xdg-open` on Linux, `explorer.exe /select,` on Windows), themes, and EN/ID localization.
- **Key classes / functions**: `PhotoModel`, `PersonModel`, `FaceModel`, `AppController`.
- **Dependencies**: `Qt6::Widgets`, `Qt6::Quick`, `Database`, `Indexer`, `ThumbnailCache`.

### QML UI (`src/qml/`)
- **Responsibility**: Consumer desktop UI with Dark / Light / Midnight Neon themes, smooth 60fps animations, Gallery grid with Together (AND/OR) filters, People cluster management (rename, merge, split), animated indexing bar, and full-screen photo preview with face bounding boxes and clickable source path.
- **Key files**: `Main.qml`, `Theme.qml`, `I18n.qml`, `GalleryView.qml`, `PeopleView.qml`, `PhotoPreviewOverlay.qml`.

## Data Flow

### Scan -> Index (Stage 1)
1. User selects root folder via native dialog (`QFileDialog::getExistingDirectory`).
2. `Indexer` recursively enumerates supported files (`QDirIterator`, read-only).
3. Each file is compared against `photos` table by `path`, `mtime`, and `file_size`. Unchanged files are skipped.
4. New/modified files have dimensions, EXIF date, and a 256px thumbnail extracted and stored in app data dir; DB rows are committed in crash-safe transactions.
5. Files present in DB under the root folder that no longer exist on disk are marked `missing = 1`.

### Face Detection (Stage 2)
1. `Indexer` queries photos with `face_scanned = 0` and `missing = 0`.
2. `ImageLoader` loads the image (or RAF embedded JPEG preview).
3. `FaceEngine` runs SCRFD (`det_10g.onnx`) -> bounding boxes + 5 landmarks + quality score.
4. For each face, Umeyama alignment warps to 112x112 -> ArcFace r50 (`w600k_r50.onnx`) -> 512-dim L2-normalized float32 BLOB.
5. Face crop thumbnail is saved to `<app_data>/faces/<face_id>.jpg`; face rows and `photos.face_scanned = 1, has_faces = ...` are committed in a transaction.

### Clustering
1. `ClusterEngine` loads all unclustered faces above the minimum quality threshold.
2. Faces close to an existing named person's mean centroid (`1 - cos <= eps`) are assigned to that person.
3. Remaining faces are clustered via cosine DBSCAN (`eps = 0.35`, `min_samples = 5`).
4. Each cluster creates a `persons` row (`name = NULL`, displayed as `Person #N`) with its highest-quality face as `representative_face_id`. Noise and low-quality faces stay `person_id = NULL` ("Unknown").

### Gallery Filter
1. User selects 0, 1, or N people, mode (`AND` / `OR`), bucket (`All`, `Unknown`, `No Faces`), and sort (`date`, `filename`, `size`).
2. `Database::query_photos(filter)` executes an indexed SQLite query (`<= 500 ms`).
3. `PhotoModel` updates and `GalleryView` renders thumbnails via `image://photo/thumb/<id>`.

## Threading Model
- **UI Thread (Main)**: QML rendering, `AppController`, `PhotoModel`, `PersonModel`, `FaceModel`, short read/write SQLite queries on the main DB connection.
- **Indexer Worker Thread (`QThread`)**: Runs Stage 1 and Stage 2 sequentially using its own named SQLite connection (WAL mode allows concurrent reads from the UI thread without blocking). Supports cooperative pause (`QWaitCondition`) and cancel (`std::atomic<bool>`).
- **Qt Image Provider Thread Pool**: `PhotoImageProvider` uses `ForceAsynchronousImageLoading` to decode thumbnails/previews off the UI thread.

## Error Handling Strategy
- Corrupt images or RAF files without embedded JPEG previews are logged and skipped without crashing; UI shows a "Preview unavailable" placeholder.
- Missing files or disconnected removable drives are flagged in UI without deleting DB records.
- Missing ONNX model files surface a clear banner with instructions to run `scripts/download_models.sh` (or `.ps1`) while still allowing Stage 1 browsing.
- All DB mutations use transactions and return structured success/error states.

## Model Artifacts
- Source: `https://github.com/deepinsight/insightface/releases/download/v0.7/buffalo_l.zip`
- Required files in `models/buffalo_l/`:
  - `det_10g.onnx` (SCRFD 10G face detector)
  - `w600k_r50.onnx` (ArcFace ResNet50 embedder)
- Download via `scripts/download_models.sh` (Linux) or `scripts/download_models.ps1` (Windows).

## Build & Run
```bash
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
./build/FaceOrganizerApp
```
