# Architecture

## Overview
FaceOrganizer: read-only photo organizer with face clustering.
Qt 6 QML UI, C++ backend, ONNX Runtime for face detection/embedding,
SQLite for index, LibRaw for RAF preview.

## Folder Layout
- src/            C++ sources and QML files
- include/        C++ headers
- models/         ONNX models (not committed)
- scripts/        Download/setup scripts
- docs/           Additional docs
- third_party/    ONNX Runtime, LibRaw (not committed)

## Modules
(empty — fill as modules are added)

## Data Flow
(empty — fill as implemented)

## Threading Model
(empty — fill as implemented)

## Error Handling Strategy
(empty — fill as implemented)

## Build & Run
cmake -S . -B build -G Ninja
cmake --build build
./build/FaceOrganizer