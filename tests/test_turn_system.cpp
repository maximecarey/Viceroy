#include "SaveGameLoader.h"
#include "colonize/GameData.h"
#include "colonize/MadsPack.h"
#include "colonize/SpriteIndex.h"
#include "colonize/SpriteSheet.h"
#include "game/ClientConfig.h"
#include "game/FogOfWarSystem.h"
#include "game/GameState.h"
#include "game/MovementSystem.h"
#include "game/TurnSystem.h"
#include "game/UnitActionSystem.h"
#include "game/ai/AITurnManager.h"
#include "models/Colony.h"
#include "rendering/DialogRenderer.h"
#include "screens/ColonyScreen.h"
#include "screens/ColonizopediaScreen.h"
#include "screens/EuropeScreen.h"
#include "screens/GameScreen.h"
#include "screens/MainMenuScreen.h"
#include "screens/OpeningCinematicScreen.h"
#include "screens/ClosingCelebrationScreen.h"
#include "screens/ScoreScreen.h"
#include "screens/WoodcutScreen.h"
#include "game/CongressSystem.h"
#include "TestFixturePaths.h"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>

using namespace Viceroy;

static Colonize::GameData loadGameData() {
  Colonize::GameData gameData;
  std::filesystem::path assets = ViceroyTest::getAssetsDir();
  bool ok = gameData.load(assets.string());
  assert(ok && "Failed to load game data");
  return gameData;
}

static void setSingleHumanPlayer(GameState &state, int humanNation) {
  for (int i = 0; i < 4; ++i) {
    state.setPlayerControl(i, Colonize::PlayerControl::AI);
  }
  state.setPlayerControl(humanNation, Colonize::PlayerControl::Human);
}

