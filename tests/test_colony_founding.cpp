#include "game/UnitActionSystem.h"
#include "game/GameState.h"
#include "game/TurnSystem.h"
#include "models/Colony.h"
#include "colonize/GameData.h"
#include "colonize/SaveGame.h"
#include "colonize/Map.h"
#include "colonize/SpriteIndex.h"
#include "game/FogOfWarSystem.h"
#include "widgets/Dialog.h"
#include "screens/ColonyScreen.h"

#include <cassert>
#include <iostream>
#include <filesystem>
#include <vector>
#include <string>
#include <cstring>
#include "TestFixturePaths.h"

using namespace Viceroy;

static Colonize::GameData loadGameData() {
    Colonize::GameData gameData;
    std::filesystem::path assets = ViceroyTest::getAssetsDir();
    bool ok = gameData.load(assets.string());
    assert(ok && "Failed to load game data");
    return gameData;
}

static Viceroy::DialogManager loadDialogManager() {
    Viceroy::DialogManager dialogManager;
    Colonize::TextParser parser;
    std::filesystem::path assets = ViceroyTest::getAssetsDir();
    auto textFile = parser.parseFile((assets / "GAME.TXT").string());
    if (!textFile.getEntries().empty()) {
        dialogManager.loadFromTextFile(textFile);
    }
    return dialogManager;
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
    state->setTile(0, 5, 5, makeTile(Colonize::TerrainFeature::Sea | 0x01));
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

    // Partially depleted Pioneer (60 tools remaining) deposits 60 Tools
    Colonize::UnitData partialPioneer{};
    partialPioneer.x = 10;
    partialPioneer.y = 10;
    partialPioneer.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
    partialPioneer.owner = 0;
    partialPioneer.setPioneerTools(60);
    partialPioneer.transportChain.prevUnitIdx = -1;
    partialPioneer.transportChain.nextUnitIdx = -1;
    const int partialIdx = state->addUnit(partialPioneer);
    int partialColIdx = UnitActionSystem::executeFoundColony(*state, partialIdx, "Plymouth", &gameData);
    assert(partialColIdx >= 0);
    assert(state->getColonies()[partialColIdx].stock[static_cast<int>(Colonize::CargoType::Tools)] == 60);

    std::cout << "  -> Passed!" << std::endl;
}

// 5. Test Discovery of the New World & @LANDHO dialog pre-population and state persistence
void test_discovery_of_new_world_and_landho() {
    std::cout << "Testing Discovery of the New World & @LANDHO event..." << std::endl;
    auto gameData = loadGameData();
    auto state = GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::Spanish, "Columbus");

    // 1. Initial State: no new world discovered yet
    assert(state->getEventFlags().discoveryOfTheNewWorld == 0);
    assert(!state->hasPendingNewWorldDiscovery());
    assert(state->getNewWorldName(2) == "Spain");

    // 2. Add Spanish Caravel in ocean (x=10, y=10)
    Colonize::UnitData caravel{};
    caravel.x = 10;
    caravel.y = 10;
    caravel.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    caravel.owner = 2; // Spanish (Human)
    caravel.transportChain.prevUnitIdx = -1;
    caravel.transportChain.nextUnitIdx = -1;
    state->addUnit(caravel);

    // Surround with ocean tiles
    for (int dy = -3; dy <= 3; ++dy) {
        for (int dx = -3; dx <= 3; ++dx) {
            state->setTile(0, 10 + dx, 10 + dy, makeTile(Colonize::TerrainFeature::Sea | 0x01));
        }
    }

    // Reveal shroud when only water is present -> no discovery triggered
    FogOfWarSystem::revealTilesAround(*state, gameData, 0);
    assert(!state->hasPendingNewWorldDiscovery());
    assert(state->getEventFlags().discoveryOfTheNewWorld == 0);

    // Place a coastal land tile at (11, 10) adjacent to water
    // Reset layer 3 visibility for (11, 10) to shroud
    auto t0 = makeTile(0x02); // Plains (land)
    state->setTile(0, 11, 10, t0);
    Colonize::MapTile shroudTile{};
    shroudTile.full = 0;
    state->setTile(3, 11, 10, shroudTile);

    // Reveal shroud with coastal land tile in sight
    bool revealed = FogOfWarSystem::revealTilesAround(*state, gameData, 0);
    assert(revealed);
    assert(state->hasPendingNewWorldDiscovery());

    // 3. Test @LANDHO dialog creation and pre-population
    DialogManager dm;
    dm.loadFromTextFile(gameData.getGameText());
    auto dlg = dm.createDialog("LANDHO");
    assert(dlg != nullptr);
    assert(dlg->hasInputField());
    assert(dlg->getInputText() == "America"); // Pre-populated with @default

    // Simulate user editing input to "New Spain"
    dlg->setInputText("New Spain");
    assert(dlg->getInputText() == "New Spain");

    // Commit name to game state
    state->setNewWorldName(2, dlg->getInputText());
    state->getEventFlags().discoveryOfTheNewWorld = 1;
    state->setPendingNewWorldDiscovery(false);

    assert(state->getNewWorldName(2) == "New Spain");
    assert(state->getEventFlags().discoveryOfTheNewWorld == 1);
    assert(!state->hasPendingNewWorldDiscovery());

    std::cout << "  -> Passed!" << std::endl;
}

// 6. Test Story 2.2: Citizen Allocation & Specialty Clearing
void test_citizen_allocation_and_specialty() {
    std::cout << "Testing Story 2.2: Citizen Allocation & Specialty Clearing..." << std::endl;
    GameState state;
    auto gameData = loadGameData();

    Colonize::ColonyData col{};
    col.x = 20; col.y = 20;
    col.nation = 0;
    col.population = 4;
    for (int t = 0; t < 8; ++t) col.tiles[t] = -1;
    col.tiles[0] = 0; // Worker 0 on tile 0
    col.tiles[1] = 1; // Worker 1 on tile 1
    col.occupation[0] = 0; col.profession[0] = 0; // Expert Farmer
    col.occupation[1] = 5; col.profession[1] = 5; // Expert Lumberjack
    col.occupation[2] = 13; col.profession[2] = 13; // Master Carpenter
    col.occupation[3] = 19; col.profession[3] = 19; // Free Colonist
    col.buildings.townHall = 1;
    col.buildings.carpentersShop = 1;

    // A. Reassigning Worker 3 to Tile 0 displaces Worker 0 to Town Hall (no unassigned citizen in colony)
    Colony::assignToTile(col, 0, 3, state, &gameData);
    assert(col.tiles[0] == 3);
    assert(col.occupation[0] == 17); // Worker 0 displaced to Town Hall

    // B. Reassigning Worker 0 to Carpenter's Shop
    assert(Colony::canAssignToBuilding(col, 13));
    Colony::assignToBuilding(col, 0, 13);
    assert(col.occupation[0] == 13);

    // C. Reassigning Worker 0 to Grass
    Colony::assignToGrass(col, 0);
    assert(col.occupation[0] == 19);

    // D. Clearing specialty (@LOBOTOMIZE)
    assert(Colony::canClearSpecialty(col, 1)); // Expert Lumberjack can be cleared
    assert(!Colony::canClearSpecialty(col, 3)); // Free Colonist cannot be cleared
    bool cleared = Colony::clearSpecialty(col, 1);
    assert(cleared);
    assert(col.profession[1] == 19); // Cleared to Free Colonist (Profession::FreeColonist = 19)

    std::cout << "  -> Passed!" << std::endl;
}

// 7. Test Stories 2.3 & 2.4: Outdoor Yields & Indoor Manufacturing
void test_indoor_manufacturing_and_dock_requirement() {
    std::cout << "Testing Stories 2.3 & 2.4: Outdoor Yields & Indoor Manufacturing..." << std::endl;
    GameState state;
    auto gameData = loadGameData();

    Colonize::ColonyData col{};
    col.x = 20; col.y = 20;
    col.population = 3;
    for (int t = 0; t < 8; ++t) col.tiles[t] = -1;

    // Setup an ocean tile at North (dx=0, dy=-1, offset 0 -> (20, 19))
    state.setTile(0, 20, 19, makeTile(0x19)); // Ocean tile (0x18 flag + 1)
    col.tiles[0] = 0;
    col.profession[0] = 19; // Free Colonist
    col.occupation[0] = 8;  // Fisherman

    // Without docks: non-expert produces 0 from ocean tile
    col.buildings.docks = 0;
    auto yieldNoDock = Colony::calculateWorkedTileYield(col, 0, state, &gameData);
    assert(yieldNoDock.count == 0);

    // With docks: produces fish
    col.buildings.docks = 1;
    auto yieldWithDock = Colony::calculateWorkedTileYield(col, 0, state, &gameData);
    assert(yieldWithDock.count > 0);

    // Indoor Manufacturing: Cotton -> Cloth
    col.buildings.weaversHouse = 1;
    col.stock[static_cast<int>(Colonize::CargoType::Cotton)] = 50;
    col.stock[static_cast<int>(Colonize::CargoType::Cloth)] = 0;
    col.occupation[1] = 11; // Master Weaver occupation
    col.profession[1] = 11; // Master Weaver specialist (doubles to 6)
    col.tiles[1] = -1;

    auto deltas = Colony::calculateTurnProduction(col, state, &gameData);
    assert(deltas[static_cast<int>(Colonize::CargoType::Cotton)] == -6);
    assert(deltas[static_cast<int>(Colonize::CargoType::Cloth)] == 6);

    // Horse Breeding (Story 2.6)
    col.stock[static_cast<int>(Colonize::CargoType::Horses)] = 10;
    col.stock[static_cast<int>(Colonize::CargoType::Food)] = 20;
    deltas = Colony::calculateTurnProduction(col, state, &gameData);
    assert(deltas[static_cast<int>(Colonize::CargoType::Horses)] > 0);

    std::cout << "  -> Passed!" << std::endl;
}

// 8. Test Story 2.5: Construction Projects & Rush Buying
void test_construction_and_rush_buy() {
    std::cout << "Testing Story 2.5: Construction Projects & Rush Buying..." << std::endl;
    GameState state;
    auto gameData = loadGameData();

    Colonize::ColonyData col{};
    col.population = 4;
    col.nation = 0;
    col.hammers = 10;
    col.buildingInProduction = 0; // Stockade (cost 64, tools 0)

    // Available projects query
    auto projects = Colony::getAvailableConstructionProjects(col, state, &gameData);
    assert(!projects.empty());

    // Project costs & names
    int cost = Colony::getProjectCost(0, &gameData);
    assert(cost == 64);
    assert(Colony::getProjectToolsRequired(0, &gameData) == 0);
    assert(!Colony::getProjectName(0, &gameData).empty());

    // Rush buy cost calculation: remaining hammers = 64 - 10 = 54. 54 * 2 = 108 gold
    int rushCost = Colony::calculateRushBuyCost(col, &gameData);
    assert(rushCost == 108);

    // Rush buy execution with insufficient gold
    state.getNation(0).gold = 50;
    assert(!Colony::rushBuyConstruction(col, state, &gameData));

    // Rush buy execution with sufficient gold (fills hammers, does not complete instantly)
    state.getNation(0).gold = 200;
    assert(Colony::rushBuyConstruction(col, state, &gameData));
    assert(state.getNation(0).gold == 200 - 108);
    assert(col.hammers == 64);
    assert(col.buildings.stockade == 0); // Not completed immediately
    assert(col.buildingInProduction == 0);

    // Test openConstructionDialog menu styling & pagination
    int cIdx = state.addColony(col);
    ColonyScreen colonyScreen(&state, cIdx);
    auto gdPtr = std::make_shared<Colonize::GameData>(loadGameData());
    colonyScreen.setGameData(gdPtr);
    colonyScreen.openConstructionDialog(0);

    assert(colonyScreen.getActiveDialog() != nullptr);
    assert(colonyScreen.getActiveDialog()->useSmallFont() == true);
    assert(colonyScreen.getActiveDialog()->getWidth().value_or(0) == 194);
    assert(!colonyScreen.getActiveDialog()->getProcessedLines().empty());

    const auto& opts0 = colonyScreen.getActiveDialog()->getOptions();
    assert(!opts0.empty());
    assert(opts0[0].text == "(No Production)");

    // Turn advance completes the rush-bought building naturally on next turn!
    auto turnRes = TurnSystem::advanceTurn(state, gameData);
    assert(state.getColonies()[cIdx].buildings.stockade == 1);
    assert(state.getColonies()[cIdx].buildingInProduction == 255);
    assert(state.getColonies()[cIdx].hammers == 0);
    bool foundBuiltAlert = false;
    for (const auto& alert : turnRes.alerts) {
        if (alert.kind == TurnAlertKind::BuildingCompleted && alert.colonyIndex == cIdx) {
            foundBuiltAlert = true;
            assert(alert.placeholderString1 == "Stockade");
            break;
        }
    }
    assert(foundBuiltAlert);

    // Test rush buy of project requiring tools (e.g. Artillery project 43: 120 hammers, 40 tools)
    auto& cRef = state.getColonies()[cIdx];
    cRef.buildingInProduction = 43; // Artillery
    cRef.hammers = 100; // missing 20 hammers -> 40 gold
    cRef.stock[static_cast<int>(Colonize::CargoType::Tools)] = 30; // missing 10 tools
    state.setEuroPrice(Colonize::Nation::English, Colonize::CargoType::Tools, 5); // 5 gold per tool
    // Missing hammers = 120 - 100 = 20 -> 40 gold.
    // Missing tools = 40 - 30 = 10 -> 10 * 5 = 50 gold.
    // Total cost = 90 gold.
    int artCost = Colony::calculateRushBuyCost(cRef, &state, &gameData);
    assert(artCost == 90);
    state.getNation(0).gold = 100;
    assert(Colony::rushBuyConstruction(cRef, state, &gameData));
    assert(state.getNation(0).gold == 10);
    assert(cRef.hammers == 120);
    assert(cRef.stock[static_cast<int>(Colonize::CargoType::Tools)] == 40);
    assert(cRef.buildingInProduction == 43);

    // Advance turn to finish Artillery
    size_t unitsBefore = state.getUnits().size();
    auto turnRes2 = TurnSystem::advanceTurn(state, gameData);
    assert(state.getColonies()[cIdx].buildingInProduction == 255);
    assert(state.getColonies()[cIdx].hammers == 0);
    assert(state.getColonies()[cIdx].stock[static_cast<int>(Colonize::CargoType::Tools)] == 0); // 40 tools consumed
    assert(state.getUnits().size() == unitsBefore + 1);
    assert(state.getUnits().back().type == static_cast<uint8_t>(Colonize::UnitType::Artillery));

    // Check project names are uppercase and cost formatting has rightText
    if (opts0.size() > 2) {
        assert(!opts0[1].rightText.empty());
        assert(opts0[1].rightText.find("Hammers") != std::string::npos);
    }

    auto liveProjects = Colony::getAvailableConstructionProjects(state.getColonies()[cIdx], state, gdPtr.get());
    size_t totalProjects = liveProjects.size() + 1;
    if (totalProjects <= 16) {
        assert(opts0.size() == totalProjects + 1);
        assert(opts0.back().text.empty());
        assert(opts0.back().rightText == "(F1 for Help)");
    } else {
        assert(opts0.size() == 17);
        assert(opts0[16].text == "(More)");
        assert(opts0[16].rightText == "(F1 for Help)");

        // Click (More)
        colonyScreen.getActiveDialog()->activateOption(16);
        assert(colonyScreen.getActiveDialog() != nullptr);
        assert(colonyScreen.getActiveDialog()->useSmallFont() == true);
        const auto& opts1 = colonyScreen.getActiveDialog()->getOptions();
        assert(!opts1.empty());
        assert(opts1.back().text == "(Previous)");

        // Click (Previous)
        colonyScreen.getActiveDialog()->activateOption(static_cast<int>(opts1.size() - 1));
        assert(colonyScreen.getActiveDialog() != nullptr);
        assert(colonyScreen.getActiveDialog()->getOptions()[16].text == "(More)");
    }

    // Activating option 0 selects (No Production)
    colonyScreen.getActiveDialog()->activateOption(0);
    assert(state.getColonies()[cIdx].buildingInProduction == 255);

    std::cout << "  -> Passed!" << std::endl;
}

// 9. Test Stories 2.7 - 2.10: Turn Progression, Education, Arming & Disarming
void test_education_and_arming_flow() {
    std::cout << "Testing Stories 2.7 - 2.10: Education, Arming & Disarming..." << std::endl;
    GameState state;
    auto gameData = loadGameData();

    Colonize::ColonyData col{};
    col.x = 15; col.y = 15;
    col.nation = 0;
    col.population = 5;
    col.buildings.townHall = 1;
    col.buildings.schoolhouse = 1; // 1 faculty slot
    col.stock[static_cast<int>(Colonize::CargoType::Muskets)] = 100;
    col.stock[static_cast<int>(Colonize::CargoType::Horses)] = 100;
    col.stock[static_cast<int>(Colonize::CargoType::Tools)] = 100;

    col.occupation[0] = 18; col.profession[0] = 14; // Teacher: Master Blacksmith
    col.occupation[1] = 18; col.profession[1] = 19; // Student: Free Colonist

    // A. School capacity & slots
    assert(Colony::getSchoolCapacity(col) == 1);
    Colony::SchoolSlot slot{};
    slot.teacherIdx = 0;
    slot.studentIdx = 1;
    slot.turnsWorked = 0;
    slot.turnsRequired = 4;
    Colony::setSchoolSlot(col, 0, slot);

    auto readSlot = Colony::getSchoolSlot(col, 0);
    assert(readSlot.teacherIdx == 0);
    assert(readSlot.studentIdx == 1);
    assert(readSlot.turnsRequired == 4);

    // B. Arming a Soldier (Story 2.10)
    assert(Colony::canArmSoldier(col, 2));
    assert(Colony::armSoldier(col, state, 2));
    assert(col.stock[static_cast<int>(Colonize::CargoType::Muskets)] == 50);
    assert(col.population == 4);
    assert(state.getUnits().size() == 1);
    assert(state.getUnits()[0].type == static_cast<uint8_t>(Colonize::UnitType::Soldier));

    // C. Mounting a Dragoon (Story 2.10)
    assert(Colony::canMountDragoon(col, 0, state));
    assert(Colony::mountDragoon(col, state, 0));
    assert(col.stock[static_cast<int>(Colonize::CargoType::Horses)] == 50);
    assert(state.getUnits()[0].type == static_cast<uint8_t>(Colonize::UnitType::Dragoon));

    // D. Putting Unit to Work Disarms It (Story 2.10)
    // "When a colonist is put to work in a settlement, he is disarmed. His equipment is returned to the warehouse."
    assert(Colony::canAddUnitToColony(col, 0, state));
    int addedIdx = Colony::addUnitToColony(col, state, 0);
    assert(addedIdx == 4);
    assert(col.population == 5);
    assert(col.stock[static_cast<int>(Colonize::CargoType::Muskets)] == 100);
    assert(col.stock[static_cast<int>(Colonize::CargoType::Horses)] == 100);
    assert(state.getUnits().empty()); // Unit on map consumed into workforce

    // E. Stockade minimum population 3 restriction
    col.buildings.stockade = 1;
    col.population = 3;
    assert(!Colony::canArmSoldier(col, 0)); // Cannot arm when pop <= 3 in a stockade colony

    std::cout << "  -> Passed!" << std::endl;
}

