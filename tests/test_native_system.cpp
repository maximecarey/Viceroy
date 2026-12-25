#include "game/NativeSystem.h"
#include "game/MovementSystem.h"
#include "game/TurnSystem.h"
#include "game/GameState.h"
#include "game/SaveGameLoader.h"
#include "rendering/EntityRenderer.h"
#include "rendering/DialogRenderer.h"
#include "rendering/LabelManager.h"
#include "screens/GameScreen.h"
#include "Screen.h"
#include "AssetManager.h"
#include "FontManager.h"
#include "PaletteConstants.h"
#include "colonize/GameData.h"
#include "colonize/TextParser.h"
#include "TestFixturePaths.h"
#include <cassert>
#include <iostream>
#include <vector>

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../src/viewer/src/stb_image_write.h"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

static bool saveSurfaceToPng(SDL_Surface* surface, const std::string& path) {
    if (!surface) return false;
    SDL_Surface* converted = SDL_ConvertSurfaceFormat(surface, SDL_PIXELFORMAT_RGBA32, 0);
    if (!converted) return false;
    int res = stbi_write_png(path.c_str(), converted->w, converted->h, 4, converted->pixels, converted->pitch);
    SDL_FreeSurface(converted);
    return res != 0;
}

using namespace Viceroy;

void testTribalAttitudeAndPortraits() {
    GameState state;
    Colonize::TribeData village{};
    village.x = 20;
    village.y = 20;
    village.nation = 3; // Iroquois
    state.getTribes().push_back(village);

    // Initial attitude should be Content
    assert(NativeSystem::getAttitude(state, 3, 0) == TribalAttitude::Content);
    assert(NativeSystem::getPortraitAsset(state, 0, 0) == "IND3A0.SS");

    // Change attitude to Uneasy
    NativeSystem::setAttitude(state, 3, 0, TribalAttitude::Uneasy);
    assert(NativeSystem::getAttitude(state, 3, 0) == TribalAttitude::Uneasy);
    assert(NativeSystem::getPortraitAsset(state, 0, 0) == "IND3A1.SS");

    // Change attitude to Restless
    NativeSystem::setAttitude(state, 3, 0, TribalAttitude::Restless);
    assert(NativeSystem::getAttitude(state, 3, 0) == TribalAttitude::Restless);
    assert(NativeSystem::getPortraitAsset(state, 0, 0) == "IND3A2.SS");

    // Change attitude to Angry
    NativeSystem::setAttitude(state, 3, 0, TribalAttitude::Angry);
    assert(NativeSystem::getAttitude(state, 3, 0) == TribalAttitude::Angry);
    assert(NativeSystem::getPortraitAsset(state, 0, 0) == "IND3A3.SS");

    // War attitude also maps to A3
    NativeSystem::setAttitude(state, 3, 0, TribalAttitude::War);
    assert(NativeSystem::getAttitude(state, 3, 0) == TribalAttitude::War);
    assert(NativeSystem::getPortraitAsset(state, 0, 0) == "IND3A3.SS");

    std::cout << "[PASS] testTribalAttitudeAndPortraits\n";
}

void testAlarmAndExclams() {
    GameState state;
    Colonize::GameData gameData;

    Colonize::TribeData village{};
    village.x = 10;
    village.y = 10;
    village.nation = 2; // Arawak
    village.alarm[0] = 0;
    village.mission = -1;
    state.getTribes().push_back(village);

    // Baseline alarm should be 0
    int alarm0 = NativeSystem::calculateVillageAlarm(state, gameData, 0, 0);
    assert(alarm0 == 0);
    assert(NativeSystem::getExclamCount(state, 0, 0) == 0);

    // Add a European colony 2 tiles away -> should generate alarm
    Colonize::ColonyData col{};
    col.x = 12;
    col.y = 10;
    col.nation = 0; // England
    col.population = 4;
    state.getColonies().push_back(col);

    int alarmColony = NativeSystem::calculateVillageAlarm(state, gameData, 0, 0);
    assert(alarmColony > 0);

    // Add soldiers nearby -> increases alarm
    Colonize::UnitData soldier{};
    soldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    soldier.owner = 0;
    soldier.x = 11;
    soldier.y = 10;
    state.addUnit(soldier);

    int alarmSoldier = NativeSystem::calculateVillageAlarm(state, gameData, 0, 0);
    assert(alarmSoldier > alarmColony);

    // Establish mission in village -> reduces alarm
    state.getTribes()[0].mission = 0;
    int alarmMission = NativeSystem::calculateVillageAlarm(state, gameData, 0, 0);
    assert(alarmMission < alarmSoldier);

    // Pocahontas Founding Father halves alarm
    state.getTribes()[0].mission = -1;
    state.setFoundingFatherOwner(Colonize::FoundingFatherId::Pocahontas, 0);
    int alarmPocahontas = NativeSystem::calculateVillageAlarm(state, gameData, 0, 0);
    assert(alarmPocahontas == alarmSoldier / 2);

    std::cout << "[PASS] testAlarmAndExclams\n";
}

void testContextualActions() {
    GameState state;
    Colonize::GameData gameData;

    Colonize::TribeData village{};
    village.x = 15;
    village.y = 15;
    village.nation = 4; // Cherokee
    village.mission = -1;
    state.getTribes().push_back(village);

    // Scout entry
    Colonize::UnitData scout{};
    scout.type = static_cast<uint8_t>(Colonize::UnitType::Scout);
    scout.owner = 0;
    scout.x = 15;
    scout.y = 15;

    auto actionsScout = NativeSystem::getAvailableActions(state, gameData, scout, 0);
    bool hasChief = false;
    for (const auto& a : actionsScout) {
        if (a.action == VillageAction::AskToSpeakWithChief) hasChief = true;
    }
    assert(hasChief);

    // Wagon Train entry
    Colonize::UnitData wagon{};
    wagon.type = static_cast<uint8_t>(Colonize::UnitType::WagonTrain);
    wagon.owner = 0;
    wagon.x = 15;
    wagon.y = 15;

    auto actionsWagon = NativeSystem::getAvailableActions(state, gameData, wagon, 0);
    bool hasTrade = false;
    for (const auto& a : actionsWagon) {
        if (a.action == VillageAction::TradeWithVillage) hasTrade = true;
    }
    assert(hasTrade);

    // Missionary entry without existing mission
    Colonize::UnitData missionary{};
    missionary.type = static_cast<uint8_t>(Colonize::UnitType::Missionary);
    missionary.owner = 0;
    missionary.x = 15;
    missionary.y = 15;

    auto actionsMiss = NativeSystem::getAvailableActions(state, gameData, missionary, 0);
    bool hasMission = false;
    for (const auto& a : actionsMiss) {
        if (a.action == VillageAction::EstablishMission) hasMission = true;
    }
    assert(hasMission);

    // Free Colonist entry
    Colonize::UnitData colonist{};
    colonist.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    colonist.profession = 19; // Free Colonist
    colonist.owner = 0;
    colonist.x = 15;
    colonist.y = 15;

    auto actionsColonist = NativeSystem::getAvailableActions(state, gameData, colonist, 0);
    bool hasLearn = false;
    bool hasColonistAttack = false;
    for (const auto& a : actionsColonist) {
        if (a.action == VillageAction::LiveAmongNatives) hasLearn = true;
        if (a.action == VillageAction::AttackVillage) hasColonistAttack = true;
    }
    assert(hasLearn);
    assert(!hasColonistAttack);

    // Pioneer (unarmed) cannot AttackVillage either
    Colonize::UnitData pioneer{};
    pioneer.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
    pioneer.profession = 19;
    pioneer.owner = 0;
    pioneer.x = 15;
    pioneer.y = 15;
    auto actionsPioneer = NativeSystem::getAvailableActions(state, gameData, pioneer, 0);
    for (const auto& a : actionsPioneer) {
        assert(a.action == VillageAction::CancelAction);
    }

    std::cout << "[PASS] testContextualActions\n";
}

