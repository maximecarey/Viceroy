#include "MovementSystem.h"
#include "CombatSystem.h"
#include "FogOfWarSystem.h"
#include "ExplorationSystem.h"
#include "NativeSystem.h"
#include "UnitActionSystem.h"
#include "RoadRenderer.h"
#include "game/mapgen/TribePlacementSystem.h"
#include "colonize/Map.h"
#include <queue>
#include <unordered_map>
#include <unordered_set>
#include <cmath>
#include <algorithm>
#include <limits>

namespace Viceroy {

void MovementSystem::unlinkUnitFromTransportChain(GameState& state, int unitIdx) {
    auto* unit = state.getUnit(unitIdx);
    if (!unit) return;
    const int count = static_cast<int>(state.getUnits().size());
    const int16_t prevIdx = unit->transportChain.prevUnitIdx;
    const int16_t nextIdx = unit->transportChain.nextUnitIdx;
    if (prevIdx >= 0 && prevIdx < count) {
        if (auto* prev = state.getUnit(prevIdx)) {
            if (prev->transportChain.nextUnitIdx == unitIdx) {
                prev->transportChain.nextUnitIdx = nextIdx;
            }
        }
    }
    if (nextIdx >= 0 && nextIdx < count) {
        if (auto* next = state.getUnit(nextIdx)) {
            if (next->transportChain.prevUnitIdx == unitIdx) {
                next->transportChain.prevUnitIdx = prevIdx;
            }
        }
    }
    unit->transportChain.prevUnitIdx = -1;
    unit->transportChain.nextUnitIdx = -1;
}

int MovementSystem::getMaxSubPoints(const Colonize::GameData& gameData, uint8_t unitType) {
    const auto* info = gameData.getUnitByIndex(unitType);
    const int baseMp = info ? info->movement : 1;
    return std::max(1, baseMp) * kSubPointsPerMove;
}

int MovementSystem::getMaxSubPoints(const Colonize::GameData& gameData, const Colonize::UnitData& unit, const GameState& state) {
    int maxSub = getMaxSubPoints(gameData, unit.type);
    // Ferdinand Magellan (Story 4.3): Ship movement points +1 (+3 sub-points)
    if (isNavalUnit(gameData, unit.type) &&
        state.hasFoundingFather(unit.owner, Colonize::FoundingFatherId::FerdinandMagellan)) {
        maxSub += kSubPointsPerMove;
    }
    return maxSub;
}

int MovementSystem::getRemainingSubPoints(const Colonize::GameData& gameData, const Colonize::UnitData& unit) {
    const int maxSub = getMaxSubPoints(gameData, unit.type);
    if (unit.moves >= maxSub) {
        return 0;
    }
    return maxSub - unit.moves;
}

int MovementSystem::getRemainingSubPoints(const Colonize::GameData& gameData, const Colonize::UnitData& unit, const GameState& state) {
    const int maxSub = getMaxSubPoints(gameData, unit, state);
    if (unit.moves >= maxSub) {
        return 0;
    }
    return maxSub - unit.moves;
}

bool MovementSystem::hasMovesRemaining(const Colonize::GameData& gameData, const Colonize::UnitData& unit) {
    return getRemainingSubPoints(gameData, unit) > 0;
}

bool MovementSystem::hasMovesRemaining(const Colonize::GameData& gameData, const Colonize::UnitData& unit, const GameState& state) {
    return getRemainingSubPoints(gameData, unit, state) > 0;
}

bool MovementSystem::isNavalUnit(const Colonize::GameData& gameData, uint8_t unitType) {
    const auto* info = gameData.getUnitByIndex(unitType);
    if (info) {
        return info->isNaval || info->hullStrength > 0;
    }
    return unitType >= static_cast<uint8_t>(Colonize::UnitType::Caravel) &&
           unitType <= static_cast<uint8_t>(Colonize::UnitType::ManOWar);
}

bool MovementSystem::isWaterTile(const GameState& state, int x, int y) {
    if (x < 0 || x >= state.getMapWidth() || y < 0 || y >= state.getMapHeight()) {
        return false;
    }
    const uint8_t l0 = state.getTile(0, x, y).full;
    return Colonize::isWaterTile(l0);
}

bool MovementSystem::isSeaLane(const GameState& state, int x, int y) {
    if (x < 0 || x >= state.getMapWidth() || y < 0 || y >= state.getMapHeight()) {
        return false;
    }
    const uint8_t l0 = state.getTile(0, x, y).full;
    return ((l0 & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea) &&
           ((l0 & Colonize::TerrainFeature::TerrainTypeMask) == 2);
}

namespace {

bool mapHasExplicitPacificMarkers(const Viceroy::GameState& state) {
    const int w = state.getMapWidth();
    const int h = state.getMapHeight();
    if (w <= 0 || h <= 0) {
        return false;
    }
    // Fast path: real and generated maps place Pacific markers along the western edge (x = 0, 1).
    const int fastCols = std::min(w, 2);
    for (int tx = 0; tx < fastCols; ++tx) {
        for (int ty = 0; ty < h; ++ty) {
            if ((state.getTile(1, tx, ty).full & 0x20) != 0 &&
                Viceroy::MovementSystem::isWaterTile(state, tx, ty)) {
                return true;
            }
        }
    }
    for (int ty = 0; ty < h; ++ty) {
        for (int tx = fastCols; tx < w; ++tx) {
            if ((state.getTile(1, tx, ty).full & 0x20) != 0 &&
                Viceroy::MovementSystem::isWaterTile(state, tx, ty)) {
                return true;
            }
        }
    }
    return false;
}

} // namespace

bool MovementSystem::isPacificTile(const GameState& state, int x, int y) {
    const int w = state.getMapWidth();
    const int h = state.getMapHeight();
    if (x < 0 || x >= w || y < 0 || y >= h) {
        return false;
    }
    if (!isWaterTile(state, x, y)) {
        return false;
    }
    if ((state.getTile(1, x, y).full & 0x20) != 0) {
        return true;
    }
    // Trust explicit Layer 1 0x20 Pacific markers exclusively when present on the map
    // so Atlantic/Gulf water tiles west of mapWidth/2 never false-trigger.
    if (mapHasExplicitPacificMarkers(state)) {
        return false;
    }
    return x < (w / 2);
}

SDL_Point MovementSystem::findHighSeasArrivalTile(const GameState& state, int owner, int prefX, int prefY) {
    if (prefX <= 0 && prefY <= 0) {
        prefX = state.getMapWidth() - 2;
        prefY = state.getMapHeight() / 2;
    }
    prefX = std::clamp(prefX, 0, state.getMapWidth() - 1);
    prefY = std::clamp(prefY, 0, state.getMapHeight() - 1);

    auto hasEnemyAt = [&](int x, int y) {
        for (const auto& u : state.getUnits()) {
            if (u.type != 0xFF && !u.isInEuropeOrTransit() &&
                u.x == x && u.y == y && u.owner != owner) {
                return true;
            }
        }
        return false;
    };

    auto searchRing = [&](bool requireSeaLane) -> std::optional<SDL_Point> {
        const int maxR = std::max(state.getMapWidth(), state.getMapHeight());
        for (int r = 0; r <= maxR; ++r) {
            for (int dy = -r; dy <= r; ++dy) {
                for (int dx = -r; dx <= r; ++dx) {
                    if (std::max(std::abs(dx), std::abs(dy)) != r) continue;
                    const int x = prefX + dx;
                    const int y = prefY + dy;
                    if (x < 0 || x >= state.getMapWidth() || y < 0 || y >= state.getMapHeight()) continue;
                    const bool validTile = requireSeaLane ? isSeaLane(state, x, y) : isWaterTile(state, x, y);
                    if (validTile && !hasEnemyAt(x, y)) {
                        return SDL_Point{x, y};
                    }
                }
            }
        }
        return std::nullopt;
    };

    if (auto seaLaneTile = searchRing(true)) {
        return *seaLaneTile;
    }
    if (auto waterTile = searchRing(false)) {
        return *waterTile;
    }
    return SDL_Point{prefX, prefY};
}

int MovementSystem::calculateTransatlanticTransitTurns(
    const GameState& state,
    const Colonize::GameData& /*gameData*/,
    const Colonize::UnitData& unit,
    int departureX, int departureY
) {
    // Pacific (West edge) voyage without Magellan takes 4 turns; with Magellan takes 2 turns.
    // Atlantic (East edge) voyage takes 2 turns.
    if (isPacificTile(state, departureX, departureY)) {
        if (state.hasFoundingFather(unit.owner, Colonize::FoundingFatherId::FerdinandMagellan)) {
            return 2;
        }
        return 4;
    }
    return 2;
}

void MovementSystem::sendShipToEurope(
    GameState& state,
    const Colonize::GameData& gameData,
    int unitIndex,
    bool preserveTradeRoute
) {
    auto* unit = state.getUnit(unitIndex);
    if (!unit || !isNavalUnit(gameData, unit->type)) return;

    unit->setGoToEurope(false);
    const uint16_t depX = unit->x;
    const uint16_t depY = unit->y;
    auto contained = getContainedUnits(state, gameData, unitIndex);
    int turns = calculateTransatlanticTransitTurns(state, gameData, *unit, depX, depY);
    unit->setGotoTarget(depX, depY);
    if (unit->owner < Colonize::NUM_NATIONS) {
        state.setLastSeaLane(static_cast<Colonize::Nation>(unit->owner), depX, depY);
    }
    unit->setTransitTurns(turns);
    unit->setEuropeTransitState(Colonize::EuropeTransitState::BoundForEurope, unit->owner);
    unit->moves = static_cast<uint8_t>(getMaxSubPoints(gameData, unit->type));
    if (!preserveTradeRoute) {
        unit->order = UnitActionSystem::kOrderNone;
    }

    for (int cargoIdx : contained) {
        if (auto* c = state.getUnit(cargoIdx)) {
            c->setEuropeTransitState(Colonize::EuropeTransitState::BoundForEurope, unit->owner);
            c->setGotoTarget(depX, depY);
        }
    }
    state.updateUnitLayer1Bit(depX, depY);
    state.markDosStatsDirty(true);
}

int MovementSystem::getTotalUsedHolds(
    const GameState& state,
    const Colonize::GameData& gameData,
    int unitIndex
) {
    const auto* unit = state.getUnit(unitIndex);
    if (!unit || unit->type == 0xFF) return 0;

    int used = unit->getActiveCommodityHoldCount();
    const auto contained = getContainedUnits(state, gameData, unitIndex);
    for (int cargoIdx : contained) {
        const auto* cu = state.getUnit(cargoIdx);
        if (cu && cu->type != 0xFF) {
            used += (cu->type == static_cast<uint8_t>(Colonize::UnitType::Treasure)) ? 6 : 1;
        }
    }
    return used;
}

void MovementSystem::recalculateHoldsOccupied(
    GameState& state,
    const Colonize::GameData& /*gameData*/,
    int unitIndex
) {
    auto* unit = state.getUnit(unitIndex);
    if (!unit || unit->type == 0xFF) return;
    if (!Colonize::UnitData::isTransportUnitType(unit->type)) {
        unit->holdsOccupied = 0;
        return;
    }

    const int active = unit->getActiveCommodityHoldCount();
    int writeIdx = 0;
    for (int s = 0; s < active; ++s) {
        if (unit->cargoHold[s] > 0) {
            if (writeIdx != s) {
                unit->cargoHold[writeIdx] = unit->cargoHold[s];
                unit->setCargoItem(writeIdx, unit->getCargoItem(s));
                unit->cargoHold[s] = 0;
                unit->setCargoItem(s, 0);
            }
            ++writeIdx;
        } else {
            unit->setCargoItem(s, 0);
        }
    }
    unit->holdsOccupied = static_cast<uint8_t>(writeIdx);
}

void MovementSystem::sendShipToAmerica(
    GameState& state,
    const Colonize::GameData& gameData,
    int unitIndex,
    int destX, int destY
) {
    auto* unit = state.getUnit(unitIndex);
    if (!unit || !isNavalUnit(gameData, unit->type)) return;

    if (destX < 0 || destY < 0) {
        destX = unit->getGotoX();
        destY = unit->getGotoY();
        if (destX == 0 && destY == 0 && unit->owner < Colonize::NUM_NATIONS) {
            const auto nation = static_cast<Colonize::Nation>(unit->owner);
            destX = state.getLastSeaLaneX(nation);
            destY = state.getLastSeaLaneY(nation);
        }
        if (destX == 0 && destY == 0) {
            auto fallback = findHighSeasArrivalTile(
                state, unit->owner, state.getMapWidth() - 2, state.getMapHeight() / 2);
            destX = fallback.x;
            destY = fallback.y;
        }
    }

    const auto prevTransit = unit->getEuropeTransitState();
    auto contained = (prevTransit == Colonize::EuropeTransitState::InEurope)
                         ? std::vector<int>{}
                         : getContainedUnits(state, gameData, unitIndex);
    if (prevTransit == Colonize::EuropeTransitState::InEurope) {
        // Detach departing ship from the shared 236+nation Europe tile list
        unlinkUnitFromTransportChain(state, unitIndex);
    }

    int turns = calculateTransatlanticTransitTurns(state, gameData, *unit, destX, destY);
    unit->setGotoTarget(static_cast<uint16_t>(destX), static_cast<uint16_t>(destY));
    unit->setTransitTurns(turns);
    unit->setEuropeTransitState(Colonize::EuropeTransitState::BoundForAmerica, unit->owner);
    unit->moves = static_cast<uint8_t>(getMaxSubPoints(gameData, unit->type));

    for (int cargoIdx : contained) {
        if (auto* c = state.getUnit(cargoIdx)) {
            c->setEuropeTransitState(Colonize::EuropeTransitState::BoundForAmerica, unit->owner);
            c->setGotoTarget(static_cast<uint16_t>(destX), static_cast<uint16_t>(destY));
        }
    }
}

void MovementSystem::reverseShipVoyage(
    GameState& state,
    const Colonize::GameData& gameData,
    int unitIndex
) {
    auto* unit = state.getUnit(unitIndex);
    if (!unit || !isNavalUnit(gameData, unit->type)) return;

    auto curState = unit->getEuropeTransitState();
    int curTurns = unit->getTransitTurns();
    int maxTurns = calculateTransatlanticTransitTurns(state, gameData, *unit, unit->getGotoX(), unit->getGotoY());
    int elapsed = maxTurns - curTurns;
    int reversedTurns = (elapsed <= 0) ? maxTurns : elapsed;

    auto applyReversedTransit = [&](Colonize::EuropeTransitState nextState) {
        auto contained = getContainedUnits(state, gameData, unitIndex);
        unit->setEuropeTransitState(nextState, unit->owner);
        unit->setTransitTurns(reversedTurns);
        for (int cargoIdx : contained) {
            if (auto* c = state.getUnit(cargoIdx)) {
                c->setEuropeTransitState(nextState, unit->owner);
            }
        }
    };

    if (curState == Colonize::EuropeTransitState::BoundForEurope ||
        curState == Colonize::EuropeTransitState::ExpectedSoonInEurope) {
        applyReversedTransit(Colonize::EuropeTransitState::BoundForAmerica);
    } else if (curState == Colonize::EuropeTransitState::BoundForAmerica ||
               curState == Colonize::EuropeTransitState::ExpectedSoonInAmerica) {
        applyReversedTransit(Colonize::EuropeTransitState::BoundForEurope);
    }
}

bool MovementSystem::hasRiverAt(const GameState& state, int x, int y) {
    if (x < 0 || x >= state.getMapWidth() || y < 0 || y >= state.getMapHeight()) {
        return false;
    }
    const uint8_t l0 = state.getTile(0, x, y).full;
    return ((l0 & 0x40) != 0) || ((l0 & 0xC0) == 0xC0);
}

bool MovementSystem::hasShore(const GameState& state, int x, int y) {
    if (x < 0 || x >= state.getMapWidth() || y < 0 || y >= state.getMapHeight()) {
        return false;
    }
    if (isWaterTile(state, x, y)) {
        return false;
    }
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0) continue;
            const int nx = x + dx;
            const int ny = y + dy;
            if (nx >= 0 && nx < state.getMapWidth() && ny >= 0 && ny < state.getMapHeight()) {
                if (isWaterTile(state, nx, ny)) {
                    return true;
                }
            }
        }
    }
    return false;
}