// 10. Test Founding Colonist Auto-Assignment and Barrier Removal / Abandon
void test_founding_auto_assignment_and_barrier_removal() {
    std::cout << "Testing Founding Colonist Auto-Assignment and Barrier Removal / Abandon..." << std::endl;
    auto gameData = loadGameData();
    auto state = GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Test");

    // Surround tile (4,4) with plains tiles
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            state->setTile(0, 4 + dx, 4 + dy, makeTile(0x02)); // Plains
        }
    }

    // 1. Auto-assignment of Master Carpenter (profession 13) to Carpenter's Shop (occupation 13)
    Colonize::UnitData carpenterUnit{};
    carpenterUnit.x = 4;
    carpenterUnit.y = 4;
    carpenterUnit.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    carpenterUnit.profession = 13; // Master Carpenter
    carpenterUnit.owner = 0;
    state->addUnit(carpenterUnit);

    int colIdx = UnitActionSystem::executeFoundColony(*state, 0, "NewCarpenterTown", &gameData);
    assert(colIdx >= 0);
    assert(state->getColonies().size() == 1);
    const auto& cCol = state->getColonies()[colIdx];
    assert(cCol.population == 1);
    assert(cCol.occupation[0] == 13); // Assigned to Carpenter's Shop

    // 2. Barrier removal restrictions:
    // With 1 colonist and stockade == 0: canRemoveColonistToBarrier is true (moving to barrier is allowed to prompt abandon)
    assert(Colony::canRemoveColonistToBarrier(cCol));

    // Increase population to 2
    auto& mutableCol = state->getColonies()[colIdx];
    mutableCol.population = 2;
    mutableCol.profession[1] = 19; // Free colonist
    mutableCol.occupation[1] = 19; // Grass
    assert(Colony::canRemoveColonistToBarrier(mutableCol));

    // Stockade restriction: if stockade built and population <= 3, cannot remove
    mutableCol.buildings.stockade = 1;
    mutableCol.population = 3;
    assert(!Colony::canRemoveColonistToBarrier(mutableCol));

    mutableCol.population = 4;
    assert(Colony::canRemoveColonistToBarrier(mutableCol));

    // Reset stockade to 0 and remove 1 colonist to map
    mutableCol.buildings.stockade = 0;
    mutableCol.population = 2;
    assert(state->getUnits().empty());

    bool removed = Colony::removeColonistToMap(mutableCol, *state, 1);
    assert(removed);
    assert(mutableCol.population == 1);
    assert(state->getUnits().size() == 1);
    assert(state->getUnits()[0].x == 4 && state->getUnits()[0].y == 4);
    assert(state->getUnits()[0].profession == 19);

    // 3. Colony Abandonment when last colonist is removed
    Colony::abandonColony(colIdx, *state, 0);
    assert(state->getColonies().empty());
    // Two units on the map: the one removed earlier, and the last colonist from abandon
    assert(state->getUnits().size() == 2);
    assert(state->getUnits()[1].x == 4 && state->getUnits()[1].y == 4);
    assert(state->getUnits()[1].profession == 13); // Master Carpenter

    // Verify tile claim on layer 2 cleared
    auto t2 = state->getTile(2, 4, 4);
    assert((t2.full & 0xF0) == 0); // No colony claim

    std::cout << "  -> Passed!" << std::endl;
}

// 11. Test Wood Production on Conifer Forest & Tory Inefficiency rules
void test_wood_production_and_inefficiency() {
    std::cout << "Testing wood production on Conifer Forest & Tory inefficiency rules..." << std::endl;
    auto gameData = loadGameData();
    auto state = GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Test");

    // Colony at (4,4)
    Colonize::ColonyData col{};
    col.x = 4;
    col.y = 4;
    col.population = 1;
    col.profession[0] = 19; // Free Colonist
    col.occupation[0] = 5;  // Lumberjack
    col.tiles[0] = 0;       // Working tile index 0: (-1, -1) -> (3, 3)
    col.rebelDividend = 0;
    col.rebelDivisor = 100; // 0% Sons of Liberty

    // Tile index 0 is (0, -1) -> (4, 3)
    // Set (4,3) as Light Conifer Forest (0x04 Grassland | 0x08 LightForest = 0x0C)
    state->setTile(0, 4, 3, makeTile(0x0C));
    state->setTile(1, 4, 3, makeTile(0x00));

    // 1. Free Colonist on Conifer Forest yields 6 lumber (NAMES.TXT base 3 * 2 per FUN_15d9_18c0)
    auto y = Colony::calculateWorkedTileYield(col, 0, *state, &gameData);
    assert(y.cargo == Colonize::CargoType::Lumber);
    assert(y.count == 6);

    // 2. Heavy Conifer Forest (0x04 Grassland | 0x10 HeavyForest = 0x14) yields same 6 lumber
    state->setTile(0, 4, 3, makeTile(0x14));
    y = Colony::calculateWorkedTileYield(col, 0, *state, &gameData);
    assert(y.cargo == Colonize::CargoType::Lumber);
    assert(y.count == 6);

    // 3. Road on Conifer Forest adds +2 lumber -> 8 lumber
    state->setTile(1, 4, 3, makeTile(0x08)); // Road
    y = Colony::calculateWorkedTileYield(col, 0, *state, &gameData);
    assert(y.cargo == Colonize::CargoType::Lumber);
    assert(y.count == 8);

    // 4. Expert Lumberjack (profession 5) doubles base output -> 6 * 2 + 2 (road) = 14 lumber with road
    col.profession[0] = 5; // Expert Lumberjack
    y = Colony::calculateWorkedTileYield(col, 0, *state, &gameData);
    assert(y.cargo == Colonize::CargoType::Lumber);
    assert(y.count == 14);

    // Without road: 6 * 2 = 12 lumber
    state->setTile(1, 4, 3, makeTile(0x00));
    y = Colony::calculateWorkedTileYield(col, 0, *state, &gameData);
    assert(y.cargo == Colonize::CargoType::Lumber);
    assert(y.count == 12);

    // 5. Indentured Servant (profession 25) has no outdoor penalty -> 6 lumber
    col.profession[0] = 25; // Indentured Servant
    y = Colony::calculateWorkedTileYield(col, 0, *state, &gameData);
    assert(y.cargo == Colonize::CargoType::Lumber);
    assert(y.count == 6);

    // 6. Petty Criminal (profession 26) has no outdoor penalty -> 6 lumber
    col.profession[0] = 26; // Petty Criminal
    y = Colony::calculateWorkedTileYield(col, 0, *state, &gameData);
    assert(y.cargo == Colonize::CargoType::Lumber);
    assert(y.count == 6);

    // 7. Tory Inefficiency difficulty tests:
    // With population = 6 and SoL = 0% (Free Colonist):
    col.profession[0] = 19; // Free Colonist
    col.population = 6;
    // On Discoverer difficulty, Tory threshold is 10. With 6 Tories, 6 < 10, penalty is 0 -> 6 lumber!
    y = Colony::calculateWorkedTileYield(col, 0, *state, &gameData);
    assert(y.cargo == Colonize::CargoType::Lumber);
    assert(y.count == 6);

    // On Viceroy difficulty, Tory threshold is 6. With 6 Tories, 6 / 6 = 1 penalty -> 6 - 1 = 5 lumber!
    auto viceroyState = GameState::createNewGame(Colonize::Difficulty::Viceroy, Colonize::Nation::English, "Test");
    viceroyState->setTile(0, 4, 3, makeTile(0x0C));
    viceroyState->setTile(1, 4, 3, makeTile(0x00));
    y = Colony::calculateWorkedTileYield(col, 0, *viceroyState, &gameData);
    assert(y.cargo == Colonize::CargoType::Lumber);
    assert(y.count == 5);

    std::cout << "  -> Passed!" << std::endl;
}

// 12. Test Colonist Profession Selection Menu on Click
void test_colonist_profession_selection_menu() {
    std::cout << "Testing Colonist Profession Selection Menu..." << std::endl;
    auto gameData = loadGameData();
    auto state = GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::Spanish, "Isabella");

    Colonize::ColonyData col{};
    std::strncpy(col.name, "Isabella", sizeof(col.name));
    col.x = 4;
    col.y = 4;
    col.nation = 2; // Spanish
    col.population = 2;
    col.profession[0] = 19; // Free Colonist
    col.occupation[0] = 7;  // Silver Miner
    col.profession[1] = 19; // Free Colonist
    col.occupation[1] = 13; // Carpenter
    for (int t = 0; t < 8; ++t) col.tiles[t] = -1;
    col.tiles[1] = 0; // Citizen 0 works tile 1 (dx=1, dy=-1 -> (5, 3))

    // Default buildings built
    col.buildings.townHall = 1;
    col.buildings.carpentersShop = 1;
    col.buildings.rumDistillersHouse = 1;
    col.buildings.blacksmithsHouse = 1;
    col.buildings.weaversHouse = 1;
    col.buildings.tobacconistsHouse = 1;
    col.buildings.furTradersHouse = 1;
    col.buildings.church = 0;
    col.buildings.armory = 0;
    col.buildings.schoolhouse = 0;

    state->addColony(col);

    // Setup tile 1 (East: 5, 4) as Mountains with mine
    state->setTile(0, 5, 4, makeTile(0x06 | 0xA0));
    state->setTile(1, 5, 4, makeTile(0x40));

    // Setup tile 0 (North: 4, 3) as Conifer Forest with road
    state->setTile(0, 4, 3, makeTile(0x0C));
    state->setTile(1, 4, 3, makeTile(0x18));

    // Verify potential yields
    int silverOnTile1 = Colony::calculatePotentialWorkedTileYield(col, 1, 7, 19, *state, &gameData).count;
    assert(silverOnTile1 >= 1);
    int lumberOnTile0 = Colony::calculatePotentialWorkedTileYield(col, 0, 5, 19, *state, &gameData).count;
    assert(lumberOnTile0 >= 3);

    // Indoor worker production
    int carpProd = Colony::calculateIndoorWorkerProduction(col, 13, 19, *state, &gameData);
    assert(carpProd == 3);

    // Create ColonyScreen
    ColonyScreen colonyScreen(state.get(), 0);

    // Test clicking citizen 0 on map tile via event simulation
    // Click on mini-map worked tile 1 (East: dx=1, dy=0 -> x in 272..295, y in 56..79)
    SDL_Event mouseDownEvent{};
    mouseDownEvent.type = SDL_MOUSEBUTTONDOWN;
    mouseDownEvent.button.button = SDL_BUTTON_LEFT;
    mouseDownEvent.button.x = 280;
    mouseDownEvent.button.y = 68;
    colonyScreen.handleEvent(mouseDownEvent);

    // Release mouse at same location (pure click) -> opens profession menu!
    SDL_Event mouseUpEvent{};
    mouseUpEvent.type = SDL_MOUSEBUTTONUP;
    mouseUpEvent.button.button = SDL_BUTTON_LEFT;
    mouseUpEvent.button.x = 280;
    mouseUpEvent.button.y = 68;
    colonyScreen.handleEvent(mouseUpEvent);

    // Verify dialog is active and uses small font size
    assert(colonyScreen.getActiveDialog() != nullptr);
    assert(colonyScreen.getActiveDialog()->useSmallFont() == true);

    // Every page of SELECT_PROFESSION ends with an interactive "(More)" option to cycle to next page or out-of-colony professions
    const auto& initialOptions = colonyScreen.getActiveDialog()->getOptions();
    assert(initialOptions.size() == 17);
    assert(initialOptions[16].text == "(More)");
    assert(initialOptions[16].rightText == "(F1 for Help)");
    assert(initialOptions[16].enabled == true);

    // On a colony with 16 built jobs (1 page), activating (More) via ColonyScreen::handleEvent
    // (the live modal dialog pipeline) must replace SELECT_PROFESSION with SELECT_BARRIER_PROFESSION
    // without onActivated immediately closing the new dialog.
    auto sendEnterKey = [&](ColonyScreen& scr) {
        SDL_Event keyEv{};
        keyEv.type = SDL_KEYDOWN;
        keyEv.key.keysym.sym = SDLK_RETURN;
        scr.handleEvent(keyEv);
    };
    colonyScreen.getActiveDialog()->setSelectedIndex(16);
    sendEnterKey(colonyScreen);
    assert(colonyScreen.getActiveDialog() != nullptr);
    assert(colonyScreen.getActiveDialog()->getName() == "SELECT_BARRIER_PROFESSION");
    assert(colonyScreen.getActiveDialog()->getOptions().back().text == "(More)");
    colonyScreen.getActiveDialog()->setSelectedIndex(
        static_cast<int>(colonyScreen.getActiveDialog()->getOptions().size()) - 1);
    sendEnterKey(colonyScreen);
    assert(colonyScreen.getActiveDialog() != nullptr);
    assert(colonyScreen.getActiveDialog()->getName() == "SELECT_PROFESSION");
    assert(colonyScreen.getActiveDialog()->getOptions().size() == 17);

    // Now test multi-page pagination when a colony has more than 16 built jobs (e.g. 19 jobs)
    auto& liveCol = state->getColonies()[0];
    liveCol.buildings.church = 1;
    liveCol.buildings.armory = 1;
    liveCol.buildings.schoolhouse = 1;

    // Open select profession dialog for citizen 0 on page 0:
    colonyScreen.openSelectProfessionDialog(0, 0);
    assert(colonyScreen.getActiveDialog() != nullptr);
    assert(colonyScreen.getActiveDialog()->useSmallFont() == true);
    const auto& paginatedPage0 = colonyScreen.getActiveDialog()->getOptions();
    // 16 jobs + 1 footer option ((More)) = 17 options
    assert(paginatedPage0.size() == 17);
    assert(paginatedPage0[16].text == "(More)");
    assert(paginatedPage0[16].rightText == "(F1 for Help)");

    // Activating (More) via handleEvent advances to page 1 (3 remaining jobs + (More) = 4 options)
    colonyScreen.getActiveDialog()->setSelectedIndex(16);
    sendEnterKey(colonyScreen);
    assert(colonyScreen.getActiveDialog() != nullptr);
    assert(colonyScreen.getActiveDialog()->getName() == "SELECT_PROFESSION");
    assert(colonyScreen.getActiveDialog()->useSmallFont() == true);
    const auto& paginatedPage1 = colonyScreen.getActiveDialog()->getOptions();
    assert(paginatedPage1.size() == 4);
    assert(paginatedPage1.back().text == "(More)");
    assert(paginatedPage1.back().rightText == "(F1 for Help)");

    // Activating (More) on the final in-colony page via handleEvent cycles into SELECT_BARRIER_PROFESSION
    colonyScreen.getActiveDialog()->setSelectedIndex(3);
    sendEnterKey(colonyScreen);
    assert(colonyScreen.getActiveDialog() != nullptr);
    assert(colonyScreen.getActiveDialog()->getName() == "SELECT_BARRIER_PROFESSION");
    assert(colonyScreen.getActiveDialog()->getOptions().back().text == "(More)");

    // Activating (More) on SELECT_BARRIER_PROFESSION via handleEvent cycles back to SELECT_PROFESSION Page 0
    colonyScreen.getActiveDialog()->setSelectedIndex(
        static_cast<int>(colonyScreen.getActiveDialog()->getOptions().size()) - 1);
    sendEnterKey(colonyScreen);
    assert(colonyScreen.getActiveDialog() != nullptr);
    assert(colonyScreen.getActiveDialog()->getName() == "SELECT_PROFESSION");
    assert(colonyScreen.getActiveDialog()->useSmallFont() == true);
    assert(colonyScreen.getActiveDialog()->getOptions().size() == 17);
    assert(colonyScreen.getActiveDialog()->getOptions()[16].text == "(More)");

    // Activating a job option switches occupation and dismisses the dialog
    colonyScreen.getActiveDialog()->activateOption(5); // Lumberjack (job 5)
    assert(liveCol.tiles[1] == 0); // citizen stays on tile 1
    assert(liveCol.occupation[0] == 5);

    // Switch citizen 0 to indoor job (Carpenter 13): citizen moves from tile 1 into building
    Colony::assignToBuilding(liveCol, 0, 13);
    assert(liveCol.tiles[1] == -1);
    assert(liveCol.occupation[0] == 13);

    // Now citizen 0 is indoors; switch to raw resource job (Silver Miner 7):
    // Moves to best unworked tile (tile 1)
    colonyScreen.openSelectProfessionDialog(0, 0);
    colonyScreen.getActiveDialog()->activateOption(7); // Silver Miner
    assert(liveCol.tiles[1] == 0);
    assert(liveCol.occupation[0] == 7);

    std::cout << "  -> Passed!" << std::endl;
}

// 13. Test Colony View Modes (Tab 0: Resource Output, Tab 1: Units Present, Tab 2: Building) & BUY/CHANGE controls
void test_colony_view_modes_and_buttons() {
    std::cout << "Testing colony view modes and BUY/CHANGE buttons..." << std::endl;
    auto gameData = loadGameData();
    auto state = GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Test");

    Colonize::ColonyData col{};
    col.x = 4;
    col.y = 4;
    col.population = 1;
    col.buildingInProduction = 0; // Stockade
    col.hammers = 10;
    state->getColonies().push_back(col);

    ColonyScreen colonyScreen(state.get(), 0);
    colonyScreen.setGameData(std::make_shared<Colonize::GameData>(loadGameData()));
    auto dialogManager = loadDialogManager();
    colonyScreen.setDialogManager(&dialogManager);

    // 1. Initial view mode must be 0 (Resource Output tab)
    assert(colonyScreen.getActiveViewMode() == 0);

    // 2. Click in the area where BUY would be (x=220, y=140) while in Mode 0: must NOT trigger rush buy dialog
    SDL_Event clickEvent{};
    clickEvent.type = SDL_MOUSEBUTTONDOWN;
    clickEvent.button.button = SDL_BUTTON_LEFT;
    clickEvent.button.x = 220;
    clickEvent.button.y = 140;
    colonyScreen.handleEvent(clickEvent);
    assert(colonyScreen.getActiveDialog() == nullptr);

    // 3. Click on third button (x=310, y=170) -> switches to Mode 2 (Building / Construction tab)
    clickEvent.button.x = 310;
    clickEvent.button.y = 170;
    colonyScreen.handleEvent(clickEvent);
    assert(colonyScreen.getActiveViewMode() == 2);

    // 4. In Mode 2, click BUY (x=220, y=140) -> opens rush buy dialog
    clickEvent.button.x = 220;
    clickEvent.button.y = 140;
    colonyScreen.handleEvent(clickEvent);
    assert(colonyScreen.getActiveDialog() != nullptr);
    // Mouse button release must NOT immediately dismiss the dialog
    SDL_Event releaseEvent{};
    releaseEvent.type = SDL_MOUSEBUTTONUP;
    releaseEvent.button.button = SDL_BUTTON_LEFT;
    releaseEvent.button.x = 220;
    releaseEvent.button.y = 140;
    colonyScreen.handleEvent(releaseEvent);
    assert(colonyScreen.getActiveDialog() != nullptr);
    colonyScreen.closeActiveDialog();
    assert(colonyScreen.getActiveDialog() == nullptr);

    // 5. In Mode 2, click CHANGE (x=280, y=140) -> opens construction selection dialog
    clickEvent.button.x = 280;
    clickEvent.button.y = 140;
    colonyScreen.handleEvent(clickEvent);
    assert(colonyScreen.getActiveDialog() != nullptr);
    // Mouse button release must NOT immediately dismiss the dialog
    releaseEvent.button.x = 280;
    releaseEvent.button.y = 140;
    colonyScreen.handleEvent(releaseEvent);
    assert(colonyScreen.getActiveDialog() != nullptr);
    colonyScreen.closeActiveDialog();
    assert(colonyScreen.getActiveDialog() == nullptr);

    // 6. Press key '1' -> switches to Mode 0 (Resource Output)
    SDL_Event keyEvent{};
    keyEvent.type = SDL_KEYDOWN;
    keyEvent.key.keysym.sym = SDLK_1;
    colonyScreen.handleEvent(keyEvent);
    assert(colonyScreen.getActiveViewMode() == 0);

    // 7. Press key 'b' -> switches to Mode 2 and opens rush buy dialog
    keyEvent.key.keysym.sym = SDLK_b;
    colonyScreen.handleEvent(keyEvent);
    assert(colonyScreen.getActiveViewMode() == 2);
    assert(colonyScreen.getActiveDialog() != nullptr);
    colonyScreen.closeActiveDialog();
    assert(colonyScreen.getActiveDialog() == nullptr);

    std::cout << "  -> Passed!" << std::endl;
}

