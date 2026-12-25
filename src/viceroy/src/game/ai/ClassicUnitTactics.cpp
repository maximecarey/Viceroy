#include "ClassicUnitTactics.h"
#include "AITurnManager.h"
#include "../CombatSystem.h"
#include "../ExplorationSystem.h"
#include "../FogOfWarSystem.h"
#include "../GameState.h"
#include "../MovementSystem.h"
#include "../NativeSystem.h"
#include "../TradeRouteSystem.h"
#include "../UnitActionSystem.h"
#include "../../models/Colony.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <vector>

namespace Viceroy::AI {

namespace {

constexpr int kMaxUnitStepsPerTurn = 20;

bool isUnitDeadOrRemoved(const Colonize::UnitData& u) {
    return u.type == 0xFF;
}

bool isToryUnit(const GameState& state, const Colonize::UnitData& u) {
    return UnitActionSystem::isREFUnit(state, u);
}

int estimateUnitCombatStrength(const Colonize::GameData& gameData, const Colonize::UnitData& u) {
    const auto* info = gameData.getUnitByIndex(u.type);
    if (!info) return 1;
    int s = std::max(1, info->attack + info->combat);
    if (u.type == static_cast<uint8_t>(Colonize::UnitType::Dragoon) ||
        u.type == static_cast<uint8_t>(Colonize::UnitType::ToryCavalry) ||
        u.type == static_cast<uint8_t>(Colonize::UnitType::ContinentalCavalry) ||
        u.type == static_cast<uint8_t>(Colonize::UnitType::Artillery)) {
        s += 2;
    }
    return s;
}

std::string pickColonyNameForAI(const GameState& state, const Colonize::GameData& gameData, int nation) {
    const auto names = gameData.getColonyNames(static_cast<Colonize::Nation>(nation));
    for (const auto& candidate : names) {
        bool used = false;
        for (const auto& c : state.getColonies()) {
            if (candidate == c.name) {
                used = true;
                break;
            }
        }
        if (!used) {
            return candidate;
        }
    }
    const auto* country = gameData.getCountryByIndex(nation);
    if (country && !country->colonyName.empty()) {
        return country->colonyName + " " + std::to_string(state.getColonies().size() + 1);
    }
    return std::to_string(state.getColonies().size() + 1);
}

bool isColonistLike(uint8_t unitType) {
    return unitType == static_cast<uint8_t>(Colonize::UnitType::Colonist);
}

bool isCombatLandUnit(const Colonize::GameData& gameData, uint8_t unitType) {
    const auto* info = gameData.getUnitByIndex(unitType);
    return info && !MovementSystem::isNavalUnit(gameData, unitType) &&
           (info->canAttack || info->canDefend) &&
           unitType != static_cast<uint8_t>(Colonize::UnitType::Pioneer) &&
           unitType != static_cast<uint8_t>(Colonize::UnitType::Missionary) &&
           unitType != static_cast<uint8_t>(Colonize::UnitType::WagonTrain);
}

bool isAdjacent(int x1, int y1, int x2, int y2) {
    return NativeSystem::octagonalDistance(x1, y1, x2, y2) <= 1;
}

bool isHostileIntent(CombatIntentStatus st) {
    return st == CombatIntentStatus::AttackHostileUnit ||
           st == CombatIntentStatus::AttackHostileColony ||
           st == CombatIntentStatus::AttackHostileVillage;
}

bool isTileOccupiedByForeignUnit(const GameState& state, int tx, int ty, uint8_t friendlyOwner) {
    for (const auto& u : state.getUnits()) {
        if (!isUnitDeadOrRemoved(u) && !u.isInEuropeOrTransit() &&
            u.x == tx && u.y == ty && u.owner != friendlyOwner) {
            return true;
        }
    }
    return false;
}

void emitAIMoveEvent(
    AIContext& ctx,
    const Colonize::UnitData& snapshot,
    int unitIndex,
    int fromX, int fromY,
    int toX, int toY,
    bool isCombat
);

bool isValidDisembarkLandTile(
    const AIContext& ctx,
    int nation,
    const Colonize::UnitData& passUnit,
    int tx,
    int ty
) {
    const int w = static_cast<int>(ctx.state.getMapWidth());
    const int h = static_cast<int>(ctx.state.getMapHeight());
    if (tx <= 0 || tx >= w - 1 || ty <= 0 || ty >= h - 1) return false;
    if (MovementSystem::isWaterTile(ctx.state, tx, ty)) return false;
    const uint8_t l0 = ctx.state.getTile(0, tx, ty).full;
    if (Colonize::isArcticTile(l0)) return false;
    if (!MovementSystem::canTraverse(ctx.state, ctx.gameData, passUnit, tx, ty)) return false;
    if (ctx.state.getTribeAt(tx, ty) != nullptr) return false;
    const auto* adjCol = ctx.state.getColonyAt(tx, ty);
    if (adjCol && static_cast<int>(adjCol->nation) != nation) return false;
    if (isTileOccupiedByForeignUnit(ctx.state, tx, ty, static_cast<uint8_t>(nation))) return false;
    return true;
}

bool findBestAdjacentLandingTile(
    const AIContext& ctx,
    int nation,
    int shipX,
    int shipY,
    const Colonize::UnitData& samplePass,
    const ISiteEvaluator& siteEvaluator,
    const IEuropeanPersonality& personality,
    int& outLx,
    int& outLy,
    int& outSiteScore
) {
    outLx = -1;
    outLy = -1;
    outSiteScore = std::numeric_limits<int>::min();
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0) continue;
            const int tx = shipX + dx;
            const int ty = shipY + dy;
            if (!isValidDisembarkLandTile(ctx, nation, samplePass, tx, ty)) continue;
            const int score = siteEvaluator.evaluateColonySite(ctx, nation, tx, ty, personality);
            if (score > outSiteScore) {
                outSiteScore = score;
                outLx = tx;
                outLy = ty;
            }
        }
    }
    return outLx >= 0;
}

bool disembarkAllPassengers(
    AIContext& ctx,
    int nation,
    int shipIdx,
    const ISiteEvaluator& siteEvaluator,
    const IEuropeanPersonality& personality,
    bool onlyIfGoodSite
) {
    auto passengers = MovementSystem::getContainedUnits(ctx.state, shipIdx);
    if (passengers.empty()) return false;

    auto* ship = ctx.state.getUnit(shipIdx);
    if (!ship || isUnitDeadOrRemoved(*ship)) return false;
    const int shipX = ship->x;
    const int shipY = ship->y;

    const int colIdx = ctx.state.getColonyIndexAt(shipX, shipY);
    if (colIdx >= 0 && static_cast<int>(ctx.state.getColonies()[colIdx].nation) == nation) {
        bool anyLanded = false;
        for (int passIdx : passengers) {
            const auto* passUnit = ctx.state.getUnit(passIdx);
            if (!passUnit || isUnitDeadOrRemoved(*passUnit)) continue;
            if (MovementSystem::disembarkUnitFromShip(ctx.state, ctx.gameData, passIdx, shipX, shipY)) {
                anyLanded = true;
            }
        }
        if (anyLanded) {
            if (auto* s = ctx.state.getUnit(shipIdx)) {
                s->setGotoTarget(0, 0);
            }
        }
        return anyLanded;
    }

    const Colonize::UnitData* samplePass = nullptr;
    for (int passIdx : passengers) {
        const auto* pu = ctx.state.getUnit(passIdx);
        if (pu && !isUnitDeadOrRemoved(*pu)) {
            samplePass = pu;
            break;
        }
    }
    if (!samplePass) return false;

    int lx = -1, ly = -1, siteScore = 0;
    if (!findBestAdjacentLandingTile(
            ctx, nation, shipX, shipY, *samplePass, siteEvaluator, personality, lx, ly, siteScore)) {
        return false;
    }
    if (onlyIfGoodSite && siteScore <= 0) {
        return false;
    }

    bool anyLanded = false;
    for (int passIdx : passengers) {
        auto* passUnit = ctx.state.getUnit(passIdx);
        if (!passUnit || isUnitDeadOrRemoved(*passUnit)) continue;
        if (!isValidDisembarkLandTile(ctx, nation, *passUnit, lx, ly)) continue;
        const Colonize::UnitData passSnap = *passUnit;
        if (MovementSystem::disembarkUnitFromShip(ctx.state, ctx.gameData, passIdx, lx, ly)) {
            if (auto* landedUnit = ctx.state.getUnit(passIdx)) {
                const int maxSub = MovementSystem::getMaxSubPoints(ctx.gameData, *landedUnit, ctx.state);
                landedUnit->moves = static_cast<uint8_t>(std::max(0, maxSub));
            }
            emitAIMoveEvent(ctx, passSnap, passIdx, shipX, shipY, lx, ly, false);
            anyLanded = true;
        }
    }
    if (anyLanded) {
        if (auto* s = ctx.state.getUnit(shipIdx)) {
            s->setGotoTarget(0, 0);
        }
    }
    return anyLanded;
}

