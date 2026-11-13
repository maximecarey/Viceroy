#include "game/CongressSystem.h"
#include "screens/CongressScreen.h"
#include "game/TurnSystem.h"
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

void testElectionCurve() {
    GameState state;
    setSingleHumanPlayer(state, 0);

    // Test Discoverer (D = 0)
    state.setDifficulty(Colonize::Difficulty::Discoverer);
    state.setYear(1492);
    state.setFoundingFatherCount(Colonize::Nation::English, 0);

    // 1st father: (1 * 48 + 1) / 2 = 24
    int req0 = CongressSystem::calculateBellsRequired(state, Colonize::Nation::English);
    assert(req0 == 24);

    // 2nd father: (2 * 48 + 1) = 97
    state.setFoundingFatherCount(Colonize::Nation::English, 1);
    int req1 = CongressSystem::calculateBellsRequired(state, Colonize::Nation::English);
    assert(req1 == 97);

    // 3rd father: (3 * 48 + 1) = 145
    state.setFoundingFatherCount(Colonize::Nation::English, 2);
    int req2 = CongressSystem::calculateBellsRequired(state, Colonize::Nation::English);
    assert(req2 == 145);

    // Test Viceroy difficulty (D = 4)
    state.setDifficulty(Colonize::Difficulty::Viceroy);
    state.setFoundingFatherCount(Colonize::Nation::English, 0);
    // S = (4 + 3) * 16 = 112 -> 1st father = (112 + 1) / 2 = 56
    int reqV0 = CongressSystem::calculateBellsRequired(state, Colonize::Nation::English);
    assert(reqV0 == 56);

    // 2nd father: 2 * 112 + 1 = 225
    state.setFoundingFatherCount(Colonize::Nation::English, 1);
    int reqV1 = CongressSystem::calculateBellsRequired(state, Colonize::Nation::English);
    assert(reqV1 == 225);

    // Year scaling test: Year >= 1600 (+50% to scale)
    state.setYear(1600);
    state.setFoundingFatherCount(Colonize::Nation::English, 1);
    // S = 112 + 56 = 168 -> 2 * 168 + 1 = 337
    int reqYear1600 = CongressSystem::calculateBellsRequired(state, Colonize::Nation::English);
    assert(reqYear1600 == 337);

    std::cout << "[PASS] testElectionCurve" << std::endl;
}

void testNominationAndElection() {
    auto gameData = loadGameData();

    GameState state;
    setSingleHumanPlayer(state, 0);
    state.setDifficulty(Colonize::Difficulty::Conquistador);

    auto candidates = CongressSystem::getEligibleCandidates(state, Colonize::Nation::English, gameData);
    assert(!candidates.empty());
    assert(candidates.size() <= 5);

    // Verify candidates are unowned
    for (auto c : candidates) {
        assert(state.getFoundingFatherOwner(c) == -1);
    }

    // Nominate first candidate
    auto chosen = candidates.front();
    CongressSystem::nominateCandidate(state, Colonize::Nation::English, chosen);
    assert(state.getNation(0).nextFoundingFather == static_cast<int16_t>(chosen));
    assert(!CongressSystem::isNominationNeeded(state, Colonize::Nation::English));

    // Elect father
    CongressSystem::electFather(state, Colonize::Nation::English, chosen, gameData);
    assert(state.hasFoundingFather(0, chosen));
    assert(state.getFoundingFatherCount(Colonize::Nation::English) == 1);
    assert(state.getLibertyBellsTotal(Colonize::Nation::English) == 0);
    assert(state.getNation(0).nextFoundingFather == -1);
    assert(CongressSystem::isNominationNeeded(state, Colonize::Nation::English));

    std::cout << "[PASS] testNominationAndElection" << std::endl;
}