void test_indoor_colonist_appearance_and_hammers() {
    std::cout << "Testing indoor colonist appearance in front of buildings & hammer display..." << std::endl;
    auto gameData = loadGameData();
    GameState state;

    Colonize::ColonyData colony{};
    std::strncpy(colony.name, "Recife", sizeof(colony.name) - 1);
    colony.x = 10;
    colony.y = 10;
    colony.nation = 0;
    std::strncpy(colony.name, "Isabella", sizeof(colony.name));
    colony.population = 2;
    colony.buildings.carpentersShop = 1;
    colony.buildings.blacksmithsHouse = 1;
    for (int t = 0; t < 8; ++t) colony.tiles[t] = -1;

    // Colonist 0: Master Blacksmith (profession 14), assigned to Carpenter's Shop (occupation 13)
    colony.profession[0] = 14; // Master Blacksmith
    colony.occupation[0] = 13; // Carpenter
    // Colonist 1: Free colonist on grass
    colony.profession[1] = 0;
    colony.occupation[1] = 19;

    colony.buildingInProduction = 1; // Fort (cost = 120 hammers, 100 tools)
    colony.hammers = 40;
    colony.stock[static_cast<int>(Colonize::CargoType::Tools)] = 30; // 30 tools (missing 70)

    int cIdx = state.addColony(colony);
    ColonyScreen colonyScreen(&state, cIdx, 2);

    auto spots = colonyScreen.getIndoorWorkerSpots(colony);
    assert(spots.size() == 1);
    assert(spots[0].citizenIndex == 0);
    assert(spots[0].occupation == 13);
    // Layout 0: Carpenter's shop is at (15, 102), w=44, h=22 -> single colonist centered at frontage x = 45, y = 110 (lowered 2px)
    assert(spots[0].x == 45);
    assert(spots[0].y == 110);

    // Test 2 colonists in Carpenter's shop -> evenly spaced across frontage
    colony.occupation[1] = 13; // Carpenter
    auto spots2 = colonyScreen.getIndoorWorkerSpots(colony);
    assert(spots2.size() == 2);
    assert(spots2[0].x == 39);
    assert(spots2[1].x == 51);

    // Reset colonist 1 back to grass for remaining tests
    colony.occupation[1] = 19;

    // Test clicking directly on the indoor worker in front of the carpenter's shop
    SDL_Event clickEvent{};
    clickEvent.type = SDL_MOUSEBUTTONDOWN;
    clickEvent.button.button = SDL_BUTTON_LEFT;
    clickEvent.button.x = spots[0].x + 2;
    clickEvent.button.y = spots[0].y + 2;
    colonyScreen.handleEvent(clickEvent);

    assert(colonyScreen.getActiveUnitType() == ColonyScreen::ActiveUnitType::Citizen);
    assert(colonyScreen.getSelectedCitizenIndex() == 0);
    assert(colonyScreen.getFocusTarget() == ColonyScreen::FocusTarget::SettlementBuilding);

    // Test building tools requirements and costs
    int cost = Colony::getProjectCost(colony.buildingInProduction, &gameData);
    int toolsReq = Colony::getProjectToolsRequired(colony.buildingInProduction, &gameData);
    assert(cost == 120);
    assert(toolsReq == 100);

    // Test Colony::hasBuilding
    Colonize::BuildingFlags b{};
    assert(Colony::hasBuilding(b, 0) == false); // Stockade tier 1
    assert(Colony::hasBuilding(b, 1) == false); // Fort tier 2
    b.stockade = 1;
    assert(Colony::hasBuilding(b, 0) == true);
    assert(Colony::hasBuilding(b, 1) == false);
    b.stockade = 2;
    assert(Colony::hasBuilding(b, 0) == true);
    assert(Colony::hasBuilding(b, 1) == true);
    assert(Colony::hasBuilding(b, 2) == false);

    // Test Colony model hammer methods
    Colony colModel(state.getColonies()[cIdx], state, &gameData);
    assert(colModel.getHammers() == 40);
    colModel.addHammers(5);
    assert(colModel.getHammers() == 45);
    colModel.setHammers(40);
    assert(colModel.getHammers() == 40);

    // Test SaveGame persistence of colony hammers and production
    auto save = state.toSaveGame();
    assert(save.getColonies()[cIdx].hammers == 40);
    assert(save.getColonies()[cIdx].buildingInProduction == 1);
    auto reloaded = GameState::loadFromSaveGame(save);
    assert(reloaded->getColonies()[cIdx].hammers == 40);
    assert(reloaded->getColonies()[cIdx].buildingInProduction == 1);

    // Test: clicking on an empty building while a colonist is selected does NOT move the colonist
    auto& colRef = state.getColonies()[cIdx];
    colRef.buildings.blacksmithsHouse = 1;
    assert(colRef.occupation[1] == 19); // Citizen 1 on grass
    SDL_Event grassClick{};
    grassClick.type = SDL_MOUSEBUTTONDOWN;
    grassClick.button.button = SDL_BUTTON_LEFT;
    grassClick.button.x = 2 + 1 * 12 + 2;
    grassClick.button.y = 145;
    colonyScreen.handleEvent(grassClick);
    assert(colonyScreen.getActiveUnitType() == ColonyScreen::ActiveUnitType::Citizen);
    assert(colonyScreen.getSelectedCitizenIndex() == 1);

    // Click on Blacksmith's house (layout 0: x=173, y=19, w=23, h=27)
    SDL_Event bldgClick{};
    bldgClick.type = SDL_MOUSEBUTTONDOWN;
    bldgClick.button.button = SDL_BUTTON_LEFT;
    bldgClick.button.x = 175;
    bldgClick.button.y = 25;
    colonyScreen.handleEvent(bldgClick);
    assert(colRef.occupation[1] == 19); // Must NOT move to blacksmith on click

    // Test: clicking on sentry colonist at the fence switches selection and does NOT trigger abandon dialog
    Colonize::UnitData sentryUnit{};
    sentryUnit.x = colRef.x;
    sentryUnit.y = colRef.y;
    sentryUnit.owner = colRef.nation;
    sentryUnit.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    sentryUnit.order = static_cast<uint8_t>(Colonize::UnitOrder::Sentry);
    state.addUnit(sentryUnit);

    SDL_Event sentryClick{};
    sentryClick.type = SDL_MOUSEBUTTONDOWN;
    sentryClick.button.button = SDL_BUTTON_LEFT;
    sentryClick.button.x = 123 + 34 + 2;
    sentryClick.button.y = 107 + 3 + 2;
    colonyScreen.handleEvent(sentryClick);
    assert(colonyScreen.getActiveUnitType() == ColonyScreen::ActiveUnitType::MilitaryUnit);
    assert(colonyScreen.getFocusTarget() == ColonyScreen::FocusTarget::SettlementSentry);
    assert(!colonyScreen.hasActiveDialog());

    std::cout << "  -> Passed!" << std::endl;
}

static void test_fence_colonists_and_dragging() {
    std::cout << "Running test_fence_colonists_and_dragging()..." << std::endl;

    GameState state;
    Colonize::ColonyData colData{};
    colData.x = 10;
    colData.y = 10;
    colData.nation = 0;
    std::memcpy(colData.name, "FenceTest", 10);
    colData.population = 2;
    colData.occupation[0] = 0; // farmer
    colData.profession[0] = 19;
    colData.occupation[1] = 17; // Town Hall statesman (all citizens have a job)
    colData.profession[1] = 19;
    colData.buildings.townHall = 1;
    colData.buildings.blacksmithsHouse = 1;
    colData.tiles[0] = 0;
    for (int t = 1; t < 8; ++t) colData.tiles[t] = -1;

    int colIdx = state.addColony(colData);
    auto& colRef = state.getColonies()[colIdx];

    // 1. Add an unarmed colonist (Expert Ore Miner) to the colony tile on the map
    Colonize::UnitData outsideColonist{};
    outsideColonist.x = colRef.x;
    outsideColonist.y = colRef.y;
    outsideColonist.owner = colRef.nation;
    outsideColonist.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    outsideColonist.profession = 6; // ExpertOreMiner
    int colonistUnitIdx = state.addUnit(outsideColonist);

    ColonyScreen colonyScreen(&state, colIdx, 1);

    // Verify unarmed colonist on tile is included in stationed units at the fence
    auto stationedUnits = colonyScreen.getColonyMilitaryUnitIndices(colRef);
    assert(stationedUnits.size() == 1);
    assert(stationedUnits[0] == colonistUnitIdx);

    // Click on the colonist at the fence (layout 0: x=123, y=107 -> sentry at x=123+34=157, y=107+3=110)
    SDL_Event fenceClick{};
    fenceClick.type = SDL_MOUSEBUTTONDOWN;
    fenceClick.button.button = SDL_BUTTON_LEFT;
    fenceClick.button.x = 158;
    fenceClick.button.y = 112;
    colonyScreen.handleEvent(fenceClick);

    assert(colonyScreen.getActiveUnitType() == ColonyScreen::ActiveUnitType::MilitaryUnit);
    assert(colonyScreen.getFocusTarget() == ColonyScreen::FocusTarget::SettlementSentry);
    assert(colonyScreen.getDraggedOutsideUnitIndex() == colonistUnitIdx);

    // Drag and drop onto Town Hall (layout 0 townHall: x=87, y=12, w=53, h=37)
    SDL_Event townHallDrop{};
    townHallDrop.type = SDL_MOUSEBUTTONUP;
    townHallDrop.button.button = SDL_BUTTON_LEFT;
    townHallDrop.button.x = 95;
    townHallDrop.button.y = 20;
    colonyScreen.handleEvent(townHallDrop);

    // Colonist should now have joined the colony workforce in Town Hall!
    assert(colRef.population == 3);
    assert(colRef.occupation[2] == 17); // Statesman / Town Hall
    assert(colRef.profession[2] == 6);  // Preserved ExpertOreMiner profession
    assert(state.getUnits().empty()); // Map unit consumed
    assert(colonyScreen.getActiveUnitType() == ColonyScreen::ActiveUnitType::Citizen);
    assert(colonyScreen.getSelectedCitizenIndex() == 2);

    // 2. Add an armed Soldier to the colony tile on the map
    Colonize::UnitData armedSoldier{};
    armedSoldier.x = colRef.x;
    armedSoldier.y = colRef.y;
    armedSoldier.owner = colRef.nation;
    armedSoldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    armedSoldier.profession = 21; // Veteran Soldier
    int soldierUnitIdx = state.addUnit(armedSoldier);

    stationedUnits = colonyScreen.getColonyMilitaryUnitIndices(colRef);
    assert(stationedUnits.size() == 1);
    assert(stationedUnits[0] == soldierUnitIdx);

    // Drag soldier from fence to outdoor mini-map tile 1 (east: dx=1, dy=0 -> x=272, y=68)
    fenceClick.button.x = 158;
    fenceClick.button.y = 112;
    colonyScreen.handleEvent(fenceClick);
    assert(colonyScreen.getDraggedOutsideUnitIndex() == soldierUnitIdx);

    int initialMuskets = colRef.stock[static_cast<int>(Colonize::CargoType::Muskets)];
    SDL_Event tileDrop{};
    tileDrop.type = SDL_MOUSEBUTTONUP;
    tileDrop.button.button = SDL_BUTTON_LEFT;
    tileDrop.button.x = 272;
    tileDrop.button.y = 68;
    colonyScreen.handleEvent(tileDrop);

    assert(colRef.population == 4);
    assert(colRef.tiles[1] == 3); // Worker 3 assigned to East tile (index 1)
    assert(colRef.stock[static_cast<int>(Colonize::CargoType::Muskets)] == initialMuskets + 50); // Muskets returned!
    assert(state.getUnits().empty());

    // 3. Drag a colonist from the colony to the barrier / fence
    colonyScreen.setSelectedCitizenIndex(3);
    SDL_Event citizenClick{};
    citizenClick.type = SDL_MOUSEBUTTONDOWN;
    citizenClick.button.button = SDL_BUTTON_LEFT;
    citizenClick.button.x = 272;
    citizenClick.button.y = 68;
    colonyScreen.handleEvent(citizenClick);

    // Drop onto barrier (layout 0: x=123..196, y=107..125)
    SDL_Event barrierDrop{};
    barrierDrop.type = SDL_MOUSEBUTTONUP;
    barrierDrop.button.button = SDL_BUTTON_LEFT;
    barrierDrop.button.x = 135;
    barrierDrop.button.y = 115;
    colonyScreen.handleEvent(barrierDrop);

    // Dropping onto barrier opens the "Select a Profession for..." dialog
    assert(colonyScreen.getActiveDialog() != nullptr);
    assert(colonyScreen.getActiveDialog()->getOptions().size() >= 6);
    // Option 1 is "Colonist" (release to map)
    colonyScreen.getActiveDialog()->activateOption(1);

    assert(colRef.population == 3);
    stationedUnits = colonyScreen.getColonyMilitaryUnitIndices(colRef);
    assert(!stationedUnits.empty());
    int newOutsideUnitIdx = stationedUnits.back();
    const auto& newUnit = state.getUnits()[newOutsideUnitIdx];
    assert(newUnit.type == static_cast<uint8_t>(Colonize::UnitType::Colonist));
    assert(colonyScreen.getActiveUnitType() == ColonyScreen::ActiveUnitType::MilitaryUnit);
    assert(colonyScreen.getFocusTarget() == ColonyScreen::FocusTarget::SettlementSentry);

    assert(newUnit.moves == 0);
    assert(newUnit.order == 0);
    assert(state.getActiveUnitIndex() == newOutsideUnitIdx);

    // 4. Verify getGateUnits includes only outside units on the map (no unassigned citizens)
    auto gateUnits = colonyScreen.getGateUnits(colRef);
    assert(gateUnits.size() == 1);
    assert(gateUnits[0].kind == Viceroy::ColonyScreen::GateUnitInfo::Kind::OutsideUnit);
    assert(gateUnits[0].globalUnitIndex == newOutsideUnitIdx);

    // Click on the newly freed colonist at the fence (1 sentry: startX = 123 + 34 = 157, y = 107 + 5 = 112)
    SDL_Event gateClick{};
    gateClick.type = SDL_MOUSEBUTTONDOWN;
    gateClick.button.button = SDL_BUTTON_LEFT;
    gateClick.button.x = 158;
    gateClick.button.y = 114;
    colonyScreen.handleEvent(gateClick);
    assert(colonyScreen.getActiveUnitType() == ColonyScreen::ActiveUnitType::MilitaryUnit);
    assert(colonyScreen.getSelectedMilitaryUnitIndex() == 0);
    assert(colonyScreen.getFocusTarget() == ColonyScreen::FocusTarget::SettlementSentry);
    assert(colonyScreen.getDraggedOutsideUnitIndex() == newOutsideUnitIdx);

    // 5. Exit colony screen -> active unit is the freed colonist, ready for orders on map
    SDL_Event exitKey{};
    exitKey.type = SDL_KEYDOWN;
    exitKey.key.keysym.sym = SDLK_ESCAPE;
    auto res = colonyScreen.handleEvent(exitKey);
    assert(res == Viceroy::ScreenResult::PopScreen);
    assert(state.getActiveUnitIndex() == newOutsideUnitIdx);
    const auto& activeUnit = state.getUnits()[state.getActiveUnitIndex()];
    assert(activeUnit.moves == 0);
    assert(activeUnit.order == 0);
    assert(activeUnit.type == static_cast<uint8_t>(Colonize::UnitType::Colonist));

    std::cout << "  -> Passed!" << std::endl;
}

