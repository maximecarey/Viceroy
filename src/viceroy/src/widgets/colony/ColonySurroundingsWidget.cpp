#include "widgets/colony/ColonySurroundingsWidget.h"
#include "AssetManager.h"
#include "PaletteConstants.h"
#include "colonize/GameData.h"
#include "colonize/SpriteIndex.h"
#include "models/Colony.h"
#include "game/NativeSystem.h"
#include "rendering/EntityRenderer.h"
#include "rendering/RenderUtils.h"
#include "rendering/SettlementRenderer.h"
#include "rendering/TileRenderer.h"
#include "screens/ColonyScreen.h"

#include <algorithm>
#include <cmath>

namespace Viceroy {

ColonySurroundingsWidget::ColonySurroundingsWidget(ColonyScreen &screen)
    : _screen(screen) {}

void ColonySurroundingsWidget::render(SDL_Renderer *renderer,
                                      const Colonize::ColonyData &colony,
                                      const Colony &colonyModel, float scaleX,
                                      float scaleY) {
  // 1. WOODTILE.SS tiled background (199..319, 7..127)
  _screen.fillTiledRect(SDL_Rect{199, 7, 121, 121}, "WOODTILE.SS", 0);

  // 2. Centered 72x72 mini-map box (224..295, 32..103) with 1px black outline
  // (223, 31, 74, 74)
  const SDL_Color blackCol = _screen.getColor(PaletteIndex::Black);
  const SDL_Color greenBorder = _screen.getColor(PaletteIndex::SelectionGreen);

  drawStrokedRect(renderer, blackCol, 1, 223, 31, 74, 74, scaleX, scaleY);

  // Pass 1: Render all 9 map tiles (terrain, blending, shorelines, features,
  // improvements, Indian totems)
  for (int dy = -1; dy <= 1; ++dy) {
    for (int dx = -1; dx <= 1; ++dx) {
      const int tx = colony.x + dx;
      const int ty = colony.y + dy;
      const int px = 224 + (dx + 1) * 24;
      const int py = 32 + (dy + 1) * 24;

      SDL_Rect tileDst{static_cast<int>(std::lround(px * scaleX)),
                       static_cast<int>(std::lround(py * scaleY)),
                       static_cast<int>(std::lround(24.0f * scaleX)),
                       static_cast<int>(std::lround(24.0f * scaleY))};

      // Render map tile with full authentic rendering pipeline (base, blending,
      // shorelines, features, improvements, prime resources, roads)
      if (_screen._gameState && _screen._assetManager && tx >= 0 &&
          tx < _screen._gameState->getMapWidth() && ty >= 0 &&
          ty < _screen._gameState->getMapHeight()) {
        TileRenderer::renderTile(renderer, *_screen._assetManager,
                                 *_screen._gameState, _screen._terrainBlender,
                                 tx, ty, tileDst, true, true, true, 24);
      }

      // Indian land: Native Totem Pole icon on unworked Indian-claimed tiles
      // using exact MS-DOS VICEROY.EXE rules (0x26479..0x264af, 0x0a846..0x0a97b).
      if (_screen._gameState && (dx != 0 || dy != 0)) {
        int offsetIdx = Colony::getTileIndexFromOffset(dx, dy);
        if ((offsetIdx < 0 || !colonyModel.isTileWorked(offsetIdx)) &&
            !NativeSystem::isTileBlockedForColonyTotem(*_screen._gameState,
                                                       colony, tx, ty) &&
            NativeSystem::getIndianLandClaimTribe(*_screen._gameState, colony,
                                                  tx, ty) >= 0) {
          _screen.drawSprite(renderer, "ICONS.SS", 108, px + 8, py + 4, scaleX,
                             scaleY);
        }
      }
    }
  }

  // Pass 2: Center Tile (Colony settlement & center yields)
  {
    const int px = 224 + 1 * 24;
    const int py = 32 + 1 * 24;

    // 1. Render authentic colony settlement building / stockade sprite
    // (ICONS.SS) scaled to 24x24 tile (1.5x)
    int stockadeLevel = colony.buildings.stockade;
    auto iconsSS =
        _screen._iconsSheet
            ? _screen._iconsSheet
            : (_screen._assetManager
                   ? _screen._assetManager->loadSpriteSheet("ICONS.SS")
                   : nullptr);
    if (iconsSS) {
      ColonyRenderOptions opts;
      opts.zoomFactor = 1.5f;
      opts.scaleX = scaleX;
      opts.scaleY = scaleY;
      opts.centerOverCell = true;
      opts.cellW = 24;
      opts.cellH = 24;
      SettlementRenderer::renderColony(renderer, *iconsSS,
                                       static_cast<uint8_t>(stockadeLevel),
                                       colony.nation, px, py, opts);
    }

    // 2. Render center tile production yields using exact MS-DOS layout (0x2652e..0x2657a)
    const bool showLabelsOrNumbers =
        _screen.isAlwaysShowingNumbers() ||
        (_screen._gameState && _screen._gameState->isColonyLabelsOnCargoAndTerrainEnabled());
    auto centerYields = colonyModel.calculateCenterTileYield();
    for (size_t i = 0; i < centerYields.size(); ++i) {
      int yieldCount = centerYields[i].count;
      size_t yieldSprite = centerYields[i].spriteIndex;
      if (yieldCount > 0) {
        const int drawY = (i == 0) ? py : (py + 13);
        _screen.drawDosResourceIcons(renderer, "ICONS.SS", yieldSprite,
                                     yieldCount, px, drawY, 24, 16,
                                     showLabelsOrNumbers, scaleX,
                                     scaleY);
      }
    }
  }

  // Pass 3: Surrounding worked tiles (workers, and resource icons/numbers drawn
  // AFTER the colony is drawn)
  const bool showSurroundingNumbers =
      _screen.isAlwaysShowingNumbers() ||
      (_screen._gameState && _screen._gameState->isColonyLabelsOnCargoAndTerrainEnabled());
  for (int dy = -1; dy <= 1; ++dy) {
    for (int dx = -1; dx <= 1; ++dx) {
      if (dx == 0 && dy == 0)
        continue;

      const int px = 224 + (dx + 1) * 24;
      const int py = 32 + (dy + 1) * 24;

      int offsetIdx = Colony::getTileIndexFromOffset(dx, dy);
      if (offsetIdx >= 0 && offsetIdx < 8 &&
          colonyModel.isTileWorked(offsetIdx)) {
        auto tileYield = colonyModel.calculateWorkedTileYield(offsetIdx);
        int yieldCount = tileYield.count;
        size_t yieldSprite = tileYield.spriteIndex;

        // 1. Resource icons and numbers drawn AFTER the center colony
        // settlement using exact MS-DOS layout (0x265cd..0x265f0)
        if (yieldCount > 0) {
          const int centerWidth = (yieldCount <= 2) ? 24 : 16;
          _screen.drawDosResourceIcons(renderer, "ICONS.SS", yieldSprite,
                                       yieldCount, px, py, 24, centerWidth,
                                       showSurroundingNumbers, scaleX,
                                       scaleY);
        }

        // 2. Colonist worker sprite drawn ABOVE the resource icons, with feet
        // inside tile (py + 6 grounding feet at py + 21), with 2px drop shadow
        int citizenIdx = colonyModel.getWorkerCitizenIndex(offsetIdx);
        int workerSprite = 100;
        if (citizenIdx >= 0 && citizenIdx < 32) {
          workerSprite =
              _screen.getCitizenSpriteIndex(colony.profession[citizenIdx]);
        }
        int workerX = (dy == -1) ? (px + 13) : (px + 14);
        int workerY = py + 6;
        _screen.drawSpriteShadow(renderer, "ICONS.SS", workerSprite, workerX,
                                 workerY, 2, scaleX, scaleY);

        // 3. Bright green border around worked tile ONLY if the corresponding
        // colonist is active and selected
        if (_screen._focusTarget != ColonyScreen::FocusTarget::None &&
            _screen._activeUnitType == ColonyScreen::ActiveUnitType::Citizen &&
            citizenIdx >= 0 && citizenIdx == _screen._selectedCitizenIndex) {
          SDL_Color rectColor =
              (_screen._focusTarget == ColonyScreen::FocusTarget::MiniMapTile)
                  ? _screen.getFlashColor()
                  : greenBorder;
          _screen.drawStrokedRect(SDL_Rect{px, py, 24, 24}, rectColor, 1, true);
        }
      }
    }
  }
}

} // namespace Viceroy
