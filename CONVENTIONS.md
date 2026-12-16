# Conventions

## Code Style
- C++17
- 4 spaces indentation
- snake_case for functions and variables
- PascalCase for classes
- UPPER_CASE for constants
- Headers in include/, sources in src/

## Commit Format
Conventional Commits:
  <type>(<scope>): <summary>
Types: feat, fix, docs, refactor, perf, test, chore, style

## Build
cmake -S . -B build -G Ninja
cmake --build build

## Branching
- main: always buildable
- feat/<name>: new features
- fix/<name>: bug fixes
- docs/<name>: documentation
- chore/<name>: tooling/config