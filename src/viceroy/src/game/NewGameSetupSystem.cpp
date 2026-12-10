#include "game/NewGameSetupSystem.h"
#include "game/FogOfWarSystem.h"
#include "game/MovementSystem.h"
#include "game/UnitActionSystem.h"

#include <algorithm>
#include <random>
#include <vector>

namespace Viceroy {

namespace {

int randRange(std::mt19937& rng, int lo, int hi) {
    if (hi <= lo) {
        return lo;
    }
    std::uniform_int_distribution<int> dist(lo, hi);
    return dist(rng);
}

} // namespace

void NewGameSetupSystem::initializeEconomyAndRecruits(
    GameState& state,
    const Colonize::GameData& gameData,
    std::optional<uint32_t> seed
) {
    std::mt19937 rng(seed.has_value() ? *seed : std::random_device{}());

    // 1. European Market Volumes (600..999) and Starting Commodity Prices (@CARGO)
    for (int c = 0; c < Colonize::NUM_CARGO_TYPES; ++c) {
        state.setEuropeMarketVolume(c, static_cast<int16_t>(randRange(rng, 600, 999)));

        const auto* cargoInfo = gameData.getCargoByIndex(c);
        const int price = cargoInfo
            ? randRange(rng, cargoInfo->startPriceLow, cargoInfo->startPriceHigh)
            : 4;
        const uint8_t clampedPrice = static_cast<uint8_t>(std::clamp(price, 1, 255));
        for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
            state.setEuroPrice(
                static_cast<Colonize::Nation>(n),
                static_cast<Colonize::CargoType>(c),
                clampedPrice
            );
        }
    }

    // 2. King's initial European war country (1..8)
    state.getHeader().kingWifeOrIndepCentury = 0;
    state.getHeader().kingWarOrIndepYearMod100 = static_cast<uint8_t>(randRange(rng, 1, 8));

    // 3. Initial European Dock Recruits & Founding Father Offer PRNG (@JOB)
    uint8_t farmerIdx = static_cast<uint8_t>(Colonize::Profession::ExpertFarmer);
    uint8_t carpenterIdx = static_cast<uint8_t>(Colonize::Profession::MasterCarpenter);
    uint8_t freeColonistIdx = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    uint8_t scoutIdx = static_cast<uint8_t>(Colonize::Profession::SeasonedScout);
    uint8_t missionaryIdx = static_cast<uint8_t>(Colonize::Profession::JesuitMissionary);
    uint8_t servantIdx = static_cast<uint8_t>(Colonize::Profession::IndenturedServant);
    uint8_t criminalIdx = static_cast<uint8_t>(Colonize::Profession::PettyCriminal);
    std::vector<uint8_t> recruitableSpecialists;

    const auto& professions = gameData.getProfessions();
    for (size_t i = 0; i < professions.size(); ++i) {
        const auto& p = professions[i];
        if (p.name == "Farmer") {
            farmerIdx = static_cast<uint8_t>(i);
        } else if (p.name == "Carpenter") {
            carpenterIdx = static_cast<uint8_t>(i);
        } else if (p.name == "Colonist") {
            freeColonistIdx = static_cast<uint8_t>(i);
        } else if (p.name == "Scout") {
            scoutIdx = static_cast<uint8_t>(i);
        } else if (p.name == "Missionary") {
            missionaryIdx = static_cast<uint8_t>(i);
        } else if (p.name == "Ind. Servant") {
            servantIdx = static_cast<uint8_t>(i);
        } else if (p.name == "Criminal") {
            criminalIdx = static_cast<uint8_t>(i);
        }
        if (p.europeCost > 0) {
            recruitableSpecialists.push_back(static_cast<uint8_t>(i));
        }
    }

    auto rollInitialRecruit = [&](bool allowSpecialists) -> uint8_t {
        const int roll = randRange(rng, 0, 99);
        if (allowSpecialists && !recruitableSpecialists.empty()) {
            if (roll < 20) {
                return criminalIdx;
            }
            if (roll < 45) {
                return servantIdx;
            }
            if (roll < 75) {
                return freeColonistIdx;
            }
            const int specIdx = randRange(rng, 0, static_cast<int>(recruitableSpecialists.size()) - 1);
            return recruitableSpecialists[static_cast<size_t>(specIdx)];
        }
        if (roll < 25) {
            return criminalIdx;
        }
        if (roll < 60) {
            return servantIdx;
        }
        return freeColonistIdx;
    };

    const int diffInt = static_cast<int>(state.getDifficulty());
    for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
        auto& nat = state.getNation(n);
        nat.fatherOfferState = static_cast<uint8_t>(randRange(rng, 1, 32));
        nat.fatherOfferOffset = static_cast<uint8_t>(randRange(rng, 0, 31));

