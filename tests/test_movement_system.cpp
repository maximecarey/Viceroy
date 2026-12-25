#include <iostream>
#include <cassert>
#include <cstdlib>
#include <vector>
#include <stdexcept>
#include <filesystem>
#include "colonize/GameData.h"
#include "colonize/SaveGame.h"
#include "colonize/Map.h"
#include "game/GameState.h"
#include "game/MovementSystem.h"
#include "game/CombatSystem.h"
#include "game/FogOfWarSystem.h"
#include "game/UnitActionSystem.h"
#include "game/ExplorationSystem.h"
#include "game/TradeRouteSystem.h"
#include <fstream>
#include "game/SaveGameLoader.h"
#include "colonize/MadsPack.h"
#include "colonize/SpriteSheet.h"
#include "colonize/Picture.h"
#include "SidePanelWidget.h"
#include "rendering/EntityRenderer.h"
#include "PaletteConstants.h"
#include "screens/GameScreen.h"
#include "widgets/Dialog.h"
#include "widgets/MapCameraController.h"
#include "TestFixturePaths.h"



int gTestsRun = 0;
int gTestsPassed = 0;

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

std::filesystem::path getAssetsDir() {
    return ViceroyTest::getAssetsDir();
}

Colonize::GameData loadTestGameData() {
    Colonize::GameData gameData;
    const auto assets = getAssetsDir();
    bool ok = gameData.load(assets.string());
    if (!ok) {
        throw std::runtime_error("Failed to load GameData from " + assets.string());
    }
    return gameData;
}

inline Colonize::MapTile makeTile(uint8_t full = 0) {
    Colonize::MapTile t{};
    t.full = full;
    return t;
}

} // namespace

// ============================================================================
// Story 1.1: Unit Movement Points & Terrain Cost Engine
// ============================================================================

TEST(test_movement_subpoints_and_base_stats) {
    const auto gameData = loadTestGameData();

    // 1. Check unit base stats loaded dynamically from GameData
    const auto* colonist = gameData.getUnitByIndex(static_cast<int>(Colonize::UnitType::Colonist));
    assert(colonist != nullptr);
    assert(colonist->movement == 1);
    assert(Viceroy::MovementSystem::getMaxSubPoints(gameData, static_cast<uint8_t>(Colonize::UnitType::Colonist)) == 3);

    const auto* scout = gameData.getUnitByIndex(static_cast<int>(Colonize::UnitType::Scout));
    assert(scout != nullptr);
    assert(scout->movement == 4);
    assert(Viceroy::MovementSystem::getMaxSubPoints(gameData, static_cast<uint8_t>(Colonize::UnitType::Scout)) == 12);

    const auto* caravel = gameData.getUnitByIndex(static_cast<int>(Colonize::UnitType::Caravel));
    assert(caravel != nullptr);
    assert(caravel->movement == 4);
    assert(caravel->isNaval == true);
    assert(Viceroy::MovementSystem::getMaxSubPoints(gameData, static_cast<uint8_t>(Colonize::UnitType::Caravel)) == 12);

    const auto* galleon = gameData.getUnitByIndex(static_cast<int>(Colonize::UnitType::Galleon));
    assert(galleon != nullptr);
    assert(galleon->movement == 6);
    assert(galleon->isNaval == true);
    assert(Viceroy::MovementSystem::getMaxSubPoints(gameData, static_cast<uint8_t>(Colonize::UnitType::Galleon)) == 18);
}

TEST(test_terrain_costs_and_road_discounts) {
    const auto gameData = loadTestGameData();
    auto state = Viceroy::GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Test");

    Colonize::UnitData unit{};
    unit.x = 10;
    unit.y = 10;
    unit.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    unit.owner = 0;
    unit.moves = 0; // 0 spent = full 3 sub-points
    unit.transportChain.prevUnitIdx = -1;
    unit.transportChain.nextUnitIdx = -1;

    // 1. Plains tile (unforested base 2 = Plains): cost 1 MP -> 3 sub-points
    auto plainsTile = makeTile();
    plainsTile.tile = 2; // Plains
    state->setTile(0, 10, 10, plainsTile);
    state->setTile(0, 11, 10, plainsTile);
    int cost = Viceroy::MovementSystem::calculateMovementCost(*state, gameData, unit, 10, 10, 11, 10);
    assert(cost == 3);

    // 2. Mountain tile: 3 MP -> 9 sub-points
    auto mtnTile = makeTile(0x80); // Mountain
    state->setTile(0, 12, 10, mtnTile);
    int mtnCost = Viceroy::MovementSystem::calculateMovementCost(*state, gameData, unit, 10, 10, 12, 10);
    assert(mtnCost == 9);

    // 3. Road discount: road on both tiles -> exactly 1 sub-point (1/3 MP)
    auto roadTile = makeTile(0x08); // Road bit
    state->setTile(1, 10, 10, roadTile);
    state->setTile(1, 11, 10, roadTile);
    int roadCost = Viceroy::MovementSystem::calculateMovementCost(*state, gameData, unit, 10, 10, 11, 10);
    assert(roadCost == 1);

    // 4. Guaranteed 1-step rule: unit with only 1 sub-point remaining (2 spent) moving into 9 sub-point mountain
    unit.moves = 2; // 2 spent out of 3 -> exactly 1 sub-point remaining
    state->setTile(0, 11, 10, mtnTile); // Put mountain at adjacent (11, 10)
    state->setTile(1, 10, 10, makeTile());
    state->setTile(1, 11, 10, makeTile()); // Remove road
    int unitIdx = state->addUnit(unit);

    auto result = Viceroy::MovementSystem::executeMove(*state, gameData, unitIdx, 11, 10);
    assert(result.status == Viceroy::MoveResultStatus::Success);
    assert(result.subPointsConsumed == 1);
    const auto* movedUnit = state->getUnit(unitIdx);
    assert(movedUnit->x == 11 && movedUnit->y == 10);
    assert(movedUnit->moves == 3); // Exhausted to maxSubPoints (3)
}

// ============================================================================
// Story 1.2: Pathfinding & Multi-Turn Movement Orders
// ============================================================================

TEST(test_astar_pathfinding) {
    const auto gameData = loadTestGameData();
    auto state = Viceroy::GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Test");

    // Create a 5x5 land corridor surrounded by water
    for (int y = 0; y < 10; ++y) {
        for (int x = 0; x < 10; ++x) {
            state->setTile(0, x, y, makeTile(Colonize::TerrainFeature::Sea | 0x01));
        }
    }

    // Set land path from (2, 2) to (2, 6)
    for (int y = 2; y <= 6; ++y) {
        auto land = makeTile();
        land.tile = 2; // Plains
        state->setTile(0, 2, y, land);
    }

    Colonize::UnitData unit{};
    unit.x = 2;
    unit.y = 2;
    unit.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    unit.owner = 0;
    unit.moves = 0;

    // Land unit pathfinding to (2, 6)
    auto path = Viceroy::MovementSystem::findPath(*state, gameData, unit, 2, 6);
    assert(!path.empty());
    assert(path.size() == 4);
    assert(path.back().x == 2 && path.back().y == 6);

    // Land unit attempting to path to pure water tile (5, 5) -> unreachable
    auto invalidPath = Viceroy::MovementSystem::findPath(*state, gameData, unit, 5, 5);
    assert(invalidPath.empty());
}

// ============================================================================
// Story 1.3: Fog of War, Sight Radius & Tile Exploration
// ============================================================================

TEST(test_fog_of_war_and_sight_radii) {
    const auto gameData = loadTestGameData();
    auto state = Viceroy::GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Test");

    // Ensure map layer 3 is shrouded (0)
    for (int y = 0; y < 20; ++y) {
        for (int x = 0; x < 20; ++x) {
            state->setTile(3, x, y, makeTile());
        }
    }

    // 1. Regular Colonist has 1-tile sight radius (3x3 grid)
    Colonize::UnitData colonist{};
    colonist.x = 10;
    colonist.y = 10;
    colonist.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    colonist.owner = 0; // English (bit 4 = 0x10)
    colonist.moves = 0;
    int cIdx = state->addUnit(colonist);

    assert(Viceroy::FogOfWarSystem::getUnitSightRadius(*state, gameData, colonist) == 1);
    Viceroy::FogOfWarSystem::revealTilesAround(*state, gameData, cIdx);

    // Check 3x3 revealed in Layer 3
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            assert(Viceroy::FogOfWarSystem::isTileVisible(*state, 0, 10 + dx, 10 + dy));
            assert((state->getTile(3, 10 + dx, 10 + dy).full & 0x10) == 0x10);
        }
    }
    // Tile 2 away should NOT be visible
    assert(!Viceroy::FogOfWarSystem::isTileVisible(*state, 0, 10, 12));
    assert((state->getTile(3, 10, 12).full & 0x10) == 0);

    // 2. Scout has 2-tile sight radius (5x5 grid)
    Colonize::UnitData scout{};
    scout.x = 15;
    scout.y = 15;
    scout.type = static_cast<uint8_t>(Colonize::UnitType::Scout);
    scout.owner = 0;
    scout.moves = 0;
    int sIdx = state->addUnit(scout);

    assert(Viceroy::FogOfWarSystem::getUnitSightRadius(*state, gameData, scout) == 2);
    Viceroy::FogOfWarSystem::revealTilesAround(*state, gameData, sIdx);

    // Tile 2 away SHOULD be visible for scout
    assert(Viceroy::FogOfWarSystem::isTileVisible(*state, 0, 15, 17));
    assert(Viceroy::FogOfWarSystem::isTileVisible(*state, 0, 17, 17));
    assert(!Viceroy::FogOfWarSystem::isTileVisible(*state, 0, 15, 18)); // 3 away -> false
}

TEST(test_save_game_fog_of_war) {
    const auto assets = getAssetsDir();

    // 1. COLONY00.SAV (Human Nation: Spanish = 2)
    auto result0 = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
    assert(result0.status == Viceroy::LoadSaveGameStatus::Success);
    assert(result0.gameState != nullptr);
    const auto& state0 = *result0.gameState;
    const int human0 = state0.getHumanPlayerIndex();
    assert(human0 == 2); // Spain

    // Spanish Scout at (16, 34) must be visible
    assert(Viceroy::FogOfWarSystem::isTileVisible(state0, human0, 16, 34) == true);
    // Spanish Colony (Isabella) at (48, 34) must be visible
    assert(Viceroy::FogOfWarSystem::isTileVisible(state0, human0, 48, 34) == true);
    // Unexplored Pacific ocean / northwest corner must not be visible
    assert(Viceroy::FogOfWarSystem::isTileVisible(state0, human0, 0, 0) == false);

    // Count Spanish visible tiles in Layer 3: ground truth is exactly 448 tiles
    int visibleTilesCount0 = 0;
    for (int y = 0; y < Colonize::MAP_HEIGHT; ++y) {
        for (int x = 0; x < Colonize::MAP_WIDTH; ++x) {
            if (Viceroy::FogOfWarSystem::isTileVisible(state0, human0, x, y)) {
                visibleTilesCount0++;
            }
        }
    }
    assert(visibleTilesCount0 == 448);

    // 2. COLONY01.SAV (Human Nation: English = 0, Turn 1)
    auto result1 = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY01.SAV"));
    assert(result1.status == Viceroy::LoadSaveGameStatus::Success);
    assert(result1.gameState != nullptr);
    const auto& state1 = *result1.gameState;
    const int human1 = state1.getHumanPlayerIndex();
    assert(human1 == 0); // English

    // English starting Caravel at (36, 14) must be visible
    assert(Viceroy::FogOfWarSystem::isTileVisible(state1, human1, 36, 14) == true);

    // Count English visible tiles in Layer 3: ground truth is exactly 12 tiles around ship
    int visibleTilesCount1 = 0;
    for (int y = 0; y < Colonize::MAP_HEIGHT; ++y) {
        for (int x = 0; x < Colonize::MAP_WIDTH; ++x) {
            if (Viceroy::FogOfWarSystem::isTileVisible(state1, human1, x, y)) {
                visibleTilesCount1++;
            }
        }
    }
    assert(visibleTilesCount1 == 12);
}

// ============================================================================
// Story 1.4: Unit Command States (Fortify, Sentry, Wait, Disband)
// ============================================================================

TEST(test_unit_command_states_and_cycling) {
    const auto gameData = loadTestGameData();
    auto state = Viceroy::GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Test");

    state->setGameData(&gameData);
    state->getUnits().clear();

    Colonize::UnitData u1{};
    u1.x = 5; u1.y = 5;
    u1.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    u1.owner = 0;
    u1.moves = 0; // 0 spent = full 3 sub-points
    u1.transportChain.prevUnitIdx = -1;
    u1.transportChain.nextUnitIdx = -1;
    int idx1 = state->addUnit(u1);

    Colonize::UnitData u2{};
    u2.x = 6; u2.y = 5;
    u2.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
    u2.owner = 0;
    u2.moves = 0; // 0 spent = full 3 sub-points
    u2.transportChain.prevUnitIdx = -1;
    u2.transportChain.nextUnitIdx = -1;
    int idx2 = state->addUnit(u2);

    state->setActiveUnitIndex(idx1);

    // 1. Wait active unit -> cycles to u2
    Viceroy::UnitActionSystem::waitActiveUnit(*state);
    assert(state->getActiveUnitIndex() == idx2);

    // 2. Sentry u2 -> exhausted moves (maxSubPoints = 3), skipped in cycling
    Viceroy::UnitActionSystem::setUnitOrder(*state, idx2, Viceroy::UnitActionSystem::kOrderSentry);
    assert(state->getUnit(idx2)->order == Viceroy::UnitActionSystem::kOrderSentry);
    assert(state->getUnit(idx2)->moves == 3);
    assert(!Viceroy::UnitActionSystem::isUnitMovable(*state, idx2));

    // 3. Fortify u1 -> Order 5 (Fortifying), then advanceTurn transitions to 6 (Fortified)
    Viceroy::UnitActionSystem::setUnitOrder(*state, idx1, Viceroy::UnitActionSystem::kOrderFortify);
    assert(state->getUnit(idx1)->order == Viceroy::UnitActionSystem::kOrderFortify);
    assert(state->getUnit(idx1)->moves == 3);

    // Advance turn
    Viceroy::UnitActionSystem::advanceTurnUnits(*state, gameData);
    assert(state->getUnit(idx1)->order == Viceroy::UnitActionSystem::kOrderFortified);
    assert(state->getUnit(idx1)->moves == 0); // Fresh turn resets to 0 spent moves

    // 4. Disband unit cleanly
    Viceroy::UnitActionSystem::disbandUnit(*state, idx2);
    assert(state->getUnits().size() == 1);
}

TEST(test_order_assignment_cycles_to_next_unit) {
    const auto gameData = loadTestGameData();
    auto state = Viceroy::GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Test");
    state->setGameData(&gameData);
    state->getUnits().clear();

    // Plain land tile for pioneer improvements
    auto plainTile = makeTile();
    plainTile.tile = 2; // Plains
    state->setTile(0, 10, 10, plainTile);
    state->setTile(1, 10, 10, makeTile());

    Colonize::UnitData u0{};
    u0.x = 5; u0.y = 5;
    u0.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    u0.owner = 0;
    u0.moves = 0;
    int idx0 = state->addUnit(u0);

    Colonize::UnitData u1{};
    u1.x = 10; u1.y = 10;
    u1.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
    u1.owner = 0;
    u1.moves = 0;
    int idx1 = state->addUnit(u1);

    Colonize::UnitData u2{};
    u2.x = 12; u2.y = 12;
    u2.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    u2.owner = 0;
    u2.moves = 0;
    int idx2 = state->addUnit(u2);

    state->setActiveUnitIndex(idx0);
    assert(state->getActiveUnitIndex() == idx0);

    // 1. Assign Fortify to unit 0 -> order applied -> cycling moves to unit 1
    bool ok0 = Viceroy::UnitActionSystem::setUnitOrder(*state, idx0, Viceroy::UnitActionSystem::kOrderFortify);
    assert(ok0);
    int nextUnit = Viceroy::UnitActionSystem::focusNextMovableUnit(*state);
    assert(nextUnit == idx1);
    assert(state->getActiveUnitIndex() == idx1);
    assert(!Viceroy::UnitActionSystem::isUnitMovable(*state, idx0));

    // 2. Assign Build Road to pioneer unit 1 -> order applied -> cycling moves to unit 2
    bool ok1 = Viceroy::UnitActionSystem::setUnitOrder(*state, idx1, Viceroy::UnitActionSystem::kOrderBuildRoad);
    assert(ok1);
    nextUnit = Viceroy::UnitActionSystem::focusNextMovableUnit(*state);
    assert(nextUnit == idx2);
    assert(state->getActiveUnitIndex() == idx2);
    assert(!Viceroy::UnitActionSystem::isUnitMovable(*state, idx1));

    // 3. Assign Sentry to colonist unit 2 -> order applied -> no movable units left -> returns -1
    bool ok2 = Viceroy::UnitActionSystem::setUnitOrder(*state, idx2, Viceroy::UnitActionSystem::kOrderSentry);
    assert(ok2);
    nextUnit = Viceroy::UnitActionSystem::focusNextMovableUnit(*state);
    assert(nextUnit == -1);
    assert(state->getActiveUnitIndex() == -1);

    // 4. Test Plow fields cycling: wake pioneer up, set moves=0, assign ClearPlow
    state->getUnit(idx1)->order = 0;
    state->getUnit(idx1)->moves = 0;
    state->setActiveUnitIndex(idx1);
    assert(Viceroy::UnitActionSystem::isUnitMovable(*state, idx1));

    // Wake colonist as well so there is a next unit
    state->getUnit(idx2)->order = 0;
    state->getUnit(idx2)->moves = 0;
    assert(Viceroy::UnitActionSystem::isUnitMovable(*state, idx2));

    bool okPlow = Viceroy::UnitActionSystem::setUnitOrder(*state, idx1, Viceroy::UnitActionSystem::kOrderClearPlow);
    assert(okPlow);
    nextUnit = Viceroy::UnitActionSystem::focusNextMovableUnit(*state);
    assert(nextUnit == idx2);
    assert(state->getActiveUnitIndex() == idx2);
}

// ============================================================================
// Story 1.5: Pioneer Terrain Improvements
// ============================================================================

