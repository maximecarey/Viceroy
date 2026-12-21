# Changelog

All notable changes to Viceroy are documented in this file.

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [0.9.5] - 2026-12-21

### Added
- Added `macos-15-intel` (`x86_64`) runner to the `.github/workflows/release.yml` macOS matrix so releases build both Apple Silicon (`arm64`) and Intel (`x86_64`) macOS app bundles.

## [0.9.4] - 2026-12-21

### Fixed
- Removed invalid `$<COMPILE_LANGUAGE:CXX>` `filesystem` link library rule in `src/viceroy/CMakeLists.txt` that broke Windows/MSVC CMake generation.
- Fixed Windows MSVC `CVT1100` duplicate manifest resource error by passing `viceroy.manifest` directly to `target_sources` on MSVC instead of embedding a second `RT_MANIFEST` in `viceroy.rc`.
- Resolved MSVC `/W4` narrowing conversion (`C4244`/`C4267`), local shadowing (`C4456`), nameless-struct (`C4201`), and CRT deprecation (`C4996`) warnings across `colonize` and `viceroy`.
- Added missing standard library headers for GCC 13 and MSVC builds (`<cstring>` in `ColonyScreen.cpp`, `<limits>` in `MovementSystem.cpp`, `<array>` in `ClassicNativeController.cpp`, and `<filesystem>` in `src/viewer/src/main.cpp`).
- Resolved GCC 13 compiler warnings and tightened cargo-hold bounds checks across `HallOfFame.cpp`, `GameScreenDialogs.cpp`, `Colony.cpp`, `ColonizopediaScreen.cpp`, `ColonyScreen.cpp`, and `ColonyMiddleSectionWidget.cpp`.
- Updated `scripts/build-appimage.sh` to populate top-level `AppDir/.DirIcon`, provide the `appdata.xml` AppStream alias, and use `LINUXDEPLOY_OUTPUT_VERSION` instead of deprecated `VERSION`.

## [0.9.3] - 2026-12-16

### Added
- Windows release builds use the official prebuilt SDL2 / SDL2_mixer packages (SHA-256 pinned) instead of compiling dependencies with vcpkg. Note: the official SDL2_mixer Windows build has no FluidSynth, so custom SoundFonts are not supported in the prebuilt Windows release (it uses the Windows built-in MIDI synthesizer); they are still honored on Linux and macOS, and on Windows when building from source against an SDL2_mixer with FluidSynth.

### Changed
- Updated documentation and metadata files in regards to the project's copyright.

## [0.9.2] - 2026-12-16

### Added
- GitHub Actions release workflow (`.github/workflows/release.yml`) building a Linux AppImage (Viceroy only), a self-contained macOS `Viceroy.app` (zipped), and a Windows x64 ZIP bundle on every version tag, then publishing them with SHA-256 checksums to a GitHub Release.
- Windows release builds use the official prebuilt SDL2 / SDL2_mixer packages (SHA-256 pinned) instead of compiling dependencies with vcpkg. Note: the official SDL2_mixer Windows build has no FluidSynth, so custom SoundFonts are not supported in the prebuilt Windows release (it uses the Windows built-in MIDI synthesizer); they are still honored on Linux and macOS, and on Windows when building from source against an SDL2_mixer with FluidSynth.
- `scripts/build-appimage.sh` for building the Viceroy Linux AppImage locally (bundles shared libraries via `linuxdeploy` plus their Debian copyright files).
- Original application icons (`SVG`, `PNG`, `ICO`, `ICNS`) and platform metadata for macOS (`Info.plist`), Windows (`viceroy.rc` / `viewer.rc` / High-DPI manifest), and Linux (`.desktop` and AppStream `.metainfo.xml`).
- Release packaging pipeline (`package_release` CMake target + `VICEROY_BUNDLE_RUNTIME_DEPS`) bundling required runtime shared libraries and third-party license texts alongside stripped Release binaries.
- Release helper (`scripts/release.sh`) and tag validation hook (`scripts/hooks/pre-push`) to keep `cmake/GitVersion.cmake` and `CHANGELOG.md` synchronized on releases.
- GNU General Public License v3 (`LICENSE`) for clean-room distribution.
- First-launch SDL2 asset setup prompt (`AssetSetup` / `AssetSetupPrompt`) allowing players to type, paste, browse, or drag-and-drop an existing Colonization installation folder and optionally copy required DOS files into Viceroy's shared user assets directory.
- Reusable cross-platform native OS file and directory picker helper (`NativeFileDialog`) wired into both the first-launch setup prompt and in-game `@type=dir` / `@type=file` configuration dialogs (`...` button and `Ctrl/Cmd+O`).
- CMake installation targets for `viceroy`, `viewer`, built-in `extensions/` (`*.EXT`), and `LICENSE` / `README.md`, plus CPack metadata and `GNUInstallDirs` support.

### Changed
- Removed bundled repo-local `assets/` directory assumptions and personal filesystem paths across code, tests, build files, and documentation; asset resolution now uses `ClientConfig::resolveAssetsPath()` (`--assets`, `VICEROY_ASSETS_PATH`, user `viceroy.cfg`, and shared user data directory).
- Updated `VICEROY_PATHS` and `VICEROY_AUDIO` dialog options in `extensions/GAME.TXT.EXT` to declarative `@type=dir` and `@type=file` fields with SoundFont `.sf2` filtering.

### Removed
- Removed repo-local `copy_assets` build/install rules and non-essential map preview image from `docs/`.

## [0.9.1] - 2026-12-15

### Fixed
- Fixed gameplay playthrough bugs across Sections 1–8 and hardened codebase across three review passes with updated engine documentation.

## [0.9.0] - 2026-12-10

### Added
- Epics 13–14: multi-scale display scaling, windowed sub-screens, `*.EXT` data/UI overlay framework, Viceroy Options (`OptionRegistry` + `ClientConfig`), and native `.VSV` user save format.

## [0.8.1] - 2026-12-07

### Fixed
- Code and documentation audit fixes, data-driven policy cleanup, and compiler warning elimination.

## [0.8.0] - 2026-12-04

### Added
- Completed Epic 12 for 1:1 MS-DOS gameplay parity.

## [0.7.1] - 2026-12-03

### Fixed
- Fixed MS-DOS `.SAV` unit/colony flags, Layer 2 owners, and tile chains.

## [0.7.0] - 2026-12-03

### Added
- Modular map generator, native tribe placement, and authentic Turn-0 setup.

## [0.6.0] - 2026-12-01

### Added
- Epic 8 AI engines, DOS save parity, dynamic maps, and new-game expeditions.

## [0.5.0] - 2026-11-23

### Fixed
- Proper end-of-turn handling and turn progression fixes.

## [0.4.0] - 2026-11-20

### Added
- Water color cycling and additional bug fixes.

## [0.3.0] - 2026-11-17

### Changed
- Version bump to 0.3.0.

## [0.2.0] - 2026-11-09

### Changed
- Initial tagged milestone 0.2.0.
