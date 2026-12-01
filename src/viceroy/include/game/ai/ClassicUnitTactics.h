#pragma once

#include "AIStrategies.h"

namespace Viceroy::AI {

/**
 * MS-DOS OVL13:09de continental unit tactics, AI1..AI19 order dispatch,
 * 2-pass unit loop with 20-step runaway guard, and REF amphibious invasion.
 */
class ClassicUnitTactics final : public IUnitTacticsStrategy {
public:
    explicit ClassicUnitTactics(const ISiteEvaluator& siteEvaluator)
        : siteEvaluator_(&siteEvaluator) {}

    void setSiteEvaluator(const ISiteEvaluator& siteEvaluator) { siteEvaluator_ = &siteEvaluator; }

    void executeContinentalTactics(
        AIContext& ctx,
        int nation,
        const IEuropeanPersonality& personality
    ) override;

    void executeREFInvasion(AIContext& ctx) override;

private:
    const ISiteEvaluator* siteEvaluator_;

    void analyzeContinentsAndGoals(
        AIContext& ctx,
        int nation,
        const IEuropeanPersonality& personality
    ) const;

    void assignUnitOrders(
        AIContext& ctx,
        int nation,
        const IEuropeanPersonality& personality
    ) const;

    bool stepSingleUnit(
        AIContext& ctx,
        int nation,
        int unitIndex,
        const IEuropeanPersonality& personality,
        bool* outRemovedAtOrBeforeSelf = nullptr
    ) const;

    bool moveUnitStepToward(
        AIContext& ctx,
        int unitIndex,
        int targetX,
        int targetY
    ) const;
};

} // namespace Viceroy::AI
