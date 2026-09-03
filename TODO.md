# Viceroy Codebase Improvement TODO

This document tracks identified bugs, memory safety issues, performance bottlenecks, architectural gaps, and cleanups across the Viceroy codebase.

---

## Priority 1: Critical Memory, Safety & Correctness Issues

- [x] **Fix Guaranteed Heap Memory Leak in `MadsPack`**
  - **Files:** `src/colonize/include/colonize/MadsPack.h`, `src/colonize/src/MadsPack.cpp`
  - **Issue:** `_items = new MadsPackEntry[_count];` is allocated on the heap in `MadsPack::initialize()`, but `MadsPack` has no destructor, copy/move constructor, or assignment operator (Rule of 0/3/5 violation). Every single `MadsPack` instance leaks heap memory.
  - **Action:** Replace `MadsPackEntry* _items;` with `std::vector<MadsPackEntry> _items;` and follow the Rule of Zero.

- [x] **Fix Buffer Over-read in `MadsPack::initialize`**
  - **File:** `src/colonize/src/MadsPack.cpp:42-53`
  - **Issue:** Header buffer size is hardcoded to `0xA0` (160 bytes = max 16 items). If `_count > 16`, reading `headerData[headerOffset + ...]` reads out of bounds.
  - **Action:** Dynamically size `headerData` to `_count * 10` bytes and ensure stream read length matches `_count * 10`.

- [x] **Fix Use-After-Free in Screen Transitions (`NewGameScreen` & `LoadGameScreen`)**
  - **Files:** `src/viceroy/src/screens/NewGameScreen.cpp:802-808`, `src/viceroy/src/screens/LoadGameScreen.cpp:147-151`, `src/viceroy/src/Screen.cpp:305-315`
  - **Issue:** Inside `NewGameScreen::handleEvent`, calling `_screenManager->replaceScreen(...)` pops `_screens.top()`, immediately deallocating `this` (`NewGameScreen`). Execution then resumes inside `handleEvent` on a dangling pointer before returning `ScreenResult::Continue`. Same defect in `LoadGameScreen::loadSelectedSlot`.
  - **Action:** Defer screen destruction to `ScreenManager` update/event pump (or return a `ScreenResult::ReplaceScreen` / pending replacement action to `ScreenManager`).

- [x] **Fix Out-of-Bounds Parsing Risks in `RleDecoder`**
  - **File:** `src/colonize/src/RleDecoder.cpp:56, 81-82`
  - **Issue:** For `CMD_SPECIAL` (0xFD) and `CMD_RUN` (0xFE), `inPos < endPos` is checked at the loop head, but multiple consecutive bytes are consumed without verifying `inPos < endPos` before each read. Also, initial validation `offset + length <= input.size()` is missing.
  - **Action:** Validate `offset + length <= input.size()` at entry, and check `inPos < endPos` before every byte read.

- [x] **Fix Buffer Underflow and Out-of-Bounds Access in `Font`**
  - **File:** `src/colonize/src/Font.cpp:198-200, 356`
  - **Issue:**
    1. If `fontData.size() < 386` (where `startOffset = 386`), `fontData.size() - startOffset` unsigned underflows, resulting in an enormous `fontDataSize` and `std::bad_alloc`.
    2. In `Font::decodeCharacter`, `_charData[dataOffset++]` lacks boundary checks against `_charData.size()`.
  - **Action:** Add size validation before calculating `fontDataSize`, and guard `dataOffset < _charData.size()` inside `decodeCharacter`.

- [x] **Fix Out-of-Bounds Read in `SpriteSheet::parseHeader`**
  - **File:** `src/colonize/src/SpriteSheet.cpp:74-92`
  - **Issue:** Iterates `spriteCount` times reading 16 bytes per entry without verifying `headerData.size() >= spriteCount * 16`.
  - **Action:** Verify `headerData.size() >= spriteCount * 16` before copying sprite info headers.

- [x] **Fix Dialog Selection Wrap-Around Off-by-One Defect**
  - **File:** `src/viceroy/src/Dialog.cpp:149-152`
  - **Issue:** `_selectedIndex = static_cast<int>(_options.size()) - 1 + index;` when `index == -1` sets `_selectedIndex = size - 2` instead of `size - 1` (e.g. In a 3-item dialog, navigating up from item 0 selects item 1 instead of item 2).
  - **Action:** Change to `_selectedIndex = static_cast<int>(_options.size()) + index;`.

