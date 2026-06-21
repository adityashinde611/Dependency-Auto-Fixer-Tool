# DepFixer

A C++17 utility that automatically detects and fixes build failures caused by
missing libraries, headers, and misconfigured CMake dependencies.

## Features

- **Error parsing** — regex-based parser for GCC, Clang, MSVC, and ld error messages
- **Dependency database** — built-in knowledge of 15+ common libraries (OpenSSL, zlib, Boost, curl, SQLite, OpenCV, Eigen, protobuf, …)
- **Recursive resolver** — maps errors to concrete `FixAction`s with deduplication and priority sorting
- **Fix applicator** — patches `CMakeLists.txt` (adds `find_package`, `include_directories`, `link_libraries`) and optionally runs package manager installs
- **Rollback** — every file edit is snapshotted; a failed iteration rolls back all changes atomically
- **Structured logging** — timestamped file + console logging with per-level filtering and subscriber callbacks
- **Iterative loop** — retries the build up to N times, each iteration narrowing the error set

## Project structure

```
dep-fixer/
├── CMakeLists.txt
├── include/
│   └── dep_fixer/
│       ├── logger.hpp
│       ├── error_parser.hpp
│       ├── dependency_resolver.hpp
│       ├── fix_applicator.hpp
│       ├── build_runner.hpp
│       └── engine.hpp
├── src/
│   ├── logger.cpp
│   ├── error_parser.cpp
│   ├── dependency_resolver.cpp
│   ├── fix_applicator.cpp
│   ├── build_runner.cpp
│   ├── engine.cpp
│   └── main.cpp
├── tests/
│   ├── CMakeLists.txt
│   ├── test_error_parser.cpp
│   ├── test_dependency_resolver.cpp
│   ├── test_fix_applicator.cpp
│   └── test_engine_integration.cpp
└── scripts/
    └── build.sh
```

## Requirements

- CMake ≥ 3.16
- C++17 compiler (GCC 9+, Clang 10+)
- GTest (fetched automatically via FetchContent if not installed)

## Build

```bash
# Quick build (Release + tests)
./scripts/build.sh

# Debug build, no tests
BUILD_TYPE=Debug RUN_TESTS=0 ./scripts/build.sh

# Manual
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
ctest --test-dir build --output-on-failure
```

## Usage

```
./build/dep_fixer [OPTIONS] <project_root>

Options:
  -b, --build-dir <dir>     Build directory (default: <project_root>/build)
  -l, --log-file  <file>    Log output file (default: dep_fixer.log)
  -n, --iterations <N>      Maximum fix iterations (default: 5)
  -d, --dry-run             Plan fixes but do not apply them
  -v, --verbose             Enable debug logging
  --no-install              Skip package install actions
```

### Example

```bash
# Fix a project that fails to build due to missing OpenSSL / zlib headers
./build/dep_fixer --verbose /path/to/my/cmake/project

# Preview what would be done without touching anything
./build/dep_fixer --dry-run /path/to/my/cmake/project
```

## Architecture

```
main.cpp
   └── Engine (engine.hpp/.cpp)
         ├── BuildRunner   — runs cmake + make/ninja, captures output
         ├── ErrorParser   — regex-matches compiler/linker errors → BuildError[]
         ├── DependencyResolver
         │     └── DependencyDatabase  — built-in lib metadata
         │           resolves BuildError[] → FixPlan (sorted, deduped)
         └── FixApplicator — applies FixPlan to CMakeLists.txt / shell
               └── RollbackLog — snapshot-based undo
```

## Supported error patterns

| Pattern | ErrorKind |
|---|---|
| `fatal error: 'foo.h' file not found` | `MISSING_HEADER` |
| `cannot find -lfoo` | `MISSING_LIBRARY` |
| `library not found for -lfoo` (macOS) | `MISSING_LIBRARY` |
| `undefined reference to 'foo'` | `UNDEFINED_REFERENCE` |
| `Could not find a package configuration file provided by "Foo"` | `MISSING_PKG` |
| `Package 'foo' not found` (pkg-config) | `MISSING_PKG` |
| `LNK2019: unresolved external symbol` (MSVC) | `UNDEFINED_REFERENCE` |
