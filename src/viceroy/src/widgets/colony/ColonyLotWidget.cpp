#include "widgets/colony/ColonyLotWidget.h"
#include "screens/ColonyScreen.h"
#include "rendering/EntityRenderer.h"
#include "AssetManager.h"
#include "PaletteConstants.h"
#include <algorithm>

namespace Viceroy {

ColonyLotWidget::ColonyLotWidget(ColonyScreen& screen)
    : _screen(screen) {
}

void ColonyLotWidget::render(SDL_Renderer* renderer, const Colonize::ColonyData& colony, float scaleX, float scaleY) {
    // 1. Tiled PARCH.SS background across (0, 7, 199, 121)
    _screen.fillTiledRect(SDL_Rect{0, 7, 199, 121}, "PARCH.SS", 0);

    const int layoutIdx = _screen.getBuildingLayoutIndex(_screen._colonyIndex, colony);
    const auto& layout = _screen.getBuildingLayout(layoutIdx);

    // 2. Scenery elements: rolling hills and tree clusters
    if (layoutIdx == 0) {
        // Rolling hill with two trees (Sprite 43, 44x22)
        // 1. To the left of the tobacconist's house
        _screen.drawSprite(renderer, "BUILDING.SS", 43, 6, 14, scaleX, scaleY);

        // 2. Above the carpenter's shop
        _screen.drawSprite(renderer, "BUILDING.SS", 43, 10, 76, scaleX, scaleY);

        // 3. Between the fur trader's house and the river
        _screen.drawSprite(renderer, "BUILDING.SS", 43, 128, 53, scaleX, scaleY);

        // Tree clusters (Sprite 44, 23x27)
        _screen.drawSprite(renderer, "BUILDING.SS", 44, 8, 41, scaleX, scaleY);
        _screen.drawSprite(renderer, "BUILDING.SS", 44, 37, 45, scaleX, scaleY);

        // Dense tree cluster between carpenter's shop and fence/river (Sprite 42, 53x37)
        _screen.drawSprite(renderer, "BUILDING.SS", 42, 66, 87, scaleX, scaleY);
    } else if (layoutIdx == 1) {
        // Layout 1 (Recife):
        // Rolling hill with two trees (Sprite 43, 44x22)
        _screen.drawSprite(renderer, "BUILDING.SS", 43, 6, 14, scaleX, scaleY);
        _screen.drawSprite(renderer, "BUILDING.SS", 43, 128, 53, scaleX, scaleY);

        // Tree clusters (Sprite 44, 23x27)
        _screen.drawSprite(renderer, "BUILDING.SS", 44, 56, 13, scaleX, scaleY);
        _screen.drawSprite(renderer, "BUILDING.SS", 44, 152, 65, scaleX, scaleY);

        // Dense tree cluster at top-center (Sprite 42, 53x37)
        _screen.drawSprite(renderer, "BUILDING.SS", 42, 87, 11, scaleX, scaleY);
    } else {
        _screen.drawSprite(renderer, "BUILDING.SS", 43, 12, 17, scaleX, scaleY);
        _screen.drawSprite(renderer, "BUILDING.SS", 43, 140, 59, scaleX, scaleY);
        _screen.drawSprite(renderer, "BUILDING.SS", 44, 10, 43, scaleX, scaleY);
    }

    // 3. River and Docks in bottom right corner (x=123, y=56, 75x48)
    if (_screen.isCoastalColony(colony)) {
        _screen.drawSprite(renderer, "BUILDING.SS", 45, layout.docks.x, layout.docks.y, scaleX, scaleY);
        if (colony.buildings.docks > 0) {
            size_t dockSprite = 6 + std::min<size_t>(2, colony.buildings.docks - 1);
            _screen.drawSprite(renderer, "BUILDING.SS", dockSprite, layout.docks.x, layout.docks.y, scaleX, scaleY);
        }
    }

    // 4. Buildings from BUILDING.SS
    // Town Hall (Sprite 9, 53x37)
    if (colony.buildings.townHall > 0) {
        _screen.drawSprite(renderer, "BUILDING.SS", 9, layout.townHall.x, layout.townHall.y, scaleX, scaleY);
        // Belfry bell icon for passive Liberty Bell generation when no statesman is assigned
        bool hasStatesman = false;
        for (int i = 0; i < colony.population; ++i) {
            if (colony.occupation[i] == 17) {
                hasStatesman = true;
                break;
            }
        }
        if (!hasStatesman) {
            _screen.drawSprite(renderer, "ICONS.SS", 62, layout.townHall.x + 13, layout.townHall.y + 2, scaleX, scaleY);
        }
    }

    // Weaver's House / Shop / Mill (Sprite 21..23, 23x27)
    if (colony.buildings.weaversHouse > 0) {
        size_t sp = 21 + std::min<size_t>(2, colony.buildings.weaversHouse - 1);
        _screen.drawSprite(renderer, "BUILDING.SS", sp, layout.weaversHouse.x, layout.weaversHouse.y, scaleX, scaleY);
    }

    // Fur Trader's House / Post / Trapper (Sprite 32..34, 23x27)
    if (colony.buildings.furTradersHouse > 0) {
        size_t sp = 32 + std::min<size_t>(2, colony.buildings.furTradersHouse - 1);
        _screen.drawSprite(renderer, "BUILDING.SS", sp, layout.furTradersHouse.x, layout.furTradersHouse.y, scaleX, scaleY);
    }

    // Blacksmith's House / Shop / Iron Works (Sprite 39..41, 23x27)
    if (colony.buildings.blacksmithsHouse > 0) {
        size_t sp = 39 + std::min<size_t>(2, colony.buildings.blacksmithsHouse - 1);
        _screen.drawSprite(renderer, "BUILDING.SS", sp, layout.blacksmithsHouse.x, layout.blacksmithsHouse.y, scaleX, scaleY);
    }

    // Rum Distiller's House / Distillery / Factory (Sprite 27..29, 23x27)
    if (colony.buildings.rumDistillersHouse > 0) {
        size_t sp = 27 + std::min<size_t>(2, colony.buildings.rumDistillersHouse - 1);
        _screen.drawSprite(renderer, "BUILDING.SS", sp, layout.rumDistillersHouse.x, layout.rumDistillersHouse.y, scaleX, scaleY);
    }

    // Tobacconist's House / Shop / Factory (Sprite 24..26, 23x27)
    if (colony.buildings.tobacconistsHouse > 0) {
        size_t sp = 24 + std::min<size_t>(2, colony.buildings.tobacconistsHouse - 1);
        _screen.drawSprite(renderer, "BUILDING.SS", sp, layout.tobacconistsHouse.x, layout.tobacconistsHouse.y, scaleX, scaleY);
    }

    // Carpenter's Shop / Lumber Mill (Sprite 35..36, 44x22)
    if (colony.buildings.carpentersShop > 0) {
        size_t sp = 35 + std::min<size_t>(1, colony.buildings.carpentersShop - 1);
        _screen.drawSprite(renderer, "BUILDING.SS", sp, layout.carpentersShop.x, layout.carpentersShop.y, scaleX, scaleY);
    }

    // Church / Cathedral (Sprite 37..38, 53x37)
    if (colony.buildings.church > 0) {
        size_t sp = (colony.buildings.church == 1) ? 37 : 38;
        _screen.drawSprite(renderer, "BUILDING.SS", sp, layout.church.x, layout.church.y, scaleX, scaleY);
    }

    // Schoolhouse / College / University (Sprite 12..14, 44x22)
    if (colony.buildings.schoolhouse > 0) {
        size_t sp = 12 + std::min<size_t>(2, colony.buildings.schoolhouse - 1);
        _screen.drawSprite(renderer, "BUILDING.SS", sp, layout.schoolhouse.x, layout.schoolhouse.y, scaleX, scaleY);
    }

    // Armory / Magazine / Arsenal (Sprite 3..5, 44x22)
    if (colony.buildings.armory > 0) {
        size_t sp = 3 + std::min<size_t>(2, colony.buildings.armory - 1);
        _screen.drawSprite(renderer, "BUILDING.SS", sp, layout.armory.x, layout.armory.y, scaleX, scaleY);
    }

    // Warehouse / Expansion (Sprite 15, 47, 44x22)
    if (colony.buildings.warehouse > 0) {
        size_t sp = (colony.buildings.warehouse == 1) ? 15 : 47;
        _screen.drawSprite(renderer, "BUILDING.SS", sp, layout.warehouse.x, layout.warehouse.y, scaleX, scaleY);
    }

    // Stables (Sprite 46, 44x22)
    if (colony.buildings.stables > 0) {
        _screen.drawSprite(renderer, "BUILDING.SS", 46, layout.stables.x, layout.stables.y, scaleX, scaleY);
    }

    // Custom House (Sprite 18, 23x27)
    if (colony.buildings.customHouse > 0) {
        _screen.drawSprite(renderer, "BUILDING.SS", 18, layout.customHouse.x, layout.customHouse.y, scaleX, scaleY);
    }

    // Printing Press / Newspaper (Sprite 19..20, 23x27)
    if (colony.buildings.printingPress > 0) {
        size_t sp = (colony.buildings.printingPress == 1) ? 19 : 20;
        _screen.drawSprite(renderer, "BUILDING.SS", sp, layout.printingPress.x, layout.printingPress.y, scaleX, scaleY);
    }

    // 5. Fortification / Wooden Fence Gate (Sprite 16, 0, 1, 2, 73x18)
    size_t fortSprite = 16; // Wooden fence with gate opening
    if (colony.buildings.stockade == 1) fortSprite = 0;
    else if (colony.buildings.stockade == 2) fortSprite = 1;
    else if (colony.buildings.stockade >= 3) fortSprite = 2;
    _screen.drawSprite(renderer, "BUILDING.SS", fortSprite, layout.fortification.x, layout.fortification.y, scaleX, scaleY);

    // 6. Outside Stationed Garrison Unit (standing in gate opening)
    auto militaryUnits = _screen.getColonyMilitaryUnitIndices(colony);
    if (!militaryUnits.empty() && _screen._gameState) {
        int displayUnitIdx = 0;
        if (_screen._activeUnitType == ColonyScreen::ActiveUnitType::MilitaryUnit && _screen._selectedMilitaryUnitIndex >= 0 && _screen._selectedMilitaryUnitIndex < static_cast<int>(militaryUnits.size())) {
            displayUnitIdx = _screen._selectedMilitaryUnitIndex;
        }
        const auto& unit = _screen._gameState->getUnits()[militaryUnits[displayUnitIdx]];
        int unitSprite = EntityRenderer::getUnitSpriteIndex(unit);
        int sentryX = layout.fortification.x + 34;
        int sentryY = layout.fortification.y + 3;
        // Sentry unit drawn in front of fence with authentic 2px drop-shadow
        _screen.drawSpriteShadow(renderer, "ICONS.SS", unitSprite, sentryX, sentryY, 2, scaleX, scaleY);

        if (_screen._activeUnitType == ColonyScreen::ActiveUnitType::MilitaryUnit) {
            auto iconsSS = _screen._iconsSheet ? _screen._iconsSheet : (_screen._assetManager ? _screen._assetManager->loadSpriteSheet("ICONS.SS") : nullptr);
            int sW = 8, sH = 16;
            if (iconsSS && iconsSS->data && unitSprite >= 0 && static_cast<size_t>(unitSprite) < iconsSS->data->getSpriteCount()) {
                sW = iconsSS->data->getSprite(static_cast<size_t>(unitSprite)).getWidth();
                sH = iconsSS->data->getSprite(static_cast<size_t>(unitSprite)).getHeight();
            }
            SDL_Color rectColor = (_screen._focusTarget == ColonyScreen::FocusTarget::SettlementSentry) ? _screen.getFlashColor() : _screen.getColor(PaletteIndex::SelectionGreen);
            SDL_Rect sentryRect = ColonyScreen::calculateUnitBoundingBox(sentryX, sentryY, sW, sH, true, 2, nullptr);
            _screen.drawStrokedRect(sentryRect, rectColor, 1, true);
        }
    }

    // 7. Indoor workers standing in front of their buildings
    auto workerSpots = _screen.getIndoorWorkerSpots(colony);
    for (const auto& spot : workerSpots) {
        int spriteIdx = _screen.getCitizenSpriteIndex(colony.profession[spot.citizenIndex]);
        _screen.drawSpriteShadow(renderer, "ICONS.SS", spriteIdx, spot.x, spot.y, 2, scaleX, scaleY);

        if (_screen._activeUnitType == ColonyScreen::ActiveUnitType::Citizen &&
            _screen._selectedCitizenIndex == spot.citizenIndex) {
            SDL_Color rectColor = (_screen._focusTarget == ColonyScreen::FocusTarget::SettlementBuilding) ? _screen.getFlashColor() : _screen.getColor(PaletteIndex::SelectionGreen);
            SDL_Rect selRect = ColonyScreen::calculateUnitBoundingBox(spot.x, spot.y, spot.w, spot.h, true, 2, nullptr);
            _screen.drawStrokedRect(selRect, rectColor, 1, true);
        }
    }
}

} // namespace Viceroy