bool MovementSystem::canMakeLandfallAt(const GameState& state, int x, int y, uint8_t ownerNation) {
    if (x < 0 || x >= state.getMapWidth() || y < 0 || y >= state.getMapHeight()) {
        return false;
    }
    if (!hasShore(state, x, y)) {
        return false;
    }
    // Landfalls cannot be made onto foreign colonies
    if (const auto* col = state.getColonyAt(x, y)) {
        if (col->nation != ownerNation) {
            return false;
        }
    }
    // Landfalls cannot be made onto Indian settlements
    if (state.getTribeAt(x, y) != nullptr) {
        return false;
    }
    return true;
}

int MovementSystem::calculateMovementCost(
    const GameState& state,
    const Colonize::GameData& gameData,
    const Colonize::UnitData& unit,
    int fromX, int fromY,
    int toX, int toY
) {
    if (toX < 0 || toX >= state.getMapWidth() || toY < 0 || toY >= state.getMapHeight()) {
        return 999;
    }

    // 1. Road Connection: moving between two connected roads or colonies costs 1/3 MP (1 sub-point)
    if (fromX >= 0 && fromY >= 0 &&
        RoadRenderer::isRoadOrColonyAt(state, fromX, fromY) &&
        RoadRenderer::isRoadOrColonyAt(state, toX, toY)) {
        return 1;
    }

    // 2. River Connection: moving along river paths costs 1/3 MP (1 sub-point)
    if (fromX >= 0 && fromY >= 0 &&
        hasRiverAt(state, fromX, fromY) &&
        hasRiverAt(state, toX, toY)) {
        return 1;
    }

    // 3. Water tiles (Ocean / Sea Lane) or naval unit entering coastal colony
    if (isWaterTile(state, toX, toY) || isNavalUnit(gameData, unit.type)) {
        const auto* oceanTerrain = gameData.getTerrain("Ocean");
        const int oceanCost = oceanTerrain ? oceanTerrain->movementCost : 1;
        return oceanCost * kSubPointsPerMove;
    }

    // 4. Land tiles: dynamic lookup from GameData
    const auto t0 = state.getTile(0, toX, toY);

    // Arctic polar ice (0x18) check
    if (Colonize::isArcticTile(t0.full)) {
        const auto* arcticTerrain = gameData.getTerrain("Arctic");
        const int arcticCost = arcticTerrain ? arcticTerrain->movementCost : 2;
        return arcticCost * kSubPointsPerMove;
    }

    // Mountains check
    const bool isMajorRiver = (t0.full & 0xC0) == 0xC0;
    const bool isMountain = (t0.full & 0x80) != 0 && !isMajorRiver;
    if (isMountain) {
        const auto* mtn = gameData.getTerrain("Mountains");
        const int mtnCost = mtn ? mtn->movementCost : 3;
        return mtnCost * kSubPointsPerMove; // 3 MP -> 9 sub-points
    }

    // Hills check
    const bool isHill = (t0.full & 0x20) != 0;
    if (isHill) {
        const auto* hill = gameData.getTerrain("Hills");
        const int hillCost = hill ? hill->movementCost : 2;
        return hillCost * kSubPointsPerMove; // 2 MP -> 6 sub-points
    }

    // Forest check (LightForest = 0x08, HeavyForest = 0x10; Arctic = 0x18 is unforested)
    const uint8_t forestBits = t0.full & Colonize::TerrainFeature::ForestMask;
    if (forestBits == Colonize::TerrainFeature::LightForest ||
        forestBits == Colonize::TerrainFeature::HeavyForest) {
        const auto& forested = gameData.getForestedTerrain();
        if (t0.tile < forested.size()) {
            return forested[t0.tile].movementCost * kSubPointsPerMove;
        }
        return 2 * kSubPointsPerMove; // Default forest cost (2 MP -> 6 sub-points)
    }

    // Unforested base terrain
    const auto& unforested = gameData.getUnforestedTerrain();
    if (t0.tile < unforested.size()) {
        return unforested[t0.tile].movementCost * kSubPointsPerMove;
    }

    return 1 * kSubPointsPerMove; // Open terrain fallback (1 MP -> 3 sub-points)
}

