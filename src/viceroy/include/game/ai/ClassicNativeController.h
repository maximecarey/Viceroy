#pragma once

#include "AIStrategies.h"

namespace Viceroy::AI {

/**
 * MS-DOS OVL12 (native turn simulation, 9-direction brave patrolling/raiding,
 * alarm decay, grudge/mission burn checks, extinction) and OVL16:0eda ambush
 * raid engine + Native diplomacy / chief audience & gifting handler.
 */
class ClassicNativeController final
    : public INativeTribeController,
      public INativeDiplomacyStrategy {
public:
    void executeNativeTurn(
        AIContext& ctx,
        int tribeId,
        const INativePersonality& personality
    ) override;

    void initiateChiefAudience(
        AIContext& ctx,
        int unitIndex,
        int villageIndex,
        const INativePersonality& personality
    ) override;

    void evaluateGiftOrWarning(
        AIContext& ctx,
        int tribeId,
        int villageIndex,
        int targetNation,
        const INativePersonality& personality
    ) override;

private:
    void updateTribalVillagesAndAlarm(
        AIContext& ctx,
        int tribeId,
        const INativePersonality& personality
    ) const;

    void executeTribalBraves(
        AIContext& ctx,
        int tribeId,
        const INativePersonality& personality
    );

    void executeSurpriseColonyRaid(
        AIContext& ctx,
        int tribeId,
        int braveIdx,
        int colonyIdx,
        int homeVillageIdx,
        const INativePersonality& personality,
        int* outRemovedAtOrBeforeCount = nullptr
    ) const;

    void evaluateGiftOrWarningInternal(
        AIContext& ctx,
        int tribeId,
        int villageIndex,
        int targetNation,
        const INativePersonality& personality,
        int preferredColonyIdx,
        const Colonize::UnitData* visitingBraveSnap,
        int visitingBraveIdx
    );
};

} // namespace Viceroy::AI
