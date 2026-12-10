#include "game/mapgen/TribePlacementSystem.h"
#include "game/NativeSystem.h"
#include "game/UnitActionSystem.h"
#include "game/mapgen/MapPostProcessor.h"
#include "colonize/Map.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <random>
#include <utility>
#include <vector>

namespace Viceroy {

namespace {

constexpr std::array<int, 8> kDx8 = {0, 1, 1, 1, 0, -1, -1, -1};
constexpr std::array<int, 8> kDy8 = {-1, -1, 0, 1, 1, 1, 0, -1};

int randRange(std::mt19937& rng, int lo, int hi) {
    if (hi <= lo) {
        return lo;
    }
    std::uniform_int_distribution<int> dist(lo, hi);
    return dist(rng);
}

bool isValidVillageTile(const GameState& state, int x, int y) {
    const int w = state.getMapWidth();
    const int h = state.getMapHeight();
    if (x < 1 || x > w - 2 || y < 1 || y > h - 2) {
        return false;
    }

    const uint8_t l0 = state.getTile(0, x, y).full;
    if (!MapPostProcessor::isNonArcticLand(l0)) {
        return false;
    }
    if ((l0 & Colonize::TerrainFeature::Hills) != 0) {
        return false;
    }

    const uint8_t base = l0 & Colonize::TerrainFeature::TerrainTypeMask;
    if (!(base == 0 || (base >= 2 && base <= 6))) {
        // Excludes Desert (1) and Swamp (7)
        return false;
    }

    const uint8_t l1 = state.getTile(1, x, y).full;
    if ((l1 & 0x02) != 0 || state.getTribeAt(x, y) != nullptr) {
        return false;
    }

    return true;
}

bool hasNearbySettlementOrUnit(const GameState& state, int x, int y) {
    const int w = state.getMapWidth();
    const int h = state.getMapHeight();
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            const int nx = x + dx;
            const int ny = y + dy;
            if (nx < 0 || nx >= w || ny < 0 || ny >= h) {
                continue;
            }
            if ((state.getTile(1, nx, ny).full & 0x03) != 0) {
                return true;
            }
        }
    }
    return false;
}

int chebyshevDistanceToNearestVillage(const GameState& state, int x, int y, int* outNearestTribe = nullptr) {
    int bestDist = std::numeric_limits<int>::max();
    int bestTribe = 0;
    for (const auto& v : state.getTribes()) {
        const int dist = std::max(std::abs(static_cast<int>(v.x) - x),
                                  std::abs(static_cast<int>(v.y) - y));
        if (dist < bestDist) {
            bestDist = dist;
            bestTribe = NativeSystem::getNormalizedNation(v.nation);
        }
    }
    if (outNearestTribe) {
        *outNearestTribe = bestTribe;
    }
    return bestDist;
}

void createVillage(
    GameState& state,
    int tribeIdx,
    int x, int y,
    bool isCapital,
    TribePlacementResult& result
) {
    const int clampedTribe = std::clamp(tribeIdx, 0, Colonize::NUM_INDIAN_NATIONS - 1);
    const uint8_t tribeOwner = static_cast<uint8_t>(NativeSystem::kFirstIndianOwner + clampedTribe);
    const int techLevel = static_cast<int>(state.getIndianRelations()[clampedTribe].level);

    Colonize::TribeData v{};
    v.x = static_cast<uint16_t>(x);
    v.y = static_cast<uint16_t>(y);
    v.nation = tribeOwner;
    v.state.capital = isCapital ? 1 : 0;
    v.population = static_cast<uint8_t>(3 + 2 * techLevel);
    v.mission = -1;
    v.growthProgress = 0;
    v.refusedTradeCargo = -1;
    v.lastCargoBought = -1;
    v.lastCargoSold = -1;

    state.getTribes().push_back(v);
    ++result.villagesPlaced;
    if (isCapital) {
        ++result.capitalsPlaced;
        state.getIndianRelations()[clampedTribe].capitalX = static_cast<uint16_t>(x);
        state.getIndianRelations()[clampedTribe].capitalY = static_cast<uint16_t>(y);
    }

    auto l1 = state.getTile(1, x, y);
    l1.full |= 0x02;
    state.setTile(1, x, y, l1);

    // Ensure the village tile itself is claimed by its tribe, then claim same-continent
    // unowned tiles in its immediate vicinity while preserving wilderness further out.
    const auto centerL2 = state.getTile(2, x, y);
    const uint8_t villageContinent = centerL2.full & 0x0F;
    if (((centerL2.full >> 4) & 0x0F) == 0x0F) {
        ++result.tilesClaimed;
    }
    Colonize::MapTile updatedCenter = centerL2;
    updatedCenter.full = static_cast<uint8_t>((tribeOwner << 4) | villageContinent);
    state.setTile(2, x, y, updatedCenter);

    const int radius = isCapital ? 2 : 1;
    const int w = state.getMapWidth();
    const int h = state.getMapHeight();
    for (int dy = -radius; dy <= radius; ++dy) {
        for (int dx = -radius; dx <= radius; ++dx) {
            if (dx == 0 && dy == 0) {
                continue;
            }
            if (isCapital && (std::abs(dx) + std::abs(dy) > 3)) {
                continue;
            }
            const int nx = x + dx;
            const int ny = y + dy;
            if (nx < 0 || nx >= w || ny < 0 || ny >= h) {
                continue;
            }
            const uint8_t nCont = state.getTile(2, nx, ny).full & 0x0F;
            if (nCont == villageContinent) {
                if (TribePlacementSystem::claimUnownedLandForTribe(state, nx, ny, tribeOwner)) {
                    ++result.tilesClaimed;
                }
            }
        }
    }
}

