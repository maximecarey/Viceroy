#include "game/TurnSystem.h"
#include "game/GameState.h"
#include "game/UnitActionSystem.h"
#include "game/MovementSystem.h"
#include "game/FogOfWarSystem.h"
#include "models/Colony.h"
#include "screens/GameScreen.h"
#include "screens/WoodcutScreen.h"
#include "screens/ColonyScreen.h"
#include "colonize/GameData.h"
#include "colonize/MadsPack.h"
#include "colonize/SpriteSheet.h"
#include "SaveGameLoader.h"

#include <cassert>
#include <iostream>
#include <fstream>
#include <memory>
#include <filesystem>
#include <map>

using namespace Viceroy;

static Colonize::GameData loadGameData() {
    Colonize::GameData gameData;
    std::filesystem::path assets = "assets";
    if (!std::filesystem::exists(assets)) {
        assets = "../assets";
    }
    bool ok = gameData.load(assets.string());
    assert(ok && "Failed to load game data");
    return gameData;
}

static void setSingleHumanPlayer(GameState& state, int humanNation) {
    for (int i = 0; i < 4; ++i) {
        state.setPlayerControl(i, Colonize::PlayerControl::AI);
    }
    state.setPlayerControl(humanNation, Colonize::PlayerControl::Human);
}

void test_calendar_engine_progression() {
    std::cout << "Testing Calendar Engine Progression (Story 9.1)..." << std::endl;
    GameState state;
    auto& header = state.getHeader();
    header.year = 1492;
    header.turn = 0;
    header.autumn = 0;

    // Phase 1 (1492–1600): 1 turn = 1 year, autumn remains 0
    for (int t = 0; t < 108; ++t) {
        assert(state.getYear() == 1492 + t);
        assert(state.isAutumn() == false);
        assert(TurnSystem::isGameOver(state) == false);
        TurnSystem::advanceCalendar(state);
    }

    assert(state.getYear() == 1600);
    assert(state.getTurn() == 108);
    assert(state.isAutumn() == false);

    // Phase 2 (1600+): 2 turns per year
    // Turn 109: Spring 1600 -> Autumn 1600
    TurnSystem::advanceCalendar(state);
    assert(state.getYear() == 1600);
    assert(state.getTurn() == 109);
    assert(state.isAutumn() == true);

    // Turn 110: Autumn 1600 -> Spring 1601
    TurnSystem::advanceCalendar(state);
    assert(state.getYear() == 1601);
    assert(state.getTurn() == 110);
    assert(state.isAutumn() == false);

    // Turn 111: Spring 1601 -> Autumn 1601
    TurnSystem::advanceCalendar(state);
    assert(state.getYear() == 1601);
    assert(state.getTurn() == 111);
    assert(state.isAutumn() == true);

    // Check game over at 1800 (turn 508)
    header.year = 1800;
    header.turn = 508;
    assert(TurnSystem::isGameOver(state) == true);

    // Hard extension cutoff at 1850 (turn 608)
    header.year = 1850;
    header.turn = 608;
    assert(TurnSystem::isGameOver(state) == true);

    std::cout << "[PASS] test_calendar_engine_progression" << std::endl;
}

void test_has_movable_units() {
    std::cout << "Testing Has Movable Units..." << std::endl;
    GameState state;
    setSingleHumanPlayer(state, 2); // Spain

    assert(TurnSystem::hasMovableUnits(state) == false);

    // Add Spanish Soldier with full moves
    Colonize::UnitData unit{};
    unit.type = 1; // Soldier
    unit.owner = 2; // Spain
    unit.moves = 0;
    unit.order = UnitActionSystem::kOrderNone;
    int uIdx = state.addUnit(unit);

    assert(TurnSystem::hasMovableUnits(state) == true);

    // Sentry unit -> should no longer be movable
    state.getUnit(uIdx)->order = UnitActionSystem::kOrderSentry;
    assert(TurnSystem::hasMovableUnits(state) == false);

    // Clear order -> movable again
    state.getUnit(uIdx)->order = UnitActionSystem::kOrderNone;
    assert(TurnSystem::hasMovableUnits(state) == true);

    // Exhaust moves -> not movable
    state.getUnit(uIdx)->moves = 3;
    assert(TurnSystem::hasMovableUnits(state) == false);

    std::cout << "[PASS] test_has_movable_units" << std::endl;
}