TEST(test_pioneer_road_and_plow_progression) {
    const auto gameData = loadTestGameData();
    auto state = Viceroy::GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Test");
    state->setGameData(&gameData);
    state->getUnits().clear();

    // Plain land tile
    auto plainTile = makeTile();
    plainTile.tile = 2; // Plains
    state->setTile(0, 10, 10, plainTile);
    state->setTile(1, 10, 10, makeTile());

    Colonize::UnitData pioneer{};
    pioneer.x = 10; pioneer.y = 10;
    pioneer.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
    pioneer.owner = 0;
    pioneer.moves = 0;
    int pIdx = state->addUnit(pioneer);

    // Start Build Road (order 9, 3 turns required)
    bool ordered = Viceroy::UnitActionSystem::setUnitOrder(*state, pIdx, Viceroy::UnitActionSystem::kOrderBuildRoad);
    assert(ordered);
    assert(state->getUnit(pIdx)->order == Viceroy::UnitActionSystem::kOrderBuildRoad);
    assert(state->getUnit(pIdx)->moves == 3); // Action exhausts unit moves to maxSubPoints (3)

    // Turn 1
    Viceroy::UnitActionSystem::advanceTurnUnits(*state, gameData);
    assert((state->getTile(1, 10, 10).full & 0x08) == 0); // Not completed yet

    // Turn 2
    Viceroy::UnitActionSystem::advanceTurnUnits(*state, gameData);
    assert((state->getTile(1, 10, 10).full & 0x08) == 0); // Not completed yet

    // Turn 3: completed!
    Viceroy::UnitActionSystem::advanceTurnUnits(*state, gameData);
    assert((state->getTile(1, 10, 10).full & 0x08) != 0); // Road bit set!
    assert(state->getUnit(pIdx)->order == Viceroy::UnitActionSystem::kOrderNone);
}

// ============================================================================
// Story 1.6: Transport Chains & Field Boarding/Disembarking
// ============================================================================

TEST(test_transport_boarding_and_disembarking) {
    const auto gameData = loadTestGameData();
    auto state = Viceroy::GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Test");
    state->getUnits().clear();

    // Tile (10, 10) = Land, Tile (11, 10) = Ocean, (12, 10) = Ocean, (13, 10) = Ocean, (13, 11) = Land
    auto land = makeTile(); land.tile = 2;
    state->setTile(0, 10, 10, land);
    state->setTile(0, 13, 11, land);
    auto water = makeTile(Colonize::TerrainFeature::Sea | 0x01);
    state->setTile(0, 11, 10, water);
    state->setTile(0, 12, 10, water);
    state->setTile(0, 13, 10, water);

    // Friendly Caravel waiting on water tile (11, 10)
    Colonize::UnitData caravel{};
    caravel.x = 11; caravel.y = 10;
    caravel.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    caravel.owner = 0;
    caravel.moves = 0;
    caravel.holdsOccupied = 0;
    caravel.transportChain.prevUnitIdx = -1;
    caravel.transportChain.nextUnitIdx = -1;
    int caravelIdx = state->addUnit(caravel);

    // Colonist 1 on land tile (10, 10)
    Colonize::UnitData colonist1{};
    colonist1.x = 10; colonist1.y = 10;
    colonist1.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    colonist1.owner = 0;
    colonist1.moves = 0;
    colonist1.transportChain.prevUnitIdx = -1;
    colonist1.transportChain.nextUnitIdx = -1;
    int c1Idx = state->addUnit(colonist1);

    // Colonist 2 on land tile (10, 10)
    Colonize::UnitData colonist2{};
    colonist2.x = 10; colonist2.y = 10;
    colonist2.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    colonist2.owner = 0;
    colonist2.moves = 0;
    colonist2.transportChain.prevUnitIdx = -1;
    colonist2.transportChain.nextUnitIdx = -1;
    int c2Idx = state->addUnit(colonist2);

    // 1. Move colonist 1 into ocean tile with caravel -> Boarded!
    auto b1 = Viceroy::MovementSystem::executeMove(*state, gameData, c1Idx, 11, 10);
    assert(b1.status == Viceroy::MoveResultStatus::Boarded);
    assert(state->getUnit(caravelIdx)->holdsOccupied == 0);
    assert(Viceroy::MovementSystem::getTotalUsedHolds(*state, gameData, caravelIdx) == 1);
    assert(state->getUnit(c1Idx)->moves == 3);

    // 2. Move colonist 2 into ocean tile with caravel -> Boarded!
    auto b2 = Viceroy::MovementSystem::executeMove(*state, gameData, c2Idx, 11, 10);
    assert(b2.status == Viceroy::MoveResultStatus::Boarded);
    assert(state->getUnit(caravelIdx)->holdsOccupied == 0);
    assert(Viceroy::MovementSystem::getTotalUsedHolds(*state, gameData, caravelIdx) == 2);
    assert(state->getUnit(c2Idx)->moves == 3);

    // Reset passenger moves (as at the beginning of a turn with units aboard)
    state->getUnit(c1Idx)->moves = 0;
    state->getUnit(c2Idx)->moves = 0;

    // Both units are identified as inside the carrier
    assert(Viceroy::MovementSystem::getCarrierUnitIndex(*state, gameData, c1Idx) == caravelIdx);
    assert(Viceroy::MovementSystem::getCarrierUnitIndex(*state, gameData, c2Idx) == caravelIdx);
    auto cargoList = Viceroy::MovementSystem::getContainedUnits(*state, caravelIdx);
    assert(cargoList.size() == 2);

    // 3. Move caravel from (11, 10) to (12, 10)
    auto m1 = Viceroy::MovementSystem::executeMove(*state, gameData, caravelIdx, 12, 10);
    assert(m1.status == Viceroy::MoveResultStatus::Success);
    assert(state->getUnit(caravelIdx)->x == 12 && state->getUnit(caravelIdx)->y == 10);

    // Verify contained units moved with ship and their movement points were NOT reduced
    assert(state->getUnit(c1Idx)->x == 12 && state->getUnit(c1Idx)->y == 10);
    assert(state->getUnit(c2Idx)->x == 12 && state->getUnit(c2Idx)->y == 10);
    assert(state->getUnit(c1Idx)->moves == 0); // Preserved!
    assert(state->getUnit(c2Idx)->moves == 0); // Preserved!

    // 4. Move caravel from (12, 10) to (13, 10)
    auto m2 = Viceroy::MovementSystem::executeMove(*state, gameData, caravelIdx, 13, 10);
    assert(m2.status == Viceroy::MoveResultStatus::Success);
    assert(state->getUnit(caravelIdx)->x == 13 && state->getUnit(caravelIdx)->y == 10);

    // Contained units moved with ship again, moves still not reduced
    assert(state->getUnit(c1Idx)->x == 13 && state->getUnit(c1Idx)->y == 10);
    assert(state->getUnit(c2Idx)->x == 13 && state->getUnit(c2Idx)->y == 10);
    assert(state->getUnit(c1Idx)->moves == 0);
    assert(state->getUnit(c2Idx)->moves == 0);

    // 5. Disembark colonist 1 onto adjacent land tile (13, 11)
    auto d1 = Viceroy::MovementSystem::executeMove(*state, gameData, c1Idx, 13, 11);
    assert(d1.status == Viceroy::MoveResultStatus::Disembarked);
    assert(state->getUnit(caravelIdx)->holdsOccupied == 0);
    assert(Viceroy::MovementSystem::getTotalUsedHolds(*state, gameData, caravelIdx) == 1);
    assert(state->getUnit(c1Idx)->x == 13 && state->getUnit(c1Idx)->y == 11);
    assert(state->getUnit(c1Idx)->moves == 3); // Disembark consumes all moves
    assert(Viceroy::MovementSystem::getCarrierUnitIndex(*state, gameData, c1Idx) == -1);

    // Colonist 2 remains aboard caravel at (13, 10)
    assert(state->getUnit(c2Idx)->x == 13 && state->getUnit(c2Idx)->y == 10);
    assert(Viceroy::MovementSystem::getCarrierUnitIndex(*state, gameData, c2Idx) == caravelIdx);

    // 6. Disembark colonist 2 onto land tile (13, 11)
    auto d2 = Viceroy::MovementSystem::executeMove(*state, gameData, c2Idx, 13, 11);
    assert(d2.status == Viceroy::MoveResultStatus::Disembarked);
    assert(state->getUnit(caravelIdx)->holdsOccupied == 0);
    assert(Viceroy::MovementSystem::getTotalUsedHolds(*state, gameData, caravelIdx) == 0);
    assert(state->getUnit(c2Idx)->x == 13 && state->getUnit(c2Idx)->y == 11);
    assert(state->getUnit(c2Idx)->moves == 3);
    assert(Viceroy::MovementSystem::getCarrierUnitIndex(*state, gameData, c2Idx) == -1);
}

// ============================================================================
// Story 1.7: Lost City Rumors & De Soto Protection
// ============================================================================

TEST(test_lost_city_rumor_resolution) {
    const auto gameData = loadTestGameData();
    auto state = Viceroy::GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Test");
    state->getUnits().clear();

    Colonize::UnitData scout{};
    scout.x = 10; scout.y = 10;
    scout.type = static_cast<uint8_t>(Colonize::UnitType::Scout);
    scout.owner = 0;
    scout.moves = 0;
    int sIdx = state->addUnit(scout);

    // Place a Lost City Rumor at (0, 0):
    // With default lcr=7, prime=8: rVal = (0 + 96) % 128 = 96 in {2, 19, 96, 113}
    auto lcrTile = makeTile();
    lcrTile.tile = 2; // Plains land
    const int rx = 0;
    const int ry = 0;
    state->setTile(0, rx, ry, lcrTile);
    auto l2Tile = makeTile(0xF0); // Explorer = 0x0F
    state->setTile(2, rx, ry, l2Tile);

    assert(Viceroy::ExplorationSystem::hasRumorAt(*state, rx, ry));

    // Outcome 1: @LOSTCITY1 (Fountain of Youth)
    auto res1 = Viceroy::ExplorationSystem::resolveRumor(*state, gameData, sIdx, rx, ry, 1);
    assert(res1.type == Viceroy::RumorOutcomeType::FountainOfYouth);
    assert(res1.dialogName == "LOSTCITY1");
    assert(res1.soundEffectId == 55);
    assert(res1.immigrantsRecruited == 8);
    assert(res1.advisorAsset == "MSS3.SS");
    assert(!Viceroy::ExplorationSystem::hasRumorAt(*state, rx, ry)); // Rumor cleared

    // Outcome 2: @LOSTCITY2 (Cibola Huge Treasure)
    state->setTile(2, rx, ry, l2Tile);
    auto res2 = Viceroy::ExplorationSystem::resolveRumor(*state, gameData, sIdx, rx, ry, 2);
    assert(res2.type == Viceroy::RumorOutcomeType::CibolaTreasure);
    assert(res2.dialogName == "LOSTCITY2");
    assert(res2.soundEffectId == 60);
    assert(res2.goldAmount >= 1000);
    assert(res2.treasureUnitIndex >= 0);

    // Outcome 3: @LOSTCITY3 (Lost Civilization Small Treasure)
    state->setTile(2, rx, ry, l2Tile);
    auto res3 = Viceroy::ExplorationSystem::resolveRumor(*state, gameData, sIdx, rx, ry, 3);
    assert(res3.type == Viceroy::RumorOutcomeType::LostCivilization);
    assert(res3.dialogName == "LOSTCITY3");
    assert(res3.goldAmount >= 100);

    // Outcome 4: @LOSTCITY4 (Burial Mounds Choice)
    state->setTile(2, rx, ry, l2Tile);
    auto res4 = Viceroy::ExplorationSystem::resolveRumor(*state, gameData, sIdx, rx, ry, 4);
    assert(res4.type == Viceroy::RumorOutcomeType::BurialMounds);
    assert(res4.dialogName == "LOSTCITY4");
    assert(res4.soundEffectId == 51);
    assert(res4.secondaryDialogName == "BURIAL1" || res4.secondaryDialogName == "BURIAL2" || res4.secondaryDialogName == "BURIAL3");

    // Outcome 6: @LOSTCITY6 (Rumors only)
    state->setTile(2, rx, ry, l2Tile);
    auto res6 = Viceroy::ExplorationSystem::resolveRumor(*state, gameData, sIdx, rx, ry, 6);
    assert(res6.type == Viceroy::RumorOutcomeType::NothingButRumors);
    assert(res6.dialogName == "LOSTCITY6");

    // Outcome 7: @LOSTCITY7 (Friendly Chief Gift)
    state->setTile(2, rx, ry, l2Tile);
    auto res7 = Viceroy::ExplorationSystem::resolveRumor(*state, gameData, sIdx, rx, ry, 7);
    assert(res7.type == Viceroy::RumorOutcomeType::FriendlyChiefGift);
    assert(res7.dialogName == "LOSTCITY7");
    assert(res7.goldAmount >= 50);

    // Outcome 8: @LOSTCITY8 (Holy Shrines Trespass)
    state->setTile(2, rx, ry, l2Tile);
    auto res8 = Viceroy::ExplorationSystem::resolveRumor(*state, gameData, sIdx, rx, ry, 8);
    assert(res8.type == Viceroy::RumorOutcomeType::HolyShrineTrespass);
    assert(res8.dialogName == "LOSTCITY8");
    assert(res8.goldAmount >= 100);

    // Outcome 9: @LOSTCITY9 (Free Colonist Survivors)
    state->setTile(2, rx, ry, l2Tile);
    auto res9 = Viceroy::ExplorationSystem::resolveRumor(*state, gameData, sIdx, rx, ry, 9);
    assert(res9.type == Viceroy::RumorOutcomeType::ColonySurvivors);
    assert(res9.dialogName == "LOSTCITY9");
    assert(res9.newUnitIndex >= 0);
    const auto* newColonist = state->getUnit(res9.newUnitIndex);
    assert(newColonist != nullptr);
    assert(newColonist->type == static_cast<uint8_t>(Colonize::UnitType::Colonist));

    // Add a nearby tribe village so res8/res10 resolve a concrete tribe name
    Colonize::TribeData village{};
    village.x = 2;
    village.y = 2;
    village.nation = 6; // Aztec
    village.population = 3;
    state->getTribes().push_back(village);

    // Outcome 10: @SCREWED (Sacred Burial Ambush without choice -> unit removed, no burial follow-up)
    const size_t countBeforeScrewed = state->getUnits().size();
    state->setTile(2, rx, ry, l2Tile);
    auto res10 = Viceroy::ExplorationSystem::resolveRumor(*state, gameData, sIdx, rx, ry, 10);
    assert(res10.type == Viceroy::RumorOutcomeType::SacredBurialAmbush);
    assert(res10.dialogName == "SCREWED");
    assert(res10.soundEffectId == 51);
    assert(res10.secondaryDialogName.empty());
    assert(!res10.tribeName.empty());
    assert(res10.tribeName != res10.nationName);
    assert(state->getUnits().size() == countBeforeScrewed - 1);

    // Re-spawn scout before testing Outcome 5 (@LOSTCITY5 Unit Vanished)
    sIdx = state->addUnit(scout);
    size_t countBeforeVanishing = state->getUnits().size();
    state->setTile(2, rx, ry, l2Tile);
    auto res5 = Viceroy::ExplorationSystem::resolveRumor(*state, gameData, sIdx, rx, ry, 5);
    assert(res5.type == Viceroy::RumorOutcomeType::UnitVanished);
    assert(res5.dialogName == "LOSTCITY5");
    assert(state->getUnits().size() == countBeforeVanishing - 1);
    for (const auto& u : state->getUnits()) {
        assert(u.type != static_cast<uint8_t>(Colonize::UnitType::Scout));
    }

    // Spawn a new scout for de Soto testing
    scout.x = rx; scout.y = ry;
    sIdx = state->addUnit(scout);

    // Grant player Hernando de Soto in Congress
    for (size_t i = 0; i < gameData.getFoundingFathers().size(); ++i) {
        if (gameData.getFoundingFathers()[i].name == "Hernando de Soto") {
            state->setFoundingFatherOwner(static_cast<int>(i), 0); // Owned by English
            break;
        }
    }

    // Under De Soto, negative outcomes (4, 5, 8, 10) must NEVER be chosen!
    for (int testOutcome : {4, 5, 8, 10}) {
        state->setTile(2, rx, ry, l2Tile);
        auto resDeSoto = Viceroy::ExplorationSystem::resolveRumor(*state, gameData, sIdx, rx, ry, testOutcome);
        assert(resDeSoto.type != Viceroy::RumorOutcomeType::BurialMounds);
        assert(resDeSoto.type != Viceroy::RumorOutcomeType::UnitVanished);
        assert(resDeSoto.type != Viceroy::RumorOutcomeType::HolyShrineTrespass);
        assert(resDeSoto.type != Viceroy::RumorOutcomeType::SacredBurialAmbush);
    }

    // Test advisor asset: authentic exploration advisor MSS3.SS (fur trapper holding musket horizontally)
    for (int nation = 0; nation < 4; ++nation) {
        assert(Viceroy::ExplorationSystem::getAdvisorAssetForNation(nation) == "MSS3.SS");
    }

    // Verify MSS3.SS loads with 149x95 dimensions
    const auto assetsPath = getAssetsDir();
    Colonize::MadsPack pack((assetsPath / "MSS3.SS").string().c_str());
    Colonize::SpriteSheet ss(pack);
    assert(ss.getSpriteCount() > 0);
    assert(ss.getSprite(0).getWidth() == 149);
    assert(ss.getSprite(0).getHeight() == 95);

}