bool findPassengerDeliveryTarget(
    const AIContext& ctx,
    int nation,
    int shipIdx,
    const Colonize::UnitData& samplePass,
    const ISiteEvaluator& siteEvaluator,
    const IEuropeanPersonality& personality,
    int& outTargetX,
    int& outTargetY
) {
    const auto* ship = ctx.state.getUnit(shipIdx);
    if (!ship || isUnitDeadOrRemoved(*ship)) return false;

    const int w = static_cast<int>(ctx.state.getMapWidth());
    const int h = static_cast<int>(ctx.state.getMapHeight());
    if (w <= 0 || h <= 0) return false;

    bool hasFriendlyCoastalColony = false;
    for (const auto& c : ctx.state.getColonies()) {
        if (static_cast<int>(c.nation) == nation &&
            UnitActionSystem::isCoastalTile(ctx.state, c.x, c.y)) {
            hasFriendlyCoastalColony = true;
            break;
        }
    }

    std::vector<int16_t> dist(static_cast<size_t>(w * h), -1);
    std::queue<int> q;
    const int startIdx = static_cast<int>(ship->y) * w + static_cast<int>(ship->x);
    dist[static_cast<size_t>(startIdx)] = 0;
    q.push(startIdx);

    int bestColX = -1, bestColY = -1;
    int bestGoodWaterX = -1, bestGoodWaterY = -1;
    int bestGoodScore = std::numeric_limits<int>::min();
    int firstGoodDist = std::numeric_limits<int>::max();
    int fallbackWaterX = -1, fallbackWaterY = -1;

    while (!q.empty()) {
        const int cur = q.front();
        q.pop();
        const int cx = cur % w;
        const int cy = cur / w;
        const int d = dist[static_cast<size_t>(cur)];

        if (!hasFriendlyCoastalColony &&
            firstGoodDist != std::numeric_limits<int>::max() &&
            d > firstGoodDist + 6) {
            break;
        }

        const int colIdx = ctx.state.getColonyIndexAt(cx, cy);
        if (colIdx >= 0 && static_cast<int>(ctx.state.getColonies()[colIdx].nation) == nation) {
            bestColX = cx;
            bestColY = cy;
            break;
        }

        // Evaluate adjacent landing sites from this water tile
        if (firstGoodDist == std::numeric_limits<int>::max() || d <= firstGoodDist + 6) {
            int lx = -1, ly = -1, siteScore = 0;
            if (findBestAdjacentLandingTile(
                    ctx, nation, cx, cy, samplePass, siteEvaluator, personality, lx, ly, siteScore)) {
                if (fallbackWaterX < 0) {
                    fallbackWaterX = cx;
                    fallbackWaterY = cy;
                }
                if (siteScore > 0) {
                    if (d < firstGoodDist) {
                        firstGoodDist = d;
                    }
                    const int adjusted = siteScore - d * 6;
                    if (adjusted > bestGoodScore) {
                        bestGoodScore = adjusted;
                        bestGoodWaterX = cx;
                        bestGoodWaterY = cy;
                    }
                }
            }
        }

        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0) continue;
                const int nx = cx + dx;
                const int ny = cy + dy;
                if (nx < 0 || nx >= w || ny < 0 || ny >= h) continue;
                const size_t nIdx = static_cast<size_t>(ny * w + nx);
                if (dist[nIdx] >= 0) continue;

                const auto* ncol = ctx.state.getColonyAt(nx, ny);
                const bool isOwnCoastalColony =
                    ncol && static_cast<int>(ncol->nation) == nation &&
                    UnitActionSystem::isCoastalTile(ctx.state, nx, ny);
                if (!isOwnCoastalColony) {
                    if (!MovementSystem::isWaterTile(ctx.state, nx, ny)) continue;
                    if (isTileOccupiedByForeignUnit(ctx.state, nx, ny, static_cast<uint8_t>(nation))) continue;
                }

                dist[nIdx] = static_cast<int16_t>(d + 1);
                q.push(static_cast<int>(nIdx));
            }
        }
    }

    if (bestColX >= 0) {
        outTargetX = bestColX;
        outTargetY = bestColY;
        return true;
    }
    if (bestGoodWaterX >= 0) {
        outTargetX = bestGoodWaterX;
        outTargetY = bestGoodWaterY;
        return true;
    }
    if (fallbackWaterX >= 0) {
        outTargetX = fallbackWaterX;
        outTargetY = fallbackWaterY;
        return true;
    }
    return false;
}

void emitAIMoveEvent(
    AIContext& ctx,
    const Colonize::UnitData& snapshot,
    int unitIndex,
    int fromX, int fromY,
    int toX, int toY,
    bool isCombat
) {
    AIMoveEvent ev;
    ev.owner = snapshot.owner;
    ev.unitIndex = unitIndex;
    ev.fromX = fromX;
    ev.fromY = fromY;
    ev.toX = toX;
    ev.toY = toY;
    ev.aiOrder = snapshot.order;
    ev.unitSnapshot = snapshot;
    ev.isCombat = isCombat;
    ev.visibleToHuman = AITurnManager::isForeignMoveVisibleToPlayer(
        ctx.state, snapshot.owner, fromX, fromY, toX, toY, isCombat, ctx.cheatMapRevealed);
    ctx.report.visibleMoves.push_back(ev);
    ctx.eventSink.onAIMove(ev);
}

bool executeMoveStep(
    AIContext& ctx,
    int unitIndex,
    int targetX,
    int targetY,
    int* outRemovedAtOrBeforeCount = nullptr
) {
    if (outRemovedAtOrBeforeCount) *outRemovedAtOrBeforeCount = 0;
    auto* u = ctx.state.getUnit(unitIndex);
    if (!u || isUnitDeadOrRemoved(*u)) return false;
    if (u->x == targetX && u->y == targetY) return false;

    const int fromX = u->x;
    const int fromY = u->y;
    const uint8_t owner = u->owner;
    const bool isLandUnit = !MovementSystem::isNavalUnit(ctx.gameData, u->type);
    const Colonize::UnitData preMoveSnap = *u;

    if (isLandUnit && MovementSystem::isWaterTile(ctx.state, targetX, targetY)) {
        return false;
    }

    auto path = MovementSystem::findPath(ctx.state, ctx.gameData, *u, targetX, targetY);
    int nextX = -1;
    int nextY = -1;

    if (!path.empty()) {
        nextX = path.front().x;
        nextY = path.front().y;
    } else {
        // Greedy 1-step fallback if full A* path is temporarily blocked
        const int w = static_cast<int>(ctx.state.getMapWidth());
        const int h = static_cast<int>(ctx.state.getMapHeight());
        int bestDist = NativeSystem::octagonalDistance(fromX, fromY, targetX, targetY);
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0) continue;
                int tx = fromX + dx;
                int ty = fromY + dy;
                if (tx < 0 || tx >= w || ty < 0 || ty >= h) continue;
                if (isLandUnit && MovementSystem::isWaterTile(ctx.state, tx, ty)) continue;
                if (!(tx == targetX && ty == targetY) && ctx.state.getTribeAt(tx, ty) != nullptr) continue;
                if (!MovementSystem::canTraverse(ctx.state, ctx.gameData, *u, tx, ty)) continue;
                int d = NativeSystem::octagonalDistance(tx, ty, targetX, targetY);
                if (d < bestDist) {
                    bestDist = d;
                    nextX = tx;
                    nextY = ty;
                }
            }
        }
    }

    if (nextX < 0 || nextY < 0) {
        return false;
    }
    if (isLandUnit && MovementSystem::isWaterTile(ctx.state, nextX, nextY)) {
        return false;
    }

    // Check combat intent cleanly before stepping into occupied tile
    auto intent = CombatSystem::checkCombatIntent(ctx.state, ctx.gameData, unitIndex, nextX, nextY);
    if (intent.status != CombatIntentStatus::None) {
        if (!isHostileIntent(intent.status)) {
            return false; // Peaceful prompt / invalid naval attack should not charge blindly
        }
        const auto* uInfo = ctx.gameData.getUnitByIndex(u->type);
        if (!uInfo || uInfo->attack <= 0) {
            return false;
        }
        if (!CombatSystem::isAtWar(ctx.state, owner, intent.targetNation) &&
            u->type != static_cast<uint8_t>(Colonize::UnitType::Privateer) &&
            !isToryUnit(ctx.state, *u)) {
            return false; // Do not blindly break peace during generic movement
        }
        auto odds = CombatSystem::calculateCombatOdds(
            ctx.state, ctx.gameData, unitIndex,
            intent.targetUnitIndex, intent.targetColonyIndex, intent.targetVillageIndex);
        const bool attackerWins = (ctx.rng.nextDouble() < odds.attackerWinProbability);
        auto cres = CombatSystem::resolveCombat(ctx.state, ctx.gameData, odds, attackerWins);
        ++ctx.report.battlesInitiated;
        emitAIMoveEvent(ctx, preMoveSnap, unitIndex, fromX, fromY, nextX, nextY, true);
        if (outRemovedAtOrBeforeCount) {
            *outRemovedAtOrBeforeCount = cres.removedAtOrBeforeAttacker;
        }
        return false;
    }

    const size_t beforeCount = ctx.state.getUnits().size();
    auto mres = MovementSystem::executeMove(ctx.state, ctx.gameData, unitIndex, nextX, nextY);
    if (outRemovedAtOrBeforeCount && ctx.state.getUnits().size() < beforeCount) {
        *outRemovedAtOrBeforeCount = static_cast<int>(beforeCount - ctx.state.getUnits().size());
    }
    if (mres.status == MoveResultStatus::Success ||
        mres.status == MoveResultStatus::HighSeasReached ||
        mres.status == MoveResultStatus::Disembarked ||
        mres.status == MoveResultStatus::LostCityDiscovered) {
        ++ctx.report.unitsMoved;
        const auto* postU = ctx.state.getUnit(unitIndex);
        const Colonize::UnitData snap = (postU && !isUnitDeadOrRemoved(*postU)) ? *postU : preMoveSnap;
        emitAIMoveEvent(ctx, snap, unitIndex, fromX, fromY, nextX, nextY, false);
        return (ctx.state.getUnits().size() == beforeCount);
    }
    return false;
}

} // namespace

