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
    Colony::applyBuildingUpgrade(b, buildingIndex);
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

        // Pre-turn SoL and Tory tracking
        uint32_t rebelsPre = col.rebelDividend;
        uint32_t divisorPre = col.rebelDivisor;
        int solPctPre = (divisorPre > 0) ? static_cast<int>(rebelsPre * 100 / divisorPre) : 0;
        int toriesPre = static_cast<int>(col.population) - (static_cast<int>(col.population) * solPctPre / 100);
        bool inefficientPre = (col.population >= 6 && toriesPre >= 6);

        // Save pre-turn deltas for food warning checks
        auto deltas = Colony::calculateTurnProduction(col, state, &gameData);

        // Apply turn production to cargo stocks, hammers, and bell accumulation
        Colony::applyTurnProduction(col, state, &gameData);

        // Cross accumulation (Story 2.8)
        int crosses = Colony::calculateCrossProduction(col, state, &gameData);
        if (col.nation < 4) {
            state.getNation(col.nation).crosses += static_cast<uint16_t>(crosses);
        }

        // Post-turn SoL and Tory tracking (Story 2.7)
        uint32_t rebelsPost = col.rebelDividend;
        uint32_t divisorPost = col.rebelDivisor;
        int solPctPost = (divisorPost > 0) ? static_cast<int>(rebelsPost * 100 / divisorPost) : 0;
        int toriesPost = static_cast<int>(col.population) - (static_cast<int>(col.population) * solPctPost / 100);
        bool inefficientPost = (col.population >= 6 && toriesPost >= 6);

        if (isHumanColony) {
            if (solPctPre < 50 && solPctPost >= 50) {
                TurnAlert alert;
                alert.kind = TurnAlertKind::RebelMajority;
                alert.dialogName = "REBELMAJORITY";
                alert.placeholderString0 = std::string(col.name);
                alert.colonyIndex = static_cast<int>(cIdx);
                alert.tileX = col.x;
                alert.tileY = col.y;
                result.alerts.push_back(alert);
            }
            if (solPctPre < 100 && solPctPost >= 100) {
                TurnAlert alert;
                alert.kind = TurnAlertKind::RebelUnanimous;
                alert.dialogName = "REBELUNANIMOUS";
                alert.placeholderString0 = std::string(col.name);
                alert.colonyIndex = static_cast<int>(cIdx);
                alert.tileX = col.x;
                alert.tileY = col.y;
                result.alerts.push_back(alert);
            }
            if (!inefficientPre && inefficientPost) {
                TurnAlert alert;
                alert.kind = TurnAlertKind::ToryInefficient;
                alert.dialogName = "INEFFICIENT";
                alert.placeholderString0 = std::string(col.name);
                alert.colonyIndex = static_cast<int>(cIdx);
                alert.tileX = col.x;
                alert.tileY = col.y;
                result.alerts.push_back(alert);
            } else if (inefficientPre && !inefficientPost) {
                TurnAlert alert;
                alert.kind = TurnAlertKind::ToryEfficient;
                alert.dialogName = "EFFICIENT";
                alert.placeholderString0 = std::string(col.name);
                alert.colonyIndex = static_cast<int>(cIdx);
                alert.tileX = col.x;
                alert.tileY = col.y;
                result.alerts.push_back(alert);
            }
        }

        // A. Check building / unit production (Story 2.5)
        if (col.buildingInProduction != 255) {
            const int prodIdx = col.buildingInProduction;
            int cost = Colony::getProjectCost(prodIdx, &gameData);
            int toolsReq = Colony::getProjectToolsRequired(prodIdx, &gameData);
            if (col.hammers >= cost) {
                if (prodIdx < 42 && Colony::hasBuilding(col.buildings, prodIdx)) {
                    if (isHumanColony) {
                        TurnAlert alert;
                        alert.kind = TurnAlertKind::AlreadyHave;
                        alert.dialogName = "ALREADYHAVE";
                        alert.placeholderString0 = std::string(col.name);
                        alert.placeholderString1 = Colony::getProjectName(prodIdx, &gameData);
                        alert.colonyIndex = static_cast<int>(cIdx);
                        alert.tileX = col.x;
                        alert.tileY = col.y;
                        result.alerts.push_back(alert);
                    }
                } else {
                    const int toolsIdx = static_cast<int>(Colonize::CargoType::Tools);
                    int currentTools = col.stock[toolsIdx];
                    if (toolsReq > 0 && currentTools < toolsReq) {
                        // Construction waiting for tools
                        if (isHumanColony) {
                            TurnAlert alert;
                            alert.kind = TurnAlertKind::NeedTools;
                            alert.dialogName = (currentTools == 0) ? "NEEDTOOLS0" : "NEEDTOOLS";
                            alert.placeholderString0 = std::string(col.name);
                            alert.placeholderString1 = Colony::getProjectName(prodIdx, &gameData);
                            alert.placeholderNumber0 = static_cast<uint32_t>(toolsReq - currentTools);
                            alert.placeholderNumber1 = static_cast<uint32_t>(currentTools);
                            alert.colonyIndex = static_cast<int>(cIdx);
                            alert.tileX = col.x;
                            alert.tileY = col.y;
                            result.alerts.push_back(alert);
                        }
                    } else {
                        if (toolsReq > 0) {
                            col.stock[toolsIdx] -= static_cast<int16_t>(toolsReq);
                        }
                        col.hammers = 0;
                        std::string projName = Colony::getProjectName(prodIdx, &gameData);
                        if (prodIdx < 42) {
                            Colony::applyBuildingUpgrade(col.buildings, prodIdx);
                        } else {
                            Colonize::UnitData unit{};
                            unit.x = col.x;
                            unit.y = col.y;
                            unit.owner = col.nation;
                            unit.moves = 0;
                            unit.order = 0;
                            switch (prodIdx) {
                                case 42: unit.type = static_cast<uint8_t>(Colonize::UnitType::WagonTrain); break;
                                case 43: unit.type = static_cast<uint8_t>(Colonize::UnitType::Artillery); break;
                                case 44: unit.type = static_cast<uint8_t>(Colonize::UnitType::Caravel); break;
                                case 45: unit.type = static_cast<uint8_t>(Colonize::UnitType::Merchantman); break;
                                case 46: unit.type = static_cast<uint8_t>(Colonize::UnitType::Galleon); break;
                                case 47: unit.type = static_cast<uint8_t>(Colonize::UnitType::Privateer); break;
                                case 48: unit.type = static_cast<uint8_t>(Colonize::UnitType::Frigate); break;
                                default: break;
                            }
                            state.addUnit(unit);
                        }
                        col.buildingInProduction = 255;

                        if (isHumanColony) {
                            TurnAlert alert;
                            alert.kind = TurnAlertKind::BuildingCompleted;
                            alert.dialogName = "BUILT";
                            alert.placeholderString0 = std::string(col.name);
                            alert.placeholderString1 = projName;
                            alert.colonyIndex = static_cast<int>(cIdx);
                            alert.tileX = col.x;
                            alert.tileY = col.y;
                            result.alerts.push_back(alert);
                        }
                    }
                }
            }
        }

        // B. Education Progression (Story 2.9)
        if (col.buildings.schoolhouse > 0) {
            int schoolCap = Colony::getSchoolCapacity(col);
            for (int slot = 0; slot < schoolCap; ++slot) {
                auto s = Colony::getSchoolSlot(col, slot);
                if (s.teacherIdx >= col.population || col.occupation[s.teacherIdx] != 18) {
                    s.teacherIdx = 255;
                    for (int i = 0; i < col.population; ++i) {
                        if (col.occupation[i] == 18) {
                            bool paired = false;
                            for (int os = 0; os < schoolCap; ++os) {
                                if (os != slot && Colony::getSchoolSlot(col, os).teacherIdx == i) { paired = true; break; }
                            }
                            if (!paired) { s.teacherIdx = i; break; }
                        }
                    }
                }
                if (s.teacherIdx < col.population) {
                    if (s.studentIdx >= col.population || col.profession[s.studentIdx] == col.profession[s.teacherIdx]) {
                        s.studentIdx = 255;
                        int candidates[3] = {26, 25, 19};
                        for (int cand : candidates) {
                            for (int i = 0; i < col.population; ++i) {
                                if (col.profession[i] == cand && i != s.teacherIdx) {
                                    bool studying = false;
                                    for (int os = 0; os < schoolCap; ++os) {
                                        if (os != slot && Colony::getSchoolSlot(col, os).studentIdx == i) { studying = true; break; }
                                    }
                                    if (!studying) {
                                        s.studentIdx = i;
                                        s.turnsWorked = 0;
                                        s.turnsRequired = Colony::getTurnsRequiredForEducation(col.profession[i], col.profession[s.teacherIdx], &gameData);
                                        break;
                                    }
                                }
                            }
                            if (s.studentIdx < col.population) break;
                        }
                    }
                }
                if (s.teacherIdx < col.population && s.studentIdx < col.population) {
                    s.turnsWorked++;
                    if (s.turnsWorked >= s.turnsRequired && s.turnsRequired > 0) {
                        uint8_t oldProf = col.profession[s.studentIdx];
                        if (oldProf == 26) {
                            col.profession[s.studentIdx] = 25; // Criminal -> Indentured
                            if (isHumanColony) {
                                TurnAlert alert;
                                alert.kind = TurnAlertKind::ColonistEducated;
                                alert.dialogName = "TRAINCRIMINAL";
                                alert.placeholderString0 = std::string(col.name);
                                alert.colonyIndex = static_cast<int>(cIdx);
                                alert.tileX = col.x;
                                alert.tileY = col.y;
                                result.alerts.push_back(alert);
                            }
                        } else if (oldProf == 25) {
                            col.profession[s.studentIdx] = 19; // Indentured -> Free Colonist
                            if (isHumanColony) {
                                TurnAlert alert;
                                alert.kind = TurnAlertKind::ColonistEducated;
                                alert.dialogName = "TRAININDENTURED";
                                alert.placeholderString0 = std::string(col.name);
                                alert.colonyIndex = static_cast<int>(cIdx);
                                alert.tileX = col.x;
                                alert.tileY = col.y;
                                result.alerts.push_back(alert);
                            }
                        } else {
                            uint8_t targetProf = col.profession[s.teacherIdx];
                            col.profession[s.studentIdx] = targetProf;
                            std::string profName = (targetProf < gameData.getProfessions().size())
                                ? gameData.getProfessions()[targetProf].name : "Specialist";
                            if (isHumanColony) {
                                TurnAlert alert;
                                alert.kind = TurnAlertKind::ColonistEducated;
                                alert.dialogName = "TRAINPROFESSION";
                                alert.placeholderString0 = std::string(col.name);
                                alert.placeholderString1 = profName;
                                alert.colonyIndex = static_cast<int>(cIdx);
                                alert.tileX = col.x;
                                alert.tileY = col.y;
                                result.alerts.push_back(alert);
                            }
                        }
                        s.studentIdx = 255;
                        s.turnsWorked = 0;
                    }
                }
                Colony::setSchoolSlot(col, slot, s);
            }
        }

        // C. Food Growth & Starvation (Story 2.6)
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

        // D. Warehouse capacity & Cargo spoilage (exempt if Custom House built)
        if (col.buildings.customHouse == 0) {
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