TEST(test_fountain_of_youth_recruitment_mechanics) {
    const auto gameData = loadTestGameData();
    auto state = Viceroy::GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Walter Raleigh");

    // 1. Verify rollRecruitProfession without William Brewster
    // Should be able to roll Criminal (26), Servant (25), Colonist (19), or Specialists
    bool seenServantOrCriminal = false;
    for (int i = 0; i < 200; ++i) {
        uint8_t prof = Viceroy::ExplorationSystem::rollRecruitProfession(*state, gameData, Colonize::Nation::English);
        if (prof == 25 || prof == 26) {
            seenServantOrCriminal = true;
            break;
        }
    }
    assert(seenServantOrCriminal);

    // 2. Grant William Brewster to English
    int brewsterIdx = -1;
    for (size_t i = 0; i < gameData.getFoundingFathers().size(); ++i) {
        if (gameData.getFoundingFathers()[i].name == "William Brewster") {
            brewsterIdx = static_cast<int>(i);
            break;
        }
    }
    assert(brewsterIdx >= 0);
    state->setFoundingFatherOwner(brewsterIdx, static_cast<int8_t>(Colonize::Nation::English));
    assert(Viceroy::ExplorationSystem::hasWilliamBrewster(*state, gameData, Colonize::Nation::English));

    // With Brewster, Criminal (26) and Servant (25) must NEVER be rolled
    for (int i = 0; i < 500; ++i) {
        uint8_t prof = Viceroy::ExplorationSystem::rollRecruitProfession(*state, gameData, Colonize::Nation::English);
        assert(prof != 25 && prof != 26);
    }

    // 3. Test Fountain of Youth wave mechanics: 8 free recruits
    // Set initial 3 recruit slots to distinct professions
    state->setRecruit(Colonize::Nation::English, 0, 0);  // Expert Farmer
    state->setRecruit(Colonize::Nation::English, 1, 13); // Master Carpenter
    state->setRecruit(Colonize::Nation::English, 2, 19); // Free Colonist

    const uint32_t initialGold = state->getGold(Colonize::Nation::English);
    const uint8_t initialRecruitCount = state->getRecruitCount(Colonize::Nation::English);
    const size_t initialUnitCount = state->getUnits().size();

    // Simulate 8 picks in Fountain of Youth wave
    for (int pick = 0; pick < 8; ++pick) {
        int pickedSlot = 1;
        uint8_t pickedProf = state->getRecruit(Colonize::Nation::English, pickedSlot);

        // Spawn unit at Europe docks with Sentry order
        Colonize::UnitData unit{};
        unit.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
        unit.owner = static_cast<uint8_t>(Colonize::Nation::English);
        unit.profession = pickedProf;
        unit.moves = 0;
        unit.order = Viceroy::UnitActionSystem::kOrderSentry;
        unit.setEuropeTransitState(Colonize::EuropeTransitState::Docks, static_cast<uint8_t>(Colonize::Nation::English));
        unit.transportChain.prevUnitIdx = -1;
        unit.transportChain.nextUnitIdx = -1;
        state->addUnit(unit);

        assert(state->getUnits().back().getEuropeTransitState() == Colonize::EuropeTransitState::Docks);
        assert(state->getUnits().back().order == Viceroy::UnitActionSystem::kOrderSentry);

        // Verify slot 0 and slot 2 remain unchanged before refill
        assert(state->getRecruit(Colonize::Nation::English, 0) == 0);
        assert(state->getRecruit(Colonize::Nation::English, 2) == 19);

        // Roll replacement into pickedSlot
        uint8_t replacement = Viceroy::ExplorationSystem::rollRecruitProfession(*state, gameData, Colonize::Nation::English);
        state->setRecruit(Colonize::Nation::English, pickedSlot, replacement);

        // Verify slots 0 and 2 are STILL unchanged!
        assert(state->getRecruit(Colonize::Nation::English, 0) == 0);
        assert(state->getRecruit(Colonize::Nation::English, 2) == 19);
    }

    // Verify 8 units were added
    assert(state->getUnits().size() == initialUnitCount + 8);
    // Verify no gold was charged (completely free)
    assert(state->getGold(Colonize::Nation::English) == initialGold);
    // Verify recruitCount penalty was NOT increased
    assert(state->getRecruitCount(Colonize::Nation::English) == initialRecruitCount);
}

// ============================================================================
// Story 1.8: Savegame Ground Truth Caravel Movement & Side Panel Moves Formatting
// ============================================================================

TEST(test_save_game_caravel_moves) {
    const auto assets = getAssetsDir();
    const auto gameData = loadTestGameData();

    auto result = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY00.SAV"));
    assert(result.status == Viceroy::LoadSaveGameStatus::Success);
    assert(result.gameState != nullptr);
    auto& state = *result.gameState;

    // In COLONY00.SAV, active unit is Unit 2: Spanish Caravel at (48, 34)
    const int activeUnit = state.getActiveUnitIndex();
    assert(activeUnit == 2);
    const auto* u = state.getUnit(activeUnit);
    assert(u != nullptr);
    assert(u->x == 48 && u->y == 34);
    assert(u->type == static_cast<uint8_t>(Colonize::UnitType::Caravel));
    assert(u->owner == 2); // Spain

    // Base movement = 4, maxSubPoints = 12
    const int maxSub = Viceroy::MovementSystem::getMaxSubPoints(gameData, u->type);
    assert(maxSub == 12);

    // In original save, moves spent = 3. Remaining sub-points = 9 -> exactly 3 full moves!
    assert(u->moves == 3);
    const int remSub = Viceroy::MovementSystem::getRemainingSubPoints(gameData, *u);
    assert(remSub == 9);
    assert(Viceroy::MovementSystem::hasMovesRemaining(gameData, *u) == true);

    // SidePanelWidget must format as "Moves: 3" (DOS ground truth)
    std::string movesStr = Viceroy::SidePanelWidget::formatUnitMovesString(*u, nullptr, &gameData);
    assert(movesStr == "Moves: 3");

    // Passengers aboard Unit 2: Unit 92 (Soldier) and Unit 97 (Dragoon)
    assert(Viceroy::MovementSystem::getCarrierUnitIndex(state, gameData, 92) == activeUnit);
    assert(Viceroy::MovementSystem::getCarrierUnitIndex(state, gameData, 97) == activeUnit);
    assert(!Viceroy::UnitActionSystem::isUnitMovable(state, 92));
    assert(!Viceroy::UnitActionSystem::isUnitMovable(state, 97));

    const auto containedBefore = Viceroy::MovementSystem::getContainedUnits(state, gameData, activeUnit);
    assert(containedBefore.size() == 2);
    assert(std::find(containedBefore.begin(), containedBefore.end(), 92) != containedBefore.end());
    assert(std::find(containedBefore.begin(), containedBefore.end(), 97) != containedBefore.end());

    // Execute Move 1: East into Ocean tile (49, 34)
    auto m1 = Viceroy::MovementSystem::executeMove(state, gameData, activeUnit, 49, 34);
    assert(m1.status == Viceroy::MoveResultStatus::Success);
    assert(m1.subPointsConsumed == 3);
    assert(u->moves == 6);
    assert(Viceroy::MovementSystem::getRemainingSubPoints(gameData, *u) == 6);
    assert(Viceroy::SidePanelWidget::formatUnitMovesString(*u, nullptr, &gameData) == "Moves: 2");

    // Passengers must have moved along with Caravel to (49, 34)
    assert(state.getUnit(92)->x == 49 && state.getUnit(92)->y == 34);
    assert(state.getUnit(97)->x == 49 && state.getUnit(97)->y == 34);
    assert(Viceroy::MovementSystem::getCarrierUnitIndex(state, gameData, 92) == activeUnit);
    assert(Viceroy::MovementSystem::getCarrierUnitIndex(state, gameData, 97) == activeUnit);

    // Execute Move 2: East into Ocean tile (50, 34)
    auto m2 = Viceroy::MovementSystem::executeMove(state, gameData, activeUnit, 50, 34);
    assert(m2.status == Viceroy::MoveResultStatus::Success);
    assert(m2.subPointsConsumed == 3);
    assert(u->moves == 9);
    assert(Viceroy::MovementSystem::getRemainingSubPoints(gameData, *u) == 3);
    assert(Viceroy::SidePanelWidget::formatUnitMovesString(*u, nullptr, &gameData) == "Moves: 1");

    // Passengers must have moved along with Caravel to (50, 34)
    assert(state.getUnit(92)->x == 50 && state.getUnit(92)->y == 34);
    assert(state.getUnit(97)->x == 50 && state.getUnit(97)->y == 34);

    // Execute Move 3: East into Ocean tile (51, 34)
    auto m3 = Viceroy::MovementSystem::executeMove(state, gameData, activeUnit, 51, 34);
    assert(m3.status == Viceroy::MoveResultStatus::Success);
    assert(m3.subPointsConsumed == 3);
    assert(u->moves == 12);
    assert(Viceroy::MovementSystem::getRemainingSubPoints(gameData, *u) == 0);
    assert(Viceroy::MovementSystem::hasMovesRemaining(gameData, *u) == false);
    assert(Viceroy::SidePanelWidget::formatUnitMovesString(*u, nullptr, &gameData) == "Moves: 0");

    // Passengers must have arrived at (51, 34) together with the Caravel
    assert(state.getUnit(92)->x == 51 && state.getUnit(92)->y == 34);
    assert(state.getUnit(97)->x == 51 && state.getUnit(97)->y == 34);
    assert(Viceroy::MovementSystem::getCarrierUnitIndex(state, gameData, 92) == activeUnit);
    assert(Viceroy::MovementSystem::getCarrierUnitIndex(state, gameData, 97) == activeUnit);

    // Attempting move 4 must fail with NoMovementPoints
    auto m4 = Viceroy::MovementSystem::executeMove(state, gameData, activeUnit, 52, 34);
    assert(m4.status == Viceroy::MoveResultStatus::NoMovementPoints);
}

// ============================================================================
// Story 1.10: Drag Move Reachability & Multi-Turn GoTo Orders
// ============================================================================

TEST(test_drag_move_reachability_and_goto_orders) {
    const auto gameData = loadTestGameData();
    auto state = Viceroy::GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Test");
    state->setGameData(&gameData);
    state->getUnits().clear();
    state->getColonies().clear();

    // Setup map terrain:
    // Tiles (10, 10)..(12, 10): Plains land tiles (0x02)
    // Tiles (13, 10)..(15, 10): Sea water tiles (0x19)
    // Tile (16, 10): Plains land tile (isolated island across sea)
    for (int x = 10; x <= 12; ++x) {
        state->setTile(0, x, 10, makeTile(0x02));
        state->setTile(1, x, 10, makeTile(0));
    }
    for (int x = 13; x <= 15; ++x) {
        state->setTile(0, x, 10, makeTile(0x19));
        state->setTile(1, x, 10, makeTile(0));
    }
    state->setTile(0, 16, 10, makeTile(0x02));
    state->setTile(1, 16, 10, makeTile(0));

    // 1. Land unit reachability
    Colonize::UnitData colonist{};
    colonist.x = 10;
    colonist.y = 10;
    colonist.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    colonist.owner = 0;
    colonist.moves = 0;
    int cIdx = state->addUnit(colonist);

    // Can reach adjacent land tile (11, 10)
    auto pathLand = Viceroy::MovementSystem::findPath(*state, gameData, *state->getUnit(cIdx), 11, 10);
    assert(!pathLand.empty());
    assert(pathLand.size() == 1);
    assert(pathLand[0].x == 11 && pathLand[0].y == 10);

    // Cannot reach water tile (13, 10)
    auto pathWater = Viceroy::MovementSystem::findPath(*state, gameData, *state->getUnit(cIdx), 13, 10);
    assert(pathWater.empty());

    // Cannot reach island across water (16, 10)
    auto pathIsland = Viceroy::MovementSystem::findPath(*state, gameData, *state->getUnit(cIdx), 16, 10);
    assert(pathIsland.empty());

    // 2. Naval unit reachability
    Colonize::UnitData caravel{};
    caravel.x = 14;
    caravel.y = 10;
    caravel.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    caravel.owner = 0;
    caravel.moves = 0;
    int sIdx = state->addUnit(caravel);

    // Can move to water tile (15, 10)
    auto pathNavalWater = Viceroy::MovementSystem::findPath(*state, gameData, *state->getUnit(sIdx), 15, 10);
    assert(!pathNavalWater.empty());

    // Cannot move to land tile (11, 10)
    auto pathNavalLand = Viceroy::MovementSystem::findPath(*state, gameData, *state->getUnit(sIdx), 11, 10);
    assert(pathNavalLand.empty());

    // Inland colony at (10, 10): surrounded completely by land (no adjacent water)
    for (int ix = 9; ix <= 11; ++ix) {
        for (int iy = 9; iy <= 11; ++iy) {
            state->setTile(0, ix, iy, makeTile(0x02));
            state->setTile(1, ix, iy, makeTile(0));
        }
    }
    Colonize::ColonyData inlandColony{};
    inlandColony.x = 10;
    inlandColony.y = 10;
    inlandColony.nation = 0;
    state->getColonies().push_back(inlandColony);
    auto pathNavalInlandCol = Viceroy::MovementSystem::findPath(*state, gameData, *state->getUnit(sIdx), 10, 10);
    assert(pathNavalInlandCol.empty());

    // Coastal colony at (12, 10): adjacent to water tile (13, 10)
    Colonize::ColonyData coastalColony{};
    coastalColony.x = 12;
    coastalColony.y = 10;
    coastalColony.nation = 0;
    state->getColonies().push_back(coastalColony);
    auto pathNavalCoastalCol = Viceroy::MovementSystem::findPath(*state, gameData, *state->getUnit(sIdx), 12, 10);
    assert(!pathNavalCoastalCol.empty());
    assert(pathNavalCoastalCol.back().x == 12 && pathNavalCoastalCol.back().y == 10);

    // 3. Multi-turn GoTo order mechanics
    // Clear colonies and set up a continuous land corridor: tiles (10, 20) to (20, 20)
    state->getColonies().clear();
    for (int x = 10; x <= 20; ++x) {
        state->setTile(0, x, 20, makeTile(0x02));
        state->setTile(1, x, 20, makeTile(0));
    }

    Colonize::UnitData walker{};
    walker.x = 10;
    walker.y = 20;
    walker.type = static_cast<uint8_t>(Colonize::UnitType::Colonist); // 1 MP (3 subpoints)
    walker.owner = 0;
    walker.moves = 0;
    int wIdx = state->addUnit(walker);

    // Target is (14, 20) -> 4 tiles away
    const int targetX = 14;
    const int targetY = 20;
    auto walkerPath = Viceroy::MovementSystem::findPath(*state, gameData, *state->getUnit(wIdx), targetX, targetY);
    assert(walkerPath.size() == 4);

    // Simulate multi-turn drag move order issuance
    auto* w = state->getUnit(wIdx);
    w->order = Viceroy::UnitActionSystem::kOrderGoTo;
    w->setGotoTarget(targetX, targetY);

    // Turn 0: walk 1 tile to (11, 20)
    auto res0 = Viceroy::MovementSystem::executeMove(*state, gameData, wIdx, 11, 20);
    assert(res0.status == Viceroy::MoveResultStatus::Success);
    assert(w->x == 11 && w->y == 20);
    assert(w->moves == 3); // 3 sub-points spent, no MP remaining
    // Since didn't reach target, moves are exhausted and order remains kOrderGoTo
    assert(w->order == Viceroy::UnitActionSystem::kOrderGoTo);
    assert(w->getGotoX() == targetX && w->getGotoY() == targetY);
    assert(!Viceroy::UnitActionSystem::isUnitMovable(*state, wIdx));

    // Turn 1: advanceTurnUnits advances unit toward target
    Viceroy::UnitActionSystem::advanceTurnUnits(*state, gameData);
    assert(w->x == 12 && w->y == 20);
    assert(w->moves == 3);
    assert(w->order == Viceroy::UnitActionSystem::kOrderGoTo);

    // Turn 2: advanceTurnUnits advances to (13, 20)
    Viceroy::UnitActionSystem::advanceTurnUnits(*state, gameData);
    assert(w->x == 13 && w->y == 20);
    assert(w->moves == 3);
    assert(w->order == Viceroy::UnitActionSystem::kOrderGoTo);

    // Turn 3: advanceTurnUnits reaches target (14, 20)!
    Viceroy::UnitActionSystem::advanceTurnUnits(*state, gameData);
    assert(w->x == 14 && w->y == 20);
    assert(w->order == Viceroy::UnitActionSystem::kOrderNone);
    assert(w->getGotoX() == 0 && w->getGotoY() == 0);

    // 4. Short move completed within turn with moves left: unit stays active
    Colonize::UnitData scout{};
    scout.x = 10;
    scout.y = 20;
    scout.type = static_cast<uint8_t>(Colonize::UnitType::Scout); // 4 MP (12 subpoints)
    scout.owner = 0;
    scout.moves = 0;
    int scoutIdx = state->addUnit(scout);

    auto* sc = state->getUnit(scoutIdx);
    sc->order = Viceroy::UnitActionSystem::kOrderGoTo;
    sc->setGotoTarget(11, 20); // 1 tile away

    auto scoutMove = Viceroy::MovementSystem::executeMove(*state, gameData, scoutIdx, 11, 20);
    assert(scoutMove.status == Viceroy::MoveResultStatus::Success);
    assert(sc->x == 11 && sc->y == 20);
    assert(sc->moves == 3); // 3 subpoints spent
    // Reached destination in turn: order reset, moves remaining (9 subpoints = 3 MP)
    sc->order = Viceroy::UnitActionSystem::kOrderNone;
    sc->setGotoTarget(0, 0);
    assert(Viceroy::MovementSystem::hasMovesRemaining(gameData, *sc));
    assert(Viceroy::UnitActionSystem::isUnitMovable(*state, scoutIdx));
}

TEST(test_cursor_sprite_drag_move) {
    const auto assets = getAssetsDir();
    Colonize::MadsPack mads((assets / "CURSOR.SS").string().c_str());
    Colonize::SpriteSheet sheet(mads);
    assert(sheet.getSpriteCount() >= 2);
    const auto& s0 = sheet.getSprite(0);
    const auto& s1 = sheet.getSprite(1);
    assert(s0.getWidth() == 17 && s0.getHeight() == 17);
    assert(s1.getWidth() == 17 && s1.getHeight() == 17);
    // Verify sprite 1 has transparent pixels (index 0xFF)
    bool hasTransparent = false;
    for (uint8_t px : s1.getPixels()) {
        if (px == 0xFF) {
            hasTransparent = true;
            break;
        }
    }
    assert(hasTransparent);
}

TEST(test_unit_movement_animation_constants) {
    // 1. Verify durations in seconds
    assert(Viceroy::kUnitMoveTranslationDurationSec == 0.500f);
    assert(Viceroy::kUnitMoveFastTranslationDurationSec == 0.250f);
    assert(Viceroy::kUnitMoveStepPauseDurationSec == 0.200f);

    // 2. Verify durations in milliseconds
    assert(Viceroy::kUnitMoveTranslationDurationMs == 500);
    assert(Viceroy::kUnitMoveFastTranslationDurationMs == 250);
    assert(Viceroy::kUnitMoveStepPauseDurationMs == 200);

    // 3. Helper functions: fastPieceSlide == false -> standard duration
    assert(Viceroy::getUnitMoveTranslationDurationSec(false) == 0.500f);
    assert(Viceroy::getUnitMoveTranslationDurationMs(false) == 500);

    // 4. Helper functions: fastPieceSlide == true -> fast duration
    assert(Viceroy::getUnitMoveTranslationDurationSec(true) == 0.250f);
    assert(Viceroy::getUnitMoveTranslationDurationMs(true) == 250);
}

