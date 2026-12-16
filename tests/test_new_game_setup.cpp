#include <algorithm>
#include <array>
#include <cassert>
#include <iostream>
#include <set>
#include <vector>

#include "colonize/GameData.h"
#include "colonize/Map.h"
#include "colonize/SaveGame.h"
#include "game/FogOfWarSystem.h"
#include "game/GameState.h"
#include "game/MovementSystem.h"
#include "game/NewGameSetupSystem.h"
#include "game/TurnSystem.h"
#include "game/UnitActionSystem.h"
#include "TestFixturePaths.h"

namespace {

std::unique_ptr<Viceroy::GameState> createAmericaGame(
    const Colonize::GameData& gameData,
    Colonize::Difficulty difficulty,
    Colonize::Nation nation
) {
    auto state = Viceroy::GameState::createNewGame(difficulty, nation, "Tester");
    state->setGameData(&gameData);
    Colonize::Map americaMap;
    assert(americaMap.load(ViceroyTest::getAssetPath("AMER2.MP")));
    state->getHeader().isRandomMap = 0;
    state->setMapData(americaMap.toSaveGameMapData());
    state->recomputeTailConnectivity();
    return state;
}

bool isValidAmer2BandTile(int x, int y) {
    return (x == 37 && y == 14) ||
           (x == 47 && y == 28) ||
           (x == 56 && y == 42) ||
           (x == 51 && y == 56);
}

void test_america_starting_expedition_england_discoverer() {
    Colonize::GameData gameData;
    assert(gameData.load(ViceroyTest::getAssetsDirString()));

    auto state = createAmericaGame(gameData, Colonize::Difficulty::Discoverer, Colonize::Nation::English);
    const int shipIdx = Viceroy::NewGameSetupSystem::initializeStartingExpeditions(
        *state, gameData, true, 42u);

    assert(shipIdx >= 0);
    assert(state->getUnits().size() == 12);
    assert(state->getActiveUnitIndex() == shipIdx);

    const auto* ship = state->getUnit(shipIdx);
    assert(ship != nullptr);
    assert(ship->owner == static_cast<uint8_t>(Colonize::Nation::English));
    assert(ship->type == static_cast<uint8_t>(Colonize::UnitType::Caravel));
    assert(ship->order == Viceroy::UnitActionSystem::kOrderNone);
    assert(ship->moves == 0);
    assert(ship->holdsOccupied == 0);
    assert(!ship->isInEuropeOrTransit());
    assert(isValidAmer2BandTile(ship->x, ship->y));
    assert(state->getActiveUnitMapX() == ship->x);
    assert(state->getActiveUnitMapY() == ship->y);
    assert(state->getViewportX() == ship->x);
    assert(state->getViewportY() == ship->y);

    auto contained = Viceroy::MovementSystem::getContainedUnits(*state, gameData, shipIdx);
    assert(contained.size() == 2);

    bool foundPioneer = false;
    bool foundSoldier = false;
    for (int idx : contained) {
        const auto* u = state->getUnit(idx);
        assert(u != nullptr);
        assert(u->owner == ship->owner);
        assert(u->x == ship->x && u->y == ship->y);
        assert(u->order == Viceroy::UnitActionSystem::kOrderSentry);
        if (u->type == static_cast<uint8_t>(Colonize::UnitType::Pioneer)) {
            foundPioneer = true;
            assert(u->cargoHold[5] == 100);
            assert(u->profession == static_cast<uint8_t>(Colonize::Profession::FreeColonist));
        } else if (u->type == static_cast<uint8_t>(Colonize::UnitType::Soldier)) {
            foundSoldier = true;
            assert(u->profession == static_cast<uint8_t>(Colonize::Profession::VeteranSoldier));
        }
    }
    assert(foundPioneer && foundSoldier);

    // Check AI nations start in ExpectedSoonInAmerica with their nation-specific units
    for (int n = 1; n < Colonize::NUM_NATIONS; ++n) {
        int aiShipIdx = -1;
        for (size_t i = 0; i < state->getUnits().size(); ++i) {
            const auto& u = state->getUnits()[i];
            if (u.owner == n && Viceroy::MovementSystem::isNavalUnit(gameData, u.type)) {
                aiShipIdx = static_cast<int>(i);
                break;
            }
        }
        assert(aiShipIdx >= 0);
        const auto* aiShip = state->getUnit(aiShipIdx);
        assert(aiShip->getEuropeTransitState() == Colonize::EuropeTransitState::ExpectedSoonInAmerica);
        if (n == static_cast<int>(Colonize::Nation::Dutch)) {
            assert(aiShip->type == static_cast<uint8_t>(Colonize::UnitType::Merchantman));
        } else {
            assert(aiShip->type == static_cast<uint8_t>(Colonize::UnitType::Caravel));
        }

        auto aiPassengers = Viceroy::MovementSystem::getContainedUnits(*state, gameData, aiShipIdx);
        assert(aiPassengers.size() == 2);
        bool aiHasPioneer = false;
        bool aiHasSoldier = false;
        for (int pIdx : aiPassengers) {
            const auto* pu = state->getUnit(pIdx);
            assert(pu->order == Viceroy::UnitActionSystem::kOrderSentry);
            assert(pu->getEuropeTransitState() == Colonize::EuropeTransitState::ExpectedSoonInAmerica);
            if (pu->type == static_cast<uint8_t>(Colonize::UnitType::Pioneer)) {
                aiHasPioneer = true;
                assert(pu->cargoHold[5] == 100);
                if (n == static_cast<int>(Colonize::Nation::French)) {
                    assert(pu->profession == static_cast<uint8_t>(Colonize::Profession::HardyPioneer));
                } else {
                    assert(pu->profession == static_cast<uint8_t>(Colonize::Profession::FreeColonist));
                }
            } else if (pu->type == static_cast<uint8_t>(Colonize::UnitType::Soldier)) {
                aiHasSoldier = true;
                if (n == static_cast<int>(Colonize::Nation::Spanish)) {
                    assert(pu->profession == static_cast<uint8_t>(Colonize::Profession::VeteranSoldier));
                } else {
                    assert(pu->profession == static_cast<uint8_t>(Colonize::Profession::FreeColonist));
                }
            }
        }
        assert(aiHasPioneer && aiHasSoldier);
    }

    std::cout << "[PASS] test_america_starting_expedition_england_discoverer\n";
}

void test_dutch_starts_with_merchantman() {
    Colonize::GameData gameData;
    assert(gameData.load(ViceroyTest::getAssetsDirString()));

    auto state = createAmericaGame(gameData, Colonize::Difficulty::Conquistador, Colonize::Nation::Dutch);
    const int shipIdx = Viceroy::NewGameSetupSystem::initializeStartingExpeditions(
        *state, gameData, true, 99u);

    assert(shipIdx >= 0);
    const auto* ship = state->getUnit(shipIdx);
    assert(ship != nullptr);
    assert(ship->owner == static_cast<uint8_t>(Colonize::Nation::Dutch));
    assert(ship->type == static_cast<uint8_t>(Colonize::UnitType::Merchantman));
    const auto* shipInfo = gameData.getUnitByIndex(ship->type);
    assert(shipInfo != nullptr && shipInfo->cargo == 4);
    assert(!ship->isInEuropeOrTransit());
    assert(isValidAmer2BandTile(ship->x, ship->y));

    auto contained = Viceroy::MovementSystem::getContainedUnits(*state, gameData, shipIdx);
    assert(contained.size() == 2);
    for (int idx : contained) {
        const auto* u = state->getUnit(idx);
        assert(u->order == Viceroy::UnitActionSystem::kOrderSentry);
        if (u->type == static_cast<uint8_t>(Colonize::UnitType::Pioneer)) {
            assert(u->cargoHold[5] == 100);
        }
    }

    std::cout << "[PASS] test_dutch_starts_with_merchantman\n";
}

void test_soldier_veteran_difficulty_and_spain_rules() {
    Colonize::GameData gameData;
    assert(gameData.load(ViceroyTest::getAssetsDirString()));

    auto findSoldierProf = [&](Colonize::Difficulty diff, Colonize::Nation humanNation, Colonize::Nation checkNation) {
        auto state = createAmericaGame(gameData, diff, humanNation);
        Viceroy::NewGameSetupSystem::initializeStartingExpeditions(*state, gameData, true, 7u);
        for (const auto& u : state->getUnits()) {
            if (u.owner == static_cast<uint8_t>(checkNation) &&
                u.type == static_cast<uint8_t>(Colonize::UnitType::Soldier)) {
                return u.profession;
            }
        }
        assert(false && "Soldier not found");
        return uint8_t{0};
    };

    auto findPioneerProf = [&](Colonize::Difficulty diff, Colonize::Nation humanNation, Colonize::Nation checkNation) {
        auto state = createAmericaGame(gameData, diff, humanNation);
        Viceroy::NewGameSetupSystem::initializeStartingExpeditions(*state, gameData, true, 7u);
        for (const auto& u : state->getUnits()) {
            if (u.owner == static_cast<uint8_t>(checkNation) &&
                u.type == static_cast<uint8_t>(Colonize::UnitType::Pioneer)) {
                return u.profession;
            }
        }
        assert(false && "Pioneer not found");
        return uint8_t{0};
    };

    const uint8_t vet = static_cast<uint8_t>(Colonize::Profession::VeteranSoldier);
    const uint8_t freeCol = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    const uint8_t hardy = static_cast<uint8_t>(Colonize::Profession::HardyPioneer);

    // Human English Soldier: Veteran on Discoverer/Explorer, FreeColonist on Conquistador/Governor/Viceroy
    assert(findSoldierProf(Colonize::Difficulty::Discoverer, Colonize::Nation::English, Colonize::Nation::English) == vet);
    assert(findSoldierProf(Colonize::Difficulty::Explorer, Colonize::Nation::English, Colonize::Nation::English) == vet);
    assert(findSoldierProf(Colonize::Difficulty::Conquistador, Colonize::Nation::English, Colonize::Nation::English) == freeCol);
    assert(findSoldierProf(Colonize::Difficulty::Governor, Colonize::Nation::English, Colonize::Nation::English) == freeCol);
    assert(findSoldierProf(Colonize::Difficulty::Viceroy, Colonize::Nation::English, Colonize::Nation::English) == freeCol);

    // Spain always gets VeteranSoldier (human and AI), even on Viceroy
    assert(findSoldierProf(Colonize::Difficulty::Viceroy, Colonize::Nation::Spanish, Colonize::Nation::Spanish) == vet);
    assert(findSoldierProf(Colonize::Difficulty::Viceroy, Colonize::Nation::English, Colonize::Nation::Spanish) == vet);

    // France always gets HardyPioneer (human and AI), even on Viceroy
    assert(findPioneerProf(Colonize::Difficulty::Viceroy, Colonize::Nation::French, Colonize::Nation::French) == hardy);
    assert(findPioneerProf(Colonize::Difficulty::Viceroy, Colonize::Nation::English, Colonize::Nation::French) == hardy);

    std::cout << "[PASS] test_soldier_veteran_difficulty_and_spain_rules\n";
}

void test_initial_fog_of_war_reveal() {
    Colonize::GameData gameData;
    assert(gameData.load(ViceroyTest::getAssetsDirString()));

    auto state = createAmericaGame(gameData, Colonize::Difficulty::Conquistador, Colonize::Nation::English);
    const int shipIdx = Viceroy::NewGameSetupSystem::initializeStartingExpeditions(
        *state, gameData, true, 123u);
    const auto* ship = state->getUnit(shipIdx);
    assert(ship != nullptr);

    int revealedCount = 0;
    for (int y = 0; y < state->getMapHeight(); ++y) {
        for (int x = 0; x < state->getMapWidth(); ++x) {
            const int dx = std::abs(x - static_cast<int>(ship->x));
            const int dy = std::abs(y - static_cast<int>(ship->y));
            const bool vis = Viceroy::FogOfWarSystem::isTileVisible(*state, 0, x, y);
            if (dx <= 1 && dy <= 1) {
                assert(vis);
                ++revealedCount;
            } else {
                assert(!vis);
            }
        }
    }
    assert(revealedCount == 9);
    assert(!Viceroy::FogOfWarSystem::isTileVisible(*state, 0, ship->x - 2, ship->y));

    // AI nations have 0 revealed tiles before Turn 1
    for (int n = 1; n < Colonize::NUM_NATIONS; ++n) {
        for (int y = 0; y < state->getMapHeight(); ++y) {
            for (int x = 0; x < state->getMapWidth(); ++x) {
                assert(!Viceroy::FogOfWarSystem::isTileVisible(*state, n, x, y));
            }
        }
    }

    std::cout << "[PASS] test_initial_fog_of_war_reveal\n";
}

void test_ai_starting_ships_arrive_on_turn_advance() {
    Colonize::GameData gameData;
    assert(gameData.load(ViceroyTest::getAssetsDirString()));

    auto state = createAmericaGame(gameData, Colonize::Difficulty::Conquistador, Colonize::Nation::English);
    Viceroy::NewGameSetupSystem::initializeStartingExpeditions(*state, gameData, true, 555u);

    Viceroy::TurnSystem::advanceTurn(*state, gameData, nullptr, true, false);

    std::set<int> arrivedYs;
    for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
        int shipIdx = -1;
        for (size_t i = 0; i < state->getUnits().size(); ++i) {
            const auto& u = state->getUnits()[i];
            if (u.owner == n && Viceroy::MovementSystem::isNavalUnit(gameData, u.type)) {
                shipIdx = static_cast<int>(i);
                break;
            }
        }
        assert(shipIdx >= 0);
        const auto* ship = state->getUnit(shipIdx);
        assert(!ship->isInEuropeOrTransit());
        assert(isValidAmer2BandTile(ship->x, ship->y));
        arrivedYs.insert(ship->y);

        auto passengers = Viceroy::MovementSystem::getContainedUnits(*state, gameData, shipIdx);
        assert(passengers.size() == 2);
        for (int pIdx : passengers) {
            const auto* pu = state->getUnit(pIdx);
            assert(pu->x == ship->x && pu->y == ship->y);
            assert(pu->order == Viceroy::UnitActionSystem::kOrderSentry);
        }

        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                assert(Viceroy::FogOfWarSystem::isTileVisible(*state, n, ship->x + dx, ship->y + dy));
            }
        }
    }
    assert(arrivedYs.size() == 4);

    std::cout << "[PASS] test_ai_starting_ships_arrive_on_turn_advance\n";
}

