#include "models/Colony.h"
#include "game/GameState.h"
#include <algorithm>

namespace Viceroy {

static const int kSurroundingTileOffsets[8][2] = {
    { 0, -1}, // 0: North
    { 1, -1}, // 1: NorthEast
    { 1,  0}, // 2: East
    { 1,  1}, // 3: SouthEast
    { 0,  1}, // 4: South
    {-1,  1}, // 5: SouthWest
    {-1,  0}, // 6: West
    {-1, -1}  // 7: NorthWest
};

Colony::Colony(Colonize::ColonyData& data, const GameState& gameState, const Colonize::GameData* gameData)
    : _data(data)
    , _gameState(gameState)
    , _gameData(gameData)
{
}

int Colony::getTileIndexFromOffset(int dx, int dy) {
    for (int i = 0; i < 8; ++i) {
        if (kSurroundingTileOffsets[i][0] == dx && kSurroundingTileOffsets[i][1] == dy) {
            return i;
        }
    }
    return -1;
}

void Colony::getOffsetFromTileIndex(int index, int& outDx, int& outDy) {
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

static const Colonize::TerrainType* getTerrainAtTile(int tileX, int tileY, const GameState& gameState, const Colonize::GameData* gameData) {
    if (!gameData) return nullptr;
    if (tileX < 0 || tileX >= Colonize::MAP_WIDTH || tileY < 0 || tileY >= Colonize::MAP_HEIGHT) {
        return nullptr;
    }
    if (tileY == 0 || tileY == Colonize::MAP_HEIGHT - 1) {
        if (!gameData->getOtherTerrain().empty()) {
            return &gameData->getOtherTerrain()[0]; // Arctic
        }
        return nullptr;
    }

    const uint8_t l0 = gameState.getTile(0, tileX, tileY).full;
    const bool isWater = (l0 & 0x10) != 0 && (l0 & 0x08) != 0;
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

    const bool isHill = (l0 & 0x20) != 0 && (l0 & 0x80) == 0;
    if (isHill && gameData->getOtherTerrain().size() > 4) {
        return &gameData->getOtherTerrain()[4]; // Hills
    }

    const int baseType = (l0 & 0x07);
    const bool isForest = (l0 & 0x08) != 0 && (l0 & 0x10) == 0;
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

static Colonize::CargoType getCargoForJob(uint8_t job) {
    switch (job) {
        case 0: return Colonize::CargoType::Food;    // Farmer
        case 1: return Colonize::CargoType::Sugar;   // Sugar Planter
        case 2: return Colonize::CargoType::Tobacco; // Tobacco Planter
        case 3: return Colonize::CargoType::Cotton;  // Cotton Planter
        case 4: return Colonize::CargoType::Furs;    // Fur Trapper
        case 5: return Colonize::CargoType::Lumber;  // Lumberjack
        case 6: return Colonize::CargoType::Ore;     // Ore Miner
        case 7: return Colonize::CargoType::Silver;  // Silver Miner
        case 8: return Colonize::CargoType::Food;    // Fisherman
        default: return Colonize::CargoType::Food;
    }
}

static size_t getSpriteIndexForCargo(Colonize::CargoType cargo) {
    // In ICONS.SS, the 16 cargo commodity sprites run from index 22 (Food) to 37 (Muskets)
    int c = static_cast<int>(cargo);
    if (c >= 0 && c < 16) {
        return 22 + c;
    }
    return 22;
}

TileYield Colony::calculateWorkedTileYield(const Colonize::ColonyData& colony, int offsetIdx,
                                          const GameState& gameState, const Colonize::GameData* gameData) {
    if (offsetIdx < 0 || offsetIdx >= 8) {
        return {0, Colonize::CargoType::Food, 22};
    }
    int citizenIdx = colony.tiles[offsetIdx];
    if (citizenIdx < 0 || citizenIdx >= 32) {
        return {0, Colonize::CargoType::Food, 22};
    }

    uint8_t job = colony.occupation[citizenIdx];
    if (job > 8) {
        // Not an outdoor gathering profession
        return {0, Colonize::CargoType::Food, 22};
    }

    Colonize::CargoType cargo = getCargoForJob(job);
    size_t spriteIdx = getSpriteIndexForCargo(cargo);

    int dx = 0, dy = 0;
    getOffsetFromTileIndex(offsetIdx, dx, dy);
    int tx = colony.x + dx;
    int ty = colony.y + dy;
    if (tx < 0 || tx >= Colonize::MAP_WIDTH || ty < 0 || ty >= Colonize::MAP_HEIGHT) {
        return {0, cargo, spriteIdx};
    }

    const Colonize::TerrainType* terrain = getTerrainAtTile(tx, ty, gameState, gameData);
    int baseYield = 0;
    if (terrain) {
        switch (job) {
            case 0: baseYield = terrain->yield.farmer; break;
            case 1: baseYield = terrain->yield.sugarPlanter; break;
            case 2: baseYield = terrain->yield.tobaccoPlanter; break;
            case 3: baseYield = terrain->yield.cottonPlanter; break;
            case 4: baseYield = terrain->yield.furTrapper; break;
            case 5: baseYield = terrain->yield.lumberjack; break;
            case 6: baseYield = terrain->yield.oreMiner; break;
            case 7: baseYield = terrain->yield.silverMiner; break;
            case 8: baseYield = terrain->yield.fisherman; break;
            default: break;
        }
    }

    const uint8_t l0 = gameState.getTile(0, tx, ty).full;
    const uint8_t l1 = gameState.getTile(1, tx, ty).full;
    const bool isWater = (l0 & 0x10) != 0 && (l0 & 0x08) != 0;
    const bool isMountain = (l0 & 0xA0) == 0xA0;
    const bool isHill = (l0 & 0x20) != 0 && (l0 & 0x80) == 0;
    const bool isForest = (l0 & 0x08) != 0 && (l0 & 0x10) == 0;
    const int baseType = (l0 & 0x07);

    // Natural features & improvements
    int improvementBonus = 0;
    if (!isWater) {
        const bool isMajorRiver = (l0 & 0xC0) == 0xC0;
        const bool isRiver = (l0 & 0x40) != 0 && !isMajorRiver;
        const bool hasRoad = (l1 & 0x18) != 0;
        const bool hasImprovement = (l1 & 0x40) != 0;
        const bool isMined = hasImprovement && (isMountain || isHill);
        const bool isPlowed = hasImprovement && !isForest && !isMountain && !isHill;

        // Rivers provide bonus to Food and cash crops
        if (job == 0 || job == 1 || job == 2 || job == 3) {
            if (isMajorRiver) improvementBonus += 2;
            else if (isRiver) improvementBonus += 1;
        }

        // Plowed fields provide +1 to Food and cash crops
        if (isPlowed && (job == 0 || job == 1 || job == 2 || job == 3)) {
            improvementBonus += 1;
        }

        // Mines on Mountains / Hills
        if (isMined) {
            if (job == 7 && isMountain) improvementBonus += 1; // +1 silver
            else if (job == 6) improvementBonus += 2;          // +2 ore
        }

        // Roads add +1 to Lumberjack, Ore Miner
        if (hasRoad && (job == 5 || job == 6)) {
            improvementBonus += 1;
        }
    }

    // Specialist multiplier & colonist skill
    uint8_t prof = colony.profession[citizenIdx];
    int effectiveBase = baseYield + improvementBonus;
    int multipliedYield = effectiveBase;

    if (prof == job) {
        // Expert specialist (Farmer, Planters, Miner, Fisherman, etc.) doubles base yield
        multipliedYield = effectiveBase * 2;
    } else if (prof == 25 || prof == 26) {
        // Indentured Servant (25) or Petty Criminal (26): -1 penalty (minimum 1)
        if (multipliedYield > 1) {
            multipliedYield -= 1;
        }
    } else if (prof == 27) {
        // Indian Convert (27): +1 to farming/gathering
        if (job <= 4 && effectiveBase > 0) {
            multipliedYield += 1;
        }
    }

    // Prime Resource bonus
    int resourceBonus = 0;
    uint8_t offsetByte = gameState.getTail().unknown[0x264];
    if (offsetByte == 0) {
        offsetByte = gameState.getTail().unknown[0x6C];
    }
    const int prime = (offsetByte != 0) ? (offsetByte & 0x0F) : 8;
    const bool isDepleted = (l1 & 0x04) != 0;

    static const int primePatterns[4][8] = {
        {0, 10, 17, 27, 34, 40, 51, 57},
        {4, 14, 21, 31, 38, 44, 55, 61},
        {2, 8, 19, 25, 32, 42, 49, 59},
        {6, 12, 23, 29, 36, 46, 53, 63}
    };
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
                case 0: resIdx = 9; targetJob = 4; secJob = 0; break; // Game (Fur Trapper & Farmer)
                case 1: resIdx = 1; targetJob = 0; break;             // Oasis (Farmer)
                case 2: resIdx = 8; targetJob = 4; break;             // Beaver (Fur Trapper)
                case 3: resIdx = 9; targetJob = 4; secJob = 0; break; // Game
                case 4: resIdx = 10; targetJob = 5; break;            // Prime Timber (Lumberjack)
                case 5: resIdx = 11; targetJob = 5; break;            // Prime Timber (Lumberjack)
                case 6: resIdx = 6; targetJob = 6; break;             // Minerals (Ore Miner)
                case 7: resIdx = 6; targetJob = 6; break;             // Minerals (Ore Miner)
                default: break;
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
                    resIdx = 7; targetJob = 8; // Fishery (Fisherman)
                }
            } else if (isMountain) {
                resIdx = isDepleted ? 0 : 12; targetJob = 7; // Silver Deposit / Depleted Mine (Silver Miner)
            } else if (isHill) {
                if (!isDepleted) {
                    resIdx = 13; targetJob = 6; // Ore Deposit (Ore Miner)
                }
            } else if (!isDepleted) {
                switch (baseType) {
                    case 0: resIdx = 6; targetJob = 6; break; // Minerals (Ore Miner)
                    case 1: resIdx = 1; targetJob = 0; break; // Oasis (Farmer)
                    case 2: resIdx = 2; targetJob = 0; break; // Wheat (Farmer)
                    case 3: resIdx = 3; targetJob = 3; break; // Prime Cotton (Cotton Planter)
                    case 4: resIdx = 4; targetJob = 2; break; // Prime Tobacco (Tobacco Planter)
                    case 5: resIdx = 5; targetJob = 1; break; // Prime Sugar (Sugar Planter)
                    case 6: resIdx = 6; targetJob = 6; break; // Minerals (Ore Miner)
                    case 7: resIdx = 6; targetJob = 6; break; // Minerals (Ore Miner)
                    default: break;
                }
            }
        }
    }

    if (resIdx >= 0 && (job == targetJob || (secJob >= 0 && job == secJob))) {
        if (gameData && resIdx < static_cast<int>(gameData->getResources().size())) {
            int bVal = gameData->getResources()[resIdx].bonusValue;
            if (resIdx == 12) {
                // Silver Deposit: +2 silver bonus (total 3 for free colonist)
                resourceBonus = 2;
            } else if (resIdx == 0) {
                // Depleted Mine: +1 silver bonus
                resourceBonus = 1;
            } else if (bVal > baseYield) {
                resourceBonus = bVal - baseYield;
            } else {
                resourceBonus = bVal / 2;
            }
        } else {
            if (resIdx == 10 || resIdx == 11) resourceBonus = 4;
            else if (resIdx == 3 || resIdx == 4 || resIdx == 5 || resIdx == 8 || resIdx == 13 || resIdx == 7) resourceBonus = 3;
            else resourceBonus = 2;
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
    } else if (colony.population > 3) {
        if (colony.population > 10 && solPct < 20) {
            solBonus -= 2;
        } else if (colony.population >= 6 && solPct < 35) {
            solBonus -= 1;
        }
    }

    int totalYield = multipliedYield + resourceBonus + solBonus;
    totalYield = std::max(0, totalYield);

    return { totalYield, cargo, spriteIdx };
}

