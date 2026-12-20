#include "widgets/colony/ColonyLotWidget.h"
#include "AssetManager.h"
#include "PaletteConstants.h"
#include "models/Colony.h"
#include "rendering/EntityRenderer.h"
#include "screens/ColonyScreen.h"
#include <algorithm>

namespace Viceroy {

ColonyLotWidget::ColonyLotWidget(ColonyScreen &screen) : _screen(screen) {}

void ColonyLotWidget::render(SDL_Renderer *renderer,
                             const Colonize::ColonyData &colony,
                             const Colony &colonyModel, float scaleX,
                             float scaleY) {
  // 1. Tiled PARCH.SS background across (0, 8, 199, 120)
  _screen.fillTiledRect(SDL_Rect{0, 8, 199, 120}, "PARCH.SS", 0);

  const BuildingLayout layout =
      _screen.getColonyBuildingLayout(_screen._colonyIndex, colony);

  // 2. Scenery elements: empty building lot tree clusters or fallback hills
  if (layout.hasDynamicSlots) {
    for (int slotIdx = 0; slotIdx < 13; ++slotIdx) {
      if (!layout.slotBuilt[slotIdx]) {
        const size_t treeSprite =
            (slotIdx < 7) ? 44 : ((slotIdx < 11) ? 43 : 42);
        _screen.drawSprite(renderer, "BUILDING.SS", treeSprite,
                           layout.slotCoords[slotIdx].x,
                           layout.slotCoords[slotIdx].y, scaleX, scaleY);
      }
    }
  } else {
    const int layoutIdx =
        _screen.getBuildingLayoutIndex(_screen._colonyIndex, colony);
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

      // Dense tree cluster between carpenter's shop and fence/river (Sprite 42,
      // 53x37)
      _screen.drawSprite(renderer, "BUILDING.SS", 42, 66, 87, scaleX, scaleY);
    } else if (layoutIdx == 1) {
      // Layout 1 (Recife):
      // Rolling hill with two trees (Sprite 43, 44x22)
      _screen.drawSprite(renderer, "BUILDING.SS", 43, 6, 14, scaleX, scaleY);
      _screen.drawSprite(renderer, "BUILDING.SS", 43, 15, 102, scaleX, scaleY);
      _screen.drawSprite(renderer, "BUILDING.SS", 43, 128, 53, scaleX, scaleY);

      // Tree clusters (Sprite 44, 23x27) - top row (left of dense cluster and
      // left of tobacconist's house)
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
  }

  // 3. River and Docks in bottom right corner (x=123, y=56, 75x48)
  if (_screen.isCoastalColony(colony)) {
    _screen.drawSprite(renderer, "BUILDING.SS", 45, layout.docks.x,
                       layout.docks.y, scaleX, scaleY);
    if (colony.buildings.docks > 0) {
      int dockTier = Colony::getBuildingTier(colony.buildings.docks);
      if (dockTier > 0) {
        size_t dockSprite = 6 + static_cast<size_t>(std::min(2, dockTier - 1));
        _screen.drawSprite(renderer, "BUILDING.SS", dockSprite, layout.docks.x,
                           layout.docks.y, scaleX, scaleY);
      }
    }
  }

  // 4. Buildings from BUILDING.SS
  // Town Hall (Sprite 9, 53x37)
  if (colony.buildings.townHall > 0) {
    _screen.drawSprite(renderer, "BUILDING.SS", 9, layout.townHall.x,
                       layout.townHall.y, scaleX, scaleY);
    // Liberty Bell production icons (drawn at cupola x+4, y+3, tightly packed
    // with step 1 forming a block when high output)
    int bells = colonyModel.calculateBellProduction();
    if (bells > 0) {
      ResourceRenderOptions opts;
      opts.availableWidth = 28;
      opts.drawNumber = _screen.isAlwaysShowingNumbers();
      opts.scaleX = scaleX;
      opts.scaleY = scaleY;
      opts.defaultStep = 6;
      opts.minStep = 2;
      _screen.drawResourceIcons(renderer, "ICONS.SS", 62, bells,
                                layout.townHall.x + 4, layout.townHall.y + 3,
                                opts);
    }
  }

  auto getTier = [](uint8_t flags) -> size_t {
    return (flags >= 4) ? 2 : ((flags >= 2) ? 1 : 0);
  };

  // Manufacturing Workshops (Weaver, Fur Trader, Blacksmith, Distiller,
  // Tobacconist)
  struct WorkshopRenderDef {
    uint8_t flags;
    BuildingPos pos;
    size_t baseSprite;
    uint8_t occupation;
    size_t iconSprite;
  };

  const WorkshopRenderDef workshops[] = {
      {static_cast<uint8_t>(colony.buildings.weaversHouse), layout.weaversHouse, 21, 11, 33},
      {static_cast<uint8_t>(colony.buildings.furTradersHouse), layout.furTradersHouse, 32, 12, 34},
      {static_cast<uint8_t>(colony.buildings.blacksmithsHouse), layout.blacksmithsHouse, 39, 14, 36},
       {static_cast<uint8_t>(colony.buildings.rumDistillersHouse), layout.rumDistillersHouse, 27, 9,
       31},
       {static_cast<uint8_t>(colony.buildings.tobacconistsHouse), layout.tobacconistsHouse, 24, 10,
       32}};

  for (const auto &ws : workshops) {
    if (ws.flags > 0) {
      size_t sp = ws.baseSprite + getTier(ws.flags);
      _screen.drawSprite(renderer, "BUILDING.SS", sp, ws.pos.x, ws.pos.y,
                         scaleX, scaleY);
      int prod = colonyModel.getBuildingProduction(ws.occupation);
      if (prod > 0) {
        int bx = std::max(2, (ws.occupation == 12) ? (ws.pos.x - 3)
                                                   : (ws.pos.x - 2));
        int by = std::max(2, ws.pos.y - 1);
        int availW = (ws.occupation == 12) ? 24 : 20;
        ResourceRenderOptions opts;
        opts.availableWidth = availW;
        opts.drawNumber = _screen.isAlwaysShowingNumbers();
        opts.scaleX = scaleX;
        opts.scaleY = scaleY;
        opts.defaultStep = 6;
        opts.minStep = 1;
        _screen.drawResourceIcons(renderer, "ICONS.SS", ws.iconSprite, prod, bx,
                                  by, opts);
      }
    }
  }

  // Carpenter's Shop / Lumber Mill (Sprite 35..36, 44x22)
  if (colony.buildings.carpentersShop > 0) {
    size_t sp = 35 + std::min<size_t>(1, colony.buildings.carpentersShop - 1);
    _screen.drawSprite(renderer, "BUILDING.SS", sp, layout.carpentersShop.x,
                       layout.carpentersShop.y, scaleX, scaleY);

    // Hammer production icons when carpenter is assigned
    int hammers = colonyModel.calculateHammerProductionCapacity();
    if (hammers > 0) {
      ResourceRenderOptions opts;
      opts.availableWidth = 20;
      opts.drawNumber = _screen.isAlwaysShowingNumbers();
      opts.scaleX = scaleX;
      opts.scaleY = scaleY;
      opts.defaultStep = 6;
      opts.minStep = 1;
      _screen.drawResourceIcons(renderer, "ICONS.SS", 54, hammers,
                                layout.carpentersShop.x + 1,
                                layout.carpentersShop.y + 3, opts);
    }
  }

    // Church / Cathedral (Sprite 37..38, 53x37)
    if (colony.buildings.church > 0) {
        size_t sp = (colony.buildings.church == 1) ? 37 : 38;
        _screen.drawSprite(renderer, "BUILDING.SS", sp, layout.church.x, layout.church.y, scaleX, scaleY);
        int crosses = colonyModel.getBuildingProduction(16);
        if (crosses > 0) {
            ResourceRenderOptions opts;
            opts.availableWidth = 34;
            opts.drawNumber = _screen.isAlwaysShowingNumbers();
            opts.scaleX = scaleX;
            opts.scaleY = scaleY;
            opts.defaultStep = 11;
            opts.minStep = 2;
            opts.suppressBadge = !_screen.isAlwaysShowingNumbers() && (crosses > 2);
            int churchOffsetX = (crosses > 2 || colony.buildings.church >= 2) ? 0 : 8;
            _screen.drawResourceIcons(renderer, "ICONS.SS", 56, crosses, layout.church.x + churchOffsetX, layout.church.y + 3, opts);
        }
    }

  // Schoolhouse / College / University (Sprite 12..14, 44x22)
  if (colony.buildings.schoolhouse > 0) {
    size_t sp = 12 + getTier(colony.buildings.schoolhouse);
    _screen.drawSprite(renderer, "BUILDING.SS", sp, layout.schoolhouse.x,
                       layout.schoolhouse.y, scaleX, scaleY);
  }

  // Armory / Magazine / Arsenal (Sprite 3..5, 44x22)
  if (colony.buildings.armory > 0) {
    size_t sp = 3 + getTier(colony.buildings.armory);
    _screen.drawSprite(renderer, "BUILDING.SS", sp, layout.armory.x,
                       layout.armory.y, scaleX, scaleY);
    int muskets = colonyModel.getBuildingProduction(15);
    if (muskets > 0) {
      ResourceRenderOptions opts;
      opts.availableWidth = 24;
      opts.drawNumber = _screen.isAlwaysShowingNumbers();
      opts.scaleX = scaleX;
      opts.scaleY = scaleY;
      opts.defaultStep = 6;
      opts.minStep = 2;
      _screen.drawResourceIcons(renderer, "ICONS.SS", 37, muskets,
                                layout.armory.x + 2, layout.armory.y + 4, opts);
    }
  }

  // Warehouse / Warehouse Expansion + Stables (shared Chain 5 slot, 44x22)
  // Effective warehouse level comes from colony.warehouseLevel in saves or
  // buildings.warehouse in synthetic colonies
  const int warehouseLevel = std::max<int>(
      colony.warehouseLevel,
      (colony.buildings.warehouse >= 2) ? 2 : colony.buildings.warehouse);
  if (warehouseLevel > 0 && colony.buildings.stables > 0) {
    _screen.drawSprite(renderer, "BUILDING.SS", 47, layout.warehouse.x,
                       layout.warehouse.y, scaleX, scaleY);
  } else if (colony.buildings.stables > 0) {
    _screen.drawSprite(renderer, "BUILDING.SS", 46, layout.stables.x,
                       layout.stables.y, scaleX, scaleY);
  } else if (warehouseLevel > 0) {
    _screen.drawSprite(renderer, "BUILDING.SS", 15, layout.warehouse.x,
                       layout.warehouse.y, scaleX, scaleY);
  }

  if (colony.buildings.stables > 0) {
    int horseCap = 0;
    colonyModel.calculateHorseBreeding(horseCap);
    if (horseCap > 0) {
      ResourceRenderOptions opts;
      opts.availableWidth = 20;
      opts.drawNumber = _screen.isAlwaysShowingNumbers();
      opts.scaleX = scaleX;
      opts.scaleY = scaleY;
      opts.defaultStep = 7;
      opts.minStep = 3;
      _screen.drawResourceIcons(renderer, "ICONS.SS", 30, horseCap,
                                layout.stables.x + 3, layout.stables.y + 12,
                                opts);
    }
  }

  if (warehouseLevel > 1) {
    // Level 2+ (Warehouse Expansion) displays level on top of the
    // Stables/Warehouse sprite
    SDL_Color whiteCol = _screen.getColor(PaletteIndex::White);
    _screen.drawTextVirtual(renderer, std::to_string(warehouseLevel),
                            layout.warehouse.x + 21, layout.warehouse.y + 8,
                            whiteCol, FontType::Tiny, TextAlign::Left);
  }

  // Custom House (Sprite 18, 23x27)
  if (colony.buildings.customHouse > 0) {
    _screen.drawSprite(renderer, "BUILDING.SS", 18, layout.customHouse.x,
                       layout.customHouse.y, scaleX, scaleY);
  }

  // Printing Press / Newspaper (Sprite 19..20, 23x27)
  if (colony.buildings.printingPress > 0) {
    size_t sp = (colony.buildings.printingPress == 1) ? 19 : 20;
    _screen.drawSprite(renderer, "BUILDING.SS", sp, layout.printingPress.x,
                       layout.printingPress.y, scaleX, scaleY);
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
  _screen.drawSprite(renderer, "BUILDING.SS", fortSprite,
                     layout.fortification.x, layout.fortification.y, scaleX,
                     scaleY);

  // 6. Outside Stationed Garrison Units & Unassigned Colonists (standing at
  // fort / fence opening)
  auto gateUnits = _screen.getGateUnits(colony);
  int totalGateUnits = static_cast<int>(gateUnits.size());
  for (int i = 0; i < totalGateUnits; ++i) {
    const auto &gu = gateUnits[i];
    SDL_Point pt = ColonyScreen::getGateUnitPosition(i, totalGateUnits, layout);
    int sentryX = pt.x;
    int sentryY = pt.y;
    int unitSprite = gu.spriteIndex;

    // Sentry unit drawn in front of fence with authentic 2px drop-shadow
    _screen.drawSpriteShadow(renderer, "ICONS.SS", unitSprite, sentryX, sentryY,
                             2, scaleX, scaleY);

    bool isSelected = false;
    if (_screen._focusTarget != ColonyScreen::FocusTarget::None) {
      if (_screen._activeUnitType ==
              ColonyScreen::ActiveUnitType::MilitaryUnit &&
          _screen._selectedMilitaryUnitIndex == gu.index) {
        isSelected = true;
      }
    }

    if (isSelected) {
      auto iconsSS =
          _screen._iconsSheet
              ? _screen._iconsSheet
              : (_screen._assetManager
                     ? _screen._assetManager->loadSpriteSheet("ICONS.SS")
                     : nullptr);
      int sW = 8, sH = 16;
      if (iconsSS && iconsSS->data && unitSprite >= 0 &&
          static_cast<size_t>(unitSprite) < iconsSS->data->getSpriteCount()) {
        sW = iconsSS->data->getSprite(static_cast<size_t>(unitSprite))
                 .getWidth();
        sH = iconsSS->data->getSprite(static_cast<size_t>(unitSprite))
                 .getHeight();
      }
      SDL_Color rectColor =
          (_screen._focusTarget == ColonyScreen::FocusTarget::SettlementSentry)
              ? _screen.getFlashColor()
              : _screen.getColor(PaletteIndex::SelectionGreen);
      SDL_Rect sentryRect = ColonyScreen::calculateUnitBoundingBox(
          sentryX, sentryY, sW, sH, true, 2, nullptr);
      _screen.drawStrokedRect(sentryRect, rectColor, 1, true);
    }
  }

  // 7. Indoor workers standing in front of their buildings
  auto workerSpots = _screen.getIndoorWorkerSpots(colony);
  for (const auto &spot : workerSpots) {
    int spriteIdx =
        _screen.getCitizenSpriteIndex(colony.profession[spot.citizenIndex]);
    _screen.drawSpriteShadow(renderer, "ICONS.SS", spriteIdx, spot.x, spot.y, 2,
                             scaleX, scaleY);

    if (_screen._focusTarget != ColonyScreen::FocusTarget::None &&
        _screen._activeUnitType == ColonyScreen::ActiveUnitType::Citizen &&
        _screen._selectedCitizenIndex == spot.citizenIndex) {
      SDL_Color rectColor =
          (_screen._focusTarget ==
           ColonyScreen::FocusTarget::SettlementBuilding)
              ? _screen.getFlashColor()
              : _screen.getColor(PaletteIndex::SelectionGreen);
      SDL_Rect selRect = ColonyScreen::calculateUnitBoundingBox(
          spot.x, spot.y, spot.w, spot.h, true, 2, nullptr);
      _screen.drawStrokedRect(selRect, rectColor, 1, true);
    }
  }

  // 8. Optional building labels (ColonyReportOptions::labelsOnBuildings)
  if (_screen._gameState && _screen._gameState->isColonyLabelsOnBuildingsEnabled()) {
    const SDL_Color whiteCol = _screen.getColor(PaletteIndex::White);
    const auto *gd = _screen.getGameData().get();
    auto drawBldgLabel = [&](int projIdx, int x, int y) {
      std::string name = Colony::getProjectName(projIdx, gd);
      if (!name.empty() && name != "Nothing") {
        _screen.drawTextVirtual(renderer, name, x, y, whiteCol, FontType::Tiny,
                                TextAlign::Left);
      }
    };
    auto tierIdx = [](int base, uint8_t flags, int maxTier) {
      int t = (flags >= 4) ? 2 : ((flags >= 2) ? 1 : 0);
      return base + std::min(t, maxTier);
    };
    if (colony.buildings.townHall > 0)
      drawBldgLabel(9, layout.townHall.x, layout.townHall.y);
    if (colony.buildings.carpentersShop > 0)
      drawBldgLabel(tierIdx(35, colony.buildings.carpentersShop, 1),
                    layout.carpentersShop.x, layout.carpentersShop.y);
    if (colony.buildings.church > 0)
      drawBldgLabel(tierIdx(37, colony.buildings.church, 1),
                    layout.church.x, layout.church.y);
    if (colony.buildings.docks > 0)
      drawBldgLabel(tierIdx(6, colony.buildings.docks, 2),
                    layout.docks.x, layout.docks.y);
    if (colony.buildings.armory > 0)
      drawBldgLabel(tierIdx(3, colony.buildings.armory, 2),
                    layout.armory.x, layout.armory.y);
    const int effectiveWarehouseLevel = std::max<int>(
        colony.warehouseLevel,
        Colony::getBuildingTier(colony.buildings.warehouse));
    if (effectiveWarehouseLevel > 0)
      drawBldgLabel((effectiveWarehouseLevel >= 2) ? 16 : 15,
                    layout.warehouse.x, layout.warehouse.y);
    if (colony.buildings.stables > 0)
      drawBldgLabel(17, layout.stables.x, layout.stables.y);
    if (colony.buildings.schoolhouse > 0)
      drawBldgLabel(tierIdx(12, colony.buildings.schoolhouse, 2),
                    layout.schoolhouse.x, layout.schoolhouse.y);
    if (colony.buildings.customHouse > 0)
      drawBldgLabel(18, layout.customHouse.x, layout.customHouse.y);
    if (colony.buildings.printingPress > 0)
      drawBldgLabel((colony.buildings.printingPress >= 2) ? 20 : 19,
                    layout.printingPress.x, layout.printingPress.y);
    if (colony.buildings.weaversHouse > 0)
      drawBldgLabel(tierIdx(21, colony.buildings.weaversHouse, 2),
                    layout.weaversHouse.x, layout.weaversHouse.y);
    if (colony.buildings.tobacconistsHouse > 0)
      drawBldgLabel(tierIdx(24, colony.buildings.tobacconistsHouse, 2),
                    layout.tobacconistsHouse.x, layout.tobacconistsHouse.y);
    if (colony.buildings.rumDistillersHouse > 0)
      drawBldgLabel(tierIdx(27, colony.buildings.rumDistillersHouse, 2),
                    layout.rumDistillersHouse.x, layout.rumDistillersHouse.y);
    if (colony.buildings.furTradersHouse > 0)
      drawBldgLabel(tierIdx(32, colony.buildings.furTradersHouse, 2),
                    layout.furTradersHouse.x, layout.furTradersHouse.y);
    if (colony.buildings.blacksmithsHouse > 0)
      drawBldgLabel(tierIdx(39, colony.buildings.blacksmithsHouse, 2),
                    layout.blacksmithsHouse.x, layout.blacksmithsHouse.y);
  }
}

} // namespace Viceroy
