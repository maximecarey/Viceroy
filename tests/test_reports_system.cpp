#include "colonize/GameData.h"
#include "game/GameState.h"
#include "game/MovementSystem.h"
#include "screens/ColonizopediaScreen.h"
#include "screens/ColonyAdviserScreen.h"
#include "screens/EconomicAdviserScreen.h"
#include "screens/ForeignAffairsScreen.h"
#include "screens/IndianAdviserScreen.h"
#include "screens/NavalAdviserScreen.h"
#include "screens/ReligiousAdviserScreen.h"
#include "screens/ScoreScreen.h"
#include "screens/TerrainInfoScreen.h"
#include "game/SaveGameLoader.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../src/viewer/src/stb_image_write.h"

#include <cassert>
#include <filesystem>
#include <iostream>

using namespace Viceroy;

static Colonize::GameData loadTestData() {
  Colonize::GameData gameData;
  std::filesystem::path assets = "assets";
  if (!std::filesystem::exists(assets)) {
    assets = "../assets";
  }
  bool ok = gameData.load(assets.string());
  assert(ok && "Failed to load game data");
  return gameData;
}

static void setupNations(GameState &state) {
  for (int i = 0; i < 4; ++i) {
    state.setPlayerControl(i, Colonize::PlayerControl::AI);
    state.setGold(static_cast<Colonize::Nation>(i), 1000);
    state.setTaxRate(static_cast<Colonize::Nation>(i), 5);
  }
  state.setPlayerControl(0, Colonize::PlayerControl::Human);
}

// ============================================================================
// F1: Terrain Information Screen Tests
// ============================================================================
void testTerrainInfoScreen() {
  std::cout << "Testing F1 TerrainInfoScreen...\n";
  GameState state;
  setupNations(state);
  Colonize::GameData gameData = loadTestData();

  TerrainInfoScreen screen(state, &gameData, 12, 34);
  assert(screen.getTileX() == 12);
  assert(screen.getTileY() == 34);

  // Escape exits screen
  SDL_Event escEvent{};
  escEvent.type = SDL_KEYDOWN;
  escEvent.key.keysym.sym = SDLK_ESCAPE;
  assert(screen.handleEvent(escEvent) == ScreenResult::PopScreen);

  // Enter exits screen
  SDL_Event enterEvent{};
  enterEvent.type = SDL_KEYDOWN;
  enterEvent.key.keysym.sym = SDLK_RETURN;
  assert(screen.handleEvent(enterEvent) == ScreenResult::PopScreen);

  // F1 hotkey opens Colonizopedia deep link (returns Continue as it pushes
  // screen)
  SDL_Event f1Event{};
  f1Event.type = SDL_KEYDOWN;
  f1Event.key.keysym.sym = SDLK_F1;
  assert(screen.handleEvent(f1Event) == ScreenResult::Continue);

  // Mouse click anywhere dismisses screen matching DOS Encyclopedia
  SDL_Event clickClose{};
  clickClose.type = SDL_MOUSEBUTTONDOWN;
  clickClose.button.button = SDL_BUTTON_LEFT;
  clickClose.button.x = 285;
  clickClose.button.y = 175;
  assert(screen.handleEvent(clickClose) == ScreenResult::PopScreen);

  SDL_Event clickAny{};
  clickAny.type = SDL_MOUSEBUTTONDOWN;
  clickAny.button.button = SDL_BUTTON_LEFT;
  clickAny.button.x = 50;
  clickAny.button.y = 50;
  assert(screen.handleEvent(clickAny) == ScreenResult::PopScreen);

    // Test visual render of tile (38, 38) from COLONY07.SAV
    std::filesystem::path savPath = "assets/COLONY07.SAV";
    if (!std::filesystem::exists(savPath)) savPath = "../assets/COLONY07.SAV";
    if (std::filesystem::exists(savPath)) {
        auto res = Viceroy::loadSaveGameFromFile(savPath.string());
        if (res.gameState) {
            res.gameState->setGameData(&gameData);
            SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
            SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(surface);

            AssetManager assetManager;
            assetManager.initialize(renderer, "assets");

            auto fontManager = std::make_shared<FontManager>();
            fontManager->setAssetsPath("assets");
            fontManager->loadDefaultPalette();
            fontManager->loadStandardFonts();

            LabelManager labelManager;
            labelManager.loadFromTextFile(gameData.getLabels());

            ScreenManager screenManager;
            screenManager.setRenderer(renderer);
            screenManager.setAssetManager(&assetManager);
            screenManager.setFontManager(fontManager);
            screenManager.setLabelManager(&labelManager);
            screenManager.setGameData(std::make_shared<Colonize::GameData>(gameData));
            screenManager.setPalette(fontManager->getPalette());
            screenManager.setAssetsPath("assets");

            auto infoScreen = std::make_unique<TerrainInfoScreen>(*res.gameState, &gameData, 38, 38);
            screenManager.pushScreen(std::move(infoScreen));
            screenManager.applyPendingTransitions();

            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderClear(renderer);
            screenManager.render(renderer);
            SDL_RenderPresent(renderer);

            std::string outPath = "/Users/maxime/.gemini/antigravity/brain/75a4ed53-5406-4a51-98d3-790d2591d9a9/viceroy_terrain_fixed.png";
            stbi_write_png(outPath.c_str(), surface->w, surface->h, 4, surface->pixels, surface->pitch);
            std::cout << "  Rendered TerrainInfoScreen to " << outPath << "\n";

            SDL_DestroyRenderer(renderer);
            SDL_FreeSurface(surface);
        }
    }

  std::cout << "  F1 TerrainInfoScreen passed.\n";
}