        nat.recruit[0] = (diffInt >= 4) ? criminalIdx : servantIdx;
        nat.recruit[1] = rollInitialRecruit(diffInt < 3);
        nat.recruit[2] = rollInitialRecruit(true);

        if (state.getPlayerControl(n) == Colonize::PlayerControl::Human) {
            if (diffInt == static_cast<int>(Colonize::Difficulty::Discoverer)) {
                nat.recruit[0] = carpenterIdx;
                nat.recruit[1] = farmerIdx;
                nat.recruit[2] = scoutIdx;
            } else if (diffInt == static_cast<int>(Colonize::Difficulty::Explorer)) {
                nat.recruit[1] = farmerIdx;
                nat.recruit[2] = scoutIdx;
            }
        }

        if (n == static_cast<int>(Colonize::Nation::Spanish)) {
            nat.recruit[0] = missionaryIdx;
        }
    }
}

std::array<SDL_Point, Colonize::NUM_NATIONS> NewGameSetupSystem::assignStartingSeaLanes(
    GameState& state,
    bool isAmericaMap,
    std::optional<uint32_t> seed
) {
    std::mt19937 rng(seed.has_value() ? *seed : std::random_device{}());

    int humanNation = state.getHumanPlayerIndex();
    if (humanNation < 0 || humanNation >= Colonize::NUM_NATIONS) {
        humanNation = 0;
    }

    // Assign each European nation to a unique latitude band 0..3.
    // On Random World maps, the human player always starts in one of the middle bands {1, 2}.
    std::array<int, Colonize::NUM_NATIONS> bandOwner = {-1, -1, -1, -1};
    for (int i = 0; i < Colonize::NUM_NATIONS; ++i) {
        const int nation = (humanNation + i) % Colonize::NUM_NATIONS;
        const bool restrictToMiddle = (i == 0 && !isAmericaMap);
        std::uniform_int_distribution<int> dist(restrictToMiddle ? 1 : 0, restrictToMiddle ? 2 : 3);
        int band = dist(rng);
        while (bandOwner[band] >= 0) {
            band = dist(rng);
        }
        bandOwner[band] = nation;
    }

    std::array<SDL_Point, Colonize::NUM_NATIONS> result{};
    const int w = std::max(3, static_cast<int>(state.getMapWidth()));
    const int h = std::max(3, static_cast<int>(state.getMapHeight()));
    const int maxVisibleX = std::max(1, w - 2);
    const int maxVisibleY = std::max(1, h - 2);

    for (int band = 0; band < Colonize::NUM_NATIONS; ++band) {
        const int nation = bandOwner[band];
        int y = std::clamp((h / 5) * (band + 1), 1, maxVisibleY);
        int x = maxVisibleX;

        if (MovementSystem::isSeaLane(state, x, y)) {
            while (x > 2 && MovementSystem::isSeaLane(state, x, y)) {
                --x;
            }
            x = std::min(maxVisibleX, x + 1);
        } else {
            const SDL_Point fallback = MovementSystem::findHighSeasArrivalTile(state, nation, x, y);
            x = std::clamp(fallback.x, 1, maxVisibleX);
            y = std::clamp(fallback.y, 1, maxVisibleY);
        }

        state.setLastSeaLane(
            static_cast<Colonize::Nation>(nation),
            static_cast<uint16_t>(x),
            static_cast<uint16_t>(y)
        );
        result[nation] = SDL_Point{x, y};
    }

    return result;
}