std::vector<TileYield> Colony::calculateCenterTileYield(const Colonize::ColonyData& colony,
                                                      const GameState& gameState, const Colonize::GameData* gameData) {
    std::vector<TileYield> yields;
    int tx = colony.x;
    int ty = colony.y;
    if (tx < 0 || tx >= Colonize::MAP_WIDTH || ty < 0 || ty >= Colonize::MAP_HEIGHT) {
        return yields;
    }

    const uint8_t l0 = gameState.getTile(0, tx, ty).full;
    const bool isForest = (l0 & 0x08) != 0 && (l0 & 0x10) == 0;
    const int baseType = (l0 & 0x07);

    // 1. Primary Resource: Food
    // In Colonization, center square always produces a base of at least 3 food (minimum sustenance),
    // and up to 4+ food on fertile/cleared arable lands (Plains base 4, Savannah base 3+plowed=4, Marsh/Wetland with clearing=4).
    int foodYield = 3;
    if (gameData && baseType < static_cast<int>(gameData->getUnforestedTerrain().size())) {
        foodYield = std::max(foodYield, gameData->getUnforestedTerrain()[baseType].yield.farmer);
    }
    if (baseType == 2 || baseType == 5 || baseType == 6) {
        foodYield = std::max(foodYield, 4);
    }

    const bool isMajorRiver = (l0 & 0xC0) == 0xC0;
    const bool isRiver = (l0 & 0x40) != 0 && !isMajorRiver;
    if (isMajorRiver) foodYield += 2;
    else if (isRiver) foodYield += 1;

    // SoL bonus on center tile
    uint32_t rebels = colony.rebelDividend;
    uint32_t divisor = colony.rebelDivisor;
    int solPct = (divisor > 0) ? static_cast<int>(rebels * 100 / divisor) : 0;
    solPct = std::clamp(solPct, 0, 100);
    if (solPct == 100) foodYield += 2;
    else if (solPct >= 50) foodYield += 1;

    yields.push_back({ foodYield, Colonize::CargoType::Food, 22 });

    // 2. Secondary Resource: Native gathering product (excluding lumber and silver)
    // If forested, always Furs (Cargo 4, Sprite 26)
    // If unforested, native cash crop or ore
    Colonize::CargoType secCargo = Colonize::CargoType::Furs;
    int secYield = 0;

    if (isForest) {
        secCargo = Colonize::CargoType::Furs;
        if (gameData && baseType < static_cast<int>(gameData->getForestedTerrain().size())) {
            secYield = gameData->getForestedTerrain()[baseType].yield.furTrapper;
        } else {
            secYield = 2;
        }
        // Center settlement fur gathering bonus (+1)
        secYield += 1;
    } else {
        // Unforested land secondary: dynamically determine native gathering product from GameData
        if (gameData && baseType < static_cast<int>(gameData->getUnforestedTerrain().size())) {
            const auto& y = gameData->getUnforestedTerrain()[baseType].yield;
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

    if (secYield > 0) {
        if (solPct == 100) secYield += 2;
        else if (solPct >= 50) secYield += 1;

        size_t secSprite = getSpriteIndexForCargo(secCargo);
        yields.push_back({ secYield, secCargo, secSprite });
    }

    return yields;
}

std::array<int, 16> Colony::calculateTurnProduction(const Colonize::ColonyData& colony,
                                                   const GameState& gameState, const Colonize::GameData* gameData) {
    std::array<int, 16> deltas{};
    deltas.fill(0);

    // 1. Center tile yields
    auto centerYields = calculateCenterTileYield(colony, gameState, gameData);
    for (const auto& y : centerYields) {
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

    return deltas;
}

void Colony::applyTurnProduction(Colonize::ColonyData& colony,
                                const GameState& gameState, const Colonize::GameData* gameData) {
    auto deltas = calculateTurnProduction(colony, gameState, gameData);
    for (int i = 0; i < 16; ++i) {
        int newStock = colony.stock[i] + deltas[i];
        colony.stock[i] = static_cast<int16_t>(std::clamp(newStock, 0, 32767));
    }
}

int Colony::calculateCrossProduction(const Colonize::ColonyData& colony,
                                    const GameState& gameState, const Colonize::GameData* /*gameData*/) {
    // Base 1 cross for any European colony (2 if Cathedral)
    int crosses = (colony.buildings.church == 2) ? 2 : 1;

    // Colonists working in Church (occupation 16: FirebrandPreacher)
    for (int i = 0; i < colony.population; ++i) {
        if (colony.occupation[i] == 16) {
            int preacherYield = 3;
            if (colony.profession[i] == 16) {
                preacherYield = 6; // Expert doubles output
            } else if (colony.profession[i] == 25 || colony.profession[i] == 26) {
                preacherYield = 2; // Indentured / Criminal penalty
            }
            if (colony.buildings.church == 2) {
                preacherYield *= 2; // Cathedral doubles preacher output
            }
            crosses += preacherYield;
        }
    }

    // William Penn (Founding Father 21): +50% cross production
    if (gameState.getFoundingFatherOwner(21) == colony.nation) {
        crosses += (crosses + 1) / 2;
    }

    // Sons of Liberty bonus
    uint32_t rebels = colony.rebelDividend;
    uint32_t divisor = colony.rebelDivisor;
    int solPct = (divisor > 0) ? static_cast<int>(rebels * 100 / divisor) : 0;
    solPct = std::clamp(solPct, 0, 100);
    if (solPct == 100) crosses += 2;
    else if (solPct >= 50) crosses += 1;

    return crosses;
}

int Colony::calculateBellProduction(const Colonize::ColonyData& colony,
                                   const GameState& gameState, const Colonize::GameData* /*gameData*/) {
    int bells = 0;
    if (colony.buildings.townHall > 0) {
        bells += 1; // Town Hall base
    }

    // Colonists working in Town Hall (occupation 17: ElderStatesman)
    for (int i = 0; i < colony.population; ++i) {
        if (colony.occupation[i] == 17) {
            int statesmanYield = 3;
            if (colony.profession[i] == 17) {
                statesmanYield = 6; // Expert doubles output
            } else if (colony.profession[i] == 25 || colony.profession[i] == 26) {
                statesmanYield = 2; // Indentured / Criminal penalty
            }
            bells += statesmanYield;
        }
    }

    // Printing Press (+1) / Newspaper (+2)
    if (colony.buildings.printingPress == 1) {
        bells += 1;
    } else if (colony.buildings.printingPress >= 2) {
        bells += 2;
    }

    // Thomas Jefferson (Founding Father 15): +50% bell production
    if (gameState.getFoundingFatherOwner(15) == colony.nation) {
        bells += (bells + 1) / 2;
    }

    // Sons of Liberty bonus
    uint32_t rebels = colony.rebelDividend;
    uint32_t divisor = colony.rebelDivisor;
    int solPct = (divisor > 0) ? static_cast<int>(rebels * 100 / divisor) : 0;
    solPct = std::clamp(solPct, 0, 100);
    if (solPct == 100) bells += 2;
    else if (solPct >= 50) bells += 1;

    return bells;
}

int Colony::calculateGrossFoodProduction(const Colonize::ColonyData& colony,
                                         const GameState& gameState, const Colonize::GameData* gameData) {
    int totalFood = 0;
    auto centerYields = calculateCenterTileYield(colony, gameState, gameData);
    for (const auto& y : centerYields) {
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

int Colony::getWarehouseCapacity(const Colonize::ColonyData& colony) {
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

int Colony::getWarehouseCapacity() const {
    return getWarehouseCapacity(_data);
}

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
        return center.empty() ? TileYield{0, Colonize::CargoType::Food, 22} : center[0];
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

} // namespace Viceroy
