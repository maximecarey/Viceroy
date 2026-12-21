#include "UnitActionSystem.h"
#include "MovementSystem.h"
#include "RoadRenderer.h"
#include "models/Colony.h"
#include "colonize/Map.h"
#include <algorithm>
#include <cmath>
#include <climits>
#include <cstring>

namespace Viceroy {

namespace {

void consumePioneerTools(Colonize::UnitData& u) {
    if (u.type == static_cast<uint8_t>(Colonize::UnitType::Pioneer)) {
        int tools = static_cast<int>(u.getPioneerTools());
        tools = (tools >= UnitActionSystem::kToolsPerImprovement)
                    ? (tools - UnitActionSystem::kToolsPerImprovement)
                    : 0;
        if (tools < UnitActionSystem::kToolsPerImprovement) {
            u.setPioneerTools(0);
            u.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
        } else {
            u.setPioneerTools(static_cast<uint8_t>(tools));
        }
    }
}

} // namespace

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
            unit->setGotoTarget(0, 0);
            unit->setGoToEurope(false);
            unit->turnsWorked = 0;
            unit->moves = 0;
            return true;

        default:
            unit->order = order;
            if (order != kOrderGoTo) {
                unit->setGotoTarget(0, 0);
                unit->setGoToEurope(false);
            }
            return true;
    }
}

bool UnitActionSystem::isREFUnit(
    const GameState& state,
    const Colonize::UnitData& unit
) {
    const auto t = static_cast<Colonize::UnitType>(unit.type);
    if (t == Colonize::UnitType::ToryRegular ||
        t == Colonize::UnitType::ToryCavalry) {
        return true;
    }
    if (state.isRevolution() &&
        (t == Colonize::UnitType::Artillery || t == Colonize::UnitType::ManOWar) &&
        unit.royalFlags != 0) {
        return true;
    }
    return false;
}

bool UnitActionSystem::isRefOccupiedColony(
    const GameState& state,
    const Colonize::ColonyData& colony
) {
    return state.isRevolution() && state.getHeader().kingRefNation >= 0 &&
           static_cast<int>(colony.nation) == state.getHeader().kingRefNation;
}

