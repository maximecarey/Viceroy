#include "game/TurnSystem.h"
#include "game/CongressSystem.h"
#include "game/ExplorationSystem.h"
#include "game/NativeSystem.h"
#include "game/UnitActionSystem.h"
#include "game/MovementSystem.h"
#include "game/FogOfWarSystem.h"
#include "game/TradeRouteSystem.h"
#include "game/ai/AITurnManager.h"
#include "models/Colony.h"
#include <algorithm>
#include <cstring>

namespace Viceroy {

namespace {

bool isUnitIndexAlert(TurnAlertKind kind) {
    return kind == TurnAlertKind::NewColonistBorn ||
           kind == TurnAlertKind::ShipArrivedEurope ||
           kind == TurnAlertKind::TradeRouteLoop ||
           kind == TurnAlertKind::TradeRouteEuropeBlocked;
}

struct AlertUnitKey {
    size_t alertIdx = 0;
    int origUnitIdx = -1;
    int ordinal = 0;
    uint8_t owner = 0;
    uint8_t type = 0xFF;
    uint8_t profession = 0;
    uint16_t x = 0;
    uint16_t y = 0;
    uint8_t statusFlags = 0;
};

std::vector<AlertUnitKey> captureAlertUnitKeys(
    const GameState& state,
    const std::vector<TurnAlert>& alerts
) {
    std::vector<AlertUnitKey> keys;
    const auto& units = state.getUnits();
    for (size_t ai = 0; ai < alerts.size(); ++ai) {
        if (!isUnitIndexAlert(alerts[ai].kind)) {
            continue;
        }
        const int uid = alerts[ai].targetUnitIndex;
        if (uid < 0) {
            continue;
        }
        const auto* u = state.getUnit(uid);
        if (!u) {
            continue;
        }
        auto sameSig = [&](const Colonize::UnitData& other) {
            return other.type == u->type &&
                   other.owner == u->owner &&
                   other.profession == u->profession &&
                   other.x == u->x &&
                   other.y == u->y &&
                   (other.statusFlags & 0xC0) == (u->statusFlags & 0xC0);
        };
        int ordinal = 0;
        for (int pi = 0; pi < uid && pi < static_cast<int>(units.size()); ++pi) {
            if (sameSig(units[pi])) {
                ++ordinal;
            }
        }
        keys.push_back({ai, uid, ordinal, u->owner, u->type, u->profession,
                        u->x, u->y, u->statusFlags});
    }
    return keys;
}

void relocateAlertUnitKeys(
    const GameState& state,
    std::vector<TurnAlert>& alerts,
    const std::vector<AlertUnitKey>& keys
) {
    if (keys.empty()) {
        return;
    }
    const auto& postUnits = state.getUnits();
    std::vector<bool> claimed(postUnits.size(), false);
    for (const auto& k : keys) {
        auto& alert = alerts[k.alertIdx];
        auto matches = [&](const Colonize::UnitData& u) {
            return u.type == k.type && u.owner == k.owner &&
                   u.profession == k.profession && u.x == k.x && u.y == k.y &&
                   (u.statusFlags & 0xC0) == (k.statusFlags & 0xC0);
        };
        int relocated = -1;
        int seenMatches = 0;
        int firstUnclaimed = -1;
        for (size_t ui = 0; ui < postUnits.size(); ++ui) {
            if (matches(postUnits[ui])) {
                if (!claimed[ui] && firstUnclaimed < 0) {
                    firstUnclaimed = static_cast<int>(ui);
                }
                if (seenMatches == k.ordinal && !claimed[ui]) {
                    relocated = static_cast<int>(ui);
                    break;
                }
                ++seenMatches;
            }
        }
        if (relocated < 0 &&
            k.origUnitIdx >= 0 &&
            k.origUnitIdx < static_cast<int>(postUnits.size()) &&
            !claimed[k.origUnitIdx] &&
            matches(postUnits[k.origUnitIdx])) {
            relocated = k.origUnitIdx;
        }
        if (relocated < 0) {
            relocated = firstUnclaimed;
        }
        if (relocated >= 0) {
            claimed[static_cast<size_t>(relocated)] = true;
        }
        alert.targetUnitIndex = relocated;
    }
}

struct AlertColonyKey {
    size_t alertIdx = 0;
    uint16_t x = 0;
    uint16_t y = 0;
    std::string name;
};

std::vector<AlertColonyKey> captureAlertColonyKeys(
    const GameState& state,
    const std::vector<TurnAlert>& alerts
) {
    std::vector<AlertColonyKey> keys;
    for (size_t ai = 0; ai < alerts.size(); ++ai) {
        const int cid = alerts[ai].colonyIndex;
        if (cid >= 0) {
            if (const auto* col = state.getColony(cid)) {
                keys.push_back({ai, col->x, col->y, col->name});
            }
        }
    }
    return keys;
}

void relocateAlertColonyKeys(
    const GameState& state,
    std::vector<TurnAlert>& alerts,
    const std::vector<AlertColonyKey>& keys
) {
    if (keys.empty()) {
        return;
    }
    const auto& colonies = state.getColonies();
    for (const auto& k : keys) {
        int relocated = -1;
        for (size_t ci = 0; ci < colonies.size(); ++ci) {
            if (colonies[ci].x == k.x && colonies[ci].y == k.y && k.name == colonies[ci].name) {
                relocated = static_cast<int>(ci);
                break;
            }
        }
        alerts[k.alertIdx].colonyIndex = relocated;
    }
}

struct RecordedTribeContact {
    std::optional<WoodcutEvent> woodcut;
    int newlyMetTribe = -1;
};

RecordedTribeContact recordNativeFirstContact(
    GameState& state,
    int humanNation,
    uint8_t rawTribeNation
) {
    RecordedTribeContact out;
    const uint8_t norm = NativeSystem::getNormalizedNation(rawTribeNation);
    if (humanNation >= 0 && humanNation < Colonize::NUM_NATIONS) {
        if (auto* rel = state.getIndianRelations(norm)) {
            const bool wasMet = (rel->meeting[humanNation].met & 0x20) != 0;
            rel->meeting[humanNation].met |= 0x20;
            if (!wasMet) {
                rel->aggr[humanNation].aggr = std::min<uint8_t>(rel->aggr[humanNation].aggr, 20);
                out.newlyMetTribe = static_cast<int>(norm);
            }
        }
    }
    if (norm == 0 && !state.getHeader().events.theIncaNation) {
        state.getHeader().events.theIncaNation = 1;
        out.woodcut = WoodcutEvent::TheIncaNation;
        return out;
    }
    if (norm == 1 && !state.getHeader().events.theAztecEmpire) {
        state.getHeader().events.theAztecEmpire = 1;
        out.woodcut = WoodcutEvent::TheAztecEmpire;
        return out;
    }
    if (norm >= 2 && !state.getHeader().events.meetingTheNatives) {
        state.getHeader().events.meetingTheNatives = 1;
        out.woodcut = WoodcutEvent::MeetingTheNatives;
        return out;
    }
    return out;
}

} // namespace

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
    if (state.isRevolution()) {
        return year >= 1850;
    }
    // Normal cutoff at 1800 unless War of Independence has begun
    return year >= 1800;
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
    return advanceTurn(state, gameData, nullptr);
}