// ============================================================================
// F2: Religious Adviser Screen Tests
// ============================================================================
void testReligiousAdviserScreen() {
  std::cout << "Testing F2 ReligiousAdviserScreen...\n";
  GameState state;
  setupNations(state);
  Colonize::GameData gameData = loadTestData();

  // Colony 0: English, Church (tier 1), 1 preacher
  Colonize::ColonyData col0{};
  std::strncpy(col0.name, "Jamestown", sizeof(col0.name));
  col0.nation = 0; // English
  col0.population = 3;
  col0.buildings.church = 1;
  col0.occupation[0] = 16; // Preacher
  col0.profession[0] =
      static_cast<uint8_t>(Colonize::Profession::FirebrandPreacher);
  col0.occupation[1] = 0; // Farmer
  col0.profession[1] = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
  col0.occupation[2] = 0;
  col0.profession[2] = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
  state.getColonies().push_back(col0);

  // Colony 1: English, Cathedral (tier 2), 2 preachers
  Colonize::ColonyData col1{};
  std::strncpy(col1.name, "Plymouth", sizeof(col1.name));
  col1.nation = 0; // English
  col1.population = 4;
  col1.buildings.church = 2; // Cathedral
  col1.occupation[0] = 16;   // Preacher
  col1.profession[0] =
      static_cast<uint8_t>(Colonize::Profession::FreeColonist); // regular
  col1.occupation[1] = 16;                                      // Preacher
  col1.profession[1] =
      static_cast<uint8_t>(Colonize::Profession::FirebrandPreacher); // expert
  col1.occupation[2] = 0;
  col1.occupation[3] = 0;
  state.getColonies().push_back(col1);

  // Colony 2: French (should not appear in English adviser)
  Colonize::ColonyData col2{};
  std::strncpy(col2.name, "Quebec", sizeof(col2.name));
  col2.nation = 1; // French
  col2.population = 2;
  state.getColonies().push_back(col2);

  int clickedColony = -1;
  ReligiousAdviserScreen screen(state, &gameData,
                                [&](int idx) { clickedColony = idx; });

  screen.onEnter();
  const auto &entries = screen.getColonyEntries();
  assert(entries.size() == 2);

  // Jamestown
  assert(entries[0].colonyIndex == 0);
  assert(entries[0].colonyName == "Jamestown");
  assert(entries[0].buildingTier == 1);
  assert(entries[0].preachersCount == 1);
  assert(entries[0].crossesPerTurn ==
         3 + 6); // Church (3) + Expert Preacher (6) = 9

  // Plymouth
  assert(entries[1].colonyIndex == 1);
  assert(entries[1].colonyName == "Plymouth");
  assert(entries[1].buildingTier == 2);
  assert(entries[1].preachersCount == 2);
  assert(entries[1].crossesPerTurn ==
         6 + 3 + 6); // Cathedral (6) + Regular (3) + Expert (6) = 15

  // Click on Jamestown row to test drilldown
  SDL_Event clickColony{};
  clickColony.type = SDL_MOUSEBUTTONDOWN;
  clickColony.button.button = SDL_BUTTON_LEFT;
  clickColony.button.x = entries[0].clickRect.x + 10;
  clickColony.button.y = entries[0].clickRect.y + 5;
  assert(screen.handleEvent(clickColony) == ScreenResult::PopScreen);
  assert(clickedColony == 0);

  // Test hotkeys
  SDL_Event f2Event{};
  f2Event.type = SDL_KEYDOWN;
  f2Event.key.keysym.sym = SDLK_F2;
  assert(screen.handleEvent(f2Event) == ScreenResult::PopScreen);

  // Test visual render of ReligiousAdviserScreen
  SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
  SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(surface);

  AssetManager assetManager;
  assetManager.initialize(renderer, "assets");

  auto fontManager = std::make_shared<FontManager>();
  fontManager->setAssetsPath("assets");
  fontManager->loadDefaultPalette();
  fontManager->loadStandardFonts();

  LabelManager labelManager;
  labelManager.loadFromTextFile(gameData.getLabels());

  ScreenManager screenManager;
  screenManager.setRenderer(renderer);
  screenManager.setAssetManager(&assetManager);
  screenManager.setFontManager(fontManager);
  screenManager.setLabelManager(&labelManager);
  screenManager.setGameData(std::make_shared<Colonize::GameData>(gameData));
  screenManager.setPalette(fontManager->getPalette());
  screenManager.setAssetsPath("assets");

  auto relScreen = std::make_unique<ReligiousAdviserScreen>(state, &gameData);
  screenManager.pushScreen(std::move(relScreen));
  screenManager.applyPendingTransitions();

  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screenManager.render(renderer);
  SDL_RenderPresent(renderer);

  std::string outPath = "/Users/maxime/.gemini/antigravity/brain/75a4ed53-5406-4a51-98d3-790d2591d9a9/viceroy_religious_fixed.png";
  stbi_write_png(outPath.c_str(), surface->w, surface->h, 4, surface->pixels, surface->pitch);
  std::cout << "  Rendered ReligiousAdviserScreen to " << outPath << "\n";

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);

  std::cout << "  F2 ReligiousAdviserScreen passed.\n";
}