bool MovementSystem::canBoardTransport(
    const GameState& state,
    const Colonize::GameData& gameData,
    const Colonize::UnitData& unit,
    int toX, int toY,
    int* outTransportIndex
) {
    if (isNavalUnit(gameData, unit.type)) {
        return false; // Ships cannot board other ships
    }

    if (unit.type == static_cast<uint8_t>(Colonize::UnitType::WagonTrain)) {
        return false; // Wagon trains cannot board ships
    }

    // Do not auto-board a land unit walking into a friendly colony port; only board on water tiles
    if (!isWaterTile(state, toX, toY)) {
        return false;
    }

    // Check for friendly naval transport at (toX, toY)
    const auto& units = state.getUnits();
    const int requiredHolds = (unit.type == static_cast<uint8_t>(Colonize::UnitType::Treasure)) ? 6 : 1;

    for (int i = 0; i < static_cast<int>(units.size()); ++i) {
        const auto& u = units[i];
        if (u.type != 0xFF && !u.isInEuropeOrTransit() &&
            u.x == toX && u.y == toY && u.owner == unit.owner &&
            (!state.isRevolution() || UnitActionSystem::isREFUnit(state, u) == UnitActionSystem::isREFUnit(state, unit))) {
            if (isNavalUnit(gameData, u.type)) {
                // Cannot board the same ship the unit is already on
                const auto cargo = getContainedUnits(state, gameData, i);
                bool alreadyOnThisShip = false;
                for (int cIdx : cargo) {
                    if (&units[cIdx] == &unit) {
                        alreadyOnThisShip = true;
                        break;
                    }
                }
                if (alreadyOnThisShip) {
                    continue;
                }

                const auto* shipInfo = gameData.getUnitByIndex(u.type);
                const int capacity = shipInfo ? shipInfo->cargo : 2;

                int usedHolds = u.getActiveCommodityHoldCount();
                for (int cIdx : cargo) {
                    const auto* cu = state.getUnit(cIdx);
                    if (cu && cu->type != 0xFF) {
                        usedHolds += (cu->type == static_cast<uint8_t>(Colonize::UnitType::Treasure)) ? 6 : 1;
                    }
                }

                if (usedHolds + requiredHolds <= capacity) {
                    if (outTransportIndex) {
                        *outTransportIndex = i;
                    }
                    return true;
                }
            }
        }
    }

    return false;
}

int MovementSystem::getCarrierUnitIndex(
    const GameState& state,
    const Colonize::GameData& gameData,
    int unitIndex
) {
    const int count = static_cast<int>(state.getUnits().size());
    if (unitIndex < 0 || unitIndex >= count) {
        return -1;
    }
    const auto* u = state.getUnit(unitIndex);
    if (!u || u->type == 0xFF || isNavalUnit(gameData, u->type) || u->type == static_cast<uint8_t>(Colonize::UnitType::WagonTrain)) {
        return -1;
    }

    // 1. Direct transport chain traversal if linked
    if (u->transportChain.prevUnitIdx >= 0 || u->transportChain.nextUnitIdx >= 0) {
        std::unordered_set<int> visited;
        visited.insert(unitIndex);
        std::queue<int> q;
        q.push(unitIndex);

        while (!q.empty()) {
            int curr = q.front();
            q.pop();

            const auto* cu = state.getUnit(curr);
            if (!cu || cu->type == 0xFF) continue;

            const int16_t neighbors[2] = { cu->transportChain.prevUnitIdx, cu->transportChain.nextUnitIdx };
            for (int16_t n : neighbors) {
                if (n < 0 || n >= count || visited.count(n)) continue;
                visited.insert(n);

                const auto* nu = state.getUnit(n);
                if (!nu || nu->type == 0xFF || nu->owner != u->owner ||
                    (state.isRevolution() && UnitActionSystem::isREFUnit(state, *nu) != UnitActionSystem::isREFUnit(state, *u))) continue;
                if (isNavalUnit(gameData, nu->type)) {
                    const auto contained = getContainedUnits(state, gameData, n);
                    for (int cIdx : contained) {
                        if (cIdx == unitIndex) {
                            return n;
                        }
                    }
                    return -1;
                }
                if (nu->type != static_cast<uint8_t>(Colonize::UnitType::WagonTrain)) {
                    q.push(n);
                }
            }
        }
    }

    // 2. Fallback for unlinked sentry units sharing tile with a friendly ship
    for (int i = 0; i < count; ++i) {
        const auto& ship = state.getUnits()[i];
        if (ship.type != 0xFF && ship.owner == u->owner &&
            (!state.isRevolution() || UnitActionSystem::isREFUnit(state, ship) == UnitActionSystem::isREFUnit(state, *u)) &&
            ship.europeTransitEncoded == u->europeTransitEncoded &&
            ship.x == u->x && ship.y == u->y && isNavalUnit(gameData, ship.type)) {
            const auto contained = getContainedUnits(state, gameData, i);
            for (int cIdx : contained) {
                if (cIdx == unitIndex) {
                    return i;
                }
            }
        }
    }

    return -1;
}

