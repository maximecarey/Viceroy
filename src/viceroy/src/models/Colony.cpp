#include "models/Colony.h"
#include "colonize/PhysSprites.h"
#include "colonize/SpriteIndex.h"
#include "game/GameState.h"
#include "game/MovementSystem.h"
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

bool Colony::isTileWorked(int offsetIdx) const {
  return offsetIdx >= 0 && offsetIdx < 8 && _data.tiles[offsetIdx] >= 0;
}

int Colony::getWorkerCitizenIndex(int offsetIdx) const {
  return (offsetIdx >= 0 && offsetIdx < 8) ? _data.tiles[offsetIdx] : -1;
}

static int getToryInefficiencyPenalty(int pop, int solPct,
                                      Colonize::Difficulty difficulty) {
  int diff = static_cast<int>(difficulty);
  int toryThreshold = std::clamp(10 - diff, 6, 10);
  int rebelColonists = (pop * solPct) / 100;
  int tories = std::max(0, pop - rebelColonists);
  if (tories >= toryThreshold) {
    return tories / toryThreshold;
  }
  return 0;
}

static const Colonize::TerrainType *
getTerrainAtTile(int tileX, int tileY, const GameState &gameState,
                 const Colonize::GameData *gameData) {
  if (!gameData)
    return nullptr;
  if (tileX < 0 || tileX >= Colonize::MAP_WIDTH || tileY < 0 ||
      tileY >= Colonize::MAP_HEIGHT) {
    return nullptr;
  }
  if (tileY == 0 || tileY == Colonize::MAP_HEIGHT - 1) {
    if (!gameData->getOtherTerrain().empty()) {
      return &gameData->getOtherTerrain()[0]; // Arctic
    }
    return nullptr;
  }

  const uint8_t l0 = gameState.getTile(0, tileX, tileY).full;
  const uint8_t forestBits = l0 & 0x18;
  const bool isWater = (forestBits == 0x18);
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
  if (offsetIdx < 0 || offsetIdx >= 8) {
    return {0, Colonize::CargoType::Food, 22};
  }

  if (job > 8) {
    // Not an outdoor gathering profession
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
  if (tx < 0 || tx >= Colonize::MAP_WIDTH || ty < 0 ||
      ty >= Colonize::MAP_HEIGHT) {
    return {0, cargo, spriteIdx};
  }

  const Colonize::TerrainType *terrain =
      getTerrainAtTile(tx, ty, gameState, gameData);
  int baseYield = 0;
  if (terrain) {
    switch (job) {
    case 0:
      baseYield = terrain->yield.farmer;
      break;
    case 1:
      baseYield = terrain->yield.sugarPlanter;
      break;
    case 2:
      baseYield = terrain->yield.tobaccoPlanter;
      break;
    case 3:
      baseYield = terrain->yield.cottonPlanter;
      break;
    case 4:
      baseYield = terrain->yield.furTrapper;
      break;
    case 5:
      baseYield = terrain->yield.lumberjack * 2;
      break;
    case 6:
      baseYield = terrain->yield.oreMiner;
      break;
    case 7:
      baseYield = terrain->yield.silverMiner;
      break;
    case 8:
      baseYield = terrain->yield.fisherman;
      break;
    default:
      break;
    }
  }

  const uint8_t l0 = gameState.getTile(0, tx, ty).full;
  const uint8_t l1 = gameState.getTile(1, tx, ty).full;
  const uint8_t forestBits = l0 & 0x18;
  const bool isWater = (forestBits == 0x18);

  // Water tiles only workable if colony possesses a Dock (or expert fisherman)
  if (isWater && colony.buildings.docks == 0 && citizenProfession != 8) {
    return {0, cargo, spriteIdx};
  }

  const bool isMountain = (l0 & 0xA0) == 0xA0;
  const bool isForest = (forestBits == 0x08 || forestBits == 0x10);
  const bool isHill = !isForest && (l0 & 0x20) != 0 && (l0 & 0x80) == 0;
  const int baseType = (l0 & 0x07);

  // Natural features & improvements
  int improvementBonus = 0;
  int roadBonus = 0;
  if (isWater) {
    // Authentic DOS water yield modifier (FUN_15d9_18c0 / FUN_15d9_1712):
    // Counts adjacent water tiles (Ocean / Sea Lane) in the 8 surrounding
    // squares:
    // - 8 water neighbors (0 land): -2 Fish (base 3 -> 1)
    // - 6..7 water neighbors (1..2 land): -1 Fish (base 3 -> 2)
    // - 0..5 water neighbors (3+ land): +1 Fish (base 3 -> 4)
    int adjacentWater = 0;
    for (int ady = -1; ady <= 1; ++ady) {
      for (int adx = -1; adx <= 1; ++adx) {
        if (adx == 0 && ady == 0)
          continue;
        int ax = tx + adx;
        int ay = ty + ady;
        if (ax >= 0 && ax < Colonize::MAP_WIDTH && ay >= 0 &&
            ay < Colonize::MAP_HEIGHT) {
          uint8_t al0 = gameState.getTile(0, ax, ay).full;
          if ((al0 & 0x18) == 0x18) {
            adjacentWater++;
          }
        }
      }
    }
    if (job == 8) {
      if (adjacentWater >= 8) {
        improvementBonus -= 2;
      } else if (adjacentWater >= 6) {
        improvementBonus -= 1;
      } else {
        improvementBonus += 1;
      }
    }
  } else {
    const bool isMajorRiver = (l0 & 0xC0) == 0xC0;
    const bool isRiver = (l0 & 0x40) != 0 && !isMajorRiver;
    const bool hasRoad = (l1 & 0x08) != 0;
    const bool hasImprovement = (l1 & 0x40) != 0;
    const bool isMined = hasImprovement && (isMountain || isHill);
    const bool isPlowed = hasImprovement && !isForest && !isMountain && !isHill;

    // Rivers provide bonus to Food and cash crops, and +2 to Lumberjack in
    // forest
    if (job == 0 || job == 1 || job == 2 || job == 3) {
      if (isMajorRiver)
        improvementBonus += 2;
      else if (isRiver)
        improvementBonus += 1;
    } else if (job == 5 && isForest && (isRiver || isMajorRiver)) {
      improvementBonus += 2;
    }

    // Plowed fields provide +1 to Food and cash crops
    if (isPlowed && (job == 0 || job == 1 || job == 2 || job == 3)) {
      improvementBonus += 1;
    }

    // Mines on Mountains / Hills
    if (isMined) {
      if (job == 7 && isMountain)
        improvementBonus += 1; // +1 silver
      else if (job == 6)
        improvementBonus += 2; // +2 ore
    }

    // Roads add +2 to Lumberjack in forest (FUN_15d9_18c0 local_c = 2), +1 to
    // Ore Miner / Fur Trapper
    if (hasRoad) {
      if (job == 5 && isForest)
        roadBonus += 2;
      else if (job == 6 || job == 4)
        roadBonus += 1;
    }
  }

  // Specialist multiplier & colonist skill
  uint8_t prof = citizenProfession;
  // Authentic DOS Colonization (CODE_22:15d9:1caa):
  // On Discoverer difficulty, outdoor agricultural and fur harvesting (job <=
  // 4) gain +1 base production bonus
  int discovererBonus =
      (gameState.getDifficulty() == Colonize::Difficulty::Discoverer &&
       job <= 4 && baseYield > 0)
          ? 1
          : 0;
  int effectiveBase = baseYield + improvementBonus + discovererBonus;
  int multipliedYield = effectiveBase;

  if (prof == job) {
    // Expert specialist (Farmer, Planters, Miner, Fisherman, etc.) doubles base
    // yield
    multipliedYield = effectiveBase * 2;
  } else if (prof == 27) {
    // Indian Convert (27): +1 to outdoor gathering (FUN_15d9_18be)
    if (job <= 8 && effectiveBase > 0) {
      multipliedYield += 1;
    }
  }
  multipliedYield += roadBonus;

  // Prime Resource bonus
  int resourceBonus = 0;
  uint8_t offsetByte = gameState.getTail().unknown[0x264];
  if (offsetByte == 0) {
    offsetByte = gameState.getTail().unknown[0x6C];
  }
  const int prime = (offsetByte != 0) ? (offsetByte & 0x0F) : 8;
  const bool isDepleted = (l1 & 0x04) != 0;

  static const int primePatterns[4][8] = {{0, 10, 17, 27, 34, 40, 51, 57},
                                          {4, 14, 21, 31, 38, 44, 55, 61},
                                          {2, 8, 19, 25, 32, 42, 49, 59},
                                          {6, 12, 23, 29, 36, 46, 53, 63}};
  const int rowMod = ty % 4;

  int resIdx = -1;
  int targetJob = -1;
  int secJob = -1;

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
        resIdx = 9;
        targetJob = 4;
        secJob = 0;
        break; // Game (Fur Trapper & Farmer)
      case 1:
        resIdx = 1;
        targetJob = 0;
        break; // Oasis (Farmer)
      case 2:
        resIdx = 8;
        targetJob = 4;
        break; // Beaver (Fur Trapper)
      case 3:
        resIdx = 9;
        targetJob = 4;
        secJob = 0;
        break; // Game (Fur Trapper & Farmer)
      case 4:
        resIdx = 10;
        targetJob = 5;
        break; // Prime Timber (Lumberjack)
      case 5:
        resIdx = 11;
        targetJob = 5;
        break; // Prime Timber (Lumberjack)
      case 6:
        resIdx = 6;
        targetJob = 6;
        break; // Minerals (Ore Miner)
      case 7:
        resIdx = 6;
        targetJob = 6;
        break; // Minerals (Ore Miner)
      default:
        break;
      }
    }
  } else {
    const int uVal = (tx + 4 * prime + (ty / 4) * 12) % 64;
    bool isPrime = false;
    for (int i = 0; i < 8; ++i) {
      if (primePatterns[rowMod][i] == uVal) {
        isPrime = true;
        break;
      }
    }
    if (isPrime) {
      if (isWater) {
        if (!isDepleted) {
          resIdx = 7;
          targetJob = 8; // Fishery (Fisherman)
        }
      } else if (isMountain) {
        resIdx = isDepleted ? 0 : 12;
        targetJob = 7; // Silver Deposit / Depleted Mine (Silver Miner)
      } else if (isHill) {
        if (!isDepleted) {
          resIdx = 13;
          targetJob = 6; // Ore Deposit (Ore Miner)
        }
      } else if (!isDepleted) {
        switch (baseType) {
        case 0:
          resIdx = 6;
          targetJob = 6;
          break; // Minerals (Ore Miner)
        case 1:
          resIdx = 1;
          targetJob = 0;
          break; // Oasis (Farmer)
        case 2:
          resIdx = 2;
          targetJob = 0;
          break; // Wheat (Farmer)
        case 3:
          resIdx = 3;
          targetJob = 3;
          break; // Prime Cotton (Cotton Planter)
        case 4:
          resIdx = 4;
          targetJob = 2;
          break; // Prime Tobacco (Tobacco Planter)
        case 5:
          resIdx = 5;
          targetJob = 1;
          break; // Prime Sugar (Sugar Planter)
        case 6:
          resIdx = 6;
          targetJob = 6;
          break; // Minerals (Ore Miner)
        case 7:
          resIdx = 6;
          targetJob = 6;
          break; // Minerals (Ore Miner)
        default:
          break;
        }
      }
    }
  }

  if (resIdx >= 0 && (job == targetJob || (secJob >= 0 && job == secJob))) {
    if (gameData &&
        resIdx < static_cast<int>(gameData->getResources().size())) {
      int bVal = gameData->getResources()[resIdx].bonusValue;
      if (resIdx == 12) {
        // Silver Deposit: +2 silver bonus (total 3 for free colonist)
        resourceBonus = 2;
      } else if (resIdx == 0) {
        // Depleted Mine: +1 silver bonus
        resourceBonus = 1;
      } else if (resIdx == 7) {
        // Fishery (FUN_15d9_17ce): +3 fish bonus (total 5 on 6..7
        // water-neighbor ocean, or 7 on coastal bay)
        resourceBonus = 3;
      } else if (resIdx == 9) {
        // Game (FUN_15d9_17ce): +2 food or +2 furs
        resourceBonus = 2;
      } else if (bVal > baseYield) {
        resourceBonus = bVal - baseYield;
      } else {
        resourceBonus = bVal / 2;
      }
    } else {
      if (resIdx == 10 || resIdx == 11)
        resourceBonus = 4;
      else if (resIdx == 3 || resIdx == 4 || resIdx == 5 || resIdx == 8 ||
               resIdx == 13 || resIdx == 7)
        resourceBonus = 3;
      else
        resourceBonus = 2;
    }
  }

  // Sons of Liberty (SoL) & Tory Sentiment modifiers
  int solBonus = 0;
  uint32_t rebels = colony.rebelDividend;
  uint32_t divisor = colony.rebelDivisor;
  int solPct = (divisor > 0) ? static_cast<int>(rebels * 100 / divisor) : 0;
  solPct = std::clamp(solPct, 0, 100);

  if (solPct == 100) {
    solBonus += 2;
  } else if (solPct >= 50) {
    solBonus += 1;
  } else if (job != 0) {
    // Authentic DOS Colonization: Land farming (job == 0) is strictly exempt
    // from Tory Inefficiency. All other outdoor jobs (fishing, lumberjack,
    // mining, cash crops) suffer the Tory penalty.
    solBonus -= getToryInefficiencyPenalty(colony.population, solPct,
                                           gameState.getDifficulty());
  }

  int totalYield = multipliedYield + resourceBonus + solBonus;
  totalYield = std::max(0, totalYield);

  return {totalYield, cargo, spriteIdx};
}