TEST(test_unit_movement_animation_interpolation) {
    // Simulate step interpolation logic across standard and fast durations
    const float startX = 10.0f;
    const float startY = 12.0f;
    const float targetX = 11.0f;
    const float targetY = 13.0f;

    for (bool fastPieceSlide : {false, true}) {
        const float duration = Viceroy::getUnitMoveTranslationDurationSec(fastPieceSlide);
        const float expectedDuration = fastPieceSlide ? 0.250f : 0.500f;
        assert(duration == expectedDuration);

        // t = 0 -> starts exactly at start position
        float t = 0.0f;
        float frac = std::clamp(t / duration, 0.0f, 1.0f);
        float currentX = startX + (targetX - startX) * frac;
        float currentY = startY + (targetY - startY) * frac;
        assert(currentX == startX && currentY == startY);

        // t = duration / 2 -> exactly halfway
        t = duration * 0.5f;
        frac = std::clamp(t / duration, 0.0f, 1.0f);
        currentX = startX + (targetX - startX) * frac;
        currentY = startY + (targetY - startY) * frac;
        assert(std::abs(currentX - 10.5f) < 1e-5f);
        assert(std::abs(currentY - 12.5f) < 1e-5f);

        // t >= duration -> arrived at target position
        t = duration * 1.2f;
        frac = std::clamp(t / duration, 0.0f, 1.0f);
        currentX = startX + (targetX - startX) * frac;
        currentY = startY + (targetY - startY) * frac;
        assert(currentX == targetX && currentY == targetY);

        // Pause duration is invariant (0.2s = 200ms)
        assert(Viceroy::kUnitMoveStepPauseDurationSec == 0.200f);
    }
}

TEST(test_exploration_advisor_sprite_asset) {
    for (int nation = 0; nation < 4; ++nation) {
        assert(Viceroy::ExplorationSystem::getAdvisorAssetForNation(nation) == "MSS3.SS");
    }

    auto assetsDir = getAssetsDir();
    auto p = assetsDir / "MSS3.SS";
    assert(std::filesystem::exists(p));

    std::ifstream f(p, std::ios::binary);
    Colonize::MadsPack pack(f);
    Colonize::SpriteSheet ss(pack);
    assert(ss.getSpriteCount() == 1);
    assert(ss.hasPalette());
    const auto& sp = ss.getSprite(0);
    assert(sp.getWidth() == 149);
    assert(sp.getHeight() == 95);
}

// ============================================================================
// Story 1.11: Multi-Ship Sentry Units & Co-Located Carrier Movement
// ============================================================================

TEST(test_ships_multi_carrier_sentry_movement) {
    const auto assets = getAssetsDir();
    const auto gameData = loadTestGameData();
    auto state = Viceroy::GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Test");
    state->setGameData(&gameData);
    state->getUnits().clear();
    state->getColonies().clear();

    // 1. Water tiles along row 10: (8, 10)..(12, 10)
    for (int x = 8; x <= 12; ++x) {
        state->setTile(0, x, 10, makeTile(Colonize::TerrainFeature::Sea | 0x01));
        state->setTile(1, x, 10, makeTile(0));
    }

    // Ship A (Caravel) at (10, 10)
    Colonize::UnitData shipA{};
    shipA.x = 10; shipA.y = 10;
    shipA.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    shipA.owner = 0;
    shipA.transportChain.prevUnitIdx = -1;
    shipA.transportChain.nextUnitIdx = -1;
    int shipAIdx = state->addUnit(shipA);

    // Ship B (Merchantman) at (10, 10) - co-located on the same tile!
    Colonize::UnitData shipB{};
    shipB.x = 10; shipB.y = 10;
    shipB.type = static_cast<uint8_t>(Colonize::UnitType::Merchantman);
    shipB.owner = 0;
    shipB.transportChain.prevUnitIdx = -1;
    shipB.transportChain.nextUnitIdx = -1;
    int shipBIdx = state->addUnit(shipB);

    // Passenger A1 (Pioneer) loaded onto Ship A
    Colonize::UnitData passA1{};
    passA1.x = 10; passA1.y = 10;
    passA1.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
    passA1.owner = 0;
    passA1.transportChain.prevUnitIdx = -1;
    passA1.transportChain.nextUnitIdx = -1;
    int passA1Idx = state->addUnit(passA1);
    bool bA1 = Viceroy::MovementSystem::boardUnitOntoShip(*state, gameData, passA1Idx, shipAIdx);
    assert(bA1);

    // Passenger A2 (Soldier) loaded onto Ship A
    Colonize::UnitData passA2{};
    passA2.x = 10; passA2.y = 10;
    passA2.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    passA2.owner = 0;
    passA2.transportChain.prevUnitIdx = -1;
    passA2.transportChain.nextUnitIdx = -1;
    int passA2Idx = state->addUnit(passA2);
    bool bA2 = Viceroy::MovementSystem::boardUnitOntoShip(*state, gameData, passA2Idx, shipAIdx);
    assert(bA2);

    // Passenger B1 (Dragoon) loaded onto Ship B
    Colonize::UnitData passB1{};
    passB1.x = 10; passB1.y = 10;
    passB1.type = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
    passB1.owner = 0;
    passB1.transportChain.prevUnitIdx = -1;
    passB1.transportChain.nextUnitIdx = -1;
    int passB1Idx = state->addUnit(passB1);
    bool bB1 = Viceroy::MovementSystem::boardUnitOntoShip(*state, gameData, passB1Idx, shipBIdx);
    assert(bB1);

    // Verify initial separation of cargo
    auto cargoA = Viceroy::MovementSystem::getContainedUnits(*state, gameData, shipAIdx);
    assert(cargoA.size() == 2);
    assert(Viceroy::MovementSystem::getCarrierUnitIndex(*state, gameData, passA1Idx) == shipAIdx);
    assert(Viceroy::MovementSystem::getCarrierUnitIndex(*state, gameData, passA2Idx) == shipAIdx);

    auto cargoB = Viceroy::MovementSystem::getContainedUnits(*state, gameData, shipBIdx);
    assert(cargoB.size() == 1);
    assert(cargoB[0] == passB1Idx);
    assert(Viceroy::MovementSystem::getCarrierUnitIndex(*state, gameData, passB1Idx) == shipBIdx);

    // Reset move points so ships can move
    state->getUnit(shipAIdx)->moves = 0;
    state->getUnit(shipBIdx)->moves = 0;
    state->getUnit(passA1Idx)->moves = 0;
    state->getUnit(passA2Idx)->moves = 0;
    state->getUnit(passB1Idx)->moves = 0;

    // Move Ship A from (10, 10) to (11, 10)
    auto resA = Viceroy::MovementSystem::executeMove(*state, gameData, shipAIdx, 11, 10);
    assert(resA.status == Viceroy::MoveResultStatus::Success);
    assert(state->getUnit(shipAIdx)->x == 11 && state->getUnit(shipAIdx)->y == 10);

    // Verify Ship A's passengers moved with Ship A to (11, 10)
    assert(state->getUnit(passA1Idx)->x == 11 && state->getUnit(passA1Idx)->y == 10);
    assert(state->getUnit(passA2Idx)->x == 11 && state->getUnit(passA2Idx)->y == 10);
    assert(state->getUnit(passA1Idx)->moves == 0); // Preserved moves
    assert(state->getUnit(passA2Idx)->moves == 0); // Preserved moves

    // Verify Ship B and its passenger B1 REMAIN at (10, 10)
    assert(state->getUnit(shipBIdx)->x == 10 && state->getUnit(shipBIdx)->y == 10);
    assert(state->getUnit(passB1Idx)->x == 10 && state->getUnit(passB1Idx)->y == 10);
    assert(state->getUnit(passB1Idx)->moves == 0);

    // Move Ship B from (10, 10) to (9, 10)
    auto resB = Viceroy::MovementSystem::executeMove(*state, gameData, shipBIdx, 9, 10);
    assert(resB.status == Viceroy::MoveResultStatus::Success);
    assert(state->getUnit(shipBIdx)->x == 9 && state->getUnit(shipBIdx)->y == 10);

    // Verify Passenger B1 moved with Ship B to (9, 10)
    assert(state->getUnit(passB1Idx)->x == 9 && state->getUnit(passB1Idx)->y == 10);
    assert(state->getUnit(passB1Idx)->moves == 0);

    // Ship A and its passengers remain at (11, 10)
    assert(state->getUnit(shipAIdx)->x == 11 && state->getUnit(shipAIdx)->y == 10);
    assert(state->getUnit(passA1Idx)->x == 11 && state->getUnit(passA1Idx)->y == 10);
    assert(state->getUnit(passA2Idx)->x == 11 && state->getUnit(passA2Idx)->y == 10);

    // 2. Test Ground Truth Savegame COLONY01.SAV movement with passengers
    auto saveRes = Viceroy::loadSaveGameFromFile(ViceroyTest::getSaveFixturePath("COLONY01.SAV"));
    assert(saveRes.status == Viceroy::LoadSaveGameStatus::Success);
    assert(saveRes.gameState != nullptr);
    auto& saveState = *saveRes.gameState;

    // In COLONY01.SAV: Unit 0 is Caravel at (36, 14), with Pioneer (1) and Soldier (2)
    const auto* u0 = saveState.getUnit(0);
    assert(u0 && u0->type == static_cast<uint8_t>(Colonize::UnitType::Caravel));
    assert(u0->x == 36 && u0->y == 14);

    auto saveContained = Viceroy::MovementSystem::getContainedUnits(saveState, gameData, 0);
    assert(saveContained.size() == 2);

    // Move Caravel 0 to (37, 14)
    auto moveRes = Viceroy::MovementSystem::executeMove(saveState, gameData, 0, 37, 14);
    assert(moveRes.status == Viceroy::MoveResultStatus::Success);
    assert(saveState.getUnit(0)->x == 37 && saveState.getUnit(0)->y == 14);

    // Verify both passengers were moved along with the Caravel!
    assert(saveState.getUnit(1)->x == 37 && saveState.getUnit(1)->y == 14);
    assert(saveState.getUnit(2)->x == 37 && saveState.getUnit(2)->y == 14);
    assert(saveState.getUnit(1)->moves == 0);
    assert(saveState.getUnit(2)->moves == 0);
}

TEST(test_boat_passenger_activation_orders_and_transfer) {
    const auto gameData = loadTestGameData();
    Viceroy::GameState state;
    state.setGameData(&gameData);
    for (int p = 0; p < Colonize::NUM_NATIONS; ++p) {
        state.setPlayerControl(p, Colonize::PlayerControl::AI);
    }
    state.setPlayerControl(2, Colonize::PlayerControl::Human); // Spain

    // Setup water tiles at (10, 10) and (11, 10)
    auto tOcean = state.getTile(0, 10, 10);
    tOcean.full = Colonize::TerrainFeature::Sea | 0x01;
    state.setTile(0, 10, 10, tOcean);
    auto tOcean2 = state.getTile(0, 11, 10);
    tOcean2.full = Colonize::TerrainFeature::Sea | 0x01;
    state.setTile(0, 11, 10, tOcean2);

    // Ship 1: Spanish Caravel at (10, 10)
    Colonize::UnitData ship1{};
    ship1.transportChain.prevUnitIdx = -1;
    ship1.transportChain.nextUnitIdx = -1;
    ship1.owner = 2;
    ship1.type = 13; // Caravel
    ship1.x = 10; ship1.y = 10;
    int ship1Idx = state.addUnit(ship1);

    // Ship 2: Spanish Caravel at (11, 10) (adjacent)
    Colonize::UnitData ship2{};
    ship2.transportChain.prevUnitIdx = -1;
    ship2.transportChain.nextUnitIdx = -1;
    ship2.owner = 2;
    ship2.type = 13; // Caravel
    ship2.x = 11; ship2.y = 10;
    int ship2Idx = state.addUnit(ship2);

    // Soldier aboard Ship 1
    Colonize::UnitData soldier{};
    soldier.transportChain.prevUnitIdx = -1;
    soldier.transportChain.nextUnitIdx = -1;
    soldier.owner = 2;
    soldier.type = 1; // Soldier
    soldier.x = 10; soldier.y = 10;
    int soldierIdx = state.addUnit(soldier);
    bool boarded = Viceroy::MovementSystem::boardUnitOntoShip(state, gameData, soldierIdx, ship1Idx);
    assert(boarded);
    assert(state.getUnit(soldierIdx)->order == Viceroy::UnitActionSystem::kOrderSentry);

    // 1. Sentry passenger is not movable
    assert(Viceroy::UnitActionSystem::isUnitMovable(state, soldierIdx) == false);

    // 2. Clearing order makes passenger movable during turn
    state.getUnit(soldierIdx)->order = Viceroy::UnitActionSystem::kOrderNone;
    assert(Viceroy::UnitActionSystem::isUnitMovable(state, soldierIdx) == true);
    state.setActiveUnitIndex(-1);
    int nextMovable = Viceroy::UnitActionSystem::focusNextMovableUnit(state);
    assert(nextMovable == ship1Idx || nextMovable == ship2Idx || nextMovable == soldierIdx);

    // 3. Only sentry order can be given to unit on boat at sea
    state.setActiveUnitIndex(soldierIdx);
    assert(Viceroy::UnitActionSystem::setUnitOrder(state, soldierIdx, Viceroy::UnitActionSystem::kOrderFortify) == false);
    assert(Viceroy::UnitActionSystem::setUnitOrder(state, soldierIdx, Viceroy::UnitActionSystem::kOrderBuildRoad) == false);
    assert(Viceroy::UnitActionSystem::setUnitOrder(state, soldierIdx, Viceroy::UnitActionSystem::kOrderClearPlow) == false);
    assert(Viceroy::UnitActionSystem::setUnitOrder(state, soldierIdx, Viceroy::UnitActionSystem::kOrderSentry) == true);
    assert(state.getUnit(soldierIdx)->order == Viceroy::UnitActionSystem::kOrderSentry);

    // 4. Passenger without orders automatically switches to sentry upon turn advance
    state.getUnit(soldierIdx)->order = Viceroy::UnitActionSystem::kOrderNone;
    Viceroy::UnitActionSystem::advanceTurnUnits(state, gameData);
    assert(state.getUnit(soldierIdx)->order == Viceroy::UnitActionSystem::kOrderSentry);

    // 5. Transfer passenger between adjacent boats (Ship 1 at 10,10 to Ship 2 at 11,10)
    state.getUnit(soldierIdx)->order = Viceroy::UnitActionSystem::kOrderNone;
    state.getUnit(soldierIdx)->moves = 0;
    assert(Viceroy::MovementSystem::canBoardTransport(state, gameData, *state.getUnit(soldierIdx), 11, 10));

    auto transferRes = Viceroy::MovementSystem::executeMove(state, gameData, soldierIdx, 11, 10);
    assert(transferRes.status == Viceroy::MoveResultStatus::Boarded);
    assert(state.getUnit(soldierIdx)->x == 11 && state.getUnit(soldierIdx)->y == 10);
    assert(Viceroy::MovementSystem::getCarrierUnitIndex(state, gameData, soldierIdx) == ship2Idx);
    assert(state.getUnit(ship1Idx)->holdsOccupied == 0);
    assert(Viceroy::MovementSystem::getTotalUsedHolds(state, gameData, ship1Idx) == 0);
    assert(state.getUnit(ship2Idx)->holdsOccupied == 0);
    assert(Viceroy::MovementSystem::getTotalUsedHolds(state, gameData, ship2Idx) == 1);

    // 6. When a boat gets into a colony, all sentry units it holds lose orders automatically
    Colonize::ColonyData colony{};
    colony.x = 11; colony.y = 11;
    colony.nation = 2;
    state.addColony(colony);

    // Ship 2 at (11, 10) moves south into colony at (11, 11)
    state.getUnit(soldierIdx)->order = Viceroy::UnitActionSystem::kOrderSentry;
    state.getUnit(ship2Idx)->moves = 0;
    auto colonyMoveRes = Viceroy::MovementSystem::executeMove(state, gameData, ship2Idx, 11, 11);
    assert(colonyMoveRes.status == Viceroy::MoveResultStatus::Success);
    assert(state.getUnit(ship2Idx)->x == 11 && state.getUnit(ship2Idx)->y == 11);
    assert(state.getUnit(soldierIdx)->x == 11 && state.getUnit(soldierIdx)->y == 11);
    // Passenger held automatically lost sentry order!
    assert(state.getUnit(soldierIdx)->order == Viceroy::UnitActionSystem::kOrderNone);
    assert(Viceroy::UnitActionSystem::isUnitMovable(state, soldierIdx) == true);
}