void test_random_world_middle_band_and_empty_ocean_fallback() {
    Colonize::GameData gameData;
    assert(gameData.load(ViceroyTest::getAssetsDirString()));

    for (uint32_t seed = 1; seed <= 20; ++seed) {
        // 1. Random world with eastern Sea Lanes (using AMER2.MP geometry under isAmericaMap = false)
        auto stateWithSeaLanes = createAmericaGame(gameData, Colonize::Difficulty::Explorer, Colonize::Nation::French);
        stateWithSeaLanes->getHeader().isRandomMap = 1;
        const int shipIdx = Viceroy::NewGameSetupSystem::initializeStartingExpeditions(
            *stateWithSeaLanes, gameData, false, seed);
        const auto* humanShip = stateWithSeaLanes->getUnit(shipIdx);
        assert(humanShip != nullptr);
        const int h = stateWithSeaLanes->getMapHeight();
        const int band1Y = (h / 5) * 2; // 28
        const int band2Y = (h / 5) * 3; // 42
        assert(humanShip->y == band1Y || humanShip->y == band2Y);

        std::set<int> laneYs;
        for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
            laneYs.insert(stateWithSeaLanes->getLastSeaLaneY(static_cast<Colonize::Nation>(n)));
        }
        assert(laneYs.size() == 4);

        // 2. Placeholder empty ocean map (no Sea Lanes)
        auto emptyOcean = Viceroy::GameState::createNewGame(
            Colonize::Difficulty::Discoverer, Colonize::Nation::Dutch, "De Ruyter");
        emptyOcean->setGameData(&gameData);
        emptyOcean->getHeader().isRandomMap = 1;
        const int emptyShipIdx = Viceroy::NewGameSetupSystem::initializeStartingExpeditions(
            *emptyOcean, gameData, false, seed);
        const auto* emptyShip = emptyOcean->getUnit(emptyShipIdx);
        assert(emptyShip != nullptr);
        assert(emptyShip->type == static_cast<uint8_t>(Colonize::UnitType::Merchantman));
        assert(emptyShip->x >= 1 && emptyShip->x <= emptyOcean->getMapWidth() - 2);
        assert(emptyShip->y == band1Y || emptyShip->y == band2Y);
        assert(Viceroy::FogOfWarSystem::isTileVisible(
            *emptyOcean, static_cast<int>(Colonize::Nation::Dutch), emptyShip->x, emptyShip->y));
    }

    std::cout << "[PASS] test_random_world_middle_band_and_empty_ocean_fallback\n";
}