void test_calendar_engine_progression() {
  std::cout << "Testing Calendar Engine Progression (Story 9.1)..."
            << std::endl;
  GameState state;
  auto &header = state.getHeader();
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
  unit.type = 1;  // Soldier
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
  std::cout << "Testing Turn Alerts and Colony Lifecycle (Story 9.2)..."
            << std::endl;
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
  col.hammers = 70;             // Cost is 64

  // Food growth scenario (stock = 200)
  const int foodIdx = static_cast<int>(Colonize::CargoType::Food);
  col.stock[foodIdx] = 200;

  // Spoilage scenario (tobacco stock = 150, warehouse capacity = 100)
  const int tobaccoIdx = static_cast<int>(Colonize::CargoType::Tobacco);
  col.stock[tobaccoIdx] = 150;

  state.addColony(col);

  auto result = TurnSystem::advanceTurn(state, gameData);

  // Building should be completed
  const auto &updatedCol = state.getColonies()[0];
  assert(updatedCol.buildings.stockade == 1);
  assert(updatedCol.buildingInProduction == 255);
  assert(updatedCol.hammers == 0);

  // Colonist should be born (spawned at colony tile, food stock reduced by 200)
  assert(updatedCol.population == 3);
  assert(updatedCol.stock[foodIdx] >= 0);
  assert(!state.getUnits().empty());
  const auto &bornColonist = state.getUnits().back();
  assert(bornColonist.type ==
         static_cast<uint8_t>(Colonize::UnitType::Colonist));
  assert(bornColonist.x == updatedCol.x && bornColonist.y == updatedCol.y);
  assert(bornColonist.owner == updatedCol.nation);

  // Spoilage should have capped tobacco at 100
  assert(updatedCol.stock[tobaccoIdx] == 100);

  // Alerts queue should contain BuildingCompleted, NewColonistBorn, and
  // WarehouseExceeded
  bool foundBuilt = false;
  bool foundNewColonist = false;
  bool foundSpoil = false;

  for (const auto &alert : result.alerts) {
    if (alert.kind == TurnAlertKind::BuildingCompleted) {
      foundBuilt = true;
      assert(alert.dialogName == "BUILT");
      assert(alert.placeholderString0 == "Jamestown");
    }
    if (alert.kind == TurnAlertKind::NewColonistBorn) {
      foundNewColonist = true;
      assert(alert.dialogName == "NEWCOLONIST");
      assert(alert.placeholderString0 == "Jamestown");
      assert(alert.targetUnitIndex ==
             static_cast<int>(state.getUnits().size()) - 1);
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
  assert(WoodcutScreen::getWoodcutSpritePath(
             WoodcutEvent::DiscoveryOfNewWorld) == "WDCUT01.SS");
  assert(WoodcutScreen::getWoodcutSpritePath(WoodcutEvent::BuildingAColony) ==
         "WDCUT02.SS");
  assert(WoodcutScreen::getWoodcutSpritePath(WoodcutEvent::MeetingTheNatives) ==
         "WDCUT03.SS");
  assert(WoodcutScreen::getWoodcutSpritePath(WoodcutEvent::PacificOcean) ==
         "WDCUT06.SS");
  assert(WoodcutScreen::getWoodcutSpritePath(WoodcutEvent::FountainOfYouth) ==
         "WDCUT08.SS");
  assert(WoodcutScreen::getWoodcutSpritePath(
             WoodcutEvent::MeetingFellowEuropeans) == "WDCUT10.SS");
  assert(WoodcutScreen::getWoodcutSpritePath(WoodcutEvent::ColonyBurning) ==
         "WDCUT11.SS");
  assert(WoodcutScreen::getWoodcutSpritePath(WoodcutEvent::ColonyDestroyed) ==
         "WDCUT12.SS");
  assert(WoodcutScreen::getWoodcutSpritePath(WoodcutEvent::IndianRaid) ==
         "WDCUT13.SS");

  // Woodcut screen overlay validation
  {
    WoodcutScreen screen(WoodcutEvent::PacificOcean);
    assert(screen.isOverlay());

    Colonize::MadsPack pack(ViceroyTest::getAssetPath("WOODFRAM.SS").c_str());
    Colonize::SpriteSheet ss(pack);
    assert(ss.getSpriteCount() > 0);
    assert(ss.getSprite(0).getWidth() == 274);
    assert(ss.getSprite(0).getHeight() == 170);

    Colonize::MadsPack wcPack(ViceroyTest::getAssetPath("WDCUT07.SS").c_str());
    Colonize::SpriteSheet wcSS(wcPack);
    assert(wcSS.getSpriteCount() > 0);
    assert(wcSS.getSprite(0).getWidth() == 192);
    assert(wcSS.getSprite(0).getHeight() == 115);

    Colonize::MadsPack npPack(ViceroyTest::getAssetPath("NAMEPLAT.SS").c_str());
    Colonize::SpriteSheet npSS(npPack);
    std::cout << "NAMEPLAT sprites: " << npSS.getSpriteCount() << std::endl;
    for (size_t s = 0; s < npSS.getSpriteCount(); ++s) {
      const auto &sp = npSS.getSprite(s);
      std::cout << "NAMEPLAT Sprite " << s << ": " << sp.getWidth() << "x"
                << sp.getHeight() << " anchor=(" << sp.getAnchorX() << ","
                << sp.getAnchorY() << ")" << std::endl;
      const auto &px = sp.getPixels();
      int c255 = 0, c0 = 0;
      for (auto p : px) {
        if (p == 255)
          c255++;
        if (p == 0)
          c0++;
      }
      std::cout << "  Sprite " << s << " pixels: 255=" << c255 << " 0=" << c0
                << " total=" << px.size() << std::endl;
    }

    auto fontMgr = std::make_shared<Viceroy::FontManager>();
    fontMgr->setAssetsPath(ViceroyTest::getAssetsDirString());
    fontMgr->loadDefaultPalette();
    fontMgr->loadStandardFonts();
    auto fontNP = fontMgr->getFont(FontType::NoPalette);
    assert(fontNP != nullptr);
    Colonize::TextRenderOptions opts;
    auto t1 = fontNP->renderText("MEETING FELLOW EUROPEANS", opts);
    auto t2 = fontNP->renderText("DISCOVERY OF THE PACIFIC OCEAN", opts);
    std::cout << "FONT-NP maxHeight=" << (int)fontNP->getMaxHeight()
              << " text width('MEETING FELLOW EUROPEANS')=" << t1.width
              << " height=" << t1.height
              << " text width('DISCOVERY OF THE PACIFIC OCEAN')=" << t2.width
              << " height=" << t2.height << std::endl;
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
  waterTile.full = Colonize::TerrainFeature::Sea | 0x01; // Ocean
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

  // Pacific Ocean must happen strictly once (subsequent calls never re-trigger)
  assert(!TurnSystem::checkMapExploreMilestones(state, 5, 10, false, 0).has_value());

  // Verify Pacific Ocean regression invariants on an isolated state:
  // 1) All-water row eastern Atlantic tile must NEVER trigger Pacific
  // 2) Layer 1 0x20 Pacific markers are authoritative when present
  // 3) AI / non-human actingNation must NEVER trigger Pacific
  // 4) Human land unit adjacent to a Pacific tile triggers immediately (once only)
  // 5) TurnSystem::advanceTurn() must NEVER emit PacificOcean during end-of-turn / AI phase
  {
    GameState pacState;
    pacState.getHeader().mapSizeX = 58;
    pacState.getHeader().mapSizeY = 72;
    pacState.getMapData().resize(58, 72);
    pacState.setPlayerControl(0, Colonize::PlayerControl::Human);
    pacState.setPlayerControl(1, Colonize::PlayerControl::AI);
    pacState.getHeader().humanNation = 0;

    Colonize::MapTile landTile{};
    landTile.full = 0x00; // Tundra/land
    Colonize::MapTile oceanTile{};
    oceanTile.full = static_cast<uint8_t>(Colonize::TerrainFeature::Sea | 0x01);
    for (int y = 0; y < 72; ++y) {
      for (int x = 0; x < 58; ++x) {
        pacState.setTile(0, x, y, landTile);
      }
    }
    // Make row 12 completely water (e.g. open ocean / strait)
    for (int x = 0; x < 58; ++x) {
      pacState.setTile(0, x, 12, oceanTile);
    }
    // Eastern Atlantic half of an all-water row is NOT Pacific
    assert(!TurnSystem::isPacificOceanTile(pacState, 55, 12));
    assert(!TurnSystem::isPacificOceanTile(pacState, 30, 12));
    assert(!TurnSystem::checkMapExploreMilestones(pacState, 55, 12, true, 0).has_value());
    assert(pacState.getHeader().events.discoveryOfThePacificOcean == 0);

    // Reveal the eastern Atlantic tile on row 12 and verify advanceTurn never emits PacificOcean
    FogOfWarSystem::revealTile(pacState, 0, 55, 12);
    auto turnRes = TurnSystem::advanceTurn(pacState, gameData);
    for (auto wc : turnRes.woodcutEvents) {
      assert(wc != WoodcutEvent::PacificOcean);
    }
    assert(pacState.getHeader().events.discoveryOfThePacificOcean == 0);

    // Now tag authentic Layer 1 0x20 Pacific markers on row 20 west coast (x = 0..4)
    for (int x = 0; x <= 4; ++x) {
      pacState.setTile(0, x, 20, oceanTile);
      Colonize::MapTile l1{};
      l1.full = 0x20;
      pacState.setTile(1, x, 20, l1);
    }
    // With 0x20 markers present on the map, unmarked water tiles are NOT Pacific
    assert(TurnSystem::isPacificOceanTile(pacState, 4, 20));
    assert(!TurnSystem::isPacificOceanTile(pacState, 4, 12));

    // AI nation (actingNation = 1) moving onto or adjacent to Pacific must NOT trigger
    assert(!TurnSystem::checkMapExploreMilestones(pacState, 4, 20, true, 1).has_value());
    assert(!TurnSystem::checkMapExploreMilestones(pacState, 5, 20, false, 1).has_value());
    assert(pacState.getHeader().events.discoveryOfThePacificOcean == 0);

    // Human land unit walking onto west-coast land tile (5, 20) adjacent to Pacific (4, 20)
    // triggers PacificOcean immediately and sets discoveryOfThePacificOcean = 1
    auto landDiscover = TurnSystem::checkMapExploreMilestones(pacState, 5, 20, false, 0);
    assert(landDiscover.has_value() && *landDiscover == WoodcutEvent::PacificOcean);
    assert(pacState.getHeader().events.discoveryOfThePacificOcean == 1);

    // Second discovery attempt must NOT trigger again
    assert(!TurnSystem::checkMapExploreMilestones(pacState, 4, 20, true, 0).has_value());
  }

  // Milestone: Meeting Natives (ground units on land only, never ships)
  assert(state.getHeader().events.meetingTheNatives == 0);
  Colonize::UnitData nativeUnit{};
  nativeUnit.type = 19; // Brave
  nativeUnit.owner = 6; // Arawak (normalized 2 -> MeetingTheNatives)
  nativeUnit.x = 20;
  nativeUnit.y = 20;
  state.addUnit(nativeUnit);

  Colonize::UnitData aztecBrave{};
  aztecBrave.type = 19; // Brave
  aztecBrave.owner = 5; // Aztec (normalized 1 -> TheAztecEmpire)
  aztecBrave.x = 20;
  aztecBrave.y = 24;
  state.addUnit(aztecBrave);

  Colonize::TribeData regularVillage{};
  regularVillage.nation = 6; // Arawak (normalized 2)
  regularVillage.x = 25;
  regularVillage.y = 20;
  state.getTribes().push_back(regularVillage);

  Colonize::TribeData incaVillage{};
  incaVillage.nation = 4; // Inca (normalized 0)
  incaVillage.x = 28;
  incaVillage.y = 20;
  state.getTribes().push_back(incaVillage);

  // Set tile (21, 20), (26, 20), and (29, 20) as ocean adjacent to native brave & villages
  state.setTile(0, 21, 20, waterTile);
  state.setTile(0, 26, 20, waterTile);
  state.setTile(0, 29, 20, waterTile);

  // 1. Ship on water adjacent to native unit or village must NOT trigger native milestones
  assert(!TurnSystem::checkMapExploreMilestones(state, 21, 20, true).has_value());
  assert(!TurnSystem::checkMapExploreMilestones(state, 26, 20, true).has_value());
  assert(!TurnSystem::checkMapExploreMilestones(state, 29, 20, true).has_value());
  assert(state.getHeader().events.meetingTheNatives == 0);
  assert(state.getHeader().events.theIncaNation == 0);
  assert((state.getIndianRelations(2)->meeting[2].met & 0x20) == 0);

  // Restore (21, 20), (26, 20), and (21, 24) to land tiles
  Colonize::MapTile landTile{};
  landTile.full = 0; // Tundra
  state.setTile(0, 21, 20, landTile);
  state.setTile(0, 26, 20, landTile);
  state.setTile(0, 21, 24, landTile);

  // 2. Naval unit even on a coastal land tile (docked in colony) must NOT trigger native meeting
  assert(!TurnSystem::checkMapExploreMilestones(state, 21, 20, true).has_value());
  assert(!TurnSystem::checkMapExploreMilestones(state, 26, 20, true).has_value());
  assert(state.getHeader().events.meetingTheNatives == 0);

  // 3. Ground unit on land adjacent to non-empire native village triggers MeetingTheNatives
  auto optVillageWc = TurnSystem::checkMapExploreMilestones(state, 26, 20, false);
  assert(optVillageWc.has_value());
  assert(*optVillageWc == WoodcutEvent::MeetingTheNatives);
  assert(state.getHeader().events.meetingTheNatives == 1);
  assert((state.getIndianRelations(2)->meeting[2].met & 0x20) != 0);

  // Also verify ground unit adjacent to Arawak brave triggers MeetingTheNatives when flag is reset
  state.getHeader().events.meetingTheNatives = 0;
  auto optNativeWc = TurnSystem::checkMapExploreMilestones(state, 21, 20, false);
  assert(optNativeWc.has_value());
  assert(*optNativeWc == WoodcutEvent::MeetingTheNatives);
  assert(state.getHeader().events.meetingTheNatives == 1);

  // Aztec brave on land triggers TheAztecEmpire (not MeetingTheNatives) and marks Aztec met flag
  auto optAztecWc = TurnSystem::checkMapExploreMilestones(state, 21, 24, false);
  assert(optAztecWc.has_value());
  assert(*optAztecWc == WoodcutEvent::TheAztecEmpire);
  assert(state.getHeader().events.theAztecEmpire == 1);
  assert((state.getIndianRelations(1)->meeting[2].met & 0x20) != 0);

  // Milestone: Meeting Fellow Europeans (ships CAN still trigger European first meeting)
  assert(state.getHeader().events.meetingFellowEuropeans == 0);
  Colonize::UnitData frenchUnit{};
  frenchUnit.type = 1;  // Soldier
  frenchUnit.owner = 1; // France
  frenchUnit.x = 30;
  frenchUnit.y = 30;
  state.addUnit(frenchUnit);

  auto optEuroWc = TurnSystem::checkMapExploreMilestones(state, 29, 30, true);
  assert(optEuroWc.has_value());
  assert(*optEuroWc == WoodcutEvent::MeetingFellowEuropeans);
  assert(state.getHeader().events.meetingFellowEuropeans == 1);

  std::cout << "[PASS] test_woodcut_event_engine" << std::endl;
}

void test_pioneer_turn_terrain_modifications() {
  std::cout << "Testing Pioneer Terrain Modifications on Turn Advance..."
            << std::endl;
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
  roadPioneer.profession = static_cast<uint8_t>(
      Colonize::Profession::HardyPioneer); // Hardy Pioneer (2 turns/turn)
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
  plowPioneer.profession = static_cast<uint8_t>(
      Colonize::Profession::FreeColonist); // Regular pioneer (1 turn/turn)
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
  clearPioneer.profession =
      static_cast<uint8_t>(Colonize::Profession::FreeColonist);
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
  assert(state.getUnit(roadPioneerIdx)->type ==
         static_cast<uint8_t>(Colonize::UnitType::Colonist));

  // Verify 2: Plow completed on (12, 10) in Layer 1
  auto t1Plow = state.getTile(1, 12, 10);
  assert((t1Plow.full & 0x20) != 0); // Plow bit set
  assert(state.getUnit(plowPioneerIdx)->order == UnitActionSystem::kOrderNone);
  assert(state.getUnit(plowPioneerIdx)->type ==
         static_cast<uint8_t>(Colonize::UnitType::Colonist));

  // Verify 3: Forest cleared on (10, 11) in Layer 0
  auto t0Forest = state.getTile(0, 10, 11);
  assert(t0Forest.forest == 0); // Forest removed!
  assert(state.getUnit(clearPioneerIdx)->order == UnitActionSystem::kOrderNone);
  assert(state.getUnit(clearPioneerIdx)->type ==
         static_cast<uint8_t>(Colonize::UnitType::Colonist));

  // Verify 4: 20 Lumber delivered to Boston warehouse
  const auto &updatedCol = state.getColonies()[0];
  const int lumberIdx = static_cast<int>(Colonize::CargoType::Lumber);
  assert(updatedCol.stock[lumberIdx] == 20);

  // Verify 5: CLEARCUT alert was triggered
  bool foundClearcut = false;
  for (const auto &a : result.alerts) {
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
  std::cout << "Testing GameScreen 'e' shortcut and auto end-turn..."
            << std::endl;
  auto state = std::make_unique<GameState>();
  setSingleHumanPlayer(*state, 0);
  auto &header = state->getHeader();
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

  // Sentry active unit: triggers focusNextMovableUnit, which sees no movable
  // units left and automatically ends turn!
  SDL_Event eventS{};
  eventS.type = SDL_KEYDOWN;
  eventS.key.keysym.sym = SDLK_s;
  gameScreen.handleEvent(eventS);
  assert(gameScreen.getGameState()->getYear() == 1495);

  // In the new turn, since unit is already sentried at turn start,
  // GameScreen pauses at End of Turn instead of looping automatically!
  assert(gameScreen.isAwaitingEndOfTurn() == true);
  assert(gameScreen.getSidePanel().isAwaitingEndOfTurn() == true);

  // Sending a neutral event must NOT advance the turn in an infinite loop!
  SDL_Event eventH{};
  eventH.type = SDL_KEYDOWN;
  eventH.key.keysym.sym = SDLK_h;
  gameScreen.handleEvent(eventH);
  gameScreen.update(0.016f);
  assert(gameScreen.getGameState()->getYear() == 1495);

  // Pressing Space while awaiting End of Turn advances to the next turn
  SDL_Event eventSpace{};
  eventSpace.type = SDL_KEYDOWN;
  eventSpace.key.keysym.sym = SDLK_SPACE;
  gameScreen.handleEvent(eventSpace);
  assert(gameScreen.getGameState()->getYear() == 1496);

  std::cout << "[PASS] test_gamescreen_keyboard_e_and_auto_end_turn"
            << std::endl;
}

static void test_pioneer_clearing_and_plowing_restrictions() {
  std::cout << "Testing Pioneer Clearing and Plowing Restrictions..."
            << std::endl;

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
  t0Water.forest = 1;
  t0Water.tile = 1; // Ocean (0x19)
  state.setTile(0, 10, 13, t0Water);

  // 1. canClearForest: only forested tiles
  assert(UnitActionSystem::canClearForest(state, 10, 11) == true);
  assert(UnitActionSystem::canClearForest(state, 10, 10) ==
         false); // Plain tile cannot be cleared
  assert(UnitActionSystem::canClearForest(state, 10, 12) ==
         false); // Mountain tile cannot be cleared
  assert(UnitActionSystem::canClearForest(state, 10, 0) ==
         false); // Arctic tile cannot be cleared
  assert(UnitActionSystem::canClearForest(state, 10, 13) ==
         false); // Water tile cannot be cleared
  assert(UnitActionSystem::canClearForest(state, -1, 10) ==
         false); // Out of bounds

  // 2. canPlowField: cannot be done on arctic, mountain, water, forested, or
  // already plowed
  assert(UnitActionSystem::canPlowField(state, 10, 10) ==
         true); // Plain land tile can be plowed
  assert(UnitActionSystem::canPlowField(state, 10, 0) ==
         false); // Arctic cannot be plowed
  assert(UnitActionSystem::canPlowField(state, 10, 71) ==
         false); // Arctic row 71 cannot be plowed
  assert(UnitActionSystem::canPlowField(state, 10, 12) ==
         false); // Mountain cannot be plowed
  assert(UnitActionSystem::canPlowField(state, 10, 11) ==
         false); // Forest cannot be plowed directly
  assert(UnitActionSystem::canPlowField(state, 10, 13) ==
         false); // Water cannot be plowed

  // Already plowed tile cannot be plowed again
  Colonize::MapTile t1Plowed{};
  t1Plowed.full = 0x20; // Plow bit
  state.setTile(1, 10, 10, t1Plowed);
  assert(UnitActionSystem::canPlowField(state, 10, 10) == false);
  state.setTile(1, 10, 10, Colonize::MapTile{}); // Reset layer 1

  // 3. setUnitOrder validation with kOrderClearPlow
  Colonize::UnitData pForest{};
  pForest.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
  pForest.x = 10;
  pForest.y = 11;
  int idxForest = state.addUnit(pForest);
  assert(UnitActionSystem::setUnitOrder(
             state, idxForest, UnitActionSystem::kOrderClearPlow) == true);

  Colonize::UnitData pPlain{};
  pPlain.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
  pPlain.x = 10;
  pPlain.y = 10;
  int idxPlain = state.addUnit(pPlain);
  assert(UnitActionSystem::setUnitOrder(
             state, idxPlain, UnitActionSystem::kOrderClearPlow) == true);

  Colonize::UnitData pMtn{};
  pMtn.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
  pMtn.x = 10;
  pMtn.y = 12;
  int idxMtn = state.addUnit(pMtn);
  assert(UnitActionSystem::setUnitOrder(
             state, idxMtn, UnitActionSystem::kOrderClearPlow) == false);

  Colonize::UnitData pArc{};
  pArc.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
  pArc.x = 10;
  pArc.y = 0;
  int idxArc = state.addUnit(pArc);
  assert(UnitActionSystem::setUnitOrder(
             state, idxArc, UnitActionSystem::kOrderClearPlow) == false);

  std::cout << "[PASS] test_pioneer_clearing_and_plowing_restrictions"
            << std::endl;
}

void test_need_tools_and_already_have_alerts() {
  std::cout << "Testing NEEDTOOLS, NEEDTOOLS0 and ALREADYHAVE alerts..."
            << std::endl;
  auto gameData = loadGameData();

  // 1. Test NEEDTOOLS (some tools available, but not enough)
  {
    GameState state;
    setSingleHumanPlayer(state, 0);
    Colonize::ColonyData col{};
    std::strncpy(col.name, "Recife", sizeof(col.name) - 1);
    col.x = 10;
    col.y = 10;
    col.nation = 0;
    col.population = 1;
    col.buildingInProduction = 1; // Fort: 120 hammers, 100 tools
    col.hammers = 120;            // Ready!
    const int toolsIdx = static_cast<int>(Colonize::CargoType::Tools);
    col.stock[toolsIdx] = 40; // 40 tools available (missing 60)
    state.addColony(col);

    TurnExecutionResult result = TurnSystem::advanceTurn(state, gameData);
    bool foundNeedTools = false;
    for (const auto &alert : result.alerts) {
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
    col.x = 10;
    col.y = 10;
    col.nation = 0;
    col.population = 1;
    col.buildingInProduction = 1; // Fort: 120 hammers, 100 tools
    col.hammers = 120;            // Ready!
    const int toolsIdx = static_cast<int>(Colonize::CargoType::Tools);
    col.stock[toolsIdx] = 0; // 0 tools
    state.addColony(col);

    TurnExecutionResult result = TurnSystem::advanceTurn(state, gameData);
    bool foundNeedTools0 = false;
    for (const auto &alert : result.alerts) {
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
    col.x = 10;
    col.y = 10;
    col.nation = 0;
    col.population = 1;
    col.buildings.stockade = 1;   // Colony already has Stockade
    col.buildingInProduction = 0; // Set to produce Stockade (tier 1)
    col.hammers = 64;             // Ready
    state.addColony(col);

    TurnExecutionResult result = TurnSystem::advanceTurn(state, gameData);
    bool foundAlreadyHave = false;
    for (const auto &alert : result.alerts) {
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
  std::cout
      << "--- Testing Warehouse Capacities (100 / 200 / 300) & Spoilage ---"
      << std::endl;
  Colonize::GameData gameData;
  assert(gameData.load(ViceroyTest::getAssetsDirString()));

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
    for (const auto &alert : result.alerts) {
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
    for (const auto &alert : result.alerts) {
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
    for (const auto &alert : result.alerts) {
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
  std::cout << "Testing natural population growth and gate unit selection..."
            << std::endl;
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
  const auto &updatedCol = state.getColonies()[0];
  assert(updatedCol.stock[foodIdx] < 200);

  // Verify unit created on map at colony coordinate
  assert(!state.getUnits().empty());
  int createdUnitIdx = -1;
  for (size_t i = 0; i < state.getUnits().size(); ++i) {
    const auto &u = state.getUnits()[i];
    if (u.x == updatedCol.x && u.y == updatedCol.y &&
        u.owner == updatedCol.nation &&
        u.type == static_cast<uint8_t>(Colonize::UnitType::Colonist)) {
      createdUnitIdx = static_cast<int>(i);
      break;
    }
  }
  assert(createdUnitIdx >= 0);

  // Verify TurnAlert
  bool foundAlert = false;
  int alertTargetUnit = -1;
  for (const auto &alert : result.alerts) {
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

  assert(colonyScreen.getActiveUnitType() ==
         ColonyScreen::ActiveUnitType::MilitaryUnit);
  assert(colonyScreen.getFocusTarget() ==
         ColonyScreen::FocusTarget::SettlementSentry);

  auto gateUnits = colonyScreen.getGateUnits(updatedCol);
  assert(!gateUnits.empty());
  bool foundInGate = false;
  for (const auto &gu : gateUnits) {
    if (gu.globalUnitIndex == alertTargetUnit) {
      foundInGate = true;
      assert(colonyScreen.getSelectedMilitaryUnitIndex() == gu.index);
      break;
    }
  }
  assert(foundInGate);

  // Assigning the unit from the gate into the colony increases colony
  // population
  assert(Colony::canAddUnitToColony(state.getColonies()[0], alertTargetUnit,
                                    state));
  int citizenIdx =
      Colony::addUnitToColony(state.getColonies()[0], state, alertTargetUnit);
  assert(citizenIdx == 2);
  assert(state.getColonies()[0].population == 3);

  std::cout << "[PASS] test_population_growth_and_gate_unit_selection"
            << std::endl;
}

static void test_transatlantic_voyage_and_immigration() {
  std::cout << "Testing Transatlantic Voyage Progression & Immigration..."
            << std::endl;

  Colonize::GameData gameData;
  assert(gameData.load(ViceroyTest::getAssetsDirString()));

  auto statePtr = GameState::createNewGame(Colonize::Difficulty::Discoverer,
                                           Colonize::Nation::English, "Tester");
  auto &state = *statePtr;

  // 1. Create a Caravel at Sea Lane (55, 20)
  Colonize::UnitData ship{};
  ship.owner = 0; // English
  ship.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
  ship.x = 55;
  ship.y = 20;
  state.addUnit(ship);
  int shipIdx = static_cast<int>(state.getUnits().size()) - 1;

  // Send ship to Europe
  MovementSystem::sendShipToEurope(state, gameData, shipIdx);
  auto *u = state.getUnit(shipIdx);
  assert(u->isInEuropeOrTransit());
  assert(u->getEuropeTransitState() ==
         Colonize::EuropeTransitState::BoundForEurope);
  assert(u->getTransitTurns() == 2);
  assert(u->x == 244); // 228 + 4 * 4 + 0

  // Turn 1: Advance turn -> ExpectedSoonInEurope (1 turn remaining)
  TurnSystem::advanceTurn(state, gameData);
  u = state.getUnit(shipIdx);
  assert(u->getEuropeTransitState() ==
         Colonize::EuropeTransitState::ExpectedSoonInEurope);
  assert(u->getTransitTurns() == 1);
  assert(u->x == 240); // 228 + 4 * 3 + 0

  // Turn 2: Advance turn -> arrives in Europe harbor basin!
  auto res2 = TurnSystem::advanceTurn(state, gameData);
  u = state.getUnit(shipIdx);
  assert(u->getEuropeTransitState() == Colonize::EuropeTransitState::InPort);
  assert(u->getTransitTurns() == 0);
  assert(u->x == 236); // 228 + 4 * 2 + 0
  {
    bool hasArrivalAlert = false;
    for (const auto &a : res2.alerts) {
      if (a.kind == Viceroy::TurnAlertKind::ShipArrivedEurope &&
          a.targetUnitIndex == shipIdx) {
        hasArrivalAlert = true;
      }
    }
    assert(hasArrivalAlert);
  }

  // Reversing voyage test:
  // Dispatch ship to America
  MovementSystem::sendShipToAmerica(state, gameData, shipIdx, 54, 25);
  u = state.getUnit(shipIdx);
  assert(u->getEuropeTransitState() ==
         Colonize::EuropeTransitState::BoundForAmerica);
  assert(u->getTransitTurns() == 2);
  assert(u->x == 232); // 228 + 4 * 1 + 0

  // Reverse mid-voyage
  MovementSystem::reverseShipVoyage(state, gameData, shipIdx);
  u = state.getUnit(shipIdx);
  assert(u->getEuropeTransitState() ==
         Colonize::EuropeTransitState::BoundForEurope);

  // Turn it back to America
  MovementSystem::reverseShipVoyage(state, gameData, shipIdx);
  u = state.getUnit(shipIdx);
  assert(u->getEuropeTransitState() ==
         Colonize::EuropeTransitState::BoundForAmerica);

  // Turn 3: Advance turn -> Expected Soon in America
  TurnSystem::advanceTurn(state, gameData);
  u = state.getUnit(shipIdx);
  assert(u->getEuropeTransitState() ==
         Colonize::EuropeTransitState::ExpectedSoonInAmerica);
  assert(u->getTransitTurns() == 1);
  assert(u->x == 228); // 228 + 4 * 0 + 0

  // Turn 4: Advance turn -> Re-enters America map at (54, 25)
  TurnSystem::advanceTurn(state, gameData);
  u = state.getUnit(shipIdx);
  assert(!u->isInEuropeOrTransit());
  assert(u->x == 54 && u->y == 25);

  // 2. Immigration milestone test (authentic DOS crossesNeeded + base +2/turn + @UNREST):
  {
    auto immStatePtr = GameState::createNewGame(Colonize::Difficulty::Discoverer,
                                                Colonize::Nation::English, "Tester");
    auto &immState = *immStatePtr;
    int baseCrosses = 0;
    const int needed = TurnSystem::calculateCrossesNeeded(
        immState, Colonize::Nation::English, &baseCrosses);
    assert(baseCrosses == 2);
    assert(needed == 5); // 0 pop + 0 units -> (8 * 2) / 3 = 5

    immState.setCrosses(Colonize::Nation::English,
                        static_cast<uint16_t>(needed - baseCrosses));
    assert(immState.getRecruitCount(Colonize::Nation::English) == 0);
    const size_t unitsBefore = immState.getUnits().size();

    auto immRes = TurnSystem::advanceTurn(immState, gameData);
    assert(immState.getCrosses(Colonize::Nation::English) == 0);
    assert(immState.getRecruitCount(Colonize::Nation::English) == 1);
    assert(immState.getUnits().size() == unitsBefore + 1);

    const auto &immigrant = immState.getUnits().back();
    assert(immigrant.owner == 0);
    assert(immigrant.getEuropeTransitState() ==
           Colonize::EuropeTransitState::Docks);
    assert(immigrant.order == UnitActionSystem::kOrderSentry);
    assert(immigrant.x == 236); // 228 + 4 * 2 + 0

    bool hasUnrestAlert = false;
    for (const auto &a : immRes.alerts) {
      if (a.kind == Viceroy::TurnAlertKind::NewImmigrant &&
          a.dialogName == "UNREST") {
        hasUnrestAlert = true;
        assert(a.placeholderString0 == "London");
        assert(!a.placeholderString1.empty());
        assert(a.extraString0 == "England");
      }
    }
    assert(hasUnrestAlert);
  }

  std::cout << "[PASS] test_transatlantic_voyage_and_immigration" << std::endl;
}

static void test_europe_screen_trading_and_pricing() {
  auto statePtr = GameState::createNewGame(Colonize::Difficulty::Discoverer,
                                           Colonize::Nation::English, "Tester");
  auto &state = *statePtr;
  state.setGold(Colonize::Nation::English, 1000);
  state.setTaxRate(Colonize::Nation::English, 10); // 10% tax

  // Create a Caravel in European port
  Colonize::UnitData caravel{};
  caravel.owner = 0; // English
  caravel.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
  caravel.setEuropeTransitState(Colonize::EuropeTransitState::InPort, 0);
  // Put 100 Silver (CargoType::Silver = 7) in Hold 0
  caravel.setCargoItem(0, static_cast<uint8_t>(Colonize::CargoType::Silver));
  caravel.cargoHold[0] = 100;
  caravel.holdsOccupied = 1;
  state.addUnit(caravel);
  int shipIdx = static_cast<int>(state.getUnits().size()) - 1;

  EuropeScreen screen(&state);
  screen.selectShip(shipIdx);

  int bidSilver = screen.getBidPrice(Colonize::CargoType::Silver);
  assert(bidSilver > 0);
  int gross = 100 * bidSilver;
  int tax = (gross * 10) / 100;
  int net = gross - tax;

  // 1. Sell 100 Silver
  bool ok = screen.sellCommodity(0, 100);
  assert(ok);
  auto *ship = state.getUnit(shipIdx);
  assert(ship->cargoHold[0] == 0);
  assert(state.getGold(Colonize::Nation::English) ==
         static_cast<uint32_t>(1000 + net));

  // 2. Buy 50 Muskets (CargoType::Muskets = 15)
  int askMuskets = screen.getAskPrice(Colonize::CargoType::Muskets);
  assert(askMuskets > 0);
  uint32_t goldBeforeBuy = state.getGold(Colonize::Nation::English);
  ok = screen.buyCommodity(static_cast<int>(Colonize::CargoType::Muskets), 50);
  assert(ok);
  assert(ship->cargoHold[0] == 50);
  assert(ship->getCargoItem(0) ==
         static_cast<uint8_t>(Colonize::CargoType::Muskets));
  assert(state.getGold(Colonize::Nation::English) ==
         goldBeforeBuy - static_cast<uint32_t>(50 * askMuskets));

  // 3. Boycott check
  state.setCargoBoycotted(Colonize::Nation::English, Colonize::CargoType::Rum,
                          true);
  assert(screen.isBoycotted(Colonize::CargoType::Rum));
  ok = screen.buyCommodity(static_cast<int>(Colonize::CargoType::Rum), 50);
  assert(!ok);

  // Continental Congress: Jakob Fugger lifts boycotts
  state.setFoundingFatherOwner(Colonize::FoundingFatherId::JakobFugger, 0);
  assert(!screen.isBoycotted(Colonize::CargoType::Rum));

  std::cout << "[PASS] test_europe_screen_trading_and_pricing" << std::endl;
}

static void test_royal_tax_hikes_and_boycotts() {
  Colonize::GameData gameData = loadGameData();
  auto statePtr = GameState::createNewGame(Colonize::Difficulty::Discoverer,
                                           Colonize::Nation::English, "Tester");
  auto &state = *statePtr;
  setSingleHumanPlayer(state, 0);

  // Thomas Paine: boosts colony Liberty Bell production by +(taxRate)%
  {
    auto tpState = GameState::createNewGame(Colonize::Difficulty::Discoverer,
                                            Colonize::Nation::English, "PaineTester");
    setSingleHumanPlayer(*tpState, 0);
    tpState->setTaxRate(Colonize::Nation::English, 50);
    tpState->setFoundingFatherOwner(Colonize::FoundingFatherId::ThomasPaine, 0);
    tpState->setLibertyBellsTotal(Colonize::Nation::English, 20);
    Colonize::ColonyData col{};
    std::snprintf(col.name, sizeof(col.name), "PaineTown");
    col.nation = 0;
    col.x = 15;
    col.y = 15;
    col.population = 1;
    col.buildings.townHall = 1;
    col.occupation[0] = 17; // Statesman: 1 (Town Hall) + 3 (Statesman) = 4 base -> +50% = 6 bells
    col.profession[0] = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    col.stock[0] = 50;
    tpState->addColony(col);
    TurnSystem::advanceTurn(*tpState, gameData);
    assert(tpState->getLibertyBellsTotal(Colonize::Nation::English) == 20 + 6);
  }

  state.setTaxRate(Colonize::Nation::English, 5);

  // Fast-forward to Turn 43 and advance to Turn 44 (DOS Discoverer interval = 22, >= 30) to trigger Royal Tax Hike
  state.setGold(Colonize::Nation::English, 15000);
  while (state.getTurn() < 43) {
    state.advanceTurn();
  }
  assert(state.getTurn() == 43);

  TurnExecutionResult res = TurnSystem::advanceTurn(state, gameData);
  assert(state.getTurn() == 44);
  bool foundTaxAlert = false;
  for (const auto &a : res.alerts) {
    if (a.kind == TurnAlertKind::TaxHikeDemand) {
      foundTaxAlert = true;
      assert(a.placeholderNumber0 >= 1 && a.placeholderNumber0 <= 8);
      assert(a.placeholderNumber1 ==
             state.getTaxRate(Colonize::Nation::English) +
                 a.placeholderNumber0);
      assert(!a.placeholderString0.empty());
      break;
    }
  }
  assert(foundTaxAlert && "Turn 44 must generate TaxHikeDemand alert");

  std::cout << "[PASS] test_royal_tax_hikes_and_boycotts" << std::endl;
}

static void test_dock_recruitment_and_purchases() {
  auto statePtr = GameState::createNewGame(Colonize::Difficulty::Discoverer,
                                           Colonize::Nation::English, "Tester");
  auto &state = *statePtr;
  state.setGold(Colonize::Nation::English, 10000);

  std::string assetsDir = ViceroyTest::getAssetsDirString();
  auto gameData = std::make_shared<Colonize::GameData>();
  gameData->load(assetsDir);
  state.setGameData(gameData.get());

  // Initial artillery count is 0, so cost is 500
  assert(state.getArtilleryCount(Colonize::Nation::English) == 0);

  EuropeScreen screen(&state);
  screen.setGameData(gameData);

  // 1. Test Artillery purchase dialog
  auto findOption = [](Dialog *d, const std::string &prefix) -> int {
    const auto &opts = d->getOptions();
    for (size_t i = 0; i < opts.size(); ++i) {
      if (opts[i].text.rfind(prefix, 0) == 0)
        return static_cast<int>(i);
    }
    return -1;
  };

  screen.openPurchaseDialog();
  auto *dlg = screen.getActiveDialog();
  assert(dlg != nullptr);
  // Items: None is first, then Artillery (500 gold), etc.
  int noneOpt = findOption(dlg, "None");
  assert(noneOpt == 0);
  int artOpt = findOption(dlg, "Artillery");
  assert(artOpt == 1);
  dlg->activateOption(artOpt);
  assert(state.getGold(Colonize::Nation::English) == 10000 - 500);
  assert(state.getArtilleryCount(Colonize::Nation::English) == 1);
  assert(state.getUnits().back().type ==
         static_cast<uint8_t>(Colonize::UnitType::Artillery));
  assert(state.getUnits().back().getEuropeTransitState() ==
         Colonize::EuropeTransitState::Docks);
  assert(state.getUnits().back().order == UnitActionSystem::kOrderSentry);

  // 2. Buy second artillery: cost increases by 100 to 600 gold
  screen.openPurchaseDialog();
  dlg = screen.getActiveDialog();
  assert(dlg != nullptr);
  artOpt = findOption(dlg, "Artillery");
  assert(artOpt == 1);
  dlg->activateOption(artOpt);
  assert(state.getGold(Colonize::Nation::English) == 9500 - 600);
  assert(state.getArtilleryCount(Colonize::Nation::English) == 2);
  assert(state.getUnits().back().order == UnitActionSystem::kOrderSentry);

  // 2b. Recruit colonist from dock
  screen.openRecruitDialog();
  dlg = screen.getActiveDialog();
  assert(dlg != nullptr);
  dlg->activateOption(1); // Recruit first candidate
  const auto &recruitedUnit = state.getUnits().back();
  assert(recruitedUnit.type ==
         static_cast<uint8_t>(Colonize::UnitType::Colonist));
  assert(recruitedUnit.getEuropeTransitState() ==
         Colonize::EuropeTransitState::Docks);
  assert(recruitedUnit.order == UnitActionSystem::kOrderSentry);

  // 2c. Train colonist from Royal University
  screen.openTrainDialog();
  dlg = screen.getActiveDialog();
  assert(dlg != nullptr);
  dlg->activateOption(0); // Train first specialist
  const auto &trainedUnit = state.getUnits().back();
  assert(trainedUnit.type ==
         static_cast<uint8_t>(Colonize::UnitType::Colonist));
  assert(trainedUnit.getEuropeTransitState() ==
         Colonize::EuropeTransitState::Docks);
  assert(trainedUnit.order == UnitActionSystem::kOrderSentry);

  // 3. Buy a Merchantman ship (Option: 2000 gold)
  uint32_t goldBeforeShip = state.getGold(Colonize::Nation::English);
  screen.openPurchaseDialog();
  dlg = screen.getActiveDialog();
  assert(dlg != nullptr);
  int merchOpt = findOption(dlg, "Merchantman");
  assert(merchOpt == 3);
  dlg->activateOption(merchOpt);
  assert(state.getGold(Colonize::Nation::English) == goldBeforeShip - 2000);
  const auto &newShip = state.getUnits().back();
  assert(newShip.type == static_cast<uint8_t>(Colonize::UnitType::Merchantman));
  assert(newShip.getEuropeTransitState() ==
         Colonize::EuropeTransitState::InPort);

  // 4. Arm colonist on docks
  Colonize::UnitData colonist{};
  colonist.owner = 0;
  colonist.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
  colonist.order = 1; // Sentry by default on dock
  colonist.setEuropeTransitState(Colonize::EuropeTransitState::Docks, 0);
  state.addUnit(colonist);
  int colIdx = static_cast<int>(state.getUnits().size()) - 1;

  screen.openArmColonistDialog(colIdx);
  dlg = screen.getActiveDialog();
  assert(dlg != nullptr);
  // Find "Arm with Muskets" option dynamically
  int armMusketsOption = -1;
  for (size_t i = 0; i < dlg->getOptions().size(); ++i) {
    if (dlg->getOptions()[i].text.find("Arm with Muskets") !=
        std::string::npos) {
      armMusketsOption = static_cast<int>(i);
      break;
    }
  }
  assert(armMusketsOption >= 0);
  dlg->activateOption(armMusketsOption);
  assert(state.getUnit(colIdx)->type ==
         static_cast<uint8_t>(Colonize::UnitType::Soldier));

  // 5. Test artillery dock options (@ARMOPTIONS for artillery)
  int artUnitIdx = -1;
  for (size_t i = 0; i < state.getUnits().size(); ++i) {
    if (state.getUnits()[i].type ==
        static_cast<uint8_t>(Colonize::UnitType::Artillery)) {
      artUnitIdx = static_cast<int>(i);
      break;
    }
  }
  assert(artUnitIdx >= 0);
  assert(state.getUnit(artUnitIdx)->order ==
         1); // Placed on dock with sentry/board order

  screen.openArmColonistDialog(artUnitIdx);
  dlg = screen.getActiveDialog();
  assert(dlg != nullptr);
  // Must contain "Don't get on next ship." and "No changes."
  assert(findOption(dlg, "Don't get on next ship.") >= 0);
  assert(findOption(dlg, "No changes.") >= 0);
  // Must NOT contain colonist-only options
  assert(findOption(dlg, "Arm with Muskets") < 0);
  assert(findOption(dlg, "Equip with Tools") < 0);
  assert(findOption(dlg, "Equip with Horses") < 0);
  assert(findOption(dlg, "Bless as Missionaries") < 0);
  // Dismiss
  dlg->activateOption(findOption(dlg, "No changes."));
  assert(screen.getActiveDialog() == nullptr);

  // 6. Test departing ship automatically boards sentry units from dock
  // Find the Merchantman bought in step 3
  int merchIdx = -1;
  for (size_t i = 0; i < state.getUnits().size(); ++i) {
    if (state.getUnits()[i].type ==
        static_cast<uint8_t>(Colonize::UnitType::Merchantman)) {
      merchIdx = static_cast<int>(i);
      break;
    }
  }
  assert(merchIdx >= 0);
  assert(state.getUnit(merchIdx)->getEuropeTransitState() ==
         Colonize::EuropeTransitState::InPort);

  // Open departure dialog / confirm sailing for the New World (@SAILAWAY)
  screen.openSailToAmericaDialog(merchIdx);
  auto *sailDlg = screen.getActiveDialog();
  assert(sailDlg != nullptr);
  assert(sailDlg->getName() == "SAILAWAY");
  sailDlg->activateOption(0); // "Yes, steady as she goes."
  assert(screen.getActiveDialog() == nullptr);
  assert(state.getUnit(merchIdx)->getEuropeTransitState() ==
         Colonize::EuropeTransitState::BoundForAmerica);
  // Check that units boarded: each unit (artillery or colonist) took 1 hold up
  // to Merchantman capacity (4)
  auto contained = MovementSystem::getContainedUnits(state, merchIdx);
  assert(contained.size() ==
         4); // 4 sentry units boarded to fill Merchantman's 4 holds
  for (int pIdx : contained) {
    assert(state.getUnit(pIdx)->getEuropeTransitState() ==
           Colonize::EuropeTransitState::BoundForAmerica);
  }
  // 5th unit remains on dock
  auto remainingDock = screen.getDockColonistIndices();
  assert(remainingDock.size() == 1);

  std::cout << "[PASS] test_dock_recruitment_and_purchases" << std::endl;
}

static void test_render_europe_screen_and_dialogs() {
  std::cout << "Testing Europe Screen Rendering and Dialogs (Epic 3 & User "
               "Request)..."
            << std::endl;

  std::string assetsDir = ViceroyTest::getAssetsDirString();

  auto res = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY04.SAV"));
  assert(res.gameState != nullptr);
  auto state = std::move(res.gameState);

  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 640, 400, 32, SDL_PIXELFORMAT_RGBA32);
  assert(surface != nullptr);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
  assert(renderer != nullptr);

  auto fontManager = std::make_shared<Viceroy::FontManager>();
  fontManager->setAssetsPath(assetsDir);
  fontManager->loadDefaultPalette();
  fontManager->loadStandardFonts();

  auto gameData = std::make_shared<Colonize::GameData>();
  gameData->load(assetsDir);

  Viceroy::AssetManager assetManager;
  assetManager.initialize(renderer, assetsDir);
  assetManager.setDefaultPalette(fontManager->getPalette());

  Viceroy::LabelManager labelManager;
  labelManager.loadFromTextFile(gameData->getLabels());

  Viceroy::DialogManager dialogManager;
  dialogManager.loadFromTextFile(gameData->getGameText());

  Viceroy::DialogRenderer dialogRenderer(renderer, 640, 400);
  dialogRenderer.setPalette(fontManager->getPalette());
  dialogRenderer.setFontManager(fontManager);
  dialogRenderer.setAssetManager(&assetManager);

  Viceroy::SoundManager soundManager;

  EuropeScreen screen(state.get());
  screen.setRenderer(renderer);
  screen.setDialogManager(&dialogManager);
  screen.setDialogRenderer(&dialogRenderer);
  screen.setLabelManager(&labelManager);
  screen.setAssetManager(&assetManager);
  screen.setSoundManager(&soundManager);
  screen.setGameData(gameData);
  screen.setFontManager(fontManager);
  screen.setPalette(fontManager->getPalette());
  screen.setAssetsPath(assetsDir);
  screen.onEnter();

  // 1. Render EuropeScreen without dialogs
  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screen.render(renderer);
  SDL_RenderPresent(renderer);

  // 2. Open Recruit Dialog
  screen.openRecruitDialog();
  auto *recruitDlg = screen.getActiveDialog();
  assert(recruitDlg != nullptr);
  assert(recruitDlg->getPortraitAsset() == "MSS2.SS");
  assert(recruitDlg->getWidth().value_or(0) == 190);
  // In save 04, gold is 379, passage cost is 620 -> Option 0 is (None) and
  // enabled
  assert(recruitDlg->getOptions()[0].enabled);
  assert(recruitDlg->getOptions()[0].text == "(None)");
  // All 3 recruit choices (options 1..3) must be disabled due to low treasury
  assert(!recruitDlg->getOptions()[1].enabled);
  assert(!recruitDlg->getOptions()[2].enabled);
  assert(!recruitDlg->getOptions()[3].enabled);
  // Selected option must default to (None) at index 0
  assert(recruitDlg->getSelectedIndex() == 0);

  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screen.render(renderer);
  dialogRenderer.renderDialog(*recruitDlg, true);
  SDL_RenderPresent(renderer);

  // Cancel out
  recruitDlg->activateOption(0);
  assert(screen.getActiveDialog() == nullptr);

  // 3. Open Purchase Dialog
  screen.openPurchaseDialog();
  auto *purchaseDlg = screen.getActiveDialog();
  assert(purchaseDlg != nullptr);
  assert(purchaseDlg->getPortraitAsset() == "MSS2.SS");
  assert(purchaseDlg->getWidth().value_or(0) == 190);
  // None option is first and enabled
  assert(purchaseDlg->getOptions()[0].enabled);
  assert(purchaseDlg->getOptions()[0].text == "None");
  assert(purchaseDlg->getSelectedIndex() == 0);
  // In save 04, all ships and artillery cost >= 500 gold -> all 6 purchase
  // choices (1..6) must be disabled
  for (int i = 1; i <= 6; ++i) {
    assert(!purchaseDlg->getOptions()[i].enabled);
  }

  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screen.render(renderer);
  dialogRenderer.renderDialog(*purchaseDlg, true);
  SDL_RenderPresent(renderer);

  // Dismiss out via None (option 0)
  purchaseDlg->activateOption(0);
  assert(screen.getActiveDialog() == nullptr);

  // 4. Open Train Dialog
  screen.openTrainDialog();
  auto *trainDlg = screen.getActiveDialog();
  assert(trainDlg != nullptr);
  assert(trainDlg->getPortraitAsset().empty()); // No advisor portrait
  assert(trainDlg->getWidth().value_or(0) == 190);
  assert(trainDlg->useSmallFont());
  // In save 04, cheapest specialist is Ore Miner (600 gold) > 379 gold -> all
  // specialist options disabled
  for (size_t i = 0; i < trainDlg->getOptions().size() - 1; ++i) {
    assert(!trainDlg->getOptions()[i].enabled);
  }
  assert(trainDlg->getOptions().back().enabled); // Cancel enabled

  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screen.render(renderer);
  dialogRenderer.renderDialog(*trainDlg, true);
  SDL_RenderPresent(renderer);

  // Cancel out
  trainDlg->activateOption(static_cast<int>(trainDlg->getOptions().size()) - 1);
  assert(screen.getActiveDialog() == nullptr);

  // 5. Test Ship Dragging and Sprite Resolution
  auto boundShips = screen.getBoundForAmericaShipIndices();
  assert(!boundShips.empty());
  const auto *shipUnit = state->getUnit(boundShips.front());
  assert(shipUnit != nullptr);
  int shipSprite = Viceroy::EntityRenderer::getUnitSpriteIndex(*shipUnit);
  assert(shipSprite == 6); // Merchantman (UnitType 14) is sprite 6 in ICONS.SS

  // Simulate mouse down on the ship in "Bound for America" box (virtual x = 80,
  // y = 150)
  SDL_Event mouseDown{};
  mouseDown.type = SDL_MOUSEBUTTONDOWN;
  mouseDown.button.button = SDL_BUTTON_LEFT;
  mouseDown.button.x = 80 * 2;  // virtual x = 80 (scaled x2)
  mouseDown.button.y = 150 * 2; // virtual y = 150 (scaled x2)
  screen.handleEvent(mouseDown);

  assert(screen.isDragging());
  assert(screen.getDragSource() ==
         Viceroy::EuropeDragSource::BoundForAmericaShip);
  assert(screen.getDragSourceIndex() == boundShips.front());

  // Mouse up cancels/drops drag
  SDL_Event mouseUp{};
  mouseUp.type = SDL_MOUSEBUTTONUP;
  mouseUp.button.button = SDL_BUTTON_LEFT;
  mouseUp.button.x = 80 * 2;
  mouseUp.button.y = 150 * 2;
  screen.handleEvent(mouseUp);
  assert(!screen.isDragging());

  // Also test ship dragging from Expected Soon:
  // Move ship to Expected Soon
  int shipIdx = boundShips.front();
  state->getUnit(shipIdx)->setEuropeTransitState(
      Colonize::EuropeTransitState::BoundForEurope,
      state->getHumanPlayerIndex());
  auto expShips = screen.getExpectedSoonShipIndices();
  assert(!expShips.empty());
  assert(expShips.front() == shipIdx);

  // Mouse down on Expected Soon box (virtual x = 10, y = 150)
  mouseDown.button.x = 10 * 2;
  mouseDown.button.y = 150 * 2;
  screen.handleEvent(mouseDown);
  assert(screen.isDragging());
  assert(screen.getDragSource() == Viceroy::EuropeDragSource::ExpectedSoonShip);
  assert(screen.getDragSourceIndex() == shipIdx);

  screen.handleEvent(mouseUp);
  assert(!screen.isDragging());

  // Test rendering docked ship harbor view
  state->getUnit(shipIdx)->setEuropeTransitState(
      Colonize::EuropeTransitState::InPort, state->getHumanPlayerIndex());
  screen.update(0.0f);
  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screen.render(renderer);
  SDL_RenderPresent(renderer);

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
  std::cout << "[PASS] test_render_europe_screen_and_dialogs" << std::endl;
}

static void test_europe_arm_options_dialog() {
  std::cout << "Testing Europe Arm Colonist Dialog & Exclusive Options..."
            << std::endl;

  std::string assetsDir = ViceroyTest::getAssetsDirString();

  auto res = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY04.SAV"));
  assert(res.gameState != nullptr);
  auto state = std::move(res.gameState);

  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 640, 400, 32, SDL_PIXELFORMAT_RGBA32);
  assert(surface != nullptr);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
  assert(renderer != nullptr);

  auto fontManager = std::make_shared<Viceroy::FontManager>();
  fontManager->setAssetsPath(assetsDir);
  fontManager->loadDefaultPalette();
  fontManager->loadStandardFonts();

  auto gameData = std::make_shared<Colonize::GameData>();
  gameData->load(assetsDir);

  Viceroy::AssetManager assetManager;
  assetManager.initialize(renderer, assetsDir);
  assetManager.setDefaultPalette(fontManager->getPalette());

  Viceroy::LabelManager labelManager;
  labelManager.loadFromTextFile(gameData->getLabels());

  Viceroy::DialogManager dialogManager;
  dialogManager.loadFromTextFile(gameData->getGameText());

  Viceroy::DialogRenderer dialogRenderer(renderer, 640, 400);
  dialogRenderer.setPalette(fontManager->getPalette());
  dialogRenderer.setFontManager(fontManager);
  dialogRenderer.setAssetManager(&assetManager);

  Viceroy::SoundManager soundManager;

  EuropeScreen screen(state.get());
  screen.setRenderer(renderer);
  screen.setDialogManager(&dialogManager);
  screen.setDialogRenderer(&dialogRenderer);
  screen.setLabelManager(&labelManager);
  screen.setAssetManager(&assetManager);
  screen.setSoundManager(&soundManager);
  screen.setGameData(gameData);
  screen.setFontManager(fontManager);
  screen.onEnter();

  const auto nation = state->getHumanNation();
  state->setGold(nation, 10000);

  // Add a colonist to the docks
  Colonize::UnitData unit{};
  unit.owner = static_cast<uint8_t>(nation);
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
  unit.profession = 15; // Master Gunsmith
  unit.order = 1;
  unit.setEuropeTransitState(Colonize::EuropeTransitState::Docks,
                             static_cast<uint8_t>(nation));
  state->addUnit(unit);
  int unitIdx = static_cast<int>(state->getUnits().size()) - 1;

  // 1. Test clicking to select, then clicking actively selected to open dialog
  screen.openArmColonistDialog(unitIdx);
  auto *dlg = screen.getActiveDialog();
  assert(dlg != nullptr);
  assert(dlg->getHeaderUnitIcon().has_value());
  assert(dlg->getHeaderUnitIcon()->profession == 15);
  for (const auto &opt : dlg->getOptions()) {
    std::cout << "Initial Option: [" << opt.text << "] enabled=" << opt.enabled
              << std::endl;
  }

  auto findOption = [](const Viceroy::Dialog *d,
                       const std::string &sub) -> int {
    for (size_t i = 0; i < d->getOptions().size(); ++i) {
      if (d->getOptions()[i].text.find(sub) != std::string::npos)
        return static_cast<int>(i);
    }
    return -1;
  };

  // COLONY04.SAV has Tools boycotted for English. Verify that "Equip with
  // Tools" is blocked when boycotted!
  assert(screen.isBoycotted(Colonize::CargoType::Tools));
  assert(findOption(dlg, "Equip with Tools") < 0);
  dlg->activateOption(findOption(dlg, "No changes"));

  // Now unboycott Tools to test Pioneer equipping and selling
  state->setCargoBoycotted(nation, Colonize::CargoType::Tools, false);
  screen.openArmColonistDialog(unitIdx);
  dlg = screen.getActiveDialog();
  assert(findOption(dlg, "Equip with Tools") >= 0);

  // Initial unequipped colonist with order == 1:
  // Should have: "Don't get on next ship.", "Arm with Muskets", "Equip with
  // Tools", "Equip with Horses", "Bless as Missionaries", "No changes."
  assert(findOption(dlg, "Don't get on next ship") >= 0);
  assert(findOption(dlg, "Board next ship") < 0);
  assert(findOption(dlg, "Arm with Muskets") >= 0);
  assert(findOption(dlg, "Sell Muskets") < 0);
  assert(findOption(dlg, "Equip with Tools") >= 0);
  assert(findOption(dlg, "Sell Tools") < 0);
  assert(findOption(dlg, "Equip with Horses") >= 0);
  assert(findOption(dlg, "Sell Horses") < 0);
  assert(findOption(dlg, "Bless as Missionaries") >= 0);
  assert(findOption(dlg, "Cancel Missionary") < 0);

  // Toggle sentry: "Don't get on next ship." -> order becomes 0
  int optSentry = findOption(dlg, "Don't get on next ship");
  dlg->activateOption(optSentry);
  assert(state->getUnit(unitIdx)->order == 0);

  // Reopen: now has "Board next ship."
  screen.openArmColonistDialog(unitIdx);
  dlg = screen.getActiveDialog();
  assert(findOption(dlg, "Don't get on next ship") < 0);
  int optBoard = findOption(dlg, "Board next ship");
  assert(optBoard >= 0);
  dlg->activateOption(optBoard);
  assert(state->getUnit(unitIdx)->order == 1);

  // 2. Equip with Tools -> becomes Pioneer
  screen.openArmColonistDialog(unitIdx);
  dlg = screen.getActiveDialog();
  for (const auto &opt : dlg->getOptions()) {
    std::cout << "Option: [" << opt.text << "] enabled=" << opt.enabled
              << std::endl;
  }
  int optTools = findOption(dlg, "Equip with Tools");
  assert(optTools >= 0);
  dlg->activateOption(optTools);
  assert(state->getUnit(unitIdx)->type ==
         static_cast<uint8_t>(Colonize::UnitType::Pioneer));
  assert(state->getUnit(unitIdx)->getPioneerTools() == 100);

  // Reopen Pioneer: has "Sell Tools", no military equipment
  screen.openArmColonistDialog(unitIdx);
  dlg = screen.getActiveDialog();
  assert(findOption(dlg, "Sell Tools") >= 0);
  assert(findOption(dlg, "Equip with Tools") < 0);
  assert(findOption(dlg, "Arm with Muskets") < 0);
  assert(findOption(dlg, "Equip with Horses") < 0);
  // Sell tools -> back to Colonist
  dlg->activateOption(findOption(dlg, "Sell Tools"));
  assert(state->getUnit(unitIdx)->type ==
         static_cast<uint8_t>(Colonize::UnitType::Colonist));

  // Partially depleted Pioneer (40 tools) refunds 40 * bidTools and +40 tons
  state->setGold(nation, 10000);
  screen.openArmColonistDialog(unitIdx);
  dlg = screen.getActiveDialog();
  dlg->activateOption(findOption(dlg, "Equip with Tools"));
  state->getUnit(unitIdx)->setPioneerTools(40);
  state->setTradeTons(nation, Colonize::CargoType::Tools, 0);
  const uint32_t goldBeforeSell = state->getGold(nation);
  const int bidTools = screen.getBidPrice(Colonize::CargoType::Tools);
  screen.openArmColonistDialog(unitIdx);
  dlg = screen.getActiveDialog();
  dlg->activateOption(findOption(dlg, "Sell Tools"));
  assert(state->getUnit(unitIdx)->type ==
         static_cast<uint8_t>(Colonize::UnitType::Colonist));
  assert(state->getUnit(unitIdx)->getPioneerTools() == 0);
  assert(state->getGold(nation) == goldBeforeSell + static_cast<uint32_t>(40 * bidTools));
  assert(state->getTradeTons(nation, Colonize::CargoType::Tools) == 40);

  // 3. Colonist -> Arm with Muskets -> Soldier
  screen.openArmColonistDialog(unitIdx);
  dlg = screen.getActiveDialog();
  dlg->activateOption(findOption(dlg, "Arm with Muskets"));
  assert(state->getUnit(unitIdx)->type ==
         static_cast<uint8_t>(Colonize::UnitType::Soldier));

  // Soldier -> Equip with Horses -> Dragoon
  screen.openArmColonistDialog(unitIdx);
  dlg = screen.getActiveDialog();
  assert(findOption(dlg, "Sell Muskets") >= 0);
  assert(findOption(dlg, "Equip with Horses") >= 0);
  dlg->activateOption(findOption(dlg, "Equip with Horses"));
  assert(state->getUnit(unitIdx)->type ==
         static_cast<uint8_t>(Colonize::UnitType::Dragoon));

  // Dragoon -> Sell Muskets -> Scout
  screen.openArmColonistDialog(unitIdx);
  dlg = screen.getActiveDialog();
  assert(findOption(dlg, "Sell Muskets") >= 0);
  assert(findOption(dlg, "Sell Horses") >= 0);
  dlg->activateOption(findOption(dlg, "Sell Muskets"));
  assert(state->getUnit(unitIdx)->type ==
         static_cast<uint8_t>(Colonize::UnitType::Scout));

  // Scout -> Sell Horses -> Colonist
  screen.openArmColonistDialog(unitIdx);
  dlg = screen.getActiveDialog();
  assert(findOption(dlg, "Arm with Muskets") >= 0);
  assert(findOption(dlg, "Sell Horses") >= 0);
  dlg->activateOption(findOption(dlg, "Sell Horses"));
  assert(state->getUnit(unitIdx)->type ==
         static_cast<uint8_t>(Colonize::UnitType::Colonist));

  // 4. Colonist -> Bless as Missionaries -> Missionary
  screen.openArmColonistDialog(unitIdx);
  dlg = screen.getActiveDialog();
  dlg->activateOption(findOption(dlg, "Bless as Missionaries"));
  assert(state->getUnit(unitIdx)->type ==
         static_cast<uint8_t>(Colonize::UnitType::Missionary));

  // Missionary -> Cancel Missionary Status -> Colonist
  screen.openArmColonistDialog(unitIdx);
  dlg = screen.getActiveDialog();
  assert(findOption(dlg, "Cancel Missionary") >= 0);
  dlg->activateOption(findOption(dlg, "Cancel Missionary"));
  assert(state->getUnit(unitIdx)->type ==
         static_cast<uint8_t>(Colonize::UnitType::Colonist));

  // 5. Test Indian Convert restrictions
  state->getUnit(unitIdx)->profession =
      static_cast<uint8_t>(Colonize::Profession::IndianConvert);
  screen.openArmColonistDialog(unitIdx);
  dlg = screen.getActiveDialog();
  assert(findOption(dlg, "Arm with Muskets") < 0);
  assert(findOption(dlg, "Equip with Tools") < 0);
  assert(findOption(dlg, "Equip with Horses") < 0);
  assert(findOption(dlg, "Bless as Missionaries") < 0);
  dlg->activateOption(findOption(dlg, "No changes"));

  // 6. Test Jesuit Missionary restriction
  state->getUnit(unitIdx)->profession = 24; // Jesuit Missionary
  state->getUnit(unitIdx)->type =
      static_cast<uint8_t>(Colonize::UnitType::Missionary);
  screen.openArmColonistDialog(unitIdx);
  dlg = screen.getActiveDialog();
  assert(findOption(dlg, "Cancel Missionary") < 0);
  dlg->activateOption(findOption(dlg, "No changes"));

  // 7. Test Insufficient Gold disables options
  state->getUnit(unitIdx)->profession = 15; // Master Gunsmith
  state->getUnit(unitIdx)->type =
      static_cast<uint8_t>(Colonize::UnitType::Colonist);
  state->setGold(nation, 10); // Not enough for muskets/tools/horses
  screen.openArmColonistDialog(unitIdx);
  dlg = screen.getActiveDialog();
  int armIdx = findOption(dlg, "Arm with Muskets");
  assert(armIdx >= 0);
  assert(!dlg->getOptions()[armIdx].enabled); // Grayed out!
  int toolIdx = findOption(dlg, "Equip with Tools");
  assert(toolIdx >= 0);
  assert(!dlg->getOptions()[toolIdx].enabled); // Grayed out!
  dlg->activateOption(findOption(dlg, "No changes"));

  // 8. Render with dialog open
  state->setGold(nation, 2354);
  screen.openArmColonistDialog(unitIdx);
  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screen.render(renderer);
  SDL_RenderPresent(renderer);

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
  std::cout << "[PASS] test_europe_arm_options_dialog" << std::endl;
}

static void test_save07_europe_galleon_and_ore_miner() {
  std::cout << "Testing Save 7 (COLONY07.SAV) Europe Galleon Harbor & Ore "
               "Miner Docks..."
            << std::endl;

  std::string assetsDir = ViceroyTest::getAssetsDirString();

  auto gameData = std::make_shared<Colonize::GameData>();
  assert(gameData->load(assetsDir));

  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 640, 400, 32, SDL_PIXELFORMAT_RGBA32);
  assert(surface != nullptr);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
  assert(renderer != nullptr);

  auto fontManager = std::make_shared<Viceroy::FontManager>();
  fontManager->setAssetsPath(assetsDir);
  fontManager->loadDefaultPalette();
  fontManager->loadStandardFonts();

  Viceroy::AssetManager assetManager;
  assetManager.initialize(renderer, assetsDir);
  assetManager.setDefaultPalette(fontManager->getPalette());

  Viceroy::LabelManager labelManager;
  labelManager.loadFromTextFile(gameData->getLabels());

  Viceroy::DialogManager dialogManager;
  dialogManager.loadFromTextFile(gameData->getGameText());

  Viceroy::DialogRenderer dialogRenderer(renderer, 640, 400);
  dialogRenderer.setPalette(fontManager->getPalette());
  dialogRenderer.setFontManager(fontManager);
  dialogRenderer.setAssetManager(&assetManager);

  Viceroy::SoundManager soundManager;

  auto configureScreen = [&](EuropeScreen &screen) {
    screen.setRenderer(renderer);
    screen.setDialogManager(&dialogManager);
    screen.setDialogRenderer(&dialogRenderer);
    screen.setLabelManager(&labelManager);
    screen.setAssetManager(&assetManager);
    screen.setSoundManager(&soundManager);
    screen.setGameData(gameData);
    screen.setFontManager(fontManager);
    screen.setPalette(fontManager->getPalette());
    screen.setAssetsPath(assetsDir);
    screen.onEnter();
  };

  // Part A: Initial Save 7 state & off-map non-movability + order=0 Dock
  // preservation
  {
    auto res = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY07.SAV"));
    assert(res.gameState != nullptr);
    auto state = std::move(res.gameState);
    state->setGameData(gameData.get());

    EuropeScreen screen(state.get());
    configureScreen(screen);

    // Verify authentic EuropeScreen selection borders against palette colors:
    // 1) No NationSpain yellow highlight on cargo hold slot 0
    // 2) SelectionGreen border on inactive selected commodity bin 0
    // 3) Docked Galleon active border flashes White <-> SelectionGreen (never
    // yellow)
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    screen.render(renderer);
    SDL_RenderPresent(renderer);

    auto samplePixel = [&](int px, int py) -> SDL_Color {
      if (SDL_MUSTLOCK(surface)) {
        SDL_LockSurface(surface);
      }
      const uint32_t *pixels = static_cast<const uint32_t *>(surface->pixels);
      uint32_t pxVal = pixels[py * (surface->pitch / 4) + px];
      if (SDL_MUSTLOCK(surface)) {
        SDL_UnlockSurface(surface);
      }
      SDL_Color out{};
      SDL_GetRGBA(pxVal, surface->format, &out.r, &out.g, &out.b, &out.a);
      return out;
    };
    auto colorsEqual = [](const SDL_Color &a, const SDL_Color &b) {
      return a.r == b.r && a.g == b.g && a.b == b.b;
    };

    const SDL_Color yellowCol =
        screen.getColor(Viceroy::PaletteIndex::NationSpain);
    const SDL_Color greenCol =
        screen.getColor(Viceroy::PaletteIndex::SelectionGreen);
    const SDL_Color whiteCol = screen.getColor(Viceroy::PaletteIndex::White);

    const SDL_Color holdTopLeft = samplePixel(294, 330);
    const SDL_Color holdTopMid = samplePixel(304, 330);
    const SDL_Color holdBottomLeft = samplePixel(294, 353);
    assert(!colorsEqual(holdTopLeft, yellowCol) &&
           !colorsEqual(holdTopLeft, greenCol));
    assert(!colorsEqual(holdTopMid, yellowCol) &&
           !colorsEqual(holdTopMid, greenCol));
    assert(!colorsEqual(holdBottomLeft, yellowCol) &&
           !colorsEqual(holdBottomLeft, greenCol));

    const SDL_Color binTopLeft = samplePixel(0, 358);
    assert(colorsEqual(binTopLeft, greenCol));
    assert(!colorsEqual(binTopLeft, yellowCol));

    const SDL_Color shipBorder = samplePixel(290, 290);
    assert(colorsEqual(shipBorder, whiteCol) ||
           colorsEqual(shipBorder, greenCol));
    assert(!colorsEqual(shipBorder, yellowCol));

    auto docked = screen.getDockedShipIndices();
    assert(docked.size() == 1 && docked[0] == 90);
    auto docks = screen.getDockColonistIndices();
    assert(docks.size() == 1 && docks[0] == 118);
    assert(state->getUnit(118)->profession == 6); // Master Ore Miner
    assert(MovementSystem::getContainedUnits(*state, *gameData, 90).empty());

    assert(!UnitActionSystem::isUnitMovable(*state, 90));
    assert(!UnitActionSystem::isUnitMovable(*state, 118));
    state->getUnit(118)->order = 0; // "Don't get on next ship."
    assert(!UnitActionSystem::isUnitMovable(*state, 118));

    // Advance turn still keeps off-map dock colonist order=0 (does not force
    // Sentry). Clear crosses first so COLONY07.SAV (at 60/64) does not spawn a
    // second dock colonist before testing empty-Galleon SAILAWAY sidebar.
    state->setCrosses(Colonize::Nation::English, 0);
    TurnSystem::advanceTurn(*state, *gameData);
    assert(!UnitActionSystem::isUnitMovable(*state, 118));
    assert(state->getUnit(118)->order == 0);
    for (size_t k = 0; k < state->getUnits().size() + 2; ++k) {
      int idx = UnitActionSystem::focusNextMovableUnit(*state);
      if (idx < 0)
        break;
      assert(!state->getUnit(idx)->isInEuropeOrTransit());
    }

    // Drag Galleon (90) from Harbor Basin (150, 150) to Bound For New England
    // (100, 150)
    SDL_Event down{};
    down.type = SDL_MOUSEBUTTONDOWN;
    down.button.button = SDL_BUTTON_LEFT;
    down.button.x = 150 * 2;
    down.button.y = 150 * 2;
    screen.handleEvent(down);
    assert(screen.isDragging());
    assert(screen.getDragSource() == Viceroy::EuropeDragSource::DockedShip);
    assert(screen.getDragSourceIndex() == 90);

    SDL_Event up{};
    up.type = SDL_MOUSEBUTTONUP;
    up.button.button = SDL_BUTTON_LEFT;
    up.button.x = 100 * 2;
    up.button.y = 150 * 2;
    screen.handleEvent(up);
    assert(!screen.isDragging());
    assert(screen.getActiveDialog() != nullptr);
    assert(screen.getActiveDialog()->getName() == "SAILAWAY");

    // Option 1 ("No, let us remain in port.") leaves ship docked in port
    screen.getActiveDialog()->activateOption(1);
    assert(screen.getActiveDialog() == nullptr);
    assert(state->getUnit(90)->getEuropeTransitState() ==
           Colonize::EuropeTransitState::InPort);
    assert(state->getUnit(90)->x == 236);

    // Drag Galleon (90) again and confirm sailing (@SAILAWAY option 0)
    screen.handleEvent(down);
    screen.handleEvent(up);
    assert(screen.getActiveDialog() != nullptr);
    assert(screen.getActiveDialog()->getName() == "SAILAWAY");

    const auto *sailDlg = screen.getActiveDialog();
    assert(sailDlg->getPortraitAsset() == "MSS0.SS");
    const std::vector<int> expectedSidebar = {7};
    assert(sailDlg->getSidebarIcons() == expectedSidebar);

    const auto *normalFont = fontManager->getNormalFont();
    assert(normalFont != nullptr);
    auto sailLayout =
        dialogRenderer.calculateDialogLayout(*sailDlg, *normalFont);
    auto plainSailDlg = dialogManager.createDialog("SAILAWAY");
    assert(plainSailDlg != nullptr);
    auto plainLayout =
        dialogRenderer.calculateDialogLayout(*plainSailDlg, *normalFont);

    assert(sailLayout.hasPortrait);
    assert(sailLayout.dialogX - sailLayout.portraitX == 8);
    assert(sailLayout.sidebarOrigWidth == 19);
    assert(sailLayout.sidebarIconX == sailLayout.dialogX + 10);
    assert(sailLayout.dialogWidth == plainLayout.dialogWidth + 38);
    assert((sailLayout.contentX - sailLayout.dialogX) ==
           (plainLayout.contentX - plainLayout.dialogX) + 38);
    assert((sailLayout.menuX - sailLayout.dialogX) ==
           (plainLayout.menuX - plainLayout.dialogX) + 38);

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    screen.render(renderer);
    SDL_RenderPresent(renderer);

    screen.getActiveDialog()->activateOption(0);
    assert(state->getUnit(90)->getEuropeTransitState() ==
           Colonize::EuropeTransitState::BoundForAmerica);
    assert(state->getUnit(90)->x == 232);
    assert(state->getUnit(90)->getTransitTurns() == 2);
    assert(state->getUnit(90)->getGotoX() == 43 &&
           state->getUnit(90)->getGotoY() == 43);
    // Order=0 Ore Miner stays on the dock and non-movable
    assert(state->getUnit(118)->getEuropeTransitState() ==
           Colonize::EuropeTransitState::Docks);
    assert(state->getUnit(118)->x == 236);
    assert(!UnitActionSystem::isUnitMovable(*state, 118));
  }

  // Part B: Fresh Save 7 (Ore Miner order=1 "Board next ship") boards departing
  // Galleon & returns to High Seas over 2 turns
  {
    auto res = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY07.SAV"));
    assert(res.gameState != nullptr);
    auto state = std::move(res.gameState);
    state->setGameData(gameData.get());

    EuropeScreen screen(state.get());
    configureScreen(screen);

    assert(state->getUnit(118)->order == 1);
    SDL_Event down{};
    down.type = SDL_MOUSEBUTTONDOWN;
    down.button.button = SDL_BUTTON_LEFT;
    down.button.x = 150 * 2;
    down.button.y = 150 * 2;
    screen.handleEvent(down);

    SDL_Event up{};
    up.type = SDL_MOUSEBUTTONUP;
    up.button.button = SDL_BUTTON_LEFT;
    up.button.x = 100 * 2;
    up.button.y = 150 * 2;
    screen.handleEvent(up);
    assert(screen.getActiveDialog() != nullptr);
    assert(screen.getActiveDialog()->getName() == "SAILAWAY");

    const auto *sailDlg = screen.getActiveDialog();
    assert(sailDlg->getPortraitAsset() == "MSS0.SS");
    const std::vector<int> expectedSidebar = {
        7, Colonize::Icons::toInt(Colonize::Icons::Unit::ExpertOreMiner)};
    assert(sailDlg->getSidebarIcons() == expectedSidebar);

    const auto *normalFont = fontManager->getNormalFont();
    assert(normalFont != nullptr);
    auto sailLayout =
        dialogRenderer.calculateDialogLayout(*sailDlg, *normalFont);
    auto plainSailDlg = dialogManager.createDialog("SAILAWAY");
    assert(plainSailDlg != nullptr);
    auto plainLayout =
        dialogRenderer.calculateDialogLayout(*plainSailDlg, *normalFont);

    assert(sailLayout.hasPortrait);
    assert(sailLayout.dialogX - sailLayout.portraitX == 8);
    assert(sailLayout.sidebarOrigWidth == 19);
    assert(sailLayout.sidebarIconX == sailLayout.dialogX + 10);
    assert(sailLayout.dialogWidth == plainLayout.dialogWidth + 38);
    assert((sailLayout.contentX - sailLayout.dialogX) ==
           (plainLayout.contentX - plainLayout.dialogX) + 38);
    assert((sailLayout.menuX - sailLayout.dialogX) ==
           (plainLayout.menuX - plainLayout.dialogX) + 38);

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    screen.render(renderer);
    SDL_RenderPresent(renderer);

    screen.getActiveDialog()->activateOption(0);
    assert(state->getUnit(90)->getEuropeTransitState() ==
           Colonize::EuropeTransitState::BoundForAmerica);
    assert(state->getUnit(90)->x == 232);
    assert(state->getUnit(90)->getGotoX() == 43 &&
           state->getUnit(90)->getGotoY() == 43);
    assert(state->getUnit(118)->getEuropeTransitState() ==
           Colonize::EuropeTransitState::BoundForAmerica);
    assert(state->getUnit(118)->x == 232);
    assert(screen.getBoundForAmericaShipIndices() == std::vector<int>({90}));
    assert(screen.getDockedShipIndices().empty());
    assert(screen.getDockColonistIndices().empty());
    auto contained = MovementSystem::getContainedUnits(*state, *gameData, 90);
    assert(contained.size() == 1 && contained[0] == 118);

    // Advance Turn 1: still in transit (1 turn away in ExpectedSoonInAmerica)
    TurnSystem::advanceTurn(*state, *gameData);
    assert(state->getUnit(90) != nullptr && state->getUnit(118) != nullptr);
    assert(state->getUnit(90)->getEuropeTransitState() ==
           Colonize::EuropeTransitState::ExpectedSoonInAmerica);
    assert(state->getUnit(90)->x == 228);
    assert(state->getUnit(90)->getTransitTurns() == 1);
    assert(state->getUnit(118)->getEuropeTransitState() ==
           Colonize::EuropeTransitState::ExpectedSoonInAmerica);
    assert(screen.getBoundForAmericaShipIndices() == std::vector<int>({90}));

    // Advance Turn 2: Galleon arrives back at High Seas departure square (43,
    // 43) with Ore Miner aboard
    TurnSystem::advanceTurn(*state, *gameData);
    const auto *arrivedShip = state->getUnit(90);
    const auto *arrivedMiner = state->getUnit(118);
    assert(arrivedShip != nullptr && arrivedMiner != nullptr);
    assert(!arrivedShip->isInEuropeOrTransit());
    assert(arrivedShip->x == 43 && arrivedShip->y == 43);
    assert(MovementSystem::isSeaLane(*state, arrivedShip->x, arrivedShip->y));
    assert(arrivedShip->moves == 0);
    assert(arrivedMiner->x == 43 && arrivedMiner->y == 43);
    auto arrivedContained =
        MovementSystem::getContainedUnits(*state, *gameData, 90);
    assert(arrivedContained.size() == 1 && arrivedContained[0] == 118);
  }

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
  std::cout << "[PASS] test_save07_europe_galleon_and_ore_miner" << std::endl;
}

static void test_building_completed_colony_flow() {
  std::cout << "Testing Building Completed Alert, Colony Advisor (MSS5.SS), "
               "Tab 2 CHANGE Flash, & Idle Hammers..."
            << std::endl;

  std::string assetsDir = ViceroyTest::getAssetsDirString();

  auto gameData = std::make_shared<Colonize::GameData>();
  assert(gameData->load(assetsDir));

  // Verify authentic binary savegame statusFlags (CHANGE flash) values
  {
    auto sav0 = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
    assert(sav0.gameState != nullptr &&
           sav0.gameState->getColonies().size() > 1);
    assert(!Viceroy::Colony::shouldFlashChangeButton(
        sav0.gameState->getColonies()[1]));

    auto sav5 = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY05.SAV"));
    assert(sav5.gameState != nullptr &&
           sav5.gameState->getColonies().size() > 4);
    const auto &plymouth = sav5.gameState->getColonies()[4];
    assert(plymouth.buildingInProduction == 255);
    assert(plymouth.hammers == 42);
    assert(Viceroy::Colony::shouldFlashChangeButton(plymouth));
  }

  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 640, 400, 32, SDL_PIXELFORMAT_RGBA32);
  assert(surface != nullptr);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
  assert(renderer != nullptr);

  auto fontManager = std::make_shared<Viceroy::FontManager>();
  fontManager->setAssetsPath(assetsDir);
  fontManager->loadDefaultPalette();
  fontManager->loadStandardFonts();

  Viceroy::AssetManager assetManager;
  assetManager.initialize(renderer, assetsDir);
  assetManager.setDefaultPalette(fontManager->getPalette());

  Viceroy::LabelManager labelManager;
  labelManager.loadFromTextFile(gameData->getLabels());

  Viceroy::DialogManager dialogManager;
  dialogManager.loadFromTextFile(gameData->getGameText());

  Viceroy::DialogRenderer dialogRenderer(renderer, 640, 400);
  dialogRenderer.setPalette(fontManager->getPalette());
  dialogRenderer.setFontManager(fontManager);
  dialogRenderer.setAssetManager(&assetManager);

  Viceroy::SoundManager soundManager;

  Viceroy::ScreenManager screenManager;
  screenManager.setRenderer(renderer);
  screenManager.setDialogManager(&dialogManager);
  screenManager.setDialogRenderer(&dialogRenderer);
  screenManager.setLabelManager(&labelManager);
  screenManager.setAssetManager(&assetManager);
  screenManager.setSoundManager(&soundManager);
  screenManager.setGameData(gameData);
  screenManager.setFontManager(fontManager);
  screenManager.setPalette(fontManager->getPalette());
  screenManager.setAssetsPath(assetsDir);

  auto state = std::make_unique<GameState>();
  setSingleHumanPlayer(*state, 0);
  state->getHeader().turn = 10;
  state->getHeader().year = 1497;
  state->getHeader().events.buildingAColony = 1;
  state->getHeader().events.discoveryOfThePacificOcean = 1;
  state->getHeader().mapSizeX = 58;
  state->getHeader().mapSizeY = 72;

  Colonize::MapTile land{};
  land.tile = 2; // Plains
  for (int y = 8; y <= 12; ++y) {
    for (int x = 8; x <= 12; ++x) {
      state->setTile(0, x, y, land);
    }
  }

  Colonize::ColonyData col{};
  std::strncpy(col.name, "Jamestown", sizeof(col.name) - 1);
  col.x = 10;
  col.y = 10;
  col.nation = 0;
  col.population = 1;
  col.occupation[0] = 13; // Carpenter in Carpenter's Shop
  col.profession[0] = 28; // Free Colonist
  std::fill(std::begin(col.tiles), std::end(col.tiles), -1);
  col.buildings.townHall = 1;
  col.buildings.carpentersShop = 1;
  col.stock[static_cast<int>(Colonize::CargoType::Food)] = 50;
  col.stock[static_cast<int>(Colonize::CargoType::Lumber)] = 50;
  col.buildingInProduction = 0; // Stockade (cost 64, 0 tools)
  col.hammers = 62;
  state->addColony(col);

  auto gsPtr = std::make_unique<GameScreen>(std::move(state));
  GameScreen *gameScreen = gsPtr.get();
  screenManager.setRootScreen(std::move(gsPtr));
  screenManager.applyPendingTransitions();
  assert(soundManager.isBackgroundMusicEnabled());
  assert(soundManager.isEventMusicEnabled());
  assert(soundManager.isSoundEffectsEnabled());

  // 1. Completing Stockade opens @BUILT with Colony Advisor (MSS5.SS) & flash
  // flag
  gameScreen->endTurn();
  const auto &afterComplete = gameScreen->getGameState()->getColonies()[0];
  assert(afterComplete.buildings.stockade == 1);
  assert(afterComplete.buildingInProduction == 255);
  assert(afterComplete.hammers == 0);
  assert(Viceroy::Colony::shouldFlashChangeButton(afterComplete));

  assert(gameScreen->getActiveDialog() != nullptr);
  assert(gameScreen->getActiveDialog()->getName() == "BUILT");
  assert(gameScreen->getActiveDialog()->getPortraitAsset() == "MSS5.SS");
  assert(gameScreen->getActiveDialog()->getOptions().empty());

  // Modifier keys alone must NOT dismiss the messagebox
  SDL_Event modKey{};
  modKey.type = SDL_KEYDOWN;
  modKey.key.keysym.sym = SDLK_LSHIFT;
  screenManager.handleEvent(modKey);
  assert(gameScreen->getActiveDialog() != nullptr);
  assert(screenManager.getCurrentScreen() == gameScreen);

  // 2. Arbitrary key dismisses @BUILT and opens ColonyScreen on Tab 2
  // (Building)
  SDL_Event anyKey{};
  anyKey.type = SDL_KEYDOWN;
  anyKey.key.keysym.sym = SDLK_a;
  screenManager.handleEvent(anyKey);
  screenManager.applyPendingTransitions();

  assert(gameScreen->getActiveDialog() == nullptr);
  auto *colonyScreen =
      dynamic_cast<ColonyScreen *>(screenManager.getCurrentScreen());
  assert(colonyScreen != nullptr);
  assert(colonyScreen->getColonyIndex() == 0);
  assert(colonyScreen->getActiveViewMode() == 2);

  auto samplePixel = [&](int px, int py) -> SDL_Color {
    if (SDL_MUSTLOCK(surface)) {
      SDL_LockSurface(surface);
    }
    const uint32_t *pixels = static_cast<const uint32_t *>(surface->pixels);
    uint32_t pxVal = pixels[py * (surface->pitch / 4) + px];
    if (SDL_MUSTLOCK(surface)) {
      SDL_UnlockSurface(surface);
    }
    SDL_Color out{};
    SDL_GetRGBA(pxVal, surface->format, &out.r, &out.g, &out.b, &out.a);
    return out;
  };
  auto colorsEqual = [](const SDL_Color &a, const SDL_Color &b) {
    return a.r == b.r && a.g == b.g && a.b == b.b;
  };

  const SDL_Color whiteCol =
      colonyScreen->getColor(Viceroy::PaletteIndex::White);
  const SDL_Color lightBlueCol =
      colonyScreen->getColor(Viceroy::PaletteIndex::LightBlue);

  // 3. CHANGE button flashes inverted (White fill + LightBlue text) then normal
  // every ~1/3s
  assert(colonyScreen->isChangeButtonFlashInverted() == true);
  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screenManager.render(renderer);
  SDL_RenderPresent(renderer);

  // CHANGE top-left bevel at (270, 138)*2 and interior corner at (271, 139)*2
  assert(colorsEqual(samplePixel(270 * 2, 138 * 2), whiteCol));
  assert(colorsEqual(samplePixel(271 * 2, 139 * 2), whiteCol));

  screenManager.update(0.35f);
  assert(colonyScreen->isChangeButtonFlashInverted() == false);
  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screenManager.render(renderer);
  SDL_RenderPresent(renderer);

  assert(colorsEqual(samplePixel(270 * 2, 138 * 2), lightBlueCol));
  assert(!colorsEqual(samplePixel(271 * 2, 139 * 2), whiteCol));

  screenManager.update(0.35f);
  assert(colonyScreen->isChangeButtonFlashInverted() == true);

  // 4. Close ColonyScreen without selecting a project, advance turn -> hammers
  // keep piling up
  SDL_Event escKey{};
  escKey.type = SDL_KEYDOWN;
  escKey.key.keysym.sym = SDLK_ESCAPE;
  screenManager.handleEvent(escKey);
  screenManager.applyPendingTransitions();
  assert(screenManager.getCurrentScreen() == gameScreen);

  gameScreen->endTurn();
  const auto &idleCol = gameScreen->getGameState()->getColonies()[0];
  assert(idleCol.buildingInProduction == 255);
  assert(idleCol.hammers > 0);
  const uint16_t piledHammers = idleCol.hammers;
  assert(Viceroy::Colony::shouldFlashChangeButton(idleCol));

  // Open ColonyScreen directly on Tab 2 with accumulated idle hammers and pick
  // Docks (idx 2, cost 52)
  gameScreen->openColonyScreen(0, 2);
  screenManager.applyPendingTransitions();
  colonyScreen = dynamic_cast<ColonyScreen *>(screenManager.getCurrentScreen());
  assert(colonyScreen != nullptr);
  assert(colonyScreen->getActiveViewMode() == 2);

  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screenManager.render(renderer);
  SDL_RenderPresent(renderer);

  // Open construction dialog & pick first real building option (index 1, after
  // "(No Production)")
  colonyScreen->openConstructionDialog(0);
  assert(colonyScreen->getActiveDialog() != nullptr);
  colonyScreen->getActiveDialog()->activateOption(1);

  const auto &pickedCol = gameScreen->getGameState()->getColonies()[0];
  assert(pickedCol.buildingInProduction != 255);
  assert(pickedCol.hammers == piledHammers);
  assert(!Viceroy::Colony::shouldFlashChangeButton(pickedCol));
  assert(!colonyScreen->isChangeButtonFlashInverted());

  // 5. Verify mouse-click dismissal on @BUILT also opens ColonyScreen on Tab 2
  colonyScreen->closeActiveDialog();
  screenManager.handleEvent(escKey);
  screenManager.applyPendingTransitions();
  assert(screenManager.getCurrentScreen() == gameScreen);

  auto &mutCol = gameScreen->getGameState()->getColonies()[0];
  mutCol.buildingInProduction = 19; // Printing Press (cost 52, tools 20)
  mutCol.hammers = 52;
  mutCol.stock[static_cast<int>(Colonize::CargoType::Tools)] = 20;
  gameScreen->endTurn();
  assert(gameScreen->getActiveDialog() != nullptr);
  assert(gameScreen->getActiveDialog()->getName() == "BUILT");

  SDL_Event mDown{};
  mDown.type = SDL_MOUSEBUTTONDOWN;
  mDown.button.button = SDL_BUTTON_LEFT;
  mDown.button.x = 320;
  mDown.button.y = 200;
  screenManager.handleEvent(mDown);

  SDL_Event mUp{};
  mUp.type = SDL_MOUSEBUTTONUP;
  mUp.button.button = SDL_BUTTON_LEFT;
  mUp.button.x = 320;
  mUp.button.y = 200;
  screenManager.handleEvent(mUp);
  screenManager.applyPendingTransitions();

  assert(gameScreen->getActiveDialog() == nullptr);
  auto *colonyScreenClick =
      dynamic_cast<ColonyScreen *>(screenManager.getCurrentScreen());
  assert(colonyScreenClick != nullptr);
  assert(colonyScreenClick->getActiveViewMode() == 2);

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
  std::cout << "[PASS] test_building_completed_colony_flow" << std::endl;
}

void test_spacebar_skip_and_end_of_turn_option() {
  std::cout
      << "Testing Spacebar Skip, W Wait, End of Turn Option & Sidebar Click..."
      << std::endl;

  auto gameData = std::make_shared<Colonize::GameData>(loadGameData());
  std::string assetsDir = ViceroyTest::getAssetsDirString();

  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 640, 400, 32, SDL_PIXELFORMAT_RGBA32);
  assert(surface != nullptr);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
  assert(renderer != nullptr);

  auto fontManager = std::make_shared<Viceroy::FontManager>();
  fontManager->setAssetsPath(assetsDir);
  fontManager->loadDefaultPalette();
  fontManager->loadStandardFonts();

  Viceroy::AssetManager assetManager;
  assetManager.initialize(renderer, assetsDir);
  assetManager.setDefaultPalette(fontManager->getPalette());

  Viceroy::LabelManager labelManager;
  labelManager.loadFromTextFile(gameData->getLabels());

  Viceroy::DialogManager dialogManager;
  dialogManager.loadFromTextFile(gameData->getGameText());

  Viceroy::DialogRenderer dialogRenderer(renderer, 640, 400);
  dialogRenderer.setPalette(fontManager->getPalette());
  dialogRenderer.setFontManager(fontManager);
  dialogRenderer.setAssetManager(&assetManager);

  Viceroy::SoundManager soundManager;

  Viceroy::ScreenManager screenManager;
  screenManager.setRenderer(renderer);
  screenManager.setDialogManager(&dialogManager);
  screenManager.setDialogRenderer(&dialogRenderer);
  screenManager.setLabelManager(&labelManager);
  screenManager.setAssetManager(&assetManager);
  screenManager.setSoundManager(&soundManager);
  screenManager.setGameData(gameData);
  screenManager.setFontManager(fontManager);
  screenManager.setPalette(fontManager->getPalette());
  screenManager.setAssetsPath(assetsDir);

  auto state = std::make_unique<GameState>();
  setSingleHumanPlayer(*state, 0);
  state->setNextFoundingFather(Colonize::Nation::English, 0);
  state->getHeader().year = 1492;
  state->getHeader().turn = 1;
  state->getHeader().events.discoveryOfTheNewWorld = 1;
  state->getHeader().events.buildingAColony = 1;
  state->getHeader().events.meetingTheNatives = 1;
  state->getHeader().events.discoveryOfThePacificOcean = 1;
  state->setReportSonsOfLibertyMembershipEnabled(false);
  state->getHeader().mapSizeX = 58;
  state->getHeader().mapSizeY = 72;

  Colonize::MapTile land{};
  land.tile = 2; // Plains
  for (int y = 8; y <= 14; ++y) {
    for (int x = 8; x <= 14; ++x) {
      state->setTile(0, x, y, land);
      Colonize::MapTile fow{};
      fow.full = 0x10; // Explored for English
      state->setTile(3, x, y, fow);
    }
  }

  Colonize::ColonyData col{};
  std::strncpy(col.name, "Jamestown", sizeof(col.name) - 1);
  col.x = 12;
  col.y = 10;
  col.nation = 0;
  col.population = 1;
  col.occupation[0] = 0;
  col.profession[0] = 19;
  std::fill(std::begin(col.tiles), std::end(col.tiles), -1);
  col.buildings.townHall = 1;
  col.buildings.carpentersShop = 1;
  col.buildings.blacksmithsHouse = 1;
  col.buildingInProduction = 0;
  col.stock[static_cast<int>(Colonize::CargoType::Food)] = 50;
  state->addColony(col);

  Colonize::UnitData u0{};
  u0.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
  u0.owner = 0;
  u0.x = 10;
  u0.y = 11;
  u0.moves = 0;
  u0.transportChain.prevUnitIdx = -1;
  u0.transportChain.nextUnitIdx = -1;
  state->addUnit(u0);

  Colonize::UnitData u1{};
  u1.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
  u1.owner = 0;
  u1.x = 12;
  u1.y = 10;
  u1.moves = 0;
  u1.transportChain.prevUnitIdx = -1;
  u1.transportChain.nextUnitIdx = -1;
  state->addUnit(u1);

  auto gsPtr = std::make_unique<GameScreen>(std::move(state));
  GameScreen *gameScreen = gsPtr.get();
  screenManager.setRootScreen(std::move(gsPtr));
  screenManager.applyPendingTransitions();
  assert(soundManager.isBackgroundMusicEnabled());
  assert(soundManager.isEventMusicEnabled());
  assert(soundManager.isSoundEffectsEnabled());

  auto sendKey = [&](SDL_Keycode sym) {
    SDL_Event ev{};
    ev.type = SDL_KEYDOWN;
    ev.key.keysym.sym = sym;
    screenManager.handleEvent(ev);
    screenManager.applyPendingTransitions();
  };

  // 1. Auto-end OFF: W waits u0 without spending moves; Space skips u1, returns
  // to u0, then auto-ends on u0
  assert(gameScreen->getGameState()->isEndOfTurnEnabled() == false);
  assert(gameScreen->getGameState()->getYear() == 1492);
  assert(gameScreen->getGameState()->getActiveUnitIndex() == 0);
  assert(!gameScreen->isAwaitingEndOfTurn());

  sendKey(SDLK_w);
  assert(gameScreen->getGameState()->getActiveUnitIndex() == 1);
  assert(gameScreen->getGameState()->getUnit(0)->moves == 0);
  assert(gameScreen->getGameState()->getYear() == 1492);

  sendKey(SDLK_SPACE);
  assert(gameScreen->getGameState()->getUnit(1)->moves == 3);
  assert(gameScreen->getGameState()->getUnit(1)->order ==
         UnitActionSystem::kOrderNone);
  assert(gameScreen->getGameState()->getActiveUnitIndex() == 0);
  assert(gameScreen->getGameState()->getYear() == 1492);

  sendKey(SDLK_SPACE);
  assert(gameScreen->getGameState()->getYear() == 1493);
  assert(gameScreen->getGameState()->getActiveUnitIndex() == 0);
  assert(gameScreen->getGameState()->getUnit(0)->moves == 0);
  assert(gameScreen->getGameState()->getUnit(1)->moves == 0);
  assert(!gameScreen->isAwaitingEndOfTurn());

  // 2. ORDERS -> No Orders (space bar) via menu shortcut ('Alt+o' then 'c') skips
  // active unit
  {
    SDL_Event altO{};
    altO.type = SDL_KEYDOWN;
    altO.key.keysym.sym = SDLK_o;
    altO.key.keysym.mod = KMOD_ALT;
    screenManager.handleEvent(altO);
    screenManager.applyPendingTransitions();
  }
  sendKey(SDLK_c);
  assert(gameScreen->getGameState()->getUnit(0)->moves == 3);
  assert(gameScreen->getGameState()->getActiveUnitIndex() == 1);
  assert(gameScreen->getGameState()->getYear() == 1493);

  // 3. End of Turn ON: Space on last unit pauses with awaitingEndOfTurn = true
  gameScreen->getGameState()->setEndOfTurnEnabled(true);
  sendKey(SDLK_SPACE);
  assert(gameScreen->getGameState()->getYear() == 1493);
  assert(gameScreen->getGameState()->getActiveUnitIndex() == -1);
  assert(gameScreen->isAwaitingEndOfTurn() == true);
  assert(gameScreen->getSidePanel().isAwaitingEndOfTurn() == true);

  // Selected tile is (12, 10) (Jamestown): Enter opens ColonyScreen instead of
  // ending turn
  sendKey(SDLK_RETURN);
  assert(dynamic_cast<ColonyScreen *>(screenManager.getCurrentScreen()) !=
         nullptr);
  assert(gameScreen->getGameState()->getYear() == 1493);

  sendKey(SDLK_ESCAPE);
  assert(screenManager.getCurrentScreen() == gameScreen);
  assert(gameScreen->isAwaitingEndOfTurn() == true);

  // Right-click empty land tile (13, 10)
  // (MapViewportWidget::screenPointToMapTile defaults to 320x200 without an
  // SDL_Window), then Enter ends turn
  SDL_Event rightClick{};
  rightClick.type = SDL_MOUSEBUTTONDOWN;
  rightClick.button.button = SDL_BUTTON_RIGHT;
  rightClick.button.x = 144;
  rightClick.button.y = 111;
  screenManager.handleEvent(rightClick);
  screenManager.applyPendingTransitions();
  assert(gameScreen->isAwaitingEndOfTurn() == true);

  sendKey(SDLK_RETURN);
  assert(gameScreen->getGameState()->getYear() == 1494);
  assert(gameScreen->isAwaitingEndOfTurn() == false);
  assert(gameScreen->getSidePanel().isAwaitingEndOfTurn() == false);
  assert(gameScreen->getGameState()->getActiveUnitIndex() == 0);

  // 4. Clicking minimap while awaiting end of turn does NOT end turn; clicking
  // info area DOES end turn
  sendKey(SDLK_SPACE);
  sendKey(SDLK_SPACE);
  assert(gameScreen->getGameState()->getYear() == 1494);
  assert(gameScreen->isAwaitingEndOfTurn() == true);

  SDL_Event clickMiniMap{};
  clickMiniMap.type = SDL_MOUSEBUTTONDOWN;
  clickMiniMap.button.button = SDL_BUTTON_LEFT;
  clickMiniMap.button.x = 540; // virtual (270, 25) -> minimap
  clickMiniMap.button.y = 50;
  screenManager.handleEvent(clickMiniMap);
  screenManager.applyPendingTransitions();
  assert(gameScreen->getGameState()->getYear() == 1494);
  assert(gameScreen->isAwaitingEndOfTurn() == true);

  // Keep unrelated immigration dialog from interrupting End-of-Turn UI assertions on 1495
  gameScreen->getGameState()->setCrosses(Colonize::Nation::English, 0);

  SDL_Event clickInfoArea{};
  clickInfoArea.type = SDL_MOUSEBUTTONDOWN;
  clickInfoArea.button.button = SDL_BUTTON_LEFT;
  clickInfoArea.button.x = 520; // virtual (260, 120) -> sidebar info area
  clickInfoArea.button.y = 240;
  screenManager.handleEvent(clickInfoArea);
  screenManager.applyPendingTransitions();
  assert(gameScreen->getGameState()->getYear() == 1495);
  assert(gameScreen->isAwaitingEndOfTurn() == false);
  assert(gameScreen->getSidePanel().isAwaitingEndOfTurn() == false);
  assert(gameScreen->getGameState()->getActiveUnitIndex() == 0);

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
  std::cout << "[PASS] test_spacebar_skip_and_end_of_turn_option" << std::endl;
}

void test_pioneer_multi_job_tools_consumption() {
  std::cout << "Testing Pioneer multi-job tools consumption (100 -> 80 -> 60 -> 40 -> 20 -> 0)..."
            << std::endl;
  auto state = std::make_unique<GameState>();
  setSingleHumanPlayer(*state, 0);
  Colonize::GameData gameData = loadGameData();

  Colonize::UnitData pioneer{};
  pioneer.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
  pioneer.profession =
      static_cast<uint8_t>(Colonize::Profession::HardyPioneer);
  pioneer.owner = 0;
  pioneer.x = 12;
  pioneer.y = 12;
  pioneer.setPioneerTools(100);
  pioneer.order = UnitActionSystem::kOrderBuildRoad;
  pioneer.turnsWorked = 2; // 2 + 1 = 3 -> completes immediately on advanceTurn (Hardy does 2/turn too)
  const int pIdx = state->addUnit(pioneer);

  auto clearTileAndStartRoad = [&](int tx, int ty) {
    Colonize::MapTile land{};
    land.full = 2; // Plains
    state->setTile(0, tx, ty, land);
    Colonize::MapTile layer1{};
    state->setTile(1, tx, ty, layer1);
    auto *u = state->getUnit(pIdx);
    u->x = static_cast<uint8_t>(tx);
    u->y = static_cast<uint8_t>(ty);
    u->order = UnitActionSystem::kOrderBuildRoad;
    u->turnsWorked = 2;
  };

  for (int job = 1; job <= 5; ++job) {
    clearTileAndStartRoad(12 + job, 12);
    TurnSystem::advanceTurn(*state, gameData);
    const auto *u = state->getUnit(pIdx);
    const uint8_t expectedTools = static_cast<uint8_t>(100 - job * 20);
    assert(u->getPioneerTools() == expectedTools);
    assert(u->order == UnitActionSystem::kOrderNone);
    assert((state->getTile(1, 12 + job, 12).full & 0x08) != 0);
    if (job < 5) {
      assert(u->type == static_cast<uint8_t>(Colonize::UnitType::Pioneer));
    } else {
      assert(u->type == static_cast<uint8_t>(Colonize::UnitType::Colonist));
      assert(u->profession ==
             static_cast<uint8_t>(Colonize::Profession::HardyPioneer));
    }
  }

  std::cout << "[PASS] test_pioneer_multi_job_tools_consumption" << std::endl;
}

void test_starvation_vanishing_and_colony_born_profession() {
  std::cout << "Testing starvation, pop-1 vanishing, and colony-born FreeColonist..." << std::endl;
  auto gameData = loadGameData();
  auto state = std::make_unique<GameState>();
  setSingleHumanPlayer(*state, 0);
  state->setDifficulty(Colonize::Difficulty::Conquistador);
  state->setReportFoodShortagesEnabled(true);
  state->getHeader().events.discoveryOfTheNewWorld = 1;
  state->getHeader().events.buildingAColony = 1;

  for (int y = 8; y <= 16; ++y) {
    for (int x = 8; x <= 16; ++x) {
      Colonize::MapTile t{};
      t.full = 2; // Plains
      state->setTile(0, x, y, t);
    }
  }
  // Arctic tile (0 food) for pop-1 vanish test at (14, 14)
  Colonize::MapTile arctic{};
  arctic.full = Colonize::TerrainFeature::Sea; // 0x18 Arctic
  state->setTile(0, 14, 14, arctic);

  // Colony 0: pop 3 on Plains, 0 outdoor farmers, stock food=0 -> center 5 - 6 = -1 food -> loses 1 citizen
  Colonize::ColonyData starveCol{};
  std::snprintf(starveCol.name, sizeof(starveCol.name), "Starveburg");
  starveCol.nation = 0;
  starveCol.x = 10;
  starveCol.y = 10;
  starveCol.population = 3;
  starveCol.stock[0] = 0;
  std::fill(std::begin(starveCol.tiles), std::end(starveCol.tiles), -1);
  starveCol.occupation[0] = 17;
  starveCol.occupation[1] = 17;
  starveCol.occupation[2] = 17;
  state->addColony(starveCol);

  // Colony 1: pop 1 on Arctic (0 food), stock food=0 -> 0 - 2 = -2 food -> vanishes (@VANISH)
  Colonize::ColonyData vanishCol{};
  std::snprintf(vanishCol.name, sizeof(vanishCol.name), "LostOutpost");
  vanishCol.nation = 0;
  vanishCol.x = 14;
  vanishCol.y = 14;
  vanishCol.population = 1;
  vanishCol.stock[0] = 0;
  std::fill(std::begin(vanishCol.tiles), std::end(vanishCol.tiles), -1);
  vanishCol.occupation[0] = 0;
  state->addColony(vanishCol);

  // Colony 2: pop 1 on Plains with food = 199 (+3 net food -> >= 200 -> spawns FreeColonist)
  Colonize::ColonyData boomCol{};
  std::snprintf(boomCol.name, sizeof(boomCol.name), "Boomtown");
  boomCol.nation = 0;
  boomCol.x = 10;
  boomCol.y = 14;
  boomCol.population = 1;
  boomCol.stock[0] = 199;
  std::fill(std::begin(boomCol.tiles), std::end(boomCol.tiles), -1);
  boomCol.occupation[0] = 17;
  state->addColony(boomCol);

  // Dummy human unit so LoseNoColonies does not fire unexpectedly
  Colonize::UnitData ship{};
  ship.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
  ship.owner = 0;
  ship.x = 2;
  ship.y = 2;
  state->addUnit(ship);

  auto result = TurnSystem::advanceTurn(*state, gameData);

  // Verify LostOutpost vanished and only Starveburg + Boomtown remain
  assert(state->getColonies().size() == 2);
  assert(std::string(state->getColonies()[0].name) == "Starveburg");
  assert(state->getColonies()[0].population == 2);
  assert(state->getColonies()[0].occupation[2] == 255);
  assert(std::string(state->getColonies()[1].name) == "Boomtown");

  bool sawVanish = false;
  bool sawFamine = false;
  bool sawBorn = false;
  for (const auto& a : result.alerts) {
    if (a.kind == TurnAlertKind::ColonyVanished) {
      assert(a.dialogName == "VANISH");
      assert(a.colonyIndex == -1);
      sawVanish = true;
    } else if (a.kind == TurnAlertKind::ColonyStarvation) {
      assert(a.colonyIndex == 0);
      sawFamine = true;
    } else if (a.kind == TurnAlertKind::NewColonistBorn) {
      assert(a.colonyIndex == 1); // Adjusted after removing index 1 (LostOutpost)!
      sawBorn = true;
    }
  }
  assert(sawVanish && sawFamine && sawBorn);

  // Verify spawned colony-born colonist is FreeColonist (19) with homeSettlementIdx == -1
  bool foundFreeBorn = false;
  for (const auto& u : state->getUnits()) {
    if (u.x == 10 && u.y == 14 &&
        u.type == static_cast<uint8_t>(Colonize::UnitType::Colonist)) {
      assert(u.profession == static_cast<uint8_t>(Colonize::Profession::FreeColonist));
      assert(u.homeSettlementIdx == -1);
      foundFreeBorn = true;
    }
  }
  assert(foundFreeBorn);
  std::cout << "[PASS] test_starvation_vanishing_and_colony_born_profession" << std::endl;
}

void test_native_contact_on_land_and_brave_move() {
  std::srand(12345);
  std::cout << "Testing Native Contact via Disembark, Ground Move & Brave Move..."
            << std::endl;
  auto gameData = loadGameData();

  auto makeLandState = [&]() {
    auto state = GameState::createNewGame(
        Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Tester",
        40, 40, true);
    setSingleHumanPlayer(*state, 0); // English
    for (int y = 0; y < 40; ++y) {
      for (int x = 0; x < 40; ++x) {
        Colonize::MapTile t{};
        t.full = 0x00; // Tundra land
        state->setTile(0, x, y, t);
        Colonize::MapTile cont{};
        cont.full = 0xF1; // Unowned continent 1
        state->setTile(2, x, y, cont);
      }
    }
    return state;
  };

  // 1. Disembarking directly into a coastal village sets EnteredIndianVillage
  // and reverts unit coords to water; checking the village tile (land) must still
  // trigger MeetingTheNatives for the ground unit, whereas the ship itself must not.
  {
    auto state = makeLandState();
    Colonize::MapTile waterTile{};
    waterTile.full = static_cast<uint8_t>(Colonize::TerrainFeature::Sea | 0x01);
    state->setTile(0, 10, 10, waterTile);

    Colonize::TribeData arawakVillage{};
    arawakVillage.nation = 6; // Arawak (normalized 2)
    arawakVillage.population = 3;
    arawakVillage.x = 11;
    arawakVillage.y = 10;
    state->getTribes().push_back(arawakVillage);
    auto l1 = state->getTile(1, 11, 10);
    l1.full |= 0x02;
    state->setTile(1, 11, 10, l1);

    Colonize::UnitData ship{};
    ship.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    ship.owner = 0;
    ship.x = 10;
    ship.y = 10;
    ship.moves = 0;
    const int shipIdx = state->addUnit(ship);

    Colonize::UnitData colonist{};
    colonist.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    colonist.owner = 0;
    colonist.x = 10;
    colonist.y = 10;
    colonist.order = UnitActionSystem::kOrderSentry;
    const int colIdx = state->addUnit(colonist);
    assert(MovementSystem::boardUnitOntoShip(*state, gameData, colIdx, shipIdx));

    // Ship at (10,10) must NOT trigger native milestone
    assert(!TurnSystem::checkMapExploreMilestones(*state, 10, 10, true).has_value());
    assert(state->getHeader().events.meetingTheNatives == 0);

    // Clear sentry to allow disembark move onto village
    state->getUnit(colIdx)->order = UnitActionSystem::kOrderNone;
    auto mres = MovementSystem::executeMove(*state, gameData, colIdx, 11, 10);
    assert(mres.status == MoveResultStatus::EnteredIndianVillage);
    assert(mres.villageIndex == 0);
    // Ground unit coords were reverted to water tile (10,10) by EnteredIndianVillage
    // and Pass-3 #17: remains aboard carrier ship!
    assert(state->getUnit(colIdx)->x == 10 && state->getUnit(colIdx)->y == 10);
    assert(MovementSystem::getCarrierUnitIndex(*state, gameData, colIdx) == shipIdx);
    // Checking the entered village tile (11,10) triggers MeetingTheNatives!
    const auto &v = state->getTribes()[mres.villageIndex];
    auto wc = TurnSystem::checkMapExploreMilestones(*state, v.x, v.y, false);
    assert(wc.has_value() && *wc == WoodcutEvent::MeetingTheNatives);
    assert(state->getHeader().events.meetingTheNatives == 1);
    assert((state->getIndianRelations(2)->meeting[0].met & 0x20) != 0);
  }

  // 2. checkNativeContactFromBraveMove:
  // - Brave moving adjacent to human ship on water -> nullopt
  // - Brave moving adjacent to human ground unit on land -> MeetingTheNatives
  // - Inca brave moving adjacent to human colony -> TheIncaNation
  {
    auto state = makeLandState();
    Colonize::MapTile waterTile{};
    waterTile.full = static_cast<uint8_t>(Colonize::TerrainFeature::Sea | 0x01);
    state->setTile(0, 10, 10, waterTile);

    Colonize::UnitData ship{};
    ship.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    ship.owner = 0;
    ship.x = 10;
    ship.y = 10;
    state->addUnit(ship);

    assert(!TurnSystem::checkNativeContactFromBraveMove(*state, gameData, 11, 10, 6).has_value());
    assert(state->getHeader().events.meetingTheNatives == 0);

    Colonize::UnitData soldier{};
    soldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    soldier.owner = 0;
    soldier.x = 15;
    soldier.y = 15;
    state->addUnit(soldier);

    auto wcBrave = TurnSystem::checkNativeContactFromBraveMove(*state, gameData, 16, 15, 6);
    assert(wcBrave.has_value() && *wcBrave == WoodcutEvent::MeetingTheNatives);
    assert(state->getHeader().events.meetingTheNatives == 1);
    assert((state->getIndianRelations(2)->meeting[0].met & 0x20) != 0);

    Colonize::ColonyData col{};
    std::snprintf(col.name, sizeof(col.name), "Jamestown");
    col.nation = 0;
    col.x = 25;
    col.y = 25;
    state->addColony(col);

    auto wcInca = TurnSystem::checkNativeContactFromBraveMove(*state, gameData, 24, 25, 4);
    assert(wcInca.has_value() && *wcInca == WoodcutEvent::TheIncaNation);
    assert(state->getHeader().events.theIncaNation == 1);
    assert((state->getIndianRelations(0)->meeting[0].met & 0x20) != 0);
  }

  // 3. AITurnManager::executeNativeTribeTurn emits woodcutEvents when a brave walks
  // adjacent to a human ground unit on land during the native turn.
  {
    auto state = makeLandState();
    // Place Arawak (tribeId=2, owner=6) village at (20,20) and a brave at (17,20),
    // and human soldier at (15,20), or brave 2 steps away so patrol/hostility moves within 1.
    // Even simpler: brave at (20,20) with home village at (20,20) has high patrol radius,
    // wait - put human colony + unit 2 tiles away from village at (22,20)? No, road bonus makes
    // deterministic move toward (18,20) where soldier sits at (17,20)!
    Colonize::TribeData village{};
    village.nation = 6; // Arawak (tribeId 2)
    village.population = 3;
    village.x = 20;
    village.y = 20;
    state->getTribes().push_back(village);

    // Block all neighbors of (20,20) except (19,20) with water so the brave
    // deterministically steps onto (19,20), adjacent to the soldier at (18,20).
    Colonize::MapTile water{};
    water.full = static_cast<uint8_t>(Colonize::TerrainFeature::Sea | 0x01);
    for (int dy = -1; dy <= 1; ++dy) {
      for (int dx = -1; dx <= 1; ++dx) {
        if ((dx == 0 && dy == 0) || (dx == -1 && dy == 0)) {
          continue;
        }
        state->setTile(0, 20 + dx, 20 + dy, water);
      }
    }
    auto l1Road = state->getTile(1, 19, 20);
    l1Road.full |= 0x08;
    state->setTile(1, 19, 20, l1Road);

    Colonize::UnitData brave{};
    brave.type = static_cast<uint8_t>(Colonize::UnitType::Brave);
    brave.owner = 6; // Arawak
    brave.x = 20;
    brave.y = 20;
    brave.homeSettlementIdx = 0;
    state->addUnit(brave);

    Colonize::UnitData soldier{};
    soldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    soldier.owner = 0;
    soldier.x = 18;
    soldier.y = 20;
    state->addUnit(soldier);

    AI::AITurnManager aiMgr;
    aiMgr.initializeDefaults(*state, gameData);
    AI::CollectingAIEventSink collector;
    auto rep = aiMgr.executeNativeTribeTurn(*state, gameData, 2, &collector);
    assert(rep.unitsMoved >= 1);
    assert(!rep.woodcutEvents.empty());
    assert(rep.woodcutEvents.front() == WoodcutEvent::MeetingTheNatives);
    assert(state->getHeader().events.meetingTheNatives == 1);
  }

  std::cout << "[PASS] test_native_contact_on_land_and_brave_move" << std::endl;
}

void test_building_colony_woodcut_before_colony_screen() {
  std::cout << "Testing BuildingAColony woodcut displays BEFORE ColonyScreen..."
            << std::endl;
  std::string assetsDir = ViceroyTest::getAssetsDirString();
  auto gameData = std::make_shared<Colonize::GameData>();
  assert(gameData->load(assetsDir));

  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 640, 400, 32, SDL_PIXELFORMAT_RGBA32);
  assert(surface != nullptr);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
  assert(renderer != nullptr);

  auto fontManager = std::make_shared<Viceroy::FontManager>();
  fontManager->setAssetsPath(assetsDir);
  fontManager->loadDefaultPalette();
  fontManager->loadStandardFonts();

  Viceroy::AssetManager assetManager;
  assetManager.initialize(renderer, assetsDir);
  assetManager.setDefaultPalette(fontManager->getPalette());

  Viceroy::LabelManager labelManager;
  labelManager.loadFromTextFile(gameData->getLabels());

  Viceroy::DialogManager dialogManager;
  dialogManager.loadFromTextFile(gameData->getGameText());

  Viceroy::DialogRenderer dialogRenderer(renderer, 640, 400);
  dialogRenderer.setPalette(fontManager->getPalette());
  dialogRenderer.setFontManager(fontManager);
  dialogRenderer.setAssetManager(&assetManager);

  Viceroy::SoundManager soundManager;

  Viceroy::ScreenManager screenManager;
  screenManager.setRenderer(renderer);
  screenManager.setDialogManager(&dialogManager);
  screenManager.setDialogRenderer(&dialogRenderer);
  screenManager.setLabelManager(&labelManager);
  screenManager.setAssetManager(&assetManager);
  screenManager.setSoundManager(&soundManager);
  screenManager.setGameData(gameData);
  screenManager.setFontManager(fontManager);
  screenManager.setPalette(fontManager->getPalette());
  screenManager.setAssetsPath(assetsDir);

  auto state = GameState::createNewGame(
      Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Tester",
      40, 40, true);
  setSingleHumanPlayer(*state, 0);
  state->setTutorialHintsEnabled(false); // Suppress tutorial popups
  assert(state->isBackgroundMusicEnabled());
  assert(state->isEventMusicEnabled());
  assert(state->isSoundEffectsEnabled());
  assert(state->getHeader().events.buildingAColony == 0);

  Colonize::MapTile land{};
  land.full = 0x02; // Plains
  Colonize::MapTile water{};
  water.full = Colonize::TerrainFeature::Sea | 0x01; // Ocean
  for (int y = 0; y < 40; ++y) {
    for (int x = 0; x < 40; ++x) {
      state->setTile(0, x, y, land);
      Colonize::MapTile l2{};
      l2.full = 0xF1; // Unowned continent 1
      state->setTile(2, x, y, l2);
    }
  }
  state->setTile(0, 11, 10, water); // Coastal adjacent water for colony 1
  state->setTile(0, 21, 10, water); // Coastal adjacent water for colony 2

  Colonize::UnitData founder1{};
  founder1.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
  founder1.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
  founder1.owner = 0;
  founder1.x = 10;
  founder1.y = 10;
  founder1.moves = 0;
  const int f1Idx = state->addUnit(founder1);

  Colonize::UnitData founder2{};
  founder2.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
  founder2.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
  founder2.owner = 0;
  founder2.x = 20;
  founder2.y = 10;
  founder2.moves = 0;
  const int f2Idx = state->addUnit(founder2);

  state->setActiveUnitIndex(f1Idx);

  auto gsPtr = std::make_unique<GameScreen>(std::move(state));
  GameScreen *gameScreen = gsPtr.get();
  screenManager.setRootScreen(std::move(gsPtr));
  screenManager.applyPendingTransitions();
  assert(soundManager.isBackgroundMusicEnabled());
  assert(soundManager.isEventMusicEnabled());
  assert(soundManager.isSoundEffectsEnabled());

  auto sendKey = [&](SDL_Keycode sym) {
    SDL_Event ev{};
    ev.type = SDL_KEYDOWN;
    ev.key.keysym.sym = sym;
    screenManager.handleEvent(ev);
  };

  // 1. Press 'b' to open colony naming dialog, then Return to build first colony
  sendKey(SDLK_b);
  assert(gameScreen->hasActiveDialog());
  sendKey(SDLK_RETURN);

  // BuildingAColony woodcut must appear BEFORE ColonyScreen!
  assert(gameScreen->getGameState()->getHeader().events.buildingAColony == 1);
  assert(gameScreen->getGameState()->getColonies().size() == 1);
  assert(dynamic_cast<WoodcutScreen *>(screenManager.getCurrentScreen()) !=
         nullptr);
  assert(dynamic_cast<ColonyScreen *>(screenManager.getCurrentScreen()) ==
         nullptr);

  // 2. Dismissing the woodcut opens ColonyScreen for the newly built colony
  sendKey(SDLK_RETURN);
  assert(dynamic_cast<ColonyScreen *>(screenManager.getCurrentScreen()) !=
         nullptr);

  // 3. Close ColonyScreen (ESC), select second colonist (shifted to index 0 after founder1 was consumed),
  // build second colony: must open ColonyScreen directly without re-triggering WoodcutScreen
  sendKey(SDLK_ESCAPE);
  assert(screenManager.getCurrentScreen() == gameScreen);
  int remainingFounderIdx = -1;
  const auto &unitsAfterFirst = gameScreen->getGameState()->getUnits();
  for (int i = 0; i < static_cast<int>(unitsAfterFirst.size()); ++i) {
    if (unitsAfterFirst[i].type != 0xFF && unitsAfterFirst[i].x == 20 &&
        unitsAfterFirst[i].y == 10) {
      remainingFounderIdx = i;
      break;
    }
  }
  assert(remainingFounderIdx >= 0);
  (void)f2Idx;
  gameScreen->getGameState()->setActiveUnitIndex(remainingFounderIdx);
  sendKey(SDLK_b);
  assert(gameScreen->hasActiveDialog());
  sendKey(SDLK_RETURN);
  assert(gameScreen->getGameState()->getColonies().size() == 2);
  assert(dynamic_cast<ColonyScreen *>(screenManager.getCurrentScreen()) !=
         nullptr);

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
  std::cout << "[PASS] test_building_colony_woodcut_before_colony_screen"
            << std::endl;
}

void test_section1_dialog_and_placeholder_fixes() {
  std::cout << "Testing Section 1 Dialog, Mouse & Placeholder Fixes..."
            << std::endl;

  auto gameData = std::make_shared<Colonize::GameData>(loadGameData());

  SDL_Surface *surface = SDL_CreateRGBSurface(0, 1280, 720, 32, 0, 0, 0, 0);
  assert(surface != nullptr);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
  assert(renderer != nullptr);

  auto fontManager = std::make_shared<Viceroy::FontManager>();
  const std::string assetsDir = ViceroyTest::getAssetsDirString();
  fontManager->setAssetsPath(assetsDir);
  fontManager->loadDefaultPalette();
  fontManager->loadStandardFonts();

  Viceroy::AssetManager assetManager;
  assetManager.initialize(renderer, assetsDir);
  assetManager.setDefaultPalette(fontManager->getPalette());

  Viceroy::LabelManager labelManager;
  labelManager.loadFromTextFile(gameData->getLabels());

  Viceroy::DialogManager dialogManager;
  dialogManager.loadFromTextFile(gameData->getGameText());

  // 1. DialogRenderer explicit viewport size is preserved even when SDL viewport is full window
  {
    Viceroy::DialogRenderer dr(renderer, 1280, 720);
    dr.setPalette(fontManager->getPalette());
    dr.setFontManager(fontManager);
    dr.setAssetManager(&assetManager);

    SDL_RenderSetViewport(renderer, nullptr);
    dr.setViewportSize(640, 400, 2.0f, 2.0f);

    Viceroy::DialogSpec spec;
    spec.name = "SELECTPROJECT";
    spec.width = 194;
    spec.smallFont = true;
    spec.lines = {"Select An Item To Build"};
    {
      Viceroy::DialogSpec::Option opt0;
      opt0.text = "(No Production)";
      spec.options.push_back(opt0);
      Viceroy::DialogSpec::Option opt1;
      opt1.text = "DOCK";
      spec.options.push_back(opt1);
    }
    Viceroy::Dialog dlg(spec);

    const auto *font = fontManager->getSmallFont();
    assert(font != nullptr);
    const auto layout = dr.calculateDialogLayout(dlg, *font);
    assert(layout.dialogX + layout.dialogWidth <= 640);
    assert(layout.dialogY + layout.dialogHeight <= 400);

    int hitX = layout.dialogX + layout.dialogWidth / 2;
    int hitY = -1;
    for (int y = layout.dialogY; y < layout.dialogY + layout.dialogHeight; ++y) {
      auto hit = dr.getOptionIndexAtPoint(dlg, hitX, y);
      if (hit.has_value() && *hit == 1) {
        hitY = y;
        break;
      }
    }
    assert(hitY >= 0);
    assert(dr.isPointInDialog(dlg, hitX, hitY));
    auto hitOpt = dr.getOptionIndexAtPoint(dlg, hitX, hitY);
    assert(hitOpt.has_value() && *hitOpt == 1);
  }

  auto findOptionPoint = [](Viceroy::DialogRenderer &dr,
                            const Viceroy::Dialog &dlg,
                            const Colonize::Font &font,
                            int targetOpt) -> SDL_Point {
    const auto layout = dr.calculateDialogLayout(dlg, font);
    const int x = layout.dialogX + layout.dialogWidth / 2;
    for (int y = layout.dialogY; y < layout.dialogY + layout.dialogHeight; ++y) {
      auto hit = dr.getOptionIndexAtPoint(dlg, x, y);
      if (hit.has_value() && *hit == targetOpt) {
        return SDL_Point{x, y};
      }
    }
    assert(false && "Failed to find option hit point in dialog");
    return SDL_Point{0, 0};
  };

  // 2. Clicking options in sub-screen dialogs (ColonyScreen & EuropeScreen) activates instead of dismissing
  {
    Viceroy::DialogRenderer dialogRenderer(renderer, 1280, 720);
    dialogRenderer.setPalette(fontManager->getPalette());
    dialogRenderer.setFontManager(fontManager);
    dialogRenderer.setAssetManager(&assetManager);

    Viceroy::ScreenManager screenManager;
    screenManager.setRenderer(renderer);
    screenManager.setDialogManager(&dialogManager);
    screenManager.setDialogRenderer(&dialogRenderer);
    screenManager.setLabelManager(&labelManager);
    screenManager.setAssetManager(&assetManager);
    screenManager.setGameData(gameData);
    screenManager.setFontManager(fontManager);
    screenManager.setPalette(fontManager->getPalette());
    screenManager.setAssetsPath(assetsDir);

    auto state = GameState::createNewGame(
        Colonize::Difficulty::Discoverer, Colonize::Nation::Spanish, "Cortes",
        40, 40, true);
    setSingleHumanPlayer(*state, 2);
    state->setTutorialHintsEnabled(false);

    Colonize::MapTile land{};
    land.full = 0x02;
    Colonize::MapTile water{};
    water.full = Colonize::TerrainFeature::Sea | 0x01;
    for (int y = 0; y < 40; ++y) {
      for (int x = 0; x < 40; ++x) {
        state->setTile(0, x, y, land);
        Colonize::MapTile l2{};
        l2.full = 0xF1;
        state->setTile(2, x, y, l2);
      }
    }
    state->setTile(0, 11, 10, water);

    Colonize::ColonyData col{};
    std::snprintf(col.name, sizeof(col.name), "Isabella");
    col.nation = 2;
    col.x = 10;
    col.y = 10;
    col.population = 1;
    col.occupation[0] = 0;
    col.profession[0] = 0;
    std::memset(col.tiles, -1, sizeof(col.tiles));
    col.tiles[0] = 0;
    col.buildingInProduction = 255;
    state->addColony(col);

    Colonize::UnitData ship{};
    ship.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    ship.owner = 2;
    ship.x = 238; // Europe Harbor for Spanish (236 + 2)
    ship.y = 238;
    const int shipIdx = state->addUnit(ship);

    auto gsPtr = std::make_unique<GameScreen>(std::move(state));
    GameScreen *gameScreen = gsPtr.get();
    screenManager.setRootScreen(std::move(gsPtr));
    screenManager.applyPendingTransitions();

    // 2a. ColonyScreen construction menu click selects building instead of dismissing
    gameScreen->openColonyScreen(0, 2);
    screenManager.applyPendingTransitions();
    auto *colonyScreen =
        dynamic_cast<ColonyScreen *>(screenManager.getCurrentScreen());
    assert(colonyScreen != nullptr);
    colonyScreen->openConstructionDialog(0);
    assert(colonyScreen->getActiveDialog() != nullptr);

    screenManager.render(renderer); // Ends with SDL_RenderSetViewport(renderer, nullptr)

    const SDL_Rect colonyVp = screenManager.getViewportForScreen(*colonyScreen);
    dialogRenderer.setViewportSize(
        colonyVp.w, colonyVp.h, screenManager.getScaleXForScreen(*colonyScreen),
        screenManager.getScaleYForScreen(*colonyScreen));
    const auto *smallFont = fontManager->getSmallFont();
    assert(smallFont != nullptr);
    const SDL_Point cPt = findOptionPoint(
        dialogRenderer, *colonyScreen->getActiveDialog(), *smallFont, 1);
    const int cWinX = colonyVp.x + cPt.x;
    const int cWinY = colonyVp.y + cPt.y;

    SDL_Event md{};
    md.type = SDL_MOUSEBUTTONDOWN;
    md.button.button = SDL_BUTTON_LEFT;
    md.button.x = cWinX;
    md.button.y = cWinY;
    screenManager.handleEvent(md);
    SDL_Event mu{};
    mu.type = SDL_MOUSEBUTTONUP;
    mu.button.button = SDL_BUTTON_LEFT;
    mu.button.x = cWinX;
    mu.button.y = cWinY;
    screenManager.handleEvent(mu);

    assert(colonyScreen->getActiveDialog() == nullptr);
    assert(gameScreen->getGameState()->getColonies()[0].buildingInProduction != 255);

    screenManager.popScreen();
    screenManager.applyPendingTransitions();

    // 2b. EuropeScreen SAILAWAY dialog click acknowledges choice instead of dismissing
    auto euroPtr = std::make_unique<EuropeScreen>(gameScreen->getGameState());
    EuropeScreen *euroScreen = euroPtr.get();
    screenManager.pushScreen(std::move(euroPtr));
    screenManager.applyPendingTransitions();
    euroScreen->openSailToAmericaDialog(shipIdx);
    assert(euroScreen->getActiveDialog() != nullptr);
    screenManager.render(renderer);

    const SDL_Rect euroVp = screenManager.getViewportForScreen(*euroScreen);
    dialogRenderer.setViewportSize(
        euroVp.w, euroVp.h, screenManager.getScaleXForScreen(*euroScreen),
        screenManager.getScaleYForScreen(*euroScreen));
    const auto *normFont = fontManager->getNormalFont();
    assert(normFont != nullptr);
    const SDL_Point ePt = findOptionPoint(
        dialogRenderer, *euroScreen->getActiveDialog(), *normFont, 0);
    const int eWinX = euroVp.x + ePt.x;
    const int eWinY = euroVp.y + ePt.y;

    md.button.x = eWinX;
    md.button.y = eWinY;
    screenManager.handleEvent(md);
    mu.button.x = eWinX;
    mu.button.y = eWinY;
    screenManager.handleEvent(mu);

    assert(euroScreen->getActiveDialog() == nullptr);
    assert(gameScreen->getGameState()->getUnit(shipIdx)->getEuropeTransitState() ==
           Colonize::EuropeTransitState::BoundForAmerica);

    screenManager.popScreen();
    screenManager.applyPendingTransitions();
  }

  // 3. @REBELMAJORITY / @REBELUNANIMOUS placeholders + %% unescaping
  {
    auto state = GameState::createNewGame(
        Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Tester",
        40, 40, true);
    setSingleHumanPlayer(*state, 0);
    state->setTutorialHintsEnabled(false);
    state->setAutosaveEnabled(false);
    state->getHeader().events.buildingAColony = 1;

    Colonize::MapTile land{};
    land.full = 0x02; // Plains
    state->setTile(0, 10, 10, land);

    Colonize::ColonyData col{};
    std::snprintf(col.name, sizeof(col.name), "Jamestown");
    col.nation = 0;
    col.x = 10;
    col.y = 10;
    col.population = 1;
    col.buildings.townHall = 1;
    col.occupation[0] = 17; // Statesman
    col.profession[0] = 0;
    col.stock[0] = 20;
    col.rebelDivisor = 20;
    col.rebelDividend = 9; // 45% SoL pre-turn -> crosses 50% on turn advance
    std::memset(col.tiles, -1, sizeof(col.tiles));
    state->addColony(col);

    auto turnRes = TurnSystem::advanceTurn(*state, *gameData);
    bool foundMajority = false;
    for (const auto &a : turnRes.alerts) {
      if (a.kind == TurnAlertKind::RebelMajority) {
        foundMajority = true;
        assert(a.dialogName == "REBELMAJORITY");
        assert(a.placeholderNumber0 >= 50);
        assert(!a.placeholderString1.empty());

        auto dlg = dialogManager.createDialog(a.dialogName);
        assert(dlg != nullptr);
        dlg->setPlaceholder("%STRING0", a.placeholderString0);
        dlg->setPlaceholder("%STRING1", a.placeholderString1);
        dlg->setPlaceholder("%NUMBER0%%",
                            std::to_string(a.placeholderNumber0) + "%");
        dlg->setPlaceholder("%NUMBER0", std::to_string(a.placeholderNumber0));
        std::string fullText;
        for (const auto &l : dlg->getProcessedLines()) {
          fullText += l.getPlainText() + " ";
        }
        assert(fullText.find("%NUMBER0") == std::string::npos);
        assert(fullText.find("%STRING1") == std::string::npos);
        assert(fullText.find("%%") == std::string::npos);
        assert(fullText.find(a.placeholderString1) != std::string::npos);
        assert(fullText.find(std::to_string(a.placeholderNumber0) + "%") !=
               std::string::npos);
      }
    }
    assert(foundMajority);

    // Also verify literal %% unescaping when placeholders are empty (e.g. REBELUNANIMOUS)
    auto unanDlg = dialogManager.createDialog("REBELUNANIMOUS");
    assert(unanDlg != nullptr);
    std::string unanText;
    for (const auto &l : unanDlg->getProcessedLines()) {
      unanText += l.getPlainText() + " ";
    }
    assert(unanText.find("100%") != std::string::npos);
    assert(unanText.find("%%") == std::string::npos);
  }

  // 4. @WHICHFREEDOM right-click opens Colonizopedia & returns, and @FREEDOM is optionless
  {
    Viceroy::DialogRenderer dialogRenderer(renderer, 1280, 720);
    dialogRenderer.setPalette(fontManager->getPalette());
    dialogRenderer.setFontManager(fontManager);
    dialogRenderer.setAssetManager(&assetManager);

    Viceroy::ScreenManager screenManager;
    screenManager.setRenderer(renderer);
    screenManager.setDialogManager(&dialogManager);
    screenManager.setDialogRenderer(&dialogRenderer);
    screenManager.setLabelManager(&labelManager);
    screenManager.setAssetManager(&assetManager);
    screenManager.setGameData(gameData);
    screenManager.setFontManager(fontManager);
    screenManager.setPalette(fontManager->getPalette());
    screenManager.setAssetsPath(assetsDir);

    auto state = GameState::createNewGame(
        Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Tester",
        40, 40, true);
    setSingleHumanPlayer(*state, 0);
    state->setTutorialHintsEnabled(false);
    state->setAutosaveEnabled(false);
    state->getHeader().events.buildingAColony = 1;

    Colonize::MapTile land{};
    land.full = 0x02;
    state->setTile(0, 10, 10, land);

    // Trigger @WHICHFREEDOM via sufficient bells on a colony and endTurn()
    Colonize::ColonyData col{};
    std::snprintf(col.name, sizeof(col.name), "Plymouth");
    col.nation = 0;
    col.x = 10;
    col.y = 10;
    col.population = 1;
    col.buildings.townHall = 1;
    col.occupation[0] = 17;
    col.stock[0] = 20;
    std::memset(col.tiles, -1, sizeof(col.tiles));
    state->addColony(col);
    state->setLibertyBellsTotal(Colonize::Nation::English, 100);

    auto gsPtr = std::make_unique<GameScreen>(std::move(state));
    GameScreen *gameScreen = gsPtr.get();
    screenManager.setRootScreen(std::move(gsPtr));
    screenManager.applyPendingTransitions();

    auto advanceToDialog = [&](const std::string &targetName) {
      for (int guard = 0; guard < 64; ++guard) {
        if (gameScreen->isProcessingAITurn()) {
          screenManager.update(0.1f);
          continue;
        }
        if (screenManager.getCurrentScreen() == gameScreen &&
            gameScreen->hasActiveDialog() &&
            gameScreen->getActiveDialog()->getName() == targetName) {
          return;
        }
        if (screenManager.getCurrentScreen() != gameScreen ||
            gameScreen->hasActiveDialog()) {
          SDL_Event dismissKey{};
          dismissKey.type = SDL_KEYDOWN;
          dismissKey.key.keysym.sym = SDLK_RETURN;
          screenManager.handleEvent(dismissKey);
          continue;
        }
        break;
      }
    };

    gameScreen->endTurn();
    advanceToDialog("WHICHFREEDOM");
    assert(gameScreen->hasActiveDialog());
    assert(gameScreen->getActiveDialog()->getName() == "WHICHFREEDOM");
    auto candidates = CongressSystem::getEligibleCandidates(
        *gameScreen->getGameState(), Colonize::Nation::English, *gameData);
    assert(!candidates.empty());

    screenManager.render(renderer);
    const SDL_Rect gsVp = screenManager.getViewportForScreen(*gameScreen);
    dialogRenderer.setViewportSize(
        gsVp.w, gsVp.h, screenManager.getScaleXForScreen(*gameScreen),
        screenManager.getScaleYForScreen(*gameScreen));
    const auto *normFont = fontManager->getNormalFont();
    assert(normFont != nullptr);
    const SDL_Point wfPt = findOptionPoint(
        dialogRenderer, *gameScreen->getActiveDialog(), *normFont, 0);

    SDL_Event rc{};
    rc.type = SDL_MOUSEBUTTONDOWN;
    rc.button.button = SDL_BUTTON_RIGHT;
    rc.button.x = gsVp.x + wfPt.x;
    rc.button.y = gsVp.y + wfPt.y;
    screenManager.handleEvent(rc);

    auto *pedia =
        dynamic_cast<ColonizopediaScreen *>(screenManager.getCurrentScreen());
    assert(pedia != nullptr);
    assert(pedia->getCurrentCategory() == ColonizopediaCategory::FoundingFathers);
    assert(pedia->getCurrentTopicIndex() == static_cast<int>(candidates[0]));

    // Exit Colonizopedia back to @WHICHFREEDOM
    SDL_Event esc{};
    esc.type = SDL_KEYDOWN;
    esc.key.keysym.sym = SDLK_ESCAPE;
    screenManager.handleEvent(esc); // Article -> topic list
    screenManager.handleEvent(esc); // Topic list -> pop back to GameScreen
    assert(screenManager.getCurrentScreen() == gameScreen);
    assert(gameScreen->hasActiveDialog());
    assert(gameScreen->getActiveDialog()->getName() == "WHICHFREEDOM");

    // Nominate candidate 0, then trigger election -> @FREEDOM must be optionless
    SDL_Event choose{};
    choose.type = SDL_KEYDOWN;
    choose.key.keysym.sym = SDLK_RETURN;
    screenManager.handleEvent(choose);

    const int needed =
        CongressSystem::calculateBellsRequired(*gameScreen->getGameState(),
                                               Colonize::Nation::English);
    gameScreen->getGameState()->setLibertyBellsTotal(
        Colonize::Nation::English, static_cast<uint32_t>(needed + 10));
    gameScreen->endTurn();
    advanceToDialog("FREEDOM");
    assert(gameScreen->hasActiveDialog());
    assert(gameScreen->getActiveDialog()->getName() == "FREEDOM");
    assert(gameScreen->getActiveDialog()->getOptions().empty());
    // Dismissing optionless @FREEDOM clears the dialog cleanly
    screenManager.handleEvent(choose);
    assert(!gameScreen->hasActiveDialog() ||
           gameScreen->getActiveDialog()->getName() != "FREEDOM");
  }

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
  std::cout << "[PASS] test_section1_dialog_and_placeholder_fixes" << std::endl;
}

void test_section2_audio_and_music_fixes() {
  std::cout << "Testing Section 2 Audio & Music Fixes..." << std::endl;

  auto gameData = std::make_shared<Colonize::GameData>(loadGameData());
  const std::string assetsDir = ViceroyTest::getAssetsDirString();

  // 1. SoundManager::disableMidiReverbInBuffer zeroes all CC 91 (Reverb) while preserving SMF structure
  {
    Colonize::Gsound gsound(assetsDir + "/GSOUND.COL");
    assert(gsound.isLoaded());
    for (Colonize::MusicId trackId :
         {Colonize::MusicId::BirdSong, Colonize::MusicId::OpeningVoyage,
          Colonize::MusicId::KingAudience, Colonize::MusicId::Tenochtitlan}) {
      auto midi = gsound.createStandardMidi(trackId);
      const size_t origSize = midi.size();
      assert(origSize >= 14);

      SoundManager::disableMidiReverbInBuffer(midi);
      assert(midi.size() == origSize);

      // Parse SMF tracks and verify every CC 91 has value 0 and notes remain
      uint32_t hdrLen = (static_cast<uint32_t>(midi[4]) << 24) |
                        (static_cast<uint32_t>(midi[5]) << 16) |
                        (static_cast<uint32_t>(midi[6]) << 8) |
                        static_cast<uint32_t>(midi[7]);
      size_t pos = 8 + hdrLen;
      int cc91Count = 0;
      int noteOnCount = 0;
      while (pos + 8 <= midi.size()) {
        const bool isMTrk = (midi[pos] == 'M' && midi[pos + 1] == 'T' &&
                             midi[pos + 2] == 'r' && midi[pos + 3] == 'k');
        uint32_t len = (static_cast<uint32_t>(midi[pos + 4]) << 24) |
                       (static_cast<uint32_t>(midi[pos + 5]) << 16) |
                       (static_cast<uint32_t>(midi[pos + 6]) << 8) |
                       static_cast<uint32_t>(midi[pos + 7]);
        size_t p = pos + 8;
        size_t end = std::min(midi.size(), p + static_cast<size_t>(len));
        if (isMTrk) {
          uint8_t running = 0;
          while (p < end) {
            while (p < end && (midi[p++] & 0x80) != 0) {}
            if (p >= end) break;
            uint8_t st = midi[p];
            if (st & 0x80) {
              ++p;
              if (st < 0xF0) running = st;
              else if (st < 0xF8) running = 0;
            } else {
              st = running;
            }
            if (st == 0xFF) {
              ++p;
              uint32_t mlen = 0;
              while (p < end) {
                uint8_t c = midi[p++];
                mlen = (mlen << 7) | (c & 0x7F);
                if ((c & 0x80) == 0) break;
              }
              p += mlen;
            } else if (st == 0xF0 || st == 0xF7) {
              uint32_t slen = 0;
              while (p < end) {
                uint8_t c = midi[p++];
                slen = (slen << 7) | (c & 0x7F);
                if ((c & 0x80) == 0) break;
              }
              p += slen;
            } else if ((st & 0xF0) == 0xC0 || (st & 0xF0) == 0xD0) {
              ++p;
            } else if (st >= 0x80 && st <= 0xEF) {
              if ((st & 0xF0) == 0xB0 && midi[p] == 91) {
                assert(midi[p + 1] == 0);
                ++cc91Count;
              } else if ((st & 0xF0) == 0x90) {
                ++noteOnCount;
              }
              p += 2;
            } else {
              break;
            }
          }
        }
        pos = end;
      }
      assert(cc91Count > 0);
      assert(noteOnCount > 0);
    }

    // Pass-2 #12: HolyCityChime lacks native 0xC2 reverb; disableMidiReverbInBuffer must
    // inject CC 91 = 0 on its active channel (extending the MTrk buffer by +4 bytes).
    {
      auto midi = gsound.createStandardMidi(Colonize::MusicId::HolyCityChime);
      const size_t origSize = midi.size();
      assert(origSize >= 14);
      SoundManager::disableMidiReverbInBuffer(midi);
      assert(midi.size() == origSize + 4);

      uint32_t trkLen =
          (static_cast<uint32_t>(midi[18]) << 24) |
          (static_cast<uint32_t>(midi[19]) << 16) |
          (static_cast<uint32_t>(midi[20]) << 8) |
          static_cast<uint32_t>(midi[21]);
      assert(22 + trkLen <= midi.size());
      assert(midi[22] == 0x00 && (midi[23] & 0xF0) == 0xB0 &&
             midi[24] == 91 && midi[25] == 0);
    }
  }

  SDL_Surface *surface = SDL_CreateRGBSurface(0, 640, 400, 32, 0, 0, 0, 0);
  assert(surface != nullptr);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
  assert(renderer != nullptr);

  auto fontManager = std::make_shared<Viceroy::FontManager>();
  fontManager->setAssetsPath(assetsDir);
  fontManager->loadDefaultPalette();
  fontManager->loadStandardFonts();

  Viceroy::AssetManager assetManager;
  assetManager.initialize(renderer, assetsDir);
  assetManager.setDefaultPalette(fontManager->getPalette());

  Viceroy::LabelManager labelManager;
  labelManager.loadFromTextFile(gameData->getLabels());

  Viceroy::DialogManager dialogManager;
  dialogManager.loadFromTextFile(gameData->getGameText());

  Viceroy::DialogRenderer dialogRenderer(renderer, 640, 400);
  dialogRenderer.setPalette(fontManager->getPalette());
  dialogRenderer.setFontManager(fontManager);
  dialogRenderer.setAssetManager(&assetManager);

  Viceroy::SoundManager soundManager;
  soundManager.setMasterVolume(0.0f); // Silent during automated test execution
  const bool audioReady = soundManager.initialize(assetsDir);
  soundManager.setMasterVolume(0.0f);

  // Music echo (GM reverb) defaults to true and syncs from ClientConfig
  assert(soundManager.isMusicEchoEnabled() == true);
  {
    Viceroy::ClientConfig echoCfg;
    assert(echoCfg.isMusicEchoEnabled() == true);
    echoCfg.setMusicEchoEnabled(false);
    echoCfg.setMasterVolumePercent(0);
    soundManager.syncFromClientConfig(echoCfg);
    assert(soundManager.isMusicEchoEnabled() == false);
    echoCfg.setMusicEchoEnabled(true);
    soundManager.syncFromClientConfig(echoCfg);
    assert(soundManager.isMusicEchoEnabled() == true);
  }

  Viceroy::ScreenManager screenManager;
  screenManager.setRenderer(renderer);
  screenManager.setDialogManager(&dialogManager);
  screenManager.setDialogRenderer(&dialogRenderer);
  screenManager.setLabelManager(&labelManager);
  screenManager.setAssetManager(&assetManager);
  screenManager.setSoundManager(&soundManager);
  screenManager.setGameData(gameData);
  screenManager.setFontManager(fontManager);
  screenManager.setPalette(fontManager->getPalette());
  screenManager.setAssetsPath(assetsDir);

  if (audioReady) {
    // 2. MainMenuScreen plays Tenochtitlan on enter & resumes it after OpeningCinematicScreen
    screenManager.pushScreen(std::make_unique<MainMenuScreen>());
    screenManager.applyPendingTransitions();
    assert(soundManager.isMusicPlaying());
    assert(soundManager.getCurrentMusicTrack() == Colonize::MusicId::Tenochtitlan);

    screenManager.pushScreen(std::make_unique<OpeningCinematicScreen>());
    screenManager.applyPendingTransitions();
    assert(soundManager.isMusicPlaying());
    assert(soundManager.getCurrentMusicTrack() == Colonize::MusicId::OpeningVoyage);

    screenManager.popScreen();
    screenManager.applyPendingTransitions();
    assert(soundManager.isMusicPlaying());
    assert(soundManager.getCurrentMusicTrack() == Colonize::MusicId::Tenochtitlan);

    // 3. Rapid track switches enforce single active song and clean stop
    soundManager.playMusic(Colonize::MusicId::BirdSong, true);
    assert(soundManager.isMusicPlaying());
    assert(soundManager.getCurrentMusicTrack() == Colonize::MusicId::BirdSong);
    soundManager.playEventMusic(Colonize::MusicId::FountainOfYouth);
    assert(soundManager.isMusicPlaying());
    assert(soundManager.getCurrentMusicTrack() == Colonize::MusicId::FountainOfYouth);
    soundManager.playManualTrack(Colonize::MusicId::Cornwall);
    assert(soundManager.isMusicPlaying());
    assert(soundManager.getCurrentMusicTrack() == Colonize::MusicId::Cornwall);
    soundManager.stopMusic();
    assert(!soundManager.isMusicPlaying());
    assert(soundManager.getCurrentMusicTrack() == Colonize::MusicId::None);

    // Pass-3 #5: Unmuting via setBackgroundMusicEnabled(true) resumes paused music
    soundManager.playMusic(Colonize::MusicId::BirdSong, true);
    soundManager.setMusicMuted(true);
    assert(soundManager.isMusicPaused());
    soundManager.setBackgroundMusicEnabled(true);
    assert(!soundManager.isMusicPaused());
    soundManager.stopMusic();
  }

  // 4. Moving a Dragoon does NOT play CavalryGallop SFX
  {
    auto state = GameState::createNewGame(
        Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Tester",
        40, 40, true);
    setSingleHumanPlayer(*state, 0);
    state->setTutorialHintsEnabled(false);
    state->setAutosaveEnabled(false);

    Colonize::MapTile land{};
    land.full = 0x02;
    for (int y = 0; y < 40; ++y) {
      for (int x = 0; x < 40; ++x) {
        state->setTile(0, x, y, land);
        Colonize::MapTile l2{};
        l2.full = 0xF1;
        state->setTile(2, x, y, l2);
      }
    }

    Colonize::UnitData dragoon{};
    dragoon.type = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
    dragoon.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    dragoon.owner = 0;
    dragoon.x = 10;
    dragoon.y = 10;
    dragoon.moves = 0;
    const int dIdx = state->addUnit(dragoon);
    state->setActiveUnitIndex(dIdx);

    auto gsPtr = std::make_unique<GameScreen>(std::move(state));
    GameScreen *gameScreen = gsPtr.get();
    screenManager.setRootScreen(std::move(gsPtr));
    screenManager.applyPendingTransitions();

    soundManager.stopAllSounds();
    SDL_Event moveRight{};
    moveRight.type = SDL_KEYDOWN;
    moveRight.key.keysym.sym = SDLK_RIGHT;
    screenManager.handleEvent(moveRight);
    assert(gameScreen->isUnitMoveAnimating());
    if (audioReady) {
      assert(!soundManager.isSoundPlaying(Colonize::SoundId::CavalryGallop));
    }
  }

  soundManager.shutdown();
  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
  std::cout << "[PASS] test_section2_audio_and_music_fixes" << std::endl;
}

static void test_section6_europe_voyage_and_ui_fixes() {
  std::cout << "Testing Section 6 Europe Screen, Voyages & Immigration Fixes..."
            << std::endl;

  auto gameData = std::make_shared<Colonize::GameData>(loadGameData());
  const std::string assetsDir = ViceroyTest::getAssetsDirString();

  SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(
      0, 320, 200, 32, SDL_PIXELFORMAT_ARGB8888);
  assert(surface != nullptr);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
  assert(renderer != nullptr);

  auto fontManager = std::make_shared<Viceroy::FontManager>();
  fontManager->setAssetsPath(assetsDir);
  fontManager->loadDefaultPalette();
  fontManager->loadStandardFonts();

  Viceroy::AssetManager assetManager;
  assetManager.initialize(renderer, assetsDir);
  assetManager.setDefaultPalette(fontManager->getPalette());

  Viceroy::LabelManager labelManager;
  labelManager.loadFromTextFile(gameData->getLabels());

  Viceroy::DialogManager dialogManager;
  dialogManager.loadFromTextFile(gameData->getGameText());

  Viceroy::DialogRenderer dialogRenderer(renderer, 320, 200);
  dialogRenderer.setPalette(fontManager->getPalette());
  dialogRenderer.setFontManager(fontManager);
  dialogRenderer.setAssetManager(&assetManager);

  Viceroy::SoundManager soundManager;
  soundManager.setMasterVolume(0.0f);

  // 1. Bugs #20 & #23: ExpectedSoonInEurope -> InPort emits CargoFromNewWorld on arrival with cargo,
  //    adjusts ShipArrivedEurope.targetUnitIndex when Treasure is liquidated, skips Trade Route ships,
  //    and opens EuropeScreen focused on the arriving ship.
  {
    auto statePtr = GameState::createNewGame(Colonize::Difficulty::Discoverer,
                                             Colonize::Nation::English, "Tester");
    auto &state = *statePtr;
    state.getUnits().clear();
    state.setCrosses(Colonize::Nation::English, 0);

    // Index 0: Treasure carried by Galleon (index 1) so Treasure removal shifts Galleon 1 -> 0
    Colonize::UnitData treasure{};
    treasure.owner = 0;
    treasure.type = static_cast<uint8_t>(Colonize::UnitType::Treasure);
    treasure.profession = 10; // 1000 gold
    treasure.setEuropeTransitState(Colonize::EuropeTransitState::ExpectedSoonInEurope, 0);
    treasure.transportChain.prevUnitIdx = 1;
    treasure.transportChain.nextUnitIdx = -1;
    const int tIdx = state.addUnit(treasure);
    assert(tIdx == 0);

    Colonize::UnitData galleon{};
    galleon.owner = 0;
    galleon.type = static_cast<uint8_t>(Colonize::UnitType::Galleon);
    galleon.setEuropeTransitState(Colonize::EuropeTransitState::ExpectedSoonInEurope, 0);
    galleon.setTransitTurns(1);
    galleon.setCargoItem(0, static_cast<uint8_t>(Colonize::CargoType::Silver));
    galleon.cargoHold[0] = 100;
    galleon.holdsOccupied = 1;
    galleon.transportChain.prevUnitIdx = -1;
    galleon.transportChain.nextUnitIdx = 0;
    const int gIdx = state.addUnit(galleon);
    assert(gIdx == 1);

    // Automated Trade Route ship arriving in Europe must NOT emit ShipArrivedEurope
    Colonize::UnitData trShip{};
    trShip.owner = 0;
    trShip.type = static_cast<uint8_t>(Colonize::UnitType::Merchantman);
    trShip.order = UnitActionSystem::kOrderTradeRoute;
    trShip.setEuropeTransitState(Colonize::EuropeTransitState::ExpectedSoonInEurope, 0);
    trShip.setTransitTurns(1);
    state.addUnit(trShip);

    assert(state.getHeader().events.cargoFromTheNewWorld == 0);
    auto rep = TurnSystem::advanceTurn(state, *gameData);

    assert(state.getHeader().events.cargoFromTheNewWorld == 1);
    bool hasCargoWoodcut = false;
    for (const auto wc : rep.woodcutEvents) {
      if (wc == Viceroy::WoodcutEvent::CargoFromNewWorld) {
        hasCargoWoodcut = true;
      }
    }
    assert(hasCargoWoodcut);

    int arrivalAlerts = 0;
    int arrivedTargetIdx = -1;
    bool hasLootCash = false;
    for (const auto &a : rep.alerts) {
      if (a.kind == Viceroy::TurnAlertKind::ShipArrivedEurope) {
        ++arrivalAlerts;
        arrivedTargetIdx = a.targetUnitIndex;
      } else if (a.kind == Viceroy::TurnAlertKind::TreasureDelivered) {
        hasLootCash = true;
      }
    }
    assert(hasLootCash);
    assert(arrivalAlerts == 1);
    assert(arrivedTargetIdx == 0); // Galleon shifted from 1 -> 0 after Treasure removal

    // Verify sellCommodity does NOT set cargoFromTheNewWorld when cleared
    state.getHeader().events.cargoFromTheNewWorld = 0;
    EuropeScreen sellCheck(&state);
    sellCheck.setGameData(gameData);
    sellCheck.setLabelManager(&labelManager);
    sellCheck.selectShip(0);
    assert(sellCheck.sellCommodity(0, 100));
    assert(state.getHeader().events.cargoFromTheNewWorld == 0);
  }

  // 2. Bug #21: DOS crossesNeeded formula, +2 base/turn without colonies, dock crowding penalty
  {
    auto stateEngPtr = GameState::createNewGame(Colonize::Difficulty::Discoverer,
                                                Colonize::Nation::English, "Tester");
    auto stateSpaPtr = GameState::createNewGame(Colonize::Difficulty::Discoverer,
                                                Colonize::Nation::Spanish, "Tester");
    auto &stateEng = *stateEngPtr;
    auto &stateSpa = *stateSpaPtr;

    stateEng.getUnits().clear();
    stateSpa.getUnits().clear();
    stateEng.setCrosses(Colonize::Nation::English, 0);
    stateSpa.setCrosses(Colonize::Nation::Spanish, 0);

    int baseEng = 0;
    int reqEng = TurnSystem::calculateCrossesNeeded(stateEng, Colonize::Nation::English, &baseEng);
    int reqSpa = TurnSystem::calculateCrossesNeeded(stateSpa, Colonize::Nation::Spanish, nullptr);
    assert(baseEng == 2);
    assert(reqSpa == 8); // 0 pop + 0 units -> 8
    assert(reqEng == 5); // (8 * 2) / 3 == 5

    // Advance 3 turns with 0 colonies: +2/turn -> turn 1: 2, turn 2: 4, turn 3: 6 >= 5 -> immigrant!
    TurnSystem::advanceTurn(stateEng, *gameData);
    assert(stateEng.getCrosses(Colonize::Nation::English) == 2);
    assert(stateEng.getRecruitCount(Colonize::Nation::English) == 0);

    TurnSystem::advanceTurn(stateEng, *gameData);
    assert(stateEng.getCrosses(Colonize::Nation::English) == 4);
    assert(stateEng.getRecruitCount(Colonize::Nation::English) == 0);

    auto res3 = TurnSystem::advanceTurn(stateEng, *gameData);
    assert(stateEng.getRecruitCount(Colonize::Nation::English) == 1);
    assert(stateEng.getCrosses(Colonize::Nation::English) == 0);

    bool sawUnrest = false;
    for (const auto &a : res3.alerts) {
      if (a.kind == Viceroy::TurnAlertKind::NewImmigrant &&
          a.dialogName == "UNREST") {
        sawUnrest = true;
        assert(a.extraString0 == "England");
        assert(a.placeholderString0 == "London");
        assert(!a.placeholderString1.empty());
      }
    }
    assert(sawUnrest);

    // Dock crowding penalty when waiting colonist remains on docks after recruitCount > 0
    int baseCrowded = 0;
    TurnSystem::calculateCrossesNeeded(stateEng, Colonize::Nation::English, &baseCrowded);
    assert(baseCrowded == -2);
  }

  // 3. Bug #22: 'G' Go To Port lists Europe first & reaching high seas sails silently without @SAILHOME
  {
    auto statePtr = GameState::createNewGame(Colonize::Difficulty::Discoverer,
                                             Colonize::Nation::English, "Tester");
    auto &state = *statePtr;
    state.getUnits().clear();
    state.getColonies().clear();

    // Paint ocean & coastal colony + adjacent sea lane
    Colonize::MapTile land{};
    land.tile = static_cast<uint8_t>(Colonize::TerrainTile::Grassland);
    Colonize::MapTile ocean{};
    ocean.full = Colonize::TerrainFeature::Sea | 1;
    Colonize::MapTile seaLane{};
    seaLane.full = Colonize::TerrainFeature::Sea | 2;

    for (int y = 0; y < state.getMapHeight(); ++y) {
      for (int x = 0; x < state.getMapWidth(); ++x) {
        state.setTile(0, x, y, (x < 10) ? land : ocean);
        Colonize::MapTile l2{};
        l2.full = 0xF1;
        state.setTile(2, x, y, l2);
      }
    }
    state.setTile(0, 12, 10, seaLane);

    Colonize::ColonyData col{};
    std::snprintf(col.name, sizeof(col.name), "Jamestown");
    col.nation = 0;
    col.x = 9;
    col.y = 10;
    col.population = 1;
    state.getColonies().push_back(col);

    Colonize::UnitData ship{};
    ship.owner = 0;
    ship.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    ship.x = 11;
    ship.y = 10;
    ship.moves = 0;
    const int sIdx = state.addUnit(ship);
    state.setActiveUnitIndex(sIdx);

    Viceroy::ScreenManager sm;
    sm.setRenderer(renderer);
    sm.setDialogManager(&dialogManager);
    sm.setDialogRenderer(&dialogRenderer);
    sm.setLabelManager(&labelManager);
    sm.setAssetManager(&assetManager);
    sm.setSoundManager(&soundManager);
    sm.setGameData(gameData);
    sm.setFontManager(fontManager);
    sm.setPalette(fontManager->getPalette());
    sm.setAssetsPath(assetsDir);

    auto gsPtr = std::make_unique<GameScreen>(std::move(statePtr));
    GameScreen *gs = gsPtr.get();
    GameState *liveState = gs->getGameState();
    assert(liveState != nullptr);
    sm.setRootScreen(std::move(gsPtr));
    sm.applyPendingTransitions();

    // Press 'G' to open @SAILPORT
    SDL_Event keyG{};
    keyG.type = SDL_KEYDOWN;
    keyG.key.keysym.sym = SDLK_g;
    sm.handleEvent(keyG);

    const Dialog *portDlg = gs->getActiveDialog();
    assert(portDlg != nullptr);
    assert(portDlg->getOptions().size() >= 2);
    // Option 0 must be Europe (London), NOT Jamestown
    assert(portDlg->getOptions()[0].text.find("Jamestown") == std::string::npos);
    assert(portDlg->getOptions()[1].text.find("Jamestown") != std::string::npos);

    // Activating option 0 issues Go-To-Europe order onto the sea lane without @SAILHOME
    const_cast<Dialog *>(portDlg)->activateOption(0);
    assert(gs->getActiveDialog() == nullptr);
    assert(liveState->getUnit(sIdx)->isGoToEurope() ||
           liveState->getUnit(sIdx)->getEuropeTransitState() ==
               Colonize::EuropeTransitState::BoundForEurope);

    // Verify headless UnitActionSystem::advanceTurnUnits also sails Go-To-Europe ships directly
    auto *u = liveState->getUnit(sIdx);
    u->setMapPosition(11, 10);
    u->moves = 0;
    u->order = UnitActionSystem::kOrderGoTo;
    u->setGotoTarget(12, 10);
    u->setGoToEurope(true);
    UnitActionSystem::advanceTurnUnits(*liveState, *gameData, true);
    assert(liveState->getUnit(sIdx)->getEuropeTransitState() ==
           Colonize::EuropeTransitState::BoundForEurope);
    assert(!liveState->getUnit(sIdx)->isGoToEurope());
    assert(liveState->getUnit(sIdx)->order == UnitActionSystem::kOrderNone);
  }

  // 4. Bugs #24, #25, #26: Harbor cargo icons (<100 grayed, ==100 normal, no text),
  //    transit box cargo icons, and @CMESSAGE top-bar messages with >=3s timer
  {
    auto statePtr = GameState::createNewGame(Colonize::Difficulty::Discoverer,
                                             Colonize::Nation::English, "Tester");
    auto &state = *statePtr;
    state.getUnits().clear();
    state.setGold(Colonize::Nation::English, 1000);
    state.setTaxRate(Colonize::Nation::English, 10);

    // Docked Caravel: Hold 0 = 50 Silver (<100), Hold 1 = 100 Silver (==100)
    Colonize::UnitData dockedShip{};
    dockedShip.owner = 0;
    dockedShip.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    dockedShip.setEuropeTransitState(Colonize::EuropeTransitState::InPort, 0);
    dockedShip.setCargoItem(0, static_cast<uint8_t>(Colonize::CargoType::Silver));
    dockedShip.cargoHold[0] = 50;
    dockedShip.setCargoItem(1, static_cast<uint8_t>(Colonize::CargoType::Silver));
    dockedShip.cargoHold[1] = 100;
    dockedShip.holdsOccupied = 2;
    const int dIdx = state.addUnit(dockedShip);

    // Ship in Expected Soon + ship in Bound For America (first pass: empty cargo)
    Colonize::UnitData expShip{};
    expShip.owner = 0;
    expShip.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    expShip.setEuropeTransitState(Colonize::EuropeTransitState::ExpectedSoonInEurope, 0);
    const int expIdx = state.addUnit(expShip);

    Colonize::UnitData boundShip{};
    boundShip.owner = 0;
    boundShip.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    boundShip.setEuropeTransitState(Colonize::EuropeTransitState::BoundForAmerica, 0);
    const int boundIdx = state.addUnit(boundShip);

    EuropeScreen screen(&state);
    screen.setRenderer(renderer);
    screen.setDialogManager(&dialogManager);
    screen.setDialogRenderer(&dialogRenderer);
    screen.setLabelManager(&labelManager);
    screen.setAssetManager(&assetManager);
    screen.setSoundManager(&soundManager);
    screen.setGameData(gameData);
    screen.setFontManager(fontManager);
    screen.setPalette(fontManager->getPalette());
    screen.setAssetsPath(assetsDir);
    screen.selectShip(dIdx);
    screen.onEnter();

    auto renderAndReadPixels = [&]() -> std::vector<uint32_t> {
      SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
      SDL_RenderClear(renderer);
      screen.render(renderer);
      SDL_RenderPresent(renderer);
      std::vector<uint32_t> px(320 * 200, 0);
      SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, px.data(),
                           320 * sizeof(uint32_t));
      return px;
    };

    const auto emptyTransitPixels = renderAndReadPixels();

    // Check #24: Hold 0 (<100 grayed, no StockYellow digit text) vs Hold 1 (==100 normal)
    const SDL_Rect h0 = EuropeScreen::getHoldRect(0);
    const SDL_Rect h1 = EuropeScreen::getHoldRect(1);
    const SDL_Color yellowCol = screen.getColor(Viceroy::PaletteIndex::StockYellow);
    int yellowInHold0 = 0;
    int holdPixelDiffs = 0;
    for (int dy = 0; dy < h0.h; ++dy) {
      for (int dx = 0; dx < h0.w; ++dx) {
        const uint32_t p0 = emptyTransitPixels[(h0.y + dy) * 320 + (h0.x + dx)];
        const uint32_t p1 = emptyTransitPixels[(h1.y + dy) * 320 + (h1.x + dx)];
        if (p0 != p1) {
          ++holdPixelDiffs;
        }
        const uint8_t r = static_cast<uint8_t>((p0 >> 16) & 0xFF);
        const uint8_t g = static_cast<uint8_t>((p0 >> 8) & 0xFF);
        const uint8_t b = static_cast<uint8_t>(p0 & 0xFF);
        if (r == yellowCol.r && g == yellowCol.g && b == yellowCol.b) {
          ++yellowInHold0;
        }
      }
    }
    assert(yellowInHold0 == 0);
    assert(holdPixelDiffs > 0);

    // Check #25: Add 100 Silver cargo to ExpectedSoon & BoundForAmerica ships -> pixels right of ship change
    state.getUnit(expIdx)->setCargoItem(0, static_cast<uint8_t>(Colonize::CargoType::Silver));
    state.getUnit(expIdx)->cargoHold[0] = 100;
    state.getUnit(expIdx)->holdsOccupied = 1;
    state.getUnit(boundIdx)->setCargoItem(0, static_cast<uint8_t>(Colonize::CargoType::Silver));
    state.getUnit(boundIdx)->cargoHold[0] = 50;
    state.getUnit(boundIdx)->holdsOccupied = 1;

    const auto cargoTransitPixels = renderAndReadPixels();
    int expCargoDiffs = 0;
    int boundCargoDiffs = 0;
    for (int y = 146; y < 162; ++y) {
      for (int x = 16; x < 34; ++x) {
        if (emptyTransitPixels[y * 320 + x] != cargoTransitPixels[y * 320 + x]) {
          ++expCargoDiffs;
        }
      }
      for (int x = 87; x < 105; ++x) {
        if (emptyTransitPixels[y * 320 + x] != cargoTransitPixels[y * 320 + x]) {
          ++boundCargoDiffs;
        }
      }
    }
    assert(expCargoDiffs > 0);
    assert(boundCargoDiffs > 0);

    // Check #26: @CMESSAGE top-bar messages for sell, buy, error & >=3s timer
    // Sell 100 Silver from Hold 1 (remaining cargo in Hold 0)
    assert(screen.sellCommodity(1, 100));
    assert(screen.getTopBarMessage().find("100 Silver sold for ") != std::string::npos);
    assert(screen.getTopBarMessage().find("10% Tax: ") != std::string::npos);
    assert(screen.getTopBarMessage().find(". Net: ") != std::string::npos);
    assert(screen.getTopBarMessageColor() == Viceroy::PaletteIndex::TopBarMessageGold);
    assert(screen.getTopBarMessageTimer() >= 3.0f);

    // Timer persists past 2.5s and clears after 1.5s more (total 4.0s > 3.5s)
    screen.update(2.5f);
    assert(!screen.getTopBarMessage().empty());
    assert(screen.getTopBarMessageTimer() > 0.0f);
    screen.update(1.5f);
    assert(screen.getTopBarMessage().empty());
    assert(screen.getTopBarMessageTimer() == 0.0f);

    // Buy 50 Muskets into now-empty Hold 1
    assert(screen.buyCommodity(static_cast<int>(Colonize::CargoType::Muskets), 50));
    assert(screen.getTopBarMessage().find("50 Muskets bought for ") != std::string::npos);
    assert(screen.getTopBarMessageColor() == Viceroy::PaletteIndex::TopBarMessageGold);
    assert(screen.getTopBarMessageTimer() >= 3.0f);

    // Caravel now has 2/2 holds filled -> next buy shows "No room for <Cargo>" in Red
    assert(!screen.buyCommodity(static_cast<int>(Colonize::CargoType::Tools), 50));
    assert(screen.getTopBarMessage().find("No room for ") != std::string::npos);
    assert(screen.getTopBarMessageColor() == Viceroy::PaletteIndex::TopBarMessageRed);

    // Free Hold 1 and test insufficient gold -> "<Cargo> (<cost>) too expensive!" in Red
    assert(screen.sellCommodity(1, 50));
    state.setGold(Colonize::Nation::English, 0);
    assert(!screen.buyCommodity(static_cast<int>(Colonize::CargoType::Muskets), 1));
    assert(screen.getTopBarMessage().find("too expensive!") != std::string::npos);
    assert(screen.getTopBarMessageColor() == Viceroy::PaletteIndex::TopBarMessageRed);
  }

  soundManager.shutdown();
  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
  std::cout << "[PASS] test_section6_europe_voyage_and_ui_fixes" << std::endl;
}

void test_section7_first_contact_and_dock_unit_types() {
  std::cout << "Testing Section 7 (Bug 27 first contact & Bug 28 dock unit types)..."
            << std::endl;

  // Bug 27: Multi-tribe native first contact + aggr <= 20 clamping + brave move contact
  {
    GameState state;
    state.setPlayerControl(0, Colonize::PlayerControl::Human);
    for (int n = 1; n < Colonize::NUM_NATIONS; ++n) {
      state.setPlayerControl(n, Colonize::PlayerControl::Withdrawn);
    }

    Colonize::MapTile land{};
    land.full = 4; // Grassland
    for (int y = 12; y <= 25; ++y) {
      for (int x = 12; x <= 25; ++x) {
        state.setTile(0, x, y, land);
      }
    }

    // Tribe 2 (Arawak) & Tribe 1 (Aztec) & Tribe 4 (Cherokee) with pre-inflated aggr = 80
    state.getIndianRelations(2)->aggr[0].aggr = 80;
    state.getIndianRelations(1)->aggr[0].aggr = 80;
    state.getIndianRelations(4)->aggr[0].aggr = 80;

    Colonize::UnitData arawakBrave{};
    arawakBrave.type = static_cast<uint8_t>(Colonize::UnitType::Brave);
    arawakBrave.owner = 4 + 2;
    arawakBrave.x = 16;
    arawakBrave.y = 15;
    state.addUnit(arawakBrave);

    Colonize::UnitData aztecBrave{};
    aztecBrave.type = static_cast<uint8_t>(Colonize::UnitType::Brave);
    aztecBrave.owner = 4 + 1;
    aztecBrave.x = 21;
    aztecBrave.y = 20;
    state.addUnit(aztecBrave);

    auto containsTribe = [](const std::vector<int> &v, int tid) {
      return std::find(v.begin(), v.end(), tid) != v.end();
    };

    // First tribe (Arawak): MeetingTheNatives woodcut + Arawak newly met + aggr <= 20
    auto c1 = TurnSystem::checkMapExploreMilestonesWithContacts(state, 15, 15, false);
    assert(c1.woodcut.has_value());
    assert(*c1.woodcut == WoodcutEvent::MeetingTheNatives);
    assert(containsTribe(c1.newlyMetTribes, 2));
    assert((state.getIndianRelations(2)->meeting[0].met & 0x20) != 0);
    assert(state.getIndianRelations(2)->aggr[0].aggr <= 20);

    // Re-checking already-met tribe must not re-queue first-contact diplomacy
    auto c1Repeat = TurnSystem::checkMapExploreMilestonesWithContacts(state, 15, 15, false);
    assert(c1Repeat.newlyMetTribes.empty());

    // Second tribe (Aztec) discovered AFTER MeetingTheNatives still returns newlyMetTribes
    auto c2 = TurnSystem::checkMapExploreMilestonesWithContacts(state, 20, 20, false);
    assert(containsTribe(c2.newlyMetTribes, 1));
    assert((state.getIndianRelations(1)->meeting[0].met & 0x20) != 0);
    assert(state.getIndianRelations(1)->aggr[0].aggr <= 20);

    // Brave moving next to human colony/unit establishes first contact with Cherokee (tribe 4)
    Colonize::GameData gd;
    assert(gd.load(ViceroyTest::getAssetsDirString()));
    Colonize::UnitData humanSoldier{};
    humanSoldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    humanSoldier.owner = 0;
    humanSoldier.x = 12;
    humanSoldier.y = 24;
    state.addUnit(humanSoldier);

    Colonize::UnitData cherokeeBrave{};
    cherokeeBrave.type = static_cast<uint8_t>(Colonize::UnitType::Brave);
    cherokeeBrave.owner = 4 + 4;
    cherokeeBrave.x = 13;
    cherokeeBrave.y = 24;
    state.addUnit(cherokeeBrave);

    auto c3 = TurnSystem::checkNativeContactFromBraveMoveDetailed(state, gd, 13, 24, 4 + 4);
    assert(containsTribe(c3.newlyMetTribes, 4));
    assert((state.getIndianRelations(4)->meeting[0].met & 0x20) != 0);
    assert(state.getIndianRelations(4)->aggr[0].aggr <= 20);
  }

  // Bug 28: Europe dock unit types match professions (Missionary, Pioneer, Soldier, Scout, Dragoon)
  {
    Colonize::UnitData u{};
    UnitActionSystem::configureEuropeDockUnitType(
        u, static_cast<uint8_t>(Colonize::Profession::JesuitMissionary));
    assert(u.type == static_cast<uint8_t>(Colonize::UnitType::Missionary));
    assert(u.profession ==
           static_cast<uint8_t>(Colonize::Profession::JesuitMissionary));

    UnitActionSystem::configureEuropeDockUnitType(
        u, static_cast<uint8_t>(Colonize::Profession::HardyPioneer));
    assert(u.type == static_cast<uint8_t>(Colonize::UnitType::Pioneer));
    assert(u.cargoHold[5] == 100);

    UnitActionSystem::configureEuropeDockUnitType(
        u, static_cast<uint8_t>(Colonize::Profession::VeteranSoldier));
    assert(u.type == static_cast<uint8_t>(Colonize::UnitType::Soldier));

    UnitActionSystem::configureEuropeDockUnitType(
        u, static_cast<uint8_t>(Colonize::Profession::SeasonedScout));
    assert(u.type == static_cast<uint8_t>(Colonize::UnitType::Scout));

    UnitActionSystem::configureEuropeDockUnitType(
        u, static_cast<uint8_t>(Colonize::Profession::VeteranDragoon));
    assert(u.type == static_cast<uint8_t>(Colonize::UnitType::Dragoon));

    UnitActionSystem::configureEuropeDockUnitType(
        u, static_cast<uint8_t>(Colonize::Profession::MasterCarpenter));
    assert(u.type == static_cast<uint8_t>(Colonize::UnitType::Colonist));
  }

  std::cout << "[PASS] test_section7_first_contact_and_dock_unit_types" << std::endl;
}

void test_code_review_regressions() {
  std::cout << "Testing Code Review Regressions (Immigration, Bolivar SoL, MainMenu input)..."
            << std::endl;
  Colonize::GameData gd;
  assert(gd.load(ViceroyTest::getAssetsDirString()));

  // 1. Withdrawn nations & rebel human nation during Revolution do not spawn dock immigrants
  {
    GameState state;
    state.setPlayerControl(0, Colonize::PlayerControl::Human);
    state.setPlayerControl(1, Colonize::PlayerControl::Withdrawn);
    state.setPlayerControl(2, Colonize::PlayerControl::Withdrawn);
    state.setPlayerControl(3, Colonize::PlayerControl::Withdrawn);
    state.setRevolution(true);

    for (int t = 0; t < 10; ++t) {
      TurnSystem::advanceTurn(state, gd);
    }
    assert(state.getUnits().empty());
    assert(state.getRecruitCount(Colonize::Nation::English) == 0);
    assert(state.getRecruitCount(Colonize::Nation::French) == 0);
  }

  // 2. Simon Bolivar (+20% display bonus) must not inflate preSolPct decay & stall pop-2 bell growth
  {
    GameState state;
    state.setPlayerControl(0, Colonize::PlayerControl::Human);
    state.setFoundingFatherOwner(Colonize::FoundingFatherId::SimonBolivar, 0);

    Colonize::ColonyData col{};
    col.nation = 0;
    col.x = 20;
    col.y = 20;
    col.population = 2;
    col.buildings.townHall = 1;
    col.rebelDividend = 0;
    col.rebelDivisor = 200;
    state.addColony(col);

    auto &c = state.getColonies()[0];
    Colony::applyTurnProduction(c, state, &gd);
    assert(c.rebelDividend > 0);
  }

  // 3. MainMenuScreen ignores stray SDL_MOUSEBUTTONUP without prior SDL_MOUSEBUTTONDOWN
  {
    const std::string assetsDir = ViceroyTest::getAssetsDirString();
    auto gameData = std::make_shared<Colonize::GameData>(gd);
    SDL_Surface *surf = SDL_CreateRGBSurface(0, 640, 400, 32, 0, 0, 0, 0);
    assert(surf != nullptr);
    SDL_Renderer *rend = SDL_CreateSoftwareRenderer(surf);
    assert(rend != nullptr);

    auto fontManager = std::make_shared<Viceroy::FontManager>();
    fontManager->setAssetsPath(assetsDir);
    fontManager->loadDefaultPalette();
    fontManager->loadStandardFonts();

    Viceroy::AssetManager assetMgr;
    assetMgr.initialize(rend, assetsDir);
    assetMgr.setDefaultPalette(fontManager->getPalette());

    Viceroy::LabelManager labelManager;
    labelManager.loadFromTextFile(gameData->getLabels());

    Viceroy::DialogManager dialogMgr;
    dialogMgr.loadFromTextFile(gameData->getGameText());

    Viceroy::DialogRenderer dialogRenderer(rend, 640, 400);
    dialogRenderer.setPalette(fontManager->getPalette());
    dialogRenderer.setFontManager(fontManager);
    dialogRenderer.setAssetManager(&assetMgr);
    dialogRenderer.setViewportSize(640, 400, 2.0f);

    Viceroy::ScreenManager sm;
    sm.setRenderer(rend);
    sm.setAssetManager(&assetMgr);
    sm.setDialogManager(&dialogMgr);
    sm.setDialogRenderer(&dialogRenderer);
    sm.setLabelManager(&labelManager);
    sm.setGameData(gameData);
    sm.setFontManager(fontManager);
    sm.setPalette(fontManager->getPalette());
    sm.setAssetsPath(assetsDir);

    auto menu = std::make_unique<MainMenuScreen>(true); // deferInitialMusic
    sm.pushScreen(std::move(menu));
    sm.applyPendingTransitions();
    MainMenuScreen *rawMenu = dynamic_cast<MainMenuScreen *>(sm.getCurrentScreen());
    assert(rawMenu != nullptr);

    // Releasing mouse button without prior mousedown must NOT trigger navigation
    SDL_Event upEv{};
    upEv.type = SDL_MOUSEBUTTONUP;
    upEv.button.button = SDL_BUTTON_LEFT;
    upEv.button.x = 320;
    upEv.button.y = 120;
    assert(rawMenu->handleEvent(upEv) == ScreenResult::Continue);
    sm.applyPendingTransitions();
    assert(sm.getCurrentScreen() == rawMenu);

    SDL_DestroyRenderer(rend);
    SDL_FreeSurface(surf);
  }

  // Pass-2 #9: ClientConfig::load() must reset _musicEcho = true before parsing
  {
    ClientConfig cfg;
    cfg.setMusicEchoEnabled(false);
    assert(!cfg.isMusicEchoEnabled());
    cfg.load("nonexistent_pass2_test_config.ini");
    assert(cfg.isMusicEchoEnabled());
  }

  // Pass-2 #1: TurnSystem::advanceTurn must NOT rebase TaxHikeDemand.targetUnitIndex
  // (which encodes chosenCargo 0..15) when lost-faith Indian converts vanish at units 0..19.
  {
    auto stPtr = GameState::createNewGame(Colonize::Difficulty::Discoverer,
                                          Colonize::Nation::English, "TaxGuard");
    auto &st = *stPtr;
    std::string assetsDir = ViceroyTest::getAssetsDirString();
    Colonize::GameData gd;
    gd.load(assetsDir);
    st.setTaxRate(Colonize::Nation::English, 5);
    st.setGold(Colonize::Nation::English, 15000);

    while (st.getTurn() < 43) {
      TurnSystem::advanceCalendar(st);
    }

    st.setGameData(&gd);
    // Ensure 20 converts occupy unit indices 0..19 and all expire on turn 44
    st.getUnits().clear();
    for (int i = 0; i < 20; ++i) {
      Colonize::UnitData conv{};
      conv.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
      conv.profession = 27; // Indian Convert
      conv.owner = static_cast<uint8_t>(Colonize::Nation::English);
      conv.turnsWorked = 7;
      conv.x = 20;
      conv.y = 20;
      st.addUnit(conv);
    }

    Colonize::ColonyData col{};
    std::snprintf(col.name, sizeof(col.name), "Boston");
    col.nation = 0;
    col.x = 15;
    col.y = 15;
    col.population = 1;
    col.stock[0] = 50;
    st.addColony(col);

    TurnExecutionResult res = TurnSystem::advanceTurn(st, gd);
    assert(st.getTurn() == 44);
    int remainingConverts = 0;
    for (const auto &u : st.getUnits()) {
      if (u.owner == static_cast<uint8_t>(Colonize::Nation::English) &&
          u.profession == 27) {
        ++remainingConverts;
      }
    }
    assert(remainingConverts == 0);
    bool foundLostFaith = false;
    bool foundTax = false;
    for (const auto &a : res.alerts) {
      if (a.kind == TurnAlertKind::ConvertsLostFaith) {
        foundLostFaith = true;
      } else if (a.kind == TurnAlertKind::TaxHikeDemand) {
        foundTax = true;
        assert(a.targetUnitIndex >= 0 && a.targetUnitIndex < 16);
      }
    }
    assert(foundLostFaith);
    assert(foundTax);
  }

  // Pass-3 #13: calculateCrossesNeeded counts chained dock colonists (prevUnitIdx >= 0)
  {
    auto stPtr = GameState::createNewGame(Colonize::Difficulty::Discoverer,
                                          Colonize::Nation::English, "DockChain");
    auto &st = *stPtr;
    st.getUnits().clear();
    st.getColonies().clear();
    st.setRecruitCount(Colonize::Nation::English, 1);

    Colonize::UnitData ship{};
    ship.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    ship.owner = 0;
    ship.setEuropeTransitState(Colonize::EuropeTransitState::Docks, 0);
    ship.transportChain.nextUnitIdx = 1;
    st.addUnit(ship);

    Colonize::UnitData dockCol{};
    dockCol.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    dockCol.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    dockCol.owner = 0;
    dockCol.setEuropeTransitState(Colonize::EuropeTransitState::Docks, 0);
    dockCol.transportChain.prevUnitIdx = 0;
    st.addUnit(dockCol);

    int baseChained = 0;
    TurnSystem::calculateCrossesNeeded(st, Colonize::Nation::English, &baseChained);
    assert(baseChained == -2);
  }

  // Pass-3 #6 & #20: ScreenManager::SetRoot / destructor do NOT run EuropeScreen _onClose
  // (only Pop invokes onPopped), and EuropeScreen Move-to-front clears transportChain links.
  {
    std::string assetsDir = ViceroyTest::getAssetsDirString();
    auto gameData = std::make_shared<Colonize::GameData>();
    assert(gameData->load(assetsDir));
    SDL_Surface *surf = SDL_CreateRGBSurface(0, 640, 400, 32, 0, 0, 0, 0);
    assert(surf != nullptr);
    SDL_Renderer *rend = SDL_CreateSoftwareRenderer(surf);
    assert(rend != nullptr);
    auto fontManager = std::make_shared<Viceroy::FontManager>();
    fontManager->setAssetsPath(assetsDir);
    fontManager->loadDefaultPalette();
    fontManager->loadStandardFonts();
    Viceroy::AssetManager assetMgr;
    assetMgr.initialize(rend, assetsDir);
    assetMgr.setDefaultPalette(fontManager->getPalette());
    Viceroy::LabelManager labelMgr;
    labelMgr.loadFromTextFile(gameData->getLabels());
    Viceroy::DialogManager dialogMgr;
    dialogMgr.loadFromTextFile(gameData->getGameText());
    Viceroy::DialogRenderer dialogRend(rend, 640, 400);
    dialogRend.setPalette(fontManager->getPalette());
    dialogRend.setFontManager(fontManager);
    dialogRend.setAssetManager(&assetMgr);
    dialogRend.setViewportSize(640, 400, 2.0f);

    auto setupSm = [&](ScreenManager &sm) {
      sm.setRenderer(rend);
      sm.setAssetManager(&assetMgr);
      sm.setDialogManager(&dialogMgr);
      sm.setDialogRenderer(&dialogRend);
      sm.setLabelManager(&labelMgr);
      sm.setGameData(gameData);
      sm.setFontManager(fontManager);
      sm.setPalette(fontManager->getPalette());
      sm.setAssetsPath(assetsDir);
    };

    // A) Pop invokes _onClose; SetRoot and ~ScreenManager do NOT
    int popCloses = 0;
    int setRootCloses = 0;
    {
      ScreenManager sm;
      setupSm(sm);
      auto st = GameState::createNewGame(Colonize::Difficulty::Discoverer,
                                         Colonize::Nation::English, "Tester");
      sm.pushScreen(std::make_unique<MainMenuScreen>(true));
      sm.pushScreen(std::make_unique<EuropeScreen>(st.get(), [&]() { ++popCloses; }));
      sm.applyPendingTransitions();
      sm.popScreen();
      sm.applyPendingTransitions();
      assert(popCloses == 1);

      sm.pushScreen(std::make_unique<EuropeScreen>(st.get(), [&]() { ++setRootCloses; }));
      sm.applyPendingTransitions();
      sm.setRootScreen(std::make_unique<MainMenuScreen>(true));
      sm.applyPendingTransitions();
      assert(setRootCloses == 0);

      sm.pushScreen(std::make_unique<EuropeScreen>(st.get(), [&]() { ++setRootCloses; }));
      sm.applyPendingTransitions();
    }
    assert(setRootCloses == 0);

    // B) EuropeScreen Move to front of dock breaks transportChain cleanly (no self-loop)
    {
      auto st = GameState::createNewGame(Colonize::Difficulty::Discoverer,
                                         Colonize::Nation::English, "DockSwap");
      st->setGameData(gameData.get());
      st->getUnits().clear();
      for (int i = 0; i < 2; ++i) {
        Colonize::UnitData dc{};
        dc.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
        dc.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
        dc.owner = 0;
        dc.setEuropeTransitState(Colonize::EuropeTransitState::Docks, 0);
        if (i == 0) dc.transportChain.nextUnitIdx = 1;
        if (i == 1) dc.transportChain.prevUnitIdx = 0;
        st->addUnit(dc);
      }
      st->setActiveUnitIndex(1);

      ScreenManager sm;
      setupSm(sm);
      auto euro = std::make_unique<EuropeScreen>(st.get());
      EuropeScreen *rawEuro = euro.get();
      sm.pushScreen(std::move(euro));
      sm.applyPendingTransitions();
      rawEuro->openArmColonistDialog(1);
      auto *dlg = rawEuro->getActiveDialog();
      assert(dlg != nullptr);
      int moveFrontIdx = -1;
      for (size_t oi = 0; oi < dlg->getOptions().size(); ++oi) {
        if (dlg->getOptions()[oi].text.find("front") != std::string::npos) {
          moveFrontIdx = static_cast<int>(oi);
          break;
        }
      }
      assert(moveFrontIdx >= 0);
      dlg->activateOption(moveFrontIdx);
      assert(st->getUnit(0)->transportChain.prevUnitIdx == -1);
      assert(st->getUnit(0)->transportChain.nextUnitIdx == -1);
      assert(st->getUnit(1)->transportChain.prevUnitIdx == -1);
      assert(st->getUnit(1)->transportChain.nextUnitIdx == -1);
      assert(st->getActiveUnitIndex() == 0);
    }

    // C) GameScreen optionless WINNING and LOSENOCOLONIES dismiss on Enter without soft-lock
    {
      ScreenManager sm;
      setupSm(sm);
      auto stWin = GameState::createNewGame(Colonize::Difficulty::Discoverer,
                                            Colonize::Nation::English, "Washington");
      stWin->setGameData(gameData.get());
      stWin->setAutosaveEnabled(false);
      stWin->setTutorialHintsEnabled(false);
      stWin->getUnits().clear();
      stWin->getColonies().clear();
      for (int n = 1; n < Colonize::NUM_NATIONS; ++n) {
        stWin->setPlayerControl(n, Colonize::PlayerControl::Withdrawn);
      }
      stWin->setRevolution(true);
      stWin->setIndependenceSigned(true);
      stWin->getHeader().events.buildingAColony = 1;
      for (int t = 0; t < 4; ++t) stWin->setExpeditionaryForce(t, 0);
      Colonize::ColonyData boston{};
      std::snprintf(boston.name, sizeof(boston.name), "Boston");
      boston.nation = 0;
      boston.x = 15;
      boston.y = 15;
      boston.population = 1;
      boston.rebelDividend = 100;
      boston.rebelDivisor = 100;
      boston.stock[0] = 100;
      stWin->addColony(boston);

      auto gsWin = std::make_unique<GameScreen>(std::move(stWin));
      GameScreen *rawGsWin = gsWin.get();
      sm.pushScreen(std::move(gsWin));
      sm.applyPendingTransitions();
      rawGsWin->endTurn();
      for (int i = 0; i < 10 && rawGsWin->isProcessingAITurn(); ++i) {
        sm.update(0.1f);
        sm.applyPendingTransitions();
      }
      for (int k = 0; k < 5 && rawGsWin->getActiveDialog() &&
                      rawGsWin->getActiveDialog()->getName() != "WINNING";
           ++k) {
        SDL_Event nextEv{};
        nextEv.type = SDL_KEYDOWN;
        nextEv.key.keysym.sym = SDLK_RETURN;
        sm.handleEvent(nextEv);
        sm.applyPendingTransitions();
      }
      assert(rawGsWin->getActiveDialog() != nullptr);
      assert(rawGsWin->getActiveDialog()->getName() == "WINNING");

      SDL_Event enterEv{};
      enterEv.type = SDL_KEYDOWN;
      enterEv.key.keysym.sym = SDLK_RETURN;
      sm.handleEvent(enterEv);
      sm.applyPendingTransitions();
      assert(rawGsWin->getActiveDialog() == nullptr);
      assert(dynamic_cast<ClosingCelebrationScreen *>(sm.getCurrentScreen()) != nullptr);
    }
    {
      ScreenManager sm;
      setupSm(sm);
      auto stLose = GameState::createNewGame(Colonize::Difficulty::Discoverer,
                                             Colonize::Nation::English, "LostCol");
      stLose->setGameData(gameData.get());
      stLose->setAutosaveEnabled(false);
      stLose->setTutorialHintsEnabled(false);
      stLose->getUnits().clear();
      stLose->getColonies().clear();
      for (int n = 1; n < Colonize::NUM_NATIONS; ++n) {
        stLose->setPlayerControl(n, Colonize::PlayerControl::Withdrawn);
      }
      while (stLose->getYear() < 1600) {
        TurnSystem::advanceCalendar(*stLose);
      }

      auto gsLose = std::make_unique<GameScreen>(std::move(stLose));
      GameScreen *rawGsLose = gsLose.get();
      sm.pushScreen(std::move(gsLose));
      sm.applyPendingTransitions();
      rawGsLose->endTurn();
      for (int i = 0; i < 10 && rawGsLose->isProcessingAITurn(); ++i) {
        sm.update(0.1f);
        sm.applyPendingTransitions();
      }
      for (int k = 0; k < 5 && rawGsLose->getActiveDialog() &&
                      rawGsLose->getActiveDialog()->getName() != "LOSENOCOLONIES";
           ++k) {
        SDL_Event nextEv{};
        nextEv.type = SDL_KEYDOWN;
        nextEv.key.keysym.sym = SDLK_RETURN;
        sm.handleEvent(nextEv);
        sm.applyPendingTransitions();
      }
      assert(rawGsLose->getActiveDialog() != nullptr);
      assert(rawGsLose->getActiveDialog()->getName() == "LOSENOCOLONIES");

      SDL_Event enterEv{};
      enterEv.type = SDL_KEYDOWN;
      enterEv.key.keysym.sym = SDLK_RETURN;
      sm.handleEvent(enterEv);
      sm.applyPendingTransitions();
      assert(rawGsLose->getActiveDialog() == nullptr);
      assert(dynamic_cast<ScoreScreen *>(sm.getCurrentScreen()) != nullptr);
    }

    SDL_DestroyRenderer(rend);
    SDL_FreeSurface(surf);
  }

  std::cout << "[PASS] test_code_review_regressions" << std::endl;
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
  test_transatlantic_voyage_and_immigration();
  test_europe_screen_trading_and_pricing();
  test_royal_tax_hikes_and_boycotts();
  test_dock_recruitment_and_purchases();
  test_render_europe_screen_and_dialogs();
  test_europe_arm_options_dialog();
  test_save07_europe_galleon_and_ore_miner();
  test_building_completed_colony_flow();
  test_spacebar_skip_and_end_of_turn_option();
  test_pioneer_multi_job_tools_consumption();
  test_starvation_vanishing_and_colony_born_profession();
  test_native_contact_on_land_and_brave_move();
  test_building_colony_woodcut_before_colony_screen();
  test_section1_dialog_and_placeholder_fixes();
  test_section2_audio_and_music_fixes();
  test_section6_europe_voyage_and_ui_fixes();
  test_section7_first_contact_and_dock_unit_types();
  test_code_review_regressions();

  std::cout << "========================================" << std::endl;
  std::cout << "All Epic 9 Turn Lifecycle Tests Passed!" << std::endl;
  std::cout << "========================================" << std::endl;
  return 0;
}