TEST(test_fortified_defense_bonus_and_nation_dark_colors) {
    const auto gameData = loadTestGameData();
    auto state = Viceroy::GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Test");
    state->setGameData(&gameData);
    state->getUnits().clear();

    // Verify defense bonus helper
    assert(Viceroy::UnitActionSystem::getFortificationDefenseBonus(Viceroy::UnitActionSystem::kOrderNone) == 0.0f);
    assert(Viceroy::UnitActionSystem::getFortificationDefenseBonus(Viceroy::UnitActionSystem::kOrderSentry) == 0.0f);
    assert(Viceroy::UnitActionSystem::getFortificationDefenseBonus(Viceroy::UnitActionSystem::kOrderFortify) == 0.0f);
    assert(Viceroy::UnitActionSystem::getFortificationDefenseBonus(Viceroy::UnitActionSystem::kOrderFortified) == 0.5f);

    // Verify all 4 European nations (England=0, France=1, Spain=2, Netherlands=3)
    for (uint8_t nation = 0; nation < 4; ++nation) {
        Colonize::UnitData unit{};
        unit.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
        unit.owner = nation;
        unit.order = Viceroy::UnitActionSystem::kOrderFortify; // Preparing to fortify

        // While fortifying (order 5), order shortcut is 'F', bonus is 0.0, text color is Black
        assert(Viceroy::EntityRenderer::getUnitOrderShortcut(unit.order, &gameData) == 'F');
        assert(Viceroy::UnitActionSystem::getFortificationDefenseBonus(unit.order) == 0.0f);
        SDL_Color colorFortifying = Viceroy::EntityRenderer::getUnitOrderTextColor(unit, nullptr, &gameData);
        assert(colorFortifying.r == 0 && colorFortifying.g == 0 && colorFortifying.b == 0);

        // Advance to fortified (order 6)
        unit.order = Viceroy::UnitActionSystem::kOrderFortified;
        assert(Viceroy::EntityRenderer::getUnitOrderShortcut(unit.order, &gameData) == 'F');
        assert(Viceroy::UnitActionSystem::getFortificationDefenseBonus(unit.order) == 0.5f);
        SDL_Color colorFortified = Viceroy::EntityRenderer::getUnitOrderTextColor(unit, nullptr, &gameData);

        // Verify matches nation dark tone
        SDL_Color expectedDark = Viceroy::EntityRenderer::getUnitNationDarkColor(unit, nullptr, &gameData);
        assert(colorFortified.r == expectedDark.r && colorFortified.g == expectedDark.g && colorFortified.b == expectedDark.b);
        assert(!(colorFortified.r == 0 && colorFortified.g == 0 && colorFortified.b == 0)); // Not black

        if (nation == 0) { // England -> Dark Red
            assert(colorFortified.r == 168 && colorFortified.g == 0 && colorFortified.b == 0);
        } else if (nation == 1) { // France -> Dark Blue
            assert(colorFortified.r == 0 && colorFortified.g == 0 && colorFortified.b == 168);
        } else if (nation == 2) { // Spain -> Dark Yellow/Brown
            assert(colorFortified.r == 168 && colorFortified.g == 84 && colorFortified.b == 0);
        } else if (nation == 3) { // Netherlands -> Dark Orange/Brown
            assert(colorFortified.r == 168 && colorFortified.g == 72 && colorFortified.b == 0);
        }

        // Verify Sentry (order 1) also uses the nation dark tone (MS-DOS VICEROY.EXE 0x03d96)
        unit.order = Viceroy::UnitActionSystem::kOrderSentry;
        assert(Viceroy::EntityRenderer::getUnitOrderShortcut(unit.order, &gameData) == 'S');
        SDL_Color colorSentry = Viceroy::EntityRenderer::getUnitOrderTextColor(unit, nullptr, &gameData);
        assert(colorSentry.r == expectedDark.r && colorSentry.g == expectedDark.g && colorSentry.b == expectedDark.b);
        assert(!(colorSentry.r == 0 && colorSentry.g == 0 && colorSentry.b == 0));
    }

    // Verify turn advancement transitions unit from Order 5 to Order 6 and updates bonus and badge color
    Colonize::UnitData testUnit{};
    testUnit.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    testUnit.owner = 1; // France
    testUnit.order = Viceroy::UnitActionSystem::kOrderFortify;
    state->getUnits().push_back(testUnit);

    assert(state->getUnits()[0].order == Viceroy::UnitActionSystem::kOrderFortify);
    assert(Viceroy::UnitActionSystem::getFortificationDefenseBonus(state->getUnits()[0].order) == 0.0f);
    SDL_Color c1 = Viceroy::EntityRenderer::getUnitOrderTextColor(state->getUnits()[0], nullptr, &gameData);
    assert(c1.r == 0 && c1.g == 0 && c1.b == 0);

    Viceroy::UnitActionSystem::advanceTurnUnits(*state, gameData);

    assert(state->getUnits()[0].order == Viceroy::UnitActionSystem::kOrderFortified);
    assert(Viceroy::UnitActionSystem::getFortificationDefenseBonus(state->getUnits()[0].order) == 0.5f);
    SDL_Color c2 = Viceroy::EntityRenderer::getUnitOrderTextColor(state->getUnits()[0], nullptr, &gameData);
    assert(c2.r == 0 && c2.g == 0 && c2.b == 168); // French dark blue
}

void test_landfall_mechanics_and_river_flag_runner() {
    gTestsRun++;
    Colonize::GameData gameData = loadTestGameData();

    auto state = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Discoverer,
        Colonize::Nation::Spanish,
        "Columbus"
    );
    state->setGameData(&gameData);
    state->getUnits().clear();

    const uint8_t spanishOwner = static_cast<uint8_t>(Colonize::Nation::Spanish);

    // Setup map:
    // (10, 10) = Water (Ocean)
    // (10, 11) = Coastal land tile (Grassland) with a shore
    // (10, 12) = Inland land tile (Grassland) surrounded by land
    // (11, 11) = Coastal land tile with River
    Colonize::MapTile oceanTile{};
    oceanTile.full = Colonize::TerrainFeature::Sea | 1; // Ocean
    state->setTile(0, 10, 10, oceanTile);

    Colonize::MapTile coastTile{};
    coastTile.full = 4; // Grassland, no sea, no river
    state->setTile(0, 10, 11, coastTile);

    Colonize::MapTile inlandTile{};
    inlandTile.full = 4; // Grassland
    state->setTile(0, 10, 12, inlandTile);
    // Ensure all 8 neighbors of (10, 12) are land
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            Colonize::MapTile t{};
            t.full = 4;
            state->setTile(0, 10 + dx, 12 + dy, t);
        }
    }

    Colonize::MapTile riverCoastTile{};
    riverCoastTile.full = 4 | 0x40; // Grassland with River
    state->setTile(0, 11, 11, riverCoastTile);

    // 1. Verify hasShore and canMakeLandfallAt
    assert(Viceroy::MovementSystem::hasShore(*state, 10, 11) == true);
    assert(Viceroy::MovementSystem::hasShore(*state, 10, 10) == false); // Water tile is not shore
    assert(Viceroy::MovementSystem::hasShore(*state, 10, 12) == false); // Inland land is not shore

    assert(Viceroy::MovementSystem::canMakeLandfallAt(*state, 10, 11, spanishOwner) == true);
    assert(Viceroy::MovementSystem::canMakeLandfallAt(*state, 10, 10, spanishOwner) == false);
    assert(Viceroy::MovementSystem::canMakeLandfallAt(*state, 10, 12, spanishOwner) == false);

    // Exception 1: Indian settlement on coastal tile -> cannot make landfall
    Colonize::TribeData tribeSettlement{};
    tribeSettlement.x = 10;
    tribeSettlement.y = 11;
    state->getTribes().push_back(tribeSettlement);
    assert(Viceroy::MovementSystem::canMakeLandfallAt(*state, 10, 11, spanishOwner) == false);
    state->getTribes().clear();
    assert(Viceroy::MovementSystem::canMakeLandfallAt(*state, 10, 11, spanishOwner) == true);

    // Exception 2: Foreign colony on coastal tile -> cannot make landfall
    Colonize::ColonyData foreignColony{};
    foreignColony.x = 10;
    foreignColony.y = 11;
    foreignColony.nation = static_cast<uint8_t>(Colonize::Nation::English);
    state->getColonies().push_back(foreignColony);
    assert(Viceroy::MovementSystem::canMakeLandfallAt(*state, 10, 11, spanishOwner) == false);
    state->getColonies().clear();
    assert(Viceroy::MovementSystem::canMakeLandfallAt(*state, 10, 11, spanishOwner) == true);

    // 2. Verify river detection and river navigation flag
    assert(Viceroy::MovementSystem::hasRiverAt(*state, 11, 11) == true);
    assert(Viceroy::MovementSystem::hasRiverAt(*state, 10, 11) == false);
    assert(state->isRiverNavigationAllowed() == false);

    Colonize::UnitData ship{};
    ship.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    ship.owner = spanishOwner;
    ship.x = 10;
    ship.y = 10;
    ship.moves = 0;
    ship.order = Viceroy::UnitActionSystem::kOrderNone;
    ship.transportChain.prevUnitIdx = -1;
    ship.transportChain.nextUnitIdx = -1;

    // By default without river navigation, naval unit cannot traverse river land tile
    assert(Viceroy::MovementSystem::canTraverse(*state, gameData, ship, 11, 11) == false);

    // Enabling river navigation allows naval unit to traverse river land tile
    state->setRiverNavigationAllowed(true);
    assert(state->isRiverNavigationAllowed() == true);
    assert(Viceroy::MovementSystem::canTraverse(*state, gameData, ship, 11, 11) == true);
    state->setRiverNavigationAllowed(false);
    assert(Viceroy::MovementSystem::canTraverse(*state, gameData, ship, 11, 11) == false);

    // 3. Test findPathToAdjacentWater
    // (10, 10) is ocean. Set (9, 10) and (8, 10) as ocean so ship at (8, 10) can pathfind to water adjacent to (10, 11)
    state->setTile(0, 9, 10, oceanTile);
    state->setTile(0, 8, 10, oceanTile);
    Colonize::UnitData farShip = ship;
    farShip.x = 8;
    farShip.y = 10;
    auto path = Viceroy::MovementSystem::findPathToAdjacentWater(*state, gameData, farShip, 10, 11);
    assert(!path.empty());
    const auto dest = path.back();
    assert(std::abs(dest.x - 10) <= 1 && std::abs(dest.y - 11) <= 1);
    assert(Viceroy::MovementSystem::isWaterTile(*state, dest.x, dest.y));

    // 4. Test Landfall unit boarding and activation
    // The ship has spent its movement arriving at the shore
    ship.moves = static_cast<uint8_t>(Viceroy::MovementSystem::getMaxSubPoints(gameData, ship.type));
    int shipIdx = state->addUnit(ship);

    Colonize::UnitData colA{};
    colA.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    colA.owner = spanishOwner;
    colA.x = 10;
    colA.y = 10;
    colA.moves = 0;
    colA.order = Viceroy::UnitActionSystem::kOrderSentry;
    colA.transportChain.prevUnitIdx = -1;
    colA.transportChain.nextUnitIdx = -1;
    int colAIdx = state->addUnit(colA);

    Colonize::UnitData colB{};
    colB.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    colB.owner = spanishOwner;
    colB.x = 10;
    colB.y = 10;
    colB.moves = 0;
    colB.order = Viceroy::UnitActionSystem::kOrderSentry;
    colB.transportChain.prevUnitIdx = -1;
    colB.transportChain.nextUnitIdx = -1;
    int colBIdx = state->addUnit(colB);

    bool boardedA = Viceroy::MovementSystem::boardUnitOntoShip(*state, gameData, colAIdx, shipIdx);
    bool boardedB = Viceroy::MovementSystem::boardUnitOntoShip(*state, gameData, colBIdx, shipIdx);
    assert(boardedA && boardedB);

    auto contained = Viceroy::MovementSystem::getContainedUnits(*state, gameData, shipIdx);
    assert(contained.size() == 2);
    assert(state->getUnit(colAIdx)->order == Viceroy::UnitActionSystem::kOrderSentry);
    assert(state->getUnit(colBIdx)->order == Viceroy::UnitActionSystem::kOrderSentry);

    // In sentry mode, passenger units are NOT considered movable
    assert(Viceroy::UnitActionSystem::isUnitMovable(*state, colAIdx) == false);
    assert(Viceroy::UnitActionSystem::isUnitMovable(*state, colBIdx) == false);

    // Simulate "Make Landfall" option:
    // 1. Clear sentry order on all units aboard
    for (int cargoIdx : contained) {
        if (auto* u = state->getUnit(cargoIdx)) {
            u->order = Viceroy::UnitActionSystem::kOrderNone;
        }
    }
    // 2. First unit becomes active
    const int firstUnit = contained.front();
    const int secondUnit = contained.back();
    state->setActiveUnitIndex(firstUnit);

    assert(state->getActiveUnitIndex() == firstUnit);
    assert(Viceroy::UnitActionSystem::isUnitMovable(*state, firstUnit) == true);
    assert(Viceroy::UnitActionSystem::isUnitMovable(*state, secondUnit) == true);

    // First unit disembarks onto land tile (10, 11)
    auto moveRes = Viceroy::MovementSystem::executeMove(*state, gameData, firstUnit, 10, 11);
    assert(moveRes.status == Viceroy::MoveResultStatus::Disembarked);
    assert(state->getUnit(firstUnit)->x == 10 && state->getUnit(firstUnit)->y == 11);
    assert(Viceroy::MovementSystem::getContainedUnits(*state, gameData, shipIdx).size() == 1);

    // After first unit finishes its turn (consumed all MP upon disembarking), focusNextMovableUnit focuses second unit
    int nextUnit = Viceroy::UnitActionSystem::focusNextMovableUnit(*state);
    assert(nextUnit == secondUnit);
    assert(state->getActiveUnitIndex() == secondUnit);

    // Second unit can now disembark onto land tile (10, 11) as well
    auto moveResB = Viceroy::MovementSystem::executeMove(*state, gameData, secondUnit, 10, 11);
    assert(moveResB.status == Viceroy::MoveResultStatus::Disembarked);
    assert(state->getUnit(secondUnit)->x == 10 && state->getUnit(secondUnit)->y == 11);
    assert(Viceroy::MovementSystem::getContainedUnits(*state, gameData, shipIdx).empty());

    // Verify promptLandfallDialog creates dialog with exploration advisor portrait ("MSS3.SS")
    Viceroy::DialogManager dialogManager;
    dialogManager.loadFromTextFile(gameData.getGameText());
    Viceroy::GameScreen gameScreen(std::move(state));
    gameScreen.setGameData(std::make_shared<Colonize::GameData>(gameData));
    gameScreen.setDialogManager(&dialogManager);
    gameScreen.promptLandfallDialog(shipIdx, 10, 11);
    assert(gameScreen.getActiveDialog() != nullptr);
    assert(gameScreen.getActiveDialog()->getPortraitAsset() == "MSS3.SS");
    assert(gameScreen.getActiveDialog()->getName() == "LANDFALL");
    assert(gameScreen.getActiveDialog()->getOptions().size() == 2);
    assert(gameScreen.getActiveDialog()->getSelectedIndex() == 0);

    gTestsPassed++;
}

TEST(test_indian_village_movement_entry) {
    Viceroy::GameState state;
    Colonize::GameData gameData;

    Colonize::TribeData village{};
    village.x = 20;
    village.y = 20;
    village.nation = 3; // Iroquois
    state.getTribes().push_back(village);

    // Scout at (19, 20) moves onto village at (20, 20)
    Colonize::UnitData scout{};
    scout.type = static_cast<uint8_t>(Colonize::UnitType::Scout);
    scout.owner = 0; // English
    scout.x = 19;
    scout.y = 20;
    scout.moves = 0;
    state.addUnit(scout);

    auto res = Viceroy::MovementSystem::executeMove(state, gameData, 0, 20, 20);
    assert(res.status == Viceroy::MoveResultStatus::EnteredIndianVillage);
    assert(res.villageIndex == 0);
    assert(res.toX == 20 && res.toY == 20);
    assert(state.getUnits()[0].x == 19 && state.getUnits()[0].y == 20);
}

TEST(test_skip_active_unit_vs_wait) {
    const auto gameData = loadTestGameData();
    auto state = Viceroy::GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Test");
    state->setGameData(&gameData);
    state->getUnits().clear();

    // Grant English Ferdinand Magellan (+1 ship MP => Caravel 5 MP = 15 sub-points)
    state->setFoundingFatherOwner(Colonize::FoundingFatherId::FerdinandMagellan, 0);

    Colonize::UnitData u0{};
    u0.x = 5; u0.y = 5;
    u0.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    u0.owner = 0;
    u0.moves = 0;
    u0.transportChain.prevUnitIdx = -1;
    u0.transportChain.nextUnitIdx = -1;
    int idx0 = state->addUnit(u0);

    Colonize::UnitData u1{};
    u1.x = 10; u1.y = 10;
    u1.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    u1.owner = 0;
    u1.moves = 0;
    u1.transportChain.prevUnitIdx = -1;
    u1.transportChain.nextUnitIdx = -1;
    int idx1 = state->addUnit(u1);

    Colonize::UnitData u2{};
    u2.x = 6; u2.y = 6;
    u2.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
    u2.owner = 0;
    u2.moves = 0;
    u2.transportChain.prevUnitIdx = -1;
    u2.transportChain.nextUnitIdx = -1;
    int idx2 = state->addUnit(u2);

    state->setActiveUnitIndex(idx0);

    // 1. Wait ('W') on u0 cycles to u1 WITHOUT exhausting u0 moves
    assert(Viceroy::UnitActionSystem::waitActiveUnit(*state) == true);
    assert(state->getActiveUnitIndex() == idx1);
    assert(state->getUnit(idx0)->moves == 0);
    assert(Viceroy::UnitActionSystem::isUnitMovable(*state, idx0) == true);

    // 2. Skip ('Space') on Caravel u1 exhausts all 15 sub-points (including Magellan bonus),
    //    keeps kOrderNone, and focuses u2
    int next = Viceroy::UnitActionSystem::skipActiveUnit(*state);
    assert(next == idx2);
    assert(state->getActiveUnitIndex() == idx2);
    assert(state->getUnit(idx1)->order == Viceroy::UnitActionSystem::kOrderNone);
    assert(state->getUnit(idx1)->moves == 15);
    assert(Viceroy::UnitActionSystem::isUnitMovable(*state, idx1) == false);

    // 3. Skip ('Space') on Pioneer u2 exhausts all 3 sub-points and loops back to waited u0
    next = Viceroy::UnitActionSystem::skipActiveUnit(*state);
    assert(next == idx0);
    assert(state->getActiveUnitIndex() == idx0);
    assert(state->getUnit(idx2)->order == Viceroy::UnitActionSystem::kOrderNone);
    assert(state->getUnit(idx2)->moves == 3);
    assert(Viceroy::UnitActionSystem::isUnitMovable(*state, idx2) == false);

    // 4. Skip ('Space') on last movable u0 exhausts u0 moves and returns -1 (no movable units left)
    next = Viceroy::UnitActionSystem::skipActiveUnit(*state);
    assert(next == -1);
    assert(state->getActiveUnitIndex() == -1);
    assert(state->getUnit(idx0)->order == Viceroy::UnitActionSystem::kOrderNone);
    assert(state->getUnit(idx0)->moves == 3);
    assert(Viceroy::UnitActionSystem::isUnitMovable(*state, idx0) == false);

    // 5. Advance turn resets moves to 0 so all skipped units are movable again
    Viceroy::UnitActionSystem::advanceTurnUnits(*state, gameData);
    assert(state->getUnit(idx0)->moves == 0 && Viceroy::UnitActionSystem::isUnitMovable(*state, idx0));
    assert(state->getUnit(idx1)->moves == 0 && Viceroy::UnitActionSystem::isUnitMovable(*state, idx1));
    assert(state->getUnit(idx2)->moves == 0 && Viceroy::UnitActionSystem::isUnitMovable(*state, idx2));
}