void test_turn_alerts_and_colony_lifecycle() {
    std::cout << "Testing Turn Alerts and Colony Lifecycle (Story 9.2)..." << std::endl;
    GameState state;
    setSingleHumanPlayer(state, 0); // English
    auto gameData = loadGameData();

    Colonize::ColonyData col{};
    std::snprintf(col.name, sizeof(col.name), "Jamestown");
    col.nation = 0;
    col.x = 20;
    col.y = 25;
    col.population = 3;
    col.buildingInProduction = 0; // Stockade
    col.hammers = 70; // Cost is 64

    // Food growth scenario (stock = 200)
    const int foodIdx = static_cast<int>(Colonize::CargoType::Food);
    col.stock[foodIdx] = 200;

    // Spoilage scenario (tobacco stock = 150, warehouse capacity = 100)
    const int tobaccoIdx = static_cast<int>(Colonize::CargoType::Tobacco);
    col.stock[tobaccoIdx] = 150;

    state.addColony(col);

    auto result = TurnSystem::advanceTurn(state, gameData);

    // Building should be completed
    const auto& updatedCol = state.getColonies()[0];
    assert(updatedCol.buildings.stockade == 1);
    assert(updatedCol.buildingInProduction == 255);
    assert(updatedCol.hammers == 0);

    // Colonist should be born (spawned at colony tile, food stock reduced by 200)
    assert(updatedCol.population == 3);
    assert(updatedCol.stock[foodIdx] >= 0);
    assert(!state.getUnits().empty());
    const auto& bornColonist = state.getUnits().back();
    assert(bornColonist.type == static_cast<uint8_t>(Colonize::UnitType::Colonist));
    assert(bornColonist.x == updatedCol.x && bornColonist.y == updatedCol.y);
    assert(bornColonist.owner == updatedCol.nation);

    // Spoilage should have capped tobacco at 100
    assert(updatedCol.stock[tobaccoIdx] == 100);

    // Alerts queue should contain BuildingCompleted, NewColonistBorn, and WarehouseExceeded
    bool foundBuilt = false;
    bool foundNewColonist = false;
    bool foundSpoil = false;

    for (const auto& alert : result.alerts) {
        if (alert.kind == TurnAlertKind::BuildingCompleted) {
            foundBuilt = true;
            assert(alert.dialogName == "BUILT");
            assert(alert.placeholderString0 == "Jamestown");
        }
        if (alert.kind == TurnAlertKind::NewColonistBorn) {
            foundNewColonist = true;
            assert(alert.dialogName == "NEWCOLONIST");
            assert(alert.placeholderString0 == "Jamestown");
            assert(alert.targetUnitIndex == static_cast<int>(state.getUnits().size()) - 1);
        }
        if (alert.kind == TurnAlertKind::WarehouseExceeded) {
            foundSpoil = true;
            assert(alert.dialogName == "SPOIL1");
            assert(alert.placeholderNumber0 == 50); // 150 - 100 = 50 excess
        }
    }

    assert(foundBuilt);
    assert(foundNewColonist);
    assert(foundSpoil);

    std::cout << "[PASS] test_turn_alerts_and_colony_lifecycle" << std::endl;
}