void test_authentic_ref_and_starting_gold_by_difficulty() {
    struct ExpectedStart {
        Colonize::Difficulty diff;
        uint32_t humanGold;
        uint16_t regulars;
        uint16_t cavalry;
        uint16_t manOfWar;
        uint16_t artillery;
    };
    const ExpectedStart cases[] = {
        {Colonize::Difficulty::Discoverer,   1000, 15,  5, 2,  2},
        {Colonize::Difficulty::Explorer,      300, 23, 10, 5,  8},
        {Colonize::Difficulty::Conquistador,    0, 31, 15, 8, 14},
        {Colonize::Difficulty::Governor,        0, 39, 20, 11, 20},
        {Colonize::Difficulty::Viceroy,         0, 47, 25, 14, 26},
    };

    for (const auto& c : cases) {
        auto state = Viceroy::GameState::createNewGame(c.diff, Colonize::Nation::French, "Frontenac");
        assert(state->getGold(Colonize::Nation::French) == c.humanGold);
        for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
            if (n != static_cast<int>(Colonize::Nation::French)) {
                assert(state->getGold(static_cast<Colonize::Nation>(n)) == 0);
            }
        }
        assert(state->getExpeditionaryForce(0) == c.regulars);
        assert(state->getExpeditionaryForce(1) == c.cavalry);
        assert(state->getExpeditionaryForce(2) == c.manOfWar);
        assert(state->getExpeditionaryForce(3) == c.artillery);
    }

    std::cout << "[PASS] test_authentic_ref_and_starting_gold_by_difficulty\n";
}