void clearExistingTribalState(GameState& state) {
    const int w = state.getMapWidth();
    const int h = state.getMapHeight();

    for (const auto& v : state.getTribes()) {
        const int vx = static_cast<int>(v.x);
        const int vy = static_cast<int>(v.y);
        if (vx >= 0 && vx < w && vy >= 0 && vy < h && !state.getColonyAt(vx, vy)) {
            auto l1 = state.getTile(1, vx, vy);
            l1.full &= static_cast<uint8_t>(~0x02u);
            state.setTile(1, vx, vy, l1);
        }
    }
    state.getTribes().clear();

    for (int i = static_cast<int>(state.getUnits().size()) - 1; i >= 0; --i) {
        if (NativeSystem::isIndianOwner(state.getUnits()[i].owner)) {
            state.removeUnit(i);
        }
    }

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            auto l2 = state.getTile(2, x, y);
            const uint8_t owner = static_cast<uint8_t>((l2.full >> 4) & 0x0F);
            if (NativeSystem::isIndianOwner(owner)) {
                l2.full = static_cast<uint8_t>(0xF0u | (l2.full & 0x0Fu));
                state.setTile(2, x, y, l2);
            }
        }
    }

    state.syncUnitPresenceLayer1();
}

void initializeIndianRelations(
    GameState& state,
    const Colonize::GameData& gameData,
    std::mt19937& rng
) {
    const int humanNation = state.getHumanPlayerIndex();
    const int diffInt = static_cast<int>(state.getDifficulty());

    for (int t = 0; t < Colonize::NUM_INDIAN_NATIONS; ++t) {
        auto& rel = state.getIndianRelations()[t];
        rel = Colonize::IndianRelationsData{};
        rel.capitalX = 1;
        rel.capitalY = 1;
        rel.level = (t < static_cast<int>(gameData.getTribes().size()))
                        ? static_cast<uint8_t>(std::max(0, gameData.getTribes()[t].techLevel))
                        : 0;
        for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
            const int aggr = randRange(rng, 0, 14) + ((n == humanNation) ? diffInt * 2 : 0);
            rel.aggr[n].aggr = static_cast<uint8_t>(std::clamp(aggr, 0, 255));
        }
    }
}

