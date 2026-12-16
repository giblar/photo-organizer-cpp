================================================================================
PRD: FACE-CENTRIC PHOTO ORGANIZER (READ-ONLY)
================================================================================
Version: 1.3
Working Title: FaceOrganizer
Language: C++17/20
Platform: Linux (Zorin/Ubuntu priority), Windows
================================================================================


1. PRODUCT SUMMARY
--------------------------------------------------------------------------------
Desktop app that organizes personal photo folders by people's faces.
NEVER deletes, edits, renames, or moves original files. All index data
(SQLite DB, thumbnail cache) lives in the app data directory, separate from
the source folder.

Target user: Hobbyist photographer with thousands of photos (87 GB, mixed
JPEG + Fujifilm RAF) who struggles to find photos by person.

Core value: Scan once -> faces auto-clustered -> name people -> search
photos by person or combination of people. Click path -> open OS file
manager at source location.


2. HARD CONSTRAINTS (NON-NEGOTIABLE)
--------------------------------------------------------------------------------
C-01  Source folder is READ-ONLY. App must never write, delete, rename, or
      move any file in the source folder. No exceptions.
C-02  All app data (SQLite DB, thumbnails, config, logs) stored in app data
      directory:
        Linux:   ~/.local/share/photo-organizer/
        Windows: %APPDATA%/photo-organizer/
C-03  No cloud upload. No telemetry. No network calls.
C-04  No real-time face recognition. Batch indexing only.
C-05  No full RAW decoding. RAF handled via embedded JPEG preview only.
C-06  No photo editing (crop, filters, adjustments).
C-07  Cross-platform: Linux (Zorin priority) + Windows.


3. SCOPE
--------------------------------------------------------------------------------
IN SCOPE:
- Folder selection -> recursive scan (subfolders flattened into one collection)
- Face detection + embedding + automatic clustering
- Cluster naming (persons), merge/split clusters
- Gallery filtering: per person, multi-person (AND/OR), "Together" section
- Grid view + simple preview (no editing)
- Click path -> open native OS file manager at source folder
- Incremental indexing (skip unchanged files by mtime + size)
- Thumbnail cache in app data directory
- Themes + animations
- Fujifilm RAF via embedded JPEG preview

OUT OF SCOPE:
- Anything that modifies source files
- Cloud sync, sharing, upload
- Photo editing
- Full RAW decode
- Real-time face recognition
- Mobile app


4. USER FLOW
--------------------------------------------------------------------------------
1. Launch app -> select photo folder
2. Indexing (progress bar, pause/resume)
   Stage 1: scan files + generate thumbnails (fast)
   Stage 2: face detection + embedding (background, slower)
3. "People" page:
   - List face clusters (thumbnail + photo count)
   - Click cluster -> rename
   - Merge clusters (wrongly split) / split clusters (wrongly merged)
4. "Gallery" page:
   - Grid of all photos
   - Filter: select person -> photos containing that person
   - "Together" filter: select 2+ people -> toggle AND / OR
5. Click photo -> simple preview + source path
6. Click path -> open OS file manager at source folder


5. FUNCTIONAL REQUIREMENTS
--------------------------------------------------------------------------------
5.1 FOLDER SELECTION & SCANNING
F-01  User selects folder via native dialog                        [Must]
F-02  Recursive scan; subfolders flattened into one flat collection [Must]
F-03  Supported: JPEG, PNG, RAF (embedded JPEG), common formats    [Must]
F-04  Skip already-indexed files (mtime + size check)              [Must]
F-05  Progress bar + pause/resume                                  [Must]
F-06  Detect new/missing files on folder reopen                    [Should]

5.2 FACE DETECTION & CLUSTERING
F-10  InsightFace buffalo_l (SCRFD detector + ArcFace r50)         [Must]
F-11  512-dim embedding stored as BLOB in SQLite                   [Must]
F-12  Auto-cluster via DBSCAN (cosine, eps~0.35, min_samples~5)    [Must]
F-13  Unnamed clusters shown as "Person #N" with face thumbnail    [Must]
F-14  Rename cluster                                               [Must]
F-15  Merge two clusters                                           [Must]
F-16  Split cluster (select subset of faces -> new cluster)        [Must]
F-17  Unclustered faces (noise) -> "Unknown" bucket                [Must]
F-18  Photos with no faces -> "No Faces" bucket                    [Must]

