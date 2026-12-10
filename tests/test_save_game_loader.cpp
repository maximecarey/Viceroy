#include <cassert>
#include <filesystem>
#include <fstream>
#include <cstddef>
#include <sstream>
#include <iostream>
#include <string>
#include <vector>

#include "Dialog.h"
#include "TestFixturePaths.h"
#include "DialogRenderer.h"
#include "EntityRenderer.h"
#include "GameState.h"
#include "MapViewportWidget.h"
#include "MiniMapWidget.h"
#include "SaveGameLoader.h"
#include "Screen.h"
#include "SidePanelWidget.h"
#include "colonize/ColorCycle.h"
#include "colonize/GameData.h"
#include "colonize/PhysSprites.h"
#include "colonize/TextParser.h"
#include "game/CombatSystem.h"
#include "game/ExplorationSystem.h"
#include "game/MovementSystem.h"
#include "game/NewGameSetupSystem.h"
#include "game/TurnSystem.h"
#include "game/UnitActionSystem.h"
#include "game/UnitSelectionDialog.h"
#include "game/ai/AITurnManager.h"
#include "game/mapgen/ClassicDosMapGenerator.h"
#include "game/mapgen/TribePlacementSystem.h"
#include "models/Colony.h"
#include "rendering/RenderUtils.h"
#include "rendering/TileRenderer.h"
#include "screens/ColonyScreen.h"
#include "screens/GameScreen.h"
#include "screens/LoadGameScreen.h"
#include "screens/NewGameScreen.h"
#include "screens/WoodcutScreen.h"

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../src/viewer/src/stb_image_write.h"

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

static std::string getTestArtifactPath(const std::string &filename) {
  std::filesystem::path dir =
      std::filesystem::temp_directory_path() / "viceroy_test_artifacts";
  std::error_code ec;
  std::filesystem::create_directories(dir, ec);
  return (dir / filename).string();
}

static bool saveSurfaceToPng(SDL_Surface *surface, const std::string &path) {
  if (!surface)
    return false;
  SDL_Surface *converted =
      SDL_ConvertSurfaceFormat(surface, SDL_PIXELFORMAT_RGBA32, 0);
  if (!converted)
    return false;
  std::error_code ec;
  std::filesystem::create_directories(std::filesystem::path(path).parent_path(),
                                      ec);
  int res = stbi_write_png(path.c_str(), converted->w, converted->h, 4,
                           converted->pixels, converted->pitch);
  SDL_FreeSurface(converted);
  return res != 0;
}

extern int gTestsRun;
extern int gTestsPassed;

#define TEST(name)                                                             \
  void name();                                                                 \
  struct name##_runner {                                                       \
    name##_runner() {                                                          \
      gTestsRun++;                                                             \
      try {                                                                    \
        name();                                                                \
        gTestsPassed++;                                                        \
        std::cout << "[PASS] " << #name << "\n";                               \
      } catch (const std::exception &e) {                                      \
        std::cerr << "[FAIL] " << #name << ": " << e.what() << "\n";           \
      } catch (...) {                                                          \
        std::cerr << "[FAIL] " << #name << ": unknown exception\n";            \
      }                                                                        \
    }                                                                          \
  };                                                                           \
  void name()

namespace {

std::string getTestAssetsPath() {
  const std::vector<std::string> candidates = {
      "assets/", "../assets/", "../../assets/", "build/assets/"};
  for (const auto &candidate : candidates) {
    std::ifstream test(candidate + "NAMES.TXT");
    if (test.is_open()) {
      return candidate;
    }
  }
  return "assets/";
}

} // namespace

TEST(test_load_save_game_valid_file) {
  std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
  assert(result.status == Viceroy::LoadSaveGameStatus::Success);
  assert(result.gameState != nullptr);
  assert(result.filename == "COLONY00.SAV");
  assert(result.gameState->getYear() >= 1492);
  const auto &hdr = result.gameState->getHeader();
  assert(hdr.eofMarker == Colonize::kSaveEofMarker);
  assert(hdr.saveVersion == Colonize::kSaveVersionDos);
  static_assert(sizeof(Colonize::TailData) == 614, "TailData must be 614 bytes");
  static_assert(sizeof(Colonize::OtherData) == 24, "OtherData must be 24 bytes");
  result.gameState->setViewport(19, 27);
  result.gameState->setZoomLevel(2);
  auto roundtripSave = result.gameState->toSaveGame();
  auto reloaded = Viceroy::GameState::loadFromSaveGame(roundtripSave);
  assert(reloaded != nullptr);
  int humanIdx = reloaded->getHeader().humanNation;
  if (humanIdx < 0 || humanIdx >= 4)
    humanIdx = 0;
  assert(reloaded->getOther().nationViewport[humanIdx].viewportX == 19);
  assert(reloaded->getOther().nationViewport[humanIdx].viewportY == 27);
  assert(reloaded->getOther().nationViewport[humanIdx].zoomLevel == 2);
  assert(reloaded->getStuff().zoomLevel == 2);
}

TEST(test_load_save_game_nonexistent_file) {
  std::string assetsDir = getTestAssetsPath();
  auto result =
      Viceroy::loadSaveGameFromFile(assetsDir + "NON_EXISTENT_FILE_XYZ.SAV");
  assert(result.status == Viceroy::LoadSaveGameStatus::Error);
  assert(result.gameState == nullptr);
}

TEST(test_load_save_game_invalid_format) {
  const std::string dummyPath = "temp_invalid.sav";
  {
    std::ofstream out(dummyPath, std::ios::binary);
    out << "NOT_VALID_COLONIZE_SAVE_DATA_1234567890";
  }

  auto result = Viceroy::loadSaveGameFromFile(dummyPath);
  std::remove(dummyPath.c_str());

  assert(result.status == Viceroy::LoadSaveGameStatus::InvalidFormat);
  assert(result.gameState == nullptr);
}

TEST(test_create_load_confirmation_dialog_placeholders) {
  Viceroy::DialogManager dialogManager;
  std::string assetsDir = getTestAssetsPath();

  // Load GAME.TXT if available, otherwise test fallback
  Colonize::TextParser parser;
  auto textFile = parser.parseFile(assetsDir + "GAME.TXT");
  if (!textFile.getEntries().empty()) {
    dialogManager.loadFromTextFile(textFile);
  }

  // 1. Success -> LOADGOOD
  auto dialogGood = Viceroy::createLoadConfirmationDialog(
      dialogManager, Viceroy::LoadSaveGameStatus::Success, "COLONY00.SAV");
  assert(dialogGood != nullptr);
  assert(dialogGood->getName() == "LOADGOOD");
  auto processedLinesGood = dialogGood->getProcessedLines();
  assert(!processedLinesGood.empty());
  bool foundGoodFilename = false;
  for (const auto &line : processedLinesGood) {
    for (const auto &span : line.spans) {
      if (span.text.find("COLONY00.SAV") != std::string::npos) {
        foundGoodFilename = true;
      }
    }
  }
  assert(foundGoodFilename &&
         "Filename placeholder %STRING0 must be replaced in LOADGOOD");

  // 2. InvalidFormat -> LOADNOT
  auto dialogNot = Viceroy::createLoadConfirmationDialog(
      dialogManager, Viceroy::LoadSaveGameStatus::InvalidFormat,
      "COLONY01.SAV");
  assert(dialogNot != nullptr);
  assert(dialogNot->getName() == "LOADNOT");
  auto processedLinesNot = dialogNot->getProcessedLines();
  assert(!processedLinesNot.empty());
  bool foundNotFilename = false;
  for (const auto &line : processedLinesNot) {
    for (const auto &span : line.spans) {
      if (span.text.find("COLONY01.SAV") != std::string::npos) {
        foundNotFilename = true;
      }
    }
  }
  assert(foundNotFilename &&
         "Filename placeholder %STRING0 must be replaced in LOADNOT");

  // 3. Error -> LOADERROR
  auto dialogError = Viceroy::createLoadConfirmationDialog(
      dialogManager, Viceroy::LoadSaveGameStatus::Error, "COLONY02.SAV");
  assert(dialogError != nullptr);
  assert(dialogError->getName() == "LOADERROR");
  auto processedLinesError = dialogError->getProcessedLines();
  assert(!processedLinesError.empty());
  bool foundErrorFilename = false;
  for (const auto &line : processedLinesError) {
    for (const auto &span : line.spans) {
      if (span.text.find("COLONY02.SAV") != std::string::npos) {
        foundErrorFilename = true;
      }
    }
  }
  assert(foundErrorFilename &&
         "Filename placeholder %STRING0 must be replaced in LOADERROR");
}

TEST(test_enumerate_save_slots_and_create_load_dialog) {
  std::string assetsDir = getTestAssetsPath();
  auto slots = Viceroy::enumerateSaveSlots(ViceroyTest::getSaveFixturesDirString(), nullptr, nullptr);
  assert(!slots.empty());

  Viceroy::DialogManager dialogManager;
  Colonize::TextParser parser;
  auto textFile = parser.parseFile(assetsDir + "GAME.TXT");
  if (!textFile.getEntries().empty()) {
    dialogManager.loadFromTextFile(textFile);
  }

  auto dialog = Viceroy::createLoadGameDialog(dialogManager, slots);
  assert(dialog != nullptr);
  assert(dialog->getName() == "LOADGAME");
  assert(dialog->getOptions().size() == slots.size());
}

class DummyTestScreen : public Viceroy::Screen {
public:
  explicit DummyTestScreen(std::string name) : name(std::move(name)) {}
  std::string name;
  bool entered = false;
  bool exited = false;
  void onEnter() override { entered = true; }
  void onExit() override { exited = true; }
  Viceroy::ScreenResult handleEvent(const SDL_Event &) override {
    return Viceroy::ScreenResult::Continue;
  }
};

TEST(test_screen_manager_set_root_screen) {
  Viceroy::ScreenManager manager;
  manager.pushScreen(std::make_unique<DummyTestScreen>("ScreenA"));
  manager.applyPendingTransitions();
  assert(manager.getCurrentScreen() != nullptr);

  manager.pushScreen(std::make_unique<DummyTestScreen>("ScreenB"));
  manager.applyPendingTransitions();
  assert(manager.getCurrentScreen() != nullptr);

  auto screenC = std::make_unique<DummyTestScreen>("ScreenC");
  auto *screenCPtr = screenC.get();
  manager.setRootScreen(std::move(screenC));
  manager.applyPendingTransitions();

  assert(manager.getCurrentScreen() == screenCPtr);
  assert(screenCPtr->entered);

  // Popping root screen should leave stack empty (no ScreenA or ScreenB
  // beneath)
  assert(manager.popScreen() == true);
  manager.applyPendingTransitions();
  assert(manager.getCurrentScreen() == nullptr);
}

TEST(test_screen_manager_push_and_pop_ordering) {
  class PushThenPopScreen : public Viceroy::Screen {
  public:
    std::unique_ptr<Viceroy::Screen> nextToPush;
    bool* exitedOut = nullptr;
    void onExit() override {
      if (exitedOut) *exitedOut = true;
    }
    Viceroy::ScreenResult handleEvent(const SDL_Event&) override {
      if (nextToPush && getScreenManager()) {
        getScreenManager()->pushScreen(std::move(nextToPush));
      }
      return Viceroy::ScreenResult::PopScreen;
    }
  };

  Viceroy::ScreenManager manager;
  auto screenB = std::make_unique<DummyTestScreen>("ScreenB");
  auto* screenBPtr = screenB.get();

  bool screenAExited = false;
  auto screenA = std::make_unique<PushThenPopScreen>();
  auto* screenAPtr = screenA.get();
  screenA->nextToPush = std::move(screenB);
  screenA->exitedOut = &screenAExited;

  manager.pushScreen(std::move(screenA));
  manager.applyPendingTransitions();
  assert(manager.getCurrentScreen() == screenAPtr);

  SDL_Event ev{};
  ev.type = SDL_KEYDOWN;
  ev.key.keysym.sym = SDLK_RETURN;
  manager.handleEvent(ev);
  manager.applyPendingTransitions();

  assert(screenAExited);
  assert(manager.getCurrentScreen() == screenBPtr);
  assert(screenBPtr->entered);
  assert(!screenBPtr->exited);
}

TEST(test_map_viewport_right_click_select_and_center) {
  std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
  assert(result.status == Viceroy::LoadSaveGameStatus::Success);
  assert(result.gameState != nullptr);

  Viceroy::MapViewportWidget viewport;
  viewport.bindGameState(*result.gameState);
  viewport.initialize();

  // 1. Right click in the viewport (pixel 120, 100)
  viewport.handleRightClick(120, 100);
  SDL_Point selected = viewport.getSelectedTile();
  int vpX = result.gameState->getViewportX();
  int vpY = result.gameState->getViewportY();
  assert(selected.x == vpX);
  assert(selected.y == vpY);

  // 2. Right click near top-left edge
  viewport.handleRightClick(2, 10);
  SDL_Point edgeSelected = viewport.getSelectedTile();
  assert(edgeSelected.x >= 0 && edgeSelected.x < Colonize::MAP_WIDTH);
  assert(edgeSelected.y >= 0 && edgeSelected.y < Colonize::MAP_HEIGHT);
  assert(result.gameState->getViewportX() >= 0);
  assert(result.gameState->getViewportY() >= 0);

  // 3. Right click outside viewport (e.g. right side bar at x=280, y=100)
  SDL_Point beforeClick = viewport.getSelectedTile();
  viewport.handleRightClick(280, 100);
  SDL_Point afterClick = viewport.getSelectedTile();
  assert(beforeClick.x == afterClick.x);
  assert(beforeClick.y == afterClick.y);
}

TEST(test_map_viewport_selection_blink) {
  Viceroy::MapViewportWidget viewport;
  viewport.resetSelectionBlink();
  uint32_t base = viewport.getSelectionBlinkBaseTime();

  // 1-second cycle: [0, 500ms) visible, [500ms, 1000ms) hidden
  assert(viewport.isSelectionBlinkVisible(base + 0) == true);
  assert(viewport.isSelectionBlinkVisible(base + 250) == true);
  assert(viewport.isSelectionBlinkVisible(base + 499) == true);
  assert(viewport.isSelectionBlinkVisible(base + 500) == false);
  assert(viewport.isSelectionBlinkVisible(base + 750) == false);
  assert(viewport.isSelectionBlinkVisible(base + 999) == false);
  assert(viewport.isSelectionBlinkVisible(base + 1000) == true);
  assert(viewport.isSelectionBlinkVisible(base + 1499) == true);
  assert(viewport.isSelectionBlinkVisible(base + 1500) == false);
  assert(viewport.isSelectionBlinkVisible(base + 1999) == false);
}

TEST(test_mini_map_geometry_and_bounds) {
  assert(Viceroy::MiniMapWidget::kVirtualX == 251);
  assert(Viceroy::MiniMapWidget::kVirtualY == 8);
  assert(Viceroy::MiniMapWidget::kVirtualWidth == 58);
  assert(Viceroy::MiniMapWidget::kVirtualHeight == 41);

  assert(Viceroy::MiniMapWidget::kInteriorX == 252);
  assert(Viceroy::MiniMapWidget::kInteriorY == 9);
  assert(Viceroy::MiniMapWidget::kInteriorWidth == 56);
  assert(Viceroy::MiniMapWidget::kInteriorHeight == 39);
}

TEST(test_mini_map_click_and_scroll) {
  std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
  assert(result.status == Viceroy::LoadSaveGameStatus::Success);
  assert(result.gameState != nullptr);

  Viceroy::MapViewportWidget viewport;
  viewport.bindGameState(*result.gameState);
  viewport.initialize();

  Viceroy::MiniMapWidget miniMap;
  miniMap.bindGameState(*result.gameState);

  // Initial click outside mini-map interior (e.g. at virtual x=100, y=100)
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
  SDL_Event outsideEvent{};
  outsideEvent.type = SDL_MOUSEBUTTONDOWN;
  outsideEvent.button.button = SDL_BUTTON_LEFT;
  outsideEvent.button.x = 100;
  outsideEvent.button.y = 100;
  assert(miniMap.handleEvent(outsideEvent, 1.0f, 1.0f, viewport) == false);

  // Click inside mini-map interior (e.g. x=280, y=25)
  SDL_Event clickEvent{};
  clickEvent.type = SDL_MOUSEBUTTONDOWN;
  clickEvent.button.button = SDL_BUTTON_LEFT;
  clickEvent.button.x = 280;
  clickEvent.button.y = 25;
  assert(miniMap.handleEvent(clickEvent, 1.0f, 1.0f, viewport) == true);

  // Main viewport should now be centered on the clicked tile
  int expectedTileX =
      miniMap.getMiniScrollX() + (280 - Viceroy::MiniMapWidget::kInteriorX);
  int expectedTileY =
      miniMap.getMiniScrollY() + (25 - Viceroy::MiniMapWidget::kInteriorY);
  // Viewport camera center should match expected target
  float vpCenterX =
      viewport.getScrollTileX() + viewport.getVisibleTilesW() / 2.0f;
  float vpCenterY =
      viewport.getScrollTileY() + viewport.getVisibleTilesH() / 2.0f;
  assert(std::abs(vpCenterX - static_cast<float>(expectedTileX)) <= 1.0f);
  assert(std::abs(vpCenterY - static_cast<float>(expectedTileY)) <= 1.0f);
  assert(miniMap.isDragging() == true);

  // Dragging motion: move mouse to x=290, y=30
  SDL_Event dragEvent{};
  dragEvent.type = SDL_MOUSEMOTION;
  dragEvent.motion.x = 290;
  dragEvent.motion.y = 30;
  assert(miniMap.handleEvent(dragEvent, 1.0f, 1.0f, viewport) == true);

  int expectedDragX =
      miniMap.getMiniScrollX() + (290 - Viceroy::MiniMapWidget::kInteriorX);
  int expectedDragY =
      miniMap.getMiniScrollY() + (30 - Viceroy::MiniMapWidget::kInteriorY);
  float vpDragCenterX =
      viewport.getScrollTileX() + viewport.getVisibleTilesW() / 2.0f;
  float vpDragCenterY =
      viewport.getScrollTileY() + viewport.getVisibleTilesH() / 2.0f;
  assert(std::abs(vpDragCenterX - static_cast<float>(expectedDragX)) <= 1.0f);
  assert(std::abs(vpDragCenterY - static_cast<float>(expectedDragY)) <= 1.0f);

  // Release mouse button: drag ends
  SDL_Event upEvent{};
  upEvent.type = SDL_MOUSEBUTTONUP;
  upEvent.button.button = SDL_BUTTON_LEFT;
  assert(miniMap.handleEvent(upEvent, 1.0f, 1.0f, viewport) == true);
  assert(miniMap.isDragging() == false);

  // Further motion after release should NOT be consumed by mini-map
  assert(miniMap.handleEvent(dragEvent, 1.0f, 1.0f, viewport) == false);
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
}

TEST(test_mini_map_zoom_viewport_indicator) {
  std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
  assert(result.status == Viceroy::LoadSaveGameStatus::Success);
  assert(result.gameState != nullptr);

  Viceroy::MapViewportWidget viewport;
  viewport.bindGameState(*result.gameState);
  viewport.initialize();

  // At zoom 0 (16px native tile): 240 / 16 = 15 tiles wide, 193 / 16 = ~12.06
  // tiles high
  result.gameState->setZoomLevel(0);
  assert(std::abs(viewport.getVisibleTilesW() - 15.0f) < 0.01f);
  assert(std::abs(viewport.getVisibleTilesH() - (193.0f / 16.0f)) < 0.01f);

  // At zoom 1 (8px native tile): 240 / 8 = 30 tiles wide, 193 / 8 = ~24.125
  // tiles high
  result.gameState->setZoomLevel(1);
  assert(std::abs(viewport.getVisibleTilesW() - 30.0f) < 0.01f);
  assert(std::abs(viewport.getVisibleTilesH() - (193.0f / 8.0f)) < 0.01f);

  // At zoom 2 (4px native tile): 240 / 4 = 60 tiles wide, 193 / 4 = ~48.25
  // tiles high
  result.gameState->setZoomLevel(2);
  assert(std::abs(viewport.getVisibleTilesW() - 60.0f) < 0.01f);
  assert(std::abs(viewport.getVisibleTilesH() - (193.0f / 4.0f)) < 0.01f);

  // At zoom 3 (2px native tile): 240 / 2 = 120 tiles wide, 193 / 2 = ~96.5
  // tiles high
  result.gameState->setZoomLevel(3);
  assert(std::abs(viewport.getVisibleTilesW() - 120.0f) < 0.01f);
  assert(std::abs(viewport.getVisibleTilesH() - (193.0f / 2.0f)) < 0.01f);
}

TEST(test_game_screen_escape_does_not_nudge_viewport) {
  std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
  assert(result.status == Viceroy::LoadSaveGameStatus::Success);
  assert(result.gameState != nullptr);

  // Ensure we start far enough from edges so nudging in all directions is
  // possible
  result.gameState->setViewport(20, 20);

  auto gameScreen =
      std::make_unique<Viceroy::GameScreen>(std::move(result.gameState));

  Viceroy::DialogManager dialogManager;
  Colonize::TextParser parser;
  auto textFile = parser.parseFile(assetsDir + "GAME.TXT");
  if (!textFile.getEntries().empty()) {
    dialogManager.loadFromTextFile(textFile);
  }
  gameScreen->setDialogManager(&dialogManager);

  Viceroy::DialogRenderer dialogRenderer(nullptr, 320, 200);
  gameScreen->setDialogRenderer(&dialogRenderer);

  gameScreen->onEnter();

  const float initialScrollX = gameScreen->getViewportScrollX();
  const float initialScrollY = gameScreen->getViewportScrollY();

  // 1. Pressing ESCAPE when no dialog is open should open Exit to DOS dialog
  // and must NOT scroll or nudge the map viewport.
  SDL_Event escEvent{};
  escEvent.type = SDL_KEYDOWN;
  escEvent.key.keysym.sym = SDLK_ESCAPE;
  gameScreen->handleEvent(escEvent);

  assert(gameScreen->hasActiveDialog());
  assert(gameScreen->getActiveDialog()->getName() == "DOS");
  assert(gameScreen->getViewportScrollX() == initialScrollX);
  assert(gameScreen->getViewportScrollY() == initialScrollY);

  // 2. Pressing ESCAPE again should close the dialog without scrolling the
  // viewport
  gameScreen->handleEvent(escEvent);
  assert(!gameScreen->hasActiveDialog());
  assert(gameScreen->getViewportScrollX() == initialScrollX);
  assert(gameScreen->getViewportScrollY() == initialScrollY);

  // 3. Pressing LEFT or 'A' should scroll left
  SDL_Event leftEvent{};
  leftEvent.type = SDL_KEYDOWN;
  leftEvent.key.keysym.sym = SDLK_LEFT;
  gameScreen->handleEvent(leftEvent);

  assert(gameScreen->getViewportScrollX() < initialScrollX);
  const float afterLeftScrollX = gameScreen->getViewportScrollX();

  SDL_Event aEvent{};
  aEvent.type = SDL_KEYDOWN;
  aEvent.key.keysym.sym = SDLK_a;
  gameScreen->handleEvent(aEvent);

  assert(gameScreen->getViewportScrollX() < afterLeftScrollX);
}

TEST(test_new_game_screen_subscreens_receive_renderer) {
  SDL_Surface *surface = SDL_CreateRGBSurface(0, 640, 400, 32, 0, 0, 0, 0);
  assert(surface != nullptr);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
  assert(renderer != nullptr);

  std::string assetsDir = getTestAssetsPath();
  Colonize::TextParser parser;

  Viceroy::LabelManager labelManager;
  auto namesFile = parser.parseFile(assetsDir + "NAMES.TXT");
  if (!namesFile.getEntries().empty()) {
    labelManager.loadFromTextFile(namesFile);
  }

  Viceroy::DialogManager dialogManager;
  auto gameFile = parser.parseFile(assetsDir + "GAME.TXT");
  if (!gameFile.getEntries().empty()) {
    dialogManager.loadFromTextFile(gameFile);
  }

  // Test NewWorld game type (starts at SelectDifficulty phase)
  {
    auto newGameScreen = std::make_unique<Viceroy::NewGameScreen>(
        Viceroy::NewGameType::NewWorld);
    newGameScreen->setRenderer(renderer);
    newGameScreen->setLabelManager(&labelManager);
    newGameScreen->setDialogManager(&dialogManager);
    newGameScreen->onEnter();

    assert(newGameScreen->getPhase() ==
           Viceroy::NewGameScreen::Phase::SelectDifficulty);
    auto *subScreen = newGameScreen->getCurrentSubScreen();
    assert(subScreen != nullptr);
    assert(subScreen->getRenderer() == renderer);
    assert(std::abs(subScreen->getScaleX() - 2.0f) < 0.01f);
    assert(std::abs(subScreen->getScaleY() - 2.0f) < 0.01f);

    // Rendering should maintain the renderer on the subscreen
    newGameScreen->render(renderer);
    assert(subScreen->getRenderer() == renderer);
  }

  // Test CustomWorld game type (starts at Customize phase)
  {
    auto customGameScreen = std::make_unique<Viceroy::NewGameScreen>(
        Viceroy::NewGameType::CustomWorld);
    customGameScreen->setRenderer(renderer);
    customGameScreen->setLabelManager(&labelManager);
    customGameScreen->setDialogManager(&dialogManager);
    customGameScreen->onEnter();

    assert(customGameScreen->getPhase() ==
           Viceroy::NewGameScreen::Phase::Customize);
    auto *subScreen = customGameScreen->getCurrentSubScreen();
    assert(subScreen != nullptr);
    assert(subScreen->getRenderer() == renderer);
    assert(std::abs(subScreen->getScaleX() - 2.0f) < 0.01f);
    assert(std::abs(subScreen->getScaleY() - 2.0f) < 0.01f);

    customGameScreen->render(renderer);
    assert(subScreen->getRenderer() == renderer);
  }

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

TEST(test_game_screen_side_panel_season_year_gold_tax) {
  const std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
  assert(result.gameState != nullptr);

  Colonize::TextParser parser;
  Viceroy::LabelManager labelManager;
  auto labelsFile = parser.parseFile(assetsDir + "LABELS.TXT");
  assert(!labelsFile.getEntries().empty());
  labelManager.loadFromTextFile(labelsFile);

  // Verify LABELS.TXT @CTITLE entries: index 1 is "Gold:", index 9 is "Tax:"
  std::string goldLabel = labelManager.getLabel("CTITLE", 1);
  std::string taxLabel = labelManager.getLabel("CTITLE", 9);
  assert(goldLabel == "Gold:");
  assert(taxLabel == "Tax:");

  // Verify GameState gold and tax rate for human nation
  const Colonize::Nation humanNation = result.gameState->getHumanNation();
  const uint32_t gold = result.gameState->getGold(humanNation);
  const uint8_t taxRate = result.gameState->getTaxRate(humanNation);
  char formattedGold[64];
  std::snprintf(formattedGold, sizeof(formattedGold), "%s %u$",
                goldLabel.c_str(), gold);
  assert(std::string(formattedGold) == "Gold: " + std::to_string(gold) + "$");
  (void)taxRate;

  // Verify GameScreen rendering with labels
  SDL_Surface *surface = SDL_CreateRGBSurface(0, 640, 400, 32, 0, 0, 0, 0);
  assert(surface != nullptr);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
  assert(renderer != nullptr);

  auto gameScreen =
      std::make_unique<Viceroy::GameScreen>(std::move(result.gameState));
  gameScreen->setRenderer(renderer);
  gameScreen->setLabelManager(&labelManager);

  Viceroy::DialogRenderer dialogRenderer(renderer, 640, 400);
  gameScreen->setDialogRenderer(&dialogRenderer);

  auto fontManager = std::make_shared<Viceroy::FontManager>();
  fontManager->setAssetsPath(assetsDir);
  fontManager->loadDefaultPalette();
  fontManager->loadStandardFonts();
  gameScreen->setFontManager(fontManager);
  gameScreen->setPalette(fontManager->getPalette());

  gameScreen->onEnter();
  gameScreen->render(renderer);

  // Assert pixel-level layout of the side panel:
  // Screen is 640x400 (scaleX = 2, scaleY = 2).
  SDL_LockSurface(surface);
  auto getPixelColor = [surface](int x, int y) {
    const uint32_t *pixels = static_cast<const uint32_t *>(surface->pixels);
    uint32_t pixel = pixels[y * (surface->pitch / sizeof(uint32_t)) + x];
    SDL_Color c;
    SDL_GetRGB(pixel, surface->format, &c.r, &c.g, &c.b);
    return c;
  };

  // 1. Vertical divider at virtual X = 240 (screen x = 480, 481) is Black
  SDL_Color div1 = getPixelColor(480, 104);
  SDL_Color div2 = getPixelColor(481, 104);
  assert(div1.r == 0 && div1.g == 0 && div1.b == 0);
  assert(div2.r == 0 && div2.g == 0 && div2.b == 0);

  // 2. 1 scaled px margin to the left at virtual X = 241 (screen x = 482, 483)
  // is empty/background
  SDL_Color leftMargin = getPixelColor(482, 104);
  assert(leftMargin.r == 0 && leftMargin.g == 0 && leftMargin.b == 0);

  // 3. Horizontal divider at virtual Y = 49 (screen y = 98, 99) is Black
  SDL_Color bar1 = getPixelColor(486, 98);
  SDL_Color bar2 = getPixelColor(486, 99);
  assert(bar1.r == 0 && bar1.g == 0 && bar1.b == 0);
  assert(bar2.r == 0 && bar2.g == 0 && bar2.b == 0);

  // 4. 1 scaled px margin to the top at virtual Y = 50 (screen y = 100, 101) is
  // empty/background
  SDL_Color topMargin = getPixelColor(486, 100);
  assert(topMargin.r == 0 && topMargin.g == 0 && topMargin.b == 0);

  // 5. Row 1 text starts at X = 242 (screen x = 484) and Y = 51 (screen y =
  // 102) 'S' glyph at row 1 (screen y = 104) has a green pixel at column 0
  // (screen x = 484)
  SDL_Color row1Pixel = getPixelColor(484, 104);
  assert(row1Pixel.g > 100 && row1Pixel.r < 100);

  // 6. Exactly 1px virtual spacing (screen y = 114, 115) between row 1 and row
  // 2
  SDL_Color gapPixel = getPixelColor(484, 114);
  assert(gapPixel.r == 0 && gapPixel.g == 0 && gapPixel.b == 0);

  // 7. Row 2 text starts at Y = 58 (screen y = 116) and X = 242 (screen x =
  // 484) 'G' glyph at row 1 (screen y = 118) has a green pixel at column 0
  // (screen x = 484)
  SDL_Color row2Pixel = getPixelColor(484, 118);
  assert(row2Pixel.g > 100 && row2Pixel.r < 100);

  SDL_UnlockSurface(surface);

  // Verify frame 2 (text cache active) preserves scaled font dimensions
  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  gameScreen->render(renderer);

  SDL_LockSurface(surface);
  SDL_Color frame2Row1Pixel = getPixelColor(484, 104);
  assert(frame2Row1Pixel.g > 100 && frame2Row1Pixel.r < 100);
  SDL_Color frame2Row2Pixel = getPixelColor(484, 118);
  assert(frame2Row2Pixel.g > 100 && frame2Row2Pixel.r < 100);
  SDL_UnlockSurface(surface);

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

TEST(test_unit_sprite_index_mapping) {
  Viceroy::MapViewportWidget viewport;
  Colonize::UnitData unit{};

  // Colonists
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
  unit.profession = 19; // FreeColonist
  assert(viewport.getUnitSpriteIndex(unit) == 100);
  unit.profession = 0; // ExpertFarmer
  assert(viewport.getUnitSpriteIndex(unit) == 81);
  unit.profession = 13; // MasterCarpenter
  assert(viewport.getUnitSpriteIndex(unit) == 94);
  unit.profession = 25; // IndenturedServant
  assert(viewport.getUnitSpriteIndex(unit) == 106);
  unit.profession = 26; // PettyCriminal
  assert(viewport.getUnitSpriteIndex(unit) == 107);
  unit.profession = 27; // IndianConvert
  assert(viewport.getUnitSpriteIndex(unit) == 66);

  // Soldier: ordinary vs veteran
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
  unit.profession = 19; // Free colonist equipped as soldier
  assert(viewport.getUnitSpriteIndex(unit) == 74);
  unit.profession = 21; // Veteran soldier
  assert(viewport.getUnitSpriteIndex(unit) == 102);

  // Pioneer: ordinary vs hardy
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
  unit.profession = 19;
  assert(viewport.getUnitSpriteIndex(unit) == 73);
  unit.profession = 20; // Hardy pioneer
  assert(viewport.getUnitSpriteIndex(unit) == 101);

  // Missionary: ordinary vs jesuit
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Missionary);
  unit.profession = 19;
  assert(viewport.getUnitSpriteIndex(unit) == 77);
  unit.profession = static_cast<uint8_t>(Colonize::Profession::JesuitMissionary); // Jesuit missionary
  assert(viewport.getUnitSpriteIndex(unit) == 105);

  // Dragoon: ordinary vs veteran
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
  unit.profession = 19;
  assert(viewport.getUnitSpriteIndex(unit) == 76);
  unit.profession = static_cast<uint8_t>(Colonize::Profession::VeteranDragoon); // Veteran dragoon
  assert(viewport.getUnitSpriteIndex(unit) == 104);

  // Scout: ordinary vs seasoned
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Scout);
  unit.profession = 19;
  assert(viewport.getUnitSpriteIndex(unit) == 75);
  unit.profession = static_cast<uint8_t>(Colonize::Profession::SeasonedScout); // Seasoned scout
  assert(viewport.getUnitSpriteIndex(unit) == 103);

  // Artillery: undamaged vs damaged
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Artillery);
  unit.statusFlags = 0;
  assert(viewport.getUnitSpriteIndex(unit) == 9);
  unit.statusFlags = 2; // Undamaged artillery with flag bits set
  assert(viewport.getUnitSpriteIndex(unit) == 9);
  unit.statusFlags = 14; // Undamaged artillery with flag bits set
  assert(viewport.getUnitSpriteIndex(unit) == 9);
  unit.statusFlags = 64; // Undamaged artillery with flag bits set
  assert(viewport.getUnitSpriteIndex(unit) == 9);
  unit.statusFlags = 0x80; // Damaged bit set
  assert(viewport.getUnitSpriteIndex(unit) == 65);
  unit.statusFlags = 0xC0; // Damaged bit set with other flags
  assert(viewport.getUnitSpriteIndex(unit) == 65);

  // Ships
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
  assert(viewport.getUnitSpriteIndex(unit) == 5);
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Merchantman);
  assert(viewport.getUnitSpriteIndex(unit) == 6);
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Galleon);
  assert(viewport.getUnitSpriteIndex(unit) == 7);
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Privateer);
  assert(viewport.getUnitSpriteIndex(unit) == 14);
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Frigate);
  assert(viewport.getUnitSpriteIndex(unit) == 15);
  unit.type = static_cast<uint8_t>(Colonize::UnitType::ManOWar);
  assert(viewport.getUnitSpriteIndex(unit) == 127);

  // Vehicles & Treasure
  unit.type = static_cast<uint8_t>(Colonize::UnitType::WagonTrain);
  assert(viewport.getUnitSpriteIndex(unit) == 8);
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Treasure);
  assert(viewport.getUnitSpriteIndex(unit) == 16);

  // Indian units
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Brave);
  assert(viewport.getUnitSpriteIndex(unit) == 109);
  unit.type = static_cast<uint8_t>(Colonize::UnitType::ArmedBrave);
  assert(viewport.getUnitSpriteIndex(unit) == 110);
  unit.type = static_cast<uint8_t>(Colonize::UnitType::MountedBrave);
  assert(viewport.getUnitSpriteIndex(unit) == 111);
  unit.type = static_cast<uint8_t>(Colonize::UnitType::MountedWarrior);
  assert(viewport.getUnitSpriteIndex(unit) == 112);

  // Royal / Continental units
  unit.type = static_cast<uint8_t>(Colonize::UnitType::ToryRegular);
  assert(viewport.getUnitSpriteIndex(unit) == 125);
  unit.type = static_cast<uint8_t>(Colonize::UnitType::ToryCavalry);
  assert(viewport.getUnitSpriteIndex(unit) == 126);
  unit.type = static_cast<uint8_t>(Colonize::UnitType::ContinentalArmy);
  assert(viewport.getUnitSpriteIndex(unit) == 128);
  unit.type = static_cast<uint8_t>(Colonize::UnitType::ContinentalCavalry);
  assert(viewport.getUnitSpriteIndex(unit) == 129);
}