// ============================================================================
// F5: Economic Adviser Screen Tests
// ============================================================================
void testEconomicAdviserScreen() {
  std::cout << "Testing F5 EconomicAdviserScreen...\n";
  GameState state;
  setupNations(state);
  Colonize::GameData gameData = loadTestData();

  // Add English colony with Custom House, Fort, and Cathedral
  Colonize::ColonyData col{};
  std::strncpy(col.name, "Boston", sizeof(col.name));
  col.nation = 0;
  col.population = 6;
  col.buildings.customHouse = 1;
  col.buildings.stockade = 2; // Fort
  col.buildings.church = 2;   // Cathedral
  state.getColonies().push_back(col);

  EconomicAdviserScreen screen(state, &gameData);
  screen.onEnter();

  int upkeep = screen.getTotalBuildingUpkeep();
  // Upkeep should be sum of Custom House (15) + Fort (10) + Cathedral (15) = 40
  assert(upkeep == 40);

  // Test exit via F5 and Escape
  SDL_Event f5Event{};
  f5Event.type = SDL_KEYDOWN;
  f5Event.key.keysym.sym = SDLK_F5;
  assert(screen.handleEvent(f5Event) == ScreenResult::PopScreen);

  SDL_Event escEvent{};
  escEvent.type = SDL_KEYDOWN;
  escEvent.key.keysym.sym = SDLK_ESCAPE;
  assert(screen.handleEvent(escEvent) == ScreenResult::PopScreen);

  std::cout << "  F5 EconomicAdviserScreen passed.\n";
}

