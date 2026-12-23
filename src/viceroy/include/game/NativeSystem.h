#pragma once

#include "GameState.h"
#include "PaletteConstants.h"
#include "colonize/GameData.h"
#include "colonize/SaveGame.h"
#include <string>
#include <vector>
#include <array>
#include <cstdint>
#include <optional>

namespace Viceroy {

/**
 * Tribal Attitude states matching NAMES.TXT @ATTITUDE.
 */
enum class TribalAttitude : uint8_t {
    Content = 0,    ///< Friendly / Peaceful (Pale green exclam, IND%dA0.SS)
    Uneasy = 1,     ///< Suspicious (Blue exclam, IND%dA1.SS)
    Restless = 2,   ///< Agitated (Yellow exclam, IND%dA2.SS)
    Angry = 3,      // Hostile / Provoked (Brown exclam, IND%dA3.SS)
    War = 4         // At War (Red exclam, attacks on sight, IND%dA3.SS)
};

/**
 * Action choices when entering an Indian settlement, matching NAMES.TXT @ACTIONS.
 */
enum class VillageAction : uint8_t {
    TradeWithVillage = 0,
    EnterHostileVillage = 1,
    EstablishMission = 2,
    DenounceHeresy = 3,
    LiveAmongNatives = 4,
    AskToSpeakWithChief = 5,
    InciteIndians = 6,
    DemandTribute = 7,
    AttackVillage = 8,
    CancelAction = 9
};

/**
 * Available action item for dialog presentation.
 */
struct VillageActionOption {
    VillageAction action;
    std::string label;
    bool enabled = true;
};

/**
 * Outcomes from speaking with a village Chief (@CHIEFHOWDY, etc.).
 */
enum class ChiefAudienceOutcome {
    Howdy,      ///< @CHIEFHOWDY: Goods demanded + skill taught
    Guides,     ///< @CHIEFGUIDES: Guides provided to aid travel
    Tales,      ///< @CHIEFAREA: Tales of nearby lands (shroud revealed)
    Gift,       ///< @CHIEFGIFT: Gold beads peace gift
    Bored,      ///< @CHIEFBORED: Standard greeting
    Kill        ///< @CHIEFKILL: Scout executed for breaking taboos
};

struct ChiefAudienceResult {
    ChiefAudienceOutcome outcome = ChiefAudienceOutcome::Bored;
    std::string dialogName;
    std::string advisorAsset; // "IND%dA%d.SS"
    int goldGift = 0;
    int skillTaught = -1;
    std::string skillName;
    int demandedCargos[3]{ -1, -1, -1 };
    bool scoutKilled = false;
    bool scoutPromoted = false;
    int tilesRevealed = 0;
};

/**
 * Skill learning status when attempting to "Live Among The Natives".
 */
enum class SkillLearningStatus {
    CanLearn,          ///< @LEARNSTAY: Free colonist or servant can learn
    AlreadyMaster,     ///< @LEARNMASTER: Colonist already possesses a specialty
    CriminalRefused,   ///< @LEARNCRIMINAL: Petty criminal rejected by elders
    SkillExhausted,    ///< @LEARNALREADY: Village has already taught its skill
    TribalAnger,       ///< @LEARNMAD / @LEARNSLOW: Natives refuse due to anger
    AlreadyKnowsWays   ///< @TEACHCONVERT: Convert already knows native ways
};

struct SkillLearningResult {
    SkillLearningStatus status = SkillLearningStatus::CanLearn;
    std::string dialogName;
    std::string advisorAsset; // "IND%dA%d.SS"
    int skillTaught = -1;
    std::string skillName;
};

/**
 * Outcome from establishing a mission.
 */
struct MissionEstablishResult {
    bool success = false;
    int tone = 0;              ///< 0=curiosity (@MISSION0), 1=cautious (@MISSION1), 2=offended (@MISSION2), 3=hostile (@MISSION3)
    std::string dialogName;    ///< "MISSION0", "MISSION1", "MISSION2", "MISSION3"
    std::string advisorAsset;  ///< "MSS4.SS" (Religious advisor)
};

/**
 * Outcome from denouncing heresy in a village with a foreign mission.
 */
struct HeresyTrialResult {
    bool success = false;
    std::string dialogName;    ///< "HERESY0" (success) or "HERESY1" (martyrdom)
    std::string advisorAsset;  ///< "MSS4.SS" (Religious advisor)
    bool missionaryMartyred = false;
};

/**
 * Outcome from demanding tribute from a native village (@EXTORT*).
 */
enum class DemandTributeOutcome {
    Laugh,    ///< @EXTORTLAUGH: Natives laugh at weak threats
    Refuse,   ///< @EXTORTNO: Natives refuse tricks and treachery
    Poverty,  ///< @EXTORTPOOR: Natives plead poverty, have nothing worthy
    Paid      ///< @EXTORTSTUFF: Natives pay tribute in gold
};

struct DemandTributeResult {
    DemandTributeOutcome outcome = DemandTributeOutcome::Refuse;
    std::string dialogName;
    std::string advisorAsset; // "IND%dA%d.SS"
    int goldTribute = 0;
};

struct VillageMarketProfile {
    std::array<int, 16> demand{}; ///< Per-commodity village demand (0..50 before capital bonus)
    std::array<int, 16> supply{}; ///< Per-commodity village supply
};

/**
 * Outcome from presenting trade cargo to a village.
 */
struct TradeOfferResult {
    bool accepted = false;
    bool consecutiveTradeViolation = false; ///< @BADCARGO
    bool shipBlockedByAnger = false;
    bool hasNoCargo = false;
    std::string dialogName;                 ///< "TRADE0", "TRADE1", "BADCARGO", "DEFICIT"
    std::string advisorAsset;               ///< "IND%dA%d.SS"
    int initialOffer = 0;
    int counterOffer = 0;
    int demandedCargo = -1;
    int alternateDemands[3]{ -1, -1, -1 };
};

/**
 * Native American Diplomacy, Trade, Missions & Alarm System (Epic 5).
 */
class NativeSystem {
public:
    // =========================================================================
    // 1. Village & Tribal Identification
    // =========================================================================