---

## Priority 2: High-Impact Performance & GPU Resource Optimizations

- [x] **Eliminate Per-Frame Texture Allocation Churn in Map Viewport**
  - **File:** `src/viceroy/src/MapViewportWidget.cpp:613-645, 777-816`
  - **Issue:** `renderTerrainBlending` and `renderShorelines` allocate an `SDL_Surface`, manipulate CPU pixels, create an `SDL_Texture`, render, and destroy the texture for **every visible tile on every frame**. At 60 FPS across hundreds of visible tiles, this creates/destroys thousands of textures per second, stalling the GPU driver.
  - **Action:** Pre-generate or cache composite blend/shoreline textures in an LRU / hash-map cache keyed by `(terrainType, neighborTerrain, direction)` or render static tile layers to a cached render target texture.

- [x] **Replace Inefficient Render-Target Switching in `drawStrokedRect`**
  - **File:** `src/viceroy/src/RenderUtils.cpp:22-75`
  - **Issue:** Creates an off-screen `SDL_TEXTUREACCESS_TARGET` texture, switches render target, clears, fills rects, switches back, copies, and destroys texture just to draw an outline.
  - **Action:** Draw 4 border rectangles directly to the main renderer via `SDL_RenderFillRect` / `SDL_RenderDrawRect` with zero allocations and no render-target switches.

- [x] **Enable Frame Rate Limiting / VSync in Main Event Loop**
  - **File:** `src/viceroy/src/main.cpp:51, 170`
  - **Issue:** `SDL_Delay(16)` is commented out and `SDL_RENDERER_PRESENTVSYNC` is omitted in `SDL_CreateRenderer`, causing `viceroy` to spin at 100% CPU core capacity.
  - **Action:** Pass `SDL_RENDERER_PRESENTVSYNC` to `SDL_CreateRenderer` and/or add a target frame time limiter (`SDL_Delay`).

- [x] **Eliminate Per-Query String Allocations in `TextCache::makeKey`**
  - **File:** `src/viceroy/src/TextCache.cpp:6-17`
  - **Issue:** `snprintf` + `std::string` concatenation allocates heap memory on every `TextCache::find` call (multiple times per frame per label).
  - **Action:** Use a composite struct key `struct TextKey { std::string text; SDL_Color color; FontType fontType; int scaleX100; int scaleY100; }` with a custom hash functor.

- [x] **Fix Per-Glyph DrawText in `GameMenu`**
  - **File:** `src/viceroy/src/GameMenu.cpp:86-90`
  - **Issue:** `drawMenuLabel` renders each label character-by-character (`std::string(1, c)`), triggering repeated text cache queries and draw calls.
  - **Action:** Render entire text spans rather than individual single-character strings.

- [x] **Add Texture Caching to `SDLViewer`**
  - **File:** `src/viewer/src/SDLViewer.cpp:102-113`
  - **Issue:** `renderText` creates and destroys an `SDL_Texture` on every call without caching.
  - **Action:** Share `TextCache` with `SDLViewer`.

---

## Priority 3: Architecture & Structural Refactoring

- [x] **Consolidate Texture Conversion Pipeline into `sdlutil`**
  - **Files:** `src/viceroy/src/AssetManager.cpp`, `src/viewer/src/SDLViewer.cpp`, `src/sdlutil/`
  - **Issue:** Both `viceroy` and `viewer` independently implement indexed-to-RGB conversion, palette lookup, and transparency logic.
  - **Action:** Move shared palette-to-surface / palette-to-texture conversion functions into `src/sdlutil`.

- [x] **Remove Raw Pointer Lifetime Risks for Cached Textures**
  - **Files:** `src/viceroy/include/Screen.h`, `src/viceroy/src/Screen.cpp`, `src/viceroy/include/AssetManager.h`
  - **Issue:** Screens store raw `const CachedTexture*` pointers into `AssetManager` map storage. Calls to `unloadPicture`, `unloadSpriteSheet`, or `clearCache` leave dangling pointers.
  - **Action:** Provide handle-based access or texture identifiers instead of storing raw internal pointers in screen instances.