void test_woodcut_event_engine() {
    std::cout << "Testing Woodcut Event Engine (Story 9.3)..." << std::endl;
    GameState state;
    setSingleHumanPlayer(state, 2); // Spain
    auto gameData = loadGameData();

    // Sprite paths
    assert(WoodcutScreen::getWoodcutSpritePath(WoodcutEvent::DiscoveryOfNewWorld) == "WDCUT01.SS");
    assert(WoodcutScreen::getWoodcutSpritePath(WoodcutEvent::BuildingAColony) == "WDCUT02.SS");
    assert(WoodcutScreen::getWoodcutSpritePath(WoodcutEvent::MeetingTheNatives) == "WDCUT03.SS");
    assert(WoodcutScreen::getWoodcutSpritePath(WoodcutEvent::PacificOcean) == "WDCUT06.SS");
    assert(WoodcutScreen::getWoodcutSpritePath(WoodcutEvent::FountainOfYouth) == "WDCUT08.SS");
    assert(WoodcutScreen::getWoodcutSpritePath(WoodcutEvent::MeetingFellowEuropeans) == "WDCUT10.SS");
    assert(WoodcutScreen::getWoodcutSpritePath(WoodcutEvent::ColonyBurning) == "WDCUT11.SS");
    assert(WoodcutScreen::getWoodcutSpritePath(WoodcutEvent::ColonyDestroyed) == "WDCUT12.SS");
    assert(WoodcutScreen::getWoodcutSpritePath(WoodcutEvent::IndianRaid) == "WDCUT13.SS");

    // Woodcut screen overlay validation
    {
        WoodcutScreen screen(WoodcutEvent::PacificOcean);
        assert(screen.isOverlay());

        Colonize::MadsPack pack("assets/WOODFRAM.SS");
        Colonize::SpriteSheet ss(pack);
        assert(ss.getSpriteCount() > 0);
        assert(ss.getSprite(0).getWidth() == 274);
        assert(ss.getSprite(0).getHeight() == 170);

        Colonize::MadsPack wcPack("assets/WDCUT07.SS");
        Colonize::SpriteSheet wcSS(wcPack);
        assert(wcSS.getSpriteCount() > 0);
        assert(wcSS.getSprite(0).getWidth() == 192);
        assert(wcSS.getSprite(0).getHeight() == 115);

        Colonize::MadsPack npPack("assets/NAMEPLAT.SS");
        Colonize::SpriteSheet npSS(npPack);
        std::cout << "NAMEPLAT sprites: " << npSS.getSpriteCount() << std::endl;
        for (size_t s = 0; s < npSS.getSpriteCount(); ++s) {
            const auto& sp = npSS.getSprite(s);
            std::cout << "NAMEPLAT Sprite " << s << ": " << sp.getWidth() << "x" << sp.getHeight()
                      << " anchor=(" << sp.getAnchorX() << "," << sp.getAnchorY() << ")" << std::endl;
            const auto& px = sp.getPixels();
            int c255 = 0, c0 = 0;
            for (auto p : px) {
                if (p == 255) c255++;
                if (p == 0) c0++;
            }
            std::cout << "  Sprite " << s << " pixels: 255=" << c255 << " 0=" << c0
                      << " total=" << px.size() << std::endl;
        }

        auto fontMgr = std::make_shared<Viceroy::FontManager>();
        fontMgr->setAssetsPath("assets");
        fontMgr->loadDefaultPalette();
        fontMgr->loadStandardFonts();
        auto fontNP = fontMgr->getFont(FontType::NoPalette);
        assert(fontNP != nullptr);
        Colonize::TextRenderOptions opts;
        auto t1 = fontNP->renderText("MEETING FELLOW EUROPEANS", opts);
        auto t2 = fontNP->renderText("DISCOVERY OF THE PACIFIC OCEAN", opts);
        std::cout << "FONT-NP maxHeight=" << (int)fontNP->getMaxHeight()
                  << " text width('MEETING FELLOW EUROPEANS')=" << t1.width << " height=" << t1.height
                  << " text width('DISCOVERY OF THE PACIFIC OCEAN')=" << t2.width << " height=" << t2.height
                  << std::endl;
    }

    // Milestone: Founding first colony
    assert(state.getHeader().events.buildingAColony == 0);
    Colonize::ColonyData col{};
    col.nation = 2; // Spain
    col.x = 10;
    col.y = 10;
    state.addColony(col);

    auto result = TurnSystem::advanceTurn(state, gameData);
    assert(state.getHeader().events.buildingAColony == 1);
    bool foundColonyWc = false;
    for (auto wc : result.woodcutEvents) {
        if (wc == WoodcutEvent::BuildingAColony) {
            foundColonyWc = true;
        }
    }
    assert(foundColonyWc);

    // Milestone: Pacific Ocean discovery
    assert(state.getHeader().events.discoveryOfThePacificOcean == 0);
    // Western tiles with contiguous water
    Colonize::MapTile waterTile{};
    waterTile.full = Colonize::TerrainFeature::Sea; // Ocean
    for (int x = 0; x <= 5; ++x) {
        state.setTile(0, x, 10, waterTile);
    }
    assert(TurnSystem::isPacificOceanTile(state, 5, 10));
    assert(!TurnSystem::isPacificOceanTile(state, 14, 35));
    assert(!TurnSystem::isPacificOceanTile(state, 14, 33));

    auto optWc = TurnSystem::checkMapExploreMilestones(state, 5, 10);
    assert(optWc.has_value());
    assert(*optWc == WoodcutEvent::PacificOcean);
    assert(state.getHeader().events.discoveryOfThePacificOcean == 1);

    // Milestone: Meeting Natives
    assert(state.getHeader().events.meetingTheNatives == 0);
    Colonize::UnitData nativeUnit{};
    nativeUnit.type = 19; // Brave
    nativeUnit.owner = 5; // Cherokee
    nativeUnit.x = 20;
    nativeUnit.y = 20;
    state.addUnit(nativeUnit);

    auto optNativeWc = TurnSystem::checkMapExploreMilestones(state, 21, 20);
    assert(optNativeWc.has_value());
    assert(*optNativeWc == WoodcutEvent::MeetingTheNatives);
    assert(state.getHeader().events.meetingTheNatives == 1);

    // Milestone: Meeting Fellow Europeans
    assert(state.getHeader().events.meetingFellowEuropeans == 0);
    Colonize::UnitData frenchUnit{};
    frenchUnit.type = 1; // Soldier
    frenchUnit.owner = 1; // France
    frenchUnit.x = 30;
    frenchUnit.y = 30;
    state.addUnit(frenchUnit);

    auto optEuroWc = TurnSystem::checkMapExploreMilestones(state, 29, 30);
    assert(optEuroWc.has_value());
    assert(*optEuroWc == WoodcutEvent::MeetingFellowEuropeans);
    assert(state.getHeader().events.meetingFellowEuropeans == 1);

    std::cout << "[PASS] test_woodcut_event_engine" << std::endl;
}

