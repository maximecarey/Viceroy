#include "ClassicEuropeLogistics.h"
#include "../CombatSystem.h"
#include "../GameState.h"
#include "../MovementSystem.h"
#include "../TradeRouteSystem.h"
#include "../UnitActionSystem.h"
#include "../../models/Colony.h"
#include <algorithm>
#include <vector>

namespace Viceroy::AI {

namespace {

int countNationShips(
    const GameState& state,
    const Colonize::GameData& gameData,
    int nation,
    int& outTransports,
    int& outWarships
) {
    outTransports = 0;
    outWarships = 0;
    for (const auto& u : state.getUnits()) {
        if (static_cast<int>(u.owner) != nation) continue;
        const auto* info = gameData.getUnitByIndex(u.type);
        if (!info || !info->isNaval) continue;
        if (info->canTransport && info->cargo > 0) {
            ++outTransports;
        }
        if (info->canAttack || u.type == static_cast<uint8_t>(Colonize::UnitType::Privateer) ||
            u.type == static_cast<uint8_t>(Colonize::UnitType::Frigate) ||
            u.type == static_cast<uint8_t>(Colonize::UnitType::ManOWar)) {
            ++outWarships;
        }
    }
    return outTransports + outWarships;
}

Colonize::UnitData makeEuropeUnit(uint8_t nation, Colonize::UnitType type, uint8_t profession,
                                  uint16_t currentTurn, const Colonize::GameData& gameData) {
    Colonize::UnitData u{};
    u.type = static_cast<uint8_t>(type);
    u.owner = nation;
    u.profession = profession;
    u.order = UnitActionSystem::kOrderNone;
    u.homeSettlementIdx = -1;
    const auto* info = gameData.getUnitByIndex(u.type);
    u.moves = info ? static_cast<uint8_t>(info->movement * MovementSystem::kSubPointsPerMove) : 3;
    u.setEuropeTransitState(Colonize::EuropeTransitState::InEurope, nation);
    Colonize::UnitData::initDosDefaults(u, currentTurn);
    return u;
}

bool buyShipIfAffordable(
    GameState& state,
    const Colonize::GameData& gameData,
    int nation,
    Colonize::UnitType type,
    uint32_t cost,
    uint32_t reserveGold
) {
    auto nEnum = static_cast<Colonize::Nation>(nation);
    uint32_t gold = state.getGold(nEnum);
    if (gold < cost + reserveGold) {
        return false;
    }
    if (state.getUnits().size() >= state.getMaxUnits()) {
        return false;
    }
    state.setGold(nEnum, gold - cost);
    Colonize::UnitData ship = makeEuropeUnit(
        static_cast<uint8_t>(nation),
        type,
        static_cast<uint8_t>(Colonize::Profession::FreeColonist),
        static_cast<uint16_t>(state.getTurn()),
        gameData
    );
    state.addUnit(ship);
    return true;
}

} // namespace

void ClassicEuropeLogistics::manageEuropeAndSubsidies(
    AIContext& ctx,
    int nation,
    const IEuropeanPersonality& personality
) {
    if (nation < 0 || nation >= 4) {
        return;
    }
    applyCrownSubsidy(ctx, nation, personality);
    liquidateEuropeShipCargoes(ctx, nation);
    procureNavalVessels(ctx, nation, personality);
    recruitAndLoadDockUnits(ctx, nation, personality);
    dispatchReadyEuropeShips(ctx, nation);
}

void ClassicEuropeLogistics::applyCrownSubsidy(
    AIContext& ctx,
    int nation,
    const IEuropeanPersonality& personality
) const {
    const auto& prof = personality.getProfile();
    if (!prof.enableEconomicSubsidies) {
        return;
    }

    int deltaGold = 0;
    if (!prof.useDosDynamicSubsidy) {
        deltaGold = prof.annualSubsidyGold;
    } else if (ctx.state.getTurn() >= 20) {
        // OVL13:5c8c (0x51c37..0x51c9b): (colonies + max(0, (year - 1500) / 50))
        // doubled from 1700+, scaled by difficulty (*1.5 Governor, *2.0 Viceroy), then * 4.
        int ownColonies = 0;
        for (const auto& c : ctx.state.getColonies()) {
            if (static_cast<int>(c.nation) == nation) {
                ++ownColonies;
            }
        }
        const int year = static_cast<int>(ctx.state.getYear());
        int s = ownColonies + std::max(0, (year - 1500) / 50);
        if (year >= 1700) {
            s *= 2;
        }
        const int diff = std::clamp(static_cast<int>(ctx.state.getDifficulty()), 0, 4);
        int scaled = s * diff;
        if (diff == 3) {
            scaled += (scaled >> 1);
        } else if (diff == 4) {
            scaled <<= 1;
        }
        deltaGold = scaled * 4;
    }

    if (deltaGold <= 0) {
        return;
    }
    const auto nEnum = static_cast<Colonize::Nation>(nation);
    uint32_t current = ctx.state.getGold(nEnum);
    ctx.state.setGold(nEnum, current + static_cast<uint32_t>(deltaGold));
}

void ClassicEuropeLogistics::liquidateEuropeShipCargoes(AIContext& ctx, int nation) const {
    auto& units = ctx.state.getUnits();
    auto& nState = ctx.blackboard.nations[nation];
    for (int i = 0; i < static_cast<int>(units.size()); ++i) {
        auto& u = units[i];
        if (static_cast<int>(u.owner) != nation) continue;
        if (!MovementSystem::isNavalUnit(ctx.gameData, u.type)) continue;
        if (!u.isInEuropeOrTransit() ||
            u.getEuropeTransitState() != Colonize::EuropeTransitState::InEurope) {
            continue;
        }
        for (int slot = static_cast<int>(u.getActiveCommodityHoldCount()) - 1; slot >= 0; --slot) {
            if (u.cargoHold[slot] == 0) continue;
            const uint8_t cargoItem = u.getCargoItem(slot);
            if (cargoItem == static_cast<uint8_t>(Colonize::CargoType::Muskets)) {
                nState.europeMusketsReserve += (static_cast<int>(u.cargoHold[slot]) + 49) / 50;
                ctx.state.getNation(nation).aiEuropeMusketsReserve =
                    static_cast<uint8_t>(std::clamp(nState.europeMusketsReserve, 0, 255));
                u.removeCommodityHoldSlot(slot);
            } else if (cargoItem == static_cast<uint8_t>(Colonize::CargoType::Horses)) {
                nState.europeHorsesReserve += static_cast<int>(u.cargoHold[slot]);
                ctx.state.getNation(nation).aiEuropeHorsesReserve =
                    static_cast<uint16_t>(std::clamp(nState.europeHorsesReserve, 0, 65535));
                u.removeCommodityHoldSlot(slot);
            } else {
                TradeRouteSystem::sellCargoHoldInEurope(ctx.state, ctx.gameData, i, slot, true);
            }
        }
        MovementSystem::recalculateHoldsOccupied(ctx.state, ctx.gameData, i);
    }
}

void ClassicEuropeLogistics::procureNavalVessels(
    AIContext& ctx,
    int nation,
    const IEuropeanPersonality& personality
) const {
    int transports = 0;
    int warships = 0;
    int totalShips = countNationShips(ctx.state, ctx.gameData, nation, transports, warships);
    const uint32_t reserve = static_cast<uint32_t>(std::max(0, personality.getProfile().minReserveGold));

    if (transports < personality.getProfile().desiredMinTransports) {
        // Match EuropeScreen costs: Caravel 1000, Merchantman 2000, Galleon 3000
        if (!buyShipIfAffordable(ctx.state, ctx.gameData, nation, Colonize::UnitType::Merchantman, 2000, reserve)) {
            buyShipIfAffordable(ctx.state, ctx.gameData, nation, Colonize::UnitType::Caravel, 1000, reserve);
        }
        countNationShips(ctx.state, ctx.gameData, nation, transports, warships);
        totalShips = transports + warships;
    }

    bool atWarWithAny = false;
    for (int other = 0; other < 4; ++other) {
        if (other != nation &&
            (CombatSystem::isAtWar(ctx.state, static_cast<uint8_t>(nation), static_cast<uint8_t>(other)) ||
             ctx.blackboard.nations[nation].diplomacyWith[other].hostileScore > 60)) {
            atWarWithAny = true;
            break;
        }
    }

    float currentCombatRatio = (totalShips > 0)
                                   ? static_cast<float>(warships) / static_cast<float>(totalShips)
                                   : 0.0f;
    if ((currentCombatRatio < personality.getProfile().navalCombatRatio || atWarWithAny) &&
        warships < std::max(1, transports)) {
        if (!buyShipIfAffordable(ctx.state, ctx.gameData, nation, Colonize::UnitType::Frigate, 5000, reserve)) {
            buyShipIfAffordable(ctx.state, ctx.gameData, nation, Colonize::UnitType::Privateer, 2000, reserve);
        }
    }
}

void ClassicEuropeLogistics::recruitAndLoadDockUnits(
    AIContext& ctx,
    int nation,
    const IEuropeanPersonality& personality
) const {
    const auto nEnum = static_cast<Colonize::Nation>(nation);
    const uint32_t reserve = static_cast<uint32_t>(std::max(0, personality.getProfile().minReserveGold));

    // Count dock colonists currently waiting in Europe
    std::vector<int> dockedLandUnits;
    std::vector<int> dockedTransports;
    auto& units = ctx.state.getUnits();
    for (int i = 0; i < static_cast<int>(units.size()); ++i) {
        const auto& u = units[i];
        if (static_cast<int>(u.owner) != nation) continue;
        if (!u.isInEuropeOrTransit() ||
            u.getEuropeTransitState() != Colonize::EuropeTransitState::InEurope) {
            continue;
        }
        if (MovementSystem::isNavalUnit(ctx.gameData, u.type)) {
            const auto* info = ctx.gameData.getUnitByIndex(u.type);
            if (info && info->cargo > 0) {
                dockedTransports.push_back(i);
            }
        } else if (MovementSystem::getCarrierUnitIndex(ctx.state, i) < 0) {
            dockedLandUnits.push_back(i);
        }
    }

    // Recruit waiting dock unit if few land units are waiting and treasury allows
    uint8_t recruitCount = ctx.state.getRecruitCount(nEnum);
    uint32_t passageCost = static_cast<uint32_t>(80 + static_cast<int>(recruitCount) * 20);
    if (ctx.state.hasFoundingFather(static_cast<uint8_t>(nation),
                                    Colonize::FoundingFatherId::PeterMinuit)) {
        passageCost = (passageCost * 3u) / 4u;
    }
    if (dockedLandUnits.size() < 2 &&
        ctx.state.getGold(nEnum) >= passageCost + reserve &&
        units.size() < ctx.state.getMaxUnits()) {
        uint8_t prof = ctx.state.getRecruit(nEnum, 0);
        if (prof >= static_cast<uint8_t>(Colonize::Profession::Count)) {
            prof = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
        }
        Colonize::UnitType uType = Colonize::UnitType::Colonist;
        if (prof == static_cast<uint8_t>(Colonize::Profession::HardyPioneer)) {
            uType = Colonize::UnitType::Pioneer;
        } else if (prof == static_cast<uint8_t>(Colonize::Profession::VeteranSoldier)) {
            uType = Colonize::UnitType::Soldier;
        } else if (prof == static_cast<uint8_t>(Colonize::Profession::VeteranDragoon)) {
            uType = Colonize::UnitType::Dragoon;
        } else if (prof == static_cast<uint8_t>(Colonize::Profession::JesuitMissionary)) {
            uType = Colonize::UnitType::Missionary;
        } else if (prof == static_cast<uint8_t>(Colonize::Profession::SeasonsedScout)) {
            uType = Colonize::UnitType::Scout;
        }

        // Arm colonists from Europe arsenal reserves (Dragoons / Soldiers) or purchase muskets
        auto& nState = ctx.blackboard.nations[nation];
        if (uType == Colonize::UnitType::Colonist) {
            if (nState.europeMusketsReserve > 0 && nState.europeHorsesReserve >= 50 &&
                (personality.getProfile().aggression >= 0 || ctx.rng.chance(30))) {
                uType = Colonize::UnitType::Dragoon;
                --nState.europeMusketsReserve;
                nState.europeHorsesReserve -= 50;
                ctx.state.getNation(nation).aiEuropeMusketsReserve =
                    static_cast<uint8_t>(std::clamp(nState.europeMusketsReserve, 0, 255));
                ctx.state.getNation(nation).aiEuropeHorsesReserve =
                    static_cast<uint16_t>(std::clamp(nState.europeHorsesReserve, 0, 65535));
            } else if (nState.europeMusketsReserve > 0) {
                uType = Colonize::UnitType::Soldier;
                --nState.europeMusketsReserve;
                ctx.state.getNation(nation).aiEuropeMusketsReserve =
                    static_cast<uint8_t>(std::clamp(nState.europeMusketsReserve, 0, 255));
            } else if (personality.getProfile().aggression > 0 || ctx.rng.chance(30)) {
                int askMuskets = ctx.state.getEuroPrice(nEnum, Colonize::CargoType::Muskets);
                if (const auto* musketCargo = ctx.gameData.getCargoByIndex(
                        static_cast<int>(Colonize::CargoType::Muskets))) {
                    if (askMuskets <= 0) askMuskets = musketCargo->startPriceHigh;
                    askMuskets += musketCargo->burden;
                }
                const uint32_t musketBatchCost = static_cast<uint32_t>(std::max(1, askMuskets) * 50);
                if (ctx.state.getGold(nEnum) >= passageCost + musketBatchCost + reserve) {
                    ctx.state.setGold(nEnum, ctx.state.getGold(nEnum) - musketBatchCost);
                    uType = Colonize::UnitType::Soldier;
                }
            }
        }

        ctx.state.setGold(nEnum, ctx.state.getGold(nEnum) - passageCost);
        if (recruitCount < 250) {
            ctx.state.setRecruitCount(nEnum, static_cast<uint8_t>(recruitCount + 1));
        }

        // Rotate dock pool cleanly
        uint8_t r1 = ctx.state.getRecruit(nEnum, 1);
        uint8_t r2 = ctx.state.getRecruit(nEnum, 2);
        ctx.state.setRecruit(nEnum, 0, r1);
        ctx.state.setRecruit(nEnum, 1, r2);
        ctx.state.setRecruit(nEnum, 2, static_cast<uint8_t>(Colonize::Profession::FreeColonist));

        int addedIdx = ctx.state.addUnit(makeEuropeUnit(
            static_cast<uint8_t>(nation), uType, prof,
            static_cast<uint16_t>(ctx.state.getTurn()), ctx.gameData));
        if (addedIdx >= 0) {
            dockedLandUnits.push_back(addedIdx);
        }
    }

    // Commission a Jesuit Missionary every 7 turns from turn 50 onward when un-missioned tribes exist
    int jesuitCostInt = 1400;
    if (const auto* jesuitInfo = ctx.gameData.getProfessionByIndex(
            static_cast<int>(Colonize::Profession::JesuitMissionary))) {
        if (jesuitInfo->europeCost > 0) {
            jesuitCostInt = jesuitInfo->europeCost;
        }
    }
    const uint32_t jesuitCost = static_cast<uint32_t>(jesuitCostInt);
    if (ctx.state.getTurn() >= 50 && (ctx.state.getTurn() % 7) == 0 &&
        dockedLandUnits.size() < 3 &&
        ctx.state.getGold(nEnum) >= jesuitCost + reserve &&
        units.size() < ctx.state.getMaxUnits()) {
        bool hasUnmissionedVillage = false;
        for (const auto& v : ctx.state.getTribes()) {
            if (v.population > 0 && (v.mission < 0 || (v.mission & 0x0F) != nation)) {
                hasUnmissionedVillage = true;
                break;
            }
        }
        if (hasUnmissionedVillage) {
            ctx.state.setGold(nEnum, ctx.state.getGold(nEnum) - jesuitCost);
            int addedIdx = ctx.state.addUnit(makeEuropeUnit(
                static_cast<uint8_t>(nation),
                Colonize::UnitType::Missionary,
                static_cast<uint8_t>(Colonize::Profession::JesuitMissionary),
                static_cast<uint16_t>(ctx.state.getTurn()),
                ctx.gameData));
            if (addedIdx >= 0) {
                dockedLandUnits.push_back(addedIdx);
            }
        }
    }

    // Buy Artillery in Europe if turn > 40, cost within DOS (10 - difficulty) * 100 threshold,
    // and treasury has strong surplus
    const int diff = std::clamp(static_cast<int>(ctx.state.getDifficulty()), 0, 4);
    const int artCost = 500 + static_cast<int>(ctx.state.getArtilleryCount(nEnum)) * 100;
    const int maxDosArtCost = (10 - diff) * 100;
    if (ctx.state.getTurn() > 40 &&
        artCost <= maxDosArtCost &&
        ctx.state.getGold(nEnum) >= static_cast<uint32_t>(artCost) + reserve * 3 &&
        dockedLandUnits.size() < 3 &&
        ctx.state.getUnits().size() < ctx.state.getMaxUnits()) {
        ctx.state.setGold(nEnum, ctx.state.getGold(nEnum) - static_cast<uint32_t>(artCost));
        ctx.state.setArtilleryCount(nEnum, static_cast<uint16_t>(ctx.state.getArtilleryCount(nEnum) + 1));
        int addedIdx = ctx.state.addUnit(makeEuropeUnit(
            static_cast<uint8_t>(nation),
            Colonize::UnitType::Artillery,
            static_cast<uint8_t>(Colonize::Profession::FreeColonist),
            static_cast<uint16_t>(ctx.state.getTurn()),
            ctx.gameData
        ));
        if (addedIdx >= 0) {
            dockedLandUnits.push_back(addedIdx);
        }
    }

    // Mark waiting dock units ready to board; dispatchReadyEuropeShips embarks them
    // right after sendShipToAmerica detaches the departing ship from the Europe dock chain.
    for (int landIdx : dockedLandUnits) {
        if (auto* lu = ctx.state.getUnit(landIdx)) {
            lu->order = UnitActionSystem::kOrderSentry;
        }
    }
}

void ClassicEuropeLogistics::dispatchReadyEuropeShips(AIContext& ctx, int nation) const {
    const auto nEnum = static_cast<Colonize::Nation>(nation);
    int destX = static_cast<int>(ctx.state.getLastSeaLaneX(nEnum));
    int destY = static_cast<int>(ctx.state.getLastSeaLaneY(nEnum));

    if (destX <= 0 || destY <= 0) {
        for (const auto& c : ctx.state.getColonies()) {
            if (static_cast<int>(c.nation) == nation &&
                UnitActionSystem::isCoastalTile(ctx.state, c.x, c.y)) {
                destX = c.x;
                destY = c.y;
                break;
            }
        }
    }

    auto& units = ctx.state.getUnits();
    std::vector<int> waitingDockUnits;
    for (int idx = 0; idx < static_cast<int>(units.size()); ++idx) {
        const auto& du = units[idx];
        if (du.type == 0xFF || static_cast<int>(du.owner) != nation) continue;
        if (!du.isInEuropeOrTransit() ||
            du.getEuropeTransitState() != Colonize::EuropeTransitState::InEurope) {
            continue;
        }
        if (!MovementSystem::isNavalUnit(ctx.gameData, du.type) &&
            du.type != static_cast<uint8_t>(Colonize::UnitType::WagonTrain) &&
            MovementSystem::getCarrierUnitIndex(ctx.state, idx) < 0) {
            waitingDockUnits.push_back(idx);
        }
    }

    for (int i = 0; i < static_cast<int>(units.size()); ++i) {
        const auto& u = units[i];
        if (u.type == 0xFF || static_cast<int>(u.owner) != nation) continue;
        if (!MovementSystem::isNavalUnit(ctx.gameData, u.type)) continue;
        if (!u.isInEuropeOrTransit() ||
            u.getEuropeTransitState() != Colonize::EuropeTransitState::InEurope) {
            continue;
        }

        const auto* info = ctx.gameData.getUnitByIndex(u.type);
        bool isTransport = (info && info->cargo > 0);
        bool hasPassengers = !MovementSystem::getContainedUnits(ctx.state, i).empty();
        bool canLoadWaiting = false;
        if (isTransport && !waitingDockUnits.empty()) {
            const int capacity = Colony::getCarrierCargoCapacity(u, &ctx.gameData);
            const int freeHolds = capacity - MovementSystem::getTotalUsedHolds(ctx.state, ctx.gameData, i);
            for (int landIdx : waitingDockUnits) {
                const int needed = (units[landIdx].type == static_cast<uint8_t>(Colonize::UnitType::Treasure)) ? 6 : 1;
                if (needed <= freeHolds) {
                    canLoadWaiting = true;
                    break;
                }
            }
        }

        // Dispatch loaded/boarding transports or combat ships needed abroad
        if (hasPassengers || canLoadWaiting || !isTransport || ctx.state.getColonies().empty()) {
            MovementSystem::sendShipToAmerica(ctx.state, ctx.gameData, i, destX, destY);
            if (isTransport && !waitingDockUnits.empty()) {
                for (auto it = waitingDockUnits.begin(); it != waitingDockUnits.end();) {
                    if (MovementSystem::boardUnitOntoShip(ctx.state, ctx.gameData, *it, i)) {
                        it = waitingDockUnits.erase(it);
                    } else {
                        ++it;
                    }
                }
            }
            ++ctx.report.shipsDispatched;
        }
    }
}

} // namespace Viceroy::AI
