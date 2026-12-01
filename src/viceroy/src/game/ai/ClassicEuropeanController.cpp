#include "ClassicEuropeanController.h"
#include "../CongressSystem.h"
#include "../GameState.h"
#include <algorithm>

namespace Viceroy::AI {

ClassicEuropeanController::ClassicEuropeanController(
    IColonyGovernor& governor,
    IEuropeLogisticsStrategy& logistics,
    IUnitTacticsStrategy& tactics,
    IEuropeanDiplomacyStrategy& diplomacy
)
    : governor_(&governor),
      logistics_(&logistics),
      tactics_(&tactics),
      diplomacy_(&diplomacy) {}

void ClassicEuropeanController::executeNationTurn(
    AIContext& ctx,
    int nation,
    const IEuropeanPersonality& personality
) {
    if (nation < 0 || nation >= 4) {
        return;
    }
    if (ctx.state.getPlayerControl(nation) != Colonize::PlayerControl::AI) {
        return;
    }

    // Stage 1: Colony Governance (OVL14 citizen optimization, 22-step build queue, rush buy, local arming)
    const int colonyCount = static_cast<int>(ctx.state.getColonies().size());
    for (int ci = 0; ci < colonyCount; ++ci) {
        const auto* col = ctx.state.getColony(ci);
        if (col && static_cast<int>(col->nation) == nation) {
            governor_->governColony(ctx, nation, ci, personality);
        }
    }

    // Stage 2: Continental Congress / Founding Father Nomination & Election
    evaluateFoundingFatherElection(ctx, nation, personality);

    // Stage 3: Europe Logistics, Subsidies, Fleet Procurement & Dispatch (OVL13:5c8c)
    logistics_->manageEuropeAndSubsidies(ctx, nation, personality);

    // Stage 4: Continental Analysis, Goals, AI1..AI19 Orders & 2-Pass Movement (OVL13:09de)
    tactics_->executeContinentalTactics(ctx, nation, personality);

    // Stage 5: Turn Diplomacy Evaluation (OVL15)
    diplomacy_->evaluateTurnDiplomacy(ctx, nation, personality);
}

void ClassicEuropeanController::evaluateFoundingFatherElection(
    AIContext& ctx,
    int nation,
    const IEuropeanPersonality& personality
) const {
    const auto nEnum = static_cast<Colonize::Nation>(nation);
    if (CongressSystem::isNominationNeeded(ctx.state, nEnum)) {
        auto eligible = CongressSystem::getEligibleCandidates(ctx.state, nEnum, ctx.gameData);
        if (!eligible.empty()) {
            const int year = static_cast<int>(ctx.state.getYear());
            const auto& fathers = ctx.gameData.getFoundingFathers();
            auto bestIt = eligible.front();
            int bestWeight = -1;

            for (auto candidate : eligible) {
                int idx = static_cast<int>(candidate);
                int w = 1;
                if (idx >= 0 && idx < static_cast<int>(fathers.size())) {
                    const auto& ff = fathers[idx];
                    w = (year < 1600) ? ff.weight1500 : ((year < 1700) ? ff.weight1600 : ff.weight1700);
                }
                int cat = CongressSystem::getFatherCategory(candidate);
                // Match category affinity against personality axes
                if (cat == 2 && personality.getProfile().aggression > 0) w += 3;   // Military
                if (cat == 0 && personality.getProfile().mercantile > 0) w += 3;   // Trade
                if (cat == 1 && personality.getProfile().expansionism > 0) w += 3; // Exploration
                if (cat == 3 && personality.getProfile().prioritizeFoundingFathers) w += 2; // Political
                if (w > bestWeight) {
                    bestWeight = w;
                    bestIt = candidate;
                }
            }
            CongressSystem::nominateCandidate(ctx.state, nEnum, bestIt);
        }
    }

    if (CongressSystem::isElectionThresholdReached(ctx.state, nEnum)) {
        const auto& nationData = ctx.state.getNation(nation);
        int16_t curFather = nationData.nextFoundingFather;
        if (curFather >= 0 && curFather < Colonize::NUM_FOUNDING_FATHERS) {
            CongressSystem::electFather(
                ctx.state,
                nEnum,
                static_cast<Colonize::FoundingFatherId>(curFather),
                ctx.gameData
            );
        }
    }
}

} // namespace Viceroy::AI