int MovementSystem::getCarrierUnitIndex(
    const GameState& state,
    int unitIndex
) {
    if (state.getGameData()) {
        return getCarrierUnitIndex(state, *state.getGameData(), unitIndex);
    }
    Colonize::GameData fallbackData;
    return getCarrierUnitIndex(state, fallbackData, unitIndex);
}

std::vector<int> MovementSystem::getContainedUnits(
    const GameState& state,
    const Colonize::GameData& gameData,
    int carrierIndex
) {
    std::vector<int> contained;
    const int count = static_cast<int>(state.getUnits().size());
    if (carrierIndex < 0 || carrierIndex >= count) {
        return contained;
    }
    const auto* carrier = state.getUnit(carrierIndex);
    if (!carrier || carrier->type == 0xFF || !isNavalUnit(gameData, carrier->type)) {
        return contained;
    }
    // In Europe (236 + nation), ships sit in Harbor and colonists wait on the Docks in a shared tile chain;
    // colonists do not become aboard cargo until the ship departs via boardSentryUnitsOntoDepartingShip.
    if (carrier->getEuropeTransitState() == Colonize::EuropeTransitState::InEurope) {
        return contained;
    }
    const auto* shipInfo = gameData.getUnitByIndex(carrier->type);
    const int capacity = shipInfo ? shipInfo->cargo : 2;

    // 1. Build bidirectional adjacency for transport chains
    std::unordered_map<int, std::vector<int>> adj;
    for (int i = 0; i < count; ++i) {
        const auto& u = state.getUnits()[i];
        if (u.type == 0xFF) continue;
        int16_t nxt = u.transportChain.nextUnitIdx;
        int16_t prv = u.transportChain.prevUnitIdx;
        if (nxt >= 0 && nxt < count) {
            adj[i].push_back(nxt);
            adj[nxt].push_back(i);
        }
        if (prv >= 0 && prv < count) {
            adj[i].push_back(prv);
            adj[prv].push_back(i);
        }
    }

    // 2. BFS from carrierIndex following transport chains
    std::unordered_set<int> visited;
    visited.insert(carrierIndex);
    std::queue<int> q;
    q.push(carrierIndex);

    while (!q.empty()) {
        int curr = q.front();
        q.pop();

        auto it = adj.find(curr);
        if (it != adj.end()) {
            for (int neighbor : it->second) {
                if (visited.count(neighbor)) continue;
                visited.insert(neighbor);

                const auto* nu = state.getUnit(neighbor);
                if (!nu || nu->type == 0xFF) continue;
                if (nu->x != carrier->x || nu->y != carrier->y) continue;
                if (isNavalUnit(gameData, nu->type)) continue; // Never cross into another ship
                if (nu->type == static_cast<uint8_t>(Colonize::UnitType::WagonTrain)) continue;
                if (nu->owner != carrier->owner ||
                    (state.isRevolution() && UnitActionSystem::isREFUnit(state, *nu) != UnitActionSystem::isREFUnit(state, *carrier))) continue;
                if (nu->order == UnitActionSystem::kOrderFortify || nu->order == UnitActionSystem::kOrderFortified) continue; // Fortified garrison units are not aboard ships

                // In a colony, a unit without sentry orders (kOrderNone) is stationed in the colony, not aboard a docked transport
                const bool isInColony = (state.getColonyAt(carrier->x, carrier->y) != nullptr);
                if (isInColony && nu->order != UnitActionSystem::kOrderSentry) {
                    continue;
                }

                contained.push_back(neighbor);
                q.push(neighbor);
            }
        }
    }

    // 3. Fallback for unlinked sentry units on the same tile:
    // If this is the sole friendly ship on this tile, include unlinked sentry units up to capacity
    int shipsAtTile = 0;
    for (int i = 0; i < count; ++i) {
        const auto& u = state.getUnits()[i];
        if (u.type != 0xFF && u.owner == carrier->owner &&
            (!state.isRevolution() || UnitActionSystem::isREFUnit(state, u) == UnitActionSystem::isREFUnit(state, *carrier)) &&
            u.europeTransitEncoded == carrier->europeTransitEncoded &&
            u.x == carrier->x && u.y == carrier->y) {
            if (isNavalUnit(gameData, u.type)) {
                shipsAtTile++;
            }
        }
    }

    if (shipsAtTile == 1) {
        for (int i = 0; i < count; ++i) {
            if (i == carrierIndex || visited.count(i)) continue;
            const auto& u = state.getUnits()[i];
            if (u.type == 0xFF || u.owner != carrier->owner ||
                (state.isRevolution() && UnitActionSystem::isREFUnit(state, u) != UnitActionSystem::isREFUnit(state, *carrier))) continue;
            if (u.europeTransitEncoded != carrier->europeTransitEncoded ||
                u.x != carrier->x || u.y != carrier->y) continue;
            if (isNavalUnit(gameData, u.type) || u.type == static_cast<uint8_t>(Colonize::UnitType::WagonTrain)) continue;

            if (u.order == UnitActionSystem::kOrderSentry) {
                int usedHolds = carrier->getActiveCommodityHoldCount();
                for (int cIdx : contained) {
                    const auto* cu = state.getUnit(cIdx);
                    usedHolds += (cu && cu->type == static_cast<uint8_t>(Colonize::UnitType::Treasure)) ? 6 : 1;
                }
                int needed = (u.type == static_cast<uint8_t>(Colonize::UnitType::Treasure)) ? 6 : 1;
                if (usedHolds + needed <= capacity) {
                    contained.push_back(i);
                    visited.insert(i);
                }
            }
        }
    }

    return contained;
}

std::vector<int> MovementSystem::getContainedUnits(
    const GameState& state,
    int carrierIndex
) {
    if (state.getGameData()) {
        return getContainedUnits(state, *state.getGameData(), carrierIndex);
    }
    Colonize::GameData fallbackData;
    return getContainedUnits(state, fallbackData, carrierIndex);
}