void test_pioneer_turn_terrain_modifications() {
    std::cout << "Testing Pioneer Terrain Modifications on Turn Advance..." << std::endl;
    GameState state;
    setSingleHumanPlayer(state, 0); // English
    auto gameData = loadGameData();

    // Colony to receive cleared forest lumber
    Colonize::ColonyData col{};
    std::snprintf(col.name, sizeof(col.name), "Boston");
    col.nation = 0;
    col.x = 10;
    col.y = 10;
    state.addColony(col);

    // 1. Pioneer building road (requires 3 turns)
    Colonize::UnitData roadPioneer{};
    roadPioneer.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
    roadPioneer.profession = static_cast<uint8_t>(Colonize::Profession::HardyPioneer); // Hardy Pioneer (2 turns/turn)
    roadPioneer.owner = 0;
    roadPioneer.x = 11;
    roadPioneer.y = 10;
    roadPioneer.order = UnitActionSystem::kOrderBuildRoad;
    roadPioneer.turnsWorked = 1; // 1 + 2 = 3 (will complete road this turn)
    int roadPioneerIdx = state.addUnit(roadPioneer);

    // 2. Pioneer plowing field (requires 5 turns, non-forest tile)
    Colonize::MapTile plainsTile{};
    plainsTile.forest = 0;
    state.setTile(0, 12, 10, plainsTile);

    Colonize::UnitData plowPioneer{};
    plowPioneer.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
    plowPioneer.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist); // Regular pioneer (1 turn/turn)
    plowPioneer.owner = 0;
    plowPioneer.x = 12;
    plowPioneer.y = 10;
    plowPioneer.order = UnitActionSystem::kOrderClearPlow;
    plowPioneer.turnsWorked = 4; // 4 + 1 = 5 (will complete plow this turn)
    int plowPioneerIdx = state.addUnit(plowPioneer);

    // 3. Pioneer clearing forest (requires 8 turns, forest tile)
    Colonize::MapTile forestTile{};
    forestTile.forest = 1; // Dense forest
    state.setTile(0, 10, 11, forestTile);

    Colonize::UnitData clearPioneer{};
    clearPioneer.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
    clearPioneer.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    clearPioneer.owner = 0;
    clearPioneer.x = 10;
    clearPioneer.y = 11;
    clearPioneer.order = UnitActionSystem::kOrderClearPlow;
    clearPioneer.turnsWorked = 7; // 7 + 1 = 8 (will complete clear this turn)
    int clearPioneerIdx = state.addUnit(clearPioneer);

    auto result = TurnSystem::advanceTurn(state, gameData);

    // Verify 1: Road completed on (11, 10) in Layer 1
    auto t1Road = state.getTile(1, 11, 10);
    assert((t1Road.full & 0x08) != 0); // Road bit set
    assert(state.getUnit(roadPioneerIdx)->order == UnitActionSystem::kOrderNone);
    assert(state.getUnit(roadPioneerIdx)->type == static_cast<uint8_t>(Colonize::UnitType::Colonist));

    // Verify 2: Plow completed on (12, 10) in Layer 1
    auto t1Plow = state.getTile(1, 12, 10);
    assert((t1Plow.full & 0x20) != 0); // Plow bit set
    assert(state.getUnit(plowPioneerIdx)->order == UnitActionSystem::kOrderNone);
    assert(state.getUnit(plowPioneerIdx)->type == static_cast<uint8_t>(Colonize::UnitType::Colonist));

    // Verify 3: Forest cleared on (10, 11) in Layer 0
    auto t0Forest = state.getTile(0, 10, 11);
    assert(t0Forest.forest == 0); // Forest removed!
    assert(state.getUnit(clearPioneerIdx)->order == UnitActionSystem::kOrderNone);
    assert(state.getUnit(clearPioneerIdx)->type == static_cast<uint8_t>(Colonize::UnitType::Colonist));

    // Verify 4: 20 Lumber delivered to Boston warehouse
    const auto& updatedCol = state.getColonies()[0];
    const int lumberIdx = static_cast<int>(Colonize::CargoType::Lumber);
    assert(updatedCol.stock[lumberIdx] == 20);

    // Verify 5: CLEARCUT alert was triggered
    bool foundClearcut = false;
    for (const auto& a : result.alerts) {
        if (a.kind == TurnAlertKind::PioneerClearedForest) {
            foundClearcut = true;
            assert(a.dialogName == "CLEARCUT");
            assert(a.placeholderString0 == "Boston");
            assert(a.placeholderNumber0 == 20);
        }
    }
    assert(foundClearcut);

    std::cout << "[PASS] test_pioneer_turn_terrain_modifications" << std::endl;
}

