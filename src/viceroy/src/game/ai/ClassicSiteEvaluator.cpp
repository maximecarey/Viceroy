#include "ClassicSiteEvaluator.h"
#include "../GameState.h"
#include "../MovementSystem.h"
#include "../NativeSystem.h"
#include "../UnitActionSystem.h"
#include "../../models/Colony.h"
#include <algorithm>
#include <cmath>

namespace Viceroy::AI {

int ClassicSiteEvaluator::evaluateColonySite(
    const AIContext& ctx,
    int nation,
    int x,
    int y,
    const IEuropeanPersonality& personality
) const {
    const int w = static_cast<int>(ctx.state.getMapWidth());
    const int h = static_cast<int>(ctx.state.getMapHeight());
    if (x <= 0 || x >= w - 1 || y <= 0 || y >= h - 1) {
        return -1;
    }

    if (ctx.state.isRevolution() || MovementSystem::isWaterTile(ctx.state, x, y)) {
        return -1;
    }
    const uint8_t l0 = ctx.state.getTile(0, x, y).full;
    if (Colonize::isArcticTile(l0) ||
        (l0 & 0xA0) == 0xA0 || ((l0 & 0x80) != 0 && (l0 & 0x40) == 0)) {
        return -1;
    }

    if (ctx.state.getColonyAt(x, y) != nullptr || ctx.state.getTribeAt(x, y) != nullptr) {
        return -1;
    }

    // Cannot settle adjacent to existing European colonies, and respect minimum spacing.
    const auto& colonies = ctx.state.getColonies();
    const int minSpacing = std::max(2, personality.getProfile().colonySpacingMin);
    int ownColonies = 0;
    bool hasOwnCoastalColony = false;
    for (const auto& c : colonies) {
        if (static_cast<int>(c.nation) == nation) {
            ++ownColonies;
            if (UnitActionSystem::isCoastalTile(ctx.state, c.x, c.y)) {
                hasOwnCoastalColony = true;
            }
        }
        int dist = NativeSystem::octagonalDistance(x, y, c.x, c.y);
        if (dist <= 1) {
            return -1;
        }
        if (dist < minSpacing) {
            return -1;
        }
    }

    // Also keep at least 2 tiles away from Native villages where practical (can't found on same tile,
    // and avoid adjacent overcrowding unless forced).
    for (const auto& t : ctx.state.getTribes()) {
        if (NativeSystem::octagonalDistance(x, y, t.x, t.y) <= 1) {
            return -1;
        }
    }

    // Build transient probe ColonyData to query exact Colony yield rules (prime resources,
    // forested/unforested terrain, roads, river bonuses) without duplicating game formulas.
    Colonize::ColonyData probe{};
    probe.x = static_cast<uint16_t>(x);
    probe.y = static_cast<uint16_t>(y);
    probe.nation = static_cast<uint8_t>(nation);
    probe.buildings.docks = 1; // Allow measuring coastal fish potential accurately

    const auto centerYields = Colony::calculateCenterTileYield(probe, ctx.state, &ctx.gameData);
    int centerFood = 0;
    int centerSecondary = 0;
    for (const auto& ty : centerYields) {
        if (ty.cargo == Colonize::CargoType::Food) {
            centerFood += ty.count;
        } else {
            centerSecondary += ty.count;
        }
    }

    int foodPotential = centerFood * 3;
    int cashPotential = centerSecondary * 2;
    int lumberOrePotential = 0;
    int primeBonusCount = 0;

    const auto& cargos = ctx.gameData.getCargos();
    for (int offsetIdx = 0; offsetIdx < 8; ++offsetIdx) {
        int dx = 0, dy = 0;
        Colony::getOffsetFromTileIndex(offsetIdx, dx, dy);
        int tx = x + dx;
        int ty = y + dy;
        if (tx < 0 || tx >= w || ty < 0 || ty >= h) continue;

        // Check prime resource presence via terrain yields spike
        auto foodFarm = Colony::calculatePotentialWorkedTileYield(
            probe, offsetIdx, static_cast<uint8_t>(Colonize::Profession::ExpertFarmer),
            static_cast<uint8_t>(Colonize::Profession::FreeColonist), ctx.state, &ctx.gameData);
        auto fish = Colony::calculatePotentialWorkedTileYield(
            probe, offsetIdx, static_cast<uint8_t>(Colonize::Profession::ExpertFisherman),
            static_cast<uint8_t>(Colonize::Profession::FreeColonist), ctx.state, &ctx.gameData);
        foodPotential += std::max(foodFarm.count, fish.count);

        int bestNonFoodScore = 0;
        for (uint8_t job = 1; job <= 7; ++job) {
            auto yld = Colony::calculatePotentialWorkedTileYield(
                probe, offsetIdx, job,
                static_cast<uint8_t>(Colonize::Profession::FreeColonist), ctx.state, &ctx.gameData);
            if (yld.count <= 0) continue;
            int cargoIdx = static_cast<int>(yld.cargo);
            int unitPrice = (cargoIdx >= 0 && cargoIdx < static_cast<int>(cargos.size()))
                                ? std::max(1, cargos[cargoIdx].startPriceHigh)
                                : 4;
            int val = yld.count * unitPrice;
            if (job == 5 || job == 6) {
                lumberOrePotential += yld.count * 2;
            }
            bestNonFoodScore = std::max(bestNonFoodScore, val);
            if (yld.count >= 5) {
                ++primeBonusCount;
            }
        }
        cashPotential += bestNonFoodScore / 2;
    }

    // Exclude barren polar/desert sites without minimal food sustainability
    if (foodPotential < 8) {
        return 0;
    }

    const bool isCoastal = UnitActionSystem::isCoastalTile(ctx.state, x, y);
    const bool hasRiver = MovementSystem::hasRiverAt(ctx.state, x, y);
    const int claimTribe = NativeSystem::getIndianLandClaimTribe(ctx.state, probe, x, y);
    const bool nearIndianClaim = (claimTribe >= 0);

    int baseScore = foodPotential * 2 + cashPotential + lumberOrePotential + primeBonusCount * 10;

    // Early nation desperately needs at least one ocean port (AI5 coastal bias)
    if (!hasOwnCoastalColony && isCoastal) {
        baseScore += 45;
    } else if (!isCoastal && ownColonies < 2) {
        baseScore -= 20;
    }

    // Avoid settling next to enemy nations unless personality is aggressive
    for (const auto& c : colonies) {
        if (static_cast<int>(c.nation) != nation) {
            int d = NativeSystem::octagonalDistance(x, y, c.x, c.y);
            if (d <= 4 && personality.getProfile().aggression <= 0) {
                baseScore -= 10;
            }
        }
    }

    return std::max(1, personality.adjustSiteScore(baseScore, isCoastal, hasRiver, nearIndianClaim));
}

bool ClassicSiteEvaluator::findBestColonySite(
    const AIContext& ctx,
    int nation,
    int originX,
    int originY,
    int maxRadius,
    const IEuropeanPersonality& personality,
    int& outX,
    int& outY,
    int& outScore
) const {
    const int w = static_cast<int>(ctx.state.getMapWidth());
    const int h = static_cast<int>(ctx.state.getMapHeight());
    const int r = std::max(1, maxRadius);

    int bestX = -1;
    int bestY = -1;
    int bestScore = 0;

    int minX = std::max(1, originX - r);
    int maxX = std::min(w - 2, originX + r);
    int minY = std::max(1, originY - r);
    int maxY = std::min(h - 2, originY + r);

    const int originCid = ctx.blackboard.getContinentId(originX, originY);

    for (int ty = minY; ty <= maxY; ++ty) {
        for (int tx = minX; tx <= maxX; ++tx) {
            if (originCid >= 0 && ctx.blackboard.getContinentId(tx, ty) != originCid) {
                continue;
            }
            int score = evaluateColonySite(ctx, nation, tx, ty, personality);
            if (score <= 0) continue;

            // Gentle distance decay from origin so nearby high-value sites win over marginal distant ones
            int dist = NativeSystem::octagonalDistance(originX, originY, tx, ty);
            int adjusted = std::max(1, score - dist * 2);
            if (adjusted > bestScore) {
                bestScore = adjusted;
                bestX = tx;
                bestY = ty;
            }
        }
    }

    if (bestX < 0) {
        return false;
    }
    outX = bestX;
    outY = bestY;
    outScore = bestScore;
    return true;
}

} // namespace Viceroy::AI