5.3 GALLERY & FILTERING
F-20  Grid view of all photos (thumbnails)                         [Must]
F-21  Filter by single person                                      [Must]
F-22  Filter by multiple people: AND/OR toggle                     [Must]
F-23  "Together": select 2+ people -> photos containing them       [Must]
F-24  Sort: date (EXIF), filename, size                           [Must]
F-25  Search by person name                                        [Must]
F-26  Display source folder path in preview                        [Must]
F-27  Click path -> open OS file manager at source folder          [Must]

Together behavior:
- Select A and B -> AND mode -> photos containing A AND B
- Select A, B, C -> OR mode -> photos containing A OR B OR C
- Default: AND. UI toggle to switch.

5.4 PREVIEW
F-30  Simple preview: image fit to screen, no complex zoom/pan     [Must]
F-31  Basic metadata: date, dimensions, path                       [Must]
F-32  Show detected faces (box + name if named)                    [Should]
F-33  Navigate between photos (arrow keys)                         [Must]

5.5 THEMES & ANIMATIONS
F-40  Min 3 themes: Dark (default), Light, accent (Neon/Midnight)  [Must]
F-41  Fade transitions, hover zoom thumbnails, smooth scroll       [Must]
F-42  Animated progress ring/bar during indexing                   [Must]
F-43  Smooth transition when filter changes                        [Should]

5.6 DATABASE & CACHE
F-50  Single SQLite file in app data directory                     [Must]
F-51  Tables: photos, faces, persons                               [Must]
F-52  Thumbnail cache in app data directory (never source folder)  [Must]
F-53  Embeddings as BLOB; brute-force cosine search                [Must]


6. NON-FUNCTIONAL REQUIREMENTS
--------------------------------------------------------------------------------
NF-01  Cross-platform: Linux (Zorin priority), Windows             [Must]
NF-02  Never write to source folder                                [Must]
NF-03  Indexing 10k photos: <= 60 min (CPU, iGPU)                  [Target]
NF-04  App launch after indexing: <= 2 seconds                     [Target]
NF-05  Filter/search response: <= 500 ms                           [Target]
NF-06  Memory idle: <= 1 GB                                        [Target]
NF-07  UI 60 fps animations                                        [Target]


7. TECHNICAL DECISIONS
--------------------------------------------------------------------------------
Language             : C++17/20
GUI                  : Qt 6.4+ (QML / Qt Quick)
                       qt_standard_project_setup(REQUIRES 6.4)
Face detection       : InsightFace buffalo_l via ONNX Runtime 1.26.0
                       Detector: det_10g.onnx (SCRFD)
                       Embedder: w600k_r50.onnx (ArcFace r50)
Embedding            : ArcFace r50, 512-dim
Vector search        : Brute-force cosine (L2-normalized)
Database             : SQLite (SQLiteCpp or C API)
RAW preview          : LibRaw via system package (libraw-dev) +
                       pkg-config (libraw_r)
Image loading        : Qt Image (JPEG/PNG) + LibRaw (RAF thumb)
Build                : CMake + Ninja
Executable target    : FaceOrganizerApp
QML module URI       : FaceOrganizer
File manager launch  : Linux: xdg-open / dbus-send
                       Windows: explorer.exe /select,<path>

7.1 WHY QT QML (NOT DEAR IMGUI)
- Rich animations, polished consumer UI
- QML has built-in animation framework (PropertyAnimation, Behavior, Transition)
- Dear ImGui is for tools/debug panels, not consumer apps
- UI in QML, heavy logic (scanning, face detection) in C++
- Qt 6.4 minimum (available in Zorin/Ubuntu apt); no need for Qt 6.5+ yet

7.2 WHY INSIGHTFACE ARCFACE R50
- Accuracy: LFW 99.83%, IJB-C 96.18%
- ~43.6M params, input 112x112 -> fast inference
- Available as ONNX, runnable via ONNX Runtime C++ API
- ArcFace max cross-similarity 0.35 vs FaceNet 0.76 -> less false merges

7.3 WHY LIBRAW VIA SYSTEM PACKAGE
- LibRaw-cmake submodule is unmaintained and fragile (needs LIBRAW_PATH,
  fails on version header extraction)
- System package libraw-dev + pkg-config (libraw_r) is stable and simple
- Fujifilm RAF stores embedded JPEG preview; LibRaw extracts it without
  full RAW decode
