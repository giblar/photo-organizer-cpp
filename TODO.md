# TODO

- [x] Initial docs, CMake setup, and QML skeleton
- [ ] Create model download scripts (`scripts/download_models.sh`, `scripts/download_models.ps1`)
- [ ] Implement `AppPaths` and `Database` (SQLite schema v2, CRUD, filter queries, merge/split)
- [ ] Implement `ImageLoader`, `ThumbnailCache` (LRU), and `PhotoImageProvider` (JPEG/PNG/RAF)
- [ ] Implement `FaceEngine` (ONNX Runtime SCRFD + ArcFace r50) and `ClusterEngine` (cosine DBSCAN)
- [ ] Implement two-stage `Indexer` with pause/resume/cancel
- [ ] Implement `PhotoModel`, `PersonModel`, `FaceModel`, and `AppController`
- [ ] Build QML UI (Gallery, People, Preview, Together AND/OR filter, 3 themes, EN/ID toggle)
- [ ] Add unit & integration tests and verify clean build + passing tests
- [ ] Update `PROGRESS.md` and push to remote