TEST(test_artillery_damaged_flag_and_display_name) {
  Colonize::UnitData unit{};
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Artillery);

  // Initial state: 0 is undamaged
  unit.statusFlags = 0;
  assert(!unit.isDamaged());
  assert(Viceroy::SidePanelWidget::getUnitDisplayName(unit, nullptr, nullptr) ==
         "Artillery");

  // Various statusFlags counter/flag bits (0..6) do not mark unit as damaged
  unit.statusFlags = 2;
  assert(!unit.isDamaged());
  assert(Viceroy::SidePanelWidget::getUnitDisplayName(unit, nullptr, nullptr) ==
         "Artillery");

  unit.statusFlags = 14;
  assert(!unit.isDamaged());
  assert(Viceroy::SidePanelWidget::getUnitDisplayName(unit, nullptr, nullptr) ==
         "Artillery");

  unit.statusFlags = 64;
  assert(!unit.isDamaged());
  assert(Viceroy::SidePanelWidget::getUnitDisplayName(unit, nullptr, nullptr) ==
         "Artillery");

  // Bit 7 (0x80) marks unit as damaged
  unit.statusFlags = 0x80;
  assert(unit.isDamaged());
  assert(Viceroy::SidePanelWidget::getUnitDisplayName(unit, nullptr, nullptr) ==
         "Damaged Artillery");

  unit.statusFlags = 0xC0; // Bit 7 + bit 6
  assert(unit.isDamaged());
  assert(Viceroy::SidePanelWidget::getUnitDisplayName(unit, nullptr, nullptr) ==
         "Damaged Artillery");

  // Test setDamaged helper
  unit.statusFlags = 2;
  unit.setDamaged(true);
  assert(unit.isDamaged());
  assert(unit.statusFlags == (0x80 | 2));
  unit.setDamaged(false);
  assert(!unit.isDamaged());
  assert(unit.statusFlags == 2);

  // Verify against real save files
  const std::string assetsDir = getTestAssetsPath();
  auto res4 = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY04.SAV"));
  if (res4.gameState) {
    int healthyCount = 0;
    for (const auto &u : res4.gameState->getUnits()) {
      if (u.type == static_cast<uint8_t>(Colonize::UnitType::Artillery)) {
        if (!u.isDamaged()) {
          healthyCount++;
          assert((u.statusFlags & 0x80) == 0);
          assert(Viceroy::SidePanelWidget::getUnitDisplayName(
                     u, nullptr, nullptr) == "Artillery");
        }
      }
    }
    assert(healthyCount > 0);
  }

  auto res6 = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY06.SAV"));
  if (res6.gameState) {
    int healthyCount = 0;
    int damagedCount = 0;
    for (const auto &u : res6.gameState->getUnits()) {
      if (u.type == static_cast<uint8_t>(Colonize::UnitType::Artillery)) {
        if (u.isDamaged()) {
          damagedCount++;
          assert((u.statusFlags & 0x80) != 0);
          assert(Viceroy::SidePanelWidget::getUnitDisplayName(
                     u, nullptr, nullptr) == "Damaged Artillery");
        } else {
          healthyCount++;
          assert((u.statusFlags & 0x80) == 0);
          assert(Viceroy::SidePanelWidget::getUnitDisplayName(
                     u, nullptr, nullptr) == "Artillery");
        }
      }
    }
    assert(healthyCount > 0);
    assert(damagedCount > 0);
  }
}

TEST(test_unit_nation_color_and_order_shortcut) {
  Viceroy::MapViewportWidget viewport;
  Colonize::UnitData unit{};

  // European nations
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
  unit.owner = 0; // England
  SDL_Color eng = viewport.getUnitNationColor(unit);
  assert(eng.r == 255 && eng.g == 0 && eng.b == 0);

  unit.owner = 1; // France
  SDL_Color fr = viewport.getUnitNationColor(unit);
  assert(fr.r == 85 && fr.g == 85 && fr.b == 255);

  unit.owner = 2; // Spain
  SDL_Color sp = viewport.getUnitNationColor(unit);
  assert(sp.r == 255 && sp.g == 255 && sp.b == 85);

  unit.owner = 3; // Netherlands
  SDL_Color nl = viewport.getUnitNationColor(unit);
  assert(nl.r == 255 && nl.g == 113 && nl.b == 0);

  // Foreign Privateer is neutral/black, player's own Privateer uses player
  // nation color
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Privateer);
  unit.owner = 0;
  SDL_Color priv = viewport.getUnitNationColor(unit);
  assert(priv.r == 36 && priv.g == 36 && priv.b == 36);
  SDL_Color foreignPriv =
      Viceroy::EntityRenderer::getUnitNationColor(unit, nullptr, nullptr, 3);
  assert(foreignPriv.r == 36 && foreignPriv.g == 36 && foreignPriv.b == 36);
  SDL_Color playerPrivEng =
      Viceroy::EntityRenderer::getUnitNationColor(unit, nullptr, nullptr, 0);
  assert(playerPrivEng.r == 255 && playerPrivEng.g == 0 &&
         playerPrivEng.b == 0);
  unit.owner = 3; // Netherlands
  SDL_Color playerPrivNl =
      Viceroy::EntityRenderer::getUnitNationColor(unit, nullptr, nullptr, 3);
  assert(playerPrivNl.r == 255 && playerPrivNl.g == 113 && playerPrivNl.b == 0);

  // Native tribe colors
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Brave);
  unit.owner = 4; // Inca
  SDL_Color inca = viewport.getUnitNationColor(unit);
  assert(inca.r == 246 && inca.g == 242 && inca.b == 198);

  unit.owner = 11; // Tupi
  SDL_Color tupi = viewport.getUnitNationColor(unit);
  assert(tupi.r == 4 && tupi.g == 93 && tupi.b == 4);

  // Order shortcuts
  assert(viewport.getUnitOrderShortcut(0) == '-');
  assert(viewport.getUnitOrderShortcut(1) == 'S');
  assert(viewport.getUnitOrderShortcut(2) == 'T');
  assert(viewport.getUnitOrderShortcut(3) == 'G');
  assert(viewport.getUnitOrderShortcut(4) == 'L');
  assert(viewport.getUnitOrderShortcut(5) == 'F');
  assert(viewport.getUnitOrderShortcut(6) == 'F');
  assert(viewport.getUnitOrderShortcut(7) == 'B');
  assert(viewport.getUnitOrderShortcut(8) == 'P');
  assert(viewport.getUnitOrderShortcut(9) == 'R');
  assert(viewport.getUnitOrderShortcut(99) == '-');
}

TEST(test_unit_badge_native_offsets) {
  Viceroy::MapViewportWidget viewport;
  Colonize::UnitData unit{};

  // Undamaged Artillery: centered on the 14px icon (6px left, 0px top)
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Artillery);
  unit.statusFlags = 0;
  SDL_Point pt = viewport.getUnitBadgeNativeOffset(unit, 14);
  assert(pt.x == 6 && pt.y == 0);
  unit.statusFlags = 2; // Common undamaged flag in real save files
  pt = viewport.getUnitBadgeNativeOffset(unit, 14);
  assert(pt.x == 6 && pt.y == 0);
  unit.statusFlags = 64; // Another undamaged flag
  pt = viewport.getUnitBadgeNativeOffset(unit, 14);
  assert(pt.x == 6 && pt.y == 0);

  // Damaged Artillery: aligned to the right of the icon width (10px left, 3px
  // top)
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Artillery);
  unit.statusFlags = 0x80;
  pt = viewport.getUnitBadgeNativeOffset(unit, 14);
  assert(pt.x == 10 && pt.y == 3);
  unit.statusFlags = 0xC0; // Damaged with flags
  pt = viewport.getUnitBadgeNativeOffset(unit, 14);
  assert(pt.x == 10 && pt.y == 3);

  // Wagon Train: centered on the 14px icon (6px left, 0px top)
  unit.type = static_cast<uint8_t>(Colonize::UnitType::WagonTrain);
  unit.statusFlags = 0;
  pt = viewport.getUnitBadgeNativeOffset(unit, 14);
  assert(pt.x == 6 && pt.y == 0);

  // Treasure: centered on the 14px icon (6px left, 0px top)
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Treasure);
  unit.statusFlags = 0;
  pt = viewport.getUnitBadgeNativeOffset(unit, 14);
  assert(pt.x == 6 && pt.y == 0);

  // Frigates, Galleon, Privateer, Man-o-War: sits in the top-right corner (10px
  // left, 0px top)
  const std::vector<Colonize::UnitType> topCornerShips = {
      Colonize::UnitType::Frigate, Colonize::UnitType::Galleon,
      Colonize::UnitType::Privateer, Colonize::UnitType::ManOWar};
  for (auto ship : topCornerShips) {
    unit.type = static_cast<uint8_t>(ship);
    pt = viewport.getUnitBadgeNativeOffset(unit, 13);
    assert(pt.x == 10 && pt.y == 0);
  }

  // Standard land units: bottom-right corner (10px left, 8px top)
  unit.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
  pt = viewport.getUnitBadgeNativeOffset(unit, 10);
  assert(pt.x == 10 && pt.y == 8);

  unit.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
  pt = viewport.getUnitBadgeNativeOffset(unit, 10);
  assert(pt.x == 10 && pt.y == 8);

  // Generic wide unit fallback: top-left (0, 0)
  pt = viewport.getUnitBadgeNativeOffset(unit, 14);
  assert(pt.x == 0 && pt.y == 0);
}

TEST(test_unit_mouse_click_selection_and_cycle) {
  const std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
  assert(result.gameState != nullptr);

  Viceroy::MapViewportWidget viewport;
  viewport.bindGameState(*result.gameState);
  viewport.initialize();

  // In COLONY00.SAV, human nation is Spain (owner 2).
  // Unit 2 is a Spanish Caravel at (48, 34).
  // Unit 92 (Soldier) and Unit 97 (Dragoon) are aboard the Caravel.
  // Add a second Spanish ship at (48, 34) to test cycling between multiple
  // pieces while carried cargo is skipped.
  Colonize::UnitData secondShip{};
  secondShip.x = 48;
  secondShip.y = 34;
  secondShip.type = static_cast<uint8_t>(Colonize::UnitType::Merchantman);
  secondShip.owner = 2;
  int ship2Idx = result.gameState->addUnit(secondShip);
  assert(ship2Idx >= 0);

  viewport.centerOnTile(48, 34);

  int screenW = 320, screenH = 200;
  SDL_Rect vp = viewport.getViewportRect(screenW, screenH);
  int tileSize = viewport.getNativeTileSize();
  int clickX =
      vp.x + static_cast<int>((48.5f - viewport.getScrollTileX()) * tileSize);
  int clickY =
      vp.y + static_cast<int>((34.5f - viewport.getScrollTileY()) * tileSize);

  viewport.handleMouseClick(clickX, clickY);
  int active1 = result.gameState->getActiveUnitIndex();
  const auto *u1 = result.gameState->getUnit(active1);
  assert(u1 != nullptr);
  assert(u1->x == 48 && u1->y == 34);
  assert(u1->owner == static_cast<uint8_t>(result.gameState->getHumanNation()));

  // Click again to cycle to the next unit in the stack
  viewport.handleMouseClick(clickX, clickY);
  int active2 = result.gameState->getActiveUnitIndex();
  const auto *u2 = result.gameState->getUnit(active2);
  assert(u2 != nullptr);
  assert(u2->x == 48 && u2->y == 34);
  assert(active2 != active1); // Successfully cycled!
}

