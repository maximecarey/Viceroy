#include "widgets/colony/ColonyMiddleSectionWidget.h"
#include "AssetManager.h"
#include "EntityRenderer.h"
#include "PaletteConstants.h"
#include "colonize/GameData.h"
#include "colonize/SpriteIndex.h"
#include "game/MovementSystem.h"
#include "models/Colony.h"
#include "rendering/RenderUtils.h"
#include "screens/ColonyScreen.h"

#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace Viceroy {

namespace {

constexpr int kDockStartX = 130;
constexpr int kDockStartY = 145;
constexpr int kDockShipStepX = 18;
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

ColonyMiddleSectionWidget::ColonyMiddleSectionWidget(ColonyScreen &screen)
    : _screen(screen) {}

void ColonyMiddleSectionWidget::render(SDL_Renderer *renderer,
                                       const Colonize::ColonyData &colony,
                                       const Colony &colonyModel, float scaleX,
                                       float scaleY) {
  renderScenicSlice(renderer, scaleX, scaleY);
  renderSentimentAndColonists(renderer, colony, colonyModel, scaleX, scaleY);
  renderHarborPier(renderer, colony, scaleX, scaleY);

  if (_screen._activeViewMode == 0) {
    renderResourceOutputTab(renderer, colony, colonyModel, scaleX, scaleY);
  } else if (_screen._activeViewMode == 1) {
    renderUnitsPresentTab(renderer, colony, scaleX, scaleY);
  } else if (_screen._activeViewMode == 2) {
    renderBuildingTab(renderer, colony, scaleX, scaleY);
  }

  renderModeSwitcherButtons(renderer, scaleX, scaleY);
}

void ColonyMiddleSectionWidget::renderScenicSlice(SDL_Renderer *renderer,
                                                  float scaleX, float scaleY) {
  if (_screen._assetManager) {
    auto pik = _screen._assetManager->loadPicture("COLONY.PIK");
    if (pik && pik->texture) {
      SDL_Rect srcRect{0, 0, 320, 58};
      SDL_Rect dstRect{0, static_cast<int>(std::lround(128.0f * scaleY)),
                       static_cast<int>(std::lround(320.0f * scaleX)),
                       static_cast<int>(std::lround(58.0f * scaleY))};
      SDL_RenderCopy(renderer, pik->texture, &srcRect, &dstRect);
    }
  }
}

void ColonyMiddleSectionWidget::renderSentimentAndColonists(
    SDL_Renderer *renderer, const Colonize::ColonyData &colony,
    const Colony &colonyModel, float scaleX, float scaleY) {
  const SDL_Color whiteCol = _screen.getColor(PaletteIndex::White);
  const SDL_Color greenBorder = _screen.getColor(PaletteIndex::SelectionGreen);

  // 1. Left Box (x = 0..119): Sentiment & Colonists
  // Rebel Sentiment (Betsy Ross Flag + 8% (0))
  int solPct = 0;
  if (_screen._gameState) {
    solPct = Colony::getSonsOfLibertyPercent(colony, *_screen._gameState);
  } else {
    uint32_t rebels = colony.rebelDividend;
    uint32_t divisor = colony.rebelDivisor;
    solPct = std::clamp(
        (divisor > 0) ? static_cast<int>(rebels * 100 / divisor) : 0, 0, 100);
  }
  int rebelColonists = (colony.population * solPct + 50) / 100;
  if (solPct > 0 && rebelColonists == 0) {
    rebelColonists = 1;
  }

  _screen.drawSprite(renderer, "ICONS.SS", 123, 2, 132, scaleX,
                     scaleY); // Rebel Flag at x=2
  std::string rebelStr =
      std::to_string(solPct) + "% (" + std::to_string(rebelColonists) + ")";
  _screen.drawTextVirtual(rebelStr, 15, 133, whiteCol, FontType::Tiny,
                          TextAlign::Left);

  // Loyalist Sentiment (Crown + 92% (1))
  int loyalPct = 100 - solPct;
  int loyalCount =
      std::max(0, static_cast<int>(colony.population) - rebelColonists);
  std::string crownStr =
      std::to_string(loyalPct) + "% (" + std::to_string(loyalCount) + ")";
  _screen.drawTextVirtual(crownStr, 104, 133, whiteCol, FontType::Tiny,
                          TextAlign::Right);
  _screen.drawSprite(renderer, "ICONS.SS", 124, 104, 132, scaleX,
                     scaleY); // Crown at x=104

  // Working Colonists on grass
  const int popCount = std::min(static_cast<int>(colony.population), 32);
  const int citizenStep = (popCount > 1) ? std::max(2, std::min(8, (114 - 6) / (popCount - 1))) : 8;
  int citizenSlot = 0;
  auto iconsSS = _screen._iconsSheet
                     ? _screen._iconsSheet
                     : (_screen._assetManager
                            ? _screen._assetManager->loadSpriteSheet("ICONS.SS")
                            : nullptr);
  for (int i = 0; i < popCount; ++i) {
    int colonistX = 2 + citizenSlot * citizenStep;
    int colonistY = 143;
    int colonistSprite = _screen.getCitizenSpriteIndex(colony.profession[i]);

    _screen.drawSprite(renderer, "ICONS.SS", colonistSprite, colonistX,
                       colonistY, scaleX, scaleY);

    int sW = 6, sH = 16;
    if (iconsSS && iconsSS->data && colonistSprite >= 0 &&
        static_cast<size_t>(colonistSprite) < iconsSS->data->getSpriteCount()) {
      sW = iconsSS->data->getSprite(static_cast<size_t>(colonistSprite))
               .getWidth();
      sH = iconsSS->data->getSprite(static_cast<size_t>(colonistSprite))
               .getHeight();
    }

    if (_screen._focusTarget != ColonyScreen::FocusTarget::None &&
        _screen._activeUnitType == ColonyScreen::ActiveUnitType::Citizen &&
        i == _screen._selectedCitizenIndex) {
      SDL_Color rectColor =
          (_screen._focusTarget == ColonyScreen::FocusTarget::GrassCitizen)
              ? _screen.getFlashColor()
              : greenBorder;
      _screen.drawStrokedRect(SDL_Rect{colonistX - 1, colonistY, sW + 2, sH},
                              rectColor, 1, true);
    }
    citizenSlot++;
  }

  // Per-turn colony production icons at y = 163 (fitting within left section
  // x: 3..116 inclusive)
  int requiredFood = static_cast<int>(colony.population) * 2;
  int totalFood = colonyModel.calculateGrossFoodProduction();
  int totalFish = colonyModel.calculateGrossFishProduction();
  int totalCorn = std::max(0, totalFood - totalFish);
  int horseCapacity = 0;
  int horsesBred = colonyModel.calculateHorseBreeding(horseCapacity);
  int totalConsumed = requiredFood + horsesBred;
  int consumedFood = std::min(totalFood, totalConsumed);
  int surplusFood = std::max(0, totalFood - totalConsumed);
  int missingFood = std::max(0, totalConsumed - totalFood);
  int crossCount = colonyModel.calculateCrossProduction();
  int bellCount = colonyModel.calculateBellProduction();

  int consumedCorn = std::min(totalCorn, consumedFood);
  int consumedFish = consumedFood - consumedCorn;
  int surplusCorn = totalCorn - consumedCorn;
  int surplusFish = totalFish - consumedFish;

  const size_t cornSprite = static_cast<size_t>(Colonize::Icons::Cargo::Food);
  const size_t fishSprite =
      static_cast<size_t>(Colonize::Icons::Production::Fish);
  const size_t crossSprite =
      static_cast<size_t>(Colonize::Icons::Production::Cross);
  const size_t bellSprite =
      static_cast<size_t>(Colonize::Icons::Production::Bell);

  struct ResourceGroup {
    std::vector<size_t> spriteIndices;
    int overlaySpriteIdx = -1;
  };
  std::vector<ResourceGroup> groups;

  if (consumedFood > 0) {
    ResourceGroup g;
    g.spriteIndices.reserve(consumedFood);
    for (int i = 0; i < consumedCorn; ++i)
      g.spriteIndices.push_back(cornSprite);
    for (int i = 0; i < consumedFish; ++i)
      g.spriteIndices.push_back(fishSprite);
    groups.push_back(std::move(g));
  }

  if (missingFood > 0) {
    ResourceGroup g;
    g.spriteIndices.assign(missingFood, cornSprite);
    g.overlaySpriteIdx = 55;
    groups.push_back(std::move(g));
  } else if (surplusFood > 0) {
    ResourceGroup g;
    g.spriteIndices.reserve(surplusFood);
    for (int i = 0; i < surplusCorn; ++i)
      g.spriteIndices.push_back(cornSprite);
    for (int i = 0; i < surplusFish; ++i)
      g.spriteIndices.push_back(fishSprite);
    groups.push_back(std::move(g));
  }

  if (crossCount > 0) {
    ResourceGroup g;
    g.spriteIndices.assign(crossCount, crossSprite);
    groups.push_back(std::move(g));
  }

  if (bellCount > 0) {
    ResourceGroup g;
    g.spriteIndices.assign(bellCount, bellSprite);
    groups.push_back(std::move(g));
  }

  if (groups.empty()) {
    return;
  }

  constexpr int kMinX = 3;
  constexpr int kMaxX = 116;
  constexpr int totalAvailable = kMaxX - kMinX + 1; // 114
  constexpr int baseGroupW = 8;

  int numGroups = static_cast<int>(groups.size());
  int gap = (numGroups > 1) ? 4 : 0;
  if (numGroups > 1 &&
      numGroups * baseGroupW + (numGroups - 1) * gap > totalAvailable) {
    gap = std::max(1,
                   (totalAvailable - numGroups * baseGroupW) / (numGroups - 1));
  }
  int totalGaps = (numGroups - 1) * gap;
  int availForIcons = totalAvailable - totalGaps;

  std::vector<int> naturalW(numGroups);
  int totalNatural = 0;
  for (int i = 0; i < numGroups; ++i) {
    int count = static_cast<int>(groups[i].spriteIndices.size());
    naturalW[i] = (count == 1) ? baseGroupW : (baseGroupW + (count - 1) * 8);
    totalNatural += naturalW[i];
  }

  std::vector<int> allocW(numGroups);
  if (totalNatural <= availForIcons) {
    for (int i = 0; i < numGroups; ++i) {
      allocW[i] = naturalW[i];
    }
  } else {
    int remainingSpace = availForIcons - numGroups * baseGroupW;
    int totalExtraWanted = 0;
    for (int i = 0; i < numGroups; ++i) {
      totalExtraWanted += (naturalW[i] - baseGroupW);
    }

    if (totalExtraWanted > 0 && remainingSpace > 0) {
      int extraAllocatedSum = 0;
      for (int i = 0; i < numGroups; ++i) {
        int extraWanted = naturalW[i] - baseGroupW;
        int extra = (remainingSpace * extraWanted) / totalExtraWanted;
        allocW[i] = baseGroupW + extra;
        extraAllocatedSum += extra;
      }
      int leftover = remainingSpace - extraAllocatedSum;
      for (int i = 0; i < numGroups && leftover > 0; ++i) {
        if (naturalW[i] > allocW[i]) {
          allocW[i]++;
          leftover--;
        }
      }
    } else {
      for (int i = 0; i < numGroups; ++i) {
        allocW[i] = baseGroupW;
      }
    }
  }

  int curX = kMinX;
  bool showNums = _screen.isAlwaysShowingNumbers();

  for (size_t i = 0; i < groups.size(); ++i) {
    const auto &g = groups[i];

    int remainingToEdge = kMaxX - curX + 1;
    int neededForRemaining = 0;
    for (size_t j = i + 1; j < groups.size(); ++j) {
      neededForRemaining += gap + allocW[j];
    }

    int avail = std::min(allocW[i], remainingToEdge - neededForRemaining);
    if (i + 1 == groups.size()) {
      avail = std::min(avail, remainingToEdge);
    }
    avail = std::max(baseGroupW, avail);

    ResourceRenderOptions opts;
    opts.availableWidth = avail;
    opts.drawNumber = showNums;
    opts.scaleX = scaleX;
    opts.scaleY = scaleY;
    opts.overlaySpriteIdx = g.overlaySpriteIdx;
    opts.center = false;
    opts.defaultStep = 8;
    opts.minStep = 2;
    int used = _screen.drawResourceIconSequence(
        renderer, "ICONS.SS", g.spriteIndices, curX, 163, opts);

    int advance = (used > 0) ? used : allocW[i];
    curX += advance + gap;
  }
}

void ColonyMiddleSectionWidget::renderHarborPier(
    SDL_Renderer *renderer, const Colonize::ColonyData &colony, float scaleX,
    float scaleY) {
  const SDL_Color whiteCol = _screen.getColor(PaletteIndex::White);
  const SDL_Color lightBlueCol = _screen.getColor(PaletteIndex::LightBlue);
  const SDL_Color greenBorder = _screen.getColor(PaletteIndex::SelectionGreen);
  const SDL_Color blackCol = _screen.getColor(PaletteIndex::Black);

  auto iconsSS = _screen._iconsSheet
                     ? _screen._iconsSheet
                     : (_screen._assetManager
                            ? _screen._assetManager->loadSpriteSheet("ICONS.SS")
                            : nullptr);

  // 2. Middle Box (x = 120..205): Harbor Pier, Dock Units & Cargo Holds
  auto dockUnits = _screen.getColonyDockUnitIndices(colony);
  if (dockUnits.empty()) {
    std::string noShipsText = _screen.getLabel("MISC", 11, "No Ships In Port");
    _screen.drawTextVirtual(noShipsText, 163, 132, lightBlueCol, FontType::Tiny,
                            TextAlign::Center);
    // All 6 cargo bays on the pier are unavailable (wooden crates with diagonal
    // X, Sprite 122)
    for (int s = 0; s < 6; ++s) {
      _screen.drawSprite(renderer, "ICONS.SS", 122,
                         kCargoSlotStartX + s * kCargoSlotSpacing, kCargoSlotY,
                         scaleX, scaleY);
    }
  } else {
    if (_screen._selectedDockUnitIndex < 0 ||
        _screen._selectedDockUnitIndex >= static_cast<int>(dockUnits.size())) {
      _screen._selectedDockUnitIndex = 0;
    }
    const auto &activeUnit =
        _screen._gameState
            ->getUnits()[dockUnits[_screen._selectedDockUnitIndex]];
    std::string loadingPrefix = _screen.getLabel("MISC", 23, "Loading");
    std::string loadingText =
        loadingPrefix + ": " + _screen.getShipOrWagonName(activeUnit.type);
    _screen.drawTextVirtual(loadingText, 163, 132, lightBlueCol, FontType::Tiny,
                            TextAlign::Center);

    // Flashing selection rectangle (White <-> SelectionGreen every second)
    uint32_t ticks = SDL_GetTicks();
    bool flashWhite = ((ticks / 500) % 2) == 0;
    SDL_Color flashColor = flashWhite ? whiteCol : greenBorder;

    // Render large dock icons (up to 4)
    int curShipX = kDockStartX;
    int maxDock =
        std::min<int>(kMaxDockShips, static_cast<int>(dockUnits.size()));
    const Colonize::Palette *pal =
        _screen._assetManager ? _screen._assetManager->getDefaultPalette().get()
                              : nullptr;

    for (int i = 0; i < maxDock; ++i) {
      const auto &u = _screen._gameState->getUnits()[dockUnits[i]];
      int spriteIdx = EntityRenderer::getUnitSpriteIndex(u);
      int spriteW = 14;
      int spriteH = 16;
      if (iconsSS && iconsSS->data && spriteIdx >= 0 &&
          static_cast<size_t>(spriteIdx) < iconsSS->data->getSpriteCount()) {
        spriteW =
            iconsSS->data->getSprite(static_cast<size_t>(spriteIdx)).getWidth();
        spriteH = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx))
                      .getHeight();
      }

      const auto uType = static_cast<Colonize::UnitType>(u.type);
      const bool isWagon = (uType == Colonize::UnitType::WagonTrain);
      const int unitSpriteX = curShipX + (16 - spriteW);
      const int unitSpriteY = isWagon ? (kDockStartY + 2) : kDockStartY;

      const int humanNation =
          (_screen._gameState && _screen._gameState->getHumanPlayerIndex() >= 0)
              ? _screen._gameState->getHumanPlayerIndex()
              : static_cast<int>(colony.nation);
      SDL_Color nationColor = EntityRenderer::getUnitNationColor(
          u, pal, _screen._gameData.get(), humanNation);
      int badgeX = unitSpriteX + spriteW - 7;
      if (isWagon) {
        badgeX = curShipX + 6;
      } else if (uType == Colonize::UnitType::Caravel ||
                 uType == Colonize::UnitType::Merchantman) {
        badgeX = curShipX;
      }
      const int badgeY = unitSpriteY;
      const int badgeW = 7;
      const int badgeH = 9;
      const SDL_Rect badgeRect{badgeX, badgeY, badgeW, badgeH};

      // 1. Draw unit sprite 2px drop-shadow
      _screen.drawSpriteShadow(renderer, "ICONS.SS", spriteIdx, unitSpriteX,
                               unitSpriteY, 2, scaleX, scaleY);

      // 2. Draw unit order badge behind sprite
      _screen.drawFilledRect(badgeRect, blackCol);
      _screen.drawFilledRect(
          SDL_Rect{badgeX + 1, badgeY + 1, badgeW - 2, badgeH - 2},
          nationColor);

      const bool isForeignPrivateer =
          (uType == Colonize::UnitType::Privateer &&
           u.owner != static_cast<uint8_t>(humanNation));
      char orderChar = isForeignPrivateer
                           ? 'X'
                           : EntityRenderer::getUnitOrderShortcut(
                                 u.order, _screen._gameData.get());
      if (orderChar == '\0' || orderChar == ' ')
        orderChar = '-';
      const SDL_Color orderTextColor = EntityRenderer::getUnitOrderTextColor(
          u, pal, _screen._gameData.get(), humanNation);
      _screen.drawTextVirtual(std::string(1, orderChar), badgeX + 4, badgeY + 2,
                              orderTextColor, FontType::Tiny,
                              TextAlign::Center);

      // 3. Draw unit sprite on top of badge
      _screen.drawSprite(renderer, "ICONS.SS", spriteIdx, unitSpriteX,
                         unitSpriteY, scaleX, scaleY);

      // 4. Flashing selection border if selected
      if (i == _screen._selectedDockUnitIndex) {
        SDL_Rect unitRect = _screen.calculateUnitBoundingBox(
            unitSpriteX, unitSpriteY, spriteW, spriteH, true, 2, &badgeRect, 1,
            1);
        _screen.drawStrokedRect(unitRect, flashColor, 1, true);
      }

      curShipX += kDockShipStepX;
    }