- Avoids decoding 87 GB RAW -> saves time and RAM

7.4 GPU ACCELERATION (REALISTIC)
- Ryzen 5 6600H iGPU: Radeon 660M (RDNA2, gfx1035)
- ONNX Runtime GPU on AMD Linux requires ROCm + MIGraphX; not all RDNA2
  iGPUs supported
- Default: CPU execution provider. 6C/12T Zen 3+ handles ArcFace r50 fine.
- Optional: detect ROCm -> try GPU, fallback CPU. Never a blocker.

7.5 TWO-STAGE INDEXING
- Stage 1: scan files + generate thumbnails (fast, ~5 min for 87 GB)
- Stage 2: face detection + embedding (background, slower)
- User can browse gallery while Stage 2 runs

7.6 EXECUTABLE TARGET VS QML MODULE URI
- Executable target: FaceOrganizerApp
- QML module URI: FaceOrganizer
- Reason: qt_add_qml_module creates a directory named after the URI in
  the build tree; if the executable target has the same name, the linker
  fails with "cannot open output file FaceOrganizer: Is a directory"
- Rule: target_* commands must appear AFTER qt_add_executable


8. DATABASE SCHEMA (SQLITE)
--------------------------------------------------------------------------------
CREATE TABLE photos (
    id INTEGER PRIMARY KEY,
    path TEXT UNIQUE NOT NULL,
    filename TEXT NOT NULL,
    folder TEXT NOT NULL,
    file_size INTEGER,
    mtime INTEGER,
    width INTEGER,
    height INTEGER,
    taken_at TEXT,
    indexed_at TEXT,
    has_faces BOOLEAN DEFAULT 0
);

CREATE TABLE faces (
    id INTEGER PRIMARY KEY,
    photo_id INTEGER REFERENCES photos(id),
    bbox_x INTEGER, bbox_y INTEGER, bbox_w INTEGER, bbox_h INTEGER,
    embedding BLOB NOT NULL,  -- 512 float32 = 2048 bytes
    person_id INTEGER REFERENCES persons(id),
    quality REAL
);

CREATE TABLE persons (
    id INTEGER PRIMARY KEY,
    name TEXT,
    representative_face_id INTEGER REFERENCES faces(id),
    created_at TEXT
);

Clustering note: query all embeddings, compute cosine similarity matrix,
run DBSCAN. 10k faces = 10k x 10k float32 matrix = 400 MB (fine in 16 GB
RAM). 50k+ faces -> optimize with FAISS or batch clustering.


9. EDGE CASES & FAILURE MODES
--------------------------------------------------------------------------------
E-01  RAF file has no embedded JPEG preview
      -> show placeholder, mark "preview unavailable", keep path usable

E-02  File moved/renamed by user after indexing
      -> detect mtime/size mismatch, mark "file missing" in UI, offer rescan

E-03  Corrupt image file
      -> skip thumbnail, log error, do not crash

E-04  Source folder on removable drive, disconnected
      -> show "drive offline" state, keep DB intact, allow reconnect

E-05  Very large photo collection (> 50k faces)
      -> DBSCAN matrix too big; fallback to batch clustering or FAISS

E-06  Face detected but low quality (blurry, side profile)
      -> store embedding with quality score; exclude low-quality from
         clustering by default, show in "Unknown" bucket

E-07  Same person appears in many photos with different lighting/age
      -> DBSCAN may split; user merges manually via merge UI

E-08  Two different people look similar
      -> DBSCAN may merge; user splits manually via split UI

E-09  User selects folder with no photos
      -> show empty state, no crash

E-10  App crash during indexing
      -> DB is append-only per photo; resume from last completed photo

E-11  Thumbnail cache grows large
      -> configurable cache size limit; LRU eviction

E-12  Windows path with spaces / non-ASCII
      -> use wide-char APIs, test with Unicode paths


10. DATA INTEGRITY RULES
--------------------------------------------------------------------------------
D-01  Source folder is opened read-only. No write handles ever acquired.
D-02  All writes go to app data directory only.
D-03  DB writes wrapped in transactions; crash-safe.
D-04  Thumbnail cache keyed by file path + mtime + size (invalidate on change).
D-05  No file in source folder is ever opened with write permission.


