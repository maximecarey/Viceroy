#include "UnitActionSystem.h"
#include "MovementSystem.h"
#include "RoadRenderer.h"
#include "colonize/Map.h"
#include <algorithm>
#include <cmath>
#include <climits>

namespace Viceroy {

bool UnitActionSystem::setUnitOrder(
    GameState& state,
    int unitIndex,
    uint8_t order
) {
    auto* unit = state.getUnit(unitIndex);
    if (!unit || unit->type == 0xFF) {
        return false;
    }

    const auto* gd = state.getGameData();
    const int maxMoves = gd ? MovementSystem::getMaxSubPoints(*gd, unit->type) : 3;

    // The only order you can give to a unit on a boat at sea is sentry
    const bool onBoat = gd ? (MovementSystem::getCarrierUnitIndex(state, *gd, unitIndex) >= 0)
                           : (MovementSystem::getCarrierUnitIndex(state, unitIndex) >= 0);
    const bool atSea = MovementSystem::isWaterTile(state, unit->x, unit->y);
    if (onBoat && atSea) {
        if (order != kOrderSentry && order != kOrderNone) {
            return false;
        }
    }

    switch (order) {
        case kOrderFortify:
            if (gd && MovementSystem::isNavalUnit(*gd, unit->type)) {
                return false;
            }
            unit->order = kOrderFortify;
            unit->moves = static_cast<uint8_t>(maxMoves);
            return true;

        case kOrderSentry:
            unit->order = kOrderSentry;
            unit->moves = static_cast<uint8_t>(maxMoves);
            return true;

        case kOrderBuildRoad: {
            // Must be on land, not already road, and must be Pioneer
            const bool isWater = MovementSystem::isWaterTile(state, unit->x, unit->y);
            if (isWater || RoadRenderer::isRoadAt(state, unit->x, unit->y)) {
                return false;
            }
            if (unit->type != static_cast<uint8_t>(Colonize::UnitType::Pioneer)) {
                return false;
            }
            unit->order = kOrderBuildRoad;
            unit->turnsWorked = 0;
            unit->moves = static_cast<uint8_t>(maxMoves);
            return true;
        }

        case kOrderClearPlow: {
            if (unit->type != static_cast<uint8_t>(Colonize::UnitType::Pioneer)) {
                return false;
            }
            const bool canClear = canClearForest(state, unit->x, unit->y);
            const bool canPlow = canPlowField(state, unit->x, unit->y);
            if (!canClear && !canPlow) {
                return false;
            }
            unit->order = kOrderClearPlow;
            unit->turnsWorked = 0;
            unit->moves = static_cast<uint8_t>(maxMoves);
            return true;
        }

        case kOrderNone:
            unit->order = kOrderNone;
            unit->turnsWorked = 0;
            unit->moves = 0;
            return true;

        default:
            unit->order = order;
            return true;
    }
}

bool UnitActionSystem::isUnitMovable(
    const GameState& state,
    int unitIndex
) {
    const auto* u = state.getUnit(unitIndex);
    if (!u || u->type == 0xFF) {
        return false;
    }

    const int humanNation = state.getHumanPlayerIndex();
    if (humanNation >= 0 && u->owner != static_cast<uint8_t>(humanNation)) {
        return false;
    }

    const auto* gd = state.getGameData();
    const int maxSubPoints = gd ? MovementSystem::getMaxSubPoints(*gd, u->type) : 3;
    if (u->moves >= maxSubPoints) {
        return false;
    }

    // Stationary / busy orders
    if (u->order == kOrderSentry ||
        u->order == kOrderFortify ||
        u->order == kOrderFortified ||
        u->order == kOrderClearPlow ||
        u->order == kOrderBuildRoad ||
        u->order == kOrderGoTo) {
        return false;
    }

    return true;
}

int UnitActionSystem::focusNextMovableUnit(GameState& state) {
    const auto& units = state.getUnits();
    if (units.empty()) {
        state.setActiveUnitIndex(-1);
        return -1;
    }

    const int currentActive = state.getActiveUnitIndex();
    const int count = static_cast<int>(units.size());

    for (int step = 1; step <= count; ++step) {
        const int idx = (currentActive + step) % count;
        if (isUnitMovable(state, idx)) {
            state.setActiveUnitIndex(idx);
            state.setActiveUnitMapPosition(units[idx].x, units[idx].y);
            return idx;
        }
    }

    // If currently active unit is still movable, keep it
    if (currentActive >= 0 && isUnitMovable(state, currentActive)) {
        return currentActive;
    }

    // No movable units left this turn
    state.setActiveUnitIndex(-1);
    return -1;
}

bool UnitActionSystem::waitActiveUnit(GameState& state) {
    const int currentActive = state.getActiveUnitIndex();
    if (currentActive < 0) {
        return false;
    }

    // Cycle to next movable unit
    focusNextMovableUnit(state);
    return true;
}

bool UnitActionSystem::disbandUnit(
    GameState& state,
    int unitIndex
) {
    if (unitIndex < 0 || unitIndex >= static_cast<int>(state.getUnits().size())) {
        return false;
    }

    state.removeUnit(unitIndex);
    return true;
}

int UnitActionSystem::findNearestFriendlyColony(
    const GameState& state,
    int nation,
    int x, int y
) {
    const auto& colonies = state.getColonies();
    int bestIndex = -1;
    int bestDist = INT_MAX;

    for (int i = 0; i < static_cast<int>(colonies.size()); ++i) {
        const auto& col = colonies[i];
        if (col.nation == static_cast<uint8_t>(nation)) {
            const int dist = std::abs(static_cast<int>(col.x) - x) + std::abs(static_cast<int>(col.y) - y);
            if (dist < bestDist) {
                bestDist = dist;
                bestIndex = i;
            }
        }
    }

    return bestIndex;
}

bool UnitActionSystem::canClearForest(
    const GameState& state,
    int x, int y
) {
    if (x < 0 || x >= Colonize::MAP_WIDTH || y <= 0 || y >= Colonize::MAP_HEIGHT - 1) {
        return false;
    }
    if (MovementSystem::isWaterTile(state, x, y)) {
        return false;
    }
    const auto t0 = state.getTile(0, x, y);
    // Clearing can only be done on forested land tiles
    return (t0.full & 0x08) != 0 && (t0.full & 0x10) == 0;
}

bool UnitActionSystem::canPlowField(
    const GameState& state,
    int x, int y
) {
    if (x < 0 || x >= Colonize::MAP_WIDTH || y <= 0 || y >= Colonize::MAP_HEIGHT - 1) {
        return false;
    }
    if (MovementSystem::isWaterTile(state, x, y)) {
        return false;
    }
    const auto t0 = state.getTile(0, x, y);
    // Cannot be done on mountain tiles
    const bool isMountain = ((t0.full & 0xA0) == 0xA0) || ((t0.full & 0x80) != 0 && (t0.full & 0x40) == 0);
    if (isMountain) {
        return false;
    }
    // Cannot plow a forest tile directly (must clear forest first)
    const bool isForest = (t0.full & 0x08) != 0 && (t0.full & 0x10) == 0;
    if (isForest) {
        return false;
    }
    // Cannot plow already plowed tile
    const auto t1 = state.getTile(1, x, y);
    if ((t1.full & 0x60) != 0) {
        return false;
    }
    return true;
}

void UnitActionSystem::advanceTurnUnits(
    GameState& state,
    const Colonize::GameData& gameData
) {
    auto& units = state.getUnits();

    for (size_t i = 0; i < units.size(); ++i) {
        auto& u = units[i];
        if (u.type == 0xFF) {
            continue;
        }

        // 1. Reset movement points: in Colonization, unit.moves tracks accumulated sub-points spent.
        // A fresh turn resets accumulated sub-points to 0.
        u.moves = 0;

        // 2. Advance Fortifying -> Fortified
        if (u.order == kOrderFortify) {
            u.order = kOrderFortified;
        }

        // 3. Advance Pioneer terrain improvements
        const bool isHardy = (u.profession == static_cast<uint8_t>(Colonize::Profession::HardyPioneer));
        const int turnIncrement = isHardy ? 2 : 1;

        if (u.order == kOrderBuildRoad) {
            u.turnsWorked += turnIncrement;
            if (u.turnsWorked >= kRoadTurnsRequired) {
                // Complete road: set bit 0x10 in Layer 1
                auto t1 = state.getTile(1, u.x, u.y);
                t1.full |= 0x10;
                state.setTile(1, u.x, u.y, t1);

                // Deduct 20 tools / revert pioneer if tools exhausted
                if (u.type == static_cast<uint8_t>(Colonize::UnitType::Pioneer)) {
                    u.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
                    u.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
                }

                u.order = kOrderNone;
                u.turnsWorked = 0;
            }
        } else if (u.order == kOrderClearPlow) {
            if (canClearForest(state, u.x, u.y)) {
                u.turnsWorked += turnIncrement;
                // Clear Forest (8 turns)
                if (u.turnsWorked >= kClearTurnsRequired) {
                    auto t0 = state.getTile(0, u.x, u.y);
                    t0.forest = 0;
                    state.setTile(0, u.x, u.y, t0);

                    // Deliver 20 lumber to nearest friendly colony warehouse
                    const int nearestCol = findNearestFriendlyColony(state, u.owner, u.x, u.y);
                    if (nearestCol >= 0) {
                        auto* col = state.getColony(nearestCol);
                        if (col) {
                            const int lumberIndex = static_cast<int>(Colonize::CargoType::Lumber);
                            col->stock[lumberIndex] = static_cast<int16_t>(
                                std::min(300, col->stock[lumberIndex] + kClearLumberYield)
                            );
                        }
                    }

                    // Revert pioneer
                    if (u.type == static_cast<uint8_t>(Colonize::UnitType::Pioneer)) {
                        u.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
                        u.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
                    }

                    u.order = kOrderNone;
                    u.turnsWorked = 0;
                }
            } else if (canPlowField(state, u.x, u.y)) {
                u.turnsWorked += turnIncrement;
                // Plow Field (5 turns)
                if (u.turnsWorked >= kPlowTurnsRequired) {
                    auto t1 = state.getTile(1, u.x, u.y);
                    t1.full |= (0x20 | 0x40); // Plow bit (0x20) and improvement bit (0x40)
                    state.setTile(1, u.x, u.y, t1);

                    // Revert pioneer
                    if (u.type == static_cast<uint8_t>(Colonize::UnitType::Pioneer)) {
                        u.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
                        u.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
                    }

                    u.order = kOrderNone;
                    u.turnsWorked = 0;
                }
            } else {
                // Invalid tile for clearing or plowing; cancel order
                u.order = kOrderNone;
                u.turnsWorked = 0;
            }
        }

        // 4. Advance Multi-Turn Movement (Go To)
        if (u.order == kOrderGoTo) {
            const int targetX = u.getGotoX();
            const int targetY = u.getGotoY();

            if (u.x == targetX && u.y == targetY) {
                u.order = kOrderNone;
                u.setGotoTarget(0, 0);
            } else {
                auto path = MovementSystem::findPath(state, gameData, u, targetX, targetY);
                if (path.empty()) {
                    // Blocked or unreachable: wake up unit
                    u.order = kOrderNone;
                    u.setGotoTarget(0, 0);
                } else {
                    size_t stepIdx = 0;
                    while (stepIdx < path.size() && MovementSystem::hasMovesRemaining(gameData, u)) {
                        const auto step = path[stepIdx];
                        auto res = MovementSystem::executeMove(state, gameData, static_cast<int>(i), step.x, step.y);
                        if (res.status != MoveResultStatus::Success &&
                            res.status != MoveResultStatus::Boarded &&
                            res.status != MoveResultStatus::Disembarked &&
                            res.status != MoveResultStatus::LostCityDiscovered) {
                            // Interrupted by enemy / obstacle
                            u.order = kOrderNone;
                            u.setGotoTarget(0, 0);
                            break;
                        }
                        stepIdx++;
                        if (u.x == targetX && u.y == targetY) {
                            u.order = kOrderNone;
                            u.setGotoTarget(0, 0);
                            break;
                        }
                    }

                    if (u.x == targetX && u.y == targetY) {
                        u.order = kOrderNone;
                        u.setGotoTarget(0, 0);
                    } else if (u.order == kOrderGoTo) {
                        // Exhaust remaining moves for the turn so it doesn't get focused
                        const int maxSub = MovementSystem::getMaxSubPoints(gameData, u.type);
                        u.moves = static_cast<uint8_t>(maxSub);
                    }
                }
            }
        }
    }

    // 5. Units on boats without orders automatically switch to sentry at the end of the turn
    for (size_t i = 0; i < units.size(); ++i) {
        auto& u = units[i];
        if (u.type == 0xFF) continue;
        if (u.order == kOrderNone) {
            if (MovementSystem::getCarrierUnitIndex(state, gameData, static_cast<int>(i)) >= 0) {
                u.order = kOrderSentry;
            }
        }
    }
}

} // namespace Viceroy