void testSkillLearning() {
    GameState state;
    Colonize::GameData gameData;

    Colonize::TribeData village{};
    village.x = 25;
    village.y = 25;
    village.nation = 5; // Apache
    village.state.learned = 0;
    state.getTribes().push_back(village);

    // Petty criminal cannot learn
    Colonize::UnitData criminal{};
    criminal.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    criminal.profession = 26; // Petty Criminal
    criminal.owner = 0;

    auto checkCrim = NativeSystem::checkSkillLearning(state, gameData, criminal, 0);
    assert(checkCrim.status == SkillLearningStatus::CriminalRefused);

    // Free Colonist can learn
    Colonize::UnitData freeCol{};
    freeCol.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    freeCol.profession = 19; // Free Colonist
    freeCol.owner = 0;

    auto checkFree = NativeSystem::checkSkillLearning(state, gameData, freeCol, 0);
    assert(checkFree.status == SkillLearningStatus::CanLearn);

    // Execute learning
    state.addUnit(freeCol);
    bool learnedOk = NativeSystem::executeLearnSkill(state, gameData, 0, 0);
    assert(learnedOk);
    assert(state.getTribes()[0].state.learned == 1);
    assert(state.getUnits()[0].profession != 19); // Now specialist!

    // Subsequent attempt should be exhausted
    Colonize::UnitData freeCol2{};
    freeCol2.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    freeCol2.profession = 19;
    freeCol2.owner = 0;

    auto checkExhausted = NativeSystem::checkSkillLearning(state, gameData, freeCol2, 0);
    assert(checkExhausted.status == SkillLearningStatus::SkillExhausted);

    std::cout << "[PASS] testSkillLearning\n";
}

void testMissionsHeresyAndLasCasas() {
    GameState state;
    Colonize::GameData gameData;

    Colonize::TribeData village{};
    village.x = 30;
    village.y = 30;
    village.nation = 7; // Tupi
    village.mission = -1;
    state.getTribes().push_back(village);

    // Establish mission
    Colonize::UnitData miss{};
    miss.type = static_cast<uint8_t>(Colonize::UnitType::Missionary);
    miss.profession = 24; // Jesuit Missionary
    miss.owner = 1; // French
    miss.x = 30;
    miss.y = 30;
    state.addUnit(miss);

    auto mRes = NativeSystem::establishMission(state, gameData, 0, 0);
    assert(mRes.success);
    assert(mRes.advisorAsset == "MSS4.SS");
    assert((state.getTribes()[0].mission & 0x0F) == 1);
    assert((state.getTribes()[0].mission & 0x10) != 0);
    assert(state.getUnits().empty()); // Consumed into mission

    // Rival Spanish missionary denounces heresy with Father Jean de Brebeuf
    Colonize::UnitData rivalMiss{};
    rivalMiss.type = static_cast<uint8_t>(Colonize::UnitType::Missionary);
    rivalMiss.profession = 24;
    rivalMiss.owner = 2; // Spanish
    rivalMiss.x = 30;
    rivalMiss.y = 30;
    state.addUnit(rivalMiss);

    state.setFoundingFatherOwner(Colonize::FoundingFatherId::JeanDeBrebeuf, 2);
    auto hRes = NativeSystem::resolveHeresyTrial(state, gameData, 0, 0);
    assert(hRes.success);
    assert(hRes.advisorAsset == "MSS4.SS");
    assert(!hRes.missionaryMartyred);
    assert((state.getTribes()[0].mission & 0x0F) == 2); // Spanish overtook mission!
    assert((state.getTribes()[0].mission & 0x10) != 0);

    // Test Las Casas converting colony converts into free colonists
    Colonize::ColonyData col{};
    col.population = 2;
    col.profession[0] = 27; // Indian Convert
    col.profession[1] = 27; // Indian Convert
    state.getColonies().push_back(col);

    NativeSystem::applyLasCasas(state);
    assert(state.getColonies()[0].profession[0] == 19);
    assert(state.getColonies()[0].profession[1] == 19);

    std::cout << "[PASS] testMissionsHeresyAndLasCasas\n";
}

void testTradeConsecutiveRuleAndMilitarization() {
    GameState state;
    Colonize::GameData gameData;

    Colonize::TribeData village{};
    village.x = 40;
    village.y = 40;
    village.nation = 6; // Sioux
    village.lastCargoBought = -1;
    village.alarm[3] = 50;
    state.getTribes().push_back(village);

    Colonize::UnitData wagon{};
    wagon.type = static_cast<uint8_t>(Colonize::UnitType::WagonTrain);
    wagon.owner = 3; // Dutch
    wagon.x = 40;
    wagon.y = 40;
    wagon.holdsOccupied = 2;
    wagon.setCargoItem(0, 15); // Tools
    wagon.cargoHold[0] = 100;
    wagon.setCargoItem(1, static_cast<uint8_t>(Colonize::CargoType::Muskets)); // Muskets (15)
    wagon.cargoHold[1] = 100;
    state.addUnit(wagon);

    const uint8_t kTools = static_cast<uint8_t>(Colonize::CargoType::Tools);
    const uint8_t kMuskets = static_cast<uint8_t>(Colonize::CargoType::Muskets);
    const uint8_t kHorses = static_cast<uint8_t>(Colonize::CargoType::Horses);

    // Initial trade with Tools
    auto res1 = NativeSystem::evaluateTradeOffer(state, gameData, 0, 0, kTools, 100);
    assert(res1.accepted);
    assert(!res1.consecutiveTradeViolation);

    // Execute trade
    bool ok1 = NativeSystem::executeTrade(state, gameData, 0, 0, kTools, 100, 300);
    assert(ok1);
    assert(state.getTribes()[0].lastCargoBought == kTools);

    // Consecutive trade offering Tools again -> must be rejected (@BADCARGO)
    auto res2 = NativeSystem::evaluateTradeOffer(state, gameData, 0, 0, kTools, 100);
    assert(!res2.accepted);
    assert(res2.consecutiveTradeViolation);
    assert(res2.dialogName == "BADCARGO");

    // Consecutive trade exception: Muskets are always accepted even if consecutive
    state.getTribes()[0].lastCargoBought = kMuskets; // Last was muskets
    auto resMuskets = NativeSystem::evaluateTradeOffer(state, gameData, 0, 0, kMuskets, 100);
    assert(resMuskets.accepted);
    assert(!resMuskets.consecutiveTradeViolation);

    // Selling Muskets militarizes braves
    uint8_t indNorm = NativeSystem::getNormalizedNation(village.nation);
    int bravesBefore = state.getIndianRelations(indNorm)->armedBraves;
    NativeSystem::executeTrade(state, gameData, 0, 0, kMuskets, 100, 500);
    int bravesAfter = state.getIndianRelations(indNorm)->armedBraves;
    assert(bravesAfter == bravesBefore + 2);

    // Selling Horses (8) increases horseHerds (Coats 12 does not)
    int herdsBefore = state.getIndianRelations(indNorm)->horseHerds;
    NativeSystem::executeTrade(state, gameData, 0, 0, static_cast<uint8_t>(Colonize::CargoType::Coats), 100, 200);
    assert(state.getIndianRelations(indNorm)->horseHerds == herdsBefore);
    NativeSystem::executeTrade(state, gameData, 0, 0, kHorses, 100, 400);
    assert(state.getIndianRelations(indNorm)->horseHerds == herdsBefore + 2);

    std::cout << "[PASS] testTradeConsecutiveRuleAndMilitarization\n";
}