- [x] **De-duplicate SpriteSheet Data in `MapViewportWidget`**
  - **File:** `src/viceroy/src/MapViewportWidget.cpp:350-373`
  - **Issue:** `MapViewportWidget` loads `TERRAIN.SS` and `PHYS0.SS` via `AssetManager` AND also re-parses them from disk into `_terrainSpriteData` and `_physSpriteData`.
  - **Action:** Allow `AssetManager` to provide access to underlying CPU pixel data or `SpriteSheet` object directly.

- [x] **Decouple Layout Hacks from `DialogRenderer`**
  - **File:** `src/viceroy/src/DialogRenderer.cpp:130, 194, 680`
  - **Issue:** `dialog.getName() == "LEADERNAME"` is hardcoded inside generic dialog rendering code to adjust label margins.
  - **Action:** Move custom padding/spacing into `UIProperties` in `TextParser.h` / `DialogSpec`.

- [x] **Unify Asset Root Path Resolution**
  - **Files:** `src/viceroy/src/main.cpp`, `src/viewer/src/main.cpp`, `src/viewer/src/SDLViewer.cpp`
  - **Issue:** `viceroy` accepts an assets path CLI argument while `SDLViewer` hardcodes relative paths (`VICEROY.PAL`, `FONTTINY.FF`) to the current working directory.
  - **Action:** Allow `viewer` to take an asset directory path or resolve assets relative to the executable location.

---

## Priority 4: Modern C++ Standards, Portability & Code Quality

- [x] **Fix Endianness Portability in Parsers**
  - **Files:** `src/colonize/src/Picture.cpp:19-20`, `src/colonize/src/SpriteSheet.cpp:78-90`, `src/colonize/src/Font.cpp:207`
  - **Issue:** Direct `memcpy` into `uint16_t` / `uint32_t` assumes native little-endian architecture.
  - **Action:** Consistently use `ReadLE<T>()` from `colonize/utils.h`.

- [x] **Fix Undefined Behavior with `<cctype>` Functions**
  - **Files:** `src/colonize/src/TextParser.cpp`, `src/viceroy/src/Dialog.cpp`, `src/viceroy/src/GameMenu.cpp`, `src/colonize/src/Map.cpp`
  - **Issue:** Passing signed `char` with negative values (e.g. non-ASCII or accented characters) to `std::tolower`, `std::isdigit`, `std::isprint`, `std::toupper` is undefined behavior.
  - **Action:** Wrap with `static_cast<unsigned char>(c)`.

- [x] **Fix Reserved Identifiers in Include Guards**
  - **File:** `src/colonize/include/colonize/MadsPack.h:1-2`
  - **Issue:** Uses `#ifndef __MADS_PACK__` (double underscores are reserved in C++).
  - **Action:** Replace with standard include guard `COLONIZE_MADSPACK_H` or `#pragma once`.

- [x] **Fix Const-Correctness in `MadsPack`**
  - **File:** `src/colonize/include/colonize/MadsPack.h:38-44`
  - **Issue:** `getItem(int) const` and `operator[](int) const` return non-const `MadsPackEntry&`.
  - **Action:** Provide const and non-const overloads (`const MadsPackEntry&` for const methods).

- [x] **Fix Double-Trigger on Mouse Clicks in Screen Dialogs**
  - **Files:** `src/viceroy/src/screens/MainMenuScreen.cpp:79-98`, `src/viceroy/src/screens/LoadGameScreen.cpp:163-183`
  - **Issue:** Mouse `DOWN` calls `activateOption` and mouse `UP` calls `activateOption` again on the same click.
  - **Action:** Only trigger selection/activation on mouse `UP` if the click originated on that option (or handle selection on `DOWN` and activation on `UP`).

- [x] **Remove Dead Member Variables**
  - **File:** `src/colonize/include/colonize/SpriteSheet.h:40`
  - **Issue:** `_spriteInfos` is populated during constructor parsing but never accessed afterwards.
  - **Action:** Make `SpriteInfo` a local vector in `parseHeader` or `loadSprites`.

---

## Priority 5: Build System, Tooling & Test Automation

- [x] **Add Compiler Warning Flags**
  - **File:** `CMakeLists.txt`
  - **Action:** Add `-Wall -Wextra -Wpedantic` for GCC/Clang and `/W4` for MSVC.

- [x] **Add AddressSanitizer and UndefinedBehaviorSanitizer Build Configurations**
  - **File:** `CMakeLists.txt`
  - **Action:** Add a CMake option (e.g. `ENABLE_SANITIZERS`) to build with `-fsanitize=address,undefined`.

