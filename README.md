# Viceroy

**Viceroy** is a modern, portable, clean-room C++17 reimplementation of the classic 1994 turn-based strategy game **Sid Meier's Colonization**, originally created by Brian Reynolds and Sid Meier, and published by MicroProse.

The project aims to faithfully preserve and modernize the original DOS game experience on contemporary operating systems (Linux, Windows, macOS) with native high-resolution presentation, cross-platform audio mixing, polyphonic General MIDI soundtrack playback, and comprehensive asset parsing tools.

---

## Table of Contents

- [Project Architecture](#project-architecture)
- [System Requirements & Dependencies](#system-requirements--dependencies)
- [Acquiring Game Assets](#acquiring-game-assets)
- [Building the Project](#building-the-project)
  - [CMake Build Options](#cmake-build-options)
  - [Running Unit Tests](#running-unit-tests)
- [Usage & Configurable Options](#usage--configurable-options)
  - [Running the Game (Viceroy)](#running-the-game-viceroy)
  - [Asset Viewer Tool (Viewer)](#asset-viewer-tool-viewer)
  - [Audio & SoundFont (.sf2) Customization](#audio--soundfont-sf2-customization)
- [Licensing](#licensing)
- [Acknowledgements & Legal](#acknowledgements--legal)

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
  - **Text Parsers** (`GAME.TXT`, `LABELS.TXT`)
  - **Digitized Sound Effects** (`COLDIG.BIN`) with WAV export support
  - **General MIDI Soundtrack** (`GSOUND.COL`) bytecode sequence parser and Standard MIDI File (`SMF` Type 1) generator
- **`viceroy` (`src/viceroy`)**: The main game client executable. Provides screen management (Cinematics, Main Menu, Game Viewport, Europe, Woodcuts, King Audience, Declaration of Independence), turn logic, and audio mixing.
- **`viewer` (`src/viewer`)**: Standalone tool to inspect, browse, and export original sprites, fonts, full-screen pictures, world maps, savegames, digital sound effects, and musical tracks.

---

## System Requirements & Dependencies

- **C++ Compiler**: A modern C++17 compliant compiler:
  - Clang 10+ (macOS Xcode Command Line Tools or Linux)
  - GCC 9+ (Linux / MinGW)
  - MSVC 2019+ (Windows)
- **Build System**: CMake 3.16 or newer
- **External Libraries**:
  - **SDL2** (>= 2.0.10): Windowing, input handling, and 2D hardware-accelerated rendering.
  - **SDL2_mixer** (>= 2.0.4): Multi-channel audio mixing and MIDI streaming.
  - **PkgConfig**: Recommended on Linux and macOS for library discovery.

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

## Acquiring Game Assets

Viceroy is an engine reimplementation and does **not** include copyrighted original game assets (graphics, sound files, text scripts, or data tables).

To run the game, you need the original DOS game data files. Copy all files from your installed copy of *Sid Meier's Colonization* (e.g. from GOG.com or Steam) into the `assets/` directory at the project root:

```bash
mkdir -p assets
cp /path/to/original/colonization/* assets/
```

Required asset files include:
- `VICEROY.PAL` (Color palette)
- `TERRAIN.SS`, `PHYS0.SS` (Map terrain and unit sprite sheets)
- `GAME.TXT`, `LABELS.TXT` (Game text, dialogs, and labels)
- `COLDIG.BIN` (Digitized sound effects)
- `GSOUND.COL` (Soundtrack sequences and audio driver data)
- `OPENING.MOV`, `CLOSING.MOV`, `WOODCUT.MOV` (Cinematic animations)

---

## Building the Project

Use standard CMake commands to configure and compile the project:

```bash
# 1. Create build directory and configure
cmake -B build -DCMAKE_BUILD_TYPE=Release

# 2. Compile all targets
cmake --build build -j$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)
```

Compiled executables are located in `build/bin/`:
- `build/bin/viceroy` (Main game)
- `build/bin/viewer` (Asset inspection tool)
- `build/bin/colonize_tests` (Test suite)
- `build/bin/font_inspector`, `build/bin/check_font`, etc. (Diagnostic tools)

### CMake Build Options

Configure specific components by passing options to `cmake -B build`:

| Option | Default | Description |
| :--- | :--- | :--- |
| `CMAKE_BUILD_TYPE` | `Release` | Build mode (`Debug`, `Release`, `RelWithDebInfo`). |
| `BUILD_VICEROY` | `ON` | Build the main game client executable (`viceroy`). |
| `BUILD_VIEWER` | `ON` | Build the standalone asset inspection tool (`viewer`). |
| `BUILD_TOOLS` | `ON` | Build diagnostic utilities in `tools/`. |
| `BUILD_TESTS` | `ON` | Build automated test suite (`colonize_tests`). |
| `ENABLE_SANITIZERS`| `OFF` | Enable AddressSanitizer and UndefinedBehaviorSanitizer (`-fsanitize=address,undefined`). |

Example enabling sanitizers in debug mode:
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug -DENABLE_SANITIZERS=ON
cmake --build build
```

### Running Unit Tests

Run the built-in test suite to verify binary parsers, audio decoders, and screen managers:

```bash
./build/bin/colonize_tests
```

---

## Usage & Configurable Options

### Running the Game (Viceroy)

```bash
./build/bin/viceroy [optional_path_to_assets]
```
If omitted, `viceroy` looks for assets in `./assets/` by default.

### Asset Viewer Tool (Viewer)

The `viewer` tool allows inspecting any original Colonization asset file directly:

```bash
# View digital sound effects and test PCM playback
./build/bin/viewer assets/COLDIG.BIN

# Browse soundtrack tunes, play polyphonic MIDI, and export .mid files
./build/bin/viewer assets/GSOUND.COL

# View map files or saved games
./build/bin/viewer assets/COLONIZE.MP
./build/bin/viewer assets/COLONY00.SAV

# View animations and pictures
./build/bin/viewer assets/OPENING.TXT
./build/bin/viewer assets/NAMES.PIK
```

**Soundtrack Viewer Shortcuts:**
- `[Space]`: Play / Stop selected music track
- `[Up]` / `[Down]` or `[Left]` / `[Right]`: Select track
- `[E]`: Export current track to a Standard MIDI file (`.mid`)
- `[A]`: Export all 37 tracks to `./midi_export/`
- `[Q]` / `[Esc]`: Exit

### Audio & SoundFont (.sf2) Customization

Viceroy features a cross-platform audio engine powered by `SDL2_mixer` and `libcolonize`:
- **Digitized Sound Effects (`COLDIG.BIN`)**: 35 original PCM sound effects are dynamically resampled and mixed in stereo across 16 software channels.
- **Soundtrack (`GSOUND.COL`)**: Converts Ken Lagace's multi-voice bytecode score into Standard MIDI (`SMF` Type 1) in real-time.
  - **Windows**: Natively uses Microsoft MMSYSTEM GS Wavetable Synth (zero configuration).
  - **macOS**: Natively uses Apple AudioToolbox with the built-in Roland Sound Canvas GS bank (zero configuration).
  - **Linux**: Uses system soundfonts (e.g. `fluid-soundfont-gm` or `/usr/share/sounds/sf2/default-GM.sf2`).

#### Custom SoundFont (.sf2) Override

You can override the MIDI instrument timbre to simulate vintage sound cards (such as Sound Blaster 16 OPL3 FM synthesis, Roland Sound Canvas SC-55, or Gravis UltraSound):

1. **Via Environment Variable:**
   ```bash
   export VICEROY_SOUNDFONT="/path/to/OPL-3_FM_128M.sf2"
   ./build/bin/viceroy
   ```
2. **Via Assets Directory:**
   Drop any General MIDI compatible `.sf2` soundfont named `soundfont.sf2` directly into your `assets/` directory:
   ```bash
   cp /path/to/SC-55.sf2 assets/soundfont.sf2
   ```

When present, the engine automatically loads the SoundFont and routes playback through `SDL2_mixer` (FluidSynth).

---

## Licensing

The codebase for this project is currently under active development. License attribution is being finalized and will be updated here.

**Important Note**: This repository contains strictly clean-room reimplementation code, tools, and documentation. No copyrighted game code, binary graphics, text strings, audio recordings, or assets belonging to MicroProse or Take-Two Interactive are hosted in or distributed with this repository.

---

## Acknowledgements & Legal

### Tribute to Original Authors

This project is created out of deep appreciation and passion for the legendary strategy game designed by:
- **Brian Reynolds** — Lead Designer & Lead Programmer
- **Sid Meier** — Co-Designer
- **Ken Lagace** — Composer & Sound Effects Designer
- **MicroProse Software, Inc.** (1994)

Their groundbreaking game design, rich historical atmosphere, and unforgettable soundtrack continue to inspire gamers and developers decades later.

### Commercial Purchase & Legal Notice

*Sid Meier's Colonization* is a commercial product protected by international copyright laws. **It is NOT abandonware.** 

To play this game using Viceroy, you must legally purchase and own a copy of the original DOS game to obtain the required data files. You can purchase digital copies of the game legally from the following platforms:

- 🛒 **[Sid Meier's Colonization on GOG.com](https://www.gog.com/en/game/sid_meiers_colonization)** (DRM-free digital release)
- 🛒 **[Sid Meier's Colonization on Steam](https://store.steampowered.com/app/32760/Sid_Meiers_Colonization/)** (Steam digital release)

*All trademarks, service marks, and trade names (including "MicroProse", "Sid Meier's Colonization", and related titles) are the property of their respective owners.*
