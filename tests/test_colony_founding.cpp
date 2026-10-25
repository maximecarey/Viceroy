#include "game/UnitActionSystem.h"
#include "game/GameState.h"
#include "colonize/GameData.h"
#include "colonize/SaveGame.h"
#include "colonize/Map.h"

#include <cassert>
#include <iostream>
#include <filesystem>
#include <vector>
#include <string>
#include <cstring>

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

inline Colonize::MapTile makeTile(uint8_t full = 0) {
    Colonize::MapTile t{};
    t.full = full;
    return t;
}

// 1. Test COLONY.TXT parsing and sequential name suggestions
void test_colony_name_suggestions() {
    std::cout << "Testing COLONY.TXT parsing & sequential suggestions..." << std::endl;
    auto gameData = loadGameData();

    // Verify lists parsed for all 4 nations
    auto englishNames = gameData.getColonyNames(Colonize::Nation::English);
    auto frenchNames = gameData.getColonyNames(Colonize::Nation::French);
    auto spanishNames = gameData.getColonyNames(Colonize::Nation::Spanish);
    auto dutchNames = gameData.getColonyNames(Colonize::Nation::Dutch);

    assert(!englishNames.empty());
    assert(!frenchNames.empty());
    assert(!spanishNames.empty());
    assert(!dutchNames.empty());

    // Verify first English names stripped of year (e.g. Jamestown,1607 -> Jamestown)
    assert(englishNames[0] == "Jamestown");
    assert(englishNames[1] == "Plymouth");
    assert(englishNames[2] == "Roanoke");

    // Verify first French names
    assert(frenchNames[0] == "Quebec");
    assert(frenchNames[1] == "Montreal");

    // Verify first Spanish names
    assert(spanishNames[0] == "Isabella");
    assert(spanishNames[1] == "Santo Domingo");

    // Verify first Dutch names
    assert(dutchNames[0] == "New Amsterdam");
    assert(dutchNames[1] == "Fort Orange");

    // Sequential suggestion test
    std::vector<std::string> existing;
    std::string s1 = gameData.getSuggestedColonyName(existing, Colonize::Nation::English);
    assert(s1 == "Jamestown");

    existing.push_back("Jamestown");
    std::string s2 = gameData.getSuggestedColonyName(existing, Colonize::Nation::English);
    assert(s2 == "Plymouth");

    existing.push_back("Plymouth");
    std::string s3 = gameData.getSuggestedColonyName(existing, Colonize::Nation::English);
    assert(s3 == "Roanoke");

    // Case-insensitivity check
    existing.clear();
    existing.push_back("jamestown");
    std::string s4 = gameData.getSuggestedColonyName(existing, Colonize::Nation::English);
    assert(s4 == "Plymouth");

    // Dutch sequential suggestion test
    existing.clear();
    assert(gameData.getSuggestedColonyName(existing, Colonize::Nation::Dutch) == "New Amsterdam");
    existing.push_back("New Amsterdam");
    assert(gameData.getSuggestedColonyName(existing, Colonize::Nation::Dutch) == "Fort Orange");

    std::cout << "  -> Passed!" << std::endl;
}

// 2. Test configurable max colony and max unit limits
void test_configurable_limits() {
    std::cout << "Testing configurable max colonies & max units limits..." << std::endl;
    GameState state;

    // Verify defaults
    assert(state.getMaxColonies() == 100);
    assert(state.getMaxUnits() == 300);

    // Modify limits
    state.setMaxColonies(150);
    assert(state.getMaxColonies() == 150);

    state.setMaxUnits(500);
    assert(state.getMaxUnits() == 500);

    std::cout << "  -> Passed!" << std::endl;
}