// ============================================================================
// F6: Colony Adviser Screen Tests
// ============================================================================
void testColonyAdviserScreen() {
  std::cout << "Testing F6 ColonyAdviserScreen...\n";
  GameState state;
  setupNations(state);
  Colonize::GameData gameData = loadTestData();

  // Colony 0: Pop 3, 2 expert farmers, producing building
  Colonize::ColonyData col0{};
  std::strncpy(col0.name, "New York", sizeof(col0.name));
  col0.nation = 0;
  col0.population = 3;
  col0.stock[0] = 50;     // food stock
  col0.occupation[0] = 0; // farmer
  col0.profession[0] = static_cast<uint8_t>(Colonize::Profession::ExpertFarmer);
  col0.occupation[1] = 0; // farmer
  col0.profession[1] = static_cast<uint8_t>(Colonize::Profession::ExpertFarmer);
  col0.occupation[2] = 1; // carpenter
  col0.profession[2] =
      static_cast<uint8_t>(Colonize::Profession::MasterCarpenter);
  col0.buildingInProduction = 0; // Stockade
  col0.hammers = 32;
  col0.rebelDividend = 6;
  col0.rebelDivisor = 10; // 60% SoL
  state.getColonies().push_back(col0);

  // Colony 1: Pop 2
  Colonize::ColonyData col1{};
  std::strncpy(col1.name, "Philadelphia", sizeof(col1.name));
  col1.nation = 0;
  col1.population = 2;
  col1.stock[0] = 20;
  col1.rebelDividend = 2;
  col1.rebelDivisor = 10;          // 20% SoL
  col1.buildingInProduction = 255; // None
  state.getColonies().push_back(col1);

  int zoomedColony = -1;
  ColonyAdviserScreen screen(state, &gameData,
                             [&](int idx) { zoomedColony = idx; });

  screen.onEnter();
  const auto &rows = screen.getRows();
  assert(rows.size() == 2);

  assert(rows[0].colonyIndex == 0);
  assert(rows[0].name == "New York");
  assert(rows[0].population == 3);
  assert(rows[0].foodStock == 50);
  // Food delta: 2 base + 6 (farmer 1) + 6 (farmer 2) - 6 (pop 3 * 2) = +8
  assert(rows[0].foodDelta == 8);
  assert(rows[0].solPercent == 60);

  assert(rows[1].colonyIndex == 1);
  assert(rows[1].name == "Philadelphia");
  assert(rows[1].population == 2);
  assert(rows[1].solPercent == 20);

  // Test drilldown on colony 0
  SDL_Event clickRow{};
  clickRow.type = SDL_MOUSEBUTTONDOWN;
  clickRow.button.button = SDL_BUTTON_LEFT;
  clickRow.button.x = rows[0].clickRect.x + 10;
  clickRow.button.y = rows[0].clickRect.y + 5;
  assert(screen.handleEvent(clickRow) == ScreenResult::PopScreen);
  assert(zoomedColony == 0);

  // Test F6 hotkey
  SDL_Event f6Event{};
  f6Event.type = SDL_KEYDOWN;
  f6Event.key.keysym.sym = SDLK_F6;
  assert(screen.handleEvent(f6Event) == ScreenResult::PopScreen);

  std::cout << "  F6 ColonyAdviserScreen passed.\n";
}

