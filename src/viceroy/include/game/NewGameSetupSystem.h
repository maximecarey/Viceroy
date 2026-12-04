#pragma once

#include "GameState.h"
#include "colonize/GameData.h"
#include <SDL2/SDL.h>
#include <array>
#include <cstdint>
#include <optional>

namespace Viceroy {

/**
 * New Game Starting Expedition, Sea-Lane Placement & Initial Fog-of-War System.
 *
 * Implements the authentic MS-DOS VICEROY.EXE Turn-0 initialization:
 * - Assigns each European power to one of 4 latitude bands along the eastern Sea Lanes
 *   (human restricted to middle bands {1, 2} on Random Worlds; all 4 bands on America).
 * - Scans west from column mapWidth - 2 to locate the westernmost Sea Lane tile in each band.
 * - Spawns each active nation's starting ship (Merchantman for Dutch, Caravel otherwise)
 *   carrying a Pioneer (100 tools, Hardy Pioneer for France) and Soldier (Veteran Soldier
 *   for Discoverer/Explorer human or for Spain at any difficulty), both in sentry orders.
 * - Immediately brings the human expedition onto the map, centers active unit & viewport,
 *   and reveals its ordinary 1-tile (3x3) line-of-sight area. AI expeditions begin in
 *   EuropeTransitState::ExpectedSoonInAmerica and arrive on Turn 1 via TurnSystem.
 * - Initializes European starting market prices/volumes (from NAMES.TXT @CARGO),
 *   difficulty-aware dock recruits (NAMES.TXT @JOB), King war country, and Founding
 *   Father offer PRNG state via initializeEconomyAndRecruits().
 */
class NewGameSetupSystem {
public:
    /**
     * Initialize Turn-0 European commodity starting prices and market volumes (600..999),
     * King European war state, Founding Father offer PRNG state, and initial European
     * dock recruit slots (with Discoverer/Explorer human and Spanish Missionary overrides).
     */
    static void initializeEconomyAndRecruits(
        GameState& state,
        const Colonize::GameData& gameData,
        std::optional<uint32_t> seed = std::nullopt
    );

    /**
     * Assign each European nation (0..3) a distinct starting latitude band and resolve
     * its westernmost Sea Lane coordinates, storing them in NationData::lastSeaLaneX/Y.
     *
     * @param state Active GameState (uses map dimensions, tiles, and human player index).
     * @param isAmericaMap True for historical America scenario (human may draw any band 0..3);
     *                     false for Random World (human restricted to middle bands 1..2).
     * @param seed Optional deterministic PRNG seed for testing.
     * @return Assigned (x, y) coordinates indexed by nation (0..3).
     */
    static std::array<SDL_Point, Colonize::NUM_NATIONS> assignStartingSeaLanes(
        GameState& state,
        bool isAmericaMap,
        std::optional<uint32_t> seed = std::nullopt
    );

    /**
     * Spawn starting expeditions for all active European powers, board their Pioneer and
     * Soldier passengers in Sentry orders, land the human player's ship onto the map with
     * 3x3 Fog of War revealed, and center active unit + viewport on the ship.
     *
     * @param state Active GameState.
     * @param gameData Loaded GameData tables.
     * @param isAmericaMap True for historical America scenario, false for Random World.
     * @param seed Optional deterministic PRNG seed for testing.
     * @return Unit index of the human player's starting ship, or -1 if no human nation exists.
     */
    static int initializeStartingExpeditions(
        GameState& state,
        const Colonize::GameData& gameData,
        bool isAmericaMap,
        std::optional<uint32_t> seed = std::nullopt
    );
};

} // namespace Viceroy