void testChiefAudienceAndShroudRevelation() {
    GameState state;
    Colonize::GameData gameData;

    // Set up village at (20, 20) on continent 1
    Colonize::TribeData village{};
    village.x = 20;
    village.y = 20;
    village.nation = 3; // Iroquois
    village.state.scouted = false;
    state.getTribes().push_back(village);

    // Initialize map tiles around (20, 20)
    for (int y = 0; y < Colonize::MAP_HEIGHT; ++y) {
        for (int x = 0; x < Colonize::MAP_WIDTH; ++x) {
            // Layer 0: Land tile (not water)
            Colonize::MapTile t0{};
            t0.water = 0;
            t0.tile = 2; // Plains
            state.setTile(0, x, y, t0);

            // Layer 2: Continent 1 by default
            Colonize::MapTile t2{};
            t2.full = 1; // Continent 1
            state.setTile(2, x, y, t2);

            // Layer 3: Shrouded (no visibility)
            Colonize::MapTile t3{};
            t3.full = 0;
            state.setTile(3, x, y, t3);
        }
    }

    // Set a water tile (Ocean = 0x19) at (24, 20) - 4 tiles away (outer area)
    auto waterTile = state.getTile(0, 24, 20);
    waterTile.full = Colonize::TerrainFeature::Sea | 1;
    state.setTile(0, 24, 20, waterTile);

    // Set a tile on a different continent at (20, 25) - 5 tiles away (outer area)
    auto diffContTile = state.getTile(2, 20, 25);
    diffContTile.full = 2; // Continent 2
    state.setTile(2, 20, 25, diffContTile);

    // Add a Dutch Scout (nation 3, profession 22 = Scout)
    Colonize::UnitData scout{};
    scout.owner = 3;
    scout.type = 0;
    scout.profession = static_cast<uint8_t>(Colonize::Profession::SeasonedScout); // Scout
    scout.x = 20;
    scout.y = 20;
    state.addUnit(scout);

    // First visit: village is not scouted
    assert(!state.getTribes()[0].state.scouted);
    auto res1 = NativeSystem::resolveChiefAudience(state, gameData, 0, 0);

    // Must now be marked as scouted
    assert(state.getTribes()[0].state.scouted);
    assert(res1.outcome != ChiefAudienceOutcome::Bored);

    // Subsequent visit: must yield CHIEFBORED with no further boons
    auto res2 = NativeSystem::resolveChiefAudience(state, gameData, 0, 0);
    assert(res2.outcome == ChiefAudienceOutcome::Bored);
    assert(res2.dialogName == "CHIEFBORED");

    // Specifically test Shroud Revelation logic by running a simulated Tales outcome
    // Reset scouted to false to test Tales
    state.getTribes()[0].state.scouted = false;
    // Clear visibility in Layer 3
    for (int y = 0; y < Colonize::MAP_HEIGHT; ++y) {
        for (int x = 0; x < Colonize::MAP_WIDTH; ++x) {
            Colonize::MapTile t3{};
            t3.full = 0;
            state.setTile(3, x, y, t3);
        }
    }

    // Run until Tales is selected (or seed/force it)
    bool testedTales = false;
    for (int attempt = 0; attempt < 50; ++attempt) {
        state.getTribes()[0].state.scouted = false;
        auto resTales = NativeSystem::resolveChiefAudience(state, gameData, 0, 0);
        if (resTales.outcome == ChiefAudienceOutcome::Tales) {
            assert(resTales.dialogName == "CHIEFAREA");
            assert(resTales.tilesRevealed > 0);

            const uint8_t dutchMask = 0x10 << 3; // 0x80

            // 1. Inner core (20, 20) and (21, 21) must be revealed
            assert((state.getTile(3, 20, 20).full & dutchMask) != 0);
            assert((state.getTile(3, 21, 21).full & dutchMask) != 0);

            // 2. Outer land tile on same continent at (22, 20) - 2 tiles away - must be revealed
            assert((state.getTile(3, 22, 20).full & dutchMask) != 0);

            // 3. Water tile at (24, 20) in outer area must NOT be revealed
            assert((state.getTile(3, 24, 20).full & dutchMask) == 0);

            // 4. Tile on different continent at (20, 25) in outer area must NOT be revealed
            assert((state.getTile(3, 20, 25).full & dutchMask) == 0);

            // 5. Far tile at (20, 30) - 10 tiles away - must NOT be revealed (beyond radius 6)
            assert((state.getTile(3, 20, 30).full & dutchMask) == 0);

            testedTales = true;
            break;
        }
    }
    assert(testedTales);

    std::cout << "[PASS] testChiefAudienceAndShroudRevelation\n";
}