void test_gamescreen_keyboard_e_and_auto_end_turn() {
    std::cout << "Testing GameScreen 'e' shortcut and auto end-turn..." << std::endl;
    auto state = std::make_unique<GameState>();
    setSingleHumanPlayer(*state, 0);
    auto& header = state->getHeader();
    header.year = 1492;
    header.turn = 1;

    // Add 1 movable player unit
    Colonize::UnitData unit{};
    unit.type = 1;
    unit.owner = 0;
    unit.x = 10;
    unit.y = 10;
    unit.moves = 0;
    state->addUnit(unit);

    GameScreen gameScreen(std::move(state));
    gameScreen.onEnter();

    assert(gameScreen.getGameState()->getYear() == 1492);
    assert(gameScreen.getGameState()->getTurn() == 1);

    // 1. Press 'e' on overworld view to open Europe screen (must NOT end turn!)
    SDL_Event eventE{};
    eventE.type = SDL_KEYDOWN;
    eventE.key.keysym.sym = SDLK_e;
    gameScreen.handleEvent(eventE);

    assert(gameScreen.getGameState()->getYear() == 1492);
    assert(gameScreen.getGameState()->getTurn() == 1);

    // Manually advance turn using endTurn()
    gameScreen.endTurn();
    assert(gameScreen.getGameState()->getYear() == 1493);
    assert(gameScreen.getGameState()->getTurn() == 2);

    // 2. Sentried unit ends turn automatically because unit was active
    gameScreen.endTurn(); // Advance turn to refresh moves
    assert(gameScreen.getGameState()->getYear() == 1494);

    // Sentry active unit: triggers focusNextMovableUnit, which sees no movable units left
    // and automatically ends turn!
    SDL_Event eventS{};
    eventS.type = SDL_KEYDOWN;
    eventS.key.keysym.sym = SDLK_s;
    gameScreen.handleEvent(eventS);
    assert(gameScreen.getGameState()->getYear() == 1495);

    // In the new turn, since unit is already sentried at turn start,
    // sending a neutral event must NOT advance the turn in an infinite loop!
    SDL_Event eventSpace{};
    eventSpace.type = SDL_KEYDOWN;
    eventSpace.key.keysym.sym = SDLK_SPACE;
    gameScreen.handleEvent(eventSpace);
    assert(gameScreen.getGameState()->getYear() == 1495);

    std::cout << "[PASS] test_gamescreen_keyboard_e_and_auto_end_turn" << std::endl;
}

static void test_pioneer_clearing_and_plowing_restrictions() {
    std::cout << "Testing Pioneer Clearing and Plowing Restrictions..." << std::endl;

    GameState state;
    Colonize::MapTile t0Plain{};
    t0Plain.tile = 2; // Plains
    state.setTile(0, 10, 10, t0Plain);

    Colonize::MapTile t0Forest{};
    t0Forest.tile = 2;
    t0Forest.forest = 1;
    state.setTile(0, 10, 11, t0Forest);

    Colonize::MapTile t0Mountain{};
    t0Mountain.full = 0xA0; // Mountain (Hills 0x20 + Prominent 0x80)
    state.setTile(0, 10, 12, t0Mountain);

    Colonize::MapTile t0Arctic{};
    state.setTile(0, 10, 0, t0Arctic); // Row 0 is Arctic

    Colonize::MapTile t0Water{};
    t0Water.water = 1;
    t0Water.forest = 1; // Sea (0x18)
    state.setTile(0, 10, 13, t0Water);

    // 1. canClearForest: only forested tiles
    assert(UnitActionSystem::canClearForest(state, 10, 11) == true);
    assert(UnitActionSystem::canClearForest(state, 10, 10) == false); // Plain tile cannot be cleared
    assert(UnitActionSystem::canClearForest(state, 10, 12) == false); // Mountain tile cannot be cleared
    assert(UnitActionSystem::canClearForest(state, 10, 0) == false);  // Arctic tile cannot be cleared
    assert(UnitActionSystem::canClearForest(state, 10, 13) == false); // Water tile cannot be cleared
    assert(UnitActionSystem::canClearForest(state, -1, 10) == false);  // Out of bounds

    // 2. canPlowField: cannot be done on arctic, mountain, water, forested, or already plowed
    assert(UnitActionSystem::canPlowField(state, 10, 10) == true);  // Plain land tile can be plowed
    assert(UnitActionSystem::canPlowField(state, 10, 0) == false);   // Arctic cannot be plowed
    assert(UnitActionSystem::canPlowField(state, 10, 71) == false);  // Arctic row 71 cannot be plowed
    assert(UnitActionSystem::canPlowField(state, 10, 12) == false);  // Mountain cannot be plowed
    assert(UnitActionSystem::canPlowField(state, 10, 11) == false);  // Forest cannot be plowed directly
    assert(UnitActionSystem::canPlowField(state, 10, 13) == false);  // Water cannot be plowed

    // Already plowed tile cannot be plowed again
    Colonize::MapTile t1Plowed{};
    t1Plowed.full = 0x20; // Plow bit
    state.setTile(1, 10, 10, t1Plowed);
    assert(UnitActionSystem::canPlowField(state, 10, 10) == false);
    state.setTile(1, 10, 10, Colonize::MapTile{}); // Reset layer 1

    // 3. setUnitOrder validation with kOrderClearPlow
    Colonize::UnitData pForest{};
    pForest.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
    pForest.x = 10; pForest.y = 11;
    int idxForest = state.addUnit(pForest);
    assert(UnitActionSystem::setUnitOrder(state, idxForest, UnitActionSystem::kOrderClearPlow) == true);

    Colonize::UnitData pPlain{};
    pPlain.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
    pPlain.x = 10; pPlain.y = 10;
    int idxPlain = state.addUnit(pPlain);
    assert(UnitActionSystem::setUnitOrder(state, idxPlain, UnitActionSystem::kOrderClearPlow) == true);

    Colonize::UnitData pMtn{};
    pMtn.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
    pMtn.x = 10; pMtn.y = 12;
    int idxMtn = state.addUnit(pMtn);
    assert(UnitActionSystem::setUnitOrder(state, idxMtn, UnitActionSystem::kOrderClearPlow) == false);

    Colonize::UnitData pArc{};
    pArc.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
    pArc.x = 10; pArc.y = 0;
    int idxArc = state.addUnit(pArc);
    assert(UnitActionSystem::setUnitOrder(state, idxArc, UnitActionSystem::kOrderClearPlow) == false);

    std::cout << "[PASS] test_pioneer_clearing_and_plowing_restrictions" << std::endl;
}