bool MovementSystem::boardUnitOntoShip(
    GameState& state,
    const Colonize::GameData& gameData,
    int cargoUnitIdx,
    int shipUnitIdx
) {
    if (cargoUnitIdx == shipUnitIdx) return false;

    auto* cargo = state.getUnit(cargoUnitIdx);
    auto* ship = state.getUnit(shipUnitIdx);
    if (!cargo || cargo->type == 0xFF || !ship || ship->type == 0xFF) return false;

    if (isNavalUnit(gameData, cargo->type) || cargo->type == static_cast<uint8_t>(Colonize::UnitType::WagonTrain)) {
        return false;
    }
    if (!isNavalUnit(gameData, ship->type)) {
        return false;
    }
    if (cargo->owner != ship->owner ||
        (state.isRevolution() && UnitActionSystem::isREFUnit(state, *cargo) != UnitActionSystem::isREFUnit(state, *ship))) {
        return false;
    }

    const int oldCarrier = getCarrierUnitIndex(state, gameData, cargoUnitIdx);
    if (oldCarrier == shipUnitIdx) {
        bool isLinked = (cargo->transportChain.prevUnitIdx >= 0 || cargo->transportChain.nextUnitIdx >= 0 ||
                         ship->transportChain.nextUnitIdx == cargoUnitIdx || ship->transportChain.prevUnitIdx == cargoUnitIdx);
        if (isLinked) {
            cargo->order = UnitActionSystem::kOrderSentry;
            return true; // Already aboard and linked in this ship's chain
        }
    }

    const int holdsNeeded = (cargo->type == static_cast<uint8_t>(Colonize::UnitType::Treasure)) ? 6 : 1;
    const auto* shipInfo = gameData.getUnitByIndex(ship->type);
    const int capacity = shipInfo ? shipInfo->cargo : 2;

    const auto currentContained = getContainedUnits(state, gameData, shipUnitIdx);
    int currentHoldsUsed = ship->getActiveCommodityHoldCount();
    for (int idx : currentContained) {
        if (idx == cargoUnitIdx) continue; // Don't double count the cargo unit being boarded
        const auto* u = state.getUnit(idx);
        if (u && u->type != 0xFF) {
            currentHoldsUsed += (u->type == static_cast<uint8_t>(Colonize::UnitType::Treasure)) ? 6 : 1;
        }
    }
    if (currentHoldsUsed + holdsNeeded > capacity) {
        return false; // Not enough room
    }

    // If unit was already on another carrier, disembark from old carrier first;
    // otherwise unlink from any non-carrier tile list (e.g., Europe dock chain at 236+n)
    if (oldCarrier >= 0) {
        disembarkUnitFromShip(state, gameData, cargoUnitIdx, -1, -1);
    } else if (cargo->transportChain.prevUnitIdx >= 0 || cargo->transportChain.nextUnitIdx >= 0) {
        unlinkUnitFromTransportChain(state, cargoUnitIdx);
    }

    const int oldCargoX = static_cast<int>(cargo->x);
    const int oldCargoY = static_cast<int>(cargo->y);
    const bool wasOnMap = !cargo->isInEuropeOrTransit();
    cargo->x = ship->x;
    cargo->y = ship->y;
    cargo->europeTransitEncoded = ship->europeTransitEncoded;
    cargo->order = UnitActionSystem::kOrderSentry; // Put in sentry aboard transport
    if (ship->isInEuropeOrTransit()) {
        cargo->setGotoTarget(ship->getGotoX(), ship->getGotoY());
    }

    // Link into ship transport chain
    int16_t oldFirst = ship->transportChain.nextUnitIdx;
    if (oldFirst >= 0 && oldFirst < static_cast<int16_t>(state.getUnits().size())) {
        cargo->transportChain.prevUnitIdx = static_cast<int16_t>(shipUnitIdx);
        cargo->transportChain.nextUnitIdx = oldFirst;
        state.getUnits()[oldFirst].transportChain.prevUnitIdx = static_cast<int16_t>(cargoUnitIdx);
        ship->transportChain.nextUnitIdx = static_cast<int16_t>(cargoUnitIdx);
    } else if (ship->transportChain.prevUnitIdx >= 0 && ship->transportChain.prevUnitIdx < static_cast<int16_t>(state.getUnits().size())) {
        int16_t oldPrev = ship->transportChain.prevUnitIdx;
        cargo->transportChain.nextUnitIdx = static_cast<int16_t>(shipUnitIdx);
        cargo->transportChain.prevUnitIdx = oldPrev;
        state.getUnits()[oldPrev].transportChain.nextUnitIdx = static_cast<int16_t>(cargoUnitIdx);
        ship->transportChain.prevUnitIdx = static_cast<int16_t>(cargoUnitIdx);
    } else {
        ship->transportChain.nextUnitIdx = static_cast<int16_t>(cargoUnitIdx);
        cargo->transportChain.prevUnitIdx = static_cast<int16_t>(shipUnitIdx);
        cargo->transportChain.nextUnitIdx = -1;
    }

    if (wasOnMap) {
        state.updateUnitLayer1Bit(oldCargoX, oldCargoY);
    }
    if (!ship->isInEuropeOrTransit()) {
        state.updateUnitLayer1Bit(ship->x, ship->y);
    }

    // DOS parity: holdsOccupied counts commodity cargo holds only; passengers track capacity via transportChain
    return true;
}

bool MovementSystem::disembarkUnitFromShip(
    GameState& state,
    const Colonize::GameData& gameData,
    int cargoUnitIdx,
    int toX,
    int toY
) {
    if (cargoUnitIdx < 0 || cargoUnitIdx >= static_cast<int>(state.getUnits().size())) return false;
    auto* cargo = state.getUnit(cargoUnitIdx);
    if (!cargo || cargo->type == 0xFF) return false;

    int carrierIdx = getCarrierUnitIndex(state, gameData, cargoUnitIdx);
    if (carrierIdx < 0) return false;
    auto* ship = state.getUnit(carrierIdx);
    if (!ship || ship->type == 0xFF) return false;

    int16_t prevIdx = cargo->transportChain.prevUnitIdx;
    int16_t nextIdx = cargo->transportChain.nextUnitIdx;

    if (prevIdx >= 0 && prevIdx < static_cast<int16_t>(state.getUnits().size())) {
        if (state.getUnits()[prevIdx].transportChain.nextUnitIdx == cargoUnitIdx) {
            state.getUnits()[prevIdx].transportChain.nextUnitIdx = nextIdx;
        } else if (state.getUnits()[prevIdx].transportChain.prevUnitIdx == cargoUnitIdx) {
            state.getUnits()[prevIdx].transportChain.prevUnitIdx = nextIdx;
        }
    }
    if (nextIdx >= 0 && nextIdx < static_cast<int16_t>(state.getUnits().size())) {
        if (state.getUnits()[nextIdx].transportChain.prevUnitIdx == cargoUnitIdx) {
            state.getUnits()[nextIdx].transportChain.prevUnitIdx = prevIdx;
        } else if (state.getUnits()[nextIdx].transportChain.nextUnitIdx == cargoUnitIdx) {
            state.getUnits()[nextIdx].transportChain.nextUnitIdx = prevIdx;
        }
    }

    cargo->transportChain.prevUnitIdx = -1;
    cargo->transportChain.nextUnitIdx = -1;
    cargo->order = UnitActionSystem::kOrderNone;

    if (toX >= 0 && toY >= 0) {
        const int oldX = static_cast<int>(cargo->x);
        const int oldY = static_cast<int>(cargo->y);
        const bool wasOnMap = !cargo->isInEuropeOrTransit();
        cargo->setMapPosition(static_cast<uint16_t>(toX), static_cast<uint16_t>(toY));
        if (wasOnMap) {
            state.updateUnitLayer1Bit(oldX, oldY);
        }
        state.updateUnitLayer1Bit(toX, toY);
    }

    return true;
}

namespace {

bool hasForeignColonyAt(const GameState& state, const Colonize::UnitData& unit, int x, int y) {
    const auto* col = state.getColonyAt(x, y);
    if (!col) {
        return false;
    }
    if (state.isRevolution()) {
        const bool unitIsRef = UnitActionSystem::isREFUnit(state, unit);
        const bool colIsRef = UnitActionSystem::isRefOccupiedColony(state, *col);
        if (unitIsRef && colIsRef) {
            return false;
        }
        if (unitIsRef != colIsRef &&
            (col->nation == unit.owner ||
             (colIsRef && static_cast<int>(unit.owner) == state.getHumanPlayerIndex()))) {
            return true;
        }
    }
    return col->nation != unit.owner;
}

} // namespace

bool MovementSystem::hasForeignUnitAt(
    const GameState& state,
    const Colonize::UnitData& unit,
    int x, int y
) {
    const bool unitIsRef = state.isRevolution() && UnitActionSystem::isREFUnit(state, unit);
    const int refNation = state.isRevolution() ? state.getHeader().kingRefNation : -1;
    for (const auto& other : state.getUnits()) {
        if (&other == &unit || other.type == 0xFF || other.isInEuropeOrTransit()) {
            continue;
        }
        if (other.x != x || other.y != y) {
            continue;
        }
        const bool otherIsRef = state.isRevolution() &&
            (UnitActionSystem::isREFUnit(state, other) ||
             (refNation >= 0 && static_cast<int>(other.owner) == refNation));
        if (state.isRevolution() && (unitIsRef || otherIsRef)) {
            if (unitIsRef != otherIsRef) {
                return true;
            }
            continue;
        }
        if (other.owner != unit.owner) {
            return true;
        }
    }
    return false;
}