void test_data_driven_euro_prices_and_market_volumes() {
    Colonize::GameData gameData;
    assert(gameData.load(ViceroyTest::getAssetsDirString()));

    for (uint32_t seed = 10; seed <= 30; ++seed) {
        auto state = createAmericaGame(gameData, Colonize::Difficulty::Conquistador, Colonize::Nation::English);
        Viceroy::NewGameSetupSystem::initializeEconomyAndRecruits(*state, gameData, seed);

        for (int c = 0; c < Colonize::NUM_CARGO_TYPES; ++c) {
            const int16_t vol = state->getEuropeMarketVolume(c);
            assert(vol >= 600 && vol <= 999);

            const auto* cargoInfo = gameData.getCargoByIndex(c);
            assert(cargoInfo != nullptr);
            const uint8_t p0 = state->getEuroPrice(Colonize::Nation::English, static_cast<Colonize::CargoType>(c));
            assert(p0 >= cargoInfo->startPriceLow && p0 <= cargoInfo->startPriceHigh);
            for (int n = 1; n < Colonize::NUM_NATIONS; ++n) {
                assert(state->getEuroPrice(static_cast<Colonize::Nation>(n), static_cast<Colonize::CargoType>(c)) == p0);
            }
        }

        assert(state->getHeader().kingWifeOrIndepCentury == 0);
        assert(state->getHeader().kingWarOrIndepYearMod100 >= 1 &&
               state->getHeader().kingWarOrIndepYearMod100 <= 8);
    }

    std::cout << "[PASS] test_data_driven_euro_prices_and_market_volumes\n";
}