void placeHistoricalVillages(
    GameState& state,
    const Colonize::GameData& gameData,
    std::mt19937& rng,
    TribePlacementResult& result
) {
    const int w = state.getMapWidth();
    const int h = state.getMapHeight();

    for (int t = 0; t < Colonize::NUM_INDIAN_NATIONS; ++t) {
        const auto& coords = gameData.getTribeDispersal(t);
        bool placedCapitalForTribe = false;

        for (const auto& rawCoord : coords) {
            if (static_cast<int>(state.getTribes().size()) >= Colonize::MAX_TRIBES) {
                break;
            }

            const int baseX = std::clamp(
                (w == Colonize::MAP_WIDTH)
                    ? rawCoord.first
                    : static_cast<int>(std::lround(static_cast<double>(rawCoord.first) * w / Colonize::MAP_WIDTH)),
                1, w - 2);
            const int baseY = std::clamp(
                (h == Colonize::MAP_HEIGHT)
                    ? rawCoord.second
                    : static_cast<int>(std::lround(static_cast<double>(rawCoord.second) * h / Colonize::MAP_HEIGHT)),
                1, h - 2);

            int chosenX = -1;
            int chosenY = -1;
            for (int tries = 0; tries < 100; ++tries) {
                const int dx = randRange(rng, -1, 1) + randRange(rng, -1, 1);
                const int dy = randRange(rng, -1, 1) + randRange(rng, -1, 1);
                const int tx = baseX + dx;
                const int ty = baseY + dy;
                if (!isValidVillageTile(state, tx, ty)) {
                    continue;
                }
                const int minDist = (tries < 33) ? 3 : ((tries < 66) ? 2 : 1);
                if (chebyshevDistanceToNearestVillage(state, tx, ty) < minDist) {
                    continue;
                }
                chosenX = tx;
                chosenY = ty;
                break;
            }

            if (chosenX < 0 && isValidVillageTile(state, baseX, baseY)) {
                chosenX = baseX;
                chosenY = baseY;
            }

            if (chosenX >= 0) {
                createVillage(state, t, chosenX, chosenY, !placedCapitalForTribe, result);
                placedCapitalForTribe = true;
            }
        }
    }
}

