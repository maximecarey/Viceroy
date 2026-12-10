# Viceroy

**Viceroy** is a modern, portable C++23 reimplementation of the classic 1994 turn-based strategy game **Sid Meier's Colonization**, originally created by Brian Reynolds and Sid Meier, and published by MicroProse.

The project aims to faithfully preserve and modernize the original DOS game experience on contemporary operating systems (Linux, Windows, macOS) with native high-resolution presentation, cross-platform audio mixing, polyphonic General MIDI soundtrack playback, and comprehensive asset parsing tools.

> [!NOTE]
> **Implementation Methodology & Disclaimer**
> Viceroy is a re-implementation, but is **not** a clean-room project. Game logic, mechanics, formulas, and internal data structures are analyzed and extracted from decompiled original DOS binaries using AI-assisted reverse engineering. This approach ensures faithful behavioral parity with Brian Reynolds' original design while building an entirely new, readable, and portable C++23 codebase. No proprietary machine code or copyrighted game assets are hosted in or distributed with this repository.

---

## Table of Contents

- [Extended Features (Beyond Classic DOS)](#extended-features-beyond-classic-dos)
- [Acquiring Game Assets](#acquiring-game-assets)
- [Quick Start: Build & Run](#quick-start-build--run)
- [Usage & Configurable Options](#usage--configurable-options)
  - [Running the Game (Viceroy)](#running-the-game-viceroy)
  - [Asset Viewer Tool (Viewer)](#asset-viewer-tool-viewer)
  - [Audio & SoundFont (.sf2) Customization](#audio--soundfont-sf2-customization)
- [Documentation](#documentation)
- [Licensing](#licensing)
- [Acknowledgements & Legal](#acknowledgements--legal)

---


## Extended Features (Beyond Classic DOS)

In addition to full 1:1 gameplay parity with the 1994 MS-DOS release, Viceroy includes optional quality-of-life and engine extensions accessible non-destructively in game:

- **Modern Display, Ultra-Wide Overworld & Floating Sub-Screens:** Supports arbitrary resizable windows and ultra-wide resolutions with aspect-preserving rendering, independent `UI Scale` (`Auto` or `1x`–`4x`), borderless fullscreen, `Square` vs. `4:3 CRT` pixel aspect modes, `Nearest` / `Linear` filtering, VSync, and floating palette-framed windowed Adviser / Colony / Europe sub-screens (`Windowed Adviser/Colony Screens`).
- **Smooth Camera & Controls:** Optional aspect-corrected smooth mouse-wheel zooming (`0x`–`3x`), zoom-modulated map edge scrolling (`Off` / `Fullscreen Only` / `Always` at `3` / `6` / `12` tiles/s), configurable unit movement animation speed (`Classic` / `Fast` / `Instant`), and opening cinematic skip.
- **In-Game `Game -> Viceroy Options` Hub:** Five live-updating settings panels (`Display & Scaling`, `Controls & Camera`, `Audio & SoundFont`, `Gameplay & Engine Caps`, `Paths & Assets`) persisted locally in your platform user config file (`viceroy.cfg`):
  - **macOS:** `~/Library/Application Support/Viceroy/viceroy.cfg`
  - **Windows:** `%APPDATA%\Viceroy\viceroy.cfg`
  - **Linux:** `$XDG_CONFIG_HOME/viceroy/viceroy.cfg` or `~/.config/viceroy/viceroy.cfg`
- **Optional Expanded Gameplay Rules:** Per-campaign toggles in `Gameplay & Engine Caps` let you uncap `Enforce Classic Limits (300/100)` (expanding limits up to `16,384` units and `4,096` colonies) or enable `Allow Naval River Navigation`.
- **Unlimited Named `.VSV` Saves & Separated User Saves Folder:** Classic `COLONY00.SAV`–`COLONY09.SAV` slots remain in `assets/` untouched and byte-exact for MS-DOS compatibility, while Viceroy `.VSV` saves (unlimited named saves with overwrite confirmation, `Delete`/`Backspace` deletion, `[VSV]`/`[AUTO]` tags, and rotating `AUTOSAVE_01..NN.VSV` + `AUTOSAVE_DECADE.VSV`) live strictly in your platform user saves directory:
  - **macOS:** `~/Library/Application Support/Viceroy/saves`
  - **Windows:** `%APPDATA%\Viceroy\saves`
  - **Linux:** `$XDG_DATA_HOME/viceroy/saves` or `~/.local/share/viceroy/saves`
  Any campaign with non-vanilla gameplay options or counts/dimensions beyond classic limits automatically routes manual saves and autosaves to `.VSV`.
- **Non-Destructive `*.EXT` Asset Overlays:** Built-in [`extensions/`](extensions/README.md) overlays (`@OVERRIDE` / `@INHERIT` and `@id=` bindings) and user `--ext=<dir>` layers customize menus, dialogs, and text tables cleanly without modifying original `.TXT` assets.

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
- `GAME.TXT`, `LABELS.TXT`, `NAMES.TXT`, `MENU.TXT`, `PEDIA.TXT`, `COLONY.TXT`, `TRIBE.TXT` (Game text, dialogs, tables, and rules)
- `COLDIG.BIN` (Digitized sound effects)
- `GSOUND.COL` (Soundtrack sequences and audio driver data)
- `OPENING.TXT`, `CLOSING.TXT`, `WOODCUT.TXT` (Cinematic scripts paired with `.SS` sprite sheets)

---

## Quick Start: Build & Run

Ensure you have CMake 3.20+, a C++23 compiler, and SDL2 / SDL2_mixer installed.

```bash
# 1. Configure and build Release binaries
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j

# 2. Run the game (with original assets placed in ./assets/)
./build/bin/viceroy
```

> [!TIP]
> For complete dependency installation commands (macOS, Ubuntu, Fedora, Windows), full directory architecture, CMake build options, sanitizer flags, and test suite details, see the **[Development Guide](docs/dev-guide.md)**.

---

## Usage & Configurable Options

### Running the Game (Viceroy)

```bash
./build/bin/viceroy [--native|--1x|--320x200|--2x|--3x] [--assets=<dir>] [--saves=<dir>] [--ext=<dir>] [--config=<path>] [optional_path_to_assets]
```
If no assets directory is specified, `viceroy` uses `[paths] assets_path` from `viceroy.cfg` or `./assets/` by default. Supported flags:
- `--native` / `--1x` / `--320x200`, `--2x` (default), `--3x`: Initial window scale (overriding saved `viceroy.cfg` window dimensions for the session).
- `--assets=<dir>` or positional path: Override the Colonization DOS assets directory.
- `--saves=<dir>`: Override the `.VSV` user saves directory (also configurable via `VICEROY_SAVES_PATH` or `Game -> Viceroy Options -> Paths & Assets`).
- `--ext=<dir>`: Load an additional `*.EXT` overlay directory (repeatable; later flags win).
- `--config=<path>`: Override the `viceroy.cfg` path (also via `VICEROY_CONFIG_PATH`).

### Asset Viewer Tool (Viewer)

The `viewer` tool allows inspecting any original Colonization asset file directly:

```bash
# View digital sound effects and test PCM playback
./build/bin/viewer assets/COLDIG.BIN

# Browse soundtrack tunes, play polyphonic MIDI, and export .mid files
./build/bin/viewer assets/GSOUND.COL

# View map files or saved games
./build/bin/viewer assets/AMER2.MP
./build/bin/viewer assets/COLONY00.SAV

# View animations and pictures
./build/bin/viewer assets/OPENING.TXT
./build/bin/viewer assets/OPENMENU.PIK
```

**Soundtrack Viewer Shortcuts:**
- `[Space]`: Play / Stop selected music track
- `[Up]` / `[Down]` or `[Left]` / `[Right]`: Select track
- `[E]`: Export current track to a Standard MIDI file (`.mid`)
- `[A]`: Export all 38 tracks to `./midi_export/`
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

1. **Via In-Game Options (`Game -> Viceroy Options -> Audio & SoundFont Options`):**
   Enable `Use Custom SoundFont` and enter the `.sf2` file path directly (saved in `viceroy.cfg` and applied live without restarting).
2. **Via Environment Variable:**
   ```bash
   export VICEROY_SOUNDFONT="/path/to/OPL-3_FM_128M.sf2"
   ./build/bin/viceroy
   ```
3. **Via Assets Directory:**
   Drop any General MIDI compatible `.sf2` soundfont named `soundfont.sf2` directly into your `assets/` directory:
   ```bash
   cp /path/to/SC-55.sf2 assets/soundfont.sf2
   ```

When present, the engine automatically loads the SoundFont and routes playback through `SDL2_mixer` (FluidSynth).

---

## Documentation

Comprehensive technical documentation, architectural specifications, and reverse-engineering notes are located in the [`docs/`](docs/) directory:

| Document | Topic |
| :--- | :--- |
| 📚 **[Documentation Index](docs/index.md)** | Top-level index of architectural principles and technical documentation. |
| 📖 **[Development Guide](docs/dev-guide.md)** | System requirements, CMake options, build instructions, and unit tests. |
| 🏛️ **[Architecture Overview](docs/architecture-overview.md)** | Subsystem boundaries, module dependency graphs, and runtime execution flows. |
| 🗺️ **[Gameplay Mechanics Roadmap](docs/gameplay-mechanics-epics-stories.md)** | Epics 1–14 completed (v1.0 parity, display/windowing, extension & `.VSV` framework); Epic 15 Post-1.0 in progress. |
| 🤖 **[AI Engines Specification](docs/ai-engines-specification.md)** | MS-DOS `OVL12`–`OVL16` AI algorithms, dialogs, and modular `Viceroy::AI` engines. |
| 📐 **[Game Formulas & Engine Rules](docs/game-formulas.md)** | Mathematical formulas, production yields, combat mechanics, and AI rules. |
| 💾 **[Game State Architecture](docs/game-state.md)** | Runtime `GameState` models and binary save file layouts. |
| 📜 **[Game Data Reference](docs/game-data-reference.md)** | Unit attributes, terrain types, professions, and Founding Fathers reference. |
| 🎵 **[GSOUND Driver Architecture](docs/gsound-driver-architecture.md)** | Technical reference for Ken Lagace's MIDI bytecode audio driver. |
| 🎼 **[Music Tracks Reference](docs/music-tracks-reference.md)** | Track catalog and indices for all 38 original musical pieces. |
| 🔊 **[Sound Effects Reference](docs/sound-effects-reference.md)** | PCM digitized audio format and sound effect ID catalog. |
| 🖼️ **[Terrain Rendering Specification](docs/terrain-rendering-spec.md)** | 16-state bitmask autotiling, shoreline transitions, and blending rules. |
| 🎨 **[PHYS0 Sprites Reference](docs/PHYS0-sprites.md)** | Terrain feature and resource sprite indices in `PHYS0.SS`. |
| 🔍 **[VICEROY.EXE Disassembly Notes](docs/viceroy-disassembly-notes.md)** | 16-bit DOS disassembly notes and decompiled routine references. |
| ⚠️ **[Codebase Inconsistencies](docs/codebase-inconsistencies.md)** | Known architectural tensions and technical debt audit. |
| 🔄 **[New Game Flow Plan](docs/workflows.md)** | State machine and component architecture for the multi-phase New Game setup wizard. |
| 🪟 **[Display Scaling & Zoom Roadmap](docs/display-scaling-and-zoom-roadmap.md)** | Post-1.0 specification for centralized UI scale, smooth zoom, and windowed sub-screens. |
| 🧩 **[Asset & Save Extension Roadmap](docs/asset-and-save-extension-roadmap.md)** | Post-1.0 specification for `*.EXT` asset overlays, `.SAV` extensions, and large maps. |

For a complete overview and categorized index, see the **[Documentation Index](docs/README.md)**.

---

## Licensing

The codebase for this project is currently under active development. License attribution is being finalized and will be updated here.

**Important Note**: This repository contains newly authored reimplementation code, tools, and documentation. While game logic and data structures are extracted from decompilation analysis of the original binaries (assisted by AI), no copyrighted machine code, binary graphics, text strings, audio recordings, or assets belonging to MicroProse or Take-Two Interactive are hosted in or distributed with this repository.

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
