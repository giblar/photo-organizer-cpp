# Progress
Last updated: 2026-12-16

## Done
- Project directory created at ~/programming/photo-organizer (2026-12-16)
- Git repo initialized and initial docs created (2026-12-16)
- ONNX Runtime 1.26.0 downloaded to third_party/onnxruntime (2026-12-16)
- buffalo_l models downloaded to models/buffalo_l (2026-12-16)
- Completed ARCHITECTURE.md, DECISIONS.md (D-001..D-012), SCHEMA.md (v2), TODO.md, and model download scripts (`scripts/download_models.sh`, `scripts/download_models.ps1`) (2026-12-16)
- Implemented `AppPaths` and `Database` (SQLite via Qt6::Sql WAL mode, schema v2, CRUD, Together AND/OR & bucket queries, rename/merge/split) (2026-12-16)
- Implemented `ImageLoader` (read-only Qt + LibRaw embedded JPEG preview for RAF), `ThumbnailCache` (SHA-256 keyed with LRU eviction), and async `PhotoImageProvider` (2026-12-16)
- Implemented `FaceEngine` (ONNX Runtime SCRFD `det_10g.onnx` + Umeyama 112x112 alignment + ArcFace `w600k_r50.onnx` 512-dim L2 embeddings) and `ClusterEngine` (O(N)-memory cosine DBSCAN) (2026-12-16)
- Implemented two-stage background `Indexer` with pause/resume/stop, mtime+size skip, missing file detection, and drive-offline handling (2026-12-16)
- Implemented `PhotoModel`, `PersonModel`, `FaceModel`, `AppController`, and QML UI (`main.qml`, `GalleryView.qml`, `PeopleView.qml`, `PhotoPreviewOverlay.qml`, `Theme.qml`, `I18n.qml`) with Dark/Light/Midnight Neon themes and EN/ID toggle (2026-12-16)
- Added `FaceOrganizerTests` (DB CRUD/filters, DBSCAN, read-only loader/cache, ONNX Runtime model inference); verified clean build, 6/6 tests passing, and clean offscreen QML startup (2026-12-16)

## In Progress
- (none)

## Next
- Manual end-to-end test on real mixed JPEG + Fujifilm RAF photo library (high)
- Windows CI / MSVC build verification and portable packaging (medium)
- Optional GPU execution provider detection with CPU fallback (low)

## Blocked
- (none)

## Known Issues
- (none)
