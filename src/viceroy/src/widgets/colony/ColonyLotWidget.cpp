#include "widgets/colony/ColonyLotWidget.h"
#include "screens/ColonyScreen.h"
#include "models/Colony.h"
#include "rendering/EntityRenderer.h"
#include "AssetManager.h"
#include "PaletteConstants.h"
#include <algorithm>

namespace Viceroy {

ColonyLotWidget::ColonyLotWidget(ColonyScreen& screen)
    : _screen(screen) {
}

void ColonyLotWidget::render(SDL_Renderer* renderer, const Colonize::ColonyData& colony, const Colony& colonyModel, float scaleX, float scaleY) {
    // 1. Tiled PARCH.SS background across (0, 8, 199, 120)
    _screen.fillTiledRect(SDL_Rect{0, 8, 199, 120}, "PARCH.SS", 0);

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
        _screen.drawSprite(renderer, "BUILDING.SS", 43, 15, 102, scaleX, scaleY);
        _screen.drawSprite(renderer, "BUILDING.SS", 43, 128, 53, scaleX, scaleY);

        // Tree clusters (Sprite 44, 23x27) - top row (left of dense cluster and left of tobacconist's house)
        _screen.drawSprite(renderer, "BUILDING.SS", 44, 56, 13, scaleX, scaleY);
        _screen.drawSprite(renderer, "BUILDING.SS", 44, 145, 15, scaleX, scaleY);

        // Dense tree cluster at top-center (Sprite 42, 53x37)
        _screen.drawSprite(renderer, "BUILDING.SS", 42, 87, 11, scaleX, scaleY);
    } else if (layoutIdx == 2) {
        // Layout 2 (Trois-Rivières):
        // Rolling hills with two trees (Sprite 43, 44x22)
        _screen.drawSprite(renderer, "BUILDING.SS", 43, 6, 14, scaleX, scaleY);
        _screen.drawSprite(renderer, "BUILDING.SS", 43, 15, 102, scaleX, scaleY);

        // Dense tree cluster at top-center (Sprite 42, 53x37)
        _screen.drawSprite(renderer, "BUILDING.SS", 42, 87, 11, scaleX, scaleY);

        // Tree clusters in middle clearings (Sprite 44, 23x27)
        _screen.drawSprite(renderer, "BUILDING.SS", 44, 67, 54, scaleX, scaleY);
        _screen.drawSprite(renderer, "BUILDING.SS", 44, 96, 53, scaleX, scaleY);
    } else if (layoutIdx == 3) {
        // Layout 3 (Vlissingen):
        // Rolling hills with two trees (Sprite 43, 44x22)
        _screen.drawSprite(renderer, "BUILDING.SS", 43, 128, 53, scaleX, scaleY);
        _screen.drawSprite(renderer, "BUILDING.SS", 43, 15, 102, scaleX, scaleY);

        // Dense tree cluster at top-center (Sprite 42, 53x37)
        _screen.drawSprite(renderer, "BUILDING.SS", 42, 87, 11, scaleX, scaleY);

        // Tree clusters in clearings (Sprite 44, 23x27)
        _screen.drawSprite(renderer, "BUILDING.SS", 44, 145, 15, scaleX, scaleY);
        _screen.drawSprite(renderer, "BUILDING.SS", 44, 67, 54, scaleX, scaleY);
    } else if (layoutIdx == 4) {
        // Layout 4 (New Amsterdam):
        // Rolling hills with two trees (Sprite 43, 44x22)
        _screen.drawSprite(renderer, "BUILDING.SS", 43, 15, 102, scaleX, scaleY);
        _screen.drawSprite(renderer, "BUILDING.SS", 43, 128, 53, scaleX, scaleY);

        // Dense tree cluster at top-center (Sprite 42, 53x37) behind church
        _screen.drawSprite(renderer, "BUILDING.SS", 42, 87, 11, scaleX, scaleY);

        // Tree clusters in clearings (Sprite 44, 23x27)
        _screen.drawSprite(renderer, "BUILDING.SS", 44, 56, 13, scaleX, scaleY);
        _screen.drawSprite(renderer, "BUILDING.SS", 44, 96, 53, scaleX, scaleY);

        // Arbor at (67, 54) if Rum Distiller is not built
        if (colony.buildings.rumDistillersHouse == 0) {
            _screen.drawSprite(renderer, "BUILDING.SS", 47, 67, 54, scaleX, scaleY);
        }
    } else if (layoutIdx == 5) {
        // Layout 5 (Roanoke):
        // Rolling hills with two trees (Sprite 43, 44x22)
        _screen.drawSprite(renderer, "BUILDING.SS", 43, 6, 14, scaleX, scaleY);
        _screen.drawSprite(renderer, "BUILDING.SS", 43, 10, 76, scaleX, scaleY);

        // Tree clusters in clearings (Sprite 44, 23x27)
        _screen.drawSprite(renderer, "BUILDING.SS", 44, 56, 13, scaleX, scaleY);
        _screen.drawSprite(renderer, "BUILDING.SS", 44, 145, 15, scaleX, scaleY);
        _screen.drawSprite(renderer, "BUILDING.SS", 44, 8, 41, scaleX, scaleY);
        _screen.drawSprite(renderer, "BUILDING.SS", 44, 37, 45, scaleX, scaleY);
        _screen.drawSprite(renderer, "BUILDING.SS", 44, 67, 54, scaleX, scaleY);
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
        // Liberty Bell production icons (drawn starting at cupola window x+12, y+3)
        int bells = colonyModel.calculateBellProduction();
        if (bells > 0) {
            _screen.drawResourceIcons(renderer, "ICONS.SS", 62, bells,
                                      layout.townHall.x + 12, layout.townHall.y + 3,
                                      24, _screen.isAlwaysShowingNumbers(), scaleX, scaleY, -1, false, 6, 4);
        }
    }