TurnExecutionResult TurnSystem::advanceTurn(
    GameState& state,
    const Colonize::GameData& gameData,
    AI::AITurnManager* aiManager,
    bool deferHumanAutoMoves,
    bool deferAITurn
) {
    TurnExecutionResult result;
    const int humanNation = state.getHumanPlayerIndex();

    // Reset liberty bells produced last turn across all nations
    for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
        state.setLibertyBellsLastTurn(static_cast<Colonize::Nation>(n), 0);
    }

    // 1. Process colony turn production, growth, starvation, spoilage, and construction
    auto& colonies = state.getColonies();
    std::vector<int> vanishedColonyIndices;
    for (size_t cIdx = 0; cIdx < colonies.size(); ++cIdx) {
        auto& col = colonies[cIdx];
        const bool isHumanColony = (humanNation >= 0 && col.nation == static_cast<uint8_t>(humanNation));

        // Pre-turn SoL and Tory tracking (DOS 0x2DA80)
        const int diffIdx = std::clamp(static_cast<int>(state.getDifficulty()), 0, 4);
        const int toryThreshold = 10 - diffIdx;
        int solPctPre = Colony::getSonsOfLibertyPercent(col, state);
        const bool hadSol100 = ((col.statusFlags & Colony::kColonyFlagSol100) != 0) || (solPctPre >= 100);
        const bool hadSol50 = ((col.statusFlags & Colony::kColonyFlagSol50) != 0) || (solPctPre >= 50);
        const bool wasInefficient = (col.statusFlags & Colony::kColonyFlagToryInefficient) != 0;

        // Save pre-turn stock and deltas for food & cargo-ready checks
        int16_t prevStock[16];
        std::memcpy(prevStock, col.stock, sizeof(prevStock));
        auto deltas = Colony::calculateTurnProduction(col, state, &gameData);

        // Apply turn production to cargo stocks, hammers, and bell accumulation
        Colony::applyTurnProduction(col, state, &gameData);

        // Silver mine depletion (DOS 0x2E952 & 0x2D1FA): colonyTickAccum mod 50
        const int silverProduced = deltas[static_cast<size_t>(Colonize::CargoType::Silver)];
        for (int s = 0; s < silverProduced; ++s) {
            if ((std::rand() % (diffIdx + 2)) != 0) {
                col.colonyTickAccum = static_cast<uint8_t>(std::min<int>(255, col.colonyTickAccum + 1));
            }
        }
        if (col.colonyTickAccum >= 50) {
            col.colonyTickAccum = static_cast<uint8_t>(col.colonyTickAccum - 50);
            for (int dir = 0; dir < 8; ++dir) {
                const int8_t workerIdx = col.tiles[dir];
                if (workerIdx >= 0 && workerIdx < 32 &&
                    (col.occupation[workerIdx] == 6 || col.occupation[workerIdx] == 7)) {
                    int dx = 0, dy = 0;
                    Colony::getOffsetFromTileIndex(dir, dx, dy);
                    const int tx = col.x + dx;
                    const int ty = col.y + dy;
                    const int prime = Colony::getPrimeResourceAtTile(tx, ty, state, &gameData);
                    if (prime == 6 || prime == 12) {
                        if (depleteSilverMine(state, tx, ty) && isHumanColony) {
                            TurnAlert depAlert;
                            depAlert.kind = TurnAlertKind::MineDepleted;
                            depAlert.dialogName = "DEPLETION";
                            depAlert.placeholderString0 = std::string(col.name);
                            depAlert.colonyIndex = static_cast<int>(cIdx);
                            depAlert.tileX = tx;
                            depAlert.tileY = ty;
                            result.alerts.push_back(depAlert);
                        }
                        break;
                    }
                }
            }
        }

        // Cross accumulation (Story 2.8)
        int crosses = Colony::calculateCrossProduction(col, state, &gameData);
        if (col.nation < 4) {
            state.getNation(col.nation).crosses += static_cast<uint16_t>(crosses);
        }

        // Liberty Bell national accumulation (Story 4.1)
        int bells = Colony::calculateBellProduction(col, state, &gameData);
        if (col.nation < 4) {
            auto nat = static_cast<Colonize::Nation>(col.nation);
            state.setLibertyBellsTotal(nat, static_cast<uint16_t>(state.getLibertyBellsTotal(nat) + bells));
            state.setLibertyBellsLastTurn(nat, static_cast<uint16_t>(state.getLibertyBellsLastTurn(nat) + bells));
        }

        // Sieur de La Salle (Story 4.3): All new/growing colonies automatically receive a stockade when population reaches 3
        if (state.hasFoundingFather(col.nation, Colonize::FoundingFatherId::SieurDeLaSalle) &&
            col.population >= 3 && col.buildings.stockade == 0) {
            col.buildings.stockade = 1;
        }

        // Post-turn SoL and Tory tracking (DOS 0x2DA80..0x2DC55)
        int solPctPost = Colony::getSonsOfLibertyPercent(col, state);
        int toriesPost = std::max(0, (static_cast<int>(col.population) * (100 - solPctPost) + 50) / 100);
        bool isInefficientPost = (toriesPost >= toryThreshold);

        bool majorityChanged = false;
        const auto* cInfoSoL = (humanNation >= 0) ? gameData.getCountryByIndex(humanNation) : nullptr;
        const std::string homeCountryNameSoL = cInfoSoL ? cInfoSoL->name : "";

        if (solPctPost >= 100 && !hadSol100) {
            col.statusFlags |= (Colony::kColonyFlagSol100 | Colony::kColonyFlagSol50);
            if (isHumanColony && state.isReportRebelMajoritiesEnabled()) {
                TurnAlert alert;
                alert.kind = TurnAlertKind::RebelUnanimous;
                alert.dialogName = "REBELUNANIMOUS";
                alert.placeholderString0 = std::string(col.name);
                alert.placeholderString1 = homeCountryNameSoL;
                alert.colonyIndex = static_cast<int>(cIdx);
                alert.tileX = col.x;
                alert.tileY = col.y;
                result.alerts.push_back(alert);
                majorityChanged = true;
            }
        } else if (solPctPost < 95 && hadSol100) {
            col.statusFlags &= static_cast<uint8_t>(~Colony::kColonyFlagSol100);
            if (isHumanColony && state.isReportRebelMajoritiesEnabled()) {
                TurnAlert alert;
                alert.kind = TurnAlertKind::SonsOfLibertyChange;
                alert.dialogName = "TORYMINORITY";
                alert.placeholderString0 = std::string(col.name);
                alert.placeholderString1 = homeCountryNameSoL;
                alert.placeholderNumber0 = static_cast<uint32_t>(solPctPost);
                alert.colonyIndex = static_cast<int>(cIdx);
                alert.tileX = col.x;
                alert.tileY = col.y;
                result.alerts.push_back(alert);
                majorityChanged = true;
            }
            if (solPctPost < 50 && hadSol50) {
                col.statusFlags &= static_cast<uint8_t>(~Colony::kColonyFlagSol50);
                if (isHumanColony && state.isReportRebelMajoritiesEnabled()) {
                    TurnAlert alert;
                    alert.kind = TurnAlertKind::SonsOfLibertyChange;
                    alert.dialogName = "TORYMAJORITY";
                    alert.placeholderString0 = std::string(col.name);
                    alert.placeholderString1 = homeCountryNameSoL;
                    alert.placeholderNumber0 = static_cast<uint32_t>(solPctPost);
                    alert.colonyIndex = static_cast<int>(cIdx);
                    alert.tileX = col.x;
                    alert.tileY = col.y;
                    result.alerts.push_back(alert);
                }
            }
        } else if (solPctPost >= 50 && !hadSol50) {
            col.statusFlags |= Colony::kColonyFlagSol50;
            if (isHumanColony && state.isReportRebelMajoritiesEnabled()) {
                TurnAlert alert;
                alert.kind = TurnAlertKind::RebelMajority;
                alert.dialogName = "REBELMAJORITY";
                alert.placeholderString0 = std::string(col.name);
                alert.placeholderString1 = homeCountryNameSoL;
                alert.placeholderNumber0 = static_cast<uint32_t>(solPctPost);
                alert.colonyIndex = static_cast<int>(cIdx);
                alert.tileX = col.x;
                alert.tileY = col.y;
                result.alerts.push_back(alert);
                majorityChanged = true;
            }
        } else if (solPctPost < 50 && hadSol50) {
            col.statusFlags &= static_cast<uint8_t>(~Colony::kColonyFlagSol50);
            if (isHumanColony && state.isReportRebelMajoritiesEnabled()) {
                TurnAlert alert;
                alert.kind = TurnAlertKind::SonsOfLibertyChange;
                alert.dialogName = "TORYMAJORITY";
                alert.placeholderString0 = std::string(col.name);
                alert.placeholderString1 = homeCountryNameSoL;
                alert.placeholderNumber0 = static_cast<uint32_t>(solPctPost);
                alert.colonyIndex = static_cast<int>(cIdx);
                alert.tileX = col.x;
                alert.tileY = col.y;
                result.alerts.push_back(alert);
                majorityChanged = true;
            }
        }

        if (isHumanColony) {
            if (!majorityChanged && state.isReportSonsOfLibertyMembershipEnabled()) {
                if ((solPctPost / 10) > (solPctPre / 10)) {
                    TurnAlert alert;
                    alert.kind = TurnAlertKind::SonsOfLibertyChange;
                    alert.dialogName = "SONSUP";
                    alert.placeholderString0 = std::string(col.name);
                    alert.placeholderNumber0 = static_cast<uint32_t>(solPctPost);
                    alert.colonyIndex = static_cast<int>(cIdx);
                    alert.tileX = col.x;
                    alert.tileY = col.y;
                    result.alerts.push_back(alert);
                } else if (((solPctPost + 4) / 10) < (solPctPre / 10)) {
                    TurnAlert alert;
                    alert.kind = TurnAlertKind::SonsOfLibertyChange;
                    alert.dialogName = "SONSDOWN";
                    alert.placeholderString0 = std::string(col.name);
                    alert.placeholderNumber0 = static_cast<uint32_t>(solPctPost);
                    alert.colonyIndex = static_cast<int>(cIdx);
                    alert.tileX = col.x;
                    alert.tileY = col.y;
                    result.alerts.push_back(alert);
                }
            }
            if (isInefficientPost && !wasInefficient) {
                col.statusFlags |= Colony::kColonyFlagToryInefficient;
                if (state.isReportInefficientGovernmentEnabled()) {
                    TurnAlert alert;
                    alert.kind = TurnAlertKind::ToryInefficient;
                    alert.dialogName = "INEFFICIENT";
                    alert.placeholderString0 = std::string(col.name);
                    alert.placeholderNumber0 = static_cast<uint32_t>(toryThreshold);
                    alert.colonyIndex = static_cast<int>(cIdx);
                    alert.tileX = col.x;
                    alert.tileY = col.y;
                    result.alerts.push_back(alert);
                }
            } else if (!isInefficientPost && wasInefficient) {
                col.statusFlags &= static_cast<uint8_t>(~Colony::kColonyFlagToryInefficient);
                if (state.isReportInefficientGovernmentEnabled()) {
                    TurnAlert alert;
                    alert.kind = TurnAlertKind::ToryEfficient;
                    alert.dialogName = "EFFICIENT";
                    alert.placeholderString0 = std::string(col.name);
                    alert.colonyIndex = static_cast<int>(cIdx);
                    alert.tileX = col.x;
                    alert.tileY = col.y;
                    result.alerts.push_back(alert);
                }
            } else if (isInefficientPost) {
                col.statusFlags |= Colony::kColonyFlagToryInefficient;
            }
        } else {
            if (isInefficientPost) {
                col.statusFlags |= Colony::kColonyFlagToryInefficient;
            } else {
                col.statusFlags &= static_cast<uint8_t>(~Colony::kColonyFlagToryInefficient);
            }
        }

        // A. Check building / unit production (Story 2.5)
        if (col.buildingInProduction != 255) {
            const int prodIdx = col.buildingInProduction;
            int cost = Colony::getProjectCost(prodIdx, &gameData);
            int toolsReq = Colony::getProjectToolsRequired(prodIdx, &gameData);
            if (col.hammers >= cost) {
                if (prodIdx < 42 && Colony::hasBuilding(col.buildings, prodIdx)) {
                    Colony::setFlashChangeButton(col, true);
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
                        if (isHumanColony && state.isReportToolsNeededForProductionEnabled()) {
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
                        bool blockedByWagonCap = false;
                        int colonyCount = 0;
                        if (prodIdx >= 42 &&
                            Colony::getProjectUnitType(prodIdx) == Colonize::UnitType::WagonTrain) {
                            int wagonCount = 0;
                            for (const auto& c : state.getColonies()) {
                                if (c.nation == col.nation) colonyCount++;
                            }
                            for (const auto& u : state.getUnits()) {
                                if (u.type == static_cast<uint8_t>(Colonize::UnitType::WagonTrain) &&
                                    u.owner == col.nation) {
                                    wagonCount++;
                                }
                            }
                            if (wagonCount >= colonyCount) {
                                blockedByWagonCap = true;
                            }
                        }

                        const bool blockedByUnitCap = (prodIdx >= 42 && !state.canCreateUnit());

                        if (blockedByWagonCap) {
                            Colony::setFlashChangeButton(col, true);
                            if (isHumanColony) {
                                TurnAlert alert;
                                alert.kind = TurnAlertKind::NoMoreWagons;
                                alert.dialogName = "NOMOREWAGONS";
                                alert.placeholderString0 = std::string(col.name);
                                alert.placeholderNumber0 = static_cast<uint32_t>(colonyCount);
                                alert.colonyIndex = static_cast<int>(cIdx);
                                alert.tileX = col.x;
                                alert.tileY = col.y;
                                result.alerts.push_back(alert);
                            }
                        } else if (blockedByUnitCap) {
                            Colony::setFlashChangeButton(col, true);
                            if (isHumanColony) {
                                TurnAlert alert;
                                alert.kind = TurnAlertKind::TooManyUnits;
                                alert.dialogName = "TOOMANYUNITS";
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
                                col.warehouseLevel = static_cast<uint8_t>(
                                    Colony::getBuildingTier(col.buildings.warehouse));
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
                            Colony::setFlashChangeButton(col, true);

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
                            if (!paired) { s.teacherIdx = static_cast<uint8_t>(i); break; }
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
                                        s.studentIdx = static_cast<uint8_t>(i);
                                        s.turnsWorked = 0;
                                        s.turnsRequired = static_cast<uint8_t>(Colony::getTurnsRequiredForEducation(col.profession[i], col.profession[s.teacherIdx], &gameData));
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
                            if (isHumanColony && state.isReportWhenColonistsTrainedEnabled()) {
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
                            if (isHumanColony && state.isReportWhenColonistsTrainedEnabled()) {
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

        // C. Food Growth & Starvation (Story 2.6 & Story 12.2)
        const int foodIdx = static_cast<int>(Colonize::CargoType::Food);
        if (col.stock[foodIdx] >= 200) {
            if (!state.canCreateUnit()) {
                col.stock[foodIdx] = 200;
                if (isHumanColony) {
                    TurnAlert alert;
                    alert.kind = TurnAlertKind::TooManyUnits;
                    alert.dialogName = "TOOMANYUNITS";
                    alert.colonyIndex = static_cast<int>(cIdx);
                    alert.tileX = col.x;
                    alert.tileY = col.y;
                    result.alerts.push_back(alert);
                }
            } else {
                col.stock[foodIdx] -= 200;
                Colonize::UnitData unit{};
                unit.x = col.x;
                unit.y = col.y;
                unit.owner = col.nation;
                unit.moves = 0;
                unit.order = 0;
                unit.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
                unit.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
                unit.homeSettlementIdx = -1;
                int newUnitIdx = state.addUnit(unit);

                if (isHumanColony && newUnitIdx >= 0) {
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
            }
        } else if (static_cast<int>(prevStock[foodIdx]) + deltas[foodIdx] < 0) {
            col.stock[foodIdx] = 0;
            if (col.population > 1) {
                const int removedIdx = static_cast<int>(col.population) - 1;
                col.population--;
                col.rebelDivisor = (col.rebelDivisor > 100) ? (col.rebelDivisor - 100) : 1;
                if (removedIdx >= 0 && removedIdx < 32) {
                    col.occupation[removedIdx] = 255;
                    col.profession[removedIdx] = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
                }
                for (int t = 0; t < 8; ++t) {
                    if (col.tiles[t] == removedIdx) {
                        col.tiles[t] = -1;
                    }
                }
                for (int s = 0; s < 3; ++s) {
                    if (col.schoolSlots[s].teacherIdx == removedIdx) {
                        col.schoolSlots[s].teacherIdx = 255;
                        col.schoolSlots[s].turnsWorked = 0;
                    }
                    if (col.schoolSlots[s].studentIdx == removedIdx) {
                        col.schoolSlots[s].studentIdx = 255;
                        col.schoolSlots[s].turnsWorked = 0;
                    }
                }
                if (isHumanColony && state.isReportFoodShortagesEnabled()) {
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
                if (isHumanColony && state.isReportFoodShortagesEnabled()) {
                    TurnAlert alert;
                    alert.kind = TurnAlertKind::ColonyVanished;
                    alert.dialogName = "VANISH";
                    alert.placeholderString0 = std::string(col.name);
                    alert.colonyIndex = -1;
                    alert.tileX = col.x;
                    alert.tileY = col.y;
                    result.alerts.push_back(alert);
                }
                vanishedColonyIndices.push_back(static_cast<int>(cIdx));
                continue;
            }
        } else if (col.stock[foodIdx] <= 6 && deltas[foodIdx] < 0 &&
                   isHumanColony && state.isReportFoodShortagesEnabled()) {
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

        // C2. Raw material shortages for indoor artisans (@LUMBER, @COTTON, @TOBACCO, @CANESUGAR, @FURS, @ORE, @TOOLS)
        if (isHumanColony && state.isReportRawMaterialsShortagesEnabled()) {
            struct RawWorkerMap {
                uint8_t occupation;
                uint8_t rawCargo;
                const char* dlg;
            };
            static const RawWorkerMap kArtisans[] = {
                {9, static_cast<uint8_t>(Colonize::CargoType::Sugar), "CANESUGAR"},
                {10, static_cast<uint8_t>(Colonize::CargoType::Tobacco), "TOBACCO"},
                {11, static_cast<uint8_t>(Colonize::CargoType::Cotton), "COTTON"},
                {12, static_cast<uint8_t>(Colonize::CargoType::Furs), "FURS"},
                {13, static_cast<uint8_t>(Colonize::CargoType::Lumber), "LUMBER"},
                {14, static_cast<uint8_t>(Colonize::CargoType::Ore), "ORE"},
                {15, static_cast<uint8_t>(Colonize::CargoType::Tools), "TOOLS"}
            };
            bool emittedRaw[16]{};
            for (int ci = 0; ci < static_cast<int>(col.population) && ci < 32; ++ci) {
                for (const auto& m : kArtisans) {
                    if (col.occupation[ci] == m.occupation && !emittedRaw[m.rawCargo]) {
                        if (col.stock[m.rawCargo] == 0 && deltas[m.rawCargo] <= 0) {
                            emittedRaw[m.rawCargo] = true;
                            TurnAlert alert;
                            alert.kind = TurnAlertKind::RawMaterialShortage;
                            alert.dialogName = m.dlg;
                            alert.placeholderString0 = std::string(col.name);
                            alert.colonyIndex = static_cast<int>(cIdx);
                            alert.tileX = col.x;
                            alert.tileY = col.y;
                            result.alerts.push_back(alert);
                        }
                    }
                }
            }
        }

        // D. Custom House automated export (runs BEFORE spoilage; bypasses boycotts; 0% rev tax)
        if (col.buildings.customHouse > 0 && col.nation < 4) {
            uint16_t customHouseBits = 0;
            std::memcpy(&customHouseBits, &col.customHouse, sizeof(uint16_t));
            auto nat = static_cast<Colonize::Nation>(col.nation);
            const bool isRev = state.isRevolution();
            const int taxRate = isRev ? 0 : state.getTaxRate(nat);

            for (int s = 1; s < 16; ++s) {
                if (((customHouseBits >> s) & 1) != 0 && col.stock[s] >= 100) {
                    const int exportAmount = col.stock[s] - 50;
                    const auto cargoType = static_cast<Colonize::CargoType>(s);
                    const int unitPrice = TradeRouteSystem::getEuroBidPrice(state, nat, cargoType);
                    if (unitPrice > 0) {
                        const int grossRevenue = exportAmount * unitPrice;
                        const int tax = (grossRevenue * taxRate) / 100;
                        const int netRevenue = grossRevenue - tax;
                        col.stock[s] = 50;
                        state.setGold(nat, state.getGold(nat) + static_cast<uint32_t>(netRevenue));
                        state.setTradeGold(nat, cargoType, state.getTradeGold(nat, cargoType) + grossRevenue);
                        auto& nationData = state.getNation(col.nation);
                        nationData.kingRefTaxPool += tax;
                        nationData.netTradeRevenue += netRevenue;
                        TradeRouteSystem::applyMarketVolumeDrift(state, gameData, nat, cargoType, exportAmount);

                        if (isHumanColony) {
                            const auto& misc = gameData.getLabelSectionLines("MISC");
                            const auto& cmsg = gameData.getLabelSectionLines("CMESSAGE");
                            const std::string sellsWord = (47 < misc.size()) ? misc[47] : "sells";
                            const std::string forWord = (48 < misc.size()) ? misc[48] : "for";
                            const std::string taxWord = (17 < cmsg.size()) ? cmsg[17] : "% Tax:";
                            const std::string netWord = (18 < cmsg.size()) ? cmsg[18] : ". Net:";
                            const std::string cargoName = (s < static_cast<int>(gameData.getCargos().size()))
                                ? gameData.getCargos()[s].name : "Goods";
                            std::string msg = std::string(col.name) + " " + sellsWord + " " +
                                              std::to_string(exportAmount) + " " + cargoName + " " +
                                              forWord + " " + std::to_string(grossRevenue);
                            if (taxRate > 0) {
                                msg += " (" + std::to_string(taxRate) + taxWord + " " +
                                       std::to_string(tax) + netWord + " " +
                                       std::to_string(netRevenue) + ")";
                            }
                            result.statusMessages.push_back(std::move(msg));
                        }
                    }
                }
            }
        }

        // E. Warehouse capacity & Cargo spoilage (runs unconditionally on unexported stock; Food 0 exempt)
        const int cap = Colony::getWarehouseCapacity(col);
        int spoiledCount = 0;
        int lastSpoiledCargo = -1;
        int lastSpoiledExcess = 0;
        for (int s = 1; s < 16; ++s) {
            if (col.stock[s] > cap) {
                lastSpoiledExcess = col.stock[s] - cap;
                lastSpoiledCargo = s;
                col.stock[s] = static_cast<int16_t>(cap);
                spoiledCount++;
            }
        }
        if (spoiledCount > 0 && isHumanColony) {
            const bool hasExpansion = (col.buildings.warehouse >= 2);
            TurnAlert alert;
            alert.kind = TurnAlertKind::WarehouseExceeded;
            alert.placeholderString0 = std::string(col.name);
            alert.colonyIndex = static_cast<int>(cIdx);
            alert.tileX = col.x;
            alert.tileY = col.y;
            if (spoiledCount == 1) {
                alert.dialogName = hasExpansion ? "SPOIL3" : "SPOIL1";
                alert.placeholderNumber0 = static_cast<uint32_t>(lastSpoiledExcess);
                alert.placeholderString1 = (lastSpoiledCargo >= 0 && lastSpoiledCargo < static_cast<int>(gameData.getCargos().size()))
                    ? gameData.getCargos()[lastSpoiledCargo].name : "Goods";
            } else {
                alert.dialogName = hasExpansion ? "SPOIL4" : "SPOIL2";
            }
            result.alerts.push_back(alert);
        }

        // F. New Cargo Ready notifications (@CARGOREADY0..2)
        if (isHumanColony && state.isReportNewCargosAvailableEnabled()) {
            for (int s = 1; s < 16; ++s) {
                const bool hitCap = (col.stock[s] >= cap && prevStock[s] < cap);
                const bool hitHold = (col.stock[s] >= 100 && prevStock[s] < 100);
                if (!hitCap && !hitHold) continue;

                TurnAlert alert;
                alert.kind = TurnAlertKind::CargoReady;
                alert.placeholderString0 = std::string(col.name);
                alert.placeholderString1 = (s < static_cast<int>(gameData.getCargos().size()))
                    ? gameData.getCargos()[s].name : "Goods";
                alert.colonyIndex = static_cast<int>(cIdx);
                alert.tileX = col.x;
                alert.tileY = col.y;
                if (hitCap) {
                    alert.dialogName = (col.buildings.warehouse >= 2) ? "CARGOREADY2" : "CARGOREADY1";
                    alert.placeholderNumber0 = static_cast<uint32_t>(cap);
                } else {
                    alert.dialogName = "CARGOREADY0";
                }
                result.alerts.push_back(alert);
            }
        }
    }

    // Remove any vanished colonies (population <= 1 starved) in reverse index order
    for (auto it = vanishedColonyIndices.rbegin(); it != vanishedColonyIndices.rend(); ++it) {
        const int vIdx = *it;
        TradeRouteSystem::onColonyRemoved(state, vIdx);
        state.removeColony(vIdx);
        for (auto& alert : result.alerts) {
            if (alert.colonyIndex == vIdx) {
                alert.colonyIndex = -1;
            } else if (alert.colonyIndex > vIdx) {
                --alert.colonyIndex;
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

    {
        auto unitKeys = captureAlertUnitKeys(state, result.alerts);
        UnitActionSystem::advanceTurnUnits(state, gameData, !deferHumanAutoMoves);
        relocateAlertUnitKeys(state, result.alerts, unitKeys);
    }

    // Transatlantic Voyages Progression (Story 3.2 & 12.5)
    std::vector<int> treasureUnitsToRemove;
    for (size_t i = 0; i < state.getUnits().size(); ++i) {
        auto& u = state.getUnits()[i];
        if (u.type == 0xFF || !MovementSystem::isNavalUnit(gameData, u.type)) continue;
        if (!u.isInEuropeOrTransit()) continue;

        const auto transitState = u.getEuropeTransitState();
        const int turns = u.getTransitTurns();

        if (transitState == Colonize::EuropeTransitState::BoundForEurope ||
            transitState == Colonize::EuropeTransitState::ExpectedSoonInEurope) {
            if (transitState == Colonize::EuropeTransitState::BoundForEurope) {
                if (turns > 2) {
                    u.setTransitTurns(turns - 1);
                } else {
                    // One turn remaining before arriving in Europe ("Expected Soon")
                    auto contained = MovementSystem::getContainedUnits(state, gameData, static_cast<int>(i));
                    u.setTransitTurns(1);
                    u.setEuropeTransitState(Colonize::EuropeTransitState::ExpectedSoonInEurope, u.owner);
                    for (int cargoIdx : contained) {
                        if (auto* c = state.getUnit(cargoIdx)) {
                            c->setEuropeTransitState(Colonize::EuropeTransitState::ExpectedSoonInEurope, u.owner);
                        }
                    }
                }
            } else {
                // ExpectedSoonInEurope -> Arrives in European harbor basin!
                bool hasCommodityCargo = false;
                const int activeHolds = u.getActiveCommodityHoldCount();
                for (int s = 0; s < activeHolds; ++s) {
                    if (u.cargoHold[s] > 0) {
                        hasCommodityCargo = true;
                        break;
                    }
                }
                if (static_cast<int>(u.owner) == humanNation &&
                    hasCommodityCargo &&
                    !state.getHeader().events.cargoFromTheNewWorld) {
                    state.getHeader().events.cargoFromTheNewWorld = 1;
                    result.woodcutEvents.push_back(WoodcutEvent::CargoFromNewWorld);
                }

                u.setTransitTurns(0);
                auto contained = MovementSystem::getContainedUnits(state, gameData, static_cast<int>(i));
                for (int cargoIdx : contained) {
                    if (auto* c = state.getUnit(cargoIdx)) {
                        if (c->type == static_cast<uint8_t>(Colonize::UnitType::Treasure)) {
                            // Liquidate Galleon-carried Treasure Train in Europe (@LOOTCASH)
                            const int grossGold = (c->profession > 0)
                                ? (static_cast<int>(c->profession) * 100)
                                : 1000;
                            const auto nat = static_cast<Colonize::Nation>(u.owner < Colonize::NUM_NATIONS ? u.owner : 0);
                            const int taxRate = state.isRevolution() ? 0 : static_cast<int>(state.getTaxRate(nat));
                            const int netGold = std::max(0, grossGold - (grossGold * taxRate) / 100);
                            state.setGold(nat, state.getGold(nat) + static_cast<uint32_t>(netGold));

                            if (static_cast<int>(u.owner) == humanNation) {
                                const auto* cInfo = gameData.getCountryByIndex(u.owner);
                                TurnAlert lootAlert;
                                lootAlert.kind = TurnAlertKind::TreasureDelivered;
                                lootAlert.dialogName = "LOOTCASH";
                                lootAlert.placeholderString0 = cInfo ? cInfo->nationality : "";
                                lootAlert.placeholderString1 = cInfo ? cInfo->homePort : "";
                                lootAlert.placeholderNumber0 = static_cast<uint32_t>(grossGold);
                                lootAlert.placeholderNumber1 = static_cast<uint32_t>(taxRate);
                                lootAlert.placeholderNumber2 = static_cast<uint32_t>(netGold);
                                result.alerts.push_back(lootAlert);
                            }
                            c->transportChain.prevUnitIdx = -1;
                            c->transportChain.nextUnitIdx = -1;
                            treasureUnitsToRemove.push_back(cargoIdx);
                            continue;
                        }
                        c->setEuropeTransitState(Colonize::EuropeTransitState::Docks, u.owner);
                        c->transportChain.prevUnitIdx = -1;
                        c->transportChain.nextUnitIdx = -1;
                    }
                }
                u.transportChain.prevUnitIdx = -1;
                u.transportChain.nextUnitIdx = -1;
                u.setEuropeTransitState(Colonize::EuropeTransitState::InPort, u.owner);
                u.setGoToEurope(false);
                MovementSystem::recalculateHoldsOccupied(state, gameData, static_cast<int>(i));

                if (static_cast<int>(u.owner) == humanNation &&
                    u.order != UnitActionSystem::kOrderTradeRoute) {
                    TurnAlert arrivalAlert;
                    arrivalAlert.kind = TurnAlertKind::ShipArrivedEurope;
                    arrivalAlert.targetUnitIndex = static_cast<int>(i);
                    result.alerts.push_back(arrivalAlert);
                }
            }
        } else if (transitState == Colonize::EuropeTransitState::BoundForAmerica ||
                   transitState == Colonize::EuropeTransitState::ExpectedSoonInAmerica) {
            if (transitState == Colonize::EuropeTransitState::BoundForAmerica) {
                if (turns > 2) {
                    u.setTransitTurns(turns - 1);
                } else {
                    auto contained = MovementSystem::getContainedUnits(state, gameData, static_cast<int>(i));
                    u.setTransitTurns(1);
                    u.setEuropeTransitState(Colonize::EuropeTransitState::ExpectedSoonInAmerica, u.owner);
                    for (int cargoIdx : contained) {
                        if (auto* c = state.getUnit(cargoIdx)) {
                            c->setEuropeTransitState(Colonize::EuropeTransitState::ExpectedSoonInAmerica, u.owner);
                        }
                    }
                }
            } else {
                // Arrives back in the New World!
                int prefX = u.getGotoX();
                int prefY = u.getGotoY();
                if (prefX == 0 && prefY == 0 && u.owner < Colonize::NUM_NATIONS) {
                    const auto nation = static_cast<Colonize::Nation>(u.owner);
                    prefX = state.getLastSeaLaneX(nation);
                    prefY = state.getLastSeaLaneY(nation);
                }
                if (prefX < 0 || prefX >= state.getMapWidth() || prefY < 0 || prefY >= state.getMapHeight() ||
                    (prefX == 0 && prefY == 0)) {
                    prefX = state.getMapWidth() - 2;
                    prefY = state.getMapHeight() / 2;
                }
                const SDL_Point arrival = MovementSystem::findHighSeasArrivalTile(state, u.owner, prefX, prefY);
                auto contained = MovementSystem::getContainedUnits(state, gameData, static_cast<int>(i));
                u.setMapPosition(static_cast<uint16_t>(arrival.x), static_cast<uint16_t>(arrival.y));
                u.moves = 0;
                u.setTransitTurns(0);

                for (int cargoIdx : contained) {
                    if (auto* c = state.getUnit(cargoIdx)) {
                        c->setMapPosition(static_cast<uint16_t>(arrival.x), static_cast<uint16_t>(arrival.y));
                    }
                }
                state.updateUnitLayer1Bit(arrival.x, arrival.y);
                FogOfWarSystem::revealTilesAround(state, gameData, static_cast<int>(i));
            }
        }
    }

    if (!treasureUnitsToRemove.empty()) {
        std::sort(treasureUnitsToRemove.rbegin(), treasureUnitsToRemove.rend());
        treasureUnitsToRemove.erase(
            std::unique(treasureUnitsToRemove.begin(), treasureUnitsToRemove.end()),
            treasureUnitsToRemove.end()
        );
        for (int idx : treasureUnitsToRemove) {
            state.removeUnit(idx);
            for (auto& alert : result.alerts) {
                if (isUnitIndexAlert(alert.kind)) {
                    if (alert.targetUnitIndex == idx) {
                        alert.targetUnitIndex = -1;
                    } else if (alert.targetUnitIndex > idx) {
                        --alert.targetUnitIndex;
                    }
                }
            }
        }
    }

    // Automated Trade Route execution (runs after unit move refresh and transatlantic arrivals)
    auto preRouteUnitKeys = captureAlertUnitKeys(state, result.alerts);
    auto routeResults = TradeRouteSystem::advanceTradeRouteUnits(state, gameData, !deferHumanAutoMoves);
    relocateAlertUnitKeys(state, result.alerts, preRouteUnitKeys);
    for (const auto& r : routeResults) {
        const auto* u = state.getUnit(r.unitIndex);
        if (!u || static_cast<int>(u->owner) != humanNation) continue;
        if (r.routeLoopTriggered) {
            TurnAlert alert;
            alert.kind = TurnAlertKind::TradeRouteLoop;
            alert.dialogName = "ROUTELOOP";
            alert.placeholderString0 = r.routeName;
            alert.targetUnitIndex = r.unitIndex;
            alert.tileX = r.tileX;
            alert.tileY = r.tileY;
            result.alerts.push_back(alert);
        } else if (r.revolutionBlockedEurope) {
            TurnAlert alert;
            alert.kind = TurnAlertKind::TradeRouteEuropeBlocked;
            alert.dialogName = "EUROPENOTLEAVE";
            alert.targetUnitIndex = r.unitIndex;
            alert.tileX = r.tileX;
            alert.tileY = r.tileY;
            result.alerts.push_back(alert);
        }
    }

    // Immigration & Cross Milestones (VICEROY.EXE 0x35BD0..0x35CB4, 0x3620F..0x36361)
    for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
        if (state.getPlayerControl(n) == Colonize::PlayerControl::Withdrawn) {
            continue;
        }
        auto nation = static_cast<Colonize::Nation>(n);
        const bool skipImmigration = (state.isRevolution() && n == humanNation);
        if (!skipImmigration) {
            int baseCrosses = 0;
            int required = calculateCrossesNeeded(state, nation, &baseCrosses);
            state.getNation(n).crossesNeeded = static_cast<int16_t>(required);

            int currentCrosses = std::max(0, static_cast<int>(state.getCrosses(nation)) + baseCrosses);
            state.setCrosses(nation, static_cast<uint16_t>(currentCrosses));

            const bool isHumanBrewster =
                (static_cast<int>(nation) == humanNation) &&
                state.hasFoundingFather(static_cast<uint8_t>(nation), Colonize::FoundingFatherId::WilliamBrewster);
            if (currentCrosses >= required && state.canCreateUnit()) {
                state.setCrosses(nation, 0);
                state.setRecruitCount(nation, static_cast<uint8_t>(std::min(255, static_cast<int>(state.getRecruitCount(nation)) + 1)));

                if (isHumanBrewster) {
                    state.getNation(n).crossesNeeded =
                        static_cast<int16_t>(calculateCrossesNeeded(state, nation));
                    const auto* cInfo = gameData.getCountryByIndex(humanNation);
                    TurnAlert brewsterAlert;
                    brewsterAlert.kind = TurnAlertKind::BrewsterRecruitChoice;
                    brewsterAlert.dialogName = "RECRUITCHOOSE";
                    brewsterAlert.placeholderString0 = cInfo ? cInfo->homePort : "";
                    brewsterAlert.placeholderString1 = cInfo ? cInfo->name : "";
                    result.alerts.push_back(brewsterAlert);
                } else {
                    const int slot = std::rand() % 3;
                    uint8_t prof = state.getRecruit(nation, slot);
                    const uint8_t replacement =
                        ExplorationSystem::rollRecruitProfession(state, gameData, nation);
                    state.setRecruit(nation, slot, replacement);

                    // Spawn new immigrant recruit on the docks
                    Colonize::UnitData recruitUnit{};
                    recruitUnit.owner = static_cast<uint8_t>(nation);
                    UnitActionSystem::configureEuropeDockUnitType(recruitUnit, prof);
                    recruitUnit.order = UnitActionSystem::kOrderSentry;
                    recruitUnit.setEuropeTransitState(Colonize::EuropeTransitState::Docks, static_cast<uint8_t>(nation));
                    state.addUnit(recruitUnit);

                    state.getNation(n).crossesNeeded =
                        static_cast<int16_t>(calculateCrossesNeeded(state, nation));

                    if (static_cast<int>(nation) == humanNation) {
                        const uint8_t displayProf =
                            (prof == static_cast<uint8_t>(Colonize::Profession::IndianConvert))
                                ? static_cast<uint8_t>(Colonize::Profession::FreeColonist)
                                : prof;
                        std::string profName;
                        const auto* profInfo = gameData.getProfessionByIndex(displayProf);
                        if (profInfo) {
                            profName = profInfo->expertTitle.empty()
                                           ? profInfo->name
                                           : profInfo->expertTitle;
                        }
                        const auto* cInfo = gameData.getCountryByIndex(humanNation);
                        TurnAlert unrestAlert;
                        unrestAlert.kind = TurnAlertKind::NewImmigrant;
                        unrestAlert.dialogName = "UNREST";
                        unrestAlert.placeholderString0 = cInfo ? cInfo->homePort : "";
                        unrestAlert.placeholderString1 = profName;
                        unrestAlert.extraString0 = cInfo ? cInfo->name : "";
                        result.alerts.push_back(unrestAlert);
                    }
                }
            }
        }

        // Thomas Paine's +(taxRate)% Liberty Bell bonus is applied per colony in Colony::calculateBellProduction.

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

        const uint8_t revPct = static_cast<uint8_t>(std::clamp(state.calculateRebelSentiment(nation), 0, 100));
        state.getNation(n).rebelPercent = revPct;
        if (n == humanNation) {
            state.getHeader().rebelSentimentPercent = static_cast<int16_t>(revPct);
        }

        // Story 7.2: King REF scaling before revolution
        if (!state.isRevolution() && static_cast<int>(nation) == humanNation) {
            uint32_t currentBells = state.getLibertyBellsTotal(nation);
            uint32_t lastBells = state.getLastKingBuyBells();
            if (currentBells >= lastBells + 100) {
                // Add unit to Royal Expeditionary Force deterministically from bell step:
                // 0: Regulars, 1: Cavalry, 2: Man-O-War, 3: Artillery
                const int step = static_cast<int>((lastBells / 100) % 10);
                const int unitChoice = (step < 5) ? 0 : ((step < 8) ? 1 : ((step == 8) ? 3 : 2));
                state.setExpeditionaryForce(unitChoice, state.getExpeditionaryForce(unitChoice) + 1);
                state.setLastKingBuyBells(currentBells);

                TurnAlert alert;
                alert.kind = TurnAlertKind::KingBuyForce;
                alert.dialogName = "KINGBUY";
                static constexpr Colonize::UnitType kRefTypes[4] = {
                    Colonize::UnitType::ToryRegular,
                    Colonize::UnitType::ToryCavalry,
                    Colonize::UnitType::ManOWar,
                    Colonize::UnitType::Artillery
                };
                const auto* unitInfo = gameData.getUnitByIndex(static_cast<int>(kRefTypes[unitChoice]));
                alert.placeholderString0 = unitInfo ? unitInfo->name : "";
                result.alerts.push_back(alert);
            }
        }

        // Story 7.5: Post-declaration bells & French Foreign Intervention
        if (state.isRevolution() && static_cast<int>(nation) == humanNation) {
            int bellsThisTurn = state.getLibertyBellsLastTurn(nation);
            if (!state.isForeignInterventionOccurred()) {
                state.addPostDeclarationBells(bellsThisTurn);
                int totalPostBells = state.getPostDeclarationBells();
                int threshold = state.getInterventionBellsThreshold();
                if (threshold == 0) {
                    threshold = 100 * (static_cast<int>(state.getDifficulty()) + 1);
                    state.setInterventionBellsThreshold(threshold);
                }

                const int storedAlly = state.getHeader().interventionAllyNation;
                const int allyIdx = (storedAlly >= 0 && storedAlly < Colonize::NUM_NATIONS && storedAlly != humanNation)
                    ? storedAlly
                    : ((humanNation == 1) ? 2 : 1);
                const auto* allyCountry = gameData.getCountryByIndex(allyIdx);
                const std::string allyName = allyCountry ? allyCountry->name : state.getPlayer(allyIdx).country;
                const std::string allyNat = allyCountry ? allyCountry->nationality : allyName;

                // Advisory notification when post-declaration bells reach 75% of threshold
                if (!state.isInterventionConsidered() && totalPostBells >= (threshold * 3) / 4) {
                    state.setInterventionConsidered(true);
                    TurnAlert alert;
                    alert.kind = TurnAlertKind::InterventionConsidered;
                    alert.dialogName = "CONSIDER";
                    alert.placeholderString0 = allyName;
                    alert.placeholderNumber0 = (totalPostBells < threshold) ? (threshold - totalPostBells) : 0;
                    result.alerts.push_back(alert);
                }

                if (totalPostBells >= threshold) {
                    state.setForeignInterventionOccurred(true);

                    // Find largest friendly coastal port colony (fall back to any friendly colony only for land troops)
                    int bestPortIdx = -1;
                    int maxPortPop = -1;
                    int bestAnyIdx = -1;
                    int maxAnyPop = -1;
                    for (size_t c = 0; c < state.getColonies().size(); ++c) {
                        const auto& col = state.getColonies()[c];
                        if (col.nation == humanNation) {
                            if (col.population > maxAnyPop) {
                                maxAnyPop = col.population;
                                bestAnyIdx = static_cast<int>(c);
                            }
                            if (Colony::isCoastal(col, state) && col.population > maxPortPop) {
                                maxPortPop = col.population;
                                bestPortIdx = static_cast<int>(c);
                            }
                        }
                    }
                    if (bestPortIdx < 0) {
                        bestPortIdx = bestAnyIdx;
                    }

                    std::string portName = "Colony";
                    int spawnX = 10, spawnY = 10;
                    int seaSpawnX = -1, seaSpawnY = -1;
                    if (bestPortIdx >= 0) {
                        const auto& portCol = state.getColonies()[bestPortIdx];
                        portName = portCol.name;
                        spawnX = portCol.x;
                        spawnY = portCol.y;
                        if (Colony::isCoastal(portCol, state)) {
                            seaSpawnX = spawnX;
                            seaSpawnY = spawnY;
                        }
                    }
                    if (seaSpawnX < 0) {
                        for (int y = 0; y < state.getMapHeight() && seaSpawnX < 0; ++y) {
                            for (int x = 0; x < state.getMapWidth(); ++x) {
                                if (MovementSystem::isWaterTile(state, x, y)) {
                                    seaSpawnX = x;
                                    seaSpawnY = y;
                                    break;
                                }
                            }
                        }
                        if (seaSpawnX < 0) {
                            seaSpawnX = spawnX;
                            seaSpawnY = spawnY;
                        }
                    }

                    std::string friendLeader = allyNat;
                    if (const auto* friendEntry = gameData.getGameEntry("FRIEND")) {
                        if (allyIdx >= 0 && allyIdx < static_cast<int>(friendEntry->lines.size())) {
                            const std::string line = friendEntry->lines[allyIdx].getPlainText();
                            if (!line.empty()) {
                                friendLeader = line;
                            }
                        }
                    }

                    // Alert 1: @INTERVENTION
                    TurnAlert alertIntervene;
                    alertIntervene.kind = TurnAlertKind::ForeignIntervention;
                    alertIntervene.dialogName = "INTERVENTION";
                    alertIntervene.placeholderString0 = allyName;
                    alertIntervene.placeholderString1 = state.getPlayer(humanNation).country;
                    alertIntervene.placeholderString2 = friendLeader;
                    alertIntervene.placeholderString3 = portName;
                    alertIntervene.placeholderString4 = allyNat;
                    result.alerts.push_back(alertIntervene);

                    // Alert 2: @INTERVENE
                    TurnAlert alertArrival;
                    alertArrival.kind = TurnAlertKind::InterventionForceArrived;
                    alertArrival.dialogName = "INTERVENE";
                    alertArrival.placeholderString0 = portName;
                    alertArrival.placeholderString1 = allyNat;
                    result.alerts.push_back(alertArrival);

                    // Donate 2 Men-O'-War warships + 2 Continental Army + 2 Continental Cavalry
                    int addedMow = 0;
                    int addedArmy = 0;
                    int addedCav = 0;
                    for (int m = 0; m < 2; ++m) {
                        Colonize::UnitData mow{};
                        mow.type = static_cast<uint8_t>(Colonize::UnitType::ManOWar);
                        mow.owner = humanNation;
                        mow.x = static_cast<uint16_t>(seaSpawnX);
                        mow.y = static_cast<uint16_t>(seaSpawnY);
                        if (state.addUnit(mow) >= 0) {
                            ++addedMow;
                        }
                    }
                    for (int c = 0; c < 2; ++c) {
                        Colonize::UnitData ca{};
                        ca.type = static_cast<uint8_t>(Colonize::UnitType::ContinentalArmy);
                        ca.profession = static_cast<uint8_t>(Colonize::Profession::VeteranSoldier);
                        ca.owner = humanNation;
                        ca.x = static_cast<uint16_t>(spawnX);
                        ca.y = static_cast<uint16_t>(spawnY);
                        if (state.addUnit(ca) >= 0) {
                            ++addedArmy;
                        }

                        Colonize::UnitData cc{};
                        cc.type = static_cast<uint8_t>(Colonize::UnitType::ContinentalCavalry);
                        cc.profession = static_cast<uint8_t>(Colonize::Profession::VeteranDragoon);
                        cc.owner = humanNation;
                        cc.x = static_cast<uint16_t>(spawnX);
                        cc.y = static_cast<uint16_t>(spawnY);
                        if (state.addUnit(cc) >= 0) {
                            ++addedCav;
                        }
                    }
                    state.setInterventionForce(0, static_cast<uint16_t>(state.getInterventionForce(0) + addedArmy));
                    state.setInterventionForce(1, static_cast<uint16_t>(state.getInterventionForce(1) + addedCav));
                    state.setInterventionForce(2, static_cast<uint16_t>(state.getInterventionForce(2) + addedMow));
                }
            } else {
                // Post-intervention bells score +1 point each
                state.addPostInterventionBells(bellsThisTurn);
            }
        }

        // Royal Expeditionary Force Amphibious Landings (Story 7.2 / INVASION)
        if (state.isRevolution() && static_cast<int>(nation) == humanNation &&
            !state.isRevolutionVictory() && !state.isRevolutionDefeat()) {
            int refPoolTotal = 0;
            for (int t = 0; t < 4; ++t) {
                refPoolTotal += state.getExpeditionaryForce(t);
            }
            int refUnitsOnMap = 0;
            for (const auto& u : state.getUnits()) {
                if (u.type != 0xFF) {
                    if (u.type == static_cast<uint8_t>(Colonize::UnitType::ToryRegular) ||
                        u.type == static_cast<uint8_t>(Colonize::UnitType::ToryCavalry) ||
                        ((u.type == static_cast<uint8_t>(Colonize::UnitType::Artillery) ||
                          u.type == static_cast<uint8_t>(Colonize::UnitType::ManOWar)) && u.royalFlags != 0)) {
                        refUnitsOnMap++;
                    }
                }
            }

            if (refPoolTotal > 0 && (refUnitsOnMap == 0 || (state.getTurn() % 3 == 0))) {
                // Find a coastal rebel colony to target (fall back to any rebel colony if none coastal)
                int targetColonyIdx = -1;
                int maxPortPop = -1;
                int bestAnyIdx = -1;
                int maxAnyPop = -1;
                for (size_t c = 0; c < state.getColonies().size(); ++c) {
                    const auto& col = state.getColonies()[c];
                    if (col.nation == humanNation) {
                        if (col.population > maxAnyPop) {
                            maxAnyPop = col.population;
                            bestAnyIdx = static_cast<int>(c);
                        }
                        if (Colony::isCoastal(col, state) && col.population > maxPortPop) {
                            maxPortPop = col.population;
                            targetColonyIdx = static_cast<int>(c);
                        }
                    }
                }
                if (targetColonyIdx < 0) {
                    targetColonyIdx = bestAnyIdx;
                }

                if (targetColonyIdx >= 0) {
                    const auto& targetCol = state.getColonies()[targetColonyIdx];
                    static const int dx[] = { 0, 1, 1, 1, 0, -1, -1, -1 };
                    static const int dy[] = { -1, -1, 0, 1, 1, 1, 0, -1 };
                    int waterX = -1, waterY = -1;
                    int landX = -1, landY = -1;

                    for (int dir = 0; dir < 8; ++dir) {
                        int nx = targetCol.x + dx[dir];
                        int ny = targetCol.y + dy[dir];
                        if (nx < 0 || ny < 0 || nx >= state.getMapWidth() || ny >= state.getMapHeight()) continue;
                        if (MovementSystem::isWaterTile(state, nx, ny)) {
                            if (waterX < 0) { waterX = nx; waterY = ny; }
                        } else {
                            if (landX < 0) { landX = nx; landY = ny; }
                        }
                    }

                    if (waterX < 0) {
                        for (int y = 0; y < state.getMapHeight() && waterX < 0; ++y) {
                            for (int x = 0; x < state.getMapWidth(); ++x) {
                                if (MovementSystem::isWaterTile(state, x, y)) {
                                    waterX = x; waterY = y;
                                    break;
                                }
                            }
                        }
                        if (waterX < 0) { waterX = targetCol.x; waterY = targetCol.y; }
                    }
                    if (landX < 0) { landX = targetCol.x; landY = targetCol.y; }

                    int landRegulars = std::min(4, static_cast<int>(state.getExpeditionaryForce(0)));
                    int landCavalry = std::min(2, static_cast<int>(state.getExpeditionaryForce(1)));
                    int landMoW = std::min(1, static_cast<int>(state.getExpeditionaryForce(2)));
                    int landArtillery = std::min(1, static_cast<int>(state.getExpeditionaryForce(3)));

                    if (refPoolTotal <= 6) {
                        landRegulars = state.getExpeditionaryForce(0);
                        landCavalry = state.getExpeditionaryForce(1);
                        landMoW = state.getExpeditionaryForce(2);
                        landArtillery = state.getExpeditionaryForce(3);
                    }

                    int landedMoW = 0;
                    int landedRegulars = 0;
                    int landedCavalry = 0;
                    int landedArtillery = 0;

                    for (int m = 0; m < landMoW; ++m) {
                        Colonize::UnitData mow{};
                        mow.type = static_cast<uint8_t>(Colonize::UnitType::ManOWar);
                        mow.owner = humanNation;
                        mow.royalFlags = 0xF;
                        mow.x = static_cast<uint16_t>(waterX);
                        mow.y = static_cast<uint16_t>(waterY);
                        if (state.addUnit(mow) >= 0) {
                            ++landedMoW;
                        }
                    }

                    for (int r = 0; r < landRegulars; ++r) {
                        Colonize::UnitData reg{};
                        reg.type = static_cast<uint8_t>(Colonize::UnitType::ToryRegular);
                        reg.profession = static_cast<uint8_t>(Colonize::Profession::VeteranSoldier);
                        reg.owner = humanNation;
                        reg.royalFlags = 0xF;
                        reg.x = static_cast<uint16_t>(landX);
                        reg.y = static_cast<uint16_t>(landY);
                        if (state.addUnit(reg) >= 0) {
                            ++landedRegulars;
                        }
                    }
                    for (int c = 0; c < landCavalry; ++c) {
                        Colonize::UnitData cav{};
                        cav.type = static_cast<uint8_t>(Colonize::UnitType::ToryCavalry);
                        cav.profession = static_cast<uint8_t>(Colonize::Profession::VeteranDragoon);
                        cav.owner = humanNation;
                        cav.royalFlags = 0xF;
                        cav.x = static_cast<uint16_t>(landX);
                        cav.y = static_cast<uint16_t>(landY);
                        if (state.addUnit(cav) >= 0) {
                            ++landedCavalry;
                        }
                    }
                    for (int a = 0; a < landArtillery; ++a) {
                        Colonize::UnitData art{};
                        art.type = static_cast<uint8_t>(Colonize::UnitType::Artillery);
                        art.owner = humanNation;
                        art.royalFlags = 0xF;
                        art.x = static_cast<uint16_t>(landX);
                        art.y = static_cast<uint16_t>(landY);
                        if (state.addUnit(art) >= 0) {
                            ++landedArtillery;
                        }
                    }

                    state.setExpeditionaryForce(0, static_cast<uint16_t>(state.getExpeditionaryForce(0) - landedRegulars));
                    state.setExpeditionaryForce(1, static_cast<uint16_t>(state.getExpeditionaryForce(1) - landedCavalry));
                    state.setExpeditionaryForce(2, static_cast<uint16_t>(state.getExpeditionaryForce(2) - landedMoW));
                    state.setExpeditionaryForce(3, static_cast<uint16_t>(state.getExpeditionaryForce(3) - landedArtillery));

                    if (landedRegulars + landedCavalry + landedMoW + landedArtillery > 0) {
                        TurnAlert alertInvasion;
                        alertInvasion.kind = TurnAlertKind::RevolutionInvasionWave;
                        alertInvasion.dialogName = "INVASION";
                        alertInvasion.placeholderString0 = targetCol.name;
                        alertInvasion.tileX = landX;
                        alertInvasion.tileY = landY;
                        result.alerts.push_back(alertInvasion);
                    }
                }
            }
        }

        // Tory Uprising in colonies with low SoL (Story 7.3 / TORYUPRISING)
        if (state.isRevolution() && static_cast<int>(nation) == humanNation &&
            !state.isRevolutionVictory() && !state.isRevolutionDefeat()) {
            for (auto& col : state.getColonies()) {
                if (col.nation == humanNation && col.population >= 3) {
                    const int solPct = Colony::getSonsOfLibertyPercent(col, state);
                    if (solPct <= 70 && (state.getTurn() % 5 == 1)) {
                        int toryUnits = std::max(1, (col.population * (100 - solPct)) / 100);
                        toryUnits = std::min(toryUnits, 3);

                        static const int dx[] = { 0, 1, 1, 1, 0, -1, -1, -1 };
                        static const int dy[] = { -1, -1, 0, 1, 1, 1, 0, -1 };
                        int landX = col.x, landY = col.y;
                        for (int dir = 0; dir < 8; ++dir) {
                            int nx = col.x + dx[dir];
                            int ny = col.y + dy[dir];
                            if (nx >= 0 && ny >= 0 && nx < state.getMapWidth() && ny < state.getMapHeight()) {
                                if (!MovementSystem::isWaterTile(state, nx, ny)) {
                                    landX = nx;
                                    landY = ny;
                                    break;
                                }
                            }
                        }

                        for (int u = 0; u < toryUnits; ++u) {
                            Colonize::UnitData militia{};
                            militia.type = (u == 0 && toryUnits >= 2) ?
                                static_cast<uint8_t>(Colonize::UnitType::ToryCavalry) :
                                static_cast<uint8_t>(Colonize::UnitType::ToryRegular);
                            militia.owner = humanNation;
                            militia.royalFlags = 0xF;
                            militia.x = static_cast<uint16_t>(landX);
                            militia.y = static_cast<uint16_t>(landY);
                            state.addUnit(militia);
                        }

                        TurnAlert alertTory;
                        alertTory.kind = TurnAlertKind::RevolutionToryUprising;
                        alertTory.dialogName = "TORYUPRISING";
                        alertTory.placeholderString0 = col.name;
                        alertTory.tileX = landX;
                        alertTory.tileY = landY;
                        result.alerts.push_back(alertTory);
                        break;
                    }
                }
            }
        }

        // Story 7.6 & 12.4: Revolution Victory & Defeat conditions
        if (state.isRevolution() && static_cast<int>(nation) == humanNation &&
            !state.isRevolutionVictory() && !state.isRevolutionDefeat()) {
            int totalHumanColonies = 0;
            int humanControlledColonies = 0;
            int humanControlledPorts = 0;
            int enemyControlledColonies = 0;
            int humanPop = 0;
            int enemyPop = 0;

            for (const auto& col : state.getColonies()) {
                const bool refOccupied = UnitActionSystem::isRefOccupiedColony(state, col);
                if (col.nation == humanNation && !refOccupied) {
                    totalHumanColonies++;
                    humanControlledColonies++;
                    humanPop += col.population;
                    if ((col.statusFlags & Colony::kColonyFlagCoastalPort) != 0 ||
                        UnitActionSystem::isCoastalTile(state, col.x, col.y) ||
                        col.buildings.docks >= 1 || col.buildings.customHouse >= 1) {
                        humanControlledPorts++;
                    }
                } else if (refOccupied) {
                    totalHumanColonies++;
                    enemyControlledColonies++;
                    enemyPop += col.population;
                }
            }

            int totalPop = humanPop + enemyPop;
            const auto* cInfo = gameData.getCountryByIndex(humanNation);
            const std::string homeCountryName = cInfo ? cInfo->name : "";

            // Defeat Condition 1: Lost all colonies
            if (humanControlledColonies == 0 && totalHumanColonies > 0) {
                state.setRevolutionDefeat(true);
                TurnAlert alert;
                alert.kind = TurnAlertKind::RevolutionDefeatColonies;
                alert.dialogName = "LOSING2";
                alert.placeholderString0 = state.getPlayer(humanNation).country;
                alert.placeholderString1 = state.getPlayer(humanNation).name;
                alert.placeholderString2 = homeCountryName;
                result.alerts.push_back(alert);
                result.isGameOver = true;
            }
            // Defeat Condition 2: Lost all ports
            else if (humanControlledPorts == 0 && totalHumanColonies > 0 && enemyControlledColonies > 0) {
                state.setRevolutionDefeat(true);
                TurnAlert alert;
                alert.kind = TurnAlertKind::RevolutionDefeatPorts;
                alert.dialogName = "LOSING1";
                alert.placeholderString0 = state.getPlayer(humanNation).country;
                alert.placeholderString1 = state.getPlayer(humanNation).name;
                alert.placeholderString2 = homeCountryName;
                result.alerts.push_back(alert);
                result.isGameOver = true;
            }
            // Defeat Condition 3: Enemy controls >= 90% of population
            else if (totalPop > 0 && (enemyPop * 100 / totalPop) >= 90) {
                state.setRevolutionDefeat(true);
                TurnAlert alert;
                alert.kind = TurnAlertKind::RevolutionDefeatPopulation;
                alert.dialogName = "LOSING3";
                alert.placeholderString0 = state.getPlayer(humanNation).country;
                alert.placeholderString1 = state.getPlayer(humanNation).name;
                alert.placeholderString2 = homeCountryName;
                result.alerts.push_back(alert);
                result.isGameOver = true;
            }
            // Warnings before defeat
            else {
                if (humanControlledPorts == 1 && totalHumanColonies > 1 && enemyControlledColonies > 0) {
                    TurnAlert alert;
                    alert.kind = TurnAlertKind::RevolutionWarningPorts;
                    alert.dialogName = "WARN1";
                    alert.placeholderString0 = state.getPlayer(humanNation).country;
                    alert.placeholderNumber0 = 1;
                    result.alerts.push_back(alert);
                }
                if (humanControlledColonies == 1 && totalHumanColonies > 1) {
                    TurnAlert alert;
                    alert.kind = TurnAlertKind::RevolutionWarningColonies;
                    alert.dialogName = "WARN2";
                    alert.placeholderString0 = state.getPlayer(humanNation).country;
                    alert.placeholderNumber1 = 1;
                    result.alerts.push_back(alert);
                }
                if (totalPop > 0 && (enemyPop * 100 / totalPop) >= 75) {
                    TurnAlert alert;
                    alert.kind = TurnAlertKind::RevolutionWarningPopulation;
                    alert.dialogName = "WARN3";
                    alert.placeholderString0 = state.getPlayer(humanNation).country;
                    alert.placeholderNumber2 = (enemyPop * 100 / totalPop);
                    result.alerts.push_back(alert);
                }

                // Victory Condition: Control all colonies AND all REF ground units eliminated
                int remainingRefUnits = 0;
                for (const auto& u : state.getUnits()) {
                    if (u.type != 0xFF) {
                        if (u.type == static_cast<uint8_t>(Colonize::UnitType::ToryRegular) ||
                            u.type == static_cast<uint8_t>(Colonize::UnitType::ToryCavalry) ||
                            (u.type == static_cast<uint8_t>(Colonize::UnitType::Artillery) && u.royalFlags != 0)) {
                            remainingRefUnits++;
                        }
                    }
                }
                for (int t = 0; t < 4; ++t) {
                    if (t == 2) continue; // Man-O'-War naval units do not block ground victory
                    remainingRefUnits += state.getExpeditionaryForce(t);
                }

                if (enemyControlledColonies == 0 && remainingRefUnits == 0 && humanControlledColonies > 0) {
                    state.setRevolutionVictory(true);
                    TurnAlert alert;
                    alert.kind = TurnAlertKind::RevolutionVictory;
                    alert.dialogName = "WINNING";
                    alert.placeholderString0 = state.getPlayer(humanNation).name;
                    alert.placeholderString1 = state.getPlayer(humanNation).country;
                    result.alerts.push_back(alert);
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
    }

    // 4. Calendar Progression
    const uint16_t prevYear = state.getYear();
    advanceCalendar(state);

    const std::string viceroyTitle =
        gameData.getDifficultyLevel(4) ? gameData.getDifficultyLevel(4)->name : "";

    if (humanNation >= 0 && !state.isRevolutionVictory() && !state.isRevolutionDefeat() &&
        !state.isRetirementScored()) {
        if (prevYear < 1600 && state.getYear() >= 1600) {
            TurnAlert tcAlert;
            tcAlert.kind = TurnAlertKind::TimeScaleChange;
            tcAlert.dialogName = "TIMECHANGE";
            result.alerts.push_back(tcAlert);
        }
        if (!state.isRevolution() && prevYear < 1790 && state.getYear() >= 1790) {
            TurnAlert soonAlert;
            soonAlert.kind = TurnAlertKind::RetiringSoon;
            soonAlert.dialogName = "SOONRETIRING0";
            soonAlert.placeholderString0 = viceroyTitle;
            soonAlert.placeholderString1 = state.getPlayer(humanNation).name;
            result.alerts.push_back(soonAlert);
        }
        if (state.isRevolution() && prevYear < 1840 && state.getYear() >= 1840) {
            TurnAlert soonAlert;
            soonAlert.kind = TurnAlertKind::RetiringSoon;
            soonAlert.dialogName = "SOONRETIRING1";
            soonAlert.placeholderString1 = state.getPlayer(humanNation).name;
            result.alerts.push_back(soonAlert);
        }
    }

    // 4.5. Royal Tax Hike Demand & Periodic Crown Events (DOS 0x35F73 & 0x348CA)
    if (humanNation >= 0 && !state.isRevolution() &&
        !state.isRevolutionVictory() && !state.isRevolutionDefeat()) {
        const auto nat = static_cast<Colonize::Nation>(humanNation);
        const uint8_t curTax = state.getTaxRate(nat);
        auto getGameLine = [&gameData](const std::string& key, int idx) -> std::string {
            const auto* entry = gameData.getGameEntry(key);
            if (!entry || entry->lines.empty()) return "";
            std::vector<std::string> vals;
            for (const auto& l : entry->lines) {
                std::string t = l.getPlainText();
                if (!t.empty()) vals.push_back(std::move(t));
            }
            if (vals.empty()) return "";
            return vals[std::clamp(idx, 0, static_cast<int>(vals.size()) - 1)];
        };

        const int taxInterval = calculateRoyalTaxInterval(state.getYear(), state.getDifficulty(), true);
        if (state.getTurn() >= 30 && curTax <= 85 && (state.getTurn() % taxInterval == 0)) {
            int humanColonyCount = 0;
            for (const auto& col : state.getColonies()) {
                if (col.nation == static_cast<uint8_t>(humanNation)) {
                    humanColonyCount++;
                }
            }
            const int rebelPct = state.calculateRebelSentiment(nat);
            const int roll = 1 + (std::rand() % 1000);
            const int pressure = calculateRoyalTaxPressure(
                roll, state.getGold(nat), rebelPct, static_cast<int>(curTax),
                humanColonyCount, state.getTurn());

            if (pressure < 100) {
                int delta = std::min<int>(curTax, 2 + (std::rand() % 4));
                if (delta > 0) {
                    const int newTax = static_cast<int>(curTax) - delta;
                    const auto* countriesEntry = gameData.getGameEntry("COUNTRIES");
                    const int nC = countriesEntry ? static_cast<int>(countriesEntry->lines.size()) : 0;
                    const int prevWar = static_cast<int>(state.getHeader().kingWarOrIndepYearMod100);
                    const int countryIdx = (nC > 0) ? ((prevWar >= 1) ? ((prevWar - 1) % nC) : (std::rand() % nC)) : 0;
                    TurnAlert royalAlert;
                    royalAlert.kind = TurnAlertKind::RoyalEvent;
                    royalAlert.dialogName = "KINGVICTORY";
                    royalAlert.placeholderString0 = viceroyTitle;
                    royalAlert.placeholderString1 = state.getPlayer(humanNation).name;
                    royalAlert.placeholderString2 = (nC > 0) ? getGameLine("COUNTRIES", countryIdx) : "";
                    royalAlert.placeholderNumber0 = static_cast<uint32_t>(delta);
                    royalAlert.placeholderNumber1 = static_cast<uint32_t>(newTax);
                    result.alerts.push_back(royalAlert);
                }
            } else if (curTax < 85) {
                // Find candidate cargo for Boston Tea Party boycott (exclude Food = 0)
                int chosenCargo = -1;
                int32_t maxTons = 0;
                const auto& trade = state.getTradeData(nat);
                for (int c = 1; c < 16; ++c) {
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
                    if (chosenCargo < 0) {
                        for (int c = 1; c < 16; ++c) {
                            if (!state.isCargoBoycotted(nat, static_cast<Colonize::CargoType>(c))) {
                                chosenCargo = c;
                                break;
                            }
                        }
                    }
                }

                if (chosenCargo >= 0) {
                    std::string cargoName = "";
                    if (chosenCargo < static_cast<int>(gameData.getCargos().size())) {
                        cargoName = gameData.getCargos()[chosenCargo].name;
                    }

                    int targetColony = -1;
                    std::string colonyName = "";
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

                    std::string homePort = "";
                    const auto* country = gameData.getCountryByIndex(humanNation);
                    if (country) {
                        homePort = country->homePort;
                    }

                    int deltaTax = 0;
                    std::string taxDlgName = "KINGNAVACT";
                    std::string subjectStr;
                    auto& hdr = state.getHeader();
                    if (pressure < 650 && hdr.kingWifeOrIndepCentury < 30) {
                        deltaTax = 1;
                        hdr.kingWifeOrIndepCentury = static_cast<uint8_t>(hdr.kingWifeOrIndepCentury + 1);
                        subjectStr = getGameLine("ORDINAL", static_cast<int>(hdr.kingWifeOrIndepCentury - 1));
                        taxDlgName = subjectStr.empty() ? "KINGTAX" : "KINGWIFE";
                    } else if (pressure < 950) {
                        deltaTax = 2;
                        const auto* countriesEntry = gameData.getGameEntry("COUNTRIES");
                        const int nCountries = countriesEntry ? static_cast<int>(countriesEntry->lines.size()) : 0;
                        uint8_t picked = static_cast<uint8_t>(1 + (std::rand() % 8));
                        for (int tries = 0; tries < 8 && picked == hdr.kingWarOrIndepYearMod100; ++tries) {
                            picked = static_cast<uint8_t>(1 + (std::rand() % 8));
                        }
                        hdr.kingWarOrIndepYearMod100 = picked;
                        if (nCountries > 0) {
                            subjectStr = getGameLine("COUNTRIES", (picked - 1) % nCountries);
                        }
                        taxDlgName = subjectStr.empty() ? "KINGTAX" : "KINGWAR";
                    } else if (pressure < 1100) {
                        deltaTax = 3 + (std::rand() % 2);
                        taxDlgName = "KINGNAVACT";
                    } else {
                        deltaTax = 5 + (std::rand() % 4);
                        if (targetColony >= 0 && !colonyName.empty()) {
                            taxDlgName = "KINGSTAMPACT";
                            subjectStr = colonyName;
                        } else {
                            taxDlgName = "KINGTAX";
                        }
                    }

                    const int newTax = std::min(85, static_cast<int>(curTax) + deltaTax);
                    deltaTax = newTax - static_cast<int>(curTax);
                    if (deltaTax > 0) {
                        TurnAlert taxAlert;
                        taxAlert.kind = TurnAlertKind::TaxHikeDemand;
                        taxAlert.dialogName = taxDlgName;
                        taxAlert.placeholderNumber0 = static_cast<uint32_t>(deltaTax);
                        taxAlert.placeholderNumber1 = static_cast<uint32_t>(newTax);
                        taxAlert.placeholderString0 = cargoName;
                        taxAlert.placeholderString1 = colonyName;
                        taxAlert.placeholderString2 = homePort;
                        taxAlert.placeholderString3 = cargoName;
                        taxAlert.extraString0 = viceroyTitle;
                        taxAlert.extraString1 = state.getPlayer(humanNation).name;
                        taxAlert.extraString2 = subjectStr;
                        taxAlert.colonyIndex = targetColony;
                        taxAlert.targetUnitIndex = chosenCargo;
                        result.alerts.push_back(taxAlert);
                    }
                }
            }
        }

        // Exact DOS @KINGFRIGATE trigger (0x2F176..0x2F239):
        // Every 8 turns when pre-revolution player has colonies, 0 warships, and enemy Privateers/>3 warships roam
        bool hasHumanColony = false;
        for (const auto& col : state.getColonies()) {
            if (col.nation == static_cast<uint8_t>(humanNation)) {
                hasHumanColony = true;
                break;
            }
        }
        if (state.getTurn() > 0 && (state.getTurn() % 8 == 0) &&
            hasHumanColony && state.canCreateUnit()) {
            bool hasHumanWarship = false;
            bool hasEnemyPrivateer = false;
            int enemyWarships = 0;
            for (const auto& u : state.getUnits()) {
                if (u.type == 0xFF) {
                    continue;
                }
                const auto uType = static_cast<Colonize::UnitType>(u.type);
                const bool isHumanUnit = (u.owner == static_cast<uint8_t>(humanNation)) &&
                                         !UnitActionSystem::isREFUnit(state, u);
                if (isHumanUnit) {
                    if (uType == Colonize::UnitType::Frigate ||
                        uType == Colonize::UnitType::Privateer ||
                        uType == Colonize::UnitType::Galleon) {
                        hasHumanWarship = true;
                        break;
                    }
                } else {
                    if (uType == Colonize::UnitType::Privateer) {
                        hasEnemyPrivateer = true;
                    }
                    if (uType == Colonize::UnitType::Privateer ||
                        uType == Colonize::UnitType::Frigate ||
                        uType == Colonize::UnitType::ManOWar) {
                        enemyWarships++;
                    }
                }
            }
            if (!hasHumanWarship && (hasEnemyPrivateer || enemyWarships > 3)) {
                const auto* country = gameData.getCountryByIndex(humanNation);
                TurnAlert royalAlert;
                royalAlert.kind = TurnAlertKind::RoyalEvent;
                royalAlert.dialogName = "KINGFRIGATE";
                royalAlert.placeholderString0 = viceroyTitle;
                royalAlert.placeholderString1 = state.getPlayer(humanNation).name;
                royalAlert.placeholderString2 = country ? country->nationality : "";
                result.alerts.push_back(royalAlert);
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
    std::vector<uint8_t> lostFaithOwners;
    NativeSystem::processMissionConvertsTurn(state, gameData, newConverts, lostFaithConverts, &lostFaithOwners);

    // Rebase alert targetUnitIndex values after removal of lost-faith converts
    if (!lostFaithConverts.empty()) {
        std::vector<int> sortedRemovals = lostFaithConverts;
        std::sort(sortedRemovals.rbegin(), sortedRemovals.rend());
        sortedRemovals.erase(
            std::unique(sortedRemovals.begin(), sortedRemovals.end()),
            sortedRemovals.end()
        );
        for (int removedIdx : sortedRemovals) {
            for (auto& alert : result.alerts) {
                if (!isUnitIndexAlert(alert.kind)) {
                    continue;
                }
                if (alert.targetUnitIndex == removedIdx) {
                    alert.targetUnitIndex = -1;
                } else if (alert.targetUnitIndex > removedIdx) {
                    --alert.targetUnitIndex;
                }
            }
        }
    }

    if (humanNation >= 0) {
        bool humanLostConvert = false;
        for (uint8_t owner : lostFaithOwners) {
            if (owner == static_cast<uint8_t>(humanNation)) {
                humanLostConvert = true;
                break;
            }
        }
        if (humanLostConvert) {
            TurnAlert alert;
            alert.kind = TurnAlertKind::ConvertsLostFaith;
            alert.dialogName = "DEADCONVERTS";
            result.alerts.push_back(alert);
        }
    }

    // 4.8. Pre-Revolution Total Elimination (@LOSENOCOLONIES, DOS 0x2F2CF)
    bool eliminatedBeforeRevolution = false;
    if (humanNation >= 0 && !state.isRevolution() &&
        !state.isRevolutionVictory() && !state.isRevolutionDefeat() &&
        state.getYear() >= 1600) {
        bool hasAnyColony = false;
        for (const auto& col : state.getColonies()) {
            if (col.nation == static_cast<uint8_t>(humanNation)) {
                hasAnyColony = true;
                break;
            }
        }
        if (!hasAnyColony) {
            eliminatedBeforeRevolution = true;
            state.setRevolutionDefeat(true);
            TurnAlert loseAlert;
            loseAlert.kind = TurnAlertKind::LoseNoColonies;
            loseAlert.dialogName = "LOSENOCOLONIES";
            loseAlert.placeholderString0 = viceroyTitle;
            loseAlert.placeholderString1 = state.getPlayer(humanNation).name;
            result.alerts.push_back(loseAlert);
        }
    }

    result.turn = state.getTurn();
    result.year = state.getYear();
    result.isAutumn = state.isAutumn();
    result.isGameOver = (isGameOver(state) && !state.isRetirementScored()) || state.isRevolutionDefeat();

    if (aiManager != nullptr && !deferAITurn) {
        auto preAiAlertUnits = captureAlertUnitKeys(state, result.alerts);
        auto preAiAlertColonies = captureAlertColonyKeys(state, result.alerts);

        AI::CollectingAIEventSink collector;
        auto aiReport = aiManager->executeAITurn(state, gameData, &collector);

        relocateAlertUnitKeys(state, result.alerts, preAiAlertUnits);
        relocateAlertColonyKeys(state, result.alerts, preAiAlertColonies);
        for (const auto wc : aiReport.woodcutEvents) {
            result.woodcutEvents.push_back(wc);
        }
        for (const auto& prompt : aiReport.prompts) {
            TurnAlert aiAlert;
            aiAlert.kind = TurnAlertKind::AIEvent;
            aiAlert.dialogName = prompt.dialogName;
            aiAlert.colonyIndex = prompt.colonyIndex;
            aiAlert.targetUnitIndex = prompt.unitIndex;
            if (prompt.colonyIndex >= 0) {
                if (const auto* col = state.getColony(prompt.colonyIndex)) {
                    aiAlert.tileX = col->x;
                    aiAlert.tileY = col->y;
                }
            } else if (prompt.unitIndex >= 0) {
                if (const auto* u = state.getUnit(prompt.unitIndex)) {
                    if (!u->isInEuropeOrTransit()) {
                        aiAlert.tileX = u->x;
                        aiAlert.tileY = u->y;
                    }
                }
            } else if (prompt.villageIndex >= 0 &&
                       prompt.villageIndex < static_cast<int>(state.getTribes().size())) {
                const auto& tr = state.getTribes()[prompt.villageIndex];
                aiAlert.tileX = tr.x;
                aiAlert.tileY = tr.y;
            }
            aiAlert.aiPrompt = prompt;
            result.alerts.push_back(std::move(aiAlert));
        }
    }

    if (isGameOver(state) && !state.isRevolutionDefeat() && !state.isRevolutionVictory() &&
        !state.isRetirementScored() && !eliminatedBeforeRevolution && humanNation >= 0) {
        state.setRetirementScored(true);
        const auto* cInfo = gameData.getCountryByIndex(humanNation);
        TurnAlert alert;
        alert.kind = TurnAlertKind::MandatoryRetirement;
        alert.dialogName = state.isRevolution() ? "RETIRING2" : "RETIRING";
        alert.placeholderString0 = viceroyTitle;
        alert.placeholderString1 = state.getPlayer(humanNation).name;
        alert.placeholderString2 = cInfo ? cInfo->homePort : "";
        result.alerts.push_back(alert);
    }

    state.markDosStatsDirty(true);
    state.refreshDosSummaryTables(&gameData);

    return result;
}

NativeContactResult TurnSystem::checkMapExploreMilestonesWithContacts(
    GameState& state,
    int revealedTileX,
    int revealedTileY,
    bool isNavalUnit,
    int actingNation
) {
    NativeContactResult result;
    const int humanNation = state.getHumanPlayerIndex();
    if (humanNation < 0 ||
        state.getPlayerControl(humanNation) != Colonize::PlayerControl::Human) {
        return result;
    }
    if (actingNation >= 0 && actingNation != humanNation) {
        return result;
    }

    // 1. Pacific Ocean milestone (authentic DOS CODE_17:13e0:0238:
    // triggers once for the human player when revealing/adjacent to a Pacific water tile)
    if (!state.getHeader().events.discoveryOfThePacificOcean) {
        bool discoveredPacific = false;
        for (int dy = -1; dy <= 1 && !discoveredPacific; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (isPacificOceanTile(state, revealedTileX + dx, revealedTileY + dy)) {
                    discoveredPacific = true;
                    break;
                }
            }
        }
        if (discoveredPacific) {
            state.getHeader().events.discoveryOfThePacificOcean = 1;
            result.woodcut = WoodcutEvent::PacificOcean;
            return result;
        }
    }

    const bool isGroundExploration =
        !isNavalUnit && !MovementSystem::isWaterTile(state, revealedTileX, revealedTileY);

    auto addUniqueTribe = [&](int tribeIdx) {
        if (tribeIdx < 0) return;
        if (std::find(result.newlyMetTribes.begin(), result.newlyMetTribes.end(), tribeIdx) ==
            result.newlyMetTribes.end()) {
            result.newlyMetTribes.push_back(tribeIdx);
        }
    };

    if (isGroundExploration) {
        // 2. Native first contact & Empire milestones (ground units on land only)
        for (const auto& tr : state.getTribes()) {
            if (!MovementSystem::isWaterTile(state, tr.x, tr.y) &&
                std::abs(tr.x - revealedTileX) <= 1 && std::abs(tr.y - revealedTileY) <= 1) {
                auto rec = recordNativeFirstContact(state, humanNation, tr.nation);
                if (rec.woodcut.has_value() && !result.woodcut.has_value()) {
                    result.woodcut = rec.woodcut;
                }
                addUniqueTribe(rec.newlyMetTribe);
            }
        }
        for (const auto& u : state.getUnits()) {
            if (u.type != 0xFF && !u.isInEuropeOrTransit() &&
                NativeSystem::isIndianOwner(u.owner) &&
                !MovementSystem::isWaterTile(state, u.x, u.y) &&
                std::abs(u.x - revealedTileX) <= 1 && std::abs(u.y - revealedTileY) <= 1) {
                auto rec = recordNativeFirstContact(state, humanNation, u.owner);
                if (rec.woodcut.has_value() && !result.woodcut.has_value()) {
                    result.woodcut = rec.woodcut;
                }
                addUniqueTribe(rec.newlyMetTribe);
            }
        }
        if (result.woodcut.has_value()) {
            return result;
        }
    }

    // 3. Meeting Fellow Europeans milestone
    if (!state.getHeader().events.meetingFellowEuropeans) {
        const auto& units = state.getUnits();
        for (const auto& u : units) {
            if (u.type != 0xFF && u.owner < 4 && u.owner != static_cast<uint8_t>(humanNation)) {
                if (std::abs(u.x - revealedTileX) <= 1 && std::abs(u.y - revealedTileY) <= 1) {
                    state.getHeader().events.meetingFellowEuropeans = 1;
                    result.woodcut = WoodcutEvent::MeetingFellowEuropeans;
                    return result;
                }
            }
        }
    }

    return result;
}

std::optional<WoodcutEvent> TurnSystem::checkMapExploreMilestones(
    GameState& state,
    int revealedTileX,
    int revealedTileY,
    bool isNavalUnit,
    int actingNation
) {
    return checkMapExploreMilestonesWithContacts(
        state, revealedTileX, revealedTileY, isNavalUnit, actingNation).woodcut;
}

NativeContactResult TurnSystem::checkNativeContactFromBraveMoveDetailed(
    GameState& state,
    const Colonize::GameData& gameData,
    int braveX,
    int braveY,
    uint8_t braveOwner
) {
    NativeContactResult result;
    const int humanNation = state.getHumanPlayerIndex();
    if (humanNation < 0 ||
        !NativeSystem::isIndianOwner(braveOwner) ||
        MovementSystem::isWaterTile(state, braveX, braveY)) {
        return result;
    }

    bool adjacentToHumanOnLand = false;
    for (const auto& u : state.getUnits()) {
        if (u.type == 0xFF || u.isInEuropeOrTransit()) {
            continue;
        }
        if (u.owner != static_cast<uint8_t>(humanNation)) {
            continue;
        }
        if (MovementSystem::isNavalUnit(gameData, u.type) ||
            MovementSystem::isWaterTile(state, u.x, u.y)) {
            continue;
        }
        if (std::abs(u.x - braveX) <= 1 && std::abs(u.y - braveY) <= 1) {
            adjacentToHumanOnLand = true;
            break;
        }
    }

    if (!adjacentToHumanOnLand) {
        for (const auto& col : state.getColonies()) {
            if (col.nation == static_cast<uint8_t>(humanNation) &&
                !MovementSystem::isWaterTile(state, col.x, col.y) &&
                std::abs(col.x - braveX) <= 1 && std::abs(col.y - braveY) <= 1) {
                adjacentToHumanOnLand = true;
                break;
            }
        }
    }

    if (!adjacentToHumanOnLand) {
        return result;
    }

    auto rec = recordNativeFirstContact(state, humanNation, braveOwner);
    result.woodcut = rec.woodcut;
    if (rec.newlyMetTribe >= 0) {
        result.newlyMetTribes.push_back(rec.newlyMetTribe);
    }
    return result;
}

std::optional<WoodcutEvent> TurnSystem::checkNativeContactFromBraveMove(
    GameState& state,
    const Colonize::GameData& gameData,
    int braveX,
    int braveY,
    uint8_t braveOwner
) {
    return checkNativeContactFromBraveMoveDetailed(
        state, gameData, braveX, braveY, braveOwner).woodcut;
}

bool TurnSystem::isPacificOceanTile(const GameState& state, int x, int y) {
    const int w = state.getMapWidth();
    const int h = state.getMapHeight();
    if (x < 0 || x >= w || y < 0 || y >= h) {
        return false;
    }
    if (!MovementSystem::isWaterTile(state, x, y)) {
        return false;
    }

    // Primary authentic MS-DOS check (VICEROY.EXE CODE_17:13e0:025f):
    // Pacific Ocean water tiles carry Layer 1 bit 0x20 (set in AMER2.MP,
    // COLONY*.SAV, and MapPostProcessor::markPacificOcean).
    if ((state.getTile(1, x, y).full & 0x20) != 0) {
        return true;
    }

    // If the map carries explicit Layer 1 0x20 Pacific markers on any water tile,
    // trust those markers exclusively so Atlantic/Gulf tiles never false-trigger.
    // Check western edge columns (x = 0, 1) first for O(H) early exit on real/generated maps.
    bool mapHasPacificMarkers = false;
    const int fastCols = std::min(w, 2);
    for (int tx = 0; tx < fastCols && !mapHasPacificMarkers; ++tx) {
        for (int ty = 0; ty < h; ++ty) {
            if ((state.getTile(1, tx, ty).full & 0x20) != 0 &&
                MovementSystem::isWaterTile(state, tx, ty)) {
                mapHasPacificMarkers = true;
                break;
            }
        }
    }
    for (int ty = 0; ty < h && !mapHasPacificMarkers; ++ty) {
        for (int tx = fastCols; tx < w; ++tx) {
            if ((state.getTile(1, tx, ty).full & 0x20) != 0 &&
                MovementSystem::isWaterTile(state, tx, ty)) {
                mapHasPacificMarkers = true;
                break;
            }
        }
    }
    if (mapHasPacificMarkers) {
        return false;
    }

    // Fallback for synthetic maps without Layer 1 Pacific markers:
    // mirror MapPostProcessor::markPacificOcean (never classify the eastern
    // Atlantic half of an all-water row or eastern Sea Lanes as Pacific).
    if (y < 5 || y >= h - 3) {
        return false;
    }
    bool rowHasLand = false;
    for (int curX = 0; curX < w; ++curX) {
        if (!MovementSystem::isWaterTile(state, curX, y)) {
            rowHasLand = true;
            break;
        }
    }
    const int pacificMaxX = std::max(1, w - 4);
    const int rowLimit = rowHasLand ? pacificMaxX : (w / 2);
    if (x >= rowLimit) {
        return false;
    }
    if (x >= w / 2 && MovementSystem::isSeaLane(state, x, y)) {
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

bool TurnSystem::depleteSilverMine(GameState& state, int tileX, int tileY) {
    if (tileX < 0 || tileX >= state.getMapWidth() ||
        tileY < 0 || tileY >= state.getMapHeight()) {
        return false;
    }
    auto tile1 = state.getTile(1, tileX, tileY);
    if ((tile1.full & 0x04) != 0) {
        return false;
    }
    tile1.full |= 0x04;
    state.setTile(1, tileX, tileY, tile1);
    return true;
}

int TurnSystem::calculateRoyalTaxInterval(
    int year,
    Colonize::Difficulty difficulty,
    bool isHuman
) {
    int interval = 18;
    if (year > 1600) {
        interval = 15;
    }
    if (year > 1700) {
        interval -= 3;
    }
    if (year > 1750) {
        interval -= 3;
    }
    if (isHuman) {
        int diff = std::clamp(static_cast<int>(difficulty), 0, 4);
        interval -= 2 * (diff - 2);
    }
    return std::max(1, interval);
}

int TurnSystem::calculateRoyalTaxPressure(
    int roll1To1000,
    uint32_t gold,
    int rebelSentimentPct,
    int taxRate,
    int colonyCount,
    int turn
) {
    return roll1To1000 +
           static_cast<int>(gold / 100) +
           5 * (2 * rebelSentimentPct - taxRate) +
           colonyCount +
           (turn / 30);
}

int TurnSystem::calculateRoyalGrant(
    uint8_t grantCount,
    Colonize::Difficulty difficulty,
    bool isHuman,
    int& outTaxIncrease
) {
    int diff = std::clamp(static_cast<int>(difficulty), 0, 4);
    int diffPenalty = isHuman ? diff : 0;
    int units = std::max(1, 6 - (static_cast<int>(grantCount + 1) / 2) - diffPenalty);
    outTaxIncrease = static_cast<int>(grantCount) + (diff / 2) + 5;
    return units * 100;
}

TurnSystem::RoyalPetitionOutcome TurnSystem::evaluateRoyalTaxPetition(
    uint8_t curTax,
    int turn,
    Colonize::Difficulty difficulty,
    int rollChance,
    int rollAmount
) {
    int diff = std::clamp(static_cast<int>(difficulty), 0, 4);
    int baseStep = ((diff & ~1) * 2) + 4;
    int threshold = baseStep * ((turn / 400) + 1);

    if (curTax <= 1 || static_cast<int>(curTax) <= threshold + 5) {
        int maxRoll = std::max(1, diff);
        int r = (rollAmount >= 1) ? std::clamp(rollAmount, 1, maxRoll)
                                : (1 + (std::rand() % maxRoll));
        return {"KINGRAISE", r * 2};
    }

    if (static_cast<int>(curTax) > threshold) {
        int c = (rollChance >= 1) ? rollChance : (1 + (std::rand() % (diff + 1)));
        if (c == 1) {
            int maxLower = std::max(1, 5 - diff);
            int r = (rollAmount >= 1) ? std::clamp(rollAmount, 1, maxLower)
                                    : (1 + (std::rand() % maxLower));
            return {"KINGLOWER", -std::min<int>(curTax, r)};
        }
    }

    return {"KINGNOTHING", 0};
}

int TurnSystem::calculateCrossesNeeded(
    const GameState& state,
    Colonize::Nation nation,
    int* outBaseCrosses
) {
    const uint8_t nationIdx = static_cast<uint8_t>(nation);
    int popAndUnits = 0;
    for (const auto& col : state.getColonies()) {
        if (col.nation == nationIdx) {
            popAndUnits += static_cast<int>(col.population);
        }
    }

    int base = 2;
    int dockCount = 0;
    const auto& units = state.getUnits();
    for (size_t i = 0; i < units.size(); ++i) {
        const auto& u = units[i];
        if (u.type == 0xFF || u.owner != nationIdx || UnitActionSystem::isREFUnit(state, u)) {
            continue;
        }
        ++popAndUnits;
        if (u.getEuropeTransitState() == Colonize::EuropeTransitState::Docks &&
            u.type < static_cast<uint8_t>(Colonize::UnitType::WagonTrain)) {
            ++dockCount;
        }
    }

    if (outBaseCrosses) {
        if (dockCount > 0 && state.getRecruitCount(nation) > 0) {
            base = -2 * dockCount;
        }
        *outBaseCrosses = base;
    }

    int needed = std::min(4000, popAndUnits * 2 + 8);
    if (static_cast<int>(nationIdx) != state.getHumanPlayerIndex()) {
        const int diff = std::clamp(static_cast<int>(state.getHeader().difficulty), 0, 4);
        needed = (needed * (8 - diff)) >> 3;
    }
    if (nation == Colonize::Nation::English) {
        needed = (needed * 2) / 3;
    }
    return std::max(1, needed);
}

} // namespace Viceroy