// ============================================================================
// F7: Naval Adviser Screen Tests
// ============================================================================
void testNavalAdviserScreen() {
  std::cout << "Testing F7 NavalAdviserScreen...\n";
  GameState state;
  setupNations(state);
  Colonize::GameData gameData = loadTestData();

  // Unit 0: Human Caravel in Europe Port
  Colonize::UnitData ship0{};
  ship0.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
  ship0.owner = 0;
  ship0.setEuropeTransitState(Colonize::EuropeTransitState::InPort, 0);
  state.getUnits().push_back(ship0);

  // Unit 1: Human Merchantman on High Seas bound for America
  Colonize::UnitData ship1{};
  ship1.type = static_cast<uint8_t>(Colonize::UnitType::Merchantman);
  ship1.owner = 0;
  ship1.setEuropeTransitState(Colonize::EuropeTransitState::BoundForAmerica, 0);
  ship1.setTransitTurns(2);
  state.getUnits().push_back(ship1);

  // Unit 2: Free Colonist (Land unit, should be ignored)
  Colonize::UnitData unit2{};
  unit2.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
  unit2.owner = 0;
  state.getUnits().push_back(unit2);

  // Unit 3: French Galleon (AI ship, should be ignored)
  Colonize::UnitData ship3{};
  ship3.type = static_cast<uint8_t>(Colonize::UnitType::Galleon);
  ship3.owner = 1;
  state.getUnits().push_back(ship3);

  int zoomedUnit = -1;
  bool openedEurope = false;
  NavalAdviserScreen screen(
      state, &gameData, [&](int u) { zoomedUnit = u; },
      [&]() { openedEurope = true; });

  screen.onEnter();
  const auto &ships = screen.getShips();
  assert(ships.size() == 2);

  // Ship 0: Caravel in Europe
  assert(ships[0].unitIndex == 0);
  assert(ships[0].shipType == "Caravel");
  assert(ships[0].isInEurope == true);

  // Ship 1: Merchantman Bound for America
  assert(ships[1].unitIndex == 1);
  assert(ships[1].shipType == "Merchantman");
  assert(ships[1].isInEurope == false);

  // Click on Ship 0 triggers open Europe callback
  SDL_Event clickEuropeShip{};
  clickEuropeShip.type = SDL_MOUSEBUTTONDOWN;
  clickEuropeShip.button.button = SDL_BUTTON_LEFT;
  clickEuropeShip.button.x = ships[0].clickRect.x + 10;
  clickEuropeShip.button.y = ships[0].clickRect.y + 5;
  assert(screen.handleEvent(clickEuropeShip) == ScreenResult::PopScreen);
  assert(openedEurope == true);

  // Click on Ship 1 triggers zoom to unit callback
  SDL_Event clickOceanShip{};
  clickOceanShip.type = SDL_MOUSEBUTTONDOWN;
  clickOceanShip.button.button = SDL_BUTTON_LEFT;
  clickOceanShip.button.x = ships[1].clickRect.x + 10;
  clickOceanShip.button.y = ships[1].clickRect.y + 5;
  assert(screen.handleEvent(clickOceanShip) == ScreenResult::PopScreen);
  assert(zoomedUnit == 1);

  // Test F7 key
  SDL_Event f7Event{};
  f7Event.type = SDL_KEYDOWN;
  f7Event.key.keysym.sym = SDLK_F7;
  assert(screen.handleEvent(f7Event) == ScreenResult::PopScreen);

  std::cout << "  F7 NavalAdviserScreen passed.\n";
}

// ============================================================================
// F8: Foreign Affairs Adviser Screen Tests
// ============================================================================
void testForeignAffairsScreen() {
  std::cout << "Testing F8 ForeignAffairsScreen...\n";
  GameState state;
  setupNations(state);
  Colonize::GameData gameData = loadTestData();

  // Set diplomatic state: English (0) at war with French (1), bitmask: (1 << 1)
  state.getPlayer(0).diplomacy = (1 << 1);

  // Add 2 French colonies
  Colonize::ColonyData frCol1{};
  frCol1.nation = 1;
  frCol1.population = 4;
  state.getColonies().push_back(frCol1);

  Colonize::ColonyData frCol2{};
  frCol2.nation = 1;
  frCol2.population = 5;
  state.getColonies().push_back(frCol2);

  // Without Jan de Witt
  {
    ForeignAffairsScreen screen(state, &gameData);
    screen.onEnter();
    assert(!screen.hasJanDeWitt());
    const auto &rivals = screen.getRivals();
    assert(rivals.size() == 3); // French, Spanish, Dutch

    // French rival
    assert(rivals[0].nationIndex == 1);
    assert(rivals[0].isAtWar == true);
    assert(rivals[0].colonyCount == 2);
    assert(rivals[0].population == 9);

    // Spanish rival (at peace)
    assert(rivals[1].nationIndex == 2);
    assert(rivals[1].isAtWar == false);

    // Dutch rival (at peace)
    assert(rivals[2].nationIndex == 3);
    assert(rivals[2].isAtWar == false);

    // Test F8 key
    SDL_Event f8Event{};
    f8Event.type = SDL_KEYDOWN;
    f8Event.key.keysym.sym = SDLK_F8;
    assert(screen.handleEvent(f8Event) == ScreenResult::PopScreen);
  }

  // With Jan de Witt in Congress
  state.setFoundingFatherOwner(Colonize::FoundingFatherId::JanDeWitt, 0);
  {
    ForeignAffairsScreen screen(state, &gameData);
    screen.onEnter();
    assert(screen.hasJanDeWitt());
  }

  std::cout << "  F8 ForeignAffairsScreen passed.\n";
}