void testImmediateTraits() {
    auto gameData = loadGameData();

    GameState state;
    setSingleHumanPlayer(state, 0);

    // 1. Jakob Fugger clears boycotts
    state.getNation(0).boycottBitmap = 0xFFFF;
    CongressSystem::electFather(state, Colonize::Nation::English, Colonize::FoundingFatherId::JakobFugger, gameData);
    assert(state.getNation(0).boycottBitmap == 0);

    // 2. John Paul Jones grants free Frigate
    size_t unitCountBefore = state.getUnits().size();
    CongressSystem::electFather(state, Colonize::Nation::English, Colonize::FoundingFatherId::JohnPaulJones, gameData);
    assert(state.getUnits().size() == unitCountBefore + 1);
    assert(state.getUnits().back().type == static_cast<uint8_t>(Colonize::UnitType::Frigate));

    // 3. Bartolome de Las Casas converts Indian converts to free colonists
    Colonize::ColonyData col{};
    col.nation = 0;
    col.population = 3;
    col.profession[0] = static_cast<uint8_t>(Colonize::Profession::IndianConvert);
    col.profession[1] = static_cast<uint8_t>(Colonize::Profession::IndianConvert);
    col.profession[2] = static_cast<uint8_t>(Colonize::Profession::ExpertFarmer);
    state.getColonies().push_back(col);

    CongressSystem::electFather(state, Colonize::Nation::English, Colonize::FoundingFatherId::BartolomeDeLasCasas, gameData);
    assert(state.getColonies().back().profession[0] == static_cast<uint8_t>(Colonize::Profession::FreeColonist));
    assert(state.getColonies().back().profession[1] == static_cast<uint8_t>(Colonize::Profession::FreeColonist));
    assert(state.getColonies().back().profession[2] == static_cast<uint8_t>(Colonize::Profession::ExpertFarmer));

    std::cout << "[PASS] testImmediateTraits" << std::endl;
}

void testCongressScreenTransitions() {
    auto gameData = loadGameData();
    GameState state;
    setSingleHumanPlayer(state, 0);

    CongressScreen screen(state, &gameData);
    screen.onEnter();

    // Mode 1: Initially in ActivitiesReport mode
    assert(screen.getMode() == CongressScreenMode::ActivitiesReport);

    // Pressing any key transitions to CongressRoom
    SDL_Event keyEv{};
    keyEv.type = SDL_KEYDOWN;
    keyEv.key.keysym.sym = SDLK_SPACE;
    ScreenResult res1 = screen.handleEvent(keyEv);
    assert(res1 == ScreenResult::Continue);
    assert(screen.getMode() == CongressScreenMode::CongressRoom);

    // In CongressRoom mode, pressing any key pops the screen
    ScreenResult res2 = screen.handleEvent(keyEv);
    assert(res2 == ScreenResult::PopScreen);

    // Test mouse click transition
    screen.onEnter();
    assert(screen.getMode() == CongressScreenMode::ActivitiesReport);

    SDL_Event clickEv{};
    clickEv.type = SDL_MOUSEBUTTONDOWN;
    clickEv.button.x = 300;
    clickEv.button.y = 190;
    ScreenResult res3 = screen.handleEvent(clickEv);
    assert(res3 == ScreenResult::Continue);
    assert(screen.getMode() == CongressScreenMode::CongressRoom);

    ScreenResult res4 = screen.handleEvent(clickEv);
    assert(res4 == ScreenResult::PopScreen);

    // Test Escape directly exiting ActivitiesReport
    screen.onEnter();
    SDL_Event escEv{};
    escEv.type = SDL_KEYDOWN;
    escEv.key.keysym.sym = SDLK_ESCAPE;
    ScreenResult resEsc = screen.handleEvent(escEv);
    assert(resEsc == ScreenResult::PopScreen);

    std::cout << "[PASS] testCongressScreenTransitions" << std::endl;
}

int main() {
    testElectionCurve();
    testNominationAndElection();
    testImmediateTraits();
    testCongressScreenTransitions();
    std::cout << "All CongressSystem unit tests passed!" << std::endl;
    return 0;
}