11. PROJECT DOCUMENTATION REQUIREMENTS
--------------------------------------------------------------------------------
This project uses a set of living documents that MUST be created and kept
up to date by whoever works on the codebase (human or AI). These documents
are part of the deliverable, not optional.

11.1 REQUIRED FILES

  File                    | Purpose
  ------------------------|--------------------------------------------------
  PRD.md                  | This document. Source of truth for WHAT and WHY.
  ARCHITECTURE.md         | How the code is structured: modules, data flow,
                          | threading model, key classes, folder layout.
  DECISIONS.md            | Log of technical decisions and their rationale
                          | (ADR-style). One entry per decision.
  PROGRESS.md             | What is done, what is in progress, what is next.
                          | Updated after every work session.
  CONVENTIONS.md          | Code style, naming, commit format, build
                          | commands, branch strategy.
  SCHEMA.md               | Database schema + migration history. (May be
                          | merged into ARCHITECTURE.md if preferred.)
  TODO.md                 | Short-term task list. (May be merged into
                          | PROGRESS.md if preferred.)
  CHANGELOG.md            | Version history. Required once first release
                          | exists; optional before that.

11.2 WHEN TO UPDATE EACH FILE

  PRD.md           | Only when scope/constraints/requirements change.
                   | Version bump + changelog entry at top.
  ARCHITECTURE.md  | Whenever a new module, class, thread, or data flow
                   | is added or changed. Update before coding.
  DECISIONS.md     | Every time a non-trivial technical choice is made
                   | (library, algorithm, schema, trade-off). Append-only.
  PROGRESS.md      | After every work session. Must reflect current state
                   | accurately so the next session (human or AI) can
                   | resume without context loss.
  CONVENTIONS.md   | When a new convention is adopted. Rare.
  SCHEMA.md        | Every schema change. Include migration SQL.
  TODO.md          | Continuously. Keep it short (<= 20 items).
  CHANGELOG.md     | Every release. Group by Added/Changed/Fixed/Removed.

11.3 FORMAT REQUIREMENTS

  DECISIONS.md entry format:
    ## D-<NN>: <short title>
    Date: YYYY-MM-DD
    Status: Proposed | Accepted | Superseded by D-<NN>
    Context: <why this came up>
    Decision: <what was chosen>
    Consequences: <what follows, positive and negative>

  PROGRESS.md structure:
    # Progress
    Last updated: YYYY-MM-DD
    ## Done
    - <item> (date)
    ## In Progress
    - <item> (started date, current state)
    ## Next
    - <item> (priority)
    ## Blocked
    - <item> (blocker description)
    ## Known Issues
    - <issue> (severity)

  ARCHITECTURE.md structure:
    # Architecture
    ## Overview
    ## Folder Layout
    ## Modules
      ### <module name>
      - Responsibility
      - Key classes / functions
      - Dependencies
    ## Data Flow
      ### Scan -> Index
      ### Face Detection
      ### Clustering
      ### Gallery Filter
    ## Threading Model
    ## Error Handling Strategy
    ## Build & Run

11.4 RULES FOR AI CONTRIBUTORS

  - Before starting any task, READ: PRD.md, ARCHITECTURE.md, DECISIONS.md,
    PROGRESS.md, CONVENTIONS.md.
  - Before writing code, UPDATE ARCHITECTURE.md if the change affects
    structure. UPDATE DECISIONS.md if the change involves a choice.
  - After finishing a task, UPDATE PROGRESS.md. Add DECISIONS.md entries
    if any decisions were made. Add SCHEMA.md entries if schema changed.
  - Never contradict a decision in DECISIONS.md without first adding a
    new entry that supersedes it. Explain why.
  - Never violate a hard constraint in PRD.md section 2. If a task seems
    to require violating one, STOP and flag it in PROGRESS.md under
    "Blocked".
  - Keep documents short and factual. No marketing language. No progress
    cheerleading. Bullet points over paragraphs.
  - If a document does not exist yet, create it from the structure in
    11.3 before doing anything else.