int NewGameSetupSystem::initializeStartingExpeditions(
    GameState& state,
    const Colonize::GameData& gameData,
    bool isAmericaMap,
    std::optional<uint32_t> seed
) {
    initializeEconomyAndRecruits(
        state,
        gameData,
        seed.has_value() ? std::optional<uint32_t>(*seed ^ 0x9E3779B9u) : std::nullopt
    );
    const auto lanes = assignStartingSeaLanes(state, isAmericaMap, seed);
    const int diffInt = static_cast<int>(state.getDifficulty());
    int humanShipIdx = -1;

    for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
        if (state.getPlayerControl(n) == Colonize::PlayerControl::Withdrawn) {
            continue;
        }

        const bool isHuman = (state.getPlayerControl(n) == Colonize::PlayerControl::Human);
        const uint16_t laneX = static_cast<uint16_t>(lanes[n].x);
        const uint16_t laneY = static_cast<uint16_t>(lanes[n].y);

        // 1. Create nation's starting ship (Merchantman for Dutch, Caravel for others)
        Colonize::UnitData ship{};
        ship.type = (n == static_cast<int>(Colonize::Nation::Dutch))
            ? static_cast<uint8_t>(Colonize::UnitType::Merchantman)
            : static_cast<uint8_t>(Colonize::UnitType::Caravel);
        ship.owner = static_cast<uint8_t>(n);
        ship.order = UnitActionSystem::kOrderNone;
        ship.moves = 0;
        ship.holdsOccupied = 0;
        ship.profession = 0;
        ship.homeSettlementIdx = -1;
        ship.aiRole = 'X';
        ship.lastMoveDir = 8;
        ship.setGotoTarget(static_cast<uint16_t>(laneX), static_cast<uint16_t>(laneY));
        ship.setEuropeTransitState(Colonize::EuropeTransitState::ExpectedSoonInAmerica, static_cast<uint8_t>(n));
        ship.setTransitTurns(1);

        const int shipIdx = state.addUnit(ship);
        if (shipIdx < 0) {
            continue;
        }

        // 2. Create Pioneer with 100 tools (Hardy Pioneer for France)
        Colonize::UnitData pioneer{};
        pioneer.type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
        pioneer.owner = static_cast<uint8_t>(n);
        pioneer.cargoHold[5] = 100;
        pioneer.profession = (n == static_cast<int>(Colonize::Nation::French))
            ? static_cast<uint8_t>(Colonize::Profession::HardyPioneer)
            : static_cast<uint8_t>(Colonize::Profession::FreeColonist);
        pioneer.order = UnitActionSystem::kOrderSentry;
        pioneer.moves = 0;
        pioneer.homeSettlementIdx = -1;
        pioneer.aiRole = 'X';
        pioneer.lastMoveDir = 8;
        pioneer.setGotoTarget(static_cast<uint16_t>(laneX), static_cast<uint16_t>(laneY));
        pioneer.setEuropeTransitState(Colonize::EuropeTransitState::ExpectedSoonInAmerica, static_cast<uint8_t>(n));

        const int pioneerIdx = state.addUnit(pioneer);
        if (pioneerIdx >= 0) {
            MovementSystem::boardUnitOntoShip(state, gameData, pioneerIdx, shipIdx);
        }

        // 3. Create Soldier (Veteran Soldier for Discoverer/Explorer human or Spain at any difficulty)
        Colonize::UnitData soldier{};
        soldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
        soldier.owner = static_cast<uint8_t>(n);
        const bool veteranForEasyHuman = isHuman && (diffInt <= static_cast<int>(Colonize::Difficulty::Explorer));
        const bool isSpanish = (n == static_cast<int>(Colonize::Nation::Spanish));
        soldier.profession = (veteranForEasyHuman || isSpanish)
            ? static_cast<uint8_t>(Colonize::Profession::VeteranSoldier)
            : static_cast<uint8_t>(Colonize::Profession::FreeColonist);
        soldier.order = UnitActionSystem::kOrderSentry;
        soldier.moves = 0;
        soldier.homeSettlementIdx = -1;
        soldier.aiRole = 'X';
        soldier.lastMoveDir = 8;
        soldier.setGotoTarget(static_cast<uint16_t>(laneX), static_cast<uint16_t>(laneY));
        soldier.setEuropeTransitState(Colonize::EuropeTransitState::ExpectedSoonInAmerica, static_cast<uint8_t>(n));

        const int soldierIdx = state.addUnit(soldier);
        if (soldierIdx >= 0) {
            MovementSystem::boardUnitOntoShip(state, gameData, soldierIdx, shipIdx);
        }

        // 4. Immediately land the human nation's ship on Turn 0 and reveal ordinary 3x3 FoW
        if (isHuman) {
            const SDL_Point arrival = MovementSystem::findHighSeasArrivalTile(state, n, laneX, laneY);
            const auto contained = MovementSystem::getContainedUnits(state, gameData, shipIdx);

            if (auto* shipPtr = state.getUnit(shipIdx)) {
                shipPtr->setMapPosition(static_cast<uint16_t>(arrival.x), static_cast<uint16_t>(arrival.y));
                shipPtr->moves = 0;
                shipPtr->setTransitTurns(0);
            }

            for (int passengerIdx : contained) {
                if (auto* passenger = state.getUnit(passengerIdx)) {
                    passenger->setMapPosition(static_cast<uint16_t>(arrival.x), static_cast<uint16_t>(arrival.y));
                }
            }

            state.updateUnitLayer1Bit(arrival.x, arrival.y);
            FogOfWarSystem::revealTilesAround(state, gameData, shipIdx);
            state.setActiveUnitIndex(shipIdx);
            state.setActiveUnitMapPosition(static_cast<uint16_t>(arrival.x), static_cast<uint16_t>(arrival.y));
            state.setViewport(arrival.x, arrival.y);
            humanShipIdx = shipIdx;
        }
    }

    state.markDosStatsDirty();
    state.refreshDosSummaryTables(&gameData);
    return humanShipIdx;
}

} // namespace Viceroy