void testDemandTribute() {
    GameState state;
    Colonize::GameData gameData;

    Colonize::TribeData village{};
    village.x = 20;
    village.y = 20;
    village.nation = 2; // Arawak
    village.alarm[3] = 0;
    state.getTribes().push_back(village);

    // Give Indian relations with armed braves
    auto* rel = state.getIndianRelations(2);
    if (rel) {
        rel->armedBraves = 2;
    }

    // Unit 0: Scout (unit strength 1)
    Colonize::UnitData scout{};
    scout.type = static_cast<uint8_t>(Colonize::UnitType::Scout);
    scout.owner = 3; // Dutch
    scout.x = 20;
    scout.y = 20;
    int scoutIdx = state.addUnit(scout);

    // Unit 1: Artillery (unit strength 4)
    Colonize::UnitData artillery{};
    artillery.type = static_cast<uint8_t>(Colonize::UnitType::Artillery);
    artillery.owner = 3; // Dutch
    artillery.x = 20;
    artillery.y = 20;
    int artyIdx = state.addUnit(artillery);

    // Scout demanding tribute: strength < 2 facing armedBraves >= 2 -> Laugh!
    // Panic increases 0 -> 20
    auto resLaugh = NativeSystem::resolveDemandTribute(state, gameData, scoutIdx, 0);
    assert(resLaugh.outcome == DemandTributeOutcome::Laugh);
    assert(resLaugh.dialogName == "EXTORTLAUGH");
    assert(state.getTribes()[0].alarm[3] == 20);

    // Now artillery demanding tribute: alarm increases 20 -> 40 (< 45) -> Refuse!
    auto resRefuse = NativeSystem::resolveDemandTribute(state, gameData, artyIdx, 0);
    assert(resRefuse.outcome == DemandTributeOutcome::Refuse);
    assert(resRefuse.dialogName == "EXTORTNO");
    assert(state.getTribes()[0].alarm[3] == 40);

    // Now alarm is 40: artillery demanding again increases alarm 40 -> 60 (>= 45) -> Paid or Poverty!
    auto resPaid = NativeSystem::resolveDemandTribute(state, gameData, artyIdx, 0);
    assert(resPaid.outcome == DemandTributeOutcome::Paid || resPaid.outcome == DemandTributeOutcome::Poverty);
    if (resPaid.outcome == DemandTributeOutcome::Paid) {
        assert(resPaid.dialogName == "EXTORTSTUFF");
        assert(resPaid.goldTribute > 0);
    } else {
        assert(resPaid.dialogName == "EXTORTPOOR");
    }
    assert(state.getTribes()[0].alarm[3] == 60);

    std::cout << "[PASS] testDemandTribute\n";
}

void testInciteIndians() {
    GameState state;
    Colonize::GameData gameData;

    Colonize::TribeData village{};
    village.x = 15;
    village.y = 15;
    village.nation = 3; // Iroquois
    state.getTribes().push_back(village);

    Colonize::UnitData missionary{};
    missionary.type = static_cast<uint8_t>(Colonize::UnitType::Missionary);
    missionary.owner = 3; // Dutch
    missionary.x = 15;
    missionary.y = 15;
    int missIdx = state.addUnit(missionary);

    // Target nation: England (nation 0)
    // Default attitude is Content
    int bribeContent = NativeSystem::calculateInciteBribePrice(state, 0, 0);
    assert(bribeContent >= 300);

    // Change attitude to Uneasy (less friendly to England) -> lower bribe
    NativeSystem::setAttitude(state, 3, 0, TribalAttitude::Uneasy);
    int bribeUneasy = NativeSystem::calculateInciteBribePrice(state, 0, 0);
    assert(bribeUneasy < bribeContent);

    // Try incite with 0 gold -> must fail
    state.setGold(Colonize::Nation::Dutch, 0);
    bool ok0 = NativeSystem::executeInciteIndians(state, gameData, missIdx, 0, 0, bribeUneasy);
    assert(!ok0);

    // Provide sufficient gold -> must succeed
    state.setGold(Colonize::Nation::Dutch, 1000);
    bool ok1 = NativeSystem::executeInciteIndians(state, gameData, missIdx, 0, 0, bribeUneasy);
    assert(ok1);
    assert(state.getGold(Colonize::Nation::Dutch) == static_cast<uint32_t>(1000 - bribeUneasy));

    // Tribe attitude toward England must now be War
    assert(NativeSystem::getAttitude(state, 3, 0) == TribalAttitude::War);

    // Aggression level toward England must be 100
    const auto* rel = state.getIndianRelations(3);
    assert(rel != nullptr);
    assert(rel->aggr[0].aggr == 100);

    std::cout << "[PASS] testInciteIndians\n";
}

void testMissionConvertsLossOfFaithTurn() {
    GameState state;
    Colonize::GameData gameData;

    // Human player: Dutch (3)
    for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
        state.getPlayer(n).control = static_cast<uint8_t>(
            n == 3 ? Colonize::PlayerControl::Human : Colonize::PlayerControl::AI);
    }

    // Add an active Indian Convert on mapboard with turnsWorked = 7
    Colonize::UnitData convertUnit{};
    convertUnit.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    convertUnit.profession = 27; // Indian Convert
    convertUnit.owner = 3; // Dutch
    convertUnit.turnsWorked = 7; // 7 turns wandering
    convertUnit.x = 20;
    convertUnit.y = 20;
    int cIdx = state.addUnit(convertUnit);

    // Advance turn: turnsWorked reaches 8 -> convert loses faith and vanishes!
    auto result = TurnSystem::advanceTurn(state, gameData);

    assert(state.getUnit(cIdx) == nullptr); // Unit removed by state.removeUnit

    bool foundAlert = false;
    for (const auto& alert : result.alerts) {
        if (alert.kind == TurnAlertKind::ConvertsLostFaith) {
            foundAlert = true;
            assert(alert.dialogName == "DEADCONVERTS");
            break;
        }
    }
    assert(foundAlert);

    std::cout << "[PASS] testMissionConvertsLossOfFaithTurn\n";
}

void testVillageSpritesAndColony07Exclams() {
    // Verify DOS village sprite index mapping: Inca=13, Aztec=12, Arawak/Iroquois/Cherokee=11, Camp=10
    assert(EntityRenderer::getIndianVillageSpriteIndex(0) == 13);
    assert(EntityRenderer::getIndianVillageSpriteIndex(1) == 12);
    assert(EntityRenderer::getIndianVillageSpriteIndex(2) == 11);
    assert(EntityRenderer::getIndianVillageSpriteIndex(3) == 11);
    assert(EntityRenderer::getIndianVillageSpriteIndex(4) == 13); // Inca owner byte (4+0)
    assert(EntityRenderer::getIndianVillageSpriteIndex(5) == 12); // Aztec owner byte (4+1)
    assert(EntityRenderer::getIndianVillageSpriteIndex(7) == 11); // Iroquois owner byte (4+3)
    assert(EntityRenderer::getIndianVillageSpriteIndex(9) == 10); // Apache owner byte (4+5)

    Colonize::GameData gameData;
    assert(gameData.load(ViceroyTest::getAssetsDirString()));

    auto res = loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY07.SAV"));
    assert(res.gameState != nullptr);
    auto& state = *res.gameState;
    state.setGameData(&gameData);

    const int humanIdx = state.getHumanPlayerIndex();
    assert(humanIdx >= 0);
    const uint8_t humanNation = static_cast<uint8_t>(humanIdx);

    auto checkVillage = [&](int idx, int expectedThreat, int expectedCount, uint8_t expectedColor) {
        int threatVal = -1;
        int hatedNation = NativeSystem::calculateVillageThreat(state, gameData, idx, &threatVal);
        assert(hatedNation == humanIdx);
        assert(threatVal == expectedThreat);
        assert(NativeSystem::getExclamCount(state, idx, humanNation) == expectedCount);
        assert(NativeSystem::getExclamColor(state, idx, humanNation) == expectedColor);
    };

    checkVillage(3, 4, 2, PaletteIndex::SelectionGreen);
    checkVillage(33, 3, 1, PaletteIndex::SelectionGreen); // Village at (41, 37) alarmed by English (hatedNation = 0)
    checkVillage(45, 3, 1, PaletteIndex::SelectionGreen);
    checkVillage(21, 2, 1, PaletteIndex::SelectionGreenDark);
    checkVillage(34, 1, 1, PaletteIndex::SelectionGreenDark);

    std::cout << "[PASS] testVillageSpritesAndColony07Exclams\n";
}

