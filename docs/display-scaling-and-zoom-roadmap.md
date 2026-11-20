# Post-1.0 Roadmap: Display Scaling, Smooth Map Zoom & Sub-Screen Windowing

**Target Milestone:** Post-1.0 Release  
**Status:** Design Specification (Deferred Past 1.0 Gameplay Parity)

This specification defines the planned display scaling, camera zoom, and sub-screen windowing architecture for Viceroy's post-1.0 release. It decouples **UI scaling** from **world-map zooming**, removes scattered `320x200` scaling assumptions, supports arbitrary window aspect ratios without stretching, adds continuous smooth mouse-wheel zooming while preserving classic `View` menu presets, and introduces configurable fullscreen vs. floating-window presentation for in-game sub-screens.

---

## 1. Current Pre-1.0 Baseline & Completed Groundwork

### 1.1 Decentralized Pixel Multipliers
Scaling factors are currently computed independently in multiple subsystems by dividing output or window dimensions by hardcoded `320.0f` and `200.0f` (`scaleX != scaleY` stretching on non-16:10 aspect ratios):
- **Core Screen Layer ([Screen.cpp](file:///Users/maxime/Projects/Viceroy/src/viceroy/src/Screen.cpp)):** `Screen::getScaleX()`, `Screen::getScaleY()`, and `Screen::getScaleFactors()` compute `screenW / 320.0f` and `screenH / 200.0f` directly from `SDL_GetRendererOutputSize`. Consumed by most screens, `GameMenu`, `SidePanelWidget`, and `MiniMapWidget`.
- **Modal Dialogs ([DialogRenderer.cpp](file:///Users/maxime/Projects/Viceroy/src/viceroy/src/rendering/DialogRenderer.cpp)):** Maintains its own `_scaleX = width / ORIGINAL_WIDTH` and `_scaleY = height / ORIGINAL_HEIGHT` independently of `Screen`.
- **World Map Viewport & Camera ([MapViewportWidget.cpp](file:///Users/maxime/Projects/Viceroy/src/viceroy/src/widgets/MapViewportWidget.cpp), [MapCameraController.cpp](file:///Users/maxime/Projects/Viceroy/src/viceroy/src/widgets/MapCameraController.cpp)):** Recompute `screenWidth / 320.0f` and `screenHeight / 200.0f` locally across rendering, zoom, hit-testing, and auto-scroll calculations, mixing `SDL_GetWindowSize` (mouse events) with `SDL_GetRendererOutputSize` (rendering).
- **Cinematics & Special Overlays:** [OpeningCinematicScreen.cpp](file:///Users/maxime/Projects/Viceroy/src/viceroy/src/screens/OpeningCinematicScreen.cpp), [KingAudienceScreen.cpp](file:///Users/maxime/Projects/Viceroy/src/viceroy/src/screens/KingAudienceScreen.cpp), [WoodcutScreen.cpp](file:///Users/maxime/Projects/Viceroy/src/viceroy/src/screens/WoodcutScreen.cpp), and [DeclarationSignatureScreen.cpp](file:///Users/maxime/Projects/Viceroy/src/viceroy/src/screens/DeclarationSignatureScreen.cpp) locally compute letterboxed uniform scaling (`std::min` / `AnimationCompositor::calculateViewport`), whereas standard sub-screens stretch to fill `screenW x screenH`.

### 1.2 Discrete Overworld Map Zoom
`MapCameraController` and `MapViewportWidget` currently implement 4 discrete integer zoom steps (`GameState::getZoomLevel()`, clamped `0..3`):
- Native tile size formula: `16 >> zoomLevel` (`16px` at level `0`, `8px` at `1`, `4px` at `2`, `2px` at `3`).
- `MapViewportWidget::render` blits the pre-baked `928x1152` master terrain texture (`58x72` tiles @ `16x16`) into fixed virtual bounds `240x193` (`15x12`, `30x24`, `60x48`, `120x96` tiles), then overlays colony labels, unit sprites, and selection cursor scaled by `scaleX`/`scaleY`.
- `MapViewportWidget::handleMouseWheel` steps discretely by `±1` zoom level per wheel tick, matching the `View` menu (`Zoom In`, `Zoom Out`, and the 4 named zoom levels in [GameMenu.cpp](file:///Users/maxime/Projects/Viceroy/src/viceroy/src/widgets/GameMenu.cpp)).

### 1.3 Completed Groundwork (`SidePanelWidget` & `MiniMapWidget`)
`SidePanelWidget` and `MiniMapWidget` are already prepared for multi-aspect-ratio layouts:
- [SidePanelWidget.h](file:///Users/maxime/Projects/Viceroy/src/viceroy/include/widgets/SidePanelWidget.h) / [SidePanelWidget.cpp](file:///Users/maxime/Projects/Viceroy/src/viceroy/src/widgets/SidePanelWidget.cpp) compute a dynamic right-edge-anchored `PanelLayout` (`screenX = screenWidth - screenW`, `screenY = lround(kVirtualY * scaleY)`, spanning full height to the bottom of the screen with `virtualHeight` expanding dynamically on taller windows).
- All internal rendering, unit-list bottom clipping, mini-map offset placement, and settlement click hit-testing use coordinates relative to `PanelLayout`.
- [MiniMapWidget.h](file:///Users/maxime/Projects/Viceroy/src/viceroy/include/widgets/MiniMapWidget.h) / [MiniMapWidget.cpp](file:///Users/maxime/Projects/Viceroy/src/viceroy/src/widgets/MiniMapWidget.cpp) expose `renderAt` / `handleEventAt` anchored to an arbitrary outer screen origin rather than hardcoded `251,8`.

---

## 2. Architecture Goal 1: Centralized Display Scaling & Independent UI Multiplier

### 2.1 Authoritative `DisplayMetrics` / Scaling Context
Introduce a single centralized display/scaling authority owned by `ScreenManager` ([Screen.h](file:///Users/maxime/Projects/Viceroy/src/viceroy/include/Screen.h)) and queried consistently by `Screen`, `DialogRenderer`, `GameMenu`, `SidePanelWidget`, `MiniMapWidget`, `MapViewportWidget`, and all sub-screens:
- Track physical renderer output size (`outputW x outputH`), HiDPI window-to-output ratio if applicable so mouse events (`SDL_GetWindowSize` vs `SDL_GetRendererOutputSize`) stay aligned, and configured **UI pixel multiplier (`uiScale`)**.
- Eliminate ad-hoc `/ 320.0f` and `/ 200.0f` divisions across screens, widgets, and renderers.

### 2.2 Independent UI Scale (`uiScale`)
- Decouple **UI scale** (`uiScale`, e.g. user-selectable `1x`, `2x`, `3x`, `4x`, or "Auto / Fit") from both physical window aspect ratio and map camera zoom.
- Maintain uniform aspect-preserving UI scaling (`scaleX == scaleY == uiScale`) rather than non-uniform stretching:
  - Top `GameMenu` spans the full width `[0, outputW)`, keeping left-aligned menu sections spaced by `uiScale` and anchoring `COLONIZOPEDIA` to the right edge aligned with `SidePanelWidget`.
  - `SidePanelWidget` keeps a fixed `80`-virtual-pixel width scaled by `uiScale`, anchored flush to the right edge and spanning full height below the top menu bar.
  - `MapViewportWidget` dynamically claims the remaining overworld client region: `[0, sidePanel.screenX) x [menuBarBottom, outputH)` instead of a hardcoded `240x193` virtual rectangle.

---

## 3. Architecture Goal 2: Aspect-Corrected Map Zoom & Smooth Mouse-Wheel Zooming

### 3.1 Aspect-Corrected Classic Maximum Zoom-In
- **Max Zoom-In Definition:** When zoomed all the way in on the world map, the rendered texel density must match the **classic `320x200` DOS density uniformly aspect-corrected** to the display resolution (`scale = min(outputW / 320.0f, outputH / 200.0f)`, using square pixels `aspect = 1:1`, or optional CRT `4:3` pixel-aspect preset if configured).
  - *Visual Effect:* At full zoom-in, tiles, coastlines, roads, and unit sprites preserve the crisp, chunky DOS pixel blockiness via nearest-neighbor filtering (`SDL_HINT_RENDER_SCALE_QUALITY = "nearest"`) without anisotropic stretching on `16:9` or `21:9` displays.
  - *Additional Viewport Visibility:* Wider or taller windows naturally reveal proportionally more columns or rows of the map around the classic zoom density rather than stretching `15x12` tiles horizontally.
- **Zoom-Out Support:** Players can zoom out well past the classic `15x12` density to inspect larger regional or hemispheric theater overviews cleanly.

### 3.2 Continuous Smooth Mouse-Wheel Zooming
- Replace the discrete integer step in `MapViewportWidget::handleMouseWheel` with a continuous floating-point zoom factor (e.g. `float tileScreenPixels`, clamped smoothly between `[minTilePixels, maxClassicTilePixels]`, where `maxClassicTilePixels = 16.0f * maxZoomScale`).
- Mouse-wheel ticks apply multiplicative or logarithmic zoom steps anchored on the exact world tile coordinate beneath the cursor (`_camera.getMouseScreenX()`, `_camera.getMouseScreenY()`), optionally smoothed with short frame-rate-independent interpolation.
- Dynamic `MapViewportWidget::getVisibleTilesW()` / `getVisibleTilesH()` compute visible tile spans directly from `viewportRect.w / tileScreenPixels` and `viewportRect.h / tileScreenPixels`, keeping edge scrolling, clamping, mouse picking, and `MiniMapWidget`'s white viewport rectangle exact at every continuous zoom level and window aspect ratio.

### 3.3 Preserving Classic `View` Menu Zoom Presets
- Retain all classic entries in `GameMenu` ([GameMenu.cpp](file:///Users/maxime/Projects/Viceroy/src/viceroy/src/widgets/GameMenu.cpp)) and `ActionId` ([GameScreen.cpp](file:///Users/maxime/Projects/Viceroy/src/viceroy/src/screens/GameScreen.cpp)):
  - `Zoom In (Z)` / `Zoom Out (X)`
  - `Zoom Level 15 x 12` (Level `0`, `16px` DOS tile equivalence)
  - `Zoom Level 30 x 24` (Level `1`, `8px` DOS tile equivalence)
  - `Zoom Level 60 x 48` (Level `2`, `4px` DOS tile equivalence)
  - `Zoom Level 120 x 96` (Level `3`, `2px` DOS tile equivalence)
- Selecting a `View` menu preset snaps the continuous camera zoom factor directly to that canonical DOS tile density (`16 * maxZoomScale / (1 << level)`), centered appropriately and syncing the nearest discrete `zoomLevel` (`0..3`) back to `GameState` for binary `.SAV` round-trip compatibility.

---

## 4. Architecture Goal 3: Fullscreen vs. Windowed (Floating Overlay) In-Game Sub-Screens

### 4.1 Configurable Presentation Mode
Add a persistent display option letting players choose between two presentation modes for **all screens invoked from inside an active game session** (`GameScreen`):
- **Scope of Sub-Screens:**
  - Management screens: `ColonyScreen`, `EuropeScreen`
  - Reference & scoring screens: `ColonizopediaScreen`, `ScoreScreen`
  - All Adviser screens (`F1`–`F9`): `TerrainInfoScreen`, `ReligiousAdviserScreen`, `CongressScreen`, `LaborAdviserScreen`, `EconomicAdviserScreen`, `ColonyAdviserScreen`, `NavalAdviserScreen`, `ForeignAffairsScreen`, `IndianAdviserScreen`
- *(Standalone top-level flow screens—`OpeningCinematicScreen`, `MainMenuScreen`, `NewGameScreen`, `LoadGameScreen`—remain full-window framed.)*

### 4.2 Mode Behavior
1. **Fullscreen Mode (Classic Aspect-Corrected):**
   - Renders the sub-screen scaled uniformly to fill the full physical window height/width (aspect-corrected `320x200`, centered with clean `PaletteIndex::Black` letterbox/pillarbox framing on non-16:10 displays).
2. **Windowed Mode (Floating Overlay Sized by `uiScale`):**
   - Keeps the underlying `GameScreen` (live world map, `SidePanelWidget`, and top `GameMenu`) visible in the background.
   - Renders the sub-screen inside a centered floating window sized explicitly from the **UI scaling multiplier**:
     $$\text{windowW} = 320 \times \text{uiScale}, \quad \text{windowH} = 200 \times \text{uiScale}$$
     (clamped dynamically to fit inside the available client area below the menu bar if `uiScale` exceeds physical window capacity).
   - Frames the floating window with a drop shadow and bevel/wood border rendered strictly using palette indices from `VICEROY.PAL` (`PaletteConstants.h`, e.g., `Black`, `WoodShadow`, `BrownHighlight`, matching `WindowFrameRenderer` conventions).
   - Modal dialogs spawned by a windowed sub-screen (e.g. Colony build queue, rush buy, Europe purchases, profession selection) render relative to or above that floating sub-screen using the same `uiScale`.

### 4.3 Engine Prerequisites
- **Screen-Origin Viewport Transform in `Screen`:** Extend `Screen` drawing and hit-testing primitives (`getOriginX()`, `getOriginY()`, `getScaleX()`, `getScaleY()`, mouse screen-to-virtual coordinate conversion) so any existing `320x200`-authored sub-screen renders and handles mouse clicks identically whether originating at `(0, 0)` (fullscreen) or `(originX, originY)` (centered floating window).
- **Stacked Screen Compositing in `ScreenManager`:** When the top screen on `ScreenManager` runs in windowed mode, render underlying non-fullscreen background screens (`GameScreen`) first before rendering the active floating sub-screen and its drop shadow.

---

## 5. Recommended Post-1.0 Implementation Sequence

1. **Milestone A — Centralized `DisplayMetrics` & Coordinate Conversion:** Introduce `DisplayMetrics` on `ScreenManager` / `Screen` with explicit `outputSize`, `uiScale`, viewport origin `(originX, originY)`, and unified window-to-output mouse mapping; migrate `DialogRenderer` and existing screens to query `Screen` rather than dividing by `320.0f` / `200.0f`.
2. **Milestone B — Responsive Overworld Shell (`GameMenu` + `SidePanelWidget` + `MapViewportWidget`):** Anchor `GameMenu` `COLONIZOPEDIA` to the right edge and let `MapViewportWidget` fill `[0, sidePanel.screenX) x [menuBarBottom, screenH)` with aspect-corrected square tiles.
3. **Milestone C — Aspect-Corrected Continuous Camera Zoom:** Upgrade `MapCameraController` and `MapViewportWidget` to continuous `tileScreenPixels` with cursor-anchored smooth mouse-wheel zooming, aspect-corrected DOS max zoom-in, `View` menu preset snapping, and dynamic `MiniMapWidget` viewport calculation.
4. **Milestone D — Windowed Sub-Screen Presentation:** Add `uiScale`-driven `Fullscreen` vs. `Windowed` toggle, `ScreenManager` under-layer compositing, and floating window framing using `VICEROY.PAL` palette colors.

*(Note: New UI options and menu entries introduced by these milestones—such as `GAME.TXT` / `MENU.TXT` extensions and local configuration vs. per-save persistence—will build upon the non-destructive `*.EXT` overlay and configuration split outlined in [asset-and-save-extension-roadmap.md](asset-and-save-extension-roadmap.md).)*