    auto getTier = [](uint8_t flags) -> size_t {
        return (flags >= 4) ? 2 : ((flags >= 2) ? 1 : 0);
    };

    // Weaver's House / Shop / Mill (Sprite 21..23, 23x27)
    if (colony.buildings.weaversHouse > 0) {
        size_t sp = 21 + getTier(colony.buildings.weaversHouse);
        _screen.drawSprite(renderer, "BUILDING.SS", sp, layout.weaversHouse.x, layout.weaversHouse.y, scaleX, scaleY);
        int cloth = colonyModel.getBuildingProduction(11);
        if (cloth > 0) {
            int bx = std::max(2, layout.weaversHouse.x - 4);
            int by = std::max(2, layout.weaversHouse.y - 2);
            _screen.drawResourceIcons(renderer, "ICONS.SS", 33, cloth, bx, by, 20, _screen.isAlwaysShowingNumbers(), scaleX, scaleY, -1, false, 7, 4);
        }
    }

    // Fur Trader's House / Post / Trapper (Sprite 32..34, 23x27)
    if (colony.buildings.furTradersHouse > 0) {
        size_t sp = 32 + getTier(colony.buildings.furTradersHouse);
        _screen.drawSprite(renderer, "BUILDING.SS", sp, layout.furTradersHouse.x, layout.furTradersHouse.y, scaleX, scaleY);
        int coats = colonyModel.getBuildingProduction(12);
        if (coats > 0) {
            int bx = std::max(2, layout.furTradersHouse.x - 4);
            int by = std::max(2, layout.furTradersHouse.y - 2);
            _screen.drawResourceIcons(renderer, "ICONS.SS", 34, coats, bx, by, 20, _screen.isAlwaysShowingNumbers(), scaleX, scaleY, -1, false, 7, 4);
        }
    }

    // Blacksmith's House / Shop / Iron Works (Sprite 39..41, 23x27)
    if (colony.buildings.blacksmithsHouse > 0) {
        size_t sp = 39 + getTier(colony.buildings.blacksmithsHouse);
        _screen.drawSprite(renderer, "BUILDING.SS", sp, layout.blacksmithsHouse.x, layout.blacksmithsHouse.y, scaleX, scaleY);
        int tools = colonyModel.getBuildingProduction(14);
        if (tools > 0) {
            int bx = std::max(2, layout.blacksmithsHouse.x - 4);
            int by = std::max(2, layout.blacksmithsHouse.y - 2);
            _screen.drawResourceIcons(renderer, "ICONS.SS", 36, tools, bx, by, 20, _screen.isAlwaysShowingNumbers(), scaleX, scaleY, -1, false, 7, 4);
        }
    }