11.5 INITIAL SETUP CHECKLIST (first session)

  SYSTEM PACKAGES (Linux / Zorin / Ubuntu):
  [ ] sudo apt install -y build-essential cmake ninja-build git pkg-config
  [ ] sudo apt install -y libgl1-mesa-dev libxkbcommon-x11-0 libxcb*-dev
  [ ] sudo apt install -y qt6-base-dev qt6-declarative-dev qt6-tools-dev \
                         qt6-tools-dev-tools
  [ ] sudo apt install -y qml6-module-qtquick \
                         qml6-module-qtquick-window \
                         qml6-module-qtquick-controls \
                         qml6-module-qtquick-templates \
                         qml6-module-qtquick-layouts \
                         qml6-module-qtqml-workerscript
  [ ] sudo apt install -y libraw-dev
  [ ] sudo apt install -y unzip curl

  PROJECT FILES:
  [ ] Create PRD.md (this document)
  [ ] Create ARCHITECTURE.md with initial folder layout and module list
  [ ] Create DECISIONS.md with D-001..D-00N for the decisions in section 7
  [ ] Create PROGRESS.md with current state (empty project)
  [ ] Create CONVENTIONS.md with style, naming, build commands
  [ ] Create SCHEMA.md with the schema from section 8
  [ ] Create TODO.md with first 5-10 tasks
  [ ] Create .gitignore (build/, cache/, *.db, third_party/, etc.)
  [ ] Initialize git repo, first commit: "chore: initial project docs"

  THIRD-PARTY (not committed):
  [ ] Download ONNX Runtime 1.26.0 Linux x64 -> third_party/onnxruntime/
  [ ] Download InsightFace buffalo_l -> models/buffalo_l/
      (extract: det_10g.onnx, w600k_r50.onnx)

  BUILD VERIFICATION:
  [ ] cmake -S . -B build -G Ninja
  [ ] cmake --build build
  [ ] ./build/FaceOrganizerApp -> empty QML window appears


12. GIT WORKFLOW (MANDATORY)
--------------------------------------------------------------------------------
All work MUST be committed and pushed regularly. The repository is the
single source of truth. Uncommitted work is considered lost work.

12.1 REPOSITORY

  - Remote: <set by user; e.g. GitHub/GitLab/Gitea>
  - Default branch: main
  - Feature branches: feat/<short-name>
  - Fix branches: fix/<short-name>
  - Docs branches: docs/<short-name>
  - Chore branches: chore/<short-name>

12.2 COMMIT FREQUENCY

  - Commit after every meaningful unit of work: a feature, a fix, a
    refactor, a doc update, a config change.
  - Do NOT batch multiple unrelated changes into one commit.
  - Do NOT go more than one work session without committing.
  - If a task takes multiple sessions, commit at the end of each session
    with a WIP message (see 12.4) and a note in PROGRESS.md.

12.3 COMMIT MESSAGE FORMAT (Conventional Commits)

  <type>(<scope>): <short summary>

  <optional body: what changed and why>

  <optional footer: BREAKING CHANGE, refs, etc.>

  Types:
    feat      new feature
    fix       bug fix
    docs      documentation only
    refactor  code change that neither fixes a bug nor adds a feature
    perf      performance improvement
    test      adding or fixing tests
    chore     build, tooling, config, dependencies
    style     formatting, no code change

  Examples:
    feat(scan): add recursive folder scanner with mtime check
    fix(cluster): prevent DBSCAN from merging low-quality faces
    docs(adr): add D-012 for CPU-default GPU-optional decision
    chore(deps): pin ONNX Runtime to 1.26.0

12.4 WIP COMMITS

  If work must be committed before it is complete (end of session,
  context switch, handoff to another AI):

    wip(<scope>): <what is half-done>

  Body MUST state:
    - What works so far
    - What is broken or missing
    - Next step

  WIP commits must be squashed or followed up before merging to main.

12.5 PUSH FREQUENCY

  - Push after every commit if working on a feature branch.
  - Push at least once per work session.
  - Never leave commits only local for more than one session.
  - If push fails (network, auth), note it in PROGRESS.md under "Blocked"
    and retry at next opportunity. Do not silently skip.

12.6 BRANCH & MERGE RULES

  - main is always buildable. Never commit broken code to main.
  - Work on feature branches. Merge to main only when:
      - Builds successfully on Linux and Windows (or at least Linux if
        Windows not yet set up)
      - No known regressions
      - PROGRESS.md and DECISIONS.md updated
  - Merge strategy: squash merge for feature branches (keeps main clean).
  - Delete feature branch after merge.
  - Tag releases: v0.1.0, v0.2.0, ... (semver).