void testWagonTrainMoveAdjacentAndChiefDialogLayout() {
    GameState state;
    auto gameData = std::make_shared<Colonize::GameData>();
    assert(gameData->load(ViceroyTest::getAssetsDirString()));

    // Add Indian village at (20, 20)
    Colonize::TribeData village{};
    village.x = 20;
    village.y = 20;
    village.nation = 3; // Iroquois
    state.getTribes().push_back(village);

    // Add Wagon Train at (19, 20)
    Colonize::UnitData wagon{};
    wagon.type = static_cast<uint8_t>(Colonize::UnitType::WagonTrain);
    wagon.owner = 0; // English
    wagon.x = 19;
    wagon.y = 20;
    wagon.moves = 0;
    state.addUnit(wagon);

    // Moving onto village (20, 20) should trigger EnteredIndianVillage
    // and unit MUST stay stationed on adjacent tile (19, 20)
    auto res = Viceroy::MovementSystem::executeMove(state, *gameData, 0, 20, 20);
    assert(res.status == Viceroy::MoveResultStatus::EnteredIndianVillage);
    assert(res.villageIndex == 0);
    assert(state.getUnits()[0].x == 19 && state.getUnits()[0].y == 20);
    assert(Viceroy::MovementSystem::getRemainingSubPoints(*gameData, state.getUnits()[0]) == 0); // All move points consumed

    // Check Indian Chief dialog layout
    AssetManager assetMgr;
    auto fontManager = std::make_shared<FontManager>();
    fontManager->setAssetsPath(ViceroyTest::getAssetsDirString());
    fontManager->loadStandardFonts();
    fontManager->loadDefaultPalette();
    auto palette = fontManager->getPalette();
    assert(palette != nullptr);

    DialogRenderer renderer(nullptr, 320, 200);
    renderer.setAssetManager(&assetMgr);
    renderer.setFontManager(fontManager);

    Colonize::TextParser parser;
    auto gameText = parser.parseFile(ViceroyTest::getAssetPath("GAME.TXT"));
    DialogManager dialogManager;
    dialogManager.loadFromTextFile(gameText);

    auto dlg = dialogManager.createDialog("BADCARGO");
    assert(dlg != nullptr);
    dlg->setPortraitAsset("IND3A0.SS");
    const auto* normalFont = fontManager->getNormalFont();
    assert(normalFont != nullptr);
    auto layout = renderer.calculateDialogLayout(*dlg, *normalFont);

    assert(layout.hasPortrait == true);
    // Portrait must be anchored on the left side of the screen
    assert(layout.portraitX == 10);
    // Dialog must be to the right of the Indian chief
    assert(layout.dialogX > layout.portraitX);
    // Dialog must be vertically centered, not pushed down off screen
    assert(layout.dialogY >= 50 && layout.dialogY <= 80);

    dlg->setPlaceholder("%STRING0", "Tobacco");
    dlg->setPlaceholder("%STRING1", "Tools");
    dlg->setPlaceholder("%STRING2", "Trade Goods");
    dlg->setPlaceholder("%STRING3", "Rum");

    // Render to 640x400 surface with GameScreen in background
    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, 640, 400, 32, SDL_PIXELFORMAT_RGBA32);
    assert(surface != nullptr);
    SDL_Renderer* sdlRenderer = SDL_CreateSoftwareRenderer(surface);
    assert(sdlRenderer != nullptr);

    auto saveRes = loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY07.SAV"));
    assert(saveRes.gameState != nullptr);

    Viceroy::AssetManager screenAssets;
    screenAssets.initialize(sdlRenderer, ViceroyTest::getAssetsDirString());
    screenAssets.setDefaultPalette(palette);

    Viceroy::LabelManager labelManager;
    labelManager.loadFromFile(ViceroyTest::getAssetPath("LABELS.TXT"));

    Viceroy::ScreenManager screenManager;
    screenManager.setRenderer(sdlRenderer);
    screenManager.setAssetManager(&screenAssets);
    screenManager.setFontManager(fontManager);
    screenManager.setLabelManager(&labelManager);
    screenManager.setGameData(gameData);
    screenManager.setPalette(palette);
    screenManager.setAssetsPath(ViceroyTest::getAssetsDirString());

    auto gameScreen = std::make_unique<Viceroy::GameScreen>(std::move(saveRes.gameState));
    screenManager.pushScreen(std::move(gameScreen));
    screenManager.applyPendingTransitions();

    SDL_SetRenderDrawColor(sdlRenderer, 0, 0, 0, 255);
    SDL_RenderClear(sdlRenderer);
    screenManager.render(sdlRenderer);

    // Now render dialog on top
    DialogRenderer screenDialogRenderer(sdlRenderer, 640, 400);
    screenDialogRenderer.setAssetManager(&screenAssets);
    screenDialogRenderer.setFontManager(fontManager);
    screenDialogRenderer.setPalette(palette);
    screenDialogRenderer.renderDialog(*dlg, true);

    SDL_RenderPresent(sdlRenderer);

    const auto tmpPath = ViceroyTest::getTempArtifactPath("viceroy_test_indian_chief_badcargo.png");
    bool saved = saveSurfaceToPng(surface, tmpPath.string());
    assert(saved);
    std::error_code ec;
    std::filesystem::remove(tmpPath, ec);

    SDL_DestroyRenderer(sdlRenderer);
    SDL_FreeSurface(surface);

    std::cout << "[PASS] testWagonTrainMoveAdjacentAndChiefDialogLayout\n";
}

