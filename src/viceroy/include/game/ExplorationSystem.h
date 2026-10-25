#pragma once

#include "GameState.h"
#include "colonize/GameData.h"
#include <cstdint>
#include <string>

namespace Viceroy {

/**
 * Outcome category from investigating a Lost City Rumor tile.
 */
enum class RumorOutcomeType {
    None,
    FountainOfYouth,       ///< @LOSTCITY1: Immigrants rush to docks in Europe
    CibolaTreasure,        ///< @LOSTCITY2: Seven Cities of Cibola (huge treasure train)
    LostCivilization,      ///< @LOSTCITY3: Small treasure from ruins of lost civilization
    BurialMounds,          ///< @LOSTCITY4: Strange burial mounds (choice: search or stay clear)
    UnitVanished,          ///< @LOSTCITY5: Unit disappeared without a trace
    NothingButRumors,      ///< @LOSTCITY6: Harmless rumors
    FriendlyChiefGift,     ///< @LOSTCITY7: Gift from friendly chief
    HolyShrineTrespass,    ///< @LOSTCITY8: Treasure + slight Indian alarm
    ColonySurvivors,       ///< @LOSTCITY9: Free colonist unit joins
    SacredBurialAmbush,    ///< @SCREWED: Sacred burial grounds without choice

    // Backward-compatible aliases for existing tests
    GoldTrinkets = LostCivilization,
    AncientCityTreasure = CibolaTreasure,
    AncientBurialGrounds = BurialMounds,
    HostileAmbush = UnitVanished
};

/**
 * Secondary outcome for Indian burial grounds (@LOSTCITY4 option 0 or @SCREWED).
 */
enum class BurialOutcomeType {
    None,
    ColdAndEmpty,          ///< @BURIAL1: Cold and empty mounds
    SmallTrinkets,         ///< @BURIAL2: Small trinkets (%NUMBER0$)
    IncredibleTreasure     ///< @BURIAL3: Incredible treasure train (%NUMBER1$)
};

/**
 * Details of resolved Lost City Rumor.
 */
struct RumorResolution {
    RumorOutcomeType type = RumorOutcomeType::None;
    BurialOutcomeType burialType = BurialOutcomeType::None;
    std::string dialogName;            // e.g. "LOSTCITY1", "LOSTCITY2", ..., "SCREWED"
    std::string secondaryDialogName;   // e.g. "BURIAL1", "BURIAL2", "BURIAL3"
    std::string advisorAsset;          // e.g. "MSS3.SS" (Fur trapper exploration advisor)
    int soundEffectId = -1;            // 55 (Fountain), 60 (Cibola), 51 (Burial), etc.
    int goldAmount = 0;                // For direct gold or treasure train
    int secondaryGoldAmount = 0;       // For burial outcome
    int treasureUnitIndex = -1;
    int newUnitIndex = -1;
    int immigrantsRecruited = 0;
    int unitIndex = -1;
    int tileX = -1;
    int tileY = -1;
    int nation = 0;
    std::string tribeName;             // %STRING0 for @LOSTCITY8, @SCREWED
    std::string nationName;            // %STRING0 for @LOSTCITY9
    std::string description;
};

/**
 * Lost City Rumors, Burial Grounds & Ruin Exploration Engine.
 * 
 * Implements Story 1.7:
 * - Identifies authentic Lost City Rumor tiles (Layer 0 phys + Layer 2 upper nibble == 0x0F).
 * - Resolves discoveries upon unit entry according to GAME.TXT dialog definitions:
 *   - @LOSTCITY1: Fountain of Youth
 *   - @LOSTCITY2: Seven Cities of Cibola (Huge Treasure Train)
 *   - @LOSTCITY3: Small treasure
 *   - @LOSTCITY4: Burial Mounds (choice: Option 0 "Let us search for treasure!", Option 1 "Stay clear")
 *   - @SCREWED: Sacred Indian burial grounds (immediate massive anger, then @BURIAL1..3)
 *   - @BURIAL1..3: Burial exploration outcomes (Cold and empty / Trinkets / Incredible treasure)
 *   - @LOSTCITY5: Unit vanished without a trace
 *   - @LOSTCITY6: Harmless rumors
 *   - @LOSTCITY7: Friendly chief gift
 *   - @LOSTCITY8: Trespassing holy shrines (treasure + slight Indian alarm)
 *   - @LOSTCITY9: Free colonist unit joins
 * - Enforces Hernando de Soto rule: outcomes never negative or hostile when de Soto is in Congress.
 * - Clears rumor feature from map upon exploration.
 */
class ExplorationSystem {
public:
    /**
     * Check if the tile at (x, y) currently possesses an unexplored Lost City Rumor.
     */
    static bool hasRumorAt(const GameState& state, int x, int y);

    /**
     * Resolve exploration of a Lost City Rumor tile by the specified unit.
     * 
     * @param state Active GameState to mutate.
     * @param gameData Loaded GameData tables.
     * @param unitIndex Index of unit discovering the rumor.
     * @param x Tile X coordinate.
     * @param y Tile Y coordinate.
     * @param rollOverride Optional deterministic roll (1-10 deterministic outcome, or 11-100 percentage roll).
     * @return RumorResolution containing outcome details.
     */
    static RumorResolution resolveRumor(
        GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex,
        int x, int y,
        int rollOverride = 0
    );

    /**
     * Escalate Indian alarm/anger across native tribes or relations.
     */
    static void escalateIndianAlarm(
        GameState& state,
        int nation,
        int amount,
        int tileX = -1,
        int tileY = -1
    );

    /**
     * Apply burial exploration side effects (gold directly into treasury or spawning a treasure train).
     */
    static void applyBurialOutcome(
        GameState& state,
        const Colonize::GameData& gameData,
        RumorResolution& rumor
    );

    /**
     * Return exploration advisor portrait sprite sheet asset for a European nation (ENGLND1.SS, etc.).
     */
    static std::string getAdvisorAssetForNation(int nation);

    /**
     * Check if a European nation has William Brewster in the Continental Congress.
     */
    static bool hasWilliamBrewster(
        const GameState& state,
        const Colonize::GameData& gameData,
        Colonize::Nation nation
    );

    /**
     * Roll a new replacement recruit profession according to authentic game odds.
     * Excludes Petty Criminals and Indentured Servants if player has William Brewster.
     */
    static uint8_t rollRecruitProfession(
        const GameState& state,
        const Colonize::GameData& gameData,
        Colonize::Nation nation
    );
};

} // namespace Viceroy