void ClassicUnitTactics::executeContinentalTactics(
    AIContext& ctx,
    int nation,
    const IEuropeanPersonality& personality
) {
    if (nation < 0 || nation >= 4) {
        return;
    }

    if (ctx.blackboard.tileContinentCache.empty() ||
        ctx.blackboard.cachedMapWidth != static_cast<int>(ctx.state.getMapWidth()) ||
        ctx.blackboard.cachedMapHeight != static_cast<int>(ctx.state.getMapHeight())) {
        ctx.blackboard.rebuildContinentCache(ctx.state);
    }

    analyzeContinentsAndGoals(ctx, nation, personality);
    assignUnitOrders(ctx, nation, personality);

    // 2-Pass DOS Unit Execution Loop (OVL13:09de)
    // Pass 1: Coastal ship loading, disembarkation near colonies, and in-place founding/repairs
    const int initialCount = static_cast<int>(ctx.state.getUnits().size());
    for (int i = 0; i < initialCount && i < static_cast<int>(ctx.state.getUnits().size()); ++i) {
        auto& u = ctx.state.getUnits()[i];
        if (isUnitDeadOrRemoved(u) || static_cast<int>(u.owner) != nation || isToryUnit(ctx.state, u)) continue;
        if (u.isInEuropeOrTransit()) continue;

        if (u.isDamaged()) {
            const auto* colHere = ctx.state.getColonyAt(u.x, u.y);
            if (colHere && (!MovementSystem::isNavalUnit(ctx.gameData, u.type) ||
                            Colony::hasBuilding(colHere->buildings, 7) ||
                            Colony::hasBuilding(colHere->buildings, 8))) {
                u.order = kOrderAI19;
                continue;
            }
        }

        // Load high-value colony surpluses aboard friendly docked ships
        if (MovementSystem::isNavalUnit(ctx.gameData, u.type) &&
            u.order != UnitActionSystem::kOrderTradeRoute) {
            const int shipX = u.x;
            const int shipY = u.y;
            int colIdx = ctx.state.getColonyIndexAt(shipX, shipY);
            if (colIdx >= 0 && static_cast<int>(ctx.state.getColonies()[colIdx].nation) == nation) {
                TradeRouteSystem::autoLoadBestCargoAtColony(ctx.state, ctx.gameData, i, colIdx);
                // If mostly full, mark for Atlantic export run (AI18)
                const int cap = Colony::getCarrierCargoCapacity(u, &ctx.gameData);
                if (cap > 0 && MovementSystem::getTotalUsedHolds(ctx.state, ctx.gameData, i) >= cap) {
                    u.order = kOrderAI18;
                }
            }
            // Disembark passengers when at an own colony, or when the nation has no coastal colonies
            // and the ship is already adjacent to a good colony landing site.
            if (!MovementSystem::getContainedUnits(ctx.state, i).empty()) {
                bool hasOwnCoastalColony = false;
                for (const auto& c : ctx.state.getColonies()) {
                    if (static_cast<int>(c.nation) == nation &&
                        UnitActionSystem::isCoastalTile(ctx.state, c.x, c.y)) {
                        hasOwnCoastalColony = true;
                        break;
                    }
                }
                if (colIdx >= 0 && static_cast<int>(ctx.state.getColonies()[colIdx].nation) == nation) {
                    disembarkAllPassengers(ctx, nation, i, *siteEvaluator_, personality, false);
                } else if (!hasOwnCoastalColony) {
                    disembarkAllPassengers(ctx, nation, i, *siteEvaluator_, personality, true);
                }
            }
        }
    }

    // Pass 2: Movement & Tactical Resolution with DOS 20-step runaway guard
    size_t i = 0;
    while (i < ctx.state.getUnits().size()) {
        const auto& uSnapshot = ctx.state.getUnits()[i];
        if (isUnitDeadOrRemoved(uSnapshot) ||
            static_cast<int>(uSnapshot.owner) != nation ||
            isToryUnit(ctx.state, uSnapshot) ||
            uSnapshot.isInEuropeOrTransit() ||
            MovementSystem::getCarrierUnitIndex(ctx.state, static_cast<int>(i)) >= 0 ||
            uSnapshot.order == UnitActionSystem::kOrderTradeRoute) {
            ++i;
            continue;
        }

        int removedAtOrBeforeCount = 0;
        int steps = 0;
        while (steps < kMaxUnitStepsPerTurn &&
               i < ctx.state.getUnits().size() &&
               !isUnitDeadOrRemoved(ctx.state.getUnits()[i]) &&
               static_cast<int>(ctx.state.getUnits()[i].owner) == nation &&
               MovementSystem::hasMovesRemaining(ctx.gameData, ctx.state.getUnits()[i])) {
            int stepRemoved = 0;
            const bool stepped = stepSingleUnit(
                ctx, nation, static_cast<int>(i), personality, &stepRemoved);
            if (stepRemoved > 0) {
                removedAtOrBeforeCount = stepRemoved;
                break;
            }
            if (!stepped) {
                break;
            }
            ++steps;
        }
        if (removedAtOrBeforeCount <= 0) {
            ++i;
        } else if (removedAtOrBeforeCount > 1) {
            const size_t stepBack = static_cast<size_t>(removedAtOrBeforeCount - 1);
            i = (i >= stepBack) ? (i - stepBack) : 0;
        }
    }
}

void ClassicUnitTactics::analyzeContinentsAndGoals(
    AIContext& ctx,
    int nation,
    const IEuropeanPersonality& personality
) const {
    auto& nState = ctx.blackboard.nations[nation];
    nState.continents.clear();
    nState.goals.clear();

    // Collect distinct continent IDs represented by own/enemy entities
    std::vector<int> continentIds;
    auto registerCid = [&](int cid) {
        if (cid < 0) return;
        if (std::find(continentIds.begin(), continentIds.end(), cid) == continentIds.end()) {
            continentIds.push_back(cid);
        }
    };

    for (const auto& c : ctx.state.getColonies()) {
        registerCid(ctx.blackboard.getContinentId(c.x, c.y));
    }
    for (const auto& u : ctx.state.getUnits()) {
        if (!isUnitDeadOrRemoved(u) && !u.isInEuropeOrTransit() &&
            !MovementSystem::isNavalUnit(ctx.gameData, u.type)) {
            registerCid(ctx.blackboard.getContinentId(u.x, u.y));
        }
    }

    int ownTotalColonies = 0;
    for (const auto& c : ctx.state.getColonies()) {
        if (static_cast<int>(c.nation) == nation) ++ownTotalColonies;
    }

    for (int cid : continentIds) {
        ContinentSummary cs;
        cs.continentId = cid;

        for (int ci = 0; ci < static_cast<int>(ctx.state.getColonies().size()); ++ci) {
            const auto& c = ctx.state.getColonies()[ci];
            if (ctx.blackboard.getContinentId(c.x, c.y) != cid) continue;
            if (static_cast<int>(c.nation) == nation) {
                ++cs.friendlyColonies;
                if (UnitActionSystem::isCoastalTile(ctx.state, c.x, c.y)) {
                    cs.coastalPortAvailable = true;
                }
            } else if (c.nation < 4 &&
                       CombatSystem::isAtWar(ctx.state, static_cast<uint8_t>(nation), c.nation)) {
                ++cs.enemyColonies;
                // Generate AttackColony goal
                AIGoal g;
                g.type = AIGoalType::AttackColony;
                g.continentId = cid;
                g.targetX = c.x;
                g.targetY = c.y;
                g.targetEntityIdx = ci;
                g.priority = 75 + personality.getProfile().aggression * 15;
                g.desiredAIOrder = kOrderAI14;
                nState.goals.push_back(g);
            }
        }

        for (int ui = 0; ui < static_cast<int>(ctx.state.getUnits().size()); ++ui) {
            const auto& u = ctx.state.getUnits()[ui];
            if (isUnitDeadOrRemoved(u) || u.isInEuropeOrTransit()) continue;
            if (MovementSystem::isNavalUnit(ctx.gameData, u.type)) continue;
            if (ctx.blackboard.getContinentId(u.x, u.y) != cid) continue;

            int str = estimateUnitCombatStrength(ctx.gameData, u);
            if (static_cast<int>(u.owner) == nation && !isToryUnit(ctx.state, u)) {
                ++cs.friendlyUnits;
                cs.friendlyStrength += str;
            } else if (u.owner < 4 &&
                       CombatSystem::isAtWar(ctx.state, static_cast<uint8_t>(nation), u.owner)) {
                ++cs.enemyUnits;
                cs.enemyStrength += str;
                AIGoal g;
                g.type = AIGoalType::AttackUnit;
                g.continentId = cid;
                g.targetX = u.x;
                g.targetY = u.y;
                g.targetEntityIdx = ui;
                g.priority = 65 + personality.getProfile().aggression * 10;
                g.desiredAIOrder = kOrderAI14;
                nState.goals.push_back(g);
            } else if (u.owner >= 4) {
                if (NativeSystem::getAttitude(ctx.state, u.owner, static_cast<uint8_t>(nation)) ==
                    TribalAttitude::War) {
                    cs.enemyStrength += str / 2;
                }
            }
        }

        if (cs.enemyStrength == 0 && cs.enemyColonies == 0) {
            cs.posture = ContinentPosture::Uncontested;
        } else if (static_cast<float>(cs.friendlyStrength) >=
                   static_cast<float>(std::max(1, cs.enemyStrength)) *
                       personality.getProfile().warReadinessThreshold) {
            cs.posture = ContinentPosture::Aggressive;
        } else if (cs.enemyStrength > cs.friendlyStrength) {
            cs.posture = ContinentPosture::Defensive;
        } else {
            cs.posture = ContinentPosture::Cautious;
        }

        nState.continents.push_back(cs);
    }

    // Colony Defense Goals
    for (int ci = 0; ci < static_cast<int>(ctx.state.getColonies().size()); ++ci) {
        const auto& c = ctx.state.getColonies()[ci];
        if (static_cast<int>(c.nation) != nation) continue;

        int defenders = 0;
        for (const auto& u : ctx.state.getUnits()) {
            if (!isUnitDeadOrRemoved(u) && static_cast<int>(u.owner) == nation &&
                isCombatLandUnit(ctx.gameData, u.type) &&
                NativeSystem::octagonalDistance(u.x, u.y, c.x, c.y) <= 1) {
                ++defenders;
            }
        }
        int nearThreats = 0;
        for (const auto& u : ctx.state.getUnits()) {
            if (isUnitDeadOrRemoved(u) || u.isInEuropeOrTransit()) continue;
            if (static_cast<int>(u.owner) == nation && !isToryUnit(ctx.state, u)) continue;
            bool hostile = isToryUnit(ctx.state, u);
            if (!hostile && u.owner < 4) {
                hostile = CombatSystem::isAtWar(ctx.state, static_cast<uint8_t>(nation), u.owner);
            } else if (!hostile && u.owner >= 4) {
                hostile = (NativeSystem::getAttitude(
                               ctx.state, u.owner,
                               static_cast<uint8_t>(nation)) == TribalAttitude::War);
            }
            if (hostile && NativeSystem::octagonalDistance(u.x, u.y, c.x, c.y) <= 4) {
                ++nearThreats;
            }
        }

        if (defenders == 0 || nearThreats > 0) {
            AIGoal g;
            g.type = AIGoalType::DefendColony;
            g.continentId = ctx.blackboard.getContinentId(c.x, c.y);
            g.targetX = c.x;
            g.targetY = c.y;
            g.targetEntityIdx = ci;
            g.priority = static_cast<int>(
                (nearThreats > 0 ? 110 : 75) * personality.getProfile().defensiveGarrisonWeight);
            g.desiredAIOrder = (nearThreats > 0) ? kOrderAI1 : kOrderAI2;
            nState.goals.push_back(g);
        }
    }

    // Settlement / Expansion Goal
    if (ownTotalColonies < personality.getProfile().desiredColonyTarget) {
        AIGoal g;
        g.type = AIGoalType::FoundColony;
        g.priority = static_cast<int>(80.0f * personality.getProfile().expansionDrive);
        g.desiredAIOrder = kOrderAI5;
        nState.goals.push_back(g);
    }

    std::sort(nState.goals.begin(), nState.goals.end(), [](const AIGoal& a, const AIGoal& b) {
        return a.priority > b.priority;
    });
}