bool MovementSystem::canTraverse(
    const GameState& state,
    const Colonize::GameData& gameData,
    const Colonize::UnitData& unit,
    int toX, int toY
) {
    if (toX < 0 || toX >= state.getMapWidth() || toY < 0 || toY >= state.getMapHeight()) {
        return false;
    }

    const bool destWater = isWaterTile(state, toX, toY);
    const bool isNaval = isNavalUnit(gameData, unit.type);

    if (isNaval) {
        if (destWater) {
            return true;
        }
        // TODO: Future improvement: allow naval units to navigate rivers as a configurable gameplay option
        if (state.isRiverNavigationAllowed() && hasRiverAt(state, toX, toY)) {
            return true;
        }
        // Naval units can enter friendly coastal colonies (must be adjacent to water)
        if (const auto* col = state.getColonyAt(toX, toY)) {
            bool isFriendlyColony = (col->nation == unit.owner);
            if (state.isRevolution()) {
                const bool unitIsRef = UnitActionSystem::isREFUnit(state, unit);
                const bool colIsRef = UnitActionSystem::isRefOccupiedColony(state, *col);
                if (unitIsRef && colIsRef) {
                    isFriendlyColony = true;
                } else if (unitIsRef != colIsRef) {
                    isFriendlyColony = false;
                }
            }
            if (isFriendlyColony) {
                for (int ddx = -1; ddx <= 1; ++ddx) {
                    for (int ddy = -1; ddy <= 1; ++ddy) {
                        if (ddx != 0 || ddy != 0) {
                            if (isWaterTile(state, col->x + ddx, col->y + ddy)) {
                                return true;
                            }
                        }
                    }
                }
                return false;
            }
        }
        // European naval units can interact with coastal Indian villages to trade
        // (must be adjacent to water; executeMove keeps the ship on its adjacent water tile
        // and returns MoveResultStatus::EnteredIndianVillage, while findPath forbids routing
        // through intermediate villages).
        if (unit.owner < Colonize::NUM_NATIONS &&
            !UnitActionSystem::isREFUnit(state, unit) &&
            state.getTribeAt(toX, toY) != nullptr) {
            for (int ddx = -1; ddx <= 1; ++ddx) {
                for (int ddy = -1; ddy <= 1; ++ddy) {
                    if ((ddx != 0 || ddy != 0) && isWaterTile(state, toX + ddx, toY + ddy)) {
                        return true;
                    }
                }
            }
            return false;
        }
        return false;
    }

    // Land unit
    if (!destWater) {
        // Wagon trains cannot climb impassable mountains unless a road or colony exists
        if (unit.type == static_cast<uint8_t>(Colonize::UnitType::WagonTrain)) {
            const auto t0 = state.getTile(0, toX, toY);
            const bool isMountain = (t0.full & 0x80) != 0 && (t0.full & 0xC0) != 0xC0;
            if (isMountain && !RoadRenderer::isRoadOrColonyAt(state, toX, toY)) {
                return false;
            }
        }
        return true;
    }

    // Land unit attempting to enter water: can only do so if boarding a friendly transport
    return canBoardTransport(state, gameData, unit, toX, toY);
}