TEST(test_camera_controller_dynamic_map_bounds) {
    Viceroy::MapCameraController cam;
    cam.setSelectedTile(100, 120, 120, 150);
    assert(cam.getSelectedTileX() == 100);
    assert(cam.getSelectedTileY() == 120);
}

TEST(test_gamescreen_turn_start_goto_animates_tile_by_tile) {
    const auto gameData = loadTestGameData();
    auto state = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Discoverer, Colonize::Nation::Spanish, "Columbus");
    state->setGameData(&gameData);
    state->getUnits().clear();
    state->getColonies().clear();

    // Disable AI nations and milestone woodcuts so turn advance is clean and deterministic
    for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
        if (n != static_cast<int>(Colonize::Nation::Spanish)) {
            state->setPlayerControl(n, Colonize::PlayerControl::Withdrawn);
        }
    }
    auto& hdr = state->getHeader();
    hdr.events.discoveryOfTheNewWorld = 1;
    hdr.events.discoveryOfThePacificOcean = 1;
    hdr.events.meetingTheNatives = 1;
    hdr.events.meetingFellowEuropeans = 1;
    hdr.events.buildingAColony = 1;
    state->getPlayer(static_cast<int>(Colonize::Nation::Spanish)).discoveryFlags |=
        Colonize::kPlayerFlagLandfall;

    for (int x = 18; x <= 28; ++x) {
        state->setTile(0, x, 19, makeTile(0x02));
        state->setTile(1, x, 19, makeTile(0));
        state->setTile(0, x, 20, makeTile(Colonize::TerrainFeature::Sea | 0x01));
        state->setTile(1, x, 20, makeTile(0));
        state->setTile(0, x, 21, makeTile(0x02));
        state->setTile(1, x, 21, makeTile(0));
    }

    Colonize::UnitData caravel{};
    caravel.owner = static_cast<uint8_t>(Colonize::Nation::Spanish);
    caravel.type = static_cast<uint8_t>(Colonize::UnitType::Caravel); // 4 MP = 12 subpoints
    caravel.x = 20;
    caravel.y = 20;
    caravel.moves = 12; // Already exhausted this turn
    caravel.order = Viceroy::UnitActionSystem::kOrderGoTo;
    caravel.setGotoTarget(26, 20); // 6 tiles east
    const int caravelIdx = state->addUnit(caravel);

    Viceroy::GameScreen gameScreen(std::move(state));
    gameScreen.setGameData(std::make_shared<Colonize::GameData>(gameData));
    gameScreen.onEnter();

    // 1. End turn: Caravel must NOT jump straight to (24, 20); it starts animating from (20, 20)
    gameScreen.endTurn();
    auto* gs = gameScreen.getGameState();
    assert(gs->getTurn() == 1);
    assert(gs->getUnit(caravelIdx)->x == 20 && gs->getUnit(caravelIdx)->y == 20);
    assert(gameScreen.isUnitMoveAnimating());
    assert(gs->getActiveUnitIndex() == caravelIdx);

    // 2. Step through 4 tiles one by one (0.500s slide + 0.200s pause each)
    for (int expectedX = 21; expectedX <= 24; ++expectedX) {
        assert(gs->getUnit(caravelIdx)->x == expectedX - 1);
        gameScreen.update(0.51f);
        assert(gs->getUnit(caravelIdx)->x == expectedX);
        assert(gs->getUnit(caravelIdx)->y == 20);
        gameScreen.update(0.21f);
    }

    // After 4 moves, Caravel still has GoTo toward (26, 20), moves exhausted, awaits end of turn
    assert(!gameScreen.isUnitMoveAnimating());
    assert(gs->getUnit(caravelIdx)->x == 24 && gs->getUnit(caravelIdx)->y == 20);
    assert(gs->getUnit(caravelIdx)->order == Viceroy::UnitActionSystem::kOrderGoTo);
    assert(gs->getUnit(caravelIdx)->moves == 12);
    assert(gameScreen.isAwaitingEndOfTurn());

    // 3. End turn again: Caravel animates remaining 2 tiles one by one and arrives active with 2 MP left
    gameScreen.endTurn();
    assert(gs->getTurn() == 2);
    assert(gs->getUnit(caravelIdx)->x == 24 && gs->getUnit(caravelIdx)->y == 20);
    assert(gameScreen.isUnitMoveAnimating());

    gameScreen.update(0.51f);
    assert(gs->getUnit(caravelIdx)->x == 25);
    gameScreen.update(0.21f);
    assert(gameScreen.isUnitMoveAnimating());

    gameScreen.update(0.51f);
    assert(gs->getUnit(caravelIdx)->x == 26);
    gameScreen.update(0.21f);

    assert(!gameScreen.isUnitMoveAnimating());
    assert(gs->getUnit(caravelIdx)->order == Viceroy::UnitActionSystem::kOrderNone);
    assert(gs->getUnit(caravelIdx)->getGotoX() == 0 && gs->getUnit(caravelIdx)->getGotoY() == 0);
    assert(gs->getUnit(caravelIdx)->moves == 6);
    assert(gs->getActiveUnitIndex() == caravelIdx);
    assert(!gameScreen.isAwaitingEndOfTurn());
}

TEST(test_gamescreen_sequential_goto_and_traderoute_animations) {
    const auto gameData = loadTestGameData();
    auto state = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Discoverer, Colonize::Nation::Spanish, "Columbus");
    state->setGameData(&gameData);
    state->getUnits().clear();
    state->getColonies().clear();

    for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
        if (n != static_cast<int>(Colonize::Nation::Spanish)) {
            state->setPlayerControl(n, Colonize::PlayerControl::Withdrawn);
        }
    }
    auto& hdr = state->getHeader();
    hdr.events.discoveryOfTheNewWorld = 1;
    hdr.events.discoveryOfThePacificOcean = 1;
    hdr.events.meetingTheNatives = 1;
    hdr.events.meetingFellowEuropeans = 1;
    hdr.events.buildingAColony = 1;
    state->getPlayer(static_cast<int>(Colonize::Nation::Spanish)).discoveryFlags |=
        Colonize::kPlayerFlagLandfall;

    // 1-tile land corridor at y=10 (x=10..14) and 1-tile sea channel at y=20 (x=20..24)
    for (int x = 10; x <= 14; ++x) {
        state->setTile(0, x, 9, makeTile(Colonize::TerrainFeature::Sea | 0x01));
        state->setTile(1, x, 9, makeTile(0));
        state->setTile(0, x, 10, makeTile(0x02));
        state->setTile(1, x, 10, makeTile(0));
        state->setTile(0, x, 11, makeTile(Colonize::TerrainFeature::Sea | 0x01));
        state->setTile(1, x, 11, makeTile(0));
    }
    state->setTile(0, 10, 11, makeTile(0x02)); // Colonist tile
    for (int x = 20; x <= 24; ++x) {
        state->setTile(0, x, 19, makeTile(0x02));
        state->setTile(1, x, 19, makeTile(0));
        state->setTile(0, x, 20, makeTile(Colonize::TerrainFeature::Sea | 0x01));
        state->setTile(1, x, 20, makeTile(0));
        state->setTile(0, x, 21, makeTile(0x02));
        state->setTile(1, x, 21, makeTile(0));
    }

    auto makeColony = [](const char* name, uint8_t x, uint8_t y) {
        Colonize::ColonyData col{};
        std::strncpy(col.name, name, sizeof(col.name) - 1);
        col.x = x;
        col.y = y;
        col.nation = static_cast<uint8_t>(Colonize::Nation::Spanish);
        col.population = 1;
        col.stock[0] = 50;
        std::fill(std::begin(col.tiles), std::end(col.tiles), -1);
        return col;
    };
    state->addColony(makeColony("Isabella", 10, 10));
    state->addColony(makeColony("Santo Domingo", 12, 10));
    const int routeIdx = Viceroy::TradeRouteSystem::createTradeRoute(*state, "Island Road", 0, 0, 1);
    assert(routeIdx >= 0);

    // Unit 0: Caravel with GoTo (20,20) -> (22,20)
    Colonize::UnitData caravel{};
    caravel.owner = static_cast<uint8_t>(Colonize::Nation::Spanish);
    caravel.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    caravel.x = 20;
    caravel.y = 20;
    caravel.moves = 12;
    caravel.order = Viceroy::UnitActionSystem::kOrderGoTo;
    caravel.setGotoTarget(22, 20);
    const int caravelIdx = state->addUnit(caravel);

    // Unit 1: Wagon Train on Trade Route from Isabella (10,10) to Santo Domingo (12,10)
    Colonize::UnitData wagon{};
    wagon.owner = static_cast<uint8_t>(Colonize::Nation::Spanish);
    wagon.type = static_cast<uint8_t>(Colonize::UnitType::WagonTrain); // 2 MP = 6 subpoints
    wagon.x = 10;
    wagon.y = 10;
    wagon.moves = 6;
    const int wagonIdx = state->addUnit(wagon);
    assert(Viceroy::TradeRouteSystem::assignUnitToTradeRoute(*state, wagonIdx, routeIdx, 1));

    // Unit 2: Manual Colonist
    Colonize::UnitData colonist{};
    colonist.owner = static_cast<uint8_t>(Colonize::Nation::Spanish);
    colonist.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    colonist.x = 10;
    colonist.y = 11;
    colonist.moves = 3;
    const int colonistIdx = state->addUnit(colonist);

    Viceroy::GameScreen gameScreen(std::move(state));
    gameScreen.setGameData(std::make_shared<Colonize::GameData>(gameData));
    gameScreen.onEnter();

    gameScreen.endTurn();
    auto* gs = gameScreen.getGameState();

    // First unit animated is Caravel; Wagon hasn't jumped yet
    assert(gameScreen.isUnitMoveAnimating());
    assert(gs->getActiveUnitIndex() == caravelIdx);
    assert(gs->getUnit(wagonIdx)->x == 10);

    // Pump Caravel's 2 tiles
    gameScreen.update(0.51f);
    assert(gs->getUnit(caravelIdx)->x == 21);
    gameScreen.update(0.21f);
    gameScreen.update(0.51f);
    assert(gs->getUnit(caravelIdx)->x == 22);
    gameScreen.update(0.21f);

    // Caravel arrived; Wagon Train immediately starts animating tile-by-tile
    assert(gs->getUnit(caravelIdx)->order == Viceroy::UnitActionSystem::kOrderNone);
    assert(gameScreen.isUnitMoveAnimating());
    assert(gs->getActiveUnitIndex() == wagonIdx);
    assert(gs->getUnit(wagonIdx)->x == 10);

    // Pump Wagon Train's 2 tiles to Santo Domingo (12, 10)
    gameScreen.update(0.51f);
    assert(gs->getUnit(wagonIdx)->x == 11);
    gameScreen.update(0.21f);
    gameScreen.update(0.51f);
    assert(gs->getUnit(wagonIdx)->x == 12);
    gameScreen.update(0.21f);

    // Both automated units done; Wagon cycled back to stop 0 and exhausted moves; manual unit focused
    assert(!gameScreen.isUnitMoveAnimating());
    assert(gs->getUnit(wagonIdx)->order == Viceroy::UnitActionSystem::kOrderTradeRoute);
    assert(gs->getUnit(wagonIdx)->getTradeRouteStopIndex() == 0);
    assert(gs->getUnit(wagonIdx)->moves == 6);
    assert(gs->getActiveUnitIndex() == caravelIdx || gs->getActiveUnitIndex() == colonistIdx);
    assert(!gameScreen.isAwaitingEndOfTurn());
}

TEST(test_gamescreen_ai_faction_move_visibility_playback) {
    std::srand(12345);
    const auto gameData = loadTestGameData();
    auto state = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Discoverer, Colonize::Nation::Spanish, "Columbus");
    state->setGameData(&gameData);
    state->getUnits().clear();
    state->getColonies().clear();
    state->getTribes().clear();

    // Spanish (2) = Human, French (1) = AI, English (0) & Dutch (3) = Withdrawn
    state->setPlayerControl(0, Colonize::PlayerControl::Withdrawn);
    state->setPlayerControl(1, Colonize::PlayerControl::AI);
    state->setPlayerControl(2, Colonize::PlayerControl::Human);
    state->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);

    state->setShowIndianMovesEnabled(true);
    state->setShowForeignMovesEnabled(true);

    auto& hdr = state->getHeader();
    hdr.events.discoveryOfTheNewWorld = 1;
    hdr.events.discoveryOfThePacificOcean = 1;
    hdr.events.meetingTheNatives = 1;
    hdr.events.meetingFellowEuropeans = 1;
    hdr.events.buildingAColony = 1;
    state->getPlayer(static_cast<int>(Colonize::Nation::Spanish)).discoveryFlags |=
        Colonize::kPlayerFlagLandfall;

    // Land tile at (5, 5) for Isabella away from Arawak village/brave
    state->setTile(0, 5, 5, makeTile(0x02));
    state->setTile(1, 5, 5, makeTile(0));
    state->setTile(2, 5, 5, makeTile(1));

    // Land around observer (10, 10) and Arawak village (12, 10)
    for (int y = 8; y <= 13; ++y) {
        for (int x = 8; x <= 14; ++x) {
            state->setTile(0, x, y, makeTile(0x02));
            state->setTile(1, x, y, makeTile(0));
            state->setTile(2, x, y, makeTile(1));
        }
    }
    // Ocean around (14..18, 15..18) for Spanish Caravel + nearby French Caravel
    for (int y = 14; y <= 19; ++y) {
        for (int x = 14; x <= 19; ++x) {
            state->setTile(0, x, y, makeTile(Colonize::TerrainFeature::Sea | 0x01));
            state->setTile(1, x, y, makeTile(0));
        }
    }
    // Distant explored land around (34..38, 34..38) for distant French Scout (NO human unit nearby)
    for (int y = 34; y <= 38; ++y) {
        for (int x = 34; x <= 38; ++x) {
            state->setTile(0, x, y, makeTile(0x02));
            state->setTile(1, x, y, makeTile(0));
            state->setTile(2, x, y, makeTile(2));
            auto l3 = state->getTile(3, x, y);
            l3.full |= static_cast<uint8_t>(0x10 << 2); // Explored by Spain
            state->setTile(3, x, y, l3);
        }
    }

    Colonize::ColonyData col{};
    std::strncpy(col.name, "Isabella", sizeof(col.name) - 1);
    col.x = 5;
    col.y = 5;
    col.nation = static_cast<uint8_t>(Colonize::Nation::Spanish);
    col.population = 1;
    col.stock[0] = 50;
    std::fill(std::begin(col.tiles), std::end(col.tiles), -1);
    state->addColony(col);

    // Mark French and Spain as already met so no greeting prompt blocks playback
    state->getNation(1).euroRelation[2] |= Colonize::kEuroRelMet;
    state->getNation(2).euroRelation[1] |= Colonize::kEuroRelMet;

    // Arawak (4 + 2 = 6) village at (12, 10) and Brave at (11, 10) adjacent to Isabella (10, 10)
    Colonize::TribeData village{};
    village.nation = 4 + 2;
    village.x = 12;
    village.y = 10;
    village.population = 4;
    village.mission = -1;
    state->getTribes().push_back(village);
    if (auto* rel = state->getIndianRelations(2)) {
        rel->meeting[2].met |= 0x20;
    }

    Colonize::UnitData brave{};
    brave.owner = 4 + 2;
    brave.type = static_cast<uint8_t>(Colonize::UnitType::Brave);
    brave.x = 11;
    brave.y = 10;
    brave.homeSettlementIdx = 0;
    state->addUnit(brave);

    // Spanish Caravel at (15, 16)
    Colonize::UnitData spCaravel{};
    spCaravel.owner = static_cast<uint8_t>(Colonize::Nation::Spanish);
    spCaravel.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    spCaravel.x = 15;
    spCaravel.y = 16;
    spCaravel.moves = 12;
    state->addUnit(spCaravel);

    // Nearby French Caravel at (16, 16) adjacent to Spanish Caravel
    Colonize::UnitData frCaravel{};
    frCaravel.owner = static_cast<uint8_t>(Colonize::Nation::French);
    frCaravel.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    frCaravel.x = 16;
    frCaravel.y = 16;
    state->addUnit(frCaravel);

    // Distant French Scout at (36, 36) on explored tiles far from Spanish units/colonies
    Colonize::UnitData frScout{};
    frScout.owner = static_cast<uint8_t>(Colonize::Nation::French);
    frScout.type = static_cast<uint8_t>(Colonize::UnitType::Scout);
    frScout.x = 36;
    frScout.y = 36;
    state->addUnit(frScout);

    // Fortified Spanish observer at (10, 10) so Arawak brave moves are visible without colony gift visits
    Colonize::UnitData spObserver{};
    spObserver.owner = static_cast<uint8_t>(Colonize::Nation::Spanish);
    spObserver.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    spObserver.x = 10;
    spObserver.y = 10;
    spObserver.order = Viceroy::UnitActionSystem::kOrderFortified;
    spObserver.moves = 0;
    state->addUnit(spObserver);

    Viceroy::GameScreen gameScreen(std::move(state));
    gameScreen.setGameData(std::make_shared<Colonize::GameData>(gameData));
    gameScreen.onEnter();

    // 1. End turn with showIndianMoves & showForeignMoves ON: AI playback starts on visible move
    gameScreen.endTurn();
    auto* gs = gameScreen.getGameState();
    assert(gs->getTurn() == 1);
    assert(gameScreen.isProcessingAITurn());

    // Pump animation frames until AI turn playback finishes; track observed animation locations
    int ticks = 0;
    while (gameScreen.isProcessingAITurn() && ticks < 200) {
        gameScreen.update(0.51f);
        ++ticks;
    }
    assert(!gameScreen.isProcessingAITurn());
    assert(ticks >= 1 && ticks < 200);
    // Spanish Caravel becomes active after AI finishes
    assert(gs->getActiveUnitIndex() == 1);

    // 2. With both showIndianMoves & showForeignMoves OFF, non-combat AI moves skip animation immediately
    gs->setShowIndianMovesEnabled(false);
    gs->setShowForeignMovesEnabled(false);
    gs->getUnit(1)->moves = 12;
    gameScreen.endTurn();
    assert(gs->getTurn() == 2);
    assert(!gameScreen.isProcessingAITurn());
}