void testIndianLandClaimAndTotemFormula() {
    // 1. Octagonal distance and claim radius by tech level
    assert(NativeSystem::octagonalDistance(10, 10, 10, 11) == 1);
    assert(NativeSystem::octagonalDistance(10, 10, 11, 11) == 1);
    assert(NativeSystem::octagonalDistance(10, 10, 12, 10) == 2);
    assert(NativeSystem::octagonalDistance(10, 10, 12, 11) == 2);
    assert(NativeSystem::octagonalDistance(10, 10, 12, 12) == 3);
    assert(NativeSystem::octagonalDistance(10, 10, 13, 11) == 3);

    assert(NativeSystem::getClaimRadius(0) == 1);
    assert(NativeSystem::getClaimRadius(1) == 1);
    assert(NativeSystem::getClaimRadius(2) == 2);
    assert(NativeSystem::getClaimRadius(3) == 3);

    // 2. Synthetic claim tests
    GameState state;
    Colonize::ColonyData col{};
    col.x = 20;
    col.y = 20;
    col.nation = 2; // Spanish
    state.addColony(col);

    auto setContAndLand = [&](int x, int y, uint8_t cont, bool water = false) {
        Colonize::MapTile t0{};
        t0.full = water ? 0x19 : 0x02;
        state.setTile(0, x, y, t0);
        Colonize::MapTile t2{};
        t2.full = cont & 0x0F;
        state.setTile(2, x, y, t2);
        Colonize::MapTile t3{};
        t3.full = 0xF0;
        state.setTile(3, x, y, t3);
    };

    for (int y = 16; y <= 24; ++y) {
        for (int x = 16; x <= 24; ++x) {
            setContAndLand(x, y, 1, false);
        }
    }

    // Add an Apache (nation 9 -> tribe 5) village at (22, 21)
    Colonize::TribeData village{};
    village.x = 22;
    village.y = 21;
    village.nation = 9;
    village.population = 4;
    state.getTribes().push_back(village);

    auto* rel = state.getIndianRelations(5);
    assert(rel != nullptr);
    rel->level = 0; // Semi-Nomadic -> radius 1
    rel->meeting[2].met = 0x60; // Met Spanish (peace)

    // Dist 1 tile (21, 21) claimed; dist 2 tile (20, 21) NOT claimed at level 0
    assert(NativeSystem::getIndianLandClaimTribe(state, col, 21, 21) == 5);
    assert(NativeSystem::getIndianLandClaimTribe(state, col, 20, 21) == -1);
    assert(!NativeSystem::isTileBlockedForColonyTotem(state, col, 21, 21));

    // Civilized (level 2) -> radius 2 claims (20, 21), NOT dist 3 tile (20, 19)
    rel->level = 2;
    assert(NativeSystem::getIndianLandClaimTribe(state, col, 20, 21) == 5);
    assert(NativeSystem::getIndianLandClaimTribe(state, col, 20, 19) == -1);

    // Advanced (level 3) -> radius 3 claims (20, 19) (octDist((20,19),(22,21)) = 2+1 = 3)
    rel->level = 3;
    assert(NativeSystem::getIndianLandClaimTribe(state, col, 20, 19) == 5);

    // Unmet tribe suppresses claim; War (0x20) still claims
    rel->meeting[2].met = 0x00;
    assert(NativeSystem::getIndianLandClaimTribe(state, col, 21, 21) == -1);
    rel->meeting[2].met = 0x20;
    assert(NativeSystem::getIndianLandClaimTribe(state, col, 21, 21) == 5);

    // Continent mismatch suppresses claim
    setContAndLand(22, 21, 2, false);
    assert(NativeSystem::getIndianLandClaimTribe(state, col, 21, 21) == -1);
    setContAndLand(22, 21, 1, false);

    // Layer 1 & 0x08 (Road alone) does NOT suppress claim; Layer 1 & 0x10 DOES suppress claim
    {
        Colonize::MapTile t1{};
        t1.full = 0x08;
        state.setTile(1, 21, 21, t1);
        assert(NativeSystem::getIndianLandClaimTribe(state, col, 21, 21) == 5);

        t1.full = 0x10;
        state.setTile(1, 21, 21, t1);
        assert(NativeSystem::getIndianLandClaimTribe(state, col, 21, 21) == -1);

        t1.full = 0x00;
        state.setTile(1, 21, 21, t1);
    }

    // Peter Minuit suppresses claim
    state.setFoundingFatherOwner(static_cast<int>(Colonize::FoundingFatherId::PeterMinuit), 2);
    assert(NativeSystem::getIndianLandClaimTribe(state, col, 21, 21) == -1);
    state.setFoundingFatherOwner(static_cast<int>(Colonize::FoundingFatherId::PeterMinuit), -1);

    // 3. Real save verification: COLONY00.SAV Isabella (32, 35)
    auto saveRes = loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
    assert(saveRes.gameState != nullptr);
    const Colonize::ColonyData* isabella = nullptr;
    for (const auto& c : saveRes.gameState->getColonies()) {
        if (std::string(c.name) == "Isabella") {
            isabella = &c;
            break;
        }
    }
    assert(isabella != nullptr);
    assert(isabella->x == 32 && isabella->y == 35);
    // SE (33, 36): distance 1 from Apache tribe at (33, 37) -> claimed & totem visible
    assert(NativeSystem::getIndianLandClaimTribe(*saveRes.gameState, *isabella, 33, 36) == 5);
    assert(!NativeSystem::isTileBlockedForColonyTotem(*saveRes.gameState, *isabella, 33, 36));
    // SW (31, 36): distance 2 from (33, 37) with Apache level 0 -> NOT claimed (no extra totem!)
    assert(NativeSystem::getIndianLandClaimTribe(*saveRes.gameState, *isabella, 31, 36) == -1);
    // E (33, 35): distance 2 -> NOT claimed
    assert(NativeSystem::getIndianLandClaimTribe(*saveRes.gameState, *isabella, 33, 35) == -1);
    // S (32, 36): Ocean -> NOT claimed
    assert(NativeSystem::getIndianLandClaimTribe(*saveRes.gameState, *isabella, 32, 36) == -1);

    std::cout << "[PASS] testIndianLandClaimAndTotemFormula\n";
}


void testExecuteBuyRejectsPassengerFullShip() {
    Colonize::GameData gameData;
    GameState state;
    state.setGameData(&gameData);
    state.setGold(Colonize::Nation::English, 500);

    Colonize::UnitData caravel{};
    caravel.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    caravel.owner = static_cast<uint8_t>(Colonize::Nation::English);
    caravel.x = 10;
    caravel.y = 10;
    int shipIdx = state.addUnit(caravel);

    for (int i = 0; i < 2; ++i) {
        Colonize::UnitData passenger{};
        passenger.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
        passenger.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
        passenger.owner = static_cast<uint8_t>(Colonize::Nation::English);
        passenger.x = 10;
        passenger.y = 10;
        int pIdx = state.addUnit(passenger);
        assert(MovementSystem::boardUnitOntoShip(state, gameData, pIdx, shipIdx));
    }
    assert(MovementSystem::getTotalUsedHolds(state, gameData, shipIdx) == 2);

    bool ok = NativeSystem::executeBuy(
        state, gameData, shipIdx, 0,
        static_cast<uint8_t>(Colonize::CargoType::Furs), 50, 100);
    assert(!ok);
    assert(state.getGold(Colonize::Nation::English) == 500);
    assert(state.getUnit(shipIdx)->holdsOccupied == 0);
    std::cout << "[PASS] testExecuteBuyRejectsPassengerFullShip\n";
}

