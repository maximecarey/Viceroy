#pragma once

#include "colonize/GameData.h"
#include "colonize/SaveGame.h"
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace Viceroy::AI {

/**
 * Quantitative tuning knobs for a European AI nation personality.
 * Defaults mirror the classic 1994 MS-DOS VICEROY.EXE rules while allowing
 * hot-swapping or fine-tuning at runtime.
 */
struct EuropeanPersonalityProfile {
    std::string id = "classic";
    std::string displayName = "Classic";

    // Core DOS @LEADERNAME axes (-1 .. +1)
    int aggression = 0;    ///< -1 Friendly/Tolerant, 0 Balanced, +1 Aggressive
    int mercantile = 0;    ///< -1 Militaristic/Bullionist, 0 Balanced, +1 Mercantile/Civilizing
    int expansionism = 0;  ///< -1 Perfectionist (tall), 0 Balanced, +1 Expansionist (wide)

    // Site selection & colonization tuning
    int colonySpacingMin = 3;          ///< Minimum Chebyshev distance between colonies
    int minFoodSurplusTarget = 2;      ///< Desired colony net food surplus
    float expansionDrive = 1.0f;       ///< Multiplier on colony founding priority
    int desiredColonyTarget = 8;       ///< Soft target colony count before shifting tall

    // Production & economy tuning
    int rushBuyTreasuryMultiplier = 2; ///< Reserve threshold multiplier before rushing
    int minReserveGold = 300;          ///< Minimum treasury cushion kept for emergencies
    bool prioritizeFoundingFathers = true;
    bool enableEconomicSubsidies = true;
    bool useDosDynamicSubsidy = true;  ///< When true, use OVL13:5c8c difficulty/year/colony formula
    int annualSubsidyGold = 150;       ///< Fixed fallback when useDosDynamicSubsidy is false

    // Military, naval & war disposition
    bool useDosWarReadinessFormula = true; ///< When true, use OVL15:10ec DOS readiness formula
    float warReadinessThreshold = 1.15f; ///< Required allied/target power ratio to declare war
    float defensiveGarrisonWeight = 1.0f;
    float navalCombatRatio = 0.35f;    ///< Target fraction of warships in total fleet
    int desiredMinTransports = 2;      ///< Desired transport fleet size
    int musketsReserveTarget = 100;    ///< Europe/colony arms reserve goal
    int horsesReserveTarget = 50;

    // Diplomacy & independence
    int diplomacyGiftSensitivity = 100; ///< Percent scaling for gold demands & gifts
    int peaceCooldownTurns = 5;         ///< Minimum turns before breaking a new ceasefire
    int warDeclarationBaseChance = 15;  ///< Base % per-turn chance when hostile & ready
    int independenceBellPercentThreshold = 50;
};

/**
 * Quantitative tuning knobs for a Native American tribal personality.
 */
struct NativePersonalityProfile {
    std::string id = "classic_native";
    std::string displayName = "Classic Native";

    int baseAggressionMod = 0;          ///< Signed offset applied to aggression checks
    int alarmDecayPerTurn = 2;          ///< Passive annual/seasonal alarm reduction
    int borderEncroachmentAlarm = 4;    ///< Alarm added per adjacent European settlement/unit
    int grudgeThreshold = 50;           ///< Threshold for issuing @INDIANGRUDGE warning
    int raidTriggerAlarm = 65;          ///< Alarm required before brave raids/ambushes
    int burnMissionThreshold = 85;      ///< Alarm threshold for burning missions (@BURNMISSIONS)
    int patrolRadius = 4;               ///< Peaceful brave patrol distance around home village
    int ambushSurpriseChancePercent = 55;
    int peaceTalkAcceptanceBonus = 0;   ///< Signed shift on peace talk acceptance %
    int giftFrequencyPercent = 25;      ///< Chance an adjacent peaceful brave visits/gifts
    bool enableAmbush = true;
};

/**
 * Swappable European AI personality interface (Strategy + Profile pattern).
 * Custom personalities can override strategic weights or subclass defaults
 * without changing any turn controller logic.
 */
class IEuropeanPersonality {
public:
    virtual ~IEuropeanPersonality() = default;

    virtual std::string getId() const = 0;
    virtual std::string getDisplayName() const = 0;
    virtual const EuropeanPersonalityProfile& getProfile() const = 0;

    /**
     * Adjust site valuation score according to personality traits.
     */
    virtual int adjustSiteScore(int baseScore, bool isCoastal, bool hasRiver, bool nearIndianClaim) const = 0;

    /**
     * Adjust building queue priority multiplier (100 = baseline) for a building index.
     */
    virtual int getBuildingPriorityWeight(int buildingIndex, bool isCoastal) const = 0;

    /**
     * Compute aggressiveness bonus added to war-declaration probability checks.
     */
    virtual int getWarDispositionModifier() const = 0;
};

/**
 * Swappable Native American tribal AI personality interface.
 */
class INativePersonality {
public:
    virtual ~INativePersonality() = default;

    virtual std::string getId() const = 0;
    virtual std::string getDisplayName() const = 0;
    virtual const NativePersonalityProfile& getProfile() const = 0;

    virtual int adjustAlarmDelta(int rawDelta, int civLevel) const = 0;
    virtual int getRaidAggressionScore(int alarm, int civLevel) const = 0;
};

/**
 * Standard MS-DOS VICEROY.EXE European personality backed by NAMES.TXT @LEADERNAME
 * traits and difficulty scaling.
 */
class ClassicEuropeanPersonality final : public IEuropeanPersonality {
public:
    explicit ClassicEuropeanPersonality(EuropeanPersonalityProfile profile);

    static EuropeanPersonalityProfile buildProfileForNation(
        int nationIndex,
        const Colonize::GameData& gameData,
        Colonize::Difficulty difficulty = Colonize::Difficulty::Explorer
    );

    std::string getId() const override { return profile_.id; }
    std::string getDisplayName() const override { return profile_.displayName; }
    const EuropeanPersonalityProfile& getProfile() const override { return profile_; }

    int adjustSiteScore(int baseScore, bool isCoastal, bool hasRiver, bool nearIndianClaim) const override;
    int getBuildingPriorityWeight(int buildingIndex, bool isCoastal) const override;
    int getWarDispositionModifier() const override;

private:
    EuropeanPersonalityProfile profile_;
};

/**
 * Standard MS-DOS VICEROY.EXE Native tribal personality backed by NAMES.TXT @TRIBES.
 */
class ClassicNativePersonality final : public INativePersonality {
public:
    explicit ClassicNativePersonality(NativePersonalityProfile profile);

    static NativePersonalityProfile buildProfileForTribe(
        int tribeIndex,
        const Colonize::GameData& gameData,
        Colonize::Difficulty difficulty = Colonize::Difficulty::Explorer
    );

    std::string getId() const override { return profile_.id; }
    std::string getDisplayName() const override { return profile_.displayName; }
    const NativePersonalityProfile& getProfile() const override { return profile_; }

    int adjustAlarmDelta(int rawDelta, int civLevel) const override;
    int getRaidAggressionScore(int alarm, int civLevel) const override;

private:
    NativePersonalityProfile profile_;
};

/**
 * Fluent Builder for fine-tuning European AI personalities programmatically.
 */
class EuropeanPersonalityBuilder {
public:
    EuropeanPersonalityBuilder() = default;
    explicit EuropeanPersonalityBuilder(EuropeanPersonalityProfile base)
        : profile_(std::move(base)) {}

    EuropeanPersonalityBuilder& withId(std::string id) { profile_.id = std::move(id); return *this; }
    EuropeanPersonalityBuilder& withDisplayName(std::string name) { profile_.displayName = std::move(name); return *this; }
    EuropeanPersonalityBuilder& withAggression(int v) { profile_.aggression = v; return *this; }
    EuropeanPersonalityBuilder& withMercantile(int v) { profile_.mercantile = v; return *this; }
    EuropeanPersonalityBuilder& withExpansionism(int v) { profile_.expansionism = v; return *this; }
    EuropeanPersonalityBuilder& withExpansionDrive(float v) { profile_.expansionDrive = v; return *this; }
    EuropeanPersonalityBuilder& withDesiredColonyTarget(int v) { profile_.desiredColonyTarget = v; return *this; }
    EuropeanPersonalityBuilder& withUseDosWarReadinessFormula(bool v) { profile_.useDosWarReadinessFormula = v; return *this; }
    EuropeanPersonalityBuilder& withWarReadinessThreshold(float v) { profile_.warReadinessThreshold = v; return *this; }
    EuropeanPersonalityBuilder& withNavalCombatRatio(float v) { profile_.navalCombatRatio = v; return *this; }
    EuropeanPersonalityBuilder& withMinFoodSurplusTarget(int v) { profile_.minFoodSurplusTarget = v; return *this; }
    EuropeanPersonalityBuilder& withRushBuyMultiplier(int v) { profile_.rushBuyTreasuryMultiplier = v; return *this; }
    EuropeanPersonalityBuilder& withAnnualSubsidyGold(int v) {
        profile_.annualSubsidyGold = v;
        profile_.useDosDynamicSubsidy = false;
        return *this;
    }
    EuropeanPersonalityBuilder& withPeaceCooldownTurns(int v) { profile_.peaceCooldownTurns = v; return *this; }
    EuropeanPersonalityBuilder& withIndependenceBellThreshold(int v) { profile_.independenceBellPercentThreshold = v; return *this; }

    EuropeanPersonalityProfile buildProfile() const { return profile_; }
    std::shared_ptr<IEuropeanPersonality> build() const;

private:
    EuropeanPersonalityProfile profile_{};
};

/**
 * Fluent Builder for fine-tuning Native tribal AI personalities.
 */
class NativePersonalityBuilder {
public:
    NativePersonalityBuilder() = default;
    explicit NativePersonalityBuilder(NativePersonalityProfile base)
        : profile_(std::move(base)) {}

    NativePersonalityBuilder& withId(std::string id) { profile_.id = std::move(id); return *this; }
    NativePersonalityBuilder& withDisplayName(std::string name) { profile_.displayName = std::move(name); return *this; }
    NativePersonalityBuilder& withBaseAggressionMod(int v) { profile_.baseAggressionMod = v; return *this; }
    NativePersonalityBuilder& withAlarmDecayPerTurn(int v) { profile_.alarmDecayPerTurn = v; return *this; }
    NativePersonalityBuilder& withRaidTriggerAlarm(int v) { profile_.raidTriggerAlarm = v; return *this; }
    NativePersonalityBuilder& withPatrolRadius(int v) { profile_.patrolRadius = v; return *this; }
    NativePersonalityBuilder& withAmbushEnabled(bool v) { profile_.enableAmbush = v; return *this; }
    NativePersonalityBuilder& withGiftFrequencyPercent(int v) { profile_.giftFrequencyPercent = v; return *this; }

    NativePersonalityProfile buildProfile() const { return profile_; }
    std::shared_ptr<INativePersonality> build() const;

private:
    NativePersonalityProfile profile_{};
};

/**
 * Factory & Registry mapping personality IDs -> swappable European/Native factories.
 * Comes pre-populated with classic DOS archetypes plus alternate presets
 * ("peaceful_builder", "hyper_aggressive", "colonial_merchant",
 *  "peaceful_native", "hostile_native").
 */
class AIPersonalityRegistry {
public:
    using EuropeanFactory = std::function<std::shared_ptr<IEuropeanPersonality>(
        int nationIndex, const Colonize::GameData&, Colonize::Difficulty)>;
    using NativeFactory = std::function<std::shared_ptr<INativePersonality>(
        int tribeIndex, const Colonize::GameData&, Colonize::Difficulty)>;

    static AIPersonalityRegistry createDefault();

    void registerEuropean(const std::string& id, EuropeanFactory factory);
    void registerNative(const std::string& id, NativeFactory factory);

    bool hasEuropean(const std::string& id) const;
    bool hasNative(const std::string& id) const;

    std::vector<std::string> listEuropeanIds() const;
    std::vector<std::string> listNativeIds() const;

    std::shared_ptr<IEuropeanPersonality> createEuropean(
        const std::string& id,
        int nationIndex,
        const Colonize::GameData& gameData,
        Colonize::Difficulty difficulty = Colonize::Difficulty::Explorer
    ) const;

    std::shared_ptr<INativePersonality> createNative(
        const std::string& id,
        int tribeIndex,
        const Colonize::GameData& gameData,
        Colonize::Difficulty difficulty = Colonize::Difficulty::Explorer
    ) const;

private:
    std::unordered_map<std::string, EuropeanFactory> europeanFactories_;
    std::unordered_map<std::string, NativeFactory> nativeFactories_;
};

} // namespace Viceroy::AI