TEST(test_map_viewport_render_units) {
  const std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
  assert(result.gameState != nullptr);

  SDL_Surface *surface = SDL_CreateRGBSurface(0, 320, 200, 32, 0, 0, 0, 0);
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

  Viceroy::MapViewportWidget viewport;
  viewport.setAssetsPath(assetsDir);
  viewport.bindGameState(*result.gameState);
  viewport.initialize();
  viewport.centerOnTile(48, 34);

  // Render viewport with units
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
  viewport.render(renderer, assetManager, fontManager.get());
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

  // Check that some non-zero pixels were drawn in the viewport area
  SDL_LockSurface(surface);
  const uint32_t *pixels = static_cast<const uint32_t *>(surface->pixels);
  int nonBlackPixels = 0;
  for (int y = 7; y < 193; ++y) {
    for (int x = 0; x < 240; ++x) {
      if (pixels[y * (surface->pitch / sizeof(uint32_t)) + x] != 0) {
        nonBlackPixels++;
      }
    }
  }
  SDL_UnlockSurface(surface);
  assert(nonBlackPixels > 0);

  // Clear caches
  viewport.clearTextureCaches();

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

TEST(test_unit_right_click_deselection) {
  const std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
  assert(result.gameState != nullptr);

  Viceroy::MapViewportWidget viewport;
  viewport.bindGameState(*result.gameState);
  viewport.initialize();

  // Ensure a unit is active initially
  result.gameState->setActiveUnitIndex(2);
  assert(result.gameState->getActiveUnitIndex() == 2);

  int screenW = 320, screenH = 200;
  SDL_Rect vp = viewport.getViewportRect(screenW, screenH);
  int clickX = vp.x + 50;
  int clickY = vp.y + 50;

  // Right click on the map: should deselect active unit and center/select tile
  viewport.handleRightClick(clickX, clickY);
  assert(result.gameState->getActiveUnitIndex() == -1);

  SDL_Point selected = viewport.getSelectedTile();
  int vpX = result.gameState->getViewportX();
  int vpY = result.gameState->getViewportY();
  assert(selected.x == vpX);
  assert(selected.y == vpY);
}

TEST(test_unit_drop_shadow_rendering) {
  const std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
  assert(result.gameState != nullptr);

  Viceroy::MapViewportWidget viewport;
  viewport.setAssetsPath(assetsDir);
  viewport.bindGameState(*result.gameState);
  viewport.initialize();

  // Verify shadow offset queries: 2px left at 1x scale, 4px at 2x scale, 1px
  // min at 0.5x
  assert(viewport.getUnitShadowOffsetX(1.0f, 1.0f) == 2);
  assert(viewport.getUnitShadowOffsetX(1.0f, 2.0f) == 4);
  assert(viewport.getUnitShadowOffsetX(0.5f, 1.0f) == 1);

  // Verify rendering pipeline with drop shadow
  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);

  Viceroy::AssetManager assetManager;
  assetManager.initialize(renderer, assetsDir);

  auto fontManager = std::make_shared<Viceroy::FontManager>();
  fontManager->setAssetsPath(assetsDir);
  fontManager->loadDefaultPalette();
  fontManager->loadStandardFonts();
  assetManager.setDefaultPalette(fontManager->getPalette());

  viewport.centerOnTile(48, 34);
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
  viewport.render(renderer, assetManager, fontManager.get());
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
  SDL_RenderPresent(renderer);

  // Count non-black and black pixels on the rendered map
  SDL_LockSurface(surface);
  uint32_t *pixels = static_cast<uint32_t *>(surface->pixels);
  int nonBlackPixels = 0;
  int blackPixels = 0;
  for (int i = 0; i < 320 * 200; ++i) {
    uint8_t r, g, b, a;
    SDL_GetRGBA(pixels[i], surface->format, &r, &g, &b, &a);
    if (r == 0 && g == 0 && b == 0 && a > 0) {
      blackPixels++;
    } else if (r > 0 || g > 0 || b > 0) {
      nonBlackPixels++;
    }
  }
  SDL_UnlockSurface(surface);
  assert(nonBlackPixels > 0);
  assert(blackPixels > 0);

  viewport.clearTextureCaches();
  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

TEST(test_colony_cargo_display_selection_and_icons) {
  // 1. Verify sprite index mapping:
  // Quantity >= 100 uses full color sprite: 22 + cargoType
  // Quantity < 100 uses grayed out sprite: 38 + cargoType
  for (int cargo = 0; cargo < 16; ++cargo) {
    assert(Viceroy::SidePanelWidget::getCargoSpriteIndex(cargo, 100) ==
           22 + cargo);
    assert(Viceroy::SidePanelWidget::getCargoSpriteIndex(cargo, 250) ==
           22 + cargo);
    assert(Viceroy::SidePanelWidget::getCargoSpriteIndex(cargo, 99) ==
           38 + cargo);
    assert(Viceroy::SidePanelWidget::getCargoSpriteIndex(cargo, 1) ==
           38 + cargo);
    assert(Viceroy::SidePanelWidget::getCargoSpriteIndex(cargo, 0) ==
           38 + cargo);
  }
  // Out of range cargo types
  assert(Viceroy::SidePanelWidget::getCargoSpriteIndex(-1, 100) == -1);
  assert(Viceroy::SidePanelWidget::getCargoSpriteIndex(16, 100) == -1);

  // 2. Verify stock filtering and top 5 selection:
  // - Cargo with quantity 0 is excluded
  // - Top 5 by quantity are selected (descending, tie-break by index)
  int16_t stock[16] = {0};
  // Initially all 0 -> empty result
  auto resEmpty = Viceroy::SidePanelWidget::selectTopColonyCargos(stock);
  assert(resEmpty.empty());

  // 3 positive cargos
  stock[0] = 50;   // Food
  stock[4] = 120;  // Furs
  stock[14] = 100; // Tools
  auto res3 = Viceroy::SidePanelWidget::selectTopColonyCargos(stock);
  assert(res3.size() == 3);
  assert(res3[0].first == 4 && res3[0].second == 120);  // Furs: 120
  assert(res3[1].first == 14 && res3[1].second == 100); // Tools: 100
  assert(res3[2].first == 0 && res3[2].second == 50);   // Food: 50

  // More than 5 positive cargos (7 cargos)
  stock[1] = 10;  // Sugar (10)
  stock[2] = 200; // Tobacco (200)
  stock[6] = 80;  // Ore (80)
  stock[8] = 50;  // Horses (50 - tie with Food stock[0]=50)
  // Non-zero quantities:
  // type 2: 200
  // type 4: 120
  // type 14: 100
  // type 6: 80
  // type 0: 50
  // type 8: 50
  // type 1: 10
  // Top 5 should be:
  // 1st: type 2 (200)
  // 2nd: type 4 (120)
  // 3rd: type 14 (100)
  // 4th: type 6 (80)
  // 5th: type 0 (50) - ties with type 8 (50), type 0 < 8 so type 0 wins
  auto resTop5 = Viceroy::SidePanelWidget::selectTopColonyCargos(stock);
  assert(resTop5.size() == 5);
  assert(resTop5[0].first == 2 && resTop5[0].second == 200);
  assert(resTop5[1].first == 4 && resTop5[1].second == 120);
  assert(resTop5[2].first == 14 && resTop5[2].second == 100);
  assert(resTop5[3].first == 6 && resTop5[3].second == 80);
  assert(resTop5[4].first == 0 && resTop5[4].second == 50);

  // Verify each selected item's sprite color logic:
  // type 2 (200 >= 100) -> 22 + 2 = 24
  assert(Viceroy::SidePanelWidget::getCargoSpriteIndex(
             resTop5[0].first, resTop5[0].second) == 24);
  // type 4 (120 >= 100) -> 22 + 4 = 26
  assert(Viceroy::SidePanelWidget::getCargoSpriteIndex(
             resTop5[1].first, resTop5[1].second) == 26);
  // type 14 (100 >= 100) -> 22 + 14 = 36
  assert(Viceroy::SidePanelWidget::getCargoSpriteIndex(
             resTop5[2].first, resTop5[2].second) == 36);
  // type 6 (80 < 100) -> 38 + 6 = 44 (grayed out)
  assert(Viceroy::SidePanelWidget::getCargoSpriteIndex(
             resTop5[3].first, resTop5[3].second) == 44);
  // type 0 (50 < 100) -> 38 + 0 = 38 (grayed out)
  assert(Viceroy::SidePanelWidget::getCargoSpriteIndex(
             resTop5[4].first, resTop5[4].second) == 38);

  // Verify SidePanelWidget::getTerrainTypeName & getTerrainFeatureStrings:
  // Minor River (0x40), Major River (0xC0), Colony implicit Road
  {
    const std::string assetsDir = getTestAssetsPath();
    Colonize::GameData gd;
    assert(gd.load(assetsDir));
    Viceroy::LabelManager labels;
    labels.loadFromTextFile(gd.getLabels());

    Viceroy::GameState st;
    Colonize::MapTile t0{};
    t0.full = 0x04 | 0x40; // Grassland + Minor River
    st.setTile(0, 38, 39, t0);
    Colonize::MapTile t1{};
    t1.full = 0x40; // Plowed only (no layer-1 road bit)
    st.setTile(1, 38, 39, t1);

    assert(Viceroy::SidePanelWidget::getTerrainTypeName(38, 39, st, &gd) ==
           "Grassland");
    auto nonColonyFeats =
        Viceroy::SidePanelWidget::getTerrainFeatureStrings(
            38, 39, st, &gd, &labels, false);
    assert(nonColonyFeats.size() == 2);
    assert(nonColonyFeats[0] == "(Minor River)");
    assert(nonColonyFeats[1] == "(Plowed)");

    Colonize::ColonyData col{};
    col.x = 38;
    col.y = 39;
    std::snprintf(col.name, sizeof(col.name), "Jamestown");
    st.addColony(col);
    auto colonyFeats =
        Viceroy::SidePanelWidget::getTerrainFeatureStrings(
            38, 39, st, &gd, &labels, false);
    assert(colonyFeats.size() == 3);
    assert(colonyFeats[0] == "(Minor River)");
    assert(colonyFeats[1] == "(Road)");
    assert(colonyFeats[2] == "(Plowed)");

    Colonize::MapTile maj0{};
    maj0.full = 0x04 | 0xC0; // Grassland + Major River
    st.setTile(0, 39, 39, maj0);
    auto majFeats = Viceroy::SidePanelWidget::getTerrainFeatureStrings(
        39, 39, st, &gd, &labels, false);
    assert(majFeats.size() == 1);
    assert(majFeats[0] == "(Major River)");
  }
}

TEST(test_entity_renderer_colony_village_and_units) {
  // 1. Verify EntityRenderer colony sprite index mapping
  assert(Viceroy::EntityRenderer::getColonySpriteIndex(0) == 3); // Basic colony
  assert(Viceroy::EntityRenderer::getColonySpriteIndex(1) == 0); // Stockade
  assert(Viceroy::EntityRenderer::getColonySpriteIndex(2) ==
         1); // Fort (sequential 2)
  assert(Viceroy::EntityRenderer::getColonySpriteIndex(3) ==
         1); // Fort (bitmask 3, e.g. Bahia)
  assert(Viceroy::EntityRenderer::getColonySpriteIndex(7) ==
         2); // Fortress (bitmask 7, e.g. Isabella)
  assert(Viceroy::SidePanelWidget::getColonySpriteIndex(2) == 1);
  assert(Viceroy::SidePanelWidget::getColonySpriteIndex(3) == 1); // Fort
  assert(Viceroy::SidePanelWidget::getColonySpriteIndex(7) == 2); // Fortress

  // 2. Verify EntityRenderer native village sprite index mapping
  // Inca (0) -> 13 (Stone City), Aztec (1) -> 12 (Step Pyramid)
  assert(Viceroy::EntityRenderer::getIndianVillageSpriteIndex(0) == 13);
  assert(Viceroy::EntityRenderer::getIndianVillageSpriteIndex(1) == 12);
  assert(Viceroy::EntityRenderer::getIndianVillageSpriteIndex(4) == 13);
  assert(Viceroy::EntityRenderer::getIndianVillageSpriteIndex(5) == 12);
  // Arawak (2), Iroquois (3), Cherokee (4) -> 11 (Longhouse / Village)
  assert(Viceroy::EntityRenderer::getIndianVillageSpriteIndex(2) == 11);
  assert(Viceroy::EntityRenderer::getIndianVillageSpriteIndex(3) == 11);
  assert(Viceroy::EntityRenderer::getIndianVillageSpriteIndex(6) == 11);
  assert(Viceroy::EntityRenderer::getIndianVillageSpriteIndex(7) == 11);
  assert(Viceroy::EntityRenderer::getIndianVillageSpriteIndex(8) == 11);
  // Apache (5), Sioux (6), Tupi (7) -> 10 (Camp)
  assert(Viceroy::EntityRenderer::getIndianVillageSpriteIndex(9) == 10);
  assert(Viceroy::EntityRenderer::getIndianVillageSpriteIndex(10) == 10);
  assert(Viceroy::EntityRenderer::getIndianVillageSpriteIndex(11) == 10);
  assert(Viceroy::SidePanelWidget::getIndianVillageSpriteIndex(9) == 10);

  // 3. Verify order shortcuts and order names
  assert(Viceroy::EntityRenderer::getUnitOrderShortcut(0) == '-');
  assert(Viceroy::EntityRenderer::getUnitOrderShortcut(1) == 'S');
  assert(Viceroy::EntityRenderer::getUnitOrderShortcut(2) == 'T');
  assert(Viceroy::EntityRenderer::getUnitOrderShortcut(3) == 'G');
  assert(Viceroy::EntityRenderer::getUnitOrderShortcut(4) == 'L');
  assert(Viceroy::EntityRenderer::getUnitOrderShortcut(5) == 'F');
  assert(Viceroy::EntityRenderer::getUnitOrderShortcut(6) == 'F');
  assert(Viceroy::EntityRenderer::getUnitOrderShortcut(7) == 'B');
  assert(Viceroy::EntityRenderer::getUnitOrderShortcut(8) == 'P');
  assert(Viceroy::EntityRenderer::getUnitOrderShortcut(9) == 'R');
  assert(Viceroy::EntityRenderer::getUnitOrderShortcut(99) == '-');

  assert(Viceroy::EntityRenderer::getUnitOrderName(0) == "No Orders");
  assert(Viceroy::EntityRenderer::getUnitOrderName(1) == "Sentry");
  assert(Viceroy::EntityRenderer::getUnitOrderName(2) == "Trade Route");
  assert(Viceroy::EntityRenderer::getUnitOrderName(5) == "Fortify");
  assert(Viceroy::EntityRenderer::getUnitOrderName(6) == "Fortified");
  assert(Viceroy::EntityRenderer::getUnitOrderName(7) == "Build Colony");
  assert(Viceroy::EntityRenderer::getUnitOrderName(8) == "Clear/Plow");
  assert(Viceroy::EntityRenderer::getUnitOrderName(9) == "Build Road");

  // 4. Verify shadow offsets
  assert(Viceroy::EntityRenderer::getUnitShadowOffsetX(1.0f, 1.0f) == 2);
  assert(Viceroy::EntityRenderer::getUnitShadowOffsetX(2.0f, 1.0f) == 4);
  assert(Viceroy::EntityRenderer::getUnitShadowOffsetX(0.5f, 1.0f) == 1);

  // 5. Test rendering colony, village, and unit composite with software
  // renderer and ICONS.SS
  const std::string assetsDir = getTestAssetsPath();
  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
  assert(surface != nullptr);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
  assert(renderer != nullptr);

  Viceroy::AssetManager assetManager;
  assetManager.initialize(renderer, assetsDir);

  auto fontManager = std::make_shared<Viceroy::FontManager>();
  fontManager->setAssetsPath(assetsDir);
  fontManager->loadDefaultPalette();
  fontManager->loadStandardFonts();
  assetManager.setDefaultPalette(fontManager->getPalette());

  auto icons = assetManager.loadSpriteSheet("ICONS.SS");
  assert(icons != nullptr);

  // Clear surface to dark blue/gray background (32, 40, 60, 255)
  SDL_SetRenderDrawColor(renderer, 32, 40, 60, 255);
  SDL_RenderClear(renderer);

  // Render wide colony (Fortress, level 3, nation 0 = English) centered and
  // non-centered
  Viceroy::EntityRenderer::renderColony(renderer, *icons, 3, 0, 10, 10, 1.0f,
                                        1.0f, 1.0f, true);
  Viceroy::EntityRenderer::renderColony(renderer, *icons, 2, 1, 40, 10, 1.0f,
                                        1.0f, 1.0f, false);

  // Render Indian village (Inca 0, mission 3, capital true)
  Viceroy::EntityRenderer::renderIndianVillage(renderer, *icons, 0, 3, true, 70,
                                               10, 1.0f, 1.0f, 1.0f, true,
                                               fontManager->getPalette().get());

  // Render Unit composites
  std::unordered_map<uint32_t, SDL_Texture *> glyphCache;

  // 1. Soldier: bottom-right badge (10, 8)
  Colonize::UnitData uSoldier{};
  uSoldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
  uSoldier.profession = 21; // Veteran soldier
  uSoldier.owner = 0;       // England (red)
  uSoldier.order = 1;       // Sentry ('S')
  Viceroy::EntityRenderer::renderUnitComposite(
      renderer, *icons, fontManager->getFont(Viceroy::FontType::Tiny),
      glyphCache, uSoldier, 100, 10, 1.0f, 1.0f, 1.0f, true,
      fontManager->getPalette().get());

  // 2. Artillery (undamaged): (13, 0)
  Colonize::UnitData uArtillery{};
  uArtillery.type = static_cast<uint8_t>(Colonize::UnitType::Artillery);
  uArtillery.statusFlags = 2; // Undamaged artillery with flag bits set
  uArtillery.owner = 0; // England
  uArtillery.order = 5; // Fortify ('F')
  Viceroy::EntityRenderer::renderUnitComposite(
      renderer, *icons, fontManager->getFont(Viceroy::FontType::Tiny),
      glyphCache, uArtillery, 130, 10, 1.0f, 1.0f, 1.0f, false,
      fontManager->getPalette().get());

  // 3. Damaged Artillery: (13, 3)
  Colonize::UnitData uDamagedArtillery{};
  uDamagedArtillery.type = static_cast<uint8_t>(Colonize::UnitType::Artillery);
  uDamagedArtillery.setDamaged(true); // Bit 7 set (0x80)
  uDamagedArtillery.owner = 0;
  uDamagedArtillery.order = 6; // Fortified ('F')
  Viceroy::EntityRenderer::renderUnitComposite(
      renderer, *icons, fontManager->getFont(Viceroy::FontType::Tiny),
      glyphCache, uDamagedArtillery, 160, 10, 1.0f, 1.0f, 1.0f, false,
      fontManager->getPalette().get());

  // 4. Wagon Train: centered (5, 0)
  Colonize::UnitData uWagon{};
  uWagon.type = static_cast<uint8_t>(Colonize::UnitType::WagonTrain);
  uWagon.owner = 0;
  uWagon.order = 2; // Trade Route ('T')
  Viceroy::EntityRenderer::renderUnitComposite(
      renderer, *icons, fontManager->getFont(Viceroy::FontType::Tiny),
      glyphCache, uWagon, 190, 10, 1.0f, 1.0f, 1.0f, false,
      fontManager->getPalette().get());

  // 5. Treasure: (13, 0)
  Colonize::UnitData uTreasure{};
  uTreasure.type = static_cast<uint8_t>(Colonize::UnitType::Treasure);
  uTreasure.owner = 0;
  uTreasure.order = 0;
  Viceroy::EntityRenderer::renderUnitComposite(
      renderer, *icons, fontManager->getFont(Viceroy::FontType::Tiny),
      glyphCache, uTreasure, 220, 10, 1.0f, 1.0f, 1.0f, false,
      fontManager->getPalette().get());

  // 6. Frigate: top-right corner (10, 0)
  Colonize::UnitData uFrigate{};
  uFrigate.type = static_cast<uint8_t>(Colonize::UnitType::Frigate);
  uFrigate.owner = 0;
  uFrigate.order = 1; // Sentry ('S')
  Viceroy::EntityRenderer::renderUnitComposite(
      renderer, *icons, fontManager->getFont(Viceroy::FontType::Tiny),
      glyphCache, uFrigate, 250, 10, 1.0f, 1.0f, 1.0f, false,
      fontManager->getPalette().get());

  // 7. Galleon: top-right corner (10, 0)
  Colonize::UnitData uGalleon{};
  uGalleon.type = static_cast<uint8_t>(Colonize::UnitType::Galleon);
  uGalleon.owner = 1; // France (blue)
  uGalleon.order = 3; // Go To ('G')
  Viceroy::EntityRenderer::renderUnitComposite(
      renderer, *icons, fontManager->getFont(Viceroy::FontType::Tiny),
      glyphCache, uGalleon, 100, 40, 1.0f, 1.0f, 1.0f, false,
      fontManager->getPalette().get());

  // 8. Foreign Privateer: top-right corner (10, 0), black nation color + 'X'
  Colonize::UnitData uPrivateer{};
  uPrivateer.type = static_cast<uint8_t>(Colonize::UnitType::Privateer);
  uPrivateer.owner = 0;
  uPrivateer.order = 1;
  Viceroy::EntityRenderer::renderUnitComposite(
      renderer, *icons, fontManager->getFont(Viceroy::FontType::Tiny),
      glyphCache, uPrivateer, 130, 40, 1.0f, 1.0f, 1.0f, false,
      fontManager->getPalette().get(), nullptr, 3);

  // 8b. Player's Privateer: top-right corner (10, 0), player's nation color +
  // normal order char
  Colonize::UnitData uPlayerPrivateer{};
  uPlayerPrivateer.type = static_cast<uint8_t>(Colonize::UnitType::Privateer);
  uPlayerPrivateer.owner = 3; // Netherlands (orange)
  uPlayerPrivateer.order = 1; // Sentry ('S')
  Viceroy::EntityRenderer::renderUnitComposite(
      renderer, *icons, fontManager->getFont(Viceroy::FontType::Tiny),
      glyphCache, uPlayerPrivateer, 190, 40, 1.0f, 1.0f, 1.0f, false,
      fontManager->getPalette().get(), nullptr, 3);

  // 9. Man-o-War: top-right corner (10, 0)
  Colonize::UnitData uManOWar{};
  uManOWar.type = static_cast<uint8_t>(Colonize::UnitType::ManOWar);
  uManOWar.owner = 2; // Spain (yellow)
  uManOWar.order = 1;
  Viceroy::EntityRenderer::renderUnitComposite(
      renderer, *icons, fontManager->getFont(Viceroy::FontType::Tiny),
      glyphCache, uManOWar, 160, 40, 1.0f, 1.0f, 1.0f, false,
      fontManager->getPalette().get());

  SDL_RenderPresent(renderer);

  // Save visual comparison artifact to temporary directory
  saveSurfaceToPng(surface, getTestArtifactPath("unit_badge_offsets.png"));

  // Verify non-black pixels exist and specific badge coordinates
  SDL_LockSurface(surface);
  uint32_t *pixels = static_cast<uint32_t *>(surface->pixels);
  int nonZero = 0;
  for (int i = 0; i < 320 * 200; ++i) {
    if (pixels[i] != 0)
      nonZero++;
  }
  assert(nonZero > 0);

  // Verify Wagon Train badge is centered at (196, 10), NOT (203, 10)
  // (196, 10) is black badge border
  SDL_Color cWagonBorder;
  SDL_GetRGBA(pixels[10 * 320 + 196], surface->format, &cWagonBorder.r,
              &cWagonBorder.g, &cWagonBorder.b, &cWagonBorder.a);
  assert(cWagonBorder.r == 0 && cWagonBorder.g == 0 && cWagonBorder.b == 0 &&
         cWagonBorder.a == 255);

  // (200, 11) is red inner fill, (198, 12) is black order letter 'T'
  SDL_Color cWagonInner;
  SDL_GetRGBA(pixels[11 * 320 + 200], surface->format, &cWagonInner.r,
              &cWagonInner.g, &cWagonInner.b, &cWagonInner.a);
  assert(cWagonInner.r > 200 && cWagonInner.g == 0 && cWagonInner.b == 0);

  SDL_Color cWagonLetter;
  SDL_GetRGBA(pixels[12 * 320 + 198], surface->format, &cWagonLetter.r,
              &cWagonLetter.g, &cWagonLetter.b, &cWagonLetter.a);
  assert(cWagonLetter.r == 0 && cWagonLetter.g == 0 && cWagonLetter.b == 0);

  // (203, 10) is background color, not badge
  SDL_Color cOldWagon;
  SDL_GetRGBA(pixels[10 * 320 + 203], surface->format, &cOldWagon.r,
              &cOldWagon.g, &cOldWagon.b, &cOldWagon.a);
  assert(cOldWagon.r == 32 && cOldWagon.g == 40 && cOldWagon.b == 60);

  // Verify Artillery badge is centered at (136, 10)
  SDL_Color cArtilleryBorder;
  SDL_GetRGBA(pixels[10 * 320 + 136], surface->format, &cArtilleryBorder.r,
              &cArtilleryBorder.g, &cArtilleryBorder.b, &cArtilleryBorder.a);
  assert(cArtilleryBorder.r == 0 && cArtilleryBorder.g == 0 &&
         cArtilleryBorder.b == 0 && cArtilleryBorder.a == 255);

  // Verify Damaged Artillery badge is aligned to right of icon width at (170,
  // 13)
  SDL_Color cDamagedBorder;
  SDL_GetRGBA(pixels[13 * 320 + 170], surface->format, &cDamagedBorder.r,
              &cDamagedBorder.g, &cDamagedBorder.b, &cDamagedBorder.a);
  assert(cDamagedBorder.r == 0 && cDamagedBorder.g == 0 &&
         cDamagedBorder.b == 0 && cDamagedBorder.a == 255);

  // Verify Treasure badge is centered at (226, 10)
  SDL_Color cTreasureBorder;
  SDL_GetRGBA(pixels[10 * 320 + 226], surface->format, &cTreasureBorder.r,
              &cTreasureBorder.g, &cTreasureBorder.b, &cTreasureBorder.a);
  assert(cTreasureBorder.r == 0 && cTreasureBorder.g == 0 &&
         cTreasureBorder.b == 0 && cTreasureBorder.a == 255);

  // Verify Indian village mission cross is a 5x6 solid black rectangle inline
  // at (x = 68 + 8 = 76, y = 10 + 5 = 15) when no exclamation marks precede it.
  // Top-left of black rectangle is at (76, 15)
  SDL_Color cMissionRect;
  SDL_GetRGBA(pixels[15 * 320 + 76], surface->format, &cMissionRect.r,
              &cMissionRect.g, &cMissionRect.b, &cMissionRect.a);
  assert(cMissionRect.r == 0 && cMissionRect.g == 0 && cMissionRect.b == 0 &&
         cMissionRect.a == 255);

  // Vertical cross stem at (78, 16) has Dutch orange color
  SDL_Color cMissionCore;
  SDL_GetRGBA(pixels[16 * 320 + 78], surface->format, &cMissionCore.r,
              &cMissionCore.g, &cMissionCore.b, &cMissionCore.a);
  assert(cMissionCore.r > 200 && cMissionCore.g > 80 && cMissionCore.b < 50);

  // Horizontal cross arm at (77, 17) has Dutch orange color
  SDL_Color cMissionArm;
  SDL_GetRGBA(pixels[17 * 320 + 77], surface->format, &cMissionArm.r,
              &cMissionArm.g, &cMissionArm.b, &cMissionArm.a);
  assert(cMissionArm.r > 200 && cMissionArm.g > 80 && cMissionArm.b < 50);

  SDL_UnlockSurface(surface);

  Viceroy::EntityRenderer::clearOrderGlyphCache(glyphCache);
  assert(glyphCache.empty());

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

TEST(test_tile_selection_deselection_and_sidebar_rendering) {
  const std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
  assert(result.gameState != nullptr);

  Viceroy::MapViewportWidget viewport;
  viewport.setAssetsPath(assetsDir);
  viewport.bindGameState(*result.gameState);
  viewport.initialize();
  viewport.centerOnTile(48, 34);

  // Initial state: Unit 2 is Spanish Caravel at (48, 34)
  result.gameState->setActiveUnitIndex(2);
  assert(result.gameState->getActiveUnitIndex() == 2);

  // 1. Click on an empty tile without player units (e.g. tile 46, 33 in
  // viewport)
  int screenW = 320, screenH = 200;
  SDL_Rect vp = viewport.getViewportRect(screenW, screenH);
  int tileSize = viewport.getNativeTileSize();
  int emptyClickX =
      vp.x + static_cast<int>((46.5f - viewport.getScrollTileX()) * tileSize);
  int emptyClickY =
      vp.y + static_cast<int>((33.5f - viewport.getScrollTileY()) * tileSize);

  viewport.handleMouseClick(emptyClickX, emptyClickY);
  // Active unit MUST be deselected so tile/terrain context is rendered
  assert(result.gameState->getActiveUnitIndex() == -1);
  SDL_Point sel = viewport.getSelectedTile();
  assert(sel.x == 46 && sel.y == 33);

  // 2. Click back on (48, 34) which has Spanish player units
  int unitClickX =
      vp.x + static_cast<int>((48.5f - viewport.getScrollTileX()) * tileSize);
  int unitClickY =
      vp.y + static_cast<int>((34.5f - viewport.getScrollTileY()) * tileSize);
  viewport.handleMouseClick(unitClickX, unitClickY);
  assert(result.gameState->getActiveUnitIndex() != -1);
  const auto *u =
      result.gameState->getUnit(result.gameState->getActiveUnitIndex());
  assert(u != nullptr && u->x == 48 && u->y == 34);

  // 3. SidePanelWidget rendering at 2x scale (640x400)
  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 640, 400, 32, SDL_PIXELFORMAT_RGBA32);
  assert(surface != nullptr);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
  assert(renderer != nullptr);

  Viceroy::AssetManager assetManager;
  assetManager.initialize(renderer, assetsDir);

  auto fontManager = std::make_shared<Viceroy::FontManager>();
  fontManager->setAssetsPath(assetsDir);
  fontManager->loadDefaultPalette();
  fontManager->loadStandardFonts();
  assetManager.setDefaultPalette(fontManager->getPalette());

  Viceroy::LabelManager labelManager;
  labelManager.loadFromFile(assetsDir + "LABELS.TXT");

  Viceroy::SidePanelWidget sidePanel;
  sidePanel.bindGameState(*result.gameState);

  // Render active unit mode: Unit 2 at (48, 34)
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
  sidePanel.render(renderer, &assetManager, fontManager.get(), &labelManager,
                   nullptr, viewport, 2.0f, 2.0f);
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
  SDL_RenderPresent(renderer);

  // Verify unit composite was drawn inside sidebar (X >= 480) and NOT in the
  // viewport (X < 480)
  SDL_LockSurface(surface);
  const uint32_t *pixels = static_cast<const uint32_t *>(surface->pixels);
  int sidebarUnitPixels = 0;
  // Unit icon is at virtual X=241, Y=68 -> screen X=482, Y=136..168
  for (int y = 136; y < 168; ++y) {
    for (int x = 482; x < 514; ++x) {
      uint32_t p = pixels[y * (surface->pitch / sizeof(uint32_t)) + x];
      if (p != 0)
        sidebarUnitPixels++;
    }
  }
  SDL_UnlockSurface(surface);
  assert(sidebarUnitPixels > 0);

  // 4. Render Tile context mode: deselect unit and select Fort Orange (47, 35)
  result.gameState->setActiveUnitIndex(-1);
  viewport.setSelectedTile(47, 35);
  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
  sidePanel.render(renderer, &assetManager, fontManager.get(), &labelManager,
                   nullptr, viewport, 2.0f, 2.0f);
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
  SDL_RenderPresent(renderer);

  SDL_LockSurface(surface);
  int fortOrangePixels = 0;
  // Fort Orange icon at screen X=482, Y > 136
  for (int y = 140; y < 250; ++y) {
    for (int x = 482; x < 638; ++x) {
      uint32_t p = pixels[y * (surface->pitch / sizeof(uint32_t)) + x];
      if (p != 0)
        fortOrangePixels++;
    }
  }
  SDL_UnlockSurface(surface);
  assert(fortOrangePixels > 0);

  // Clear caches
  sidePanel.clearTextureCaches();
  viewport.clearTextureCaches();

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

TEST(test_map_viewport_road_layering_above_mountains_and_resources) {
  const std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
  assert(result.gameState != nullptr);

  Viceroy::MapViewportWidget viewport;
  viewport.setAssetsPath(assetsDir);
  viewport.bindGameState(*result.gameState);
  viewport.initialize();

  // In COLONY00.SAV, tile (46, 35) is Mountain + Resource (Silver) with road
  assert(viewport.isRoadAt(46, 35));
  const auto roadIndices = viewport.getRoadSpriteIndices(46, 35);
  assert(!roadIndices.empty());

  const auto physIndices = viewport.getPhysSpriteIndices(46, 35);
  assert(!physIndices.empty()); // Has mountain sprite

  const int resIndex = viewport.getResourceSpriteIndex(46, 35);
  assert(resIndex >= 0); // Has resource sprite (silver)

  // Also tile (46, 36) is Hill with road
  assert(viewport.isRoadAt(46, 36));
  assert(!viewport.getRoadSpriteIndices(46, 36).empty());
  assert(!viewport.getPhysSpriteIndices(46, 36).empty());

  // Render viewport to a software surface centered on (46, 35)
  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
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

  viewport.centerOnTile(46, 35);
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
  viewport.render(renderer, assetManager, fontManager.get());
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
  SDL_RenderPresent(renderer);

  // Verify rendering completed and surface has valid non-zero pixels
  SDL_LockSurface(surface);
  const uint32_t *pixels = static_cast<const uint32_t *>(surface->pixels);
  int nonZero = 0;
  for (int i = 0; i < 320 * 200; ++i) {
    if (pixels[i] != 0)
      nonZero++;
  }
  SDL_UnlockSurface(surface);
  assert(nonZero > 1000);

  viewport.clearTextureCaches();
  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

TEST(test_side_panel_vertical_divider_bounds) {
  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 640, 400, 32, SDL_PIXELFORMAT_RGBA32);
  assert(surface != nullptr);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
  assert(renderer != nullptr);

  // Clear surface with white (255, 255, 255)
  SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
  SDL_RenderClear(renderer);

  const std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
  assert(result.gameState != nullptr);

  Viceroy::MapViewportWidget viewport;
  viewport.setAssetsPath(assetsDir);
  viewport.bindGameState(*result.gameState);

  Viceroy::SidePanelWidget sidePanel;
  sidePanel.bindGameState(*result.gameState);

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
  sidePanel.render(renderer, nullptr, nullptr, nullptr, nullptr, viewport, 2.0f,
                   2.0f);
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
  SDL_RenderPresent(renderer);

  SDL_LockSurface(surface);
  auto getPixel = [surface](int x, int y) {
    const uint32_t *pixels = static_cast<const uint32_t *>(surface->pixels);
    uint32_t pixel = pixels[y * (surface->pitch / sizeof(uint32_t)) + x];
    SDL_Color c;
    SDL_GetRGB(pixel, surface->format, &c.r, &c.g, &c.b);
    return c;
  };

  // Above horizontal menu line (screen Y in 0..13): vertical divider must NOT
  // be drawn (should stay white)
  for (int y = 0; y < 14; ++y) {
    SDL_Color c = getPixel(480, y);
    assert(c.r == 255 && c.g == 255 && c.b == 255);
  }

  // At and below horizontal menu line (screen Y in 14..399): vertical divider
  // must be black
  for (int y = 14; y < 400; ++y) {
    SDL_Color c = getPixel(480, y);
    assert(c.r == 0 && c.g == 0 && c.b == 0);
  }

  SDL_UnlockSurface(surface);
  sidePanel.clearTextureCaches();
  viewport.clearTextureCaches();
  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

TEST(test_in_game_load_save_game_rebinding_and_render) {
  std::string assetsDir = getTestAssetsPath();
  auto res = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
  assert(res.gameState != nullptr);

  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 640, 400, 32, SDL_PIXELFORMAT_RGBA32);
  assert(surface != nullptr);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
  assert(renderer != nullptr);

  {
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

    auto gameScreen =
        std::make_unique<Viceroy::GameScreen>(std::move(res.gameState));
    gameScreen->setRenderer(renderer);
    gameScreen->setDialogManager(&dialogManager);
    gameScreen->setDialogRenderer(&dialogRenderer);
    gameScreen->setLabelManager(&labelManager);
    gameScreen->setAssetManager(&assetManager);
    gameScreen->setSoundManager(&soundManager);
    gameScreen->setGameData(gameData);
    gameScreen->setFontManager(fontManager);
    gameScreen->setPalette(fontManager->getPalette());
    gameScreen->setAssetsPath(assetsDir);

    gameScreen->onEnter();

    // 1. Initial render
    gameScreen->render(renderer);

    // 2. Open Load Game dialog from within game
    gameScreen->openLoadGameDialog();
    assert(gameScreen->hasActiveDialog());
    gameScreen->render(renderer);

    // 3. Select slot 0 with Return key -> triggers pending confirmation dialog
    SDL_Event ev;
    ev.type = SDL_KEYDOWN;
    ev.key.keysym.sym = SDLK_RETURN;
    gameScreen->handleEvent(ev);
    assert(gameScreen->hasActiveDialog());
    assert(gameScreen->getActiveDialog()->getName() == "LOADGOOD");
    gameScreen->render(renderer);

    // 4. Dismiss confirmation dialog with Return key -> rebinds GameState, side
    // panel & map viewport
    gameScreen->handleEvent(ev);
    assert(!gameScreen->hasActiveDialog());

    // 5. Run multiple update and render frames to ensure continuous rebinding
    // without crash
    for (int frame = 0; frame < 5; ++frame) {
      gameScreen->update(0.016f);
      gameScreen->render(renderer);
    }

    // 6. Test second load cycle with mouse event dismissal as well
    gameScreen->openLoadGameDialog();
    assert(gameScreen->hasActiveDialog());
    gameScreen->render(renderer);
    gameScreen->handleEvent(ev); // select slot 0
    assert(gameScreen->hasActiveDialog());
    assert(gameScreen->getActiveDialog()->getName() == "LOADGOOD");
    gameScreen->render(renderer);

    // Click anywhere to dismiss confirmation dialog
    SDL_Event downEv;
    downEv.type = SDL_MOUSEBUTTONDOWN;
    downEv.button.button = SDL_BUTTON_LEFT;
    downEv.button.x = 320;
    downEv.button.y = 200;
    gameScreen->handleEvent(downEv);

    SDL_Event clickEv;
    clickEv.type = SDL_MOUSEBUTTONUP;
    clickEv.button.button = SDL_BUTTON_LEFT;
    clickEv.button.x = 320;
    clickEv.button.y = 200;
    gameScreen->handleEvent(clickEv);
    assert(!gameScreen->hasActiveDialog());

    for (int frame = 0; frame < 5; ++frame) {
      gameScreen->update(0.016f);
      gameScreen->render(renderer);
    }

    gameScreen->onExit();
    gameScreen.reset();
    assetManager.clearCache();
  }

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

TEST(test_game_state_remove_unit_active_unit_and_transport_chain) {
  Viceroy::GameState state;

  // Add 4 units:
  // Unit 0: Carrier ship (cargo points to unit 1)
  Colonize::UnitData ship{};
  ship.transportChain = {1, -1}; // next=1, prev=-1
  state.addUnit(ship);

  // Unit 1: Passenger 1 (inside carrier, chained to unit 2)
  Colonize::UnitData pass1{};
  pass1.transportChain = {2, 0}; // next=2, prev=0
  state.addUnit(pass1);

  // Unit 2: Passenger 2 (end of cargo chain)
  Colonize::UnitData pass2{};
  pass2.transportChain = {-1, 1}; // next=-1, prev=1
  state.addUnit(pass2);

  // Unit 3: Independent unit
  Colonize::UnitData independent{};
  independent.transportChain = {-1, -1};
  state.addUnit(independent);

  assert(state.getUnits().size() == 4);

  // Set active unit to unit 2
  state.setActiveUnitIndex(2);
  assert(state.getActiveUnitIndex() == 2);

  // Remove unit 0 (carrier)
  state.removeUnit(0);
  assert(state.getUnits().size() == 3);

  // Active unit was 2, which is > 0, so it must now be decremented to 1
  assert(state.getActiveUnitIndex() == 1);

  // Pass1 is now at index 0. Its prevUnit was 0 (the removed carrier), so prev
  // must now be -1! Its nextUnit was 2 (which shifted down to 1), so next must
  // now be 1!
  assert(state.getUnits()[0].transportChain.prevUnitIdx == -1);
  assert(state.getUnits()[0].transportChain.nextUnitIdx == 1);

  // Pass2 is now at index 1. Its prevUnit was 1 (which shifted down to 0), so
  // prev must now be 0! Its nextUnit was -1, stays -1.
  assert(state.getUnits()[1].transportChain.prevUnitIdx == 0);
  assert(state.getUnits()[1].transportChain.nextUnitIdx == -1);

  // Independent unit is now at index 2
  assert(state.getUnits()[2].transportChain.prevUnitIdx == -1);
  assert(state.getUnits()[2].transportChain.nextUnitIdx == -1);

  // Now remove the currently active unit (index 1)
  state.removeUnit(1);
  assert(state.getUnits().size() == 2);

  // Active unit invariant: since active unit was removed, activeUnit must be
  // reset to -1!
  assert(state.getActiveUnitIndex() == -1);

  // Unit 0's nextUnit was pointing to unit 1 (which was removed and had no
  // next), so it must now be -1!
  assert(state.getUnits()[0].transportChain.nextUnitIdx == -1);
  assert(state.getUnits()[0].transportChain.prevUnitIdx == -1);

  // Out of bounds removeUnit calls should safely no-op
  state.removeUnit(-1);
  state.removeUnit(100);
  assert(state.getUnits().size() == 2);
}

TEST(test_music_picker_dialog_mappings_and_subdialogs) {
  std::string assetsDir = "assets/";
  if (!std::filesystem::exists(assetsDir + "GAME.TXT")) {
    return;
  }

  // 1. Verify GAME.TXT entries and option counts
  Colonize::TextParser parser;
  auto textFile = parser.parseFile(assetsDir + "GAME.TXT");
  assert(!textFile.getEntries().empty());

  const auto *pickMusic = textFile.getEntry("PICKMUSIC");
  assert(pickMusic != nullptr);
  assert(pickMusic->options.size() == 15);

  const auto *pickInd = textFile.getEntry("PICKINDEPENDENCE");
  assert(pickInd != nullptr);
  assert(pickInd->options.size() == 5);

  const auto *pickMil = textFile.getEntry("PICKMILITARY");
  assert(pickMil != nullptr);
  assert(pickMil->options.size() == 4);

  const auto *pickIndn = textFile.getEntry("PICKINDIAN");
  assert(pickIndn != nullptr);
  assert(pickIndn->options.size() == 4);

  // Verify option text matches getMusicName
  auto cleanText = [](const std::string &raw) {
    std::string s = raw;
    if (!s.empty() && s.front() == '"')
      s.erase(0, 1);
    if (!s.empty() && s.back() == '"')
      s.pop_back();
    return s;
  };

  for (size_t i = 0; i < Colonize::kGeneralMusicTracks.size(); ++i) {
    std::string plain = cleanText(pickMusic->options[i].text.getPlainText());
    assert(plain == Colonize::getMusicName(Colonize::kGeneralMusicTracks[i]));
  }
  assert(cleanText(pickMusic->options[12].text.getPlainText()) ==
         "Independence Tunes");
  assert(cleanText(pickMusic->options[13].text.getPlainText()) ==
         "Military Tunes");
  assert(cleanText(pickMusic->options[14].text.getPlainText()) ==
         "Indian Tunes");

  for (size_t i = 0; i < Colonize::kIndependenceMusicTracks.size(); ++i) {
    std::string plain = cleanText(pickInd->options[i].text.getPlainText());
    assert(plain ==
           Colonize::getMusicName(Colonize::kIndependenceMusicTracks[i]));
  }

  for (size_t i = 0; i < Colonize::kMilitaryMusicTracks.size(); ++i) {
    std::string plain = cleanText(pickMil->options[i].text.getPlainText());
    assert(plain == Colonize::getMusicName(Colonize::kMilitaryMusicTracks[i]));
  }

  for (size_t i = 0; i < Colonize::kIndianMusicTracks.size(); ++i) {
    std::string plain = cleanText(pickIndn->options[i].text.getPlainText());
    assert(plain == Colonize::getMusicName(Colonize::kIndianMusicTracks[i]));
  }

  // 2. Verify GameScreen dialog interactions and transitions
  auto state = std::make_unique<Viceroy::GameState>();
  auto gameScreen = std::make_unique<Viceroy::GameScreen>(std::move(state));

  Viceroy::DialogManager dialogManager;
  dialogManager.loadFromTextFile(textFile);
  gameScreen->setDialogManager(&dialogManager);

  Viceroy::DialogRenderer dialogRenderer(nullptr, 640, 400);
  gameScreen->setDialogRenderer(&dialogRenderer);

  Viceroy::SoundManager soundManager;
  soundManager.initialize(assetsDir);
  gameScreen->setSoundManager(&soundManager);

  gameScreen->onEnter();

  SDL_Event retEvent{};
  retEvent.type = SDL_KEYDOWN;
  retEvent.key.keysym.sym = SDLK_RETURN;

  SDL_Event escEvent{};
  escEvent.type = SDL_KEYDOWN;
  escEvent.key.keysym.sym = SDLK_ESCAPE;

  // Test picking Hornpipe (option 8) in PICKMUSIC
  gameScreen->openPickMusicDialog();
  assert(gameScreen->hasActiveDialog());
  assert(gameScreen->getActiveDialog()->getName() == "PICKMUSIC");
  gameScreen->getActiveDialog()->setSelectedIndex(8);
  gameScreen->handleEvent(retEvent);
  assert(soundManager.getCurrentMusicId() == Colonize::MusicId::Hornpipe);
  assert(!gameScreen->hasActiveDialog());

  // Test picking Bonny Morn (option 9) in PICKMUSIC
  gameScreen->openPickMusicDialog();
  assert(gameScreen->hasActiveDialog());
  gameScreen->getActiveDialog()->setSelectedIndex(9);
  gameScreen->handleEvent(retEvent);
  assert(soundManager.getCurrentMusicId() == Colonize::MusicId::BonnyMorn);
  assert(!gameScreen->hasActiveDialog());

  // Test Independence sub-dialog transition (option 12)
  gameScreen->openPickMusicDialog();
  assert(gameScreen->hasActiveDialog());
  gameScreen->getActiveDialog()->setSelectedIndex(12);
  gameScreen->handleEvent(retEvent);
  assert(gameScreen->hasActiveDialog());
  assert(gameScreen->getActiveDialog()->getName() == "PICKINDEPENDENCE");

  // Pick Love Forever (option 0 in Independence)
  gameScreen->getActiveDialog()->setSelectedIndex(0);
  gameScreen->handleEvent(retEvent);
  assert(soundManager.getCurrentMusicId() == Colonize::MusicId::LoveForever);
  assert(!gameScreen->hasActiveDialog());

  // Test Military sub-dialog transition (option 13)
  gameScreen->openPickMusicDialog();
  assert(gameScreen->hasActiveDialog());
  gameScreen->getActiveDialog()->setSelectedIndex(13);
  gameScreen->handleEvent(retEvent);
  assert(gameScreen->hasActiveDialog());
  assert(gameScreen->getActiveDialog()->getName() == "PICKMILITARY");

  // Pick To Arms (option 3 in Military)
  gameScreen->getActiveDialog()->setSelectedIndex(3);
  gameScreen->handleEvent(retEvent);
  assert(soundManager.getCurrentMusicId() == Colonize::MusicId::ToArms);
  assert(!gameScreen->hasActiveDialog());

  // Test Indian sub-dialog transition (option 14)
  gameScreen->openPickMusicDialog();
  assert(gameScreen->hasActiveDialog());
  gameScreen->getActiveDialog()->setSelectedIndex(14);
  gameScreen->handleEvent(retEvent);
  assert(gameScreen->hasActiveDialog());
  assert(gameScreen->getActiveDialog()->getName() == "PICKINDIAN");

  // Pick Indian Victory (option 0 in Indian)
  gameScreen->getActiveDialog()->setSelectedIndex(0);
  gameScreen->handleEvent(retEvent);
  assert(soundManager.getCurrentMusicId() == Colonize::MusicId::IndianVictory);
  assert(!gameScreen->hasActiveDialog());

  // Test direct open methods
  gameScreen->openPickIndependenceDialog();
  assert(gameScreen->hasActiveDialog());
  assert(gameScreen->getActiveDialog()->getName() == "PICKINDEPENDENCE");
  gameScreen->handleEvent(escEvent);
  assert(!gameScreen->hasActiveDialog());

  gameScreen->openPickMilitaryDialog();
  assert(gameScreen->hasActiveDialog());
  assert(gameScreen->getActiveDialog()->getName() == "PICKMILITARY");
  gameScreen->handleEvent(escEvent);
  assert(!gameScreen->hasActiveDialog());

  gameScreen->openPickIndianDialog();
  assert(gameScreen->hasActiveDialog());
  assert(gameScreen->getActiveDialog()->getName() == "PICKINDIAN");
  gameScreen->handleEvent(escEvent);
  assert(!gameScreen->hasActiveDialog());

  gameScreen->onExit();
}

TEST(test_colony_screen_lifecycle_and_cycling) {
  const std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
  assert(result.gameState != nullptr);

  // Make Dutch (nation 3) the human player to test multiple colonies cycling
  // (2: New Amsterdam, 4: Fort Orange)
  result.gameState->setPlayerControl(2, Colonize::PlayerControl::AI);
  result.gameState->setPlayerControl(3, Colonize::PlayerControl::Human);

  Viceroy::ColonyScreen colonyScreen(result.gameState.get(), 2);
  assert(colonyScreen.getColonyIndex() == 2);
  assert(colonyScreen.getPlayerColonyIndices().size() == 2);
  assert(colonyScreen.getPlayerColonyIndices()[0] == 2);
  assert(colonyScreen.getPlayerColonyIndices()[1] == 4);

  // Next colony
  colonyScreen.nextColony();
  assert(colonyScreen.getColonyIndex() == 4);

  // Loop back to first
  colonyScreen.nextColony();
  assert(colonyScreen.getColonyIndex() == 2);

  // Previous colony
  colonyScreen.previousColony();
  assert(colonyScreen.getColonyIndex() == 4);

  // Explicit selection
  colonyScreen.selectColony(2);
  assert(colonyScreen.getColonyIndex() == 2);

  // Verify 1:1 decomposed child widgets are accessible
  [[maybe_unused]] auto &topBar = colonyScreen.getTopBarWidget();
  [[maybe_unused]] auto &lot = colonyScreen.getLotWidget();
  [[maybe_unused]] auto &surroundings = colonyScreen.getSurroundingsWidget();
  [[maybe_unused]] auto &middleSection = colonyScreen.getMiddleSectionWidget();
  [[maybe_unused]] auto &warehouse = colonyScreen.getWarehouseWidget();
}

TEST(test_colony_screen_events) {
  const std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
  assert(result.gameState != nullptr);

  result.gameState->setPlayerControl(2, Colonize::PlayerControl::AI);
  result.gameState->setPlayerControl(3, Colonize::PlayerControl::Human);

  Viceroy::ColonyScreen colonyScreen(result.gameState.get(), 2);

  // Escape pops screen
  SDL_Event escEvent{};
  escEvent.type = SDL_KEYDOWN;
  escEvent.key.keysym.sym = SDLK_ESCAPE;
  assert(colonyScreen.handleEvent(escEvent) ==
         Viceroy::ScreenResult::PopScreen);

  // Return pops screen
  SDL_Event retEvent{};
  retEvent.type = SDL_KEYDOWN;
  retEvent.key.keysym.sym = SDLK_RETURN;
  assert(colonyScreen.handleEvent(retEvent) ==
         Viceroy::ScreenResult::PopScreen);

  // Right arrow cycles colony
  SDL_Event rightEvent{};
  rightEvent.type = SDL_KEYDOWN;
  rightEvent.key.keysym.sym = SDLK_RIGHT;
  assert(colonyScreen.handleEvent(rightEvent) ==
         Viceroy::ScreenResult::Continue);
  assert(colonyScreen.getColonyIndex() == 4);

  // Left arrow cycles back
  SDL_Event leftEvent{};
  leftEvent.type = SDL_KEYDOWN;
  leftEvent.key.keysym.sym = SDLK_LEFT;
  assert(colonyScreen.handleEvent(leftEvent) ==
         Viceroy::ScreenResult::Continue);
  assert(colonyScreen.getColonyIndex() == 2);

  // Mouse click on 'E' exit button (x = 310, y = 65 in 320x200 space)
  SDL_Event eClick{};
  eClick.type = SDL_MOUSEBUTTONDOWN;
  eClick.button.button = SDL_BUTTON_LEFT;
  eClick.button.x = 310;
  eClick.button.y = 65;
  assert(colonyScreen.handleEvent(eClick) == Viceroy::ScreenResult::PopScreen);

  // Mouse click on '<' previous arrow button (x = 10, y = 8)
  SDL_Event prevClick{};
  prevClick.type = SDL_MOUSEBUTTONDOWN;
  prevClick.button.button = SDL_BUTTON_LEFT;
  prevClick.button.x = 10;
  prevClick.button.y = 8;
  assert(colonyScreen.handleEvent(prevClick) ==
         Viceroy::ScreenResult::Continue);
  assert(colonyScreen.getColonyIndex() == 4);

  // Mouse click on '>' next arrow button (x = 308, y = 8)
  SDL_Event nextClick{};
  nextClick.type = SDL_MOUSEBUTTONDOWN;
  nextClick.button.button = SDL_BUTTON_LEFT;
  nextClick.button.x = 308;
  nextClick.button.y = 8;
  assert(colonyScreen.handleEvent(nextClick) ==
         Viceroy::ScreenResult::Continue);
  assert(colonyScreen.getColonyIndex() == 2);

  // Stray click on bottom bar (x = 160, y = 195) does not exit colony screen
  SDL_Event bottomClick{};
  bottomClick.type = SDL_MOUSEBUTTONDOWN;
  bottomClick.button.button = SDL_BUTTON_LEFT;
  bottomClick.button.x = 160;
  bottomClick.button.y = 195;
  assert(colonyScreen.handleEvent(bottomClick) ==
         Viceroy::ScreenResult::Continue);

  // Mouse click on Exit button (x = 310, y = 190) closes colony screen
  SDL_Event exitClick{};
  exitClick.type = SDL_MOUSEBUTTONDOWN;
  exitClick.button.button = SDL_BUTTON_LEFT;
  exitClick.button.x = 310;
  exitClick.button.y = 190;
  assert(colonyScreen.handleEvent(exitClick) ==
         Viceroy::ScreenResult::PopScreen);
}

TEST(test_gamescreen_click_colony_interaction) {
  const std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
  assert(result.gameState != nullptr);

  result.gameState->setPlayerControl(2, Colonize::PlayerControl::AI);
  result.gameState->setPlayerControl(3, Colonize::PlayerControl::Human);

  Viceroy::ScreenManager screenManager;
  auto gameScreen =
      std::make_unique<Viceroy::GameScreen>(std::move(result.gameState));
  auto *rawGameScreen = gameScreen.get();
  screenManager.pushScreen(std::move(gameScreen));
  screenManager.applyPendingTransitions();

  // Open colony screen via openColonyScreen
  rawGameScreen->openColonyScreen(2);
  screenManager.applyPendingTransitions();

  // Verify current screen is ColonyScreen
  Viceroy::Screen *curScreen = screenManager.getCurrentScreen();
  assert(curScreen != nullptr);
  auto *colScreen = dynamic_cast<Viceroy::ColonyScreen *>(curScreen);
  assert(colScreen != nullptr);
  assert(colScreen->getColonyIndex() == 2);

  // Pop colony screen with Escape
  SDL_Event escEvent{};
  escEvent.type = SDL_KEYDOWN;
  escEvent.key.keysym.sym = SDLK_ESCAPE;
  screenManager.handleEvent(escEvent);
  screenManager.applyPendingTransitions();

  assert(screenManager.getCurrentScreen() == rawGameScreen);
}

TEST(test_colony_screen_render_to_png) {
  const std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
  assert(result.gameState != nullptr);

  // Make Spanish (nation 2) human player to select Isabella (colony 5)
  result.gameState->setPlayerControl(2, Colonize::PlayerControl::Human);

  const auto &colonies = result.gameState->getColonies();
  int isabellaIdx = -1;
  for (size_t i = 0; i < colonies.size(); ++i) {
    if (std::string(colonies[i].name) == "Isabella") {
      isabellaIdx = static_cast<int>(i);
      break;
    }
  }
  assert(isabellaIdx == 5);

  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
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

  auto gameData = std::make_shared<Colonize::GameData>();
  gameData->load(assetsDir);
  result.gameState->setGameData(gameData.get());

  Viceroy::ScreenManager screenManager;
  screenManager.setRenderer(renderer);
  screenManager.setAssetManager(&assetManager);
  screenManager.setFontManager(fontManager);
  screenManager.setGameData(gameData);
  screenManager.setPalette(fontManager->getPalette());

  auto colonyScreen = std::make_unique<Viceroy::ColonyScreen>(
      result.gameState.get(), isabellaIdx);
  auto *rawScreen = colonyScreen.get();

  // Verify authentic layout queries
  assert(rawScreen->isCoastalColony(colonies[isabellaIdx]) == true);
  assert(rawScreen->getBuildingLayoutIndex(isabellaIdx,
                                           colonies[isabellaIdx]) == 0);
  const auto &layout = rawScreen->getBuildingLayout(0);
  assert(layout.townHall.x == 87 && layout.townHall.y == 12);
  assert(layout.tobacconistsHouse.x == 56 && layout.tobacconistsHouse.y == 13);
  assert(layout.weaversHouse.x == 67 && layout.weaversHouse.y == 54);
  assert(layout.furTradersHouse.x == 96 && layout.furTradersHouse.y == 53);
  assert(layout.rumDistillersHouse.x == 145 &&
         layout.rumDistillersHouse.y == 15);
  assert(layout.carpentersShop.x == 15 && layout.carpentersShop.y == 102);
  assert(layout.blacksmithsHouse.x == 173 && layout.blacksmithsHouse.y == 18);
  assert(layout.docks.x == 123 && layout.docks.y == 55);
  assert(layout.fortification.x == 123 && layout.fortification.y == 106);

  // Verify Indian land on SE neighbor [1, 1]
  uint8_t l2Indian =
      result.gameState
          ->getTile(2, colonies[isabellaIdx].x + 1, colonies[isabellaIdx].y + 1)
          .full;
  assert((l2Indian & 0x80) != 0);

  // Verify stationed outside garrison soldier on Isabella tile
  bool foundStationedSoldier = false;
  for (const auto &unit : result.gameState->getUnits()) {
    if (unit.x == colonies[isabellaIdx].x &&
        unit.y == colonies[isabellaIdx].y && unit.type != 0xFF) {
      foundStationedSoldier = true;
      assert(unit.type == 1);  // Soldier
      assert(unit.owner == 2); // Spanish
      break;
    }
  }
  assert(foundStationedSoldier);

  screenManager.pushScreen(std::move(colonyScreen));
  screenManager.applyPendingTransitions();

  // Render colony screen
  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screenManager.getCurrentScreen()->render(renderer);
  SDL_RenderPresent(renderer);

  // Save visual comparison artifact to temporary directory (Mode 0: Resource
  // Output tab)
  bool saved =
      saveSurfaceToPng(surface, getTestArtifactPath("colony_screen.png"));
  assert(saved);

  // Also render Mode 2: Building Tab (Construction, BUY, CHANGE buttons)
  rawScreen->setActiveViewMode(2);
  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screenManager.getCurrentScreen()->render(renderer);
  SDL_RenderPresent(renderer);
  saveSurfaceToPng(surface, getTestArtifactPath("colony_building_tab.png"));
  rawScreen->setActiveViewMode(0); // Restore to default

  // Verify non-black pixels exist
  SDL_LockSurface(surface);
  const uint32_t *pixels = static_cast<const uint32_t *>(surface->pixels);
  int nonBlackPixels = 0;
  for (int i = 0; i < 320 * 200; ++i) {
    if ((pixels[i] & 0x00FFFFFF) != 0) {
      nonBlackPixels++;
    }
  }
  SDL_UnlockSurface(surface);
  assert(nonBlackPixels > 10000);

  // Test unit selection and focus functionality across screen representations
  assert(rawScreen->getActiveUnitType() ==
         Viceroy::ColonyScreen::ActiveUnitType::Citizen);
  assert(rawScreen->getSelectedCitizenIndex() == 0);
  assert(rawScreen->getFocusTarget() ==
         Viceroy::ColonyScreen::FocusTarget::GrassCitizen);

  // 1. Click on worked mini-map North tile (0, -1) -> (248, 33)
  SDL_Event clickMiniMap{};
  clickMiniMap.type = SDL_MOUSEBUTTONDOWN;
  clickMiniMap.button.button = SDL_BUTTON_LEFT;
  clickMiniMap.button.x = 260;
  clickMiniMap.button.y = 45;
  assert(rawScreen->handleEvent(clickMiniMap) ==
         Viceroy::ScreenResult::Continue);
  assert(rawScreen->getActiveUnitType() ==
         Viceroy::ColonyScreen::ActiveUnitType::Citizen);
  assert(rawScreen->getSelectedCitizenIndex() == 0);
  assert(rawScreen->getFocusTarget() ==
         Viceroy::ColonyScreen::FocusTarget::MiniMapTile);

  // 2. Click on fortification gate sentry (x = 123 + 34 = 157, y = 106 + 5 =
  // 111)
  SDL_Event clickSentry{};
  clickSentry.type = SDL_MOUSEBUTTONDOWN;
  clickSentry.button.button = SDL_BUTTON_LEFT;
  clickSentry.button.x = 161;
  clickSentry.button.y = 119;
  assert(rawScreen->handleEvent(clickSentry) ==
         Viceroy::ScreenResult::Continue);
  assert(rawScreen->getActiveUnitType() ==
         Viceroy::ColonyScreen::ActiveUnitType::MilitaryUnit);
  assert(rawScreen->getSelectedMilitaryUnitIndex() == 0);
  assert(rawScreen->getFocusTarget() ==
         Viceroy::ColonyScreen::FocusTarget::SettlementSentry);
  assert(rawScreen->getActiveViewMode() == 1);

  // 4. Click on military unit in Tab 1 list (x = 212, y = 157)
  SDL_Event clickMilTab{};
  clickMilTab.type = SDL_MOUSEBUTTONDOWN;
  clickMilTab.button.button = SDL_BUTTON_LEFT;
  clickMilTab.button.x = 216;
  clickMilTab.button.y = 165;
  assert(rawScreen->handleEvent(clickMilTab) ==
         Viceroy::ScreenResult::Continue);
  assert(rawScreen->getActiveUnitType() ==
         Viceroy::ColonyScreen::ActiveUnitType::MilitaryUnit);
  assert(rawScreen->getSelectedMilitaryUnitIndex() == 0);
  assert(rawScreen->getFocusTarget() ==
         Viceroy::ColonyScreen::FocusTarget::MilitaryTabUnit);

  // 5. Click back on working colonist on grass (x = 2, y = 143)
  SDL_Event clickColonist{};
  clickColonist.type = SDL_MOUSEBUTTONDOWN;
  clickColonist.button.button = SDL_BUTTON_LEFT;
  clickColonist.button.x = 5;
  clickColonist.button.y = 150;
  assert(rawScreen->handleEvent(clickColonist) ==
         Viceroy::ScreenResult::Continue);
  assert(rawScreen->getActiveUnitType() ==
         Viceroy::ColonyScreen::ActiveUnitType::Citizen);
  assert(rawScreen->getSelectedCitizenIndex() == 0);
  assert(rawScreen->getFocusTarget() ==
         Viceroy::ColonyScreen::FocusTarget::GrassCitizen);

  // Test mouse clicks on Exit button and warehouse cargo bins
  SDL_Event clickExit{};
  clickExit.type = SDL_MOUSEBUTTONDOWN;
  clickExit.button.button = SDL_BUTTON_LEFT;
  clickExit.button.x = 312;
  clickExit.button.y = 192;
  assert(rawScreen->handleEvent(clickExit) == Viceroy::ScreenResult::PopScreen);

  SDL_Event clickBin{};
  clickBin.type = SDL_MOUSEBUTTONDOWN;
  clickBin.button.button = SDL_BUTTON_LEFT;
  clickBin.button.x = 42; // Bin 2 (Tobacco)
  clickBin.button.y = 192;
  assert(rawScreen->handleEvent(clickBin) == Viceroy::ScreenResult::Continue);
  assert(rawScreen->getSelectedCargoBin() == 2);

  // Verify scaled rendering at high resolution (1280x800, 4x scaling)
  SDL_Surface *surface4x =
      SDL_CreateRGBSurfaceWithFormat(0, 1280, 800, 32, SDL_PIXELFORMAT_RGBA32);
  assert(surface4x != nullptr);
  SDL_Renderer *renderer4x = SDL_CreateSoftwareRenderer(surface4x);
  assert(renderer4x != nullptr);

  Viceroy::AssetManager assetManager4x;
  assetManager4x.initialize(renderer4x, assetsDir);
  assetManager4x.setDefaultPalette(fontManager->getPalette());

  screenManager.setAssetManager(&assetManager4x);
  screenManager.setRenderer(renderer4x);
  screenManager.getCurrentScreen()->onEnter();

  SDL_SetRenderDrawColor(renderer4x, 0, 0, 0, 255);
  SDL_RenderClear(renderer4x);
  screenManager.getCurrentScreen()->render(renderer4x);
  SDL_RenderPresent(renderer4x);

  // Verify non-black pixels exist in warehouse stock text area (y = 194 * 4 =
  // 776)
  SDL_LockSurface(surface4x);
  const uint32_t *p4x = static_cast<const uint32_t *>(surface4x->pixels);
  int warehousePixels4x = 0;
  for (int y = 744; y < 800; ++y) {
    for (int x = 0; x < 1280; ++x) {
      if ((p4x[y * 1280 + x] & 0x00FFFFFF) != 0) {
        warehousePixels4x++;
      }
    }
  }
  SDL_UnlockSurface(surface4x);
  assert(warehousePixels4x > 500);

  SDL_DestroyRenderer(renderer4x);
  SDL_FreeSurface(surface4x);

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

TEST(test_inspect_colony_assets) {
  const std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
  if (result.gameState) {
    for (size_t i = 0; i < result.gameState->getColonies().size(); ++i) {
      const auto &col = result.gameState->getColonies()[i];
      std::cout << "Colony " << i << ": " << col.name << " at (" << (int)col.x
                << ", " << (int)col.y << ")\n";
      std::cout << "  Nation: " << (int)col.nation
                << ", Pop: " << (int)col.population << "\n";
      std::cout << "  Buildings: stockade=" << col.buildings.stockade
                << ", armory=" << col.buildings.armory
                << ", docks=" << col.buildings.docks
                << ", townHall=" << col.buildings.townHall
                << ", schoolhouse=" << col.buildings.schoolhouse
                << ", warehouse=" << col.buildings.warehouse
                << ", stables=" << col.buildings.stables
                << ", customHouse=" << col.buildings.customHouse
                << ", printingPress=" << col.buildings.printingPress
                << ", weaversHouse=" << col.buildings.weaversHouse
                << ", tobacconistsHouse=" << col.buildings.tobacconistsHouse
                << ", rumDistillersHouse=" << col.buildings.rumDistillersHouse
                << ", furTradersHouse=" << col.buildings.furTradersHouse
                << ", carpentersShop=" << col.buildings.carpentersShop
                << ", church=" << col.buildings.church
                << ", blacksmithsHouse=" << col.buildings.blacksmithsHouse
                << "\n";
      std::cout << "  Tiles: ";
      for (int t = 0; t < 8; ++t)
        std::cout << (int)col.tiles[t] << " ";
      std::cout << "\n";
      std::cout << "  Stock: ";
      for (int s = 0; s < 16; ++s)
        std::cout << col.stock[s] << " ";
      std::cout << "\n";

      if (std::string(col.name) == "Isabella") {
        // Check surrounding tiles
        std::cout << "  Surrounding tiles of Isabella:\n";
        for (int dy = -1; dy <= 1; ++dy) {
          for (int dx = -1; dx <= 1; ++dx) {
            std::cout << "    [" << dx << "," << dy << "]: ";
            for (int lay = 0; lay < 4; ++lay) {
              const auto tile =
                  result.gameState->getTile(lay, col.x + dx, col.y + dy);
              std::cout << "L" << lay << "=0x" << std::hex << (int)tile.full
                        << " ";
            }
            std::cout << std::dec << "\n";
          }
        }

        // Check units on or near Isabella
        std::cout << "  Units on Isabella tile (" << (int)col.x << ", "
                  << (int)col.y << "):\n";
        for (size_t u = 0; u < result.gameState->getUnits().size(); ++u) {
          const auto &unit = result.gameState->getUnits()[u];
          if (unit.x == col.x && unit.y == col.y) {
            std::cout << "    Unit " << u << ": type=" << (int)unit.type
                      << " owner=" << (int)unit.owner
                      << " order=" << (int)unit.order
                      << " moves=" << (int)unit.moves << "\n";
          }
        }
      }
    }
  }

  // Inspect sprite sheets and pictures
  Viceroy::AssetManager assetMgr;
  SDL_Surface *surf =
      SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
  SDL_Renderer *rend = SDL_CreateSoftwareRenderer(surf);
  assetMgr.initialize(rend, assetsDir);

  auto fontMgr = std::make_shared<Viceroy::FontManager>();
  fontMgr->setAssetsPath(assetsDir);
  fontMgr->loadDefaultPalette();
  if (fontMgr->getPalette()) {
    assetMgr.setDefaultPalette(fontMgr->getPalette());
  }

  auto pik = assetMgr.loadPicture("COLONY.PIK");
  if (pik && pik->texture) {
    std::cout << "COLONY.PIK: " << pik->width << "x" << pik->height << "\n";
    Colonize::MadsPack pack((assetsDir + "COLONY.PIK").c_str());
    Colonize::Picture pic(pack);
    std::cout << "Pixels at y=4, x=240..270:\n";
    for (int x = 240; x < 270; ++x) {
      std::cout << std::hex << (int)pic.getPixels()[4 * pic.getWidth() + x]
                << " ";
    }
    std::cout << std::dec << "\n";
    std::cout << "Pixels at y=10, x=216..233 (BUY):\n";
    for (int x = 216; x < 233; ++x) {
      std::cout << std::hex << (int)pic.getPixels()[10 * pic.getWidth() + x]
                << " ";
    }
    std::cout << std::dec << "\n";
  }
  auto bldSS = assetMgr.loadSpriteSheet("BUILDING.SS");
  if (bldSS && bldSS->data) {
    assert(bldSS->data->getSpriteCount() == 48);
    const auto &s37 = bldSS->data->getSprite(37);
    std::cout << "Sprite 37 size: " << s37.getWidth() << "x" << s37.getHeight()
              << "\n";
    for (int y = 0; y < s37.getHeight(); ++y) {
      for (int x = 0; x < s37.getWidth(); ++x) {
        uint8_t palIdx = s37.getPixels()[y * s37.getWidth() + x];
        if (palIdx == 12 || palIdx == 40 || palIdx == 41 || palIdx == 42) {
          std::cout << "  s37 pixel (" << x << ", " << y
                    << ") pal=" << (int)palIdx << "\n";
        }
      }
    }
  }

  auto iconsSS = assetMgr.loadSpriteSheet("ICONS.SS");
  if (iconsSS && iconsSS->data) {
    for (size_t s = 0; s < 4; ++s) {
      std::cout << "ICONS.SS Sprite " << s << ": "
                << iconsSS->data->getSprite(s).getWidth() << "x"
                << iconsSS->data->getSprite(s).getHeight() << "\n";
    }
    assert(iconsSS->data->getSpriteCount() >= 120);
    const auto &s100 = iconsSS->data->getSprite(100);
    assert(s100.getWidth() == 6 && s100.getHeight() == 16);
  }

  auto phys0SS = assetMgr.loadSpriteSheet("PHYS0.SS");
  if (phys0SS && phys0SS->data) {
    assert(phys0SS->data->getSpriteCount() >= 103);
  }

  SDL_DestroyRenderer(rend);
  SDL_FreeSurface(surf);
}

TEST(test_colony_model_yield_and_turn_production) {
  // 1. Verify tile index <-> offset mappings (authentic MicroProse table)
  assert(Viceroy::Colony::getTileIndexFromOffset(0, -1) == 0);  // North
  assert(Viceroy::Colony::getTileIndexFromOffset(1, 0) == 1);   // East
  assert(Viceroy::Colony::getTileIndexFromOffset(0, 1) == 2);   // South
  assert(Viceroy::Colony::getTileIndexFromOffset(-1, 0) == 3);  // West
  assert(Viceroy::Colony::getTileIndexFromOffset(-1, -1) == 4); // NorthWest
  assert(Viceroy::Colony::getTileIndexFromOffset(1, -1) == 5);  // NorthEast
  assert(Viceroy::Colony::getTileIndexFromOffset(1, 1) == 6);   // SouthEast
  assert(Viceroy::Colony::getTileIndexFromOffset(-1, 1) == 7);  // SouthWest
  assert(Viceroy::Colony::getTileIndexFromOffset(0, 0) == -1);

  int dx = 99, dy = 99;
  Viceroy::Colony::getOffsetFromTileIndex(0, dx, dy);
  assert(dx == 0 && dy == -1);
  Viceroy::Colony::getOffsetFromTileIndex(1, dx, dy);
  assert(dx == 1 && dy == 0);
  Viceroy::Colony::getOffsetFromTileIndex(6, dx, dy);
  assert(dx == 1 && dy == 1);

  // 2. Load game data and save game
  const std::string assetsDir = getTestAssetsPath();
  auto gameData = std::make_shared<Colonize::GameData>();
  bool dataLoaded = gameData->load(assetsDir);
  assert(dataLoaded);

  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
  assert(result.gameState != nullptr);
  result.gameState->setGameData(gameData.get());

  // 3. Test Isabella (colony 5)
  auto *isabellaData = result.gameState->getColony(5);
  assert(isabellaData != nullptr);
  assert(std::string(isabellaData->name) == "Isabella");

  Viceroy::Colony isabella(*isabellaData, *result.gameState, gameData.get());

  // Worked North tile (offset 0):
  // Free colonist working as Silver Miner on Mountain with Silver Deposit
  assert(isabella.isTileWorked(0));
  assert(isabella.getWorkerCitizenIndex(0) == 0);
  auto yieldN = isabella.calculateWorkedTileYield(0);
  assert(yieldN.count == 3);
  assert(yieldN.cargo == Colonize::CargoType::Silver);
  assert(yieldN.spriteIndex == 29);

  // Unworked tiles (offsets 1..7)
  for (int t = 1; t < 8; ++t) {
    assert(!isabella.isTileWorked(t));
    auto unworkedYield = isabella.calculateWorkedTileYield(t);
    assert(unworkedYield.count == 0);
  }

  // Center tile yield:
  // Food = 4, Furs = 3
  auto centerYields = isabella.calculateCenterTileYield();
  assert(centerYields.size() == 2);
  assert(centerYields[0].cargo == Colonize::CargoType::Food);
  assert(centerYields[0].count == 4);
  assert(centerYields[0].spriteIndex == 22);
  assert(centerYields[1].cargo == Colonize::CargoType::Furs);
  assert(centerYields[1].count == 3);
  assert(centerYields[1].spriteIndex == 26);

  // Turn production calculation for Isabella:
  // Food: 4 produced - 2 consumed (pop=1) = +2
  // Furs: +3
  // Silver: +3
  // All other cargos: 0
  auto deltas = isabella.calculateTurnProduction();
  assert(deltas[static_cast<int>(Colonize::CargoType::Food)] == 2);
  assert(deltas[static_cast<int>(Colonize::CargoType::Furs)] == 3);
  assert(deltas[static_cast<int>(Colonize::CargoType::Silver)] == 3);
  for (int c = 0; c < 16; ++c) {
    if (c != 0 && c != 4 && c != 7) {
      assert(deltas[c] == 0);
    }
  }

  // Apply turn production directly and check stock
  int16_t origFood = isabellaData->stock[0];
  int16_t origFurs = isabellaData->stock[4];
  int16_t origSilver = isabellaData->stock[7];

  isabella.applyTurnProduction();
  assert(isabellaData->stock[0] == origFood + 2);
  assert(isabellaData->stock[4] == origFurs + 3);
  assert(isabellaData->stock[7] == origSilver + 3);

  // Test gross food production and warehouse capacity
  assert(isabella.calculateGrossFoodProduction() == 4);
  assert(isabella.getWarehouseCapacity() == 100);
  isabellaData->buildings.warehouse = 1;
  assert(isabella.getWarehouseCapacity() == 200);
  isabellaData->buildings.warehouse = 2;
  assert(isabella.getWarehouseCapacity() == 300);
  isabellaData->buildings.warehouse = 3;
  assert(isabella.getWarehouseCapacity() == 300);
  isabellaData->buildings.warehouse = 0;

  // 4. Test Quebec (colony 0):
  auto *quebecData = result.gameState->getColony(0);
  assert(quebecData != nullptr);
  assert(std::string(quebecData->name) == "Quebec");
  Viceroy::Colony quebec(*quebecData, *result.gameState, gameData.get());

  // Tile 0: Hardy Pioneer working as Ore Miner on Hills (no road, L1=0x10 is
  // worked tile flag) -> 4 Ore
  auto qYield0 = quebec.calculateWorkedTileYield(0);
  assert(qYield0.cargo == Colonize::CargoType::Ore);
  assert(qYield0.count == 4);

  // Tile 3: Expert Lumberjack on Forest -> specialist doubles base!
  auto qYield3 = quebec.calculateWorkedTileYield(3);
  assert(qYield3.cargo == Colonize::CargoType::Lumber);
  assert(qYield3.count > 0);

  // Check Quebec turn production deltas: dynamic production of Ore, Lumber,
  // Furs, and 0 Silver
  auto qDeltas = quebec.calculateTurnProduction();
  assert(qDeltas[static_cast<int>(Colonize::CargoType::Ore)] ==
         8); // 4 worked tile (N) + 2 worked tile (SE) + 2 center tile
  assert(qDeltas[static_cast<int>(Colonize::CargoType::Lumber)] ==
         8); // (2 * 2) base * 2 for Expert Lumberjack on Boreal Forest (no
             // road, L1=0x10)
  assert(qDeltas[static_cast<int>(Colonize::CargoType::Furs)] ==
         4); // 3 (Boreal Forest base) + 1 (Discoverer difficulty)
  assert(qDeltas[static_cast<int>(Colonize::CargoType::Silver)] == 0);

  // 5. Test GameState advanceTurn updates colony stock
  int16_t preTurnSilver = isabellaData->stock[7];
  result.gameState->advanceTurn();
  assert(isabellaData->stock[7] == preTurnSilver + 3);
}

TEST(test_colony_dock_units_and_cargo) {
  const std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
  assert(result.gameState != nullptr);

  // 1. Test UnitData cargo item get/set
  Colonize::UnitData unitTest{};
  unitTest.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
  for (int s = 0; s < 6; ++s) {
    unitTest.setCargoItem(s, static_cast<uint8_t>((s * 3) & 0x0F));
  }
  for (int s = 0; s < 6; ++s) {
    assert(unitTest.getCargoItem(s) == ((s * 3) & 0x0F));
  }

  // 2. Select Isabella (Spanish, index 5)
  result.gameState->setPlayerControl(2, Colonize::PlayerControl::Human);
  const int isabellaIdx = 5;
  const auto &isabella = result.gameState->getColonies()[isabellaIdx];

  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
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

  auto gameData = std::make_shared<Colonize::GameData>();
  gameData->load(assetsDir);
  result.gameState->setGameData(gameData.get());

  Viceroy::LabelManager labelManager;
  labelManager.loadFromTextFile(gameData->getLabels());
  assert(labelManager.getMiscLabel(11) == "No Ships In Port");
  assert(labelManager.noShipsInPort() == "No Ships In Port");
  assert(labelManager.getMiscLabel(23) == "Loading");
  assert(labelManager.loading() == "Loading");

  // Initially, Isabella has 0 ships/wagons in port
  {
    auto screenEmpty = std::make_unique<Viceroy::ColonyScreen>(
        result.gameState.get(), isabellaIdx);
    screenEmpty->setRenderer(renderer);
    screenEmpty->setAssetManager(&assetManager);
    screenEmpty->setFontManager(fontManager);
    screenEmpty->setGameData(gameData);
    screenEmpty->setLabelManager(&labelManager);
    screenEmpty->onEnter();

    assert(screenEmpty->getLabel("MISC", 11) == "No Ships In Port");
    assert(screenEmpty->getLabel("MISC", 23) == "Loading");

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    screenEmpty->render(renderer);
    SDL_RenderPresent(renderer);

    bool savedEmpty = saveSurfaceToPng(
        surface, getTestArtifactPath("colony_empty_dock_test.png"));
    assert(savedEmpty);
  }

  // Add 6 dock units to Isabella: 1 WagonTrain, 5 Caravels
  // WagonTrain: 2 slots, slot 0 = 100 Food (type 0), slot 1 = 50 Tobacco (type
  // 2)
  Colonize::UnitData wagon{};
  wagon.x = isabella.x;
  wagon.y = isabella.y;
  wagon.type = static_cast<uint8_t>(Colonize::UnitType::WagonTrain);
  wagon.owner = isabella.nation;
  wagon.holdsOccupied = 2;
  wagon.setCargoItem(0, 0); // Food
  wagon.cargoHold[0] = 100; // 100 = colored icon
  wagon.setCargoItem(1, 2); // Tobacco
  wagon.cargoHold[1] = 50;  // 50 = grayed icon
  result.gameState->getUnits().push_back(wagon);

  for (int i = 0; i < 5; ++i) {
    Colonize::UnitData caravel{};
    caravel.x = isabella.x;
    caravel.y = isabella.y;
    caravel.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    caravel.owner = isabella.nation;
    caravel.holdsOccupied = 1;
    caravel.setCargoItem(0, 4); // Fur
    caravel.cargoHold[0] = 100;
    result.gameState->getUnits().push_back(caravel);
  }

  auto screenWithShips = std::make_unique<Viceroy::ColonyScreen>(
      result.gameState.get(), isabellaIdx);
  screenWithShips->setRenderer(renderer);
  screenWithShips->setAssetManager(&assetManager);
  screenWithShips->setFontManager(fontManager);
  screenWithShips->setGameData(gameData);
  screenWithShips->setLabelManager(&labelManager);
  screenWithShips->onEnter();

  // Render with Wagon selected (default index 0)
  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screenWithShips->render(renderer);
  SDL_RenderPresent(renderer);

  bool savedWithShips =
      saveSurfaceToPng(surface, getTestArtifactPath("colony_dock_test.png"));
  assert(savedWithShips);

  // Test click on 2nd dock ship (curShipX = 130 + 14 + 1 = 145, Caravel)
  SDL_Event clickShip2{};
  clickShip2.type = SDL_MOUSEBUTTONDOWN;
  clickShip2.button.button = SDL_BUTTON_LEFT;
  clickShip2.button.x = 150;
  clickShip2.button.y = 152;
  assert(screenWithShips->handleEvent(clickShip2) ==
         Viceroy::ScreenResult::Continue);
  assert(screenWithShips->getSelectedDockUnitIndex() == 1);

  // Test click on 1st mini boat (boatX = 124, boatY = 139) -> index 4
  SDL_Event clickMiniBoat{};
  clickMiniBoat.type = SDL_MOUSEBUTTONDOWN;
  clickMiniBoat.button.button = SDL_BUTTON_LEFT;
  clickMiniBoat.button.x = 125;
  clickMiniBoat.button.y = 140;
  assert(screenWithShips->handleEvent(clickMiniBoat) ==
         Viceroy::ScreenResult::Continue);
  assert(screenWithShips->getSelectedDockUnitIndex() == 4);

  // Test click on 2nd mini boat (boatX = 128, boatY = 139) -> index 5
  SDL_Event clickMiniBoat2{};
  clickMiniBoat2.type = SDL_MOUSEBUTTONDOWN;
  clickMiniBoat2.button.button = SDL_BUTTON_LEFT;
  clickMiniBoat2.button.x = 129;
  clickMiniBoat2.button.y = 140;
  assert(screenWithShips->handleEvent(clickMiniBoat2) ==
         Viceroy::ScreenResult::Continue);
  assert(screenWithShips->getSelectedDockUnitIndex() == 5);

  // Render again with mini boat selected
  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screenWithShips->render(renderer);
  SDL_RenderPresent(renderer);

  // Test Tab 1 Units Present with primary row and overflow row
  Colonize::UnitData mil1{};
  mil1.x = isabella.x;
  mil1.y = isabella.y;
  mil1.owner = isabella.nation;
  mil1.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
  mil1.order = 0; // '-'
  result.gameState->addUnit(mil1);

  Colonize::UnitData mil2{};
  mil2.x = isabella.x;
  mil2.y = isabella.y;
  mil2.owner = isabella.nation;
  mil2.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
  mil2.order = 1; // 'S'
  result.gameState->addUnit(mil2);

  Colonize::UnitData mil3{};
  mil3.x = isabella.x;
  mil3.y = isabella.y;
  mil3.owner = isabella.nation;
  mil3.type = static_cast<uint8_t>(Colonize::UnitType::Artillery);
  mil3.order = 0; // '-'
  result.gameState->addUnit(mil3);

  Colonize::UnitData mil4{};
  mil4.x = isabella.x;
  mil4.y = isabella.y;
  mil4.owner = isabella.nation;
  mil4.type = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
  mil4.order = 0; // '-'
  result.gameState->addUnit(mil4);

  Colonize::UnitData mil5{};
  mil5.x = isabella.x;
  mil5.y = isabella.y;
  mil5.owner = isabella.nation;
  mil5.type = static_cast<uint8_t>(Colonize::UnitType::Scout);
  mil5.order = 0;
  result.gameState->addUnit(mil5);

  Colonize::UnitData mil6{};
  mil6.x = isabella.x;
  mil6.y = isabella.y;
  mil6.owner = isabella.nation;
  mil6.type = static_cast<uint8_t>(Colonize::UnitType::Scout);
  mil6.order = 0;
  result.gameState->addUnit(mil6);

  Colonize::UnitData mil7{};
  mil7.x = isabella.x;
  mil7.y = isabella.y;
  mil7.owner = isabella.nation;
  mil7.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
  mil7.order = 0;
  result.gameState->addUnit(mil7);

  // Switch to Tab 1 (Units Present)
  screenWithShips->setActiveViewMode(1);
  screenWithShips->setActiveUnitType(
      Viceroy::ColonyScreen::ActiveUnitType::MilitaryUnit);
  screenWithShips->setSelectedMilitaryUnitIndex(0);
  screenWithShips->setFocusTarget(
      Viceroy::ColonyScreen::FocusTarget::MilitaryTabUnit);

  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screenWithShips->render(renderer);
  SDL_RenderPresent(renderer);

  bool savedMilTab =
      saveSurfaceToPng(surface, getTestArtifactPath("colony_military_tab.png"));
  assert(savedMilTab);

  // Test clicking primary row unit 1 (soldier at x = 231)
  SDL_Event clickMil1{};
  clickMil1.type = SDL_MOUSEBUTTONDOWN;
  clickMil1.button.button = SDL_BUTTON_LEFT;
  clickMil1.button.x = 235;
  clickMil1.button.y = 165;
  assert(screenWithShips->handleEvent(clickMil1) ==
         Viceroy::ScreenResult::Continue);
  assert(screenWithShips->getActiveUnitType() ==
         Viceroy::ColonyScreen::ActiveUnitType::MilitaryUnit);
  assert(screenWithShips->getSelectedMilitaryUnitIndex() == 1);
  assert(screenWithShips->getFocusTarget() ==
         Viceroy::ColonyScreen::FocusTarget::MilitaryTabUnit);

  // Test clicking primary row unit 3 (artillery at x = 269)
  SDL_Event clickMil3{};
  clickMil3.type = SDL_MOUSEBUTTONDOWN;
  clickMil3.button.button = SDL_BUTTON_LEFT;
  clickMil3.button.x = 275;
  clickMil3.button.y = 165;
  assert(screenWithShips->handleEvent(clickMil3) ==
         Viceroy::ScreenResult::Continue);
  assert(screenWithShips->getSelectedMilitaryUnitIndex() == 3);

  // Test clicking overflow row unit 5 (mini scout at x = 212, y = 150)
  SDL_Event clickMil5{};
  clickMil5.type = SDL_MOUSEBUTTONDOWN;
  clickMil5.button.button = SDL_BUTTON_LEFT;
  clickMil5.button.x = 213;
  clickMil5.button.y = 153;
  assert(screenWithShips->handleEvent(clickMil5) ==
         Viceroy::ScreenResult::Continue);
  assert(screenWithShips->getSelectedMilitaryUnitIndex() == 5);
  assert(screenWithShips->getFocusTarget() ==
         Viceroy::ColonyScreen::FocusTarget::MilitaryTabUnit);

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

TEST(test_recife_colony_screen) {
  const std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY04.SAV"));
  assert(result.gameState != nullptr);

  int recifeIdx = -1;
  for (size_t i = 0; i < result.gameState->getColonies().size(); ++i) {
    if (std::string(result.gameState->getColonies()[i].name) == "Recife") {
      recifeIdx = static_cast<int>(i);
      break;
    }
  }
  assert(recifeIdx >= 0);
  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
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

  auto gameData = std::make_shared<Colonize::GameData>();
  gameData->load(assetsDir);
  result.gameState->setGameData(gameData.get());

  auto &recife = result.gameState->getColonies()[recifeIdx];
  assert(recife.x == 48 && recife.y == 9);
  // Verify authentic road detection around Recife in COLONY04.SAV:
  // Tiles (47, 8), (47, 9), and (47, 10) have Layer 1 bit 0x10 (colony radius),
  // NOT road bit 0x08
  assert(!Viceroy::RoadRenderer::isRoadAt(*result.gameState, 47, 8));
  assert(!Viceroy::RoadRenderer::isRoadAt(*result.gameState, 47, 9));
  assert(!Viceroy::RoadRenderer::isRoadAt(*result.gameState, 47, 10));
  // Tiles (46, 8) and (46, 9) have actual roads (Layer 1 bit 0x08)
  assert(Viceroy::RoadRenderer::isRoadAt(*result.gameState, 46, 8));
  assert(Viceroy::RoadRenderer::isRoadAt(*result.gameState, 46, 9));

  Viceroy::Colony recifeColony(recife, *result.gameState, gameData.get());
  // Authentic DOS tile yields for Recife
  auto nwYield = recifeColony.calculateWorkedTileYield(
      4); // Tile 4: (-1, -1) NW Cotton Planter
  assert(nwYield.count == 4 && nwYield.cargo == Colonize::CargoType::Cotton);

  auto swYield =
      recifeColony.calculateWorkedTileYield(7); // Tile 7: (-1, 1) SW Lumberjack
  auto nYield =
      recifeColony.calculateWorkedTileYield(0); // Tile 0: (0, -1) N Fisherman
  auto seYield =
      recifeColony.calculateWorkedTileYield(6); // Tile 6: (1, 1) SE Fisherman
  auto deltas = recifeColony.calculateTurnProduction();

  assert(nwYield.count == 4 && nwYield.cargo == Colonize::CargoType::Cotton);
  assert(swYield.count == 4 && swYield.cargo == Colonize::CargoType::Lumber);
  assert(nYield.count == 4 && nYield.cargo == Colonize::CargoType::Food);
  assert(seYield.count == 5 && seYield.cargo == Colonize::CargoType::Food);

  assert(recifeColony.calculateGrossFoodProduction() == 11);
  assert(recifeColony.calculateGrossFishProduction() == 9);
  assert(deltas[static_cast<int>(Colonize::CargoType::Food)] == 1);
  assert(deltas[static_cast<int>(Colonize::CargoType::Cotton)] == 4);
  assert(deltas[static_cast<int>(Colonize::CargoType::Lumber)] == 4);
  assert(deltas[static_cast<int>(Colonize::CargoType::Ore)] == 4);
  assert(recifeColony.calculateHammerProduction() == 3);

  Viceroy::ScreenManager screenManager;
  screenManager.setRenderer(renderer);
  screenManager.setAssetManager(&assetManager);
  screenManager.setFontManager(fontManager);
  screenManager.setGameData(gameData);
  screenManager.setPalette(fontManager->getPalette());

  result.gameState->setGameData(gameData.get());
  auto colonyScreen = std::make_unique<Viceroy::ColonyScreen>(
      result.gameState.get(), recifeIdx);
  colonyScreen->setGameData(gameData);
  auto dockUnits = colonyScreen->getColonyDockUnitIndices(recife);
  assert(!dockUnits.empty());
  int privIdx = dockUnits[0];
  const auto &privUnit = result.gameState->getUnits()[privIdx];
  assert(privUnit.type == static_cast<uint8_t>(Colonize::UnitType::Privateer));
  assert(privUnit.holdsOccupied == 0);
  assert(privUnit.getActiveCommodityHoldCount() == 0);
  assert(privUnit.getActiveCargoAmount(0) == 0);
  assert(privUnit.getActiveCargoAmount(1) == 0);

  screenManager.pushScreen(std::move(colonyScreen));
  screenManager.applyPendingTransitions();

  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screenManager.getCurrentScreen()->render(renderer);
  SDL_RenderPresent(renderer);

  std::string artifactPath = "/Users/maxime/.gemini/antigravity-ide/brain/"
                             "eb32ed38-436d-4faf-86ea-57f46c06dd7a/"
                             ".tempmediaStorage/recife_screen.png";
  saveSurfaceToPng(surface, artifactPath);
  saveSurfaceToPng(
      surface,
      "/Users/maxime/.gemini/antigravity/brain/"
      "7900b626-ff11-46af-a8e9-7142027e8201/recife_screen_free_colonist.png");

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

TEST(test_recife_master_carpenter_and_food_deficit) {
  const std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY04.SAV"));
  assert(result.gameState != nullptr);

  int recifeIdx = -1;
  for (size_t i = 0; i < result.gameState->getColonies().size(); ++i) {
    if (std::string(result.gameState->getColonies()[i].name) == "Recife") {
      recifeIdx = static_cast<int>(i);
      break;
    }
  }
  assert(recifeIdx >= 0);
  auto &recife = result.gameState->getColonies()[recifeIdx];

  // Move Master Carpenter from Tile 0 (North Fisherman) to Carpenter's Shop
  int citizenN = recife.tiles[0];
  assert(citizenN >= 0);
  assert(recife.profession[citizenN] == 13); // Master Carpenter!
  recife.tiles[0] = -1;
  recife.occupation[citizenN] = 13; // Carpenter

  auto gameData = std::make_shared<Colonize::GameData>();
  gameData->load(assetsDir);
  result.gameState->setGameData(gameData.get());

  Viceroy::Colony recifeColony(recife, *result.gameState, gameData.get());
  assert(recifeColony.calculateHammerProduction() == 9);
  assert(recifeColony.calculateGrossFoodProduction() == 7);
  assert(recifeColony.calculateGrossFishProduction() == 5);

  int requiredFood = static_cast<int>(recife.population) * 2;
  int missingFood = requiredFood - recifeColony.calculateGrossFoodProduction();
  assert(missingFood == 3);

  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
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

  Viceroy::ScreenManager screenManager;
  screenManager.setRenderer(renderer);
  screenManager.setAssetManager(&assetManager);
  screenManager.setFontManager(fontManager);
  screenManager.setGameData(gameData);
  screenManager.setPalette(fontManager->getPalette());

  auto colonyScreen = std::make_unique<Viceroy::ColonyScreen>(
      result.gameState.get(), recifeIdx);
  screenManager.pushScreen(std::move(colonyScreen));
  screenManager.applyPendingTransitions();

  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screenManager.getCurrentScreen()->render(renderer);
  SDL_RenderPresent(renderer);

  saveSurfaceToPng(surface, "scratch/recife_master_carpenter.png");
  saveSurfaceToPng(surface, "/Users/maxime/.gemini/antigravity/brain/"
                            "7900b626-ff11-46af-a8e9-7142027e8201/"
                            "recife_screen_master_carpenter.png");

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

TEST(test_bahia_fort_and_always_show_numbers_mode) {
  const std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY04.SAV"));
  assert(result.gameState != nullptr);

  // Verify Bahia is a Fort (stockade == 3 -> Sprite 1)
  const Colonize::ColonyData *bahia = nullptr;
  const Colonize::ColonyData *isabella = nullptr;
  for (const auto &col : result.gameState->getColonies()) {
    if (std::string(col.name) == "Bahia")
      bahia = &col;
    if (std::string(col.name) == "Isabella")
      isabella = &col;
  }
  assert(bahia != nullptr);
  assert(bahia->buildings.stockade == 3);
  assert(Viceroy::EntityRenderer::getColonySpriteIndex(
             bahia->buildings.stockade) == 1); // Fort (Sprite 1)

  assert(isabella != nullptr);
  assert(isabella->buildings.stockade == 7);
  assert(Viceroy::EntityRenderer::getColonySpriteIndex(
             isabella->buildings.stockade) == 2); // Fortress (Sprite 2)

  // Test 'N' key toggles isAlwaysShowingNumbers in ColonyScreen
  Viceroy::ColonyScreen colonyScreen(result.gameState.get(), 0);
  assert(!colonyScreen.isAlwaysShowingNumbers());

  SDL_Event nEvent{};
  nEvent.type = SDL_KEYDOWN;
  nEvent.key.keysym.sym = SDLK_n;
  colonyScreen.handleEvent(nEvent);
  assert(colonyScreen.isAlwaysShowingNumbers());

  colonyScreen.handleEvent(nEvent);
  assert(!colonyScreen.isAlwaysShowingNumbers());

  // Test Town Hall bell production when colonist is assigned to Town Hall
  int recifeIdx = -1;
  for (size_t i = 0; i < result.gameState->getColonies().size(); ++i) {
    if (std::string(result.gameState->getColonies()[i].name) == "Recife") {
      recifeIdx = static_cast<int>(i);
      break;
    }
  }
  assert(recifeIdx >= 0);

  auto gameData = std::make_shared<Colonize::GameData>();
  gameData->load(assetsDir);
  result.gameState->setGameData(gameData.get());

  auto &recife = result.gameState->getColonies()[recifeIdx];
  // Assign citizen 0 to Town Hall (occupation 17 = ElderStatesman / politician)
  recife.occupation[0] = 17;
  Viceroy::Colony colModel(recife, *result.gameState, gameData.get());
  int producedBells = colModel.calculateBellProduction();
  assert(producedBells >= 4); // 1 base + 3 statesman

  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
  auto fontManager = std::make_shared<Viceroy::FontManager>();
  fontManager->setAssetsPath(assetsDir);
  fontManager->loadDefaultPalette();
  fontManager->loadStandardFonts();
  Viceroy::AssetManager assetManager;
  assetManager.initialize(renderer, assetsDir);
  assetManager.setDefaultPalette(fontManager->getPalette());

  Viceroy::ScreenManager screenManager;
  screenManager.setRenderer(renderer);
  screenManager.setAssetManager(&assetManager);
  screenManager.setFontManager(fontManager);
  screenManager.setGameData(gameData);
  screenManager.setPalette(fontManager->getPalette());

  auto thScreen = std::make_unique<Viceroy::ColonyScreen>(
      result.gameState.get(), recifeIdx);
  auto recifeLayout = thScreen->getColonyBuildingLayout(recifeIdx, recife);
  screenManager.pushScreen(std::move(thScreen));
  screenManager.applyPendingTransitions();

  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screenManager.getCurrentScreen()->render(renderer);
  SDL_RenderPresent(renderer);
  saveSurfaceToPng(
      surface,
      "/Users/maxime/.gemini/antigravity/brain/"
      "7900b626-ff11-46af-a8e9-7142027e8201/recife_screen_town_hall_bells.png");

  auto getPixelColor = [surface](int x, int y) {
    const uint32_t *pixels = static_cast<const uint32_t *>(surface->pixels);
    uint32_t pixel = pixels[y * (surface->pitch / sizeof(uint32_t)) + x];
    SDL_Color c;
    SDL_GetRGBA(pixel, surface->format, &c.r, &c.g, &c.b, &c.a);
    return c;
  };

  // When number mode is OFF:
  // Distinguishable quantities (Carpenter's 1 hammer, Town Hall's 4 bells) have
  // NO black badge
  const int carpBadgeX = recifeLayout.carpentersShop.x + 1;
  const int carpBadgeY = recifeLayout.carpentersShop.y + 3;
  const int thBadgeX = recifeLayout.townHall.x + 4;
  const int thBadgeY = recifeLayout.townHall.y + 3;
  SDL_Color cOffCarpenter = getPixelColor(carpBadgeX, carpBadgeY);
  assert(cOffCarpenter.r != 0 || cOffCarpenter.g != 0 || cOffCarpenter.b != 0);
  SDL_Color cOffTownHall = getPixelColor(thBadgeX, thBadgeY);
  assert(cOffTownHall.r != 0 || cOffTownHall.g != 0 || cOffTownHall.b != 0);

  // Toggle 'N' on and render to recife_screen_always_numbers.png
  screenManager.getCurrentScreen()->handleEvent(nEvent);
  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screenManager.getCurrentScreen()->render(renderer);
  SDL_RenderPresent(renderer);
  saveSurfaceToPng(
      surface,
      "/Users/maxime/.gemini/antigravity/brain/"
      "7900b626-ff11-46af-a8e9-7142027e8201/recife_screen_always_numbers.png");

  // When number mode is ON:
  // Uncompacted quantity (Carpenter's 1 hammer) now DOES have black badge
  SDL_Color cOnCarpenter = getPixelColor(carpBadgeX, carpBadgeY);
  assert(cOnCarpenter.r == 0 && cOnCarpenter.g == 0 && cOnCarpenter.b == 0);
  // Compacted quantity still has black badge
  SDL_Color cOnTownHall = getPixelColor(thBadgeX, thBadgeY);
  assert(cOnTownHall.r == 0 && cOnTownHall.g == 0 && cOnTownHall.b == 0);

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

TEST(test_colony_screen_unit_bounding_box) {
  // 1. Narrow military unit with 2px shadow and order badge (authentic DOS
  // 18x18 cell)
  SDL_Rect badgeNarrow{222, 165, 7, 9};
  SDL_Rect rectNarrow = Viceroy::ColonyScreen::calculateUnitBoundingBox(
      215, 158, 8, 16, true, 2, &badgeNarrow, 1, 1);
  assert(rectNarrow.x == 212);
  assert(rectNarrow.y == 157);
  assert(rectNarrow.w == 18);
  assert(rectNarrow.h == 18);

  // 2. Settlement sentry with 2px shadow and no order badge (cleanly bounds
  // sprite and shadow)
  SDL_Rect rectSentry = Viceroy::ColonyScreen::calculateUnitBoundingBox(
      157, 110, 8, 16, true, 2, nullptr, 1, 1);
  assert(rectSentry.x == 154);
  assert(rectSentry.y == 109);
  assert(rectSentry.w == 12);
  assert(rectSentry.h == 18);

  // 3. Wide military unit with 2px shadow and order badge
  SDL_Rect badgeWide{278, 158, 7, 9};
  SDL_Rect rectWide = Viceroy::ColonyScreen::calculateUnitBoundingBox(
      271, 158, 14, 16, true, 2, &badgeWide, 0, 1);
  assert(rectWide.x == 269);
  assert(rectWide.y == 157);
  assert(rectWide.w == 16);
  assert(rectWide.h == 18);

  // 4. Unit without shadow or badge
  SDL_Rect rectPlain = Viceroy::ColonyScreen::calculateUnitBoundingBox(
      10, 20, 8, 16, false, 0, nullptr, 1, 1);
  assert(rectPlain.x == 9);
  assert(rectPlain.y == 19);
  assert(rectPlain.w == 10);
  assert(rectPlain.h == 18);

  // 5. Warehouse selected stock bin rectangle (authentic DOS 20x21 cell at
  // y=179)
  SDL_Rect bin0Rect = Viceroy::ColonyScreen::getStockBinRect(0);
  assert(bin0Rect.x == 0);
  assert(bin0Rect.y == 179);
  assert(bin0Rect.w == 20);
  assert(bin0Rect.h == 21);

  SDL_Rect bin1Rect = Viceroy::ColonyScreen::getStockBinRect(1);
  assert(bin1Rect.x == 19);
  assert(bin1Rect.y == 179);
  assert(bin1Rect.w == 20);
  assert(bin1Rect.h == 21);
}

TEST(test_fog_of_war_sprite_and_edge_blending) {
  // 1. Verify sprite index constants (1-indexed 149 is 0-indexed 148)
  assert(Colonize::PhysMisc::FogOfWar == 148);
  assert(Colonize::PhysMisc::PlowedField == 149);

  std::string assetsDir = getTestAssetsPath();
  auto res = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
  assert(res.gameState != nullptr);

  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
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

  auto phys = assetManager.loadSpriteSheet("PHYS0.SS");
  assert(phys != nullptr);
  assert(phys->getSprite(Colonize::PhysMisc::FogOfWar) != nullptr);

  auto terrain = assetManager.loadSpriteSheet("TERRAIN.SS");
  assert(terrain != nullptr);

  // 2. Test TerrainBlender getBlendTexture
  Viceroy::TerrainBlender blender;
  for (int dir = 0; dir < 4; ++dir) {
    int maskSprite = Colonize::PhysSpecial::BlendNorth + dir;
    SDL_Texture *tex = blender.getBlendTexture(
        renderer, assetManager, 10 /* Ocean */, maskSprite, phys->data.get(),
        terrain->data.get());
    assert(tex != nullptr);
  }

  // 3. Render viewport with FoW active
  Viceroy::MapViewportWidget viewport;
  viewport.setAssetsPath(assetsDir);
  viewport.bindGameState(*res.gameState);
  viewport.initialize();
  viewport.centerOnTile(16, 34);
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
  viewport.render(renderer, assetManager, fontManager.get());
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
  SDL_RenderPresent(renderer);

  // Verify non-zero pixels rendered
  SDL_LockSurface(surface);
  const uint32_t *pixels = static_cast<const uint32_t *>(surface->pixels);
  int nonZero = 0;
  for (int i = 0; i < 320 * 200; ++i) {
    if (pixels[i] != 0)
      nonZero++;
  }
  SDL_UnlockSurface(surface);
  assert(nonZero > 10000);

  blender.clearCache();
  viewport.clearTextureCaches();
  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

TEST(test_render_load_and_message_boxes_to_png) {
  std::string assetsDir = getTestAssetsPath();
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

  // 1. Render LoadGameScreen
  {
    auto loadScreen = std::make_unique<Viceroy::LoadGameScreen>();
    loadScreen->setRenderer(renderer);
    loadScreen->setDialogManager(&dialogManager);
    loadScreen->setDialogRenderer(&dialogRenderer);
    loadScreen->setLabelManager(&labelManager);
    loadScreen->setAssetManager(&assetManager);
    loadScreen->setSoundManager(&soundManager);
    loadScreen->setGameData(gameData);
    loadScreen->setFontManager(fontManager);
    loadScreen->setPalette(fontManager->getPalette());
    loadScreen->setAssetsPath(assetsDir);
    loadScreen->onEnter();

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    loadScreen->render(renderer);
    SDL_RenderPresent(renderer);
    saveSurfaceToPng(surface, "/Users/maxime/.gemini/antigravity-ide/brain/"
                              "eb32ed38-436d-4faf-86ea-57f46c06dd7a/scratch/"
                              "test_loadgame_screen.png");
  }

  // 2. Render GameScreen with rumor dialog
  {
    auto res = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
    assert(res.gameState != nullptr);
    auto gameScreen =
        std::make_unique<Viceroy::GameScreen>(std::move(res.gameState));
    gameScreen->setRenderer(renderer);
    gameScreen->setDialogManager(&dialogManager);
    gameScreen->setDialogRenderer(&dialogRenderer);
    gameScreen->setLabelManager(&labelManager);
    gameScreen->setAssetManager(&assetManager);
    gameScreen->setSoundManager(&soundManager);
    gameScreen->setGameData(gameData);
    gameScreen->setFontManager(fontManager);
    gameScreen->setPalette(fontManager->getPalette());
    gameScreen->setAssetsPath(assetsDir);
    gameScreen->onEnter();

    auto dialog = dialogManager.createDialog("LOSTCITY1");
    assert(dialog != nullptr);
    dialog->setPortraitAsset("MSS3.SS");

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    gameScreen->render(renderer);
    dialogRenderer.renderDialog(*dialog, true);
    SDL_RenderPresent(renderer);
    saveSurfaceToPng(
        surface,
        "/Users/maxime/.gemini/antigravity-ide/brain/"
        "eb32ed38-436d-4faf-86ea-57f46c06dd7a/scratch/test_rumor_screen.png");
  }

  // 3. Render GameScreen with Tile Unit Selection dialog
  {
    auto res = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
    assert(res.gameState != nullptr);
    auto gameScreen =
        std::make_unique<Viceroy::GameScreen>(std::move(res.gameState));
    gameScreen->setRenderer(renderer);
    gameScreen->setDialogManager(&dialogManager);
    gameScreen->setDialogRenderer(&dialogRenderer);
    gameScreen->setLabelManager(&labelManager);
    gameScreen->setAssetManager(&assetManager);
    gameScreen->setSoundManager(&soundManager);
    gameScreen->setGameData(gameData);
    gameScreen->setFontManager(fontManager);
    gameScreen->setPalette(fontManager->getPalette());
    gameScreen->setAssetsPath(assetsDir);
    gameScreen->onEnter();

    // Prepare units: Caravel, Sentry Soldier aboard, and Dragoons
    std::vector<int> unitIndices;
    int activeIdx = gameScreen->getGameState()->getActiveUnitIndex();
    if (activeIdx >= 0) {
      unitIndices.push_back(activeIdx);
    }
    // Add additional units for demonstration
    Colonize::UnitData uSoldier{};
    uSoldier.owner = 2;      // Spain
    uSoldier.type = 1;       // Soldier
    uSoldier.profession = 8; // Fisherman
    uSoldier.order = Viceroy::UnitActionSystem::kOrderSentry;
    int sIdx = gameScreen->getGameState()->addUnit(uSoldier);
    unitIndices.push_back(sIdx);

    Colonize::UnitData uDragoon{};
    uDragoon.owner = 2;       // Spain
    uDragoon.type = 4;        // Dragoons
    uDragoon.profession = 21; // Soldier
    uDragoon.order = Viceroy::UnitActionSystem::kOrderFortify;
    int dIdx = gameScreen->getGameState()->addUnit(uDragoon);
    unitIndices.push_back(dIdx);

    auto dialog = Viceroy::createTileUnitSelectionDialog(
        dialogManager, *gameScreen->getGameState(), gameData.get(), unitIndices,
        activeIdx, fontManager->getNormalFont());
    assert(dialog != nullptr);

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    gameScreen->render(renderer);
    dialogRenderer.renderDialog(*dialog, true);
    SDL_RenderPresent(renderer);
    saveSurfaceToPng(surface, "/Users/maxime/.gemini/antigravity-ide/brain/"
                              "eb32ed38-436d-4faf-86ea-57f46c06dd7a/scratch/"
                              "test_unit_selection_dialog.png");
  }

  // 4. Render GameScreen with WoodcutScreen overlay
  {
    auto res = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
    assert(res.status == Viceroy::LoadSaveGameStatus::Success);
    auto gameScreen =
        std::make_unique<Viceroy::GameScreen>(std::move(res.gameState));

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

    screenManager.pushScreen(std::move(gameScreen));
    screenManager.pushScreen(std::make_unique<Viceroy::WoodcutScreen>(
        Viceroy::WoodcutEvent::MeetingFellowEuropeans));
    screenManager.applyPendingTransitions();

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    screenManager.render(renderer);
    saveSurfaceToPng(
        surface,
        "/Users/maxime/.gemini/antigravity-ide/brain/"
        "eb32ed38-436d-4faf-86ea-57f46c06dd7a/scratch/test_woodcut_screen.png");
    saveSurfaceToPng(surface, "scratch/test_woodcut_screen.png");
  }

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

TEST(test_tile_unit_selection_dialog) {
  const std::string assetsDir = getTestAssetsPath();
  auto gameData = std::make_shared<Colonize::GameData>();
  gameData->load(assetsDir);

  // 1. Verify formatTileUnitName
  // Spanish Dragoons (Soldier)
  Colonize::UnitData u1{};
  u1.owner = 2;       // Spanish
  u1.type = 4;        // Dragoons
  u1.profession = 21; // Soldier
  assert(Viceroy::formatTileUnitName(u1, gameData.get()) ==
         "Spanish Dragoons (Soldier)");

  // Spanish Soldier (Fisherman)
  Colonize::UnitData u2{};
  u2.owner = 2;      // Spanish
  u2.type = 1;       // Soldier
  u2.profession = 8; // Fisherman
  assert(Viceroy::formatTileUnitName(u2, gameData.get()) ==
         "Spanish Soldier (Fisherman)");

  // Spanish Caravel (naval, no profession)
  Colonize::UnitData u3{};
  u3.owner = 2; // Spanish
  u3.type = 13; // Caravel
  u3.profession = 0;
  assert(Viceroy::formatTileUnitName(u3, gameData.get()) == "Spanish Caravel");

  // English Merchantman
  Colonize::UnitData u4{};
  u4.owner = 0; // English
  u4.type = 14; // Merchantman
  assert(Viceroy::formatTileUnitName(u4, gameData.get()) ==
         "English Merchantman");

  // Dutch Colonist (Farmer)
  Colonize::UnitData u5{};
  u5.owner = 3;      // Dutch
  u5.type = 0;       // Colonist
  u5.profession = 0; // Farmer
  assert(Viceroy::formatTileUnitName(u5, gameData.get()) ==
         "Dutch Colonist (Farmer)");

  // 2. Verify getPlayerUnitsAtTile and sortUnitsForTileSelection
  Viceroy::GameState state;
  state.setPlayerControl(2, Colonize::PlayerControl::Human);

  // u3: Spanish Caravel at (15, 20)
  u3.x = 15;
  u3.y = 20;
  int shipIdx = state.addUnit(u3);

  // u2: Spanish Soldier (Fisherman) at (15, 20) in sentry aboard Caravel
  u2.x = 15;
  u2.y = 20;
  u2.order = Viceroy::UnitActionSystem::kOrderSentry;
  int soldierIdx = state.addUnit(u2);
  Viceroy::MovementSystem::boardUnitOntoShip(state, *gameData, soldierIdx,
                                             shipIdx);

  // u1: Spanish Dragoon (Soldier) at (15, 20)
  u1.x = 15;
  u1.y = 20;
  int dragoonIdx = state.addUnit(u1);

  auto unitsAtTile = Viceroy::getPlayerUnitsAtTile(state, 2, 15, 20);
  assert(unitsAtTile.size() == 3);

  // Sorting: Ship first, carried soldier next, dragoon last
  auto sorted =
      Viceroy::sortUnitsForTileSelection(state, gameData.get(), unitsAtTile);
  assert(sorted.size() == 3);
  assert(sorted[0] == shipIdx);
  assert(sorted[1] == soldierIdx);
  assert(sorted[2] == dragoonIdx);

  // 3. Verify createTileUnitSelectionDialog
  Viceroy::DialogManager dialogManager;
  dialogManager.loadFromTextFile(gameData->getGameText());

  state.setActiveUnitIndex(shipIdx);
  auto dialog = Viceroy::createTileUnitSelectionDialog(
      dialogManager, state, gameData.get(), unitsAtTile, shipIdx);
  assert(dialog != nullptr);
  assert(dialog->getOptions().size() == 3);
  assert(dialog->getOptions()[0].text == "Spanish Caravel");
  assert(dialog->getOptions()[0].unitIcon.has_value());
  assert(dialog->getOptions()[0].isActiveUnit == true); // Active unit!
  assert(dialog->getOptions()[1].text == "Spanish Soldier (Fisherman)");
  assert(dialog->getOptions()[1].unitIcon.has_value());
  assert(dialog->getOptions()[1].isActiveUnit == false);
  assert(dialog->getOptions()[2].text == "Spanish Dragoons (Soldier)");
  assert(dialog->getOptions()[2].unitIcon.has_value());
  assert(dialog->getOptions()[2].isActiveUnit == false);

  // 4. Verify clicking a unit with an active order clears order and keeps
  // dialog open, while clicking a unit without active order activates it and
  // allows dialog to close.
  dialog->setOptionActivatedCallback(
      [&state, sorted](Viceroy::Dialog &dlg, int selectedOption) {
        if (selectedOption >= 0 &&
            selectedOption < static_cast<int>(sorted.size())) {
          const int chosenUnit = sorted[selectedOption];
          auto *u = state.getUnit(chosenUnit);
          if (u && u->order != Viceroy::UnitActionSystem::kOrderNone) {
            u->order = Viceroy::UnitActionSystem::kOrderNone;
            u->turnsWorked = 0;
            if (selectedOption < static_cast<int>(dlg.getOptions().size())) {
              if (dlg.getOptions()[selectedOption].unitIcon.has_value()) {
                dlg.getOptions()[selectedOption].unitIcon->order =
                    Viceroy::UnitActionSystem::kOrderNone;
              }
            }
            dlg.keepOpen();
            return;
          }

          state.setActiveUnitIndex(chosenUnit);
        }
      });

  // Option 1: Soldier on Sentry
  assert(state.getUnit(soldierIdx)->order ==
         Viceroy::UnitActionSystem::kOrderSentry);
  dialog->activateOption(1);
  // Order should be cleared and dialog kept open
  assert(state.getUnit(soldierIdx)->order ==
         Viceroy::UnitActionSystem::kOrderNone);
  assert(dialog->getOptions()[1].unitIcon->order ==
         Viceroy::UnitActionSystem::kOrderNone);
  assert(dialog->shouldKeepOpen() == true);
  assert(state.getActiveUnitIndex() == shipIdx); // active unit was not changed!

  // Option 1 again: now that order is None, clicking activates the unit and
  // allows dialog to close
  dialog->activateOption(1);
  assert(dialog->shouldKeepOpen() == false);
  assert(state.getActiveUnitIndex() == soldierIdx); // now Soldier is active!

  // Option 0: Ship (which has order None), clicking activates the ship and
  // allows dialog to close
  dialog->activateOption(0);
  assert(dialog->shouldKeepOpen() == false);
  assert(state.getActiveUnitIndex() == shipIdx);

  // 5. Verify land stack with mixed orders pushes ordered units to the end
  {
    Viceroy::GameState landState;
    landState.setPlayerControl(2, Colonize::PlayerControl::Human);

    auto makeLandUnit = [](uint8_t type, uint8_t prof, uint8_t order) {
      Colonize::UnitData u{};
      u.owner = 2;
      u.x = 22;
      u.y = 30;
      u.type = type;
      u.profession = prof;
      u.order = order;
      return u;
    };

    int pioneerPlow = landState.addUnit(
        makeLandUnit(2, 20, Viceroy::UnitActionSystem::kOrderClearPlow));
    int soldierFort = landState.addUnit(
        makeLandUnit(1, 21, Viceroy::UnitActionSystem::kOrderFortified));
    int colonistNone = landState.addUnit(
        makeLandUnit(0, 19, Viceroy::UnitActionSystem::kOrderNone));
    int scoutSentry = landState.addUnit(
        makeLandUnit(5, 23, Viceroy::UnitActionSystem::kOrderSentry));
    int dragoonNone = landState.addUnit(
        makeLandUnit(4, 24, Viceroy::UnitActionSystem::kOrderNone));

    auto landUnits = Viceroy::getPlayerUnitsAtTile(landState, 2, 22, 30);
    assert(landUnits.size() == 5);
    auto landSorted = Viceroy::sortUnitsForTileSelection(
        landState, gameData.get(), landUnits);
    assert(landSorted.size() == 5);
    assert(landSorted[0] == colonistNone);
    assert(landSorted[1] == dragoonNone);
    assert(landSorted[2] == pioneerPlow);
    assert(landSorted[3] == soldierFort);
    assert(landSorted[4] == scoutSentry);

    auto landDialog = Viceroy::createTileUnitSelectionDialog(
        dialogManager, landState, gameData.get(), landUnits, -1);
    assert(landDialog != nullptr);
    assert(landDialog->getOptions().size() == 5);
    assert(landDialog->getOptions()[0].unitIndex == colonistNone);
    assert(landDialog->getOptions()[1].unitIndex == dragoonNone);
    assert(landDialog->getOptions()[2].unitIndex == pioneerPlow);
    assert(landDialog->getOptions()[3].unitIndex == soldierFort);
    assert(landDialog->getOptions()[4].unitIndex == scoutSentry);
    assert(landDialog->getSelectedIndex() == 0);
  }

  // 6. Verify ordered carrier vs unordered units & mixed passenger ordering
  {
    Viceroy::GameState mixedState;
    mixedState.setPlayerControl(2, Colonize::PlayerControl::Human);

    auto makeUnit = [](uint8_t type, uint8_t prof, uint8_t order) {
      Colonize::UnitData u{};
      u.owner = 2;
      u.x = 18;
      u.y = 24;
      u.type = type;
      u.profession = prof;
      u.order = order;
      return u;
    };

    int orderedCaravel = mixedState.addUnit(
        makeUnit(13, 0, Viceroy::UnitActionSystem::kOrderSentry));
    int caravelSoldier = mixedState.addUnit(
        makeUnit(1, 8, Viceroy::UnitActionSystem::kOrderSentry));
    Viceroy::MovementSystem::boardUnitOntoShip(
        mixedState, *gameData, caravelSoldier, orderedCaravel);

    int dragoonNone = mixedState.addUnit(
        makeUnit(4, 21, Viceroy::UnitActionSystem::kOrderNone));

    int unorderedGalleon = mixedState.addUnit(
        makeUnit(15, 0, Viceroy::UnitActionSystem::kOrderNone));
    int galleonPioneerPlow = mixedState.addUnit(
        makeUnit(2, 20, Viceroy::UnitActionSystem::kOrderClearPlow));
    Viceroy::MovementSystem::boardUnitOntoShip(
        mixedState, *gameData, galleonPioneerPlow, unorderedGalleon);
    int galleonColonistNone = mixedState.addUnit(
        makeUnit(0, 19, Viceroy::UnitActionSystem::kOrderNone));
    Viceroy::MovementSystem::boardUnitOntoShip(
        mixedState, *gameData, galleonColonistNone, unorderedGalleon);

    int fortifiedSoldier = mixedState.addUnit(
        makeUnit(1, 21, Viceroy::UnitActionSystem::kOrderFortified));

    auto mixedUnits = Viceroy::getPlayerUnitsAtTile(mixedState, 2, 18, 24);
    assert(mixedUnits.size() == 7);
    auto mixedSorted = Viceroy::sortUnitsForTileSelection(
        mixedState, gameData.get(), mixedUnits);
    assert(mixedSorted.size() == 7);
    assert(mixedSorted[0] == unorderedGalleon);
    assert(mixedSorted[1] == galleonColonistNone);
    assert(mixedSorted[2] == galleonPioneerPlow);
    assert(mixedSorted[3] == dragoonNone);
    assert(mixedSorted[4] == orderedCaravel);
    assert(mixedSorted[5] == caravelSoldier);
    assert(mixedSorted[6] == fortifiedSoldier);
  }
}

TEST(test_trois_rivieres_layout_and_yields) {
  const std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY04.SAV"));
  assert(result.gameState != nullptr);

  int trIdx = -1;
  for (size_t i = 0; i < result.gameState->getColonies().size(); ++i) {
    if (std::string(result.gameState->getColonies()[i].name).find("Trois") !=
        std::string::npos) {
      trIdx = static_cast<int>(i);
      break;
    }
  }
  assert(trIdx >= 0);
  const auto &col = result.gameState->getColonies()[trIdx];
  auto gameData = std::make_shared<Colonize::GameData>();
  gameData->load(assetsDir);
  result.gameState->setGameData(gameData.get());
  Viceroy::Colony trColony(const_cast<Colonize::ColonyData &>(col),
                           *result.gameState, gameData.get());

  // Verify Tory Inefficiency food exemption: NW and N tiles produce 3 Food (not
  // 2)
  int nwc = col.tiles[4];
  std::cout << "NW worker=" << nwc
            << " prof=" << (nwc >= 0 ? (int)col.profession[nwc] : -1)
            << " occ=" << (nwc >= 0 ? (int)col.occupation[nwc] : -1)
            << std::endl;
  int tx = col.x - 1;
  int ty = col.y - 1;
  uint8_t l0 = result.gameState->getTile(0, tx, ty).full;
  uint8_t l1 = result.gameState->getTile(1, tx, ty).full;
  std::cout << "NW tile (" << tx << "," << ty << "): L0=0x" << std::hex
            << (int)l0 << " L1=0x" << (int)l1 << std::dec << std::endl;
  auto nwYield = trColony.calculateWorkedTileYield(4); // Tile 4: NW
  assert(nwYield.count == 3 && nwYield.cargo == Colonize::CargoType::Food);
  auto nYield = trColony.calculateWorkedTileYield(0); // Tile 0: N
  assert(nYield.count == 3 && nYield.cargo == Colonize::CargoType::Food);

  // Verify Tory Inefficiency on ocean fishing tiles: NE (tile 5) and SW (tile
  // 7) produce 3 Fish
  auto neYield = trColony.calculateWorkedTileYield(5); // Tile 5: NE
  assert(neYield.count == 3 && neYield.cargo == Colonize::CargoType::Food);
  auto swYield = trColony.calculateWorkedTileYield(7); // Tile 7: SW
  assert(swYield.count == 3 && swYield.cargo == Colonize::CargoType::Food);

  // Verify East wood (tile 1) and SE ore (tile 6) yields
  auto eYield = trColony.calculateWorkedTileYield(1); // Tile 1: E
  assert(eYield.count == 5 && eYield.cargo == Colonize::CargoType::Lumber);
  auto seYield = trColony.calculateWorkedTileYield(6); // Tile 6: SE
  assert(seYield.count == 7 && seYield.cargo == Colonize::CargoType::Ore);

  // Verify total gross food production: 2 (center) + 3 (NW) + 3 (N) + 3 (NE) +
  // 3 (SW) = 14 Food
  assert(trColony.calculateGrossFoodProduction() == 14);

  // Verify indoor Fur Trader coat production (2 coats)
  int furTraderCoats = trColony.getBuildingProduction(12);
  assert(furTraderCoats == 2);

  // Verify barrier sentry eligibility (Artillery and Wagon Train cannot be
  // sentry)
  assert(!Viceroy::ColonyScreen::isBarrierSentryEligible(
      static_cast<uint8_t>(Colonize::UnitType::Artillery)));
  assert(!Viceroy::ColonyScreen::isBarrierSentryEligible(
      static_cast<uint8_t>(Colonize::UnitType::WagonTrain)));
  assert(!Viceroy::ColonyScreen::isBarrierSentryEligible(
      static_cast<uint8_t>(Colonize::UnitType::Treasure)));
  assert(Viceroy::ColonyScreen::isBarrierSentryEligible(
      static_cast<uint8_t>(Colonize::UnitType::Soldier)));

  // Verify center tile fur yield matches authentic boreal forest base (3, no +1
  // bonus)
  auto centerYields = trColony.calculateCenterTileYield();
  assert(centerYields.size() == 2);
  assert(centerYields[0].count == 2 &&
         centerYields[0].cargo == Colonize::CargoType::Food);
  assert(centerYields[1].count == 3 &&
         centerYields[1].cargo == Colonize::CargoType::Furs);

  // Verify building layout resolution for Trois-Rivières (Layout 2)
  auto fontManager = std::make_shared<Viceroy::FontManager>();
  fontManager->setAssetsPath(assetsDir);
  fontManager->loadDefaultPalette();
  fontManager->loadStandardFonts();

  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
  assert(surface != nullptr);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
  assert(renderer != nullptr);

  Viceroy::AssetManager assetManager;
  assetManager.initialize(renderer, assetsDir);
  assetManager.setDefaultPalette(fontManager->getPalette());

  Viceroy::ScreenManager screenManager;
  screenManager.setRenderer(renderer);
  screenManager.setAssetManager(&assetManager);
  screenManager.setFontManager(fontManager);
  screenManager.setGameData(gameData);
  screenManager.setPalette(fontManager->getPalette());

  auto colonyScreen =
      std::make_unique<Viceroy::ColonyScreen>(result.gameState.get(), trIdx);
  assert(colonyScreen->getBuildingLayoutIndex(trIdx, col) == 2);
  assert(colonyScreen->getStationedUnitIndex(col) ==
         -1); // Artillery on tile is ineligible for barrier sentry
  colonyScreen->setAlwaysShowNumbers(
      true); // Matches DOS screenshot with 'n' mode active
  screenManager.pushScreen(std::move(colonyScreen));
  screenManager.applyPendingTransitions();

  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screenManager.render(renderer);
  SDL_RenderPresent(renderer);

  saveSurfaceToPng(surface, "scratch/trois_rivieres_fixed.png");

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

TEST(test_vlissingen_colony03) {
  const std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY03.SAV"));
  assert(result.gameState != nullptr);

  int vIdx = -1;
  const auto &colonies = result.gameState->getColonies();

  std::cout << "All colonies in COLONY03.SAV:" << std::endl;
  for (size_t i = 0; i < colonies.size(); ++i) {
    if (std::string(colonies[i].name).find("Vlissingen") != std::string::npos) {
      vIdx = static_cast<int>(i);
    }
    std::cout << "Colony " << i << ": " << colonies[i].name << " at ("
              << (int)colonies[i].x << ", " << (int)colonies[i].y << ")"
              << " nation=" << (int)colonies[i].nation
              << " layoutIndex=" << (int)colonies[i].layoutIndex
              << " statusFlags=" << (int)colonies[i].statusFlags
              << " aiFlags=" << (int)colonies[i].aiColonyFlags << " aiGarrison="
              << (int)colonies[i].aiGarrisonNeeded << std::endl;
  }
  assert(vIdx >= 0);
  const auto &col = colonies[vIdx];
  std::cout << "\n=== VLISSINGEN DETAILS ===" << std::endl;
  std::cout << "Name: " << col.name << " at (" << (int)col.x << ", "
            << (int)col.y << ")" << std::endl;
  std::cout << "layoutIndex=" << (int)col.layoutIndex
            << " statusFlags=" << (int)col.statusFlags << std::endl;
  std::cout << "Buildings:"
            << " stockade=" << (int)col.buildings.stockade
            << " armory=" << (int)col.buildings.armory
            << " docks=" << (int)col.buildings.docks
            << " townHall=" << (int)col.buildings.townHall
            << " schoolhouse=" << (int)col.buildings.schoolhouse
            << " warehouse=" << (int)col.buildings.warehouse
            << " stables=" << (int)col.buildings.stables
            << " customHouse=" << (int)col.buildings.customHouse
            << " printingPress=" << (int)col.buildings.printingPress
            << " weaversHouse=" << (int)col.buildings.weaversHouse
            << " tobacconistsHouse=" << (int)col.buildings.tobacconistsHouse
            << " rumDistillersHouse=" << (int)col.buildings.rumDistillersHouse
            << " furTradersHouse=" << (int)col.buildings.furTradersHouse
            << " carpentersShop=" << (int)col.buildings.carpentersShop
            << " church=" << (int)col.buildings.church
            << " blacksmithsHouse=" << (int)col.buildings.blacksmithsHouse
            << std::endl;

  std::cout << "Vlissingen pop=" << (int)col.population << " stock horses="
            << col.stock[static_cast<size_t>(Colonize::CargoType::Horses)]
            << std::endl;
  std::cout << "Tiles: ";
  for (int t = 0; t < 8; ++t)
    std::cout << (int)col.tiles[t] << " ";
  std::cout << "\nColonists:" << std::endl;
  for (int c = 0; c < col.population; ++c) {
    std::cout << "  [" << c << "] profession=" << (int)col.profession[c]
              << " occupation=" << (int)col.occupation[c] << std::endl;
  }
  std::cout << "Center tile (40, 61): L0=0x" << std::hex
            << (int)result.gameState->getTile(0, 40, 61).full << " L1=0x"
            << (int)result.gameState->getTile(1, 40, 61).full << " L2=0x"
            << (int)result.gameState->getTile(2, 40, 61).full << " L3=0x"
            << (int)result.gameState->getTile(3, 40, 61).full << std::dec
            << std::endl;
  // Surrounding 8 tiles
  static const int dx[] = {0, 1, 1, 1, 0, -1, -1, -1};
  static const int dy[] = {-1, -1, 0, 1, 1, 1, 0, -1};
  for (int t = 0; t < 8; ++t) {
    int tx = col.x + dx[t];
    int ty = col.y + dy[t];
    std::cout << "Tile " << t << " at (" << tx << ", " << ty << "): L0=0x"
              << std::hex << (int)result.gameState->getTile(0, tx, ty).full
              << " L1=0x" << (int)result.gameState->getTile(1, tx, ty).full
              << " L2=0x" << (int)result.gameState->getTile(2, tx, ty).full
              << " L3=0x" << (int)result.gameState->getTile(3, tx, ty).full
              << std::dec << std::endl;
  }

  auto gameData = std::make_shared<Colonize::GameData>();
  gameData->load(assetsDir);
  result.gameState->setGameData(gameData.get());
  int carrierIdx = Viceroy::MovementSystem::getCarrierUnitIndex(
      *result.gameState, *gameData, 122);
  assert(carrierIdx ==
         -1); // Master Carpenter is unboarded (stationed in colony)

  auto containedGalleon = Viceroy::MovementSystem::getContainedUnits(
      *result.gameState, *gameData, 57);
  assert(containedGalleon.empty()); // Galleon has empty cargo space

  std::cout << "Founding fathers for nation 3 (Dutch):" << std::endl;
  for (int f = 0; f < Colonize::NUM_FOUNDING_FATHERS; ++f) {
    if (result.gameState->getHeader().foundingFather[f] == 3) {
      std::cout << "  Father " << f;
      if (f < static_cast<int>(gameData->getFoundingFathers().size())) {
        std::cout << " (" << gameData->getFoundingFathers()[f].name << ")";
      }
      std::cout << std::endl;
    }
  }
  std::cout << "Game difficulty: " << (int)result.gameState->getDifficulty()
            << std::endl;
  uint32_t rebels = col.rebelDividend;
  uint32_t divisor = col.rebelDivisor;
  int solPct = (divisor > 0) ? static_cast<int>(rebels * 100 / divisor) : 0;
  std::cout << "Vlissingen rebelDividend=" << rebels
            << " rebelDivisor=" << divisor << " solPct=" << solPct << std::endl;
  Viceroy::Colony vlissColony(const_cast<Colonize::ColonyData &>(col),
                              *result.gameState, gameData.get());
  auto centerYields = vlissColony.calculateCenterTileYield();
  std::cout << "Vlissingen center yields count=" << centerYields.size()
            << std::endl;
  for (const auto &cy : centerYields) {
    std::cout << "  cargo=" << (int)cy.cargo << " count=" << cy.count
              << " sprite=" << cy.spriteIndex << std::endl;
  }

  std::cout << "Surrounding worked tiles yields:" << std::endl;
  for (int t = 0; t < 8; ++t) {
    if (col.tiles[t] >= 0) {
      int cIdx = col.tiles[t];
      uint8_t job = col.occupation[cIdx];
      uint8_t prof = col.profession[cIdx];
      auto wy = vlissColony.calculateWorkedTileYield(t);
      std::cout << "  tile " << t << " (worker " << cIdx << ", job " << (int)job
                << ", prof " << (int)prof << ") cargo=" << (int)wy.cargo
                << " count=" << wy.count << " sprite=" << wy.spriteIndex
                << std::endl;
    }
  }

  assert(centerYields.size() == 2);
  assert(centerYields[0].cargo == Colonize::CargoType::Food &&
         centerYields[0].count == 4);
  assert(centerYields[1].cargo == Colonize::CargoType::Furs &&
         centerYields[1].count == 4);

  auto eastYield = vlissColony.calculateWorkedTileYield(1);
  assert(eastYield.cargo == Colonize::CargoType::Food && eastYield.count == 2);

  auto westYield = vlissColony.calculateWorkedTileYield(3);
  assert(westYield.cargo == Colonize::CargoType::Food && westYield.count == 2);

  auto neYield = vlissColony.calculateWorkedTileYield(5);
  assert(neYield.cargo == Colonize::CargoType::Furs && neYield.count == 7);

  assert(vlissColony.calculateGrossFoodProduction() == 8);
  int horseCap = 0;
  int bred = vlissColony.calculateHorseBreeding(horseCap);
  assert(horseCap == 4);
  assert(bred == 0);
  Viceroy::ColonyScreen colonyScreenObj(result.gameState.get(), vIdx);
  assert(colonyScreenObj.getBuildingLayoutIndex(vIdx, col) == 3);

  auto milUnits = colonyScreenObj.getColonyMilitaryUnitIndices(col);
  assert(milUnits.size() == 1 &&
         milUnits[0] ==
             122); // Master Carpenter present in colony military list

  int stationed = colonyScreenObj.getStationedUnitIndex(col);
  assert(stationed == 122); // Master Carpenter stationed at stockade gate

  // Render Vlissingen colony screen to PNG for ground-truth verification
  auto fontManager = std::make_shared<Viceroy::FontManager>();
  fontManager->setAssetsPath(assetsDir);
  fontManager->loadDefaultPalette();
  fontManager->loadStandardFonts();

  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
  assert(surface != nullptr);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
  assert(renderer != nullptr);

  Viceroy::AssetManager assetManager;
  assetManager.initialize(renderer, assetsDir);
  assetManager.setDefaultPalette(fontManager->getPalette());

  Viceroy::ScreenManager screenManager;
  screenManager.setRenderer(renderer);
  screenManager.setAssetManager(&assetManager);
  screenManager.setFontManager(fontManager);
  screenManager.setGameData(gameData);
  screenManager.setPalette(fontManager->getPalette());

  auto colonyScreen =
      std::make_unique<Viceroy::ColonyScreen>(result.gameState.get(), vIdx);
  screenManager.pushScreen(std::move(colonyScreen));
  screenManager.applyPendingTransitions();

  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screenManager.render(renderer);
  SDL_RenderPresent(renderer);

  saveSurfaceToPng(surface, "scratch/vlissingen_fixed.png");

  // Also test Tab 1 (Units Present)
  if (auto *cs = dynamic_cast<Viceroy::ColonyScreen *>(
          screenManager.getCurrentScreen())) {
    cs->setActiveViewMode(1);
  }
  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screenManager.render(renderer);
  SDL_RenderPresent(renderer);

  saveSurfaceToPng(surface, "scratch/vlissingen_tab1.png");

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

TEST(test_new_amsterdam_colony03) {
  const std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY03.SAV"));
  assert(result.gameState != nullptr);

  int naIdx = -1;
  const auto &colonies = result.gameState->getColonies();
  for (size_t i = 0; i < colonies.size(); ++i) {
    if (std::string(colonies[i].name).find("New Amsterdam") !=
        std::string::npos) {
      naIdx = static_cast<int>(i);
      break;
    }
  }
  assert(naIdx >= 0);
  const auto &col = colonies[naIdx];
  auto gameData = std::make_shared<Colonize::GameData>();
  gameData->load(assetsDir);
  result.gameState->setGameData(gameData.get());
  Viceroy::Colony naColony(const_cast<Colonize::ColonyData &>(col),
                           *result.gameState, gameData.get());

  std::cout << "\n=== NEW AMSTERDAM DETAILS ===" << std::endl;
  std::cout << "Name: " << col.name << " at (" << (int)col.x << ", "
            << (int)col.y << ")" << std::endl;
  std::cout << "Buildings:"
            << " stockade=" << (int)col.buildings.stockade
            << " armory=" << (int)col.buildings.armory
            << " docks=" << (int)col.buildings.docks
            << " townHall=" << (int)col.buildings.townHall
            << " schoolhouse=" << (int)col.buildings.schoolhouse
            << " warehouse=" << (int)col.buildings.warehouse
            << " stables=" << (int)col.buildings.stables
            << " customHouse=" << (int)col.buildings.customHouse
            << " printingPress=" << (int)col.buildings.printingPress
            << " weaversHouse=" << (int)col.buildings.weaversHouse
            << " tobacconistsHouse=" << (int)col.buildings.tobacconistsHouse
            << " rumDistillersHouse=" << (int)col.buildings.rumDistillersHouse
            << " furTradersHouse=" << (int)col.buildings.furTradersHouse
            << " carpentersShop=" << (int)col.buildings.carpentersShop
            << " church=" << (int)col.buildings.church
            << " blacksmithsHouse=" << (int)col.buildings.blacksmithsHouse
            << std::endl;

  std::cout << "pop=" << (int)col.population << " stock lumber="
            << col.stock[static_cast<size_t>(Colonize::CargoType::Lumber)]
            << std::endl;
  for (int c = 0; c < col.population; ++c) {
    std::cout << "  worker[" << c << "] prof=" << (int)col.profession[c]
              << " occ=" << (int)col.occupation[c] << std::endl;
  }

  int hammers = naColony.calculateHammerProduction();
  int bells = naColony.calculateBellProduction();
  int crosses = naColony.calculateCrossProduction();
  std::cout << "Production: hammers=" << hammers << " bells=" << bells
            << " crosses=" << crosses << std::endl;

  std::cout << "Center tile (48, 41): L0=0x" << std::hex
            << (int)result.gameState->getTile(0, 48, 41).full << " L1=0x"
            << (int)result.gameState->getTile(1, 48, 41).full << " L2=0x"
            << (int)result.gameState->getTile(2, 48, 41).full << " L3=0x"
            << (int)result.gameState->getTile(3, 48, 41).full << std::dec
            << std::endl;

  Viceroy::AssetManager assetMgr;
  SDL_Surface *surf =
      SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
  SDL_Renderer *rend = SDL_CreateSoftwareRenderer(surf);
  assetMgr.initialize(rend, assetsDir);

  int primeSprite =
      Viceroy::TileRenderer::getResourceSpriteIndex(*result.gameState, 48, 41);
  assert(primeSprite == 95); // Iron Ore / Minerals

  auto centerYields = naColony.calculateCenterTileYield();
  assert(centerYields.size() >= 2);
  assert(centerYields[1].cargo == Colonize::CargoType::Ore);
  assert(naColony.calculateHammerProductionCapacity() == 12);
  assert(naColony.calculateCrossProduction() == 2);

  // Render New Amsterdam to scratch/new_amsterdam_fixed.png
  auto fontManager = std::make_shared<Viceroy::FontManager>();
  fontManager->setAssetsPath(assetsDir);
  fontManager->loadDefaultPalette();
  fontManager->loadStandardFonts();

  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
  assert(surface != nullptr);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
  assert(renderer != nullptr);

  Viceroy::AssetManager assetManager;
  assetManager.initialize(renderer, assetsDir);
  assetManager.setDefaultPalette(fontManager->getPalette());

  Viceroy::ScreenManager screenManager;
  screenManager.setRenderer(renderer);
  screenManager.setAssetManager(&assetManager);
  screenManager.setFontManager(fontManager);
  screenManager.setGameData(gameData);
  screenManager.setPalette(fontManager->getPalette());

  auto colonyScreen =
      std::make_unique<Viceroy::ColonyScreen>(result.gameState.get(), naIdx);
  screenManager.pushScreen(std::move(colonyScreen));
  screenManager.applyPendingTransitions();

  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screenManager.render(renderer);
  SDL_RenderPresent(renderer);

  saveSurfaceToPng(surface, "scratch/new_amsterdam_fixed.png");

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
  SDL_DestroyRenderer(rend);
  SDL_FreeSurface(surf);
}

TEST(test_colony07_indian_villages_render) {
  const std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY07.SAV"));
  assert(result.gameState != nullptr);

  auto gameData = std::make_shared<Colonize::GameData>();
  assert(gameData->load(assetsDir));
  result.gameState->setGameData(gameData.get());

  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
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
  labelManager.loadFromFile(assetsDir + "LABELS.TXT");

  Viceroy::ScreenManager screenManager;
  screenManager.setRenderer(renderer);
  screenManager.setAssetManager(&assetManager);
  screenManager.setFontManager(fontManager);
  screenManager.setLabelManager(&labelManager);
  screenManager.setGameData(gameData);
  screenManager.setPalette(fontManager->getPalette());
  screenManager.setAssetsPath(assetsDir);

  auto gameScreen =
      std::make_unique<Viceroy::GameScreen>(std::move(result.gameState));
  screenManager.pushScreen(std::move(gameScreen));
  screenManager.applyPendingTransitions();

  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screenManager.render(renderer);
  SDL_RenderPresent(renderer);

  bool saved = saveSurfaceToPng(
      surface, "/Users/maxime/.gemini/antigravity/brain/"
               "70ac646d-2f97-4684-9b31-dddd5452b808/colony07_village_fix.png");
  assert(saved);

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

TEST(test_jamestown_colony07) {
  const std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY07.SAV"));
  assert(result.gameState != nullptr);

  auto gameData = std::make_shared<Colonize::GameData>();
  assert(gameData->load(assetsDir));
  result.gameState->setGameData(gameData.get());

  int jamestownIdx = -1;
  const auto &colonies = result.gameState->getColonies();
  for (size_t i = 0; i < colonies.size(); ++i) {
    if (std::string(colonies[i].name) == "Jamestown") {
      jamestownIdx = static_cast<int>(i);
      break;
    }
  }
  assert(jamestownIdx == 2);

  Colonize::ColonyData colonyCopy = colonies[jamestownIdx];
  Viceroy::Colony colonyModel(colonyCopy, *result.gameState, gameData.get());

  auto centerYields = colonyModel.calculateCenterTileYield();
  int centerFood = 0;
  int centerTobacco = 0;
  for (const auto &cy : centerYields) {
    if (cy.cargo == Colonize::CargoType::Food)
      centerFood += cy.count;
    if (cy.cargo == Colonize::CargoType::Tobacco)
      centerTobacco += cy.count;
  }
  assert(centerFood == 7);
  assert(centerTobacco == 6);

  int workedLumber = 0;
  int workedFish = 0;
  std::vector<int> workedOreTiles;
  for (int t = 0; t < 8; ++t) {
    if (colonyCopy.tiles[t] < 0)
      continue;
    auto y = colonyModel.calculateWorkedTileYield(t);
    if (y.cargo == Colonize::CargoType::Lumber)
      workedLumber += y.count;
    else if (y.cargo == Colonize::CargoType::Food)
      workedFish += y.count;
    else if (y.cargo == Colonize::CargoType::Ore)
      workedOreTiles.push_back(y.count);
  }
  assert(workedLumber == 20);
  assert(workedFish == 14);
  assert(workedOreTiles.size() == 2);
  assert(workedOreTiles[0] == 6 && workedOreTiles[1] == 6);

  assert(colonyModel.getBuildingProduction(10) == 4);  // Cigars
  assert(colonyModel.getBuildingProduction(14) == 21); // Tools
  assert(colonyModel.calculateHammerProductionCapacity() == 14);
  assert(colonyModel.calculateCrossProduction() == 12);
  assert(colonyModel.calculateBellProduction() == 19);

  int horseCap = 0;
  int horseBred = colonyModel.calculateHorseBreeding(horseCap);
  assert(horseCap == 10);
  assert(horseBred == 1);

  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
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
  labelManager.loadFromFile(assetsDir + "LABELS.TXT");

  Viceroy::ScreenManager screenManager;
  screenManager.setRenderer(renderer);
  screenManager.setAssetManager(&assetManager);
  screenManager.setFontManager(fontManager);
  screenManager.setLabelManager(&labelManager);
  screenManager.setGameData(gameData);
  screenManager.setPalette(fontManager->getPalette());
  screenManager.setAssetsPath(assetsDir);

  auto colonyScreen = std::make_unique<Viceroy::ColonyScreen>(
      result.gameState.get(), jamestownIdx);
  auto layout = colonyScreen->getColonyBuildingLayout(jamestownIdx, colonyCopy);
  assert(layout.hasDynamicSlots);
  assert(layout.armory.x == 6 && layout.armory.y == 14);
  assert(layout.weaversHouse.x == 56 && layout.weaversHouse.y == 13);
  assert(layout.church.x == 87 && layout.church.y == 11);
  assert(layout.furTradersHouse.x == 145 && layout.furTradersHouse.y == 15);
  assert(layout.customHouse.x == 173 && layout.customHouse.y == 18);
  assert(layout.tobacconistsHouse.x == 8 && layout.tobacconistsHouse.y == 41);
  assert(layout.blacksmithsHouse.x == 37 && layout.blacksmithsHouse.y == 45);
  assert(layout.printingPress.x == 67 && layout.printingPress.y == 54);
  assert(layout.rumDistillersHouse.x == 96 &&
         layout.rumDistillersHouse.y == 53);
  assert(layout.carpentersShop.x == 128 && layout.carpentersShop.y == 53);
  assert(layout.schoolhouse.x == 10 && layout.schoolhouse.y == 76);
  assert(layout.warehouse.x == 15 && layout.warehouse.y == 102);
  assert(layout.stables.x == 15 && layout.stables.y == 102);
  assert(layout.townHall.x == 66 && layout.townHall.y == 87);
  assert(layout.docks.x == 123 && layout.docks.y == 55);
  assert(layout.fortification.x == 123 && layout.fortification.y == 106);

  auto colonyScreenPtr = colonyScreen.get();
  colonyScreenPtr->setAlwaysShowNumbers(false);
  screenManager.pushScreen(std::move(colonyScreen));
  screenManager.applyPendingTransitions();

  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screenManager.render(renderer);
  SDL_RenderPresent(renderer);

  bool savedNoNum = saveSurfaceToPng(
      surface, "/Users/maxime/.gemini/antigravity/brain/"
               "eca20a14-0608-4764-82e6-49b48aa610a0/jamestown_nonum.png");
  assert(savedNoNum);

  colonyScreenPtr->setAlwaysShowNumbers(true);
  SDL_RenderClear(renderer);
  screenManager.render(renderer);
  SDL_RenderPresent(renderer);

  bool saved = saveSurfaceToPng(
      surface, "/Users/maxime/.gemini/antigravity/brain/"
               "eca20a14-0608-4764-82e6-49b48aa610a0/jamestown_fixed.png");
  assert(saved);

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

TEST(test_plymouth_colony07) {
  const std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY07.SAV"));
  assert(result.gameState != nullptr);

  auto gameData = std::make_shared<Colonize::GameData>();
  assert(gameData->load(assetsDir));
  result.gameState->setGameData(gameData.get());

  int plymouthIdx = 5;
  const auto &colonies = result.gameState->getColonies();
  Colonize::ColonyData colonyCopy = colonies[plymouthIdx];
  Viceroy::Colony colonyModel(colonyCopy, *result.gameState, gameData.get());

  std::cout << "Plymouth name: " << colonyCopy.name << " at ("
            << (int)colonyCopy.x << ", " << (int)colonyCopy.y << ")\n";
  std::cout << "Difficulty: "
            << static_cast<int>(result.gameState->getDifficulty()) << "\n";

  for (int t = 0; t < 8; ++t) {
    int citIdx = colonyCopy.tiles[t];
    int dx = 0, dy = 0;
    Viceroy::Colony::getOffsetFromTileIndex(t, dx, dy);
    int tx = colonyCopy.x + dx;
    int ty = colonyCopy.y + dy;
    uint8_t l0 = result.gameState->getTile(0, tx, ty).full;
    uint8_t l1 = result.gameState->getTile(1, tx, ty).full;
    uint8_t l2 = result.gameState->getTile(2, tx, ty).full;
    std::cout << "Tile " << t << " dx=" << dx << " dy=" << dy << " (" << tx
              << "," << ty << "): ";
    std::cout << "L0=0x" << std::hex << (int)l0 << " L1=0x" << (int)l1
              << " L2=0x" << (int)l2 << std::dec << " cit=" << citIdx;
    if (citIdx >= 0) {
      std::cout << " prof=" << (int)colonyCopy.profession[citIdx]
                << " occ=" << (int)colonyCopy.occupation[citIdx];
      auto y = colonyModel.calculateWorkedTileYield(t);
      std::cout << " yield=" << y.count
                << " cargo=" << static_cast<int>(y.cargo);
    }
    std::cout << "\n";
  }

  assert(colonyModel.calculateWorkedTileYield(4).count ==
         7); // NW: Expert Farmer on plowed Savannah -> 7 Food
  assert(colonyModel.calculateWorkedTileYield(4).cargo ==
         Colonize::CargoType::Food);
  assert(colonyModel.calculateWorkedTileYield(3).count ==
         14); // W: Expert Sugar Planter on plowed Savannah w/ Sugar Cane -> 14
              // Sugar
  assert(colonyModel.calculateWorkedTileYield(3).cargo ==
         Colonize::CargoType::Sugar);
  assert(colonyModel.calculateWorkedTileYield(5).count ==
         4); // NE: Indian Convert Sugar Planter on Savannah -> 4 Sugar
  assert(colonyModel.calculateWorkedTileYield(5).cargo ==
         Colonize::CargoType::Sugar);
  assert(colonyModel.calculateWorkedTileYield(7).count ==
         10); // SW: Expert Lumberjack on Forest -> 10 Lumber
  assert(colonyModel.calculateWorkedTileYield(7).cargo ==
         Colonize::CargoType::Lumber);
  assert(colonyModel.calculateWorkedTileYield(6).count ==
         4); // SE: Free Colonist on Ocean (Fisherman) -> 4 Food
  assert(colonyModel.calculateWorkedTileYield(6).cargo ==
         Colonize::CargoType::Food);

  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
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
  labelManager.loadFromFile(assetsDir + "LABELS.TXT");

  Viceroy::ScreenManager screenManager;
  screenManager.setRenderer(renderer);
  screenManager.setAssetManager(&assetManager);
  screenManager.setFontManager(fontManager);
  screenManager.setLabelManager(&labelManager);
  screenManager.setGameData(gameData);
  screenManager.setPalette(fontManager->getPalette());
  screenManager.setAssetsPath(assetsDir);

  auto colonyScreen = std::make_unique<Viceroy::ColonyScreen>(
      result.gameState.get(), plymouthIdx);
  auto colonyScreenPtr = colonyScreen.get();
  colonyScreenPtr->setAlwaysShowNumbers(true);
  screenManager.pushScreen(std::move(colonyScreen));
  screenManager.applyPendingTransitions();

  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  screenManager.render(renderer);
  SDL_RenderPresent(renderer);

  bool saved = saveSurfaceToPng(
      surface, "/Users/maxime/.gemini/antigravity/brain/"
               "eca20a14-0608-4764-82e6-49b48aa610a0/plymouth_nw_fixed.png");
  assert(saved);

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

TEST(test_side_panel_relative_layout_and_aspect_ratios) {
  // 1. Verify computeLayout across 16:10, 16:9, 21:9, and 4:3 resolutions
  {
    const auto l320 = Viceroy::SidePanelWidget::computeLayout(320, 200, 1.0f, 1.0f);
    assert(l320.screenX == 240);
    assert(l320.screenY == 7);
    assert(l320.screenW == 80);
    assert(l320.screenH == 193);
    assert(l320.virtualHeight == 193);

    const auto l640 = Viceroy::SidePanelWidget::computeLayout(640, 400, 2.0f, 2.0f);
    assert(l640.screenX == 480);
    assert(l640.screenY == 14);
    assert(l640.screenW == 160);
    assert(l640.screenH == 386);
    assert(l640.virtualHeight == 193);

    const auto l720 = Viceroy::SidePanelWidget::computeLayout(1280, 720, 3.6f, 3.6f);
    assert(l720.screenX == 992);
    assert(l720.screenY == 25);
    assert(l720.screenW == 288);
    assert(l720.screenH == 695);
    assert(l720.virtualHeight == 193);

    const auto l1080 = Viceroy::SidePanelWidget::computeLayout(2560, 1080, 5.4f, 5.4f);
    assert(l1080.screenX == 2128);
    assert(l1080.screenY == 38);
    assert(l1080.screenW == 432);
    assert(l1080.screenH == 1042);
    assert(l1080.virtualHeight == 193);

    const auto l480 = Viceroy::SidePanelWidget::computeLayout(640, 480, 2.0f, 2.0f);
    assert(l480.screenX == 480);
    assert(l480.screenY == 14);
    assert(l480.screenW == 160);
    assert(l480.screenH == 466);
    assert(l480.virtualHeight == 233);
  }

  // 2. Software render onto widescreen 800x400 surface (2.0x uniform scale)
  const std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
  assert(result.status == Viceroy::LoadSaveGameStatus::Success);
  assert(result.gameState != nullptr);

  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 800, 400, 32, SDL_PIXELFORMAT_RGBA32);
  assert(surface != nullptr);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
  assert(renderer != nullptr);

  Viceroy::AssetManager assetManager;
  assetManager.initialize(renderer, assetsDir);

  auto fontManager = std::make_shared<Viceroy::FontManager>();
  fontManager->setAssetsPath(assetsDir);
  fontManager->loadDefaultPalette();
  fontManager->loadStandardFonts();
  assetManager.setDefaultPalette(fontManager->getPalette());

  Viceroy::LabelManager labelManager;
  labelManager.loadFromFile(assetsDir + "LABELS.TXT");

  Viceroy::MapViewportWidget viewport;
  viewport.setAssetsPath(assetsDir);
  viewport.bindGameState(*result.gameState);
  viewport.initialize();

  Viceroy::SidePanelWidget sidePanel;
  sidePanel.bindGameState(*result.gameState);

  auto checkWhite = [surface](int minX, int maxX, int minY, int maxY) {
    const uint32_t *pixels = static_cast<const uint32_t *>(surface->pixels);
    const int pitch = surface->pitch / sizeof(uint32_t);
    for (int y = minY; y < maxY; ++y) {
      for (int x = minX; x < maxX; ++x) {
        SDL_Color c;
        SDL_GetRGB(pixels[y * pitch + x], surface->format, &c.r, &c.g, &c.b);
        if (c.r != 255 || c.g != 255 || c.b != 255) {
          return false;
        }
      }
    }
    return true;
  };

  auto countNonWhite = [surface](int minX, int maxX, int minY, int maxY) {
    const uint32_t *pixels = static_cast<const uint32_t *>(surface->pixels);
    const int pitch = surface->pitch / sizeof(uint32_t);
    int count = 0;
    for (int y = minY; y < maxY; ++y) {
      for (int x = minX; x < maxX; ++x) {
        SDL_Color c;
        SDL_GetRGB(pixels[y * pitch + x], surface->format, &c.r, &c.g, &c.b);
        if (c.r != 255 || c.g != 255 || c.b != 255) {
          ++count;
        }
      }
    }
    return count;
  };

  // Active unit render pass on white backdrop
  result.gameState->setActiveUnitIndex(0);
  SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
  SDL_RenderClear(renderer);
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
  sidePanel.render(renderer, &assetManager, fontManager.get(), &labelManager,
                   nullptr, viewport, 2.0f, 2.0f);
#pragma clang diagnostic pop
  SDL_RenderPresent(renderer);

  SDL_LockSurface(surface);
  // Old 640px boundary (x == 480) and [480..639] must remain completely white
  assert(checkWhite(480, 640, 0, 400));
  // Above menu line at x == 640 (y = 0..13) remains white
  assert(checkWhite(640, 641, 0, 14));
  // Vertical divider at x == 640 (y = 14..399) is black
  {
    const uint32_t *pixels = static_cast<const uint32_t *>(surface->pixels);
    const int pitch = surface->pitch / sizeof(uint32_t);
    for (int y = 14; y < 400; ++y) {
      SDL_Color c;
      SDL_GetRGB(pixels[y * pitch + 640], surface->format, &c.r, &c.g, &c.b);
      assert(c.r == 0 && c.g == 0 && c.b == 0);
    }
    // Horizontal bar across x = 640..799 at y == 98 is black
    for (int x = 640; x < 800; ++x) {
      SDL_Color c;
      SDL_GetRGB(pixels[98 * pitch + x], surface->format, &c.r, &c.g, &c.b);
      assert(c.r == 0 && c.g == 0 && c.b == 0);
    }
  }
  // Content drawn strictly inside right-anchored panel (x >= 640)
  assert(countNonWhite(642, 798, 120, 390) > 0);
  SDL_UnlockSurface(surface);

  // Colony tile render pass on fresh white backdrop
  result.gameState->setActiveUnitIndex(-1);
  viewport.setSelectedTile(47, 35);
  SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
  SDL_RenderClear(renderer);
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
  sidePanel.render(renderer, &assetManager, fontManager.get(), &labelManager,
                   nullptr, viewport, 2.0f, 2.0f);
#pragma clang diagnostic pop
  SDL_RenderPresent(renderer);

  SDL_LockSurface(surface);
  assert(checkWhite(480, 640, 0, 400));
  assert(countNonWhite(642, 798, 130, 350) > 0);
  SDL_UnlockSurface(surface);

  // 3. Interactive hit-testing at 800x400 (2.0x uniform scale)
  SDL_Event oldPosClick{};
  oldPosClick.type = SDL_MOUSEBUTTONDOWN;
  oldPosClick.button.button = SDL_BUTTON_LEFT;
  oldPosClick.button.x = 510;
  oldPosClick.button.y = 25;
  assert(sidePanel.handleEvent(oldPosClick, 800, 400, 2.0f, 2.0f, viewport) == false);

  SDL_Event anchoredPosClick{};
  anchoredPosClick.type = SDL_MOUSEBUTTONDOWN;
  anchoredPosClick.button.button = SDL_BUTTON_LEFT;
  anchoredPosClick.button.x = 670;
  anchoredPosClick.button.y = 25;
  assert(sidePanel.handleEvent(anchoredPosClick, 800, 400, 2.0f, 2.0f, viewport) == true);

  const auto layout = Viceroy::SidePanelWidget::computeLayout(800, 400, 2.0f, 2.0f);
  assert(Viceroy::SidePanelWidget::isPointInSettlementArea(485, 180, layout) == false);
  assert(Viceroy::SidePanelWidget::isPointInSettlementArea(650, 180, layout) == true);

  sidePanel.clearTextureCaches();
  viewport.clearTextureCaches();
  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

TEST(test_tile_renderer_resource_rect_and_dos_colony_icons) {
  // 1. TileRenderer::computeResourceDestRect with explicit virtualTileSize
  {
    const SDL_Rect r16_1x = Viceroy::TileRenderer::computeResourceDestRect(SDL_Rect{10, 20, 16, 16}, 16);
    assert(r16_1x.x == 10 && r16_1x.y == 20 && r16_1x.w == 16 && r16_1x.h == 16);

    // At 2x and 3x window scales, 16x16 world/dialog tiles MUST NOT shrink prime resources
    const SDL_Rect r16_2x = Viceroy::TileRenderer::computeResourceDestRect(SDL_Rect{10, 20, 32, 32}, 16);
    assert(r16_2x.x == 10 && r16_2x.y == 20 && r16_2x.w == 32 && r16_2x.h == 32);

    const SDL_Rect r16_3x = Viceroy::TileRenderer::computeResourceDestRect(SDL_Rect{10, 20, 48, 48}, 16);
    assert(r16_3x.x == 10 && r16_3x.y == 20 && r16_3x.w == 48 && r16_3x.h == 48);

    // 24x24 Colony mini-map tiles keep 16/24 centered prime resource icons
    const SDL_Rect r24_1x = Viceroy::TileRenderer::computeResourceDestRect(SDL_Rect{224, 32, 24, 24}, 24);
    assert(r24_1x.x == 228 && r24_1x.y == 36 && r24_1x.w == 16 && r24_1x.h == 16);

    const SDL_Rect r24_2x = Viceroy::TileRenderer::computeResourceDestRect(SDL_Rect{448, 64, 48, 48}, 24);
    assert(r24_2x.x == 456 && r24_2x.y == 72 && r24_2x.w == 32 && r24_2x.h == 32);
  }

  // 2. Viceroy::computeDosResourceIconLayout exact MS-DOS spacing and badge rule
  {
    // Center tile: 4 Corn (spriteW=7, avail=24, centerW=16) -> step=5, no forced badge
    const auto corn4 = Viceroy::computeDosResourceIconLayout(7, 4, 24, 16);
    assert(corn4.numIcons == 4 && corn4.step == 5 && corn4.startXOffset == 1 && !corn4.forceBadge);

    // Center/worked tile: 3 Furs/Silver (spriteW=9, avail=24, centerW=16) -> step=7, no forced badge
    const auto fur3 = Viceroy::computeDosResourceIconLayout(9, 3, 24, 16);
    assert(fur3.numIcons == 3 && fur3.step == 7 && fur3.startXOffset == 0 && !fur3.forceBadge);

    // 7 Corn (spriteW=7, avail=24, centerW=16) -> step=2, no forced badge
    const auto corn7 = Viceroy::computeDosResourceIconLayout(7, 7, 24, 16);
    assert(corn7.numIcons == 7 && corn7.step == 2 && corn7.startXOffset == 2 && !corn7.forceBadge);

    // 6 Furs (spriteW=9, avail=24, centerW=16) -> step=3, no forced badge
    const auto fur6 = Viceroy::computeDosResourceIconLayout(9, 6, 24, 16);
    assert(fur6.numIcons == 6 && fur6.step == 3 && fur6.startXOffset == 0 && !fur6.forceBadge);

    // Forced badge only triggers when step == 1 && count > 1 (plus halving shift on overflow)
    const auto corn18 = Viceroy::computeDosResourceIconLayout(7, 18, 24, 16);
    assert(corn18.numIcons == 18 && corn18.step == 1 && corn18.shift == 0 && corn18.forceBadge);

    const auto corn20 = Viceroy::computeDosResourceIconLayout(7, 20, 24, 16);
    assert(corn20.numIcons == 10 && corn20.step == 1 && corn20.shift == 1 && corn20.forceBadge);

    // Worked surrounding tiles with count <= 2 use centerWidth = 24
    const auto w1 = Viceroy::computeDosResourceIconLayout(8, 1, 24, 24);
    assert(w1.numIcons == 1 && w1.startXOffset == 8 && !w1.forceBadge);

    const auto w2 = Viceroy::computeDosResourceIconLayout(8, 2, 24, 24);
    assert(w2.numIcons == 2 && w2.step == 9 && w2.startXOffset == 3 && !w2.forceBadge);
  }
}

TEST(test_water_color_cycling_and_map_animation) {
  std::string assetsDir = getTestAssetsPath();

  // 1. Colonize::ColorCycle parsing & MS-DOS rightward palette rotation math
  {
    Colonize::ColorCycle cycle;
    assert(cycle.loadFromFile(assetsDir + "CYCLE.DAT"));
    assert(cycle.getBandCount() == 1);
    assert(cycle.getBand(0).length == 8);
    assert(cycle.getBand(0).startIndex == 120);
    assert(cycle.getBand(0).delayTicks == 35);
    assert(cycle.getBandPosition(0) == 0);

    assert(!cycle.isIndexCycled(119));
    for (uint8_t idx = 120; idx <= 127; ++idx) {
      assert(cycle.isIndexCycled(idx));
    }
    assert(!cycle.isIndexCycled(128));

    std::ifstream pf(assetsDir + "VICEROY.PAL", std::ios::binary);
    assert(pf.good());
    Colonize::Palette basePal(pf);

    cycle.setEnabled(true);
    assert(cycle.update(0.6f));
    assert(cycle.getBandPosition(0) == 1);
    assert(cycle.getGeneration() == 1);

    const Colonize::Palette step1Pal = cycle.applyToPalette(basePal);
    for (int k = 0; k < 8; ++k) {
      const uint8_t dstIdx = static_cast<uint8_t>(120 + k);
      const uint8_t expectedSrc = static_cast<uint8_t>(120 + ((k + 7) % 8));
      const auto actual = step1Pal.getColor(dstIdx);
      const auto expected = basePal.getColor(expectedSrc);
      assert(actual.r == expected.r && actual.g == expected.g && actual.b == expected.b);
    }
    assert(step1Pal.getColor(119).r == basePal.getColor(119).r);
    assert(step1Pal.getColor(128).b == basePal.getColor(128).b);

    for (int s = 0; s < 7; ++s) {
      assert(cycle.update(0.6f));
    }
    assert(cycle.getBandPosition(0) == 0);
    const Colonize::Palette wrappedPal = cycle.applyToPalette(basePal);
    for (int k = 0; k < 8; ++k) {
      const uint8_t idx = static_cast<uint8_t>(120 + k);
      assert(wrappedPal.getColor(idx).r == basePal.getColor(idx).r &&
             wrappedPal.getColor(idx).g == basePal.getColor(idx).g &&
             wrappedPal.getColor(idx).b == basePal.getColor(idx).b);
    }

    assert(cycle.update(0.6f));
    assert(cycle.getBandPosition(0) == 1);
    const uint64_t genBeforeDisable = cycle.getGeneration();
    cycle.setEnabled(false);
    assert(cycle.getBandPosition(0) == 0);
    assert(cycle.getGeneration() == genBeforeDisable + 1);
  }

  // 2. Inverted MS-DOS GameOptions::waterColorCycling bit polarity (0 = enabled, 1 = disabled)
  {
    auto res00 = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
    assert(res00.gameState != nullptr);
    assert(res00.gameState->isWaterColorCyclingEnabled() == true);

    auto res07 = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY07.SAV"));
    assert(res07.gameState != nullptr);
    assert(res07.gameState->isWaterColorCyclingEnabled() == true);

    res07.gameState->setWaterColorCyclingEnabled(false);
    assert(res07.gameState->isWaterColorCyclingEnabled() == false);
    assert(res07.gameState->getHeader().gameOptions.waterColorCycling == 1);

    res07.gameState->setWaterColorCyclingEnabled(true);
    assert(res07.gameState->isWaterColorCyclingEnabled() == true);
    assert(res07.gameState->getHeader().gameOptions.waterColorCycling == 0);
  }

  // 3. Live AssetManager + MapViewportWidget incremental water cycling render check on COLONY07.SAV
  {
    auto res = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY07.SAV"));
    assert(res.gameState != nullptr);
    auto& state = *res.gameState;
    state.setActiveUnitIndex(-1);

    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
    assert(surface != nullptr);
    SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(surface);
    assert(renderer != nullptr);

    auto fontManager = std::make_shared<Viceroy::FontManager>();
    fontManager->setAssetsPath(assetsDir);
    fontManager->loadDefaultPalette();
    fontManager->loadStandardFonts();

    Viceroy::AssetManager assetManager;
    assetManager.initialize(renderer, assetsDir);
    assetManager.setDefaultPalette(fontManager->getPalette());

    auto terrain = assetManager.loadSpriteSheet("TERRAIN.SS");
    auto phys = assetManager.loadSpriteSheet("PHYS0.SS");
    assert(terrain != nullptr && phys != nullptr);
    assert(terrain->cycledSpriteIndices.size() == 2);
    assert(terrain->hasCycledSprite(7) && terrain->hasCycledSprite(11));
    assert(phys->cycledSpriteIndices.size() == 34);
    assert(phys->hasCycledSprite(1) && phys->hasCycledSprite(17) &&
           phys->hasCycledSprite(150) && phys->hasCycledSprite(153));

    Viceroy::MapViewportWidget viewport;
    viewport.setAssetsPath(assetsDir);
    viewport.bindGameState(state);
    viewport.initialize();
    state.setZoomLevel(0); // 16x16 tiles, 15x12 viewport
    viewport.setSelectedTile(0, 0);
    viewport.centerOnTile(44, 42);

    auto captureViewport = [&]() {
      SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
      SDL_RenderClear(renderer);
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif
      viewport.render(renderer, assetManager, fontManager.get());
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
      SDL_RenderPresent(renderer);
      SDL_LockSurface(surface);
      std::vector<uint32_t> copy(320 * 200);
      const uint32_t* px = static_cast<const uint32_t*>(surface->pixels);
      std::copy(px, px + (320 * 200), copy.begin());
      SDL_UnlockSurface(surface);
      return copy;
    };

    const auto phase0Pixels = captureViewport();

    // Advance one cycle step without marking map dirty
    assert(assetManager.updateWaterColorCycle(0.6f, true));
    const auto phase1Pixels = captureViewport();

    const SDL_Rect vpRect = viewport.getViewportRect(320, 200);
    const float scrollX = viewport.getScrollTileX();
    const float scrollY = viewport.getScrollTileY();
    auto sampleTileDiffCount = [&](int tileX, int tileY) {
      int diffs = 0;
      const int x0 = vpRect.x + static_cast<int>(std::lround((tileX - scrollX) * 16.0f));
      const int y0 = vpRect.y + static_cast<int>(std::lround((tileY - scrollY) * 16.0f));
      for (int py = 0; py < 16; ++py) {
        for (int px = 0; px < 16; ++px) {
          const int sx = x0 + px;
          const int sy = y0 + py;
          if (sx >= 0 && sx < 320 && sy >= 0 && sy < 200) {
            const size_t i = static_cast<size_t>(sy * 320 + sx);
            if (phase0Pixels[i] != phase1Pixels[i]) {
              ++diffs;
            }
          }
        }
      }
      return diffs;
    };

    // High Seas tile (45, 42) has cycling whitecaps; open Ocean O1 tile (43, 41) must stay static
    assert(sampleTileDiffCount(45, 42) > 0);
    assert(sampleTileDiffCount(43, 41) == 0);

    // Disabling resets phase to 0 and restores exact pixels
    assert(assetManager.updateWaterColorCycle(0.0f, false));
    const auto disabledPixels = captureViewport();
    assert(disabledPixels == phase0Pixels);

    viewport.clearTextureCaches();
    SDL_DestroyRenderer(renderer);
    SDL_FreeSurface(surface);
  }
}

TEST(test_side_panel_end_of_turn_rendering_and_hit_test) {
  const std::string assetsDir = getTestAssetsPath();
  auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
  assert(result.status == Viceroy::LoadSaveGameStatus::Success);
  assert(result.gameState != nullptr);

  Colonize::GameData gameData;
  assert(gameData.load(assetsDir));

  Viceroy::LabelManager labelManager;
  labelManager.loadFromTextFile(gameData.getLabels());

  // 1. Dynamic label lookup from LABELS.TXT @MISC index 2 and blink color indices
  assert(Viceroy::SidePanelWidget::getEndOfTurnLabel(&labelManager, &gameData) ==
         "End of Turn");
  assert(Viceroy::SidePanelWidget::getEndOfTurnBlinkColorIndex(true) ==
         Viceroy::PaletteIndex::White);
  assert(Viceroy::SidePanelWidget::getEndOfTurnBlinkColorIndex(false) ==
         Viceroy::PaletteIndex::Black);

  // 2. Hit-testing geometry on 320x200 (1x) and 800x400 (2x)
  const auto layout1x =
      Viceroy::SidePanelWidget::computeLayout(320, 200, 1.0f, 1.0f);
  assert(Viceroy::SidePanelWidget::isPointInInfoArea(200, 100, layout1x) == false);
  assert(Viceroy::SidePanelWidget::isPointInInfoArea(240, 100, layout1x) == false);
  assert(Viceroy::SidePanelWidget::isPointInInfoArea(270, 25, layout1x) == false);
  assert(Viceroy::SidePanelWidget::isPointInInfoArea(260, 55, layout1x) == true);

  const auto layout2x =
      Viceroy::SidePanelWidget::computeLayout(800, 400, 2.0f, 2.0f);
  assert(Viceroy::SidePanelWidget::isPointInInfoArea(639, 120, layout2x) == false);
  assert(Viceroy::SidePanelWidget::isPointInInfoArea(640, 120, layout2x) == false);
  assert(Viceroy::SidePanelWidget::isPointInInfoArea(660, 50, layout2x) == false);
  assert(Viceroy::SidePanelWidget::isPointInInfoArea(660, 120, layout2x) == true);

  // 3. Software render at 320x200 verifying flashing White "End of Turn" text
  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
  assert(surface != nullptr);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
  assert(renderer != nullptr);

  Viceroy::AssetManager assetManager;
  assetManager.initialize(renderer, assetsDir);

  auto fontManager = std::make_shared<Viceroy::FontManager>();
  fontManager->setAssetsPath(assetsDir);
  fontManager->loadDefaultPalette();
  fontManager->loadStandardFonts();
  assetManager.setDefaultPalette(fontManager->getPalette());

  Viceroy::MapViewportWidget viewport;
  viewport.setAssetsPath(assetsDir);
  viewport.bindGameState(*result.gameState);
  viewport.initialize();
  viewport.setSelectedTile(46, 33);
  result.gameState->setActiveUnitIndex(-1);

  Viceroy::SidePanelWidget sidePanel;
  sidePanel.bindGameState(*result.gameState);

  const auto whiteRgb =
      fontManager->getPalette()->getColor(Viceroy::PaletteIndex::White);
  const auto bgRgb =
      fontManager->getPalette()->getColor(Viceroy::PaletteIndex::BrownBorder);

  auto countWhitePixels = [&](int x0, int x1, int y0, int y1) {
    SDL_LockSurface(surface);
    const uint32_t *pixels = static_cast<const uint32_t *>(surface->pixels);
    const int pitch = surface->pitch / sizeof(uint32_t);
    int count = 0;
    for (int y = y0; y < y1; ++y) {
      for (int x = x0; x < x1; ++x) {
        SDL_Color c;
        SDL_GetRGB(pixels[y * pitch + x], surface->format, &c.r, &c.g, &c.b);
        if (c.r == whiteRgb.r && c.g == whiteRgb.g && c.b == whiteRgb.b) {
          ++count;
        }
      }
    }
    SDL_UnlockSurface(surface);
    return count;
  };

  // Without awaitingEndOfTurn: no White pixels in End of Turn line area
  sidePanel.setAwaitingEndOfTurn(false);
  viewport.resetSelectionBlink();
  SDL_SetRenderDrawColor(renderer, bgRgb.r, bgRgb.g, bgRgb.b, 255);
  SDL_RenderClear(renderer);
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif
  sidePanel.render(renderer, &assetManager, fontManager.get(), &labelManager,
                   &gameData, viewport, 1.0f, 1.0f);
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
  SDL_RenderPresent(renderer);
  assert(countWhitePixels(242, 295, 55, 199) == 0);

  // With awaitingEndOfTurn: White "End of Turn" text rendered in info area
  sidePanel.setAwaitingEndOfTurn(true);
  viewport.resetSelectionBlink();
  SDL_SetRenderDrawColor(renderer, bgRgb.r, bgRgb.g, bgRgb.b, 255);
  SDL_RenderClear(renderer);
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif
  sidePanel.render(renderer, &assetManager, fontManager.get(), &labelManager,
                   &gameData, viewport, 1.0f, 1.0f);
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
  SDL_RenderPresent(renderer);
  assert(countWhitePixels(242, 295, 55, 199) > 10);

  sidePanel.clearTextureCaches();
  viewport.clearTextureCaches();
  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

TEST(test_binary_identical_dos_roundtrip) {
  const std::string assetsDir = getTestAssetsPath();
  auto readAllBytes = [](const std::string &path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    assert(in.is_open());
    const std::streamsize size = in.tellg();
    in.seekg(0, std::ios::beg);
    std::vector<char> bytes(static_cast<size_t>(size));
    if (size > 0) {
      assert(in.read(bytes.data(), size).good());
    }
    return bytes;
  };

  int checkedCount = 0;
  for (int slot = 0; slot < 10; ++slot) {
    char filenameBuf[32];
    std::snprintf(filenameBuf, sizeof(filenameBuf), "COLONY%02d.SAV", slot);
    const std::string filename(filenameBuf);
    const std::string savPath = ViceroyTest::getSaveFixturePath(filename);
    if (!std::filesystem::exists(savPath)) {
      continue;
    }
    ++checkedCount;

    const std::vector<char> origBytes = readAllBytes(savPath);
    assert(!origBytes.empty());

    // 1. Raw Colonize::SaveGame load -> save round-trip
    Colonize::SaveGame rawSave;
    assert(rawSave.load(savPath) && rawSave.isValid());
    const std::string rawTmp = getTestArtifactPath("roundtrip_raw_" + filename);
    assert(rawSave.save(rawTmp));
    const std::vector<char> rawOutBytes = readAllBytes(rawTmp);
    std::filesystem::remove(rawTmp);
    assert(rawOutBytes.size() == origBytes.size());
    assert(rawOutBytes == origBytes);

    // 2. GameState::loadFromSaveGame -> toSaveGame -> save round-trip
    auto gs = Viceroy::GameState::loadFromSaveGame(rawSave);
    assert(gs != nullptr);
    assert(!gs->isDosStatsDirty());
    Colonize::SaveGame gsSave = gs->toSaveGame();
    const std::string gsTmp = getTestArtifactPath("roundtrip_gs_" + filename);
    assert(gsSave.save(gsTmp));
    const std::vector<char> gsOutBytes = readAllBytes(gsTmp);
    std::filesystem::remove(gsTmp);
    if (gsOutBytes != origBytes) {
      for (size_t b = 0; b < std::min(origBytes.size(), gsOutBytes.size()); ++b) {
        if (origBytes[b] != gsOutBytes[b]) {
          std::cerr << filename << " first diff at byte " << b
                    << " (orig=" << static_cast<int>(static_cast<uint8_t>(origBytes[b]))
                    << ", out=" << static_cast<int>(static_cast<uint8_t>(gsOutBytes[b]))
                    << ", sizes " << origBytes.size() << " vs " << gsOutBytes.size() << ")\n";
          break;
        }
      }
      assert(false && "GameState round-trip must be byte-for-byte identical to DOS .SAV");
    }
  }
  assert(checkedCount > 0);
}

TEST(test_dynamic_large_map_save_roundtrip) {
  auto state = Viceroy::GameState::createNewGame(
      Colonize::Difficulty::Explorer, Colonize::Nation::English, "Hudson", 120, 150);
  assert(state != nullptr);
  assert(state->getMapWidth() == 120);
  assert(state->getMapHeight() == 150);

  Colonize::MapTile grass{};
  grass.full = 4; // Grassland
  state->setTile(0, 118, 148, grass);
  Colonize::MapTile arctic{};
  arctic.full = 0;
  state->setTile(0, 10, 149, arctic);

  Colonize::UnitData scout{};
  scout.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
  scout.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
  scout.owner = 0;
  scout.x = 115;
  scout.y = 140;
  state->addUnit(scout);
  state->recomputeTailConnectivity();
  state->refreshDosSummaryTables(nullptr);

  const std::string tmpSav = getTestArtifactPath("large_map_120x150.sav");
  auto saveRes = Viceroy::saveGameToFile(*state, tmpSav);
  assert(saveRes.status == Viceroy::SaveGameStatus::Success);

  auto loaded = Viceroy::loadSaveGameFromFile(tmpSav);
  std::filesystem::remove(tmpSav);
  assert(loaded.status == Viceroy::LoadSaveGameStatus::Success);
  assert(loaded.gameState != nullptr);
  assert(loaded.gameState->getMapWidth() == 120);
  assert(loaded.gameState->getMapHeight() == 150);
  assert(loaded.gameState->getTile(0, 118, 148).full == grass.full);
  assert(loaded.gameState->getTile(0, 10, 149).full == arctic.full);
  assert(loaded.gameState->getUnits().size() == 1);
  assert(loaded.gameState->getUnits()[0].x == 115);
  assert(loaded.gameState->getUnits()[0].y == 140);

  Viceroy::MapViewportWidget viewport;
  viewport.bindGameState(*loaded.gameState);
  viewport.initialize();
  viewport.centerOnTile(115, 140);
  assert(loaded.gameState->getViewportX() > 58);
  assert(loaded.gameState->getViewportY() > 72);
  viewport.handleRightClick(120, 100);
  const SDL_Point sel = viewport.getSelectedTile();
  assert(sel.x > 58 && sel.x < 120);
  assert(sel.y > 72 && sel.y < 150);
}

TEST(test_save_game_dialog_and_slots) {
  const std::string assetsDir = getTestAssetsPath();
  Colonize::GameData gameData;
  assert(gameData.load(assetsDir));
  Viceroy::LabelManager labelManager;
  assert(labelManager.loadFromFile(assetsDir + "LABELS.TXT"));
  Viceroy::DialogManager dialogManager;
  Colonize::TextParser parser;
  auto gameTxt = parser.parseFile(assetsDir + "GAME.TXT");
  assert(!gameTxt.getEntries().empty());
  dialogManager.loadFromTextFile(gameTxt);

  const std::filesystem::path tmpDir =
      std::filesystem::temp_directory_path() / "viceroy_save_slot_test";
  std::error_code ec;
  std::filesystem::remove_all(tmpDir, ec);
  std::filesystem::create_directories(tmpDir, ec);

  auto state = Viceroy::GameState::createNewGame(
      Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Bradford");
  const std::string slot2Path = (tmpDir / "COLONY02.SAV").string();
  auto saveRes = Viceroy::saveGameToFile(*state, slot2Path, &gameData, &labelManager);
  assert(saveRes.status == Viceroy::SaveGameStatus::Success);
  assert(saveRes.filename == "COLONY02.SAV");
  assert(saveRes.description.find("Discoverer") != std::string::npos);
  assert(saveRes.description.find("Bradford") != std::string::npos);
  assert(saveRes.description.find("1492") != std::string::npos);

  auto allSlots = Viceroy::enumerateAllSaveSlots(tmpDir.string(), &gameData, &labelManager);
  assert(allSlots.size() == 10);
  assert(!allSlots[0].occupied);
  assert(allSlots[0].optionText == labelManager.none());
  assert(allSlots[2].occupied);
  assert(allSlots[2].optionText == saveRes.description);

  auto saveDlg = Viceroy::createSaveGameDialog(dialogManager, allSlots);
  assert(saveDlg != nullptr);
  assert(saveDlg->getName() == "SAVEGAME");
  assert(saveDlg->getOptions().size() == 10);
  assert(saveDlg->getOptions()[0].text == "None");
  assert(saveDlg->getOptions()[2].text == saveRes.description);

  auto goodDlg = Viceroy::createSaveConfirmationDialog(
      dialogManager, Viceroy::SaveGameStatus::Success, saveRes.filename, saveRes.description);
  assert(goodDlg != nullptr);
  assert(goodDlg->getName() == "SAVEGOOD");
  std::string joinedGood;
  for (const auto &line : goodDlg->getProcessedLines()) {
    for (const auto &span : line.spans) {
      joinedGood += span.text;
    }
  }
  assert(joinedGood.find("COLONY02.SAV") != std::string::npos);
  assert(joinedGood.find("Discoverer Bradford") != std::string::npos);
  assert(joinedGood.find("of the English, Spring 1492") != std::string::npos);
  assert(joinedGood.find("%STRING") == std::string::npos);

  const std::string badPath = (tmpDir / "nonexistent_dir" / "COLONY09.SAV").string();
  auto badRes = Viceroy::saveGameToFile(*state, badPath, &gameData, &labelManager);
  assert(badRes.status == Viceroy::SaveGameStatus::Error);
  auto errDlg = Viceroy::createSaveConfirmationDialog(
      dialogManager, badRes.status, "COLONY09.SAV", badRes.description);
  assert(errDlg != nullptr);
  assert(errDlg->getName() == "SAVEERROR");
  std::string joinedErr;
  for (const auto &line : errDlg->getProcessedLines()) {
    for (const auto &span : line.spans) {
      joinedErr += span.text;
    }
  }
  assert(joinedErr.find("COLONY09.SAV") != std::string::npos);

  std::filesystem::remove_all(tmpDir, ec);
}


TEST(test_save_game_rejects_corrupt_header_bounds) {
  auto state = Viceroy::GameState::createNewGame(
      Colonize::Difficulty::Explorer, Colonize::Nation::English, "Hudson", 12, 12);
  assert(state != nullptr);
  const std::string tmpSav = getTestArtifactPath("bad_header_bounds.sav");
  auto saveRes = Viceroy::saveGameToFile(*state, tmpSav);
  assert(saveRes.status == Viceroy::SaveGameStatus::Success);

  std::ifstream in(tmpSav, std::ios::binary);
  assert(in.good());
  std::string raw((std::istreambuf_iterator<char>(in)),
                  std::istreambuf_iterator<char>());
  in.close();
  std::filesystem::remove(tmpSav);
  assert(raw.size() >= sizeof(Colonize::SaveGameHeader));

  // 1. Reject tradeRouteCount > MAX_TRADE_ROUTES (12)
  {
    std::string badTrade = raw;
    uint16_t badCount = 13;
    std::memcpy(&badTrade[offsetof(Colonize::SaveGameHeader, tradeRouteCount)],
                &badCount, sizeof(badCount));
    std::istringstream iss(badTrade, std::ios::binary);
    Colonize::SaveGame sg;
    assert(!sg.loadFromStream(iss, static_cast<std::streamoff>(badTrade.size())));
  }

  // 2. Reject mapSizeX > MAX_MAP_WIDTH (227)
  {
    std::string badWidth = raw;
    uint16_t badW = 228;
    std::memcpy(&badWidth[offsetof(Colonize::SaveGameHeader, mapSizeX)],
                &badW, sizeof(badW));
    std::istringstream iss(badWidth, std::ios::binary);
    Colonize::SaveGame sg;
    assert(!sg.loadFromStream(iss, static_cast<std::streamoff>(badWidth.size())));
  }
}

TEST(test_dos_save_map_flags_and_tile_chains) {
  const std::string assetsDir = getTestAssetsPath();
  Colonize::GameData gameData;
  assert(gameData.load(assetsDir));

  // 1. All 10 authentic DOS save fixtures pass hasInvalidDosMapFlags() == false
  for (int slot = 0; slot < 10; ++slot) {
    char filenameBuf[32];
    std::snprintf(filenameBuf, sizeof(filenameBuf), "COLONY%02d.SAV", slot);
    const std::string savPath = ViceroyTest::getSaveFixturePath(filenameBuf);
    if (!std::filesystem::exists(savPath)) {
      continue;
    }
    auto loaded = Viceroy::loadSaveGameFromFile(savPath);
    assert(loaded.status == Viceroy::LoadSaveGameStatus::Success);
    assert(loaded.gameState != nullptr);
    assert(!loaded.gameState->hasInvalidDosMapFlags());
  }

  // 2. sendShipToEurope clears Layer 1 & 0x01 on the departure Sea Lane tile
  {
    auto state = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Explorer, Colonize::Nation::English, "Drake", 20, 20, true);
    state->setGameData(&gameData);
    Colonize::MapTile seaLane{};
    seaLane.full = Colonize::TerrainFeature::Sea | 0x02; // SeaLane
    state->setTile(0, 18, 10, seaLane);

    Colonize::UnitData ship{};
    ship.x = 18;
    ship.y = 10;
    ship.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    ship.owner = 0;
    const int shipIdx = state->addUnit(ship);
    assert((state->getTile(1, 18, 10).full & 0x01u) == 0x01u);

    Viceroy::MovementSystem::sendShipToEurope(*state, gameData, shipIdx, false);
    assert(state->getUnit(shipIdx)->isInEuropeOrTransit());
    assert((state->getTile(1, 18, 10).full & 0x01u) == 0);
  }

  // 3. EnteredIndianVillage revert keeps Layer 1 & 0x01 on origin and clear on village
  // 4. Native Brave stepping onto a Lost City Rumor tile does NOT resolve rumor
  {
    auto state = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Explorer, Colonize::Nation::English, "Smith", 20, 20, true);
    state->setGameData(&gameData);

    Colonize::MapTile grass{};
    grass.full = 4; // Grassland
    for (int y = 4; y <= 14; ++y) {
      for (int x = 4; x <= 14; ++x) {
        state->setTile(0, x, y, grass);
        Colonize::MapTile l2{};
        l2.full = 0xF1u; // Unowned wilderness, continent 1
        state->setTile(2, x, y, l2);
      }
    }

    // Place Indian village at (6, 6)
    Colonize::TribeData village{};
    village.x = 6;
    village.y = 6;
    village.nation = 4; // Inca
    village.population = 5;
    village.mission = -1;
    state->getTribes().push_back(village);
    state->updateSettlementLayer1Bit(6, 6);

    Colonize::UnitData colonist{};
    colonist.x = 5;
    colonist.y = 6;
    colonist.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    colonist.owner = 0;
    colonist.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    const int colUnitIdx = state->addUnit(colonist);

    auto moveToVillage = Viceroy::MovementSystem::executeMove(*state, gameData, colUnitIdx, 6, 6);
    assert(moveToVillage.status == Viceroy::MoveResultStatus::EnteredIndianVillage);
    assert(state->getUnit(colUnitIdx)->x == 5 && state->getUnit(colUnitIdx)->y == 6);
    assert((state->getTile(1, 5, 6).full & 0x01u) == 0x01u);
    assert((state->getTile(1, 6, 6).full & 0x01u) == 0);

    // Find a Lost City Rumor tile inside [5..13]x[8..13] and move a Brave onto it
    int rumorX = -1, rumorY = -1;
    for (int ry = 8; ry <= 13 && rumorX < 0; ++ry) {
      for (int rx = 5; rx <= 13 && rumorX < 0; ++rx) {
        if (Viceroy::ExplorationSystem::hasRumorAt(*state, rx, ry)) {
          rumorX = rx;
          rumorY = ry;
        }
      }
    }
    assert(rumorX >= 0 && rumorY >= 0);

    Colonize::UnitData brave{};
    brave.x = static_cast<uint8_t>(rumorX - 1);
    brave.y = static_cast<uint8_t>(rumorY);
    brave.type = static_cast<uint8_t>(Colonize::UnitType::Brave);
    brave.owner = 5; // Aztec
    const int braveIdx = state->addUnit(brave);
    const size_t unitCountBefore = state->getUnits().size();

    auto braveMove = Viceroy::MovementSystem::executeMove(*state, gameData, braveIdx, rumorX, rumorY);
    assert(braveMove.status == Viceroy::MoveResultStatus::Success);
    assert(state->getUnits().size() == unitCountBefore);
    assert(Viceroy::ExplorationSystem::resolveRumor(*state, gameData, braveIdx, rumorX, rumorY).unitIndex < 0);
  }

  // 5. Settlement Layer 1 0x02 lifecycle (found, abandon, burn, destroy village)
  {
    auto state = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Explorer, Colonize::Nation::French, "Cartier", 20, 20, true);
    state->setGameData(&gameData);

    Colonize::MapTile grass{};
    grass.full = 4;
    for (int y = 4; y <= 12; ++y) {
      for (int x = 4; x <= 12; ++x) {
        state->setTile(0, x, y, grass);
        Colonize::MapTile l2{};
        l2.full = 0xF1u;
        state->setTile(2, x, y, l2);
      }
    }

    Colonize::UnitData founder{};
    founder.x = 6;
    founder.y = 6;
    founder.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    founder.owner = 1; // French
    founder.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    const int fIdx = state->addUnit(founder);
    const int cIdx = Viceroy::UnitActionSystem::executeFoundColony(*state, fIdx, "Quebec", &gameData);
    assert(cIdx >= 0);
    assert((state->getTile(1, 6, 6).full & 0x02u) == 0x02u);

    assert(Viceroy::Colony::abandonColony(cIdx, *state, 0));
    assert((state->getTile(1, 6, 6).full & 0x02u) == 0);
    assert((state->getTile(1, 6, 6).full & 0x01u) == 0x01u);
    assert(((state->getTile(2, 6, 6).full >> 4) & 0x0F) == 1);

    // Colony burned by Indians via CombatSystem clears 0x02 and resets Layer 2 to 0x0F
    Colonize::ColonyData burnCol{};
    burnCol.x = 10;
    burnCol.y = 10;
    burnCol.nation = 1;
    burnCol.population = 1;
    burnCol.profession[0] = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    burnCol.occupation[0] = 0;
    std::snprintf(burnCol.name, sizeof(burnCol.name), "Montreal");
    const int burnColIdx = state->addColony(burnCol);
    assert(burnColIdx >= 0);
    assert((state->getTile(1, 10, 10).full & 0x02u) == 0x02u);
    Colonize::MapTile l2Claim{};
    l2Claim.full = (1u << 4) | 0x01u;
    state->setTile(2, 10, 10, l2Claim);

    Colonize::UnitData attacker{};
    attacker.x = 9;
    attacker.y = 10;
    attacker.type = static_cast<uint8_t>(Colonize::UnitType::MountedWarrior);
    attacker.owner = 6;
    const int attIdx = state->addUnit(attacker);
    const auto odds = Viceroy::CombatSystem::calculateCombatOdds(
        *state, gameData, attIdx, -1, burnColIdx, -1);
    auto burnRes = Viceroy::CombatSystem::resolveCombat(
        *state, gameData, odds, true);
    assert(burnRes.burnedColony);
    assert((state->getTile(1, 10, 10).full & 0x02u) == 0);
    assert(((state->getTile(2, 10, 10).full >> 4) & 0x0F) == 0x0F);

    // removeTribe clears Layer 1 0x02
    Colonize::TribeData v{};
    v.x = 8;
    v.y = 8;
    v.nation = 4;
    v.population = 4;
    state->getTribes().push_back(v);
    state->updateSettlementLayer1Bit(8, 8);
    assert((state->getTile(1, 8, 8).full & 0x02u) == 0x02u);
    state->removeTribe(0);
    assert((state->getTile(1, 8, 8).full & 0x02u) == 0);
  }

  // 6. Save-time repair fixes stale 0x01, missing 0x01, ocean L2 0xF, and co-located ships
  {
    auto state = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Explorer, Colonize::Nation::Spanish, "Columbus", 20, 20, true);
    state->setGameData(&gameData);

    // Corrupt tile (3, 3): stale 0x01 with no unit
    Colonize::MapTile staleL1{};
    staleL1.full = 0x01;
    state->setTile(1, 3, 3, staleL1);

    // Two co-located ships with their own passengers at ocean tile (10, 10)
    Colonize::UnitData s1{};
    s1.x = 10; s1.y = 10;
    s1.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    s1.owner = 2;
    const int s1Idx = state->addUnit(s1);

    Colonize::UnitData p1{};
    p1.x = 10; p1.y = 10;
    p1.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    p1.owner = 2;
    p1.order = Viceroy::UnitActionSystem::kOrderSentry;
    const int p1Idx = state->addUnit(p1);
    assert(Viceroy::MovementSystem::boardUnitOntoShip(*state, gameData, p1Idx, s1Idx));

    Colonize::UnitData s2{};
    s2.x = 10; s2.y = 10;
    s2.type = static_cast<uint8_t>(Colonize::UnitType::Galleon);
    s2.owner = 2;
    const int s2Idx = state->addUnit(s2);

    Colonize::UnitData p2{};
    p2.x = 10; p2.y = 10;
    p2.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
    p2.owner = 2;
    p2.order = Viceroy::UnitActionSystem::kOrderSentry;
    const int p2Idx = state->addUnit(p2);
    assert(Viceroy::MovementSystem::boardUnitOntoShip(*state, gameData, p2Idx, s2Idx));

    // Break Layer 1 & Layer 2 on (10, 10) and clear dirty flag so saveGameToFile must auto-detect
    state->setTile(1, 10, 10, Colonize::MapTile{});
    Colonize::MapTile wildL2{};
    wildL2.full = 0xF0u;
    state->setTile(2, 10, 10, wildL2);
    state->markDosStatsDirty(false);
    assert(state->hasInvalidDosMapFlags());

    const std::string tmpSav = getTestArtifactPath("repaired_dos_flags.sav");
    auto saveRes = Viceroy::saveGameToFile(*state, tmpSav, &gameData, nullptr);
    assert(saveRes.status == Viceroy::SaveGameStatus::Success);

    auto reloaded = Viceroy::loadSaveGameFromFile(tmpSav);
    std::filesystem::remove(tmpSav);
    assert(reloaded.status == Viceroy::LoadSaveGameStatus::Success);
    assert(reloaded.gameState != nullptr);
    reloaded.gameState->setGameData(&gameData);
    assert(!reloaded.gameState->hasInvalidDosMapFlags());
    assert((reloaded.gameState->getTile(1, 3, 3).full & 0x01u) == 0);
    assert((reloaded.gameState->getTile(1, 10, 10).full & 0x01u) == 0x01u);
    assert(((reloaded.gameState->getTile(2, 10, 10).full >> 4) & 0x0F) == 2);

    auto s1Passengers = Viceroy::MovementSystem::getContainedUnits(*reloaded.gameState, gameData, s1Idx);
    auto s2Passengers = Viceroy::MovementSystem::getContainedUnits(*reloaded.gameState, gameData, s2Idx);
    assert(s1Passengers.size() == 1 && s1Passengers[0] == p1Idx);
    assert(s2Passengers.size() == 1 && s2Passengers[0] == p2Idx);
  }

  // 7. New Game generation + 5 AI turns + saveGameToFile produces valid DOS map flags
  {
    auto state = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Conquistador, Colonize::Nation::English, "Raleigh",
        Colonize::MAP_WIDTH, Colonize::MAP_HEIGHT, false);
    state->setGameData(&gameData);

    Viceroy::ClassicDosMapGenerator generator;
    Viceroy::MapGenParams params = generator.createRandomParams(
        Colonize::MAP_WIDTH, Colonize::MAP_HEIGHT, 12345u);
    generator.generate(*state, params, 12345u);
    Viceroy::TribePlacementSystem::populateTribes(*state, gameData, false, 12345u);
    Viceroy::NewGameSetupSystem::initializeEconomyAndRecruits(*state, gameData, 12345u);
    Viceroy::NewGameSetupSystem::initializeStartingExpeditions(*state, gameData, false, 12345u);

    Viceroy::AI::AITurnManager aiManager;
    for (int t = 0; t < 5; ++t) {
      Viceroy::TurnSystem::advanceTurn(*state, gameData, &aiManager, false, false);
    }

    const std::string tmpSav = getTestArtifactPath("new_game_5_turns.sav");
    auto saveRes = Viceroy::saveGameToFile(*state, tmpSav, &gameData, nullptr);
    assert(saveRes.status == Viceroy::SaveGameStatus::Success);

    auto reloaded = Viceroy::loadSaveGameFromFile(tmpSav);
    std::filesystem::remove(tmpSav);
    assert(reloaded.status == Viceroy::LoadSaveGameStatus::Success);
    assert(reloaded.gameState != nullptr);
    assert(!reloaded.gameState->hasInvalidDosMapFlags());
  }
}

TEST(test_side_panel_ship_passengers_and_unit_list_labels) {
  const std::string assetsDir = getTestAssetsPath();
  auto gameData = std::make_shared<Colonize::GameData>();
  assert(gameData->load(assetsDir));

  Viceroy::LabelManager labelManager;
  labelManager.loadFromTextFile(gameData->getLabels());

  // 1. Unit list label formatting against GameData + LabelManager
  {
    Colonize::UnitData u{};
    u.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    u.profession = static_cast<uint8_t>(Colonize::Profession::VeteranSoldier);
    assert(Viceroy::SidePanelWidget::formatUnitListLabel(u, gameData.get(), &labelManager) == "Veteran");

    u.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    assert(Viceroy::SidePanelWidget::formatUnitListLabel(u, gameData.get(), &labelManager).empty());

    u.profession = static_cast<uint8_t>(Colonize::Profession::ExpertFarmer);
    assert(Viceroy::SidePanelWidget::formatUnitListLabel(u, gameData.get(), &labelManager) == "Farmer");

    u = {};
    u.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
    u.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    u.setPioneerTools(100);
    assert(Viceroy::SidePanelWidget::formatUnitListLabel(u, gameData.get(), &labelManager) == "100 Tools");

    u.profession = static_cast<uint8_t>(Colonize::Profession::HardyPioneer);
    assert(Viceroy::SidePanelWidget::formatUnitListLabel(u, gameData.get(), &labelManager) == "Expert 100 Tools");

    u = {};
    u.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    u.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    assert(Viceroy::SidePanelWidget::formatUnitListLabel(u, gameData.get(), &labelManager) == "Colonist");

    u.profession = static_cast<uint8_t>(Colonize::Profession::IndenturedServant);
    assert(Viceroy::SidePanelWidget::formatUnitListLabel(u, gameData.get(), &labelManager) == "Ind. Servant");

    u = {};
    u.type = static_cast<uint8_t>(Colonize::UnitType::Scout);
    u.profession = static_cast<uint8_t>(Colonize::Profession::SeasonedScout);
    assert(Viceroy::SidePanelWidget::formatUnitListLabel(u, gameData.get(), &labelManager) == "Expert");

    u = {};
    u.type = static_cast<uint8_t>(Colonize::UnitType::Missionary);
    u.profession = static_cast<uint8_t>(Colonize::Profession::JesuitMissionary);
    assert(Viceroy::SidePanelWidget::formatUnitListLabel(u, gameData.get(), &labelManager) == "Expert");

    u = {};
    u.type = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
    u.profession = static_cast<uint8_t>(Colonize::Profession::VeteranDragoon);
    assert(Viceroy::SidePanelWidget::formatUnitListLabel(u, gameData.get(), &labelManager) == "Veteran");

    u = {};
    u.type = static_cast<uint8_t>(Colonize::UnitType::Treasure);
    u.profession = 15;
    assert(Viceroy::SidePanelWidget::formatUnitListLabel(u, gameData.get(), &labelManager) == "Gold 1500");

    u = {};
    u.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    assert(Viceroy::SidePanelWidget::formatUnitListLabel(u, gameData.get(), &labelManager) == "Caravel");

    u = {};
    u.type = static_cast<uint8_t>(Colonize::UnitType::Artillery);
    u.statusFlags = 0;
    assert(Viceroy::SidePanelWidget::formatUnitListLabel(u, gameData.get(), &labelManager) == "Artillery");
    u.setDamaged(true);
    assert(Viceroy::SidePanelWidget::formatUnitListLabel(u, gameData.get(), &labelManager) == "Damaged Artillery");
  }

  // 2. Software render SidePanelWidget at 2x scale (640x400) for active Caravel carrying passengers
  auto res = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
  assert(res.gameState != nullptr);
  auto &state = *res.gameState;

  int oceanX = -1;
  int oceanY = -1;
  for (int y = 5; y < state.getMapHeight() - 5 && oceanX < 0; ++y) {
    for (int x = 5; x < state.getMapWidth() - 5; ++x) {
      const uint8_t l0 = state.getTile(0, x, y).full;
      if ((l0 & Colonize::TerrainFeature::ForestMask) == Colonize::TerrainFeature::Sea &&
          state.getColonyAt(x, y) == nullptr && state.getTribeAt(x, y) == nullptr) {
        oceanX = x;
        oceanY = y;
        break;
      }
    }
  }
  assert(oceanX >= 0 && oceanY >= 0);

  state.getUnits().clear();
  for (int p = 0; p < Colonize::NUM_NATIONS; ++p) {
    state.setPlayerControl(p, (p == 0) ? Colonize::PlayerControl::Human : Colonize::PlayerControl::AI);
  }
  state.setYear(1492);
  state.setAutumn(false);
  state.setGold(Colonize::Nation::English, 1000);
  state.setTaxRate(Colonize::Nation::English, 0);
  state.getHeader().viewMode = 0;

  Colonize::UnitData caravel{};
  caravel.x = static_cast<uint8_t>(oceanX);
  caravel.y = static_cast<uint8_t>(oceanY);
  caravel.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
  caravel.owner = 0;
  caravel.order = static_cast<uint8_t>(Colonize::UnitOrder::None);
  caravel.moves = 0;
  caravel.holdsOccupied = 0;
  caravel.transportChain.prevUnitIdx = -1;
  caravel.transportChain.nextUnitIdx = 1;

  Colonize::UnitData soldier{};
  soldier.x = static_cast<uint8_t>(oceanX);
  soldier.y = static_cast<uint8_t>(oceanY);
  soldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
  soldier.owner = 0;
  soldier.profession = static_cast<uint8_t>(Colonize::Profession::VeteranSoldier);
  soldier.order = static_cast<uint8_t>(Colonize::UnitOrder::Sentry);
  soldier.transportChain.prevUnitIdx = 0;
  soldier.transportChain.nextUnitIdx = 2;

  Colonize::UnitData pioneer{};
  pioneer.x = static_cast<uint8_t>(oceanX);
  pioneer.y = static_cast<uint8_t>(oceanY);
  pioneer.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
  pioneer.owner = 0;
  pioneer.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
  pioneer.cargoHold[5] = 100;
  pioneer.order = static_cast<uint8_t>(Colonize::UnitOrder::Sentry);
  pioneer.transportChain.prevUnitIdx = 1;
  pioneer.transportChain.nextUnitIdx = -1;

  state.getUnits().push_back(caravel);
  state.getUnits().push_back(soldier);
  state.getUnits().push_back(pioneer);
  state.setActiveUnitIndex(0);

  SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, 640, 400, 32, SDL_PIXELFORMAT_RGBA32);
  assert(surface != nullptr);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
  assert(renderer != nullptr);

  Viceroy::AssetManager assetManager;
  assetManager.initialize(renderer, assetsDir);

  auto fontManager = std::make_shared<Viceroy::FontManager>();
  fontManager->setAssetsPath(assetsDir);
  fontManager->loadDefaultPalette();
  fontManager->loadStandardFonts();
  assetManager.setDefaultPalette(fontManager->getPalette());

  DummyTestScreen screen("SidePanelShipTest");
  screen.setRenderer(renderer);
  screen.setAssetManager(&assetManager);
  screen.setFontManager(fontManager);
  screen.setLabelManager(&labelManager);
  screen.setGameData(gameData);

  Viceroy::MapViewportWidget viewport(screen);
  viewport.setAssetsPath(assetsDir);
  viewport.bindGameState(state);
  viewport.initialize();

  Viceroy::SidePanelWidget sidePanel(screen, viewport);
  sidePanel.bindGameState(state);

  const auto greenRgb = fontManager->getPalette()->getColor(Viceroy::PaletteIndex::TextGreen);
  const auto goldRgb = fontManager->getPalette()->getColor(Viceroy::PaletteIndex::GoldEmphasis);
  const auto bgRgb = fontManager->getPalette()->getColor(Viceroy::PaletteIndex::BrownBorder);

  auto countColorInLocalRect = [&](const Colonize::Color &target, int lx0, int lx1, int ly0, int ly1) {
    SDL_LockSurface(surface);
    const uint32_t *pixels = static_cast<const uint32_t *>(surface->pixels);
    const int pitch = surface->pitch / sizeof(uint32_t);
    int count = 0;
    const int sx0 = (Viceroy::SidePanelWidget::kVirtualX + lx0) * 2;
    const int sx1 = (Viceroy::SidePanelWidget::kVirtualX + lx1) * 2;
    const int sy0 = (Viceroy::SidePanelWidget::kVirtualY + ly0) * 2;
    const int sy1 = (Viceroy::SidePanelWidget::kVirtualY + ly1) * 2;
    for (int y = sy0; y < sy1; ++y) {
      for (int x = sx0; x < sx1; ++x) {
        SDL_Color c;
        SDL_GetRGB(pixels[y * pitch + x], surface->format, &c.r, &c.g, &c.b);
        if (c.r == target.r && c.g == target.g && c.b == target.b) {
          ++count;
        }
      }
    }
    SDL_UnlockSurface(surface);
    return count;
  };

  auto countNonBgInLocalRect = [&](int lx0, int lx1, int ly0, int ly1) {
    SDL_LockSurface(surface);
    const uint32_t *pixels = static_cast<const uint32_t *>(surface->pixels);
    const int pitch = surface->pitch / sizeof(uint32_t);
    int count = 0;
    const int sx0 = (Viceroy::SidePanelWidget::kVirtualX + lx0) * 2;
    const int sx1 = (Viceroy::SidePanelWidget::kVirtualX + lx1) * 2;
    const int sy0 = (Viceroy::SidePanelWidget::kVirtualY + ly0) * 2;
    const int sy1 = (Viceroy::SidePanelWidget::kVirtualY + ly1) * 2;
    for (int y = sy0; y < sy1; ++y) {
      for (int x = sx0; x < sx1; ++x) {
        SDL_Color c;
        SDL_GetRGB(pixels[y * pitch + x], surface->format, &c.r, &c.g, &c.b);
        if (c.r != bgRgb.r || c.g != bgRgb.g || c.b != bgRgb.b) {
          ++count;
        }
      }
    }
    SDL_UnlockSurface(surface);
    return count;
  };

  // Pass A: Caravel carrying Veteran Soldier (Sentry) + Pioneer (100 Tools, Sentry), NO commodity cargo
  SDL_SetRenderDrawColor(renderer, bgRgb.r, bgRgb.g, bgRgb.b, 255);
  SDL_RenderClear(renderer);
  sidePanel.render(renderer);
  SDL_RenderPresent(renderer);

  saveSurfaceToPng(surface, "scratch/ship_sidepanel_verify.png");

  // No green "With:" label where "With:" used to be drawn (localY 103..110)
  assert(countColorInLocalRect(greenRgb, 2, 19, 103, 110) == 0);
  // Row 1 (Veteran Soldier): icon in localX 2..18, localY 103..119; gold text in localX 20..52, localY 103..119
  assert(countNonBgInLocalRect(2, 18, 103, 119) > 20);
  assert(countColorInLocalRect(goldRgb, 20, 52, 103, 119) > 20);
  // Row 2 (100 Tools Pioneer): icon in localX 2..18, localY 121..137; gold text in localX 20..52, localY 121..137
  assert(countNonBgInLocalRect(2, 18, 121, 137) > 20);
  assert(countColorInLocalRect(goldRgb, 20, 52, 121, 137) > 20);

  // Pass B: Caravel carrying 100 Sugar + Veteran Soldier (1 hold occupied)
  state.getUnits().resize(2);
  auto &shipWithCargo = state.getUnits()[0];
  shipWithCargo.holdsOccupied = 1;
  shipWithCargo.setCargoItem(0, static_cast<uint8_t>(Colonize::CargoType::Sugar));
  shipWithCargo.cargoHold[0] = 100;
  state.getUnits()[1].transportChain.nextUnitIdx = -1;

  SDL_SetRenderDrawColor(renderer, bgRgb.r, bgRgb.g, bgRgb.b, 255);
  SDL_RenderClear(renderer);
  sidePanel.render(renderer);
  SDL_RenderPresent(renderer);

  // "With:" row draws green text at localX 2..19, localY 103..112 and cargo icon at localX 20..34
  assert(countColorInLocalRect(greenRgb, 2, 19, 103, 112) > 5);
  assert(countNonBgInLocalRect(20, 35, 103, 115) > 10);
  // Carried Veteran Soldier renders vertically below the "With:" row (localY >= 115)
  assert(countNonBgInLocalRect(2, 18, 115, 132) > 20);
  assert(countColorInLocalRect(goldRgb, 20, 52, 115, 132) > 20);

  sidePanel.clearTextureCaches();
  viewport.clearTextureCaches();
  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

TEST(test_woodcut_plaque_font_colors_and_render) {
  const std::string assetsDir = getTestAssetsPath();
  SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, 640, 400, 32, SDL_PIXELFORMAT_RGBA32);
  assert(surface != nullptr);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
  assert(renderer != nullptr);

  Viceroy::AssetManager assetManager;
  assetManager.initialize(renderer, assetsDir);

  auto fontManager = std::make_shared<Viceroy::FontManager>();
  fontManager->setAssetsPath(assetsDir);
  fontManager->loadDefaultPalette();
  fontManager->loadStandardFonts();
  assetManager.setDefaultPalette(fontManager->getPalette());

  // 1. Verify plaque font palette mapping from NAMEPLAT.SS matches DOS setFontColors(-1, 0x5C, 0x5E, 0x5D)
  auto nameplatSheet = assetManager.loadSpriteSheet("NAMEPLAT.SS");
  assert(nameplatSheet != nullptr && nameplatSheet->data != nullptr && nameplatSheet->data->hasPalette());
  const auto colors = Viceroy::WoodcutScreen::resolvePlaqueFontColors(&nameplatSheet->data->getPalette(), nullptr);
  assert(colors.textColor.r == 117 && colors.textColor.g == 89 && colors.textColor.b == 36);
  assert(colors.highlightColor.r == 97 && colors.highlightColor.g == 64 && colors.highlightColor.b == 28);
  assert(colors.shadowColor.r == 44 && colors.shadowColor.g == 32 && colors.shadowColor.b == 12);

  // 2. Render WoodcutScreen(DiscoveryOfNewWorld) at 640x400 (scale 2.0f) and verify plaque pixels
  Viceroy::WoodcutScreen woodcutScreen(Viceroy::WoodcutEvent::DiscoveryOfNewWorld);
  woodcutScreen.setRenderer(renderer);
  woodcutScreen.setAssetManager(&assetManager);
  woodcutScreen.setFontManager(fontManager);
  woodcutScreen.setPalette(fontManager->getPalette());
  woodcutScreen.setAssetsPath(assetsDir);
  woodcutScreen.onEnter();

  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  woodcutScreen.render(renderer);
  SDL_RenderPresent(renderer);

  saveSurfaceToPng(surface, "scratch/woodcut_plaque_verify.png");

  auto countColorInVirtualRect = [&](uint8_t r, uint8_t g, uint8_t b, int vx0, int vx1, int vy0, int vy1) {
    SDL_LockSurface(surface);
    const uint32_t *pixels = static_cast<const uint32_t *>(surface->pixels);
    const int pitch = surface->pitch / sizeof(uint32_t);
    int count = 0;
    for (int y = vy0 * 2; y < vy1 * 2; ++y) {
      for (int x = vx0 * 2; x < vx1 * 2; ++x) {
        SDL_Color c;
        SDL_GetRGB(pixels[y * pitch + x], surface->format, &c.r, &c.g, &c.b);
        if (c.r == r && c.g == g && c.b == b) {
          ++count;
        }
      }
    }
    SDL_UnlockSurface(surface);
    return count;
  };

  assert(countColorInVirtualRect(44, 32, 12, 60, 260, 165, 172) > 200);
  assert(countColorInVirtualRect(97, 64, 28, 60, 260, 165, 172) > 200);
  assert(countColorInVirtualRect(117, 89, 36, 60, 260, 165, 172) > 50);

  const auto wrongHighlight = fontManager->getPalette()->getColor(Viceroy::PaletteIndex::BrownHighlight);
  assert(countColorInVirtualRect(wrongHighlight.r, wrongHighlight.g, wrongHighlight.b, 60, 260, 165, 172) == 0);

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

TEST(test_playtest_fixes_goto_port_and_edge_scroll) {
  // 1. MapCameraController edge-scroll stops when mouse leaves window or is out of bounds
  {
    Viceroy::MapCameraController camera;
    camera.centerOnTile(25, 30, 0, Colonize::MAP_WIDTH, Colonize::MAP_HEIGHT);
    const float initialX = camera.getScrollTileX();
    const float initialY = camera.getScrollTileY();
    assert(initialX > 1.0f && initialY > 1.0f);

    // Default state: mouse not in window -> no auto-scroll even at left edge
    camera.setMouseScreenPos(0, 100);
    camera.updateAutoScroll(0.25f, 0, 640, 400, Colonize::MAP_WIDTH, Colonize::MAP_HEIGHT);
    assert(camera.getScrollTileX() == initialX);
    assert(camera.getScrollTileY() == initialY);

    // Mouse enters window at left edge -> scrolls left
    camera.setMouseInWindow(true);
    camera.updateAutoScroll(0.25f, 0, 640, 400, Colonize::MAP_WIDTH, Colonize::MAP_HEIGHT);
    const float scrolledX = camera.getScrollTileX();
    assert(scrolledX < initialX);

    // Mouse leaves window -> stops scrolling immediately
    camera.setMouseInWindow(false);
    camera.updateAutoScroll(0.25f, 0, 640, 400, Colonize::MAP_WIDTH, Colonize::MAP_HEIGHT);
    assert(camera.getScrollTileX() == scrolledX);

    // Out-of-bounds coordinates do not scroll even if flag is true
    camera.setMouseInWindow(true);
    camera.setMouseScreenPos(-5, 100);
    camera.updateAutoScroll(0.25f, 0, 640, 400, Colonize::MAP_WIDTH, Colonize::MAP_HEIGHT);
    assert(camera.getScrollTileX() == scrolledX);
    camera.setMouseScreenPos(645, 100);
    camera.updateAutoScroll(0.25f, 0, 640, 400, Colonize::MAP_WIDTH, Colonize::MAP_HEIGHT);
    assert(camera.getScrollTileX() == scrolledX);
  }

  // 2. GameScreen SDL_WINDOWEVENT_LEAVE clears mouse-in-window, and 'G' opens SAILPORT / TRAVELPLACE
  {
    const std::string assetsDir = getTestAssetsPath();
    auto gameData = std::make_shared<Colonize::GameData>();
    assert(gameData->load(assetsDir));

    Colonize::TextParser textParser;
    auto gameText = textParser.parseFile(assetsDir + "GAME.TXT");

    Viceroy::DialogManager dialogManager;
    dialogManager.loadFromTextFile(gameText);
    Viceroy::LabelManager labelManager;
    labelManager.loadFromTextFile(gameData->getLabels());

    auto res = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
    assert(res.status == Viceroy::LoadSaveGameStatus::Success && res.gameState != nullptr);

    auto &gs = *res.gameState;
    const int humanNation = gs.getHumanPlayerIndex();
    assert(humanNation >= 0);

    // Ensure a friendly ship and a friendly land unit exist for humanNation
    int shipIdx = -1;
    int landIdx = -1;
    for (size_t i = 0; i < gs.getUnits().size(); ++i) {
      const auto &u = gs.getUnits()[i];
      if (u.type == 0xFF || u.owner != static_cast<uint8_t>(humanNation) || u.isInEuropeOrTransit()) {
        continue;
      }
      if (Viceroy::MovementSystem::isNavalUnit(*gameData, u.type)) {
        if (shipIdx < 0) shipIdx = static_cast<int>(i);
      } else {
        if (landIdx < 0) landIdx = static_cast<int>(i);
      }
    }
    if (shipIdx < 0) {
      Colonize::UnitData ship{};
      ship.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
      ship.owner = static_cast<uint8_t>(humanNation);
      ship.x = 50;
      ship.y = 35;
      shipIdx = gs.addUnit(ship);
    }
    assert(shipIdx >= 0 && landIdx >= 0);

    SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, 640, 400, 32, SDL_PIXELFORMAT_RGBA32);
    assert(surface != nullptr);
    SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
    assert(renderer != nullptr);

    Viceroy::AssetManager assetManager;
    assetManager.initialize(renderer, assetsDir);
    auto fontManager = std::make_shared<Viceroy::FontManager>();
    fontManager->setAssetsPath(assetsDir);
    fontManager->loadDefaultPalette();
    fontManager->loadStandardFonts();
    assetManager.setDefaultPalette(fontManager->getPalette());

    Viceroy::DialogRenderer dialogRenderer(renderer, 640, 400);
    Viceroy::GameScreen gameScreen(std::move(res.gameState));
    gameScreen.setRenderer(renderer);
    gameScreen.setDialogManager(&dialogManager);
    gameScreen.setDialogRenderer(&dialogRenderer);
    gameScreen.setLabelManager(&labelManager);
    gameScreen.setAssetManager(&assetManager);
    gameScreen.setGameData(gameData);
    gameScreen.setFontManager(fontManager);
    gameScreen.setPalette(fontManager->getPalette());
    gameScreen.setAssetsPath(assetsDir);
    gameScreen.onEnter();

    SDL_Event esc{};
    esc.type = SDL_KEYDOWN;
    esc.key.keysym.sym = SDLK_ESCAPE;
    if (gameScreen.hasActiveDialog()) {
      gameScreen.handleEvent(esc);
    }

    // Motion enters window, SDL_WINDOWEVENT_LEAVE clears mouse-in-window flag
    SDL_Event motion{};
    motion.type = SDL_MOUSEMOTION;
    motion.motion.x = 2;
    motion.motion.y = 100;
    gameScreen.handleEvent(motion);
    assert(gameScreen.getSidePanel().getViewport().getCameraController().isMouseInWindow());

    SDL_Event leave{};
    leave.type = SDL_WINDOWEVENT;
    leave.window.event = SDL_WINDOWEVENT_LEAVE;
    gameScreen.handleEvent(leave);
    assert(!gameScreen.getSidePanel().getViewport().getCameraController().isMouseInWindow());

    // Pressing 'G' with an active ship opens SAILPORT dialog
    gameScreen.getGameState()->getHeader().viewMode = 0;
    gameScreen.getGameState()->setActiveUnitIndex(shipIdx);
    SDL_Event keyG{};
    keyG.type = SDL_KEYDOWN;
    keyG.key.keysym.sym = SDLK_g;
    keyG.key.keysym.mod = KMOD_NONE;
    gameScreen.handleEvent(keyG);
    assert(gameScreen.getActiveDialog() != nullptr);
    assert(gameScreen.getActiveDialog()->getName() == "SAILPORT");

    // Dismiss dialog via Escape, then press 'G' with an active land unit -> opens TRAVELPLACE
    gameScreen.handleEvent(esc);
    assert(gameScreen.getActiveDialog() == nullptr);

    gameScreen.getGameState()->setActiveUnitIndex(landIdx);
    gameScreen.handleEvent(keyG);
    assert(gameScreen.getActiveDialog() != nullptr);
    assert(gameScreen.getActiveDialog()->getName() == "TRAVELPLACE");

    gameScreen.onExit();
    SDL_DestroyRenderer(renderer);
    SDL_FreeSurface(surface);
  }
}

void run_save_game_loader_tests() {
  test_load_save_game_valid_file_runner r1;
  test_load_save_game_nonexistent_file_runner r2;
  test_load_save_game_invalid_format_runner r3;
  test_create_load_confirmation_dialog_placeholders_runner r4;
  test_enumerate_save_slots_and_create_load_dialog_runner r5;
  test_screen_manager_set_root_screen_runner r6;
  test_map_viewport_right_click_select_and_center_runner r7;
  test_map_viewport_selection_blink_runner r8;
  test_mini_map_geometry_and_bounds_runner r9;
  test_mini_map_click_and_scroll_runner r10;
  test_mini_map_zoom_viewport_indicator_runner r11;
  test_game_screen_escape_does_not_nudge_viewport_runner r12;
  test_new_game_screen_subscreens_receive_renderer_runner r13;
  test_game_screen_side_panel_season_year_gold_tax_runner r14;
  test_unit_sprite_index_mapping_runner r15;
  test_artillery_damaged_flag_and_display_name_runner r15b;
  test_unit_nation_color_and_order_shortcut_runner r16;
  test_unit_badge_native_offsets_runner r16b;
  test_unit_mouse_click_selection_and_cycle_runner r17;
  test_map_viewport_render_units_runner r18;
  test_unit_right_click_deselection_runner r19;
  test_unit_drop_shadow_rendering_runner r20;
  test_colony_cargo_display_selection_and_icons_runner r21;
  test_entity_renderer_colony_village_and_units_runner r22;
  test_tile_selection_deselection_and_sidebar_rendering_runner r23;
  test_map_viewport_road_layering_above_mountains_and_resources_runner r24;
  test_side_panel_vertical_divider_bounds_runner r25;
  test_in_game_load_save_game_rebinding_and_render_runner r26;
  test_game_state_remove_unit_active_unit_and_transport_chain_runner r27;
  test_music_picker_dialog_mappings_and_subdialogs_runner r28;
  test_colony_screen_lifecycle_and_cycling_runner r29;
  test_colony_screen_events_runner r30;
  test_gamescreen_click_colony_interaction_runner r31;
  test_colony_screen_render_to_png_runner r32;
  test_inspect_colony_assets_runner r33;
  test_colony_model_yield_and_turn_production_runner r34;
  test_colony_dock_units_and_cargo_runner r35;
  test_colony_screen_unit_bounding_box_runner r36;
  test_recife_colony_screen_runner r_recife;
  test_recife_master_carpenter_and_food_deficit_runner r_carpenter;
  test_bahia_fort_and_always_show_numbers_mode_runner r_bahia;
  test_fog_of_war_sprite_and_edge_blending_runner r37;
  test_tile_unit_selection_dialog_runner r_tile_units;
  test_render_load_and_message_boxes_to_png_runner r38;
  test_trois_rivieres_layout_and_yields_runner r_tr;
  test_vlissingen_colony03_runner r_vlissingen;
  test_new_amsterdam_colony03_runner r_na;
  test_colony07_indian_villages_render_runner r_col07;
  test_jamestown_colony07_runner r_jamestown;
  test_plymouth_colony07_runner r_plymouth;
  test_side_panel_relative_layout_and_aspect_ratios_runner r_side_rel;
  test_tile_renderer_resource_rect_and_dos_colony_icons_runner r_dos_icons;
  test_water_color_cycling_and_map_animation_runner r_water_cycle;
  test_side_panel_end_of_turn_rendering_and_hit_test_runner r_end_turn;
  test_binary_identical_dos_roundtrip_runner r_bin_roundtrip;
  test_dynamic_large_map_save_roundtrip_runner r_large_map;
  test_save_game_dialog_and_slots_runner r_save_dlg;
  test_save_game_rejects_corrupt_header_bounds_runner r_bad_hdr;
  test_dos_save_map_flags_and_tile_chains_runner r_dos_flags;
  test_screen_manager_push_and_pop_ordering_runner r_push_pop;
  test_side_panel_ship_passengers_and_unit_list_labels_runner r_ship_passengers;
  test_woodcut_plaque_font_colors_and_render_runner r_woodcut_plaque;
  test_playtest_fixes_goto_port_and_edge_scroll_runner r_playtest_fixes;
}
