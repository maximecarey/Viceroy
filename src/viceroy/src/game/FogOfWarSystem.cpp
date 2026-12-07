#include "FogOfWarSystem.h"
#include "colonize/Map.h"
#include "colonize/SaveGame.h"
#include <algorithm>

namespace Viceroy {

bool FogOfWarSystem::hasHernandoDeSoto(
    const GameState& state,
    const Colonize::GameData& gameData,
    int playerNation
) {
    if (playerNation < 0 || playerNation >= Colonize::NUM_NATIONS) {
        return false;
    }

    // Dynamic search for "Hernando de Soto" in Founding Fathers list
    const auto& fathers = gameData.getFoundingFathers();
    for (size_t i = 0; i < fathers.size(); ++i) {
        if (fathers[i].name == "Hernando de Soto") {
            return state.getFoundingFatherOwner(static_cast<int>(i)) == static_cast<int8_t>(playerNation);
        }
    }
    return false;
}

int FogOfWarSystem::getUnitSightRadius(
    const GameState& state,
    const Colonize::GameData& gameData,
    const Colonize::UnitData& unit
) {
    // 1. Check if nation has Hernando de Soto in Continental Congress
    if (hasHernandoDeSoto(state, gameData, unit.owner)) {
        return 2;
    }

    // 2. Scouts and Seasoned Scouts have 2-tile sight radius (5x5 exploration box)
    if (unit.type == static_cast<uint8_t>(Colonize::UnitType::Scout) ||
        unit.profession == static_cast<uint8_t>(Colonize::Profession::SeasonedScout)) {
        return 2;
    }

    // 3. Standard units have 1-tile sight radius (3x3 exploration box)
    return 1;
}

bool FogOfWarSystem::isTileVisible(
    const GameState& state,
    int playerNation,
    int x, int y
) {
    if (x < 0 || x >= state.getMapWidth() || y < 0 || y >= state.getMapHeight()) {
        return false;
    }
    if (playerNation < 0 || playerNation >= Colonize::NUM_NATIONS) {
        return false;
    }

    const uint8_t visByte = state.getTile(3, x, y).full;
    const uint8_t playerMask = static_cast<uint8_t>(0x10 << playerNation);
    return (visByte & playerMask) != 0;
}

bool FogOfWarSystem::revealTile(
    GameState& state,
    int playerNation,
    int x, int y
) {
    if (x < 0 || x >= state.getMapWidth() || y < 0 || y >= state.getMapHeight()) {
        return false;
    }
    if (playerNation < 0 || playerNation >= Colonize::NUM_NATIONS) {
        return false;
    }

    const uint8_t playerMask = static_cast<uint8_t>(0x10 << playerNation);
    auto t3 = state.getTile(3, x, y);
    if ((t3.full & playerMask) == 0) {
        t3.full |= playerMask;
        state.setTile(3, x, y, t3);
        return true;
    }
    return false;
}

bool FogOfWarSystem::revealTilesAround(
    GameState& state,
    const Colonize::GameData& gameData,
    int unitIndex
) {
    const auto* unit = state.getUnit(unitIndex);
    if (!unit || unit->type == 0xFF) {
        return false;
    }

    const int radius = getUnitSightRadius(state, gameData, *unit);
    const int nation = unit->owner;
    if (nation < 0 || nation >= Colonize::NUM_NATIONS) {
        return false;
    }

    const uint8_t playerMask = static_cast<uint8_t>(0x10 << nation);
    bool revealedAny = false;

    for (int dy = -radius; dy <= radius; ++dy) {
        for (int dx = -radius; dx <= radius; ++dx) {
            const int tx = unit->x + dx;
            const int ty = unit->y + dy;

            if (tx < 0 || tx >= state.getMapWidth() || ty < 0 || ty >= state.getMapHeight()) {
                continue;
            }

            auto t3 = state.getTile(3, tx, ty);
            if ((t3.full & playerMask) == 0) {
                t3.full |= playerMask;
                state.setTile(3, tx, ty, t3);
                revealedAny = true;

                // Check for first sighting of New World coastal land
                if (nation == state.getHumanPlayerIndex() &&
                    state.getEventFlags().discoveryOfTheNewWorld == 0 &&
                    !state.hasPendingNewWorldDiscovery()) {
                    const auto t0 = state.getTile(0, tx, ty);
                    const bool isLand = !Colonize::isWaterTile(t0.full) &&
                                        !Colonize::isArcticTile(t0.full) &&
                                        ty > 0 && ty < state.getMapHeight() - 1;
                    if (isLand) {
                        bool isCoastal = false;
                        for (int ady = -1; ady <= 1 && !isCoastal; ++ady) {
                            for (int adx = -1; adx <= 1 && !isCoastal; ++adx) {
                                if (adx == 0 && ady == 0) continue;
                                const int atx = tx + adx;
                                const int aty = ty + ady;
                                if (atx >= 0 && atx < state.getMapWidth() && aty >= 0 && aty < state.getMapHeight()) {
                                    const auto at0 = state.getTile(0, atx, aty);
                                    if (Colonize::isWaterTile(at0.full)) {
                                        isCoastal = true;
                                    }
                                }
                            }
                        }
                        if (isCoastal) {
                            state.setPendingNewWorldDiscovery(true);
                        }
                    }
                }

            }
        }
    }

    return revealedAny;
}

} // namespace Viceroy