void ClassicUnitTactics::assignUnitOrders(
    AIContext& ctx,
    int nation,
    const IEuropeanPersonality& personality
) const {
    auto& nState = ctx.blackboard.nations[nation];
    auto& units = ctx.state.getUnits();

    int ownColonies = 0;
    for (const auto& c : ctx.state.getColonies()) {
        if (static_cast<int>(c.nation) == nation) {
            ++ownColonies;
        }
    }
    bool hasLandSettlerOrPioneer = false;
    for (int i = 0; i < static_cast<int>(units.size()); ++i) {
        const auto& u = units[i];
        if (isUnitDeadOrRemoved(u) || static_cast<int>(u.owner) != nation || isToryUnit(ctx.state, u)) continue;
        if (u.isInEuropeOrTransit() || MovementSystem::getCarrierUnitIndex(ctx.state, i) >= 0) continue;
        if (isColonistLike(u.type) || u.type == static_cast<uint8_t>(Colonize::UnitType::Pioneer)) {
            hasLandSettlerOrPioneer = true;
            break;
        }
    }

    for (int i = 0; i < static_cast<int>(units.size()); ++i) {
        auto& u = units[i];
        if (isUnitDeadOrRemoved(u) || static_cast<int>(u.owner) != nation || isToryUnit(ctx.state, u)) continue;
        if (u.isInEuropeOrTransit()) continue;
        if (MovementSystem::getCarrierUnitIndex(ctx.state, i) >= 0) continue;
        if (u.order == UnitActionSystem::kOrderTradeRoute) continue;

        const auto* info = ctx.gameData.getUnitByIndex(u.type);
        if (!info) continue;

        // Clear obsolete goto if already reached
        if (u.getGotoX() == u.x && u.getGotoY() == u.y) {
            u.setGotoTarget(0, 0);
        }

        if (MovementSystem::isNavalUnit(ctx.gameData, u.type)) {
            if (u.getActiveCommodityHoldCount() > 0) {
                if (u.order == kOrderAI18) {
                    continue;
                }
                // Loaded ship with commodities wants to sail toward high seas for Europe liquidation
                int colonyAtHere = ctx.state.getColonyIndexAt(u.x, u.y);
                if (colonyAtHere >= 0 &&
                    MovementSystem::getTotalUsedHolds(ctx.state, ctx.gameData, i) >= std::max(1, info->cargo)) {
                    u.order = kOrderAI18;
                    continue;
                }
            }
            if (info->canAttack || u.type == static_cast<uint8_t>(Colonize::UnitType::Privateer) ||
                u.type == static_cast<uint8_t>(Colonize::UnitType::Frigate)) {
                u.order = (u.type == static_cast<uint8_t>(Colonize::UnitType::Privateer))
                              ? kOrderAI13
                              : kOrderAI12;
            } else {
                u.order = (u.type == static_cast<uint8_t>(Colonize::UnitType::Galleon))
                              ? kOrderAI9
                              : kOrderAI8;
            }
            continue;
        }

        if (u.type == static_cast<uint8_t>(Colonize::UnitType::Scout)) {
            u.order = kOrderAI3;
            continue;
        }
        if (u.type == static_cast<uint8_t>(Colonize::UnitType::Pioneer)) {
            const int cid = ctx.blackboard.getContinentId(u.x, u.y);
            bool hasColonyOnContinent = false;
            for (const auto& c : ctx.state.getColonies()) {
                if (static_cast<int>(c.nation) == nation &&
                    (cid < 0 || ctx.blackboard.getContinentId(c.x, c.y) == cid)) {
                    hasColonyOnContinent = true;
                    break;
                }
            }
            if ((ownColonies == 0 || !hasColonyOnContinent) && !ctx.state.isRevolution()) {
                u.order = kOrderAI5;
                int tx = -1, ty = -1, score = 0;
                if (siteEvaluator_->findBestColonySite(ctx, nation, u.x, u.y, 12, personality, tx, ty, score)) {
                    u.setGotoTarget(static_cast<uint16_t>(tx), static_cast<uint16_t>(ty));
                }
                continue;
            }
            const bool activeImprovement =
                ((u.order == UnitActionSystem::kOrderBuildRoad ||
                  u.order == UnitActionSystem::kOrderClearPlow) &&
                 (u.turnsWorked > 0 || u.getPioneerTools() >= UnitActionSystem::kToolsPerImprovement));
            if (!activeImprovement) {
                u.order = kOrderAI4;
            }
            continue;
        }
        if (u.type == static_cast<uint8_t>(Colonize::UnitType::Missionary)) {
            u.order = kOrderAI16;
            continue;
        }
        if (u.type == static_cast<uint8_t>(Colonize::UnitType::WagonTrain)) {
            u.order = kOrderAI17;
            continue;
        }
        if (u.type == static_cast<uint8_t>(Colonize::UnitType::Treasure)) {
            u.order = kOrderAI9;
            continue;
        }

        if (isColonistLike(u.type)) {
            u.order = kOrderAI5;
            int tx = -1, ty = -1, score = 0;
            if (siteEvaluator_->findBestColonySite(ctx, nation, u.x, u.y, 10, personality, tx, ty, score)) {
                u.setGotoTarget(static_cast<uint16_t>(tx), static_cast<uint16_t>(ty));
            }
            continue;
        }

        if (isCombatLandUnit(ctx.gameData, u.type)) {
            if (ownColonies == 0 && !hasLandSettlerOrPioneer && !ctx.state.isRevolution() &&
                u.type <= 9 &&
                u.type != static_cast<uint8_t>(Colonize::UnitType::ToryRegular) &&
                u.type != static_cast<uint8_t>(Colonize::UnitType::ToryCavalry)) {
                u.order = kOrderAI5;
                hasLandSettlerOrPioneer = true;
                int tx = -1, ty = -1, score = 0;
                if (siteEvaluator_->findBestColonySite(ctx, nation, u.x, u.y, 12, personality, tx, ty, score)) {
                    u.setGotoTarget(static_cast<uint16_t>(tx), static_cast<uint16_t>(ty));
                }
                continue;
            }
            if (u.order == UnitActionSystem::kOrderFortify ||
                u.order == UnitActionSystem::kOrderFortified) {
                const auto* defendedCol = ctx.state.getColonyAt(u.x, u.y);
                if (defendedCol && static_cast<int>(defendedCol->nation) == nation) {
                    continue;
                }
            }
            int cid = ctx.blackboard.getContinentId(u.x, u.y);
            bool assignedGoal = false;
            for (auto& g : nState.goals) {
                if (g.assignedUnitIdx >= 0) continue;
                if (g.continentId >= 0 && cid >= 0 && g.continentId != cid) continue;
                if (g.type == AIGoalType::DefendColony ||
                    g.type == AIGoalType::AttackColony ||
                    g.type == AIGoalType::AttackUnit) {
                    g.assignedUnitIdx = i;
                    u.order = g.desiredAIOrder;
                    u.setGotoTarget(static_cast<uint16_t>(g.targetX), static_cast<uint16_t>(g.targetY));
                    assignedGoal = true;
                    break;
                }
            }
            if (!assignedGoal) {
                // Default to nearest friendly colony garrison (AI2)
                int nearCol = UnitActionSystem::findNearestFriendlyColony(ctx.state, nation, u.x, u.y);
                if (nearCol >= 0) {
                    const auto* col = ctx.state.getColony(nearCol);
                    if (col) {
                        u.order = kOrderAI2;
                        u.setGotoTarget(col->x, col->y);
                        continue;
                    }
                }
                u.order = kOrderAI6;
            }
        }
    }
}