12.7 WHAT MUST BE COMMITTED

  - All source code (src/, include/)
  - All docs (PRD.md, ARCHITECTURE.md, DECISIONS.md, PROGRESS.md,
    CONVENTIONS.md, SCHEMA.md, TODO.md, CHANGELOG.md)
  - Build files (CMakeLists.txt, cmake/)
  - Config templates (.env.example, config.example.toml)
  - Tests
  - .gitignore

12.8 WHAT MUST NOT BE COMMITTED

  - Build artifacts (build/, out/, *.o, *.exe, *.so, *.dll)
  - Local databases (*.db, *.sqlite)
  - Thumbnail cache (cache/)
  - ONNX model files (*.onnx) -- too large; download via script
  - ONNX Runtime binaries (third_party/onnxruntime/)
  - User-specific config (config.local.*)
  - IDE files (.vscode/, .idea/, *.user)
  - Secrets, tokens, credentials
  - Photos or any user data

12.9 .gitignore (minimum)

  build/
  out/
  cache/
  *.db
  *.sqlite
  *.o
  *.so
  *.dll
  *.exe
  *.onnx
  third_party/onnxruntime/
  .vscode/
  .idea/
  *.user
  config.local.*
  .env

12.10 MODEL DOWNLOAD SCRIPT

  ONNX models are not committed. Provide scripts/download_models.sh
  (Linux) and scripts/download_models.ps1 (Windows) that fetch
  InsightFace buffalo_l from the official source into models/buffalo_l/.

  Required files after extraction:
    models/buffalo_l/det_10g.onnx     (SCRFD face detector)
    models/buffalo_l/w600k_r50.onnx   (ArcFace r50 embedder)

  Source: https://github.com/deepinsight/insightface/releases/tag/v0.7
  File:   buffalo_l.zip

  Document exact URL and checksum in ARCHITECTURE.md.

12.11 COMMIT-PUSH CHECKLIST (for AI contributors, end of every session)

  [ ] All changed files are intentional (git status reviewed)
  [ ] No build artifacts, DBs, models, secrets staged
  [ ] Docs updated (PROGRESS.md at minimum; DECISIONS.md if decisions made;
      ARCHITECTURE.md if structure changed)
  [ ] Commit message follows Conventional Commits
  [ ] Commit created
  [ ] Push to remote succeeded
  [ ] If push failed: noted in PROGRESS.md under "Blocked"

12.12 RULES FOR AI CONTRIBUTORS (GIT-SPECIFIC)

  - Never force-push to main. Ever.
  - Never amend a commit that has been pushed.
  - Never commit directly to main for non-trivial changes. Use a branch.
  - Never skip hooks (--no-verify) unless explicitly instructed by user.
  - If a merge conflict occurs: STOP, resolve carefully, run build,
    update PROGRESS.md, then commit. Do not guess.
  - If unsure whether to commit: commit to a WIP branch and note it in
    PROGRESS.md. Better to over-commit on a branch than lose work.
  - Always pull/rebase before starting a new session on a branch.


13. DEFAULTS (DECIDED)
--------------------------------------------------------------------------------
- Together default mode: AND
- App name: FaceOrganizer (working title)
- Installer: portable binary + folder; optional .deb/.msi
- UI language: English default; Indonesian/English toggle in settings
- Thumbnail size: 256px default, configurable
- Cache location: app data directory


14. SUMMARY OF KEY DECISIONS
--------------------------------------------------------------------------------
1. Read-only source folder -- hard constraint, never violated
2. Qt 6.4+ QML for UI -- animations, cross-platform
3. InsightFace ArcFace r50 -- best accuracy for clustering
4. LibRaw via system package (libraw-dev) -- stable, no submodule issues
5. SQLite single file -- simple, portable, backup-friendly
6. Brute-force cosine -- sufficient for thousands of faces
7. CPU default, GPU optional -- iGPU ROCm not reliable
8. Two-stage indexing -- thumbnails fast, faces background
9. Manual merge/split -- auto-cluster is assistive, not final
10. Executable target FaceOrganizerApp, QML URI FaceOrganizer -- no name clash
11. Living documentation required -- PRD, ARCHITECTURE, DECISIONS,
    PROGRESS, CONVENTIONS, SCHEMA, TODO, CHANGELOG (section 11)
12. Commit and push regularly -- mandatory, Conventional Commits,
    feature branches, squash merge to main (section 12)


================================================================================
END OF PRD
================================================================================