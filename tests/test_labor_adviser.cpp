#include "screens/LaborAdviserScreen.h"
#include "game/GameState.h"
#include "colonize/GameData.h"
#include <cassert>
#include <iostream>
#include <filesystem>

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

static void setSingleHumanPlayer(GameState &state, int humanNation) {
    for (int i = 0; i < 4; ++i) {
        state.setPlayerControl(i, Colonize::PlayerControl::AI);
    }
    state.setPlayerControl(humanNation, Colonize::PlayerControl::Human);
}

void testLaborCountsAndZoom() {
    auto gameData = loadGameData();
    GameState state;
    setSingleHumanPlayer(state, 0);

    // Add colony with 1 Master Distiller (prof 9) and 2 Master Carpenters (prof 13)
    Colonize::ColonyData col{};
    col.nation = 0;
    std::snprintf(col.name, sizeof(col.name), "New Amsterdam");
    col.population = 3;
    col.profession[0] = 9;  // Master Distiller
    col.profession[1] = 13; // Master Carpenter
    col.profession[2] = 13; // Master Carpenter
    state.getColonies().push_back(col);

    // Add map unit: 1 Veteran Soldier (prof 21)
    Colonize::UnitData soldier{};
    soldier.owner = 0;
    soldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    soldier.profession = 21; // Veteran Soldier
    soldier.x = 10; soldier.y = 15;
    state.addUnit(soldier);

    int zoomedColony = -1;
    int zoomedUnit = -1;

    LaborAdviserScreen screen(
        state,
        &gameData,
        [&](int cIdx) { zoomedColony = cIdx; },
        [&](int uIdx) { zoomedUnit = uIdx; }
    );
    screen.onEnter();

    // 1. Test Key down Escape/Return/F4 exits from main screen
    SDL_Event escEv{};
    escEv.type = SDL_KEYDOWN;
    escEv.key.keysym.sym = SDLK_ESCAPE;
    assert(screen.handleEvent(escEv) == ScreenResult::PopScreen);

    SDL_Event f4Ev{};
    f4Ev.type = SDL_KEYDOWN;
    f4Ev.key.keysym.sym = SDLK_F4;
    assert(screen.handleEvent(f4Ev) == ScreenResult::PopScreen);

    // 2. Test OK Button click at (300, 190) from main screen
    SDL_Event okClick{};
    okClick.type = SDL_MOUSEBUTTONDOWN;
    okClick.button.button = SDL_BUTTON_LEFT;
    okClick.button.x = 300;
    okClick.button.y = 190;
    assert(screen.handleEvent(okClick) == ScreenResult::PopScreen);

    // 3. Test clicking on an empty profession (Expert Farmers at col 0, row 0: x=14, y=26)
    SDL_Event emptyClick{};
    emptyClick.type = SDL_MOUSEBUTTONDOWN;
    emptyClick.button.button = SDL_BUTTON_LEFT;
    emptyClick.button.x = 20;
    emptyClick.button.y = 30;
    assert(screen.handleEvent(emptyClick) == ScreenResult::Continue);
    assert(screen.getSelectedProfession() == 0); // Expert Farmers detail screen opened!

    // In detail screen, Escape returns to main screen
    assert(screen.handleEvent(escEv) == ScreenResult::Continue);
    assert(screen.getSelectedProfession() == -1); // Returned to main screen!

    // In detail screen, OK click returns to main screen
    assert(screen.handleEvent(emptyClick) == ScreenResult::Continue);
    assert(screen.getSelectedProfession() == 0);
    assert(screen.handleEvent(okClick) == ScreenResult::Continue);
    assert(screen.getSelectedProfession() == -1); // Returned to main screen!

    // 4. Test clicking on Master Carpenters (col 1, row 5: x=119, y=26 + 5*18 = 116)
    SDL_Event carpClick{};
    carpClick.type = SDL_MOUSEBUTTONDOWN;
    carpClick.button.button = SDL_BUTTON_LEFT;
    carpClick.button.x = 130;
    carpClick.button.y = 120;
    assert(screen.handleEvent(carpClick) == ScreenResult::Continue);
    assert(screen.getSelectedProfession() == 13); // Master Carpenters

    // Click on colony at bottom (New Amsterdam at x=10, y=67)
    SDL_Event colClick{};
    colClick.type = SDL_MOUSEBUTTONDOWN;
    colClick.button.button = SDL_BUTTON_LEFT;
    colClick.button.x = 10;
    colClick.button.y = 67;
    assert(screen.handleEvent(colClick) == ScreenResult::PopScreen);
    assert(zoomedColony == 0);

    // Reset and test zoom to map unit (Veteran Soldier at col 2, row 2: x=224, y=26 + 2*18 = 62)
    screen.setSelectedProfession(-1);
    SDL_Event soldierClick{};
    soldierClick.type = SDL_MOUSEBUTTONDOWN;
    soldierClick.button.button = SDL_BUTTON_LEFT;
    soldierClick.button.x = 230;
    soldierClick.button.y = 65;
    assert(screen.handleEvent(soldierClick) == ScreenResult::Continue);
    assert(screen.getSelectedProfession() == 21);

    // Click "On Mapboard" (x=180, y=34)
    SDL_Event mapClick{};
    mapClick.type = SDL_MOUSEBUTTONDOWN;
    mapClick.button.button = SDL_BUTTON_LEFT;
    mapClick.button.x = 180;
    mapClick.button.y = 34;
    assert(screen.handleEvent(mapClick) == ScreenResult::PopScreen);
    assert(zoomedUnit == 0);

    std::cout << "[PASS] testLaborCountsAndZoom" << std::endl;
}

int main() {
    testLaborCountsAndZoom();
    std::cout << "All LaborAdviserScreen unit tests passed!" << std::endl;
    return 0;
}

