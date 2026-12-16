# Database Schema

## Version 1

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