#pragma once

#include "AIStrategies.h"

namespace Viceroy::AI {

/**
 * MS-DOS OVL13:03ce / OVL13:0653 colony site evaluator.
 * Evaluates food base, cash crop / ore / silver potential, prime resources,
 * river access, coast access, colony spacing constraints, and Indian land claims.
 */
class ClassicSiteEvaluator final : public ISiteEvaluator {
public:
    int evaluateColonySite(
        const AIContext& ctx,
        int nation,
        int x,
        int y,
        const IEuropeanPersonality& personality
    ) const override;

    bool findBestColonySite(
        const AIContext& ctx,
        int nation,
        int originX,
        int originY,
        int maxRadius,
        const IEuropeanPersonality& personality,
        int& outX,
        int& outY,
        int& outScore
    ) const override;
};

} // namespace Viceroy::AI