- [x] **Add Unit Testing Framework (CTest / GoogleTest / Catch2)**
  - **Action:** Add unit tests for binary parsers (`MadsPack`, `FAB`, `RLE`, `Palette`, `Font`, `SaveGame`, `TextParser`, `Map`).

- [x] **Wire or Clean Up Standalone Tools in `tools/`**
  - **Files:** `tools/CMakeLists.txt`, `tools/check_font.cpp`, `tools/compare_sprites.cpp`, `tools/find_colors.cpp`
  - **Issue:** `tools/` contains 4 cpp files, but only `font_inspector` is added in `tools/CMakeLists.txt`.
  - **Action:** Add CMake targets for the remaining diagnostic tools or move them to an `examples`/`experimental` folder.

---

## Priority 6: Audio Subsystem (Sound Effects & Music)

- [x] **Add Digital Sound Archive Parser for `COLDIG.BIN`**
  - **Files:** `src/colonize/include/colonize/Coldig.h`, `src/colonize/src/Coldig.cpp`, `src/colonize/include/colonize/SoundId.h`
  - **Features:** Decodes header index table with 35 sound records, sample rates, offsets, lengths, exports clean WAV files, and provides strongly-typed `SoundId` enum.

- [x] **Add Music Archive Parser & MIDI Generator for `GSOUND.COL`**
  - **Files:** `src/colonize/include/colonize/Gsound.h`, `src/colonize/src/Gsound.cpp`, `src/colonize/include/colonize/MusicId.h`
  - **Features:** Reverse-engineered Ken Lagace's multi-voice bytecode sequencer (notes, velocity, program change, pan, tempo, subroutines) and compiles to Standard MIDI Files (`SMF` Type 1 @ 72 ppqn). All 37 soundtrack pieces cataloged.

- [x] **Implement Cross-Platform Audio Engine (`SoundManager`)**
  - **Files:** `src/viceroy/include/SoundManager.h`, `src/viceroy/src/SoundManager.cpp`
  - **Features:** Built with `SDL2_mixer` for cross-platform Linux, Windows, and macOS support. Plays 35 digitized sound effects with dynamic channel allocation and volume controls. Plays in-memory MIDI streams with zero external soundfont required on Windows (MMSYSTEM) and macOS (AudioToolbox fallback), and system soundfont support on Linux.

- [x] **Add Asset Viewer Support for `COLDIG.BIN` and `GSOUND.COL`**
  - **Files:** `src/viewer/include/SDLViewer.h`, `src/viewer/src/SDLViewer.cpp`, `src/viewer/src/AssetViewer.cpp`
  - **Features:** Interactive waveform visualization for digitized sounds and interactive soundtrack player / MIDI exporter for music tracks.

- [x] **Configurable Custom SoundFont (`.sf2`) Override for MIDI Playback**
  - **Files:** `src/viceroy/include/SoundManager.h`, `src/viceroy/src/SoundManager.cpp`
  - **Status:** Core engine implementation complete.
  - **Features:** 
    - `SoundManager::setSoundFont(path)` calls `Mix_SetSoundFonts(path.c_str())`.
    - Auto-detects custom soundfont via `VICEROY_SOUNDFONT` environment variable or `assets/soundfont.sf2`.
    - Allows players to drop in an `OPL3.sf2`, `SC-55.sf2`, or `GUS.sf2` to override MIDI instrument timbres.
    - Future enhancement: hook up to an in-game Audio Settings configuration menu.

---

## Priority 7: Gameplay Rules, Engine Limits & Viewport Enhancements

- [ ] **Enforce the 300 Units Limit**
  - **Files:** `src/viceroy/include/GameState.h`, `src/viceroy/src/GameState.cpp`, `src/colonize/include/colonize/SaveGame.h`, gameplay action handlers / screens
  - **Issue:** The classic DOS format and engine enforce a hard cap of 300 units (`Colonize::MAX_UNITS`). While `GameState::addUnit` guards vector growth and returns `-1`, game logic does not yet handle this limit gracefully during gameplay (recruiting colonists in European ports, purchasing units, splitting colonists from colonies, Fountain of Youth immigrants, or AI unit production). Exceeding or approaching the limit can cause silent failures or corrupted save files.
  - **Action:**
    - Add user-facing validation and dialog warnings when attempting to recruit or spawn units at the 300-unit cap.
    - Add a helper `bool GameState::canAddUnit() const` and remaining unit capacity queries.
    - Consider an engine option/flag to toggle between strict classic enforcement (300 units) and an extended modern limit.