bool ClassicUnitTactics::stepSingleUnit(
    AIContext& ctx,
    int nation,
    int unitIndex,
    const IEuropeanPersonality& personality,
    int* outRemovedAtOrBeforeCount
) const {
    if (outRemovedAtOrBeforeCount) *outRemovedAtOrBeforeCount = 0;
    auto* u = ctx.state.getUnit(unitIndex);
    if (!u || isUnitDeadOrRemoved(*u)) return false;

    if (u->order == UnitActionSystem::kOrderFortify ||
        u->order == UnitActionSystem::kOrderFortified ||
        u->order == UnitActionSystem::kOrderBuildRoad ||
        u->order == UnitActionSystem::kOrderClearPlow) {
        return false;
    }

    const int ux = u->x;
    const int uy = u->y;

    // 1. Settler AI5: Join existing colony if at cap / indoor specialist / no site left,
    //    else found colony if current tile qualifies or march toward best site
    if ((u->order == kOrderAI5 || isColonistLike(u->type)) && !ctx.state.isRevolution()) {
        int ownColonies = 0;
        for (const auto& c : ctx.state.getColonies()) {
            if (static_cast<int>(c.nation) == nation) {
                ++ownColonies;
            }
        }
        const bool isIndoorSpecialist =
            isColonistLike(u->type) && u->profession >= 9 && u->profession <= 18;
        const bool atColonyCap = (ownColonies >= personality.getProfile().desiredColonyTarget);

        auto tryJoinNearestSameContinentColony = [&]() -> bool {
            const int cid = ctx.blackboard.getContinentId(ux, uy);
            int bestColIdx = -1;
            int bestDist = std::numeric_limits<int>::max();
            for (int ci = 0; ci < static_cast<int>(ctx.state.getColonies().size()); ++ci) {
                const auto& c = ctx.state.getColonies()[ci];
                if (static_cast<int>(c.nation) != nation || c.population >= 32) continue;
                if (cid >= 0 && ctx.blackboard.getContinentId(c.x, c.y) != cid) continue;
                const int d = NativeSystem::octagonalDistance(ux, uy, c.x, c.y);
                if (d < bestDist) {
                    bestDist = d;
                    bestColIdx = ci;
                }
            }
            if (bestColIdx < 0) return false;
            auto* targetCol = ctx.state.getColony(bestColIdx);
            if (!targetCol) return false;
            if (ux == targetCol->x && uy == targetCol->y) {
                if (Colony::addUnitToColony(*targetCol, ctx.state, unitIndex) >= 0) {
                    if (outRemovedAtOrBeforeCount) *outRemovedAtOrBeforeCount = 1;
                    return true;
                }
                return false;
            }
            return executeMoveStep(ctx, unitIndex, targetCol->x, targetCol->y, outRemovedAtOrBeforeCount);
        };

        if (isColonistLike(u->type) && ownColonies > 0 && (atColonyCap || isIndoorSpecialist)) {
            if (tryJoinNearestSameContinentColony()) {
                return true;
            }
        }

        const uint8_t curL0 = ctx.state.getTile(0, ux, uy).full;
        if (!atColonyCap && !Colonize::isArcticTile(curL0) &&
            uy > 0 && uy < static_cast<int>(ctx.state.getMapHeight()) - 1) {
            int currentScore = siteEvaluator_->evaluateColonySite(ctx, nation, ux, uy, personality);
            if (currentScore > 0) {
                auto check = UnitActionSystem::checkColonyFoundingEligibility(ctx.state, unitIndex, &ctx.gameData);
                if (check.status == UnitActionSystem::FoundColonyStatus::Ok) {
                    std::string colName = pickColonyNameForAI(ctx.state, ctx.gameData, nation);
                    int newColIdx = UnitActionSystem::executeFoundColony(
                        ctx.state, unitIndex, colName, &ctx.gameData);
                    if (newColIdx >= 0) {
                        if (outRemovedAtOrBeforeCount) *outRemovedAtOrBeforeCount = 1;
                        ++ctx.report.coloniesFounded;
                        ctx.blackboard.rebuildContinentCache(ctx.state);
                        return true;
                    }
                }
            }
        }

        if (!atColonyCap) {
            int gx = u->getGotoX();
            int gy = u->getGotoY();
            if (gx == 0 && gy == 0) {
                int score = 0;
                if (siteEvaluator_->findBestColonySite(ctx, nation, ux, uy, 12, personality, gx, gy, score)) {
                    u->setGotoTarget(static_cast<uint16_t>(gx), static_cast<uint16_t>(gy));
                }
            }
            if (gx > 0 || gy > 0) {
                return executeMoveStep(ctx, unitIndex, gx, gy, outRemovedAtOrBeforeCount);
            }
        }

        // Fallback: if no valid new colony site was found, join nearest friendly colony on continent
        if (isColonistLike(u->type) && ownColonies > 0) {
            return tryJoinNearestSameContinentColony();
        }
        return false;
    }

    // 2. Scout AI3: Seek nearest Lost City Rumor or unrevealed frontier tile
    if (u->order == kOrderAI3) {
        int bestRx = -1, bestRy = -1;
        int bestDist = std::numeric_limits<int>::max();
        const int w = static_cast<int>(ctx.state.getMapWidth());
        const int h = static_cast<int>(ctx.state.getMapHeight());
        const int cid = ctx.blackboard.getContinentId(ux, uy);

        for (int ty = std::max(1, uy - 10); ty <= std::min(h - 2, uy + 10); ++ty) {
            for (int tx = std::max(1, ux - 10); tx <= std::min(w - 2, ux + 10); ++tx) {
                if (cid >= 0 && ctx.blackboard.getContinentId(tx, ty) != cid) continue;
                if (ExplorationSystem::hasRumorAt(ctx.state, tx, ty)) {
                    int d = NativeSystem::octagonalDistance(ux, uy, tx, ty);
                    if (d > 0 && d < bestDist) {
                        bestDist = d;
                        bestRx = tx;
                        bestRy = ty;
                    }
                }
            }
        }
        if (bestRx >= 0) {
            return executeMoveStep(ctx, unitIndex, bestRx, bestRy, outRemovedAtOrBeforeCount);
        }
        // Step onto adjacent unexplored tile on same continent
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0) continue;
                int tx = ux + dx, ty = uy + dy;
                if (tx > 0 && tx < w - 1 && ty > 0 && ty < h - 1 &&
                    !MovementSystem::isWaterTile(ctx.state, tx, ty) &&
                    !FogOfWarSystem::isTileVisible(ctx.state, nation, tx, ty)) {
                    return executeMoveStep(ctx, unitIndex, tx, ty, outRemovedAtOrBeforeCount);
                }
            }
        }
        return false;
    }

    // 3. Pioneer AI4: Build roads / plow near friendly colonies (scanning adjacent colony ring)
    if (u->order == kOrderAI4) {
        int nearColIdx = UnitActionSystem::findNearestFriendlyColony(ctx.state, nation, ux, uy);
        if (nearColIdx >= 0) {
            const auto* col = ctx.state.getColony(nearColIdx);
            if (col) {
                int dist = NativeSystem::octagonalDistance(ux, uy, col->x, col->y);
                if (dist <= 1 && dist >= 0 && !MovementSystem::isWaterTile(ctx.state, ux, uy)) {
                    if (u->getPioneerTools() >= UnitActionSystem::kToolsPerImprovement) {
                        auto l1 = ctx.state.getTile(1, ux, uy);
                        if ((l1.full & 0x08) == 0) {
                            UnitActionSystem::setUnitOrder(ctx.state, unitIndex, UnitActionSystem::kOrderBuildRoad);
                            return false;
                        }
                        if (UnitActionSystem::canPlowField(ctx.state, ux, uy)) {
                            UnitActionSystem::setUnitOrder(ctx.state, unitIndex, UnitActionSystem::kOrderClearPlow);
                            return false;
                        }
                    }
                }
                const int mapW = static_cast<int>(ctx.state.getMapWidth());
                const int mapH = static_cast<int>(ctx.state.getMapHeight());
                int bestTx = -1, bestTy = -1, bestDist = std::numeric_limits<int>::max();
                for (int dy = -1; dy <= 1; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        const int tx = static_cast<int>(col->x) + dx;
                        const int ty = static_cast<int>(col->y) + dy;
                        if (tx <= 0 || tx >= mapW - 1 || ty <= 0 || ty >= mapH - 1) continue;
                        if (tx == ux && ty == uy) continue;
                        if (MovementSystem::isWaterTile(ctx.state, tx, ty)) continue;
                        const uint8_t tl0 = ctx.state.getTile(0, tx, ty).full;
                        if (Colonize::isArcticTile(tl0)) continue;
                        const bool needsRoad = (ctx.state.getTile(1, tx, ty).full & 0x08) == 0;
                        const bool needsPlow = UnitActionSystem::canPlowField(ctx.state, tx, ty);
                        if (!needsRoad && !needsPlow) continue;
                        if (!MovementSystem::canTraverse(ctx.state, ctx.gameData, *u, tx, ty)) continue;
                        const int d = NativeSystem::octagonalDistance(ux, uy, tx, ty);
                        if (d < bestDist) {
                            bestDist = d;
                            bestTx = tx;
                            bestTy = ty;
                        }
                    }
                }
                if (bestTx >= 0) {
                    return executeMoveStep(ctx, unitIndex, bestTx, bestTy, outRemovedAtOrBeforeCount);
                }
                if (dist > 1) {
                    return executeMoveStep(ctx, unitIndex, col->x, col->y, outRemovedAtOrBeforeCount);
                }
            }
        }
        return false;
    }

    // 4. Naval AI8/AI9 coastal shipping, damaged ship repair/retreat, or AI18 Atlantic return
    if (MovementSystem::isNavalUnit(ctx.gameData, u->type)) {
        if (u->isDamaged()) {
            int curColIdx = ctx.state.getColonyIndexAt(ux, uy);
            if (curColIdx >= 0) {
                const auto& curC = ctx.state.getColonies()[curColIdx];
                if (static_cast<int>(curC.nation) == nation &&
                    (Colony::hasBuilding(curC.buildings, 7) || Colony::hasBuilding(curC.buildings, 8))) {
                    return false; // Hold in friendly Drydock/Shipyard for repair
                }
            }
            int bestDockIdx = -1;
            int bestDockDist = std::numeric_limits<int>::max();
            for (int ci = 0; ci < static_cast<int>(ctx.state.getColonies().size()); ++ci) {
                const auto& c = ctx.state.getColonies()[ci];
                if (static_cast<int>(c.nation) != nation) continue;
                if (!UnitActionSystem::isCoastalTile(ctx.state, c.x, c.y)) continue;
                if (!Colony::hasBuilding(c.buildings, 7) && !Colony::hasBuilding(c.buildings, 8)) continue;
                int d = NativeSystem::octagonalDistance(ux, uy, c.x, c.y);
                if (d < bestDockDist) {
                    bestDockDist = d;
                    bestDockIdx = ci;
                }
            }
            if (bestDockIdx >= 0) {
                const auto& dc = ctx.state.getColonies()[bestDockIdx];
                return executeMoveStep(ctx, unitIndex, dc.x, dc.y, outRemovedAtOrBeforeCount);
            }
            u->order = kOrderAI18;
        }

        if (u->order == kOrderAI18) {
            // Route to the best water-reachable SeaLane for Europe (prefers Atlantic over Pacific)
            const SDL_Point bestLane = MovementSystem::findBestSeaLaneForEurope(
                ctx.state, ctx.gameData, *u);
            if (MovementSystem::isSeaLane(ctx.state, ux, uy) &&
                ((bestLane.x == ux && bestLane.y == uy) || bestLane.x < 0)) {
                MovementSystem::sendShipToEurope(ctx.state, ctx.gameData, unitIndex, false);
                ++ctx.report.shipsDispatched;
                return false;
            }
            if (bestLane.x >= 0 && bestLane.y >= 0) {
                return executeMoveStep(ctx, unitIndex, bestLane.x, bestLane.y, outRemovedAtOrBeforeCount);
            }
            return false;
        }

        // 4a. Naval passenger delivery: sail to a reachable friendly coastal colony or best landing beach
        auto passengers = MovementSystem::getContainedUnits(ctx.state, unitIndex);
        if (!passengers.empty()) {
            const Colonize::UnitData* samplePass = nullptr;
            for (int pIdx : passengers) {
                const auto* pu = ctx.state.getUnit(pIdx);
                if (pu && !isUnitDeadOrRemoved(*pu)) {
                    samplePass = pu;
                    break;
                }
            }
            if (samplePass) {
                int targetX = u->getGotoX();
                int targetY = u->getGotoY();
                bool targetValid = false;
                if (targetX > 0 || targetY > 0) {
                    const auto* tcol = ctx.state.getColonyAt(targetX, targetY);
                    if (tcol && static_cast<int>(tcol->nation) == nation &&
                        UnitActionSystem::isCoastalTile(ctx.state, targetX, targetY)) {
                        targetValid = true;
                    } else if (MovementSystem::isWaterTile(ctx.state, targetX, targetY) &&
                               !isTileOccupiedByForeignUnit(ctx.state, targetX, targetY, static_cast<uint8_t>(nation))) {
                        int lx = -1, ly = -1, sc = 0;
                        if (findBestAdjacentLandingTile(
                                ctx, nation, targetX, targetY, *samplePass, *siteEvaluator_, personality, lx, ly, sc)) {
                            targetValid = true;
                        }
                    }
                }
                if (!targetValid) {
                    if (findPassengerDeliveryTarget(
                            ctx, nation, unitIndex, *samplePass, *siteEvaluator_, personality, targetX, targetY)) {
                        u->setGotoTarget(static_cast<uint16_t>(targetX), static_cast<uint16_t>(targetY));
                        targetValid = true;
                    }
                }
                if (targetValid) {
                    if (ux == targetX && uy == targetY) {
                        disembarkAllPassengers(ctx, nation, unitIndex, *siteEvaluator_, personality, false);
                        return false;
                    }
                    const bool stepped = executeMoveStep(ctx, unitIndex, targetX, targetY, outRemovedAtOrBeforeCount);
                    if (auto* postShip = ctx.state.getUnit(unitIndex);
                        postShip && !isUnitDeadOrRemoved(*postShip) &&
                        postShip->x == targetX && postShip->y == targetY) {
                        disembarkAllPassengers(ctx, nation, unitIndex, *siteEvaluator_, personality, false);
                        return false;
                    }
                    return stepped;
                }
            }
        }

        // Naval warship patrol / privateer hunt
        if (u->order == kOrderAI12 || u->order == kOrderAI13) {
            int bestTargetX = -1, bestTargetY = -1;
            int bestDist = 7;
            for (const auto& other : ctx.state.getUnits()) {
                if (isUnitDeadOrRemoved(other) || other.isInEuropeOrTransit()) continue;
                if (static_cast<int>(other.owner) == nation || other.owner >= 4) continue;
                if (!MovementSystem::isNavalUnit(ctx.gameData, other.type)) continue;
                bool targetable = (u->order == kOrderAI13) ||
                                  CombatSystem::isAtWar(ctx.state, static_cast<uint8_t>(nation), other.owner);
                if (!targetable) continue;
                int d = NativeSystem::octagonalDistance(ux, uy, other.x, other.y);
                if (d > 0 && d < bestDist) {
                    bestDist = d;
                    bestTargetX = other.x;
                    bestTargetY = other.y;
                }
            }
            if (bestTargetX >= 0) {
                return executeMoveStep(ctx, unitIndex, bestTargetX, bestTargetY, outRemovedAtOrBeforeCount);
            }
        }

        // Naval coastal freight pickup (AI8/AI9)
        const auto* shipInfo = ctx.gameData.getUnitByIndex(u->type);
        if ((u->order == kOrderAI8 || u->order == kOrderAI9) &&
            shipInfo && shipInfo->cargo > 0 &&
            MovementSystem::getTotalUsedHolds(ctx.state, ctx.gameData, unitIndex) < shipInfo->cargo) {
            int bestColX = -1, bestColY = -1;
            int bestColDist = std::numeric_limits<int>::max();
            for (const auto& c : ctx.state.getColonies()) {
                if (static_cast<int>(c.nation) != nation) continue;
                if (!UnitActionSystem::isCoastalTile(ctx.state, c.x, c.y)) continue;
                if (c.x == ux && c.y == uy) continue;
                bool hasSurplus = false;
                for (int cg = 1; cg < Colonize::NUM_CARGO_TYPES; ++cg) {
                    const auto* cgInfo = ctx.gameData.getCargoByIndex(cg);
                    if (cgInfo && cgInfo->tradeable && c.stock[cg] >= 40) {
                        hasSurplus = true;
                        break;
                    }
                }
                if (!hasSurplus) continue;
                int d = NativeSystem::octagonalDistance(ux, uy, c.x, c.y);
                if (d < bestColDist) {
                    bestColDist = d;
                    bestColX = c.x;
                    bestColY = c.y;
                }
            }
            if (bestColX >= 0) {
                return executeMoveStep(ctx, unitIndex, bestColX, bestColY, outRemovedAtOrBeforeCount);
            }
            // Partially loaded transport with no remaining coastal surplus to pick up:
            // sail to Europe to liquidate carried commodities instead of stalling in harbor.
            if (u->getActiveCommodityHoldCount() > 0) {
                u->order = kOrderAI18;
                const SDL_Point bestLane = MovementSystem::findBestSeaLaneForEurope(
                    ctx.state, ctx.gameData, *u);
                if (MovementSystem::isSeaLane(ctx.state, ux, uy) &&
                    ((bestLane.x == ux && bestLane.y == uy) || bestLane.x < 0)) {
                    MovementSystem::sendShipToEurope(ctx.state, ctx.gameData, unitIndex, false);
                    ++ctx.report.shipsDispatched;
                    return false;
                }
                if (bestLane.x >= 0 && bestLane.y >= 0) {
                    return executeMoveStep(ctx, unitIndex, bestLane.x, bestLane.y, outRemovedAtOrBeforeCount);
                }
                return false;
            }
            // Empty idle transport: if colonists/soldiers are waiting on the Europe docks and no other
            // transport is already in Europe or sailing home, return to Europe to fetch them.
            if (MovementSystem::getTotalUsedHolds(ctx.state, ctx.gameData, unitIndex) == 0) {
                bool hasWaitingEuropeUnit = false;
                bool otherTransportHeadingHome = false;
                for (int ui = 0; ui < static_cast<int>(ctx.state.getUnits().size()); ++ui) {
                    if (ui == unitIndex) continue;
                    const auto& ou = ctx.state.getUnits()[ui];
                    if (isUnitDeadOrRemoved(ou) || static_cast<int>(ou.owner) != nation) continue;
                    if (MovementSystem::isNavalUnit(ctx.gameData, ou.type)) {
                        const auto* oInfo = ctx.gameData.getUnitByIndex(ou.type);
                        if (oInfo && oInfo->cargo > 0) {
                            if (ou.order == kOrderAI18 ||
                                (ou.isInEuropeOrTransit() &&
                                 (ou.getEuropeTransitState() == Colonize::EuropeTransitState::InEurope ||
                                  ou.getEuropeTransitState() == Colonize::EuropeTransitState::BoundForEurope ||
                                  ou.getEuropeTransitState() == Colonize::EuropeTransitState::ExpectedSoonInEurope))) {
                                otherTransportHeadingHome = true;
                            }
                        }
                    } else if (ou.isInEuropeOrTransit() &&
                               ou.getEuropeTransitState() == Colonize::EuropeTransitState::InEurope &&
                               MovementSystem::getCarrierUnitIndex(ctx.state, ui) < 0) {
                        hasWaitingEuropeUnit = true;
                    }
                }
                if (hasWaitingEuropeUnit && !otherTransportHeadingHome) {
                    u->order = kOrderAI18;
                    if (MovementSystem::isSeaLane(ctx.state, ux, uy)) {
                        MovementSystem::sendShipToEurope(ctx.state, ctx.gameData, unitIndex, false);
                        ++ctx.report.shipsDispatched;
                        return false;
                    }
                }
            }
        }
        return false;
    }

    // 4b. Missionary AI16: Move toward nearest un-missioned Native village and establishMission
    if (u->order == kOrderAI16 || u->type == static_cast<uint8_t>(Colonize::UnitType::Missionary)) {
        int bestVillageIdx = -1;
        int bestVDist = std::numeric_limits<int>::max();
        const auto& tribes = ctx.state.getTribes();
        for (int vi = 0; vi < static_cast<int>(tribes.size()); ++vi) {
            const auto& v = tribes[vi];
            if (v.population == 0) continue;
            if (v.mission >= 0 && (v.mission & 0x0F) == nation) continue;
            int d = NativeSystem::octagonalDistance(ux, uy, v.x, v.y);
            if (d < bestVDist) {
                bestVDist = d;
                bestVillageIdx = vi;
            }
        }
        if (bestVillageIdx >= 0) {
            const auto& tv = tribes[bestVillageIdx];
            if (isAdjacent(ux, uy, tv.x, tv.y)) {
                const size_t beforeMissionCount = ctx.state.getUnits().size();
                auto mres = NativeSystem::establishMission(ctx.state, ctx.gameData, unitIndex, bestVillageIdx);
                (void)mres;
                if (outRemovedAtOrBeforeCount && ctx.state.getUnits().size() < beforeMissionCount) {
                    *outRemovedAtOrBeforeCount = 1;
                }
                return false; // Pass 2 stops cleanly when removeUnit shrinks vector
            }
            return executeMoveStep(ctx, unitIndex, tv.x, tv.y, outRemovedAtOrBeforeCount);
        }
        return false;
    }

    // 4c. Treasure Train AI9/AI11: Haul overland to nearest coastal port or Galleon and liquidate
    if (u->type == static_cast<uint8_t>(Colonize::UnitType::Treasure)) {
        int bestTargetX = -1, bestTargetY = -1;
        int bestTDist = std::numeric_limits<int>::max();
        for (const auto& c : ctx.state.getColonies()) {
            if (static_cast<int>(c.nation) != nation) continue;
            if (!UnitActionSystem::isCoastalTile(ctx.state, c.x, c.y)) continue;
            int d = NativeSystem::octagonalDistance(ux, uy, c.x, c.y);
            if (d < bestTDist) {
                bestTDist = d;
                bestTargetX = c.x;
                bestTargetY = c.y;
            }
        }
        if (bestTargetX >= 0) {
            if (ux == bestTargetX && uy == bestTargetY) {
                const int treasureGold = std::max(100, static_cast<int>(u->profession) * 100);
                const auto nEnum = static_cast<Colonize::Nation>(nation);
                ctx.state.setGold(nEnum, ctx.state.getGold(nEnum) + static_cast<uint32_t>(treasureGold));
                if (outRemovedAtOrBeforeCount) *outRemovedAtOrBeforeCount = 1;
                ctx.state.removeUnit(unitIndex);
                return false;
            }
            return executeMoveStep(ctx, unitIndex, bestTargetX, bestTargetY, outRemovedAtOrBeforeCount);
        }
        return false;
    }

    // 4d. Overland Wagon Train AI10/AI17: Shuttle surpluses from inland colonies to coastal ports
    if (u->order == kOrderAI17 || u->type == static_cast<uint8_t>(Colonize::UnitType::WagonTrain)) {
        int bestCoastX = -1, bestCoastY = -1;
        int bestCoastDist = std::numeric_limits<int>::max();
        for (const auto& c : ctx.state.getColonies()) {
            if (static_cast<int>(c.nation) != nation) continue;
            if (!UnitActionSystem::isCoastalTile(ctx.state, c.x, c.y)) continue;
            int d = NativeSystem::octagonalDistance(ux, uy, c.x, c.y);
            if (d < bestCoastDist) {
                bestCoastDist = d;
                bestCoastX = c.x;
                bestCoastY = c.y;
            }
        }

        if (u->holdsOccupied > 0) {
            int curColIdx = ctx.state.getColonyIndexAt(ux, uy);
            if (curColIdx >= 0) {
                auto& curC = ctx.state.getColonies()[curColIdx];
                if (static_cast<int>(curC.nation) == nation &&
                    UnitActionSystem::isCoastalTile(ctx.state, curC.x, curC.y)) {
                    for (int h = u->getActiveCommodityHoldCount() - 1; h >= 0; --h) {
                        if (u->cargoHold[h] > 0) {
                            const uint8_t item = u->getCargoItem(h);
                            if (item < Colonize::NUM_CARGO_TYPES) {
                                curC.stock[item] = static_cast<int16_t>(curC.stock[item] + u->cargoHold[h]);
                            }
                            u->removeCommodityHoldSlot(h);
                        }
                    }
                    return false;
                }
            }
            if (bestCoastX >= 0) {
                return executeMoveStep(ctx, unitIndex, bestCoastX, bestCoastY, outRemovedAtOrBeforeCount);
            }
            return false;
        }

        // Empty wagon: load at current inland colony or head toward nearest inland colony with surplus
        int curColIdx = ctx.state.getColonyIndexAt(ux, uy);
        if (curColIdx >= 0) {
            auto& curC = ctx.state.getColonies()[curColIdx];
            if (static_cast<int>(curC.nation) == nation &&
                !UnitActionSystem::isCoastalTile(ctx.state, curC.x, curC.y)) {
                TradeRouteSystem::autoLoadBestCargoAtColony(ctx.state, ctx.gameData, unitIndex, curColIdx);
                if (u->holdsOccupied == 0) {
                    int bestC = -1;
                    int bestAmt = 29;
                    for (int cg = 1; cg < Colonize::NUM_CARGO_TYPES; ++cg) {
                        const auto* cgInfo = ctx.gameData.getCargoByIndex(cg);
                        if (cgInfo && cgInfo->tradeable && curC.stock[cg] > bestAmt) {
                            bestAmt = curC.stock[cg];
                            bestC = cg;
                        }
                    }
                    if (bestC >= 0) {
                        const int take = std::min(100, static_cast<int>(curC.stock[bestC]));
                        curC.stock[bestC] = static_cast<int16_t>(curC.stock[bestC] - take);
                        u->setCargoItem(0, static_cast<uint8_t>(bestC));
                        u->cargoHold[0] = static_cast<uint8_t>(take);
                        u->holdsOccupied = 1;
                        MovementSystem::recalculateHoldsOccupied(ctx.state, ctx.gameData, unitIndex);
                    }
                }
                if (u->holdsOccupied > 0 && bestCoastX >= 0) {
                    return executeMoveStep(ctx, unitIndex, bestCoastX, bestCoastY, outRemovedAtOrBeforeCount);
                }
                return false;
            }
        }

        int bestInlandX = -1, bestInlandY = -1;
        int bestInlandDist = std::numeric_limits<int>::max();
        for (const auto& c : ctx.state.getColonies()) {
            if (static_cast<int>(c.nation) != nation) continue;
            if (UnitActionSystem::isCoastalTile(ctx.state, c.x, c.y)) continue;
            bool hasSurplus = false;
            for (int cg = 1; cg < Colonize::NUM_CARGO_TYPES; ++cg) {
                const auto* cgInfo = ctx.gameData.getCargoByIndex(cg);
                if (cgInfo && cgInfo->tradeable && c.stock[cg] >= 30) {
                    hasSurplus = true;
                    break;
                }
            }
            if (!hasSurplus) continue;
            int d = NativeSystem::octagonalDistance(ux, uy, c.x, c.y);
            if (d < bestInlandDist) {
                bestInlandDist = d;
                bestInlandX = c.x;
                bestInlandY = c.y;
            }
        }
        if (bestInlandX >= 0) {
            return executeMoveStep(ctx, unitIndex, bestInlandX, bestInlandY, outRemovedAtOrBeforeCount);
        }
        return false;
    }

    // 5. Land Offensive/Defensive Military Units & Wagons
    int gx = u->getGotoX();
    int gy = u->getGotoY();
    if (gx == 0 && gy == 0) {
        return false;
    }
    if (ux == gx && uy == gy) {
        if (u->order == kOrderAI1 || u->order == kOrderAI2) {
            UnitActionSystem::setUnitOrder(ctx.state, unitIndex, UnitActionSystem::kOrderFortify);
        }
        return false;
    }

    // Check if adjacent to hostile unit/colony at goto target to resolve combat
    if (isAdjacent(ux, uy, gx, gy)) {
        auto intent = CombatSystem::checkCombatIntent(ctx.state, ctx.gameData, unitIndex, gx, gy);
        if (isHostileIntent(intent.status)) {
            auto odds = CombatSystem::calculateCombatOdds(
                ctx.state, ctx.gameData, unitIndex,
                intent.targetUnitIndex, intent.targetColonyIndex, intent.targetVillageIndex);
            if (odds.attackerWinPercent >= 35 || u->order == kOrderAI14) {
                const bool attackerWins = (ctx.rng.nextDouble() < odds.attackerWinProbability);
                auto cres = CombatSystem::resolveCombat(ctx.state, ctx.gameData, odds, attackerWins);
                ++ctx.report.battlesInitiated;
                if (outRemovedAtOrBeforeCount) {
                    *outRemovedAtOrBeforeCount = cres.removedAtOrBeforeAttacker;
                }
                return false;
            }
        }
    }

    return executeMoveStep(ctx, unitIndex, gx, gy, outRemovedAtOrBeforeCount);
}