void test_need_tools_and_already_have_alerts() {
    std::cout << "Testing NEEDTOOLS, NEEDTOOLS0 and ALREADYHAVE alerts..." << std::endl;
    auto gameData = loadGameData();

    // 1. Test NEEDTOOLS (some tools available, but not enough)
    {
        GameState state;
        setSingleHumanPlayer(state, 0);
        Colonize::ColonyData col{};
        std::strncpy(col.name, "Recife", sizeof(col.name) - 1);
        col.x = 10; col.y = 10; col.nation = 0; col.population = 1;
        col.buildingInProduction = 1; // Fort: 120 hammers, 100 tools
        col.hammers = 120; // Ready!
        const int toolsIdx = static_cast<int>(Colonize::CargoType::Tools);
        col.stock[toolsIdx] = 40; // 40 tools available (missing 60)
        state.addColony(col);

        TurnExecutionResult result = TurnSystem::advanceTurn(state, gameData);
        bool foundNeedTools = false;
        for (const auto& alert : result.alerts) {
            if (alert.kind == TurnAlertKind::NeedTools) {
                foundNeedTools = true;
                assert(alert.dialogName == "NEEDTOOLS");
                assert(alert.placeholderString0 == "Recife");
                assert(alert.placeholderString1 == "Fort");
                assert(alert.placeholderNumber0 == 60); // 60 missing
                assert(alert.placeholderNumber1 == 40); // 40 available
            }
        }
        assert(foundNeedTools && "NEEDTOOLS alert was not triggered");
    }

    // 2. Test NEEDTOOLS0 (0 tools available)
    {
        GameState state;
        setSingleHumanPlayer(state, 0);
        Colonize::ColonyData col{};
        std::strncpy(col.name, "Recife", sizeof(col.name) - 1);
        col.x = 10; col.y = 10; col.nation = 0; col.population = 1;
        col.buildingInProduction = 1; // Fort: 120 hammers, 100 tools
        col.hammers = 120; // Ready!
        const int toolsIdx = static_cast<int>(Colonize::CargoType::Tools);
        col.stock[toolsIdx] = 0; // 0 tools
        state.addColony(col);

        TurnExecutionResult result = TurnSystem::advanceTurn(state, gameData);
        bool foundNeedTools0 = false;
        for (const auto& alert : result.alerts) {
            if (alert.kind == TurnAlertKind::NeedTools) {
                foundNeedTools0 = true;
                assert(alert.dialogName == "NEEDTOOLS0");
                assert(alert.placeholderString0 == "Recife");
                assert(alert.placeholderString1 == "Fort");
                assert(alert.placeholderNumber0 == 100); // 100 missing
                assert(alert.placeholderNumber1 == 0);   // 0 available
            }
        }
        assert(foundNeedTools0 && "NEEDTOOLS0 alert was not triggered");
    }

    // 3. Test ALREADYHAVE (building already built in colony)
    {
        GameState state;
        setSingleHumanPlayer(state, 0);
        Colonize::ColonyData col{};
        std::strncpy(col.name, "Recife", sizeof(col.name) - 1);
        col.x = 10; col.y = 10; col.nation = 0; col.population = 1;
        col.buildings.stockade = 1; // Colony already has Stockade
        col.buildingInProduction = 0; // Set to produce Stockade (tier 1)
        col.hammers = 64; // Ready
        state.addColony(col);

        TurnExecutionResult result = TurnSystem::advanceTurn(state, gameData);
        bool foundAlreadyHave = false;
        for (const auto& alert : result.alerts) {
            if (alert.kind == TurnAlertKind::AlreadyHave) {
                foundAlreadyHave = true;
                assert(alert.dialogName == "ALREADYHAVE");
                assert(alert.placeholderString0 == "Recife");
                assert(alert.placeholderString1 == "Stockade");
            }
        }
        assert(foundAlreadyHave && "ALREADYHAVE alert was not triggered");
    }

    std::cout << "[PASS] test_need_tools_and_already_have_alerts" << std::endl;
}