void placeProceduralVillages(
    GameState& state,
    std::mt19937& rng,
    TribePlacementResult& result
) {
    const int w = state.getMapWidth();
    const int h = state.getMapHeight();
    const double areaScale =
        (static_cast<double>(w) * static_cast<double>(h)) /
        (static_cast<double>(Colonize::MAP_WIDTH) * static_cast<double>(Colonize::MAP_HEIGHT));
    const double linearScale = std::sqrt(areaScale);

    const int gridW = std::max(1, (w + 4) / 5);
    const int gridH = std::max(1, (h + 4) / 5);
    std::vector<uint8_t> cellUsed(static_cast<size_t>(gridW) * static_cast<size_t>(gridH), 0);

    std::array<std::pair<int, int>, Colonize::NUM_INDIAN_NATIONS> capitalCell{};
    std::vector<int> capitalTribes;

    const int minCapX = std::min(8, w / 4);
    const int maxCapX = std::max(minCapX, w - 8);
    const int minCapY = std::min(12, h / 5);
    const int maxCapY = std::max(minCapY, h - 12);

    // Phase 1: Place up to 8 tribal capitals
    for (int t = 0; t < Colonize::NUM_INDIAN_NATIONS; ++t) {
        if (static_cast<int>(state.getTribes().size()) >= Colonize::MAX_TRIBES) {
            break;
        }
        const bool preferWesternInterior = (state.getIndianRelations()[t].level >= 2);
        for (int attempt = 0; attempt < 6000; ++attempt) {
            const int loX = (attempt < 3000) ? minCapX : 1;
            const int hiX = (attempt < 3000) ? maxCapX : std::max(1, w - 2);
            const int loY = (attempt < 3000) ? minCapY : 1;
            const int hiY = (attempt < 3000) ? maxCapY : std::max(1, h - 2);

            const int tx = randRange(rng, loX, hiX);
            const int ty = randRange(rng, loY, hiY);
            if (!isValidVillageTile(state, tx, ty)) {
                continue;
            }
            if (attempt < 1500 && preferWesternInterior && tx > (w * 2) / 3) {
                continue;
            }

            const int nearestDist = chebyshevDistanceToNearestVillage(state, tx, ty);
            if (nearestDist == 0) {
                continue;
            }

            const int scaledDistThreshold = std::max(
                2,
                static_cast<int>(std::lround((30.0 - static_cast<double>(attempt) / 100.0) * linearScale))
            );
            if (attempt < 3000 && nearestDist < scaledDistThreshold) {
                continue;
            }
            const int minEarlyDist = std::min(6, std::max(2, std::min(w, h) / 8));
            if (attempt < 2000 && nearestDist < minEarlyDist) {
                continue;
            }

            const int gx = std::clamp(tx / 5, 0, gridW - 1);
            const int gy = std::clamp(ty / 5, 0, gridH - 1);
            if (attempt < 4500 && cellUsed[static_cast<size_t>(gy) * static_cast<size_t>(gridW) + static_cast<size_t>(gx)] != 0) {
                continue;
            }

            createVillage(state, t, tx, ty, true, result);
            cellUsed[static_cast<size_t>(gy) * static_cast<size_t>(gridW) + static_cast<size_t>(gx)] = 1;
            capitalCell[t] = {gx, gy};
            capitalTribes.push_back(t);
            break;
        }
    }

    // Phase 2: Expand subordinate villages outward from capitals over 5x5 grid cells
    const int maxVillages = std::clamp(
        static_cast<int>(std::lround(56.0 * areaScale)),
        12,
        Colonize::MAX_TRIBES
    );
    const int targetCells = std::min(
        gridW * gridH,
        std::max(32, static_cast<int>(std::lround(270.0 * areaScale)))
    );
    int placedCells = result.capitalsPlaced;
    const int maxExpandAttempts = targetCells * 8;

    for (int attempt = 0;
         attempt < maxExpandAttempts &&
         placedCells < targetCells &&
         static_cast<int>(state.getTribes().size()) < maxVillages &&
         !capitalTribes.empty();
         ++attempt) {
        const int t = capitalTribes[static_cast<size_t>(randRange(rng, 0, static_cast<int>(capitalTribes.size()) - 1))];
        int gx = capitalCell[t].first;
        int gy = capitalCell[t].second;

        bool foundCell = false;
        const int maxWalk = gridW * gridH;
        for (int walk = 0; walk < maxWalk; ++walk) {
            const int dir = randRange(rng, 0, 7);
            gx += kDx8[dir];
            gy += kDy8[dir];
            if (gx < 0 || gx >= gridW || gy < 0 || gy >= gridH) {
                break;
            }
            if (cellUsed[static_cast<size_t>(gy) * static_cast<size_t>(gridW) + static_cast<size_t>(gx)] == 0) {
                foundCell = true;
                break;
            }
        }
        if (!foundCell) {
            continue;
        }

        std::vector<std::pair<int, int>> candidates;
        const int xStart = std::max(1, gx * 5 + 1);
        const int xEnd = std::min(w - 2, gx * 5 + 3);
        const int yStart = std::max(1, gy * 5 + 1);
        const int yEnd = std::min(h - 2, gy * 5 + 3);

        for (int cy = yStart; cy <= yEnd; ++cy) {
            for (int cx = xStart; cx <= xEnd; ++cx) {
                if (isValidVillageTile(state, cx, cy) && !hasNearbySettlementOrUnit(state, cx, cy)) {
                    candidates.emplace_back(cx, cy);
                }
            }
        }

        if (!candidates.empty()) {
            const auto& pt = candidates[static_cast<size_t>(randRange(rng, 0, static_cast<int>(candidates.size()) - 1))];
            int nearestTribe = t;
            chebyshevDistanceToNearestVillage(state, pt.first, pt.second, &nearestTribe);
            createVillage(state, nearestTribe, pt.first, pt.second, false, result);
        }

        cellUsed[static_cast<size_t>(gy) * static_cast<size_t>(gridW) + static_cast<size_t>(gx)] = 1;
        ++placedCells;
    }
}

void spawnStartingBraves(
    GameState& state,
    std::mt19937& rng,
    TribePlacementResult& result
) {
    const int w = state.getMapWidth();
    const int h = state.getMapHeight();
    const size_t numVillages = state.getTribes().size();

    for (size_t vi = 0; vi < numVillages; ++vi) {
        if (!state.canCreateUnit()) {
            break;
        }

        const auto village = state.getTribes()[vi];
        const int vx = static_cast<int>(village.x);
        const int vy = static_cast<int>(village.y);
        const uint8_t villageContinent = state.getTile(2, vx, vy).full & 0x0F;

        int bx = vx;
        int by = vy;
        for (int tries = 0; tries < 100; ++tries) {
            const int tx = std::clamp(vx + randRange(rng, -2, 2), 1, w - 2);
            const int ty = std::clamp(vy + randRange(rng, -2, 2), 1, h - 2);
            const uint8_t l0 = state.getTile(0, tx, ty).full;
            const uint8_t l1 = state.getTile(1, tx, ty).full;
            const uint8_t l2 = state.getTile(2, tx, ty).full;
            if (MapPostProcessor::isNonArcticLand(l0) &&
                (l2 & 0x0F) == villageContinent &&
                (l1 & 0x03) == 0) {
                bx = tx;
                by = ty;
                break;
            }
        }

        Colonize::UnitData brave{};
        brave.x = static_cast<uint16_t>(bx);
        brave.y = static_cast<uint16_t>(by);
        brave.type = static_cast<uint8_t>(Colonize::UnitType::Brave);
        brave.owner = village.nation;
        brave.order = UnitActionSystem::kOrderNone;
        brave.moves = 0;
        brave.profession = 0;
        brave.homeSettlementIdx = static_cast<int16_t>(vi);
        brave.aiRole = 'X';
        brave.lastMoveDir = 8;
        brave.transportChain.prevUnitIdx = -1;
        brave.transportChain.nextUnitIdx = -1;

        if (state.addUnit(brave) >= 0) {
            if (TribePlacementSystem::claimUnownedLandForTribe(state, bx, by, village.nation)) {
                ++result.tilesClaimed;
            }
            ++result.bravesSpawned;
        }
    }
}

