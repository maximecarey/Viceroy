#include "widgets/colony/ColonyMiddleSectionWidget.h"
#include "screens/ColonyScreen.h"
#include "models/Colony.h"
#include "AssetManager.h"
#include "PaletteConstants.h"
#include "EntityRenderer.h"
#include "rendering/RenderUtils.h"
#include "colonize/GameData.h"
#include "game/MovementSystem.h"

#include <algorithm>
#include <cmath>

namespace Viceroy {

namespace {

constexpr int kDockStartX = 130;
constexpr int kDockStartY = 146;
constexpr int kMaxDockShips = 4;
constexpr int kMiniBoatStartX = 124;
constexpr int kMiniBoatStartY = 139;
constexpr int kMiniBoatMaxX = 201;
constexpr int kMiniBoatStepX = 4;
constexpr int kMiniBoatStepY = 5;
constexpr int kCargoSlotStartX = 128;
constexpr int kCargoSlotY = 165;
constexpr int kCargoSlotSpacing = 12;

} // namespace

ColonyMiddleSectionWidget::ColonyMiddleSectionWidget(ColonyScreen& screen)
    : _screen(screen) {
}

void ColonyMiddleSectionWidget::render(SDL_Renderer* renderer, const Colonize::ColonyData& colony, const Colony& colonyModel, float scaleX, float scaleY) {
    // Render COLONY.PIK scenic top slice (0, 0, 320, 58) to (0, 128, 320, 58)
    if (_screen._assetManager) {
        auto pik = _screen._assetManager->loadPicture("COLONY.PIK");
        if (pik && pik->texture) {
            SDL_Rect srcRect{0, 0, 320, 58};
            SDL_Rect dstRect{
                0,
                static_cast<int>(std::lround(128.0f * scaleY)),
                static_cast<int>(std::lround(320.0f * scaleX)),
                static_cast<int>(std::lround(58.0f * scaleY))
            };
            SDL_RenderCopy(renderer, pik->texture, &srcRect, &dstRect);
        }
    }

    const SDL_Color whiteCol = _screen.getColor(PaletteIndex::White);
    const SDL_Color lightBlueCol = _screen.getColor(PaletteIndex::LightBlue);
    const SDL_Color greenBorder = _screen.getColor(PaletteIndex::SelectionGreen);
    const SDL_Color inactiveBorder = _screen.getColor(PaletteIndex::InactiveBorder);

    // 1. Left Box (x = 0..119): Sentiment & Colonists
    // Rebel Sentiment (Betsy Ross Flag + 8% (0))
    uint32_t rebels = colony.rebelDividend;
    uint32_t divisor = colony.rebelDivisor;
    int solPct = (divisor > 0) ? static_cast<int>(rebels * 100 / divisor) : 0;
    solPct = std::clamp(solPct, 0, 100);
    int rebelColonists = (colony.population * solPct) / 100;

    _screen.drawSprite(renderer, "ICONS.SS", 123, 2, 132, scaleX, scaleY); // Rebel Flag at x=2
    std::string rebelStr = std::to_string(solPct) + "% (" + std::to_string(rebelColonists) + ")";
    _screen.drawTextVirtual(rebelStr, 19, 133, whiteCol, FontType::Tiny, TextAlign::Left);

    // Loyalist Sentiment (Crown + 92% (1))
    int loyalPct = 100 - solPct;
    int loyalCount = std::max(0, static_cast<int>(colony.population) - rebelColonists);
    std::string crownStr = std::to_string(loyalPct) + "% (" + std::to_string(loyalCount) + ")";
    _screen.drawTextVirtual(crownStr, 100, 133, whiteCol, FontType::Tiny, TextAlign::Right);
    _screen.drawSprite(renderer, "ICONS.SS", 124, 104, 132, scaleX, scaleY); // Crown at x=104

    // Working Colonists on grass
    int citizenSlot = 0;
    auto iconsSS = _screen._iconsSheet ? _screen._iconsSheet : (_screen._assetManager ? _screen._assetManager->loadSpriteSheet("ICONS.SS") : nullptr);
    for (int i = 0; i < static_cast<int>(colony.population); ++i) {
        int colonistX = 2 + citizenSlot * 12;
        int colonistY = 143;
        int colonistSprite = _screen.getCitizenSpriteIndex(colony.profession[i]);

        _screen.drawSprite(renderer, "ICONS.SS", colonistSprite, colonistX, colonistY, scaleX, scaleY);

        int sW = 6, sH = 16;
        if (iconsSS && iconsSS->data && colonistSprite >= 0 && static_cast<size_t>(colonistSprite) < iconsSS->data->getSpriteCount()) {
            sW = iconsSS->data->getSprite(static_cast<size_t>(colonistSprite)).getWidth();
            sH = iconsSS->data->getSprite(static_cast<size_t>(colonistSprite)).getHeight();
        }

        if (_screen._activeUnitType == ColonyScreen::ActiveUnitType::Citizen && i == _screen._selectedCitizenIndex) {
            SDL_Color rectColor = (_screen._focusTarget == ColonyScreen::FocusTarget::GrassCitizen) ? _screen.getFlashColor() : greenBorder;
            _screen.drawStrokedRect(SDL_Rect{colonistX - 1, colonistY, sW + 2, sH}, rectColor, 1, true);
        }
        citizenSlot++;
    }

    // Stationed soldier(s) on grass (raised by 1px to y = 142)
    auto militaryUnits = _screen.getColonyMilitaryUnitIndices(colony);
    int milSlot = 0;
    for (size_t m = 0; m < militaryUnits.size(); ++m) {
        int soldierX = 2 + (citizenSlot + milSlot) * 12 + 3;
        if (soldierX + 12 > 120) break;
        int soldierY = 143;
        const auto& unit = _screen._gameState->getUnits()[militaryUnits[m]];
        int unitSprite = EntityRenderer::getUnitSpriteIndex(unit);

        _screen.drawSprite(renderer, "ICONS.SS", unitSprite, soldierX, soldierY, scaleX, scaleY);

        int sW = 8, sH = 16;
        if (iconsSS && iconsSS->data && unitSprite >= 0 && static_cast<size_t>(unitSprite) < iconsSS->data->getSpriteCount()) {
            sW = iconsSS->data->getSprite(static_cast<size_t>(unitSprite)).getWidth();
            sH = iconsSS->data->getSprite(static_cast<size_t>(unitSprite)).getHeight();
        }

        if (_screen._activeUnitType == ColonyScreen::ActiveUnitType::MilitaryUnit && static_cast<int>(m) == _screen._selectedMilitaryUnitIndex) {
            SDL_Color rectColor = (_screen._focusTarget == ColonyScreen::FocusTarget::GrassSoldier) ? _screen.getFlashColor() : greenBorder;
            _screen.drawStrokedRect(SDL_Rect{soldierX - 1, soldierY, sW + 2, sH}, rectColor, 1, true);
        }
        milSlot++;
    }

    // Per-turn colony production icons at y = 162
    int totalFood = colonyModel.calculateGrossFoodProduction();

    int nextProdX = 4;
    for (int k = 0; k < totalFood; ++k) {
        int foodX = 4 + k * 8;
        _screen.drawSprite(renderer, "ICONS.SS", 22, foodX, 162, scaleX, scaleY);
    }
    if (totalFood > 0) {
        nextProdX = 4 + totalFood * 8 + 3;
    }

    // Crosses: calculated dynamically via colonyModel
    int crossCount = colonyModel.calculateCrossProduction();
    for (int c = 0; c < crossCount; ++c) {
        _screen.drawSprite(renderer, "ICONS.SS", 56, nextProdX, 162, scaleX, scaleY); // Cross
        nextProdX += 14;
    }

    // Liberty Bells: calculated dynamically via colonyModel
    int bellCount = colonyModel.calculateBellProduction();
    for (int b = 0; b < bellCount; ++b) {
        _screen.drawSprite(renderer, "ICONS.SS", 62, nextProdX, 162, scaleX, scaleY); // Liberty Bell
        nextProdX += 14;
    }

    // 2. Middle Box (x = 120..205): Harbor Pier, Dock Units & Cargo Holds
    auto dockUnits = _screen.getColonyDockUnitIndices(colony);
    if (dockUnits.empty()) {
        std::string noShipsText = _screen.getLabel("MISC", 11, "No Ships In Port");
        _screen.drawTextVirtual(noShipsText, 163, 132, lightBlueCol, FontType::Tiny, TextAlign::Center);
        // All 6 cargo bays on the pier are unavailable (wooden crates with diagonal X, Sprite 122)
        for (int s = 0; s < 6; ++s) {
            _screen.drawSprite(renderer, "ICONS.SS", 122, kCargoSlotStartX + s * kCargoSlotSpacing, kCargoSlotY, scaleX, scaleY);
        }
    } else {
        if (_screen._selectedDockUnitIndex < 0 || _screen._selectedDockUnitIndex >= static_cast<int>(dockUnits.size())) {
            _screen._selectedDockUnitIndex = 0;
        }
        const auto& activeUnit = _screen._gameState->getUnits()[dockUnits[_screen._selectedDockUnitIndex]];
        std::string loadingPrefix = _screen.getLabel("MISC", 23, "Loading");
        std::string loadingText = loadingPrefix + ": " + _screen.getShipOrWagonName(activeUnit.type);
        _screen.drawTextVirtual(loadingText, 163, 132, lightBlueCol, FontType::Tiny, TextAlign::Center);

        // Flashing selection rectangle (White <-> SelectionGreen every second)
        uint32_t ticks = SDL_GetTicks();
        bool flashWhite = ((ticks / 500) % 2) == 0;
        SDL_Color flashColor = flashWhite ? whiteCol : greenBorder;

        // Render large dock icons (up to 4)
        int curShipX = kDockStartX;
        int maxDock = std::min<int>(kMaxDockShips, static_cast<int>(dockUnits.size()));
        for (int i = 0; i < maxDock; ++i) {
            const auto& u = _screen._gameState->getUnits()[dockUnits[i]];
            int spriteIdx = EntityRenderer::getUnitSpriteIndex(u);
            int spriteW = 14;
            int spriteH = 16;
            if (iconsSS && iconsSS->data && spriteIdx >= 0 && static_cast<size_t>(spriteIdx) < iconsSS->data->getSpriteCount()) {
                spriteW = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx)).getWidth();
                spriteH = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx)).getHeight();
            }

            // Draw unit sprite
            _screen.drawSprite(renderer, "ICONS.SS", spriteIdx, curShipX, kDockStartY, scaleX, scaleY);

            const Colonize::Palette* pal = _screen._assetManager ? _screen._assetManager->getDefaultPalette().get() : nullptr;
            SDL_Color nationColor = EntityRenderer::getUnitNationColor(u, pal, _screen._gameData.get());
            SDL_Color blackCol = _screen.getColor(PaletteIndex::Black);
            int badgeX = curShipX + 5;
            int badgeY = 145;
            if (static_cast<Colonize::UnitType>(u.type) == Colonize::UnitType::WagonTrain) {
                badgeX = curShipX + 6;
                badgeY = 147;
            }
            _screen.drawFilledRect(SDL_Rect{badgeX, badgeY, 7, 4}, blackCol);
            _screen.drawFilledRect(SDL_Rect{badgeX + 1, badgeY + 1, 5, 2}, nationColor);

            // Flashing selection border if selected
            if (i == _screen._selectedDockUnitIndex) {
                _screen.drawStrokedRect(SDL_Rect{curShipX - 1, kDockStartY - 1, spriteW + 2, spriteH + 2}, flashColor, 1, true);
            }

            curShipX += spriteW + 1;
        }

        // Render overflow units (index >= 4) as 3x4 mini boat icons
        if (dockUnits.size() > kMaxDockShips) {
            int boatX = kMiniBoatStartX;
            int boatY = kMiniBoatStartY;
            for (size_t i = kMaxDockShips; i < dockUnits.size(); ++i) {
                if (boatY > kMiniBoatStartY + 2 * kMiniBoatStepY) break;
                _screen.drawMiniBoat(renderer, boatX, boatY, scaleX, scaleY);
                if (static_cast<int>(i) == _screen._selectedDockUnitIndex) {
                    _screen.drawStrokedRect(SDL_Rect{boatX - 1, boatY - 1, 5, 6}, flashColor, 1, true);
                }
                boatX += kMiniBoatStepX;
                if (boatX + 3 > kMiniBoatMaxX) {
                    boatX = kMiniBoatStartX;
                    boatY += kMiniBoatStepY;
                }
            }
        }

        // Render 6 cargo spots on pier (w = 10, h = 12)
        int capacity = _screen.getUnitCargoCapacity(activeUnit.type);
        auto contained = _screen._gameData ?
            MovementSystem::getContainedUnits(*_screen._gameState, *_screen._gameData, dockUnits[_screen._selectedDockUnitIndex]) :
            MovementSystem::getContainedUnits(*_screen._gameState, dockUnits[_screen._selectedDockUnitIndex]);
        size_t passengerIdx = 0;

        for (int s = 0; s < 6; ++s) {
            int slotX = kCargoSlotStartX + s * kCargoSlotSpacing;
            int slotY = kCargoSlotY;
            if (s >= capacity) {
                // Unavailable cargo hold: Sprite 122 (wooden crate with diagonal X)
                _screen.drawSprite(renderer, "ICONS.SS", 122, slotX, slotY, scaleX, scaleY);
            } else {
                // Available cargo hold: commodity cargo if within holdsOccupied, else embarked passenger unit
                if (s < activeUnit.holdsOccupied && activeUnit.cargoHold[s] > 0) {
                    uint8_t qty = activeUnit.cargoHold[s];
                    uint8_t cargoType = activeUnit.getCargoItem(s);
                    size_t resSprite = (qty >= 100) ? (22 + cargoType) : (38 + cargoType);
                    _screen.drawSprite(renderer, "ICONS.SS", resSprite, slotX + 1, slotY, scaleX, scaleY);
                } else if (passengerIdx < contained.size()) {
                    int pUnitIdx = contained[passengerIdx++];
                    const auto& pu = _screen._gameState->getUnits()[pUnitIdx];
                    int spriteIdx = EntityRenderer::getUnitSpriteIndex(pu);
                    if (spriteIdx >= 0) {
                        _screen.drawSprite(renderer, "ICONS.SS", spriteIdx, slotX + 1, slotY, scaleX, scaleY);
                    }
                }
            }
        }
    }

    // 3. Right Box (x = 206..303):
    const SDL_Color blackCol = _screen.getColor(PaletteIndex::Black);
    if (_screen._activeViewMode == 0) {
        // Tab 0 (Top button): Resource Output Tab (Authentic DOS Two-Row Production Icons)
        auto deltas = colonyModel.calculateTurnProduction();

        // Row 1 (y = 136): Raw crops & minerals
        const int row1Cargos[] = {
            static_cast<int>(Colonize::CargoType::Sugar),
            static_cast<int>(Colonize::CargoType::Tobacco),
            static_cast<int>(Colonize::CargoType::Cotton),
            static_cast<int>(Colonize::CargoType::Furs),
            static_cast<int>(Colonize::CargoType::Ore),
            static_cast<int>(Colonize::CargoType::Silver)
        };
        int curX1 = 212;
        for (int c : row1Cargos) {
            int prod = deltas[c];
            if (prod > 0) {
                size_t spriteIdx = 22 + c;
                for (int k = 0; k < prod; ++k) {
                    _screen.drawSprite(renderer, "ICONS.SS", spriteIdx, curX1, 136, scaleX, scaleY);
                    curX1 += 11;
                }
                curX1 += 4; // Gap between commodity groups
            }
        }

        // Row 2 (y = 163..166): Lumber, Hammers & Manufactured goods
        int curX2 = 212;
        int lumberIdx = static_cast<int>(Colonize::CargoType::Lumber);
        int lumberProd = deltas[lumberIdx];
        if (lumberProd > 0) {
            size_t spriteIdx = 22 + lumberIdx;
            for (int k = 0; k < lumberProd; ++k) {
                _screen.drawSprite(renderer, "ICONS.SS", spriteIdx, curX2, 166, scaleX, scaleY);
                curX2 += 11;
            }
            curX2 += 4;
        }

        int hammers = colonyModel.calculateHammerProduction();
        if (hammers > 0) {
            for (int k = 0; k < hammers; ++k) {
                _screen.drawSprite(renderer, "ICONS.SS", 54, curX2, 163, scaleX, scaleY);
                curX2 += 10;
            }
            curX2 += 4;
        }

        const int row2Manufactured[] = {
            static_cast<int>(Colonize::CargoType::Rum),
            static_cast<int>(Colonize::CargoType::Cigars),
            static_cast<int>(Colonize::CargoType::Cloth),
            static_cast<int>(Colonize::CargoType::Coats),
            static_cast<int>(Colonize::CargoType::Tools),
            static_cast<int>(Colonize::CargoType::Muskets),
            static_cast<int>(Colonize::CargoType::TradeGoods)
        };
        for (int c : row2Manufactured) {
            int prod = deltas[c];
            if (prod > 0) {
                size_t spriteIdx = 22 + c;
                for (int k = 0; k < prod; ++k) {
                    _screen.drawSprite(renderer, "ICONS.SS", spriteIdx, curX2, 163, scaleX, scaleY);
                    curX2 += 11;
                }
                curX2 += 4;
            }
        }
    } else if (_screen._activeViewMode == 1) {
        // Tab 1 (Middle button): Military units list ("Units Present")
        std::string unitsPresentText = _screen.getLabel("CMISC", 1, "Units Present");
        _screen.drawTextVirtual(unitsPresentText, 255, 132, lightBlueCol, FontType::Tiny, TextAlign::Center);

        auto milUnits = _screen.getColonyMilitaryUnitIndices(colony);
        const Colonize::Palette* pal = _screen._assetManager ? _screen._assetManager->getDefaultPalette().get() : nullptr;

        // First row of units bottom-aligned to y = 174
        int curX = 212;
        size_t m = 0;
        for (; m < milUnits.size(); ++m) {
            const auto& u = _screen._gameState->getUnits()[milUnits[m]];
            int spriteIdx = EntityRenderer::getUnitSpriteIndex(u);
            int sW = 8, sH = 16;
            if (iconsSS && iconsSS->data && spriteIdx >= 0 && static_cast<size_t>(spriteIdx) < iconsSS->data->getSpriteCount()) {
                sW = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx)).getWidth();
                sH = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx)).getHeight();
            }

            bool isWide = (sW >= 12);
            int unitSpriteX = isWide ? (curX + 2) : (curX + 3);
            int unitSpriteY = 174 - sH;

            // Draw unit order badge (black outer border + nation color background + order glyph)
            SDL_Color nationColor = EntityRenderer::getUnitNationColor(u, pal, _screen._gameData.get());
            int badgeX = isWide ? (unitSpriteX + sW - 7) : (unitSpriteX + sW - 1);
            int badgeY = isWide ? 158 : 165;
            int badgeW = 7;
            int badgeH = 9;
            SDL_Rect badgeRect{badgeX, badgeY, badgeW, badgeH};

            int padX = isWide ? 0 : 1;
            SDL_Rect unitRect = _screen.calculateUnitBoundingBox(unitSpriteX, unitSpriteY, sW, sH, true, 2, &badgeRect, padX, 1);

            // Check if unit conflicts with mode switcher (at x >= 304)
            if (unitRect.x + unitRect.w > 304) {
                break;
            }

            // Draw unit sprite with authentic 2px drop-shadow
            _screen.drawSpriteShadow(renderer, "ICONS.SS", spriteIdx, unitSpriteX, unitSpriteY, 2, scaleX, scaleY);

            _screen.drawFilledRect(badgeRect, blackCol);
            _screen.drawFilledRect(SDL_Rect{badgeX + 1, badgeY + 1, badgeW - 2, badgeH - 2}, nationColor);

            char orderChar = EntityRenderer::getUnitOrderShortcut(u.order, _screen._gameData.get());
            if (orderChar == '\0' || orderChar == ' ') orderChar = '-';
            _screen.drawTextVirtual(std::string(1, orderChar), badgeX + 4, badgeY + 2, blackCol, FontType::Tiny, TextAlign::Center);

            // Selection rectangle encompassing sprite, shadow, and order badge
            if (_screen._activeUnitType == ColonyScreen::ActiveUnitType::MilitaryUnit && static_cast<int>(m) == _screen._selectedMilitaryUnitIndex) {
                SDL_Color rectColor = (_screen._focusTarget == ColonyScreen::FocusTarget::MilitaryTabUnit) ? _screen.getFlashColor() : greenBorder;
                _screen.drawStrokedRect(unitRect, rectColor, 1, true);
            }

            // Exactly 1px space between units
            curX = unitRect.x + unitRect.w + 1;
        }

        // Second row of overflow units scaled down 2.5x without orders, bottom-aligned to y = 156
        int overflowX = 212;
        for (; m < milUnits.size(); ++m) {
            const auto& u = _screen._gameState->getUnits()[milUnits[m]];
            int spriteIdx = EntityRenderer::getUnitSpriteIndex(u);
            int sW = 8, sH = 16;
            if (iconsSS && iconsSS->data && spriteIdx >= 0 && static_cast<size_t>(spriteIdx) < iconsSS->data->getSpriteCount()) {
                sW = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx)).getWidth();
                sH = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx)).getHeight();
            }

            int miniW = std::max(1, static_cast<int>(std::round(sW / 2.5f)));
            int miniH = std::max(1, static_cast<int>(std::round(sH / 2.5f)));
            int miniY = 156 - miniH;

            if (overflowX + miniW > 303) break;

            _screen.drawSpriteScaled(renderer, "ICONS.SS", spriteIdx, overflowX, miniY, miniW, miniH, scaleX, scaleY);

            if (_screen._activeUnitType == ColonyScreen::ActiveUnitType::MilitaryUnit && static_cast<int>(m) == _screen._selectedMilitaryUnitIndex) {
                SDL_Color rectColor = (_screen._focusTarget == ColonyScreen::FocusTarget::MilitaryTabUnit) ? _screen.getFlashColor() : greenBorder;
                _screen.drawStrokedRect(SDL_Rect{overflowX - 1, miniY - 1, miniW + 2, miniH + 2}, rectColor, 1, true);
            }

            overflowX += miniW + 2;
        }
    } else if (_screen._activeViewMode == 2) {
        // Tab 2 (Third button): Building / Construction Tab ("Make")
        std::string projName;
        if (colony.buildingInProduction == 255) {
            projName = _screen.getLabel("CTITLE", 5, "(No Production)");
        } else {
            projName = Colony::getProjectName(colony.buildingInProduction, _screen._gameData.get());
        }
        _screen.drawTextVirtual(projName, 256, 132, lightBlueCol, FontType::Tiny, TextAlign::Center);

        std::string buyText = _screen.getLabel("CTITLE", 2, "BUY");
        std::string changeText = _screen.getLabel("CTITLE", 3, "CHANGE");

        // Inset 3D BUY button at (216, 138, 17, 9)
        int buyX = 216, buyY = 138, buyW = 17, buyH = 9;
        _screen.drawFilledRect(SDL_Rect{buyX, buyY, buyW, 1}, lightBlueCol);
        _screen.drawFilledRect(SDL_Rect{buyX, buyY, 1, buyH}, lightBlueCol);
        _screen.drawFilledRect(SDL_Rect{buyX + 1, buyY + buyH - 1, buyW - 1, 1}, whiteCol);
        _screen.drawFilledRect(SDL_Rect{buyX + buyW - 1, buyY + 1, 1, buyH - 1}, whiteCol);
        _screen.drawTextVirtual(buyText, buyX + buyW / 2 + 1, buyY + 2, whiteCol, FontType::Tiny, TextAlign::Center);

        // Inset 3D CHANGE button at (270, 138, 29, 9)
        int changeX = 270, changeY = 138, changeW = 29, changeH = 9;
        _screen.drawFilledRect(SDL_Rect{changeX, changeY, changeW, 1}, lightBlueCol);
        _screen.drawFilledRect(SDL_Rect{changeX, changeY, 1, changeH}, lightBlueCol);
        _screen.drawFilledRect(SDL_Rect{changeX + 1, changeY + changeH - 1, changeW - 1, 1}, whiteCol);
        _screen.drawFilledRect(SDL_Rect{changeX + changeW - 1, changeY + 1, 1, changeH - 1}, whiteCol);
        _screen.drawTextVirtual(changeText, changeX + changeW / 2, changeY + 2, whiteCol, FontType::Tiny, TextAlign::Center);

        // Render accumulated hammers and tool requirement (Story 2.5)
        if (colony.buildingInProduction != 255) {
            int prodCost = Colony::getProjectCost(colony.buildingInProduction, _screen._gameData.get());
            int toolsReq = Colony::getProjectToolsRequired(colony.buildingInProduction, _screen._gameData.get());
            int hammersProduced = std::min<int>(colony.hammers, prodCost);

            if (prodCost > 0) {
                int hammersPerRow = (prodCost + 2) / 3;
                float spriteW = 8.0f;
                if (iconsSS && iconsSS->data && 54 < iconsSS->data->getSpriteCount()) {
                    spriteW = static_cast<float>(iconsSS->data->getSprite(54).getWidth());
                }

                float dynamicSpacing = (hammersPerRow > 1) ? ((88.0f - spriteW) / static_cast<float>(hammersPerRow - 1)) : spriteW;
                float spacing = std::clamp(dynamicSpacing, 1.0f, spriteW);

                for (int r = 0; r < 3; ++r) {
                    int rowHammers = 0;
                    if (r == 0) {
                        rowHammers = std::min(hammersProduced, hammersPerRow);
                    } else if (r == 1) {
                        rowHammers = std::min(std::max(0, hammersProduced - hammersPerRow), hammersPerRow);
                    } else {
                        rowHammers = std::min(std::max(0, hammersProduced - 2 * hammersPerRow), hammersPerRow);
                    }

                    int hy = 149 + r * 6;
                    for (int k = 0; k < rowHammers; ++k) {
                        int hx = 212 + static_cast<int>(std::round(k * spacing));
                        _screen.drawSprite(renderer, "ICONS.SS", 54, hx, hy, scaleX, scaleY);
                    }
                }
            }

            if (toolsReq > 0) {
                std::string reqWord = _screen.getLabel("MISC", 43, "Requires");
                std::string toolsName = (_screen._gameData && _screen._gameData->getCargoByIndex(14))
                    ? _screen._gameData->getCargoByIndex(14)->name : "Tools";
                std::string reqMsg = "(" + reqWord + " " + std::to_string(toolsReq) + " " + toolsName + ")";
                const int toolsIdx = static_cast<int>(Colonize::CargoType::Tools);
                bool hasEnoughTools = (colony.stock[toolsIdx] >= toolsReq);
                SDL_Color reqColor = hasEnoughTools ? _screen.getColor(PaletteIndex::LightGray) : whiteCol;
                _screen.drawTextVirtual(reqMsg, 256, 170, reqColor, FontType::Tiny, TextAlign::Center);
            }
        }
    }

    // 4. Far-Right Buttons (x = 304..319)
    SDL_Color shadowCol = _screen.getColor(PaletteIndex::Black);
    auto drawModeButton = [&](int btnY, size_t iconIdx, bool isActive) {
        SDL_Rect btnRect{305, btnY, 14, 14};
        if (isActive) {
            // Active button: 1px drop shadow on the bottom-right, no bright green
            _screen.drawFilledRect(SDL_Rect{btnRect.x, btnRect.y + btnRect.h, btnRect.w + 1, 1}, shadowCol);
            _screen.drawFilledRect(SDL_Rect{btnRect.x + btnRect.w, btnRect.y, 1, btnRect.h + 1}, shadowCol);
            _screen.drawStrokedRect(btnRect, inactiveBorder, 1, true);
        } else {
            // Inactive button: 1px drop shadow on the top-left
            _screen.drawFilledRect(SDL_Rect{btnRect.x - 1, btnRect.y - 1, btnRect.w + 1, 1}, shadowCol);
            _screen.drawFilledRect(SDL_Rect{btnRect.x - 1, btnRect.y - 1, 1, btnRect.h + 1}, shadowCol);
            _screen.drawStrokedRect(btnRect, inactiveBorder, 1, true);
        }
        _screen.drawSprite(renderer, "ICONS.SS", iconIdx, 305, btnY, scaleX, scaleY);
    };

    drawModeButton(132, 67, _screen._activeViewMode == 0); // Resource Output (Button 1)
    drawModeButton(147, 68, _screen._activeViewMode == 1); // Units Present (Button 2)
    drawModeButton(162, 69, _screen._activeViewMode == 2); // Building / Make (Button 3)
}

} // namespace Viceroy