    // Rum Distiller's House / Distillery / Factory (Sprite 27..29, 23x27)
    if (colony.buildings.rumDistillersHouse > 0) {
        size_t sp = 27 + getTier(colony.buildings.rumDistillersHouse);
        _screen.drawSprite(renderer, "BUILDING.SS", sp, layout.rumDistillersHouse.x, layout.rumDistillersHouse.y, scaleX, scaleY);
        int rum = colonyModel.getBuildingProduction(9);
        if (rum > 0) {
            int bx = std::max(2, layout.rumDistillersHouse.x - 4);
            int by = std::max(2, layout.rumDistillersHouse.y - 2);
            _screen.drawResourceIcons(renderer, "ICONS.SS", 31, rum, bx, by, 20, _screen.isAlwaysShowingNumbers(), scaleX, scaleY, -1, false, 7, 4);
        }
    }

    // Tobacconist's House / Shop / Factory (Sprite 24..26, 23x27)
    if (colony.buildings.tobacconistsHouse > 0) {
        size_t sp = 24 + getTier(colony.buildings.tobacconistsHouse);
        _screen.drawSprite(renderer, "BUILDING.SS", sp, layout.tobacconistsHouse.x, layout.tobacconistsHouse.y, scaleX, scaleY);
        int cigars = colonyModel.getBuildingProduction(10);
        if (cigars > 0) {
            int bx = std::max(2, layout.tobacconistsHouse.x - 4);
            int by = std::max(2, layout.tobacconistsHouse.y - 2);
            _screen.drawResourceIcons(renderer, "ICONS.SS", 32, cigars, bx, by, 20, _screen.isAlwaysShowingNumbers(), scaleX, scaleY, -1, false, 7, 4);
        }
    }

    // Carpenter's Shop / Lumber Mill (Sprite 35..36, 44x22)
    if (colony.buildings.carpentersShop > 0) {
        size_t sp = 35 + std::min<size_t>(1, colony.buildings.carpentersShop - 1);
        _screen.drawSprite(renderer, "BUILDING.SS", sp, layout.carpentersShop.x, layout.carpentersShop.y, scaleX, scaleY);

        // Hammer production icons when carpenter is assigned (compacted to left half so it doesn't overlap indoor workers)
        int hammers = colonyModel.calculateHammerProductionCapacity();
        if (hammers > 0) {
            _screen.drawResourceIcons(renderer, "ICONS.SS", 54, hammers,
                                      layout.carpentersShop.x + 1, layout.carpentersShop.y + 3,
                                      20, _screen.isAlwaysShowingNumbers(), scaleX, scaleY, -1, false, 7, 2);
        }
    }

    // Church / Cathedral (Sprite 37..38, 53x37)
    if (colony.buildings.church > 0) {
        size_t sp = (colony.buildings.church == 1) ? 37 : 38;
        _screen.drawSprite(renderer, "BUILDING.SS", sp, layout.church.x, layout.church.y, scaleX, scaleY);
        int crosses = colonyModel.getBuildingProduction(16);
        if (crosses > 0) {
            _screen.drawResourceIcons(renderer, "ICONS.SS", 56, crosses, layout.church.x + 7, layout.church.y + 2, 24, _screen.isAlwaysShowingNumbers(), scaleX, scaleY, -1, false, 7, 4);
        }
    }

    // Schoolhouse / College / University (Sprite 12..14, 44x22)
    if (colony.buildings.schoolhouse > 0) {
        size_t sp = 12 + getTier(colony.buildings.schoolhouse);
        _screen.drawSprite(renderer, "BUILDING.SS", sp, layout.schoolhouse.x, layout.schoolhouse.y, scaleX, scaleY);
    }