bool UnitActionSystem::isUnitMovable(
    const GameState& state,
    int unitIndex
) {
    const auto* u = state.getUnit(unitIndex);
    if (!u || u->type == 0xFF || u->isInEuropeOrTransit() ||
        isREFUnit(state, *u)) {
        return false;
    }

    const int humanNation = state.getHumanPlayerIndex();
    if (humanNation >= 0 && u->owner != static_cast<uint8_t>(humanNation)) {
        return false;
    }

    const auto* gd = state.getGameData();
    const int maxSubPoints = gd ? MovementSystem::getMaxSubPoints(*gd, *u, state) : 3;
    if (u->moves >= maxSubPoints) {
        return false;
    }

    // Stationary / busy orders
    if (u->order == kOrderSentry ||
        u->order == kOrderTradeRoute ||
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

    // Cycle to next movable unit without consuming moves
    focusNextMovableUnit(state);
    return true;
}

bool UnitActionSystem::skipUnit(GameState& state, int unitIndex) {
    auto* unit = state.getUnit(unitIndex);
    if (!unit || unit->type == 0xFF) {
        return false;
    }

    const auto* gd = state.getGameData();
    const int maxMoves = gd ? MovementSystem::getMaxSubPoints(*gd, *unit, state) : 3;
    unit->order = kOrderNone;
    unit->moves = static_cast<uint8_t>(maxMoves);
    return true;
}

int UnitActionSystem::skipActiveUnit(GameState& state) {
    const int currentActive = state.getActiveUnitIndex();
    if (currentActive < 0 || !skipUnit(state, currentActive)) {
        return -1;
    }
    return focusNextMovableUnit(state);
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
    if (x < 0 || x >= state.getMapWidth() || y <= 0 || y >= state.getMapHeight() - 1) {
        return false;
    }
    if (MovementSystem::isWaterTile(state, x, y)) {
        return false;
    }
    const auto t0 = state.getTile(0, x, y);
    // Clearing can only be done on forested land tiles
    const uint8_t forestBits = t0.full & Colonize::TerrainFeature::ForestMask;
    return forestBits == Colonize::TerrainFeature::LightForest || forestBits == Colonize::TerrainFeature::HeavyForest;
}

bool UnitActionSystem::canPlowField(
    const GameState& state,
    int x, int y
) {
    if (x < 0 || x >= state.getMapWidth() || y <= 0 || y >= state.getMapHeight() - 1) {
        return false;
    }
    if (MovementSystem::isWaterTile(state, x, y)) {
        return false;
    }
    const auto t0 = state.getTile(0, x, y);
    // Cannot be done on mountain tiles (exclude MajorRiver = 0xC0 so Hills + MajorRiver 0xE0 is plowable)
    const bool isMajorRiver = (t0.full & Colonize::TerrainFeature::MajorRiver) == Colonize::TerrainFeature::MajorRiver;
    const bool isMountain = !isMajorRiver && ((t0.full & Colonize::TerrainFeature::Mountain) != 0);
    if (isMountain) {
        return false;
    }
    // Cannot plow a forest tile directly (must clear forest first)
    const uint8_t forestBits = t0.full & Colonize::TerrainFeature::ForestMask;
    const bool isForest = (forestBits == Colonize::TerrainFeature::LightForest || forestBits == Colonize::TerrainFeature::HeavyForest);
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

float UnitActionSystem::getFortificationDefenseBonus(uint8_t order) {
    return (order == kOrderFortified) ? 0.5f : 0.0f;
}

void UnitActionSystem::advanceTurnUnits(
    GameState& state,
    const Colonize::GameData& gameData,
    bool executeHumanGoTo
) {
    auto& units = state.getUnits();
    const int humanNation = state.getHumanPlayerIndex();

    size_t i = 0;
    while (i < units.size()) {
        auto& u = units[i];
        if (u.type == 0xFF || u.isInEuropeOrTransit()) {
            ++i;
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
        const uint8_t turnIncrement = isHardy ? 2 : 1;

        if (u.order == kOrderBuildRoad) {
            u.turnsWorked += turnIncrement;
            if (u.turnsWorked >= kRoadTurnsRequired) {
                // Complete road: set bit 0x08 in Layer 1
                auto t1 = state.getTile(1, u.x, u.y);
                t1.full |= 0x08;
                state.setTile(1, u.x, u.y, t1);

                consumePioneerTools(u);

                u.order = kOrderNone;
                u.turnsWorked = 0;
            }
        } else if (u.order == kOrderClearPlow) {
            if (canClearForest(state, u.x, u.y)) {
                u.turnsWorked += turnIncrement;
                // Clear Forest (8 turns)
                if (u.turnsWorked >= kClearTurnsRequired) {
                    auto t0 = state.getTile(0, u.x, u.y);
                    t0.full &= ~Colonize::TerrainFeature::ForestMask;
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

                    consumePioneerTools(u);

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

                    consumePioneerTools(u);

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
            if (!executeHumanGoTo && humanNation >= 0 && u.owner == static_cast<uint8_t>(humanNation)) {
                ++i;
                continue;
            }
            const int targetX = u.getGotoX();
            const int targetY = u.getGotoY();
            const bool unitGoToEurope = u.isGoToEurope();

            if (unitGoToEurope && MovementSystem::isSeaLane(state, u.x, u.y)) {
                u.setGoToEurope(false);
                u.order = kOrderNone;
                u.setGotoTarget(0, 0);
                if (!(state.isRevolution() && humanNation >= 0 && u.owner == static_cast<uint8_t>(humanNation))) {
                    MovementSystem::sendShipToEurope(state, gameData, static_cast<int>(i));
                }
            } else if (u.x == targetX && u.y == targetY) {
                u.setGoToEurope(false);
                u.order = kOrderNone;
                u.setGotoTarget(0, 0);
            } else {
                auto path = MovementSystem::findPath(state, gameData, u, targetX, targetY);
                if (path.empty()) {
                    // Blocked or unreachable: wake up unit
                    u.setGoToEurope(false);
                    u.order = kOrderNone;
                    u.setGotoTarget(0, 0);
                } else {
                    size_t stepIdx = 0;
                    bool unitRemoved = false;
                    while (stepIdx < path.size()) {
                        const auto* curUnit = state.getUnit(static_cast<int>(i));
                        if (!curUnit || curUnit->type == 0xFF ||
                            !MovementSystem::hasMovesRemaining(gameData, *curUnit, state)) {
                            break;
                        }
                        const auto step = path[stepIdx];
                        const size_t countBefore = units.size();
                        auto res = MovementSystem::executeMove(state, gameData, static_cast<int>(i), step.x, step.y);
                        if (res.rumor.type == RumorOutcomeType::UnitVanished ||
                            res.rumor.type == RumorOutcomeType::SacredBurialAmbush ||
                            units.size() < countBefore) {
                            unitRemoved = true;
                            break;
                        }
                        auto* postUnit = state.getUnit(static_cast<int>(i));
                        if (!postUnit || postUnit->type == 0xFF) {
                            unitRemoved = true;
                            break;
                        }
                        if (res.status != MoveResultStatus::Success &&
                            res.status != MoveResultStatus::Boarded &&
                            res.status != MoveResultStatus::Disembarked &&
                            res.status != MoveResultStatus::LostCityDiscovered) {
                            // Interrupted by enemy / obstacle
                            postUnit->setGoToEurope(false);
                            postUnit->order = kOrderNone;
                            postUnit->setGotoTarget(0, 0);
                            break;
                        }
                        if (unitGoToEurope &&
                            (res.reachedHighSeas || MovementSystem::isSeaLane(state, postUnit->x, postUnit->y))) {
                            postUnit->setGoToEurope(false);
                            postUnit->order = kOrderNone;
                            postUnit->setGotoTarget(0, 0);
                            if (!(state.isRevolution() && humanNation >= 0 && postUnit->owner == static_cast<uint8_t>(humanNation))) {
                                MovementSystem::sendShipToEurope(state, gameData, static_cast<int>(i));
                            }
                            break;
                        }
                        stepIdx++;
                        if (postUnit->x == targetX && postUnit->y == targetY) {
                            postUnit->setGoToEurope(false);
                            postUnit->order = kOrderNone;
                            postUnit->setGotoTarget(0, 0);
                            break;
                        }
                    }

                    if (unitRemoved) {
                        // Index i now points to the shifted next unit; re-process i without incrementing
                        continue;
                    }
                    auto* endUnit = state.getUnit(static_cast<int>(i));
                    if (endUnit && endUnit->type != 0xFF) {
                        if (endUnit->x == targetX && endUnit->y == targetY) {
                            endUnit->setGoToEurope(false);
                            endUnit->order = kOrderNone;
                            endUnit->setGotoTarget(0, 0);
                        } else if (endUnit->order == kOrderGoTo) {
                            // Exhaust remaining moves for the turn so it doesn't get focused
                            const int maxSub = MovementSystem::getMaxSubPoints(gameData, *endUnit, state);
                            endUnit->moves = static_cast<uint8_t>(maxSub);
                        }
                    }
                }
            }
        }
        ++i;
    }

    // 5. Units on boats on the map without orders automatically switch to sentry at the end of the turn
    for (size_t uIdx = 0; uIdx < units.size(); ++uIdx) {
        auto& u = units[uIdx];
        if (u.type == 0xFF || u.isInEuropeOrTransit()) continue;
        if (u.order == kOrderNone) {
            if (MovementSystem::getCarrierUnitIndex(state, gameData, static_cast<int>(uIdx)) >= 0) {
                u.order = kOrderSentry;
            }
        }
    }
}

bool UnitActionSystem::isCoastalTile(const GameState& state, int x, int y) {
    Colonize::ColonyData col{};
    col.x = static_cast<uint16_t>(x);
    col.y = static_cast<uint16_t>(y);
    return Colony::isCoastal(col, state);
}

UnitActionSystem::FoundColonyCheckResult UnitActionSystem::checkColonyFoundingEligibility(
    const GameState& state,
    int unitIndex,
    const Colonize::GameData* gameData
) {
    FoundColonyCheckResult result;
    const auto* u = state.getUnit(unitIndex);
    if (!u || u->type == 0xFF) {
        result.status = FoundColonyStatus::NotAColonist;
        return result;
    }

    // Only colonial land colonist / military units can found colonies
    // (excludes ToryRegular, ToryCavalry, wagon trains, treasure, ships, artillery, and braves)
    if (u->type > 9 ||
        u->type == static_cast<uint8_t>(Colonize::UnitType::ToryRegular) ||
        u->type == static_cast<uint8_t>(Colonize::UnitType::ToryCavalry)) {
        result.status = FoundColonyStatus::NotAColonist;
        return result;
    }

    // Embarked units cannot build colonies (even when gameData is not provided)
    const int carrierIdx = gameData
        ? MovementSystem::getCarrierUnitIndex(state, *gameData, unitIndex)
        : MovementSystem::getCarrierUnitIndex(state, unitIndex);
    if (carrierIdx >= 0) {
        result.status = FoundColonyStatus::NotAColonist;
        return result;
    }

    const int x = u->x;
    const int y = u->y;

    // Check if water tile
    if (MovementSystem::isWaterTile(state, x, y)) {
        result.status = FoundColonyStatus::AtSea;
        return result;
    }

    // Check if mountain tile (exclude MajorRiver = 0xC0 so Hills + MajorRiver 0xE0 can host a colony)
    const auto t0 = state.getTile(0, x, y);
    const bool isMajorRiver = (t0.full & Colonize::TerrainFeature::MajorRiver) == Colonize::TerrainFeature::MajorRiver;
    const bool isMountain = !isMajorRiver && ((t0.full & Colonize::TerrainFeature::Mountain) != 0);
    if (isMountain) {
        result.status = FoundColonyStatus::OnMountain;
        return result;
    }

    // Cannot found a colony directly on an Indian settlement tile
    if (state.getTribeAt(x, y) != nullptr) {
        result.status = FoundColonyStatus::TooNearColony;
        return result;
    }

    // Check distance to existing colonies (must be >= 2 tiles away, i.e. not within 8 adjacent squares)
    for (const auto& col : state.getColonies()) {
        if (std::abs(col.x - x) <= 1 && std::abs(col.y - y) <= 1) {
            result.status = FoundColonyStatus::TooNearColony;
            result.nearestColonyName = std::string(col.name);
            return result;
        }
    }

    // Check max colony limit
    if (!state.canCreateColony()) {
        result.status = FoundColonyStatus::MaxColoniesReached;
        return result;
    }

    // Check coastal status
    result.isCoastal = isCoastalTile(state, x, y);

    // Check Indian land claim on layer 2
    const uint8_t l2 = state.getTile(2, x, y).full;
    const int owner = (l2 >> 4) & 0x0F;
    if (owner >= 4 && owner <= 11) {
        result.isOnIndianLand = true;
        result.indianTribeId = owner - 4;
    }

    result.status = FoundColonyStatus::Ok;
    return result;
}

int UnitActionSystem::executeFoundColony(
    GameState& state,
    int unitIndex,
    const std::string& colonyName,
    const Colonize::GameData* /*gameData*/
) {
    if (!state.canCreateColony()) {
        return -1;
    }
    const auto* u = state.getUnit(unitIndex);
    if (!u) return -1;

    const int nation = u->owner;
    const int x = u->x;
    const int y = u->y;
    const uint8_t unitType = u->type;
    const uint8_t profession = u->profession;
    const uint8_t pioneerTools = u->getPioneerTools();

    // Remove unit from state
    state.removeUnit(unitIndex);

    // Initialize new colony data
    Colonize::ColonyData col{};
    col.nation = static_cast<uint8_t>(nation);
    col.x = static_cast<uint16_t>(x);
    col.y = static_cast<uint16_t>(y);
    std::strncpy(col.name, colonyName.c_str(), 23);
    col.name[23] = '\0';
    col.population = 1;
    col.rebelDividend = 0;
    col.rebelDivisor = 100;

    // Base profession of founding colonist
    col.profession[0] = profession;
    col.occupation[0] = 0; // Center tile / farming

    for (int i = 1; i < 32; ++i) {
        col.profession[i] = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
        col.occupation[i] = 255;
    }
    for (int t = 0; t < 8; ++t) {
        col.tiles[t] = -1;
    }
    for (int s = 0; s < 3; ++s) {
        col.schoolSlots[s].teacherIdx = 255;
        col.schoolSlots[s].studentIdx = 255;
        col.schoolSlots[s].turnsWorked = 0;
        col.schoolSlots[s].turnsRequired = 0;
    }

    // Default starting buildings: Town Hall, Carpenter's Shop, Blacksmith's House, and craft houses
    col.buildings.townHall = 1;
    col.buildings.carpentersShop = 1;
    col.buildings.blacksmithsHouse = 1;
    col.buildings.weaversHouse = 1;
    col.buildings.tobacconistsHouse = 1;
    col.buildings.rumDistillersHouse = 1;
    col.buildings.furTradersHouse = 1;
    {
        uint16_t defaultMask = Colonize::CUSTOM_HOUSE_DEFAULT_MASK;
        std::memcpy(&col.customHouse, &defaultMask, sizeof(uint16_t));
    }

    // Default initial stock: 10 food
    col.stock[static_cast<int>(Colonize::CargoType::Food)] = 10;

    // Deposit any equipment from the founding unit
    if (unitType == static_cast<uint8_t>(Colonize::UnitType::Pioneer)) {
        col.stock[static_cast<int>(Colonize::CargoType::Tools)] +=
            static_cast<int16_t>(pioneerTools > 0 ? pioneerTools : 100);
    } else if (unitType == static_cast<uint8_t>(Colonize::UnitType::Soldier)) {
        col.stock[static_cast<int>(Colonize::CargoType::Muskets)] += 50;
    } else if (unitType == static_cast<uint8_t>(Colonize::UnitType::Dragoon)) {
        col.stock[static_cast<int>(Colonize::CargoType::Muskets)] += 50;
        col.stock[static_cast<int>(Colonize::CargoType::Horses)] += 50;
    } else if (unitType == static_cast<uint8_t>(Colonize::UnitType::Scout)) {
        col.stock[static_cast<int>(Colonize::CargoType::Horses)] += 50;
    }

    // Clear any forest on the founded colony tile (Layer 0 land tiles only)
    auto foundTile0 = state.getTile(0, x, y);
    if (!Colonize::isWaterTile(foundTile0.full) && !Colonize::isArcticTile(foundTile0.full)) {
        foundTile0.full &= static_cast<uint8_t>(~Colonize::TerrainFeature::ForestMask);
        state.setTile(0, x, y, foundTile0);
    }

    if (nation >= 0 && nation < Colonize::NUM_NATIONS) {
        auto& player = state.getPlayer(nation);
        if (player.foundedColonies < 255) {
            player.foundedColonies++;
        }
    }

    // Clear Indian land claim on tile and assign to colony nation in layer 2
    auto t2 = state.getTile(2, x, y);
    t2.full = (t2.full & 0x0F) | (static_cast<uint8_t>(nation) << 4);
    state.setTile(2, x, y, t2);

    if (isCoastalTile(state, x, y)) {
        col.statusFlags |= Colony::kColonyFlagCoastalPort;
        col.buildingInProduction = 6; // Docks (DOS VICEROY.EXE:0x2ECEA)
    } else {
        col.buildingInProduction = 15; // Warehouse (DOS VICEROY.EXE:0x2ECDF)
    }

    // Automatically assign founding colonist to a role in the colony
    Colony::autoAssignFoundingCitizen(col, state, state.getGameData());

    int newIdx = state.addColony(col);
    return newIdx;
}

bool UnitActionSystem::canPillage(const GameState& state, int x, int y) {
    if (x < 0 || x >= state.getMapWidth() || y < 0 || y >= state.getMapHeight()) {
        return false;
    }
    if (MovementSystem::isWaterTile(state, x, y)) {
        return false;
    }
    for (const auto& col : state.getColonies()) {
        if (col.x == x && col.y == y) {
            return false;
        }
    }
    const auto t1 = state.getTile(1, x, y);
    return (t1.full & (0x08 | 0x20 | 0x40)) != 0;
}

bool UnitActionSystem::executePillage(
    GameState& state,
    const Colonize::GameData& gameData,
    int unitIndex
) {
    auto* u = state.getUnit(unitIndex);
    if (!u || u->type == 0xFF || u->isInEuropeOrTransit()) {
        return false;
    }
    if (!canPillage(state, u->x, u->y)) {
        return false;
    }
    auto t1 = state.getTile(1, u->x, u->y);
    if ((t1.full & (0x20 | 0x40)) != 0) {
        t1.full &= static_cast<uint8_t>(~(0x20 | 0x40));
    } else if ((t1.full & 0x08) != 0) {
        t1.full &= static_cast<uint8_t>(~0x08);
    }
    state.setTile(1, u->x, u->y, t1);
    const int maxSub = MovementSystem::getMaxSubPoints(gameData, *u, state);
    u->moves = static_cast<uint8_t>(std::max(0, maxSub));
    return true;
}

void UnitActionSystem::configureEuropeDockUnitType(
    Colonize::UnitData& unit,
    uint8_t profession
) {
    unit.profession = profession;
    switch (static_cast<Colonize::Profession>(profession)) {
        case Colonize::Profession::JesuitMissionary:
            unit.type = static_cast<uint8_t>(Colonize::UnitType::Missionary);
            break;
        case Colonize::Profession::HardyPioneer:
            unit.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
            unit.setPioneerTools(100);
            break;
        case Colonize::Profession::VeteranSoldier:
            unit.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
            break;
        case Colonize::Profession::SeasonedScout:
            unit.type = static_cast<uint8_t>(Colonize::UnitType::Scout);
            break;
        case Colonize::Profession::VeteranDragoon:
            unit.type = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
            break;
        default:
            unit.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
            break;
    }
}

} // namespace Viceroy