void test_warehouse_capacities_and_spoilage() {
    std::cout << "--- Testing Warehouse Capacities (100 / 200 / 300) & Spoilage ---" << std::endl;
    Colonize::GameData gameData;
    assert(gameData.load("assets"));

    // 1. No warehouse (capacity 100)
    {
        GameState state;
        state.setPlayerControl(0, Colonize::PlayerControl::Human);
        state.setDifficulty(Colonize::Difficulty::Discoverer);

        Colonize::ColonyData col{};
        std::snprintf(col.name, sizeof(col.name), "TestColony");
        col.nation = 0;
        col.population = 1;
        col.buildings.warehouse = 0;
        int tobaccoIdx = static_cast<int>(Colonize::CargoType::Tobacco);
        col.stock[tobaccoIdx] = 150;
        state.addColony(col);

        assert(Colony::getWarehouseCapacity(col) == 100);

        auto result = TurnSystem::advanceTurn(state, gameData);
        assert(state.getColonies()[0].stock[tobaccoIdx] == 100);
        bool foundSpoil = false;
        for (const auto& alert : result.alerts) {
            if (alert.kind == TurnAlertKind::WarehouseExceeded) {
                foundSpoil = true;
                assert(alert.placeholderNumber0 == 50);
                assert(alert.dialogName == "SPOIL1");
            }
        }
        assert(foundSpoil);
    }

    // 2. Warehouse level 1 (capacity 200)
    {
        GameState state;
        state.setPlayerControl(0, Colonize::PlayerControl::Human);
        state.setDifficulty(Colonize::Difficulty::Discoverer);

        Colonize::ColonyData col{};
        std::snprintf(col.name, sizeof(col.name), "TestColony");
        col.nation = 0;
        col.population = 1;
        col.buildings.warehouse = 1;
        int tobaccoIdx = static_cast<int>(Colonize::CargoType::Tobacco);
        int sugarIdx = static_cast<int>(Colonize::CargoType::Sugar);
        col.stock[tobaccoIdx] = 180; // Safe below 200
        col.stock[sugarIdx] = 260;   // Over 200 -> spoils to 200 (60 excess)
        state.addColony(col);

        assert(Colony::getWarehouseCapacity(col) == 200);

        auto result = TurnSystem::advanceTurn(state, gameData);
        assert(state.getColonies()[0].stock[tobaccoIdx] == 180);
        assert(state.getColonies()[0].stock[sugarIdx] == 200);
        bool foundSpoil = false;
        for (const auto& alert : result.alerts) {
            if (alert.kind == TurnAlertKind::WarehouseExceeded) {
                foundSpoil = true;
                assert(alert.placeholderNumber0 == 60);
            }
        }
        assert(foundSpoil);
    }

    // 3. Warehouse extension level 2 (capacity 300)
    {
        GameState state;
        state.setPlayerControl(0, Colonize::PlayerControl::Human);
        state.setDifficulty(Colonize::Difficulty::Discoverer);

        Colonize::ColonyData col{};
        std::snprintf(col.name, sizeof(col.name), "TestColony");
        col.nation = 0;
        col.population = 1;
        col.buildings.warehouse = 3; // Cumulative bitmask tier 2
        int tobaccoIdx = static_cast<int>(Colonize::CargoType::Tobacco);
        int fursIdx = static_cast<int>(Colonize::CargoType::Furs);
        col.stock[tobaccoIdx] = 250; // Safe below 300
        col.stock[fursIdx] = 340;    // Over 300 -> spoils to 300 (40 excess)
        state.addColony(col);

        assert(Colony::getWarehouseCapacity(col) == 300);

        auto result = TurnSystem::advanceTurn(state, gameData);
        assert(state.getColonies()[0].stock[tobaccoIdx] == 250);
        assert(state.getColonies()[0].stock[fursIdx] == 300);
        bool foundSpoil = false;
        for (const auto& alert : result.alerts) {
            if (alert.kind == TurnAlertKind::WarehouseExceeded) {
                foundSpoil = true;
                assert(alert.placeholderNumber0 == 40);
                assert(alert.dialogName == "SPOIL3");
            }
        }
        assert(foundSpoil);
    }

    std::cout << "[PASS] test_warehouse_capacities_and_spoilage" << std::endl;
}