    // Render overflow units (index >= 4) as 3x4 mini boat icons
    if (dockUnits.size() > kMaxDockShips) {
      int boatX = kMiniBoatStartX;
      int boatY = kMiniBoatStartY;
      for (size_t i = kMaxDockShips; i < dockUnits.size(); ++i) {
        if (boatY > kMiniBoatStartY + 2 * kMiniBoatStepY)
          break;
        _screen.drawMiniBoat(renderer, boatX, boatY, scaleX, scaleY);
        if (static_cast<int>(i) == _screen._selectedDockUnitIndex) {
          _screen.drawStrokedRect(SDL_Rect{boatX - 1, boatY - 1, 5, 6},
                                  flashColor, 1, true);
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
    auto contained = _screen._gameData
                         ? MovementSystem::getContainedUnits(
                               *_screen._gameState, *_screen._gameData,
                               dockUnits[_screen._selectedDockUnitIndex])
                         : MovementSystem::getContainedUnits(
                               *_screen._gameState,
                               dockUnits[_screen._selectedDockUnitIndex]);
    size_t passengerIdx = 0;

    for (int s = 0; s < 6; ++s) {
      int slotX = kCargoSlotStartX + s * kCargoSlotSpacing;
      int slotY = kCargoSlotY;
      if (s >= capacity) {
        // Unavailable cargo hold: Sprite 122 (wooden crate with diagonal X)
        _screen.drawSprite(renderer, "ICONS.SS", 122, slotX, slotY, scaleX,
                           scaleY);
      } else {
        if (s < activeUnit.getActiveCommodityHoldCount() && activeUnit.cargoHold[s] > 0) {
          uint8_t qty = activeUnit.cargoHold[s];
          uint8_t cargoType = activeUnit.getCargoItem(s);
          size_t resSprite = (qty >= 100) ? (22 + cargoType) : (38 + cargoType);
          _screen.drawSprite(renderer, "ICONS.SS", resSprite, slotX + 1, slotY,
                             scaleX, scaleY);
        } else if (passengerIdx < contained.size()) {
          int pUnitIdx = contained[passengerIdx++];
          const auto &pu = _screen._gameState->getUnits()[pUnitIdx];
          int spriteIdx = EntityRenderer::getUnitSpriteIndex(pu);
          if (spriteIdx >= 0) {
            _screen.drawSprite(renderer, "ICONS.SS", spriteIdx, slotX + 1,
                               slotY, scaleX, scaleY);
          }
        }
      }
    }
  }
}

void ColonyMiddleSectionWidget::renderResourceOutputTab(
    SDL_Renderer *renderer, const Colonize::ColonyData &colony,
    const Colony &colonyModel, float scaleX, float scaleY) {
  // Tab 0 (Top button): Resource Output Tab (Authentic DOS Production Rows)
  int tileProd[16] = {};
  for (const auto &cy : colonyModel.calculateCenterTileYield()) {
    int idx = static_cast<int>(cy.cargo);
    if (idx >= 0 && idx < 16)
      tileProd[idx] += cy.count;
  }
  for (int t = 0; t < 8; ++t) {
    if (colony.tiles[t] >= 0) {
      auto ty = colonyModel.calculateWorkedTileYield(t);
      int idx = static_cast<int>(ty.cargo);
      if (idx >= 0 && idx < 16)
        tileProd[idx] += ty.count;
    }
  }

  // Row 1 (y = 136): Raw crops & minerals
  const int row1Cargos[] = {static_cast<int>(Colonize::CargoType::Sugar),
                            static_cast<int>(Colonize::CargoType::Tobacco),
                            static_cast<int>(Colonize::CargoType::Cotton),
                            static_cast<int>(Colonize::CargoType::Furs),
                            static_cast<int>(Colonize::CargoType::Ore),
                            static_cast<int>(Colonize::CargoType::Silver)};
  struct ProductionGroup {
    size_t spriteIdx;
    int count;
    int defaultStep;
    int overlaySpriteIdx = -1;
    bool noGapAfter = false;
    bool suppressNumber = false;
  };
  std::vector<ProductionGroup> activeRow1;
  for (int c : row1Cargos) {
    int prod = tileProd[c];
    int dStep = (c == static_cast<int>(Colonize::CargoType::Ore) ||
                 c == static_cast<int>(Colonize::CargoType::Silver))
                    ? 9
                    : 11;

    int occ = -1;
    if (c == static_cast<int>(Colonize::CargoType::Sugar))
      occ = 9;
    else if (c == static_cast<int>(Colonize::CargoType::Tobacco))
      occ = 10;
    else if (c == static_cast<int>(Colonize::CargoType::Cotton))
      occ = 11;
    else if (c == static_cast<int>(Colonize::CargoType::Furs))
      occ = 12;
    else if (c == static_cast<int>(Colonize::CargoType::Ore))
      occ = 14;

    int workshopCap = (occ >= 0) ? colonyModel.getBuildingProduction(static_cast<uint8_t>(occ)) : 0;
    int rawNeeded = workshopCap;
    if (occ == 14 && colony.buildings.blacksmithsHouse >= 4) {
      rawNeeded =
          (workshopCap * 2 + 2) / 3; // Iron Works uses 2 Ore per 3 Tools
    }
    int deficit = std::max(0, rawNeeded - prod);
    if (prod > 0) {
      activeRow1.push_back(
          {22 + static_cast<size_t>(c), prod, dStep, -1, deficit > 0, false});
    }
    if (deficit > 0) {
      activeRow1.push_back(
          {22 + static_cast<size_t>(c), deficit, dStep, 55, false, false});
    }
  }

  if (!activeRow1.empty()) {
    const int gap = 4;
    const int totalAvailable = 87; // 302 - 215
    int numGaps = 0;
    for (size_t i = 0; i + 1 < activeRow1.size(); ++i) {
      if (!activeRow1[i].noGapAfter) {
        ++numGaps;
      }
    }
    int totalGaps = numGaps * gap;
    int availForIcons = std::max(10, totalAvailable - totalGaps);

    int totalNaturalWidth = 0;
    for (const auto &g : activeRow1) {
      int sW = (g.defaultStep > 10) ? 8 : 10;
      totalNaturalWidth +=
          (g.count == 1) ? sW : (sW + (g.count - 1) * g.defaultStep);
    }

    int curX1 = 215;
    for (size_t i = 0; i < activeRow1.size(); ++i) {
      const auto &g = activeRow1[i];
      int sW = (g.defaultStep > 10) ? 8 : 10;
      int naturalW = (g.count == 1) ? sW : (sW + (g.count - 1) * g.defaultStep);
      int groupAvail = naturalW;
      if (totalNaturalWidth > availForIcons) {
        groupAvail = (availForIcons * naturalW) / totalNaturalWidth;
      }
      int minGroupAvail = sW + (g.count > 1 ? std::min(g.count - 1, 3) * 2 : 0);
      groupAvail = std::max(minGroupAvail, groupAvail);
      if (i + 1 == activeRow1.size()) {
        groupAvail = std::min(naturalW, std::max(sW, 302 - curX1));
      }
      bool showNums = !g.suppressNumber && _screen.isAlwaysShowingNumbers();
      ResourceRenderOptions opts;
      opts.availableWidth = groupAvail;
      opts.drawNumber = showNums;
      opts.scaleX = scaleX;
      opts.scaleY = scaleY;
      opts.overlaySpriteIdx = g.overlaySpriteIdx;
      opts.center = false;
      opts.defaultStep = g.defaultStep;
      opts.minStep = 2;
      int used = _screen.drawResourceIcons(renderer, "ICONS.SS", g.spriteIdx,
                                           g.count, curX1, 136, opts);
      if (g.noGapAfter) {
        curX1 += std::max(3, used - sW + 3);
      } else {
        curX1 += used + gap;
      }
    }
  }

  // Row 2 (y = 150): Horses (Cargo 8) and manufactured goods (Rum, Cigars,
  // Cloth, Coats, Tools, Muskets)
  std::vector<ProductionGroup> activeRow2;
  activeRow2.reserve(16);

  // 1. Horses
  int horseCap = 0;
  int bred = colonyModel.calculateHorseBreeding(horseCap);
  if (horseCap > 0) {
    int horseDeficit = std::max(0, horseCap - bred);
    if (horseDeficit > 0) {
      activeRow2.push_back({30, horseDeficit, 14, 55, bred > 0, false});
    }
    if (bred > 0) {
      activeRow2.push_back({30, bred, 14, -1, false, horseDeficit > 0});
    }
  }

  // 2. Finished Manufactured Goods
  struct Row2Workshop {
    int occ;
    Colonize::CargoType rawCargo;
    Colonize::CargoType finCargo;
  };
  const Row2Workshop row2Workshops[] = {
      {9, Colonize::CargoType::Sugar, Colonize::CargoType::Rum},
      {10, Colonize::CargoType::Tobacco, Colonize::CargoType::Cigars},
      {11, Colonize::CargoType::Cotton, Colonize::CargoType::Cloth},
      {12, Colonize::CargoType::Furs, Colonize::CargoType::Coats},
      {14, Colonize::CargoType::Ore, Colonize::CargoType::Tools},
      {15, Colonize::CargoType::Tools, Colonize::CargoType::Muskets}};

  int toolsProduced = 0;
  for (const auto &w : row2Workshops) {
    int workshopCap = colonyModel.getBuildingProduction(static_cast<uint8_t>(w.occ));
    if (workshopCap <= 0)
      continue;
    int rawIdx = static_cast<int>(w.rawCargo);
    int finIdx = static_cast<int>(w.finCargo);
    int availableRaw = tileProd[rawIdx] +
                       static_cast<int>(colony.stock[rawIdx]) +
                       ((w.occ == 15) ? toolsProduced : 0);
    int maxOutput = (w.occ == 14 && colony.buildings.blacksmithsHouse >= 4)
                        ? ((availableRaw * 3) / 2)
                        : availableRaw;
    int prod = std::min(workshopCap, maxOutput);
    int deficit = std::max(0, workshopCap - prod);
    if (w.occ == 14) {
      toolsProduced = prod;
    }
    if (prod > 0) {
      activeRow2.push_back(
          {22 + static_cast<size_t>(finIdx), prod, 11, -1, deficit > 0, false});
    }
    if (deficit > 0) {
      activeRow2.push_back(
          {22 + static_cast<size_t>(finIdx), deficit, 11, 55, false, false});
    }
  }

  int curX2 = 215;
  const int totalAvailable2 = 87; // 302 - 215
  if (!activeRow2.empty()) {
    const int gap = 4;
    int numGaps = 0;
    for (size_t i = 0; i + 1 < activeRow2.size(); ++i) {
      if (!activeRow2[i].noGapAfter) {
        ++numGaps;
      }
    }
    int totalGaps = numGaps * gap;
    int availForIcons = std::max(10, totalAvailable2 - totalGaps);

    int totalNaturalWidth = 0;
    for (const auto &g : activeRow2) {
      int sW = (g.spriteIdx == 30) ? 11 : 8;
      totalNaturalWidth +=
          (g.count == 1) ? sW : (sW + (g.count - 1) * g.defaultStep);
    }

    for (size_t i = 0; i < activeRow2.size(); ++i) {
      const auto &g = activeRow2[i];
      int sW = (g.spriteIdx == 30) ? 11 : 8;
      int naturalW = (g.count == 1) ? sW : (sW + (g.count - 1) * g.defaultStep);
      int groupAvail = naturalW;
      if (totalNaturalWidth > availForIcons) {
        groupAvail = (availForIcons * naturalW) / totalNaturalWidth;
      }
      int minGroupAvail = sW + (g.count > 1 ? std::min(g.count - 1, 3) * 2 : 0);
      groupAvail = std::max(minGroupAvail, groupAvail);
      if (i + 1 == activeRow2.size()) {
        if (totalNaturalWidth > availForIcons) {
          groupAvail = std::min(naturalW, std::max(sW, 302 - curX2));
        } else {
          groupAvail = std::min(groupAvail, std::max(sW, 302 - curX2));
        }
      }
      bool showNums = !g.suppressNumber && _screen.isAlwaysShowingNumbers();
      ResourceRenderOptions opts;
      opts.availableWidth = groupAvail;
      opts.drawNumber = showNums;
      opts.scaleX = scaleX;
      opts.scaleY = scaleY;
      opts.overlaySpriteIdx = g.overlaySpriteIdx;
      opts.center = false;
      opts.defaultStep = g.defaultStep;
      opts.minStep = 2;
      int used = _screen.drawResourceIcons(renderer, "ICONS.SS", g.spriteIdx,
                                           g.count, curX2, 150, opts);
      if (g.noGapAfter) {
        curX2 += std::max(3, used - sW + 3);
      } else {
        curX2 += used + gap;
      }
    }
  }

  // Row 3 (y = 164): Lumber and Hammers
  struct Row3Item {
    size_t spriteIdx;
    int count;
    int yPos;
    int defaultStep;
    int overlaySpriteIdx = -1;
    bool isWood = false;
    bool isHammer = false;
  };
  std::vector<Row3Item> activeRow3;
  activeRow3.reserve(8);
  int lumberIdx = static_cast<int>(Colonize::CargoType::Lumber);
  int lumberProd = tileProd[lumberIdx];
  int hammerCapacity = colonyModel.calculateHammerProductionCapacity();
  if (hammerCapacity > 0) {
    int lumberStock = colony.stock[lumberIdx];
    int availableLumber = lumberProd + lumberStock;
    int hammers = std::min(hammerCapacity, availableLumber);
    int consumedLumber = std::min(hammerCapacity, lumberProd);
    int deficitLumber = std::max(0, hammerCapacity - lumberProd);
    int surplusLumber = std::max(0, lumberProd - hammerCapacity);

    if (consumedLumber > 0) {
      activeRow3.push_back({22 + static_cast<size_t>(lumberIdx), consumedLumber,
                            164, 11, -1, true, false});
    }
    if (deficitLumber > 0) {
      activeRow3.push_back({22 + static_cast<size_t>(lumberIdx), deficitLumber,
                            164, 11, 55, true, false});
    }
    if (surplusLumber > 0) {
      activeRow3.push_back({22 + static_cast<size_t>(lumberIdx), surplusLumber,
                            164, 11, -1, true, false});
    }
    if (hammers > 0) {
      activeRow3.push_back({54, hammers, 164, 9, -1, false, true});
    }
  } else {
    if (lumberProd > 0) {
      activeRow3.push_back({22 + static_cast<size_t>(lumberIdx), lumberProd,
                            164, 11, -1, true, false});
    }
  }

  if (!activeRow3.empty()) {
    const int baseGap = 4;
    const int totalAvailable3 = 87; // 302 - 215
    int numGroups3 = static_cast<int>(activeRow3.size());
    int totalNaturalWidth = 0;
    for (const auto &item : activeRow3) {
      int sW = (item.defaultStep > 10) ? 8 : 10;
      totalNaturalWidth +=
          (item.count == 1) ? sW : (sW + (item.count - 1) * item.defaultStep);
    }

    int totalRequiredWithBaseGaps =
        totalNaturalWidth + std::max(0, numGroups3 - 1) * baseGap;
    int slack = totalAvailable3 - totalRequiredWithBaseGaps;
    int extraWoodHammerGap = 0;
    if (slack > 0) {
      bool hasWood = false;
      bool hasHammer = false;
      for (const auto &item : activeRow3) {
        if (item.isWood)
          hasWood = true;
        if (item.isHammer)
          hasHammer = true;
      }
      if (hasWood && hasHammer) {
        extraWoodHammerGap = std::min(4, slack);
      }
    }

    int totalGaps3 = std::max(0, numGroups3 - 1) * baseGap + extraWoodHammerGap;
    int availForIcons3 = std::max(10, totalAvailable3 - totalGaps3);

    int curX3 = 215;
    for (size_t i = 0; i < activeRow3.size(); ++i) {
      const auto &item = activeRow3[i];
      int sW = (item.defaultStep > 10) ? 8 : 10;
      int naturalW =
          (item.count == 1) ? sW : (sW + (item.count - 1) * item.defaultStep);
      int groupAvail = naturalW;
      if (totalNaturalWidth > availForIcons3) {
        groupAvail = (availForIcons3 * naturalW) / totalNaturalWidth;
      }
      if (i + 1 == activeRow3.size()) {
        groupAvail = std::min(groupAvail, 302 - curX3);
      }
      ResourceRenderOptions opts;
      opts.availableWidth = groupAvail;
      opts.drawNumber = _screen.isAlwaysShowingNumbers();
      opts.scaleX = scaleX;
      opts.scaleY = scaleY;
      opts.overlaySpriteIdx = item.overlaySpriteIdx;
      opts.center = false;
      opts.defaultStep = item.defaultStep;
      opts.minStep = 3;
      int used = _screen.drawResourceIcons(renderer, "ICONS.SS", item.spriteIdx,
                                           item.count, curX3, item.yPos, opts);

      int currentGap = baseGap;
      if (item.isWood && i + 1 < activeRow3.size() &&
          activeRow3[i + 1].isHammer) {
        currentGap += extraWoodHammerGap;
      }
      curX3 += used + currentGap;
    }
  }
}

void ColonyMiddleSectionWidget::renderUnitsPresentTab(
    SDL_Renderer *renderer, const Colonize::ColonyData &colony, float scaleX,
    float scaleY) {
  const SDL_Color lightBlueCol = _screen.getColor(PaletteIndex::LightBlue);
  const SDL_Color greenBorder = _screen.getColor(PaletteIndex::SelectionGreen);
  const SDL_Color blackCol = _screen.getColor(PaletteIndex::Black);

  auto iconsSS = _screen._iconsSheet
                     ? _screen._iconsSheet
                     : (_screen._assetManager
                            ? _screen._assetManager->loadSpriteSheet("ICONS.SS")
                            : nullptr);

  // Tab 1 (Middle button): Military units list ("Units Present")
  std::string unitsPresentText = _screen.getLabel("CMISC", 1, "Units Present");
  _screen.drawTextVirtual(unitsPresentText, 255, 132, lightBlueCol,
                          FontType::Tiny, TextAlign::Center);

  auto milUnits = _screen.getColonyMilitaryUnitIndices(colony);
  const Colonize::Palette *pal =
      _screen._assetManager ? _screen._assetManager->getDefaultPalette().get()
                            : nullptr;

  // First row of units bottom-aligned to y = 174
  int curX = 212;
  size_t m = 0;
  for (; m < milUnits.size(); ++m) {
    const auto &u = _screen._gameState->getUnits()[milUnits[m]];
    int spriteIdx = EntityRenderer::getUnitSpriteIndex(u);
    int sW = 8, sH = 16;
    if (iconsSS && iconsSS->data && spriteIdx >= 0 &&
        static_cast<size_t>(spriteIdx) < iconsSS->data->getSpriteCount()) {
      sW = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx)).getWidth();
      sH = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx)).getHeight();
    }

    bool isWide = (sW >= 12);
    int unitSpriteX = isWide ? (curX + 2) : (curX + 3);
    int unitSpriteY = 174 - sH;

    // Draw unit order badge (black outer border + nation color background +
    // order glyph)
    const int humanNation =
        (_screen._gameState && _screen._gameState->getHumanPlayerIndex() >= 0)
            ? _screen._gameState->getHumanPlayerIndex()
            : static_cast<int>(colony.nation);
    SDL_Color nationColor = EntityRenderer::getUnitNationColor(
        u, pal, _screen._gameData.get(), humanNation);
    const SDL_Point badgeOff = EntityRenderer::getUnitBadgeNativeOffset(u, sW);
    int badgeX = isWide ? (curX + badgeOff.x) : (unitSpriteX + sW - 1);
    int badgeY = isWide ? (unitSpriteY + badgeOff.y) : 165;
    int badgeW = 7;
    int badgeH = 9;
    SDL_Rect badgeRect{badgeX, badgeY, badgeW, badgeH};

    int padX = isWide ? 0 : 1;
    SDL_Rect unitRect = _screen.calculateUnitBoundingBox(
        unitSpriteX, unitSpriteY, sW, sH, true, 2, &badgeRect, padX, 1);

    // Check if unit conflicts with mode switcher (at x >= 304)
    if (unitRect.x + unitRect.w > 304) {
      break;
    }

    // Draw unit sprite with authentic 2px drop-shadow, order badge behind, and
    // unit sprite on top
    _screen.drawSpriteShadow(renderer, "ICONS.SS", spriteIdx, unitSpriteX,
                             unitSpriteY, 2, scaleX, scaleY);

    _screen.drawFilledRect(badgeRect, blackCol);
    _screen.drawFilledRect(
        SDL_Rect{badgeX + 1, badgeY + 1, badgeW - 2, badgeH - 2}, nationColor);

    const bool isForeignPrivateer =
        (static_cast<Colonize::UnitType>(u.type) ==
             Colonize::UnitType::Privateer &&
         u.owner != static_cast<uint8_t>(humanNation));
    char orderChar = isForeignPrivateer ? 'X'
                                        : EntityRenderer::getUnitOrderShortcut(
                                              u.order, _screen._gameData.get());
    if (orderChar == '\0' || orderChar == ' ')
      orderChar = '-';
    const SDL_Color orderTextColor = EntityRenderer::getUnitOrderTextColor(
        u, pal, _screen._gameData.get(), humanNation);
    _screen.drawTextVirtual(std::string(1, orderChar), badgeX + 4, badgeY + 2,
                            orderTextColor, FontType::Tiny, TextAlign::Center);

    _screen.drawSprite(renderer, "ICONS.SS", spriteIdx, unitSpriteX,
                       unitSpriteY, scaleX, scaleY);

    // Selection rectangle encompassing sprite, shadow, and order badge
    if (_screen._activeUnitType == ColonyScreen::ActiveUnitType::MilitaryUnit &&
        static_cast<int>(m) == _screen._selectedMilitaryUnitIndex) {
      SDL_Color rectColor =
          (_screen._focusTarget == ColonyScreen::FocusTarget::MilitaryTabUnit)
              ? _screen.getFlashColor()
              : greenBorder;
      _screen.drawStrokedRect(unitRect, rectColor, 1, true);
    }

    // Exactly 1px space between units
    curX = unitRect.x + unitRect.w + 1;
  }

  // Second row of overflow units scaled down 2.5x without orders,
  // bottom-aligned to y = 156
  int overflowX = 212;
  for (; m < milUnits.size(); ++m) {
    const auto &u = _screen._gameState->getUnits()[milUnits[m]];
    int spriteIdx = EntityRenderer::getUnitSpriteIndex(u);
    int sW = 8, sH = 16;
    if (iconsSS && iconsSS->data && spriteIdx >= 0 &&
        static_cast<size_t>(spriteIdx) < iconsSS->data->getSpriteCount()) {
      sW = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx)).getWidth();
      sH = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx)).getHeight();
    }

    int miniW = std::max(1, static_cast<int>(std::round(sW / 2.5f)));
    int miniH = std::max(1, static_cast<int>(std::round(sH / 2.5f)));
    int miniY = 156 - miniH;

    if (overflowX + miniW > 303)
      break;

    _screen.drawSpriteScaled(renderer, "ICONS.SS", spriteIdx, overflowX, miniY,
                             miniW, miniH, scaleX, scaleY);

    if (_screen._activeUnitType == ColonyScreen::ActiveUnitType::MilitaryUnit &&
        static_cast<int>(m) == _screen._selectedMilitaryUnitIndex) {
      SDL_Color rectColor =
          (_screen._focusTarget == ColonyScreen::FocusTarget::MilitaryTabUnit)
              ? _screen.getFlashColor()
              : greenBorder;
      _screen.drawStrokedRect(
          SDL_Rect{overflowX - 1, miniY - 1, miniW + 2, miniH + 2}, rectColor,
          1, true);
    }

    overflowX += miniW + 2;
  }
}