    // Armory / Magazine / Arsenal (Sprite 3..5, 44x22)
    if (colony.buildings.armory > 0) {
        size_t sp = 3 + getTier(colony.buildings.armory);
        _screen.drawSprite(renderer, "BUILDING.SS", sp, layout.armory.x, layout.armory.y, scaleX, scaleY);
        int muskets = colonyModel.getBuildingProduction(15);
        if (muskets > 0) {
            _screen.drawResourceIcons(renderer, "ICONS.SS", 37, muskets, layout.armory.x + 4, layout.armory.y + 4, 20, _screen.isAlwaysShowingNumbers(), scaleX, scaleY, -1, false, 7, 4);
        }
    }

    // Warehouse / Warehouse Expansion (Sprite 15, 44x22)
    if (colony.buildings.warehouse > 0) {
        _screen.drawSprite(renderer, "BUILDING.SS", 15, layout.warehouse.x, layout.warehouse.y, scaleX, scaleY);
        if (colony.buildings.warehouse >= 2) {
            // Level 2 (Warehouse Expansion) displays "2" in the middle of the warehouse
            SDL_Color whiteCol = _screen.getColor(PaletteIndex::White);
            _screen.drawTextVirtual(renderer, "2", layout.warehouse.x + 22, layout.warehouse.y + 8,
                                    whiteCol, FontType::Tiny, TextAlign::Center);
        }
    }

    // Stables (Sprite 46, 44x22)
    if (colony.buildings.stables > 0) {
        _screen.drawSprite(renderer, "BUILDING.SS", 46, layout.stables.x, layout.stables.y, scaleX, scaleY);
        int horses = colony.stock[static_cast<int>(Colonize::CargoType::Horses)];
        if (horses > 0) {
            _screen.drawResourceIcons(renderer, "ICONS.SS", 30, horses,
                                      layout.stables.x + 7, layout.stables.y + 12,
                                      24, _screen.isAlwaysShowingNumbers(), scaleX, scaleY, -1, false, 7, 4);
        }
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
    if (colony.buildings.stockade >= 4 || colony.buildings.stockade == 7) {
        fortSprite = 2; // Fortress
    } else if (colony.buildings.stockade == 2 || colony.buildings.stockade == 3) {
        fortSprite = 1; // Fort
    } else if (colony.buildings.stockade == 1) {
        fortSprite = 0; // Stockade
    }
    _screen.drawSprite(renderer, "BUILDING.SS", fortSprite, layout.fortification.x, layout.fortification.y, scaleX, scaleY);

    // 6. Outside Stationed Garrison Units & Unassigned Colonists (standing at fort / fence opening)
    auto gateUnits = _screen.getGateUnits(colony);
    int totalGateUnits = static_cast<int>(gateUnits.size());
    for (int i = 0; i < totalGateUnits; ++i) {
        const auto& gu = gateUnits[i];
        SDL_Point pt = ColonyScreen::getGateUnitPosition(i, totalGateUnits, layout);
        int sentryX = pt.x;
        int sentryY = pt.y;
        int unitSprite = gu.spriteIndex;

        // Sentry unit drawn in front of fence with authentic 2px drop-shadow
        _screen.drawSpriteShadow(renderer, "ICONS.SS", unitSprite, sentryX, sentryY, 2, scaleX, scaleY);

        bool isSelected = false;
        if (_screen._focusTarget != ColonyScreen::FocusTarget::None) {
            if (_screen._activeUnitType == ColonyScreen::ActiveUnitType::MilitaryUnit &&
                _screen._selectedMilitaryUnitIndex == gu.index) {
                isSelected = true;
            }
        }

        if (isSelected) {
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

        if (_screen._focusTarget != ColonyScreen::FocusTarget::None &&
            _screen._activeUnitType == ColonyScreen::ActiveUnitType::Citizen &&
            _screen._selectedCitizenIndex == spot.citizenIndex) {
            SDL_Color rectColor = (_screen._focusTarget == ColonyScreen::FocusTarget::SettlementBuilding) ? _screen.getFlashColor() : _screen.getColor(PaletteIndex::SelectionGreen);
            SDL_Rect selRect = ColonyScreen::calculateUnitBoundingBox(spot.x, spot.y, spot.w, spot.h, true, 2, nullptr);
            _screen.drawStrokedRect(selRect, rectColor, 1, true);
        }
    }
}

} // namespace Viceroy
