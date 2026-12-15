#include "AIPersonality.h"
#include <algorithm>

namespace Viceroy::AI {

namespace {

int difficultyAggressionOffset(Colonize::Difficulty d) {
    switch (d) {
        case Colonize::Difficulty::Discoverer:   return -1;
        case Colonize::Difficulty::Explorer:     return 0;
        case Colonize::Difficulty::Conquistador: return 0;
        case Colonize::Difficulty::Governor:     return 1;
        case Colonize::Difficulty::Viceroy:      return 1;
    }
    return 0;
}

float difficultyExpansionScale(Colonize::Difficulty d) {
    switch (d) {
        case Colonize::Difficulty::Discoverer:   return 0.85f;
        case Colonize::Difficulty::Explorer:     return 1.0f;
        case Colonize::Difficulty::Conquistador: return 1.15f;
        case Colonize::Difficulty::Governor:     return 1.30f;
        case Colonize::Difficulty::Viceroy:      return 1.45f;
    }
    return 1.0f;
}

} // namespace

// ============================================================================
// ClassicEuropeanPersonality
// ============================================================================

ClassicEuropeanPersonality::ClassicEuropeanPersonality(EuropeanPersonalityProfile profile)
    : profile_(std::move(profile)) {}

EuropeanPersonalityProfile ClassicEuropeanPersonality::buildProfileForNation(
    int nationIndex,
    const Colonize::GameData& gameData,
    Colonize::Difficulty difficulty
) {
    EuropeanPersonalityProfile p;
    const auto& leaders = gameData.getLeaders();
    const auto* country = gameData.getCountryByIndex(nationIndex);

    switch (nationIndex) {
        case 0: p.id = "classic_english"; break;
        case 1: p.id = "classic_french";  break;
        case 2: p.id = "classic_spanish"; break;
        case 3: p.id = "classic_dutch";   break;
        default: p.id = "classic_european"; break;
    }

    if (nationIndex >= 0 && nationIndex < static_cast<int>(leaders.size())) {
        const auto& leader = leaders[nationIndex];
        p.aggression = leader.aggressive;
        p.mercantile = leader.militaristic; // Second trait column maps mercantile/civilizing vs bullionist
        p.expansionism = leader.expansionist;
        p.displayName = leader.name;
    } else if (country) {
        p.displayName = country->name;
    }

    // Apply DOS @LEADERNAME trait nudges
    p.expansionDrive = std::max(0.55f, (1.0f + 0.25f * static_cast<float>(p.expansionism))
                                           * difficultyExpansionScale(difficulty));
    p.desiredColonyTarget = std::max(4, 7 + p.expansionism * 2 + static_cast<int>(difficulty));
    p.warReadinessThreshold = std::clamp(1.15f - 0.15f * static_cast<float>(p.aggression), 0.75f, 1.55f);
    p.warDeclarationBaseChance = std::clamp(
        15 + p.aggression * 8 + difficultyAggressionOffset(difficulty) * 5,
        3,
        60
    );
    p.navalCombatRatio = std::clamp(0.35f + 0.08f * static_cast<float>(p.aggression), 0.15f, 0.70f);
    const int diff = std::clamp(static_cast<int>(difficulty), 0, 4);
    p.defensiveGarrisonWeight = std::clamp(1.0f + 0.15f * static_cast<float>(-p.expansionism), 0.65f, 1.50f);
    p.peaceCooldownTurns = 2 * (6 - diff);
    p.useDosDynamicSubsidy = true;
    p.annualSubsidyGold = 120 + diff * 45;
    p.diplomacyGiftSensitivity = std::clamp(100 - p.aggression * 15, 60, 140);
    return p;
}

int ClassicEuropeanPersonality::adjustSiteScore(
    int baseScore,
    bool isCoastal,
    bool hasRiver,
    bool nearIndianClaim
) const {
    int score = baseScore;
    if (isCoastal) {
        score += 12 + profile_.mercantile * 4;
    }
    if (hasRiver) {
        score += 8;
    }
    if (nearIndianClaim) {
        score -= (profile_.aggression < 0 ? 10 : 4);
    }
    score = static_cast<int>(score * profile_.expansionDrive);
    return score;
}

int ClassicEuropeanPersonality::getBuildingPriorityWeight(int buildingIndex, bool isCoastal) const {
    // 0..2 Stockade/Fort/Fortress, 3..5 Armory/Magazine/Arsenal
    if (buildingIndex >= 0 && buildingIndex <= 5) {
        return 100 + profile_.aggression * 20;
    }
    // 6..8 Docks/Drydock/Shipyard
    if (buildingIndex >= 6 && buildingIndex <= 8) {
        return isCoastal ? (100 + profile_.mercantile * 15) : 0;
    }
    // 18 Custom House & 21..29/32..34 Factories
    if (buildingIndex == 18 || (buildingIndex >= 21 && buildingIndex <= 34)) {
        return 100 + profile_.mercantile * 25;
    }
    // 12..14 Schools, 37..38 Churches
    if ((buildingIndex >= 12 && buildingIndex <= 14) || buildingIndex == 37 || buildingIndex == 38) {
        return 100 + (-profile_.expansionism) * 15;
    }
    return 100;
}

int ClassicEuropeanPersonality::getWarDispositionModifier() const {
    return profile_.aggression * 10 + (profile_.warDeclarationBaseChance - 15);
}

// ============================================================================
// ClassicNativePersonality
// ============================================================================

ClassicNativePersonality::ClassicNativePersonality(NativePersonalityProfile profile)
    : profile_(std::move(profile)) {}

NativePersonalityProfile ClassicNativePersonality::buildProfileForTribe(
    int tribeIndex,
    const Colonize::GameData& gameData,
    Colonize::Difficulty difficulty
) {
    NativePersonalityProfile p;
    const auto* tribe = gameData.getTribeByIndex(tribeIndex);
    p.id = "classic_native";
    if (tribe) {
        p.displayName = tribe->pluralName;
        // Semi-nomadic tribes (lower techLevel) start slightly more volatile/mobile;
        // civilized/advanced empires (Inca, Aztec) are wealthier and more entrenched.
        p.baseAggressionMod = (3 - tribe->techLevel) * 2 + difficultyAggressionOffset(difficulty) * 2;
        p.patrolRadius = (tribe->techLevel <= 1) ? 5 : 3;
        p.giftFrequencyPercent = (tribe->techLevel >= 2) ? 35 : 20;
    }
    return p;
}

int ClassicNativePersonality::adjustAlarmDelta(int rawDelta, int civLevel) const {
    if (rawDelta > 0) {
        int mult = 100 + profile_.baseAggressionMod * 5 + (3 - std::clamp(civLevel, 0, 3)) * 5;
        return std::max(1, (rawDelta * mult) / 100);
    }
    return rawDelta;
}

int ClassicNativePersonality::getRaidAggressionScore(int alarm, int civLevel) const {
    if (alarm <= 0) {
        return 0;
    }
    int bonusPct = std::max(0, profile_.baseAggressionMod * 2 + (3 - std::clamp(civLevel, 0, 3)) * 2);
    return alarm + (alarm * bonusPct) / 100;
}

// ============================================================================
// Builders & Registry
// ============================================================================

std::shared_ptr<IEuropeanPersonality> EuropeanPersonalityBuilder::build() const {
    return std::make_shared<ClassicEuropeanPersonality>(profile_);
}

std::shared_ptr<INativePersonality> NativePersonalityBuilder::build() const {
    return std::make_shared<ClassicNativePersonality>(profile_);
}

AIPersonalityRegistry AIPersonalityRegistry::createDefault() {
    AIPersonalityRegistry reg;

    auto registerClassicNation = [&](const std::string& id, int fixedNation) {
        reg.registerEuropean(id, [fixedNation](int nationIndex,
                                                 const Colonize::GameData& gameData,
                                                 Colonize::Difficulty difficulty) {
            int n = (fixedNation >= 0) ? fixedNation : nationIndex;
            auto profile = ClassicEuropeanPersonality::buildProfileForNation(n, gameData, difficulty);
            return std::make_shared<ClassicEuropeanPersonality>(std::move(profile));
        });
    };

    registerClassicNation("classic", -1);
    registerClassicNation("classic_english", 0);
    registerClassicNation("classic_french", 1);
    registerClassicNation("classic_spanish", 2);
    registerClassicNation("classic_dutch", 3);

    reg.registerEuropean("peaceful_builder", [](int, const Colonize::GameData&, Colonize::Difficulty) {
        return EuropeanPersonalityBuilder{}
            .withId("peaceful_builder")
            .withDisplayName("Peaceful Builder")
            .withAggression(-1)
            .withMercantile(1)
            .withExpansionism(-1)
            .withExpansionDrive(0.85f)
            .withUseDosWarReadinessFormula(false)
            .withWarReadinessThreshold(2.25f)
            .withNavalCombatRatio(0.15f)
            .withPeaceCooldownTurns(10)
            .build();
    });

    reg.registerEuropean("hyper_aggressive", [](int, const Colonize::GameData&, Colonize::Difficulty) {
        auto prof = EuropeanPersonalityBuilder{}
            .withId("hyper_aggressive")
            .withDisplayName("Conquistador Warlord")
            .withAggression(1)
            .withMercantile(-1)
            .withExpansionism(1)
            .withExpansionDrive(1.40f)
            .withUseDosWarReadinessFormula(false)
            .withWarReadinessThreshold(0.70f)
            .withNavalCombatRatio(0.60f)
            .withPeaceCooldownTurns(2)
            .buildProfile();
        prof.warDeclarationBaseChance = 55;
        return std::make_shared<ClassicEuropeanPersonality>(std::move(prof));
    });

    reg.registerEuropean("colonial_merchant", [](int, const Colonize::GameData&, Colonize::Difficulty) {
        auto prof = EuropeanPersonalityBuilder{}
            .withId("colonial_merchant")
            .withDisplayName("Colonial Merchant")
            .withAggression(-1)
            .withMercantile(1)
            .withExpansionism(1)
            .withExpansionDrive(1.25f)
            .withUseDosWarReadinessFormula(false)
            .withWarReadinessThreshold(1.60f)
            .withNavalCombatRatio(0.20f)
            .withDesiredColonyTarget(10)
            .buildProfile();
        prof.desiredMinTransports = 4;
        return std::make_shared<ClassicEuropeanPersonality>(std::move(prof));
    });

    reg.registerNative("classic_native", [](int tribeIndex,
                                            const Colonize::GameData& gameData,
                                            Colonize::Difficulty difficulty) {
        return std::make_shared<ClassicNativePersonality>(
            ClassicNativePersonality::buildProfileForTribe(tribeIndex, gameData, difficulty));
    });

    reg.registerNative("peaceful_native", [](int, const Colonize::GameData&, Colonize::Difficulty) {
        return NativePersonalityBuilder{}
            .withId("peaceful_native")
            .withDisplayName("Peaceful Natives")
            .withBaseAggressionMod(-5)
            .withAlarmDecayPerTurn(5)
            .withRaidTriggerAlarm(95)
            .withAmbushEnabled(false)
            .withGiftFrequencyPercent(60)
            .build();
    });

    reg.registerNative("hostile_native", [](int, const Colonize::GameData&, Colonize::Difficulty) {
        return NativePersonalityBuilder{}
            .withId("hostile_native")
            .withDisplayName("Warpath Natives")
            .withBaseAggressionMod(6)
            .withAlarmDecayPerTurn(1)
            .withRaidTriggerAlarm(30)
            .withPatrolRadius(6)
            .withAmbushEnabled(true)
            .withGiftFrequencyPercent(5)
            .build();
    });

    return reg;
}

void AIPersonalityRegistry::registerEuropean(const std::string& id, EuropeanFactory factory) {
    europeanFactories_[id] = std::move(factory);
}

void AIPersonalityRegistry::registerNative(const std::string& id, NativeFactory factory) {
    nativeFactories_[id] = std::move(factory);
}

bool AIPersonalityRegistry::hasEuropean(const std::string& id) const {
    return europeanFactories_.find(id) != europeanFactories_.end();
}

bool AIPersonalityRegistry::hasNative(const std::string& id) const {
    return nativeFactories_.find(id) != nativeFactories_.end();
}

std::vector<std::string> AIPersonalityRegistry::listEuropeanIds() const {
    std::vector<std::string> ids;
    ids.reserve(europeanFactories_.size());
    for (const auto& [k, _] : europeanFactories_) {
        ids.push_back(k);
    }
    std::sort(ids.begin(), ids.end());
    return ids;
}

std::vector<std::string> AIPersonalityRegistry::listNativeIds() const {
    std::vector<std::string> ids;
    ids.reserve(nativeFactories_.size());
    for (const auto& [k, _] : nativeFactories_) {
        ids.push_back(k);
    }
    std::sort(ids.begin(), ids.end());
    return ids;
}

std::shared_ptr<IEuropeanPersonality> AIPersonalityRegistry::createEuropean(
    const std::string& id,
    int nationIndex,
    const Colonize::GameData& gameData,
    Colonize::Difficulty difficulty
) const {
    auto it = europeanFactories_.find(id);
    if (it != europeanFactories_.end()) {
        return it->second(nationIndex, gameData, difficulty);
    }
    return std::make_shared<ClassicEuropeanPersonality>(
        ClassicEuropeanPersonality::buildProfileForNation(nationIndex, gameData, difficulty));
}

std::shared_ptr<INativePersonality> AIPersonalityRegistry::createNative(
    const std::string& id,
    int tribeIndex,
    const Colonize::GameData& gameData,
    Colonize::Difficulty difficulty
) const {
    auto it = nativeFactories_.find(id);
    if (it != nativeFactories_.end()) {
        return it->second(tribeIndex, gameData, difficulty);
    }
    return std::make_shared<ClassicNativePersonality>(
        ClassicNativePersonality::buildProfileForTribe(tribeIndex, gameData, difficulty));
}

} // namespace Viceroy::AI
