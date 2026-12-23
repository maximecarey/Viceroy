# SDL3 Migration Plan (Native Audio, Roland GS / FluidSynth MIDI & GPU Filter Shaders)

## 1. Overview & Goals

This document specifies the phased migration of **Viceroy** from **SDL2 + SDL2_mixer** to **SDL 3.4+**, dropping `SDL_mixer` entirely and adding a cross-platform GPU filter shader pipeline:

1. **Native SDL3 `SDL_AudioStream` SFX Mixer**: Multi-voice playback of digitized 8-bit PCM sound effects from `COLDIG.BIN` directly through SDL3's audio stream API (zero third-party mixer dependency).
2. **Modular Roland GS / FluidSynth MIDI Architecture**: Preserving authentic **Roland SC-55 / General MIDI** rendition of `GSOUND.COL` across platforms:
   - **macOS (Default)**: Retain the existing native `AudioToolbox` (`MusicPlayer` + `DLSSynth` using Apple's Roland-licensed `gs_instruments.dls` soundbank), which already has zero SDL dependency.
   - **Windows (Default)**: Native WinMM MIDI output targeting the built-in Microsoft GS Wavetable Synth (`gm.dls`, also Roland SC-55-licensed) when no custom SoundFont is configured.
   - **Cross-Platform Custom `.sf2` & Linux Default**: Optional **FluidSynth** backend rendering stereo float PCM directly into an SDL3 `SDL_AudioStream`, supporting `VICEROY_SOUNDFONT`, `<assets_path>/soundfont.sf2`, and the in-game `use_custom_soundfont` / `soundfont` options.
3. **GPU Post-Processing Filter Shaders (SDL 3.4+)**: Use `SDL_CreateGPURenderer` and `SDL_SetRenderGPURenderState` so Viceroy keeps its existing 2D `SDL_Renderer` drawing code while rendering through custom cross-platform fragment shaders (Sharp Bilinear, CRT Scanlines/Aperture, xBR, etc.) instead of relying solely on `NEAREST` / `LINEAR` texture scaling.

### Non-Negotiable Invariants
- **`src/colonize/` remains 100% SDL-free** (pure C++23).
- **Palette Colors Policy & Zero Hardcoding Policy** remain untouched.
- **Crisp Pixel-Art Default**: Because SDL3 removes `SDL_HINT_RENDER_SCALE_QUALITY` and defaults textures to linear filtering, all pixel-art textures must explicitly honor `ClientConfig::ScalingFilter` (`SDL_SCALEMODE_NEAREST` by default, `SDL_SCALEMODE_LINEAR` when configured).
- **All 16 CTest suites** and `viewer` / `tools` targets must build cleanly with `-Wall -Wextra -Wpedantic` and pass without regressions.

---

## 2. Codebase Audit Summary

An audit of the repository shows the exact SDL2 surface area:

| Metric | Count | Breakdown |
| :--- | :---: | :--- |
| C/C++ files referencing SDL/Mix | **143** | `src/viceroy`: 112, `src/viewer`: 16, `tests/`: 10, `src/sdlutil`: 4, `tools/`: 1 (`src/colonize`: 0) |
| `#include <SDL2/SDL.h>` | **40** | Spread across headers and entry points |
| `#include <SDL2/SDL_mixer.h>` | **1** | Isolated exclusively in [`src/viceroy/include/managers/SoundManager.h`](../src/viceroy/include/managers/SoundManager.h) |
| Distinct SDL / Mix symbols | **255** | 177 non-keycode symbols + 78 `SDLK_*` constants (677 keycode occurrences) |
| High-impact subsystem files | — | Surfaces: **15** files; Window/Init: **14** files; Render draw/copy: **34** files; Events/Input: **49** files; Raw audio: **2** files (`SoundManager.cpp`, `AudioViewer.cpp`) |

---

## 3. Target Audio & MIDI Architecture (Dropping `SDL2_mixer`)

```mermaid
graph TD
    SM[SoundManager<br/>Volume, Mute, Scheduler, Echo CC 91]

    subgraph Native SDL3 SFX
        SFX[16-Voice SFX Pool<br/>COLDIG.BIN 8-bit PCM]
        ASTREAM[SDL_AudioStream per voice<br/>bound to SDL_AudioDeviceID]
    end

    subgraph IMidiBackend
        FS[FluidSynthMidiBackend<br/>Custom .sf2 & Linux Default<br/>PCM -> SDL_AudioStream]
        AT[AudioToolboxMidiBackend<br/>macOS Default: DLSSynth Roland GS]
        WM[WinMmMidiBackend<br/>Windows Default: MS GS Wavetable]
    end

    SM --> SFX --> ASTREAM
    SM --> FS
    SM --> AT
    SM --> WM
```

### 3.1 SFX Playback (`COLDIG.BIN` → SDL3 `SDL_AudioStream`)
- Open the default playback device once via `SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr)`.
- Store decoded `COLDIG.BIN` samples as raw `uint8_t` PCM + sample rate (no need to synthesize WAV headers or `SDL_RWops` buffers).
- Maintain a pool of `MAX_VOICES` (16) `SDL_AudioStream*` instances bound to the audio device (`SDL_BindAudioStream`).
- On `playSound(id, volume)`:
  - Pick an idle voice (where `SDL_GetAudioStreamQueued(stream) == 0`) or steal the oldest active voice.
  - Configure input format `{SDL_AUDIO_U8, 1, sampleRate}` via `SDL_SetAudioStreamFormat`, set per-voice gain via `SDL_SetAudioStreamGain(stream, volume * _masterVolume * _sfxVolume)`, clear any residual buffer, and push PCM bytes with `SDL_PutAudioStreamData`.
- On `stopSound(id)` / `stopAllSounds()`: call `SDL_ClearAudioStream(stream)` on matching voices.
- On `isSoundPlaying(id)`: check `SDL_GetAudioStreamQueued(stream) > 0`.

### 3.2 MIDI Playback (`GSOUND.COL` → `IMidiBackend`)
Introduce an internal `IMidiBackend` interface (e.g., `src/viceroy/include/managers/MidiBackend.h`) with methods:
`play(const std::vector<uint8_t>& smf, bool loop)`, `stop()`, `pause()`, `resume()`, `isPlaying()`, `setVolume(float)`, `getPositionTicks(uint8_t bpm)`.

Backend selection priority in `SoundManager::playMidiLocked`:
1. **Custom SoundFont active** (`_soundFontPath` non-empty and `VICEROY_HAS_FLUIDSYNTH`): use `FluidSynthMidiBackend` with the selected `.sf2`.
2. **Platform-native Roland GS synth** (when no custom `.sf2` is forced):
   - **macOS**: `AudioToolboxMidiBackend` (existing `MusicPlayer` / `MusicSequence` / `DLSSynth` implementation moved cleanly out of `#ifdef __APPLE__` blocks in `SoundManager.cpp`).
   - **Windows**: `WinMmMidiBackend` (lightweight SMF event scheduler feeding `midiOutShortMsg` to the default WinMM MIDI mapper / Microsoft GS Wavetable Synth, linked against `winmm`).
3. **Linux default (and fallback)**: `FluidSynthMidiBackend` loading a discovered system SoundFont (e.g., `/usr/share/sounds/sf2/FluidR3_GM.sf2`, `GeneralUser_GS.sf2`, or `default.sf2`), rendering stereo `float` frames into an SDL3 `SDL_AudioStream` whose gain is controlled via `SDL_SetAudioStreamGain`.

> [!NOTE]
> `SoundManager::disableMidiReverbInBuffer()` (zeroing MIDI CC 91 when `music_echo` is disabled) operates purely on the SMF byte buffer before handing it to `IMidiBackend::play()`, so it continues to work uniformly across all three backends.

### 3.3 Asset Viewer Audio (`AudioViewer.cpp`)
- Replace `SDL_OpenAudioDevice` + `SDL_QueueAudio` + `SDL_GetQueuedAudioSize` + `SDL_ClearQueuedAudio` + `SDL_PauseAudioDevice` in [`src/viewer/src/strategies/AudioViewer.cpp`](../src/viewer/src/strategies/AudioViewer.cpp) with `SDL_OpenAudioDeviceStream`, `SDL_PutAudioStreamData`, `SDL_GetAudioStreamQueued`, `SDL_ClearAudioStream`, and `SDL_ResumeAudioStreamDevice` / `SDL_PauseAudioStreamDevice`.

---

## 4. Phased Implementation Plan

### Phase 0 — Audio & MIDI Refactor (Independent Pre-Step or First Step)
**Goal:** Eliminate `SDL2_mixer` from `SoundManager` before or alongside the SDL3 switch.
- Extract `AudioToolboxMidiBackend` from [`src/viceroy/src/managers/SoundManager.cpp`](../src/viceroy/src/managers/SoundManager.cpp).
- Implement `FluidSynthMidiBackend` (guarded by `VICEROY_HAS_FLUIDSYNTH`) and `WinMmMidiBackend` (guarded by `_WIN32`).
- Replace `Mix_Chunk` / `Mix_PlayChannel` with the 16-voice `SDL_AudioStream` SFX pool (once on SDL3 headers, or behind a thin `SfxMixer` helper).
- Remove `#include <SDL2/SDL_mixer.h>` and all 28 `Mix_*` / `MIX_*` references from `SoundManager.h` / `SoundManager.cpp`.

### Phase 1 — Build System & Header Includes
**Goal:** Switch CMake targets from SDL2 to SDL 3.4+, wire offline shader compilation, and update all includes.
- Update `CMakeLists.txt` files:
  - [`src/sdlutil/CMakeLists.txt`](../src/sdlutil/CMakeLists.txt): `find_package(SDL3 3.4 REQUIRED)`, link `SDL3::SDL3` (no manual `${SDL2_INCLUDE_DIRS}` needed).
  - [`src/viceroy/CMakeLists.txt`](../src/viceroy/CMakeLists.txt): replace `SDL2` & `SDL2_mixer` discovery with `find_package(SDL3 3.4 REQUIRED)` and optional `FluidSynth` discovery (`find_package(FluidSynth QUIET)` / `pkg_check_modules(FLUIDSYNTH QUIET IMPORTED_TARGET fluidsynth)` setting `VICEROY_HAS_FLUIDSYNTH`). Remove `SDL2::SDL2main` on Windows; add `winmm` to Windows system libraries.
  - Add a CMake shader-build step (via `SDL_shadercross` CLI or precompiled checked-in bytecode regenerated on demand) compiling HLSL fragment shaders in `src/viceroy/shaders/` into **MSL** (macOS Metal), **DXIL** (Windows D3D12), and **SPIR-V** (Linux Vulkan) embedded C++ headers so runtime startup has zero shader-compiler dependencies.
  - [`src/viewer/CMakeLists.txt`](../src/viewer/CMakeLists.txt): `find_package(SDL3 3.4 REQUIRED)`, link `SDL3::SDL3`, remove `SDL2::SDL2main`.
  - Root [`CMakeLists.txt`](../CMakeLists.txt): update project description (`C++23/SDL3`).
- Replace `#include <SDL2/SDL.h>` → `#include <SDL3/SDL.h>` across all 40 files.

### Phase 2 — `sdlutil`, Surfaces & Pixel Formats (15 Files)
**Goal:** Port all surface creation, pixel inspection, and texture upload code.
- Key files: `src/sdlutil/src/TextureUtils.cpp`, `src/sdlutil/src/RenderedTextTexture.cpp`, `src/viceroy/src/rendering/EntityRenderer.cpp`, `src/viceroy/src/screens/GameScreen.cpp`, `src/viceroy/src/widgets/MapViewportWidget.cpp`, `src/viceroy/src/widgets/TerrainBlender.cpp`, `src/viewer/src/strategies/MapViewer.cpp`, `tools/colony_verifier.cpp`, and 7 test files.
- API migrations:

| SDL2 API | Occurrences | SDL3 Replacement |
| :--- | :---: | :--- |
| `SDL_CreateRGBSurface` / `SDL_CreateRGBSurfaceWithFormat` | 72 | `SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32)` |
| `SDL_CreateRGBSurfaceWithFormatFrom` | 2 | `SDL_CreateSurfaceFrom(w, h, format, pixels, pitch)` |
| `SDL_FreeSurface` | 82 | `SDL_DestroySurface` |
| `SDL_ConvertSurfaceFormat` | 3 | `SDL_ConvertSurface(surface, format)` |
| `SDL_GetRGBA` / `SDL_GetRGB` / `SDL_MapRGBA` | 27 | Pass `SDL_GetPixelFormatDetails(surface->format)` (since `surface->format` is now an `SDL_PixelFormat` enum, not a pointer) |
| `SDL_CreateTextureFromSurface` | 12 | Follow with `SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST)` by default (SDL3 defaults to linear!) |

### Phase 3 — 2D Rendering Pipeline (34 Files)
**Goal:** Port all draw calls to SDL3's floating-point renderer API while keeping integer virtual layout math clean.
- Add lightweight conversion helpers in [`src/viceroy/include/rendering/RenderUtils.h`](../src/viceroy/include/rendering/RenderUtils.h):
  ```cpp
  inline SDL_FRect toFRect(const SDL_Rect& r) {
      return SDL_FRect{static_cast<float>(r.x), static_cast<float>(r.y),
                       static_cast<float>(r.w), static_cast<float>(r.h)};
  }
  ```
- API migrations:

| SDL2 API | Occurrences | SDL3 Replacement |
| :--- | :---: | :--- |
| `SDL_RenderCopy(r, tex, src, dst)` | 86 | `SDL_RenderTexture(r, tex, srcF, dstF)` |
| `SDL_RenderFillRect(r, rect)` | 38 | `SDL_RenderFillRect(r, rectF)` (takes `const SDL_FRect*`) |
| `SDL_RenderDrawRect(r, rect)` | 5 | `SDL_RenderRect(r, rectF)` |
| `SDL_RenderDrawLine` / `Lines` | 12 | `SDL_RenderLine` / `SDL_RenderLines` (`float` / `SDL_FPoint`) |
| `SDL_QueryTexture(tex, nullptr, nullptr, &w, &h)` | 11 | `float fw, fh; SDL_GetTextureSize(tex, &fw, &fh);` |
| `SDL_RenderSetClipRect` / `GetClipRect` / `IsClipEnabled` | 20 | `SDL_SetRenderClipRect` / `SDL_GetRenderClipRect` / `SDL_RenderClipEnabled` (still `SDL_Rect`) |
| `SDL_RenderSetViewport` / `GetViewport` | 11 | `SDL_SetRenderViewport` / `SDL_GetRenderViewport` (still `SDL_Rect`) |
| `SDL_GetRendererOutputSize` | 12 | `SDL_GetCurrentRenderOutputSize` |
| `SDL_RenderSetVSync` | 1 | `SDL_SetRenderVSync` |
| `SDL_GetRendererInfo` (`MapViewportWidget.cpp`) | 1 | `SDL_GetRendererName` / `SDL_GetRendererProperties` |
| `SDL_RenderReadPixels` (`MapViewer.cpp` ×2, 2 tests) | 4 | Returns `SDL_Surface*` — read pixels from returned surface, then `SDL_DestroySurface` |
| `SDL_ScaleModeNearest` / `SDL_ScaleModeLinear` | 4 | `SDL_SCALEMODE_NEAREST` / `SDL_SCALEMODE_LINEAR` |

### Phase 4 — Windowing, Display Metrics & Initialization (14 Files)
**Goal:** Port window creation, fullscreen switching, display queries, and timing.
- Key files: `src/viceroy/src/main.cpp`, `src/viceroy/src/Screen.cpp`, `src/viceroy/src/AssetSetupPrompt.cpp`, `src/viceroy/src/game/OptionRegistry.cpp`, `src/viewer/src/SDLViewer.cpp`, plus software-renderer tests/tools.
- API migrations:
  - `SDL_Init` / `SDL_InitSubSystem`: returns `bool` (`true` on success; remove `< 0` checks).
  - `SDL_CreateWindow(title, x, y, w, h, flags)` → `SDL_CreateWindow(title, w, h, flags)` (remove `SDL_WINDOW_SHOWN`; center with `SDL_SetWindowPosition(win, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED)` if needed).
  - `SDL_WINDOW_FULLSCREEN_DESKTOP` → `SDL_WINDOW_FULLSCREEN`; `SDL_SetWindowFullscreen(win, bool)`.
  - `SDL_CreateRenderer(win, -1, flags)` → create an `SDL_GPUDevice` (`SDL_CreateGPUDevice` with SPIR-V / DXIL / MSL shader format flags) and initialize the renderer via **`SDL_CreateGPURenderer(gpuDevice, win)`** + `SDL_SetRenderVSync(renderer, vsync ? 1 : 0)` (falling back to `SDL_CreateRenderer(win, nullptr)` only if GPU device creation fails; headless tests continue using `SDL_CreateSoftwareRenderer`).
  - `SDL_GetDesktopDisplayMode(0, &dm)` → `const SDL_DisplayMode* dm = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay())`.
  - Remove `SDL_HINT_RENDER_SCALE_QUALITY` (`main.cpp`, `Screen.cpp`); apply `ClientConfig::ScalingFilter` via per-texture `SDL_SetTextureScaleMode` when `applyDisplayConfig()` runs and when textures are created/cached.
  - `SDL_GetTicks()` returns `Uint64` — widen stored tick timestamps (`_playbackStartTime`, animation/blink timers) from `Uint32` to `Uint64`.
  - `SDL_bool` / `SDL_TRUE` → standard C++ `bool` / `true`.

### Phase 5 — Events, Keyboard & Mouse Input (49 Files)
**Goal:** Port event loop handling, keycodes, modifiers, and text input across all screens and widgets.
- Event type renames (scriptable bulk replacement):
  - `SDL_QUIT` → `SDL_EVENT_QUIT`
  - `SDL_KEYDOWN` → `SDL_EVENT_KEY_DOWN`
  - `SDL_MOUSEBUTTONDOWN` → `SDL_EVENT_MOUSE_BUTTON_DOWN`
  - `SDL_MOUSEBUTTONUP` → `SDL_EVENT_MOUSE_BUTTON_UP`
  - `SDL_MOUSEMOTION` → `SDL_EVENT_MOUSE_MOTION`
  - `SDL_MOUSEWHEEL` → `SDL_EVENT_MOUSE_WHEEL`
  - `SDL_TEXTINPUT` → `SDL_EVENT_TEXT_INPUT`
  - `SDL_DROPFILE` → `SDL_EVENT_DROP_FILE`
- Window events: replace `case SDL_WINDOWEVENT:` switches (4 files) with top-level cases:
  - `SDL_WINDOWEVENT_RESIZED` → `SDL_EVENT_WINDOW_RESIZED`
  - `SDL_WINDOWEVENT_SIZE_CHANGED` → `SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED`
  - `SDL_WINDOWEVENT_LEAVE` → `SDL_EVENT_WINDOW_MOUSE_LEAVE`
  - `SDL_WINDOWEVENT_FOCUS_LOST` → `SDL_EVENT_WINDOW_FOCUS_LOST`
- Struct & constant changes:
  - `event.key.keysym.sym` → `event.key.key`; `event.key.keysym.mod` → `event.key.mod`.
  - `KMOD_SHIFT` / `KMOD_CTRL` / `KMOD_ALT` / `KMOD_GUI` / `KMOD_NONE` → `SDL_KMOD_*`.
  - Lowercase keycodes `SDLK_a`..`SDLK_z` → `SDLK_A`..`SDLK_Z`.
  - Mouse coordinates `event.button.x` / `event.button.y` / `event.motion.x` / `event.motion.y` are now `float` — cast explicitly where integer virtual coordinates are expected to keep `-Wconversion` / `-Wall` clean.
  - `SDL_StartTextInput()` / `SDL_StopTextInput()` (4 files) → `SDL_StartTextInput(window)` / `SDL_StopTextInput(window)`.
  - `SDL_EventState(SDL_DROPFILE, SDL_ENABLE)` (`AssetSetupPrompt.cpp`) → `SDL_SetEventEnabled(SDL_EVENT_DROP_FILE, true)`.

### Phase 6 — Return-Value Polarity Audit (Critical Safety Pass)
**Goal:** Catch every inverted SDL2 error check (`== 0` / `< 0` / `!= 0`) that would silently invert logic in SDL3.
- In SDL3, almost all functions that previously returned `0` on success and `< 0` on error now return `bool` (`true` on success, `false` on error).
- Run a targeted regex audit across `src/`, `tests/`, and `tools/` for `SDL_[A-Za-z0-9_]+\([^)]*\)\s*(==\s*0|!=\s*0|<\s*0|>=\s*0)` and verify every call site manually.

### Phase 7 — GPU Filter Shader Pipeline (Required)
**Goal:** Replace reliance on bare `NEAREST` / `LINEAR` scaling with GPU fragment-shader filter effects while keeping all existing 2D `SDL_Renderer` screen and widget rendering intact.

#### 7.1 Offscreen Framebuffer Architecture (`ScreenManager::render`)
- Allocate and manage an offscreen `SDL_TEXTUREACCESS_TARGET` texture in `ScreenManager` (recreated on window/metric resize) so fragment shaders receive exact, unscaled source texels:
  - **Fixed `320×200` screens** (Colony, Europe, Reports, Cinematics, Colonizopedia): render into a `320×200` offscreen target, then present to `fixedViewport` through the active `SDL_GPURenderState`.
  - **Responsive ultra-wide screens** (`GameScreen`, `MainMenuScreen`, and floating `windowed_subscreens`): render at virtual resolution (`outputW / uiScale × outputH / uiScale`) into the offscreen target and upscale through the filter shader (or apply full-res CRT/scanline post-processing so smooth fractional map zoom stays artifact-free).
- Presentation pass at the end of `ScreenManager::render()`:
  ```cpp
  SDL_SetRenderTarget(renderer, nullptr);
  SDL_SetRenderGPURenderState(renderer, activeFilterState);
  SDL_RenderTexture(renderer, offscreenTarget, nullptr, &destFRect);
  SDL_SetRenderGPURenderState(renderer, nullptr);
  ```

#### 7.2 `ShaderFilterManager` & Cross-Platform Shaders
- Add `src/viceroy/include/rendering/ShaderFilterManager.h` / `.cpp` to own compiled `SDL_GPUShader` and `SDL_GPURenderState` handles for each filter preset, selecting the runtime bytecode matching `SDL_GetGPUDeviceDriver(gpuDevice)` (MSL on Metal, DXIL on D3D12, SPIR-V on Vulkan).
- Standardize a shared fragment uniform block across all filter shaders:
  - `float2 sourceSize` (offscreen target dimensions),
  - `float2 outputSize` (destination viewport dimensions in physical pixels),
  - `float timeSeconds` (optional subtle animation / CRT phase),
  - `float4 params` (filter-specific tuning: scanline strength, sharpness, curvature, mask intensity).
- Author initial HLSL filter presets in `src/viceroy/shaders/` (compiled offline via `SDL_shadercross` in Phase 1):
  - `Nearest` (pass-through crisp pixel scaling, zero shader overhead),
  - `Linear` (bilinear scaling),
  - `Sharp Bilinear` (crisp pixel edges with smooth sub-pixel aspect/non-integer interpolation),
  - `CRT Scanlines` / `CRT Aperture` (authentic 1994 VGA CRT scanlines, optional subtle phosphor mask & curvature),
  - `xBR` (edge-directed pixel-art smoothing for `320×200` artwork).

#### 7.3 Config & Display Options Integration
- Extend `ClientConfig::ScalingFilter` in [`src/viceroy/include/game/ClientConfig.h`](../src/viceroy/include/game/ClientConfig.h) and `OptionRegistry` with the shader filter presets, exposed in the Display Options dialog via [`extensions/GAME.TXT.EXT`](../extensions/GAME.TXT.EXT) (keeping the Zero Hardcoding Policy).
- Automatically fall back to `Nearest` / `Linear` if `SDL_CreateGPURenderer` is unavailable (e.g., software renderer or headless test runs).

### Phase 8 — CI, Packaging & Documentation Updates
**Goal:** Ensure self-contained release builds work on macOS, Linux, and Windows.
- [`.github/workflows/release.yml`](../.github/workflows/release.yml):
  - **macOS**: `brew install cmake ninja sdl3 fluid-synth` (plus `SDL_shadercross` if compiling shaders in CI, or use precompiled bytecode headers).
  - **Windows**: Download official `SDL3-devel-<ver>-VC.zip` (3.4+; SDL3 zips already ship `include/SDL3/` — no header mirroring workaround needed); link `winmm` for default Roland GS MIDI and optionally bundle FluidSynth for custom `.sf2`.
  - **Linux**: Use `libsdl3-dev` (3.4+) + `libfluidsynth-dev` when available on the runner distro, or build SDL 3.4+ from a pinned release tarball / CMake `FetchContent` on Ubuntu 24.04 runners.
- [`cmake/BundleRuntimeDeps.cmake`](../cmake/BundleRuntimeDeps.cmake):
  - Remove the macOS `sdl2-compat` → `libSDL3.0.dylib` workaround (lines 247–260) since `viceroy` links directly against `libSDL3.0.dylib`.
  - Ensure `libSDL3` (and `libfluidsynth` if linked dynamically) and their license files are bundled cleanly.
- Update metadata and docs:
  - [`packaging/linux/io.github.maximecarey.Viceroy.metainfo.xml.in`](../packaging/linux/io.github.maximecarey.Viceroy.metainfo.xml.in), [`packaging/windows/viceroy.rc.in`](../packaging/windows/viceroy.rc.in), [`scripts/build-appimage.sh`](../scripts/build-appimage.sh).
  - [`docs/dev-guide.md`](dev-guide.md), [`docs/architecture-overview.md`](architecture-overview.md), [`docs/sound-effects-reference.md`](sound-effects-reference.md), and [`CHANGELOG.md`](../CHANGELOG.md).

### Phase 9 — Optional Post-Migration Cleanups
Once SDL3 and GPU filter shaders are stable:
- **Native File Dialogs**: Evaluate replacing the platform-specific `osascript` / `zenity` / `kdialog` / `IFileOpenDialog` code in [`src/viceroy/src/NativeFileDialog.cpp`](../src/viceroy/src/NativeFileDialog.cpp) with SDL3's built-in `SDL_ShowOpenFolderDialog` and `SDL_ShowOpenFileDialog` (wrapping the async callback for modal usage).

---

## 5. Verification Checklist

1. **Automated Build & Tests**
   - Build all targets (`viceroy`, `viewer`, `tools`, `tests`) with `-Wall -Wextra -Wpedantic` and with `-DENABLE_SANITIZERS=ON`.
   - Run `ctest --output-on-failure` — all 16 test suites must pass (including `SDL_CreateSoftwareRenderer` + `SDL_RenderReadPixels` tests in `test_extension_framework` and `test_turn_system`).
2. **Visual, Shader & Input QA**
   - Verify all filter presets (`Nearest`, `Linear`, `Sharp Bilinear`, `CRT Scanlines` / `CRT Aperture`, `xBR`) in Display Options across fixed `320×200` screens, the ultra-wide overworld, and floating `windowed_subscreens` on Metal (macOS), D3D12 (Windows), and Vulkan (Linux).
   - Verify fullscreen/windowed toggle, window resizing, CRT aspect ratio, and HiDPI/Retina mouse hit-testing remain pixel-accurate with offscreen target presentation active.
   - Verify graceful fallback to `Nearest` / `Linear` when the GPU renderer is disabled or unavailable.
   - Verify keyboard navigation, numpad movement, modifier hotkeys (`Shift`/`Ctrl`/`Alt`), dialog text input (`SDL_StartTextInput(window)`), and folder drag-and-drop in `AssetSetupPrompt`.
3. **Audio & MIDI QA**
   - Verify polyphonic `COLDIG.BIN` SFX playback, mute, and volume sliders via SDL3 `SDL_AudioStream`.
   - Verify `GSOUND.COL` playback, track cycling (`MusicScheduler`), `music_echo` toggle (CC 91 stripping), pause/resume, and `getMusicPositionTicks()` on:
     - macOS native `AudioToolbox` (Roland GS default),
     - Custom `.sf2` via `FluidSynthMidiBackend`,
     - Windows native `WinMmMidiBackend` (Microsoft GS Wavetable Synth).
4. **Release Packaging QA**
   - Run `cmake --build build --target package_release` and verify the GitHub Actions `release.yml` matrix across macOS, Linux, and Windows.
