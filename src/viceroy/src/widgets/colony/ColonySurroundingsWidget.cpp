#include "widgets/colony/ColonySurroundingsWidget.h"
#include "screens/ColonyScreen.h"
#include "models/Colony.h"
#include "AssetManager.h"
#include "PaletteConstants.h"
#include "rendering/RenderUtils.h"
#include "rendering/TileRenderer.h"
#include "colonize/SpriteIndex.h"
#include "colonize/GameData.h"

#include <algorithm>
#include <cmath>

namespace Viceroy {

ColonySurroundingsWidget::ColonySurroundingsWidget(ColonyScreen& screen)
    : _screen(screen) {
}

void ColonySurroundingsWidget::render(SDL_Renderer* renderer, const Colonize::ColonyData& colony, const Colony& colonyModel, float scaleX, float scaleY) {
    // 1. WOODTILE.SS tiled background (199..319, 7..127)
    _screen.fillTiledRect(SDL_Rect{199, 7, 121, 121}, "WOODTILE.SS", 0);

    // 2. Centered 72x72 mini-map box (224..295, 32..103) with 1px black outline (223, 31, 74, 74)
    const SDL_Color blackCol = _screen.getColor(PaletteIndex::Black);
    const SDL_Color greenBorder = _screen.getColor(PaletteIndex::SelectionGreen);

    drawStrokedRect(renderer, blackCol, 1, 223, 31, 74, 74, scaleX, scaleY);

    // 3. Render 3x3 tiles (each 24x24)
    auto renderRowYields = [&](int yieldCount, size_t yieldSprite, int xStart, int targetRight, int yPos) {
        if (yieldCount <= 0) return;
        int spacing = (yieldCount > 1) ? std::max(1, (targetRight - xStart) / (yieldCount - 1)) : 0;
        for (int k = 0; k < yieldCount; ++k) {
            int x = (yieldCount == 1) ? xStart : (xStart + k * spacing);
            _screen.drawSprite(renderer, "ICONS.SS", yieldSprite, x, yPos, scaleX, scaleY);
        }
    };

    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            const int tx = colony.x + dx;
            const int ty = colony.y + dy;
            const int px = 224 + (dx + 1) * 24;
            const int py = 32 + (dy + 1) * 24;

            SDL_Rect tileDst{
                static_cast<int>(std::lround(px * scaleX)),
                static_cast<int>(std::lround(py * scaleY)),
                static_cast<int>(std::lround(24.0f * scaleX)),
                static_cast<int>(std::lround(24.0f * scaleY))
            };

            // Render map tile with full authentic rendering pipeline (base, blending, shorelines, features, improvements, prime resources, roads)
            if (_screen._gameState && _screen._assetManager && tx >= 0 && tx < Colonize::MAP_WIDTH && ty >= 0 && ty < Colonize::MAP_HEIGHT) {
                TileRenderer::renderTile(renderer, *_screen._assetManager, *_screen._gameState, _screen._terrainBlender, tx, ty, tileDst);
            }

            // Indian land: Native Totem Pole icon on unworked Indian-claimed tiles without prime resources
            if (_screen._gameState && (dx != 0 || dy != 0)) {
                int offsetIdx = Colony::getTileIndexFromOffset(dx, dy);
                if (offsetIdx < 0 || !colonyModel.isTileWorked(offsetIdx)) {
                    uint8_t l0Byte = _screen._gameState->getTile(0, tx, ty).full;
                    bool isWater = (l0Byte & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
                    if (!isWater) {
                        bool isIndianClaimed = false;
                        for (const auto& tribe : _screen._gameState->getTribes()) {
                            if (tribe.population > 0 && std::abs(tribe.x - tx) <= 1 && std::abs(tribe.y - ty) <= 1) {
                                isIndianClaimed = true;
                                break;
                            }
                        }
                        if (isIndianClaimed) {
                            int primeRes = TileRenderer::getResourceSpriteIndex(*_screen._gameState, tx, ty);
                            if (primeRes < 0) {
                                _screen.drawSprite(renderer, "ICONS.SS", 108, px + 8, py + 4, scaleX, scaleY);
                            }
                        }
                    }
                }
            }

            // Center Tile (Colony itself)
            if (dx == 0 && dy == 0) {
                auto centerYields = colonyModel.calculateCenterTileYield();
                for (size_t i = 0; i < centerYields.size(); ++i) {
                    int yieldCount = centerYields[i].count;
                    size_t yieldSprite = centerYields[i].spriteIndex;
                    if (yieldCount > 0) {
                        int yPos = (i == 0) ? (py + 2) : (py + 11);
                        int targetRight = (i == 0) ? (px + 17) : (px + 16);
                        renderRowYields(yieldCount, yieldSprite, px + 2, targetRight, yPos);
                    }
                }
            } else {
                // Surrounding worked tiles
                int offsetIdx = Colony::getTileIndexFromOffset(dx, dy);
                if (offsetIdx >= 0 && offsetIdx < 8 && colonyModel.isTileWorked(offsetIdx)) {
                    auto tileYield = colonyModel.calculateWorkedTileYield(offsetIdx);
                    int yieldCount = tileYield.count;
                    size_t yieldSprite = tileYield.spriteIndex;

                    // 1. Resource yields top-aligned at py + 1, spanning from px + 1 to px + 15 across the tile
                    if (yieldCount > 0) {
                        renderRowYields(yieldCount, yieldSprite, px + 1, px + 15, py + 1);
                    }

                    // 2. Colonist worker sprite drawn AFTER resources, with feet inside tile (py + 6 for 16px sprite, py + 8 for lumberjack), with 2px drop shadow
                    int citizenIdx = colonyModel.getWorkerCitizenIndex(offsetIdx);
                    int workerSprite = 100;
                    if (citizenIdx >= 0 && citizenIdx < 32) {
                        workerSprite = _screen.getCitizenSpriteIndex(colony.profession[citizenIdx]);
                    }
                    int workerX = px + 14;
                    int workerY = py + 6;
                    if (workerSprite == 86 || (citizenIdx >= 0 && colony.occupation[citizenIdx] == 5)) {
                        // Wide lumberjack with sawhorse/shelter fits within 24x24 tile at (px+2, py+8)
                        workerX = px + 2;
                        workerY = py + 8;
                    } else if (workerSprite == 100 || (citizenIdx >= 0 && (colony.occupation[citizenIdx] == 8 || colony.occupation[citizenIdx] == 3))) {
                        workerX = px + 12;
                        workerY = py + 6;
                    }
                    _screen.drawSpriteShadow(renderer, "ICONS.SS", workerSprite, workerX, workerY, 2, scaleX, scaleY);

                    // 3. Bright green border around worked tile ONLY if the corresponding colonist is active and selected
                    if (_screen._activeUnitType == ColonyScreen::ActiveUnitType::Citizen && citizenIdx >= 0 && citizenIdx == _screen._selectedCitizenIndex) {
                        SDL_Color rectColor = (_screen._focusTarget == ColonyScreen::FocusTarget::MiniMapTile) ? _screen.getFlashColor() : greenBorder;
                        _screen.drawStrokedRect(SDL_Rect{px, py, 24, 24}, rectColor, 1, true);
                    }
                }
            }
        }
    }


}

} // namespace Viceroy
