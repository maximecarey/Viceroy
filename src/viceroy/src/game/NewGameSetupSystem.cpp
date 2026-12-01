#include "game/NewGameSetupSystem.h"
#include "game/FogOfWarSystem.h"
#include "game/MovementSystem.h"
#include "game/UnitActionSystem.h"

#include <algorithm>
#include <random>

namespace Viceroy {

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
            static_cast<uint8_t>(x),
            static_cast<uint8_t>(y)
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
    const auto lanes = assignStartingSeaLanes(state, isAmericaMap, seed);
    const int diffInt = static_cast<int>(state.getDifficulty());
    int humanShipIdx = -1;

    for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
        if (state.getPlayerControl(n) == Colonize::PlayerControl::Withdrawn) {
            continue;
        }

        const bool isHuman = (state.getPlayerControl(n) == Colonize::PlayerControl::Human);
        const uint8_t laneX = static_cast<uint8_t>(lanes[n].x);
        const uint8_t laneY = static_cast<uint8_t>(lanes[n].y);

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
        ship.setGotoTarget(laneX, laneY);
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
        pioneer.setGotoTarget(laneX, laneY);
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
        soldier.setGotoTarget(laneX, laneY);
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
                shipPtr->x = static_cast<uint8_t>(arrival.x);
                shipPtr->y = static_cast<uint8_t>(arrival.y);
                shipPtr->moves = 0;
                shipPtr->setTransitTurns(0);
            }

            for (int passengerIdx : contained) {
                if (auto* passenger = state.getUnit(passengerIdx)) {
                    passenger->x = static_cast<uint8_t>(arrival.x);
                    passenger->y = static_cast<uint8_t>(arrival.y);
                }
            }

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