// 16. Test Cargo Drag-and-Drop and Transfer between Warehouse and Carriers (Ships / Wagons)
void test_colony_cargo_drag_and_transfer() {
    std::cout << "Testing Colony cargo drag-and-drop & carrier transfer..." << std::endl;
    auto gameData = loadGameData();

    GameState state;
    state.setGameData(&gameData);
    for (int y = 0; y < Colonize::MAP_HEIGHT; ++y) {
        for (int x = 0; x < Colonize::MAP_WIDTH; ++x) {
            state.setTile(0, x, y, makeTile(0x00));
        }
    }

    // Set up colony at (10, 10)
    Colonize::ColonyData colData{};
    colData.x = 10;
    colData.y = 10;
    colData.nation = static_cast<uint8_t>(Colonize::Nation::Dutch);
    colData.population = 3;
    colData.stock[3] = 44;   // Cotton: 44
    colData.stock[5] = 100;  // Lumber: 100
    colData.stock[0] = 150;  // Food: 150
    int colIdx = state.addColony(colData);
    auto& colRef = state.getColonies()[colIdx];

    // Add Privateer (capacity 2) docked at colony
    Colonize::UnitData privateer{};
    privateer.x = 10;
    privateer.y = 10;
    privateer.owner = static_cast<uint8_t>(Colonize::Nation::Dutch);
    privateer.type = static_cast<uint8_t>(Colonize::UnitType::Privateer);
    privateer.holdsOccupied = 0;
    int privIdx = state.addUnit(privateer);

    // 1. Direct transfer logic
    assert(Colony::getCarrierCargoCapacity(state.getUnits()[privIdx], &gameData) == 2);
    assert(Colony::isCarrierUnit(state.getUnits()[privIdx], &gameData));

    // Transfer Cotton (44 units)
    bool ok = Colony::transferCargoToCarrier(colRef, state, 3, privIdx, -1, &gameData);
    assert(ok);
    assert(colRef.stock[3] == 0); // Debited
    assert(state.getUnits()[privIdx].getCargoItem(0) == 3);
    assert(state.getUnits()[privIdx].cargoHold[0] == 44);
    assert(state.getUnits()[privIdx].holdsOccupied == 1);

    // Transfer Lumber (100 units)
    ok = Colony::transferCargoToCarrier(colRef, state, 5, privIdx, -1, &gameData);
    assert(ok);
    assert(colRef.stock[5] == 0); // Debited
    assert(state.getUnits()[privIdx].getCargoItem(1) == 5);
    assert(state.getUnits()[privIdx].cargoHold[1] == 100);
    assert(state.getUnits()[privIdx].holdsOccupied == 2);

    // Attempt transfer Food (150 units) when Privateer is full (2/2 holds)
    ok = Colony::transferCargoToCarrier(colRef, state, 0, privIdx, -1, &gameData);
    assert(!ok); // Rejected: no available space
    assert(colRef.stock[0] == 150); // Unchanged

    // Unload slot 0 (Cotton 44) -> compacts remaining hold (Lumber 100) into slot 0
    ok = Colony::unloadCargoFromCarrier(colRef, state, privIdx, 0, &gameData);
    assert(ok);
    assert(colRef.stock[3] == 44); // Restored
    assert(state.getUnits()[privIdx].getCargoItem(0) == 5);
    assert(state.getUnits()[privIdx].cargoHold[0] == 100);
    assert(state.getUnits()[privIdx].holdsOccupied == 1);

    // Transfer Food (150 units) into Privateer: fills slot 1 with max 100
    ok = Colony::transferCargoToCarrier(colRef, state, 0, privIdx, -1, &gameData);
    assert(ok);
    assert(colRef.stock[0] == 50); // 150 - 100 = 50 left
    assert(state.getUnits()[privIdx].getCargoItem(1) == 0);
    assert(state.getUnits()[privIdx].cargoHold[1] == 100);
    assert(state.getUnits()[privIdx].holdsOccupied == 2);

    // Add Wagon Train (capacity 2) docked at colony
    Colonize::UnitData wagon{};
    wagon.x = 10;
    wagon.y = 10;
    wagon.owner = static_cast<uint8_t>(Colonize::Nation::Dutch);
    wagon.type = static_cast<uint8_t>(Colonize::UnitType::WagonTrain);
    wagon.holdsOccupied = 0;
    int wagonIdx = state.addUnit(wagon);
    assert(Colony::getCarrierCargoCapacity(state.getUnits()[wagonIdx], &gameData) == 2);

    // Transfer remaining 50 Food to Wagon Train
    ok = Colony::transferCargoToCarrier(colRef, state, 0, wagonIdx, -1, &gameData);
    assert(ok);
    assert(colRef.stock[0] == 0);
    assert(state.getUnits()[wagonIdx].getCargoItem(0) == 0);
    assert(state.getUnits()[wagonIdx].cargoHold[0] == 50);
    assert(state.getUnits()[wagonIdx].holdsOccupied == 1);

    // Add 30 Food back to colony stock and top up the Wagon Train hold
    colRef.stock[0] = 30;
    ok = Colony::transferCargoToCarrier(colRef, state, 0, wagonIdx, -1, &gameData);
    assert(ok);
    assert(colRef.stock[0] == 0);
    assert(state.getUnits()[wagonIdx].cargoHold[0] == 80); // Topped up from 50 to 80
    assert(state.getUnits()[wagonIdx].holdsOccupied == 1);

    // 2. UI Drag-and-Drop via ColonyScreen handleEvent
    ColonyScreen screen(&state, colIdx);
    auto dialogManager = loadDialogManager();
    screen.setDialogManager(&dialogManager);
    screen.setGameData(std::make_shared<Colonize::GameData>(gameData));
    screen.setSelectedDockUnitIndex(1); // Select Wagon Train

    // Put 20 Ore in colony stock (bin 6)
    colRef.stock[6] = 20;

    // Start drag on Ore warehouse bin (bin 6: x = 6 * 19 + 5 = 119, y = 185)
    SDL_Event md{};
    md.type = SDL_MOUSEBUTTONDOWN;
    md.button.button = SDL_BUTTON_LEFT;
    md.button.x = 119;
    md.button.y = 185;
    screen.handleEvent(md);
    assert(screen.getDraggedCargoBin() == 6);

    // Drag motion
    SDL_Event mm{};
    mm.type = SDL_MOUSEMOTION;
    mm.motion.x = 150;
    mm.motion.y = 150;
    screen.handleEvent(mm);

    // Drop on dock area (x = 150, y = 150)
    SDL_Event mu{};
    mu.type = SDL_MOUSEBUTTONUP;
    mu.button.button = SDL_BUTTON_LEFT;
    mu.button.x = 150;
    mu.button.y = 150;
    screen.handleEvent(mu);

    assert(colRef.stock[6] == 0);
    assert(state.getUnits()[wagonIdx].getCargoItem(1) == 6);
    assert(state.getUnits()[wagonIdx].cargoHold[1] == 20);
    assert(state.getUnits()[wagonIdx].holdsOccupied == 2);

    // Click on Wagon Train slot 1 on the pier (slot 1: x = 128 + 12 = 140, y = 166)
    // to unload back to warehouse
    SDL_Event slotDown{};
    slotDown.type = SDL_MOUSEBUTTONDOWN;
    slotDown.button.button = SDL_BUTTON_LEFT;
    slotDown.button.x = 140;
    slotDown.button.y = 166;
    screen.handleEvent(slotDown);
    assert(screen.getDraggedCarrierSlot() == 1);

    // Release mouse at same location (click unload)
    SDL_Event slotUp{};
    slotUp.type = SDL_MOUSEBUTTONUP;
    slotUp.button.button = SDL_BUTTON_LEFT;
    slotUp.button.x = 140;
    slotUp.button.y = 166;
    screen.handleEvent(slotUp);

    assert(colRef.stock[6] == 20); // Ore restored to colony stock!
    assert(state.getUnits()[wagonIdx].cargoHold[1] == 0);
    assert(state.getUnits()[wagonIdx].holdsOccupied == 1);

    // 3. Test Warehouse Capacity Warning (@WAREHOUSEFULL) on unload
    // Set colony stock to 90 Ore (capacity is 100)
    colRef.stock[6] = 90;
    // Load 20 Ore into Wagon Train slot 1
    state.getUnits()[wagonIdx].setCargoItem(1, 6);
    state.getUnits()[wagonIdx].cargoHold[1] = 20;
    state.getUnits()[wagonIdx].holdsOccupied = 2;

    // Unload slot 1 (20 Ore): 90 + 20 = 110 > 100 -> triggers WAREHOUSEFULL confirmation dialog
    screen.handleEvent(slotDown);
    screen.handleEvent(slotUp);
    assert(screen.getActiveDialog() != nullptr);
    assert(screen.getActiveDialog()->getName() == "WAREHOUSEFULL");

    // Cancel with Option 0: "Never mind."
    screen.getActiveDialog()->activateOption(0);
    screen.closeActiveDialog();
    assert(screen.getActiveDialog() == nullptr);
    assert(colRef.stock[6] == 90); // Unchanged!
    assert(state.getUnits()[wagonIdx].cargoHold[1] == 20);

    // Try again and confirm with Option 1: "Unload anyway."
    screen.handleEvent(slotDown);
    screen.handleEvent(slotUp);
    assert(screen.getActiveDialog() != nullptr);
    screen.getActiveDialog()->activateOption(1);
    screen.closeActiveDialog();
    assert(screen.getActiveDialog() == nullptr);
    assert(colRef.stock[6] == 110); // Unloaded despite exceeding capacity!
    assert(state.getUnits()[wagonIdx].cargoHold[1] == 0);

    // Food (cargo 0) is exempt from warehouse capacity warning: unloads directly even if > 100
    colRef.stock[0] = 90;
    state.getUnits()[wagonIdx].setCargoItem(0, 0); // Food
    state.getUnits()[wagonIdx].cargoHold[0] = 50;  // 90 + 50 = 140 > 100
    SDL_Event foodSlotDown{};
    foodSlotDown.type = SDL_MOUSEBUTTONDOWN;
    foodSlotDown.button.button = SDL_BUTTON_LEFT;
    foodSlotDown.button.x = 128; // slot 0
    foodSlotDown.button.y = 166;
    screen.handleEvent(foodSlotDown);
    SDL_Event foodSlotUp{};
    foodSlotUp.type = SDL_MOUSEBUTTONUP;
    foodSlotUp.button.button = SDL_BUTTON_LEFT;
    foodSlotUp.button.x = 128;
    foodSlotUp.button.y = 166;
    screen.handleEvent(foodSlotUp);
    assert(screen.getActiveDialog() == nullptr); // No warning dialog for food!
    assert(colRef.stock[0] == 140);
    assert(state.getUnits()[wagonIdx].cargoHold[0] == 0);

    std::cout << "  -> Passed!" << std::endl;
}

void test_colony_indian_land_interaction() {
    std::cout << "Running test_colony_indian_land_interaction..." << std::endl;

    GameState state;
    Colonize::GameData gameData;
    gameData.load(ViceroyTest::getAssetsDirString());

    Colonize::ColonyData col{};
    std::strncpy(col.name, "New Jamestown", sizeof(col.name) - 1);
    col.x = 20;
    col.y = 20;
    col.nation = 0; // English
    col.population = 2;
    for (int t = 0; t < 8; ++t) col.tiles[t] = -1;
    col.tiles[0] = 0; // citizen 0 works tile 0
    col.occupation[0] = 0;
    col.tiles[6] = -1; // tile 3 unworked
    col.occupation[1] = 19; // citizen 1 on grass

    int colIdx = state.addColony(col);
    assert(colIdx == 0);

    // Setup tile 3 at (21, 21) as Indian land owned by Apache (Tribe 9 - 4 = 5)
    Colonize::MapTile t2{};
    t2.full = 0x91; // owner = 9 (Apache), bit 0 = 1
    state.setTile(2, 21, 21, t2);

    // Setup land terrain on (21, 21) (Plains, no forest)
    Colonize::MapTile t0{};
    t0.full = 0x02; // Plains
    state.setTile(0, 21, 21, t0);

    // Initial state: 200 gold, 10 aggression, no founding father exemption
    state.setGold(Colonize::Nation::English, 200);
    state.getIndianRelations(5)->aggr[0].aggr = 10;
    state.setFoundingFatherOwner(2, -1);
    state.setFoundingFatherOwner(12, -1);

    auto dialogManager = loadDialogManager();

    // Helper lambda to simulate drag and drop from grass to tile 3
    auto dragDropToTile3 = [&dialogManager](ColonyScreen& screen) {
        screen.setDialogManager(&dialogManager);
        SDL_Event md{};
        md.type = SDL_MOUSEBUTTONDOWN;
        md.button.button = SDL_BUTTON_LEFT;
        md.button.x = 12; // citizen 1 on grass (x = 10..16, y = 143..159)
        md.button.y = 150;
        screen.handleEvent(md);

        SDL_Event mu{};
        mu.type = SDL_MOUSEBUTTONUP;
        mu.button.button = SDL_BUTTON_LEFT;
        mu.button.x = 284; // minimap tile 3 (dx=1, dy=1)
        mu.button.y = 92;
        screen.handleEvent(mu);
    };

    // =========================================================================
    // 1. Option 0: Cancel / Respect wishes
    // =========================================================================
    {
        ColonyScreen screen(&state, colIdx);
        dragDropToTile3(screen);

        assert(screen.hasActiveDialog());
        auto dlg = screen.getActiveDialog();
        assert(dlg != nullptr);
        assert(dlg->getName() == "INDIANLAND");
        assert(dlg->getPortraitAsset() == "IND5A0.SS"); // Apache alarm 0
        assert(dlg->getOptions().size() == 3);

        // Activate option 0: "Very well, we shall respect your wishes."
        dlg->activateOption(0);
        assert(!screen.hasActiveDialog());

        auto& colRef = state.getColonies()[colIdx];
        assert(colRef.tiles[6] == -1); // Colonist was NOT moved to tile 3
        assert(state.getGold(Colonize::Nation::English) == 200); // Treasury untouched
        assert(state.getTile(2, 21, 21).full == 0x91); // Indian land claim preserved
    }

    // =========================================================================
    // 2. Option 1 with insufficient gold -> shows @NOTENOUGH
    // =========================================================================
    {
        state.setGold(Colonize::Nation::English, 20); // Not enough for ~110 gold compensation

        ColonyScreen screen(&state, colIdx);
        dragDropToTile3(screen);

        assert(screen.hasActiveDialog());
        auto dlg = screen.getActiveDialog();
        assert(dlg != nullptr);
        assert(dlg->getName() == "INDIANLAND");

        // Activate option 1: "We offer you %NUMBER1$ for this land."
        dlg->activateOption(1);

        // Dialog should be replaced by @NOTENOUGH
        assert(screen.hasActiveDialog());
        auto notEnoughDlg = screen.getActiveDialog();
        assert(notEnoughDlg != nullptr);
        assert(notEnoughDlg->getName() == "NOTENOUGH");
        assert(notEnoughDlg->getPortraitAsset() == "MSS2.SS"); // Treasury/Economic Advisor

        auto& colRef = state.getColonies()[colIdx];
        assert(colRef.tiles[6] == -1); // Colonist was NOT moved
        assert(state.getGold(Colonize::Nation::English) == 20); // Gold NOT deducted

        // Dismiss @NOTENOUGH
        SDL_Event esc{};
        esc.type = SDL_KEYDOWN;
        esc.key.keysym.sym = SDLK_ESCAPE;
        screen.handleEvent(esc);
        assert(!screen.hasActiveDialog());
    }

    // =========================================================================
    // 3. Option 1 with sufficient gold -> debits gold, clears claim, shows @INDIANBRIBE
    // =========================================================================
    {
        state.setGold(Colonize::Nation::English, 500); // Plenty of gold
        const int expectedCompensation = 100 + 10; // base 100 + aggr 10 = 110

        ColonyScreen screen(&state, colIdx);
        dragDropToTile3(screen);

        assert(screen.hasActiveDialog());
        auto dlg = screen.getActiveDialog();
        assert(dlg != nullptr);
        assert(dlg->getName() == "INDIANLAND");

        // Activate option 1
        dlg->activateOption(1);

        auto& colRef = state.getColonies()[colIdx];
        assert(colRef.tiles[6] == 1);
        assert(state.getGold(Colonize::Nation::English) == 500 - expectedCompensation); // Gold debited!
        assert(((state.getTile(2, 21, 21).full >> 4) & 0x0F) == 0); // Claim cleared to European nation 0!
        assert((state.getTile(1, 21, 21).full & 0x10) != 0); // European claim bit set in Layer 1!

        // Dialog should now be replaced by follow-up @INDIANBRIBE
        assert(screen.hasActiveDialog());
        auto bribeDlg = screen.getActiveDialog();
        assert(bribeDlg != nullptr);
        assert(bribeDlg->getName() == "INDIANBRIBE");
        assert(bribeDlg->getPortraitAsset() == "IND5A0.SS"); // Indian chieftain portrait

        // Dismiss @INDIANBRIBE
        SDL_Event ret{};
        ret.type = SDL_KEYDOWN;
        ret.key.keysym.sym = SDLK_RETURN;
        screen.handleEvent(ret);
        assert(!screen.hasActiveDialog());
    }

    // =========================================================================
    // 4. Option 2: Seize land -> clears claim, moves colonist, raises alarm
    // =========================================================================
    {
        // Reset tile 3 back to unworked, Indian claim, and move colonist 1 back to grass
        auto& colRef = state.getColonies()[colIdx];
        colRef.tiles[6] = -1;
        colRef.occupation[1] = 19;
        Colonize::MapTile t1Reset{};
        state.setTile(1, 21, 21, t1Reset);
        t2.full = 0x91;
        state.setTile(2, 21, 21, t2);
        state.getIndianRelations(5)->aggr[0].aggr = 10;

        ColonyScreen screen(&state, colIdx);
        dragDropToTile3(screen);

        assert(screen.hasActiveDialog());
        auto dlg = screen.getActiveDialog();
        assert(dlg != nullptr);
        assert(dlg->getName() == "INDIANLAND");

        // Activate option 2: "You are mistaken; this is OUR land now!"
        dlg->activateOption(2);
        assert(!screen.hasActiveDialog());

        assert(colRef.tiles[6] == 1); // Colonist 1 IS moved to tile 3!
        assert(((state.getTile(2, 21, 21).full >> 4) & 0x0F) == 0); // Claim cleared to nation 0!
        assert((state.getTile(1, 21, 21).full & 0x10) != 0); // European claim bit set in Layer 1!
        assert(state.getIndianRelations(5)->aggr[0].aggr == 30); // Aggression increased from 10 to 30!
    }

    // =========================================================================
    // 5. Founding Father Exemption: Peter Minuit (Father 2) / Paul Revere (Father 12)
    // =========================================================================
    {
        // Reset tile 3 back to unworked, Indian claim, colonist 1 to grass
        auto& colRef = state.getColonies()[colIdx];
        colRef.tiles[6] = -1;
        colRef.occupation[1] = 19;
        Colonize::MapTile t1Reset{};
        state.setTile(1, 21, 21, t1Reset);
        t2.full = 0x91;
        state.setTile(2, 21, 21, t2);
        state.setGold(Colonize::Nation::English, 200);

        // Grant Peter Minuit (Father 2)
        state.setFoundingFatherOwner(2, 0);

        ColonyScreen screenMinuit(&state, colIdx);
        dragDropToTile3(screenMinuit);

        // No dialog should appear!
        assert(!screenMinuit.hasActiveDialog());
        assert(colRef.tiles[6] == 1); // Directly moved!
        assert(state.getGold(Colonize::Nation::English) == 200); // Gold NOT debited!

        // Reset and grant Paul Revere (Father 12)
        colRef.tiles[6] = -1;
        colRef.occupation[1] = 19;
        state.setTile(1, 21, 21, t1Reset);
        state.setTile(2, 21, 21, t2);
        state.setFoundingFatherOwner(2, -1);
        state.setFoundingFatherOwner(12, 0); // Paul Revere

        ColonyScreen screenRevere(&state, colIdx);
        dragDropToTile3(screenRevere);

        // No dialog should appear!
        assert(!screenRevere.hasActiveDialog());
        assert(colRef.tiles[6] == 1); // Directly moved!
        assert(state.getGold(Colonize::Nation::English) == 200); // Gold NOT debited!
    }

    std::cout << "  -> Passed!" << std::endl;
}

