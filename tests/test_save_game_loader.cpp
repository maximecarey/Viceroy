#include <iostream>
#include <cassert>
#include <fstream>
#include <string>
#include <vector>

#include "SaveGameLoader.h"
#include "GameState.h"
#include "Dialog.h"
#include "Screen.h"
#include "MapViewportWidget.h"
#include "MiniMapWidget.h"
#include "colonize/TextParser.h"

extern int gTestsRun;
extern int gTestsPassed;

#define TEST(name) \
    void name(); \
    struct name##_runner { \
        name##_runner() { \
            gTestsRun++; \
            try { \
                name(); \
                gTestsPassed++; \
                std::cout << "[PASS] " << #name << "\n"; \
            } catch (const std::exception& e) { \
                std::cerr << "[FAIL] " << #name << ": " << e.what() << "\n"; \
            } catch (...) { \
                std::cerr << "[FAIL] " << #name << ": unknown exception\n"; \
            } \
        } \
    }; \
    void name()

namespace {

std::string getTestAssetsPath() {
    const std::vector<std::string> candidates = {
        "assets/",
        "../assets/",
        "../../assets/",
        "build/assets/"
    };
    for (const auto& candidate : candidates) {
        std::ifstream test(candidate + "COLONY00.SAV");
        if (test.is_open()) {
            return candidate;
        }
    }
    return "assets/";
}

} // namespace

TEST(test_load_save_game_valid_file) {
    std::string assetsDir = getTestAssetsPath();
    auto result = Viceroy::loadSaveGameFromFile(assetsDir + "COLONY00.SAV");
    assert(result.status == Viceroy::LoadSaveGameStatus::Success);
    assert(result.gameState != nullptr);
    assert(result.filename == "COLONY00.SAV");
    assert(result.gameState->getYear() >= 1492);
}

TEST(test_load_save_game_nonexistent_file) {
    std::string assetsDir = getTestAssetsPath();
    auto result = Viceroy::loadSaveGameFromFile(assetsDir + "NON_EXISTENT_FILE_XYZ.SAV");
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
        dialogManager,
        Viceroy::LoadSaveGameStatus::Success,
        "COLONY00.SAV"
    );
    assert(dialogGood != nullptr);
    assert(dialogGood->getName() == "LOADGOOD");
    auto processedLinesGood = dialogGood->getProcessedLines();
    assert(!processedLinesGood.empty());
    bool foundGoodFilename = false;
    for (const auto& line : processedLinesGood) {
        for (const auto& span : line.spans) {
            if (span.text.find("COLONY00.SAV") != std::string::npos) {
                foundGoodFilename = true;
            }
        }
    }
    assert(foundGoodFilename && "Filename placeholder %STRING0 must be replaced in LOADGOOD");

    // 2. InvalidFormat -> LOADNOT
    auto dialogNot = Viceroy::createLoadConfirmationDialog(
        dialogManager,
        Viceroy::LoadSaveGameStatus::InvalidFormat,
        "COLONY01.SAV"
    );
    assert(dialogNot != nullptr);
    assert(dialogNot->getName() == "LOADNOT");
    auto processedLinesNot = dialogNot->getProcessedLines();
    assert(!processedLinesNot.empty());
    bool foundNotFilename = false;
    for (const auto& line : processedLinesNot) {
        for (const auto& span : line.spans) {
            if (span.text.find("COLONY01.SAV") != std::string::npos) {
                foundNotFilename = true;
            }
        }
    }
    assert(foundNotFilename && "Filename placeholder %STRING0 must be replaced in LOADNOT");

    // 3. Error -> LOADERROR
    auto dialogError = Viceroy::createLoadConfirmationDialog(
        dialogManager,
        Viceroy::LoadSaveGameStatus::Error,
        "COLONY02.SAV"
    );
    assert(dialogError != nullptr);
    assert(dialogError->getName() == "LOADERROR");
    auto processedLinesError = dialogError->getProcessedLines();
    assert(!processedLinesError.empty());
    bool foundErrorFilename = false;
    for (const auto& line : processedLinesError) {
        for (const auto& span : line.spans) {
            if (span.text.find("COLONY02.SAV") != std::string::npos) {
                foundErrorFilename = true;
            }
        }
    }
    assert(foundErrorFilename && "Filename placeholder %STRING0 must be replaced in LOADERROR");
}

TEST(test_enumerate_save_slots_and_create_load_dialog) {
    std::string assetsDir = getTestAssetsPath();
    auto slots = Viceroy::enumerateSaveSlots(assetsDir, nullptr, nullptr);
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
    Viceroy::ScreenResult handleEvent(const SDL_Event&) override { return Viceroy::ScreenResult::Continue; }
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
    auto* screenCPtr = screenC.get();
    manager.setRootScreen(std::move(screenC));
    manager.applyPendingTransitions();

    assert(manager.getCurrentScreen() == screenCPtr);
    assert(screenCPtr->entered);

    // Popping root screen should leave stack empty (no ScreenA or ScreenB beneath)
    assert(manager.popScreen() == true);
    manager.applyPendingTransitions();
    assert(manager.getCurrentScreen() == nullptr);
}

