#include "ExplorationSystem.h"
#include "FogOfWarSystem.h"
#include "colonize/Map.h"
#include "colonize/SaveGame.h"
#include <algorithm>
#include <cstdlib>

namespace Viceroy {

bool ExplorationSystem::hasRumorAt(const GameState& state, int x, int y) {
    if (x < 0 || x >= state.getMapWidth() || y < 0 || y >= state.getMapHeight()) {
        return false;
    }

    const uint8_t l0 = state.getTile(0, x, y).full;
    const uint8_t l2 = state.getTile(2, x, y).full;

    const bool isWater = (l0 & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    if (isWater) {
        return false;
    }

    const uint8_t explorer = (l2 >> 4) & 0x0F;
    if (explorer != 0x0F) {
        return false; // Already explored
    }

    const uint8_t offsetByte = state.getTail().getMapFeatureSeed();
    const int prime = (offsetByte != 0) ? (offsetByte & 0x0F) : 8;
    const int lcr = (offsetByte != 0) ? ((offsetByte >> 4) & 0x0F) : 7;

    static const int rumorPatterns[4][4] = {
        {2, 19, 96, 113},
        {36, 53, 70, 87},
        {10, 27, 104, 121},
        {44, 61, 78, 95}
    };

    const int rVal = (x + 64 * lcr + 68 * prime + (y / 4) * 12) % 128;
    const int rowMod = y % 4;

    for (int i = 0; i < 4; ++i) {
        if (rumorPatterns[rowMod][i] == rVal) {
            return true;
        }
    }

    return false;
}

namespace {

std::string findNearestTribeName(const GameState& state, const Colonize::GameData& gameData, int x, int y) {
    int bestDistSq = 999999;
    std::string bestName = "Indian";
    for (const auto& tr : state.getTribes()) {
        int dx = static_cast<int>(tr.x) - x;
        int dy = static_cast<int>(tr.y) - y;
        int distSq = dx * dx + dy * dy;
        if (distSq < bestDistSq) {
            bestDistSq = distSq;
            int typeIdx = (tr.nation >= 4 && tr.nation < 12) ? (tr.nation - 4) : static_cast<int>(tr.nation);
            if (typeIdx >= 0 && typeIdx < static_cast<int>(gameData.getTribes().size())) {
                bestName = gameData.getTribes()[typeIdx].singularName;
            }
        }
    }
    return bestName;
}

std::string getNationName(const Colonize::GameData& gameData, int nation) {
    if (nation >= 0 && nation < static_cast<int>(gameData.getCountries().size())) {
        return gameData.getCountries()[nation].name;
    }
    static const char* kFallbacks[] = {"England", "France", "Spain", "Netherlands"};
    if (nation >= 0 && nation < 4) return kFallbacks[nation];
    return "England";
}

} // namespace

std::string ExplorationSystem::getAdvisorAssetForNation(int nation) {
    (void)nation;
    // MSS3.SS is the authentic exploration advisor (fur trapper holding musket horizontally)
    return "MSS3.SS";
}

void ExplorationSystem::escalateIndianAlarm(
    GameState& state,
    int nation,
    int amount,
    int tileX,
    int tileY
) {
    int clampedNation = std::clamp(nation, 0, 3);
    for (auto& rel : state.getIndianRelations()) {
        int cur = rel.aggr[clampedNation].aggr;
        rel.aggr[clampedNation].aggr = static_cast<uint8_t>(std::min(255, cur + amount));
    }
    for (auto& tr : state.getTribes()) {
        if (tileX >= 0 && tileY >= 0) {
            int dx = static_cast<int>(tr.x) - tileX;
            int dy = static_cast<int>(tr.y) - tileY;
            if (dx * dx + dy * dy <= 144) {
                tr.alarm[clampedNation] = std::max<int16_t>(tr.alarm[clampedNation], 1);
                tr.state.artillery = 1;
            }
        } else {
            tr.alarm[clampedNation] = std::max<int16_t>(tr.alarm[clampedNation], 1);
        }
    }
}

void ExplorationSystem::applyBurialOutcome(
    GameState& state,
    const Colonize::GameData& gameData,
    RumorResolution& rumor
) {
    (void)gameData;
    if (rumor.burialType == BurialOutcomeType::SmallTrinkets) {
        const auto nationEnum = static_cast<Colonize::Nation>(rumor.nation);
        state.setGold(nationEnum, state.getGold(nationEnum) + rumor.secondaryGoldAmount);
    } else if (rumor.burialType == BurialOutcomeType::IncredibleTreasure) {
        if (rumor.treasureUnitIndex < 0) {
            Colonize::UnitData treasure{};
            treasure.setMapPosition(
                static_cast<uint16_t>(rumor.tileX),
                static_cast<uint16_t>(rumor.tileY));
            treasure.type = static_cast<uint8_t>(Colonize::UnitType::Treasure);
            treasure.owner = static_cast<uint8_t>(rumor.nation);
            treasure.moves = 0;
            treasure.profession = static_cast<uint8_t>(rumor.secondaryGoldAmount / 100);
            treasure.transportChain.prevUnitIdx = -1;
            treasure.transportChain.nextUnitIdx = -1;
            rumor.treasureUnitIndex = state.addUnit(treasure);
        }
    }
}

RumorResolution ExplorationSystem::resolveRumor(
    GameState& state,
    const Colonize::GameData& gameData,
    int unitIndex,
    int x, int y,
    int rollOverride
) {
    RumorResolution resolution;
    if (!hasRumorAt(state, x, y)) {
        return resolution;
    }

    auto* unit = state.getUnit(unitIndex);
    if (!unit || unit->owner >= Colonize::NUM_NATIONS) {
        return resolution;
    }

    const int nation = unit->owner;
    const auto nationEnum = static_cast<Colonize::Nation>(nation);

    resolution.unitIndex = unitIndex;
    resolution.tileX = x;
    resolution.tileY = y;
    resolution.nation = nation;
    resolution.advisorAsset = getAdvisorAssetForNation(nation);
    resolution.tribeName = findNearestTribeName(state, gameData, x, y);
    resolution.nationName = getNationName(gameData, nation);

    // 1. Mark rumor as visited/cleared: set explorer in upper nibble of Layer 2
    auto t2 = state.getTile(2, x, y);
    t2.full = static_cast<uint8_t>((t2.full & 0x0F) | ((nation & 0x0F) << 4));
    state.setTile(2, x, y, t2);

    // 2. Determine outcome category
    int outcome = 0;
    int roll = 0;
    if (rollOverride >= 1 && rollOverride <= 10) {
        outcome = rollOverride;
        roll = rollOverride * 10;
    } else {
        roll = rollOverride > 10 ? rollOverride : (1 + (std::rand() % 100));
        if (roll <= 10) {
            outcome = 1; // @LOSTCITY1: Fountain of Youth
        } else if (roll <= 25) {
            outcome = 2; // @LOSTCITY2: Cibola Huge Treasure
        } else if (roll <= 45) {
            outcome = 3; // @LOSTCITY3: Small Treasure
        } else if (roll <= 55) {
            outcome = 4; // @LOSTCITY4: Indian Burial Mounds
        } else if (roll <= 65) {
            outcome = 7; // @LOSTCITY7: Friendly Chief Gift
        } else if (roll <= 75) {
            outcome = 9; // @LOSTCITY9: Free Colonist Survivors
        } else if (roll <= 83) {
            outcome = 6; // @LOSTCITY6: Rumors Only
        } else if (roll <= 90) {
            outcome = 8; // @LOSTCITY8: Holy Shrines Trespass
        } else if (roll <= 96) {
            outcome = 10; // @SCREWED: Sacred Burial Grounds Ambush
        } else {
            outcome = 5; // @LOSTCITY5: Unit Vanished
        }
    }

    // 3. Hernando de Soto check: outcomes never negative or hostile (4, 5, 8, 10)
    const bool hasDeSoto = FogOfWarSystem::hasHernandoDeSoto(state, gameData, nation);
    if (hasDeSoto && (outcome == 4 || outcome == 5 || outcome == 8 || outcome == 10)) {
        static const int kPositiveOutcomes[] = {1, 2, 3, 7, 9};
        outcome = kPositiveOutcomes[std::rand() % 5];
    }

    // 4. Resolve the outcome
    switch (outcome) {
        case 1: {
            // @LOSTCITY1: Fountain of Youth
            resolution.type = RumorOutcomeType::FountainOfYouth;
            resolution.dialogName = "LOSTCITY1";
            resolution.advisorAsset = "MSS3.SS";
            resolution.soundEffectId = 55;
            resolution.immigrantsRecruited = 8;
            state.getHeader().events.theFountainOfYouth = 1;
            resolution.description = "The Fountain of Youth! Colonists rush to the docks in Europe!";
            break;
        }
        case 2: {
            // @LOSTCITY2: Seven Cities of Cibola (huge treasure train)
            resolution.type = RumorOutcomeType::CibolaTreasure;
            resolution.dialogName = "LOSTCITY2";
            resolution.soundEffectId = 60;
            resolution.goldAmount = 1000 + ((roll % 9) * 500);

            // Spawn a Treasure Train unit on the tile
            Colonize::UnitData treasure{};
            treasure.x = static_cast<uint16_t>(x);
            treasure.y = static_cast<uint16_t>(y);
            treasure.type = static_cast<uint8_t>(Colonize::UnitType::Treasure);
            treasure.owner = static_cast<uint8_t>(nation);
            treasure.moves = 0;
            treasure.profession = static_cast<uint8_t>(resolution.goldAmount / 100);
            treasure.transportChain.prevUnitIdx = -1;
            treasure.transportChain.nextUnitIdx = -1;

            resolution.treasureUnitIndex = state.addUnit(treasure);
            resolution.description = "Discovered one of the Seven Cities of Cibola with great treasure!";
            break;
        }
        case 3: {
            // @LOSTCITY3: Small treasure (ruins of a lost civilization)
            resolution.type = RumorOutcomeType::LostCivilization;
            resolution.dialogName = "LOSTCITY3";
            resolution.goldAmount = 100 + ((roll % 5) * 100);
            state.setGold(nationEnum, state.getGold(nationEnum) + resolution.goldAmount);
            resolution.description = "Discovered ruins of a lost civilization with gold artifacts.";
            break;
        }
        case 4: {
            // @LOSTCITY4: Strange burial mounds (choice: Option 0 search, Option 1 stay clear)
            resolution.type = RumorOutcomeType::BurialMounds;
            resolution.dialogName = "LOSTCITY4";
            resolution.soundEffectId = 51;

            // Pre-calculate burial outcome for if Option 0 is selected
            int bRoll = ((roll * 7 + 13) % 100) + 1;
            if (bRoll <= 40) {
                resolution.burialType = BurialOutcomeType::ColdAndEmpty;
                resolution.secondaryDialogName = "BURIAL1";
            } else if (bRoll <= 80) {
                resolution.burialType = BurialOutcomeType::SmallTrinkets;
                resolution.secondaryDialogName = "BURIAL2";
                resolution.secondaryGoldAmount = 100 + ((bRoll % 4) * 100);
            } else {
                resolution.burialType = BurialOutcomeType::IncredibleTreasure;
                resolution.secondaryDialogName = "BURIAL3";
                resolution.secondaryGoldAmount = 1000 + ((bRoll % 5) * 500);
            }
            resolution.description = "Happened upon strange burial mounds.";
            break;
        }
        case 5: {
            // @LOSTCITY5: Unit vanished without a trace
            resolution.type = RumorOutcomeType::UnitVanished;
            resolution.dialogName = "LOSTCITY5";
            state.removeUnit(unitIndex);
            resolution.description = "Your expedition has vanished without a trace!";
            break;
        }
        case 6: {
            // @LOSTCITY6: You find nothing but rumors
            resolution.type = RumorOutcomeType::NothingButRumors;
            resolution.dialogName = "LOSTCITY6";
            resolution.description = "You find nothing but rumors.";
            break;
        }
        case 7: {
            // @LOSTCITY7: Gift from friendly chief
            resolution.type = RumorOutcomeType::FriendlyChiefGift;
            resolution.dialogName = "LOSTCITY7";
            resolution.goldAmount = 50 + ((roll % 6) * 50);
            state.setGold(nationEnum, state.getGold(nationEnum) + resolution.goldAmount);
            resolution.description = "Friendly chief presents a gift of gold.";
            break;
        }
        case 8: {
            // @LOSTCITY8: Trespassing near holy shrines
            resolution.type = RumorOutcomeType::HolyShrineTrespass;
            resolution.dialogName = "LOSTCITY8";
            resolution.goldAmount = 100 + ((roll % 5) * 100);
            state.setGold(nationEnum, state.getGold(nationEnum) + resolution.goldAmount);
            escalateIndianAlarm(state, nation, 10, x, y);
            resolution.description = "Trespassing near holy shrines; tribe displeased.";
            break;
        }
        case 9: {
            // @LOSTCITY9: Free colonist survivors of a former colony
            resolution.type = RumorOutcomeType::ColonySurvivors;
            resolution.dialogName = "LOSTCITY9";

            Colonize::UnitData colonist{};
            colonist.x = static_cast<uint16_t>(x);
            colonist.y = static_cast<uint16_t>(y);
            colonist.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
            colonist.owner = static_cast<uint8_t>(nation);
            colonist.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
            colonist.moves = 0;
            colonist.transportChain.prevUnitIdx = -1;
            colonist.transportChain.nextUnitIdx = -1;

            resolution.newUnitIndex = state.addUnit(colonist);
            resolution.description = "Discovered survivors of a former colony who swore allegiance!";
            break;
        }
        case 10: {
            // @SCREWED: Sacred burial grounds ambush without choice
            resolution.type = RumorOutcomeType::SacredBurialAmbush;
            resolution.dialogName = "SCREWED";
            resolution.soundEffectId = 51;
            escalateIndianAlarm(state, nation, 30, x, y);

            int bRoll = ((roll * 7 + 13) % 100) + 1;
            if (bRoll <= 40) {
                resolution.burialType = BurialOutcomeType::ColdAndEmpty;
                resolution.secondaryDialogName = "BURIAL1";
            } else if (bRoll <= 80) {
                resolution.burialType = BurialOutcomeType::SmallTrinkets;
                resolution.secondaryDialogName = "BURIAL2";
                resolution.secondaryGoldAmount = 100 + ((bRoll % 4) * 100);
            } else {
                resolution.burialType = BurialOutcomeType::IncredibleTreasure;
                resolution.secondaryDialogName = "BURIAL3";
                resolution.secondaryGoldAmount = 1000 + ((bRoll % 5) * 500);
            }
            applyBurialOutcome(state, gameData, resolution);
            resolution.description = "Trespassed on sacred burial grounds; Indians angered!";
            break;
        }
        default:
            break;
    }

    if (!resolution.dialogName.empty() && nation >= 0 && nation < Colonize::NUM_NATIONS) {
        state.getPlayer(nation).discoveryFlags |= Colonize::kPlayerFlagLostCity;
    }

    return resolution;
}

bool ExplorationSystem::hasWilliamBrewster(
    const GameState& state,
    const Colonize::GameData& gameData,
    Colonize::Nation nation
) {
    const auto& fathers = gameData.getFoundingFathers();
    for (size_t i = 0; i < fathers.size(); ++i) {
        if (fathers[i].name == "William Brewster") {
            return state.getFoundingFatherOwner(static_cast<int>(i)) == static_cast<int8_t>(nation);
        }
    }
    return false;
}

uint8_t ExplorationSystem::rollRecruitProfession(
    const GameState& state,
    const Colonize::GameData& gameData,
    Colonize::Nation nation
) {
    const bool hasBrewster = hasWilliamBrewster(state, gameData, nation);

    // Identify profession indices dynamically from GameData tables
    uint8_t freeColonist = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    uint8_t indenturedServant = 25;
    uint8_t pettyCriminal = 26;

    std::vector<uint8_t> recruitableSpecialists;
    const auto& professions = gameData.getProfessions();
    for (size_t i = 0; i < professions.size(); ++i) {
        if (professions[i].name == "Colonist") {
            freeColonist = static_cast<uint8_t>(i);
        } else if (professions[i].name == "Ind. Servant") {
            indenturedServant = static_cast<uint8_t>(i);
        } else if (professions[i].name == "Criminal") {
            pettyCriminal = static_cast<uint8_t>(i);
        } else if (professions[i].europeCost > 0) {
            recruitableSpecialists.push_back(static_cast<uint8_t>(i));
        }
    }

    if (hasBrewster) {
        // William Brewster: Criminals and Servants never appear.
        // Odds: 55% Free Colonist, 45% Specialists
        int roll = std::rand() % 100;
        if (roll < 55 || recruitableSpecialists.empty()) {
            return freeColonist;
        } else {
            return recruitableSpecialists[std::rand() % recruitableSpecialists.size()];
        }
    } else {
        // Authentic recruitment odds:
        // 20% Petty Criminal, 25% Indentured Servant, 30% Free Colonist, 25% Specialists
        int roll = std::rand() % 100;
        if (roll < 20) {
            return pettyCriminal;
        } else if (roll < 45) {
            return indenturedServant;
        } else if (roll < 75 || recruitableSpecialists.empty()) {
            return freeColonist;
        } else {
            return recruitableSpecialists[std::rand() % recruitableSpecialists.size()];
        }
    }
}

} // namespace Viceroy