// ============================================================================
// F9: Indian Adviser Screen Tests
// ============================================================================
void testIndianAdviserScreen() {
  std::cout << "Testing F9 IndianAdviserScreen...\n";
  GameState state;
  setupNations(state);
  Colonize::GameData gameData = loadTestData();

  // Add Indian settlements: 2 for Incas (tribe 0), 1 with mission for human
  // nation (0)
  Colonize::TribeData vil0{};
  vil0.nation = 0;  // Incas
  vil0.mission = 0; // English mission
  state.getTribes().push_back(vil0);

  Colonize::TribeData vil1{};
  vil1.nation = 0;     // Incas
  vil1.mission = 0xFF; // No mission
  state.getTribes().push_back(vil1);

  IndianAdviserScreen screen(state, &gameData);
  screen.onEnter();
  const auto &tribes = screen.getTribes();
  assert(tribes.size() == 8);

  // Incas
  assert(tribes[0].tribeIndex == 0);
  assert(tribes[0].name == "Incas");
  assert(tribes[0].settlementsDiscovered == 2);
  assert(tribes[0].activeMissions == 1);
  assert(tribes[0].skillTaught == "Expert Silver Miner");

  // Test F9 hotkey
  SDL_Event f9Event{};
  f9Event.type = SDL_KEYDOWN;
  f9Event.key.keysym.sym = SDLK_F9;
  assert(screen.handleEvent(f9Event) == ScreenResult::PopScreen);

  std::cout << "  F9 IndianAdviserScreen passed.\n";
}

// ============================================================================
// F10: Colonization Score Screen Tests
// ============================================================================
void testScoreScreen() {
  std::cout << "Testing F10 ScoreScreen...\n";
  GameState state;
  setupNations(state);
  Colonize::GameData gameData = loadTestData();

  // Verify calculation functions
  int baseScore =
      state.calculateFinalScore(Colonize::Nation::English, gameData);
  assert(baseScore >= 0);
  int rank = state.calculateEpitaphRank(baseScore);
  assert(rank >= 0 && rank < 24);

  ScoreScreen screen(state, &gameData);
  screen.onEnter();

  // Test exit via F10, Enter, and Escape
  SDL_Event f10Event{};
  f10Event.type = SDL_KEYDOWN;
  f10Event.key.keysym.sym = SDLK_F10;
  assert(screen.handleEvent(f10Event) == ScreenResult::PopScreen);

  SDL_Event escEvent{};
  escEvent.type = SDL_KEYDOWN;
  escEvent.key.keysym.sym = SDLK_ESCAPE;
  assert(screen.handleEvent(escEvent) == ScreenResult::PopScreen);

  std::cout << "  F10 ScoreScreen passed.\n";
}