static void test_barrier_profession_selection_dialog() {
    std::cout << "Testing Barrier Profession Selection Dialog & Equipping..." << std::endl;

    GameState state;

    // Add a ship unit at index 0 (matching Save 4 scenario) to verify unlinked units aren't treated as passengers
    Colonize::UnitData ship{};
    ship.x = 20;
    ship.y = 20;
    ship.type = static_cast<uint8_t>(Colonize::UnitType::Privateer);
    ship.owner = static_cast<uint8_t>(Colonize::Nation::Dutch);
    state.addUnit(ship);

    Colonize::ColonyData col{};
    std::strncpy(col.name, "Recife", sizeof(col.name));
    col.x = 20;
    col.y = 20;
    col.nation = static_cast<uint8_t>(Colonize::Nation::Dutch);
    col.population = 4;
    col.buildings.carpentersShop = 1;
    col.occupation[0] = 13; // Carpenter
    col.profession[0] = 19; // Free Colonist
    col.occupation[1] = 6;  // Ore Miner
    col.profession[1] = 19;
    col.occupation[2] = 8;  // Fisherman
    col.profession[2] = 19;
    col.occupation[3] = 17; // Town Hall
    col.profession[3] = 19;

    // Stock: 100 tools, 0 muskets, 50 horses
    col.stock[static_cast<int>(Colonize::CargoType::Tools)] = 100;
    col.stock[static_cast<int>(Colonize::CargoType::Muskets)] = 0;
    col.stock[static_cast<int>(Colonize::CargoType::Horses)] = 50;

    int colIdx = state.addColony(col);
    auto& colRef = state.getColonies()[colIdx];

    ColonyScreen screen(&state, colIdx);
    screen.setGameData(std::make_shared<Colonize::GameData>(loadGameData()));

    // 1. Open dialog for citizen 0 (Free Colonist working as Carpenter)
    screen.openBarrierProfessionDialog(0);
    assert(screen.hasActiveDialog());
    const auto& dlg = screen.getActiveDialog();
    assert(dlg != nullptr);

    // Verify Title
    const auto& lines = dlg->getLines();
    assert(!lines.empty());
    assert(lines[0].getPlainText().find("Select a Profession for") != std::string::npos);
    assert(lines[0].getPlainText().find("Free Colonists") != std::string::npos);
    assert(lines[0].getPlainText().find("(Carpenter):") != std::string::npos);

    // Verify Options
    const auto& opts = dlg->getOptions();
    assert(opts.size() == 7);
    assert(opts[0].text == "Carpenter");
    assert(opts[0].enabled == true);

    assert(opts[1].text == "Colonist");
    assert(opts[1].enabled == true);

    assert(opts[2].text == "Pioneer");
    assert(opts[2].rightText.find("100") != std::string::npos);
    assert(opts[2].rightText.find("Tools") != std::string::npos);
    assert(opts[2].enabled == true);

    assert(opts[3].text == "Soldier");
    assert(opts[3].rightText.find("50") != std::string::npos);
    assert(opts[3].rightText.find("Muskets") != std::string::npos);
    assert(opts[3].enabled == false); // 0 muskets in stock

    assert(opts[4].text == "Scout");
    assert(opts[4].rightText.find("50") != std::string::npos);
    assert(opts[4].rightText.find("Horses") != std::string::npos);
    assert(opts[4].enabled == true); // 50 horses in stock

    assert(opts[5].text == "Dragoon");
    assert(opts[5].rightText.find("50") != std::string::npos);
    assert(opts[5].enabled == false); // Muskets < 50

    assert(opts[6].text == "(More)");
    assert(opts[6].rightText.find("F1 for Help") != std::string::npos);
    assert(opts[6].enabled == true);

    // Test Option 0: Choosing Carpenter keeps citizen in colony unchanged
    dlg->activateOption(0);
    assert(colRef.population == 4);
    assert(colRef.occupation[0] == 13);
    assert(!screen.hasActiveDialog());

    // 2. Open dialog again and choose Scout (Option 4)
    screen.openBarrierProfessionDialog(0);
    assert(screen.hasActiveDialog());
    screen.getActiveDialog()->activateOption(4);

    assert(colRef.population == 3);
    assert(colRef.stock[static_cast<int>(Colonize::CargoType::Horses)] == 0);
    auto militaryUnits = screen.getColonyMilitaryUnitIndices(colRef);
    assert(!militaryUnits.empty());
    const auto& scoutUnit = state.getUnits()[militaryUnits.back()];
    assert(scoutUnit.type == static_cast<uint8_t>(Colonize::UnitType::Scout));
    assert(scoutUnit.moves == 0);
    assert(scoutUnit.order == 0);

    // 3. Test Pioneer equipping with 60 tools
    colRef.stock[static_cast<int>(Colonize::CargoType::Tools)] = 65; // Multiples of 20 = 60
    screen.openBarrierProfessionDialog(0);
    assert(screen.hasActiveDialog());
    const auto& dlg2 = screen.getActiveDialog();
    assert(dlg2->getOptions()[2].rightText.find("60") != std::string::npos);
    assert(dlg2->getOptions()[2].enabled == true);
    dlg2->activateOption(2);

    assert(colRef.population == 2);
    assert(colRef.stock[static_cast<int>(Colonize::CargoType::Tools)] == 5);
    militaryUnits = screen.getColonyMilitaryUnitIndices(colRef);
    const auto& pioneerUnit = state.getUnits()[militaryUnits.back()];
    assert(pioneerUnit.type == static_cast<uint8_t>(Colonize::UnitType::Pioneer));

    // 4. Test Dragoon equipping with 50 muskets and 50 horses
    // Add citizen so population stays > 1
    colRef.population = 3;
    colRef.occupation[2] = 17;
    colRef.profession[2] = 19;
    colRef.stock[static_cast<int>(Colonize::CargoType::Muskets)] = 50;
    colRef.stock[static_cast<int>(Colonize::CargoType::Horses)] = 50;

    screen.openBarrierProfessionDialog(0);
    assert(screen.hasActiveDialog());
    const auto& dlg3 = screen.getActiveDialog();
    assert(dlg3->getOptions()[5].enabled == true); // Dragoon enabled
    dlg3->activateOption(5);

    assert(colRef.population == 2);
    assert(colRef.stock[static_cast<int>(Colonize::CargoType::Muskets)] == 0);
    assert(colRef.stock[static_cast<int>(Colonize::CargoType::Horses)] == 0);
    militaryUnits = screen.getColonyMilitaryUnitIndices(colRef);
    const auto& dragoonUnit = state.getUnits()[militaryUnits.back()];
    assert(dragoonUnit.type == static_cast<uint8_t>(Colonize::UnitType::Dragoon));

    // 5. Test Option 1: Colonist (releases colonist to the stockade / gate)
    colRef.population = 3;
    colRef.occupation[2] = 17;
    colRef.profession[2] = 19;
    screen.openBarrierProfessionDialog(0);
    assert(screen.hasActiveDialog());
    const auto& dlg4 = screen.getActiveDialog();
    assert(dlg4->getOptions()[1].text == "Colonist");
    assert(dlg4->getOptions()[1].enabled == true);
    dlg4->activateOption(1);

    assert(colRef.population == 2);
    militaryUnits = screen.getColonyMilitaryUnitIndices(colRef);
    assert(!militaryUnits.empty());
    const auto& freedUnit = state.getUnits()[militaryUnits.back()];
    assert(freedUnit.type == static_cast<uint8_t>(Colonize::UnitType::Colonist));
    assert(freedUnit.transportChain.nextUnitIdx == -1);
    assert(freedUnit.transportChain.prevUnitIdx == -1);
    auto gateUnits = screen.getGateUnits(colRef);
    assert(!gateUnits.empty());
    bool foundInGate = false;
    for (const auto& gu : gateUnits) {
        if (gu.globalUnitIndex == militaryUnits.back()) {
            foundInGate = true;
            break;
        }
    }
    assert(foundInGate);

    std::cout << "  -> Passed!" << std::endl;
}

static void test_gate_units_outside_colonists_and_reassignment() {
    std::cout << "Testing Gate Units (Stationed Outside Colonists & Reassignment)..." << std::endl;

    GameState state;

    Colonize::ColonyData col{};
    std::strncpy(col.name, "Recife", sizeof(col.name));
    col.x = 20;
    col.y = 20;
    col.nation = static_cast<uint8_t>(Colonize::Nation::Dutch);
    col.population = 3;
    col.buildings.carpentersShop = 1;
    col.buildings.townHall = 1;
    col.occupation[0] = 17; // Town Hall
    col.profession[0] = 19;
    col.occupation[1] = 6;  // Ore Miner
    col.profession[1] = 19;
    col.occupation[2] = 8;  // Fisherman
    col.profession[2] = 19;

    col.stock[static_cast<int>(Colonize::CargoType::Muskets)] = 0;
    col.stock[static_cast<int>(Colonize::CargoType::Horses)] = 0;
    col.stock[static_cast<int>(Colonize::CargoType::Tools)] = 0;

    int colIdx = state.addColony(col);
    auto& colRef = state.getColonies()[colIdx];

    // Station 5 outside units on the colony world map tile at (20, 20):
    // 1. Free Colonist
    Colonize::UnitData u0{};
    u0.x = 20; u0.y = 20; u0.owner = colRef.nation;
    u0.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    u0.profession = 19;
    state.addUnit(u0);

    // 2. Veteran Soldier (holding 50 muskets)
    Colonize::UnitData u1{};
    u1.x = 20; u1.y = 20; u1.owner = colRef.nation;
    u1.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    u1.profession = 21;
    state.addUnit(u1);

    // 3. Hardy Pioneer
    Colonize::UnitData u2{};
    u2.x = 20; u2.y = 20; u2.owner = colRef.nation;
    u2.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
    u2.profession = 20;
    state.addUnit(u2);

    // 4. Seasoned Scout
    Colonize::UnitData u3{};
    u3.x = 20; u3.y = 20; u3.owner = colRef.nation;
    u3.type = static_cast<uint8_t>(Colonize::UnitType::Scout);
    u3.profession = static_cast<uint8_t>(Colonize::Profession::SeasonedScout);
    state.addUnit(u3);

    // 5. Veteran Dragoon
    Colonize::UnitData u4{};
    u4.x = 20; u4.y = 20; u4.owner = colRef.nation;
    u4.type = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
    u4.profession = static_cast<uint8_t>(Colonize::Profession::VeteranDragoon);
    state.addUnit(u4);

    auto dialogManager = loadDialogManager();
    ColonyScreen screen(&state, colIdx);
    screen.setDialogManager(&dialogManager);
    screen.setGameData(std::make_shared<Colonize::GameData>(loadGameData()));

    // 1. Verify that all 5 outside units appear at the gate
    auto gateUnits = screen.getGateUnits(colRef);
    assert(gateUnits.size() == 5);

    // Verify dynamic spacing across fortification
    const auto& layout = screen.getBuildingLayout(screen.getBuildingLayoutIndex(colIdx, colRef));
    for (size_t i = 0; i < gateUnits.size(); ++i) {
        SDL_Point pt = ColonyScreen::getGateUnitPosition(static_cast<int>(i), static_cast<int>(gateUnits.size()), layout);
        assert(pt.x >= layout.fortification.x + 2);
        assert(pt.x <= layout.fortification.x + 71);
        assert(pt.y == layout.fortification.y + 5);
        if (i > 0) {
            SDL_Point prevPt = ColonyScreen::getGateUnitPosition(static_cast<int>(i - 1), static_cast<int>(gateUnits.size()), layout);
            assert(pt.x > prevPt.x);
        }
    }

    // 1b. Clicking each gate unit (without drag) must select THAT exact unit and open the outside profession menu (never cycle +1 or open COLONYUNIT)
    for (int i : {0, 1, 2}) {
        SDL_Point pt = ColonyScreen::getGateUnitPosition(i, static_cast<int>(gateUnits.size()), layout);
        SDL_Event down{};
        down.type = SDL_MOUSEBUTTONDOWN;
        down.button.button = SDL_BUTTON_LEFT;
        down.button.x = pt.x + 4;
        down.button.y = pt.y + 8;
        assert(screen.handleEvent(down) == ScreenResult::Continue);
        assert(screen.getActiveUnitType() == ColonyScreen::ActiveUnitType::MilitaryUnit);
        assert(screen.getSelectedMilitaryUnitIndex() == i);
        assert(screen.getFocusTarget() == ColonyScreen::FocusTarget::SettlementSentry);

        SDL_Event up{};
        up.type = SDL_MOUSEBUTTONUP;
        up.button.button = SDL_BUTTON_LEFT;
        up.button.x = pt.x + 4;
        up.button.y = pt.y + 8;
        assert(screen.handleEvent(up) == ScreenResult::Continue);
        assert(screen.getSelectedMilitaryUnitIndex() == i);
        assert(screen.getFocusTarget() == ColonyScreen::FocusTarget::SettlementSentry);
        assert(screen.getActiveDialog() != nullptr);
        assert(screen.getActiveDialog()->getName() == "SELECT_OUTSIDE_PROFESSION");

        SDL_Event esc{};
        esc.type = SDL_KEYDOWN;
        esc.key.keysym.sym = SDLK_ESCAPE;
        screen.handleEvent(esc);
        assert(screen.getActiveDialog() == nullptr);
    }

    // 1c. Clicking a unit in the "Units Present" tab (second tab in lower right) must open COLONYUNIT
    assert(screen.getActiveViewMode() == 1);
    {
        SDL_Event down{};
        down.type = SDL_MOUSEBUTTONDOWN;
        down.button.button = SDL_BUTTON_LEFT;
        down.button.x = 218;
        down.button.y = 162;
        assert(screen.handleEvent(down) == ScreenResult::Continue);
        assert(screen.getActiveUnitType() == ColonyScreen::ActiveUnitType::MilitaryUnit);
        assert(screen.getSelectedMilitaryUnitIndex() == 0);
        assert(screen.getFocusTarget() == ColonyScreen::FocusTarget::MilitaryTabUnit);

        SDL_Event up{};
        up.type = SDL_MOUSEBUTTONUP;
        up.button.button = SDL_BUTTON_LEFT;
        up.button.x = 218;
        up.button.y = 162;
        assert(screen.handleEvent(up) == ScreenResult::Continue);
        assert(screen.getActiveDialog() != nullptr);
        assert(screen.getActiveDialog()->getName() == "COLONYUNIT");

        SDL_Event esc{};
        esc.type = SDL_KEYDOWN;
        esc.key.keysym.sym = SDLK_ESCAPE;
        screen.handleEvent(esc);
        assert(screen.getActiveDialog() == nullptr);
    }

    // 2. Click on the gate sentry for unit 1 (Soldier) and drag to Carpenter's Shop
    SDL_Point ptSoldier = ColonyScreen::getGateUnitPosition(1, static_cast<int>(gateUnits.size()), layout);
    SDL_Event mouseDown{};
    mouseDown.type = SDL_MOUSEBUTTONDOWN;
    mouseDown.button.button = SDL_BUTTON_LEFT;
    mouseDown.button.x = ptSoldier.x + 4;
    mouseDown.button.y = ptSoldier.y + 8;
    assert(screen.handleEvent(mouseDown) == ScreenResult::Continue);
    assert(screen.getActiveUnitType() == ColonyScreen::ActiveUnitType::MilitaryUnit);
    assert(screen.getSelectedMilitaryUnitIndex() == 1);
    assert(screen.getFocusTarget() == ColonyScreen::FocusTarget::SettlementSentry);

    // Drop onto Carpenter's Shop
    SDL_Event mouseUp{};
    mouseUp.type = SDL_MOUSEBUTTONUP;
    mouseUp.button.button = SDL_BUTTON_LEFT;
    mouseUp.button.x = layout.carpentersShop.x + 10;
    mouseUp.button.y = layout.carpentersShop.y + 10;
    assert(screen.handleEvent(mouseUp) == ScreenResult::Continue);

    // Verify soldier joined colony workforce as Carpenter and disarmed
    assert(colRef.population == 4);
    assert(colRef.occupation[3] == 13); // Carpenter
    assert(colRef.profession[3] == 21); // Retained Veteran specialty
    assert(colRef.stock[static_cast<int>(Colonize::CargoType::Muskets)] == 50); // 50 muskets returned to stock!

    // Gate units now down to 4
    gateUnits = screen.getGateUnits(colRef);
    assert(gateUnits.size() == 4);

    std::cout << "  -> Passed!" << std::endl;
}

void test_lower_left_food_fish_and_town_hall_bells() {
    std::cout << "Testing lower left food/fish sprites and town hall liberty bells..." << std::endl;
    auto gameData = std::make_shared<Colonize::GameData>(loadGameData());
    auto state = GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Test");
    state->setGameData(gameData.get());

    Colonize::ColonyData col{};
    col.x = 4;
    col.y = 4;
    col.population = 2;
    col.buildings.townHall = 1;
    col.profession[0] = 20; // Free Colonist
    col.occupation[0] = 0;  // Farmer
    col.profession[1] = 20; // Free Colonist
    col.occupation[1] = 8;  // Fisherman
    col.tiles[0] = 0;
    col.tiles[1] = 1;
    for (int t = 2; t < 8; ++t) col.tiles[t] = -1;
    state->getColonies().push_back(col);

    ColonyScreen screen(state.get(), 0);
    screen.setGameData(gameData);
    auto dialogManager = loadDialogManager();
    screen.setDialogManager(&dialogManager);

    Viceroy::Colony colModel(state->getColonies()[0], *state, gameData.get());
    assert(colModel.calculateBellProduction() == 1);

    // Verify Sprite indices
    assert(static_cast<size_t>(Colonize::Icons::Cargo::Food) == 22);
    assert(static_cast<size_t>(Colonize::Icons::Cargo::Silver) == 29);
    assert(static_cast<size_t>(Colonize::Icons::Production::Fish) == 57);
    assert(static_cast<size_t>(Colonize::Icons::Production::Cross) == 56);
    assert(static_cast<size_t>(Colonize::Icons::Production::Bell) == 62);

    // Move citizen 0 to town hall (occupation 17)
    Viceroy::Colony::assignToBuilding(state->getColonies()[0], 0, 17);
    int newBells = Viceroy::Colony(state->getColonies()[0], *state, gameData.get()).calculateBellProduction();
    assert(newBells >= 4); // 1 base + 3 statesman

    // Verify move of expert statesman (profession 17)
    state->getColonies()[0].profession[0] = 17;
    int expertBells = Viceroy::Colony(state->getColonies()[0], *state, gameData.get()).calculateBellProduction();
    assert(expertBells >= 7); // 1 base + 6 expert statesman

    // Verify pixel bounding bounds invariant: X within [3, 116] inclusive
    const int kMinX = 3;
    const int kMaxX = 116;
    const int totalAvailable = kMaxX - kMinX + 1; // 114
    const int baseGroupW = 8;

    auto testBounds = [&](int consumedFood, int surplusFood, int missingFood, int crossCount, int bellCount) {
        struct G { int count; };
        std::vector<G> grps;
        if (consumedFood > 0) grps.push_back({consumedFood});
        if (missingFood > 0) grps.push_back({missingFood});
        else if (surplusFood > 0) grps.push_back({surplusFood});
        if (crossCount > 0) grps.push_back({crossCount});
        if (bellCount > 0) grps.push_back({bellCount});
        if (grps.empty()) return;

        int numGroups = static_cast<int>(grps.size());
        int gap = (numGroups > 1) ? 4 : 0;
        if (numGroups > 1 && numGroups * baseGroupW + (numGroups - 1) * gap > totalAvailable) {
            gap = std::max(1, (totalAvailable - numGroups * baseGroupW) / (numGroups - 1));
        }
        int totalGaps = (numGroups - 1) * gap;
        int availForIcons = totalAvailable - totalGaps;

        std::vector<int> naturalW(numGroups);
        int totalNatural = 0;
        for (int i = 0; i < numGroups; ++i) {
            naturalW[i] = (grps[i].count == 1) ? baseGroupW : (baseGroupW + (grps[i].count - 1) * 8);
            totalNatural += naturalW[i];
        }

        std::vector<int> allocW(numGroups);
        if (totalNatural <= availForIcons) {
            for (int i = 0; i < numGroups; ++i) allocW[i] = naturalW[i];
        } else {
            int remainingSpace = availForIcons - numGroups * baseGroupW;
            int totalExtraWanted = 0;
            for (int i = 0; i < numGroups; ++i) totalExtraWanted += (naturalW[i] - baseGroupW);

            if (totalExtraWanted > 0 && remainingSpace > 0) {
                int extraAllocatedSum = 0;
                for (int i = 0; i < numGroups; ++i) {
                    int extraWanted = naturalW[i] - baseGroupW;
                    int extra = (remainingSpace * extraWanted) / totalExtraWanted;
                    allocW[i] = baseGroupW + extra;
                    extraAllocatedSum += extra;
                }
                int leftover = remainingSpace - extraAllocatedSum;
                for (int i = 0; i < numGroups && leftover > 0; ++i) {
                    if (naturalW[i] > allocW[i]) {
                        allocW[i]++;
                        leftover--;
                    }
                }
            } else {
                for (int i = 0; i < numGroups; ++i) allocW[i] = baseGroupW;
            }
        }

        int curX = kMinX;
        for (size_t i = 0; i < grps.size(); ++i) {
            int remainingToEdge = kMaxX - curX + 1;
            int neededForRemaining = 0;
            for (size_t j = i + 1; j < grps.size(); ++j) {
                neededForRemaining += gap + allocW[j];
            }
            int avail = std::min(allocW[i], remainingToEdge - neededForRemaining);
            if (i + 1 == grps.size()) {
                avail = std::min(avail, remainingToEdge);
            }
            avail = std::max(baseGroupW, avail);

            // Compute actual span like drawResourceIcons
            int spriteW = 8;
            int minStep = 2;
            int defaultStep = 8;
            int maxPossible = (avail >= spriteW) ? (1 + (avail - spriteW) / minStep) : 1;
            int numIcons = std::clamp(grps[i].count, 1, maxPossible);
            int step = defaultStep;
            if (numIcons > 1) {
                int totalWithDef = (numIcons - 1) * defaultStep;
                if (totalWithDef <= (avail - spriteW)) {
                    step = defaultStep;
                } else {
                    step = std::clamp((avail - spriteW) / (numIcons - 1), minStep, defaultStep);
                }
            } else {
                step = 0;
            }
            int totalSpan = (numIcons > 1) ? (spriteW + (numIcons - 1) * step) : spriteW;
            int rightmostPixel = curX + totalSpan - 1;

            assert(curX >= kMinX);
            assert(rightmostPixel <= kMaxX);
            curX += totalSpan + gap;
        }
    };

    // Test a wide sweep of production counts
    for (int food : {0, 1, 2, 4, 10, 20}) {
        for (int surplus : {0, 1, 3, 6, 12}) {
            for (int missing : {0, 2, 5}) {
                for (int crosses : {0, 1, 3, 6}) {
                    for (int bells : {0, 1, 4, 7, 14}) {
                        testBounds(food, surplus, missing, crosses, bells);
                    }
                }
            }
        }
    }

    // Test mixed food and fish consumption and surplus accounting
    {
        // Scenario A: 2 corn produced, 4 fish produced, 2 pop (needs 4 food)
        int totalFood = 6;
        int totalFish = 4;
        int totalCorn = totalFood - totalFish; // 2
        int consumedFood = 4;
        int surplusFood = 2;
        int consumedCorn = std::min(totalCorn, consumedFood); // 2
        int consumedFish = consumedFood - consumedCorn; // 2
        int surplusCorn = totalCorn - consumedCorn; // 0
        int surplusFish = totalFish - consumedFish; // 2

        assert(consumedCorn == 2);
        assert(consumedFish == 2);
        assert(surplusCorn == 0);
        assert(surplusFish == 2);
        assert(consumedCorn + consumedFish == consumedFood);
        assert(surplusCorn + surplusFish == surplusFood);
        assert(consumedCorn + surplusCorn == totalCorn);
        assert(consumedFish + surplusFish == totalFish);

        std::vector<size_t> consumedGroup;
        for (int i = 0; i < consumedCorn; ++i) consumedGroup.push_back(22);
        for (int i = 0; i < consumedFish; ++i) consumedGroup.push_back(57);
        assert(consumedGroup.size() == 4);
        assert(consumedGroup[0] == 22 && consumedGroup[1] == 22 && consumedGroup[2] == 57 && consumedGroup[3] == 57);

        std::vector<size_t> surplusGroup;
        for (int i = 0; i < surplusCorn; ++i) surplusGroup.push_back(22);
        for (int i = 0; i < surplusFish; ++i) surplusGroup.push_back(57);
        assert(surplusGroup.size() == 2);
        assert(surplusGroup[0] == 57 && surplusGroup[1] == 57);

        // Scenario B: 5 corn produced, 2 fish produced, 2 pop (needs 4 food)
        totalFood = 7;
        totalFish = 2;
        totalCorn = 5;
        consumedFood = 4;
        surplusFood = 3;
        consumedCorn = std::min(totalCorn, consumedFood); // 4
        consumedFish = consumedFood - consumedCorn; // 0
        surplusCorn = totalCorn - consumedCorn; // 1
        surplusFish = totalFish - consumedFish; // 2

        assert(consumedCorn == 4);
        assert(consumedFish == 0);
        assert(surplusCorn == 1);
        assert(surplusFish == 2);
        assert(consumedCorn + consumedFish == consumedFood);
        assert(surplusCorn + surplusFish == surplusFood);
        assert(consumedCorn + surplusCorn == totalCorn);
        assert(consumedFish + surplusFish == totalFish);

        consumedGroup.clear();
        for (int i = 0; i < consumedCorn; ++i) consumedGroup.push_back(22);
        for (int i = 0; i < consumedFish; ++i) consumedGroup.push_back(57);
        assert(consumedGroup.size() == 4);
        for (size_t s : consumedGroup) assert(s == 22);

        surplusGroup.clear();
        for (int i = 0; i < surplusCorn; ++i) surplusGroup.push_back(22);
        for (int i = 0; i < surplusFish; ++i) surplusGroup.push_back(57);
        assert(surplusGroup.size() == 3);
        assert(surplusGroup[0] == 22 && surplusGroup[1] == 57 && surplusGroup[2] == 57);
    }

    std::cout << "  -> Passed!" << std::endl;
}

