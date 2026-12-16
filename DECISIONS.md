# Decisions

## D-001: Use Qt 6 QML for UI
Date: 2026-12-16
Status: Accepted
Context: Need rich animations and cross-platform consumer UI.
Decision: Qt 6 + QML (Qt Quick).
Consequences: C++ backend, QML frontend. Larger binary than ImGui.
Animations built-in. Cross-platform Linux/Windows.

## D-002: Use InsightFace ArcFace r50 for face recognition
Date: 2026-12-16
Status: Accepted
Context: Need high accuracy for clustering thousands of faces.
Decision: InsightFace buffalo_l (SCRFD detector + ArcFace r50) via ONNX Runtime.
Consequences: ~340 MB models. CPU inference 30-60 min for 10k photos.
Best accuracy available for lightweight models.

## D-003: Use LibRaw for RAF preview
Date: 2026-12-16
Status: Accepted
Context: Fujifilm RAF files have embedded JPEG preview.
Decision: Extract embedded JPEG via LibRaw, no full RAW decode.
Consequences: Fast, low RAM. No full RAW editing capability (out of scope).

## D-004: Use SQLite for index
Date: 2026-12-16
Status: Accepted
Context: Need portable, single-file, backup-friendly database.
Decision: SQLite single file in app data directory.
Consequences: Easy backup. No server. Brute-force cosine for vector search.

## D-005: CPU default, GPU optional
Date: 2026-12-16
Status: Accepted
Context: Ryzen 5 6600H iGPU (Radeon 660M) has unreliable ROCm support.
Decision: Default ONNX Runtime CPU execution provider. Optional GPU
detection with CPU fallback.
Consequences: Slower indexing but reliable. No GPU blocker.

## D-006: Two-stage indexing
Date: 2026-12-16
Status: Accepted
Context: 87 GB scan would block UI if single-stage.
Decision: Stage 1 thumbnails (fast), Stage 2 face detection (background).
Consequences: User can browse gallery while faces process.

## D-007: Manual merge/split for clusters
Date: 2026-12-16
Status: Accepted
Context: Auto-clustering (DBSCAN) is assistive, not perfect.
Decision: Auto-cluster + manual merge/split UI.
Consequences: User has full control. No silent errors.

## D-008: Read-only source folder
Date: 2026-12-16
Status: Accepted
Context: User's photos are irreplaceable.
Decision: Source folder opened read-only. All writes to app data dir.
Consequences: No risk of data loss. Hard constraint, never violated.

## D-009: Use Qt6::Sql (QSQLITE) for SQLite access
Date: 2026-12-16
Status: Accepted
Context: System `libsqlite3-dev` pkg-config is not installed by default on minimal Linux setups, whereas `Qt6::Sql` with `libqsqlite.so` is bundled with Qt 6 and works identically on Linux and Windows.
Decision: Use `Qt6::Sql` (`QSQLITE` driver) with WAL journal mode and per-thread named connections.
Consequences: Zero extra C dependency to build/link on Linux or Windows; clean Qt types (`QByteArray` for 2048-byte embedding BLOBs).

## D-010: Use QFileDialog via Qt6::Widgets for native folder picker
Date: 2026-12-16
Status: Accepted
Context: `qml6-module-qtquick-dialogs` is not installed in the base Qt 6.4 package list in PRD 11.5, while `Qt6::Widgets` (`QFileDialog`) is part of `qt6-base-dev` and provides native GTK/KDE/Windows dialogs.
Decision: Use `QApplication` and `QFileDialog::getExistingDirectory()` invoked from `AppController`.
Consequences: Reliable native folder picker without extra QML dialog module dependencies.

## D-011: O(N)-memory on-the-fly cosine DBSCAN
Date: 2026-12-16
Status: Accepted
Context: Materializing an N x N float32 similarity matrix for >50k faces consumes >10 GB RAM (edge case E-05).
Decision: Compute L2-normalized dot products row-by-row on demand during DBSCAN region queries.
Consequences: Memory usage stays O(N) (~2 KB per face) even at 100k+ faces; inner 512-float dot product auto-vectorizes cleanly with `-O2`.

## D-012: Extend photos table with face_scanned, missing, and preview_unavailable flags
Date: 2026-12-16
Status: Accepted
Context: Two-stage indexing (D-006) needs to distinguish photos scanned in Stage 1 from those processed in Stage 2, and edge cases E-01/E-02 require tracking missing files and unavailable RAF previews.
Decision: Add `face_scanned BOOLEAN DEFAULT 0`, `missing BOOLEAN DEFAULT 0`, and `preview_unavailable BOOLEAN DEFAULT 0` columns to `photos`, plus a `meta` key-value table and indexes in Schema Version 2.
Consequences: Crash-safe resume between Stage 1 and Stage 2, fast queries, and clear UI states for missing/unreadable files.