// ============================================================================
// Story 10.2: Colonizopedia Interactive Reference Tests
// ============================================================================
void testColonizopediaScreen() {
  std::cout << "Testing ColonizopediaScreen...\n";
  GameState state;
  setupNations(state);
  Colonize::GameData gameData = loadTestData();

  ColonizopediaScreen screen(state, &gameData);
  screen.onEnter();

  // Initial state: Main Categories menu
  assert(screen.getCurrentCategory() == ColonizopediaCategory::MainCategories);
  assert(screen.getCurrentTopicIndex() == -1);

  // 1. Cargo Category
  screen.selectCategory(ColonizopediaCategory::Cargo);
  assert(screen.getCurrentCategory() == ColonizopediaCategory::Cargo);
  assert(screen.getTopics().size() == 16);
  assert(screen.getTopics()[0].title == "Food");
  assert(screen.getTopics()[0].entryTag == "CARGO0");
  assert(screen.getTopics()[15].title == "Muskets");
  assert(screen.getTopics()[15].entryTag == "CARGO15");

  // 2. Units Category
  screen.selectCategory(ColonizopediaCategory::Units);
  assert(screen.getCurrentCategory() == ColonizopediaCategory::Units);
  assert(screen.getTopics().size() == 24);
  assert(screen.getTopics()[0].entryTag == "UNIT0");

  // 3. Terrain Category
  screen.selectCategory(ColonizopediaCategory::Terrain);
  assert(screen.getCurrentCategory() == ColonizopediaCategory::Terrain);
  assert(screen.getTopics().size() == 29);
  assert(screen.getTopics()[0].entryTag == "TERRAIN0");

  // 4. Skills Category
  screen.selectCategory(ColonizopediaCategory::Skills);
  assert(screen.getCurrentCategory() == ColonizopediaCategory::Skills);
  assert(screen.getTopics().size() == 28);
  assert(screen.getTopics()[0].entryTag == "JOB0");

  // 5. Buildings Category
  screen.selectCategory(ColonizopediaCategory::Buildings);
  assert(screen.getCurrentCategory() == ColonizopediaCategory::Buildings);
  assert(screen.getTopics().size() == 42);
  assert(screen.getTopics()[0].entryTag == "BUILDING0");

  // 6. Founding Fathers Category
  screen.selectCategory(ColonizopediaCategory::FoundingFathers);
  assert(screen.getCurrentCategory() == ColonizopediaCategory::FoundingFathers);
  assert(screen.getTopics().size() == 25);
  assert(screen.getTopics()[0].entryTag == "FATHER0");

  // 7. Concepts Category
  screen.selectCategory(ColonizopediaCategory::Concepts);
  assert(screen.getCurrentCategory() == ColonizopediaCategory::Concepts);
  assert(screen.getTopics().size() == 12);
  assert(screen.getTopics()[0].entryTag == "CONCEPT0");

  // Deep Linking Constructor Test
  ColonizopediaScreen deepScreen(state, &gameData,
                                 ColonizopediaCategory::Terrain, 3);
  deepScreen.onEnter();
  assert(deepScreen.getCurrentCategory() == ColonizopediaCategory::Terrain);
  assert(deepScreen.getCurrentTopicIndex() == 3);

  // Navigation drilldown & back-stack testing:
  // When viewing an article, Escape goes back to topic list.
  SDL_Event escArticle{};
  escArticle.type = SDL_KEYDOWN;
  escArticle.key.keysym.sym = SDLK_ESCAPE;
  assert(deepScreen.handleEvent(escArticle) == ScreenResult::Continue);
  assert(deepScreen.getCurrentTopicIndex() == -1);

  // From topic list, Escape goes back to Main Categories
  SDL_Event escTopicList{};
  escTopicList.type = SDL_KEYDOWN;
  escTopicList.key.keysym.sym = SDLK_ESCAPE;
  assert(deepScreen.handleEvent(escTopicList) == ScreenResult::Continue);
  assert(deepScreen.getCurrentCategory() ==
         ColonizopediaCategory::MainCategories);

  // From Main Categories, Escape closes screen
  SDL_Event escMainMenu{};
  escMainMenu.type = SDL_KEYDOWN;
  escMainMenu.key.keysym.sym = SDLK_ESCAPE;
  assert(deepScreen.handleEvent(escMainMenu) == ScreenResult::PopScreen);

  std::cout << "  ColonizopediaScreen passed.\n";
}

int main() {
  std::cout << "=== Running Epic 10 Reports & Colonizopedia Test Suite ===\n";
  testTerrainInfoScreen();
  testReligiousAdviserScreen();
  testEconomicAdviserScreen();
  testColonyAdviserScreen();
  testNavalAdviserScreen();
  testForeignAffairsScreen();
  testIndianAdviserScreen();
  testScoreScreen();
  testColonizopediaScreen();
  std::cout << "=== All Epic 10 Reports & Colonizopedia Tests PASSED! ===\n";
  return 0;
}
