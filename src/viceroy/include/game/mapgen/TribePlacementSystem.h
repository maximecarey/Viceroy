#pragma once

#include "game/GameState.h"
#include "colonize/GameData.h"
#include <cstdint>
#include <optional>

namespace Viceroy {

struct TribePlacementResult {
    int capitalsPlaced = 0;
    int villagesPlaced = 0;
    int bravesSpawned = 0;
    int tilesClaimed = 0;
};

/**
 * Populates Native American civilizations, tribal capitals, subordinate villages,
 * starting Braves, tribal gold treasuries, and Layer 2 tribal land ownership.
 */
class TribePlacementSystem {
public:
    /**
     * Populate Native American civilizations, capitals, villages, starting Braves,
     * tribal gold treasuries, IndianRelationsData, Layer 1 settlement/unit flags,
     * and Layer 2 tribal land ownership across the map.
     *
     * Works identically on ClassicDosMapGenerator worlds, custom IMapGenerator worlds
     * (of any mapWidth x mapHeight), and the historical America map (AMER2.MP via
     * TRIBE.TXT).
     */
    static TribePlacementResult populateTribes(
        GameState& state,
        const Colonize::GameData& gameData,
        bool isAmericaMap,
        std::optional<uint32_t> seed = std::nullopt
    );

    /**
     * Claim a tile in Layer 2 for the given Indian tribe owner byte (4..11) if
     * it is non-Arctic land and currently unowned wilderness (upper nibble 0x0F).
     */
    static bool claimUnownedLandForTribe(
        GameState& state,
        int x, int y,
        uint8_t tribeOwnerByte
    );
};

} // namespace Viceroy