MoveResult MovementSystem::executeMove(
    GameState& state,
    const Colonize::GameData& gameData,
    int unitIndex,
    int toX, int toY
) {
    MoveResult result;
    result.toX = toX;
    result.toY = toY;

    auto* unit = state.getUnit(unitIndex);
    if (!unit || unit->type == 0xFF) {
        result.status = MoveResultStatus::InvalidTarget;
        return result;
    }

    result.fromX = unit->x;
    result.fromY = unit->y;

    // Check bounds & adjacency
    if (toX < 0 || toX >= state.getMapWidth() || toY < 0 || toY >= state.getMapHeight()) {
        result.status = MoveResultStatus::InvalidTarget;
        return result;
    }

    const int dx = std::abs(toX - static_cast<int>(unit->x));
    const int dy = std::abs(toY - static_cast<int>(unit->y));
    if (dx > 1 || dy > 1 || (dx == 0 && dy == 0)) {
        result.status = MoveResultStatus::InvalidTarget;
        return result;
    }

    const int maxSubPoints = getMaxSubPoints(gameData, *unit, state);
    const int remSubPoints = (unit->moves >= maxSubPoints) ? 0 : (maxSubPoints - unit->moves);

    // Movement points check
    if (remSubPoints == 0) {
        result.status = MoveResultStatus::NoMovementPoints;
        return result;
    }

    // Check boarding transport
    int transportIdx = -1;
    if (canBoardTransport(state, gameData, *unit, toX, toY, &transportIdx)) {
        result.subPointsConsumed = remSubPoints;
        unit->moves = static_cast<uint8_t>(maxSubPoints);

        boardUnitOntoShip(state, gameData, unitIndex, transportIdx);

        FogOfWarSystem::revealTilesAround(state, gameData, unitIndex);
        result.status = MoveResultStatus::Boarded;
        return result;
    }

    // Check disembarking from transport
    const int carrierIdx = getCarrierUnitIndex(state, gameData, unitIndex);
    bool didDisembark = false;
    if (carrierIdx >= 0) {
        auto* ship = state.getUnit(carrierIdx);
        if (ship && isNavalUnit(gameData, ship->type) && !isNavalUnit(gameData, unit->type) && !isWaterTile(state, toX, toY)) {
            if (!canTraverse(state, gameData, *unit, toX, toY)) {
                result.status = MoveResultStatus::BlockedTerrain;
                return result;
            }
            const int vIdxCheck = NativeSystem::getVillageIndexAt(state, toX, toY);
            const int cIdxCheck = state.getColonyIndexAt(toX, toY);
            if (hasForeignColonyAt(state, *unit, toX, toY)) {
                result.status = MoveResultStatus::BlockedEnemy;
                result.enteredColonyIndex = cIdxCheck;
                return result;
            }
            const bool enteringVillageCheck =
                (unit->owner < Colonize::NUM_NATIONS && vIdxCheck >= 0);
            if (!enteringVillageCheck && hasForeignUnitAt(state, *unit, toX, toY)) {
                result.status = MoveResultStatus::BlockedEnemy;
                return result;
            }
            if (vIdxCheck >= 0) {
                result.subPointsConsumed = remSubPoints;
                unit->moves = static_cast<uint8_t>(maxSubPoints); // Disembarking/village contact consumes remaining MP
                result.status = MoveResultStatus::EnteredIndianVillage;
                result.villageIndex = vIdxCheck;
                FogOfWarSystem::revealTilesAround(state, gameData, unitIndex);
                return result;
            }
            disembarkUnitFromShip(state, gameData, unitIndex, toX, toY);
            result.subPointsConsumed = remSubPoints;
            unit->moves = static_cast<uint8_t>(maxSubPoints); // Disembarking consumes all remaining MP
            didDisembark = true;

            if (unit->owner < Colonize::NUM_NATIONS &&
                !UnitActionSystem::isREFUnit(state, *unit) &&
                ExplorationSystem::hasRumorAt(state, toX, toY)) {
                result.rumor = ExplorationSystem::resolveRumor(state, gameData, unitIndex, toX, toY);
                result.status = MoveResultStatus::LostCityDiscovered;
                if (result.rumor.type != RumorOutcomeType::UnitVanished &&
                    result.rumor.type != RumorOutcomeType::SacredBurialAmbush) {
                    FogOfWarSystem::revealTilesAround(state, gameData, unitIndex);
                }
                return result;
            }
            if (didDisembark) {
                FogOfWarSystem::revealTilesAround(state, gameData, unitIndex);
                result.status = MoveResultStatus::Disembarked;
                return result;
            }
        }
    }

    // Regular Move: check passability and foreign occupancy before consuming moves
    if (!canTraverse(state, gameData, *unit, toX, toY)) {
        result.status = MoveResultStatus::BlockedTerrain;
        return result;
    }
    if (hasForeignColonyAt(state, *unit, toX, toY)) {
        result.status = MoveResultStatus::BlockedEnemy;
        result.enteredColonyIndex = state.getColonyIndexAt(toX, toY);
        return result;
    }
    const bool enteringVillage =
        (unit->owner < Colonize::NUM_NATIONS && state.getTribeIndexAt(toX, toY) >= 0);
    if (!enteringVillage && hasForeignUnitAt(state, *unit, toX, toY)) {
        result.status = MoveResultStatus::BlockedEnemy;
        return result;
    }

    // Calculate movement cost
    const int moveCost = calculateMovementCost(state, gameData, *unit, unit->x, unit->y, toX, toY);

    // Guaranteed 1-step rule: unit with > 0 moves can ALWAYS make at least one step into passable tile
    if (remSubPoints < moveCost) {
        result.subPointsConsumed = remSubPoints;
        unit->moves = static_cast<uint8_t>(maxSubPoints);
    } else {
        unit->moves = static_cast<uint8_t>(unit->moves + moveCost);
        result.subPointsConsumed = moveCost;
    }

    // For ships, when they move, get the contained units before updating position
    std::vector<int> contained;
    if (isNavalUnit(gameData, unit->type)) {
        contained = getContainedUnits(state, gameData, unitIndex);
    }

    const int fromX = static_cast<int>(unit->x);
    const int fromY = static_cast<int>(unit->y);

    unit->setMapPosition(static_cast<uint16_t>(toX), static_cast<uint16_t>(toY));

    if (NativeSystem::isIndianOwner(unit->owner) && !isWaterTile(state, toX, toY)) {
        TribePlacementSystem::claimUnownedLandForTribe(state, toX, toY, unit->owner);
    }

    // For ships, when they move, the units they contain should be moved with them,
    // not reducing these units' movement points.
    for (int cargoIdx : contained) {
        auto* cargo = state.getUnit(cargoIdx);
        if (cargo && cargo->type != 0xFF) {
            cargo->setMapPosition(static_cast<uint16_t>(toX), static_cast<uint16_t>(toY));
            // Ensure unlinked sentried cargo becomes formally linked to this carrier
            if (cargo->transportChain.prevUnitIdx < 0 && cargo->transportChain.nextUnitIdx < 0) {
                int16_t oldFirst = unit->transportChain.nextUnitIdx;
                cargo->transportChain.prevUnitIdx = static_cast<int16_t>(unitIndex);
                cargo->transportChain.nextUnitIdx = oldFirst;
                if (oldFirst >= 0 && oldFirst < static_cast<int16_t>(state.getUnits().size())) {
                    state.getUnits()[oldFirst].transportChain.prevUnitIdx = static_cast<int16_t>(cargoIdx);
                }
                unit->transportChain.nextUnitIdx = static_cast<int16_t>(cargoIdx);
            }
        }
    }

    state.updateUnitLayer1Bit(fromX, fromY);
    state.updateUnitLayer1Bit(toX, toY);

    // When a boat gets into a friendly colony all the sentry units that it held
    // automatically lose their orders and will be played in the turn.
    if (isNavalUnit(gameData, unit->type)) {
        if (state.getColonyAt(toX, toY) != nullptr && !hasForeignColonyAt(state, *unit, toX, toY)) {
            for (int cargoIdx : contained) {
                auto* cargo = state.getUnit(cargoIdx);
                if (cargo && cargo->type != 0xFF) {
                    if (cargo->order == UnitActionSystem::kOrderSentry) {
                        cargo->order = UnitActionSystem::kOrderNone;
                        cargo->moves = 0;
                    }
                }
            }
        }

        // Check Coastal Fort bombardment on moving enemy ship (Story 6.3 & manual p. 87)
        CombatResult fortRes;
        if (CombatSystem::checkCoastalFortBombardment(state, gameData, unitIndex, toX, toY, &fortRes)) {
            result.wasBombarded = true;
            result.bombardResult = fortRes;
            if (fortRes.defenderLoss == CombatLossType::SunkPrivateer ||
                fortRes.defenderLoss == CombatLossType::DamagedShip) {
                result.status = MoveResultStatus::DamagedByBombardment;
                return result;
            }
            unit = state.getUnit(unitIndex);
            if (!unit) {
                result.status = MoveResultStatus::DamagedByBombardment;
                return result;
            }
        }
    }

    // Check Indian Village
    int vIdx = -1;
    if (unit->owner < 4) {
        vIdx = state.getTribeIndexAt(toX, toY);
    }

    if (vIdx >= 0) {
        result.status = MoveResultStatus::EnteredIndianVillage;
        result.villageIndex = vIdx;
        // Units interacting with a native settlement (e.g. trading, chief audience, missionary work)
        // do NOT occupy the village tile; they remain stationed on the originating adjacent tile.
        unit->setMapPosition(static_cast<uint16_t>(result.fromX), static_cast<uint16_t>(result.fromY));
        for (int cargoIdx : contained) {
            auto* cargo = state.getUnit(cargoIdx);
            if (cargo && cargo->type != 0xFF) {
                cargo->setMapPosition(static_cast<uint16_t>(result.fromX), static_cast<uint16_t>(result.fromY));
            }
        }
        state.updateUnitLayer1Bit(result.fromX, result.fromY);
        state.updateUnitLayer1Bit(toX, toY);
        // Interacting with a native settlement consumes all remaining movement points for the turn
        result.subPointsConsumed = remSubPoints;
        unit->moves = static_cast<uint8_t>(maxSubPoints);
    } else if (unit->owner < Colonize::NUM_NATIONS &&
               !UnitActionSystem::isREFUnit(state, *unit) &&
               ExplorationSystem::hasRumorAt(state, toX, toY)) {
        result.rumor = ExplorationSystem::resolveRumor(state, gameData, unitIndex, toX, toY);
        result.status = MoveResultStatus::LostCityDiscovered;
    } else {
        result.status = MoveResultStatus::Success;
        const int cIdx = state.getColonyIndexAt(toX, toY);
        if (cIdx >= 0 && !hasForeignColonyAt(state, *unit, toX, toY)) {
            result.enteredColonyIndex = cIdx;
        }
        if (isNavalUnit(gameData, unit->type) && !isSeaLane(state, result.fromX, result.fromY) && isSeaLane(state, toX, toY)) {
            result.reachedHighSeas = true;
        }
    }

    // Reveal shroud (unless unit vanished on a Lost City Rumor)
    if (result.rumor.type != RumorOutcomeType::UnitVanished &&
        result.rumor.type != RumorOutcomeType::SacredBurialAmbush) {
        FogOfWarSystem::revealTilesAround(state, gameData, unitIndex);
    }

    return result;
}

std::vector<SDL_Point> MovementSystem::findPath(
    const GameState& state,
    const Colonize::GameData& gameData,
    const Colonize::UnitData& unit,
    int targetX, int targetY
) {
    std::vector<SDL_Point> path;
    if (targetX < 0 || targetX >= state.getMapWidth() || targetY < 0 || targetY >= state.getMapHeight()) {
        return path;
    }
    if (unit.x == targetX && unit.y == targetY) {
        return path;
    }
    if (!canTraverse(state, gameData, unit, targetX, targetY)) {
        return path;
    }

    struct Node {
        int x, y;
        int g, f;
        bool operator>(const Node& other) const { return f > other.f; }
    };

    const int mapW = state.getMapWidth();
    auto coordKey = [mapW](int x, int y) { return y * mapW + x; };

    std::priority_queue<Node, std::vector<Node>, std::greater<Node>> openSet;
    std::unordered_map<int, int> gScore;
    std::unordered_map<int, SDL_Point> cameFrom;

    const int startKey = coordKey(unit.x, unit.y);
    gScore[startKey] = 0;
    const int startH = std::max(std::abs(static_cast<int>(unit.x) - targetX), std::abs(static_cast<int>(unit.y) - targetY));
    openSet.push({unit.x, unit.y, 0, startH});

    const int dxs[] = {-1,  0,  1, -1, 1, -1, 0, 1};
    const int dys[] = {-1, -1, -1,  0, 0,  1, 1, 1};

    while (!openSet.empty()) {
        const Node current = openSet.top();
        openSet.pop();

        if (current.x == targetX && current.y == targetY) {
            // Reconstruct path
            SDL_Point currPoint{targetX, targetY};
            while (currPoint.x != unit.x || currPoint.y != unit.y) {
                path.push_back(currPoint);
                currPoint = cameFrom[coordKey(currPoint.x, currPoint.y)];
            }
            std::reverse(path.begin(), path.end());
            return path;
        }

        const int currentKey = coordKey(current.x, current.y);
        if (current.g > gScore[currentKey]) {
            continue;
        }

        for (int i = 0; i < 8; ++i) {
            const int nx = current.x + dxs[i];
            const int ny = current.y + dys[i];

            if (nx < 0 || nx >= state.getMapWidth() || ny < 0 || ny >= state.getMapHeight()) {
                continue;
            }

            if (!canTraverse(state, gameData, unit, nx, ny)) {
                continue;
            }

            // Land units cannot path THROUGH intermediate water tiles (even if a friendly ship is there);
            // boarding a ship on water is only valid when (nx, ny) is the explicit final destination.
            if (!isNavalUnit(gameData, unit.type) &&
                (nx != targetX || ny != targetY) &&
                isWaterTile(state, nx, ny)) {
                continue;
            }

            // A unit cannot path THROUGH an intermediate Indian village, foreign unit, or foreign colony
            if (nx != targetX || ny != targetY) {
                if (state.getTribeAt(nx, ny) != nullptr ||
                    hasForeignColonyAt(state, unit, nx, ny) ||
                    hasForeignUnitAt(state, unit, nx, ny)) {
                    continue;
                }
            }

            const int stepCost = calculateMovementCost(state, gameData, unit, current.x, current.y, nx, ny);
            const int tentativeG = current.g + stepCost;
            const int neighborKey = coordKey(nx, ny);

            if (gScore.find(neighborKey) == gScore.end() || tentativeG < gScore[neighborKey]) {
                gScore[neighborKey] = tentativeG;
                cameFrom[neighborKey] = {current.x, current.y};
                const int h = std::max(std::abs(nx - targetX), std::abs(ny - targetY));
                openSet.push({nx, ny, tentativeG, tentativeG + h});
            }
        }
    }

    return path;
}

