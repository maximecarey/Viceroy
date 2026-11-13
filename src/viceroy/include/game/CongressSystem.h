#pragma once

#include "colonize/GameData.h"
#include "colonize/SaveGame.h"
#include "game/GameState.h"
#include <vector>

namespace Viceroy {

/**
 * Continental Congress & Founding Fathers progression system (Epic 4).
 *
 * Implements liberty bell accumulation, election threshold calculations,
 * candidate nomination from the 5 categories (Trade, Exploration, Military,
 * Political, Religious), and execution of immediate and passive leader traits.
 */
class CongressSystem {
public:
    /**
     * Compute the exact liberty bells required to elect the next Founding Father.
     * Reverse-engineered directly from VICEROY.EXE (function 0x3c0b6).
     *
     * @param state GameState containing difficulty, current year, and nation state.
     * @param nation European power to evaluate.
     * @return Required accumulated bells.
     */
    static int calculateBellsRequired(const GameState& state, Colonize::Nation nation);

    /**
     * Returns up to 5 eligible candidates for nomination (one from each of the 5
     * categories: Trade, Exploration, Military, Political, Religious) that are
     * not currently owned by any nation.
     */
    static std::vector<Colonize::FoundingFatherId> getEligibleCandidates(
        const GameState& state,
        Colonize::Nation nation,
        const Colonize::GameData& gameData
    );

    /**
     * Set the currently nominated Founding Father candidate for a nation.
     */
    static void nominateCandidate(
        GameState& state,
        Colonize::Nation nation,
        Colonize::FoundingFatherId fatherId
    );

    /**
     * Elect a nominated Founding Father into a nation's Continental Congress.
     * Sets ownership, increments counter, resets accumulated bells, and triggers
     * any immediate one-time historical bonuses.
     */
    static void electFather(
        GameState& state,
        Colonize::Nation nation,
        Colonize::FoundingFatherId fatherId,
        const Colonize::GameData& gameData
    );

    /**
     * Check if a nation has reached the election threshold for its nominated father.
     */
    static bool isElectionThresholdReached(const GameState& state, Colonize::Nation nation);

    /**
     * Check if a nation needs to nominate a new candidate (nextFoundingFather == -1).
     */
    static bool isNominationNeeded(const GameState& state, Colonize::Nation nation);

    /**
     * Helper to get category for a Founding Father (0=Trade, 1=Exploration, 2=Military, 3=Political, 4=Religious).
     */
    static int getFatherCategory(Colonize::FoundingFatherId fatherId);
};

} // namespace Viceroy

