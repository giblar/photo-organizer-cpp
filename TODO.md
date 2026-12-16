# TODO

- [x] Initial docs, CMake setup, and QML skeleton
- [x] Create model download scripts (`scripts/download_models.sh`, `scripts/download_models.ps1`)
- [x] Implement `AppPaths` and `Database` (SQLite schema v2, CRUD, filter queries, merge/split)
- [x] Implement `ImageLoader`, `ThumbnailCache` (LRU), and `PhotoImageProvider` (JPEG/PNG/RAF)
- [x] Implement `FaceEngine` (ONNX Runtime SCRFD + ArcFace r50) and `ClusterEngine` (cosine DBSCAN)
- [x] Implement two-stage `Indexer` with pause/resume/cancel
- [x] Implement `PhotoModel`, `PersonModel`, `FaceModel`, and `AppController`
- [x] Build QML UI (Gallery, People, Preview, Together AND/OR filter, 3 themes, EN/ID toggle)
- [x] Add unit & integration tests and verify clean build + passing tests
- [x] Update `PROGRESS.md` and push to remote
- [ ] Run end-to-end benchmark on real JPEG + Fujifilm RAF collection
- [ ] Verify Windows MSVC + CMake build and packaging
