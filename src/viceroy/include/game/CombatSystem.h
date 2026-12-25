#pragma once

#include "GameState.h"
#include "colonize/GameData.h"
#include "colonize/SaveGame.h"
#include <string>
#include <vector>
#include <cstdint>
#include <optional>

namespace Viceroy {

/**
 * Individual modifier contributing to combat strength.
 */
struct CombatModifier {
    std::string label;  ///< Label from LABELS.TXT (e.g. "Terrain", "Fortified", "Colony", "Ambush")
    int percent = 0;    ///< Positive for bonuses (+50%), negative for penalties (-75%)
};

/**
 * Breakdown of combat odds between attacker and defender.
 */
struct CombatOdds {
    int attackerUnitIndex = -1;
    int defenderUnitIndex = -1;
    int defenderColonyIndex = -1;
    int defenderVillageIndex = -1;

    uint8_t attackerType = 0;
    uint8_t defenderType = 0;
    uint8_t attackerOwner = 0;
    uint8_t defenderOwner = 0;

    std::string attackerName;
    std::string defenderName;

    float baseAttack = 0.0f;
    float baseDefense = 0.0f;

    std::vector<CombatModifier> attackModifiers;
    std::vector<CombatModifier> defenseModifiers;

    float effectiveAttack = 0.0f;
    float effectiveDefense = 0.0f;

    float attackerWinProbability = 0.5f; ///< [0.0, 1.0]
    int attackerWinPercent = 50;         ///< [0, 100]
};

/**
 * Cascade outcome for a unit that lost in battle.
 */
enum class CombatLossType {
    None,
    Demoted,            ///< Dragoon -> Soldier, Soldier -> Colonist, Mtd. Warrior -> Armed Brave -> Brave
    Captured,           ///< Unarmed Colonist / Pioneer / Scout / Missionary captured as prisoner
    Disarmed,           ///< Muskets or horses lost
    DamagedArtillery,   ///< Artillery damaged (moves at reduced speed)
    DestroyedArtillery, ///< Damaged artillery destroyed
    DamagedShip,        ///< Naval ship damaged, sent to home port for repairs
    SunkPrivateer,      ///< Privateer permanently sunk
    CapturedWagon,      ///< Wagon train captured by victor
    CapturedTreasure    ///< Treasure train looted by victor
};

/**
 * Plundered cargo item candidate for seizure.
 */
struct SeizableCargo {
    int holdIndex = -1;
    int cargoType = -1;
    int amount = 0;
    std::string cargoName;
};

/**
 * Detailed result of a resolved combat encounter.
 */
struct CombatResult {
    bool attackerWon = false;
    CombatOdds odds;

    CombatLossType attackerLoss = CombatLossType::None;
    CombatLossType defenderLoss = CombatLossType::None;

    int attackerNewType = -1;
    int defenderNewType = -1;

    bool attackerPromotedToVeteran = false;
    bool defenderPromotedToVeteran = false;

    // Plunder & Spoils
    int plunderedGold = 0;
    int plunderedCargoType = -1;
    int plunderedCargoAmount = 0;
    bool capturedColony = false;
    bool burnedColony = false;
    bool raidedColony = false;
    bool destroyedVillage = false;
    int treasureSpawnGold = 0;

    // Cargo seizure details (Story 6.4 & @PICKACARGO)
    bool requiresCargoChoice = false;
    int victorShipIndex = -1;
    int defeatedShipIndex = -1;
    int victorEmptyHolds = 0;
    std::vector<SeizableCargo> seizableCargoes;

    // Authentic dialog & event info
    std::string dialogName;
    std::string soundName;
    std::vector<std::string> stringTokens;
    std::vector<int> numberTokens;

    // Number of units removed at indices <= odds.attackerUnitIndex (for caller loop index adjustment)
    int removedAtOrBeforeAttacker = 0;
};

/**
 * Result of checking whether moving into a tile constitutes an attack or requires treaty breaking.
 */
enum class CombatIntentStatus {
    None,               ///< No combat (friendly or empty tile)
    AttackHostileUnit,  ///< Tile has hostile enemy unit
    AttackHostileColony,///< Tile has hostile enemy colony
    AttackHostileVillage,///< Tile has hostile Indian village
    PeaceTreatyPrompt,  ///< Tile has peaceful European entity (prompts @HAVETREATY)
    IndianAttackPrompt, ///< Tile has neutral/peaceful Indian settlement (prompts @WHACKINDIANS)
    InvalidPrivateer,   ///< Only warships/privateers can attack ships (@SHIPCOMBAT)
    CannotAttack        ///< Non-combatant land unit cannot initiate attack (@CANNOTATTACK)
};

struct CombatIntent {
    CombatIntentStatus status = CombatIntentStatus::None;
    int targetUnitIndex = -1;
    int targetColonyIndex = -1;
    int targetVillageIndex = -1;
    uint8_t targetNation = 0;
};

/**
 * Mercenary package configuration for Story 6.5.
 */
struct MercenaryPackage {
    int goldCost = 3500;
    int veteranDragoons = 1;
    int veteranSoldiers = 1;
    int artillery = 1;
    std::string description;
};

/**
 * Combat Resolution, Military Warfare & Naval Engagements Engine (Epic 6).
 */
class CombatSystem {
public:
    // =========================================================================
    // 1. Diplomatic Stance & Hostility Detection
    // =========================================================================