static void test_colony_unit_and_ship_orders_menu() {
    std::cout << "Testing Colony Unit & Ship Orders Menu (@COLONYUNIT)..." << std::endl;

    GameState state;
    Colonize::ColonyData colData{};
    std::strncpy(colData.name, "New Amsterdam", sizeof(colData.name));
    colData.nation = static_cast<uint8_t>(Colonize::Nation::Dutch);
    colData.x = 10;
    colData.y = 10;
    colData.population = 2;
    colData.occupation[0] = 0; // Farmer
    colData.occupation[1] = 17; // Statesman
    colData.profession[0] = 19;
    colData.profession[1] = 17;
    colData.buildings.townHall = 1;
    colData.buildings.warehouse = 0;
    int colIdx = state.addColony(colData);

    // Add 2 military units on colony tile
    Colonize::UnitData unitA{};
    unitA.x = 10;
    unitA.y = 10;
    unitA.owner = static_cast<uint8_t>(Colonize::Nation::Dutch);
    unitA.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    unitA.order = 0;
    int unitAIdx = state.addUnit(unitA);

    Colonize::UnitData unitB{};
    unitB.x = 10;
    unitB.y = 10;
    unitB.owner = static_cast<uint8_t>(Colonize::Nation::Dutch);
    unitB.type = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
    unitB.order = 0;
    int unitBIdx = state.addUnit(unitB);

    // Add a docked Caravel with cargo
    Colonize::UnitData caravel{};
    caravel.x = 10;
    caravel.y = 10;
    caravel.owner = static_cast<uint8_t>(Colonize::Nation::Dutch);
    caravel.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    caravel.order = 0;
    caravel.holdsOccupied = 1;
    caravel.setCargoItem(0, 4); // Furs
    caravel.cargoHold[0] = 50;
    int caravelIdx = state.addUnit(caravel);

    auto gameData = loadGameData();
    auto dialogManager = loadDialogManager();

    ColonyScreen screen(&state, colIdx);
    screen.setDialogManager(&dialogManager);
    screen.setGameData(std::make_shared<Colonize::GameData>(gameData));

    // 1. Verify military unit orders dialog (@COLONYUNIT with @UNITOPTIONS)
    screen.promptColonyUnitOrdersDialog(unitAIdx);
    assert(screen.getActiveDialog() != nullptr);
    assert(screen.getActiveDialog()->getName() == "COLONYUNIT");
    assert(screen.getActiveDialog()->getOptions().size() == 5);
    // Option 0: Move to front (disabled because unitA is already first)
    assert(!screen.getActiveDialog()->getOptions()[0].enabled);
    // Option 1: Clear orders (disabled because order is already 0)
    assert(!screen.getActiveDialog()->getOptions()[1].enabled);
    // Option 2: Sentry (enabled)
    assert(screen.getActiveDialog()->getOptions()[2].enabled);
    // Option 3: Fortify (enabled)
    assert(screen.getActiveDialog()->getOptions()[3].enabled);

    // Fortify Unit A
    screen.getActiveDialog()->activateOption(3);
    screen.closeActiveDialog();
    assert(screen.getActiveDialog() == nullptr);
    assert(state.getUnits()[unitAIdx].order == 5); // Fortify!

    // Open dialog for Unit B (Dragoon, at index 1)
    screen.promptColonyUnitOrdersDialog(unitBIdx);
    assert(screen.getActiveDialog() != nullptr);
    // Option 0: Move to front (enabled for Unit B)
    assert(screen.getActiveDialog()->getOptions()[0].enabled);
    // Option 2: Sentry / Board ship (enabled)
    assert(screen.getActiveDialog()->getOptions()[2].enabled);

    // Move Unit B to front!
    screen.getActiveDialog()->activateOption(0);
    screen.closeActiveDialog();
    auto mil = screen.getColonyMilitaryUnitIndices(state.getColonies()[colIdx]);
    assert(mil.size() == 2);
    assert(mil[0] == unitBIdx); // Unit B is now first!
    assert(mil[1] == unitAIdx);
    assert(mil[0] == unitBIdx); // Unit B is now first!
    assert(mil[1] == unitAIdx);

    // 2. Verify ship orders dialog (@COLONYUNIT with @SHIPOPTIONS)
    screen.promptShipOrdersDialog(caravelIdx);
    assert(screen.getActiveDialog() != nullptr);
    assert(screen.getActiveDialog()->getName() == "COLONYUNIT");
    assert(screen.getActiveDialog()->getOptions().size() == 6);
    // Option 3: Anchor in harbor ("Fortify")
    assert(screen.getActiveDialog()->getOptions()[3].enabled);
    // Option 4: Unload all cargo (enabled because holdsOccupied == 1)
    assert(screen.getActiveDialog()->getOptions()[4].enabled);

    // Anchor ship
    screen.getActiveDialog()->activateOption(3);
    screen.closeActiveDialog();
    assert(state.getUnits()[caravelIdx].order == 5); // Anchored!

    // Reopen and Unload all cargo
    screen.promptShipOrdersDialog(caravelIdx);
    assert(screen.getActiveDialog() != nullptr);
    screen.getActiveDialog()->activateOption(4);
    screen.closeActiveDialog();
    assert(state.getUnits()[caravelIdx].cargoHold[0] == 0); // Furs unloaded into colony!
    assert(state.getColonies()[colIdx].stock[4] == 50);

    // 3. Test clicking on already-selected docked ship opens ship orders dialog
    screen.setSelectedDockUnitIndex(0);
    SDL_Event shipClick{};
    shipClick.type = SDL_MOUSEBUTTONDOWN;
    shipClick.button.button = SDL_BUTTON_LEFT;
    shipClick.button.x = 135; // Caravel on dock (kDockStartX = 130)
    shipClick.button.y = 150;
    screen.handleEvent(shipClick);
    assert(screen.getActiveDialog() != nullptr);
    assert(screen.getActiveDialog()->getName() == "COLONYUNIT");
    screen.closeActiveDialog();

    std::cout << "  -> Passed!" << std::endl;
}

static void test_custom_house_export_dialog() {
    std::cout << "Testing Custom House Export Schedule Dialog (@CUSTOM)..." << std::endl;

    GameState state;
    Colonize::ColonyData colData{};
    std::strncpy(colData.name, "New Amsterdam", sizeof(colData.name));
    colData.nation = static_cast<uint8_t>(Colonize::Nation::Dutch);
    colData.x = 10;
    colData.y = 10;
    colData.population = 2;
    colData.buildings.townHall = 1;
    colData.buildings.customHouse = 1; // Custom House built!
    colData.customHouse.furs = 0;
    colData.customHouse.rum = 0;
    int colIdx = state.addColony(colData);

    auto gameData = loadGameData();
    auto dialogManager = loadDialogManager();

    ColonyScreen screen(&state, colIdx);
    screen.setDialogManager(&dialogManager);
    screen.setGameData(std::make_shared<Colonize::GameData>(gameData));

    // 1. Click on Custom House building in layout 4 (New Amsterdam: customHouse at x=140, y=17, 23x27)
    const auto& layout = screen.getBuildingLayout(screen.getBuildingLayoutIndex(colIdx, state.getColonies()[colIdx]));
    SDL_Event chClick{};
    chClick.type = SDL_MOUSEBUTTONDOWN;
    chClick.button.button = SDL_BUTTON_LEFT;
    chClick.button.x = layout.customHouse.x + 5;
    chClick.button.y = layout.customHouse.y + 5;
    screen.handleEvent(chClick);

    assert(screen.getActiveDialog() != nullptr);
    assert(screen.getActiveDialog()->getName() == "CUSTOM");
    assert(screen.getActiveDialog()->isCheckbox());
    assert(screen.getActiveDialog()->getOptions().size() == 16);

    // Initial state: Furs (slot 4) and Rum (slot 9) are unchecked
    assert(!screen.getActiveDialog()->getOptions()[4].checked);
    assert(!screen.getActiveDialog()->getOptions()[9].checked);

    // Toggle Furs (index 4)
    screen.getActiveDialog()->activateOption(4);
    assert(state.getColonies()[colIdx].customHouse.furs == 1);

    // Toggle Rum (index 9)
    screen.getActiveDialog()->activateOption(9);
    assert(state.getColonies()[colIdx].customHouse.rum == 1);

    screen.closeActiveDialog();
    assert(screen.getActiveDialog() == nullptr);

    // 2. Reopen and verify persistent checked state
    screen.handleEvent(chClick);
    assert(screen.getActiveDialog() != nullptr);
    assert(screen.getActiveDialog()->getOptions()[4].checked);
    assert(screen.getActiveDialog()->getOptions()[9].checked);

    // Toggle Furs off
    screen.getActiveDialog()->activateOption(4);
    assert(state.getColonies()[colIdx].customHouse.furs == 0);
    assert(state.getColonies()[colIdx].customHouse.rum == 1);
    screen.closeActiveDialog();

    std::cout << "  -> Passed!" << std::endl;
}

static void test_colony_renaming_dialog() {
    std::cout << "Testing Colony Renaming Dialog (@RENAMECOLONY)..." << std::endl;

    GameState state;
    Colonize::ColonyData colData{};
    std::strncpy(colData.name, "New Amsterdam", sizeof(colData.name));
    colData.nation = static_cast<uint8_t>(Colonize::Nation::Dutch);
    colData.x = 10;
    colData.y = 10;
    colData.population = 2;
    int colIdx = state.addColony(colData);

    auto gameData = loadGameData();
    auto dialogManager = loadDialogManager();

    ColonyScreen screen(&state, colIdx);
    screen.setDialogManager(&dialogManager);
    screen.setGameData(std::make_shared<Colonize::GameData>(gameData));

    // 1. Click on top bar title to rename colony (x=160, y=5)
    SDL_Event topBarClick{};
    topBarClick.type = SDL_MOUSEBUTTONDOWN;
    topBarClick.button.button = SDL_BUTTON_LEFT;
    topBarClick.button.x = 160;
    topBarClick.button.y = 5;
    screen.handleEvent(topBarClick);

    assert(screen.getActiveDialog() != nullptr);
    assert(screen.getActiveDialog()->getName() == "RENAMECOLONY");
    assert(screen.getActiveDialog()->getInputText() == "New Amsterdam");

    // 2. Type new name "New York" and confirm
    screen.getActiveDialog()->setInputText("New York");
    screen.getActiveDialog()->activateOption(0);
    screen.closeActiveDialog();

    assert(screen.getActiveDialog() == nullptr);
    assert(std::string(state.getColonies()[colIdx].name) == "New York");

    std::cout << "  -> Passed!" << std::endl;
}

static void test_colony_keyboard_shortcuts_and_howmuch() {
    std::cout << "Testing Colony Keyboard Shortcuts & HowMuch Dialogs (M, L, U, =, -, +, _)..." << std::endl;

    GameState state;
    Colonize::ColonyData colData{};
    std::strncpy(colData.name, "New Amsterdam", sizeof(colData.name));
    colData.nation = static_cast<uint8_t>(Colonize::Nation::Dutch);
    colData.x = 10;
    colData.y = 10;
    colData.population = 2;
    colData.stock[static_cast<int>(Colonize::CargoType::Food)] = 50;
    colData.stock[static_cast<int>(Colonize::CargoType::Furs)] = 60;
    colData.stock[static_cast<int>(Colonize::CargoType::Silver)] = 80;
    colData.stock[static_cast<int>(Colonize::CargoType::Horses)] = 50;
    colData.stock[static_cast<int>(Colonize::CargoType::Tools)] = 50;
    int colIdx = state.addColony(colData);

    // Set European prices: Silver (19) > Furs (5) > Food (1)
    state.setEuroPrice(Colonize::Nation::Dutch, Colonize::CargoType::Food, 1);
    state.setEuroPrice(Colonize::Nation::Dutch, Colonize::CargoType::Furs, 5);
    state.setEuroPrice(Colonize::Nation::Dutch, Colonize::CargoType::Silver, 19);

    // Add docked Caravel
    Colonize::UnitData ship{};
    ship.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    ship.owner = static_cast<uint8_t>(Colonize::Nation::Dutch);
    ship.x = 10;
    ship.y = 10;
    int shipIdx = state.addUnit(ship);
    (void)shipIdx;

    auto gameData = loadGameData();
    auto dialogManager = loadDialogManager();

    ColonyScreen screen(&state, colIdx);
    screen.setDialogManager(&dialogManager);
    screen.setGameData(std::make_shared<Colonize::GameData>(gameData));

    // 1. Test M hotkey (View Mode cycle: 0 -> 1 -> 2 -> 0)
    assert(screen.getActiveViewMode() == 0);
    SDL_Event mKey{};
    mKey.type = SDL_KEYDOWN;
    mKey.key.keysym.sym = SDLK_m;
    screen.handleEvent(mKey);
    assert(screen.getActiveViewMode() == 1);
    screen.handleEvent(mKey);
    assert(screen.getActiveViewMode() == 2);
    screen.handleEvent(mKey);
    assert(screen.getActiveViewMode() == 0);

    // 2. Test L hotkey (Load most valuable cargo - Silver is highest price, defense items Horses/Tools excluded)
    SDL_Event lKey{};
    lKey.type = SDL_KEYDOWN;
    lKey.key.keysym.sym = SDLK_l;
    screen.handleEvent(lKey);

    const auto* uShip = state.getUnit(shipIdx);
    assert(uShip != nullptr);
    assert(uShip->cargoHold[0] == 80);
    assert(uShip->getCargoItem(0) == static_cast<int>(Colonize::CargoType::Silver));
    assert(state.getColonies()[colIdx].stock[static_cast<int>(Colonize::CargoType::Silver)] == 0);

    // Second L load loads next most valuable cargo (Furs)
    screen.handleEvent(lKey);
    assert(uShip->cargoHold[1] == 60);
    assert(uShip->getCargoItem(1) == static_cast<int>(Colonize::CargoType::Furs));
    assert(state.getColonies()[colIdx].stock[static_cast<int>(Colonize::CargoType::Furs)] == 0);

    // 3. Test U hotkey (Unload all cargo from selected carrier)
    SDL_Event uKey{};
    uKey.type = SDL_KEYDOWN;
    uKey.key.keysym.sym = SDLK_u;
    screen.handleEvent(uKey);

    assert(uShip->cargoHold[0] == 0);
    assert(uShip->cargoHold[1] == 0);
    assert(state.getColonies()[colIdx].stock[static_cast<int>(Colonize::CargoType::Silver)] == 80);
    assert(state.getColonies()[colIdx].stock[static_cast<int>(Colonize::CargoType::Furs)] == 60);

    // 4. Test [=] hotkey (Load all of selected cargo bin into carrier)
    screen.setSelectedCargoBin(static_cast<int>(Colonize::CargoType::Furs));
    SDL_Event eqKey{};
    eqKey.type = SDL_KEYDOWN;
    eqKey.key.keysym.sym = SDLK_EQUALS;
    screen.handleEvent(eqKey);

    assert(uShip->cargoHold[0] == 60);
    assert(uShip->getCargoItem(0) == static_cast<int>(Colonize::CargoType::Furs));
    assert(state.getColonies()[colIdx].stock[static_cast<int>(Colonize::CargoType::Furs)] == 0);

    // 5. Test [-] hotkey (Unload all of selected cargo hold)
    screen.setSelectedCarrierSlot(0);
    SDL_Event minusKey{};
    minusKey.type = SDL_KEYDOWN;
    minusKey.key.keysym.sym = SDLK_MINUS;
    screen.handleEvent(minusKey);

    assert(uShip->cargoHold[0] == 0);
    assert(state.getColonies()[colIdx].stock[static_cast<int>(Colonize::CargoType::Furs)] == 60);

    // 6. Test [+] hotkey (Load partial cargo with @HOWMUCH1)
    screen.setSelectedCargoBin(static_cast<int>(Colonize::CargoType::Silver)); // Stock = 80
    SDL_Event plusKey{};
    plusKey.type = SDL_KEYDOWN;
    plusKey.key.keysym.sym = SDLK_PLUS;
    screen.handleEvent(plusKey);

    assert(screen.getActiveDialog() != nullptr);
    assert(screen.getActiveDialog()->getName() == "HOWMUCH1");
    assert(screen.getActiveDialog()->getInputText() == "80");

    // Enter partial amount 25 and submit
    screen.getActiveDialog()->setInputText("25");
    SDL_Event enterKey{};
    enterKey.type = SDL_KEYDOWN;
    enterKey.key.keysym.sym = SDLK_RETURN;
    screen.handleEvent(enterKey);

    assert(screen.getActiveDialog() == nullptr);
    assert(uShip->cargoHold[0] == 25);
    assert(uShip->getCargoItem(0) == static_cast<int>(Colonize::CargoType::Silver));
    assert(state.getColonies()[colIdx].stock[static_cast<int>(Colonize::CargoType::Silver)] == 55);

    // 7. Test [_] hotkey (Unload partial cargo with @HOWMUCH2)
    screen.setSelectedCarrierSlot(0);
    SDL_Event underKey{};
    underKey.type = SDL_KEYDOWN;
    underKey.key.keysym.sym = SDLK_UNDERSCORE;
    screen.handleEvent(underKey);

    assert(screen.getActiveDialog() != nullptr);
    assert(screen.getActiveDialog()->getName() == "HOWMUCH2");
    assert(screen.getActiveDialog()->getInputText() == "25");

    // Enter partial amount 10 and submit
    screen.getActiveDialog()->setInputText("10");
    screen.handleEvent(enterKey);

    assert(screen.getActiveDialog() == nullptr);
    assert(uShip->cargoHold[0] == 15);
    assert(state.getColonies()[colIdx].stock[static_cast<int>(Colonize::CargoType::Silver)] == 65);

    std::cout << "  -> Passed!" << std::endl;
}

