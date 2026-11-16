#include "game/TurnSystem.h"
#include "game/CongressSystem.h"
#include "game/NativeSystem.h"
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

TurnExecutionResult TurnSystem::advanceTurn(
    GameState& state,
    const Colonize::GameData& gameData
) {
    TurnExecutionResult result;
    const int humanNation = state.getHumanPlayerIndex();

    // Reset liberty bells produced last turn across all nations
    for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
        state.setLibertyBellsLastTurn(static_cast<Colonize::Nation>(n), 0);
    }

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

        // Liberty Bell national accumulation (Story 4.1)
        int bells = Colony::calculateBellProduction(col, state, &gameData);
        if (col.nation < 4) {
            auto nat = static_cast<Colonize::Nation>(col.nation);
            state.setLibertyBellsTotal(nat, state.getLibertyBellsTotal(nat) + bells);
            state.setLibertyBellsLastTurn(nat, state.getLibertyBellsLastTurn(nat) + bells);
        }

        // Sieur de La Salle (Story 4.3): All new/growing colonies automatically receive a stockade when population reaches 3
        if (state.hasFoundingFather(col.nation, Colonize::FoundingFatherId::SieurDeLaSalle) &&
            col.population >= 3 && col.buildings.stockade == 0) {
            col.buildings.stockade = 1;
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
                            unit.type = static_cast<uint8_t>(Colony::getProjectUnitType(prodIdx));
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
            Colonize::UnitData unit{};
            unit.x = col.x;
            unit.y = col.y;
            unit.owner = col.nation;
            unit.moves = 0;
            unit.order = 0;
            unit.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
            state.addUnit(unit);
            const int newUnitIdx = static_cast<int>(state.getUnits().size()) - 1;

            if (isHumanColony) {
                TurnAlert alert;
                alert.kind = TurnAlertKind::NewColonistBorn;
                alert.dialogName = "NEWCOLONIST";
                alert.placeholderString0 = std::string(col.name);
                alert.colonyIndex = static_cast<int>(cIdx);
                alert.tileX = col.x;
                alert.tileY = col.y;
                alert.targetUnitIndex = newUnitIdx;
                result.alerts.push_back(alert);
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

        // D. Warehouse capacity & Cargo spoilage (exempt if Custom House built; Cargo 0 / Food exempt per FUN_2810_0000:0x2E727)
        if (col.buildings.customHouse == 0) {
            const int cap = Colony::getWarehouseCapacity(col);
            for (int s = 1; s < 16; ++s) {
                if (col.stock[s] > cap) {
                    int excess = col.stock[s] - cap;
                    col.stock[s] = static_cast<int16_t>(cap);
                    if (isHumanColony) {
                        TurnAlert alert;
                        alert.kind = TurnAlertKind::WarehouseExceeded;
                        alert.dialogName = (col.buildings.warehouse >= 2) ? "SPOIL3" : "SPOIL1";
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

    // Transatlantic Voyages Progression (Story 3.2)
    for (size_t i = 0; i < state.getUnits().size(); ++i) {
        auto& u = state.getUnits()[i];
        if (u.type == 0xFF || !MovementSystem::isNavalUnit(gameData, u.type)) continue;
        if (!u.isInEuropeOrTransit()) continue;

        const auto transitState = u.getEuropeTransitState();
        const int turns = u.getTransitTurns();

        if (transitState == Colonize::EuropeTransitState::BoundForEurope) {
            if (turns > 1) {
                u.setTransitTurns(turns - 1);
            } else {
                // Arrives in European port harbor basin!
                u.setTransitTurns(0);
                u.setEuropeTransitState(Colonize::EuropeTransitState::InPort, u.owner);
                auto contained = MovementSystem::getContainedUnits(state, gameData, static_cast<int>(i));
                for (int cargoIdx : contained) {
                    if (auto* c = state.getUnit(cargoIdx)) {
                        c->setEuropeTransitState(Colonize::EuropeTransitState::InPort, u.owner);
                    }
                }
            }
        } else if (transitState == Colonize::EuropeTransitState::BoundForAmerica ||
                   transitState == Colonize::EuropeTransitState::ExpectedSoonInAmerica) {
            if (turns > 1) {
                u.setTransitTurns(turns - 1);
                if (turns - 1 == 1) {
                    u.setEuropeTransitState(Colonize::EuropeTransitState::ExpectedSoonInAmerica, u.owner);
                    auto contained = MovementSystem::getContainedUnits(state, gameData, static_cast<int>(i));
                    for (int cargoIdx : contained) {
                        if (auto* c = state.getUnit(cargoIdx)) {
                            c->setEuropeTransitState(Colonize::EuropeTransitState::ExpectedSoonInAmerica, u.owner);
                        }
                    }
                }
            } else {
                // Arrives back in the New World!
                int destX = u.getGotoX();
                int destY = u.getGotoY();
                if (destX < 0 || destX >= Colonize::MAP_WIDTH || destY < 0 || destY >= Colonize::MAP_HEIGHT ||
                    (destX == 0 && destY == 0)) {
                    destX = Colonize::MAP_WIDTH - 2;
                    destY = Colonize::MAP_HEIGHT / 2;
                }
                u.x = static_cast<uint8_t>(destX);
                u.y = static_cast<uint8_t>(destY);
                u.moves = 0;
                u.setTransitTurns(0);

                auto contained = MovementSystem::getContainedUnits(state, gameData, static_cast<int>(i));
                for (int cargoIdx : contained) {
                    if (auto* c = state.getUnit(cargoIdx)) {
                        c->x = static_cast<uint8_t>(destX);
                        c->y = static_cast<uint8_t>(destY);
                    }
                }
                FogOfWarSystem::revealTilesAround(state, gameData, static_cast<int>(i));
            }
        }
    }

    // Immigration & Cross Milestones (Story 3.5)
    for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
        auto nation = static_cast<Colonize::Nation>(n);
        uint16_t currentCrosses = state.getCrosses(nation);
        uint16_t required = 10 + state.getRecruitCount(nation) * 10;
        while (currentCrosses >= required) {
            currentCrosses -= required;
            state.setCrosses(nation, currentCrosses);
            state.setRecruitCount(nation, state.getRecruitCount(nation) + 1);

            // Spawn new immigrant recruit on the docks
            Colonize::UnitData recruitUnit{};
            recruitUnit.owner = static_cast<uint8_t>(nation);
            recruitUnit.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
            recruitUnit.profession = state.getRecruit(nation, 0);
            recruitUnit.order = UnitActionSystem::kOrderSentry;
            recruitUnit.setEuropeTransitState(Colonize::EuropeTransitState::Docks, static_cast<uint8_t>(nation));
            state.addUnit(recruitUnit);

            // Shift recruit queue and generate new recruit for slot 2
            state.setRecruit(nation, 0, state.getRecruit(nation, 1));
            state.setRecruit(nation, 1, state.getRecruit(nation, 2));

            const bool hasBrewster = state.hasFoundingFather(static_cast<uint8_t>(nation), Colonize::FoundingFatherId::WilliamBrewster);
            uint8_t newCandidate = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
            int roll = std::rand() % 100;
            if (!hasBrewster && roll < 30) {
                newCandidate = static_cast<uint8_t>(Colonize::Profession::IndenturedServant);
            } else if (!hasBrewster && roll < 50) {
                newCandidate = static_cast<uint8_t>(Colonize::Profession::PettyCriminal);
            } else if (roll < 80) {
                newCandidate = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
            } else {
                static const uint8_t kSpecialistJobs[] = {
                    0, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17
                };
                newCandidate = kSpecialistJobs[std::rand() % sizeof(kSpecialistJobs)];
            }
            state.setRecruit(nation, 2, newCandidate);

            required = 10 + state.getRecruitCount(nation) * 10;
        }

        // Thomas Paine: Generates national Liberty Bells equal to current tax rate each turn
        if (state.hasFoundingFather(static_cast<uint8_t>(nation), Colonize::FoundingFatherId::ThomasPaine)) {
            uint16_t taxBells = state.getTaxRate(nation);
            state.setLibertyBellsTotal(nation, state.getLibertyBellsTotal(nation) + taxBells);
            state.setLibertyBellsLastTurn(nation, state.getLibertyBellsLastTurn(nation) + taxBells);
        }

        // Continental Congress & Founding Father Election checks (Epic 4)
        if (CongressSystem::isElectionThresholdReached(state, nation)) {
            int fid = state.getNation(n).nextFoundingFather;
            if (fid >= 0 && fid < 25) {
                auto fatherId = static_cast<Colonize::FoundingFatherId>(fid);
                CongressSystem::electFather(state, nation, fatherId, gameData);

                if (static_cast<int>(nation) == humanNation) {
                    TurnAlert alert;
                    alert.kind = TurnAlertKind::FoundingFatherElected;
                    alert.dialogName = "FREEDOM";
                    alert.fatherId = fid;
                    if (fid < static_cast<int>(gameData.getFoundingFathers().size())) {
                        alert.placeholderString0 = gameData.getFoundingFathers()[fid].name;
                    }
                    alert.placeholderString1 = state.getPlayer(n).country;
                    result.alerts.push_back(alert);
                }
            }
        }

        if (CongressSystem::isNominationNeeded(state, nation)) {
            auto candidates = CongressSystem::getEligibleCandidates(state, nation, gameData);
            if (!candidates.empty()) {
                if (static_cast<int>(nation) == humanNation) {
                    TurnAlert alert;
                    alert.kind = TurnAlertKind::FoundingFatherNomination;
                    alert.dialogName = "WHICHFREEDOM";
                    result.alerts.push_back(alert);
                } else {
                    // AI nominates best candidate
                    CongressSystem::nominateCandidate(state, nation, candidates.front());
                }
            }
        }
    }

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

    // 4.5. Royal Tax Hike Demand (Story 3.4)
    if (humanNation >= 0) {
        const auto nat = static_cast<Colonize::Nation>(humanNation);
        const uint8_t curTax = state.getTaxRate(nat);
        if (state.getTurn() > 0 && (state.getTurn() % 25 == 0) && curTax < 75) {
            int deltaTax = 1 + (std::rand() % 4);
            int newTax = std::min(75, static_cast<int>(curTax) + deltaTax);
            deltaTax = newTax - curTax;

            if (deltaTax > 0) {
                // Find candidate cargo for Boston Tea Party boycott:
                // Prefer heavily traded cargo from TradeData, or export goods
                int chosenCargo = -1;
                int32_t maxTons = -1;
                const auto& trade = state.getTradeData(nat);
                for (int c = 0; c < 16; ++c) {
                    if (!state.isCargoBoycotted(nat, static_cast<Colonize::CargoType>(c))) {
                        if (trade.tons[c] > maxTons) {
                            maxTons = trade.tons[c];
                            chosenCargo = c;
                        }
                    }
                }
                if (chosenCargo < 0) {
                    static const int kFallbacks[] = {7, 3, 2, 5, 6, 8, 9};
                    for (int fb : kFallbacks) {
                        if (!state.isCargoBoycotted(nat, static_cast<Colonize::CargoType>(fb))) {
                            chosenCargo = fb;
                            break;
                        }
                    }
                    if (chosenCargo < 0) chosenCargo = 0; // Food
                }

                std::string cargoName = "Goods";
                if (chosenCargo >= 0 && chosenCargo < static_cast<int>(gameData.getCargos().size())) {
                    cargoName = gameData.getCargos()[chosenCargo].name;
                }

                int targetColony = -1;
                std::string colonyName = "Colony";
                int maxStock = -1;
                for (size_t ci = 0; ci < state.getColonies().size(); ++ci) {
                    const auto& col = state.getColonies()[ci];
                    if (col.nation == static_cast<uint8_t>(humanNation)) {
                        if (targetColony < 0 || col.stock[chosenCargo] > maxStock) {
                            maxStock = col.stock[chosenCargo];
                            targetColony = static_cast<int>(ci);
                            colonyName = col.name;
                        }
                    }
                }

                std::string homePort = "Port";
                const auto* country = gameData.getCountryByIndex(humanNation);
                if (country) {
                    homePort = country->homePort;
                }

                TurnAlert taxAlert;
                taxAlert.kind = TurnAlertKind::TaxHikeDemand;
                taxAlert.dialogName = "KINGTAX";
                taxAlert.placeholderNumber0 = deltaTax;
                taxAlert.placeholderNumber1 = newTax;
                taxAlert.placeholderString0 = cargoName;
                taxAlert.placeholderString1 = colonyName;
                taxAlert.placeholderString2 = homePort;
                taxAlert.placeholderString3 = cargoName;
                taxAlert.colonyIndex = targetColony;
                taxAlert.targetUnitIndex = chosenCargo;
                result.alerts.push_back(taxAlert);
            }
        }
    }

    // 4.6.5. Mercenary Combined Arms Forces offer (Story 6.5)
    // When human player has >= 5000 gold, King periodically offers trained mercenary forces
    if (humanNation >= 0 && humanNation < Colonize::NUM_NATIONS) {
        if (state.getTurn() > 0 && (state.getTurn() % 20 == 10) &&
            CombatSystem::isEligibleForMercenaries(state, static_cast<uint8_t>(humanNation))) {
            const auto pkg = CombatSystem::getMercenaryOffer(state, static_cast<uint8_t>(humanNation));
            std::string kingCountry = "England";
            std::string homePort = "London";
            const auto* cInfo = gameData.getCountryByIndex(humanNation);
            if (cInfo) {
                kingCountry = cInfo->name;
                homePort = cInfo->homePort;
            }

            TurnAlert mercAlert;
            mercAlert.kind = TurnAlertKind::MercenaryOffer;
            mercAlert.dialogName = "MERCENARIES";
            mercAlert.placeholderString0 = kingCountry;
            mercAlert.placeholderString1 = pkg.description;
            mercAlert.placeholderString2 = homePort;
            mercAlert.placeholderNumber0 = pkg.goldCost;
            mercAlert.mercenaryPackage = pkg;
            result.alerts.push_back(mercAlert);
        }
    }

    // 4.7. Native American Missions, Convert Generation & Loss of Faith (Epic 5)
    std::vector<int> newConverts;
    std::vector<int> lostFaithConverts;
    NativeSystem::processMissionConvertsTurn(state, gameData, newConverts, lostFaithConverts);

    if (!lostFaithConverts.empty() && humanNation >= 0) {
        TurnAlert alert;
        alert.kind = TurnAlertKind::ConvertsLostFaith;
        alert.dialogName = "DEADCONVERTS";
        result.alerts.push_back(alert);
    }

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