    static const Colonize::TribeData* getVillageAt(const GameState& state, int x, int y);
    static int getVillageIndexAt(const GameState& state, int x, int y);
    static uint8_t getNormalizedNation(uint8_t rawNation);

    static constexpr uint8_t kFirstIndianOwner = 4;
    static constexpr uint8_t kLastIndianOwner = 11;
    static constexpr bool isIndianOwner(uint8_t owner) {
        return owner >= kFirstIndianOwner && owner <= kLastIndianOwner;
    }

    /**
     * Compute MS-DOS Colonization octagonal distance:
     * max(|dx|, |dy|) + min(|dx|, |dy|) / 2 (VICEROY.EXE:0x024c:0x0034).
     */
    static int octagonalDistance(int x1, int y1, int x2, int y2);

    /**
     * Get the Indian homeland claim radius from civilization level
     * (VICEROY.EXE:0x05cb:0x0064):
     * - level <= 1 (Semi-Nomadic / Agrarian): radius 1
     * - level == 2 (Civilized, e.g. Aztec):   radius 2
     * - level >= 3 (Advanced, e.g. Inca):     radius 3
     */
    static int getClaimRadius(uint8_t techLevel);

    /**
     * Determine whether (tileX, tileY) is actively claimed by a Native American
     * tribe for `colony` using exact MS-DOS rules (VICEROY.EXE:0x0a846..0x0a97b):
     * nearest living village on the same continent within octagonal claim radius,
     * met by colony nation ((meeting.met & 0x20) != 0), not water, not already
     * claimed/purchased (Layer 1 & 0x10 == 0), and no Peter Minuit exemption.
     * @return Normalized tribe index (0..7), or -1 if unclaimed/suppressed.
     */
    static int getIndianLandClaimTribe(const GameState& state,
                                       const Colonize::ColonyData& colony,
                                       int tileX, int tileY);

    /**
     * Check MS-DOS non-zero tile status blockers that suppress drawing a totem pole
     * on (tileX, tileY) in the colony 3x3 surroundings grid (VICEROY.EXE:0x0a556..0x0a7ef).
     */
    static bool isTileBlockedForColonyTotem(const GameState& state,
                                            const Colonize::ColonyData& colony,
                                            int tileX, int tileY);

    static TribalAttitude getAttitude(const GameState& state, uint8_t indianNation, uint8_t europeanNation);
    static void setAttitude(GameState& state, uint8_t indianNation, uint8_t europeanNation, TribalAttitude attitude);

    /**
     * Return authentic leader portrait asset "IND%dA%d.SS" for an Indian village.
     */
    static std::string getPortraitAsset(const GameState& state, int villageIndex, uint8_t playerNation);

    /**
     * Return authentic leader portrait asset "IND%dA%d.SS" for a normalized tribe index (0..7).
     */
    static std::string getPortraitAssetForTribe(const GameState& state, uint8_t tribeIdx, uint8_t playerNation);

    // =========================================================================
    // 2. Alarm, Tension & Exclam Indicators
    // =========================================================================

    static int calculateVillageAlarm(const GameState& state, const Colonize::GameData& gameData, int villageIndex, uint8_t europeanNation);

    /**
     * Exact DOS village threat computation (0x45e9a..0x46262).
     * Returns the primary threatening European nation (0..3) or -1 if unthreatened,
     * and optionally outputs the raw threat value used to drive exclamation mark count & brightness.
     */
    static int calculateVillageThreat(const GameState& state, const Colonize::GameData& gameData, int villageIndex, int* outThreatValue = nullptr);

