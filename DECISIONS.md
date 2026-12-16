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