TEST(test_map_viewport_right_click_select_and_center) {
    std::string assetsDir = getTestAssetsPath();
    auto result = Viceroy::loadSaveGameFromFile(assetsDir + "COLONY00.SAV");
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
    auto result = Viceroy::loadSaveGameFromFile(assetsDir + "COLONY00.SAV");
    assert(result.status == Viceroy::LoadSaveGameStatus::Success);
    assert(result.gameState != nullptr);

    Viceroy::MapViewportWidget viewport;
    viewport.bindGameState(*result.gameState);
    viewport.initialize();

    Viceroy::MiniMapWidget miniMap;
    miniMap.bindGameState(*result.gameState);

    // Initial click outside mini-map interior (e.g. at virtual x=100, y=100)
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
    int expectedTileX = miniMap.getMiniScrollX() + (280 - Viceroy::MiniMapWidget::kInteriorX);
    int expectedTileY = miniMap.getMiniScrollY() + (25 - Viceroy::MiniMapWidget::kInteriorY);
    // Viewport camera center should match expected target
    float vpCenterX = viewport.getScrollTileX() + viewport.getVisibleTilesW() / 2.0f;
    float vpCenterY = viewport.getScrollTileY() + viewport.getVisibleTilesH() / 2.0f;
    assert(std::abs(vpCenterX - static_cast<float>(expectedTileX)) <= 1.0f);
    assert(std::abs(vpCenterY - static_cast<float>(expectedTileY)) <= 1.0f);
    assert(miniMap.isDragging() == true);

    // Dragging motion: move mouse to x=290, y=30
    SDL_Event dragEvent{};
    dragEvent.type = SDL_MOUSEMOTION;
    dragEvent.motion.x = 290;
    dragEvent.motion.y = 30;
    assert(miniMap.handleEvent(dragEvent, 1.0f, 1.0f, viewport) == true);

    int expectedDragX = miniMap.getMiniScrollX() + (290 - Viceroy::MiniMapWidget::kInteriorX);
    int expectedDragY = miniMap.getMiniScrollY() + (30 - Viceroy::MiniMapWidget::kInteriorY);
    float vpDragCenterX = viewport.getScrollTileX() + viewport.getVisibleTilesW() / 2.0f;
    float vpDragCenterY = viewport.getScrollTileY() + viewport.getVisibleTilesH() / 2.0f;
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
}

TEST(test_mini_map_zoom_viewport_indicator) {
    std::string assetsDir = getTestAssetsPath();
    auto result = Viceroy::loadSaveGameFromFile(assetsDir + "COLONY00.SAV");
    assert(result.status == Viceroy::LoadSaveGameStatus::Success);
    assert(result.gameState != nullptr);

    Viceroy::MapViewportWidget viewport;
    viewport.bindGameState(*result.gameState);
    viewport.initialize();

    // At zoom 0 (16px native tile): 240 / 16 = 15 tiles wide, 193 / 16 = ~12.06 tiles high
    result.gameState->setZoomLevel(0);
    assert(std::abs(viewport.getVisibleTilesW() - 15.0f) < 0.01f);
    assert(std::abs(viewport.getVisibleTilesH() - (193.0f / 16.0f)) < 0.01f);

    // At zoom 1 (8px native tile): 240 / 8 = 30 tiles wide, 193 / 8 = ~24.125 tiles high
    result.gameState->setZoomLevel(1);
    assert(std::abs(viewport.getVisibleTilesW() - 30.0f) < 0.01f);
    assert(std::abs(viewport.getVisibleTilesH() - (193.0f / 8.0f)) < 0.01f);

    // At zoom 2 (4px native tile): 240 / 4 = 60 tiles wide, 193 / 4 = ~48.25 tiles high
    result.gameState->setZoomLevel(2);
    assert(std::abs(viewport.getVisibleTilesW() - 60.0f) < 0.01f);
    assert(std::abs(viewport.getVisibleTilesH() - (193.0f / 4.0f)) < 0.01f);

    // At zoom 3 (2px native tile): 240 / 2 = 120 tiles wide, 193 / 2 = ~96.5 tiles high
    result.gameState->setZoomLevel(3);
    assert(std::abs(viewport.getVisibleTilesW() - 120.0f) < 0.01f);
    assert(std::abs(viewport.getVisibleTilesH() - (193.0f / 2.0f)) < 0.01f);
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
}


