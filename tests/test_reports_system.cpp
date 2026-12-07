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
#include "widgets/Dialog.h"
#include "TestFixturePaths.h"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../src/viewer/src/stb_image_write.h"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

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
    std::filesystem::path savPath = ViceroyTest::getSaveFixturePath("COLONY07.SAV");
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
         2 + 6); // Church (2) + Expert Preacher (6) = 8

  // Plymouth
  assert(entries[1].colonyIndex == 1);
  assert(entries[1].colonyName == "Plymouth");
  assert(entries[1].buildingTier == 2);
  assert(entries[1].preachersCount == 2);
  assert(entries[1].crossesPerTurn ==
         3 + 6 + 12); // Cathedral (3) + Regular*2 (6) + Expert*2 (12) = 21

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
  assert(ships[1].location == "High Seas");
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

  // Initial default state: Complete index (16 + 23 + 21 + 27 + 38 + 25 + 12 = 162)
  assert(screen.getCurrentCategory() == ColonizopediaCategory::Complete);
  assert(screen.getCurrentTopicIndex() == -1);
  assert(screen.getTopics().size() == 162);

  // Verify LABELS.TXT @MISC indices (Veteran, and, title, (More), (Exit), Fish, With, Unit Stats)
  assert(screen.getResolvedLabel(65) == "Veteran");
  assert(screen.getResolvedLabel(106) == "and");
  assert(screen.getResolvedLabel(108) == "ENCYCLOPEDIA OF COLONIZATION");
  assert(screen.getResolvedLabel(109) == "(More)");
  assert(screen.getResolvedLabel(110) == "(Exit)");
  assert(screen.getResolvedLabel(177) == "Fish");
  assert(screen.getResolvedLabel(178) == "With");
  assert(screen.getResolvedLabel(179) == "Combat");
  assert(screen.getResolvedLabel(180) == "Attack");
  assert(screen.getResolvedLabel(181) == "Cargo Holds");
  assert(screen.getResolvedLabel(182) == "Moves");
  assert(screen.getResolvedLabel(201) == "Damaged");

  // Verify Unit variation sprites, labels, and single-line stats
  {
    auto colonistSprites = ColonizopediaScreen::getUnitVariationSprites(0);
    assert(colonistSprites.size() == 26);
    assert(colonistSprites[0] == 100);
    assert(colonistSprites[1] == 106);
    assert(colonistSprites[2] == 107);
    assert(colonistSprites[3] == 66);
    assert(colonistSprites[4] == 81);
    assert(colonistSprites[22] == 101);
    assert(colonistSprites[23] == 102);
    assert(colonistSprites[24] == 60);
    assert(colonistSprites[25] == 105);
    assert(std::count(colonistSprites.begin(), colonistSprites.end(), size_t{102}) == 1);
    assert(std::count(colonistSprites.begin(), colonistSprites.end(), size_t{99}) == 0);

    assert((ColonizopediaScreen::getUnitVariationSprites(1) == std::vector<size_t>{ 74, 102 }));
    assert((ColonizopediaScreen::getUnitVariationSprites(2) == std::vector<size_t>{ 73, 101 }));
    assert((ColonizopediaScreen::getUnitVariationSprites(3) == std::vector<size_t>{ 77, 105 }));
    assert((ColonizopediaScreen::getUnitVariationSprites(4) == std::vector<size_t>{ 76, 104 }));
    assert((ColonizopediaScreen::getUnitVariationSprites(5) == std::vector<size_t>{ 75, 103 }));
    assert((ColonizopediaScreen::getUnitVariationSprites(11) == std::vector<size_t>{ 9, 65 }));
    assert((ColonizopediaScreen::getUnitVariationSprites(13) == std::vector<size_t>{ 5 }));
    assert((ColonizopediaScreen::getUnitVariationSprites(18) == std::vector<size_t>{ 127 }));
    assert((ColonizopediaScreen::getUnitVariationSprites(19) == std::vector<size_t>{ 109 }));

    assert(screen.formatUnitVariationLabel(0, "Colonists") == "Colonists");
    assert(screen.formatUnitVariationLabel(1, "Soldiers") == "Soldiers (and Veteran Soldiers)");
    assert(screen.formatUnitVariationLabel(2, "Pioneers") == "Pioneers (and Hardy Pioneers)");
    assert(screen.formatUnitVariationLabel(3, "Missionaries") == "Missionaries (and Jesuit Missionaries)");
    assert(screen.formatUnitVariationLabel(4, "Dragoons") == "Dragoons (and Veteran Dragoons)");
    assert(screen.formatUnitVariationLabel(5, "Scouts") == "Scouts (and Seasoned Scouts)");
    assert(screen.formatUnitVariationLabel(11, "Artillery") == "Artillery (and Damaged Artillery)");
    assert(screen.formatUnitVariationLabel(13, "Caravel") == "Caravel");

    assert(screen.formatUnitStatsLine(0) == "Combat: 1   Moves: 1");
    assert(screen.formatUnitStatsLine(1) == "Combat: 2   (Veteran: 3)   Moves: 1");
    assert(screen.formatUnitStatsLine(4) == "Combat: 3   (Veteran: 4)   Moves: 4");
    assert(screen.formatUnitStatsLine(11) == "Combat: 5   (Attack: +2 Damaged: -2)   Moves: 1");
    assert(screen.formatUnitStatsLine(12) == "Combat: 1   Moves: 2   (Cargo Holds: 2)");
    assert(screen.formatUnitStatsLine(13) == "Combat: 2   Moves: 4   (Cargo Holds: 2)");
    assert(screen.formatUnitStatsLine(18) == "Combat: 24   Moves: 5   (Cargo Holds: 6)");
    assert(screen.formatUnitStatsLine(10) == "Combat: 0   Moves: 1");
  }

  // Verify Cargo production chain rows
  {
    auto foodRows = ColonizopediaScreen::getCargoProductionRows(0);
    assert(foodRows.size() == 2);
    assert(foodRows[0].cargoId == 0 && foodRows[0].profId == 0);
    assert(foodRows[1].cargoId == -1 && foodRows[1].profId == 8);

    auto sugarRows = ColonizopediaScreen::getCargoProductionRows(1);
    auto rumRows = ColonizopediaScreen::getCargoProductionRows(9);
    assert(sugarRows.size() == 2 && rumRows.size() == 2);
    assert(sugarRows[0].cargoId == 1 && sugarRows[0].profId == 1);
    assert(sugarRows[1].cargoId == 9 && sugarRows[1].profId == 9);
    assert(rumRows[0].cargoId == 1 && rumRows[0].profId == 1);
    assert(rumRows[1].cargoId == 9 && rumRows[1].profId == 9);

    auto lumberRows = ColonizopediaScreen::getCargoProductionRows(5);
    assert(lumberRows.size() == 2);
    assert(lumberRows[0].cargoId == 5 && lumberRows[0].profId == 5);
    assert(lumberRows[1].cargoId == 16 && lumberRows[1].profId == 13);

    for (int id : {6, 14, 15}) {
      auto metalRows = ColonizopediaScreen::getCargoProductionRows(id);
      assert(metalRows.size() == 3);
      assert(metalRows[0].cargoId == 6 && metalRows[0].profId == 6);
      assert(metalRows[1].cargoId == 14 && metalRows[1].profId == 14);
      assert(metalRows[2].cargoId == 15 && metalRows[2].profId == 15);
    }

    auto silverRows = ColonizopediaScreen::getCargoProductionRows(7);
    assert(silverRows.size() == 1);
    assert(silverRows[0].cargoId == 7 && silverRows[0].profId == 7);

    auto horseRows = ColonizopediaScreen::getCargoProductionRows(8);
    auto tradeRows = ColonizopediaScreen::getCargoProductionRows(13);
    assert(horseRows.size() == 1 && horseRows[0].cargoId == 8 && horseRows[0].profId == -1);
    assert(tradeRows.size() == 1 && tradeRows[0].cargoId == 13 && tradeRows[0].profId == -1);
  }

  // Verify multi-line {...} emphasis preservation across continuation lines
  {
    const auto* cargo14 = gameData.getPedia().getEntry("CARGO14");
    assert(cargo14 != nullptr && cargo14->lines.size() >= 2);
    assert(!cargo14->lines.back().spans.empty());
    assert(cargo14->lines[cargo14->lines.size() - 2].spans[0].emphasized == true);
    assert(cargo14->lines.back().spans[0].emphasized == true);

    const auto* building0 = gameData.getPedia().getEntry("BUILDING0");
    assert(building0 != nullptr && building0->lines.size() >= 2);
    assert(!building0->lines.back().spans.empty());
    assert(building0->lines[building0->lines.size() - 2].spans[0].emphasized == true);
    assert(building0->lines.back().spans[0].emphasized == true);
  }

  // 1. Cargo Category
  screen.selectCategory(ColonizopediaCategory::Cargo);
  assert(screen.getCurrentCategory() == ColonizopediaCategory::Cargo);
  assert(screen.getTopics().size() == 16);
  assert(screen.getTopics()[0].title == "Food");
  assert(screen.getTopics()[0].entryTag == "CARGO0");
  assert(screen.getTopics()[15].title == "Muskets");
  assert(screen.getTopics()[15].entryTag == "CARGO15");

  // 2. Units Category (0..22, skipping empty UNIT23)
  screen.selectCategory(ColonizopediaCategory::Units);
  assert(screen.getCurrentCategory() == ColonizopediaCategory::Units);
  assert(screen.getTopics().size() == 23);
  assert(screen.getTopics()[0].entryTag == "UNIT0");
  assert(screen.getTopics()[22].entryTag == "UNIT22");

  // 3. Terrain Category (0..15 + 24..28 = 21 entries, skipping duplicate 16..23)
  screen.selectCategory(ColonizopediaCategory::Terrain);
  assert(screen.getCurrentCategory() == ColonizopediaCategory::Terrain);
  assert(screen.getTopics().size() == 21);
  assert(screen.getTopics()[0].entryTag == "TERRAIN0");
  assert(screen.getTopics()[16].title == "Arctic");
  assert(screen.getTopics()[16].entryTag == "TERRAIN24");
  assert(screen.getTopics()[20].title == "Hills");
  assert(screen.getTopics()[20].entryTag == "TERRAIN28");

  // 4. Skills Category (0..27 skipping empty JOB18 Student = 27 entries)
  screen.selectCategory(ColonizopediaCategory::Skills);
  assert(screen.getCurrentCategory() == ColonizopediaCategory::Skills);
  assert(screen.getTopics().size() == 27);
  assert(screen.getTopics()[0].entryTag == "JOB0");
  assert(screen.getTopics()[18].entryTag == "JOB19");

  // 5. Buildings Category (0..41 skipping 10, 11, 30, 31 = 38 entries)
  screen.selectCategory(ColonizopediaCategory::Buildings);
  assert(screen.getCurrentCategory() == ColonizopediaCategory::Buildings);
  assert(screen.getTopics().size() == 38);
  assert(screen.getTopics()[0].entryTag == "BUILDING0");
  assert(screen.getTopics()[37].entryTag == "BUILDING41");

  // 6. Founding Fathers Category
  screen.selectCategory(ColonizopediaCategory::FoundingFathers);
  assert(screen.getCurrentCategory() == ColonizopediaCategory::FoundingFathers);
  assert(screen.getTopics().size() == 25);
  assert(screen.getTopics()[0].entryTag == "FATHER0");

  // 7. Concepts (Miscellaneous) Category from PEDIA.TXT @MISCELLANEOUS
  screen.selectCategory(ColonizopediaCategory::Concepts);
  assert(screen.getCurrentCategory() == ColonizopediaCategory::Concepts);
  assert(screen.getTopics().size() == 12);
  assert(screen.getTopics()[0].title == "Disband");
  assert(screen.getTopics()[0].entryTag == "MISC0");
  assert(screen.getTopics()[11].title == "Hammers");
  assert(screen.getTopics()[11].entryTag == "MISC11");

  // Pagination button (More) on Cargo (16 topics -> 2 pages of 12): press-sink-release
  screen.selectCategory(ColonizopediaCategory::Cargo);
  assert(screen.getTopicPage() == 0);
  assert(!screen.hasPressedButton());

  SDL_Event moreDown{};
  moreDown.type = SDL_MOUSEBUTTONDOWN;
  moreDown.button.button = SDL_BUTTON_LEFT;
  moreDown.button.x = 210;
  moreDown.button.y = 180;

  SDL_Event moreUp{};
  moreUp.type = SDL_MOUSEBUTTONUP;
  moreUp.button.button = SDL_BUTTON_LEFT;
  moreUp.button.x = 210;
  moreUp.button.y = 180;

  assert(screen.handleEvent(moreDown) == ScreenResult::Continue);
  assert(screen.hasPressedButton());
  assert(screen.getTopicPage() == 0);
  assert(screen.handleEvent(moreUp) == ScreenResult::Continue);
  assert(!screen.hasPressedButton());
  assert(screen.getTopicPage() == 1);

  assert(screen.handleEvent(moreDown) == ScreenResult::Continue);
  assert(screen.hasPressedButton());
  assert(screen.handleEvent(moreUp) == ScreenResult::Continue);
  assert(!screen.hasPressedButton());
  assert(screen.getTopicPage() == 0);

  // Dragging cursor off (More) before release cancels activation
  assert(screen.handleEvent(moreDown) == ScreenResult::Continue);
  assert(screen.hasPressedButton());
  SDL_Event moveOut{};
  moveOut.type = SDL_MOUSEMOTION;
  moveOut.motion.x = 10;
  moveOut.motion.y = 10;
  assert(screen.handleEvent(moveOut) == ScreenResult::Continue);
  assert(!screen.hasPressedButton());
  SDL_Event upOut{};
  upOut.type = SDL_MOUSEBUTTONUP;
  upOut.button.button = SDL_BUTTON_LEFT;
  upOut.button.x = 10;
  upOut.button.y = 10;
  assert(screen.handleEvent(upOut) == ScreenResult::Continue);
  assert(!screen.hasPressedButton());
  assert(screen.getTopicPage() == 0);

  // Clicking a topic card (slot 0 on Cargo page 0) via press + release opens topic,
  // and OK button returns to topic list
  SDL_Event cardDown{};
  cardDown.type = SDL_MOUSEBUTTONDOWN;
  cardDown.button.button = SDL_BUTTON_LEFT;
  cardDown.button.x = 40;
  cardDown.button.y = 40;
  SDL_Event cardUp = cardDown;
  cardUp.type = SDL_MOUSEBUTTONUP;
  assert(screen.handleEvent(cardDown) == ScreenResult::Continue);
  assert(screen.hasPressedButton());
  assert(screen.getCurrentTopicIndex() == -1);
  assert(screen.handleEvent(cardUp) == ScreenResult::Continue);
  assert(!screen.hasPressedButton());
  assert(screen.getCurrentTopicIndex() == 0);

  SDL_Event okDown{};
  okDown.type = SDL_MOUSEBUTTONDOWN;
  okDown.button.button = SDL_BUTTON_LEFT;
  okDown.button.x = 30;
  okDown.button.y = 185;
  SDL_Event okUp = okDown;
  okUp.type = SDL_MOUSEBUTTONUP;
  assert(screen.handleEvent(okDown) == ScreenResult::Continue);
  assert(screen.hasPressedButton());
  assert(screen.handleEvent(okUp) == ScreenResult::Continue);
  assert(!screen.hasPressedButton());
  assert(screen.getCurrentTopicIndex() == -1);

  // Clicking Exit directly pops the screen from a category page on release
  SDL_Event exitDown{};
  exitDown.type = SDL_MOUSEBUTTONDOWN;
  exitDown.button.button = SDL_BUTTON_LEFT;
  exitDown.button.x = 280;
  exitDown.button.y = 180;
  SDL_Event exitUp = exitDown;
  exitUp.type = SDL_MOUSEBUTTONUP;
  assert(screen.handleEvent(exitDown) == ScreenResult::Continue);
  assert(screen.hasPressedButton());
  assert(screen.handleEvent(exitUp) == ScreenResult::PopScreen);

  // Deep Linking Constructor Test (TERRAIN3)
  {
    ColonizopediaScreen deepScreen(state, &gameData,
                                   ColonizopediaCategory::Terrain, 3);
    deepScreen.onEnter();
    assert(deepScreen.getCurrentCategory() == ColonizopediaCategory::Terrain);
    assert(deepScreen.getCurrentTopicIndex() == 3);
    assert(deepScreen.getTopics()[3].entryTag == "TERRAIN3");

    // When viewing an article, Escape goes back to topic list.
    SDL_Event escArticle{};
    escArticle.type = SDL_KEYDOWN;
    escArticle.key.keysym.sym = SDLK_ESCAPE;
    assert(deepScreen.handleEvent(escArticle) == ScreenResult::Continue);
    assert(deepScreen.getCurrentTopicIndex() == -1);

    // From topic list, Escape directly pops Colonizopedia (no intermediate category menu)
    SDL_Event escTopicList{};
    escTopicList.type = SDL_KEYDOWN;
    escTopicList.key.keysym.sym = SDLK_ESCAPE;
    assert(deepScreen.handleEvent(escTopicList) == ScreenResult::PopScreen);
  }

  // Deep Linking Constructor Test for Other Terrain (TERRAIN25 Ocean -> list index 17)
  {
    ColonizopediaScreen deepOcean(state, &gameData,
                                  ColonizopediaCategory::Terrain, 25);
    deepOcean.onEnter();
    assert(deepOcean.getCurrentCategory() == ColonizopediaCategory::Terrain);
    assert(deepOcean.getCurrentTopicIndex() == 17);
    assert(deepOcean.getTopics()[17].entryTag == "TERRAIN25");
  }

  std::cout << "  ColonizopediaScreen passed.\n";
}


static void testDialogSelfDestructionSafety() {
  DialogSpec spec;
  spec.name = "SELFDESTRUCT";
  spec.lines = {"Choose option:"};
  DialogSpec::Option opt;
  opt.text = "Destroy dialog";
  spec.options.push_back(opt);

  auto dlg = std::make_unique<Dialog>(spec);
  int activatedIdx = -1;
  dlg->setOptionActivatedCallback([&](Dialog&, int idx) {
    activatedIdx = idx;
    dlg.reset();
  });

  bool ok = dlg->activateOption(0);
  assert(ok);
  assert(activatedIdx == 0);
  assert(dlg == nullptr);
  std::cout << "  Dialog self-destruction safety passed.\n";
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
  testDialogSelfDestructionSafety();
  std::cout << "=== All Epic 10 Reports & Colonizopedia Tests PASSED! ===\n";
  return 0;
}