// 3. Test colony founding eligibility checks
void test_colony_founding_eligibility() {
    std::cout << "Testing colony founding eligibility..." << std::endl;
    auto gameData = loadGameData();
    auto state = GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Test");

    // Tile (5,5) as Plains (land, terrain 2)
    state->setTile(0, 5, 5, makeTile(0x02));

    // Add a colonist at (5,5)
    Colonize::UnitData colonist{};
    colonist.x = 5;
    colonist.y = 5;
    colonist.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    colonist.owner = 0; // English
    colonist.transportChain.prevUnitIdx = -1;
    colonist.transportChain.nextUnitIdx = -1;
    state->addUnit(colonist);
    int unitIdx = 0;

    // Should be OK to found colony on Plains
    auto res = UnitActionSystem::checkColonyFoundingEligibility(*state, unitIdx, &gameData);
    assert(res.status == UnitActionSystem::FoundColonyStatus::Ok);

    // Test: Non-colonist unit (Artillery = 10, Caravel = 12, etc.)
    auto* u = state->getUnit(unitIdx);
    u->type = static_cast<uint8_t>(Colonize::UnitType::Artillery);
    res = UnitActionSystem::checkColonyFoundingEligibility(*state, unitIdx, &gameData);
    assert(res.status == UnitActionSystem::FoundColonyStatus::NotAColonist);

    u->type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    res = UnitActionSystem::checkColonyFoundingEligibility(*state, unitIdx, &gameData);
    assert(res.status == UnitActionSystem::FoundColonyStatus::NotAColonist);

    u->type = static_cast<uint8_t>(Colonize::UnitType::Colonist); // Reset to Colonist

    // Test: Mountain tile
    state->setTile(0, 5, 5, makeTile(0x80)); // Mountain
    res = UnitActionSystem::checkColonyFoundingEligibility(*state, unitIdx, &gameData);
    assert(res.status == UnitActionSystem::FoundColonyStatus::OnMountain);

    // Test: Ocean / Sea tile (TerrainFeature::Sea)
    state->setTile(0, 5, 5, makeTile(Colonize::TerrainFeature::Sea));
    res = UnitActionSystem::checkColonyFoundingEligibility(*state, unitIdx, &gameData);
    assert(res.status == UnitActionSystem::FoundColonyStatus::AtSea);

    // Reset tile to Plains
    state->setTile(0, 5, 5, makeTile(0x02));

    // Test: Too near existing colony (within 1 tile Chebyshev distance)
    Colonize::ColonyData existingCol{};
    std::strncpy(existingCol.name, "ExistingVille", sizeof(existingCol.name));
    existingCol.x = 6;
    existingCol.y = 5;
    state->addColony(existingCol);

    res = UnitActionSystem::checkColonyFoundingEligibility(*state, unitIdx, &gameData);
    assert(res.status == UnitActionSystem::FoundColonyStatus::TooNearColony);
    assert(res.nearestColonyName == "ExistingVille");

    // Move existing colony far away (0,0)
    state->getColonies()[0].x = 0;
    state->getColonies()[0].y = 0;

    res = UnitActionSystem::checkColonyFoundingEligibility(*state, unitIdx, &gameData);
    assert(res.status == UnitActionSystem::FoundColonyStatus::Ok);

    // Test: Max colonies limit reached
    state->setMaxColonies(1); // Set limit to 1 (which we already have in state)
    res = UnitActionSystem::checkColonyFoundingEligibility(*state, unitIdx, &gameData);
    assert(res.status == UnitActionSystem::FoundColonyStatus::MaxColoniesReached);

    // Increase limit
    state->setMaxColonies(2);
    res = UnitActionSystem::checkColonyFoundingEligibility(*state, unitIdx, &gameData);
    assert(res.status == UnitActionSystem::FoundColonyStatus::Ok);

    std::cout << "  -> Passed!" << std::endl;
}

// 4. Test colony founding execution
void test_colony_founding_execution() {
    std::cout << "Testing executeFoundColony..." << std::endl;
    auto gameData = loadGameData();
    auto state = GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Test");

    state->setTile(0, 4, 4, makeTile(0x02)); // Plains

    // Add a pioneer
    Colonize::UnitData pioneer{};
    pioneer.x = 4;
    pioneer.y = 4;
    pioneer.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
    pioneer.owner = 0; // English
    pioneer.transportChain.prevUnitIdx = -1;
    pioneer.transportChain.nextUnitIdx = -1;
    state->addUnit(pioneer);

    assert(state->getUnits().size() == 1);
    assert(state->getColonies().empty());

    int newColIdx = UnitActionSystem::executeFoundColony(*state, 0, "Jamestown", &gameData);
    assert(newColIdx >= 0);
    assert(state->getColonies().size() == 1);
    assert(state->getUnits().empty()); // Unit was consumed into the colony

    const auto& col = state->getColonies()[newColIdx];
    assert(std::string(col.name) == "Jamestown");
    assert(col.x == 4);
    assert(col.y == 4);
    assert(col.nation == 0);
    assert(col.population == 1);
    // Pioneer deposited 100 tools in warehouse
    assert(col.stock[static_cast<int>(Colonize::CargoType::Tools)] >= 100);

    // Verify default buildings built
    assert(col.buildings.townHall == 1);
    assert(col.buildings.carpentersShop == 1);
    assert(col.buildings.blacksmithsHouse == 1);
    assert(col.buildings.weaversHouse == 1);
    assert(col.buildings.tobacconistsHouse == 1);
    assert(col.buildings.rumDistillersHouse == 1);
    assert(col.buildings.furTradersHouse == 1);

    std::cout << "  -> Passed!" << std::endl;
}

int main() {
    test_colony_name_suggestions();
    test_configurable_limits();
    test_colony_founding_eligibility();
    test_colony_founding_execution();
    std::cout << "\nAll Colony Founding Tests Passed Successfully!\n";
    return 0;
}