static void test_outside_unit_profession_dialog() {
    std::cout << "Testing Outside Unit Profession Selection Dialog..." << std::endl;

    GameState state;
    auto gd = std::make_shared<Colonize::GameData>(loadGameData());
    auto dialogManager = loadDialogManager();

    Colonize::ColonyData col{};
    std::strncpy(col.name, "Isabella", sizeof(col.name));
    col.x = 20;
    col.y = 20;
    col.nation = static_cast<uint8_t>(Colonize::Nation::Spanish);
    col.population = 3;
    col.occupation[0] = 0; col.profession[0] = 19;
    col.occupation[1] = 13; col.profession[1] = 19;
    col.occupation[2] = 17; col.profession[2] = 19;
    col.stock[static_cast<int>(Colonize::CargoType::Muskets)] = 0;
    col.stock[static_cast<int>(Colonize::CargoType::Horses)] = 50;
    col.stock[static_cast<int>(Colonize::CargoType::Tools)] = 100;
    col.buildings.church = 0;
    col.buildings.carpentersShop = 1;

    int colIdx = state.addColony(col);
    auto& colRef = state.getColonies()[colIdx];

    // Add a Veteran Soldier outside at colony gate
    Colonize::UnitData soldier{};
    soldier.x = 20;
    soldier.y = 20;
    soldier.owner = colRef.nation;
    soldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    soldier.profession = 21; // Veteran Soldier
    soldier.moves = 1;
    int soldierIdx = state.addUnit(soldier);

    ColonyScreen screen(&state, colIdx);
    screen.setDialogManager(&dialogManager);
    screen.setGameData(gd);

    const auto& layout = screen.getBuildingLayout(screen.getBuildingLayoutIndex(colIdx, colRef));
    auto gateUnits = screen.getGateUnits(colRef);
    assert(gateUnits.size() == 1);
    SDL_Point pt = ColonyScreen::getGateUnitPosition(0, 1, layout);

    auto clickGateUnit = [&]() {
        SDL_Event down{};
        down.type = SDL_MOUSEBUTTONDOWN;
        down.button.button = SDL_BUTTON_LEFT;
        down.button.x = pt.x + 4;
        down.button.y = pt.y + 8;
        assert(screen.handleEvent(down) == ScreenResult::Continue);

        SDL_Event up{};
        up.type = SDL_MOUSEBUTTONUP;
        up.button.button = SDL_BUTTON_LEFT;
        up.button.x = pt.x + 4;
        up.button.y = pt.y + 8;
        assert(screen.handleEvent(up) == ScreenResult::Continue);
    };

    // 1. Click Soldier at fence -> SELECT_OUTSIDE_PROFESSION opens (0 muskets + 50 held -> Dragoon enabled!)
    clickGateUnit();
    assert(screen.getActiveDialog() != nullptr);
    assert(screen.getActiveDialog()->getName() == "SELECT_OUTSIDE_PROFESSION");
    {
        const auto& dlg = screen.getActiveDialog();
        assert(!dlg->getLines().empty());
        assert(dlg->getLines()[0].getPlainText().find("Select a Profession for") != std::string::npos);
        assert(dlg->getLines()[0].getPlainText().find("Veteran Soldiers") != std::string::npos);
        assert(dlg->getLines()[0].getPlainText().find("(Soldier):") != std::string::npos);
        assert(dlg->getSelectedIndex() == 2); // Soldier

        const auto& opts = dlg->getOptions();
        assert(opts.size() == 7);
        assert(opts[0].enabled == true);  // Colonist
        assert(opts[1].enabled == true);  // Pioneer (100 Tools)
        assert(opts[1].rightText.find("100") != std::string::npos);
        assert(opts[1].rightText.find("Tools") != std::string::npos);
        assert(opts[2].enabled == true);  // Soldier (50 held Muskets)
        assert(opts[3].enabled == true);  // Scout (50 stock Horses)
        assert(opts[4].enabled == true);  // Dragoon (50 held Muskets + 50 stock Horses)
        assert(opts[5].enabled == false); // Missionary disabled without Church
        assert(opts[5].rightText.find("Church") != std::string::npos);
        assert(opts[6].text == "(More)");
        assert(opts[6].rightText.find("F1 for Help") != std::string::npos);
        assert(opts[6].enabled == true);

        // Upgrade Soldier -> Dragoon (Option 4)
        dlg->activateOption(4);
    }
    assert(!screen.hasActiveDialog());
    assert(state.getUnits()[soldierIdx].type == static_cast<uint8_t>(Colonize::UnitType::Dragoon));
    assert(state.getUnits()[soldierIdx].profession == 21);
    assert(colRef.stock[static_cast<int>(Colonize::CargoType::Muskets)] == 0);
    assert(colRef.stock[static_cast<int>(Colonize::CargoType::Horses)] == 0);
    assert(colRef.stock[static_cast<int>(Colonize::CargoType::Tools)] == 100);

    // 1b. Bidirectional (More) cycling from SELECT_OUTSIDE_PROFESSION -> SELECT_PROFESSION -> SELECT_OUTSIDE_PROFESSION
    clickGateUnit();
    assert(screen.hasActiveDialog());
    assert(screen.getActiveDialog()->getName() == "SELECT_OUTSIDE_PROFESSION");
    screen.getActiveDialog()->activateOption(6); // (More) -> in-colony SELECT_PROFESSION
    assert(screen.hasActiveDialog());
    assert(screen.getActiveDialog()->getName() == "SELECT_PROFESSION");
    assert(screen.getActiveDialog()->getLines()[0].getPlainText().find("(Dragoon):") != std::string::npos);
    assert(screen.getActiveDialog()->getOptions().back().text == "(More)");
    screen.getActiveDialog()->activateOption(static_cast<int>(screen.getActiveDialog()->getOptions().size()) - 1);
    assert(screen.hasActiveDialog());
    assert(screen.getActiveDialog()->getName() == "SELECT_OUTSIDE_PROFESSION");
    screen.closeActiveDialog();

    // 2. Re-open for Dragoon -> Pioneer (Option 1): returns 50 Muskets + 50 Horses, takes 100 Tools
    clickGateUnit();
    assert(screen.hasActiveDialog());
    assert(screen.getActiveDialog()->getSelectedIndex() == 4);
    assert(screen.getActiveDialog()->getOptions()[1].enabled == true);
    assert(screen.getActiveDialog()->getOptions()[2].enabled == true);
    assert(screen.getActiveDialog()->getOptions()[4].enabled == true);
    screen.getActiveDialog()->activateOption(1);
    assert(state.getUnits()[soldierIdx].type == static_cast<uint8_t>(Colonize::UnitType::Pioneer));
    assert(state.getUnits()[soldierIdx].getPioneerTools() == 100);
    assert(colRef.stock[static_cast<int>(Colonize::CargoType::Muskets)] == 50);
    assert(colRef.stock[static_cast<int>(Colonize::CargoType::Horses)] == 50);
    assert(colRef.stock[static_cast<int>(Colonize::CargoType::Tools)] == 0);

    // 3. Re-open for Pioneer -> Colonist (Option 0): returns 100 Tools
    clickGateUnit();
    assert(screen.hasActiveDialog());
    assert(screen.getActiveDialog()->getSelectedIndex() == 1);
    screen.getActiveDialog()->activateOption(0);
    assert(state.getUnits()[soldierIdx].type == static_cast<uint8_t>(Colonize::UnitType::Colonist));
    assert(state.getUnits()[soldierIdx].getPioneerTools() == 0);
    assert(colRef.stock[static_cast<int>(Colonize::CargoType::Tools)] == 100);

    // 4. Build Church -> Missionary enabled; activate it
    colRef.buildings.church = 1;
    clickGateUnit();
    assert(screen.hasActiveDialog());
    assert(screen.getActiveDialog()->getOptions()[5].enabled == true);
    assert(screen.getActiveDialog()->getOptions()[5].rightText.empty());
    screen.getActiveDialog()->activateOption(5);
    assert(state.getUnits()[soldierIdx].type == static_cast<uint8_t>(Colonize::UnitType::Missionary));
    assert(state.getUnits()[soldierIdx].profession == 21);

    // 5. Continental Army <-> Continental Cavalry preservation
    Colonize::UnitData cont{};
    cont.x = 20;
    cont.y = 20;
    cont.owner = colRef.nation;
    cont.type = static_cast<uint8_t>(Colonize::UnitType::ContinentalArmy);
    cont.profession = 21;
    int contIdx = state.addUnit(cont);
    colRef.stock[static_cast<int>(Colonize::CargoType::Muskets)] = 0;
    colRef.stock[static_cast<int>(Colonize::CargoType::Horses)] = 50;

    screen.openOutsideUnitProfessionDialog(contIdx);
    assert(screen.hasActiveDialog());
    assert(screen.getActiveDialog()->getSelectedIndex() == 2);
    screen.getActiveDialog()->activateOption(4); // Dragoon -> ContinentalCavalry
    assert(state.getUnits()[contIdx].type == static_cast<uint8_t>(Colonize::UnitType::ContinentalCavalry));
    assert(colRef.stock[static_cast<int>(Colonize::CargoType::Horses)] == 0);

    screen.openOutsideUnitProfessionDialog(contIdx);
    assert(screen.hasActiveDialog());
    assert(screen.getActiveDialog()->getSelectedIndex() == 4);
    screen.getActiveDialog()->activateOption(2); // Soldier -> ContinentalArmy
    assert(state.getUnits()[contIdx].type == static_cast<uint8_t>(Colonize::UnitType::ContinentalArmy));
    assert(colRef.stock[static_cast<int>(Colonize::CargoType::Horses)] == 50);

    // 6. Indian Convert outside unit: only Colonist is enabled
    Colonize::UnitData convert{};
    convert.x = 20;
    convert.y = 20;
    convert.owner = colRef.nation;
    convert.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    convert.profession = static_cast<uint8_t>(Colonize::Profession::IndianConvert);
    int convertIdx = state.addUnit(convert);
    colRef.stock[static_cast<int>(Colonize::CargoType::Muskets)] = 100;
    colRef.stock[static_cast<int>(Colonize::CargoType::Horses)] = 100;
    colRef.stock[static_cast<int>(Colonize::CargoType::Tools)] = 100;

    screen.openOutsideUnitProfessionDialog(convertIdx);
    assert(screen.hasActiveDialog());
    {
        const auto& opts = screen.getActiveDialog()->getOptions();
        assert(opts[0].enabled == true);  // Colonist
        assert(opts[1].enabled == false); // Pioneer
        assert(opts[2].enabled == false); // Soldier
        assert(opts[3].enabled == false); // Scout
        assert(opts[4].enabled == false); // Dragoon
        assert(opts[5].enabled == false); // Missionary
    }
    screen.closeActiveDialog();

    // 7. Assigning an outside armed Soldier to an in-colony job via (More) joins colony and returns Muskets
    Colonize::UnitData gatedSoldier{};
    gatedSoldier.x = 20;
    gatedSoldier.y = 20;
    gatedSoldier.owner = colRef.nation;
    gatedSoldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    gatedSoldier.profession = 21; // Veteran Soldier
    int gatedSoldierIdx = state.addUnit(gatedSoldier);
    colRef.stock[static_cast<int>(Colonize::CargoType::Muskets)] = 0;
    uint8_t popBeforeJoin = colRef.population;
    size_t unitsBeforeJoin = state.getUnits().size();

    screen.openOutsideUnitProfessionDialog(gatedSoldierIdx);
    assert(screen.hasActiveDialog());
    screen.getActiveDialog()->activateOption(6); // (More) -> SELECT_PROFESSION
    assert(screen.hasActiveDialog());
    assert(screen.getActiveDialog()->getName() == "SELECT_PROFESSION");
    // Option 9 is Carpenter's Shop (0..8 outdoor tiles + index 9 = Carpenter, only built indoor building)
    assert(screen.getActiveDialog()->getOptions()[9].text == "Carpenter");
    screen.getActiveDialog()->activateOption(9);
    assert(!screen.hasActiveDialog());
    assert(colRef.population == popBeforeJoin + 1);
    assert(colRef.occupation[popBeforeJoin] == 13);
    assert(colRef.profession[popBeforeJoin] == 21);
    assert(colRef.stock[static_cast<int>(Colonize::CargoType::Muskets)] == 50);
    assert(state.getUnits().size() == unitsBeforeJoin - 1);
    assert(state.getUnit(gatedSoldierIdx) == nullptr);

    std::cout << "  -> Passed!" << std::endl;
}

void test_building_bitmask_tiers_and_founded_sol_divisor() {
    std::cout << "Testing BuildingFlags Tier 3 bitmasks & founded colony SoL divisor..." << std::endl;
    auto gameData = loadGameData();
    GameState state;
    state.setGameData(&gameData);
    state.setDifficulty(Colonize::Difficulty::Conquistador); // diff=2 -> kDiff = 20 + 10 = 30

    // Paint land + coastal ocean tile at (12, 10) adjacent to water (13, 10)
    for (int y = 8; y <= 14; ++y) {
        for (int x = 8; x <= 14; ++x) {
            Colonize::MapTile t0{};
            t0.full = (x >= 13) ? (Colonize::TerrainFeature::Sea | 1) : 2; // Ocean east, Plains land
            state.setTile(0, x, y, t0);
        }
    }

    Colonize::UnitData founder{};
    founder.x = 12;
    founder.y = 10;
    founder.owner = 0;
    founder.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    founder.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    int fIdx = state.addUnit(founder);

    int cIdx = UnitActionSystem::executeFoundColony(state, fIdx, "Roanoke", &gameData);
    assert(cIdx >= 0);
    auto& col = state.getColonies()[cIdx];
    assert(col.rebelDivisor == 100u);
    assert(col.rebelDividend == 0u);
    assert(col.buildingInProduction == 6); // Coastal colony defaults to Docks (cost 52, minPop 1)
    assert(Colony::getSonsOfLibertyPercent(col, state) == 0);
    for (int s = 0; s < 3; ++s) {
        assert(col.schoolSlots[s].teacherIdx == 255);
        assert(col.schoolSlots[s].studentIdx == 255);
    }

    // Cumulative Tier 3 bitmasks (0 -> 1 -> 3 -> 7)
    Colony::applyBuildingUpgrade(col.buildings, 0); // Stockade
    assert(col.buildings.stockade == 1 && Colony::getBuildingTier(col.buildings.stockade) == 1);
    Colony::applyBuildingUpgrade(col.buildings, 1); // Fort
    assert(col.buildings.stockade == 3 && Colony::getBuildingTier(col.buildings.stockade) == 2);
    Colony::applyBuildingUpgrade(col.buildings, 2); // Fortress
    assert(col.buildings.stockade == 7 && Colony::getBuildingTier(col.buildings.stockade) == 3);

    Colony::applyBuildingUpgrade(col.buildings, 6);  // Docks
    Colony::applyBuildingUpgrade(col.buildings, 7);  // Drydock
    Colony::applyBuildingUpgrade(col.buildings, 8);  // Shipyard
    assert(col.buildings.docks == 7 && Colony::getBuildingTier(col.buildings.docks) == 3);

    Colony::applyBuildingUpgrade(col.buildings, 12); // Schoolhouse
    assert(Colony::getSchoolCapacity(col) == 1);
    Colony::applyBuildingUpgrade(col.buildings, 13); // College
    assert(Colony::getSchoolCapacity(col) == 2);
    Colony::applyBuildingUpgrade(col.buildings, 14); // University
    assert(col.buildings.schoolhouse == 7 && Colony::getBuildingTier(col.buildings.schoolhouse) == 3);
    assert(Colony::getSchoolCapacity(col) == 3);

    Colony::applyBuildingUpgrade(col.buildings, 37); // Church
    Colony::applyBuildingUpgrade(col.buildings, 38); // Cathedral
    assert(col.buildings.church == 3 && Colony::getBuildingTier(col.buildings.church) == 2);

    Colony::applyBuildingUpgrade(col.buildings, 39); // Blacksmith's House
    Colony::applyBuildingUpgrade(col.buildings, 40); // Blacksmith's Shop
    assert(Colony::getBuildingTier(col.buildings.blacksmithsHouse) == 2);
    Colony::applyBuildingUpgrade(col.buildings, 41); // Iron Works
    assert(col.buildings.blacksmithsHouse == 7 && Colony::getBuildingTier(col.buildings.blacksmithsHouse) == 3);

    // Downgrade steps 7 -> 3 -> 1 -> 0 properly
    assert(Colony::downgradeBuilding(col) >= 0);

    std::cout << "  -> Passed!" << std::endl;
}