std::vector<SDL_Point> MovementSystem::findPathToAdjacentWater(
    const GameState& state,
    const Colonize::GameData& gameData,
    const Colonize::UnitData& unit,
    int targetX, int targetY
) {
    std::vector<SDL_Point> bestPath;
    if (targetX < 0 || targetX >= state.getMapWidth() || targetY < 0 || targetY >= state.getMapHeight()) {
        return bestPath;
    }
    if (!isNavalUnit(gameData, unit.type)) {
        return bestPath;
    }
    if (!canMakeLandfallAt(state, targetX, targetY, unit.owner)) {
        return bestPath;
    }

    if (isWaterTile(state, unit.x, unit.y) &&
        std::abs(static_cast<int>(unit.x) - targetX) <= 1 &&
        std::abs(static_cast<int>(unit.y) - targetY) <= 1) {
        return bestPath;
    }

    size_t minSteps = std::numeric_limits<size_t>::max();
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0) continue;
            const int nx = targetX + dx;
            const int ny = targetY + dy;
            if (nx >= 0 && nx < state.getMapWidth() && ny >= 0 && ny < state.getMapHeight()) {
                if (isWaterTile(state, nx, ny) && canTraverse(state, gameData, unit, nx, ny)) {
                    auto p = findPath(state, gameData, unit, nx, ny);
                    if (!p.empty() && p.size() < minSteps) {
                        minSteps = p.size();
                        bestPath = std::move(p);
                    }
                }
            }
        }
    }
    return bestPath;
}

SDL_Point MovementSystem::findBestSeaLaneForEurope(
    const GameState& state,
    const Colonize::GameData& gameData,
    const Colonize::UnitData& unit,
    int startX,
    int startY,
    bool useFullTurnMoves
) {
    if (!isNavalUnit(gameData, unit.type)) {
        return {-1, -1};
    }

    const int mapW = state.getMapWidth();
    const int mapH = state.getMapHeight();
    const int sx = (startX >= 0) ? startX : static_cast<int>(unit.x);
    const int sy = (startY >= 0) ? startY : static_cast<int>(unit.y);
    if (sx < 0 || sx >= mapW || sy < 0 || sy >= mapH) {
        return {-1, -1};
    }

    const int maxSub = std::max(kSubPointsPerMove, getMaxSubPoints(gameData, unit, state));
    const int remSub = useFullTurnMoves ? maxSub : getRemainingSubPoints(gameData, unit, state);
    const int firstTurnCap = (remSub > 0) ? std::max(remSub, kSubPointsPerMove) : 0;

    auto calcMapTurns = [firstTurnCap, maxSub](int pathSub) -> int {
        if (pathSub <= 0 || pathSub <= firstTurnCap) {
            return 0;
        }
        return (pathSub - firstTurnCap + maxSub - 1) / maxSub;
    };

    struct Node {
        int g;
        int x;
        int y;
        bool operator>(const Node& other) const { return g > other.g; }
    };

    constexpr int kInf = std::numeric_limits<int>::max();
    constexpr int kMinPossibleTransitTurns = 2;

    std::vector<int> dist(static_cast<size_t>(mapW) * static_cast<size_t>(mapH), kInf);
    std::priority_queue<Node, std::vector<Node>, std::greater<Node>> pq;

    const size_t startIdx = static_cast<size_t>(sy) * static_cast<size_t>(mapW) + static_cast<size_t>(sx);
    dist[startIdx] = 0;
    pq.push({0, sx, sy});

    SDL_Point best{-1, -1};
    int bestTotalTurns = kInf;
    int bestPathSub = kInf;
    int bestTransitTurns = kInf;
    int bestManhattan = kInf;
    int bestAbsDy = kInf;

    constexpr int dxs[] = {-1,  0,  1, -1, 1, -1, 0, 1};
    constexpr int dys[] = {-1, -1, -1,  0, 0,  1, 1, 1};

    while (!pq.empty()) {
        const Node cur = pq.top();
        pq.pop();

        const size_t curIdx = static_cast<size_t>(cur.y) * static_cast<size_t>(mapW) + static_cast<size_t>(cur.x);
        if (cur.g > dist[curIdx]) {
            continue;
        }

        const int mapTurns = calcMapTurns(cur.g);
        if (best.x >= 0) {
            const int minPossibleTotal = mapTurns + kMinPossibleTransitTurns;
            if (minPossibleTotal > bestTotalTurns ||
                (minPossibleTotal == bestTotalTurns && cur.g > bestPathSub)) {
                break;
            }
        }

        if (isSeaLane(state, cur.x, cur.y)) {
            const int transitTurns = calculateTransatlanticTransitTurns(state, gameData, unit, cur.x, cur.y);
            const int totalTurns = mapTurns + transitTurns;
            const int manhattan = std::abs(cur.x - sx) + std::abs(cur.y - sy);
            const int absDy = std::abs(cur.y - sy);

            const bool isBetter =
                (totalTurns < bestTotalTurns) ||
                (totalTurns == bestTotalTurns && cur.g < bestPathSub) ||
                (totalTurns == bestTotalTurns && cur.g == bestPathSub && transitTurns < bestTransitTurns) ||
                (totalTurns == bestTotalTurns && cur.g == bestPathSub && transitTurns == bestTransitTurns && manhattan < bestManhattan) ||
                (totalTurns == bestTotalTurns && cur.g == bestPathSub && transitTurns == bestTransitTurns && manhattan == bestManhattan && absDy < bestAbsDy);

            if (isBetter) {
                best = {cur.x, cur.y};
                bestTotalTurns = totalTurns;
                bestPathSub = cur.g;
                bestTransitTurns = transitTurns;
                bestManhattan = manhattan;
                bestAbsDy = absDy;
            }
        }

        for (int i = 0; i < 8; ++i) {
            const int nx = cur.x + dxs[i];
            const int ny = cur.y + dys[i];
            if (nx < 0 || nx >= mapW || ny < 0 || ny >= mapH) {
                continue;
            }
            if (!canTraverse(state, gameData, unit, nx, ny)) {
                continue;
            }
            if (state.getTribeAt(nx, ny) != nullptr ||
                hasForeignColonyAt(state, unit, nx, ny) ||
                hasForeignUnitAt(state, unit, nx, ny)) {
                continue;
            }

            const int stepCost = calculateMovementCost(state, gameData, unit, cur.x, cur.y, nx, ny);
            const int tentativeG = cur.g + stepCost;
            const size_t nIdx = static_cast<size_t>(ny) * static_cast<size_t>(mapW) + static_cast<size_t>(nx);
            if (tentativeG < dist[nIdx]) {
                dist[nIdx] = tentativeG;
                pq.push({tentativeG, nx, ny});
            }
        }
    }

    return best;
}

} // namespace Viceroy