void testMissionaryActionsAndSection8BadgeOffsets() {
    Colonize::GameData gameData;
    assert(gameData.load(ViceroyTest::getAssetsDirString()));

    // Bug 28: Missionary must NEVER be offered AttackVillage
    {
        GameState state;
        for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
            state.getPlayer(n).control = static_cast<uint8_t>(
                n == 0 ? Colonize::PlayerControl::Human : Colonize::PlayerControl::AI);
        }
        Colonize::TribeData village{};
        village.nation = 4 + 2; // Arawak
        village.population = 4;
        village.mission = -1;
        village.x = 20;
        village.y = 20;
        state.getTribes().push_back(village);

        Colonize::UnitData miss{};
        miss.type = static_cast<uint8_t>(Colonize::UnitType::Missionary);
        miss.profession = static_cast<uint8_t>(Colonize::Profession::JesuitMissionary);
        miss.owner = 0;
        miss.x = 19;
        miss.y = 20;
        int missIdx = state.addUnit(miss);

        auto actions = NativeSystem::getAvailableActions(state, gameData, *state.getUnit(missIdx), 0);
        bool hasEstablish = false;
        bool hasIncite = false;
        bool hasAttack = false;
        for (const auto& act : actions) {
            if (act.action == VillageAction::EstablishMission) hasEstablish = true;
            if (act.action == VillageAction::InciteIndians) hasIncite = true;
            if (act.action == VillageAction::AttackVillage) hasAttack = true;
        }
        assert(hasEstablish);
        assert(hasIncite);
        assert(!hasAttack);
    }

    // Bug 33: Wide mounted/cavalry & early ships have {0, 0} left-aligned nation/order flag offset
    {
        auto checkZero = [](Colonize::UnitType t, int spriteW) {
            Colonize::UnitData u{};
            u.type = static_cast<uint8_t>(t);
            SDL_Point off = EntityRenderer::getUnitBadgeNativeOffset(u, spriteW);
            assert(off.x == 0 && off.y == 0);
        };
        checkZero(Colonize::UnitType::Dragoon, 14);
        checkZero(Colonize::UnitType::ContinentalCavalry, 14);
        checkZero(Colonize::UnitType::ToryCavalry, 14);
        checkZero(Colonize::UnitType::MountedBrave, 14);
        checkZero(Colonize::UnitType::MountedWarrior, 14);
        checkZero(Colonize::UnitType::Scout, 13);
        checkZero(Colonize::UnitType::Caravel, 13);
        checkZero(Colonize::UnitType::Merchantman, 13);

        Colonize::UnitData col{};
        col.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
        SDL_Point colOff = EntityRenderer::getUnitBadgeNativeOffset(col, 6);
        assert(colOff.x == 10 && colOff.y == 8);

        Colonize::UnitData art{};
        art.type = static_cast<uint8_t>(Colonize::UnitType::Artillery);
        SDL_Point artOff = EntityRenderer::getUnitBadgeNativeOffset(art, 14);
        assert(artOff.x == 6 && artOff.y == 0);
    }

    // Code review #3: getPortraitAssetForTribe must NOT double-normalize tribes 4..7
    {
        GameState state;
        NativeSystem::setAttitude(state, 4 + 2, 0, TribalAttitude::Content);
        NativeSystem::setAttitude(state, 4 + 6, 0, TribalAttitude::War);
        assert(NativeSystem::getPortraitAssetForTribe(state, 2, 0) == "IND2A0.SS");
        assert(NativeSystem::getPortraitAssetForTribe(state, 6, 0) == "IND6A3.SS");
    }

    // Pass-3 #2: 8 NativeSystem calls must not double-normalize tribes 4..7 (e.g. Cherokee 4+4 vs Inca 4+0)
    {
        GameState state;
        Colonize::GameData gd;
        state.setGold(Colonize::Nation::English, 5000);
        NativeSystem::setAttitude(state, 4 + 0, 1, TribalAttitude::Content);
        NativeSystem::setAttitude(state, 4 + 4, 1, TribalAttitude::Content);

        Colonize::TribeData cherokee{};
        cherokee.nation = 4 + 4; // Cherokee
        cherokee.x = 22;
        cherokee.y = 22;
        cherokee.population = 3;
        state.getTribes().push_back(cherokee);

        Colonize::UnitData miss{};
        miss.type = static_cast<uint8_t>(Colonize::UnitType::Missionary);
        miss.owner = 0; // English
        miss.x = 21;
        miss.y = 22;
        int mIdx = state.addUnit(miss);

        assert(NativeSystem::executeInciteIndians(state, gd, mIdx, 0, 1, 500));
        // Cherokee (4+4) becomes War toward nation 1; Inca (4+0) stays Content!
        assert(NativeSystem::getAttitude(state, 4 + 4, 1) == TribalAttitude::War);
        assert(NativeSystem::getAttitude(state, 4 + 0, 1) == TribalAttitude::Content);

        // French Colonist learning at angry Cherokee village must read Cherokee's War attitude (TribalAnger)
        // rather than Inca's Content attitude (CanLearn)
        Colonize::UnitData frColonist{};
        frColonist.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
        frColonist.profession = 19; // Free Colonist
        frColonist.owner = 1;
        frColonist.x = 22;
        frColonist.y = 22;
        auto skRes = NativeSystem::checkSkillLearning(state, gd, frColonist, 0);
        assert(skRes.status == SkillLearningStatus::TribalAnger);
    }

    std::cout << "[PASS] testMissionaryActionsAndSection8BadgeOffsets\n";
}

