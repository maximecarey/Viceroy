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

void run_save_game_loader_tests() {
    test_load_save_game_valid_file_runner r1;
    test_load_save_game_nonexistent_file_runner r2;
    test_load_save_game_invalid_format_runner r3;
    test_create_load_confirmation_dialog_placeholders_runner r4;
    test_enumerate_save_slots_and_create_load_dialog_runner r5;
    test_screen_manager_set_root_screen_runner r6;
    test_map_viewport_right_click_select_and_center_runner r7;
    test_map_viewport_selection_blink_runner r8;
}