std::vector<TileYield>
Colony::calculateCenterTileYield(const Colonize::ColonyData &colony,
                                 const GameState &gameState,
                                 const Colonize::GameData *gameData) {
  std::vector<TileYield> yields;
  int tx = colony.x;
  int ty = colony.y;
  if (tx < 0 || tx >= Colonize::MAP_WIDTH || ty < 0 ||
      ty >= Colonize::MAP_HEIGHT) {
    return yields;
  }

  const uint8_t l0 = gameState.getTile(0, tx, ty).full;
  const uint8_t l1 = gameState.getTile(1, tx, ty).full;
  const uint8_t forestBits = l0 & 0x18;
  const bool wasOriginallyForested = (forestBits == 0x08 || forestBits == 0x10);
  const bool isMountain = (l0 & 0xA0) == 0xA0;
  const bool isHill =
      !wasOriginallyForested && (l0 & 0x20) != 0 && (l0 & 0x80) == 0;
  const int baseType = (l0 & 0x07);

  // 1. Primary Resource: Food
  // In Colonization, center square produces at least 3 sustenance food on
  // arable land (or 2 on hills/mountains), and up to base terrain farmer yield.
  int foodYield = 2;
  if (isHill || isMountain) {
    foodYield = 2;
  } else {
    foodYield = 3; // Arable land base sustenance food
    if (gameData &&
        baseType < static_cast<int>(gameData->getUnforestedTerrain().size())) {
      foodYield = std::max(
          foodYield, gameData->getUnforestedTerrain()[baseType].yield.farmer);
    }
    if (baseType == 2 || baseType == 5 || baseType == 6) {
      foodYield = std::max(foodYield, 4);
    }
  }

  const bool isMajorRiver = (l0 & 0xC0) == 0xC0;
  const bool isRiver = (l0 & 0x40) != 0 && !isMajorRiver;
  if (isMajorRiver)
    foodYield += 2;
  else if (isRiver)
    foodYield += 1;

  // Check for Prime Resource on center tile using TileRenderer
  int primeSprite = TileRenderer::getResourceSpriteIndex(gameState, tx, ty);
  if (primeSprite == Colonize::PhysResource::Oasis ||
      primeSprite == Colonize::PhysResource::Wheat) {
    if (gameData) {
      int rIdx = (primeSprite == Colonize::PhysResource::Oasis) ? 1 : 2;
      if (rIdx < static_cast<int>(gameData->getResources().size())) {
        foodYield =
            std::max(foodYield, gameData->getResources()[rIdx].bonusValue);
      }
    } else {
      foodYield += 2;
    }
  }

  // SoL / Tory modifier on food
  uint32_t rebels = colony.rebelDividend;
  uint32_t divisor = colony.rebelDivisor;
  int solPct = (divisor > 0) ? static_cast<int>(rebels * 100 / divisor) : 0;
  solPct = std::clamp(solPct, 0, 100);
  if (solPct == 100)
    foodYield += 2;
  else if (solPct >= 50)
    foodYield += 1;
  else {
    foodYield -= getToryInefficiencyPenalty(colony.population, solPct,
                                            gameState.getDifficulty());
  }
  foodYield = std::max(1, foodYield);

  yields.push_back({foodYield, Colonize::CargoType::Food, 22});

  // 2. Secondary Resource: Prime resource override OR Native gathering product
  Colonize::CargoType secCargo = Colonize::CargoType::Ore;
  int secYield = 0;

  if (primeSprite == Colonize::PhysResource::IronOre) {
    secCargo = Colonize::CargoType::Ore;
    secYield = (gameData && gameData->getResources().size() > 6)
                   ? gameData->getResources()[6].bonusValue
                   : 4;
  } else if (primeSprite == Colonize::PhysResource::Cotton) {
    secCargo = Colonize::CargoType::Cotton;
    secYield = (gameData && gameData->getResources().size() > 3)
                   ? gameData->getResources()[3].bonusValue
                   : 6;
  } else if (primeSprite == Colonize::PhysResource::Tobacco) {
    secCargo = Colonize::CargoType::Tobacco;
    secYield = (gameData && gameData->getResources().size() > 4)
                   ? gameData->getResources()[4].bonusValue
                   : 6;
  } else if (primeSprite == Colonize::PhysResource::SugarCane) {
    secCargo = Colonize::CargoType::Sugar;
    secYield = (gameData && gameData->getResources().size() > 5)
                   ? gameData->getResources()[5].bonusValue
                   : 7;
  } else if (primeSprite == Colonize::PhysResource::Fur) {
    secCargo = Colonize::CargoType::Furs;
    secYield = (gameData && gameData->getResources().size() > 8)
                   ? gameData->getResources()[8].bonusValue
                   : 6;
  } else if (primeSprite == Colonize::PhysResource::Deer) {
    secCargo = Colonize::CargoType::Furs;
    secYield = 4;
  } else if (primeSprite == Colonize::PhysResource::Pine) {
    secCargo = Colonize::CargoType::Lumber;
    secYield = 4;
  } else if (primeSprite == Colonize::PhysResource::BigSilver ||
             primeSprite == Colonize::PhysResource::SmallSilver) {
    secCargo = Colonize::CargoType::Silver;
    secYield = 2;
  }

  if (secYield == 0) {
    if (isHill) {
      secCargo = Colonize::CargoType::Ore;
      secYield = (gameData && gameData->getOtherTerrain().size() > 4)
                     ? gameData->getOtherTerrain()[4].yield.oreMiner
                     : 4;
    } else if (isMountain) {
      secCargo = Colonize::CargoType::Ore;
      secYield = (gameData && gameData->getOtherTerrain().size() > 3)
                     ? gameData->getOtherTerrain()[3].yield.oreMiner
                     : 4;
    } else if (wasOriginallyForested) {
      secCargo = Colonize::CargoType::Furs;
      if (gameData &&
          baseType < static_cast<int>(gameData->getForestedTerrain().size())) {
        secYield = gameData->getForestedTerrain()[baseType].yield.furTrapper;
      } else {
        secYield = 2;
      }
    } else {
      // Unforested land secondary: dynamically determine native gathering
      // product from GameData
      if (gameData && baseType < static_cast<int>(
                                     gameData->getUnforestedTerrain().size())) {
        const auto &y = gameData->getUnforestedTerrain()[baseType].yield;
        if (y.sugarPlanter > 0) {
          secCargo = Colonize::CargoType::Sugar;
          secYield = y.sugarPlanter;
        } else if (y.tobaccoPlanter > 0) {
          secCargo = Colonize::CargoType::Tobacco;
          secYield = y.tobaccoPlanter;
        } else if (y.cottonPlanter > 0) {
          secCargo = Colonize::CargoType::Cotton;
          secYield = y.cottonPlanter;
        } else if (y.oreMiner > 0) {
          secCargo = Colonize::CargoType::Ore;
          secYield = y.oreMiner;
        } else if (y.furTrapper > 0) {
          secCargo = Colonize::CargoType::Furs;
          secYield = y.furTrapper;
        }
      }
    }
  }

  if (secYield > 0) {
    if (gameState.getDifficulty() == Colonize::Difficulty::Discoverer &&
        (secCargo == Colonize::CargoType::Furs ||
         secCargo == Colonize::CargoType::Food ||
         secCargo == Colonize::CargoType::Sugar ||
         secCargo == Colonize::CargoType::Tobacco ||
         secCargo == Colonize::CargoType::Cotton)) {
      secYield += 1;
    }
    if (solPct == 100)
      secYield += 2;
    else if (solPct >= 50)
      secYield += 1;

    if (secYield > 0) {
      size_t secSprite = getSpriteIndexForCargo(secCargo);
      yields.push_back({secYield, secCargo, secSprite});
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

  uint32_t rebels = colony.rebelDividend;
  uint32_t divisor = colony.rebelDivisor;
  int solPct = (divisor > 0) ? static_cast<int>(rebels * 100 / divisor) : 0;
  solPct = std::clamp(solPct, 0, 100);

  auto getWorkshopWorkerCapacity = [&gameState](uint8_t occupation,
                                                uint8_t profession, int tier,
                                                int sol, int pop) -> int {
    if (tier <= 0)
      return 0;
    int base = (tier >= 2) ? 6 : 3;
    if (tier == 3) {
      base = 9; // Factory +50%
    }
    bool isSpecialist = (profession == occupation);
    int output = isSpecialist ? (base * 2) : base;

    if (profession == 25 || profession == 26) {
      if (output > 1)
        output -= 1; // Indentured / Criminal penalty
    }

    if (sol == 100)
      output += 2;
    else if (sol >= 50)
      output += 1;
    else {
      output -= getToryInefficiencyPenalty(pop, sol, gameState.getDifficulty());
    }

    return std::max(0, output);
  };

  // 4. Indoor Manufacturing Pipelines (Story 2.4)
  struct WorkshopPipeline {
    uint8_t occupation;
    int tier;
    Colonize::CargoType rawCargo;
    Colonize::CargoType finishedCargo;
  };

  auto getTier = [](uint32_t flags) -> int {
    if (flags >= 4)
      return 3;
    if (flags >= 2)
      return 2;
    if (flags >= 1)
      return 1;
    return 0;
  };

  WorkshopPipeline pipelines[] = {
      {11, getTier(colony.buildings.weaversHouse), Colonize::CargoType::Cotton,
       Colonize::CargoType::Cloth},
      {10, getTier(colony.buildings.tobacconistsHouse),
       Colonize::CargoType::Tobacco, Colonize::CargoType::Cigars},
      {9, getTier(colony.buildings.rumDistillersHouse),
       Colonize::CargoType::Sugar, Colonize::CargoType::Rum},
      {12, getTier(colony.buildings.furTradersHouse), Colonize::CargoType::Furs,
       Colonize::CargoType::Coats},
      {14, getTier(colony.buildings.blacksmithsHouse), Colonize::CargoType::Ore,
       Colonize::CargoType::Tools},
      {15, getTier(colony.buildings.armory), Colonize::CargoType::Tools,
       Colonize::CargoType::Muskets}};

  for (const auto &pipe : pipelines) {
    if (pipe.tier <= 0)
      continue;
    int totalCapacity = 0;
    for (int i = 0; i < colony.population; ++i) {
      if (colony.occupation[i] == pipe.occupation) {
        bool outdoor = false;
        for (int t = 0; t < 8; ++t) {
          if (colony.tiles[t] == i) {
            outdoor = true;
            break;
          }
        }
        if (!outdoor) {
          totalCapacity +=
              getWorkshopWorkerCapacity(pipe.occupation, colony.profession[i],
                                        pipe.tier, solPct, colony.population);
        }
      }
    }
    if (totalCapacity > 0) {
      int rawIdx = static_cast<int>(pipe.rawCargo);
      int finIdx = static_cast<int>(pipe.finishedCargo);
      int availableRaw =
          std::max(0, static_cast<int>(colony.stock[rawIdx]) + deltas[rawIdx]);
      int produced = std::min(totalCapacity, availableRaw);
      deltas[rawIdx] -= produced;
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

int Colony::calculateHammerProductionCapacity(
    const Colonize::ColonyData &colony, const GameState &gameState,
    const Colonize::GameData * /*gameData*/) {
  if (colony.buildings.carpentersShop <= 0)
    return 0;
  uint32_t rebels = colony.rebelDividend;
  uint32_t divisor = colony.rebelDivisor;
  int solPct = (divisor > 0) ? static_cast<int>(rebels * 100 / divisor) : 0;
  solPct = std::clamp(solPct, 0, 100);

  auto getCapacity = [&gameState](uint8_t prof, int tier, int sol,
                                  int pop) -> int {
    int base = (tier >= 2) ? 6 : 3;
    int out = (prof == 13) ? (base * 2) : base;
    if (prof == 25 || prof == 26) {
      if (out > 1)
        out -= 1;
    }
    if (sol == 100)
      out += 2;
    else if (sol >= 50)
      out += 1;
    else {
      out -= getToryInefficiencyPenalty(pop, sol, gameState.getDifficulty());
    }
    return std::max(0, out);
  };

  int totalCap = 0;
  for (int i = 0; i < colony.population; ++i) {
    if (colony.occupation[i] == 13) {
      bool outdoor = false;
      for (int t = 0; t < 8; ++t) {
        if (colony.tiles[t] == i) {
          outdoor = true;
          break;
        }
      }
      if (!outdoor) {
        totalCap +=
            getCapacity(colony.profession[i], colony.buildings.carpentersShop,
                        solPct, colony.population);
      }
    }
  }
  return totalCap;
}

int Colony::calculateHammerProduction(const Colonize::ColonyData &colony,
                                      const GameState &gameState,
                                      const Colonize::GameData *gameData) {
  if (colony.buildings.carpentersShop <= 0)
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
  auto deltas = calculateTurnProduction(colony, gameState, gameData);
  for (int i = 0; i < 16; ++i) {
    int newStock = colony.stock[i] + deltas[i];
    colony.stock[i] = static_cast<int16_t>(std::clamp(newStock, 0, 32767));
  }
  int hammers = calculateHammerProduction(colony, gameState, gameData);
  colony.hammers = static_cast<uint16_t>(
      std::min(65535, static_cast<int>(colony.hammers) + hammers));
  int lumberIdx = static_cast<int>(Colonize::CargoType::Lumber);
  colony.stock[lumberIdx] = static_cast<int16_t>(
      std::max(0, static_cast<int>(colony.stock[lumberIdx]) - hammers));

  int bells = calculateBellProduction(colony, gameState, gameData);
  colony.rebelDividend += bells;
}

int Colony::calculateCrossProduction(const Colonize::ColonyData &colony,
                                     const GameState &gameState,
                                     const Colonize::GameData * /*gameData*/) {
  // Every colony produces 1 base cross; Church increases base to 2, Cathedral
  // to 4
  int baseCrosses = 1;
  if (colony.buildings.church == 1) {
    baseCrosses = 2;
  } else if (colony.buildings.church >= 2) {
    baseCrosses = 4;
  }
  int preacherCrosses = 0;

  // Colonists working in Church (occupation 16: FirebrandPreacher)
  for (int i = 0; i < colony.population; ++i) {
    if (colony.occupation[i] == 16) {
      int preacherYield = 3;
      if (colony.profession[i] == 16) {
        preacherYield = 6; // Expert doubles output
      } else if (colony.profession[i] == 25 || colony.profession[i] == 26) {
        preacherYield = 2; // Indentured / Criminal penalty
      }
      if (colony.buildings.church >= 2) {
        preacherYield *= 2; // Cathedral doubles preacher output
      }
      preacherCrosses += preacherYield;
    }
  }

  // William Penn (Founding Father 21): +50% cross production on preachers
  if (gameState.getFoundingFatherOwner(21) == colony.nation &&
      preacherCrosses > 0) {
    preacherCrosses += (preacherCrosses + 1) / 2;
  }

  int crosses = baseCrosses + preacherCrosses;

  // Sons of Liberty bonus
  uint32_t rebels = colony.rebelDividend;
  uint32_t divisor = colony.rebelDivisor;
  int solPct = (divisor > 0) ? static_cast<int>(rebels * 100 / divisor) : 0;
  solPct = std::clamp(solPct, 0, 100);
  if (solPct == 100)
    crosses += 2;
  else if (solPct >= 50)
    crosses += 1;

  return crosses;
}

int Colony::calculateBellProduction(const Colonize::ColonyData &colony,
                                    const GameState &gameState,
                                    const Colonize::GameData * /*gameData*/) {
  int bells = 0;
  if (colony.buildings.townHall > 0) {
    bells += 1; // Town Hall base
  }

  int statesmanYield = 0;
  // Colonists working in Town Hall (occupation 17: ElderStatesman)
  for (int i = 0; i < colony.population; ++i) {
    if (colony.occupation[i] == 17) {
      int curYield = 3;
      if (colony.profession[i] == 17) {
        curYield = 6; // Expert doubles output
      } else if (colony.profession[i] == 25 || colony.profession[i] == 26) {
        curYield = 2; // Indentured / Criminal penalty
      }
      statesmanYield += curYield;
    }
  }

  // Thomas Jefferson (Founding Father 15): +50% bell production on statesmen
  if (gameState.getFoundingFatherOwner(15) == colony.nation &&
      statesmanYield > 0) {
    statesmanYield += (statesmanYield) / 2;
  }
  bells += statesmanYield;

  // Printing Press (+1) / Newspaper (+2)
  if (colony.buildings.printingPress == 1) {
    bells += 1;
  } else if (colony.buildings.printingPress >= 2) {
    bells += 2;
  }

  // Sons of Liberty bonus
  uint32_t rebels = colony.rebelDividend;
  uint32_t divisor = colony.rebelDivisor;
  int solPct = (divisor > 0) ? static_cast<int>(rebels * 100 / divisor) : 0;
  solPct = std::clamp(solPct, 0, 100);
  if (solPct == 100)
    bells += 2;
  else if (solPct >= 50)
    bells += 1;

  return bells;
}

int Colony::calculateBuildingProduction(const Colonize::ColonyData &colony,
                                        uint8_t occupation,
                                        const GameState &gameState,
                                        const Colonize::GameData *gameData) {
  if (occupation == 13) {
    return calculateHammerProductionCapacity(colony, gameState, gameData);
  }
  if (occupation == 17) {
    return calculateBellProduction(colony, gameState, gameData);
  }
  if (occupation == 16) {
    return calculateCrossProduction(colony, gameState, gameData);
  }

  Colonize::CargoType rawCargo = Colonize::CargoType::Food;
  int tier = 0;
  switch (occupation) {
  case 9:
    tier = (colony.buildings.rumDistillersHouse >= 4)
               ? 3
               : ((colony.buildings.rumDistillersHouse >= 2)
                      ? 2
                      : ((colony.buildings.rumDistillersHouse >= 1) ? 1 : 0));
    rawCargo = Colonize::CargoType::Sugar;
    break;
  case 10:
    tier = (colony.buildings.tobacconistsHouse >= 4)
               ? 3
               : ((colony.buildings.tobacconistsHouse >= 2)
                      ? 2
                      : ((colony.buildings.tobacconistsHouse >= 1) ? 1 : 0));
    rawCargo = Colonize::CargoType::Tobacco;
    break;
  case 11:
    tier = (colony.buildings.weaversHouse >= 4)
               ? 3
               : ((colony.buildings.weaversHouse >= 2)
                      ? 2
                      : ((colony.buildings.weaversHouse >= 1) ? 1 : 0));
    rawCargo = Colonize::CargoType::Cotton;
    break;
  case 12:
    tier = (colony.buildings.furTradersHouse >= 4)
               ? 3
               : ((colony.buildings.furTradersHouse >= 2)
                      ? 2
                      : ((colony.buildings.furTradersHouse >= 1) ? 1 : 0));
    rawCargo = Colonize::CargoType::Furs;
    break;
  case 14:
    tier = (colony.buildings.blacksmithsHouse >= 4)
               ? 3
               : ((colony.buildings.blacksmithsHouse >= 2)
                      ? 2
                      : ((colony.buildings.blacksmithsHouse >= 1) ? 1 : 0));
    rawCargo = Colonize::CargoType::Ore;
    break;
  case 15:
    tier = (colony.buildings.armory >= 4)
               ? 3
               : ((colony.buildings.armory >= 2)
                      ? 2
                      : ((colony.buildings.armory >= 1) ? 1 : 0));
    rawCargo = Colonize::CargoType::Tools;
    break;
  default:
    return 0;
  }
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
  if (colony.stock[horseIdx] < 2) {
    outCapacity = 0;
    return 0;
  }
  outCapacity = (colony.buildings.stables > 0) ? 8 : 4;
  int grossFood = calculateGrossFoodProduction(colony, gameState, gameData);
  int foodSurplus = grossFood - static_cast<int>(colony.population) * 2;
  if (foodSurplus < 2) {
    return 0;
  }
  return std::min(outCapacity, foodSurplus / 2);
}

int Colony::calculateHorseBreeding(int &outCapacity) const {
  return calculateHorseBreeding(_data, _gameState, _gameData, outCapacity);
}

int Colony::getWarehouseCapacity(const Colonize::ColonyData &colony) {
  if (colony.buildings.warehouse == 1) {
    return 200;
  }
  if (colony.buildings.warehouse >= 2) {
    return 300;
  }
  return 100;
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

void Colony::applyBuildingUpgrade(Colonize::BuildingFlags &b,
                                  int buildingIndex) {
  switch (buildingIndex) {
  case 0:
    b.stockade = 1;
    break;
  case 1:
    b.stockade = 3;
    break;
  case 2:
    b.stockade = 7;
    break;
  case 3:
    b.armory = 1;
    break;
  case 4:
    b.armory = 2;
    break;
  case 5:
    b.armory = 3;
    break;
  case 6:
    b.docks = 1;
    break;
  case 7:
    b.docks = 2;
    break;
  case 8:
    b.docks = 3;
    break;
  case 9:
    b.townHall = 1;
    break;
  case 10:
    b.townHall = 2;
    break;
  case 11:
    b.townHall = 3;
    break;
  case 12:
    b.schoolhouse = 1;
    break;
  case 13:
    b.schoolhouse = 2;
    break;
  case 14:
    b.schoolhouse = 3;
    break;
  case 15:
    b.warehouse = 1;
    break;
  case 16:
    b.warehouse = 3;
    break;
  case 17:
    b.stables = 1;
    break;
  case 18:
    b.customHouse = 1;
    break;
  case 19:
    b.printingPress = 1;
    break;
  case 20:
    b.printingPress = 2;
    break;
  case 21:
    b.weaversHouse = 1;
    break;
  case 22:
    b.weaversHouse = 2;
    break;
  case 23:
    b.weaversHouse = 3;
    break;
  case 24:
    b.tobacconistsHouse = 1;
    break;
  case 25:
    b.tobacconistsHouse = 2;
    break;
  case 26:
    b.tobacconistsHouse = 3;
    break;
  case 27:
    b.rumDistillersHouse = 1;
    break;
  case 28:
    b.rumDistillersHouse = 2;
    break;
  case 29:
    b.rumDistillersHouse = 3;
    break;
  case 30:
    b.capitol = 1;
    break;
  case 31:
    b.capitol = 2;
    break;
  case 32:
    b.furTradersHouse = 1;
    break;
  case 33:
    b.furTradersHouse = 2;
    break;
  case 34:
    b.furTradersHouse = 3;
    break;
  case 35:
    b.carpentersShop = 1;
    break;
  case 36:
    b.carpentersShop = 2;
    break;
  case 37:
    b.church = 1;
    break;
  case 38:
    b.church = 2;
    break;
  case 39:
    b.blacksmithsHouse = 1;
    break;
  case 40:
    b.blacksmithsHouse = 2;
    break;
  case 41:
    b.blacksmithsHouse = 3;
    break;
  default:
    break;
  }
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
  if (tx < 0 || tx >= Colonize::MAP_WIDTH || ty < 0 ||
      ty >= Colonize::MAP_HEIGHT)
    return false;

  const uint8_t l0 = gameState.getTile(0, tx, ty).full;
  const bool isWater = (l0 & 0x18) == 0x18;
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
  const bool isWater = (forestBits == 0x18);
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
  if (occupation == 9 && colony.buildings.rumDistillersHouse == 0)
    return false;
  if (occupation == 10 && colony.buildings.tobacconistsHouse == 0)
    return false;
  if (occupation == 11 && colony.buildings.weaversHouse == 0)
    return false;
  if (occupation == 12 && colony.buildings.furTradersHouse == 0)
    return false;
  if (occupation == 13 && colony.buildings.carpentersShop == 0)
    return false;
  if (occupation == 14 && colony.buildings.blacksmithsHouse == 0)
    return false;
  if (occupation == 15 && colony.buildings.armory == 0)
    return false;
  if (occupation == 16 && colony.buildings.church == 0)
    return false;
  if (occupation == 17 && colony.buildings.townHall == 0)
    return false;
  if (occupation == 18 && colony.buildings.schoolhouse == 0)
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
    int churchCap = (colony.buildings.church == 2) ? 3 : 1;
    return count < churchCap;
  }
  return count < 3;
}

int Colony::calculateIndoorWorkerProduction(
    const Colonize::ColonyData &colony, uint8_t occupation,
    uint8_t citizenProfession, const GameState &gameState,
    const Colonize::GameData * /*gameData*/) {
  uint32_t rebels = colony.rebelDividend;
  uint32_t divisor = colony.rebelDivisor;
  int solPct = (divisor > 0) ? static_cast<int>(rebels * 100 / divisor) : 0;
  solPct = std::clamp(solPct, 0, 100);

  if (occupation >= 9 && occupation <= 15) {
    int tier = 0;
    switch (occupation) {
    case 9:
      tier = (colony.buildings.rumDistillersHouse >= 4)
                 ? 3
                 : ((colony.buildings.rumDistillersHouse >= 2)
                        ? 2
                        : ((colony.buildings.rumDistillersHouse >= 1) ? 1 : 0));
      break;
    case 10:
      tier = (colony.buildings.tobacconistsHouse >= 4)
                 ? 3
                 : ((colony.buildings.tobacconistsHouse >= 2)
                        ? 2
                        : ((colony.buildings.tobacconistsHouse >= 1) ? 1 : 0));
      break;
    case 11:
      tier = (colony.buildings.weaversHouse >= 4)
                 ? 3
                 : ((colony.buildings.weaversHouse >= 2)
                        ? 2
                        : ((colony.buildings.weaversHouse >= 1) ? 1 : 0));
      break;
    case 12:
      tier = (colony.buildings.furTradersHouse >= 4)
                 ? 3
                 : ((colony.buildings.furTradersHouse >= 2)
                        ? 2
                        : ((colony.buildings.furTradersHouse >= 1) ? 1 : 0));
      break;
    case 13:
      tier = (colony.buildings.carpentersShop >= 2)
                 ? 2
                 : ((colony.buildings.carpentersShop >= 1) ? 1 : 0);
      break;
    case 14:
      tier = (colony.buildings.blacksmithsHouse >= 4)
                 ? 3
                 : ((colony.buildings.blacksmithsHouse >= 2)
                        ? 2
                        : ((colony.buildings.blacksmithsHouse >= 1) ? 1 : 0));
      break;
    case 15:
      tier = (colony.buildings.armory >= 4)
                 ? 3
                 : ((colony.buildings.armory >= 2)
                        ? 2
                        : ((colony.buildings.armory >= 1) ? 1 : 0));
      break;
    default:
      break;
    }
    if (tier <= 0)
      return 0;
    int base = (tier >= 2) ? 6 : 3;
    if (tier == 3 && occupation != 13) {
      base = 9; // Factory +50%
    }
    bool isSpecialist = (citizenProfession == occupation);
    int output = isSpecialist ? (base * 2) : base;

    if (citizenProfession == 25 || citizenProfession == 26) {
      if (output > 1)
        output -= 1; // Indentured / Criminal penalty
    }

    if (solPct == 100)
      output += 2;
    else if (solPct >= 50)
      output += 1;
    else {
      output -= getToryInefficiencyPenalty(colony.population, solPct,
                                           gameState.getDifficulty());
    }

    return std::max(0, output);
  } else if (occupation == 16) {
    // Preacher
    if (colony.buildings.church == 0)
      return 0;
    int output = 3;
    if (citizenProfession == 16)
      output = 6;
    else if (citizenProfession == 25 || citizenProfession == 26)
      output = 2;
    if (colony.buildings.church == 2)
      output *= 2;
    if (gameState.getFoundingFatherOwner(21) == colony.nation)
      output += (output + 1) / 2;
    if (solPct == 100)
      output += 2;
    else if (solPct >= 50)
      output += 1;
    return std::max(0, output);
  } else if (occupation == 17) {
    // Statesman
    if (colony.buildings.townHall == 0)
      return 0;
    int output = 3;
    if (citizenProfession == 17)
      output = 6;
    else if (citizenProfession == 25 || citizenProfession == 26)
      output = 2;
    if (gameState.getFoundingFatherOwner(15) == colony.nation)
      output += (output + 1) / 2;
    if (solPct == 100)
      output += 2;
    else if (solPct >= 50)
      output += 1;
    return std::max(0, output);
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

  const bool hasAdamSmith =
      (gameState.getFoundingFatherOwner(2) == colony.nation);
  const auto &bList = gameData->getBuildings();

  // Check if coastal
  bool isCoastal = false;
  for (int dy = -1; dy <= 1 && !isCoastal; ++dy) {
    for (int dx = -1; dx <= 1 && !isCoastal; ++dx) {
      if (dx == 0 && dy == 0)
        continue;
      int tx = colony.x + dx;
      int ty = colony.y + dy;
      if (tx >= 0 && tx < Colonize::MAP_WIDTH && ty >= 0 &&
          ty < Colonize::MAP_HEIGHT) {
        uint8_t l0 = gameState.getTile(0, tx, ty).full;
        if ((l0 & 0x18) == 0x18)
          isCoastal = true;
      }
    }
  }

  for (int bIdx = 0; bIdx < static_cast<int>(bList.size()); ++bIdx) {
    const auto &b = bList[bIdx];
    if (colony.population < b.minColonyPop)
      continue;

    bool eligible = false;
    switch (bIdx) {
    case 0:
      eligible = (colony.buildings.stockade == 0);
      break;
    case 1:
      eligible = (colony.buildings.stockade == 1);
      break;
    case 2:
      eligible =
          (colony.buildings.stockade == 2 || colony.buildings.stockade == 3);
      break;
    case 3:
      eligible = (colony.buildings.armory == 0);
      break;
    case 4:
      eligible = (colony.buildings.armory == 1);
      break;
    case 5:
      eligible = (colony.buildings.armory == 2 && hasAdamSmith);
      break;
    case 6:
      eligible = isCoastal && (colony.buildings.docks == 0);
      break;
    case 7:
      eligible = isCoastal && (colony.buildings.docks == 1);
      break;
    case 8:
      eligible = isCoastal && (colony.buildings.docks == 2);
      break;
    case 9:
      eligible = (colony.buildings.townHall == 0);
      break;
    case 10:
      eligible = (colony.buildings.townHall == 1);
      break;
    case 11:
      eligible = (colony.buildings.townHall == 2);
      break;
    case 12:
      eligible = (colony.buildings.schoolhouse == 0);
      break;
    case 13:
      eligible = (colony.buildings.schoolhouse == 1);
      break;
    case 14:
      eligible = (colony.buildings.schoolhouse == 2);
      break;
    case 15:
      eligible = (colony.buildings.warehouse == 0);
      break;
    case 16:
      eligible = (colony.buildings.warehouse == 1);
      break;
    case 17:
      eligible = (colony.buildings.stables == 0);
      break;
    case 18:
      eligible = (colony.buildings.customHouse == 0);
      break;
    case 19:
      eligible = (colony.buildings.printingPress == 0);
      break;
    case 20:
      eligible = (colony.buildings.printingPress == 1);
      break;
    case 21:
      eligible = (colony.buildings.weaversHouse == 0);
      break;
    case 22:
      eligible = (colony.buildings.weaversHouse == 1);
      break;
    case 23:
      eligible = (colony.buildings.weaversHouse == 2 && hasAdamSmith);
      break;
    case 24:
      eligible = (colony.buildings.tobacconistsHouse == 0);
      break;
    case 25:
      eligible = (colony.buildings.tobacconistsHouse == 1);
      break;
    case 26:
      eligible = (colony.buildings.tobacconistsHouse == 2 && hasAdamSmith);
      break;
    case 27:
      eligible = (colony.buildings.rumDistillersHouse == 0);
      break;
    case 28:
      eligible = (colony.buildings.rumDistillersHouse == 1);
      break;
    case 29:
      eligible = (colony.buildings.rumDistillersHouse == 2 && hasAdamSmith);
      break;
    case 30:
      eligible = (colony.buildings.capitol == 0);
      break;
    case 31:
      eligible = (colony.buildings.capitol == 1);
      break;
    case 32:
      eligible = (colony.buildings.furTradersHouse == 0);
      break;
    case 33:
      eligible = (colony.buildings.furTradersHouse == 1);
      break;
    case 34:
      eligible = (colony.buildings.furTradersHouse == 2 && hasAdamSmith);
      break;
    case 35:
      eligible = (colony.buildings.carpentersShop == 0);
      break;
    case 36:
      eligible = (colony.buildings.carpentersShop == 1);
      break;
    case 37:
      eligible = (colony.buildings.church == 0);
      break;
    case 38:
      eligible = (colony.buildings.church == 1);
      break;
    case 39:
      eligible = (colony.buildings.blacksmithsHouse == 0);
      break;
    case 40:
      eligible = (colony.buildings.blacksmithsHouse == 1);
      break;
    case 41:
      eligible = (colony.buildings.blacksmithsHouse == 2 && hasAdamSmith);
      break;
    default:
      break;
    }
    if (eligible)
      projects.push_back(bIdx);
  }

  // Units: 42=Wagon Train, 43=Artillery, 44=Caravel, 45=Merchantman,
  // 46=Galleon, 47=Privateer, 48=Frigate
  projects.push_back(42); // Wagon Train
  if (colony.buildings.armory >= 1)
    projects.push_back(43); // Artillery
  if (isCoastal && colony.buildings.docks >= 1)
    projects.push_back(44); // Caravel
  if (isCoastal && colony.buildings.docks >= 2) {
    projects.push_back(45); // Merchantman
    projects.push_back(47); // Privateer
  }
  if (isCoastal && colony.buildings.docks >= 3) {
    projects.push_back(46); // Galleon
    projects.push_back(48); // Frigate
  }

  return projects;
}

bool Colony::hasBuilding(const Colonize::BuildingFlags &b, int buildingIndex) {
  switch (buildingIndex) {
  case 0:
    return (b.stockade & 1) != 0 || b.stockade >= 1;
  case 1:
    return (b.stockade & 2) != 0 || b.stockade == 2 || b.stockade == 3;
  case 2:
    return (b.stockade & 4) != 0 || b.stockade >= 4 || b.stockade == 7;
  case 3:
    return b.armory >= 1;
  case 4:
    return b.armory >= 2;
  case 5:
    return b.armory >= 3;
  case 6:
    return b.docks >= 1;
  case 7:
    return b.docks >= 2;
  case 8:
    return b.docks >= 3;
  case 9:
    return b.townHall >= 1;
  case 10:
    return b.townHall >= 2;
  case 11:
    return b.townHall >= 3;
  case 12:
    return b.schoolhouse >= 1;
  case 13:
    return b.schoolhouse >= 2;
  case 14:
    return b.schoolhouse >= 3;
  case 15:
    return b.warehouse >= 1;
  case 16:
    return b.warehouse >= 2;
  case 17:
    return b.stables >= 1;
  case 18:
    return b.customHouse >= 1;
  case 19:
    return b.printingPress >= 1;
  case 20:
    return b.printingPress >= 2;
  case 21:
    return b.weaversHouse >= 1;
  case 22:
    return b.weaversHouse >= 2;
  case 23:
    return b.weaversHouse >= 3;
  case 24:
    return b.tobacconistsHouse >= 1;
  case 25:
    return b.tobacconistsHouse >= 2;
  case 26:
    return b.tobacconistsHouse >= 3;
  case 27:
    return b.rumDistillersHouse >= 1;
  case 28:
    return b.rumDistillersHouse >= 2;
  case 29:
    return b.rumDistillersHouse >= 3;
  case 30:
    return b.capitol >= 1;
  case 31:
    return b.capitol >= 2;
  case 32:
    return b.furTradersHouse >= 1;
  case 33:
    return b.furTradersHouse >= 2;
  case 34:
    return b.furTradersHouse >= 3;
  case 35:
    return b.carpentersShop >= 1;
  case 36:
    return b.carpentersShop >= 2;
  case 37:
    return b.church >= 1;
  case 38:
    return b.church >= 2;
  case 39:
    return b.blacksmithsHouse >= 1;
  case 40:
    return b.blacksmithsHouse >= 2;
  case 41:
    return b.blacksmithsHouse >= 3;
  default:
    return false;
  }
}

int Colony::getProjectCost(int projectIdx, const Colonize::GameData *gameData) {
  if (projectIdx >= 0 && projectIdx < 42 && gameData &&
      projectIdx < static_cast<int>(gameData->getBuildings().size())) {
    return gameData->getBuildings()[projectIdx].cost;
  }
  switch (projectIdx) {
  case 42:
    return 40; // Wagon Train
  case 43:
    return 120; // Artillery
  case 44:
    return 128; // Caravel
  case 45:
    return 192; // Merchantman
  case 46:
    return 320; // Galleon
  case 47:
    return 256; // Privateer
  case 48:
    return 512; // Frigate
  default:
    return 0;
  }
}

int Colony::getProjectToolsRequired(int projectIdx,
                                    const Colonize::GameData *gameData) {
  if (projectIdx >= 0 && projectIdx < 42 && gameData &&
      projectIdx < static_cast<int>(gameData->getBuildings().size())) {
    return gameData->getBuildings()[projectIdx].toolsRequired;
  }
  switch (projectIdx) {
  case 42:
    return 0; // Wagon Train
  case 43:
    return 40; // Artillery
  case 44:
    return 40; // Caravel
  case 45:
    return 80; // Merchantman
  case 46:
    return 100; // Galleon
  case 47:
    return 120; // Privateer
  case 48:
    return 200; // Frigate
  default:
    return 0;
  }
}

std::string Colony::getProjectName(int projectIdx,
                                   const Colonize::GameData *gameData) {
  if (projectIdx >= 0 && projectIdx < 42 && gameData &&
      projectIdx < static_cast<int>(gameData->getBuildings().size())) {
    return gameData->getBuildings()[projectIdx].name;
  }
  switch (projectIdx) {
  case 42:
    return "Wagon Train";
  case 43:
    return "Artillery";
  case 44:
    return "Caravel";
  case 45:
    return "Merchantman";
  case 46:
    return "Galleon";
  case 47:
    return "Privateer";
  case 48:
    return "Frigate";
  default:
    return "Nothing";
  }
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

  int toolPrice = 3;
  if (gameState) {
    int ep =
        gameState->getEuroPrice(static_cast<Colonize::Nation>(colony.nation),
                                Colonize::CargoType::Tools);
    if (ep > 0) {
      toolPrice = ep;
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

static void removeCitizenFromColonyInternal(Colonize::ColonyData &colony, int citizenIdx) {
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
}

bool Colony::canArmSoldier(const Colonize::ColonyData &colony, int citizenIdx) {
  if (citizenIdx < 0 || citizenIdx >= colony.population)
    return false;
  if (colony.stock[static_cast<int>(Colonize::CargoType::Muskets)] < 50)
    return false;
  if (colony.buildings.stockade > 0 && colony.population <= 3)
    return false;
  if (colony.population <= 1)
    return false;
  return true;
}

bool Colony::armSoldier(Colonize::ColonyData &colony, GameState &gameState,
                        int citizenIdx) {
  if (citizenIdx < 0 || citizenIdx >= colony.population)
    return false;
  if (colony.stock[static_cast<int>(Colonize::CargoType::Muskets)] < 50)
    return false;

  colony.stock[static_cast<int>(Colonize::CargoType::Muskets)] -= 50;

  Colonize::UnitData unit{};
  unit.x = colony.x;
  unit.y = colony.y;
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
  unit.owner = colony.nation;
  unit.moves = 1;
  unit.order = 0;
  unit.profession = colony.profession[citizenIdx];
  unit.transportChain.nextUnitIdx = -1;
  unit.transportChain.prevUnitIdx = -1;

  int newIdx = gameState.addUnit(unit);
  gameState.setActiveUnitIndex(newIdx);

  removeCitizenFromColonyInternal(colony, citizenIdx);
  return true;
}

bool Colony::canEquipScout(const Colonize::ColonyData &colony, int citizenIdx) {
  if (citizenIdx < 0 || citizenIdx >= colony.population)
    return false;
  if (colony.stock[static_cast<int>(Colonize::CargoType::Horses)] < 50)
    return false;
  if (colony.buildings.stockade > 0 && colony.population <= 3)
    return false;
  if (colony.population <= 1)
    return false;
  return true;
}

bool Colony::equipScout(Colonize::ColonyData &colony, GameState &gameState,
                        int citizenIdx) {
  if (citizenIdx < 0 || citizenIdx >= colony.population)
    return false;
  if (colony.stock[static_cast<int>(Colonize::CargoType::Horses)] < 50)
    return false;

  colony.stock[static_cast<int>(Colonize::CargoType::Horses)] -= 50;

  Colonize::UnitData unit{};
  unit.x = colony.x;
  unit.y = colony.y;
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Scout);
  unit.owner = colony.nation;
  unit.moves = 1;
  unit.order = 0;
  unit.profession = colony.profession[citizenIdx];
  unit.transportChain.nextUnitIdx = -1;
  unit.transportChain.prevUnitIdx = -1;

  int newIdx = gameState.addUnit(unit);
  gameState.setActiveUnitIndex(newIdx);

  removeCitizenFromColonyInternal(colony, citizenIdx);
  return true;
}

bool Colony::canArmDragoon(const Colonize::ColonyData &colony, int citizenIdx) {
  if (citizenIdx < 0 || citizenIdx >= colony.population)
    return false;
  if (colony.stock[static_cast<int>(Colonize::CargoType::Muskets)] < 50 ||
      colony.stock[static_cast<int>(Colonize::CargoType::Horses)] < 50)
    return false;
  if (colony.buildings.stockade > 0 && colony.population <= 3)
    return false;
  if (colony.population <= 1)
    return false;
  return true;
}

bool Colony::armDragoon(Colonize::ColonyData &colony, GameState &gameState,
                        int citizenIdx) {
  if (citizenIdx < 0 || citizenIdx >= colony.population)
    return false;
  if (colony.stock[static_cast<int>(Colonize::CargoType::Muskets)] < 50 ||
      colony.stock[static_cast<int>(Colonize::CargoType::Horses)] < 50)
    return false;

  colony.stock[static_cast<int>(Colonize::CargoType::Muskets)] -= 50;
  colony.stock[static_cast<int>(Colonize::CargoType::Horses)] -= 50;

  Colonize::UnitData unit{};
  unit.x = colony.x;
  unit.y = colony.y;
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
  unit.owner = colony.nation;
  unit.moves = 1;
  unit.order = 0;
  unit.profession = colony.profession[citizenIdx];
  unit.transportChain.nextUnitIdx = -1;
  unit.transportChain.prevUnitIdx = -1;

  int newIdx = gameState.addUnit(unit);
  gameState.setActiveUnitIndex(newIdx);

  removeCitizenFromColonyInternal(colony, citizenIdx);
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
                             int /*toolAmount*/) {
  if (citizenIdx < 0 || citizenIdx >= colony.population)
    return false;
  if (colony.stock[static_cast<int>(Colonize::CargoType::Tools)] < 20)
    return false;
  if (colony.buildings.stockade > 0 && colony.population <= 3)
    return false;
  if (colony.population <= 1)
    return false;
  return true;
}

bool Colony::equipPioneer(Colonize::ColonyData &colony, GameState &gameState,
                          int citizenIdx, int toolAmount) {
  if (citizenIdx < 0 || citizenIdx >= colony.population)
    return false;
  int stock = colony.stock[static_cast<int>(Colonize::CargoType::Tools)];
  if (stock < 20)
    return false;
  int toolsUsed = std::min(toolAmount, static_cast<int>(stock));
  toolsUsed = std::min(100, (toolsUsed / 20) * 20);
  if (toolsUsed < 20)
    return false;

  colony.stock[static_cast<int>(Colonize::CargoType::Tools)] -=
      static_cast<int16_t>(toolsUsed);

  Colonize::UnitData unit{};
  unit.x = colony.x;
  unit.y = colony.y;
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
  unit.owner = colony.nation;
  unit.moves = 1;
  unit.order = 0;
  unit.profession = colony.profession[citizenIdx];
  unit.transportChain.nextUnitIdx = -1;
  unit.transportChain.prevUnitIdx = -1;

  int newIdx = gameState.addUnit(unit);
  gameState.setActiveUnitIndex(newIdx);

  removeCitizenFromColonyInternal(colony, citizenIdx);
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
  // Artillery, Wagons, and Ships cannot work as colonists in a colony
  if (u.type == static_cast<uint8_t>(Colonize::UnitType::Artillery) ||
      u.type == static_cast<uint8_t>(Colonize::UnitType::WagonTrain) ||
      u.type == static_cast<uint8_t>(Colonize::UnitType::Caravel) ||
      u.type == static_cast<uint8_t>(Colonize::UnitType::Merchantman) ||
      u.type == static_cast<uint8_t>(Colonize::UnitType::Galleon) ||
      u.type == static_cast<uint8_t>(Colonize::UnitType::Privateer) ||
      u.type == static_cast<uint8_t>(Colonize::UnitType::Frigate) ||
      u.type == static_cast<uint8_t>(Colonize::UnitType::ManOWar) ||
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
  if (u->type == static_cast<uint8_t>(Colonize::UnitType::Dragoon) ||
      u->type == static_cast<uint8_t>(Colonize::UnitType::ContinentalCavalry) ||
      u->type == static_cast<uint8_t>(Colonize::UnitType::ToryCavalry)) {
    colony.stock[static_cast<int>(Colonize::CargoType::Muskets)] += 50;
    colony.stock[static_cast<int>(Colonize::CargoType::Horses)] += 50;
  } else if (u->type == static_cast<uint8_t>(Colonize::UnitType::Soldier) ||
             u->type ==
                 static_cast<uint8_t>(Colonize::UnitType::ContinentalArmy) ||
             u->type == static_cast<uint8_t>(Colonize::UnitType::ToryRegular)) {
    colony.stock[static_cast<int>(Colonize::CargoType::Muskets)] += 50;
  } else if (u->type == static_cast<uint8_t>(Colonize::UnitType::Pioneer)) {
    colony.stock[static_cast<int>(Colonize::CargoType::Tools)] += 100;
  } else if (u->type == static_cast<uint8_t>(Colonize::UnitType::Scout)) {
    colony.stock[static_cast<int>(Colonize::CargoType::Horses)] += 50;
  }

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

  u->type = 0xFF;
  return newIdx;
}

bool Colony::canDisarmUnit(const Colonize::ColonyData &/*colony*/, int unitIdx,
                           const GameState &gameState) {
  if (unitIdx < 0 || unitIdx >= static_cast<int>(gameState.getUnits().size()))
    return false;
  const auto &u = gameState.getUnits()[unitIdx];
  return (u.type == static_cast<uint8_t>(Colonize::UnitType::Soldier) ||
          u.type == static_cast<uint8_t>(Colonize::UnitType::Dragoon) ||
          u.type == static_cast<uint8_t>(Colonize::UnitType::Pioneer) ||
          u.type == static_cast<uint8_t>(Colonize::UnitType::Scout) ||
          u.type == static_cast<uint8_t>(Colonize::UnitType::ContinentalArmy) ||
          u.type == static_cast<uint8_t>(Colonize::UnitType::ContinentalCavalry) ||
          u.type == static_cast<uint8_t>(Colonize::UnitType::ToryRegular) ||
          u.type == static_cast<uint8_t>(Colonize::UnitType::ToryCavalry));
}

bool Colony::disarmUnit(Colonize::ColonyData &colony, GameState &gameState,
                        int unitIdx) {
  if (unitIdx < 0 || unitIdx >= static_cast<int>(gameState.getUnits().size()))
    return false;
  auto *u = gameState.getUnit(unitIdx);
  if (!u)
    return false;

  auto t = static_cast<Colonize::UnitType>(u->type);
  if (t == Colonize::UnitType::Dragoon ||
      t == Colonize::UnitType::ContinentalCavalry ||
      t == Colonize::UnitType::ToryCavalry) {
    colony.stock[static_cast<int>(Colonize::CargoType::Muskets)] += 50;
    colony.stock[static_cast<int>(Colonize::CargoType::Horses)] += 50;
  } else if (t == Colonize::UnitType::Soldier ||
             t == Colonize::UnitType::ContinentalArmy ||
             t == Colonize::UnitType::ToryRegular) {
    colony.stock[static_cast<int>(Colonize::CargoType::Muskets)] += 50;
  } else if (t == Colonize::UnitType::Pioneer) {
    colony.stock[static_cast<int>(Colonize::CargoType::Tools)] += 100;
  } else if (t == Colonize::UnitType::Scout) {
    colony.stock[static_cast<int>(Colonize::CargoType::Horses)] += 50;
  } else {
    return false;
  }

  u->type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
  u->moves = 1;
  u->order = 0;
  gameState.setActiveUnitIndex(unitIdx);
  return true;
}

int Colony::getCarrierCargoCapacity(const Colonize::UnitData &unit,
                                    const Colonize::GameData *gameData) {
  if (gameData) {
    const auto *info = gameData->getUnitByIndex(unit.type);
    if (info && info->cargo > 0) {
      return info->cargo;
    }
  }
  switch (static_cast<Colonize::UnitType>(unit.type)) {
  case Colonize::UnitType::WagonTrain:
    return 2;
  case Colonize::UnitType::Caravel:
    return 2;
  case Colonize::UnitType::Merchantman:
    return 4;
  case Colonize::UnitType::Galleon:
    return 6;
  case Colonize::UnitType::Privateer:
    return 2;
  case Colonize::UnitType::Frigate:
    return 4;
  case Colonize::UnitType::ManOWar:
    return 6;
  default:
    return 0;
  }
}

bool Colony::isCarrierUnit(const Colonize::UnitData &unit,
                           const Colonize::GameData *gameData) {
  return getCarrierCargoCapacity(unit, gameData) > 0;
}

bool Colony::transferCargoToCarrier(Colonize::ColonyData &colony,
                                    GameState &gameState, int cargoBin,
                                    int carrierUnitIndex, int targetSlot,
                                    const Colonize::GameData *gameData) {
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

  int commodityHolds = 0;
  for (int s = 0; s < capacity; ++s) {
    if (carrier->cargoHold[s] > 0) {
      commodityHolds++;
    }
  }

  auto updateHoldsOccupied = [&]() {
    int ch = 0;
    for (int s = 0; s < 6; ++s) {
      if (carrier->cargoHold[s] > 0)
        ch++;
    }
    carrier->holdsOccupied =
        static_cast<uint8_t>(std::min(6, passengerHolds + ch));
  };

  // 1. If a specific target slot was requested (e.g. dropped on a specific hold
  // bay)
  if (targetSlot >= 0 && targetSlot < capacity) {
    if (carrier->cargoHold[targetSlot] > 0 &&
        carrier->getCargoItem(targetSlot) == cargoBin &&
        carrier->cargoHold[targetSlot] < 100) {
      int space = 100 - carrier->cargoHold[targetSlot];
      int moveAmt = std::min(availableStock, space);
      if (moveAmt >= 1) {
        carrier->cargoHold[targetSlot] += static_cast<uint8_t>(moveAmt);
        colony.stock[cargoBin] -= static_cast<uint16_t>(moveAmt);
        updateHoldsOccupied();
        return true;
      }
    } else if (carrier->cargoHold[targetSlot] == 0) {
      if (passengerHolds + commodityHolds < capacity) {
        int moveAmt = std::min(100, availableStock);
        if (moveAmt >= 1) {
          carrier->setCargoItem(targetSlot, static_cast<uint8_t>(cargoBin));
          carrier->cargoHold[targetSlot] = static_cast<uint8_t>(moveAmt);
          colony.stock[cargoBin] -= static_cast<uint16_t>(moveAmt);
          updateHoldsOccupied();
          return true;
        }
      }
    }
  }

  // 2. Check if carrier already has a partial hold of the SAME cargo type
  for (int s = 0; s < capacity; ++s) {
    if (carrier->cargoHold[s] > 0 && carrier->getCargoItem(s) == cargoBin &&
        carrier->cargoHold[s] < 100) {
      int space = 100 - carrier->cargoHold[s];
      int moveAmt = std::min(availableStock, space);
      if (moveAmt >= 1) {
        carrier->cargoHold[s] += static_cast<uint8_t>(moveAmt);
        colony.stock[cargoBin] -= static_cast<uint16_t>(moveAmt);
        updateHoldsOccupied();
        return true;
      }
    }
  }

  // 3. Otherwise, if total holds used < capacity, allocate a new empty hold
  if (passengerHolds + commodityHolds < capacity) {
    for (int s = 0; s < capacity; ++s) {
      if (carrier->cargoHold[s] == 0) {
        int moveAmt = std::min(100, availableStock);
        if (moveAmt >= 1) {
          carrier->setCargoItem(s, static_cast<uint8_t>(cargoBin));
          carrier->cargoHold[s] = static_cast<uint8_t>(moveAmt);
          colony.stock[cargoBin] -= static_cast<uint16_t>(moveAmt);
          updateHoldsOccupied();
          return true;
        }
      }
    }
  }

  return false;
}

bool Colony::unloadCargoFromCarrier(Colonize::ColonyData &colony,
                                    GameState &gameState, int carrierUnitIndex,
                                    int slot,
                                    const Colonize::GameData *gameData) {
  if (carrierUnitIndex < 0 ||
      carrierUnitIndex >= static_cast<int>(gameState.getUnits().size())) {
    return false;
  }
  auto *carrier = gameState.getUnit(carrierUnitIndex);
  if (!carrier || carrier->type == 0xFF)
    return false;
  if (slot < 0 || slot >= 6)
    return false;
  if (slot >= carrier->holdsOccupied || carrier->cargoHold[slot] == 0)
    return false;

  uint8_t item = carrier->getCargoItem(slot);
  uint8_t amt = carrier->cargoHold[slot];
  if (item < 16) {
    colony.stock[item] += amt;
  }
  carrier->cargoHold[slot] = 0;
  carrier->setCargoItem(slot, 0);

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
  int commodityHolds = 0;
  for (int s = 0; s < 6; ++s) {
    if (carrier->cargoHold[s] > 0)
      commodityHolds++;
  }
  carrier->holdsOccupied =
      static_cast<uint8_t>(std::min(6, passengerHolds + commodityHolds));
  return true;
}

int Colony::getSchoolCapacity(const Colonize::ColonyData &colony) {
  if (colony.buildings.schoolhouse == 3)
    return 3;
  if (colony.buildings.schoolhouse == 2)
    return 2;
  if (colony.buildings.schoolhouse == 1)
    return 1;
  return 0;
}

Colony::SchoolSlot Colony::getSchoolSlot(const Colonize::ColonyData &colony,
                                         int slotIndex) {
  SchoolSlot s;
  if (slotIndex >= 0 && slotIndex < 3) {
    s.teacherIdx = colony.unk8[slotIndex * 4 + 0];
    s.studentIdx = colony.unk8[slotIndex * 4 + 1];
    s.turnsWorked = colony.unk8[slotIndex * 4 + 2];
    s.turnsRequired = colony.unk8[slotIndex * 4 + 3];
  }
  return s;
}

void Colony::setSchoolSlot(Colonize::ColonyData &colony, int slotIndex,
                           const SchoolSlot &slot) {
  if (slotIndex >= 0 && slotIndex < 3) {
    colony.unk8[slotIndex * 4 + 0] = slot.teacherIdx;
    colony.unk8[slotIndex * 4 + 1] = slot.studentIdx;
    colony.unk8[slotIndex * 4 + 2] = slot.turnsWorked;
    colony.unk8[slotIndex * 4 + 3] = slot.turnsRequired;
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
    const bool isWater = (forestBits == 0x18);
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

bool Colony::canRemoveColonistToBarrier(const Colonize::ColonyData &colony) {
  if (colony.buildings.stockade > 0 && colony.population <= 3) {
    return false;
  }
  return true;
}

bool Colony::removeColonistToMap(Colonize::ColonyData &colony,
                                 GameState &gameState, int citizenIdx) {
  if (citizenIdx < 0 || citizenIdx >= colony.population)
    return false;
  if (colony.buildings.stockade > 0 && colony.population <= 3)
    return false;
  if (colony.population <= 1)
    return false;

  Colonize::UnitData unit{};
  unit.x = colony.x;
  unit.y = colony.y;
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
  unit.owner = colony.nation;
  unit.moves = 1;
  unit.order = 0;
  unit.profession = colony.profession[citizenIdx];
  unit.transportChain.nextUnitIdx = -1;
  unit.transportChain.prevUnitIdx = -1;
  int newUnitIdx = gameState.addUnit(unit);
  gameState.setActiveUnitIndex(newUnitIdx);

  removeCitizenFromColonyInternal(colony, citizenIdx);
  return true;
}

bool Colony::abandonColony(int colonyIndex, GameState &gameState,
                           int citizenIdx) {
  if (colonyIndex < 0 ||
      colonyIndex >= static_cast<int>(gameState.getColonies().size())) {
    return false;
  }
  const auto &col = gameState.getColonies()[colonyIndex];
  if (col.buildings.stockade > 0) {
    return false;
  }

  // Spawn colonist unit
  Colonize::UnitData unit{};
  unit.x = col.x;
  unit.y = col.y;
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
  unit.owner = col.nation;
  unit.moves = 1;
  unit.order = 0;
  unit.profession = (citizenIdx >= 0 && citizenIdx < col.population)
                        ? col.profession[citizenIdx]
                        : col.profession[0];
  unit.transportChain.nextUnitIdx = -1;
  unit.transportChain.prevUnitIdx = -1;
  int newUnitIdx = gameState.addUnit(unit);
  gameState.setActiveUnitIndex(newUnitIdx);

  // Clear Indian / nation land claim on tile layer 2
  auto t2 = gameState.getTile(2, col.x, col.y);
  t2.full = (t2.full & 0x0F);
  gameState.setTile(2, col.x, col.y, t2);

  // Remove colony
  gameState.removeColony(colonyIndex);
  return true;
}

} // namespace Viceroy
