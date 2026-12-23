#include "models/Colony.h"
#include "colonize/PhysSprites.h"
#include "colonize/SpriteIndex.h"
#include "game/GameState.h"
#include "game/MovementSystem.h"
#include "game/UnitActionSystem.h"
#include "rendering/TileRenderer.h"
#include <algorithm>

namespace Viceroy {

static const int kSurroundingTileOffsets[8][2] = {
    {0, -1},  // 0: North
    {1, 0},   // 1: East
    {0, 1},   // 2: South
    {-1, 0},  // 3: West
    {-1, -1}, // 4: NorthWest
    {1, -1},  // 5: NorthEast
    {1, 1},   // 6: SouthEast
    {-1, 1}   // 7: SouthWest
};

Colony::Colony(Colonize::ColonyData &data, const GameState &gameState,
               const Colonize::GameData *gameData)
    : _data(data), _gameState(gameState), _gameData(gameData) {}

int Colony::getTileIndexFromOffset(int dx, int dy) {
  for (int i = 0; i < 8; ++i) {
    if (kSurroundingTileOffsets[i][0] == dx &&
        kSurroundingTileOffsets[i][1] == dy) {
      return i;
    }
  }
  return -1;
}

void Colony::getOffsetFromTileIndex(int index, int &outDx, int &outDy) {
  if (index >= 0 && index < 8) {
    outDx = kSurroundingTileOffsets[index][0];
    outDy = kSurroundingTileOffsets[index][1];
  } else {
    outDx = 0;
    outDy = 0;
  }
}

bool Colony::isCoastal(const Colonize::ColonyData &colony,
                       const GameState &gameState) {
  for (int dy = -1; dy <= 1; ++dy) {
    for (int dx = -1; dx <= 1; ++dx) {
      if (dx == 0 && dy == 0)
        continue;
      int tx = colony.x + dx;
      int ty = colony.y + dy;
      if (tx >= 0 && tx < gameState.getMapWidth() && ty >= 0 &&
          ty < gameState.getMapHeight()) {
        uint8_t l0 = gameState.getTile(0, tx, ty).full;
        if (Colonize::isWaterTile(l0)) {
          return true;
        }
      }
    }
  }
  return false;
}

bool Colony::isTileWorked(int offsetIdx) const {
  return offsetIdx >= 0 && offsetIdx < 8 && _data.tiles[offsetIdx] >= 0;
}

int Colony::getWorkerCitizenIndex(int offsetIdx) const {
  return (offsetIdx >= 0 && offsetIdx < 8) ? _data.tiles[offsetIdx] : -1;
}

static const Colonize::TerrainType *
getTerrainAtTile(int tileX, int tileY, const GameState &gameState,
                 const Colonize::GameData *gameData) {
  if (!gameData)
    gameData = gameState.getGameData();
  if (!gameData)
    return nullptr;
  if (tileX < 0 || tileX >= gameState.getMapWidth() || tileY < 0 ||
      tileY >= gameState.getMapHeight()) {
    return nullptr;
  }
  const uint8_t l0 = gameState.getTile(0, tileX, tileY).full;
  if (tileY == 0 || tileY == gameState.getMapHeight() - 1 ||
      Colonize::isArcticTile(l0)) {
    if (!gameData->getOtherTerrain().empty()) {
      return &gameData->getOtherTerrain()[0]; // Arctic
    }
    return nullptr;
  }

  const uint8_t forestBits = l0 & 0x18;
  const bool isWater = Colonize::isWaterTile(l0);
  if (isWater) {
    const int seaType = (l0 & 0x07);
    if (seaType == 2 && gameData->getOtherTerrain().size() > 2) {
      return &gameData->getOtherTerrain()[2]; // Sea Lane
    }
    if (gameData->getOtherTerrain().size() > 1) {
      return &gameData->getOtherTerrain()[1]; // Ocean
    }
    return nullptr;
  }

  const bool isMountain = (l0 & 0xA0) == 0xA0;
  if (isMountain && gameData->getOtherTerrain().size() > 3) {
    return &gameData->getOtherTerrain()[3]; // Mountains
  }

  const bool isForest = (forestBits == 0x08 || forestBits == 0x10);
  const bool isHill = !isForest && (l0 & 0x20) != 0 && (l0 & 0x80) == 0;
  if (isHill && gameData->getOtherTerrain().size() > 4) {
    return &gameData->getOtherTerrain()[4]; // Hills
  }

  const int baseType = (l0 & 0x07);
  if (isForest) {
    if (baseType < static_cast<int>(gameData->getForestedTerrain().size())) {
      return &gameData->getForestedTerrain()[baseType];
    }
  } else {
    if (baseType < static_cast<int>(gameData->getUnforestedTerrain().size())) {
      return &gameData->getUnforestedTerrain()[baseType];
    }
  }
  return nullptr;
}

Colonize::CargoType Colony::getCargoForJob(uint8_t job) {
  switch (job) {
  case 0:
    return Colonize::CargoType::Food; // Farmer
  case 1:
    return Colonize::CargoType::Sugar; // Sugar Planter
  case 2:
    return Colonize::CargoType::Tobacco; // Tobacco Planter
  case 3:
    return Colonize::CargoType::Cotton; // Cotton Planter
  case 4:
    return Colonize::CargoType::Furs; // Fur Trapper
  case 5:
    return Colonize::CargoType::Lumber; // Lumberjack
  case 6:
    return Colonize::CargoType::Ore; // Ore Miner
  case 7:
    return Colonize::CargoType::Silver; // Silver Miner
  case 8:
    return Colonize::CargoType::Food; // Fisherman
  default:
    return Colonize::CargoType::Food;
  }
}

static size_t getSpriteIndexForCargo(Colonize::CargoType cargo) {
  // In ICONS.SS, the 16 cargo commodity sprites run from index 22 (Food) to 37
  // (Muskets)
  int c = static_cast<int>(cargo);
  if (c >= 0 && c < 16) {
    return 22 + c;
  }
  return 22;
}

static int calculateColonySolPct(const Colonize::ColonyData &colony,
                                 const GameState &gameState) {
  uint32_t rebels = colony.rebelDividend;
  uint32_t divisor = colony.rebelDivisor;
  int solPct = (divisor > 0) ? static_cast<int>(rebels * 100 / divisor) : 0;
  // Simon Bolivar (Story 4.4): Increases Sons of Liberty sentiment by +20%
  // across all colonies
  if (gameState.hasFoundingFather(colony.nation,
                                  Colonize::FoundingFatherId::SimonBolivar)) {
    solPct += 20;
  }
  return std::clamp(solPct, 0, 100);
}

int Colony::getSonsOfLibertyPercent(const Colonize::ColonyData &colony,
                                    const GameState &gameState) {
  return calculateColonySolPct(colony, gameState);
}

static void getColonySentimentBonuses(const Colonize::ColonyData &colony,
                                      const GameState &gameState,
                                      int &outSolBonus, int &outSolMod) {
  int solPct = calculateColonySolPct(colony, gameState);
  outSolBonus = 0;
  if ((colony.statusFlags & 0x06) != 0) {
    if (colony.statusFlags & 0x04) {
      outSolBonus += 1;
    }
    if (colony.statusFlags & 0x02) {
      outSolBonus += 1;
    }
  } else {
    if (solPct == 100) {
      outSolBonus = 2;
    } else if (solPct >= 50) {
      outSolBonus = 1;
    }
  }

  int toryPenalty = 0;
  if (colony.nation < 4 && gameState.getPlayers()[colony.nation].control == 0) {
    int toryCount =
        (static_cast<int>(colony.population) * (100 - solPct) + 50) / 100;
    int toryDivisor = 10 - static_cast<int>(gameState.getDifficulty());
    if (toryDivisor <= 0) {
      toryDivisor = 10;
    }
    toryPenalty = -(toryCount / toryDivisor);
  }
  outSolMod = toryPenalty + outSolBonus;
}

static int getTilePrimeResourceIndex(int tx, int ty,
                                     const GameState &gameState) {
  if (tx < 0 || tx >= gameState.getMapWidth() || ty < 0 ||
      ty >= gameState.getMapHeight()) {
    return -1;
  }

  const uint8_t l0 = gameState.getTile(0, tx, ty).full;
  const uint8_t l1 = gameState.getTile(1, tx, ty).full;
  const uint8_t forestBits = l0 & 0x18;
  const bool isArctic = Colonize::isArcticTile(l0);
  const bool isWater = Colonize::isWaterTile(l0);
  const bool isMountain = (l0 & 0xA0) == 0xA0;
  const bool isForest = (forestBits == 0x08 || forestBits == 0x10);
  const bool isHill = !isForest && (l0 & 0x20) != 0 && (l0 & 0x80) == 0;
  const int baseType = (l0 & 0x07);

  const uint8_t offsetByte = gameState.getTail().getMapFeatureSeed();
  const int prime = (offsetByte != 0) ? (offsetByte & 0x0F) : 8;
  const bool isDepleted = (l1 & 0x04) != 0;

  static const int primePatterns[4][8] = {{0, 10, 17, 27, 34, 40, 51, 57},
                                          {4, 14, 21, 31, 38, 44, 55, 61},
                                          {2, 8, 19, 25, 32, 42, 49, 59},
                                          {6, 12, 23, 29, 36, 46, 53, 63}};
  const int rowMod = ty % 4;

  if (isForest) {
    const int fVal = (tx + 4 * prime + (ty / 4) * 12 + 60) % 64;
    bool isPrime = false;
    for (int i = 0; i < 8; ++i) {
      if (primePatterns[rowMod][i] == fVal) {
        isPrime = true;
        break;
      }
    }
    if (isPrime && !isDepleted) {
      switch (baseType) {
      case 0:
      case 3:
        return 9; // Game
      case 1:
        return 1; // Oasis
      case 2:
        return 8; // Beaver
      case 4:
        return 10; // Prime Timber
      case 5:
        return 11; // Prime Timber
      case 6:
      case 7:
        return 6; // Minerals
      default:
        break;
      }
    }
    return -1;
  }

  const int uVal = (tx + 4 * prime + (ty / 4) * 12) % 64;
  bool isPrime = false;
  for (int i = 0; i < 8; ++i) {
    if (primePatterns[rowMod][i] == uVal) {
      isPrime = true;
      break;
    }
  }
  if (!isPrime) {
    return -1;
  }

  if (isArctic) {
    return -1;
  }
  if (isWater) {
    return !isDepleted ? 7 : -1; // Fishery
  }
  if (isMountain) {
    return isDepleted ? 0 : 12; // Depleted Mine / Silver Deposit
  }
  if (isHill) {
    return !isDepleted ? 13 : -1; // Ore Deposit
  }
  if (!isDepleted) {
    switch (baseType) {
    case 0:
    case 6:
    case 7:
      return 6; // Minerals
    case 1:
      return 1; // Oasis
    case 2:
      return 2; // Wheat
    case 3:
      return 3; // Prime Cotton
    case 4:
      return 4; // Prime Tobacco
    case 5:
      return 5; // Prime Sugar
    default:
      break;
    }
  }
  return -1;
}

static int getPrimeResourceJobBonus(int resIdx, uint8_t job) {
  switch (resIdx) {
  case 0: // Depleted Mine
    return (job == 7) ? 1 : 0;
  case 1: // Oasis
  case 2: // Wheat
    return (job == 0) ? 2 : 0;
  case 3: // Prime Cotton (-1 signals *2 multiplier)
    return (job == 3) ? -1 : 0;
  case 4: // Prime Tobacco (-1 signals *2 multiplier)
    return (job == 2) ? -1 : 0;
  case 5: // Prime Sugar (-1 signals *2 multiplier)
    return (job == 1) ? -1 : 0;
  case 6: // Minerals
    if (job == 6)
      return 3;
    if (job == 7)
      return 1;
    return 0;
  case 7: // Fishery
    return (job == 8) ? 3 : 0;
  case 8: // Beaver
    return (job == 4) ? 3 : 0;
  case 9: // Game
    return (job == 0 || job == 4) ? 2 : 0;
  case 10: // Prime Timber
  case 11:
    return (job == 5) ? 2 : 0;
  case 12: // Silver Deposit
    return (job == 7) ? 2 : 0;
  case 13: // Ore Deposit
    return (job == 6) ? 2 : 0;
  default:
    return 0;
  }
}

int Colony::getPrimeResourceAtTile(int tx, int ty, const GameState &gameState,
                                   const Colonize::GameData *gameData) {
  (void)gameData;
  return getTilePrimeResourceIndex(tx, ty, gameState);
}

TileYield Colony::calculateWorkedTileYield(const Colonize::ColonyData &colony,
                                           int offsetIdx,
                                           const GameState &gameState,
                                           const Colonize::GameData *gameData) {
  if (offsetIdx < 0 || offsetIdx >= 8) {
    return {0, Colonize::CargoType::Food, 22};
  }
  int citizenIdx = colony.tiles[offsetIdx];
  if (citizenIdx < 0 || citizenIdx >= 32) {
    return {0, Colonize::CargoType::Food, 22};
  }
  uint8_t job = colony.occupation[citizenIdx];
  uint8_t prof = colony.profession[citizenIdx];
  return calculatePotentialWorkedTileYield(colony, offsetIdx, job, prof,
                                           gameState, gameData);
}

TileYield Colony::calculatePotentialWorkedTileYield(
    const Colonize::ColonyData &colony, int offsetIdx, uint8_t job,
    uint8_t citizenProfession, const GameState &gameState,
    const Colonize::GameData *gameData) {
  if (offsetIdx < 0 || offsetIdx >= 8 || job > 8) {
    return {0, Colonize::CargoType::Food, 22};
  }

  Colonize::CargoType cargo = getCargoForJob(job);
  size_t spriteIdx =
      (job == 8) ? static_cast<size_t>(Colonize::Icons::Production::Fish)
                 : getSpriteIndexForCargo(cargo);

  int dx = 0, dy = 0;
  getOffsetFromTileIndex(offsetIdx, dx, dy);
  int tx = colony.x + dx;
  int ty = colony.y + dy;
  if (tx < 0 || tx >= gameState.getMapWidth() || ty < 0 ||
      ty >= gameState.getMapHeight()) {
    return {0, cargo, spriteIdx};
  }

  const Colonize::TerrainType *terrain =
      getTerrainAtTile(tx, ty, gameState, gameData);
  int y = 0;
  if (terrain) {
    switch (job) {
    case 0:
      y = terrain->yield.farmer;
      break;
    case 1:
      y = terrain->yield.sugarPlanter;
      break;
    case 2:
      y = terrain->yield.tobaccoPlanter;
      break;
    case 3:
      y = terrain->yield.cottonPlanter;
      break;
    case 4:
      y = terrain->yield.furTrapper;
      break;
    case 5:
      y = terrain->yield.lumberjack;
      break;
    case 6:
      y = terrain->yield.oreMiner;
      break;
    case 7:
      y = terrain->yield.silverMiner;
      break;
    case 8:
      y = terrain->yield.fisherman;
      break;
    default:
      break;
    }
  } else {
    const uint8_t rawL0 = gameState.getTile(0, tx, ty).full;
    const uint8_t fBits = rawL0 & 0x18;
    if (Colonize::isArcticTile(rawL0)) {
      y = 0;
    } else if (Colonize::isWaterTile(rawL0)) {
      if (job == 8)
        y = 3;
    } else if ((rawL0 & 0xA0) == 0xA0) {
      if (job == 6)
        y = 4;
      else if (job == 7)
        y = 1;
    } else if (fBits == 0x08 || fBits == 0x10) {
      if (job == 0)
        y = 1;
      else if (job == 4)
        y = 2;
      else if (job == 5)
        y = 2;
    } else if ((rawL0 & 0x20) != 0) {
      if (job == 0)
        y = 1;
      else if (job == 6)
        y = 4;
    } else {
      if (job == 0)
        y = 2;
    }
  }

  const uint8_t l0 = gameState.getTile(0, tx, ty).full;
  const uint8_t l1 = gameState.getTile(1, tx, ty).full;
  const bool isWater = Colonize::isWaterTile(l0);

  if (y > 0) {
    if (job == 8) {
      int adjacentWater = 0;
      for (int ady = -1; ady <= 1; ++ady) {
        for (int adx = -1; adx <= 1; ++adx) {
          if (adx == 0 && ady == 0)
            continue;
          int ax = tx + adx;
          int ay = ty + ady;
          if (ax >= 0 && ax < gameState.getMapWidth() && ay >= 0 &&
              ay < gameState.getMapHeight()) {
            uint8_t al0 = gameState.getTile(0, ax, ay).full;
            if (Colonize::isWaterTile(al0)) {
              adjacentWater++;
            }
          }
        }
      }
      if (adjacentWater >= 8) {
        y -= 2;
      } else if (adjacentWater >= 6) {
        y -= 1;
      } else {
        y += 1;
      }
    }
  }
  y = std::max(0, y);

  int solBonus = 0;
  int solMod = 0;
  getColonySentimentBonuses(colony, gameState, solBonus, solMod);

  const bool isExpert = (citizenProfession == job);
  const bool isConvert = (citizenProfession == 27);
  const bool isFoodJob = (job == 0 || job == 8);

  if (y > 0 && solMod > 0) {
    y += solMod;
  }
  if (isExpert && y > 0) {
    if (isFoodJob) {
      y += 2 + std::max(0, solMod);
    } else {
      y *= 2;
    }
  }

  const int resIdx = getTilePrimeResourceIndex(tx, ty, gameState);
  int pb = getPrimeResourceJobBonus(resIdx, job);
  if (resIdx == 7 && y <= 0) {
    pb = 0;
  }
  if (pb < 0) {
    y *= 2;
  } else {
    y += (isExpert ? pb * 2 : pb);
  }

  bool silverExhausted = false;
  if (job == 7 && resIdx == -1 && (l1 & 0x04) != 0) {
    silverExhausted = true;
    if (y != 0) {
      y = (((l1 & 0x0A) != 0) || isExpert) ? 1 : 0;
    }
  }

  if (job == 5) {
    y *= 2;
  }

  if (y > 0 && !silverExhausted) {
    const int mult = ((isExpert && !isFoodJob) || job == 5) ? 2 : 1;
    int bon = 0;
    if (((l1 & 0x0A) != 0) && job > 3 && job < 8) {
      bon += mult;
    }
    if (((l1 & 0x40) != 0) && job <= 3) {
      bon += mult;
    }
    if ((l0 & 0x40) != 0 && !isWater && job != 8) {
      bon += mult;
      if (((l0 & 0x80) != 0) && bon == mult) {
        bon += mult;
      }
    }
    y += bon;
  }

  if ((isWater || job == 8) && colony.buildings.docks == 0 &&
      citizenProfession != 8) {
    y = 0;
  }

  if (job == 4 && gameState.hasFoundingFather(
                      colony.nation, Colonize::FoundingFatherId::HenryHudson)) {
    y *= 2;
  }

  // Discoverer difficulty harvest bonus (+1 to plowed food farming):
  if (gameState.getDifficulty() == Colonize::Difficulty::Discoverer && y > 0 &&
      job == 0 && (l1 & 0x40) != 0) {
    y += 1;
  }

  if (isConvert && y > 0 && (job <= 4 || job >= 8)) {
    y += 1;
  }

  y = std::max(0, y);

  if (y > 0 && job != 0 && solMod < 0) {
    y = std::max(0, y + solMod);
  }

  return {std::max(0, y), cargo, spriteIdx};
}

std::vector<TileYield>
Colony::calculateCenterTileYield(const Colonize::ColonyData &colony,
                                 const GameState &gameState,
                                 const Colonize::GameData *gameData) {
  std::vector<TileYield> yields;
  int tx = colony.x;
  int ty = colony.y;
  if (tx < 0 || tx >= gameState.getMapWidth() || ty < 0 ||
      ty >= gameState.getMapHeight()) {
    return yields;
  }

  const uint8_t l0 = gameState.getTile(0, tx, ty).full;
  const uint8_t l1 = gameState.getTile(1, tx, ty).full;

  int solBonus = 0;
  int solMod = 0;
  getColonySentimentBonuses(colony, gameState, solBonus, solMod);

  int et = 0;
  if (ty == 0 || ty == gameState.getMapHeight() - 1 ||
      Colonize::isArcticTile(l0)) {
    et = 24; // Arctic
  } else if (Colonize::isWaterTile(l0)) {
    et = ((l0 & 0x07) == 2) ? 26 : 25; // Sea Lane / Ocean
  } else if ((l0 & 0x20) != 0) {
    et = ((l0 & 0x80) != 0) ? 27 : 28; // Mountains / Hills
  } else {
    et = l0 & 0x1F;
  }

  // 1. Primary Resource: Food (05d9:1f6b..2067, no river bonus on center
  // primary food)
  int foodYield = 3;
  if (et == 24) {
    foodYield = 0;
  } else if (et == 1 || et == 9 || et == 17) {
    foodYield = 1;
  } else if (et == 27 || et == 28 || (et >= 8 && et < 24)) {
    foodYield = 2;
  }

  const auto diff = gameState.getDifficulty();
  if (diff == Colonize::Difficulty::Discoverer) {
    foodYield += 2;
  } else if (diff == Colonize::Difficulty::Explorer) {
    foodYield += 1;
  }

  if ((l1 & 0x40) != 0) {
    foodYield += 1;
  }

  const int resIdx = getTilePrimeResourceIndex(tx, ty, gameState);
  if (resIdx == 1 || resIdx == 2 || resIdx == 9) {
    foodYield += 2;
  }
  foodYield += solBonus;
  yields.push_back({std::max(0, foodYield), Colonize::CargoType::Food, 22});

  // 2. Secondary Resource: highest yield across cargos {1, 2, 3, 4, 6, 7}
  const int riv = ((l0 & 0x40) != 0) ? (((l0 & 0x80) != 0) ? 2 : 1) : 0;
  const Colonize::TerrainType *terrain =
      getTerrainAtTile(tx, ty, gameState, gameData);
  Colonize::CargoType bestCargo = Colonize::CargoType::Ore;
  int bestYield = 0;

  static const int kSecondaryCargos[6] = {1, 2, 3, 4, 6, 7};
  for (int cg : kSecondaryCargos) {
    int v = 0;
    if (terrain) {
      switch (cg) {
      case 1:
        v = terrain->yield.sugarPlanter;
        break;
      case 2:
        v = terrain->yield.tobaccoPlanter;
        break;
      case 3:
        v = terrain->yield.cottonPlanter;
        break;
      case 4:
        v = terrain->yield.furTrapper;
        break;
      case 6:
        v = terrain->yield.oreMiner;
        break;
      case 7:
        v = terrain->yield.silverMiner;
        break;
      default:
        break;
      }
    }
    const int pb = getPrimeResourceJobBonus(resIdx, static_cast<uint8_t>(cg));
    if (pb < 0) {
      v *= 2;
    } else {
      v += pb;
    }
    if (v > bestYield) {
      bestYield = v;
      bestCargo = static_cast<Colonize::CargoType>(cg);
    }
  }

  if (bestYield > 0) {
    if (diff == Colonize::Difficulty::Discoverer) {
      bestYield += 1;
    }
    bestYield += riv + solBonus;
    if (bestYield > 0) {
      yields.push_back(
          {bestYield, bestCargo, getSpriteIndexForCargo(bestCargo)});
    }
  }

  return yields;
}

std::array<int, 16>
Colony::calculateTurnProduction(const Colonize::ColonyData &colony,
                                const GameState &gameState,
                                const Colonize::GameData *gameData) {
  std::array<int, 16> deltas{};
  deltas.fill(0);

  // 1. Center tile yields
  auto centerYields = calculateCenterTileYield(colony, gameState, gameData);
  for (const auto &y : centerYields) {
    if (y.count > 0) {
      int c = static_cast<int>(y.cargo);
      if (c >= 0 && c < 16) {
        deltas[c] += y.count;
      }
    }
  }

  // 2. Outdoor worked tiles (0..7)
  for (int offsetIdx = 0; offsetIdx < 8; ++offsetIdx) {
    if (colony.tiles[offsetIdx] >= 0) {
      auto y = calculateWorkedTileYield(colony, offsetIdx, gameState, gameData);
      if (y.count > 0) {
        int c = static_cast<int>(y.cargo);
        if (c >= 0 && c < 16) {
          deltas[c] += y.count;
        }
      }
    }
  }

  // 3. Food consumption: 2 food per colonist
  int foodConsumed = 2 * static_cast<int>(colony.population);
  deltas[static_cast<int>(Colonize::CargoType::Food)] -= foodConsumed;

  // 4. Indoor Manufacturing Pipelines (Story 2.4)
  struct WorkshopPipeline {
    uint8_t occupation;
    Colonize::CargoType rawCargo;
    Colonize::CargoType finishedCargo;
  };

  static const WorkshopPipeline pipelines[] = {
      {11, Colonize::CargoType::Cotton, Colonize::CargoType::Cloth},
      {10, Colonize::CargoType::Tobacco, Colonize::CargoType::Cigars},
      {9, Colonize::CargoType::Sugar, Colonize::CargoType::Rum},
      {12, Colonize::CargoType::Furs, Colonize::CargoType::Coats},
      {14, Colonize::CargoType::Ore, Colonize::CargoType::Tools},
      {15, Colonize::CargoType::Tools, Colonize::CargoType::Muskets}};

  for (const auto &pipe : pipelines) {
    int totalCapacity = calculateBuildingProduction(colony, pipe.occupation,
                                                    gameState, gameData);
    if (totalCapacity > 0) {
      int rawIdx = static_cast<int>(pipe.rawCargo);
      int finIdx = static_cast<int>(pipe.finishedCargo);
      int availableRaw =
          std::max(0, static_cast<int>(colony.stock[rawIdx]) + deltas[rawIdx]);
      bool isIronWorks =
          (pipe.occupation == 14 &&
           Colony::getBuildingTier(colony.buildings.blacksmithsHouse) >= 3);
      int maxOutput = isIronWorks ? ((availableRaw * 3) / 2) : availableRaw;
      int produced = std::min(totalCapacity, maxOutput);
      int rawConsumed = isIronWorks ? ((produced * 2 + 2) / 3) : produced;
      deltas[rawIdx] -= rawConsumed;
      deltas[finIdx] += produced;
    }
  }

  // 5. Horse Breeding (Story 2.6)
  const int horseIdx = static_cast<int>(Colonize::CargoType::Horses);
  const int foodIdx = static_cast<int>(Colonize::CargoType::Food);
  int horseCap = 0;
  int bred = calculateHorseBreeding(colony, gameState, gameData, horseCap);
  if (bred > 0) {
    deltas[horseIdx] += bred;
    deltas[foodIdx] -= bred;
  }

  return deltas;
}

static int getBuildingTierForOccupation(const Colonize::BuildingFlags &b,
                                        uint8_t occupation) {
  switch (occupation) {
  case 9:
    return Colony::getBuildingTier(b.rumDistillersHouse);
  case 10:
    return Colony::getBuildingTier(b.tobacconistsHouse);
  case 11:
    return Colony::getBuildingTier(b.weaversHouse);
  case 12:
    return Colony::getBuildingTier(b.furTradersHouse);
  case 13:
    return std::min(2, Colony::getBuildingTier(b.carpentersShop));
  case 14:
    return Colony::getBuildingTier(b.blacksmithsHouse);
  case 15:
    return Colony::getBuildingTier(b.armory);
  case 16:
    return std::min(2, Colony::getBuildingTier(b.church));
  case 17:
    return Colony::getBuildingTier(b.townHall);
  case 18:
    return Colony::getBuildingTier(b.schoolhouse);
  default:
    return 0;
  }
}

int Colony::calculateHammerProductionCapacity(
    const Colonize::ColonyData &colony, const GameState &gameState,
    const Colonize::GameData *gameData) {
  return calculateBuildingProduction(colony, 13, gameState, gameData);
}

int Colony::calculateHammerProduction(const Colonize::ColonyData &colony,
                                      const GameState &gameState,
                                      const Colonize::GameData *gameData) {
  if (Colony::getBuildingTier(colony.buildings.carpentersShop) <= 0)
    return 0;
  int totalCap = calculateHammerProductionCapacity(colony, gameState, gameData);
  if (totalCap <= 0)
    return 0;

  int lumberIdx = static_cast<int>(Colonize::CargoType::Lumber);
  int availableLumber = colony.stock[lumberIdx];
  // Include outdoor lumber harvest
  for (int t = 0; t < 8; ++t) {
    if (colony.tiles[t] >= 0) {
      int cIdx = colony.tiles[t];
      if (colony.occupation[cIdx] == 5) {
        auto y = calculateWorkedTileYield(colony, t, gameState, gameData);
        if (y.cargo == Colonize::CargoType::Lumber)
          availableLumber += y.count;
      }
    }
  }
  return std::max(0, std::min(totalCap, availableLumber));
}

void Colony::applyTurnProduction(Colonize::ColonyData &colony,
                                 const GameState &gameState,
                                 const Colonize::GameData *gameData) {
  int hammers = calculateHammerProduction(colony, gameState, gameData);
  auto deltas = calculateTurnProduction(colony, gameState, gameData);
  deltas[static_cast<int>(Colonize::CargoType::Lumber)] -= hammers;
  for (int i = 0; i < 16; ++i) {
    int newStock = colony.stock[i] + deltas[i];
    colony.stock[i] = static_cast<int16_t>(std::clamp(newStock, 0, 32767));
  }
  colony.hammers = static_cast<uint16_t>(
      std::min(65535, static_cast<int>(colony.hammers) + hammers));

  int bells = calculateBellProduction(colony, gameState, gameData);
  if (colony.rebelDivisor == 0) {
    colony.rebelDivisor = static_cast<uint32_t>(
        std::max(1, static_cast<int>(colony.population)) * 100);
  }
  const int preSolPct = std::clamp(
      static_cast<int>((colony.rebelDividend * 100u) /
                       std::max<uint32_t>(1u, colony.rebelDivisor)),
      0, 100);
  int effectiveBells = bells;
  if (gameState.isRevolution() &&
      UnitActionSystem::isRefOccupiedColony(gameState, colony)) {
    effectiveBells = -(effectiveBells >> 1);
  } else if (static_cast<int>(colony.population) > effectiveBells) {
    // Authentic DOS VICEROY.EXE 0x2D8F0..0x2D908: signed division by -20
    effectiveBells += (preSolPct / -20);
  }
  int32_t div = static_cast<int32_t>(colony.rebelDivisor);
  div -= (div >> 6);
  if (div < 1) {
    div = 1;
  }
  div += 2 * static_cast<int32_t>(colony.population);
  colony.rebelDivisor = static_cast<uint32_t>(div);

  int32_t num = static_cast<int32_t>(colony.rebelDividend);
  num += effectiveBells - (num >> 6);
  if (num < 0) {
    num = 0;
  }
  if (num > div) {
    num = div;
  }
  colony.rebelDividend = static_cast<uint32_t>(num);
}

int Colony::calculateCrossProduction(const Colonize::ColonyData &colony,
                                     const GameState &gameState,
                                     const Colonize::GameData *gameData) {
  int preacherCrosses = 0;

  // Colonists working in Church (occupation 16: FirebrandPreacher)
  for (int i = 0; i < colony.population; ++i) {
    if (colony.occupation[i] == 16) {
      preacherCrosses += calculateIndoorWorkerProduction(
          colony, 16, colony.profession[i], gameState, gameData);
    }
  }

  // Every colony produces 1 base cross; Church adds +1 (to 2), Cathedral adds
  // +1 (to 3).
  int crosses = preacherCrosses + 1 + (colony.buildings.church >= 1 ? 1 : 0) +
                (colony.buildings.church >= 2 ? 1 : 0);
  return crosses;
}

int Colony::calculateBellProduction(const Colonize::ColonyData &colony,
                                    const GameState &gameState,
                                    const Colonize::GameData *gameData) {
  int bells = (colony.buildings.townHall > 0) ? 1 : 0;

  // Colonists working in Town Hall (occupation 17: ElderStatesman)
  for (int i = 0; i < colony.population; ++i) {
    if (colony.occupation[i] == 17) {
      bells += calculateIndoorWorkerProduction(colony, 17, colony.profession[i],
                                               gameState, gameData);
    }
  }

  // Thomas Jefferson: +50% total bell production
  if (gameState.hasFoundingFather(
          colony.nation, Colonize::FoundingFatherId::ThomasJefferson)) {
    bells += bells / 2;
  }

  // Thomas Paine: +(tax rate)% total bell production
  if (gameState.hasFoundingFather(colony.nation,
                                  Colonize::FoundingFatherId::ThomasPaine) &&
      colony.nation < 4) {
    int taxRate =
        gameState.getTaxRate(static_cast<Colonize::Nation>(colony.nation));
    bells += (bells * taxRate) / 100;
  }

  // Printing Press (+50%) / Newspaper (*2)
  if (colony.buildings.printingPress >= 2) {
    bells *= 2;
  } else if (colony.buildings.printingPress == 1) {
    bells += bells / 2;
  }

  return bells;
}

int Colony::calculateBuildingProduction(const Colonize::ColonyData &colony,
                                        uint8_t occupation,
                                        const GameState &gameState,
                                        const Colonize::GameData *gameData) {
  if (occupation == 17) {
    return calculateBellProduction(colony, gameState, gameData);
  }
  if (occupation == 16) {
    return calculateCrossProduction(colony, gameState, gameData);
  }

  int tier = getBuildingTierForOccupation(colony.buildings, occupation);
  if (tier <= 0)
    return 0;

  int totalCap = 0;
  for (int i = 0; i < colony.population; ++i) {
    if (colony.occupation[i] == occupation) {
      bool outdoor = false;
      for (int t = 0; t < 8; ++t) {
        if (colony.tiles[t] == i) {
          outdoor = true;
          break;
        }
      }
      if (!outdoor) {
        totalCap += calculateIndoorWorkerProduction(
            colony, occupation, colony.profession[i], gameState, gameData);
      }
    }
  }
  return totalCap;
}

int Colony::calculateGrossFoodProduction(const Colonize::ColonyData &colony,
                                         const GameState &gameState,
                                         const Colonize::GameData *gameData) {
  int totalFood = 0;
  auto centerYields = calculateCenterTileYield(colony, gameState, gameData);
  for (const auto &y : centerYields) {
    if (y.cargo == Colonize::CargoType::Food) {
      totalFood += y.count;
    }
  }
  for (int t = 0; t < 8; ++t) {
    if (t >= 0 && t < 8 && colony.tiles[t] >= 0) {
      auto y = calculateWorkedTileYield(colony, t, gameState, gameData);
      if (y.cargo == Colonize::CargoType::Food) {
        totalFood += y.count;
      }
    }
  }
  return totalFood;
}

int Colony::calculateGrossFishProduction(const Colonize::ColonyData &colony,
                                         const GameState &gameState,
                                         const Colonize::GameData *gameData) {
  int totalFish = 0;
  for (int t = 0; t < 8; ++t) {
    int citizenIdx = colony.tiles[t];
    if (citizenIdx >= 0 && citizenIdx < 32 &&
        colony.occupation[citizenIdx] == 8) {
      auto y = calculateWorkedTileYield(colony, t, gameState, gameData);
      if (y.cargo == Colonize::CargoType::Food) {
        totalFish += y.count;
      }
    }
  }
  return totalFish;
}

int Colony::calculateHorseBreeding(const Colonize::ColonyData &colony,
                                   const GameState &gameState,
                                   const Colonize::GameData *gameData,
                                   int &outCapacity) {
  const int horseIdx = static_cast<int>(Colonize::CargoType::Horses);
  const int horses = colony.stock[horseIdx];
  if (horses < 2) {
    outCapacity = 0;
    return 0;
  }
  const int divisor = (colony.buildings.stables > 0) ? 25 : 50;
  outCapacity = ((horses + divisor - 1) / divisor) * 2;
  int grossFood = calculateGrossFoodProduction(colony, gameState, gameData);
  int foodSurplus =
      std::max(0, grossFood - static_cast<int>(colony.population) * 2);
  if (foodSurplus < 1) {
    return 0;
  }
  int bred = std::min(outCapacity, (foodSurplus + 1) / 2);
  int room = std::max(0, getWarehouseCapacity(colony) - horses);
  return std::min(bred, room);
}

int Colony::calculateHorseBreeding(int &outCapacity) const {
  return calculateHorseBreeding(_data, _gameState, _gameData, outCapacity);
}

int Colony::getWarehouseCapacity(const Colonize::ColonyData &colony) {
  int level = std::max<int>(colony.warehouseLevel,
                            (colony.buildings.warehouse >= 2)
                                ? 2
                                : (colony.buildings.warehouse >= 1 ? 1 : 0));
  return (level + 1) * 100;
}

int Colony::calculateGrossFoodProduction() const {
  return calculateGrossFoodProduction(_data, _gameState, _gameData);
}

int Colony::calculateGrossFishProduction() const {
  return calculateGrossFishProduction(_data, _gameState, _gameData);
}

int Colony::getWarehouseCapacity() const { return getWarehouseCapacity(_data); }

int Colony::calculateCrossProduction() const {
  return calculateCrossProduction(_data, _gameState, _gameData);
}

int Colony::calculateBellProduction() const {
  return calculateBellProduction(_data, _gameState, _gameData);
}

TileYield Colony::calculateWorkedTileYield(int offsetIdx) const {
  return calculateWorkedTileYield(_data, offsetIdx, _gameState, _gameData);
}

std::vector<TileYield> Colony::calculateCenterTileYield() const {
  return calculateCenterTileYield(_data, _gameState, _gameData);
}

TileYield Colony::calculateTileYield(int dx, int dy) const {
  if (dx == 0 && dy == 0) {
    auto center = calculateCenterTileYield();
    return center.empty() ? TileYield{0, Colonize::CargoType::Food, 22}
                          : center[0];
  }
  int offset = getTileIndexFromOffset(dx, dy);
  return calculateWorkedTileYield(offset);
}

std::array<int, 16> Colony::calculateTurnProduction() const {
  return calculateTurnProduction(_data, _gameState, _gameData);
}

void Colony::applyTurnProduction() {
  applyTurnProduction(_data, _gameState, _gameData);
}

int Colony::calculateHammerProduction() const {
  return calculateHammerProduction(_data, _gameState, _gameData);
}

int Colony::calculateHammerProductionCapacity() const {
  return calculateHammerProductionCapacity(_data, _gameState, _gameData);
}

int Colony::getBuildingProduction(uint8_t occupation) const {
  return calculateBuildingProduction(_data, occupation, _gameState, _gameData);
}

enum class BuildingFamily : uint8_t {
  Stockade = 0,
  Armory,
  Docks,
  TownHall,
  Schoolhouse,
  Warehouse,
  Stables,
  CustomHouse,
  PrintingPress,
  WeaversHouse,
  TobacconistsHouse,
  RumDistillersHouse,
  Capitol,
  FurTradersHouse,
  CarpentersShop,
  Church,
  BlacksmithsHouse
};

struct BuildingDef {
  BuildingFamily family;
  uint8_t tier;
  bool requiresCoastal;
  bool requiresAdamSmith;
};

static uint8_t tierToBitmask(int level) {
  if (level >= 3)
    return 7;
  if (level == 2)
    return 3;
  if (level == 1)
    return 1;
  return 0;
}

static int getBuildingFamilyLevel(const Colonize::BuildingFlags &b,
                                  BuildingFamily fam) {
  switch (fam) {
  case BuildingFamily::Stockade:
    return Colony::getBuildingTier(b.stockade);
  case BuildingFamily::Warehouse:
    return std::min(2, Colony::getBuildingTier(b.warehouse));
  case BuildingFamily::Armory:
    return Colony::getBuildingTier(b.armory);
  case BuildingFamily::Docks:
    return Colony::getBuildingTier(b.docks);
  case BuildingFamily::TownHall:
    return Colony::getBuildingTier(b.townHall);
  case BuildingFamily::Schoolhouse:
    return Colony::getBuildingTier(b.schoolhouse);
  case BuildingFamily::Stables:
    return std::min(1, Colony::getBuildingTier(b.stables));
  case BuildingFamily::CustomHouse:
    return std::min(1, Colony::getBuildingTier(b.customHouse));
  case BuildingFamily::PrintingPress:
    return std::min(2, Colony::getBuildingTier(b.printingPress));
  case BuildingFamily::WeaversHouse:
    return Colony::getBuildingTier(b.weaversHouse);
  case BuildingFamily::TobacconistsHouse:
    return Colony::getBuildingTier(b.tobacconistsHouse);
  case BuildingFamily::RumDistillersHouse:
    return Colony::getBuildingTier(b.rumDistillersHouse);
  case BuildingFamily::Capitol:
    return std::min(2, Colony::getBuildingTier(b.capitol));
  case BuildingFamily::FurTradersHouse:
    return Colony::getBuildingTier(b.furTradersHouse);
  case BuildingFamily::CarpentersShop:
    return std::min(2, Colony::getBuildingTier(b.carpentersShop));
  case BuildingFamily::Church:
    return std::min(2, Colony::getBuildingTier(b.church));
  case BuildingFamily::BlacksmithsHouse:
    return Colony::getBuildingTier(b.blacksmithsHouse);
  }
  return 0;
}

static void setBuildingFamilyLevel(Colonize::BuildingFlags &b,
                                   BuildingFamily fam, int level) {
  const uint8_t mask = tierToBitmask(level);
  switch (fam) {
  case BuildingFamily::Stockade:
    b.stockade = mask;
    break;
  case BuildingFamily::Warehouse:
    b.warehouse = tierToBitmask(std::min(2, level));
    break;
  case BuildingFamily::Armory:
    b.armory = mask;
    break;
  case BuildingFamily::Docks:
    b.docks = mask;
    break;
  case BuildingFamily::TownHall:
    b.townHall = tierToBitmask(std::min(2, level));
    break;
  case BuildingFamily::Schoolhouse:
    b.schoolhouse = mask;
    break;
  case BuildingFamily::Stables:
    b.stables = (level >= 1) ? 1 : 0;
    break;
  case BuildingFamily::CustomHouse:
    b.customHouse = (level >= 1) ? 1 : 0;
    break;
  case BuildingFamily::PrintingPress:
    b.printingPress = tierToBitmask(std::min(2, level));
    break;
  case BuildingFamily::WeaversHouse:
    b.weaversHouse = mask;
    break;
  case BuildingFamily::TobacconistsHouse:
    b.tobacconistsHouse = mask;
    break;
  case BuildingFamily::RumDistillersHouse:
    b.rumDistillersHouse = mask;
    break;
  case BuildingFamily::Capitol:
    b.capitol = tierToBitmask(std::min(2, level));
    break;
  case BuildingFamily::FurTradersHouse:
    b.furTradersHouse = mask;
    break;
  case BuildingFamily::CarpentersShop:
    b.carpentersShop = tierToBitmask(std::min(2, level));
    break;
  case BuildingFamily::Church:
    b.church = tierToBitmask(std::min(2, level));
    break;
  case BuildingFamily::BlacksmithsHouse:
    b.blacksmithsHouse = mask;
    break;
  }
}

static const BuildingDef kBuildingDefs[42] = {
    {BuildingFamily::Stockade, 1, false, false},
    {BuildingFamily::Stockade, 2, false, false},
    {BuildingFamily::Stockade, 3, false, false},
    {BuildingFamily::Armory, 1, false, false},
    {BuildingFamily::Armory, 2, false, false},
    {BuildingFamily::Armory, 3, false, true},
    {BuildingFamily::Docks, 1, true, false},
    {BuildingFamily::Docks, 2, true, false},
    {BuildingFamily::Docks, 3, true, false},
    {BuildingFamily::TownHall, 1, false, false},
    {BuildingFamily::TownHall, 2, false, false},
    {BuildingFamily::TownHall, 3, false, false},
    {BuildingFamily::Schoolhouse, 1, false, false},
    {BuildingFamily::Schoolhouse, 2, false, false},
    {BuildingFamily::Schoolhouse, 3, false, false},
    {BuildingFamily::Warehouse, 1, false, false},
    {BuildingFamily::Warehouse, 2, false, false},
    {BuildingFamily::Stables, 1, false, false},
    {BuildingFamily::CustomHouse, 1, false, false},
    {BuildingFamily::PrintingPress, 1, false, false},
    {BuildingFamily::PrintingPress, 2, false, false},
    {BuildingFamily::WeaversHouse, 1, false, false},
    {BuildingFamily::WeaversHouse, 2, false, false},
    {BuildingFamily::WeaversHouse, 3, false, true},
    {BuildingFamily::TobacconistsHouse, 1, false, false},
    {BuildingFamily::TobacconistsHouse, 2, false, false},
    {BuildingFamily::TobacconistsHouse, 3, false, true},
    {BuildingFamily::RumDistillersHouse, 1, false, false},
    {BuildingFamily::RumDistillersHouse, 2, false, false},
    {BuildingFamily::RumDistillersHouse, 3, false, true},
    {BuildingFamily::Capitol, 1, false, false},
    {BuildingFamily::Capitol, 2, false, false},
    {BuildingFamily::FurTradersHouse, 1, false, false},
    {BuildingFamily::FurTradersHouse, 2, false, false},
    {BuildingFamily::FurTradersHouse, 3, false, true},
    {BuildingFamily::CarpentersShop, 1, false, false},
    {BuildingFamily::CarpentersShop, 2, false, false},
    {BuildingFamily::Church, 1, false, false},
    {BuildingFamily::Church, 2, false, false},
    {BuildingFamily::BlacksmithsHouse, 1, false, false},
    {BuildingFamily::BlacksmithsHouse, 2, false, false},
    {BuildingFamily::BlacksmithsHouse, 3, false, true},
};

void Colony::applyBuildingUpgrade(Colonize::BuildingFlags &b,
                                  int buildingIndex) {
  if (buildingIndex < 0 || buildingIndex >= 42)
    return;
  const auto &def = kBuildingDefs[buildingIndex];
  setBuildingFamilyLevel(b, def.family, def.tier);
}

int Colony::getBuildingTier(uint8_t bitmask) {
  if (bitmask & 4)
    return 3;
  if (bitmask & 2)
    return 2;
  if (bitmask & 1)
    return 1;
  return 0;
}

uint8_t Colony::downgradeBuildingMask(uint8_t bitmask) {
  const int tier = getBuildingTier(bitmask);
  if (tier >= 3)
    return 3;
  if (tier == 2)
    return 1;
  return 0;
}

int Colony::downgradeBuilding(Colonize::ColonyData &colony, int family) {
  auto downgradeFamily = [&](BuildingFamily fam) -> int {
    const int tier = getBuildingFamilyLevel(colony.buildings, fam);
    if (tier <= 0)
      return -1;

    int destroyedIdx = -1;
    switch (fam) {
    case BuildingFamily::Stockade:
      destroyedIdx = tier - 1;
      colony.buildings.stockade = downgradeBuildingMask(colony.buildings.stockade);
      break;
    case BuildingFamily::Armory:
      destroyedIdx = 2 + tier;
      colony.buildings.armory = downgradeBuildingMask(colony.buildings.armory);
      break;
    case BuildingFamily::Docks:
      destroyedIdx = 5 + tier;
      colony.buildings.docks = downgradeBuildingMask(colony.buildings.docks);
      break;
    case BuildingFamily::TownHall:
      destroyedIdx = 8 + tier;
      colony.buildings.townHall = downgradeBuildingMask(colony.buildings.townHall);
      break;
    case BuildingFamily::Schoolhouse:
      destroyedIdx = 11 + tier;
      colony.buildings.schoolhouse = downgradeBuildingMask(colony.buildings.schoolhouse);
      break;
    case BuildingFamily::Warehouse:
      destroyedIdx = 14 + tier;
      colony.buildings.warehouse = downgradeBuildingMask(colony.buildings.warehouse);
      colony.warehouseLevel = static_cast<uint8_t>(getBuildingTier(colony.buildings.warehouse));
      break;
    case BuildingFamily::Stables:
      destroyedIdx = 17;
      colony.buildings.stables = downgradeBuildingMask(colony.buildings.stables);
      break;
    case BuildingFamily::CustomHouse:
      destroyedIdx = 18;
      colony.buildings.customHouse = downgradeBuildingMask(colony.buildings.customHouse);
      break;
    case BuildingFamily::PrintingPress:
      destroyedIdx = 18 + tier;
      colony.buildings.printingPress = downgradeBuildingMask(colony.buildings.printingPress);
      break;
    case BuildingFamily::WeaversHouse:
      destroyedIdx = 20 + tier;
      colony.buildings.weaversHouse = downgradeBuildingMask(colony.buildings.weaversHouse);
      break;
    case BuildingFamily::TobacconistsHouse:
      destroyedIdx = 23 + tier;
      colony.buildings.tobacconistsHouse = downgradeBuildingMask(colony.buildings.tobacconistsHouse);
      break;
    case BuildingFamily::RumDistillersHouse:
      destroyedIdx = 26 + tier;
      colony.buildings.rumDistillersHouse = downgradeBuildingMask(colony.buildings.rumDistillersHouse);
      break;
    case BuildingFamily::Capitol:
      destroyedIdx = 29 + tier;
      colony.buildings.capitol = downgradeBuildingMask(colony.buildings.capitol);
      break;
    case BuildingFamily::FurTradersHouse:
      destroyedIdx = 31 + tier;
      colony.buildings.furTradersHouse = downgradeBuildingMask(colony.buildings.furTradersHouse);
      break;
    case BuildingFamily::CarpentersShop:
      destroyedIdx = 34 + tier;
      colony.buildings.carpentersShop = downgradeBuildingMask(colony.buildings.carpentersShop);
      break;
    case BuildingFamily::Church:
      destroyedIdx = 36 + tier;
      colony.buildings.church = downgradeBuildingMask(colony.buildings.church);
      break;
    case BuildingFamily::BlacksmithsHouse:
      destroyedIdx = 38 + tier;
      colony.buildings.blacksmithsHouse = downgradeBuildingMask(colony.buildings.blacksmithsHouse);
      break;
    }
    return destroyedIdx;
  };

  if (family >= 0 && family <= static_cast<int>(BuildingFamily::BlacksmithsHouse)) {
    return downgradeFamily(static_cast<BuildingFamily>(family));
  }

  static constexpr BuildingFamily kRaidBurnPriority[] = {
      BuildingFamily::WeaversHouse,
      BuildingFamily::TobacconistsHouse,
      BuildingFamily::RumDistillersHouse,
      BuildingFamily::FurTradersHouse,
      BuildingFamily::BlacksmithsHouse,
      BuildingFamily::Armory,
      BuildingFamily::Warehouse,
      BuildingFamily::Church,
      BuildingFamily::Schoolhouse,
      BuildingFamily::PrintingPress,
      BuildingFamily::Stables,
      BuildingFamily::Docks,
      BuildingFamily::CarpentersShop,
  };
  for (BuildingFamily fam : kRaidBurnPriority) {
    int idx = downgradeFamily(fam);
    if (idx >= 0) {
      return idx;
    }
  }
  return -1;
}

bool Colony::canAssignToTile(const Colonize::ColonyData &colony, int offsetIdx,
                             int citizenIdx, const GameState &gameState,
                             const Colonize::GameData * /*gameData*/) {
  if (offsetIdx < 0 || offsetIdx >= 8)
    return false;
  if (citizenIdx < 0 || citizenIdx >= colony.population)
    return false;

  int dx = 0, dy = 0;
  getOffsetFromTileIndex(offsetIdx, dx, dy);
  int tx = colony.x + dx;
  int ty = colony.y + dy;
  if (tx < 0 || tx >= gameState.getMapWidth() || ty < 0 ||
      ty >= gameState.getMapHeight())
    return false;

  const uint8_t l0 = gameState.getTile(0, tx, ty).full;
  const bool isWater = Colonize::isWaterTile(l0);
  if (isWater && colony.buildings.docks == 0 &&
      colony.profession[citizenIdx] != 8) {
    return false;
  }
  return true;
}

void Colony::assignToTile(Colonize::ColonyData &colony, int offsetIdx,
                          int citizenIdx, const GameState &gameState,
                          const Colonize::GameData *gameData) {
  if (!canAssignToTile(colony, offsetIdx, citizenIdx, gameState, gameData))
    return;

  int prevTile = -1;
  for (int t = 0; t < 8; ++t) {
    if (colony.tiles[t] == citizenIdx) {
      prevTile = t;
      colony.tiles[t] = -1;
    }
  }

  int prevWorker = colony.tiles[offsetIdx];
  if (prevWorker >= 0 && prevWorker < colony.population &&
      prevWorker != citizenIdx) {
    if (prevTile >= 0) {
      assignToTile(colony, prevTile, prevWorker, gameState, gameData);
    } else if (canAssignToBuilding(colony, 17)) {
      assignToBuilding(colony, prevWorker, 17);
    } else if (canAssignToBuilding(colony, 13)) {
      assignToBuilding(colony, prevWorker, 13);
    }
  }

  colony.tiles[offsetIdx] = static_cast<int8_t>(citizenIdx);

  int dx = 0, dy = 0;
  getOffsetFromTileIndex(offsetIdx, dx, dy);
  int tx = colony.x + dx;
  int ty = colony.y + dy;
  const uint8_t l0 = gameState.getTile(0, tx, ty).full;
  const uint8_t forestBits = l0 & 0x18;
  const bool isWater = Colonize::isWaterTile(l0);
  const bool isMountain = (l0 & 0xA0) == 0xA0;
  const bool isForest = (forestBits == 0x08 || forestBits == 0x10);
  const int baseType = (l0 & 0x07);

  if (isWater) {
    colony.occupation[citizenIdx] = 8; // Fisherman
  } else if (isMountain) {
    colony.occupation[citizenIdx] =
        (colony.profession[citizenIdx] == 7) ? 7 : 6; // Silver / Ore
  } else if (isForest) {
    if (colony.profession[citizenIdx] == 4)
      colony.occupation[citizenIdx] = 4; // Fur Trapper
    else
      colony.occupation[citizenIdx] = 5; // Lumberjack
  } else {
    if (colony.profession[citizenIdx] <= 3) {
      colony.occupation[citizenIdx] = colony.profession[citizenIdx];
    } else {
      if (baseType == 3)
        colony.occupation[citizenIdx] = 3; // Cotton
      else if (baseType == 4)
        colony.occupation[citizenIdx] = 2; // Tobacco
      else if (baseType == 5)
        colony.occupation[citizenIdx] = 1; // Sugar
      else
        colony.occupation[citizenIdx] = 0; // Farmer
    }
  }
}

bool Colony::canAssignToBuilding(const Colonize::ColonyData &colony,
                                 uint8_t occupation) {
  if (getBuildingTierForOccupation(colony.buildings, occupation) <= 0)
    return false;
  int count = 0;
  for (int i = 0; i < colony.population; ++i) {
    if (colony.occupation[i] == occupation) {
      bool outdoor = false;
      for (int t = 0; t < 8; ++t) {
        if (colony.tiles[t] == i) {
          outdoor = true;
          break;
        }
      }
      if (!outdoor)
        count++;
    }
  }
  if (occupation == 18) {
    return count < getSchoolCapacity(colony);
  }
  if (occupation == 16) {
    int churchCap = (Colony::getBuildingTier(colony.buildings.church) >= 2) ? 3 : 1;
    return count < churchCap;
  }
  return count < 3;
}

int Colony::calculateIndoorWorkerProduction(
    const Colonize::ColonyData &colony, uint8_t occupation,
    uint8_t citizenProfession, const GameState &gameState,
    const Colonize::GameData * /*gameData*/) {
  int solBonus = 0;
  int solMod = 0;
  getColonySentimentBonuses(colony, gameState, solBonus, solMod);
  bool isExpert = (citizenProfession == occupation);
  bool isUnfree = (citizenProfession == 25 || citizenProfession == 26);

  if (occupation == 13) {
    int tier = getBuildingTierForOccupation(colony.buildings, occupation);
    if (tier <= 0)
      return 0;
    int baseW = (tier >= 2) ? 6 : 3;
    if (isUnfree && baseW > 1) {
      baseW -= 1;
    }
    int output = std::max(0, baseW + solMod);
    if (isExpert) {
      output *= 2;
    }
    return output;
  } else if (occupation >= 9 && occupation <= 15) {
    int tier = getBuildingTierForOccupation(colony.buildings, occupation);
    if (tier <= 0)
      return 0;
    int baseW = (tier >= 3) ? 9 : ((tier >= 2) ? 6 : 3);
    if (isUnfree && baseW > 1) {
      baseW -= 1;
    }
    int output = std::max(0, baseW + solMod);
    if (isExpert) {
      output *= 2;
    }
    return output;
  } else if (occupation == 16) {
    const int churchTier = Colony::getBuildingTier(colony.buildings.church);
    if (churchTier <= 0)
      return 0;
    int baseW = isUnfree ? 2 : 3;
    int output = std::max(0, (isExpert ? 6 : baseW) + solMod);
    if (churchTier >= 2) {
      output *= 2;
    }
    if (gameState.hasFoundingFather(colony.nation,
                                    Colonize::FoundingFatherId::WilliamPenn)) {
      output += output / 2;
    }
    return output;
  } else if (occupation == 17) {
    if (Colony::getBuildingTier(colony.buildings.townHall) <= 0)
      return 0;
    int baseW = isUnfree ? 2 : 3;
    int output = std::max(0, baseW + solMod);
    if (isExpert) {
      output *= 2;
    }
    return output;
  }
  return 0;
}

void Colony::assignToBuilding(Colonize::ColonyData &colony, int citizenIdx,
                              uint8_t occupation) {
  if (citizenIdx < 0 || citizenIdx >= colony.population)
    return;
  if (!canAssignToBuilding(colony, occupation))
    return;

  for (int t = 0; t < 8; ++t) {
    if (colony.tiles[t] == citizenIdx) {
      colony.tiles[t] = -1;
    }
  }
  colony.occupation[citizenIdx] = occupation;
}

void Colony::assignToGrass(Colonize::ColonyData &colony, int citizenIdx) {
  if (citizenIdx < 0 || citizenIdx >= colony.population)
    return;
  for (int t = 0; t < 8; ++t) {
    if (colony.tiles[t] == citizenIdx) {
      colony.tiles[t] = -1;
    }
  }
  colony.occupation[citizenIdx] = 19;
}

bool Colony::canClearSpecialty(const Colonize::ColonyData &colony,
                               int citizenIdx) {
  if (citizenIdx < 0 || citizenIdx >= colony.population)
    return false;
  uint8_t prof = colony.profession[citizenIdx];
  return (prof <= 17 || (prof >= 20 && prof <= 24));
}

bool Colony::clearSpecialty(Colonize::ColonyData &colony, int citizenIdx) {
  if (!canClearSpecialty(colony, citizenIdx))
    return false;
  colony.profession[citizenIdx] = 19;
  return true;
}

std::vector<int>
Colony::getAvailableConstructionProjects(const Colonize::ColonyData &colony,
                                         const GameState &gameState,
                                         const Colonize::GameData *gameData) {
  std::vector<int> projects;
  if (!gameData)
    return projects;

  const bool hasAdamSmith = gameState.hasFoundingFather(
      colony.nation, Colonize::FoundingFatherId::AdamSmith);
  const auto &bList = gameData->getBuildings();
  const bool coastal = isCoastal(colony, gameState);

  for (int bIdx = 0; bIdx < static_cast<int>(bList.size()) && bIdx < 42;
       ++bIdx) {
    const auto &b = bList[bIdx];
    if (colony.population < b.minColonyPop)
      continue;

    const auto &def = kBuildingDefs[bIdx];
    if (def.requiresCoastal && !coastal)
      continue;
    if (def.requiresAdamSmith && !hasAdamSmith)
      continue;
    if (def.family == BuildingFamily::CustomHouse &&
        !gameState.hasFoundingFather(
            colony.nation, Colonize::FoundingFatherId::PeterStuyvesant))
      continue;

    if (getBuildingFamilyLevel(colony.buildings, def.family) == def.tier - 1) {
      projects.push_back(bIdx);
    }
  }

  // Units: 42=Wagon Train, 43=Artillery, 44=Caravel, 45=Merchantman,
  // 46=Galleon, 47=Privateer, 48=Frigate
  projects.push_back(42); // Wagon Train
  const int armoryTier = Colony::getBuildingTier(colony.buildings.armory);
  const int docksTier = Colony::getBuildingTier(colony.buildings.docks);
  if (armoryTier >= 1)
    projects.push_back(43); // Artillery
  if (coastal && docksTier >= 1)
    projects.push_back(44); // Caravel
  if (coastal && docksTier >= 2) {
    projects.push_back(45); // Merchantman
    projects.push_back(47); // Privateer
  }
  if (coastal && docksTier >= 3) {
    projects.push_back(46); // Galleon
    projects.push_back(48); // Frigate
  }

  return projects;
}

bool Colony::hasBuilding(const Colonize::BuildingFlags &b, int buildingIndex) {
  if (buildingIndex < 0 || buildingIndex >= 42)
    return false;
  const auto &def = kBuildingDefs[buildingIndex];
  return getBuildingFamilyLevel(b, def.family) >= def.tier;
}

Colonize::UnitType Colony::getProjectUnitType(int projectIdx) {
  switch (projectIdx) {
  case 42:
    return Colonize::UnitType::WagonTrain;
  case 43:
    return Colonize::UnitType::Artillery;
  case 44:
    return Colonize::UnitType::Caravel;
  case 45:
    return Colonize::UnitType::Merchantman;
  case 46:
    return Colonize::UnitType::Galleon;
  case 47:
    return Colonize::UnitType::Privateer;
  case 48:
    return Colonize::UnitType::Frigate;
  default:
    return Colonize::UnitType::Colonist;
  }
}

int Colony::getProjectCost(int projectIdx, const Colonize::GameData *gameData) {
  if (projectIdx >= 0 && projectIdx < 42 && gameData &&
      projectIdx < static_cast<int>(gameData->getBuildings().size())) {
    return gameData->getBuildings()[projectIdx].cost;
  }
  if (projectIdx >= 42 && projectIdx <= 48 && gameData) {
    auto uType = getProjectUnitType(projectIdx);
    const auto *info = gameData->getUnitByIndex(static_cast<uint8_t>(uType));
    if (info) {
      if (info->isNaval) {
        return info->cost * 32;
      }
      if (uType == Colonize::UnitType::Artillery) {
        return info->cost * 20; // 6 * 20 = 120
      }
      if (uType == Colonize::UnitType::WagonTrain) {
        return 40;
      }
    }
  }
  return 0;
}

int Colony::getProjectToolsRequired(int projectIdx,
                                    const Colonize::GameData *gameData) {
  if (projectIdx >= 0 && projectIdx < 42 && gameData &&
      projectIdx < static_cast<int>(gameData->getBuildings().size())) {
    return gameData->getBuildings()[projectIdx].toolsRequired;
  }
  if (projectIdx >= 42 && projectIdx <= 48 && gameData) {
    auto uType = getProjectUnitType(projectIdx);
    const auto *info = gameData->getUnitByIndex(static_cast<uint8_t>(uType));
    if (info) {
      return info->toolsRequired * 10;
    }
  }
  return 0;
}

std::string Colony::getProjectName(int projectIdx,
                                   const Colonize::GameData *gameData) {
  if (projectIdx >= 0 && projectIdx < 42 && gameData &&
      projectIdx < static_cast<int>(gameData->getBuildings().size())) {
    return gameData->getBuildings()[projectIdx].name;
  }
  if (projectIdx >= 42 && projectIdx <= 48 && gameData) {
    auto uType = getProjectUnitType(projectIdx);
    const auto *info = gameData->getUnitByIndex(static_cast<uint8_t>(uType));
    if (info && !info->name.empty()) {
      return info->name;
    }
  }
  return "Nothing";
}

int Colony::calculateRushBuyCost(const Colonize::ColonyData &colony,
                                 const GameState *gameState,
                                 const Colonize::GameData *gameData) {
  if (colony.buildingInProduction == 255)
    return 0;
  int totalHammers = getProjectCost(colony.buildingInProduction, gameData);
  int totalTools =
      getProjectToolsRequired(colony.buildingInProduction, gameData);
  int missingHammers =
      std::max(0, totalHammers - static_cast<int>(colony.hammers));
  int missingTools = std::max(
      0, totalTools -
             static_cast<int>(
                 colony.stock[static_cast<int>(Colonize::CargoType::Tools)]));

  int toolPrice = 2;
  if (gameState) {
    int ep =
        gameState->getEuroPrice(static_cast<Colonize::Nation>(colony.nation),
                                Colonize::CargoType::Tools);
    if (ep > 0) {
      toolPrice = ep;
    }
  } else if (gameData) {
    const auto *cargo =
        gameData->getCargoByIndex(static_cast<int>(Colonize::CargoType::Tools));
    if (cargo && cargo->startPriceLow > 0) {
      toolPrice = cargo->startPriceLow;
    }
  }
  return missingHammers * 2 + missingTools * toolPrice;
}

int Colony::calculateRushBuyCost(const Colonize::ColonyData &colony,
                                 const Colonize::GameData *gameData) {
  return calculateRushBuyCost(colony, nullptr, gameData);
}

bool Colony::rushBuyConstruction(Colonize::ColonyData &colony,
                                 GameState &gameState,
                                 const Colonize::GameData *gameData) {
  if (colony.buildingInProduction == 255)
    return false;
  int cost = calculateRushBuyCost(colony, &gameState, gameData);
  auto nation = static_cast<Colonize::Nation>(colony.nation);
  if (gameState.getGold(nation) < static_cast<uint32_t>(cost))
    return false;

  gameState.setGold(nation,
                    gameState.getGold(nation) - static_cast<uint32_t>(cost));

  int prodIdx = colony.buildingInProduction;
  int totalHammers = getProjectCost(prodIdx, gameData);
  colony.hammers = static_cast<uint16_t>(totalHammers);

  int toolsReq = getProjectToolsRequired(prodIdx, gameData);
  if (toolsReq > 0) {
    int currentTools =
        colony.stock[static_cast<int>(Colonize::CargoType::Tools)];
    if (toolsReq > currentTools) {
      int missingTools = toolsReq - currentTools;
      colony.stock[static_cast<int>(Colonize::CargoType::Tools)] +=
          static_cast<int16_t>(missingTools);
    }
  }

  // The building / unit is NOT built immediately; it finishes on the next turn
  // via TurnSystem::processColonyTurn just like normal lumberyard completion.
  return true;
}

static void removeCitizenFromColonyInternal(Colonize::ColonyData &colony,
                                            int citizenIdx) {
  // Update school slots if citizen was a student or teacher
  for (int s = 0; s < 3; ++s) {
    auto slot = Colony::getSchoolSlot(colony, s);
    if (slot.teacherIdx == citizenIdx) {
      slot.teacherIdx = 255;
      slot.turnsWorked = 0;
    } else if (slot.teacherIdx > citizenIdx && slot.teacherIdx != 255) {
      slot.teacherIdx--;
    }
    if (slot.studentIdx == citizenIdx) {
      slot.studentIdx = 255;
      slot.turnsWorked = 0;
    } else if (slot.studentIdx > citizenIdx && slot.studentIdx != 255) {
      slot.studentIdx--;
    }
    Colony::setSchoolSlot(colony, s, slot);
  }

  for (int t = 0; t < 8; ++t) {
    if (colony.tiles[t] == citizenIdx)
      colony.tiles[t] = -1;
    else if (colony.tiles[t] > citizenIdx)
      colony.tiles[t]--;
  }
  for (int i = citizenIdx; i < colony.population - 1; ++i) {
    colony.occupation[i] = colony.occupation[i + 1];
    colony.profession[i] = colony.profession[i + 1];
  }
  colony.population--;
  colony.rebelDivisor =
      (colony.rebelDivisor > 100) ? (colony.rebelDivisor - 100) : 1;
}

static int spawnEquippedUnit(Colonize::ColonyData &colony, GameState &gameState,
                             int citizenIdx, Colonize::UnitType unitType) {
  Colonize::UnitData unit{};
  unit.x = colony.x;
  unit.y = colony.y;
  unit.type = static_cast<uint8_t>(unitType);
  unit.owner = colony.nation;
  unit.moves = 0;
  unit.order = 0;
  unit.profession = colony.profession[citizenIdx];
  unit.transportChain.nextUnitIdx = -1;
  unit.transportChain.prevUnitIdx = -1;

  int newIdx = gameState.addUnit(unit);
  if (newIdx >= 0 && static_cast<int>(colony.nation) == gameState.getHumanPlayerIndex()) {
    gameState.setActiveUnitIndex(newIdx);
  }

  removeCitizenFromColonyInternal(colony, citizenIdx);
  return newIdx;
}

static Colony::UnitEquipment getUnitEquipmentCost(Colonize::UnitType type,
                                                  int pioneerTools) {
  switch (type) {
  case Colonize::UnitType::Dragoon:
  case Colonize::UnitType::ContinentalCavalry:
  case Colonize::UnitType::ToryCavalry:
    return {0, 50, 50};
  case Colonize::UnitType::Soldier:
  case Colonize::UnitType::ContinentalArmy:
  case Colonize::UnitType::ToryRegular:
    return {0, 50, 0};
  case Colonize::UnitType::Pioneer:
    return {pioneerTools > 0 ? pioneerTools : 100, 0, 0};
  case Colonize::UnitType::Scout:
    return {0, 0, 50};
  default:
    return {0, 0, 0};
  }
}

static Colonize::UnitType
resolveOutsideTargetType(Colonize::UnitType currentType,
                         Colonize::UnitType targetType) {
  if (currentType == Colonize::UnitType::ContinentalArmy ||
      currentType == Colonize::UnitType::ContinentalCavalry) {
    if (targetType == Colonize::UnitType::Soldier)
      return Colonize::UnitType::ContinentalArmy;
    if (targetType == Colonize::UnitType::Dragoon)
      return Colonize::UnitType::ContinentalCavalry;
  } else if (currentType == Colonize::UnitType::ToryRegular ||
             currentType == Colonize::UnitType::ToryCavalry) {
    if (targetType == Colonize::UnitType::Soldier)
      return Colonize::UnitType::ToryRegular;
    if (targetType == Colonize::UnitType::Dragoon)
      return Colonize::UnitType::ToryCavalry;
  }
  return targetType;
}

Colony::UnitEquipment
Colony::getUnitHeldEquipment(const Colonize::UnitData &unit) {
  return getUnitEquipmentCost(static_cast<Colonize::UnitType>(unit.type),
                              unit.getPioneerTools());
}

static bool returnUnitEquipmentToColony(Colonize::ColonyData &colony,
                                        Colonize::UnitType type,
                                        int pioneerTools = 100) {
  const auto eq = getUnitEquipmentCost(type, pioneerTools);
  if (eq.tools == 0 && eq.muskets == 0 && eq.horses == 0) {
    return false;
  }
  colony.stock[static_cast<int>(Colonize::CargoType::Tools)] +=
      static_cast<int16_t>(eq.tools);
  colony.stock[static_cast<int>(Colonize::CargoType::Muskets)] +=
      static_cast<int16_t>(eq.muskets);
  colony.stock[static_cast<int>(Colonize::CargoType::Horses)] +=
      static_cast<int16_t>(eq.horses);
  return true;
}

bool Colony::canArmSoldier(const Colonize::ColonyData &colony, int citizenIdx,
                           bool allowAbandonFortified) {
  if (citizenIdx < 0 || citizenIdx >= colony.population)
    return false;
  if (colony.population <= 1 ||
      !canRemoveColonistToBarrier(colony, allowAbandonFortified))
    return false;
  return colony.stock[static_cast<int>(Colonize::CargoType::Muskets)] >= 50;
}

bool Colony::armSoldier(Colonize::ColonyData &colony, GameState &gameState,
                        int citizenIdx) {
  if (!canArmSoldier(colony, citizenIdx, gameState.isAbandonFortifiedColonyAllowed()) ||
      !gameState.canCreateUnit())
    return false;

  colony.stock[static_cast<int>(Colonize::CargoType::Muskets)] -= 50;
  spawnEquippedUnit(colony, gameState, citizenIdx, Colonize::UnitType::Soldier);
  return true;
}

bool Colony::canEquipScout(const Colonize::ColonyData &colony, int citizenIdx,
                           bool allowAbandonFortified) {
  if (citizenIdx < 0 || citizenIdx >= colony.population)
    return false;
  if (colony.population <= 1 ||
      !canRemoveColonistToBarrier(colony, allowAbandonFortified))
    return false;
  return colony.stock[static_cast<int>(Colonize::CargoType::Horses)] >= 50;
}

bool Colony::equipScout(Colonize::ColonyData &colony, GameState &gameState,
                        int citizenIdx) {
  if (!canEquipScout(colony, citizenIdx, gameState.isAbandonFortifiedColonyAllowed()) ||
      !gameState.canCreateUnit())
    return false;

  colony.stock[static_cast<int>(Colonize::CargoType::Horses)] -= 50;
  spawnEquippedUnit(colony, gameState, citizenIdx, Colonize::UnitType::Scout);
  return true;
}

bool Colony::canArmDragoon(const Colonize::ColonyData &colony, int citizenIdx,
                           bool allowAbandonFortified) {
  if (citizenIdx < 0 || citizenIdx >= colony.population)
    return false;
  if (colony.population <= 1 ||
      !canRemoveColonistToBarrier(colony, allowAbandonFortified))
    return false;
  return colony.stock[static_cast<int>(Colonize::CargoType::Muskets)] >= 50 &&
         colony.stock[static_cast<int>(Colonize::CargoType::Horses)] >= 50;
}

bool Colony::armDragoon(Colonize::ColonyData &colony, GameState &gameState,
                        int citizenIdx) {
  if (!canArmDragoon(colony, citizenIdx, gameState.isAbandonFortifiedColonyAllowed()) ||
      !gameState.canCreateUnit())
    return false;

  colony.stock[static_cast<int>(Colonize::CargoType::Muskets)] -= 50;
  colony.stock[static_cast<int>(Colonize::CargoType::Horses)] -= 50;
  spawnEquippedUnit(colony, gameState, citizenIdx, Colonize::UnitType::Dragoon);
  return true;
}

bool Colony::canMountDragoon(const Colonize::ColonyData &colony, int unitIdx,
                             const GameState &gameState) {
  if (unitIdx < 0 || unitIdx >= static_cast<int>(gameState.getUnits().size()))
    return false;
  const auto &u = gameState.getUnits()[unitIdx];
  if (u.type != static_cast<uint8_t>(Colonize::UnitType::Soldier))
    return false;
  if (u.x != colony.x || u.y != colony.y)
    return false;
  return colony.stock[static_cast<int>(Colonize::CargoType::Horses)] >= 50;
}

bool Colony::mountDragoon(Colonize::ColonyData &colony, GameState &gameState,
                          int unitIdx) {
  if (!canMountDragoon(colony, unitIdx, gameState))
    return false;
  colony.stock[static_cast<int>(Colonize::CargoType::Horses)] -= 50;
  auto *u = gameState.getUnit(unitIdx);
  if (!u)
    return false;
  u->type = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
  return true;
}

bool Colony::canEquipPioneer(const Colonize::ColonyData &colony, int citizenIdx,
                             int /*toolAmount*/, bool allowAbandonFortified) {
  if (citizenIdx < 0 || citizenIdx >= colony.population)
    return false;
  if (colony.population <= 1 ||
      !canRemoveColonistToBarrier(colony, allowAbandonFortified))
    return false;
  return colony.stock[static_cast<int>(Colonize::CargoType::Tools)] >= 20;
}

bool Colony::equipPioneer(Colonize::ColonyData &colony, GameState &gameState,
                          int citizenIdx, int toolAmount) {
  if (!canEquipPioneer(colony, citizenIdx, toolAmount,
                       gameState.isAbandonFortifiedColonyAllowed()) ||
      !gameState.canCreateUnit())
    return false;
  int stock = colony.stock[static_cast<int>(Colonize::CargoType::Tools)];
  int toolsUsed = std::min(toolAmount, static_cast<int>(stock));
  toolsUsed = std::min(100, (toolsUsed / 20) * 20);
  if (toolsUsed < 20)
    return false;

  colony.stock[static_cast<int>(Colonize::CargoType::Tools)] -=
      static_cast<int16_t>(toolsUsed);
  int newIdx =
      spawnEquippedUnit(colony, gameState, citizenIdx, Colonize::UnitType::Pioneer);
  if (auto *u = gameState.getUnit(newIdx)) {
    u->setPioneerTools(static_cast<uint8_t>(toolsUsed));
    u->cargoHold[2] = 0xFF;
  }
  return true;
}

bool Colony::canBlessMissionary(const Colonize::ColonyData &colony,
                                int citizenIdx, bool allowAbandonFortified) {
  if (citizenIdx < 0 || citizenIdx >= colony.population)
    return false;
  if (colony.population <= 1 ||
      !canRemoveColonistToBarrier(colony, allowAbandonFortified))
    return false;
  if (colony.buildings.church < 1)
    return false;
  return colony.profession[citizenIdx] !=
         static_cast<uint8_t>(Colonize::Profession::IndianConvert);
}

bool Colony::blessMissionary(Colonize::ColonyData &colony, GameState &gameState,
                             int citizenIdx) {
  if (!canBlessMissionary(colony, citizenIdx,
                          gameState.isAbandonFortifiedColonyAllowed()) ||
      !gameState.canCreateUnit())
    return false;

  spawnEquippedUnit(colony, gameState, citizenIdx,
                    Colonize::UnitType::Missionary);
  return true;
}

bool Colony::canAddUnitToColony(const Colonize::ColonyData &colony, int unitIdx,
                                const GameState &gameState) {
  if (unitIdx < 0 || unitIdx >= static_cast<int>(gameState.getUnits().size()))
    return false;
  const auto &u = gameState.getUnits()[unitIdx];
  if (u.type == 0xFF)
    return false;
  if (u.x != colony.x || u.y != colony.y)
    return false;
  if (colony.population >= 32)
    return false;
  // Carriers, Artillery, and Treasure cannot work as colonists in a colony
  if (isCarrierUnit(u.type, gameState.getGameData()) ||
      u.type == static_cast<uint8_t>(Colonize::UnitType::Artillery) ||
      u.type == static_cast<uint8_t>(Colonize::UnitType::Treasure)) {
    return false;
  }
  return true;
}

int Colony::addUnitToColony(Colonize::ColonyData &colony, GameState &gameState,
                            int unitIdx) {
  if (!canAddUnitToColony(colony, unitIdx, gameState))
    return -1;
  auto *u = gameState.getUnit(unitIdx);
  if (!u)
    return -1;

  // Return military/specialist equipment to colony warehouse stock
  returnUnitEquipmentToColony(colony, static_cast<Colonize::UnitType>(u->type),
                              u->getPioneerTools());

  int newIdx = colony.population;
  colony.occupation[newIdx] = 19;
  if (u->type == static_cast<uint8_t>(Colonize::UnitType::Missionary)) {
    colony.profession[newIdx] =
        (u->profession != 255 && u->profession != 0)
            ? u->profession
            : static_cast<uint8_t>(Colonize::Profession::JesuitMissionary);
  } else {
    colony.profession[newIdx] = (u->profession != 255) ? u->profession : 19;
  }
  colony.population++;
  colony.rebelDivisor += 100;

  gameState.removeUnit(unitIdx);
  return newIdx;
}

bool Colony::canDisarmUnit(const Colonize::ColonyData & /*colony*/, int unitIdx,
                           const GameState &gameState) {
  if (unitIdx < 0 || unitIdx >= static_cast<int>(gameState.getUnits().size()))
    return false;
  const auto &u = gameState.getUnits()[unitIdx];
  auto t = static_cast<Colonize::UnitType>(u.type);
  return (t == Colonize::UnitType::Soldier ||
          t == Colonize::UnitType::Dragoon ||
          t == Colonize::UnitType::Pioneer || t == Colonize::UnitType::Scout ||
          t == Colonize::UnitType::ContinentalArmy ||
          t == Colonize::UnitType::ContinentalCavalry ||
          t == Colonize::UnitType::ToryRegular ||
          t == Colonize::UnitType::ToryCavalry);
}

bool Colony::disarmUnit(Colonize::ColonyData &colony, GameState &gameState,
                        int unitIdx) {
  if (unitIdx < 0 || unitIdx >= static_cast<int>(gameState.getUnits().size()))
    return false;
  auto *u = gameState.getUnit(unitIdx);
  if (!u)
    return false;

  auto t = static_cast<Colonize::UnitType>(u->type);
  if (!returnUnitEquipmentToColony(colony, t, u->getPioneerTools())) {
    return false;
  }

  if (t == Colonize::UnitType::Pioneer) {
    u->setPioneerTools(0);
  }
  u->type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
  u->order = 0;
  gameState.setActiveUnitIndex(unitIdx);
  return true;
}

bool Colony::canChangeOutsideUnitProfession(const Colonize::ColonyData &colony,
                                            const GameState &gameState,
                                            int unitIdx,
                                            Colonize::UnitType targetType) {
  if (unitIdx < 0 || unitIdx >= static_cast<int>(gameState.getUnits().size()))
    return false;
  const auto &u = gameState.getUnits()[unitIdx];
  if (u.type == 0xFF || u.x != colony.x || u.y != colony.y)
    return false;
  if (isCarrierUnit(u.type, gameState.getGameData()) ||
      u.type == static_cast<uint8_t>(Colonize::UnitType::Artillery) ||
      u.type == static_cast<uint8_t>(Colonize::UnitType::Treasure)) {
    return false;
  }

  const auto currentType = static_cast<Colonize::UnitType>(u.type);
  const auto resolvedTarget = resolveOutsideTargetType(currentType, targetType);
  const auto held = getUnitHeldEquipment(u);
  const int availTools =
      colony.stock[static_cast<int>(Colonize::CargoType::Tools)] + held.tools;
  const int availMuskets =
      colony.stock[static_cast<int>(Colonize::CargoType::Muskets)] +
      held.muskets;
  const int availHorses =
      colony.stock[static_cast<int>(Colonize::CargoType::Horses)] + held.horses;
  const bool isConvert =
      (u.profession ==
       static_cast<uint8_t>(Colonize::Profession::IndianConvert));

  switch (resolvedTarget) {
  case Colonize::UnitType::Colonist:
    return true;
  case Colonize::UnitType::Pioneer:
    return !isConvert && availTools >= 20;
  case Colonize::UnitType::Soldier:
  case Colonize::UnitType::ContinentalArmy:
  case Colonize::UnitType::ToryRegular:
    return !isConvert && availMuskets >= 50;
  case Colonize::UnitType::Scout:
    return !isConvert && availHorses >= 50;
  case Colonize::UnitType::Dragoon:
  case Colonize::UnitType::ContinentalCavalry:
  case Colonize::UnitType::ToryCavalry:
    return !isConvert && availMuskets >= 50 && availHorses >= 50;
  case Colonize::UnitType::Missionary:
    return !isConvert && (colony.buildings.church >= 1 ||
                          currentType == Colonize::UnitType::Missionary);
  default:
    return false;
  }
}

bool Colony::changeOutsideUnitProfession(Colonize::ColonyData &colony,
                                         GameState &gameState, int unitIdx,
                                         Colonize::UnitType targetType,
                                         int pioneerTools) {
  if (!canChangeOutsideUnitProfession(colony, gameState, unitIdx, targetType))
    return false;
  auto *u = gameState.getUnit(unitIdx);
  if (!u)
    return false;

  const auto currentType = static_cast<Colonize::UnitType>(u->type);
  const auto resolvedTarget = resolveOutsideTargetType(currentType, targetType);

  if (resolvedTarget == currentType) {
    if (resolvedTarget == Colonize::UnitType::Pioneer) {
      const int availTools =
          colony.stock[static_cast<int>(Colonize::CargoType::Tools)] +
          static_cast<int>(u->getPioneerTools());
      int toolsUsed = std::min(pioneerTools, availTools);
      toolsUsed = std::min(100, (toolsUsed / 20) * 20);
      if (toolsUsed < 20)
        return false;
      returnUnitEquipmentToColony(colony, currentType, u->getPioneerTools());
      colony.stock[static_cast<int>(Colonize::CargoType::Tools)] -=
          static_cast<int16_t>(toolsUsed);
      u->setPioneerTools(static_cast<uint8_t>(toolsUsed));
      u->cargoHold[2] = 0xFF;
    }
    return true;
  }

  if (resolvedTarget == Colonize::UnitType::Pioneer) {
    const auto held = getUnitHeldEquipment(*u);
    const int availTools =
        colony.stock[static_cast<int>(Colonize::CargoType::Tools)] + held.tools;
    int toolsUsed = std::min(pioneerTools, availTools);
    toolsUsed = std::min(100, (toolsUsed / 20) * 20);
    if (toolsUsed < 20)
      return false;
  }

  returnUnitEquipmentToColony(colony, currentType, u->getPioneerTools());
  if (currentType == Colonize::UnitType::Pioneer) {
    u->setPioneerTools(0);
  }

  switch (resolvedTarget) {
  case Colonize::UnitType::Pioneer: {
    const int stock =
        colony.stock[static_cast<int>(Colonize::CargoType::Tools)];
    int toolsUsed = std::min(pioneerTools, stock);
    toolsUsed = std::min(100, (toolsUsed / 20) * 20);
    colony.stock[static_cast<int>(Colonize::CargoType::Tools)] -=
        static_cast<int16_t>(toolsUsed);
    u->setPioneerTools(static_cast<uint8_t>(toolsUsed));
    u->cargoHold[2] = 0xFF;
    break;
  }
  case Colonize::UnitType::Soldier:
  case Colonize::UnitType::ContinentalArmy:
  case Colonize::UnitType::ToryRegular:
    colony.stock[static_cast<int>(Colonize::CargoType::Muskets)] -= 50;
    break;
  case Colonize::UnitType::Scout:
    colony.stock[static_cast<int>(Colonize::CargoType::Horses)] -= 50;
    break;
  case Colonize::UnitType::Dragoon:
  case Colonize::UnitType::ContinentalCavalry:
  case Colonize::UnitType::ToryCavalry:
    colony.stock[static_cast<int>(Colonize::CargoType::Muskets)] -= 50;
    colony.stock[static_cast<int>(Colonize::CargoType::Horses)] -= 50;
    break;
  case Colonize::UnitType::Colonist:
  case Colonize::UnitType::Missionary:
  default:
    break;
  }

  u->type = static_cast<uint8_t>(resolvedTarget);
  u->order = 0;
  if (static_cast<int>(colony.nation) == gameState.getHumanPlayerIndex()) {
    gameState.setActiveUnitIndex(unitIdx);
  }
  return true;
}

int Colony::getCarrierCargoCapacity(uint8_t unitType,
                                    const Colonize::GameData *gameData) {
  // Directly queried from NAMES.TXT @UNIT column 5 (UnitTypeInfo::cargo)
  if (gameData) {
    const auto *info = gameData->getUnitByIndex(unitType);
    if (info) {
      return info->cargo;
    }
  }
  return 0;
}

int Colony::getCarrierCargoCapacity(const Colonize::UnitData &unit,
                                    const Colonize::GameData *gameData) {
  return getCarrierCargoCapacity(unit.type, gameData);
}

bool Colony::isCarrierUnit(uint8_t unitType,
                           const Colonize::GameData *gameData) {
  return getCarrierCargoCapacity(unitType, gameData) > 0;
}

bool Colony::isCarrierUnit(const Colonize::UnitData &unit,
                           const Colonize::GameData *gameData) {
  return getCarrierCargoCapacity(unit.type, gameData) > 0;
}

bool Colony::transferCargoToCarrier(Colonize::ColonyData &colony,
                                    GameState &gameState, int cargoBin,
                                    int carrierUnitIndex, int targetSlot,
                                    const Colonize::GameData *gameData,
                                    int customAmount) {
  if (!gameData) {
    gameData = gameState.getGameData();
  }
  if (carrierUnitIndex < 0 ||
      carrierUnitIndex >= static_cast<int>(gameState.getUnits().size())) {
    return false;
  }
  auto *carrier = gameState.getUnit(carrierUnitIndex);
  if (!carrier || carrier->type == 0xFF)
    return false;

  int capacity = getCarrierCargoCapacity(*carrier, gameData);
  if (capacity <= 0)
    return false;

  if (cargoBin < 0 || cargoBin >= 16)
    return false;
  int availableStock = colony.stock[cargoBin];
  if (availableStock <= 0)
    return false;

  auto contained =
      gameData ? MovementSystem::getContainedUnits(gameState, *gameData,
                                                   carrierUnitIndex)
               : MovementSystem::getContainedUnits(gameState, carrierUnitIndex);

  int passengerHolds = 0;
  for (int pIdx : contained) {
    const auto *u = gameState.getUnit(pIdx);
    if (u && u->type != 0xFF) {
      passengerHolds +=
          (u->type == static_cast<uint8_t>(Colonize::UnitType::Treasure)) ? 6
                                                                          : 1;
    }
  }

  const int cap = std::min(6, capacity);
  const int commodityHolds = carrier->getActiveCommodityHoldCount();

  // 1. If a specific target slot was requested (e.g. dropped on a specific hold
  // bay)
  if (targetSlot >= 0 && targetSlot < cap) {
    if (targetSlot < commodityHolds && carrier->cargoHold[targetSlot] > 0 &&
        carrier->getCargoItem(targetSlot) == cargoBin &&
        carrier->cargoHold[targetSlot] < 100) {
      int space = 100 - carrier->cargoHold[targetSlot];
      int moveAmt = std::min(availableStock, space);
      if (customAmount > 0)
        moveAmt = std::min(moveAmt, customAmount);
      if (moveAmt >= 1) {
        carrier->cargoHold[targetSlot] += static_cast<uint8_t>(moveAmt);
        colony.stock[cargoBin] -= static_cast<uint16_t>(moveAmt);
        return true;
      }
    } else if ((targetSlot < commodityHolds && carrier->cargoHold[targetSlot] == 0) ||
               (targetSlot >= commodityHolds && passengerHolds + commodityHolds < cap)) {
      const int writeSlot =
          (targetSlot < commodityHolds) ? targetSlot : commodityHolds;
      int moveAmt = std::min(100, availableStock);
      if (customAmount > 0)
        moveAmt = std::min(moveAmt, customAmount);
      if (moveAmt >= 1) {
        carrier->setCargoItem(writeSlot, static_cast<uint8_t>(cargoBin));
        carrier->cargoHold[writeSlot] = static_cast<uint8_t>(moveAmt);
        colony.stock[cargoBin] -= static_cast<uint16_t>(moveAmt);
        if (writeSlot >= commodityHolds) {
          carrier->holdsOccupied = static_cast<uint8_t>(writeSlot + 1);
        }
        return true;
      }
    }
  }

  // 2. Check if carrier already has a partial hold of the SAME cargo type
  for (int s = 0; s < commodityHolds; ++s) {
    if (carrier->cargoHold[s] > 0 && carrier->getCargoItem(s) == cargoBin &&
        carrier->cargoHold[s] < 100) {
      int space = 100 - carrier->cargoHold[s];
      int moveAmt = std::min(availableStock, space);
      if (customAmount > 0)
        moveAmt = std::min(moveAmt, customAmount);
      if (moveAmt >= 1) {
        carrier->cargoHold[s] += static_cast<uint8_t>(moveAmt);
        colony.stock[cargoBin] -= static_cast<uint16_t>(moveAmt);
        return true;
      }
    }
  }

  // 3. Otherwise, if total holds used < capacity, allocate a new empty hold
  if (passengerHolds + commodityHolds < cap) {
    int writeSlot = -1;
    for (int s = 0; s < commodityHolds; ++s) {
      if (carrier->cargoHold[s] == 0) {
        writeSlot = s;
        break;
      }
    }
    const bool appending = (writeSlot < 0);
    if (appending) {
      writeSlot = commodityHolds;
    }
    if (writeSlot < 0 || writeSlot >= 6) {
      return false;
    }
    int moveAmt = std::min(100, availableStock);
    if (customAmount > 0)
      moveAmt = std::min(moveAmt, customAmount);
    if (moveAmt >= 1) {
      carrier->setCargoItem(writeSlot, static_cast<uint8_t>(cargoBin));
      carrier->cargoHold[writeSlot] = static_cast<uint8_t>(moveAmt);
      colony.stock[cargoBin] -= static_cast<uint16_t>(moveAmt);
      if (appending) {
        carrier->holdsOccupied = static_cast<uint8_t>(writeSlot + 1);
      }
      return true;
    }
  }

  return false;
}

bool Colony::unloadCargoFromCarrier(Colonize::ColonyData &colony,
                                    GameState &gameState, int carrierUnitIndex,
                                    int slot,
                                    const Colonize::GameData * /*gameData*/,
                                    int customAmount) {
  if (carrierUnitIndex < 0 ||
      carrierUnitIndex >= static_cast<int>(gameState.getUnits().size())) {
    return false;
  }
  auto *carrier = gameState.getUnit(carrierUnitIndex);
  if (!carrier || carrier->type == 0xFF)
    return false;
  if (slot < 0 || slot >= carrier->getActiveCommodityHoldCount())
    return false;
  if (carrier->cargoHold[slot] == 0)
    return false;

  uint8_t item = carrier->getCargoItem(slot);
  uint8_t amt = carrier->cargoHold[slot];
  uint8_t actualAmt =
      (customAmount > 0)
          ? static_cast<uint8_t>(std::min<int>(amt, customAmount))
          : amt;
  if (item < 16) {
    colony.stock[item] += actualAmt;
  }
  carrier->cargoHold[slot] -= actualAmt;
  if (carrier->cargoHold[slot] == 0) {
    carrier->removeCommodityHoldSlot(slot);
  }
  return true;
}

int Colony::getSchoolCapacity(const Colonize::ColonyData &colony) {
  return std::clamp(Colony::getBuildingTier(colony.buildings.schoolhouse), 0, 3);
}

Colony::SchoolSlot Colony::getSchoolSlot(const Colonize::ColonyData &colony,
                                         int slotIndex) {
  SchoolSlot s;
  if (slotIndex >= 0 && slotIndex < 3) {
    s.teacherIdx = colony.schoolSlots[slotIndex].teacherIdx;
    s.studentIdx = colony.schoolSlots[slotIndex].studentIdx;
    s.turnsWorked = colony.schoolSlots[slotIndex].turnsWorked;
    s.turnsRequired = colony.schoolSlots[slotIndex].turnsRequired;
  }
  return s;
}

void Colony::setSchoolSlot(Colonize::ColonyData &colony, int slotIndex,
                           const SchoolSlot &slot) {
  if (slotIndex >= 0 && slotIndex < 3) {
    colony.schoolSlots[slotIndex].teacherIdx = slot.teacherIdx;
    colony.schoolSlots[slotIndex].studentIdx = slot.studentIdx;
    colony.schoolSlots[slotIndex].turnsWorked = slot.turnsWorked;
    colony.schoolSlots[slotIndex].turnsRequired = slot.turnsRequired;
  }
}

int Colony::getTurnsRequiredForEducation(uint8_t studentProfession,
                                         uint8_t targetProfession,
                                         const Colonize::GameData *gameData) {
  if (studentProfession == 26)
    return 2;
  if (studentProfession == 25)
    return 2;
  if (gameData && targetProfession < gameData->getProfessions().size()) {
    int level = gameData->getProfessions()[targetProfession].studentLevel;
    if (level == 1)
      return 4;
    if (level == 2)
      return 6;
    if (level == 3)
      return 8;
  }
  return 4;
}

void Colony::autoAssignFoundingCitizen(Colonize::ColonyData &colony,
                                       const GameState &gameState,
                                       const Colonize::GameData *gameData) {
  if (colony.population < 1)
    return;
  uint8_t prof = colony.profession[0];

  // 1. Indoor specialty checks
  if (prof == 17 && colony.buildings.townHall > 0) {
    assignToBuilding(colony, 0, 17);
    return;
  }
  if (prof == 13 && colony.buildings.carpentersShop > 0) {
    assignToBuilding(colony, 0, 13);
    return;
  }
  if (prof == 14 && colony.buildings.blacksmithsHouse > 0) {
    assignToBuilding(colony, 0, 14);
    return;
  }
  if (prof == 11 && colony.buildings.weaversHouse > 0) {
    assignToBuilding(colony, 0, 11);
    return;
  }
  if (prof == 10 && colony.buildings.tobacconistsHouse > 0) {
    assignToBuilding(colony, 0, 10);
    return;
  }
  if (prof == 9 && colony.buildings.rumDistillersHouse > 0) {
    assignToBuilding(colony, 0, 9);
    return;
  }
  if (prof == 12 && colony.buildings.furTradersHouse > 0) {
    assignToBuilding(colony, 0, 12);
    return;
  }
  if (prof == 15 && colony.buildings.armory > 0) {
    assignToBuilding(colony, 0, 15);
    return;
  }
  if (prof == 16 && colony.buildings.church > 0) {
    assignToBuilding(colony, 0, 16);
    return;
  }

  // 2. Outdoor tiles evaluation
  int bestOffset = -1;
  int bestScore = -1;

  for (int t = 0; t < 8; ++t) {
    if (!canAssignToTile(colony, t, 0, gameState, gameData))
      continue;

    colony.tiles[t] = 0;
    int dx = 0, dy = 0;
    getOffsetFromTileIndex(t, dx, dy);
    int tx = colony.x + dx;
    int ty = colony.y + dy;
    const uint8_t l0 = gameState.getTile(0, tx, ty).full;
    const uint8_t forestBits = l0 & 0x18;
    const bool isWater = Colonize::isWaterTile(l0);
    const bool isMountain = (l0 & 0xA0) == 0xA0;
    const bool isForest = (forestBits == 0x08 || forestBits == 0x10);
    const int baseType = (l0 & 0x07);

    uint8_t tempJob = 0;
    if (isWater)
      tempJob = 8;
    else if (isMountain)
      tempJob = (prof == 7) ? 7 : 6;
    else if (isForest)
      tempJob = (prof == 4) ? 4 : 5;
    else {
      if (prof <= 3)
        tempJob = prof;
      else {
        if (baseType == 3)
          tempJob = 3;
        else if (baseType == 4)
          tempJob = 2;
        else if (baseType == 5)
          tempJob = 1;
        else
          tempJob = 0;
      }
    }
    colony.occupation[0] = tempJob;

    TileYield y = calculateWorkedTileYield(colony, t, gameState, gameData);
    colony.tiles[t] = -1;

    int score = 0;
    if (prof <= 8) {
      Colonize::CargoType desired = getCargoForJob(prof);
      if (y.cargo == desired) {
        score = y.count * 10;
      } else if (y.cargo == Colonize::CargoType::Food) {
        score = y.count * 2;
      } else {
        score = y.count;
      }
    } else {
      if (y.cargo == Colonize::CargoType::Food) {
        score = y.count * 5;
      } else {
        score = y.count;
      }
    }

    if (score > bestScore) {
      bestScore = score;
      bestOffset = t;
    }
  }

  if (bestOffset >= 0) {
    assignToTile(colony, bestOffset, 0, gameState, gameData);
    return;
  }

  // Fallback: assign to Town Hall or Carpenters Shop
  if (canAssignToBuilding(colony, 17)) {
    assignToBuilding(colony, 0, 17);
  } else if (canAssignToBuilding(colony, 13)) {
    assignToBuilding(colony, 0, 13);
  } else {
    assignToGrass(colony, 0);
  }
}

bool Colony::canRemoveColonistToBarrier(const Colonize::ColonyData &colony,
                                        bool allowAbandonFortified) {
  if (!allowAbandonFortified && colony.buildings.stockade > 0 && colony.population <= 3) {
    return false;
  }
  return true;
}

bool Colony::removeColonistToMap(Colonize::ColonyData &colony,
                                 GameState &gameState, int citizenIdx) {
  if (citizenIdx < 0 || citizenIdx >= colony.population)
    return false;
  if (colony.population <= 1 ||
      !canRemoveColonistToBarrier(colony, gameState.isAbandonFortifiedColonyAllowed()))
    return false;
  if (!gameState.canCreateUnit())
    return false;

  spawnEquippedUnit(colony, gameState, citizenIdx,
                    Colonize::UnitType::Colonist);
  return true;
}

bool Colony::abandonColony(int colonyIndex, GameState &gameState,
                           int citizenIdx) {
  if (colonyIndex < 0 ||
      colonyIndex >= static_cast<int>(gameState.getColonies().size())) {
    return false;
  }
  const auto &col = gameState.getColonies()[colonyIndex];
  if ((col.buildings.stockade > 0 && !gameState.isAbandonFortifiedColonyAllowed()) ||
      !gameState.canCreateUnit()) {
    return false;
  }

  const uint16_t colX = col.x;
  const uint16_t colY = col.y;
  const uint8_t colNation = col.nation;

  // Spawn colonist unit
  Colonize::UnitData unit{};
  unit.setMapPosition(colX, colY);
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
  unit.owner = colNation;
  unit.moves = 0;
  unit.order = 0;
  unit.profession = (citizenIdx >= 0 && citizenIdx < col.population)
                        ? col.profession[citizenIdx]
                        : col.profession[0];
  unit.transportChain.nextUnitIdx = -1;
  unit.transportChain.prevUnitIdx = -1;
  int newUnitIdx = gameState.addUnit(unit);
  gameState.setActiveUnitIndex(newUnitIdx);

  // Assign tile ownership on layer 2 to the spawned colonist's nation
  auto t2 = gameState.getTile(2, colX, colY);
  t2.full = static_cast<uint8_t>(((colNation & 0x0Fu) << 4) | (t2.full & 0x0Fu));
  gameState.setTile(2, colX, colY, t2);

  // Remove colony
  gameState.removeColony(colonyIndex);
  return true;
}

} // namespace Viceroy