TEST(test_caravel_goto_friendly_colony_with_seen_mask_multi_turn) {
    const auto gameData = loadTestGameData();
    Viceroy::DialogManager dialogManager;
    dialogManager.loadFromTextFile(gameData.getGameText());

    auto runScenario = [&](bool useScoutMovesToAutoEndTurn) {
        auto state = Viceroy::GameState::createNewGame(
            Colonize::Difficulty::Discoverer, Colonize::Nation::Spanish, "Columbus");
        state->setGameData(&gameData);
        state->getUnits().clear();
        state->getColonies().clear();
        state->setEndOfTurnEnabled(false);

        for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
            if (n != static_cast<int>(Colonize::Nation::Spanish)) {
                state->setPlayerControl(n, Colonize::PlayerControl::Withdrawn);
            }
        }
        auto& hdr = state->getHeader();
        hdr.turn = 39;
        hdr.year = 1531;
        hdr.events.discoveryOfTheNewWorld = 1;
        hdr.events.discoveryOfThePacificOcean = 1;
        hdr.events.meetingTheNatives = 1;
        hdr.events.meetingFellowEuropeans = 1;
        hdr.events.buildingAColony = 1;
        state->getPlayer(static_cast<int>(Colonize::Nation::Spanish)).discoveryFlags |=
            Colonize::kPlayerFlagLandfall;

        // Land surrounding Scout at (6, 18) and flanking a 1-tile sea channel (11..20, 20)
        for (int y = 17; y <= 21; ++y) {
            for (int x = 5; x <= 21; ++x) {
                state->setTile(0, x, y, makeTile(0x02));
                state->setTile(1, x, y, makeTile(0));
            }
        }
        for (int x = 11; x <= 20; ++x) {
            state->setTile(0, x, 20, makeTile(Colonize::TerrainFeature::Sea | 0x01));
        }

        // Friendly coastal colony Isabella at (10, 20) adjacent to sea channel (11, 20)
        const int isabellaX = 10;
        const int isabellaY = 20;
        Colonize::ColonyData col{};
        std::strncpy(col.name, "Isabella", sizeof(col.name) - 1);
        col.x = isabellaX;
        col.y = isabellaY;
        col.nation = static_cast<uint8_t>(Colonize::Nation::Spanish);
        col.population = 1;
        col.stock[0] = 50;
        std::fill(std::begin(col.tiles), std::end(col.tiles), -1);
        state->addColony(col);

        // Spanish Caravel at (19, 20) with 3 sub-points spent (3 moves left) and seenByNationMask (royalFlags=12)
        Colonize::UnitData caravel{};
        caravel.owner = static_cast<uint8_t>(Colonize::Nation::Spanish);
        caravel.royalFlags = 12;
        caravel.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
        caravel.x = 19;
        caravel.y = 20;
        caravel.moves = 3;
        const int caravelIdx = state->addUnit(caravel);

        // Two sentried passengers aboard the Caravel
        Colonize::UnitData passenger1{};
        passenger1.owner = static_cast<uint8_t>(Colonize::Nation::Spanish);
        passenger1.royalFlags = 12;
        passenger1.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
        passenger1.x = 19;
        passenger1.y = 20;
        const int p1Idx = state->addUnit(passenger1);
        Viceroy::MovementSystem::boardUnitOntoShip(*state, gameData, p1Idx, caravelIdx);

        Colonize::UnitData passenger2{};
        passenger2.owner = static_cast<uint8_t>(Colonize::Nation::Spanish);
        passenger2.royalFlags = 12;
        passenger2.type = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
        passenger2.x = 19;
        passenger2.y = 20;
        const int p2Idx = state->addUnit(passenger2);
        Viceroy::MovementSystem::boardUnitOntoShip(*state, gameData, p2Idx, caravelIdx);

        // Spanish Scout at (6, 18) with seenByNationMask (royalFlags=4) and 4 moves remaining
        Colonize::UnitData scout{};
        scout.owner = static_cast<uint8_t>(Colonize::Nation::Spanish);
        scout.royalFlags = 4;
        scout.type = static_cast<uint8_t>(Colonize::UnitType::Scout);
        scout.x = 6;
        scout.y = 18;
        scout.moves = 0;
        const int scoutIdx = state->addUnit(scout);

        state->setActiveUnitIndex(caravelIdx);

        auto gsPtr = std::make_unique<Viceroy::GameScreen>(std::move(state));
        Viceroy::GameScreen* gameScreen = gsPtr.get();
        Viceroy::ScreenManager screenManager;
        screenManager.setDialogManager(&dialogManager);
        screenManager.setGameData(std::make_shared<Colonize::GameData>(gameData));
        screenManager.setRootScreen(std::move(gsPtr));
        screenManager.applyPendingTransitions();

        auto* gs = gameScreen->getGameState();
        assert(gs->getTurn() == 39);
        assert(gs->getActiveUnitIndex() == caravelIdx);

        auto pumpFrame = [&](float dt = 0.05f) {
            if (screenManager.getCurrentScreen() != gameScreen ||
                gameScreen->hasActiveDialog()) {
                SDL_Event key{};
                key.type = SDL_KEYDOWN;
                key.key.keysym.sym = SDLK_RETURN;
                screenManager.handleEvent(key);
                screenManager.applyPendingTransitions();
            }
            screenManager.update(dt);
            screenManager.applyPendingTransitions();
        };

        // Issue GoTo order from Caravel (19, 20) toward friendly coastal colony Isabella (10, 20)
        gameScreen->executeDragMove(isabellaX, isabellaY);
        assert(gs->getUnit(caravelIdx)->order == Viceroy::UnitActionSystem::kOrderGoTo);
        assert(gs->getUnit(caravelIdx)->getGotoX() == isabellaX);
        assert(gs->getUnit(caravelIdx)->getGotoY() == isabellaY);
        assert(gameScreen->isUnitMoveAnimating());

        // Turn 39: Caravel animates 3 tiles west to (16, 20), then focuses Scout
        for (int t = 0; t < 300 && gameScreen->isUnitMoveAnimating(); ++t) {
            pumpFrame(0.05f);
        }
        assert(!gameScreen->isUnitMoveAnimating());
        assert(gs->getUnit(caravelIdx)->x == 16 && gs->getUnit(caravelIdx)->y == 20);
        assert(gs->getUnit(caravelIdx)->order == Viceroy::UnitActionSystem::kOrderGoTo);
        assert(gs->getTurn() == 39);
        assert(gs->getActiveUnitIndex() == scoutIdx);

        if (useScoutMovesToAutoEndTurn) {
            // Path A: Spend Scout's 4 moves until finishUnitMoveAnimation triggers auto-end-turn
            const SDL_Keycode dirs[] = {SDLK_LEFT, SDLK_RIGHT, SDLK_LEFT, SDLK_RIGHT};
            for (int step = 0; step < 4 && gs->getTurn() == 39; ++step) {
                SDL_Event key{};
                key.type = SDL_KEYDOWN;
                key.key.keysym.sym = dirs[step];
                screenManager.handleEvent(key);
                screenManager.applyPendingTransitions();
                for (int t = 0; t < 100 && gameScreen->isUnitMoveAnimating() && gs->getTurn() == 39; ++t) {
                    pumpFrame(0.05f);
                }
            }
        } else {
            // Path B: Press Space on Scout to skip -> focusNextMovableUnit -> auto-end-turn
            SDL_Event key{};
            key.type = SDL_KEYDOWN;
            key.key.keysym.sym = SDLK_SPACE;
            screenManager.handleEvent(key);
            screenManager.applyPendingTransitions();
        }

        // Pump through Turn 40 Caravel GoTo animation (4 tiles: 15 -> 14 -> 13 -> 12)
        assert(gs->getTurn() == 40);
        int sawAnimatingX = 16;
        int distinctStepPositions = 0;
        for (int t = 0; t < 1000; ++t) {
            pumpFrame(0.05f);
            if (!gameScreen->isProcessingAITurn() &&
                gs->getUnit(caravelIdx)->x != sawAnimatingX) {
                sawAnimatingX = gs->getUnit(caravelIdx)->x;
                distinctStepPositions++;
            }
            if (!gameScreen->isProcessingAITurn() &&
                !gameScreen->isUnitMoveAnimating() &&
                !gameScreen->hasActiveDialog() &&
                distinctStepPositions >= 4) {
                break;
            }
        }

        assert(!gameScreen->isProcessingAITurn());
        assert(distinctStepPositions == 4);
        assert(gs->getUnit(caravelIdx)->x == 12 && gs->getUnit(caravelIdx)->y == 20);
        assert(gs->getUnit(caravelIdx)->moves == 12);
    };

    runScenario(false);
    runScenario(true);
}

TEST(test_section3_and_4_regression_fixes) {
    const auto gameData = loadTestGameData();
    auto state = Viceroy::GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Tester");
    state->getUnits().clear();

    // Paint a clear 10x10 plains island from (10,10)..(19,19)
    for (int y = 10; y < 20; ++y) {
        for (int x = 10; x < 20; ++x) {
            auto t = makeTile(0);
            t.tile = 2; // Plains
            state->setTile(0, x, y, t);
            auto l2 = makeTile(0);
            state->setTile(2, x, y, l2);
        }
    }

    // Bug #12 & #13: Unit move/GoTo must never stack onto native or foreign units;
    // Combat intent must detect native/foreign attacks vs unarmed units.
    Colonize::UnitData soldier{};
    soldier.x = 12; soldier.y = 12;
    soldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    soldier.owner = 0;
    soldier.moves = 0;
    int solIdx = state->addUnit(soldier);

    Colonize::UnitData colonist{};
    colonist.x = 12; colonist.y = 13;
    colonist.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    colonist.owner = 0;
    colonist.moves = 0;
    int colIdx = state->addUnit(colonist);

    Colonize::UnitData brave{};
    brave.x = 13; brave.y = 12;
    brave.type = static_cast<uint8_t>(Colonize::UnitType::Brave);
    brave.owner = 6; // Aztec
    brave.moves = 0;
    state->addUnit(brave);

    Colonize::UnitData frenchSoldier{};
    frenchSoldier.x = 11; frenchSoldier.y = 12;
    frenchSoldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    frenchSoldier.owner = 1; // French
    frenchSoldier.moves = 0;
    state->addUnit(frenchSoldier);

    // 1. Direct executeMove onto native brave or French soldier is blocked without moving
    auto moveBrave = Viceroy::MovementSystem::executeMove(*state, gameData, solIdx, 13, 12);
    assert(moveBrave.status == Viceroy::MoveResultStatus::BlockedEnemy);
    assert(state->getUnit(solIdx)->x == 12 && state->getUnit(solIdx)->y == 12);
    assert(state->getUnit(solIdx)->moves == 0);

    auto moveFrench = Viceroy::MovementSystem::executeMove(*state, gameData, solIdx, 11, 12);
    assert(moveFrench.status == Viceroy::MoveResultStatus::BlockedEnemy);
    assert(state->getUnit(solIdx)->x == 12 && state->getUnit(solIdx)->y == 12);

    // 2. findPath routes around intermediate native brave (13,12) to reach (14,12)
    auto pathAround = Viceroy::MovementSystem::findPath(*state, gameData, *state->getUnit(solIdx), 14, 12);
    assert(!pathAround.empty());
    for (const auto& pt : pathAround) {
        assert(!(pt.x == 13 && pt.y == 12));
    }

    // 3. GoTo order targeting the native unit tile gets cancelled cleanly instead of stacking
    state->getUnit(solIdx)->order = Viceroy::UnitActionSystem::kOrderGoTo;
    state->getUnit(solIdx)->setGotoTarget(13, 12);
    Viceroy::UnitActionSystem::advanceTurnUnits(*state, gameData, true);
    assert(state->getUnit(solIdx)->x == 12 && state->getUnit(solIdx)->y == 12);
    assert(state->getUnit(solIdx)->order == Viceroy::UnitActionSystem::kOrderNone);

    // 4. Combat intent: armed Soldier -> IndianAttackPrompt (peace) / AttackHostileUnit (war);
    //    unarmed Colonist -> CannotAttack
    auto intentPeace = Viceroy::CombatSystem::checkCombatIntent(*state, gameData, solIdx, 13, 12);
    assert(intentPeace.status == Viceroy::CombatIntentStatus::IndianAttackPrompt);
    assert(intentPeace.targetUnitIndex >= 0);

    auto intentUnarmed = Viceroy::CombatSystem::checkCombatIntent(*state, gameData, colIdx, 13, 12);
    assert(intentUnarmed.status == Viceroy::CombatIntentStatus::CannotAttack);

    Viceroy::CombatSystem::setWar(*state, 0, 6, true);
    auto intentWar = Viceroy::CombatSystem::checkCombatIntent(*state, gameData, solIdx, 13, 12);
    assert(intentWar.status == Viceroy::CombatIntentStatus::AttackHostileUnit);

    // Bug #14: Fortifying or sentry-ing a soldier with 0 moves spent skips it when cycling
    state->getUnit(solIdx)->moves = 0;
    state->getUnit(colIdx)->moves = 0;
    state->setActiveUnitIndex(solIdx);
    assert(Viceroy::UnitActionSystem::isUnitMovable(*state, solIdx));

    state->getUnit(solIdx)->order = Viceroy::UnitActionSystem::kOrderFortify;
    assert(!Viceroy::UnitActionSystem::isUnitMovable(*state, solIdx));
    const int focusedNext = Viceroy::UnitActionSystem::focusNextMovableUnit(*state);
    assert(focusedNext == colIdx);

    state->getUnit(colIdx)->order = Viceroy::UnitActionSystem::kOrderSentry;
    assert(!Viceroy::UnitActionSystem::isUnitMovable(*state, colIdx));
    const int focusedNone = Viceroy::UnitActionSystem::focusNextMovableUnit(*state);
    assert(focusedNone == -1);
}

TEST(test_numpad_and_diagonal_nav_keys_movement_and_dialogs) {
    auto gameData = std::make_shared<Colonize::GameData>(loadTestGameData());
    auto state = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Tester");
    state->getUnits().clear();

    // Paint a flat 10x10 plains island from (10,10)..(19,19)
    for (int y = 10; y < 20; ++y) {
        for (int x = 10; x < 20; ++x) {
            auto t = makeTile(0);
            t.tile = 2; // Plains
            state->setTile(0, x, y, t);
            state->setTile(1, x, y, makeTile(0));
            state->setTile(2, x, y, makeTile(0));
            state->setTile(3, x, y, makeTile(0x10)); // Explored by England
        }
    }

    Colonize::UnitData scout{};
    scout.x = 14;
    scout.y = 14;
    scout.type = static_cast<uint8_t>(Colonize::UnitType::Scout);
    scout.owner = 0;
    scout.moves = 0;
    const int unitIdx = state->addUnit(scout);
    state->setActiveUnitIndex(unitIdx);
    state->setGameData(gameData.get());

    Viceroy::GameState* st = state.get();
    Viceroy::ScreenManager sm;
    sm.setGameData(gameData);
    auto gsPtr = std::make_unique<Viceroy::GameScreen>(std::move(state));
    auto* gs = gsPtr.get();
    sm.pushScreen(std::move(gsPtr));
    sm.applyPendingTransitions();

    auto sendKey = [&](SDL_Keycode sym) {
        SDL_Event ev{};
        ev.type = SDL_KEYDOWN;
        ev.key.keysym.sym = sym;
        sm.handleEvent(ev);
        // Pump animation to completion
        for (int i = 0; i < 40; ++i) {
            sm.update(0.05f);
        }
    };

    // Diagonal keys: Home (-1,-1), PageUp (+1,-1), End (-1,+1), PageDown (+1,+1)
    sendKey(SDLK_HOME);
    assert(st->getUnit(unitIdx)->x == 13 && st->getUnit(unitIdx)->y == 13);
    sendKey(SDLK_PAGEUP);
    assert(st->getUnit(unitIdx)->x == 14 && st->getUnit(unitIdx)->y == 12);
    sendKey(SDLK_PAGEDOWN);
    assert(st->getUnit(unitIdx)->x == 15 && st->getUnit(unitIdx)->y == 13);
    sendKey(SDLK_END);
    assert(st->getUnit(unitIdx)->x == 14 && st->getUnit(unitIdx)->y == 14);

    // Refresh moves and test numpad arrows (KP_8, KP_6, KP_2, KP_4)
    st->getUnit(unitIdx)->moves = 0;
    sendKey(SDLK_KP_8);
    assert(st->getUnit(unitIdx)->x == 14 && st->getUnit(unitIdx)->y == 13);
    sendKey(SDLK_KP_6);
    assert(st->getUnit(unitIdx)->x == 15 && st->getUnit(unitIdx)->y == 13);
    sendKey(SDLK_KP_2);
    assert(st->getUnit(unitIdx)->x == 15 && st->getUnit(unitIdx)->y == 14);
    sendKey(SDLK_KP_4);
    assert(st->getUnit(unitIdx)->x == 14 && st->getUnit(unitIdx)->y == 14);

    // Dialog navigation: KP_8/KP_2/Home/End/PageUp/PageDown + KP_4/KP_6 dropdown cycling
    Viceroy::DialogManager dm;
    Viceroy::DialogSpec spec;
    spec.name = "NAV_TEST";
    for (int i = 0; i < 4; ++i) {
        Viceroy::DialogSpec::Option opt;
        opt.text = "Option " + std::to_string(i);
        if (i == 1) {
            opt.controlType = Colonize::OptionControlType::Dropdown;
            opt.choices = {"Alpha", "Beta", "Gamma"};
            opt.selectedChoiceIndex = 0;
        }
        spec.options.push_back(std::move(opt));
    }
    auto dlg = dm.createDialog(spec);
    assert(dlg != nullptr);
    assert(dlg->getSelectedIndex() == 0);

    auto sendDialogKey = [&](SDL_Keycode sym) {
        SDL_Event ev{};
        ev.type = SDL_KEYDOWN;
        ev.key.keysym.sym = sym;
        gs->handleModalDialog(ev, *dlg);
    };

    sendDialogKey(SDLK_KP_2);
    assert(dlg->getSelectedIndex() == 1);
    sendDialogKey(SDLK_KP_6);
    assert(dlg->getOptions()[1].selectedChoiceIndex == 1);
    sendDialogKey(SDLK_KP_4);
    assert(dlg->getOptions()[1].selectedChoiceIndex == 0);
    sendDialogKey(SDLK_END);
    assert(dlg->getSelectedIndex() == 3);
    sendDialogKey(SDLK_HOME);
    assert(dlg->getSelectedIndex() == 0);
    sendDialogKey(SDLK_KP_1);
    assert(dlg->getSelectedIndex() == 3);
    sendDialogKey(SDLK_KP_7);
    assert(dlg->getSelectedIndex() == 0);
    sendDialogKey(SDLK_KP_3);
    assert(dlg->getSelectedIndex() == 3);
    sendDialogKey(SDLK_KP_9);
    assert(dlg->getSelectedIndex() == 0);
    sendDialogKey(SDLK_KP_2);
    assert(dlg->getSelectedIndex() == 1);
    sendDialogKey(SDLK_KP_8);
    assert(dlg->getSelectedIndex() == 0);

    // Open dropdown and navigate with KP_2 / KP_8 / End / Home
    dlg->openDropdown(1);
    assert(dlg->isDropdownOpen());
    sendDialogKey(SDLK_KP_2);
    assert(dlg->getDropdownHighlightIndex() == 1);
    sendDialogKey(SDLK_END);
    assert(dlg->getDropdownHighlightIndex() == 2);
    sendDialogKey(SDLK_HOME);
    assert(dlg->getDropdownHighlightIndex() == 0);
    dlg->closeDropdown();

    // Configurable ordinary & fast unit movement animation speeds
    Viceroy::ClientConfig cfg;
    assert(cfg.getUnitMoveSpeedMs() == 500);
    assert(cfg.getUnitFastMoveSpeedMs() == 250);
    sm.setClientConfig(&cfg);
    gs->setClientConfig(&cfg);

    float transSec = 0.0f;
    float pauseSec = 0.0f;
    st->getHeader().gameOptions.fastPieceSlide = 0;
    gs->getEffectiveMoveDurations(transSec, pauseSec);
    assert(std::abs(transSec - 0.500f) < 0.001f);
    assert(std::abs(pauseSec - 0.200f) < 0.001f);

    st->getHeader().gameOptions.fastPieceSlide = 1;
    gs->getEffectiveMoveDurations(transSec, pauseSec);
    assert(std::abs(transSec - 0.250f) < 0.001f);

    cfg.setUnitMoveSpeedMs(300);
    cfg.setUnitFastMoveSpeedMs(100);
    st->getHeader().gameOptions.fastPieceSlide = 0;
    gs->getEffectiveMoveDurations(transSec, pauseSec);
    assert(std::abs(transSec - 0.300f) < 0.001f);

    st->getHeader().gameOptions.fastPieceSlide = 1;
    gs->getEffectiveMoveDurations(transSec, pauseSec);
    assert(std::abs(transSec - 0.100f) < 0.001f);

    // Naval trading with coastal Indian villages (and rejection of inland villages / pass-through)
    auto navState = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Sailor");
    navState->getUnits().clear();
    navState->getTribes().clear();
    for (int y = 8; y < 18; ++y) {
        for (int x = 8; x < 18; ++x) {
            // Water (0x19) on x <= 11, land (Plains = 2) on x >= 12
            navState->setTile(0, x, y, makeTile((x <= 11) ? 0x19 : 2));
            navState->setTile(1, x, y, makeTile(0));
            navState->setTile(2, x, y, makeTile(0));
            navState->setTile(3, x, y, makeTile(0x10));
        }
    }
    Colonize::TribeData coastalVillage{};
    coastalVillage.x = 12;
    coastalVillage.y = 12;
    coastalVillage.nation = 4; // Inca
    navState->getTribes().push_back(coastalVillage);

    Colonize::TribeData inlandVillage{};
    inlandVillage.x = 15;
    inlandVillage.y = 12;
    inlandVillage.nation = 4;
    navState->getTribes().push_back(inlandVillage);

    Colonize::UnitData caravel{};
    caravel.x = 11;
    caravel.y = 12;
    caravel.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    caravel.owner = 0;
    caravel.moves = 0;
    const int shipIdx = navState->addUnit(caravel);

    assert(Viceroy::MovementSystem::canTraverse(*navState, *gameData, *navState->getUnit(shipIdx), 12, 12));
    assert(!Viceroy::MovementSystem::canTraverse(*navState, *gameData, *navState->getUnit(shipIdx), 15, 12));

    auto shipMove = Viceroy::MovementSystem::executeMove(*navState, *gameData, shipIdx, 12, 12);
    assert(shipMove.status == Viceroy::MoveResultStatus::EnteredIndianVillage);
    assert(shipMove.villageIndex == 0);
    assert(navState->getUnit(shipIdx)->x == 11 && navState->getUnit(shipIdx)->y == 12);
    auto actions = Viceroy::NativeSystem::getAvailableActions(*navState, *gameData, *navState->getUnit(shipIdx), 0);
    assert(!actions.empty() && actions[0].action == Viceroy::VillageAction::TradeWithVillage);
}