static void test_population_growth_and_gate_unit_selection() {
    std::cout << "Testing natural population growth and gate unit selection..." << std::endl;
    Colonize::GameData gameData = loadGameData();
    GameState state;

    Colonize::ColonyData col{};
    std::snprintf(col.name, sizeof(col.name), "Plymouth");
    col.nation = 0; // Human English
    col.x = 15;
    col.y = 18;
    col.population = 2;
    col.occupation[0] = 19;
    col.profession[0] = 19;
    col.occupation[1] = 19;
    col.profession[1] = 19;

    const int foodIdx = static_cast<int>(Colonize::CargoType::Food);
    col.stock[foodIdx] = 205; // Eligible for growth

    state.addColony(col);

    auto result = TurnSystem::advanceTurn(state, gameData);

    // Verify food consumed by 200
    const auto& updatedCol = state.getColonies()[0];
    assert(updatedCol.stock[foodIdx] < 200);

    // Verify unit created on map at colony coordinate
    assert(!state.getUnits().empty());
    int createdUnitIdx = -1;
    for (size_t i = 0; i < state.getUnits().size(); ++i) {
        const auto& u = state.getUnits()[i];
        if (u.x == updatedCol.x && u.y == updatedCol.y && u.owner == updatedCol.nation &&
            u.type == static_cast<uint8_t>(Colonize::UnitType::Colonist)) {
            createdUnitIdx = static_cast<int>(i);
            break;
        }
    }
    assert(createdUnitIdx >= 0);

    // Verify TurnAlert
    bool foundAlert = false;
    int alertTargetUnit = -1;
    for (const auto& alert : result.alerts) {
        if (alert.kind == TurnAlertKind::NewColonistBorn) {
            foundAlert = true;
            assert(alert.dialogName == "NEWCOLONIST");
            assert(alert.placeholderString0 == "Plymouth");
            assert(alert.targetUnitIndex == createdUnitIdx);
            alertTargetUnit = alert.targetUnitIndex;
        }
    }
    assert(foundAlert);

    // Verify ColonyScreen opens with new unit selected at gate
    ColonyScreen colonyScreen(&state, 0, -1, nullptr, alertTargetUnit);
    colonyScreen.onEnter();

    assert(colonyScreen.getActiveUnitType() == ColonyScreen::ActiveUnitType::MilitaryUnit);
    assert(colonyScreen.getFocusTarget() == ColonyScreen::FocusTarget::SettlementSentry);

    auto gateUnits = colonyScreen.getGateUnits(updatedCol);
    assert(!gateUnits.empty());
    bool foundInGate = false;
    for (const auto& gu : gateUnits) {
        if (gu.globalUnitIndex == alertTargetUnit) {
            foundInGate = true;
            assert(colonyScreen.getSelectedMilitaryUnitIndex() == gu.index);
            break;
        }
    }
    assert(foundInGate);

    // Assigning the unit from the gate into the colony increases colony population
    assert(Colony::canAddUnitToColony(state.getColonies()[0], alertTargetUnit, state));
    int citizenIdx = Colony::addUnitToColony(state.getColonies()[0], state, alertTargetUnit);
    assert(citizenIdx == 2);
    assert(state.getColonies()[0].population == 3);

    std::cout << "[PASS] test_population_growth_and_gate_unit_selection" << std::endl;
}

int main() {
    std::cout << "========================================" << std::endl;
    std::cout << "Running Epic 9 Turn Lifecycle & Event Tests" << std::endl;
    std::cout << "========================================" << std::endl;

    test_calendar_engine_progression();
    test_has_movable_units();
    test_turn_alerts_and_colony_lifecycle();
    test_woodcut_event_engine();
    test_pioneer_turn_terrain_modifications();
    test_pioneer_clearing_and_plowing_restrictions();
    test_gamescreen_keyboard_e_and_auto_end_turn();
    test_need_tools_and_already_have_alerts();
    test_warehouse_capacities_and_spoilage();
    test_population_growth_and_gate_unit_selection();

    std::cout << "========================================" << std::endl;
    std::cout << "All Epic 9 Turn Lifecycle Tests Passed!" << std::endl;
    std::cout << "========================================" << std::endl;
    return 0;
}
