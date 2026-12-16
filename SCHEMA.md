# Database Schema

## Version 1 (Initial PRD Specification)

```sql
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
    embedding BLOB NOT NULL,
    person_id INTEGER REFERENCES persons(id),
    quality REAL
);

CREATE TABLE persons (
    id INTEGER PRIMARY KEY,
    name TEXT,
    representative_face_id INTEGER REFERENCES faces(id),
    created_at TEXT
);
```

## Version 2 (Two-Stage Indexing, Edge Cases & Performance Indexes)

Migration from Version 1:

```sql
CREATE TABLE IF NOT EXISTS meta (
    key TEXT PRIMARY KEY,
    value TEXT
);

ALTER TABLE photos ADD COLUMN face_scanned BOOLEAN DEFAULT 0;
ALTER TABLE photos ADD COLUMN missing BOOLEAN DEFAULT 0;
ALTER TABLE photos ADD COLUMN preview_unavailable BOOLEAN DEFAULT 0;

CREATE INDEX IF NOT EXISTS idx_photos_folder ON photos(folder);
CREATE INDEX IF NOT EXISTS idx_photos_taken_at ON photos(taken_at);
CREATE INDEX IF NOT EXISTS idx_photos_face_scanned ON photos(face_scanned);
CREATE INDEX IF NOT EXISTS idx_faces_photo_id ON faces(photo_id);
CREATE INDEX IF NOT EXISTS idx_faces_person_id ON faces(person_id);
```