void computeInitialTreasuries(GameState& state) {
    const int w = state.getMapWidth();
    const int h = state.getMapHeight();

    for (const auto& village : state.getTribes()) {
        const int tIdx = static_cast<int>(NativeSystem::getNormalizedNation(village.nation));
        auto& rel = state.getIndianRelations()[tIdx];
        const int lvl = static_cast<int>(rel.level);
        if (lvl <= 0) {
            continue;
        }

        const int vx = static_cast<int>(village.x);
        const int vy = static_cast<int>(village.y);
        for (int dy = -2; dy <= 2; ++dy) {
            for (int dx = -2; dx <= 2; ++dx) {
                const int nx = vx + dx;
                const int ny = vy + dy;
                if (nx < 0 || nx >= w || ny < 0 || ny >= h) {
                    continue;
                }
                const uint8_t l0 = state.getTile(0, nx, ny).full;
                if (MapPostProcessor::isNonArcticLand(l0) && (l0 & Colonize::TerrainFeature::Hills) != 0) {
                    const int nextGold = std::min(30000, static_cast<int>(rel.tribalGoldTreasury) + lvl);
                    rel.tribalGoldTreasury = static_cast<int16_t>(nextGold);
                }
            }
        }
    }
}

} // namespace

bool TribePlacementSystem::claimUnownedLandForTribe(
    GameState& state,
    int x, int y,
    uint8_t tribeOwnerByte
) {
    if (x < 0 || x >= state.getMapWidth() || y < 0 || y >= state.getMapHeight()) {
        return false;
    }
    if (!NativeSystem::isIndianOwner(tribeOwnerByte)) {
        return false;
    }
    if (!MapPostProcessor::isNonArcticLand(state.getTile(0, x, y).full)) {
        return false;
    }

    auto l2 = state.getTile(2, x, y);
    if (((l2.full >> 4) & 0x0F) != 0x0F) {
        return false;
    }

    l2.full = static_cast<uint8_t>((tribeOwnerByte << 4) | (l2.full & 0x0F));
    state.setTile(2, x, y, l2);
    return true;
}

TribePlacementResult TribePlacementSystem::populateTribes(
    GameState& state,
    const Colonize::GameData& gameData,
    bool isAmericaMap,
    std::optional<uint32_t> seed
) {
    TribePlacementResult result;
    if (state.getMapWidth() < 4 || state.getMapHeight() < 4) {
        return result;
    }

    std::mt19937 rng(seed.has_value() ? *seed : std::random_device{}());

    clearExistingTribalState(state);
    initializeIndianRelations(state, gameData, rng);

    bool hasDispersalData = false;
    if (isAmericaMap) {
        for (int t = 0; t < Colonize::NUM_INDIAN_NATIONS; ++t) {
            if (!gameData.getTribeDispersal(t).empty()) {
                hasDispersalData = true;
                break;
            }
        }
    }

    if (isAmericaMap && hasDispersalData) {
        placeHistoricalVillages(state, gameData, rng, result);
    } else {
        placeProceduralVillages(state, rng, result);
    }

    spawnStartingBraves(state, rng, result);
    computeInitialTreasuries(state);

    state.getHeader().tribeCount = static_cast<uint16_t>(state.getTribes().size());
    state.markDosStatsDirty();
    state.refreshDosSummaryTables(&gameData);
    return result;
}

} // namespace Viceroy