void ColonyMiddleSectionWidget::renderBuildingTab(
    SDL_Renderer *renderer, const Colonize::ColonyData &colony, float scaleX,
    float scaleY) {
  const SDL_Color whiteCol = _screen.getColor(PaletteIndex::White);
  const SDL_Color lightBlueCol = _screen.getColor(PaletteIndex::LightBlue);

  auto iconsSS = _screen._iconsSheet
                     ? _screen._iconsSheet
                     : (_screen._assetManager
                            ? _screen._assetManager->loadSpriteSheet("ICONS.SS")
                            : nullptr);

  // Tab 2 (Third button): Building / Construction Tab ("Make")
  std::string projName;
  if (colony.buildingInProduction == 255) {
    projName = _screen.getLabel("CTITLE", 5, "(No Production)");
  } else {
    projName = Colony::getProjectName(colony.buildingInProduction,
                                      _screen._gameData.get());
  }
  _screen.drawTextVirtual(projName, 256, 132, lightBlueCol, FontType::Tiny,
                          TextAlign::Center);

  std::string buyText = _screen.getLabel("CTITLE", 2, "BUY");
  std::string changeText = _screen.getLabel("CTITLE", 3, "CHANGE");

  // Inset 3D BUY button at (216, 138, 17, 9) - hidden when no project is selected
  if (colony.buildingInProduction != 255) {
    int buyX = 216, buyY = 138, buyW = 17, buyH = 9;
    _screen.drawFilledRect(SDL_Rect{buyX, buyY, buyW, 1}, lightBlueCol);
    _screen.drawFilledRect(SDL_Rect{buyX, buyY, 1, buyH}, lightBlueCol);
    _screen.drawFilledRect(SDL_Rect{buyX + 1, buyY + buyH - 1, buyW - 1, 1},
                           whiteCol);
    _screen.drawFilledRect(SDL_Rect{buyX + buyW - 1, buyY + 1, 1, buyH - 1},
                           whiteCol);
    _screen.drawTextVirtual(buyText, buyX + buyW / 2 + 1, buyY + 2, whiteCol,
                            FontType::Tiny, TextAlign::Center);
  }

  // Inset 3D CHANGE button at (270, 138, 29, 9) - flashes inverted when completion flag is set
  int changeX = 270, changeY = 138, changeW = 29, changeH = 9;
  const bool invertChange = _screen.isChangeButtonFlashInverted();
  const SDL_Color topLeftEdge = invertChange ? whiteCol : lightBlueCol;
  const SDL_Color bottomRightEdge = invertChange ? lightBlueCol : whiteCol;
  const SDL_Color changeTextCol = invertChange ? lightBlueCol : whiteCol;

  if (invertChange) {
    _screen.drawFilledRect(
        SDL_Rect{changeX + 1, changeY + 1, changeW - 2, changeH - 2}, whiteCol);
  }
  _screen.drawFilledRect(SDL_Rect{changeX, changeY, changeW, 1}, topLeftEdge);
  _screen.drawFilledRect(SDL_Rect{changeX, changeY, 1, changeH}, topLeftEdge);
  _screen.drawFilledRect(
      SDL_Rect{changeX + 1, changeY + changeH - 1, changeW - 1, 1},
      bottomRightEdge);
  _screen.drawFilledRect(
      SDL_Rect{changeX + changeW - 1, changeY + 1, 1, changeH - 1},
      bottomRightEdge);
  _screen.drawTextVirtual(changeText, changeX + changeW / 2, changeY + 2,
                          changeTextCol, FontType::Tiny, TextAlign::Center);

  // Render accumulated hammers (including while buildingInProduction == 255)
  // and tool requirement when an active project is selected (Story 2.5)
  int hammersProduced = 0;
  int hammersPerRow = 0;
  int toolsReq = 0;
  if (colony.buildingInProduction != 255) {
    int prodCost = Colony::getProjectCost(colony.buildingInProduction,
                                          _screen._gameData.get());
    toolsReq = Colony::getProjectToolsRequired(
        colony.buildingInProduction, _screen._gameData.get());
    hammersProduced = std::min<int>(colony.hammers, prodCost);
    if (prodCost > 0) {
      hammersPerRow = (prodCost + 2) / 3;
    }
  } else if (colony.hammers > 0) {
    hammersProduced = static_cast<int>(colony.hammers);
    hammersPerRow = std::max(10, (hammersProduced + 2) / 3);
  }

  if (hammersProduced > 0 && hammersPerRow > 0) {
    float spriteW = 8.0f;
    if (iconsSS && iconsSS->data && 54 < iconsSS->data->getSpriteCount()) {
      spriteW = static_cast<float>(iconsSS->data->getSprite(54).getWidth());
    }

    float dynamicSpacing =
        (hammersPerRow > 1)
            ? ((88.0f - spriteW) / static_cast<float>(hammersPerRow - 1))
            : spriteW;
    float spacing = std::clamp(dynamicSpacing, 1.0f, spriteW);

    int rowCounts[3] = {0, 0, 0};
    for (int r = 0; r < 3; ++r) {
      if (r == 0) {
        rowCounts[r] = std::min(hammersProduced, hammersPerRow);
      } else if (r == 1) {
        rowCounts[r] = std::min(std::max(0, hammersProduced - hammersPerRow),
                                hammersPerRow);
      } else {
        rowCounts[r] = std::min(
            std::max(0, hammersProduced - 2 * hammersPerRow), hammersPerRow);
      }

      const int maxIcons =
          std::max(1, static_cast<int>((88.0f - spriteW) / spacing) + 1);
      const int drawCount = std::min(rowCounts[r], maxIcons);
      int hy = 149 + r * 6;
      for (int k = 0; k < drawCount; ++k) {
        int hx = 212 + static_cast<int>(std::round(k * spacing));
        _screen.drawSprite(renderer, "ICONS.SS", 54, hx, hy, scaleX, scaleY);
      }
    }

    const SDL_Color blackCol = _screen.getColor(PaletteIndex::Black);
    for (int r = 0; r < 3; ++r) {
      if (rowCounts[r] <= 0) {
        continue;
      }
      const bool shouldDrawRowNumber =
          _screen.isAlwaysShowingNumbers() ||
          (spacing <= 1.0f && rowCounts[r] > 1);
      if (!shouldDrawRowNumber) {
        continue;
      }
      const std::string countStr = std::to_string(rowCounts[r]);
      const int textW = _screen.measureText(countStr, FontType::Tiny);
      const int boxW = (rowCounts[r] < 10) ? 5 : (textW + 2);
      const int boxH = 7;
      const int boxX = 212 + 2;
      const int boxY = (149 + r * 6) + 1;
      _screen.drawFilledRect(SDL_Rect{boxX, boxY, boxW, boxH}, blackCol);
      _screen.drawTextVirtual(countStr, boxX + 1, boxY + 1, whiteCol,
                              FontType::Tiny, TextAlign::Left);
    }
  }

  if (colony.buildingInProduction != 255 && toolsReq > 0) {
    std::string reqWord = _screen.getLabel("MISC", 43, "Requires");
    std::string toolsName =
        (_screen._gameData && _screen._gameData->getCargoByIndex(14))
            ? _screen._gameData->getCargoByIndex(14)->name
            : "Tools";
    std::string reqMsg = "(" + reqWord + " " + std::to_string(toolsReq) +
                         " " + toolsName + ")";
    const int toolsIdx = static_cast<int>(Colonize::CargoType::Tools);
    bool hasEnoughTools = (colony.stock[toolsIdx] >= toolsReq);
    SDL_Color reqColor = hasEnoughTools
                             ? _screen.getColor(PaletteIndex::LightGray)
                             : whiteCol;
    _screen.drawTextVirtual(reqMsg, 256, 170, reqColor, FontType::Tiny,
                            TextAlign::Center);
  }
}

