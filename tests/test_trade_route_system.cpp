#include "colonize/GameData.h"
#include "colonize/Map.h"
#include "colonize/SaveGame.h"
#include "game/GameState.h"
#include "game/MovementSystem.h"
#include "game/TradeRouteSystem.h"
#include "game/TurnSystem.h"
#include "game/UnitActionSystem.h"
#include "models/Colony.h"

#include <cassert>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <memory>

using namespace Viceroy;

namespace {

bool hasAlertKind(const TurnExecutionResult& res, TurnAlertKind kind, const std::string& dialogName = "") {
    for (const auto& a : res.alerts) {
        if (a.kind == kind && (dialogName.empty() || a.dialogName == dialogName)) {
            return true;
        }
    }
    return false;
}

Colonize::GameData loadTestAssets() {
    std::filesystem::path assets = "assets";
    if (!std::filesystem::exists(assets)) {
        assets = "../assets";
    }
    Colonize::GameData gd;
    bool ok = gd.load(assets.string());
    assert(ok && "Failed to load assets");
    return gd;
}

std::unique_ptr<GameState> createCleanPlainsState() {
    auto state = GameState::createNewGame(Colonize::Difficulty::Conquistador, Colonize::Nation::English, "Tester");
    for (int y = 0; y < Colonize::MAP_HEIGHT; ++y) {
        for (int x = 0; x < Colonize::MAP_WIDTH; ++x) {
            Colonize::MapTile t0{};
            t0.full = 2; // Plains (non-water, non-mountain)
            state->setTile(0, x, y, t0);

            Colonize::MapTile t1{};
            state->setTile(1, x, y, t1);

            Colonize::MapTile t2{};
            t2.full = 0x01; // Continent 1
            state->setTile(2, x, y, t2);
        }
    }
    return state;
}

Colonize::ColonyData makeColony(const char* name, int x, int y, uint8_t nation = 0) {
    Colonize::ColonyData col{};
    std::strncpy(col.name, name, 23);
    col.name[23] = '\0';
    col.x = static_cast<uint8_t>(x);
    col.y = static_cast<uint8_t>(y);
    col.nation = nation;
    col.population = 2;
    col.stock[0] = 500; // Prevent starvation during multi-turn tests
    return col;
}

void carveOceanStrip(GameState& state, int startX) {
    for (int y = 0; y < Colonize::MAP_HEIGHT; ++y) {
        for (int x = startX; x < Colonize::MAP_WIDTH; ++x) {
            const uint8_t tileType = (x >= Colonize::MAP_WIDTH - 2) ? 2 : 1; // 2 = Sea lane, 1 = Ocean
            Colonize::MapTile t0{};
            t0.full = static_cast<uint8_t>(Colonize::TerrainFeature::Sea | tileType);
            state.setTile(0, x, y, t0);

            Colonize::MapTile t2{};
            t2.full = 0x00;
            state.setTile(2, x, y, t2);
        }
    }
}

void testSaveGameAndNibbles() {
    std::cout << "Testing SaveGame trade route & unit nibble packing + round-trip...\n";
    Colonize::UnitData u{};
    for (uint8_t r = 0; r < 12; ++r) {
        for (uint8_t s = 0; s < 4; ++s) {
            u.setTradeRouteIndex(r);
            u.setTradeRouteStopIndex(s);
            assert(u.getTradeRouteIndex() == r);
            assert(u.getTradeRouteStopIndex() == s);
        }
    }

    Colonize::TradeRouteEntry entry{};
    for (uint8_t slot = 0; slot < 6; ++slot) {
        entry.setLoadCargo(slot, static_cast<uint8_t>(slot + 1));
        entry.setUnloadCargo(slot, static_cast<uint8_t>(15 - slot));
    }
    for (uint8_t slot = 0; slot < 6; ++slot) {
        assert(entry.getLoadCargo(slot) == static_cast<uint8_t>(slot + 1));
        assert(entry.getUnloadCargo(slot) == static_cast<uint8_t>(15 - slot));
    }

    auto state = createCleanPlainsState();
    const int rIdx = TradeRouteSystem::createTradeRoute(*state, "Boston Triangle", 1, 0, Colonize::TRADE_ROUTE_DEST_EUROPE);
    assert(rIdx == 0);
    assert(TradeRouteSystem::addStop(*state, rIdx, 1));
    assert(TradeRouteSystem::addStopCargo(*state, rIdx, 0, true, 9));   // Load Rum
    assert(TradeRouteSystem::addStopCargo(*state, rIdx, 0, false, 14)); // Unload Tools
    assert(TradeRouteSystem::addStopCargo(*state, rIdx, 1, false, 9));  // Unload Rum in Europe
    assert(TradeRouteSystem::addStopCargo(*state, rIdx, 1, true, 14));  // Buy Tools in Europe

    Colonize::UnitData ship{};
    ship.owner = 0;
    ship.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    ship.x = 10;
    ship.y = 10;
    ship.order = UnitActionSystem::kOrderTradeRoute;
    ship.setTradeRouteIndex(0);
    ship.setTradeRouteStopIndex(1);
    state->addUnit(ship);

    auto save = state->toSaveGame();
    auto reloaded = GameState::loadFromSaveGame(save);
    assert(reloaded->getTradeRouteCount() == 1);
    const auto* rr = reloaded->getTradeRoute(0);
    assert(rr != nullptr);
    assert(std::string(rr->name) == "Boston Triangle");
    assert(rr->type == 1);
    assert(rr->entries == 3);
    assert(rr->entry[0].destination == 0);
    assert(rr->entry[1].destination == Colonize::TRADE_ROUTE_DEST_EUROPE);
    assert(rr->entry[2].destination == 1);
    assert(rr->entry[0].loadingSize == 1 && rr->entry[0].getLoadCargo(0) == 9);
    assert(rr->entry[0].unloadingSize == 1 && rr->entry[0].getUnloadCargo(0) == 14);
    assert(rr->entry[1].unloadingSize == 1 && rr->entry[1].getUnloadCargo(0) == 9);
    assert(rr->entry[1].loadingSize == 1 && rr->entry[1].getLoadCargo(0) == 14);

    assert(reloaded->getUnits().back().order == UnitActionSystem::kOrderTradeRoute);
    assert(reloaded->getUnits().back().getTradeRouteIndex() == 0);
    assert(reloaded->getUnits().back().getTradeRouteStopIndex() == 1);
    std::cout << "  passed.\n";
}

void testRouteCrudLimitsAndCleanup(const Colonize::GameData& gd) {
    std::cout << "Testing Trade Route CRUD, 12-route cap, stop cap, and colony removal cleanup...\n";
    auto state = createCleanPlainsState();
    state->addColony(makeColony("Alpha", 10, 10));
    state->addColony(makeColony("Beta", 12, 10));
    state->addColony(makeColony("Gamma", 14, 10));

    // Max 12 routes
    for (int i = 0; i < Colonize::MAX_TRADE_ROUTES; ++i) {
        const int idx = TradeRouteSystem::createTradeRoute(*state, "Route " + std::to_string(i), 0, 0, 1);
        assert(idx == i);
    }
    assert(state->getTradeRouteCount() == Colonize::MAX_TRADE_ROUTES);
    assert(TradeRouteSystem::createTradeRoute(*state, "Route 13", 0, 0, 1) == -1);

    // Stop max 4 & cargo max 6
    assert(TradeRouteSystem::addStop(*state, 1, Colonize::TRADE_ROUTE_DEST_EUROPE));
    assert(TradeRouteSystem::addStop(*state, 1, 2));
    assert(!TradeRouteSystem::addStop(*state, 1, 0)); // 5th stop rejected
    assert(TradeRouteSystem::setStopDestination(*state, 1, 0, 0));

    for (uint8_t c = 0; c < 6; ++c) {
        assert(TradeRouteSystem::addStopCargo(*state, 1, 0, true, c));
        assert(TradeRouteSystem::addStopCargo(*state, 1, 0, false, static_cast<uint8_t>(c + 6)));
    }
    assert(!TradeRouteSystem::addStopCargo(*state, 1, 0, true, 8));
    assert(!TradeRouteSystem::addStopCargo(*state, 1, 0, false, 8));
    assert(TradeRouteSystem::removeStopCargo(*state, 1, 0, true, 1));
    assert(state->getTradeRoute(1)->entry[0].loadingSize == 5);
    assert(state->getTradeRoute(1)->entry[0].getLoadCargo(1) == 2);

    // Units referencing routes adjust on deleteStop and deleteTradeRoute
    Colonize::UnitData wagon1{};
    wagon1.owner = 0;
    wagon1.type = static_cast<uint8_t>(Colonize::UnitType::WagonTrain);
    wagon1.order = UnitActionSystem::kOrderTradeRoute;
    wagon1.setTradeRouteIndex(1);
    wagon1.setTradeRouteStopIndex(3);
    state->addUnit(wagon1);

    Colonize::UnitData wagon0{};
    wagon0.owner = 0;
    wagon0.type = static_cast<uint8_t>(Colonize::UnitType::WagonTrain);
    wagon0.order = UnitActionSystem::kOrderTradeRoute;
    wagon0.setTradeRouteIndex(0);
    wagon0.setTradeRouteStopIndex(0);
    state->addUnit(wagon0);

    assert(TradeRouteSystem::deleteStop(*state, gd, 1, 2)); // deletes EUROPE at stop 2, leaving [0, 1, 2]
    assert(state->getTradeRoute(1)->entries == 3);
    assert(state->getTradeRoute(1)->entry[1].destination == 1);
    assert(state->getTradeRoute(1)->entry[2].destination == 2);
    assert(state->getUnits()[0].getTradeRouteStopIndex() == 2);

    assert(TradeRouteSystem::deleteTradeRoute(*state, gd, 0)); // deletes route 0 -> route 1 shifts to 0
    assert(state->getTradeRouteCount() == 11);
    assert(state->getUnits()[1].order == UnitActionSystem::kOrderNone); // wagon0 cleared
    assert(state->getUnits()[0].order == UnitActionSystem::kOrderTradeRoute);
    assert(state->getUnits()[0].getTradeRouteIndex() == 0); // shifted from 1 -> 0

    // Removing colony 1 ("Beta") updates remaining routes (entry destination 2 ("Gamma") -> 1)
    state->removeColony(1);
    assert(state->getColonies().size() == 2);
    assert(state->getTradeRoute(0)->entry[1].destination == 1);
    std::cout << "  passed.\n";
}

void testReachabilityChecks() {
    std::cout << "Testing land and sea reachability checks...\n";
    auto state = createCleanPlainsState();
    carveOceanStrip(*state, 50);

    // Separate second island in continent 2
    for (int y = 5; y < 15; ++y) {
        for (int x = 52; x < 55; ++x) {
            Colonize::MapTile t0{};
            t0.full = 2; // Plains
            state->setTile(0, x, y, t0);
            Colonize::MapTile t2{};
            t2.full = 0x02; // Continent 2
            state->setTile(2, x, y, t2);
        }
    }

    state->addColony(makeColony("Inland1", 10, 10)); // Col 0: landlocked, continent 1
    state->addColony(makeColony("Coast1", 49, 10));  // Col 1: coastal (next to x=50 sea), continent 1
    state->addColony(makeColony("Island2", 53, 10)); // Col 2: ocean-ringed (need x=52 coastal? wait 52..54 is 3 tiles; 53 isn't adjacent to water)
    state->addColony(makeColony("Coast2", 52, 10));  // Col 3: coastal on continent 2

    // Land route (0): Europe invalid, Continent 2 invalid, Continent 1 valid
    assert(!TradeRouteSystem::isDestinationReachableForRoute(*state, 0, 0, 0, Colonize::TRADE_ROUTE_DEST_EUROPE));
    assert(!TradeRouteSystem::isDestinationReachableForRoute(*state, 0, 0, 0, 3));
    assert(TradeRouteSystem::isDestinationReachableForRoute(*state, 0, 0, 0, 1));

    // Sea route (1): inland colony invalid; coastal colonies & Europe connected across x>=50 ocean
    assert(!TradeRouteSystem::isDestinationReachableForRoute(*state, 0, 1, -1, 0));
    assert(TradeRouteSystem::isDestinationReachableForRoute(*state, 0, 1, -1, 1));
    assert(TradeRouteSystem::isDestinationReachableForRoute(*state, 0, 1, 1, Colonize::TRADE_ROUTE_DEST_EUROPE));
    assert(TradeRouteSystem::isDestinationReachableForRoute(*state, 0, 1, 1, 3));
    std::cout << "  passed.\n";
}

void testAutomatedLandWagonRoute(const Colonize::GameData& gd) {
    std::cout << "Testing Wagon Train automated route execution, partial-hold top-up, and @ROUTELOOP...\n";
    auto state = createCleanPlainsState();
    // Tundra on colony tiles so center-tile yield does not alter Sugar/Cotton stock
    Colonize::MapTile tundraTile{};
    state->setTile(0, 10, 10, tundraTile);
    state->setTile(0, 13, 10, tundraTile);
    state->addColony(makeColony("West", 10, 10));
    state->addColony(makeColony("East", 13, 10));
    state->getColonies()[0].stock[1] = 120; // Sugar
    state->getColonies()[0].stock[3] = 80;  // Cotton
    state->setEuroPrice(Colonize::Nation::English, Colonize::CargoType::Sugar, 8);
    state->setEuroPrice(Colonize::Nation::English, Colonize::CargoType::Cotton, 4);

    // Partial-hold edge case: Wagon has 1 full Sugar hold (100) + 1 partial Cotton hold (40).
    // Stop 0 requests loading Sugar & Cotton. Even though Sugar > Cotton price and 0 empty holds remain,
    // Wagon MUST top up the partial Cotton hold!
    const int rPartial = TradeRouteSystem::createTradeRoute(*state, "Cotton Run", 0, 0, 1);
    assert(TradeRouteSystem::addStopCargo(*state, rPartial, 0, true, 1)); // Sugar
    assert(TradeRouteSystem::addStopCargo(*state, rPartial, 0, true, 3)); // Cotton
    assert(TradeRouteSystem::addStopCargo(*state, rPartial, 1, false, 1));
    assert(TradeRouteSystem::addStopCargo(*state, rPartial, 1, false, 3));

    Colonize::UnitData wagon{};
    wagon.owner = 0;
    wagon.type = static_cast<uint8_t>(Colonize::UnitType::WagonTrain);
    wagon.x = 10;
    wagon.y = 10;
    wagon.holdsOccupied = 2;
    wagon.setCargoItem(0, 1);
    wagon.cargoHold[0] = 100;
    wagon.setCargoItem(1, 3);
    wagon.cargoHold[1] = 40;
    state->addUnit(wagon);

    assert(TradeRouteSystem::assignUnitToTradeRoute(*state, 0, rPartial, 0));
    // Run turns until wagon arrives at East and unloads both holds
    for (int t = 0; t < 4; ++t) {
        TurnSystem::advanceTurn(*state, gd);
        if (state->getColonies()[1].stock[1] > 0) {
            break;
        }
    }
    const auto* movedWagon = state->getUnit(0);
    assert(movedWagon != nullptr);
    assert(state->getColonies()[1].stock[1] == 100); // Full Sugar unloaded
    assert(state->getColonies()[1].stock[3] == 100); // Topped-up 40+60 Cotton unloaded!
    assert(state->getColonies()[0].stock[3] == 20);  // 80 - 60 topped up at West
    assert(movedWagon->order == UnitActionSystem::kOrderTradeRoute);
    assert(movedWagon->getTradeRouteStopIndex() == 0); // Cycled back to Stop 0

    // Single distinct port -> @ROUTELOOP alert
    const int rLoop = TradeRouteSystem::createTradeRoute(*state, "Loop Way", 0, 0, 0);
    assert(TradeRouteSystem::assignUnitToTradeRoute(*state, 0, rLoop, 0));
    state->getUnits()[0].x = 10;
    state->getUnits()[0].y = 10;
    const auto loopRes = TurnSystem::advanceTurn(*state, gd);
    assert(hasAlertKind(loopRes, TurnAlertKind::TradeRouteLoop, "ROUTELOOP"));
    assert(state->getUnits()[0].order == UnitActionSystem::kOrderNone);
    std::cout << "  passed.\n";
}

void testAutomatedSeaEuropeRoute(const Colonize::GameData& gd) {
    std::cout << "Testing Caravel automated sea route to Europe, boycott skip, Jakob Fugger, and Revolution...\n";
    auto state = createCleanPlainsState();
    carveOceanStrip(*state, 50);

    // Coastal colony at x=49, y=10 (sea lane at x=56..57)
    state->addColony(makeColony("Port Royal", 49, 10));
    state->getColonies()[0].stock[9] = 100; // Rum
    state->setEuroPrice(Colonize::Nation::English, Colonize::CargoType::Rum, 10); // Bid 9
    state->setEuroPrice(Colonize::Nation::English, Colonize::CargoType::Tools, 3);
    state->setTaxRate(Colonize::Nation::English, 0);
    state->setGold(Colonize::Nation::English, 1000);

    const int seaRoute = TradeRouteSystem::createTradeRoute(*state, "Rum Ferry", 1, 0, Colonize::TRADE_ROUTE_DEST_EUROPE);
    assert(TradeRouteSystem::addStopCargo(*state, seaRoute, 0, true, 9));   // Load Rum
    assert(TradeRouteSystem::addStopCargo(*state, seaRoute, 0, false, 14)); // Unload Tools
    assert(TradeRouteSystem::addStopCargo(*state, seaRoute, 1, false, 9));  // Unload Rum in Europe
    assert(TradeRouteSystem::addStopCargo(*state, seaRoute, 1, true, 14));  // Buy Tools in Europe

    Colonize::UnitData ship{};
    ship.owner = 0;
    ship.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    ship.x = 49;
    ship.y = 10;
    state->addUnit(ship);
    assert(TradeRouteSystem::assignUnitToTradeRoute(*state, 0, seaRoute, 0));

    // Boycott Rum on first run -> Europe sells nothing, buys Tools, brings Tools & unboycotted skip back
    state->setCargoBoycotted(Colonize::Nation::English, Colonize::CargoType::Rum, true);

    bool reachedEurope = false;
    bool returnedToolsToColony = false;
    for (int t = 0; t < 16; ++t) {
        TurnSystem::advanceTurn(*state, gd);
        const auto& u = state->getUnits()[0];
        assert(u.order == UnitActionSystem::kOrderTradeRoute);
        if (u.isInEuropeOrTransit() &&
            (u.getEuropeTransitState() == Colonize::EuropeTransitState::InPort ||
             u.getEuropeTransitState() == Colonize::EuropeTransitState::BoundForAmerica)) {
            reachedEurope = true;
        }
        if (state->getColonies()[0].stock[14] > 0) {
            returnedToolsToColony = true;
            break;
        }
    }
    assert(reachedEurope);
    assert(returnedToolsToColony);
    // Rum remained unsold on ship while Tools were bought in hold 1
    bool stillCarryingRum = false;
    for (int h = 0; h < 6; ++h) {
        if (state->getUnits()[0].cargoHold[h] > 0 && state->getUnits()[0].getCargoItem(h) == 9) {
            stillCarryingRum = true;
        }
    }
    assert(stillCarryingRum);

    // Jakob Fugger lifts boycott immunity for Trade Routes too (next Europe stop sells Rum!)
    state->setFoundingFatherOwner(Colonize::FoundingFatherId::JakobFugger, 0);
    const uint32_t goldBeforeFugger = state->getGold(Colonize::Nation::English);
    for (int t = 0; t < 12; ++t) {
        TurnSystem::advanceTurn(*state, gd);
        if (state->getGold(Colonize::Nation::English) > goldBeforeFugger) {
            break;
        }
    }
    assert(state->getGold(Colonize::Nation::English) > goldBeforeFugger);

    // During Revolution: Europe leg aborts with @EUROPENOTLEAVE
    state->setRevolution(true);
    state->getUnits()[0].setEuropeTransitState(Colonize::EuropeTransitState::None, 0);
    state->getUnits()[0].x = 49;
    state->getUnits()[0].y = 10;
    state->getUnits()[0].setTradeRouteStopIndex(1); // Next stop is Europe
    const auto revRes = TurnSystem::advanceTurn(*state, gd);
    assert(hasAlertKind(revRes, TurnAlertKind::TradeRouteEuropeBlocked, "EUROPENOTLEAVE"));
    assert(state->getUnits()[0].order == UnitActionSystem::kOrderNone);
    std::cout << "  passed.\n";
}

void testCustomHouseSpoilageAndLogistics(const Colonize::GameData& gd) {
    std::cout << "Testing Custom House defaults/export/boycott/drift, SPOIL1..4, CARGOREADY0..2, NOMOREWAGONS, and L/U/O...\n";
    auto state = createCleanPlainsState();

    // 1. Founded colony receives CUSTOM_HOUSE_DEFAULT_MASK (0x1ED6)
    Colonize::UnitData founder{};
    founder.owner = 0;
    founder.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    founder.x = 20;
    founder.y = 20;
    state->addUnit(founder);
    const int colIdx = UnitActionSystem::executeFoundColony(*state, 0, "Jamestown", &gd);
    assert(colIdx == 0);
    uint16_t bits = 0;
    std::memcpy(&bits, &state->getColonies()[0].customHouse, sizeof(uint16_t));
    assert(bits == Colonize::CUSTOM_HOUSE_DEFAULT_MASK);

    // 2. Custom House thresholds, keep-50, bid, drift, boycott bypass, unconditional spoilage
    auto& col = state->getColonies()[0];
    col.population = 1;
    col.stock[0] = 500;
    col.buildings.customHouse = 1;
    col.buildings.warehouse = 0; // Cap = 100
    col.stock[1] = 99;           // Checked (Sugar): below 100 -> NO export
    col.stock[5] = 150;          // Unchecked (Lumber, bit 5 == 0 in 0x1ED6): STILL spoils to 100!
    state->setGold(Colonize::Nation::English, 500);
    state->setEuroPrice(Colonize::Nation::English, Colonize::CargoType::Sugar, 6); // Bid 5
    state->setTaxRate(Colonize::Nation::English, 10);

    auto res1 = TurnSystem::advanceTurn(*state, gd);
    assert(col.stock[1] == 99);
    assert(col.stock[5] == 100);
    assert(state->getGold(Colonize::Nation::English) == 500);
    assert(hasAlertKind(res1, TurnAlertKind::WarehouseExceeded, "SPOIL1"));

    // Now Sugar >= 100 AND Boycotted -> Custom House exports 130 - 50 = 80 at bid 5, gross 400, 10% tax = 40, net = 360
    col.stock[1] = 130;
    state->setCargoBoycotted(Colonize::Nation::English, Colonize::CargoType::Sugar, true);
    auto res2 = TurnSystem::advanceTurn(*state, gd);
    assert(col.stock[1] == 50);
    assert(state->getGold(Colonize::Nation::English) == 860);
    assert(state->getTradeGold(Colonize::Nation::English, Colonize::CargoType::Sugar) == 400);
    assert(!res2.statusMessages.empty());

    // Volume drift: another 120 tons -> cumulative 200t drops English Sugar price from 6 -> 5
    col.stock[1] = 170; // exports 120
    TurnSystem::advanceTurn(*state, gd);
    assert(state->getEuroPrice(Colonize::Nation::English, Colonize::CargoType::Sugar) == 5);

    // 3. SPOIL2, SPOIL3, SPOIL4 coverage
    col.buildings.customHouse = 0;
    col.buildings.warehouse = 0; // Cap 100 -> 2 spoiled goods -> SPOIL2
    col.stock[2] = 120;
    col.stock[3] = 120;
    assert(hasAlertKind(TurnSystem::advanceTurn(*state, gd), TurnAlertKind::WarehouseExceeded, "SPOIL2"));

    col.buildings.warehouse = 2; // Cap 300 -> 1 spoiled good -> SPOIL3
    col.stock[2] = 320;
    assert(hasAlertKind(TurnSystem::advanceTurn(*state, gd), TurnAlertKind::WarehouseExceeded, "SPOIL3"));

    col.stock[2] = 320;
    col.stock[3] = 320; // 2 spoiled goods with expansion -> SPOIL4
    assert(hasAlertKind(TurnSystem::advanceTurn(*state, gd), TurnAlertKind::WarehouseExceeded, "SPOIL4"));

    // 4. @CARGOREADY0, @CARGOREADY1, @CARGOREADY2 using Savannah center tile (+Sugar each turn)
    Colonize::MapTile savannahTile{};
    savannahTile.full = 5; // Savannah produces Sugar on center tile automatically
    state->setTile(0, 20, 20, savannahTile);
    state->setReportNewCargosAvailableEnabled(true);

    col.buildings.warehouse = 1; // Cap = 200 -> crossing 100 emits CARGOREADY0
    col.stock[1] = 99;
    assert(hasAlertKind(TurnSystem::advanceTurn(*state, gd), TurnAlertKind::CargoReady, "CARGOREADY0"));

    col.buildings.warehouse = 0; // Cap = 100 -> hitting cap 100 emits CARGOREADY1
    col.stock[1] = 99;
    assert(hasAlertKind(TurnSystem::advanceTurn(*state, gd), TurnAlertKind::CargoReady, "CARGOREADY1"));

    col.buildings.warehouse = 2; // Cap = 300 -> hitting cap 300 emits CARGOREADY2
    col.stock[1] = 299;
    assert(hasAlertKind(TurnSystem::advanceTurn(*state, gd), TurnAlertKind::CargoReady, "CARGOREADY2"));

    state->setReportNewCargosAvailableEnabled(false);
    col.stock[1] = 299;
    assert(!hasAlertKind(TurnSystem::advanceTurn(*state, gd), TurnAlertKind::CargoReady));

    // 5. @NOMOREWAGONS: 1 colony, 1 existing wagon, colony finishing WagonTrain (proj 42)
    Colonize::UnitData w1{};
    w1.owner = 0;
    w1.type = static_cast<uint8_t>(Colonize::UnitType::WagonTrain);
    w1.x = 20;
    w1.y = 20;
    state->addUnit(w1);
    const size_t unitsBefore = state->getUnits().size();
    col.buildingInProduction = 42;
    col.hammers = 200;
    auto wagonRes = TurnSystem::advanceTurn(*state, gd);
    assert(hasAlertKind(wagonRes, TurnAlertKind::NoMoreWagons, "NOMOREWAGONS"));
    assert(state->getUnits().size() == unitsBefore);
    assert(col.buildingInProduction == 42);

    // 6. Mapboard L / U / O helpers
    const int wagonIdx = static_cast<int>(state->getUnits().size()) - 1;
    std::memset(col.stock, 0, sizeof(col.stock));
    state->setEuroPrice(Colonize::Nation::English, Colonize::CargoType::Ore, 4);
    state->setEuroPrice(Colonize::Nation::English, Colonize::CargoType::Silver, 18);
    col.stock[6] = 50;  // Ore (low value)
    col.stock[7] = 50;  // Silver (high value)
    col.stock[15] = 50; // Muskets (defense reserve: lowest load score, highest unload score)
    const int loadedCargo = TradeRouteSystem::autoLoadBestCargoAtColony(*state, gd, wagonIdx, 0);
    assert(loadedCargo == 7); // Loaded Silver first!
    assert(TradeRouteSystem::dumpCargoHoldOverboard(*state, gd, wagonIdx, 0));
    assert(state->getUnits()[wagonIdx].holdsOccupied == 0);

    state->getUnits()[wagonIdx].holdsOccupied = 2;
    state->getUnits()[wagonIdx].setCargoItem(0, 7);
    state->getUnits()[wagonIdx].cargoHold[0] = 50;
    state->getUnits()[wagonIdx].setCargoItem(1, 15);
    state->getUnits()[wagonIdx].cargoHold[1] = 50;
    assert(TradeRouteSystem::findBestHoldToUnloadAtColony(*state, gd, wagonIdx) == 1); // Unload Muskets first
    std::cout << "  passed.\n";
}

} // namespace

int main() {
    const auto gd = loadTestAssets();
    testSaveGameAndNibbles();
    testRouteCrudLimitsAndCleanup(gd);
    testReachabilityChecks();
    testAutomatedLandWagonRoute(gd);
    testAutomatedSeaEuropeRoute(gd);
    testCustomHouseSpoilageAndLogistics(gd);
    std::cout << "All Trade Route & Logistics tests passed!\n";
    return 0;
}