void test_section5_sol_default_building_and_number_mode() {
    std::cout << "Testing Section 5: DOS SoL EMA, Colonist Add/Remove, Default Building, Persistent Number Mode & Building Hammer Badges..." << std::endl;

    auto gameData = loadGameData();
    auto state = GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Tester");
    state->getUnits().clear();

    // Paint land & coastal water: x <= 14 is Plains land, x >= 15 is Ocean
    for (int y = 8; y <= 18; ++y) {
        for (int x = 8; x <= 18; ++x) {
            Colonize::MapTile t0{};
            t0.full = (x >= 15) ? (Colonize::TerrainFeature::Sea | 1) : 2;
            state->setTile(0, x, y, t0);
            Colonize::MapTile t2{};
            t2.full = 0;
            state->setTile(2, x, y, t2);
        }
    }

    // Bug #17: Coastal colony defaults to Docks (6), inland colony defaults to Warehouse (15)
    Colonize::UnitData founderCoast{};
    founderCoast.x = 14; founderCoast.y = 12;
    founderCoast.owner = 0;
    founderCoast.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    founderCoast.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    int fcIdx = state->addUnit(founderCoast);
    int coastColIdx = UnitActionSystem::executeFoundColony(*state, fcIdx, "Jamestown", &gameData);
    assert(coastColIdx >= 0);

    Colonize::UnitData founderInland{};
    founderInland.x = 10; founderInland.y = 12;
    founderInland.owner = 0;
    founderInland.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    founderInland.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    int fiIdx = state->addUnit(founderInland);
    int inlandColIdx = UnitActionSystem::executeFoundColony(*state, fiIdx, "Hartford", &gameData);
    assert(inlandColIdx >= 0);

    auto& coastCol = state->getColonies()[coastColIdx];
    auto& inlandCol = state->getColonies()[inlandColIdx];
    assert(coastCol.buildingInProduction == 6);  // Docks (requiresCoastal, minColonyPop = 1)
    assert(inlandCol.buildingInProduction == 15); // Warehouse (inland, minColonyPop = 1)
    assert(gameData.getBuildings()[coastCol.buildingInProduction].minColonyPop <= coastCol.population);
    assert(gameData.getBuildings()[inlandCol.buildingInProduction].minColonyPop <= inlandCol.population);

    // Bug #15: DOS EMA rebel sentiment pace
    assert(coastCol.rebelDivisor == 100u && coastCol.rebelDividend == 0u);
    for (int t = 0; t < 10; ++t) {
        Colony::applyTurnProduction(coastCol, *state, &gameData);
    }
    const int solAfter10 = Colony::getSonsOfLibertyPercent(coastCol, *state);
    assert(solAfter10 >= 5 && solAfter10 <= 12); // ~8% in DOS (1 Town Hall bell / 1 pop)
    for (int t = 0; t < 150; ++t) {
        Colony::applyTurnProduction(coastCol, *state, &gameData);
    }
    // With 1 bell per turn (equal to population=1), asymptote is 50%, never 100%
    const int solAsymptote = Colony::getSonsOfLibertyPercent(coastCol, *state);
    assert(solAsymptote >= 45 && solAsymptote <= 52);

    // Decay check when population > bells (e.g. 2 pop with 1 bell and 40% pre-SoL)
    coastCol.population = 2;
    coastCol.rebelDivisor = 200;
    coastCol.rebelDividend = 80; // 40%
    Colony::applyTurnProduction(coastCol, *state, &gameData);
    // preSol=40 -> 40/-20 = -2, effectiveBells = 1 + (-2) = -1; num = 80 - 1 - (80>>6=1) = 78
    assert(coastCol.rebelDividend == 78u);
    assert(coastCol.rebelDivisor == 201u); // 200 - (200>>6=3) + 4 = 201

    // Bug #16: Adding/removing colonist recalculates rebelDivisor & SoL% immediately
    coastCol.population = 1;
    coastCol.rebelDivisor = 100;
    coastCol.rebelDividend = 50; // 50% SoL
    assert(Colony::getSonsOfLibertyPercent(coastCol, *state) == 50);

    Colonize::UnitData newcomer{};
    newcomer.x = coastCol.x; newcomer.y = coastCol.y;
    newcomer.owner = 0;
    newcomer.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    newcomer.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    int nIdx = state->addUnit(newcomer);
    int citizenIdx = Colony::addUnitToColony(coastCol, *state, nIdx);
    assert(citizenIdx == 1);
    assert(coastCol.population == 2);
    assert(coastCol.rebelDivisor == 200u);
    assert(coastCol.rebelDividend == 50u);
    assert(Colony::getSonsOfLibertyPercent(coastCol, *state) == 25);

    assert(Colony::removeColonistToMap(coastCol, *state, citizenIdx));
    assert(coastCol.population == 1);
    assert(coastCol.rebelDivisor == 100u);
    assert(Colony::getSonsOfLibertyPercent(coastCol, *state) == 50);

    // Bug #18 & #19: Persistent Colony Number Mode across colonies & Building Tab hammer row badges
    const std::string assetsDir = ViceroyTest::getAssetsDirString();
    auto gdPtr = std::make_shared<Colonize::GameData>(gameData);

    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, 640, 400, 32, SDL_PIXELFORMAT_RGBA8888);
    assert(surface != nullptr);
    SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(surface);
    assert(renderer != nullptr);

    auto fontMgr = std::make_shared<FontManager>();
    fontMgr->setAssetsPath(assetsDir);
    fontMgr->loadDefaultPalette();
    fontMgr->loadStandardFonts();

    AssetManager assetMgr;
    assetMgr.initialize(renderer, assetsDir);
    assetMgr.setDefaultPalette(fontMgr->getPalette());

    LabelManager labelMgr;
    labelMgr.loadFromTextFile(gameData.getLabels());

    auto textCache = std::make_shared<TextCache>();

    {
        ColonyScreen screenA(state.get(), coastColIdx);
        screenA.setAssetManager(&assetMgr);
        screenA.setFontManager(fontMgr);
        screenA.setTextCache(textCache);
        screenA.setLabelManager(&labelMgr);
        screenA.setPalette(fontMgr->getPalette());
        screenA.setGameData(gdPtr);
        assert(!screenA.isAlwaysShowingNumbers());

        SDL_Event nKey{};
        nKey.type = SDL_KEYDOWN;
        nKey.key.keysym.sym = SDLK_n;
        screenA.handleEvent(nKey);
        assert(screenA.isAlwaysShowingNumbers());
        assert(state->isColonyNumberModeEnabled());
    }

    {
        // Second colony opens with Number Mode already active
        auto& colB = state->getColonies()[inlandColIdx];
        colB.buildingInProduction = 1; // Fort (120 hammers -> 40/row -> 75 hammers = 40 in row 0, 35 in row 1)
        colB.hammers = 75;

        ColonyScreen screenB(state.get(), inlandColIdx);
        screenB.setAssetManager(&assetMgr);
        screenB.setFontManager(fontMgr);
        screenB.setTextCache(textCache);
        screenB.setLabelManager(&labelMgr);
        screenB.setPalette(fontMgr->getPalette());
        screenB.setGameData(gdPtr);
        assert(screenB.isAlwaysShowingNumbers());

        screenB.setActiveViewMode(2); // Building tab
        screenB.render(renderer);

        // Verify white digit pixels exist in row 0 badge area (214..224, 150..157)
        // and row 1 badge area (214..224, 156..163) at 2x scale
        auto countWhitePixels = [&](int vx0, int vy0, int vx1, int vy1) {
            int whites = 0;
            SDL_LockSurface(surface);
            for (int py = vy0 * 2; py < vy1 * 2; ++py) {
                const uint32_t* rowPtr = reinterpret_cast<const uint32_t*>(
                    static_cast<const uint8_t*>(surface->pixels) + py * surface->pitch);
                for (int px = vx0 * 2; px < vx1 * 2; ++px) {
                    uint8_t r = 0, g = 0, b = 0, a = 0;
                    SDL_GetRGBA(rowPtr[px], surface->format, &r, &g, &b, &a);
                    if (r > 200 && g > 200 && b > 200) {
                        ++whites;
                    }
                }
            }
            SDL_UnlockSurface(surface);
            return whites;
        };

        assert(countWhitePixels(215, 151, 224, 157) > 0); // Row 0 "40" digit pixels
        assert(countWhitePixels(215, 157, 224, 163) > 0); // Row 1 "35" digit pixels

        // Toggling 'N' off updates GameState too
        SDL_Event nKey{};
        nKey.type = SDL_KEYDOWN;
        nKey.key.keysym.sym = SDLK_n;
        screenB.handleEvent(nKey);
        assert(!screenB.isAlwaysShowingNumbers());
        assert(!state->isColonyNumberModeEnabled());
    }

    SDL_DestroyRenderer(renderer);
    SDL_FreeSurface(surface);
    std::cout << "  -> Passed!" << std::endl;
}

void test_adjacent_workshop_drop_zones() {
    std::cout << "Testing adjacent workshop drop zones in ColonyScreen..." << std::endl;
    auto gameData = std::make_shared<Colonize::GameData>(loadGameData());
    auto state = GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Tester");
    state->setGameData(gameData.get());
    state->getUnits().clear();

    Colonize::ColonyData col{};
    std::strncpy(col.name, "Isabella", sizeof(col.name) - 1);
    col.nation = static_cast<uint8_t>(Colonize::Nation::English);
    col.population = 1;
    col.profession[0] = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    col.occupation[0] = 10; // Tobacconist
    for (int t = 0; t < 8; ++t) col.tiles[t] = -1;
    col.buildings.tobacconistsHouse = 1;
    col.buildings.rumDistillersHouse = 1;
    col.buildings.furTradersHouse = 1;
    state->getColonies().push_back(col);

    ColonyScreen probeScreen(state.get(), 0);
    probeScreen.setGameData(gameData);
    bool foundAdjacentTrio = false;
    state->getTail().colonyLayoutSeed = 1u;
    for (uint16_t y = 1; y < 70 && !foundAdjacentTrio; ++y) {
        for (uint16_t x = 1; x < 55; ++x) {
            state->getColonies()[0].x = x;
            state->getColonies()[0].y = y;
            const BuildingLayout bl = probeScreen.getColonyBuildingLayout(0, state->getColonies()[0]);
            if (bl.rumDistillersHouse.x >= bl.tobacconistsHouse.x + 23 &&
                bl.rumDistillersHouse.x <= bl.tobacconistsHouse.x + 32 &&
                std::abs(bl.rumDistillersHouse.y - bl.tobacconistsHouse.y) <= 10 &&
                bl.furTradersHouse.x >= bl.rumDistillersHouse.x + 23 &&
                bl.furTradersHouse.x <= bl.rumDistillersHouse.x + 32 &&
                std::abs(bl.furTradersHouse.y - bl.rumDistillersHouse.y) <= 10) {
                foundAdjacentTrio = true;
                break;
            }
        }
    }
    assert(foundAdjacentTrio);

    auto& colRef = state->getColonies()[0];
    // Add an outside colonist at the colony tile (fort/gate outside unit)
    Colonize::UnitData outside{};
    outside.owner = colRef.nation;
    outside.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    outside.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    outside.x = colRef.x;
    outside.y = colRef.y;
    outside.order = UnitActionSystem::kOrderSentry;
    state->addUnit(outside);

    ColonyScreen screen(state.get(), 0);
    screen.setGameData(gameData);
    auto dialogManager = loadDialogManager();
    screen.setDialogManager(&dialogManager);

    const BuildingLayout layout = screen.getColonyBuildingLayout(0, colRef);

    auto dragAndDrop = [&](int fromX, int fromY, int toX, int toY) {
        SDL_Event down{};
        down.type = SDL_MOUSEBUTTONDOWN;
        down.button.button = SDL_BUTTON_LEFT;
        down.button.x = fromX;
        down.button.y = fromY;
        screen.handleEvent(down);

        SDL_Event motion{};
        motion.type = SDL_MOUSEMOTION;
        motion.motion.x = toX;
        motion.motion.y = toY;
        screen.handleEvent(motion);

        SDL_Event up{};
        up.type = SDL_MOUSEBUTTONUP;
        up.button.button = SDL_BUTTON_LEFT;
        up.button.x = toX;
        up.button.y = toY;
        screen.handleEvent(up);
    };

    // 1. Drag from Tobacconist's House onto LEFT edge of Rum Distiller's House -> becomes Distiller (9)
    const auto spots1 = screen.getIndoorWorkerSpots(colRef);
    assert(spots1.size() == 1);
    dragAndDrop(spots1[0].x + 2, spots1[0].y + 8,
                layout.rumDistillersHouse.x + 2, layout.rumDistillersHouse.y + 10);
    assert(colRef.occupation[0] == 9);

    // 2. Drag from Rum Distiller's House onto LEFT edge of Fur Trader's House -> becomes Fur Trader (12)
    const auto spots2 = screen.getIndoorWorkerSpots(colRef);
    assert(spots2.size() == 1);
    dragAndDrop(spots2[0].x + 2, spots2[0].y + 8,
                layout.furTradersHouse.x + 2, layout.furTradersHouse.y + 10);
    assert(colRef.occupation[0] == 12);

    // 3. Drag outside unit from gate onto LEFT edge of Rum Distiller's House -> joins as Distiller (9)
    const auto gateUnits = screen.getGateUnits(colRef);
    assert(!gateUnits.empty());
    const SDL_Point gatePt = ColonyScreen::getGateUnitPosition(0, static_cast<int>(gateUnits.size()), layout);
    dragAndDrop(gatePt.x + 3, gatePt.y + 8,
                layout.rumDistillersHouse.x + 2, layout.rumDistillersHouse.y + 10);
    assert(colRef.population == 2);
    assert(colRef.occupation[1] == 9);

    std::cout << "  -> Passed!" << std::endl;
}

void test_colony_hover_hints() {
    std::cout << "Testing ColonyScreen hover hints for buildings, terrain tiles, and cargo bins..." << std::endl;
    auto gameData = std::make_shared<Colonize::GameData>(loadGameData());
    auto state = GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Tester");
    state->setGameData(gameData.get());
    state->getUnits().clear();

    // Paint land tiles around (10, 10) with Plains (0x02), Boreal Forest (0x08 | 0x00), Hills (0x20 | 0x02), and Ocean (0x18 | 0x01)
    auto makeMapTile = [](uint8_t full) {
        Colonize::MapTile t{};
        t.full = full;
        return t;
    };
    for (int dy = -2; dy <= 2; ++dy) {
        for (int dx = -2; dx <= 2; ++dx) {
            state->setTile(0, 10 + dx, 10 + dy, makeMapTile(0x02)); // Plains
        }
    }
    state->setTile(0, 9, 9, makeMapTile(static_cast<uint8_t>(Colonize::TerrainFeature::LightForest | 0x00))); // Boreal Forest
    state->setTile(0, 11, 9, makeMapTile(static_cast<uint8_t>(Colonize::TerrainFeature::Hills | 0x02)));       // Hills
    state->setTile(0, 9, 10, makeMapTile(static_cast<uint8_t>(Colonize::TerrainFeature::Sea | 0x01)));        // Ocean

    Colonize::ColonyData col{};
    std::strncpy(col.name, "Jamestown", sizeof(col.name) - 1);
    col.nation = static_cast<uint8_t>(Colonize::Nation::English);
    col.x = 10;
    col.y = 10;
    col.population = 1;
    col.profession[0] = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    col.occupation[0] = 10; // Tobacconist
    for (int t = 0; t < 8; ++t) col.tiles[t] = -1;
    col.buildings.townHall = 1;
    col.buildings.tobacconistsHouse = 1;
    col.buildings.rumDistillersHouse = 2; // Rum Distillery
    state->getColonies().push_back(col);

    ColonyScreen screen(state.get(), 0);
    screen.setGameData(gameData);
    auto dialogManager = loadDialogManager();
    screen.setDialogManager(&dialogManager);

    const auto& colRef = state->getColonies()[0];
    const BuildingLayout layout = screen.getColonyBuildingLayout(0, colRef);

    // 1. Building hover hints resolve data-driven GameData building names and building bounds
    {
        const auto hintTob = screen.getHoverHintAt(layout.tobacconistsHouse.x + 5,
                                                   layout.tobacconistsHouse.y + 5, colRef);
        assert(hintTob.valid());
        assert(hintTob.text == Colony::getProjectName(24, gameData.get()));
        assert(hintTob.targetRect.x == layout.tobacconistsHouse.x);
        assert(hintTob.targetRect.y == layout.tobacconistsHouse.y);

        const auto hintRum = screen.getHoverHintAt(layout.rumDistillersHouse.x + 10,
                                                   layout.rumDistillersHouse.y + 10, colRef);
        assert(hintRum.valid());
        assert(hintRum.text == Colony::getProjectName(28, gameData.get()));
        assert(hintRum.targetRect.x == layout.rumDistillersHouse.x);

        const auto hintHall = screen.getHoverHintAt(layout.townHall.x + 20,
                                                    layout.townHall.y + 15, colRef);
        assert(hintHall.valid());
        assert(hintHall.text == Colony::getProjectName(9, gameData.get()));
    }

    // 2. Surroundings 3x3 mini-map tiles return data-driven terrain names and 24x24 cell rect
    {
        const auto hintNw = screen.getHoverHintAt(224 + 10, 32 + 10, colRef); // (9, 9) Boreal Forest
        assert(hintNw.valid());
        assert(hintNw.text == "Boreal Forest");
        assert(hintNw.targetRect.x == 224 && hintNw.targetRect.y == 32);
        assert(hintNw.targetRect.w == 24 && hintNw.targetRect.h == 24);

        const auto hintNe = screen.getHoverHintAt(224 + 48 + 5, 32 + 12, colRef); // (11, 9) Hills
        assert(hintNe.valid());
        assert(hintNe.text == gameData->getOtherTerrain()[4].name);
        assert(hintNe.targetRect.x == 272 && hintNe.targetRect.y == 32);

        const auto hintW = screen.getHoverHintAt(224 + 12, 32 + 24 + 12, colRef); // (9, 10) Ocean
        assert(hintW.valid());
        assert(hintW.text == gameData->getOtherTerrain()[1].name);
        assert(hintW.targetRect.x == 224 && hintW.targetRect.y == 56);

        const auto hintCenter = screen.getHoverHintAt(224 + 24 + 12, 32 + 24 + 12, colRef); // (10, 10) Plains
        assert(hintCenter.valid());
        assert(hintCenter.text == gameData->getUnforestedTerrain()[2].name);
    }

    // 3. Warehouse cargo bin hover returns cargo name
    {
        const auto hintFood = screen.getHoverHintAt(5, 185, colRef);
        assert(hintFood.valid());
        assert(hintFood.text == gameData->getCargos()[0].name);
        assert(hintFood.targetRect.x == 0 && hintFood.targetRect.w == 19);
    }

    // 4. Hover hints are suppressed while dragging a colonist, then resume on mouse release
    {
        const auto spots = screen.getIndoorWorkerSpots(colRef);
        assert(spots.size() == 1);
        SDL_Event down{};
        down.type = SDL_MOUSEBUTTONDOWN;
        down.button.button = SDL_BUTTON_LEFT;
        down.button.x = spots[0].x + 2;
        down.button.y = spots[0].y + 8;
        screen.handleEvent(down);
        assert(screen.getDraggedCitizenIndex() == 0);

        const auto suppressed = screen.getHoverHintAt(224 + 10, 32 + 10, colRef);
        assert(!suppressed.valid());

        SDL_Event up{};
        up.type = SDL_MOUSEBUTTONUP;
        up.button.button = SDL_BUTTON_LEFT;
        up.button.x = layout.tobacconistsHouse.x + 10;
        up.button.y = layout.tobacconistsHouse.y + 10;
        screen.handleEvent(up);

        const auto resumed = screen.getHoverHintAt(224 + 10, 32 + 10, colRef);
        assert(resumed.valid());
    }

    std::cout << "  -> Passed!" << std::endl;
}

int main() {
    test_colony_name_suggestions();
    test_configurable_limits();
    test_colony_founding_eligibility();
    test_colony_founding_execution();
    test_discovery_of_new_world_and_landho();
    test_citizen_allocation_and_specialty();
    test_indoor_manufacturing_and_dock_requirement();
    test_construction_and_rush_buy();
    test_education_and_arming_flow();
    test_founding_auto_assignment_and_barrier_removal();
    test_wood_production_and_inefficiency();
    test_colonist_profession_selection_menu();
    test_colony_view_modes_and_buttons();
    test_indoor_colonist_appearance_and_hammers();
    test_fence_colonists_and_dragging();
    test_colony_cargo_drag_and_transfer();
    test_colony_indian_land_interaction();
    test_barrier_profession_selection_dialog();
    test_gate_units_outside_colonists_and_reassignment();
    test_lower_left_food_fish_and_town_hall_bells();
    test_colony_unit_and_ship_orders_menu();
    test_custom_house_export_dialog();
    test_colony_renaming_dialog();
    test_colony_keyboard_shortcuts_and_howmuch();
    test_outside_unit_profession_dialog();
    test_building_bitmask_tiers_and_founded_sol_divisor();
    test_section5_sol_default_building_and_number_mode();
    test_adjacent_workshop_drop_zones();
    test_colony_hover_hints();
    std::cout << "\nAll Colony & Epic 2 Tests Passed Successfully!\n";
    return 0;
}


