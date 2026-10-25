#include "game/TurnSystem.h"
#include "game/UnitActionSystem.h"
#include "game/MovementSystem.h"
#include "game/FogOfWarSystem.h"
#include "models/Colony.h"
#include <algorithm>

namespace Viceroy {

void TurnSystem::advanceCalendar(GameState& state) {
    auto& header = state.getHeader();
    header.turn++;
    if (header.year < 1600) {
        header.autumn = 0;
        header.year++;
    } else {
        if (header.autumn) {
            header.autumn = 0;
            header.year++;
        } else {
            header.autumn = 1;
        }
    }
}

bool TurnSystem::isGameOver(const GameState& state) {
    const uint16_t year = state.getYear();
    if (year >= 1850) {
        return true;
    }
    // Normal cutoff at 1800 (turn 508)
    if (year >= 1800) {
        return true;
    }
    return false;
}

bool TurnSystem::hasMovableUnits(const GameState& state, const Colonize::GameData* /*gameData*/) {
    const auto& units = state.getUnits();
    for (int i = 0; i < static_cast<int>(units.size()); ++i) {
        if (UnitActionSystem::isUnitMovable(state, i)) {
            return true;
        }
    }
    return false;
}

static void applyBuildingUpgrade(Colonize::BuildingFlags& b, int buildingIndex) {
    switch (buildingIndex) {
        case 0: b.stockade = 1; break;
        case 1: b.stockade = 2; break;
        case 2: b.stockade = 3; break;
        case 3: b.armory = 1; break;
        case 4: b.armory = 2; break;
        case 5: b.armory = 3; break;
        case 6: b.docks = 1; break;
        case 7: b.docks = 2; break;
        case 8: b.docks = 3; break;
        case 9: b.townHall = 1; break;
        case 10: b.townHall = 2; break;
        case 11: b.townHall = 3; break;
        case 12: b.schoolhouse = 1; break;
        case 13: b.schoolhouse = 2; break;
        case 14: b.schoolhouse = 3; break;
        case 15: b.warehouse = 1; break;
        case 16: b.warehouse = 2; break;
        case 17: b.stables = 1; break;
        case 18: b.customHouse = 1; break;
        case 19: b.printingPress = 1; break;
        case 20: b.printingPress = 2; break;
        case 21: b.weaversHouse = 1; break;
        case 22: b.weaversHouse = 2; break;
        case 23: b.weaversHouse = 3; break;
        case 24: b.tobacconistsHouse = 1; break;
        case 25: b.tobacconistsHouse = 2; break;
        case 26: b.tobacconistsHouse = 3; break;
        case 27: b.rumDistillersHouse = 1; break;
        case 28: b.rumDistillersHouse = 2; break;
        case 29: b.rumDistillersHouse = 3; break;
        case 30: b.capitol = 1; break;
        case 31: b.capitol = 2; break;
        case 32: b.furTradersHouse = 1; break;
        case 33: b.furTradersHouse = 2; break;
        case 34: b.furTradersHouse = 3; break;
        case 35: b.carpentersShop = 1; break;
        case 36: b.carpentersShop = 2; break;
        case 37: b.church = 1; break;
        case 38: b.church = 2; break;
        case 39: b.blacksmithsHouse = 1; break;
        case 40: b.blacksmithsHouse = 2; break;
        case 41: b.blacksmithsHouse = 3; break;
        default: break;
    }
}

TurnExecutionResult TurnSystem::advanceTurn(
    GameState& state,
    const Colonize::GameData& gameData
) {
    TurnExecutionResult result;
    const int humanNation = state.getHumanPlayerIndex();

    // 1. Process colony turn production, growth, starvation, spoilage, and construction
    auto& colonies = state.getColonies();
    for (size_t cIdx = 0; cIdx < colonies.size(); ++cIdx) {
        auto& col = colonies[cIdx];
        const bool isHumanColony = (humanNation >= 0 && col.nation == static_cast<uint8_t>(humanNation));

        // Save pre-turn deltas for food warning checks
        auto deltas = Colony::calculateTurnProduction(col, state, &gameData);

        // Apply turn production to cargo stocks
        Colony::applyTurnProduction(col, state, &gameData);

        // A. Check building / unit production
        if (col.buildingInProduction != 255) {
            const int prodIdx = col.buildingInProduction;
            const auto& buildings = gameData.getBuildings();
            if (prodIdx >= 0 && prodIdx < static_cast<int>(buildings.size())) {
                const auto& bInfo = buildings[prodIdx];
                if (col.hammers >= bInfo.cost) {
                    col.hammers = 0;
                    applyBuildingUpgrade(col.buildings, prodIdx);
                    col.buildingInProduction = 255;

                    if (isHumanColony) {
                        TurnAlert alert;
                        alert.kind = TurnAlertKind::BuildingCompleted;
                        alert.dialogName = "BUILT";
                        alert.placeholderString0 = std::string(col.name);
                        alert.placeholderString1 = bInfo.name;
                        alert.colonyIndex = static_cast<int>(cIdx);
                        alert.tileX = col.x;
                        alert.tileY = col.y;
                        result.alerts.push_back(alert);
                    }
                }
            }
        }

        // B. Food Growth & Starvation
        const int foodIdx = static_cast<int>(Colonize::CargoType::Food);
        if (col.stock[foodIdx] >= 200) {
            col.stock[foodIdx] -= 200;
            if (col.population < 32) {
                col.occupation[col.population] = 19; // Free Colonist
                col.profession[col.population] = 19;
                col.population++;

                if (isHumanColony) {
                    TurnAlert alert;
                    alert.kind = TurnAlertKind::NewColonistBorn;
                    alert.dialogName = "NEWCOLONIST";
                    alert.placeholderString0 = std::string(col.name);
                    alert.colonyIndex = static_cast<int>(cIdx);
                    alert.tileX = col.x;
                    alert.tileY = col.y;
                    result.alerts.push_back(alert);
                }
            }
        } else if (col.stock[foodIdx] < 0) {
            col.stock[foodIdx] = 0;
            if (col.population > 1) {
                col.population--;
                if (isHumanColony) {
                    TurnAlert alert;
                    alert.kind = TurnAlertKind::ColonyStarvation;
                    alert.dialogName = "STARVE1";
                    alert.placeholderString0 = std::string(col.name);
                    alert.colonyIndex = static_cast<int>(cIdx);
                    alert.tileX = col.x;
                    alert.tileY = col.y;
                    result.alerts.push_back(alert);
                }
            } else {
                if (isHumanColony) {
                    TurnAlert alert;
                    alert.kind = TurnAlertKind::ColonyVanished;
                    alert.dialogName = "VANISH";
                    alert.placeholderString0 = std::string(col.name);
                    alert.colonyIndex = static_cast<int>(cIdx);
                    alert.tileX = col.x;
                    alert.tileY = col.y;
                    result.alerts.push_back(alert);
                }
            }
        } else if (col.stock[foodIdx] <= 6 && deltas[foodIdx] < 0 && isHumanColony) {
            TurnAlert alert;
            alert.kind = TurnAlertKind::FoodDepleting;
            alert.dialogName = "FOODLOW";
            alert.placeholderString0 = std::string(col.name);
            alert.placeholderNumber0 = col.stock[foodIdx];
            alert.colonyIndex = static_cast<int>(cIdx);
            alert.tileX = col.x;
            alert.tileY = col.y;
            result.alerts.push_back(alert);
        }

        // C. Warehouse capacity & Cargo spoilage
        const int cap = Colony::getWarehouseCapacity(col);
        for (int s = 0; s < 16; ++s) {
            if (col.stock[s] > cap) {
                int excess = col.stock[s] - cap;
                col.stock[s] = static_cast<int16_t>(cap);
                if (isHumanColony) {
                    TurnAlert alert;
                    alert.kind = TurnAlertKind::WarehouseExceeded;
                    alert.dialogName = "SPOIL1";
                    alert.placeholderString0 = std::string(col.name);
                    alert.placeholderNumber0 = excess;
                    alert.placeholderString1 = (s < static_cast<int>(gameData.getCargos().size()))
                        ? gameData.getCargos()[s].name : "Goods";
                    alert.colonyIndex = static_cast<int>(cIdx);
                    alert.tileX = col.x;
                    alert.tileY = col.y;
                    result.alerts.push_back(alert);
                }
            }
        }
    }

    // 2. Unit Turn Reset & Action Advancement (movement reset, pioneer work, fortify upgrades, auto-sentry on boats)
    if (humanNation >= 0) {
        const auto& units = state.getUnits();
        for (size_t i = 0; i < units.size(); ++i) {
            const auto& u = units[i];
            if (u.type != 0xFF && u.owner == static_cast<uint8_t>(humanNation) &&
                u.order == UnitActionSystem::kOrderClearPlow) {
                if (UnitActionSystem::canClearForest(state, u.x, u.y)) {
                    const bool isHardy = (u.profession == static_cast<uint8_t>(Colonize::Profession::HardyPioneer));
                    const int turnIncrement = isHardy ? 2 : 1;
                    if (u.turnsWorked + turnIncrement >= UnitActionSystem::kClearTurnsRequired) {
                        const int nearestCol = UnitActionSystem::findNearestFriendlyColony(state, u.owner, u.x, u.y);
                        if (nearestCol >= 0) {
                            const auto* col = state.getColony(nearestCol);
                            if (col) {
                                TurnAlert alert;
                                alert.kind = TurnAlertKind::PioneerClearedForest;
                                alert.dialogName = "CLEARCUT";
                                alert.placeholderString0 = std::string(col->name);
                                alert.placeholderNumber0 = UnitActionSystem::kClearLumberYield;
                                alert.tileX = u.x;
                                alert.tileY = u.y;
                                alert.colonyIndex = nearestCol;
                                result.alerts.push_back(alert);
                            }
                        }
                    }
                }
            }
        }
    }

    UnitActionSystem::advanceTurnUnits(state, gameData);

    // 3. Milestone & Woodcut Event Flags
    if (humanNation >= 0) {
        // A. Building a Colony milestone
        if (!state.getHeader().events.buildingAColony) {
            bool hasColony = false;
            for (const auto& c : state.getColonies()) {
                if (c.nation == static_cast<uint8_t>(humanNation)) {
                    hasColony = true;
                    break;
                }
            }
            if (hasColony) {
                state.getHeader().events.buildingAColony = 1;
                result.woodcutEvents.push_back(WoodcutEvent::BuildingAColony);
            }
        }

        // B. Discovery of Pacific Ocean milestone (Pacific water tile on western coast revealed)
        if (!state.getHeader().events.discoveryOfThePacificOcean) {
            for (int y = 5; y < Colonize::MAP_HEIGHT - 3; ++y) {
                // Determine western ocean boundary on row y
                int westOceanWidth = 0;
                while (westOceanWidth < Colonize::MAP_WIDTH && MovementSystem::isWaterTile(state, westOceanWidth, y)) {
                    westOceanWidth++;
                }
                for (int x = 0; x < westOceanWidth; ++x) {
                    if (FogOfWarSystem::isTileVisible(state, humanNation, x, y)) {
                        state.getHeader().events.discoveryOfThePacificOcean = 1;
                        result.woodcutEvents.push_back(WoodcutEvent::PacificOcean);
                        break;
                    }
                }
                if (state.getHeader().events.discoveryOfThePacificOcean) break;
            }
        }
    }

    // 4. Calendar Progression
    advanceCalendar(state);

    result.turn = state.getTurn();
    result.year = state.getYear();
    result.isAutumn = state.isAutumn();
    result.isGameOver = isGameOver(state);

    if (result.isGameOver) {
        TurnAlert alert;
        alert.kind = TurnAlertKind::GameOver;
        alert.title = "Time Has Expired";
        alert.message = "The year limit has been reached.";
        result.alerts.push_back(alert);
    }

    return result;
}

std::optional<WoodcutEvent> TurnSystem::checkMapExploreMilestones(
    GameState& state,
    int revealedTileX,
    int revealedTileY
) {
    const int humanNation = state.getHumanPlayerIndex();
    if (humanNation < 0) return std::nullopt;

    // 1. Pacific Ocean milestone
    if (!state.getHeader().events.discoveryOfThePacificOcean) {
        if (isPacificOceanTile(state, revealedTileX, revealedTileY)) {
            state.getHeader().events.discoveryOfThePacificOcean = 1;
            return WoodcutEvent::PacificOcean;
        }
    }

    // 2. Meeting Natives milestone
    if (!state.getHeader().events.meetingTheNatives) {
        const auto& units = state.getUnits();
        for (const auto& u : units) {
            if (u.type != 0xFF && u.owner >= 4 && u.owner <= 11) {
                if (std::abs(u.x - revealedTileX) <= 1 && std::abs(u.y - revealedTileY) <= 1) {
                    state.getHeader().events.meetingTheNatives = 1;
                    return WoodcutEvent::MeetingTheNatives;
                }
            }
        }
    }

    // 3. Meeting Fellow Europeans milestone
    if (!state.getHeader().events.meetingFellowEuropeans) {
        const auto& units = state.getUnits();
        for (const auto& u : units) {
            if (u.type != 0xFF && u.owner < 4 && u.owner != static_cast<uint8_t>(humanNation)) {
                if (std::abs(u.x - revealedTileX) <= 1 && std::abs(u.y - revealedTileY) <= 1) {
                    state.getHeader().events.meetingFellowEuropeans = 1;
                    return WoodcutEvent::MeetingFellowEuropeans;
                }
            }
        }
    }

    return std::nullopt;
}

bool TurnSystem::isPacificOceanTile(const GameState& state, int x, int y) {
    if (x < 0 || x >= Colonize::MAP_WIDTH || y < 5 || y >= Colonize::MAP_HEIGHT - 3) {
        return false;
    }
    if (!MovementSystem::isWaterTile(state, x, y)) {
        return false;
    }
    // Must be continuously connected to western edge (x = 0) through water on row y
    for (int curX = 0; curX <= x; ++curX) {
        if (!MovementSystem::isWaterTile(state, curX, y)) {
            return false;
        }
    }
    return true;
}

} // namespace Viceroy