void testDosNativeTradePricingAlgorithm() {
    Colonize::GameData gd;
    assert(gd.load(ViceroyTest::getAssetsDirString()));

    auto statePtr = GameState::createNewGame(
        Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Trader");
    GameState& state = *statePtr;
    state.getUnits().clear();
    state.getTribes().clear();

    // Paint 5x5 forested terrain around (20, 20)
    for (int y = 17; y <= 23; ++y) {
        for (int x = 17; x <= 23; ++x) {
            Colonize::MapTile t0{};
            t0.full = 0x0A; // Mixed Forest (0x08 | Plains 2)
            state.setTile(0, x, y, t0);
        }
    }

    Colonize::TribeData village{};
    village.x = 20;
    village.y = 20;
    village.nation = 4 + 3; // Iroquois (civLevel 1)
    village.population = 4;
    village.state.capital = 0;
    village.lastCargoBought = -1;
    state.getTribes().push_back(village);

    Colonize::UnitData wagon{};
    wagon.type = static_cast<uint8_t>(Colonize::UnitType::WagonTrain);
    wagon.owner = 0; // English
    wagon.x = 19;
    wagon.y = 20;
    wagon.holdsOccupied = 1;
    wagon.setCargoItem(0, static_cast<uint8_t>(Colonize::CargoType::Tools));
    wagon.cargoHold[0] = 100;
    state.addUnit(wagon);

    const uint8_t kFurs = static_cast<uint8_t>(Colonize::CargoType::Furs);
    const uint8_t kSilver = static_cast<uint8_t>(Colonize::CargoType::Silver);
    const uint8_t kTools = static_cast<uint8_t>(Colonize::CargoType::Tools);
    const uint8_t kMuskets = static_cast<uint8_t>(Colonize::CargoType::Muskets);

    // 1. Selling price is independent of European prices
    state.setEuroPrice(Colonize::Nation::English, Colonize::CargoType::Tools, 2);
    auto sellLowEuro = NativeSystem::evaluateTradeOffer(state, gd, 0, 0, kTools, 100);
    state.setEuroPrice(Colonize::Nation::English, Colonize::CargoType::Tools, 19);
    auto sellHighEuro = NativeSystem::evaluateTradeOffer(state, gd, 0, 0, kTools, 100);
    assert(sellLowEuro.accepted && sellHighEuro.accepted);
    assert(sellLowEuro.initialOffer == sellHighEuro.initialOffer);
    assert(sellLowEuro.counterOffer > sellLowEuro.initialOffer);

    // 2. Capital bonus increases Tools/Muskets offer
    state.getTribes()[0].state.capital = 1;
    auto sellCapital = NativeSystem::evaluateTradeOffer(state, gd, 0, 0, kTools, 100);
    assert(sellCapital.initialOffer > sellLowEuro.initialOffer);
    state.getTribes()[0].state.capital = 0;

    // 3. Selling Muskets to an unarmed tribe pays more than to an already-armed tribe
    auto* rel = state.getIndianRelations(3);
    assert(rel != nullptr);
    rel->armedBraves = 0;
    auto musketUnarmed = NativeSystem::evaluateTradeOffer(state, gd, 0, 0, kMuskets, 100);
    rel->armedBraves = 6;
    auto musketArmed = NativeSystem::evaluateTradeOffer(state, gd, 0, 0, kMuskets, 100);
    assert(musketUnarmed.initialOffer > musketArmed.initialOffer);
    rel->armedBraves = 0;

    // 4. Trade saturation: positive IndianRelationsData::stock[] reduces subsequent offer
    rel->stock[kTools] = 0;
    auto beforeSat = NativeSystem::evaluateTradeOffer(state, gd, 0, 0, kTools, 100);
    rel->stock[kTools] = 600;
    auto afterSat = NativeSystem::evaluateTradeOffer(state, gd, 0, 0, kTools, 100);
    assert(afterSat.initialOffer < beforeSat.initialOffer);
    rel->stock[kTools] = 0;

    // 5. Buying raw crops/furs (< 7) is independent of European prices; Silver (7) scales with European price
    state.setEuroPrice(Colonize::Nation::English, Colonize::CargoType::Furs, 2);
    int fursBuyLow = NativeSystem::calculateBuyPrice(state, gd, 0, kFurs, 100, false, 0);
    state.setEuroPrice(Colonize::Nation::English, Colonize::CargoType::Furs, 18);
    int fursBuyHigh = NativeSystem::calculateBuyPrice(state, gd, 0, kFurs, 100, false, 0);
    assert(fursBuyLow == fursBuyHigh);
    assert(fursBuyLow >= 50);

    state.setEuroPrice(Colonize::Nation::English, Colonize::CargoType::Silver, 8);
    int silverBuyLow = NativeSystem::calculateBuyPrice(state, gd, 0, kSilver, 100, false, 0);
    state.setEuroPrice(Colonize::Nation::English, Colonize::CargoType::Silver, 20);
    int silverBuyHigh = NativeSystem::calculateBuyPrice(state, gd, 0, kSilver, 100, false, 0);
    assert(silverBuyHigh > silverBuyLow);

    // 6. Haggle reduces buying price by ~25%
    int silverHaggle = NativeSystem::calculateBuyPrice(state, gd, 0, kSilver, 100, true, 0);
    assert(silverHaggle < silverBuyHigh);
    assert(silverHaggle >= std::max(10, silverBuyHigh / 2));

    // 7. Mountain tiles contribute silver yields (silverBonus > 0) and 100-ton buy depletes supply
    rel->tribalGoldTreasury = 0;
    rel->level = 3; // Inca/Aztec high civ level so civLevel >= 2
    auto marketBeforeMtn = NativeSystem::computeVillageMarket(state, gd, 0);
    // Paint a mountain tile (0x80) inside the 5x5 neighborhood
    auto mtnTile = state.getTile(0, 21, 20);
    mtnTile.full = 0x80;
    state.setTile(0, 21, 20, mtnTile);
    auto marketWithMtn = NativeSystem::computeVillageMarket(state, gd, 0);
    assert(marketWithMtn.supply[kSilver] > marketBeforeMtn.supply[kSilver]);

    // Buying 100 tons (stock = -100) must deplete supply symmetrically (not truncate to 0)
    rel->stock[kFurs] = 0;
    auto marketBeforeBuy = NativeSystem::computeVillageMarket(state, gd, 0);
    rel->stock[kFurs] = -100;
    auto marketAfterBuy = NativeSystem::computeVillageMarket(state, gd, 0);
    assert(marketAfterBuy.supply[kFurs] < marketBeforeBuy.supply[kFurs]);
    rel->stock[kFurs] = 0;

    // 8. Small-lot haggle counterOffer scales proportionally with cargo amount
    auto smallLot = NativeSystem::evaluateTradeOffer(state, gd, 0, 0, kTools, 5);
    auto fullLot = NativeSystem::evaluateTradeOffer(state, gd, 0, 0, kTools, 100);
    assert((smallLot.counterOffer - smallLot.initialOffer) <
           (fullLot.counterOffer - fullLot.initialOffer));

    std::cout << "[PASS] testDosNativeTradePricingAlgorithm\n";
}

int main() {
    std::cout << "--- NativeSystem Unit Tests (Epic 5) ---\n";
    testTribalAttitudeAndPortraits();
    testAlarmAndExclams();
    testContextualActions();
    testSkillLearning();
    testMissionsHeresyAndLasCasas();
    testTradeConsecutiveRuleAndMilitarization();
    testChiefAudienceAndShroudRevelation();
    testDemandTribute();
    testInciteIndians();
    testMissionConvertsLossOfFaithTurn();
    testVillageSpritesAndColony07Exclams();
    testWagonTrainMoveAdjacentAndChiefDialogLayout();
    testIndianLandClaimAndTotemFormula();
    testExecuteBuyRejectsPassengerFullShip();
    testMissionaryActionsAndSection8BadgeOffsets();
    testDosNativeTradePricingAlgorithm();
    std::cout << "All NativeSystem tests PASSED successfully!\n";
    return 0;
}
