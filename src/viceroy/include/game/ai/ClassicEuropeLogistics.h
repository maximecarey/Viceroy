#pragma once

#include "AIStrategies.h"

namespace Viceroy::AI {

/**
 * MS-DOS OVL13:5c8c Europe logistics & crown subsidy engine.
 * Applies annual economic liquidity subsidies (scaled by difficulty & profile),
 * sells/liquidates Europe-bound cargoes, buys lacking transport or combat vessels,
 * maintains Arsenal/Stable weapon reserves, recruits waiting dock immigrants,
 * and dispatches ships across the Atlantic to New World staging coordinates.
 */
class ClassicEuropeLogistics final : public IEuropeLogisticsStrategy {
public:
    void manageEuropeAndSubsidies(
        AIContext& ctx,
        int nation,
        const IEuropeanPersonality& personality
    ) override;

private:
    void applyCrownSubsidy(
        AIContext& ctx,
        int nation,
        const IEuropeanPersonality& personality
    ) const;

    void liquidateEuropeShipCargoes(AIContext& ctx, int nation) const;

    void procureNavalVessels(
        AIContext& ctx,
        int nation,
        const IEuropeanPersonality& personality
    ) const;

    void recruitAndLoadDockUnits(
        AIContext& ctx,
        int nation,
        const IEuropeanPersonality& personality
    ) const;

    void dispatchReadyEuropeShips(AIContext& ctx, int nation) const;
};

} // namespace Viceroy::AI