void ColonyMiddleSectionWidget::renderModeSwitcherButtons(
    SDL_Renderer *renderer, float scaleX, float scaleY) {
  const SDL_Color inactiveBorder =
      _screen.getColor(PaletteIndex::InactiveBorder);
  const SDL_Color shadowCol = _screen.getColor(PaletteIndex::StockBlue);

  auto drawModeButton = [&](int btnY, size_t iconIdx, bool isActive) {
    if (isActive) {
      // Active button: shifted 1px right and 1px down into sunken state
      SDL_Rect btnRect{304, btnY + 1, 14, 13};
      // 1px drop shadow on the top-left (sunken)
      _screen.drawFilledRect(SDL_Rect{303, btnY, 14, 1}, shadowCol);
      _screen.drawFilledRect(SDL_Rect{303, btnY, 1, 13}, shadowCol);
      _screen.drawStrokedRect(btnRect, inactiveBorder, 1, true);
      _screen.drawSprite(renderer, "ICONS.SS", iconIdx, 304, btnY + 1, scaleX,
                         scaleY);
    } else {
      // Inactive button: raised state at x = 303, y = btnY
      SDL_Rect btnRect{303, btnY, 14, 13};
      // 1px drop shadow on the bottom-right (raised)
      _screen.drawFilledRect(SDL_Rect{304, btnY + 13, 14, 1}, shadowCol);
      _screen.drawFilledRect(SDL_Rect{317, btnY + 1, 1, 13}, shadowCol);
      _screen.drawStrokedRect(btnRect, inactiveBorder, 1, true);
      _screen.drawSprite(renderer, "ICONS.SS", iconIdx, 303, btnY, scaleX,
                         scaleY);
    }
  };

  drawModeButton(132, 67,
                 _screen._activeViewMode == 0); // Resource Output (Button 1)
  drawModeButton(147, 68,
                 _screen._activeViewMode == 1); // Units Present (Button 2)
  drawModeButton(162, 69,
                 _screen._activeViewMode == 2); // Building / Make (Button 3)
}

} // namespace Viceroy