bool ClassicUnitTactics::moveUnitStepToward(
    AIContext& ctx,
    int unitIndex,
    int targetX,
    int targetY
) const {
    return executeMoveStep(ctx, unitIndex, targetX, targetY, nullptr);
}

void ClassicUnitTactics::executeREFInvasion(AIContext& ctx) {
    if (!ctx.state.isRevolution() ||
        ctx.state.isRevolutionVictory() ||
        ctx.state.isRevolutionDefeat()) {
        return;
    }

    const int humanNation = ctx.state.getHumanPlayerIndex();
    const int mapW = static_cast<int>(ctx.state.getMapWidth());
    const int mapH = static_cast<int>(ctx.state.getMapHeight());
    auto& units = ctx.state.getUnits();

    auto findDisembarkLandTile = [&](int sx, int sy, int rebelColX, int rebelColY, int& outLx, int& outLy) -> bool {
        int bestLDist = std::numeric_limits<int>::max();
        outLx = -1;
        outLy = -1;
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0) continue;
                const int lx = sx + dx;
                const int ly = sy + dy;
                if (lx <= 0 || lx >= mapW - 1 || ly <= 0 || ly >= mapH - 1) continue;
                const uint8_t l0 = ctx.state.getTile(0, lx, ly).full;
                if (MovementSystem::isWaterTile(ctx.state, lx, ly) ||
                    Colonize::isArcticTile(l0)) continue;
                if ((l0 & 0xA0) == 0xA0 || ((l0 & 0x80) != 0 && (l0 & 0x40) == 0)) continue;
                if (ctx.state.getTribeAt(lx, ly) != nullptr) continue;
                if (ctx.state.getColonyAt(lx, ly) != nullptr) continue;
                bool foreignOccupied = false;
                for (const auto& ou : units) {
                    if (!isUnitDeadOrRemoved(ou) && !ou.isInEuropeOrTransit() &&
                        ou.x == lx && ou.y == ly && !isToryUnit(ctx.state, ou)) {
                        foreignOccupied = true;
                        break;
                    }
                }
                if (foreignOccupied) continue;
                const int d = NativeSystem::octagonalDistance(lx, ly, rebelColX, rebelColY);
                if (d < bestLDist) {
                    bestLDist = d;
                    outLx = lx;
                    outLy = ly;
                }
            }
        }
        return outLx >= 0;
    };

    // Dedicated pre-pass: refresh REF moves & order before combat/movement mutations shift indices
    for (auto& ru : units) {
        if (!isUnitDeadOrRemoved(ru) && isToryUnit(ctx.state, ru) && !ru.isInEuropeOrTransit()) {
            ru.moves = 0;
            ru.order = kOrderAI15;
        }
    }

    // Drive offensive actions against nearest rebel colony/unit
    size_t i = 0;
    while (i < units.size()) {
        const auto uSnap = units[i];
        if (isUnitDeadOrRemoved(uSnap) || !isToryUnit(ctx.state, uSnap) || uSnap.isInEuropeOrTransit()) {
            ++i;
            continue;
        }
        if (MovementSystem::getCarrierUnitIndex(ctx.state, static_cast<int>(i)) >= 0) {
            ++i; // Wait inside transport until disembarked onto shore
            continue;
        }

        const bool isShip = MovementSystem::isNavalUnit(ctx.gameData, uSnap.type);
        int targetX = -1, targetY = -1;
        int bestDist = std::numeric_limits<int>::max();
        int nearestRebelColX = -1, nearestRebelColY = -1;
        int bestRebelColDist = std::numeric_limits<int>::max();
        for (const auto& col : ctx.state.getColonies()) {
            if (static_cast<int>(col.nation) != humanNation) continue;
            int d = NativeSystem::octagonalDistance(uSnap.x, uSnap.y, col.x, col.y);
            if (d < bestRebelColDist) {
                bestRebelColDist = d;
                nearestRebelColX = col.x;
                nearestRebelColY = col.y;
            }
        }

        bool carryingPassengers = false;
        if (isShip) {
            auto passengers = MovementSystem::getContainedUnits(ctx.state, static_cast<int>(i));
            carryingPassengers = !passengers.empty();
            if (carryingPassengers && nearestRebelColX >= 0) {
                // Pick nearest passable water tile adjacent to a valid landing tile near rebel colony
                int bestCoastalScore = std::numeric_limits<int>::max();
                for (int ty = std::max(0, nearestRebelColY - 6); ty <= std::min(mapH - 1, nearestRebelColY + 6); ++ty) {
                    for (int tx = std::max(0, nearestRebelColX - 6); tx <= std::min(mapW - 1, nearestRebelColX + 6); ++tx) {
                        if (!MovementSystem::isWaterTile(ctx.state, tx, ty)) continue;
                        int adjLx = -1, adjLy = -1;
                        if (!findDisembarkLandTile(tx, ty, nearestRebelColX, nearestRebelColY, adjLx, adjLy)) continue;
                        const int colD = NativeSystem::octagonalDistance(adjLx, adjLy, nearestRebelColX, nearestRebelColY);
                        const int shipD = NativeSystem::octagonalDistance(uSnap.x, uSnap.y, tx, ty);
                        const int score = colD * 100 + shipD;
                        if (score < bestCoastalScore) {
                            bestCoastalScore = score;
                            targetX = tx;
                            targetY = ty;
                        }
                    }
                }
                int lx = -1, ly = -1;
                if (findDisembarkLandTile(uSnap.x, uSnap.y, nearestRebelColX, nearestRebelColY, lx, ly) &&
                    ((uSnap.x == targetX && uSnap.y == targetY) ||
                     NativeSystem::octagonalDistance(lx, ly, nearestRebelColX, nearestRebelColY) <= 2)) {
                    for (int pIdx : passengers) {
                        const auto* pUnit = ctx.state.getUnit(pIdx);
                        const Colonize::UnitData pSnap = pUnit ? *pUnit : Colonize::UnitData{};
                        if (MovementSystem::disembarkUnitFromShip(ctx.state, ctx.gameData, pIdx, lx, ly) && pUnit) {
                            emitAIMoveEvent(ctx, pSnap, pIdx, uSnap.x, uSnap.y, lx, ly, false);
                        }
                    }
                    ++i;
                    continue;
                }
            }
            if (targetX < 0) {
                for (const auto& other : units) {
                    if (isUnitDeadOrRemoved(other) || other.isInEuropeOrTransit() || isToryUnit(ctx.state, other)) continue;
                    if (static_cast<int>(other.owner) != humanNation) continue;
                    if (!MovementSystem::isNavalUnit(ctx.gameData, other.type)) continue;
                    int d = NativeSystem::octagonalDistance(uSnap.x, uSnap.y, other.x, other.y);
                    if (d > 0 && d < bestDist) {
                        bestDist = d;
                        targetX = other.x;
                        targetY = other.y;
                    }
                }
            }
        } else {
            targetX = nearestRebelColX;
            targetY = nearestRebelColY;
        }

        if (targetX < 0) {
            ++i;
            continue;
        }

        const int tx = targetX;
        const int ty = targetY;
        int removedAtOrBeforeCount = 0;
        int steps = 0;
        while (steps < kMaxUnitStepsPerTurn &&
               i < units.size() &&
               !isUnitDeadOrRemoved(units[i]) &&
               MovementSystem::hasMovesRemaining(ctx.gameData, units[i])) {
            const int curX = units[i].x;
            const int curY = units[i].y;
            if (isAdjacent(curX, curY, tx, ty) && !isShip) {
                int defIdx = CombatSystem::findStrongestDefender(ctx.state, ctx.gameData, tx, ty, static_cast<int>(i));
                int colIdx = ctx.state.getColonyIndexAt(tx, ty);
                if (defIdx >= 0 || colIdx >= 0) {
                    const Colonize::UnitData atkSnap = units[i];
                    auto odds = CombatSystem::calculateCombatOdds(
                        ctx.state, ctx.gameData, static_cast<int>(i), defIdx, colIdx, -1);
                    const bool attackerWins = (ctx.rng.nextDouble() < odds.attackerWinProbability);
                    auto cres = CombatSystem::resolveCombat(ctx.state, ctx.gameData, odds, attackerWins);
                    ++ctx.report.battlesInitiated;
                    emitAIMoveEvent(ctx, atkSnap, static_cast<int>(i), curX, curY, tx, ty, true);
                    removedAtOrBeforeCount = cres.removedAtOrBeforeAttacker;
                }
                break;
            }
            int stepRemoved = 0;
            bool stepped = executeMoveStep(ctx, static_cast<int>(i), tx, ty, &stepRemoved);
            if (stepRemoved > 0) {
                removedAtOrBeforeCount = stepRemoved;
                break;
            }
            if (isShip && carryingPassengers && nearestRebelColX >= 0 && i < units.size()) {
                int lx = -1, ly = -1;
                if (findDisembarkLandTile(units[i].x, units[i].y, nearestRebelColX, nearestRebelColY, lx, ly) &&
                    ((units[i].x == tx && units[i].y == ty) ||
                     NativeSystem::octagonalDistance(lx, ly, nearestRebelColX, nearestRebelColY) <= 2)) {
                    const int shipX = units[i].x;
                    const int shipY = units[i].y;
                    for (int pIdx : MovementSystem::getContainedUnits(ctx.state, static_cast<int>(i))) {
                        const auto* pUnit = ctx.state.getUnit(pIdx);
                        const Colonize::UnitData pSnap = pUnit ? *pUnit : Colonize::UnitData{};
                        if (MovementSystem::disembarkUnitFromShip(ctx.state, ctx.gameData, pIdx, lx, ly) && pUnit) {
                            emitAIMoveEvent(ctx, pSnap, pIdx, shipX, shipY, lx, ly, false);
                        }
                    }
                    break;
                }
            }
            if (!stepped) {
                break;
            }
            ++steps;
        }
        if (removedAtOrBeforeCount <= 0) {
            ++i;
        } else if (removedAtOrBeforeCount > 1) {
            const size_t stepBack = static_cast<size_t>(removedAtOrBeforeCount - 1);
            i = (i >= stepBack) ? (i - stepBack) : 0;
        }
    }
}

} // namespace Viceroy::AI
