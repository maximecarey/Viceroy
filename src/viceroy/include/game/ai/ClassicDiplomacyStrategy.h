#pragma once

#include "AIStrategies.h"

namespace Viceroy::AI {

/**
 * MS-DOS OVL15 European diplomacy evaluator, interactive audience handler,
 * scout/merchant colony entry resolver, and macro-events (OVL04:5896 King's
 * foreign wars, OVL06:0d3c Spanish Succession, OVL03:1e64 AI Independence).
 */
class ClassicDiplomacyStrategy final : public IEuropeanDiplomacyStrategy {
public:
    void evaluateTurnDiplomacy(
        AIContext& ctx,
        int nation,
        const IEuropeanPersonality& personality
    ) override;

    void evaluateMacroEvents(AIContext& ctx) override;

    void initiateEuropeanAudience(
        AIContext& ctx,
        int aiNation,
        int humanNation,
        const IEuropeanPersonality& personality
    ) override;

    void resolveScoutColonyEntry(
        AIContext& ctx,
        int unitIndex,
        int colonyIndex
    ) override;

    void resolveMerchantColonyEntry(
        AIContext& ctx,
        int unitIndex,
        int colonyIndex
    ) override;

    bool checkFirstContact(
        AIContext& ctx,
        int aiNation,
        int humanNation,
        const IEuropeanPersonality& personality
    ) override;

private:
    void evaluateAIvsAIDiplomacyTick(AIContext& ctx);
    void evaluateSpanishSuccession(AIContext& ctx) const;
    void evaluateAIDeclarationOfIndependence(AIContext& ctx, int aiNation) const;
    void evaluateKingsForeignWars(AIContext& ctx) const;
};

} // namespace Viceroy::AI