void test_initial_dock_recruits_and_father_prng() {
    Colonize::GameData gameData;
    assert(gameData.load(ViceroyTest::getAssetsDirString()));

    auto findJobIndex = [&](const char* jobName) -> uint8_t {
        const auto& profs = gameData.getProfessions();
        for (size_t i = 0; i < profs.size(); ++i) {
            if (profs[i].name == jobName) {
                return static_cast<uint8_t>(i);
            }
        }
        assert(false && "Expected job in NAMES.TXT @JOB");
        return 0;
    };

    const uint8_t farmer = findJobIndex("Farmer");
    const uint8_t carpenter = findJobIndex("Carpenter");
    const uint8_t scout = findJobIndex("Scout");
    const uint8_t missionary = findJobIndex("Missionary");
    const uint8_t servant = findJobIndex("Ind. Servant");
    const uint8_t criminal = findJobIndex("Criminal");

    // Discoverer Human (English): [Carpenter, Farmer, Scout]; Spain slot 0 = Missionary
    {
        auto s1 = createAmericaGame(gameData, Colonize::Difficulty::Discoverer, Colonize::Nation::English);
        auto s2 = createAmericaGame(gameData, Colonize::Difficulty::Discoverer, Colonize::Nation::English);
        Viceroy::NewGameSetupSystem::initializeEconomyAndRecruits(*s1, gameData, 999u);
        Viceroy::NewGameSetupSystem::initializeEconomyAndRecruits(*s2, gameData, 999u);

        assert(s1->getRecruit(Colonize::Nation::English, 0) == carpenter);
        assert(s1->getRecruit(Colonize::Nation::English, 1) == farmer);
        assert(s1->getRecruit(Colonize::Nation::English, 2) == scout);
        assert(s1->getRecruit(Colonize::Nation::Spanish, 0) == missionary);
        assert(s1->getRecruit(Colonize::Nation::French, 0) == servant);

        for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
            const auto& nat1 = s1->getNation(n);
            const auto& nat2 = s2->getNation(n);
            assert(nat1.fatherOfferState >= 1 && nat1.fatherOfferState <= 32);
            assert(nat1.fatherOfferOffset <= 31);
            assert(nat1.fatherOfferState == nat2.fatherOfferState);
            assert(nat1.fatherOfferOffset == nat2.fatherOfferOffset);
            for (int k = 0; k < 3; ++k) {
                assert(nat1.recruit[k] == nat2.recruit[k]);
            }
        }
    }

    // Explorer Human (Dutch): [Servant, Farmer, Scout]
    {
        auto state = createAmericaGame(gameData, Colonize::Difficulty::Explorer, Colonize::Nation::Dutch);
        Viceroy::NewGameSetupSystem::initializeEconomyAndRecruits(*state, gameData, 42u);
        assert(state->getRecruit(Colonize::Nation::Dutch, 0) == servant);
        assert(state->getRecruit(Colonize::Nation::Dutch, 1) == farmer);
        assert(state->getRecruit(Colonize::Nation::Dutch, 2) == scout);
        assert(state->getRecruit(Colonize::Nation::Spanish, 0) == missionary);
    }

    // Viceroy Human (English): slot 0 = Criminal for non-Spain, Missionary for Spain
    {
        auto state = createAmericaGame(gameData, Colonize::Difficulty::Viceroy, Colonize::Nation::English);
        Viceroy::NewGameSetupSystem::initializeEconomyAndRecruits(*state, gameData, 77u);
        assert(state->getRecruit(Colonize::Nation::English, 0) == criminal);
        assert(state->getRecruit(Colonize::Nation::French, 0) == criminal);
        assert(state->getRecruit(Colonize::Nation::Spanish, 0) == missionary);
    }

    std::cout << "[PASS] test_initial_dock_recruits_and_father_prng\n";
}

} // namespace

int main() {
    test_america_starting_expedition_england_discoverer();
    test_dutch_starts_with_merchantman();
    test_soldier_veteran_difficulty_and_spain_rules();
    test_initial_fog_of_war_reveal();
    test_ai_starting_ships_arrive_on_turn_advance();
    test_random_world_middle_band_and_empty_ocean_fallback();
    test_authentic_ref_and_starting_gold_by_difficulty();
    test_data_driven_euro_prices_and_market_volumes();
    test_initial_dock_recruits_and_father_prng();
    std::cout << "\nAll new game setup tests passed!\n";
    return 0;
}
