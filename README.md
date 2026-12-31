# Viceroy

> [!IMPORTANT]
> **Fork branch: `fix/mesa-scale-mode` — Mesa/OpenGL crash fix.**
> This branch carries a single targeted patch submitted upstream as [maximecarey/Viceroy#41](https://github.com/maximecarey/Viceroy/pull/41):
>
> - Fixes a reproducible SIGSEGV in `MapViewportWidget::renderImpl` on Mesa + OpenGL (AMD / RADV, Mesa 26.x; reproduced on Steam Deck SteamOS 3 and Ubuntu 26.04) that hits shortly after the 1492 Royal Audience when the overworld starts rendering.
> - Root cause: `SDL_SetTextureScaleMode` was being called every frame on an `SDL_TEXTUREACCESS_TARGET` texture; Mesa's `GL_SetTextureScaleMode` dereferences `texture->driverdata` which is NULL on repeat invocations.
> - Fix: cache the last-applied scale mode in the widget and only re-issue the call when the user's `scaling_filter` setting actually changes; reset the cache whenever the texture itself is (re)created. ~12 LoC, no behaviour change on non-Mesa backends.
> - Workaround without the patch: run with `SDL_RENDER_DRIVER=software`.

**Viceroy** is a modern, portable C++23 reimplementation of the classic 1994 turn-based strategy game **Sid Meier's Colonization**, originally created by Brian Reynolds and Sid Meier, and published by MicroProse.

The project aims to faithfully preserve and modernize the original DOS game experience on contemporary operating systems (Linux, Windows, macOS) with native high-resolution presentation, cross-platform audio mixing, polyphonic General MIDI soundtrack playback, and comprehensive asset parsing tools.

Contributions are welcomed and encouraged! Feel free to open issues or PRs, I'd be happy to review them. This is a solo project, so your help is much appreciated.

> [!NOTE]
> **Implementation Methodology & Disclaimer**
> Viceroy is a re-implementation, but is **not** a clean-room project. Game logic, mechanics, formulas, and internal data structures are analyzed and extracted from decompiled original DOS binaries using AI-assisted reverse engineering. This approach ensures faithful behavioral parity with Brian Reynolds' original design while building an entirely new, readable, and portable C++23 codebase. No proprietary machine code or copyrighted game assets are hosted in or distributed with this repository.

AI has been leveraged extensivly to assist in this project. You may find discutable or questionnable decisions throughout the codebase. Any comments or PRs with respect to those decisions are welcome and encouraged! AI is a tool, and like any tool, it is only as good as the user operating it. Given that I have created this project all by myself, AI usage has allowed to create this project at a pace that would have been impossible otherwise.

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
- **Unlimited Named `.VSV` Saves & Separated User Saves Folder:** Classic `COLONY00.SAV`–`COLONY09.SAV` slots remain in your configured Colonization game directory untouched and byte-exact for MS-DOS compatibility, while Viceroy `.VSV` saves (unlimited named saves with overwrite confirmation, `Delete`/`Backspace` deletion, `[VSV]`/`[AUTO]` tags, and rotating `AUTOSAVE_01..NN.VSV` + `AUTOSAVE_DECADE.VSV`) live strictly in your platform user saves directory:
  - **macOS:** `~/Library/Application Support/Viceroy/saves`
  - **Windows:** `%APPDATA%\Viceroy\saves`
  - **Linux:** `$XDG_DATA_HOME/viceroy/saves` or `~/.local/share/viceroy/saves`
  Any campaign with non-vanilla gameplay options or counts/dimensions beyond classic limits automatically routes manual saves and autosaves to `.VSV`.
- **Non-Destructive `*.EXT` Asset Overlays:** Built-in [`extensions/`](extensions/README.md) overlays (`@OVERRIDE` / `@INHERIT` and `@id=` bindings) and user `--ext=<dir>` layers customize menus, dialogs, and text tables cleanly without modifying original `.TXT` assets.

---

## Acquiring Game Assets

Viceroy is an engine reimplementation and does **not** include copyrighted original game assets (graphics, sound files, text scripts, or data tables).

To run the game, you need a copy of the original MS-DOS version of *Sid Meier's Colonization* (for example, from GOG.com or Steam).

On first launch (when no assets directory is configured yet), **Viceroy** opens a setup prompt where you can type, paste, browse, or drag-and-drop your Colonization folder (including GOG/Steam parent folders containing a `COLONIZE` subfolder), with an option (enabled by default) to copy all required game files (`.SS`, `.PIK`, `.FF`, `.PAL`, `.MP`, `.MOV`, `.TXT`, `.DAT`, `.BIN`, `.COL`, plus optional `.SAV`, `.SF2`, and `.EXT`) into Viceroy's shared user assets folder—or reference your existing installation folder directly in `viceroy.cfg`.

Viceroy resolves the Colonization assets directory in the following order of precedence:

1. **CLI flag:** `--assets=/path/to/colonization` (or as a positional argument).
2. **Environment variable:** `export VICEROY_ASSETS_PATH="/path/to/colonization"`.
3. **User profile configuration (`viceroy.cfg`):** `[paths] assets_path` (also editable in-game via **Game -> Viceroy Options -> Paths & Assets**):
   - **macOS:** `~/Library/Application Support/Viceroy/viceroy.cfg`
   - **Windows:** `%APPDATA%\Viceroy\viceroy.cfg`
   - **Linux:** `$XDG_CONFIG_HOME/viceroy/viceroy.cfg` or `~/.config/viceroy/viceroy.cfg`
4. **Default shared user assets folder** (looked up automatically when populated):
   - **macOS:** `~/Library/Application Support/Viceroy/assets`
   - **Windows:** `%APPDATA%\Viceroy\assets`
   - **Linux:** `$XDG_DATA_HOME/viceroy/assets` or `~/.local/share/viceroy/assets`

---

## Quick Start: Build & Run

Ensure you have CMake 3.20+, a C++23 compiler, and SDL2 / SDL2_mixer installed.

```bash
# 1. Configure and build Release binaries
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j

# 2. Run the game (prompts on first launch to locate or copy your Colonization files)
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
If no `--assets` directory is specified on the CLI, `viceroy` checks `VICEROY_ASSETS_PATH`, `[paths] assets_path` in `viceroy.cfg`, and finally the default shared user assets folder (opening the first-run setup prompt if none is valid). Supported flags:
- `--native` / `--1x` / `--320x200`, `--2x` (default), `--3x`: Initial window scale (overriding saved `viceroy.cfg` window dimensions for the session).
- `--assets=<dir>` or positional path: Override the Colonization DOS assets directory.
- `--saves=<dir>`: Override the `.VSV` user saves directory (also configurable via `VICEROY_SAVES_PATH` or `Game -> Viceroy Options -> Paths & Assets`).
- `--ext=<dir>`: Load an additional `*.EXT` overlay directory (repeatable; later flags win).
- `--config=<path>`: Override the `viceroy.cfg` path (also via `VICEROY_CONFIG_PATH`).

### Asset Viewer Tool (Viewer)

The `viewer` tool allows inspecting any original Colonization asset file directly (resolving filenames via `--assets <dir>`, `VICEROY_ASSETS_PATH`, or `[paths] assets_path` in `viceroy.cfg`):

```bash
# View graphic files
./build/bin/viewer CURSOR.SS
./build/bin/viewer COLONY.PIK

# View font files
./build/bin/viewer FONT.FF

# View palette files
./build/bin/viewer VICEROY.PAL

# View digital sound effects and test PCM playback
./build/bin/viewer COLDIG.BIN

# Browse soundtrack tunes, play polyphonic MIDI, and export .mid files
./build/bin/viewer GSOUND.COL

# View map files or saved games
./build/bin/viewer AMER2.MP
./build/bin/viewer COLONY00.SAV

# View animations
./build/bin/viewer OPENING.TXT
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
3. **Via Configured Assets Directory:**
   Drop any General MIDI compatible `.sf2` soundfont named `soundfont.sf2` directly into your configured Colonization game directory (`assets_path`):
   ```bash
   cp /path/to/SC-55.sf2 /path/to/colonization/soundfont.sf2
   ```

When present, the engine automatically loads the SoundFont and routes playback through `SDL2_mixer` (FluidSynth).

> **Windows note:** the prebuilt Windows release bundles the official `SDL2_mixer`, which has no FluidSynth support, so **custom SoundFonts are not supported in the Windows release for now** — music plays through the built-in Windows GS Wavetable Synth and the `Use Custom SoundFont` option, `VICEROY_SOUNDFONT`, and `soundfont.sf2` are accepted but have no audible effect. To use a custom SoundFont on Windows, build Viceroy from source against an `SDL2_mixer` build that includes FluidSynth (for example vcpkg's `sdl2-mixer[fluidsynth]`). The Linux AppImage and macOS app release builds support custom SoundFonts. On Windows you can still try changing the instruments system-wide: install a virtual MIDI synthesizer that loads `.sf2` files (such as CoolSoft VirtualMIDISynth) and set it as the default Windows MIDI output, or use the SoundFont loader in your sound card's control panel if it has one (older Creative cards did). This relies on Windows' standard MIDI output and has not been verified with Viceroy.

---

## Future improvements

This project is only begining! Many new functionalities and features are planned for the future, including:

- Map size selection in the custom world creation process with world size up to 4096x4096!
- Custom AI personalities
- Custom map generators
- Hot seat multiplayer
- Networked multiplayer
- Support for high resolution assets
- Support for external music tracks (mods)
- Improved animations system
- Adding Portugal as a selectable nation
- And much more!

Feel free to reach out and contribute!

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
| 🔄 **[New Game Flow Plan](docs/workflows.md)** | State machine and component architecture for the multi-phase New Game setup wizard. |
| 🪟 **[Display Scaling & Zoom Roadmap](docs/display-scaling-and-zoom-roadmap.md)** | Post-1.0 specification for centralized UI scale, smooth zoom, and windowed sub-screens. |
| 🧩 **[Asset & Save Extension Roadmap](docs/asset-and-save-extension-roadmap.md)** | Post-1.0 specification for `*.EXT` asset overlays, `.SAV` extensions, and large maps. |

For a complete overview and categorized index, see the **[Documentation Index](docs/README.md)**.

---

## Licensing

The Viceroy Project is published under standard GPL v3. See [LICENSE](LICENSE). You are free to fork, use or redistribute this project. However, you must credit the original authors, MicroProse and include the license text. I strongly encourage you to open pull requests to this project to share your improvements with the community. Limiting forks will help ensure this project thrives and grows as a community effort.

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

I have no intention to pursue any kind of commercial usage of this project. I am also not affiliated with MicroProse. As such, I consider this project to be an homage to the original game and its creators, and constitutes fair use. If you are a representative of MicroProse, or any other company that owns the rights to this game, and believe that this project violates your rights, please contact me directly. I will otherwise dispute any takedown notice that could be filed against this project.

## Copyrights

This project is copyrighted to Maxime Carey, 2026. All other copyrights belong to their respective owners.