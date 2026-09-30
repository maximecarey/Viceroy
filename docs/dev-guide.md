# Viceroy Development Guide

This guide covers everything needed to build, configure, test, and develop **Viceroy**.

---

## Table of Contents

- [Project Architecture](#project-architecture)
  - [Directory Structure](#directory-structure)
  - [Key Libraries and Binaries](#key-libraries-and-binaries)
- [System Requirements & Dependencies](#system-requirements--dependencies)
  - [Compiler Requirements](#compiler-requirements)
  - [Installing Dependencies](#installing-dependencies)
- [Building the Project](#building-the-project)
  - [Standard Build](#standard-build)
  - [CMake Build Options](#cmake-build-options)
  - [Sanitizer Builds (ASan / UBSan)](#sanitizer-builds-asan--ubsan)
- [Running Unit Tests](#running-unit-tests)
  - [Running Tests Directly](#running-tests-directly)
  - [Running via CTest](#running-via-ctest)
  - [Test Suite Coverage](#test-suite-coverage)
- [Diagnostic Tools](#diagnostic-tools)
- [Related Documentation](#related-documentation)

---

## Project Architecture

The codebase is organized into modular components:

```
Viceroy/
├── src/
│   ├── colonize/       # libcolonize: Standalone C++17 parser library for DOS asset formats
│   ├── sdlutil/        # SDL2 helper utilities, 256-color LUT texture conversion pipeline
│   ├── viceroy/        # Main game client executable:
│   │   ├── widgets/    # UI widgets & map viewport (MapViewportWidget, Camera, Roads, Blending)
│   │   ├── rendering/  # Renderers, animation compositor, TextCache, and drawing helpers
│   │   ├── managers/   # AssetManager, FontManager, and SoundManager (SFX & MIDI mixer)
│   │   ├── game/       # Runtime GameState, actions, and SaveGameLoader
│   │   └── screens/    # Screen stack (MainMenu, GameScreen, Europe, Woodcuts, Cinematics)
│   └── viewer/         # Interactive SDL2 inspection viewer using Strategy Pattern:
│       └── strategies/ # Dedicated strategy viewers (Map, Sprite, Picture, Font, Animation, Audio)
├── tools/              # Diagnostic utilities (font inspectors, sprite diff tools, color checkers)
├── tests/              # Test suite (parsers, memory safety, screen lifecycle, audio verification)
├── assets/             # Original DOS game data files (not distributed with this repository)
└── docs/               # Technical references (sound effects, music tracks, architecture notes)
```

### Key Libraries and Binaries

- **`libcolonize` (`src/colonize`)**: Independent static library with zero external runtime dependencies. Handles reading and decoding:
  - **MadsPack containers** (`.PIK`, `.SS`, `.FF`, `.MOV`, `.MP`, `.SAV`)
  - **Color Palettes** (`.PAL` VGA 256-color palettes)
  - **Run-Length Encoding (RLE)** and **FAB decompression**
  - **Text Parsers** (`GAME.TXT`, `LABELS.TXT`, `NAMES.TXT`)
  - **Digitized Sound Effects** (`COLDIG.BIN`) with WAV export support
  - **General MIDI Soundtrack** (`GSOUND.COL`) bytecode sequence parser and Standard MIDI File (`SMF` Type 1) generator
- **`sdlutil` (`src/sdlutil`)**: Shared utility library bridging `libcolonize` data models with SDL2:
  - Surface creation and 256-color palette Look-Up Table (LUT) conversion
  - SDL texture streaming and software blitting helpers
- **`viceroy` (`src/viceroy`)**: The main game client executable. Provides screen management (Cinematics, Main Menu, Game Viewport, Europe, Woodcuts, King Audience, Declaration of Independence), turn logic, and audio mixing.
- **`viewer` (`src/viewer`)**: Standalone tool to inspect, browse, and export original sprites, fonts, full-screen pictures, world maps, savegames, digital sound effects, and musical tracks.
- **`tools` (`tools/`)**: Diagnostic and verification utilities for development inspection.

---

## System Requirements & Dependencies

### Compiler Requirements

A modern C++17 compliant compiler is required:
- **Clang 10+** (macOS Xcode Command Line Tools or Linux)
- **GCC 9+** (Linux / MinGW)
- **MSVC 2019+** (Windows)
- **CMake**: Version 3.16 or newer

### External Libraries

- **SDL2** (>= 2.0.10): Windowing, input handling, and 2D hardware-accelerated rendering.
- **SDL2_mixer** (>= 2.0.4): Multi-channel audio mixing and MIDI streaming.
- **PkgConfig**: Recommended on Linux and macOS for automated library discovery.

### Installing Dependencies

#### macOS (via Homebrew)

```bash
brew install cmake sdl2 sdl2_mixer pkg-config
```

#### Ubuntu / Debian / Linux Mint

```bash
sudo apt update
sudo apt install -y cmake build-essential libsdl2-dev libsdl2-mixer-dev pkg-config
```

#### Fedora / RHEL

```bash
sudo dnf install -y cmake gcc-c++ SDL2-devel SDL2_mixer-devel pkgconf-pkg-config
```

#### Windows (via vcpkg)

```cmd
vcpkg install sdl2:x64-windows sdl2-mixer:x64-windows
```

---

## Building the Project

### Standard Build

Use standard CMake commands to configure and compile the project:

```bash
# 1. Create build directory and configure
cmake -B build -DCMAKE_BUILD_TYPE=Release

# 2. Compile all targets using available CPU cores
cmake --build build -j$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)
```

Compiled executables are placed in `build/bin/`:
- `build/bin/viceroy` — Main game client
- `build/bin/viewer` — Asset inspection and export tool
- `build/bin/colonize_tests` — Automated unit test suite
- `build/bin/font_inspector`, `build/bin/check_font`, etc. — Diagnostic tools

### CMake Build Options

Configure specific targets or features by passing flags to `cmake -B build`:

| Option | Default | Description |
| :--- | :--- | :--- |
| `CMAKE_BUILD_TYPE` | `Release` | Build mode (`Debug`, `Release`, `RelWithDebInfo`). |
| `BUILD_VICEROY` | `ON` | Build the main game client executable (`viceroy`). |
| `BUILD_VIEWER` | `ON` | Build the standalone asset inspection tool (`viewer`). |
| `BUILD_TOOLS` | `ON` | Build diagnostic utilities in `tools/`. |
| `BUILD_TESTS` | `ON` | Build the automated test suite (`colonize_tests`). |
| `ENABLE_SANITIZERS`| `OFF` | Enable AddressSanitizer and UndefinedBehaviorSanitizer (`-fsanitize=address,undefined`). |

### Sanitizer Builds (ASan / UBSan)

To detect memory corruption, buffer overflows, leaks, and undefined behavior during development:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug -DENABLE_SANITIZERS=ON
cmake --build build
```

---

## Running Unit Tests

### Running Tests Directly

Run the `colonize_tests` binary from the repository root:

```bash
./build/bin/colonize_tests
```

### Running via CTest

Alternatively, execute the suite via CMake's test driver:

```bash
ctest --test-dir build --output-on-failure
```

### Test Suite Coverage

The test suite in `tests/` covers:
- **`test_parsers.cpp`**: MadsPack archive unpacking, FAB decompression, RLE sprite decoding, font parsing, palette parsing, and `GSOUND.COL` / `COLDIG.BIN` audio drivers.
- **`test_save_game_loader.cpp`**: Verification of `COLONY*.SAV` binary layout, colony state restoration, unit rosters, map tile unpacking, and UI screen lifecycle tests.

---

## Diagnostic Tools

When `BUILD_TOOLS=ON` is enabled, several diagnostic tools are compiled into `build/bin/`:
- **`font_inspector`**: Inspects `.FF` bitmap font glyph metrics, baseline alignment, and kerning.
- **`check_font`**: Quick CLI validation of font dimensions and character set ranges.

---

## Related Documentation

For deeper details on individual subsystems, see:
- [Architecture Overview](architecture-overview.md) — Subsystem relationships and runtime flow
- [Codebase Inconsistencies](codebase-inconsistencies.md) — Technical debt and architectural tensions
- [Game State Documentation](game-state.md) — Runtime state and save game structure
- [Terrain Rendering Spec](terrain-rendering-spec.md) — Map viewer tile composition and bitmask autotiling
- [GSOUND Driver Architecture](gsound-driver-architecture.md) — MIDI sequence driver bytecode spec