    static int getExclamCount(const GameState& state, int villageIndex, uint8_t europeanNation);
    static uint8_t getExclamColor(const GameState& state, int villageIndex, uint8_t europeanNation);

    /**
     * Check if a village's alarm is primarily provoked by a rival European nation.
     * @return Rival nation index (0..3) if village is alarmed primarily by them, or -1.
     */
    static int getRivalAlarmNation(const GameState& state, int villageIndex, uint8_t playerNation);

    /**
     * Update village alarm and tribal cooldown at turn end.
     */
    static void updateAlarmTurn(GameState& state, const Colonize::GameData& gameData);

    /**
     * Pocahontas Founding Father trait: Resets tensions to Content and clears alarm.
     * If nationIdx is in [0, 3], only clears relations/alarm toward that nation.
     */
    static void applyPocahontas(GameState& state, int nationIdx = -1);

    // =========================================================================
    // 3. Village Entry Contextual Actions (NAMES.TXT @ACTIONS)
    // =========================================================================

    static std::vector<VillageActionOption> getAvailableActions(
        const GameState& state,
        const Colonize::GameData& gameData,
        const Colonize::UnitData& unit,
        int villageIndex
    );

    // =========================================================================
    // 4. Scout Chieftain Audiences
    // =========================================================================

    static ChiefAudienceResult resolveChiefAudience(
        GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex,
        int villageIndex,
        int forcedRoll = -1
    );

    // =========================================================================
    // 5. Skill Education in Indian Villages ("Live Among The Natives")
    // =========================================================================

    static int getVillageSkill(const GameState& state, const Colonize::GameData& gameData, int villageIndex);

    static SkillLearningResult checkSkillLearning(
        const GameState& state,
        const Colonize::GameData& gameData,
        const Colonize::UnitData& unit,
        int villageIndex
    );

    static bool executeLearnSkill(
        GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex,
        int villageIndex
    );

    // =========================================================================
    // 6. Jesuit Missions, Converts & Heresy Trials
    // =========================================================================

    static MissionEstablishResult establishMission(
        GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex,
        int villageIndex
    );

    static HeresyTrialResult resolveHeresyTrial(
        GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex,
        int villageIndex
    );

    /**
     * Process convert generation and the 8-turn loss-of-faith countdown each turn.
     */
    static void processMissionConvertsTurn(
        GameState& state,
        const Colonize::GameData& gameData,
        std::vector<int>& outNewConverts,
        std::vector<int>& outLostFaithConverts,
        std::vector<uint8_t>* outLostFaithOwners = nullptr
    );

    /**
     * Bartolome de Las Casas Founding Father trait: Converts all existing Indian Converts in colonies to Free Colonists.
     */
    static void applyLasCasas(GameState& state);

    // =========================================================================
    // 7. Tribal Bartering & Trading
    // =========================================================================

    static VillageMarketProfile computeVillageMarket(
        const GameState& state,
        const Colonize::GameData& gameData,
        int villageIndex
    );

    static TradeOfferResult evaluateTradeOffer(
        const GameState& state,
        const Colonize::GameData& gameData,
        int carrierUnitIndex,
        int villageIndex,
        uint8_t cargoType,
        int amount,
        bool isHaggle = false
    );

    static bool executeTrade(
        GameState& state,
        const Colonize::GameData& gameData,
        int carrierUnitIndex,
        int villageIndex,
        uint8_t cargoType,
        int amount,
        int goldAmount,
        bool isGift = false
    );

    static std::vector<uint8_t> getGoodsForSale(
        const GameState& state,
        const Colonize::GameData& gameData,
        int villageIndex
    );

    static int calculateBuyPrice(
        const GameState& state,
        const Colonize::GameData& gameData,
        int villageIndex,
        uint8_t cargoType,
        int amount,
        bool isHaggle = false,
        int buyerNation = -1
    );

    static bool executeBuy(
        GameState& state,
        const Colonize::GameData& gameData,
        int carrierUnitIndex,
        int villageIndex,
        uint8_t cargoType,
        int amount,
        int costGold
    );

    // =========================================================================
    // 8. Demand Tribute (@EXTORTLAUGH, @EXTORTNO, @EXTORTPOOR, @EXTORTSTUFF)
    // =========================================================================

    static DemandTributeResult resolveDemandTribute(
        GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex,
        int villageIndex
    );

    // =========================================================================
    // 9. Incite Indians (@INDIANWARPATH, @INDIANWARPATH2, @INDIANWARFARE)
    // =========================================================================

    static int calculateInciteBribePrice(
        const GameState& state,
        int villageIndex,
        uint8_t targetNation
    );

    static bool executeInciteIndians(
        GameState& state,
        const Colonize::GameData& gameData,
        int missionaryUnitIndex,
        int villageIndex,
        uint8_t targetNation,
        int bribePaid
    );
};

} // namespace Viceroy