    static bool isAtWar(const GameState& state, uint8_t nationA, uint8_t nationB);
    static void setWar(GameState& state, uint8_t nationA, uint8_t nationB, bool atWar);

    static bool hasPeaceTreaty(const GameState& state, uint8_t nationA, uint8_t nationB);
    static void setPeaceTreaty(GameState& state, uint8_t nationA, uint8_t nationB, bool hasTreaty);

    /**
     * Check whether moving an active unit onto destination tile (toX, toY) represents combat.
     */
    static CombatIntent checkCombatIntent(
        const GameState& state,
        const Colonize::GameData& gameData,
        int attackingUnitIndex,
        int toX, int toY
    );

    // =========================================================================
    // 2. Strongest Defender Selection
    // =========================================================================

    /**
     * Find the best defending unit index on a tile or colony.
     * Implements Paul Revere minuteman arming if colony has no military defenders and warehouse has >= 50 muskets.
     */
    static int findStrongestDefender(
        GameState& state,
        const Colonize::GameData& gameData,
        int toX, int toY,
        int attackingUnitIndex = -1
    );

    // =========================================================================
    // 3. Combat Strength & Odds Calculation (Story 6.1)
    // =========================================================================

    static float getBaseAttack(const Colonize::GameData& gameData, uint8_t unitType);
    static float getBaseDefense(const Colonize::GameData& gameData, uint8_t unitType);

    static bool isVeteran(const Colonize::UnitData& unit);

    /**
     * Calculate comprehensive combat odds between attacker and defender.
     */
    static CombatOdds calculateCombatOdds(
        const GameState& state,
        const Colonize::GameData& gameData,
        int attackerUnitIndex,
        int defenderUnitIndex,
        int defenderColonyIndex = -1,
        int defenderVillageIndex = -1
    );

    // =========================================================================
    // 4. Battle Resolution & Loss Cascade Hierarchy (Story 6.2)
    // =========================================================================

    /**
     * Resolve combat probabilistically and execute loss cascades, promotions, and plundering.
     * @param state Active GameState to mutate.
     * @param gameData GameData tables.
     * @param odds Evaluated odds.
     * @param forceAttackerWin Optional deterministic override for testing.
     * @return Full combat resolution details.
     */
    static CombatResult resolveCombat(
        GameState& state,
        const Colonize::GameData& gameData,
        const CombatOdds& odds,
        std::optional<bool> forceAttackerWin = std::nullopt
    );

    // =========================================================================
    // 5. Colony Sieges, Capture & Coastal Fort Bombardment (Story 6.3)
    // =========================================================================

    static bool resolveColonyCapture(
        GameState& state,
        const Colonize::GameData& gameData,
        int colonyIndex,
        uint8_t conquerorNation,
        int& outPlunderedGold
    );

    /**
     * Check if a coastal fort or fortress opens fire on an adjacent moving enemy ship.
     * Returns true if bombardment occurred.
     */
    static bool checkCoastalFortBombardment(
        GameState& state,
        const Colonize::GameData& gameData,
        int shipUnitIndex,
        int shipX, int shipY,
        CombatResult* outResult = nullptr
    );

    // =========================================================================
    // 6. Naval Warfare & Privateer Commerce Raiding (Story 6.4)
    // =========================================================================

    /**
     * Inspect a defeated ship's holds and retrieve non-empty cargo holds.
     */
    static std::vector<SeizableCargo> getSeizableCargoes(
        const GameState& state,
        const Colonize::GameData& gameData,
        int defeatedShipIndex
    );

    /**
     * Get the number of available empty cargo holds on a ship.
     */
    static int getAvailableCargoHolds(
        const GameState& state,
        const Colonize::GameData& gameData,
        int shipIndex
    );

    /**
     * Transfer a specific hold's cargo from defeated ship to victor ship.
     */
    static bool transferSeizedCargo(
        GameState& state,
        int victorShipIndex,
        int defeatedShipIndex,
        int defeatedHoldIndex,
        int& outCargoType,
        int& outCargoAmount
    );

    /**
     * Plunder cargo from a defeated merchant ship into a victorious privateer/warship.
     */
    static void plunderShipCargo(
        GameState& state,
        int victorShipIndex,
        int defeatedShipIndex,
        int& outCargoType,
        int& outCargoAmount
    );

    /**
     * Check if a moving ship is stopped by an armed foreign warship's 1-square patrol zone.
     */
    static bool isBlockedByPatrolZone(
        const GameState& state,
        const Colonize::GameData& gameData,
        int movingShipIndex,
        int targetX, int targetY
    );

    // =========================================================================
    // 7. Mercenary Forces System (Story 6.5)
    // =========================================================================

    static bool isEligibleForMercenaries(const GameState& state, uint8_t nation);
    static MercenaryPackage getMercenaryOffer(const GameState& state, uint8_t nation);
    static bool executeMercenaryPurchase(
        GameState& state,
        const Colonize::GameData& gameData,
        uint8_t nation,
        const MercenaryPackage& pkg
    );
};

} // namespace Viceroy