- [ ] **Enforce the 100 Colony Limit**
  - **Files:** `src/viceroy/include/GameState.h`, `src/viceroy/src/GameState.cpp`, `src/colonize/include/colonize/SaveGame.h`, colony founding actions / screens
  - **Issue:** The save format and original engine limit players and AI to a total of 100 colonies (`Colonize::MAX_COLONIES`). `GameState::addColony` returns `-1` if `_colonies.size() >= 100`, but gameplay commands (e.g. Pioneer building a colony with 'B' or via menu) do not currently check this condition prior to executing the action, risking silent failures or lost units.
  - **Action:**
    - Prevent colony creation when 100 colonies already exist, and display the appropriate in-game dialog/warning.
    - Add a helper `bool GameState::canAddColony() const`.
    - Provide a configuration option for classic 100-colony limit vs. expanded limits.

- [ ] **UI Scaling & Display Resolution Options**
  - **Files:** `src/viceroy/src/main.cpp`, `src/viceroy/src/ScreenManager.cpp`, `src/viceroy/src/DialogRenderer.cpp`, `src/viceroy/src/GameMenu.cpp`
  - **Issue:** Viceroy currently creates a fixed 640x400 window (2x native 320x200) with `SDL_WINDOW_RESIZABLE`, but does not implement integer scaling or logical coordinate management (`SDL_RenderSetLogicalSize` or letterbox scaling). On modern high-resolution / 4K displays or when resized, UI dialogs, fonts, and menus can look disproportionate, misaligned, or blurry.
  - **Action:**
    - Implement selectable UI scaling modes: Integer scaling (1x, 2x, 3x, 4x, etc.), aspect-correct letterboxing (maintaining 16:10 / 4:3 aspect ratio in fullscreen), and adaptive scaling.
    - Add configuration options (CLI arguments, config file, or in-game display settings menu) for window scale factor and fullscreen mode.
    - Ensure mouse hit-testing, menu dropdowns, and dialog positioning transform accurately across all display scales.

- [ ] **Modern Scrolling (Window Edge Scrolling) - Disable by Default & Make Configurable**
  - **Files:** `src/viceroy/src/MapViewportWidget.cpp:176-211`, `src/viceroy/include/MapViewportWidget.h`
  - **Issue:** Window edge scrolling is currently implemented in `MapViewportWidget::updateAutoScroll` and runs unconditionally whenever the mouse cursor nears the window boundary. In classic Colonization, viewport scrolling was manual (cursor keys, numpad, or clicking/centering), and always-on edge scrolling can cause jarring unintended camera panning when navigating menus or moving the mouse across multiple monitors.
  - **Action:**
    - Introduce an option/flag `bool _enableEdgeScrolling = false` (or game option toggle), **disabled by default** to preserve authentic classic controls.
    - Expose `setEdgeScrollingEnabled(bool)` in `MapViewportWidget` and wire it to user configuration / game options.
    - Allow players to enable modern edge scrolling as an opt-in comfort feature with configurable edge margin and scroll speed.

- [ ] **Full-Width Mini-Map Style Option**
  - **Files:** `src/viceroy/include/MiniMapWidget.h`, `src/viceroy/src/MiniMapWidget.cpp`, `src/viceroy/src/screens/GameScreen.cpp`
  - **Feature:** Add a configuration option to switch between the classic centered mini-map (58px wide with brown border, 11px side margins) and a modern full-width lateral mini-map that spans the entire 80px width of the sidebar (between the vertical black divider at $X = 240$ and the window's right edge at $X = 319$).
  - **Action:**
    - Provide a toggle in display/interface options for mini-map style (`Classic` vs `Full-Width Lateral`).
    - Adapt the mini-map viewport to render 78-80 columns wide or scale the world map to fit the full lateral band.

- [x] **Mini-Map Click-and-Drag Viewport Navigation**
  - **Files:** `src/viceroy/include/MiniMapWidget.h`, `src/viceroy/src/MiniMapWidget.cpp`, `src/viceroy/src/screens/GameScreen.cpp`
  - **Status:** Implemented and verified.
  - **Feature:** Players can click and drag across the mini-map to smoothly pan the viewport camera across the world map.