TEST(test_goto_port_europe_pacific_malus_and_magellan) {
    const auto gameData = loadTestGameData();

    // Case 1: 20x20 open ocean map with Pacific sea lane at x=1 (Layer 1 0x20) and Atlantic sea lane at x=13.
    // A Caravel (4 MP) at (5, 10):
    //   - Pacific (1, 10): 4 tiles away -> 0 map turns + 4 Pacific transit turns = 4 turns (no Magellan)
    //   - Atlantic (13, 10): 8 tiles away -> 1 map turn + 2 Atlantic transit turns = 3 turns
    // Without Magellan, Atlantic (3 turns) must win despite Pacific being closer in tiles.
    // With Magellan (+1 MP, Pacific transit reduced from 4 to 2 turns):
    //   - Pacific (1, 10): 4 tiles away -> 0 map turns + 2 transit turns = 2 turns
    //   - Atlantic (13, 10): 8 tiles away -> 1 map turn + 2 transit turns = 3 turns
    // With Magellan, Pacific (2 turns) must win.
    {
        auto state = Viceroy::GameState::createNewGame(
            Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Drake", 20, 20, true);
        state->setGameData(&gameData);
        state->getUnits().clear();
        state->getColonies().clear();

        for (int y = 0; y < 20; ++y) {
            for (int x = 0; x < 20; ++x) {
                state->setTile(0, x, y, makeTile(Colonize::TerrainFeature::Sea | 0x01)); // Ocean
                state->setTile(1, x, y, makeTile(0));
            }
            // West (Pacific) sea lane at x=1
            state->setTile(0, 1, y, makeTile(Colonize::TerrainFeature::Sea | 0x02));
            state->setTile(1, 1, y, makeTile(0x20));
            // East (Atlantic) sea lane at x=13
            state->setTile(0, 13, y, makeTile(Colonize::TerrainFeature::Sea | 0x02));
        }

        // Even if lastSeaLane is set to the Pacific, routing must evaluate total travel time
        state->setLastSeaLane(Colonize::Nation::English, 1, 10);

        Colonize::UnitData caravel{};
        caravel.owner = static_cast<uint8_t>(Colonize::Nation::English);
        caravel.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
        caravel.x = 5;
        caravel.y = 10;
        caravel.moves = 0;
        const int shipIdx = state->addUnit(caravel);
        const auto* ship = state->getUnit(shipIdx);

        assert(Viceroy::MovementSystem::calculateTransatlanticTransitTurns(*state, gameData, *ship, 1, 10) == 4);
        assert(Viceroy::MovementSystem::calculateTransatlanticTransitTurns(*state, gameData, *ship, 13, 10) == 2);

        const SDL_Point beforeMagellan = Viceroy::MovementSystem::findBestSeaLaneForEurope(*state, gameData, *ship);
        assert(beforeMagellan.x == 13 && beforeMagellan.y == 10);

        // Add Ferdinand Magellan to English Continental Congress -> removes Pacific malus
        state->setFoundingFatherOwner(Colonize::FoundingFatherId::FerdinandMagellan, 0);
        assert(Viceroy::MovementSystem::calculateTransatlanticTransitTurns(*state, gameData, *ship, 1, 10) == 2);

        const SDL_Point afterMagellan = Viceroy::MovementSystem::findBestSeaLaneForEurope(*state, gameData, *ship);
        assert(afterMagellan.x == 1 && afterMagellan.y == 10);
    }

    // Case 2: Far west coast colony (40x20 map, Pacific at x=1, Atlantic at x=38).
    // Even without Magellan, a Caravel at (4, 10) takes 0+4=4 turns via Pacific vs 8+2=10 turns via Atlantic,
    // so it must choose Pacific (1, 10) even when lastSeaLane is on the Atlantic (38, 10).
    {
        auto state = Viceroy::GameState::createNewGame(
            Colonize::Difficulty::Discoverer, Colonize::Nation::Spanish, "Balboa", 40, 20, true);
        state->setGameData(&gameData);
        state->getUnits().clear();
        state->getColonies().clear();

        for (int y = 0; y < 20; ++y) {
            for (int x = 0; x < 40; ++x) {
                state->setTile(0, x, y, makeTile(Colonize::TerrainFeature::Sea | 0x01));
                state->setTile(1, x, y, makeTile(0));
            }
            state->setTile(0, 1, y, makeTile(Colonize::TerrainFeature::Sea | 0x02));
            state->setTile(1, 1, y, makeTile(0x20));
            state->setTile(0, 38, y, makeTile(Colonize::TerrainFeature::Sea | 0x02));
        }

        state->setLastSeaLane(Colonize::Nation::Spanish, 38, 10);

        Colonize::UnitData caravel{};
        caravel.owner = static_cast<uint8_t>(Colonize::Nation::Spanish);
        caravel.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
        caravel.x = 4;
        caravel.y = 10;
        caravel.moves = 0;
        const int shipIdx = state->addUnit(caravel);
        const auto* ship = state->getUnit(shipIdx);

        const SDL_Point best = Viceroy::MovementSystem::findBestSeaLaneForEurope(*state, gameData, *ship);
        assert(best.x == 1 && best.y == 10);

        // Execute GoTo Europe order and verify automatic departure upon reaching (1, 10)
        auto* mutShip = state->getUnit(shipIdx);
        mutShip->order = Viceroy::UnitActionSystem::kOrderGoTo;
        mutShip->setGotoTarget(static_cast<uint16_t>(best.x), static_cast<uint16_t>(best.y));
        mutShip->setGoToEurope(true);
        Viceroy::UnitActionSystem::advanceTurnUnits(*state, gameData);
        mutShip = state->getUnit(shipIdx);
        assert(mutShip->isInEuropeOrTransit());
        assert(mutShip->getEuropeTransitState() == Colonize::EuropeTransitState::BoundForEurope);
        assert(mutShip->getTransitTurns() == 4);
    }

    // Case 3: Landmass barrier separating Pacific and Atlantic — ship on Pacific side cannot sail through land
    {
        auto state = Viceroy::GameState::createNewGame(
            Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Cook", 20, 20, true);
        state->setGameData(&gameData);
        state->getUnits().clear();
        state->getColonies().clear();

        for (int y = 0; y < 20; ++y) {
            for (int x = 0; x < 20; ++x) {
                state->setTile(0, x, y, makeTile(Colonize::TerrainFeature::Sea | 0x01));
                state->setTile(1, x, y, makeTile(0));
            }
            state->setTile(0, 1, y, makeTile(Colonize::TerrainFeature::Sea | 0x02));
            state->setTile(1, 1, y, makeTile(0x20));
            state->setTile(0, 10, y, makeTile(0x02)); // Full N-S land barrier at x=10
            state->setTile(0, 13, y, makeTile(Colonize::TerrainFeature::Sea | 0x02));
        }

        Colonize::UnitData caravel{};
        caravel.owner = static_cast<uint8_t>(Colonize::Nation::English);
        caravel.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
        caravel.x = 5;
        caravel.y = 10;
        caravel.moves = 0;
        const int shipIdx = state->addUnit(caravel);

        const SDL_Point best = Viceroy::MovementSystem::findBestSeaLaneForEurope(*state, gameData, *state->getUnit(shipIdx));
        assert(best.x == 1 && best.y == 10);
    }

    // Case 4: SidePanelWidget::formatUnitOrderString formats GoTo destinations:
    //   - Europe Atlantic -> "Go To <@HOMEPORT>"
    //   - Europe Pacific  -> "Go To <@HOMEPORT> (Pacific)"
    //   - Colony          -> "Go To <ColonyName>"
    //   - Coordinates     -> "Go To (x,y)"
    {
        Colonize::GameData extGameData;
        const Colonize::GameData* fmtGameData = &gameData;
        const auto assets = ViceroyTest::getAssetsDir();
        if (!assets.empty() && std::filesystem::exists("extensions/LABELS.TXT.EXT")) {
            Colonize::ExtensionLoadOptions opts;
            opts.builtinOverlayDirs = {"extensions"};
            if (extGameData.load(assets.string(), opts)) {
                fmtGameData = &extGameData;
            }
        }

        auto state = Viceroy::GameState::createNewGame(
            Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Drake", 20, 20, true);
        state->setGameData(fmtGameData);
        state->getUnits().clear();
        state->getColonies().clear();

        for (int y = 0; y < 20; ++y) {
            for (int x = 0; x < 20; ++x) {
                state->setTile(0, x, y, makeTile(Colonize::TerrainFeature::Sea | 0x01));
                state->setTile(1, x, y, makeTile(0));
            }
            state->setTile(0, 1, y, makeTile(Colonize::TerrainFeature::Sea | 0x02));
            state->setTile(1, 1, y, makeTile(0x20));
            state->setTile(0, 18, y, makeTile(Colonize::TerrainFeature::Sea | 0x02));
        }

        // Explicit 0x20 Pacific markers present -> unmarked western water tile is NOT Pacific
        assert(Viceroy::MovementSystem::isPacificTile(*state, 1, 8));
        assert(!Viceroy::MovementSystem::isPacificTile(*state, 5, 8));
        assert(!Viceroy::MovementSystem::isPacificTile(*state, 0, 0));

        Colonize::ColonyData col{};
        col.x = 10;
        col.y = 8;
        col.nation = static_cast<uint8_t>(Colonize::Nation::English);
        std::snprintf(col.name, sizeof(col.name), "%s", "Jamestown");
        state->getColonies().push_back(col);

        Colonize::UnitData ship{};
        ship.owner = static_cast<uint8_t>(Colonize::Nation::English);
        ship.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
        ship.x = 6;
        ship.y = 8;
        ship.order = Viceroy::UnitActionSystem::kOrderGoTo;

        // Atlantic Europe (English -> London from NAMES.TXT @HOMEPORT)
        ship.setGotoTarget(18, 8);
        ship.setGoToEurope(true);
        assert(Viceroy::SidePanelWidget::formatUnitOrderString(ship, state.get(), fmtGameData) == "Go To London");

        // Cleared (0,0) target with GoToEurope must NOT falsely show "(Pacific)"
        ship.setGotoTarget(0, 0);
        ship.setGoToEurope(true);
        assert(Viceroy::SidePanelWidget::formatUnitOrderString(ship, state.get(), fmtGameData) == "Go To London");

        // Pacific Europe (Spanish -> Seville (Pacific) when LABELS.TXT.EXT is loaded)
        ship.owner = static_cast<uint8_t>(Colonize::Nation::Spanish);
        ship.setGotoTarget(1, 8);
        ship.setGoToEurope(true);
        if (fmtGameData == &extGameData) {
            assert(Viceroy::SidePanelWidget::formatUnitOrderString(ship, state.get(), fmtGameData) == "Go To Seville (Pacific)");
        } else {
            assert(Viceroy::SidePanelWidget::formatUnitOrderString(ship, state.get(), fmtGameData) == "Go To Seville");
        }

        // Colony destination
        ship.owner = static_cast<uint8_t>(Colonize::Nation::English);
        ship.setGotoTarget(10, 8);
        ship.setGoToEurope(false);
        assert(Viceroy::SidePanelWidget::formatUnitOrderString(ship, state.get(), fmtGameData) == "Go To Jamestown");

        // Arbitrary map coordinates
        ship.setGotoTarget(12, 15);
        ship.setGoToEurope(false);
        assert(Viceroy::SidePanelWidget::formatUnitOrderString(ship, state.get(), fmtGameData) == "Go To (12,15)");

        // Cleared (0,0) non-Europe GoTo target must NOT show "(0,0)"
        ship.setGotoTarget(0, 0);
        ship.setGoToEurope(false);
        assert(Viceroy::SidePanelWidget::formatUnitOrderString(ship, state.get(), fmtGameData) == "Go To");
    }
}

int main() {
    std::cout << "========================================\n";
    std::cout << "Running Movement, Exploration & Action Tests\n";
    std::cout << "========================================\n";

    test_movement_subpoints_and_base_stats_runner();
    test_terrain_costs_and_road_discounts_runner();
    test_astar_pathfinding_runner();
    test_fog_of_war_and_sight_radii_runner();
    test_save_game_fog_of_war_runner();
    test_unit_command_states_and_cycling_runner();
    test_order_assignment_cycles_to_next_unit_runner();
    test_pioneer_road_and_plow_progression_runner();
    test_transport_boarding_and_disembarking_runner();
    test_ships_multi_carrier_sentry_movement_runner();
    test_lost_city_rumor_resolution_runner();
    test_save_game_caravel_moves_runner();
    test_drag_move_reachability_and_goto_orders_runner();
    test_cursor_sprite_drag_move_runner();
    test_unit_movement_animation_constants_runner();
    test_unit_movement_animation_interpolation_runner();
    test_exploration_advisor_sprite_asset_runner();
    test_boat_passenger_activation_orders_and_transfer_runner();
    test_fortified_defense_bonus_and_nation_dark_colors_runner();
    test_landfall_mechanics_and_river_flag_runner();
    test_indian_village_movement_entry_runner();
    test_skip_active_unit_vs_wait_runner();
    test_camera_controller_dynamic_map_bounds_runner();
    test_gamescreen_turn_start_goto_animates_tile_by_tile_runner();
    test_gamescreen_sequential_goto_and_traderoute_animations_runner();
    test_gamescreen_ai_faction_move_visibility_playback_runner();
    test_caravel_goto_friendly_colony_with_seen_mask_multi_turn_runner();
    test_section3_and_4_regression_fixes_runner();
    test_numpad_and_diagonal_nav_keys_movement_and_dialogs_runner();
    test_goto_port_europe_pacific_malus_and_magellan_runner();

    std::cout << "========================================\n";
    std::cout << "Results: " << gTestsPassed << " / " << gTestsRun << " tests passed.\n";
    std::cout << "========================================\n";

    return (gTestsPassed == gTestsRun) ? 0 : 1;
}

