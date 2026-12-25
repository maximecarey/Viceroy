#include "ClassicColonyGovernor.h"
#include "../CombatSystem.h"
#include "../GameState.h"
#include "../MovementSystem.h"
#include "../NativeSystem.h"
#include "../UnitActionSystem.h"
#include "../../models/Colony.h"
#include <algorithm>
#include <array>
#include <vector>

namespace Viceroy::AI {

namespace {

bool isInAvailableList(const std::vector<int>& available, int proj) {
    return std::find(available.begin(), available.end(), proj) != available.end();
}

int countOwnedPioneers(const GameState& state, int nation) {
    int count = 0;
    for (const auto& u : state.getUnits()) {
        if (static_cast<int>(u.owner) == nation &&
            u.type == static_cast<uint8_t>(Colonize::UnitType::Pioneer)) {
            ++count;
        }
    }
    return count;
}

int countContinentWagons(const GameState& state, const AIBlackboard& bb, int nation, int continentId) {
    int count = 0;
    for (const auto& u : state.getUnits()) {
        if (static_cast<int>(u.owner) == nation &&
            u.type == static_cast<uint8_t>(Colonize::UnitType::WagonTrain) &&
            bb.getContinentId(u.x, u.y) == continentId) {
            ++count;
        }
    }
    return count;
}

int getColonyContinentEnemyThreat(
    const GameState& state,
    const AIBlackboard& bb,
    int nation,
    int continentId
) {
    int threat = 0;
    if (nation >= 0 && nation < 4) {
        for (const auto& cs : bb.nations[nation].continents) {
            if (cs.continentId == continentId) {
                threat = std::max(threat, cs.enemyStrength);
            }
        }
    }
    if (threat > 0) {
        return threat;
    }
    // Fallback direct scan so standalone/turn-1 governColony sees continental enemies immediately
    for (const auto& u : state.getUnits()) {
        if (u.type == 0xFF || u.isInEuropeOrTransit()) continue;
        if (static_cast<int>(u.owner) == nation || u.owner >= 4) continue;
        if (bb.getContinentId(u.x, u.y) == continentId &&
            CombatSystem::isAtWar(state, static_cast<uint8_t>(nation), u.owner)) {
            ++threat;
        }
    }
    return threat;
}

} // namespace

void ClassicColonyGovernor::governColony(
    AIContext& ctx,
    int nation,
    int colonyIndex,
    const IEuropeanPersonality& personality
) {
    auto* colony = ctx.state.getColony(colonyIndex);
    if (!colony || static_cast<int>(colony->nation) != nation || colony->population == 0) {
        return;
    }

    considerLocalEquipping(ctx, nation, colonyIndex, personality);
    colony = ctx.state.getColony(colonyIndex);
    if (!colony || static_cast<int>(colony->nation) != nation || colony->population == 0) {
        return;
    }

    reassignCitizens(ctx, nation, colonyIndex, personality);

    // Ensure valid construction project queued
    const auto available = Colony::getAvailableConstructionProjects(*colony, ctx.state, &ctx.gameData);
    bool currentValid = (colony->buildingInProduction != 255) &&
                        isInAvailableList(available, static_cast<int>(colony->buildingInProduction));
    if (!currentValid) {
        int nextProj = selectNextBuildingProject(ctx, nation, colonyIndex, personality);
        if (nextProj >= 0) {
            colony->buildingInProduction = static_cast<uint8_t>(nextProj);
        }
    }

    considerRushBuy(ctx, nation, colonyIndex, personality);
}

void ClassicColonyGovernor::reassignCitizens(
    AIContext& ctx,
    int nation,
    int colonyIndex,
    const IEuropeanPersonality& personality
) const {
    auto* colony = ctx.state.getColony(colonyIndex);
    if (!colony || colony->population == 0) return;

    const int pop = std::min<int>(colony->population, 32);

    // Pull all citizens off non-school worked slots while preserving active school apprenticeships
    for (int t = 0; t < 8; ++t) {
        colony->tiles[t] = -1;
    }
    std::vector<bool> assigned(static_cast<size_t>(pop), false);
    for (int c = 0; c < pop; ++c) {
        colony->occupation[c] = 255;
    }
    const int schoolCap = Colony::getSchoolCapacity(*colony);
    for (int s = 0; s < 3; ++s) {
        auto& slot = colony->schoolSlots[s];
        const bool validPair = (s < schoolCap) &&
                               (slot.teacherIdx < pop) &&
                               (slot.studentIdx < pop) &&
                               (slot.teacherIdx != slot.studentIdx) &&
                               !assigned[slot.teacherIdx] &&
                               !assigned[slot.studentIdx];
        if (validPair) {
            assigned[slot.teacherIdx] = true;
            colony->occupation[slot.teacherIdx] = 18; // Teacher (schoolhouse, matches Colony/TurnSystem)
            // Students retain their schoolSlots[s].studentIdx apprenticeship while working a normal job
        } else {
            slot.teacherIdx = 255;
            slot.studentIdx = 255;
            slot.turnsWorked = 0;
            slot.turnsRequired = 0;
        }
    }

    const int targetFood = pop * 2 + personality.getProfile().minFoodSurplusTarget;

    auto currentGrossFood = [&]() {
        return Colony::calculateGrossFoodProduction(*colony, ctx.state, &ctx.gameData);
    };

    // Pass 1: Guarantee food self-sufficiency (food surplus >= minFoodSurplusTarget)
    while (currentGrossFood() < targetFood) {
        int bestCit = -1;
        int bestTile = -1;
        uint8_t bestJob = 0;
        int bestYield = 0;

        for (int c = 0; c < pop; ++c) {
            if (assigned[c]) continue;
            uint8_t prof = colony->profession[c];
            for (int t = 0; t < 8; ++t) {
                if (colony->tiles[t] != -1) continue;
                for (uint8_t job : {uint8_t{0}, uint8_t{8}}) {
                    if (!Colony::canAssignToTile(*colony, t, c, ctx.state, &ctx.gameData)) {
                        continue;
                    }
                    // Verify land vs water tile match
                    int dx = 0, dy = 0;
                    Colony::getOffsetFromTileIndex(t, dx, dy);
                    int tx = colony->x + dx;
                    int ty = colony->y + dy;
                    const bool isWater = MovementSystem::isWaterTile(ctx.state, tx, ty);
                    if (isWater && job != 8) continue;
                    if (!isWater && job != 0) continue;

                    auto yld = Colony::calculatePotentialWorkedTileYield(
                        *colony, t, job, prof, ctx.state, &ctx.gameData);
                    int bonus = (prof == job) ? 10 : 0;
                    if (yld.count > 0 && (yld.count * 10 + bonus) > bestYield) {
                        bestYield = yld.count * 10 + bonus;
                        bestCit = c;
                        bestTile = t;
                        bestJob = job;
                    }
                }
            }
        }

        if (bestCit < 0) break;
        Colony::assignToTile(*colony, bestTile, bestCit, ctx.state, &ctx.gameData);
        colony->occupation[bestCit] = bestJob;
        assigned[bestCit] = true;
    }

    // Pass 2: Place high-impact indoor specialists & essential infrastructure labor
    auto tryAssignIndoor = [&](int citIdx, uint8_t occ) -> bool {
        if (!Colony::canAssignToBuilding(*colony, occ)) return false;
        int prod = Colony::calculateIndoorWorkerProduction(
            *colony, occ, colony->profession[citIdx], ctx.state, &ctx.gameData);
        if (prod <= 0) return false;
        Colony::assignToBuilding(*colony, citIdx, occ);
        assigned[citIdx] = true;
        return true;
    };

    // Match experts to their matching indoor stations first
    for (int c = 0; c < pop; ++c) {
        if (assigned[c]) continue;
        uint8_t prof = colony->profession[c];
        if (prof >= 9 && prof <= 17) {
            tryAssignIndoor(c, prof);
        }
    }

    // Ensure a Town Hall Statesman if Rebel % < 50 or personality prioritizes Founding Fathers
    const uint64_t rebelDiv = static_cast<uint64_t>(colony->rebelDivisor);
    const int rebelPct = (rebelDiv > 0)
                             ? static_cast<int>((static_cast<uint64_t>(colony->rebelDividend) * 100ULL) / rebelDiv)
                             : 0;
    if (personality.getProfile().prioritizeFoundingFathers || rebelPct < 50) {
        for (int c = 0; c < pop; ++c) {
            if (assigned[c]) continue;
            if (tryAssignIndoor(c, 17)) break;
        }
    }

    // Ensure at least one Carpenter if constructing a project and colony has lumber or can harvest lumber
    if (colony->buildingInProduction != 255 && pop >= 2) {
        bool hasCarp = false;
        for (int c = 0; c < pop; ++c) {
            if (assigned[c] && colony->occupation[c] == 13) {
                hasCarp = true;
                break;
            }
        }
        if (!hasCarp) {
            for (int c = 0; c < pop; ++c) {
                if (assigned[c]) continue;
                if (tryAssignIndoor(c, 13)) break;
            }
        }
    }

    // Pass 3: Remaining citizens take the most profitable available outdoor crop/ore/lumber or indoor job
    const auto& cargos = ctx.gameData.getCargos();
    for (int c = 0; c < pop; ++c) {
        if (assigned[c]) continue;
        uint8_t prof = colony->profession[c];

        int bestTile = -1;
        uint8_t bestJob = 0;
        int bestValue = 0;

        for (int t = 0; t < 8; ++t) {
            if (colony->tiles[t] != -1) continue;
            if (!Colony::canAssignToTile(*colony, t, c, ctx.state, &ctx.gameData)) continue;
            for (uint8_t job = 1; job <= 7; ++job) {
                auto yld = Colony::calculatePotentialWorkedTileYield(
                    *colony, t, job, prof, ctx.state, &ctx.gameData);
                if (yld.count <= 0) continue;
                int cIdx = static_cast<int>(yld.cargo);
                int price = (cIdx >= 0 && cIdx < static_cast<int>(cargos.size()))
                                ? std::max(1, cargos[cIdx].startPriceHigh)
                                : 3;
                int value = yld.count * price;
                if (job == 5 && colony->stock[static_cast<int>(Colonize::CargoType::Lumber)] < 40) {
                    value += 12; // Fuel carpenter
                }
                if (value > bestValue) {
                    bestValue = value;
                    bestTile = t;
                    bestJob = job;
                }
            }
        }

        // Compare best outdoor job against best indoor job (Church, Refinery, Carpenter, Blacksmith)
        uint8_t bestIndoorOcc = 255;
        int bestIndoorScore = 0;
        for (uint8_t occ : {uint8_t{13}, uint8_t{14}, uint8_t{15}, uint8_t{16},
                            uint8_t{17}, uint8_t{9}, uint8_t{10}, uint8_t{11}, uint8_t{12}}) {
            if (!Colony::canAssignToBuilding(*colony, occ)) continue;
            int out = Colony::calculateIndoorWorkerProduction(*colony, occ, prof, ctx.state, &ctx.gameData);
            if (out <= 0) continue;
            int val = out * ((occ == 17 || occ == 16 || occ == 13) ? 5 : 4);
            // Only value refineries if input stock is positive
            if (occ == 9 && colony->stock[static_cast<int>(Colonize::CargoType::Sugar)] <= 0) val /= 3;
            if (occ == 10 && colony->stock[static_cast<int>(Colonize::CargoType::Tobacco)] <= 0) val /= 3;
            if (occ == 11 && colony->stock[static_cast<int>(Colonize::CargoType::Cotton)] <= 0) val /= 3;
            if (occ == 12 && colony->stock[static_cast<int>(Colonize::CargoType::Furs)] <= 0) val /= 3;
            if (occ == 14 && colony->stock[static_cast<int>(Colonize::CargoType::Ore)] <= 0) val /= 3;
            if (occ == 15 && colony->stock[static_cast<int>(Colonize::CargoType::Tools)] <= 0) val /= 4;
            if (val > bestIndoorScore) {
                bestIndoorScore = val;
                bestIndoorOcc = occ;
            }
        }

        if (bestIndoorOcc != 255 && bestIndoorScore >= bestValue) {
            Colony::assignToBuilding(*colony, c, bestIndoorOcc);
            assigned[c] = true;
        } else if (bestTile >= 0) {
            Colony::assignToTile(*colony, bestTile, c, ctx.state, &ctx.gameData);
            colony->occupation[c] = bestJob;
            assigned[c] = true;
        } else {
            Colony::assignToGrass(*colony, c);
            assigned[c] = true;
        }
    }

    (void)nation;
}

int ClassicColonyGovernor::selectNextBuildingProject(
    const AIContext& ctx,
    int nation,
    int colonyIndex,
    const IEuropeanPersonality& personality
) const {
    const auto* colony = ctx.state.getColony(colonyIndex);
    if (!colony) return -1;

    const auto available = Colony::getAvailableConstructionProjects(*colony, ctx.state, &ctx.gameData);
    if (available.empty()) return -1;

    const bool isCoastal = Colony::isCoastal(*colony, ctx.state);
    const int pop = static_cast<int>(colony->population);
    const int continentId = ctx.blackboard.getContinentId(colony->x, colony->y);
    const int enemyThreat = getColonyContinentEnemyThreat(ctx.state, ctx.blackboard, nation, continentId);

    // 22-step DOS OVL14:035e construction priority chain
    std::vector<int> priorityOrder;
    priorityOrder.reserve(24);

    if (enemyThreat > 0 || pop >= 3 || personality.getProfile().aggression > 0) {
        priorityOrder.push_back(0); // Stockade
    }
    priorityOrder.push_back(35); // Carpenter's Shop
    if (isCoastal) {
        priorityOrder.push_back(6); // Docks
    }
    priorityOrder.push_back(3);  // Armory
    priorityOrder.push_back(15); // Warehouse
    priorityOrder.push_back(36); // Lumber Mill
    priorityOrder.push_back(37); // Church
    if (pop >= 4 || enemyThreat > 0) {
        priorityOrder.push_back(1); // Fort
    }
    priorityOrder.push_back(39); // Blacksmith's House
    priorityOrder.push_back(17); // Stables
    priorityOrder.push_back(21); // Weaver's House
    priorityOrder.push_back(24); // Tobacconist's House
    priorityOrder.push_back(27); // Rum Distiller's House
    priorityOrder.push_back(32); // Fur Trader's House
    priorityOrder.push_back(18); // Custom House
    priorityOrder.push_back(19); // Printing Press
    priorityOrder.push_back(12); // Schoolhouse
    priorityOrder.push_back(9);  // Town Hall
    priorityOrder.push_back(10); // Town Hall upgrade
    priorityOrder.push_back(11);
    priorityOrder.push_back(4);  // Magazine
    priorityOrder.push_back(2);  // Fortress
    priorityOrder.push_back(7);  // Drydock
    priorityOrder.push_back(8);  // Shipyard
    priorityOrder.push_back(40); // Blacksmith's Shop
    priorityOrder.push_back(22); // Weaver's Shop
    priorityOrder.push_back(25); // Tobacconist's Shop
    priorityOrder.push_back(28); // Rum Distillery
    priorityOrder.push_back(33); // Fur Trading Post
    priorityOrder.push_back(16); // Warehouse Expansion
    priorityOrder.push_back(38); // Cathedral
    priorityOrder.push_back(13); // College
    priorityOrder.push_back(20); // Newspaper
    priorityOrder.push_back(5);  // Arsenal
    priorityOrder.push_back(41); // Iron Works
    priorityOrder.push_back(23); // Textile Mill
    priorityOrder.push_back(26); // Cigar Factory
    priorityOrder.push_back(29); // Rum Factory
    priorityOrder.push_back(34); // Fur Factory
    priorityOrder.push_back(14); // University
    priorityOrder.push_back(30); // Capitol
    priorityOrder.push_back(31); // Capitol Expansion
    if (countContinentWagons(ctx.state, ctx.blackboard, nation, continentId) == 0 && !isCoastal) {
        priorityOrder.push_back(42); // Wagon Train
    }
    if (isCoastal) {
        priorityOrder.push_back(46); // Galleon
        priorityOrder.push_back(48); // Frigate
    }
    priorityOrder.push_back(43); // Artillery
    if (isCoastal) {
        priorityOrder.push_back(44); // Caravel
        priorityOrder.push_back(45); // Merchantman
        priorityOrder.push_back(47); // Privateer
    }

    int bestProj = -1;
    int bestScore = -1;
    for (size_t rank = 0; rank < priorityOrder.size(); ++rank) {
        int candidate = priorityOrder[rank];
        if (!isInAvailableList(available, candidate)) continue;
        int baseRankScore = static_cast<int>(priorityOrder.size() - rank) * 10;
        int weight = (candidate < 42)
                         ? personality.getBuildingPriorityWeight(candidate, isCoastal)
                         : 100;
        if (weight <= 0) continue;
        int totalScore = (baseRankScore * weight) / 100;
        if (totalScore > bestScore) {
            bestScore = totalScore;
            bestProj = candidate;
        }
    }

    if (bestProj >= 0) {
        return bestProj;
    }
    return available.front();
}

void ClassicColonyGovernor::considerRushBuy(
    AIContext& ctx,
    int nation,
    int colonyIndex,
    const IEuropeanPersonality& personality
) const {
    auto* colony = ctx.state.getColony(colonyIndex);
    if (!colony || colony->buildingInProduction == 255) return;

    const auto nEnum = static_cast<Colonize::Nation>(nation);
    const int rushCost = Colony::calculateRushBuyCost(*colony, &ctx.state, &ctx.gameData);
    if (rushCost <= 0) return;

    const uint32_t gold = ctx.state.getGold(nEnum);
    const int mult = std::max(1, personality.getProfile().rushBuyTreasuryMultiplier);
    const uint32_t reserve = static_cast<uint32_t>(std::max(0, personality.getProfile().minReserveGold));
    const uint32_t needed = static_cast<uint32_t>(rushCost) * static_cast<uint32_t>(mult) + reserve;

    bool emergencyDefense = (colony->buildingInProduction <= 2) &&
                            (getColonyContinentEnemyThreat(
                                 ctx.state, ctx.blackboard, nation,
                                 ctx.blackboard.getContinentId(colony->x, colony->y)) > 0);
    if (gold >= needed || (emergencyDefense && gold >= static_cast<uint32_t>(rushCost + 50))) {
        Colony::rushBuyConstruction(*colony, ctx.state, &ctx.gameData);
    }
}

void ClassicColonyGovernor::considerLocalEquipping(
    AIContext& ctx,
    int nation,
    int colonyIndex,
    const IEuropeanPersonality& /*personality*/
) const {
    auto* colony = ctx.state.getColony(colonyIndex);
    if (!colony || colony->population <= 1) return;

    const int continentId = ctx.blackboard.getContinentId(colony->x, colony->y);
    const bool threatened = getColonyContinentEnemyThreat(ctx.state, ctx.blackboard, nation, continentId) > 0;

    // Pick lowest-priority non-expert indoor/outdoor citizen to arm/equip
    auto findExpendableCitizen = [&]() -> int {
        for (int c = static_cast<int>(colony->population) - 1; c >= 0; --c) {
            uint8_t prof = colony->profession[c];
            if (prof == static_cast<uint8_t>(Colonize::Profession::FreeColonist) ||
                prof == static_cast<uint8_t>(Colonize::Profession::IndenturedServant) ||
                prof == static_cast<uint8_t>(Colonize::Profession::PettyCriminal) ||
                prof == static_cast<uint8_t>(Colonize::Profession::VeteranSoldier) ||
                prof == static_cast<uint8_t>(Colonize::Profession::VeteranDragoon)) {
                return c;
            }
        }
        return -1;
    };

    if (threatened && ctx.state.canCreateUnit()) {
        int cit = findExpendableCitizen();
        if (cit >= 0 && Colony::canArmDragoon(*colony, cit)) {
            Colony::armDragoon(*colony, ctx.state, cit);
            return;
        }
        if (cit >= 0 && Colony::canArmSoldier(*colony, cit)) {
            Colony::armSoldier(*colony, ctx.state, cit);
            return;
        }
    }

    if (colony->population >= 3 &&
        countOwnedPioneers(ctx.state, nation) < 2 &&
        ctx.state.canCreateUnit()) {
        int cit = findExpendableCitizen();
        if (cit >= 0 && Colony::canEquipPioneer(*colony, cit)) {
            Colony::equipPioneer(*colony, ctx.state, cit);
        }
    }
}

} // namespace Viceroy::AI
