#pragma once

#include "AIStrategies.h"

namespace Viceroy::AI {

/**
 * MS-DOS OVL14:0000..035e colony governor.
 * Reassigns citizen labor (guaranteeing food surplus >= target, prioritizing
 * Liberty Bells/Hammers/Refineries/Crosses), evaluates the 22-step recursive
 * building priority queue, handles rush-buying, and arms/equips idle citizens
 * into Soldiers, Dragoons, or Pioneers when local stocks permit.
 */
class ClassicColonyGovernor final : public IColonyGovernor {
public:
    void governColony(
        AIContext& ctx,
        int nation,
        int colonyIndex,
        const IEuropeanPersonality& personality
    ) override;

    int selectNextBuildingProject(
        const AIContext& ctx,
        int nation,
        int colonyIndex,
        const IEuropeanPersonality& personality
    ) const override;

private:
    void reassignCitizens(
        AIContext& ctx,
        int nation,
        int colonyIndex,
        const IEuropeanPersonality& personality
    ) const;

    void considerRushBuy(
        AIContext& ctx,
        int nation,
        int colonyIndex,
        const IEuropeanPersonality& personality
    ) const;

    void considerLocalEquipping(
        AIContext& ctx,
        int nation,
        int colonyIndex,
        const IEuropeanPersonality& personality
    ) const;
};

} // namespace Viceroy::AI
