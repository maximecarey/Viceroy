#include "ClassicDiplomacyStrategy.h"
#include "../CombatSystem.h"
#include "../FogOfWarSystem.h"
#include "../GameState.h"
#include "../MovementSystem.h"
#include "../NativeSystem.h"
#include "../TradeRouteSystem.h"
#include "../../models/Colony.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>

namespace Viceroy::AI {

namespace {

int computeDosPeaceCooldown(const GameState& state, int humanNation) {
    const int diff = std::clamp(static_cast<int>(state.getDifficulty()), 0, 4);
    const int base = std::max(1, 6 - diff);
    const bool hasFranklin = (humanNation >= 0 && humanNation < 4) &&
                             state.hasFoundingFather(
                                 static_cast<uint8_t>(humanNation),
                                 Colonize::FoundingFatherId::BenjaminFranklin);
    return hasFranklin ? base : (2 * base);
}

int sumNationPopulation(const GameState& state, int nation) {
    int total = 0;
    for (const auto& c : state.getColonies()) {
        if (static_cast<int>(c.nation) == nation) {
            total += c.population;
        }
    }
    return total;
}

int sumNationStrength(const GameState& state, const Colonize::GameData& gd, int nation) {
    int total = 0;
    if (nation < 0 || nation >= Colonize::NUM_NATIONS) return 0;
    for (const auto& u : state.getUnits()) {
        if (u.type == 0xFF || static_cast<int>(u.owner) != nation || u.isInEuropeOrTransit()) continue;
        if (MovementSystem::isNavalUnit(gd, u.type)) continue;
        const auto* info = gd.getUnitByIndex(u.type);
        if (!info || !info->canAttack) continue;
        int s = std::max(1, info->attack + info->combat);
        if (u.type == static_cast<uint8_t>(Colonize::UnitType::Dragoon) ||
            u.type == static_cast<uint8_t>(Colonize::UnitType::ToryCavalry) ||
            u.type == static_cast<uint8_t>(Colonize::UnitType::ContinentalCavalry) ||
            u.type == static_cast<uint8_t>(Colonize::UnitType::Artillery)) {
            s += 2;
        }
        total += s;
    }
    return total;
}

std::string getGameEntryLine(
    const Colonize::GameData& gd,
    const std::string& entryName,
    size_t lineIdx,
    const std::string& fallback = ""
) {
    if (const auto* entry = gd.getGameEntry(entryName)) {
        if (lineIdx < entry->lines.size()) {
            std::string text = entry->lines[lineIdx].getPlainText();
            if (!text.empty()) {
                return text;
            }
        }
    }
    return fallback;
}

int countNationColonies(const GameState& state, int nation) {
    int count = 0;
    for (const auto& c : state.getColonies()) {
        if (static_cast<int>(c.nation) == nation) ++count;
    }
    return count;
}

bool isIndependentNation(const GameState& state, int nation) {
    if (nation < 0 || nation >= 4) return false;
    return (state.getNation(nation).nationFlags & Colonize::kNationFlagIndependent) != 0;
}

std::string getEuropeanDiplomatPortrait(int aiNation) {
    return "MYR" + std::to_string(std::clamp(aiNation, 0, 3)) + ".SS";
}

void syncTreatyCooldown(GameState& state, int nationA, int nationB, int turns) {
    if (nationA >= 0 && nationA < Colonize::NUM_NATIONS &&
        nationB >= 0 && nationB < Colonize::NUM_NATIONS) {
        state.getNation(nationA).treatyCooldown[nationB] =
            static_cast<uint8_t>(std::clamp(turns, 0, 255));
    }
}

std::string getCountryName(const Colonize::GameData& gd, int nation) {
    const auto* c = gd.getCountryByIndex(nation);
    return c ? c->name : ("Nation " + std::to_string(nation));
}

std::string getNationalityName(const Colonize::GameData& gd, int nation) {
    const auto* c = gd.getCountryByIndex(nation);
    return c ? c->nationality : ("Nationality " + std::to_string(nation));
}

std::string getLeaderName(const Colonize::GameData& gd, int nation) {
    const auto& leaders = gd.getLeaders();
    if (nation >= 0 && nation < static_cast<int>(leaders.size())) {
        return leaders[nation].name;
    }
    return getCountryName(gd, nation);
}

std::string getPlayerLeaderName(const GameState& state, const Colonize::GameData& gd, int nation) {
    if (nation >= 0 && nation < Colonize::NUM_NATIONS) {
        const auto& player = state.getPlayer(nation);
        const size_t len = strnlen(player.name, sizeof(player.name));
        std::string pname(player.name, len);
        while (!pname.empty() && pname.back() == ' ') {
            pname.pop_back();
        }
        if (!pname.empty()) {
            return pname;
        }
    }
    return getLeaderName(gd, nation);
}

std::string getRegionName(const Colonize::GameData& gd, int nation) {
    const auto* c = gd.getCountryByIndex(nation);
    return c ? c->colonyName : "New World";
}

int countActiveEuropeanWars(const GameState& state, int nation) {
    int wars = 0;
    for (int n = 0; n < 4; ++n) {
        if (n != nation &&
            CombatSystem::isAtWar(state, static_cast<uint8_t>(nation), static_cast<uint8_t>(n))) {
            ++wars;
        }
    }
    return wars;
}

bool isWillingToFight(
    const AIContext& ctx,
    int aiNation,
    int targetNation,
    int aggression,
    bool useDosFormula,
    float customThreshold
) {
    const int aiStr = std::max(0, sumNationStrength(ctx.state, ctx.gameData, aiNation));
    const int targetStr = std::max(1, sumNationStrength(ctx.state, ctx.gameData, targetNation));
    if (useDosFormula) {
        const int wars = countActiveEuropeanWars(ctx.state, aiNation);
        const int requiredRatio = std::max(1, wars + 4 - aggression);
        return ((aiStr * 4) / targetStr) >= requiredRatio;
    }
    return static_cast<float>(aiStr) >= static_cast<float>(targetStr) * customThreshold;
}

bool isWillingToFight(
    const AIContext& ctx,
    int aiNation,
    int targetNation,
    const IEuropeanPersonality& personality
) {
    return isWillingToFight(
        ctx,
        aiNation,
        targetNation,
        personality.getProfile().aggression,
        personality.getProfile().useDosWarReadinessFormula,
        personality.getProfile().warReadinessThreshold);
}

bool isLandMilitaryUnit(const Colonize::GameData& gd, const Colonize::UnitData& u) {
    if (u.type == 0xFF || u.isInEuropeOrTransit()) return false;
    if (MovementSystem::isNavalUnit(gd, u.type)) return false;
    const auto ut = static_cast<Colonize::UnitType>(u.type);
    if (ut == Colonize::UnitType::Soldier ||
        ut == Colonize::UnitType::Dragoon ||
        ut == Colonize::UnitType::ContinentalArmy ||
        ut == Colonize::UnitType::ContinentalCavalry ||
        ut == Colonize::UnitType::ToryRegular ||
        ut == Colonize::UnitType::ToryCavalry ||
        ut == Colonize::UnitType::Artillery) {
        return true;
    }
    const auto* info = gd.getUnitByIndex(u.type);
    return info && info->canAttack;
}

std::vector<int> collectAdjacentLandMilitaryUnits(
    const GameState& state,
    const Colonize::GameData& gd,
    int actorNation,
    int defenderNation
) {
    std::vector<int> result;
    const auto& units = state.getUnits();
    const auto& colonies = state.getColonies();
    for (int i = 0; i < static_cast<int>(units.size()); ++i) {
        const auto& u = units[i];
        if (static_cast<int>(u.owner) != actorNation || !isLandMilitaryUnit(gd, u)) continue;
        for (const auto& col : colonies) {
            if (static_cast<int>(col.nation) != defenderNation) continue;
            if (std::max(std::abs(int(u.x) - int(col.x)), std::abs(int(u.y) - int(col.y))) <= 1) {
                result.push_back(i);
                break;
            }
        }
    }
    return result;
}

std::vector<int> collectHostilePrivateersNearNation(
    const GameState& state,
    const Colonize::GameData& gd,
    int privateerOwner,
    int targetNation
) {
    std::vector<int> result;
    const auto& units = state.getUnits();
    const auto& colonies = state.getColonies();
    for (int i = 0; i < static_cast<int>(units.size()); ++i) {
        const auto& u = units[i];
        if (u.type != static_cast<uint8_t>(Colonize::UnitType::Privateer) ||
            static_cast<int>(u.owner) != privateerOwner ||
            u.isInEuropeOrTransit()) {
            continue;
        }
        bool nearTarget = false;
        for (const auto& col : colonies) {
            if (static_cast<int>(col.nation) == targetNation &&
                std::max(std::abs(int(u.x) - int(col.x)), std::abs(int(u.y) - int(col.y))) <= 2) {
                nearTarget = true;
                break;
            }
        }
        if (!nearTarget) {
            for (const auto& other : units) {
                if (other.type != 0xFF &&
                    static_cast<int>(other.owner) == targetNation &&
                    !other.isInEuropeOrTransit() &&
                    MovementSystem::isNavalUnit(gd, other.type) &&
                    std::max(std::abs(int(u.x) - int(other.x)), std::abs(int(u.y) - int(other.y))) <= 2) {
                    nearTarget = true;
                    break;
                }
            }
        }
        if (nearTarget) {
            result.push_back(i);
        }
    }
    return result;
}

int findHumanThirdPartyTreatyConflict(const GameState& state, int aiNation, int humanNation) {
    for (int other = 0; other < 4; ++other) {
        if (other == aiNation || other == humanNation) continue;
        if (state.getPlayerControl(other) != Colonize::PlayerControl::AI) continue;
        if (CombatSystem::isAtWar(state, static_cast<uint8_t>(aiNation), static_cast<uint8_t>(other)) &&
            CombatSystem::hasPeaceTreaty(state, static_cast<uint8_t>(humanNation), static_cast<uint8_t>(other))) {
            return other;
        }
    }
    return -1;
}

} // namespace

void ClassicDiplomacyStrategy::evaluateTurnDiplomacy(
    AIContext& ctx,
    int nation,
    const IEuropeanPersonality& personality
) {
    if (nation < 0 || nation >= 4) return;
    if (ctx.state.getPlayerControl(nation) != Colonize::PlayerControl::AI) return;

    const int human = ctx.state.getHumanPlayerIndex();
    if (human < 0 || human >= 4 || human == nation) return;

    auto& dip = ctx.blackboard.nations[nation].diplomacyWith[human];
    if (dip.peaceLockTurns > 0) {
        --dip.peaceLockTurns;
        syncTreatyCooldown(ctx.state, nation, human, dip.peaceLockTurns);
    }

    checkFirstContact(ctx, nation, human, personality);

    const bool atWar = CombatSystem::isAtWar(
        ctx.state, static_cast<uint8_t>(nation), static_cast<uint8_t>(human));
    const auto& prof = personality.getProfile();

    // During human War of Independence, foreign AI powers generally avoid surprise colonial wars
    if (ctx.state.isRevolution()) {
        return;
    }

    if (atWar) {
        // MS-DOS OVL15:153e (@PEACEMANLY / @OLDPEACEMANLY) is only initiated on explicit
        // land contact or Scout "Meet With Mayor", never unprompted at turn start.
        return;
    }

    // Check whether to demand tribute or declare war when peace lock elapsed
    // (OVL15:153e: Franklin suppresses hostile demands; early grace = (10 - difficulty) * 10 unless grudge)
    const int diff = std::clamp(static_cast<int>(ctx.state.getDifficulty()), 0, 4);
    const bool hasFranklin = ctx.state.hasFoundingFather(
        static_cast<uint8_t>(human),
        Colonize::FoundingFatherId::BenjaminFranklin);
    const int graceTurn = (10 - diff) * 10;
    if (hasFranklin || (static_cast<int>(ctx.state.getTurn()) < graceTurn && !dip.hasGrudge)) {
        return;
    }

    if (dip.peaceLockTurns == 0) {
        const bool willingToFight = isWillingToFight(ctx, nation, human, personality);
        const std::string demandWord = getGameEntryLine(
            ctx.gameData, "MEEKNESS", willingToFight ? 1 : 0, willingToFight ? "demand" : "request");
        const int treatyCooldown = computeDosPeaceCooldown(ctx.state, human);

        // Sequential MS-DOS OVL15:153e diplomatic grievances prior to tribute/war
        // 1. Privateers patrolling off AI coast / ships -> @PIRACY / @PIRACYUSA
        const auto privateers = collectHostilePrivateersNearNation(ctx.state, ctx.gameData, human, nation);
        if (!privateers.empty() && dip.firstContactDone &&
            ctx.rng.chance(std::clamp(40 + prof.diplomacyGiftSensitivity / 5, 15, 85))) {
            AIDiplomacyPrompt p;
            p.kind = AIDiplomacyPromptKind::EuropeanAudience;
            p.dialogName = isIndependentNation(ctx.state, nation) ? "PIRACYUSA" : "PIRACY";
            p.actorNation = nation;
            p.targetNation = human;
            p.advisorAsset = getEuropeanDiplomatPortrait(nation);
            p.stringTokens = {
                getCountryName(ctx.gameData, nation),
                getNationalityName(ctx.gameData, human),
                isIndependentNation(ctx.state, nation)
                    ? ((ctx.gameData.getCountryByIndex(nation) &&
                        !ctx.gameData.getCountryByIndex(nation)->independentName.empty())
                           ? ctx.gameData.getCountryByIndex(nation)->independentName
                           : getCountryName(ctx.gameData, nation))
                    : getRegionName(ctx.gameData, nation),
                demandWord
            };
            p.onResponse = [&state = ctx.state, &gd = ctx.gameData, &dip, treatyCooldown, nation, human, willingToFight](int opt) {
                if (opt == 1) {
                    const auto currentPrivateers = collectHostilePrivateersNearNation(state, gd, human, nation);
                    for (int uIdx : currentPrivateers) {
                        if (auto* priv = state.getUnit(uIdx)) {
                            if (priv->owner == static_cast<uint8_t>(human) &&
                                priv->type == static_cast<uint8_t>(Colonize::UnitType::Privateer)) {
                                const bool wasOnMap = !priv->isInEuropeOrTransit();
                                const int oldX = priv->x;
                                const int oldY = priv->y;
                                MovementSystem::unlinkUnitFromTransportChain(state, uIdx);
                                priv->setEuropeTransitState(Colonize::EuropeTransitState::InEurope, static_cast<uint8_t>(human));
                                priv->order = static_cast<uint8_t>(Colonize::UnitOrder::None);
                                if (wasOnMap) {
                                    state.updateUnitLayer1Bit(oldX, oldY);
                                }
                            }
                        }
                    }
                    dip.peaceLockTurns = treatyCooldown;
                    syncTreatyCooldown(state, nation, human, dip.peaceLockTurns);
                    dip.lastOutcomeDialog = "WITHDRAW";
                } else {
                    dip.hostileScore = std::min(100, dip.hostileScore + 30);
                    dip.hasGrudge = true;
                    if (willingToFight) {
                        CombatSystem::setWar(state, static_cast<uint8_t>(nation), static_cast<uint8_t>(human), true);
                        CombatSystem::setPeaceTreaty(state, static_cast<uint8_t>(nation), static_cast<uint8_t>(human), false);
                        dip.lastOutcomeDialog = "DECLAREWAR";
                    }
                }
            };
            ctx.report.prompts.push_back(p);
            ctx.eventSink.onDiplomacyPrompt(p);
            return;
        }

        // 2. Hostile military units lurking outside AI colonies -> @SIEGES / @SIEGESUSA
        const auto siegeUnits = collectAdjacentLandMilitaryUnits(ctx.state, ctx.gameData, human, nation);
        if (!siegeUnits.empty() && dip.firstContactDone &&
            ctx.rng.chance(std::clamp(40 + prof.diplomacyGiftSensitivity / 5, 15, 85))) {
            AIDiplomacyPrompt p;
            p.kind = AIDiplomacyPromptKind::EuropeanAudience;
            const bool isInd = isIndependentNation(ctx.state, nation);
            p.dialogName = isInd ? "SIEGESUSA" : "SIEGES";
            p.dismissOptionIndex = isInd ? 1 : 0;
            p.actorNation = nation;
            p.targetNation = human;
            p.advisorAsset = getEuropeanDiplomatPortrait(nation);
            p.stringTokens = {
                getCountryName(ctx.gameData, nation),
                getNationalityName(ctx.gameData, human),
                getNationalityName(ctx.gameData, nation),
                demandWord
            };
            p.onResponse = [&state = ctx.state, &gd = ctx.gameData, &dip, treatyCooldown, nation, human, isInd, willingToFight](int opt) {
                const bool agreedWithdraw = isInd ? (opt == 0) : (opt == 1);
                if (agreedWithdraw) {
                    const auto currentSiege = collectAdjacentLandMilitaryUnits(state, gd, human, nation);
                    for (int uIdx : currentSiege) {
                        if (auto* unit = state.getUnit(uIdx)) {
                            if (unit->owner == static_cast<uint8_t>(human)) {
                                const bool wasOnMap = !unit->isInEuropeOrTransit();
                                const int oldX = unit->x;
                                const int oldY = unit->y;
                                MovementSystem::unlinkUnitFromTransportChain(state, uIdx);
                                unit->setEuropeTransitState(Colonize::EuropeTransitState::InEurope, static_cast<uint8_t>(human));
                                unit->order = static_cast<uint8_t>(Colonize::UnitOrder::None);
                                if (wasOnMap) {
                                    state.updateUnitLayer1Bit(oldX, oldY);
                                }
                            }
                        }
                    }
                    dip.peaceLockTurns = treatyCooldown;
                    syncTreatyCooldown(state, nation, human, dip.peaceLockTurns);
                    dip.lastOutcomeDialog = "WITHDRAW";
                } else {
                    dip.hostileScore = std::min(100, dip.hostileScore + 30);
                    dip.hasGrudge = true;
                    if (willingToFight) {
                        CombatSystem::setWar(state, static_cast<uint8_t>(nation), static_cast<uint8_t>(human), true);
                        CombatSystem::setPeaceTreaty(state, static_cast<uint8_t>(nation), static_cast<uint8_t>(human), false);
                        dip.lastOutcomeDialog = "DECLAREWAR";
                    }
                }
            };
            ctx.report.prompts.push_back(p);
            ctx.eventSink.onDiplomacyPrompt(p);
            return;
        }

        // 3. Human holds peace treaty with a rival power AI is at war with -> @APOSTATES / @APOSTATESUSA
        const int thirdParty = findHumanThirdPartyTreatyConflict(ctx.state, nation, human);
        if (thirdParty >= 0 && dip.firstContactDone && ctx.rng.chance(35)) {
            AIDiplomacyPrompt p;
            p.kind = AIDiplomacyPromptKind::EuropeanAudience;
            p.dialogName = isIndependentNation(ctx.state, nation) ? "APOSTATESUSA" : "APOSTATES";
            p.actorNation = nation;
            p.targetNation = human;
            p.advisorAsset = getEuropeanDiplomatPortrait(nation);
            p.stringTokens = {
                getNationalityName(ctx.gameData, thirdParty),
                demandWord
            };
            p.onResponse = [&state = ctx.state, &dip, treatyCooldown, nation, human, thirdParty, willingToFight](int opt) {
                if (opt == 1) {
                    CombatSystem::setPeaceTreaty(state, static_cast<uint8_t>(human), static_cast<uint8_t>(thirdParty), false);
                    CombatSystem::setWar(state, static_cast<uint8_t>(human), static_cast<uint8_t>(thirdParty), true);
                    dip.peaceLockTurns = treatyCooldown;
                    syncTreatyCooldown(state, nation, human, dip.peaceLockTurns);
                    dip.reputation = std::min(100, dip.reputation + 10);
                    dip.lastOutcomeDialog = "MERCENARY";
                } else {
                    dip.hostileScore = std::min(100, dip.hostileScore + 30);
                    dip.hasGrudge = true;
                    if (willingToFight) {
                        CombatSystem::setWar(state, static_cast<uint8_t>(nation), static_cast<uint8_t>(human), true);
                        CombatSystem::setPeaceTreaty(state, static_cast<uint8_t>(nation), static_cast<uint8_t>(human), false);
                        dip.lastOutcomeDialog = "DECLAREWAR";
                    }
                }
            };
            ctx.report.prompts.push_back(p);
            ctx.eventSink.onDiplomacyPrompt(p);
            return;
        }

        // 4. Tribute extortion / War declaration (OVL15:10ec power threshold)
        int warChance = prof.warDeclarationBaseChance + personality.getWarDispositionModifier();
        if (willingToFight && dip.firstContactDone && ctx.rng.chance(std::clamp(warChance, 0, 80))) {
            const uint32_t humanGold = ctx.state.getGold(static_cast<Colonize::Nation>(human));
            const int64_t rawDemand =
                (static_cast<int64_t>(humanGold) / 5) * prof.diplomacyGiftSensitivity / 100;
            const int demand = static_cast<int>(
                std::clamp<int64_t>(rawDemand, 100, std::numeric_limits<int>::max()));

            if (demand >= 100 && humanGold >= static_cast<uint32_t>(demand) && !ctx.rng.chance(30)) {
                AIDiplomacyPrompt trib;
                trib.kind = AIDiplomacyPromptKind::EuropeanAudience;
                trib.dialogName = isIndependentNation(ctx.state, nation) ? "TRIBUTEUSA" : "TRIBUTE";
                trib.actorNation = nation;
                trib.targetNation = human;
                trib.goldAmount = demand;
                trib.advisorAsset = getEuropeanDiplomatPortrait(nation);
                const std::string huNat = getNationalityName(ctx.gameData, human);
                if (trib.dialogName == "TRIBUTEUSA") {
                    trib.stringTokens = {getCountryName(ctx.gameData, nation)};
                } else {
                    trib.stringTokens = {getCountryName(ctx.gameData, nation), huNat, getRegionName(ctx.gameData, nation)};
                }
                trib.numberTokens = {demand};
                trib.onResponse = [&state = ctx.state, &dip, treatyCooldown, nation, human, demand](int opt) {
                    const auto hEnum = static_cast<Colonize::Nation>(human);
                    const auto aEnum = static_cast<Colonize::Nation>(nation);
                    if (opt == 1 && state.getGold(hEnum) >= static_cast<uint32_t>(demand)) {
                        state.setGold(hEnum, state.getGold(hEnum) - static_cast<uint32_t>(demand));
                        state.setGold(aEnum, state.getGold(aEnum) + static_cast<uint32_t>(demand));
                        dip.peaceLockTurns = treatyCooldown;
                        syncTreatyCooldown(state, nation, human, dip.peaceLockTurns);
                        dip.reputation = std::min(100, dip.reputation + 10);
                    } else {
                        CombatSystem::setWar(state, static_cast<uint8_t>(nation), static_cast<uint8_t>(human), true);
                        CombatSystem::setPeaceTreaty(state, static_cast<uint8_t>(nation), static_cast<uint8_t>(human), false);
                        dip.hostileScore = std::min(100, dip.hostileScore + 40);
                        dip.hasGrudge = true;
                    }
                };
                ctx.report.prompts.push_back(trib);
                ctx.eventSink.onDiplomacyPrompt(trib);
            } else {
                CombatSystem::setWar(ctx.state, static_cast<uint8_t>(nation), static_cast<uint8_t>(human), true);
                CombatSystem::setPeaceTreaty(ctx.state, static_cast<uint8_t>(nation), static_cast<uint8_t>(human), false);
                dip.hostileScore = 80;
                dip.hasGrudge = true;

                AIDiplomacyPrompt warDlg;
                warDlg.kind = AIDiplomacyPromptKind::EuropeanAudience;
                warDlg.dialogName = "DECLAREWAR";
                warDlg.actorNation = nation;
                warDlg.targetNation = human;
                warDlg.advisorAsset = getEuropeanDiplomatPortrait(nation);
                warDlg.stringTokens = {
                    getNationalityName(ctx.gameData, nation),
                    getNationalityName(ctx.gameData, human)
                };
                ctx.report.prompts.push_back(warDlg);
                ctx.eventSink.onDiplomacyPrompt(warDlg);
            }
        }
    }
}

bool ClassicDiplomacyStrategy::checkFirstContact(
    AIContext& ctx,
    int aiNation,
    int humanNation,
    const IEuropeanPersonality& personality
) {
    if (aiNation < 0 || aiNation >= Colonize::NUM_NATIONS ||
        humanNation < 0 || humanNation >= Colonize::NUM_NATIONS ||
        aiNation == humanNation) {
        return false;
    }

    auto& dip = ctx.blackboard.nations[aiNation].diplomacyWith[humanNation];
    const bool metInSave =
        (ctx.state.getNation(aiNation).euroRelation[humanNation] & Colonize::kEuroRelMet) != 0 ||
        (ctx.state.getNation(humanNation).euroRelation[aiNation] & Colonize::kEuroRelMet) != 0;
    if (dip.firstContactDone || metInSave) {
        dip.firstContactDone = true;
        return false;
    }

    // MS-DOS OVL15:0x317e / 0x59d41..0x59eb0: first European diplomatic contact ONLY triggers on
    // land-to-land adjacency (Chebyshev distance <= 1), never via ships or water tiles.
    bool landContact = false;

    for (const auto& u1 : ctx.state.getUnits()) {
        if (u1.type == 0xFF || static_cast<int>(u1.owner) != aiNation || u1.isInEuropeOrTransit()) continue;
        if (MovementSystem::isNavalUnit(ctx.gameData, u1.type) ||
            MovementSystem::isWaterTile(ctx.state, u1.x, u1.y)) {
            continue;
        }
        for (const auto& u2 : ctx.state.getUnits()) {
            if (u2.type == 0xFF || static_cast<int>(u2.owner) != humanNation || u2.isInEuropeOrTransit()) continue;
            if (MovementSystem::isNavalUnit(ctx.gameData, u2.type) ||
                MovementSystem::isWaterTile(ctx.state, u2.x, u2.y)) {
                continue;
            }
            if (NativeSystem::octagonalDistance(u1.x, u1.y, u2.x, u2.y) <= 1) {
                landContact = true;
                break;
            }
        }
        if (landContact) break;
        for (const auto& c2 : ctx.state.getColonies()) {
            if (static_cast<int>(c2.nation) != humanNation) continue;
            if (NativeSystem::octagonalDistance(u1.x, u1.y, c2.x, c2.y) <= 1) {
                landContact = true;
                break;
            }
        }
        if (landContact) break;
    }

    if (!landContact) {
        for (const auto& c1 : ctx.state.getColonies()) {
            if (static_cast<int>(c1.nation) != aiNation) continue;
            for (const auto& u2 : ctx.state.getUnits()) {
                if (u2.type == 0xFF || static_cast<int>(u2.owner) != humanNation || u2.isInEuropeOrTransit()) continue;
                if (MovementSystem::isNavalUnit(ctx.gameData, u2.type) ||
                    MovementSystem::isWaterTile(ctx.state, u2.x, u2.y)) {
                    continue;
                }
                if (NativeSystem::octagonalDistance(c1.x, c1.y, u2.x, u2.y) <= 1) {
                    landContact = true;
                    break;
                }
            }
            if (landContact) break;
            for (const auto& c2 : ctx.state.getColonies()) {
                if (static_cast<int>(c2.nation) != humanNation) continue;
                if (NativeSystem::octagonalDistance(c1.x, c1.y, c2.x, c2.y) <= 1) {
                    landContact = true;
                    break;
                }
            }
            if (landContact) break;
        }
    }

    if (!landContact) return false;

    dip.firstContactDone = true;
    ctx.blackboard.nations[humanNation].diplomacyWith[aiNation].firstContactDone = true;
    dip.lastAudienceTurn = ctx.state.getTurn();
    ctx.state.getNation(aiNation).euroRelation[humanNation] |=
        (Colonize::kEuroRelMet | Colonize::kEuroRelBrokenTreaty);
    ctx.state.getNation(humanNation).euroRelation[aiNation] |=
        (Colonize::kEuroRelMet | Colonize::kEuroRelBrokenTreaty);
    if (ctx.state.getNationRelation(aiNation) < 0) {
        ctx.state.setNationRelation(aiNation, static_cast<int16_t>(std::max<int>(1, ctx.state.getTurn())));
    }

    AIDiplomacyPrompt p;
    p.kind = AIDiplomacyPromptKind::EuropeanFirstContact;
    const bool isInd = isIndependentNation(ctx.state, aiNation);
    p.dialogName = isInd ? "HELLOUSA" : "HELLOFIRST";
    p.actorNation = aiNation;
    p.targetNation = humanNation;
    p.advisorAsset = getEuropeanDiplomatPortrait(aiNation);
    if (isInd) {
        const auto* cInfo = ctx.gameData.getCountryByIndex(aiNation);
        const std::string indName = (cInfo && !cInfo->independentName.empty())
                                        ? cInfo->independentName
                                        : getCountryName(ctx.gameData, aiNation);
        p.stringTokens = {
            getPlayerLeaderName(ctx.state, ctx.gameData, humanNation),
            indName
        };
    } else {
        p.stringTokens = {
            getPlayerLeaderName(ctx.state, ctx.gameData, humanNation),
            getRegionName(ctx.gameData, aiNation),
            getGameEntryLine(ctx.gameData, "GREATKINGS", static_cast<size_t>(aiNation),
                             getCountryName(ctx.gameData, aiNation)),
            getGameEntryLine(ctx.gameData, "GREATDEEDS", static_cast<size_t>(aiNation),
                             getNationalityName(ctx.gameData, aiNation))
        };
    }
    ctx.report.prompts.push_back(p);
    ctx.eventSink.onDiplomacyPrompt(p);

    // OVL15:153e flows directly from @HELLOFIRST into @PEACEMANLY / @PEACEMEEK treaty negotiation
    initiateEuropeanAudience(ctx, aiNation, humanNation, personality);
    return true;
}

void ClassicDiplomacyStrategy::evaluateMacroEvents(AIContext& ctx) {
    evaluateKingsForeignWars(ctx);
    evaluateAIvsAIDiplomacyTick(ctx);
    evaluateSpanishSuccession(ctx);
    for (int n = 0; n < 4; ++n) {
        if (ctx.state.getPlayerControl(n) == Colonize::PlayerControl::AI) {
            evaluateAIDeclarationOfIndependence(ctx, n);
        }
    }
}

void ClassicDiplomacyStrategy::evaluateAIvsAIDiplomacyTick(AIContext& ctx) {
    if (ctx.state.isRevolution()) return;
    const int turn = static_cast<int>(ctx.state.getTurn());
    const int human = ctx.state.getHumanPlayerIndex();
    const int cooldown = computeDosPeaceCooldown(ctx.state, human);

    // OVL15:13b0 AI-vs-AI periodic bilateral tick staggered every 3 turns
    for (int a = 0; a < 4; ++a) {
        if (ctx.state.getPlayerControl(a) != Colonize::PlayerControl::AI) continue;
        for (int b = a + 1; b < 4; ++b) {
            if (ctx.state.getPlayerControl(b) != Colonize::PlayerControl::AI) continue;
            auto& dipAB = ctx.blackboard.nations[a].diplomacyWith[b];
            auto& dipBA = ctx.blackboard.nations[b].diplomacyWith[a];
            if (dipAB.peaceLockTurns > 0) {
                --dipAB.peaceLockTurns;
                syncTreatyCooldown(ctx.state, a, b, dipAB.peaceLockTurns);
            }
            if (dipBA.peaceLockTurns > 0) {
                --dipBA.peaceLockTurns;
                syncTreatyCooldown(ctx.state, b, a, dipBA.peaceLockTurns);
            }
            if ((a + b + turn) % 3 != 0) continue;
            if (dipAB.peaceLockTurns > 0) continue;

            const int strA = sumNationStrength(ctx.state, ctx.gameData, a);
            const int strB = sumNationStrength(ctx.state, ctx.gameData, b);
            const bool atWar = CombatSystem::isAtWar(ctx.state, static_cast<uint8_t>(a), static_cast<uint8_t>(b));

            if (atWar) {
                if (strA < 4 || strB < 4 || ctx.rng.chance(25)) {
                    CombatSystem::setWar(ctx.state, static_cast<uint8_t>(a), static_cast<uint8_t>(b), false);
                    CombatSystem::setPeaceTreaty(ctx.state, static_cast<uint8_t>(a), static_cast<uint8_t>(b), true);
                    dipAB.peaceLockTurns = cooldown;
                    dipBA.peaceLockTurns = cooldown;
                    syncTreatyCooldown(ctx.state, a, b, cooldown);
                    syncTreatyCooldown(ctx.state, b, a, cooldown);

                    AIDiplomacyPrompt p;
                    p.kind = AIDiplomacyPromptKind::EuropeanAudience;
                    p.dialogName = "SIGNTREATY";
                    p.actorNation = a;
                    p.targetNation = b;
                    p.advisorAsset = "MSS2.SS";
                    p.stringTokens = {
                        getNationalityName(ctx.gameData, a),
                        getNationalityName(ctx.gameData, b)
                    };
                    ctx.report.prompts.push_back(p);
                    ctx.eventSink.onDiplomacyPrompt(p);
                }
            } else if (countNationColonies(ctx.state, a) > 0 && countNationColonies(ctx.state, b) > 0) {
                const auto& leaders = ctx.gameData.getLeaders();
                const int aggA = (a < static_cast<int>(leaders.size())) ? leaders[a].aggressive : 0;
                const int aggB = (b < static_cast<int>(leaders.size())) ? leaders[b].aggressive : 0;
                const bool aWilling = isWillingToFight(ctx, a, b, aggA, true, 1.0f);
                const bool bWilling = isWillingToFight(ctx, b, a, aggB, true, 1.0f);
                if ((aWilling || bWilling) && ctx.rng.chance(20)) {
                    const int aggressor = aWilling ? a : b;
                    const int defender = aWilling ? b : a;
                    if (CombatSystem::hasPeaceTreaty(ctx.state, static_cast<uint8_t>(a), static_cast<uint8_t>(b))) {
                        CombatSystem::setPeaceTreaty(ctx.state, static_cast<uint8_t>(a), static_cast<uint8_t>(b), false);
                        dipAB.peaceLockTurns = 3;
                        dipBA.peaceLockTurns = 3;
                        syncTreatyCooldown(ctx.state, a, b, 3);
                        syncTreatyCooldown(ctx.state, b, a, 3);

                        AIDiplomacyPrompt p;
                        p.kind = AIDiplomacyPromptKind::EuropeanAudience;
                        p.dialogName = "CANCELPEACE";
                        p.actorNation = aggressor;
                        p.targetNation = defender;
                        p.advisorAsset = "MSS2.SS";
                        p.stringTokens = {
                            getNationalityName(ctx.gameData, aggressor),
                            getNationalityName(ctx.gameData, defender)
                        };
                        ctx.report.prompts.push_back(p);
                        ctx.eventSink.onDiplomacyPrompt(p);
                    } else {
                        CombatSystem::setWar(ctx.state, static_cast<uint8_t>(a), static_cast<uint8_t>(b), true);
                        dipAB.peaceLockTurns = cooldown;
                        dipBA.peaceLockTurns = cooldown;
                        syncTreatyCooldown(ctx.state, a, b, cooldown);
                        syncTreatyCooldown(ctx.state, b, a, cooldown);

                        AIDiplomacyPrompt p;
                        p.kind = AIDiplomacyPromptKind::EuropeanAudience;
                        p.dialogName = "DECLAREWAR";
                        p.actorNation = aggressor;
                        p.targetNation = defender;
                        p.advisorAsset = "MSS2.SS";
                        p.stringTokens = {
                            getNationalityName(ctx.gameData, aggressor),
                            getNationalityName(ctx.gameData, defender)
                        };
                        ctx.report.prompts.push_back(p);
                        ctx.eventSink.onDiplomacyPrompt(p);
                    }
                }
            }
        }
    }
}

void ClassicDiplomacyStrategy::evaluateKingsForeignWars(AIContext& ctx) const {
    if (ctx.state.isRevolution()) return;
    const int human = ctx.state.getHumanPlayerIndex();
    if (human < 0 || human >= 4) return;
    if (ctx.state.hasFoundingFather(static_cast<uint8_t>(human),
                                    Colonize::FoundingFatherId::BenjaminFranklin)) {
        return;
    }

    auto& cd = ctx.blackboard.nations[human].kingTaxCooldown;
    if (cd > 0) {
        --cd;
        return;
    }

    // OVL04:5896 earliest turn check: (difficulty + 2) * turn >= 800
    const int diff = std::clamp(static_cast<int>(ctx.state.getDifficulty()), 0, 4);
    if ((diff + 2) * static_cast<int>(ctx.state.getTurn()) < 800) {
        return;
    }

    int warCount = 0;
    int peaceCount = 0;
    for (int n = 0; n < 4; ++n) {
        if (n == human || ctx.state.getPlayerControl(n) != Colonize::PlayerControl::AI) continue;
        if (CombatSystem::isAtWar(ctx.state, static_cast<uint8_t>(human), static_cast<uint8_t>(n))) {
            ++warCount;
        } else if (ctx.blackboard.nations[n].diplomacyWith[human].firstContactDone) {
            ++peaceCount;
        }
    }
    const int maxRoll = std::max(1, ((warCount + 2) * 2 - peaceCount) * 20);
    if (ctx.rng.nextInt(0, maxRoll) > diff) {
        return;
    }

    const int ourPop = sumNationPopulation(ctx.state, human);

    for (int other = 0; other < 4; ++other) {
        if (other == human || ctx.state.getPlayerControl(other) != Colonize::PlayerControl::AI) continue;
        if (isIndependentNation(ctx.state, other)) continue;
        if (CombatSystem::isAtWar(ctx.state, static_cast<uint8_t>(human), static_cast<uint8_t>(other))) continue;
        if (!ctx.blackboard.nations[other].diplomacyWith[human].firstContactDone) continue;

        cd = 25;
        CombatSystem::setWar(ctx.state, static_cast<uint8_t>(human), static_cast<uint8_t>(other), true);
        CombatSystem::setPeaceTreaty(ctx.state, static_cast<uint8_t>(human), static_cast<uint8_t>(other), false);

        const int rivalPop = sumNationPopulation(ctx.state, other);
        const int popDiff = std::max(0, rivalPop - ourPop);
        const int goldGrant = std::min((5 - diff) * 500, (diff + 1) * 100 + 25 * popDiff);
        const int veteranCount = std::min(std::max(1, 6 - diff), 1 + popDiff / 8);
        const auto hEnum = static_cast<Colonize::Nation>(human);
        ctx.state.setGold(hEnum, ctx.state.getGold(hEnum) + static_cast<uint32_t>(goldGrant));

        // Deliver royal veteran soldiers to human's Europe dock
        for (int s = 0; s < veteranCount && ctx.state.canCreateUnit(); ++s) {
            Colonize::UnitData vet{};
            vet.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
            vet.profession = static_cast<uint8_t>(Colonize::Profession::VeteranSoldier);
            vet.owner = static_cast<uint8_t>(human);
            vet.homeSettlementIdx = -1;
            vet.setEuropeTransitState(Colonize::EuropeTransitState::InEurope, static_cast<uint8_t>(human));
            Colonize::UnitData::initDosDefaults(vet, static_cast<uint16_t>(ctx.state.getTurn()));
            ctx.state.addUnit(vet);
        }

        AIDiplomacyPrompt p;
        p.kind = AIDiplomacyPromptKind::KingForeignWarDecree;
        p.dialogName = "KINGNEWWAR";
        p.actorNation = other;
        p.targetNation = human;
        p.goldAmount = goldGrant;
        p.advisorAsset = "KING.SS";
        p.stringTokens = {
            getNationalityName(ctx.gameData, human),
            getPlayerLeaderName(ctx.state, ctx.gameData, human),
            getNationalityName(ctx.gameData, other)
        };
        p.numberTokens = {goldGrant, veteranCount};
        ctx.report.prompts.push_back(p);
        ctx.eventSink.onDiplomacyPrompt(p);
        break;
    }
}

void ClassicDiplomacyStrategy::evaluateSpanishSuccession(AIContext& ctx) const {
    const int human = ctx.state.getHumanPlayerIndex();
    if (human < 0 || human >= 4) return;
    if (ctx.state.getHeader().kingRefNation >= 0 ||
        ctx.blackboard.nations[human].spanishSuccessionHandled) return;

    const int humanSol = ctx.state.calculateRebelSentiment(static_cast<Colonize::Nation>(human));
    const int humanColonies = countNationColonies(ctx.state, human);
    if (humanSol < 50 || humanColonies < 3) return;

    int weakestAI = -1, weakestScore = std::numeric_limits<int>::max();
    int strongestAI = -1, strongestScore = -1;
    int activeAICount = 0;

    for (int n = 0; n < 4; ++n) {
        if (n == human || ctx.state.getPlayerControl(n) != Colonize::PlayerControl::AI) continue;
        ++activeAICount;
        // OVL06:0d3c weighted score: 3 * militaryStrength + 2 * colonies + totalPopulation
        int score = 3 * sumNationStrength(ctx.state, ctx.gameData, n) +
                    2 * countNationColonies(ctx.state, n) +
                    sumNationPopulation(ctx.state, n);
        if (score < weakestScore) {
            weakestScore = score;
            weakestAI = n;
        }
        if (score > strongestScore) {
            strongestScore = score;
            strongestAI = n;
        }
    }

    if (activeAICount < 2 || weakestAI < 0 || strongestAI < 0 || weakestAI == strongestAI) {
        return;
    }

    // Transfer all colonies (resetting rebel dividend/divisor), units, and Native missions (OVL06:0d3c)
    for (auto& col : ctx.state.getColonies()) {
        if (static_cast<int>(col.nation) == weakestAI) {
            col.nation = static_cast<uint8_t>(strongestAI);
            col.rebelDividend = 0;
            col.rebelDivisor = static_cast<uint32_t>(std::max<int>(1, col.population) * 100);
        }
    }
    for (auto& u : ctx.state.getUnits()) {
        if (u.type != 0xFF && static_cast<int>(u.owner) == weakestAI) {
            u.owner = static_cast<uint8_t>(strongestAI);
            if (u.isInEuropeOrTransit()) {
                u.setEuropeTransitState(u.getEuropeTransitState(), static_cast<uint8_t>(strongestAI));
            }
        }
    }
    const uint8_t weakMask = static_cast<uint8_t>(0x10u << weakestAI);
    const uint8_t strongMask = static_cast<uint8_t>(0x10u << strongestAI);
    const int mapW = ctx.state.getMapWidth();
    const int mapH = ctx.state.getMapHeight();
    for (int ty = 0; ty < mapH; ++ty) {
        for (int tx = 0; tx < mapW; ++tx) {
            auto t2 = ctx.state.getTile(2, tx, ty);
            if (((t2.full >> 4) & 0x0F) == static_cast<uint8_t>(weakestAI)) {
                t2.full = static_cast<uint8_t>((t2.full & 0x0Fu) | (static_cast<uint8_t>(strongestAI) << 4));
                ctx.state.setTile(2, tx, ty, t2);
            }
            auto t3 = ctx.state.getTile(3, tx, ty);
            if ((t3.full & weakMask) != 0) {
                t3.full = static_cast<uint8_t>((t3.full & ~weakMask) | strongMask);
                ctx.state.setTile(3, tx, ty, t3);
            }
        }
    }
    for (auto& v : ctx.state.getTribes()) {
        if (v.mission >= 0 && (v.mission & 0x0F) == weakestAI) {
            const uint8_t jesuitBit = static_cast<uint8_t>(v.mission) & 0x10;
            v.mission = static_cast<int8_t>(static_cast<uint8_t>(strongestAI) | jesuitBit);
        }
    }
    ctx.state.setPlayerControl(weakestAI, Colonize::PlayerControl::Withdrawn);
    ctx.state.getHeader().kingRefNation = static_cast<int16_t>(weakestAI);
    ctx.blackboard.nations[human].spanishSuccessionHandled = true;

    AIDiplomacyPrompt p;
    p.kind = AIDiplomacyPromptKind::SpanishSuccession;
    p.dialogName = "SUCCESSION";
    p.actorNation = weakestAI;
    p.targetNation = strongestAI;
    p.advisorAsset = "MSS2.SS";
    p.stringTokens = {
        getCountryName(ctx.gameData, weakestAI),
        getRegionName(ctx.gameData, weakestAI),
        getNationalityName(ctx.gameData, strongestAI),
        getNationalityName(ctx.gameData, weakestAI)
    };
    ctx.report.prompts.push_back(p);
    ctx.eventSink.onDiplomacyPrompt(p);
}

void ClassicDiplomacyStrategy::evaluateAIDeclarationOfIndependence(AIContext& ctx, int aiNation) const {
    if (isIndependentNation(ctx.state, aiNation)) return;
    if (ctx.blackboard.nations[aiNation].independenceAnnounced) return;

    const int totalPop = sumNationPopulation(ctx.state, aiNation);
    if (totalPop < 4 || countNationColonies(ctx.state, aiNation) < 2) return;

    // OVL03:1e64 (0x2f608..0x2f831): requiredRebels = (8 - difficulty) * 10 (Discoverer 80..Viceroy 40)
    const int diff = std::clamp(static_cast<int>(ctx.state.getDifficulty()), 0, 4);
    const int solPct = ctx.state.calculateRebelSentiment(static_cast<Colonize::Nation>(aiNation));
    const int aiRebels = std::min(100, (totalPop * solPct) / 100);
    const int requiredRebels = (8 - diff) * 10;
    auto& nState = ctx.blackboard.nations[aiNation];

    if (aiRebels >= requiredRebels) {
        ctx.state.getNation(aiNation).nationFlags |= Colonize::kNationFlagIndependent;
        nState.independenceAnnounced = true;
        nState.lastReportedRebels = aiRebels;

        // New republic makes peace with all European nations
        for (int other = 0; other < 4; ++other) {
            if (other != aiNation) {
                CombatSystem::setWar(ctx.state, static_cast<uint8_t>(aiNation), static_cast<uint8_t>(other), false);
            }
        }

        const auto* cInfo = ctx.gameData.getCountryByIndex(aiNation);
        const std::string indName = (cInfo && !cInfo->independentName.empty())
                                        ? cInfo->independentName
                                        : getRegionName(ctx.gameData, aiNation);
        const std::string oldCountry = getCountryName(ctx.gameData, aiNation);

        std::strncpy(ctx.state.getPlayer(aiNation).country, indName.c_str(), 23);
        ctx.state.getPlayer(aiNation).country[23] = '\0';

        AIDiplomacyPrompt p;
        p.kind = AIDiplomacyPromptKind::RivalIndependenceEvent;
        p.dialogName = "OTHERGRANTED";
        p.actorNation = aiNation;
        p.targetNation = ctx.state.getHumanPlayerIndex();
        p.advisorAsset = "MSS2.SS";
        p.stringTokens = {
            oldCountry,
            getRegionName(ctx.gameData, aiNation),
            getPlayerLeaderName(ctx.state, ctx.gameData, aiNation),
            indName
        };
        ctx.report.prompts.push_back(p);
        ctx.eventSink.onDiplomacyPrompt(p);
    } else if (aiRebels >= requiredRebels - 20 && aiRebels > nState.lastReportedRebels) {
        nState.lastReportedRebels = aiRebels;
        AIDiplomacyPrompt p;
        p.kind = AIDiplomacyPromptKind::RivalIndependenceEvent;
        p.dialogName = "OTHERMIGHT";
        p.actorNation = aiNation;
        p.targetNation = ctx.state.getHumanPlayerIndex();
        p.advisorAsset = "MSS2.SS";
        p.stringTokens = {
            getCountryName(ctx.gameData, aiNation),
            getNationalityName(ctx.gameData, aiNation)
        };
        p.numberTokens = {aiRebels, totalPop, requiredRebels};
        ctx.report.prompts.push_back(p);
        ctx.eventSink.onDiplomacyPrompt(p);
    } else if (nState.lastReportedRebels > 0 && aiRebels + 5 < nState.lastReportedRebels) {
        nState.lastReportedRebels = aiRebels;
        AIDiplomacyPrompt p;
        p.kind = AIDiplomacyPromptKind::RivalIndependenceEvent;
        p.dialogName = "OTHERLESS";
        p.actorNation = aiNation;
        p.targetNation = ctx.state.getHumanPlayerIndex();
        p.advisorAsset = "MSS2.SS";
        p.stringTokens = {
            getCountryName(ctx.gameData, aiNation),
            getNationalityName(ctx.gameData, aiNation)
        };
        p.numberTokens = {aiRebels, totalPop, requiredRebels};
        ctx.report.prompts.push_back(p);
        ctx.eventSink.onDiplomacyPrompt(p);
    }
}

void ClassicDiplomacyStrategy::initiateEuropeanAudience(
    AIContext& ctx,
    int aiNation,
    int humanNation,
    const IEuropeanPersonality& personality
) {
    if (aiNation < 0 || aiNation >= 4 || humanNation < 0 || humanNation >= 4) return;
    const auto& prof = personality.getProfile();
    const bool atWar = CombatSystem::isAtWar(
        ctx.state, static_cast<uint8_t>(aiNation), static_cast<uint8_t>(humanNation));

    AIDiplomacyPrompt p;
    p.kind = AIDiplomacyPromptKind::EuropeanAudience;
    p.actorNation = aiNation;
    p.targetNation = humanNation;
    p.advisorAsset = getEuropeanDiplomatPortrait(aiNation);

    const bool needNewTreaty =
        atWar ||
        !CombatSystem::hasPeaceTreaty(
            ctx.state, static_cast<uint8_t>(aiNation), static_cast<uint8_t>(humanNation));
    if (needNewTreaty) {
        if (isIndependentNation(ctx.state, aiNation)) {
            p.dialogName = "PEACEUSA";
            p.stringTokens = {
                getCountryName(ctx.gameData, aiNation),
                getNationalityName(ctx.gameData, humanNation)
            };
        } else {
            p.dialogName = (prof.aggression >= 0) ? "PEACEMANLY" : "PEACEMEEK";
            p.stringTokens = {
                getNationalityName(ctx.gameData, humanNation),
                getNationalityName(ctx.gameData, aiNation)
            };
        }
    } else {
        p.dialogName = (prof.aggression >= 0) ? "OLDPEACEMANLY" : "OLDPEACEMEEK";
        p.stringTokens = {
            getNationalityName(ctx.gameData, humanNation),
            getNationalityName(ctx.gameData, aiNation),
            getNationalityName(ctx.gameData, humanNation),
            getPlayerLeaderName(ctx.state, ctx.gameData, humanNation)
        };
    }

    const int treatyCooldown = computeDosPeaceCooldown(ctx.state, humanNation);
    const int aggression = prof.aggression;
    const bool useDosFormula = prof.useDosWarReadinessFormula;
    const float warThreshold = prof.warReadinessThreshold;
    const bool isInd = isIndependentNation(ctx.state, aiNation);
    const std::string peaceDialogTag = p.dialogName;

    p.onResponse = [&state = ctx.state, &gd = ctx.gameData, &bb = ctx.blackboard,
                    treatyCooldown, aiNation, humanNation, aggression, useDosFormula, warThreshold, isInd, atWar,
                    peaceDialogTag](int optionIndex) {
        auto& dipRef = bb.nations[aiNation].diplomacyWith[humanNation];
        const auto aEnum = static_cast<Colonize::Nation>(aiNation);
        const auto hEnum = static_cast<Colonize::Nation>(humanNation);
        // Option 0: Accept / preserve peace treaty ("Go in peace")
        // Option 1: Demand withdrawal of forces ("First you must withdraw...")
        // Option 2: Threaten / demand tribute ("How much do you value your worthless lives...")
        // Option 3: Propose war alliance / trade agreement ("We suggest an alliance.")
        if (optionIndex == 0) {
            CombatSystem::setWar(state, static_cast<uint8_t>(aiNation), static_cast<uint8_t>(humanNation), false);
            CombatSystem::setPeaceTreaty(state, static_cast<uint8_t>(aiNation), static_cast<uint8_t>(humanNation), true);
            dipRef.ceasefireActive = true;
            dipRef.peaceLockTurns = treatyCooldown;
            syncTreatyCooldown(state, aiNation, humanNation, dipRef.peaceLockTurns);
            dipRef.lastOutcomeDialog = peaceDialogTag;
        } else if (optionIndex == 1) {
            const auto adjUnits = collectAdjacentLandMilitaryUnits(state, gd, aiNation, humanNation);
            if (adjUnits.empty()) {
                dipRef.lastOutcomeDialog = "NOTHINGWITHDRAW";
                return;
            }
            const int aiStr = std::max(0, sumNationStrength(state, gd, aiNation));
            const int huStr = std::max(1, sumNationStrength(state, gd, humanNation));
            const int wars = countActiveEuropeanWars(state, aiNation);
            const bool refuses = useDosFormula
                ? (((aiStr * 4) / huStr) >= std::max(1, wars + 4 - aggression))
                : (static_cast<float>(aiStr) >= static_cast<float>(huStr) * warThreshold);
            if (atWar && refuses) {
                dipRef.lastOutcomeDialog = "NOTWITHDRAW";
                return;
            }
            for (int uIdx : adjUnits) {
                if (auto* u = state.getUnit(uIdx)) {
                    if (u->owner == static_cast<uint8_t>(aiNation)) {
                        const int oldX = static_cast<int>(u->x);
                        const int oldY = static_cast<int>(u->y);
                        const bool wasOnMap = !u->isInEuropeOrTransit();
                        MovementSystem::unlinkUnitFromTransportChain(state, uIdx);
                        u->setEuropeTransitState(Colonize::EuropeTransitState::InEurope, static_cast<uint8_t>(aiNation));
                        u->order = static_cast<uint8_t>(Colonize::UnitOrder::None);
                        if (wasOnMap) {
                            state.updateUnitLayer1Bit(oldX, oldY);
                        }
                    }
                }
            }
            dipRef.peaceLockTurns = treatyCooldown;
            syncTreatyCooldown(state, aiNation, humanNation, dipRef.peaceLockTurns);
            dipRef.lastOutcomeDialog = "WITHDRAW";
        } else if (optionIndex == 2) {
            const int aiStr = std::max(0, sumNationStrength(state, gd, aiNation));
            const int rawHuStr = sumNationStrength(state, gd, humanNation);
            const uint32_t aiGold = state.getGold(aEnum);
            if (!atWar && rawHuStr > 0 && aiStr * 2 <= rawHuStr && aiGold >= 100) {
                const int gift = std::clamp(static_cast<int>(aiGold / 5), 50, 1000);
                state.setGold(aEnum, aiGold - static_cast<uint32_t>(gift));
                state.setGold(hEnum, state.getGold(hEnum) + static_cast<uint32_t>(gift));
                CombatSystem::setWar(state, static_cast<uint8_t>(aiNation), static_cast<uint8_t>(humanNation), false);
                CombatSystem::setPeaceTreaty(state, static_cast<uint8_t>(aiNation), static_cast<uint8_t>(humanNation), true);
                dipRef.ceasefireActive = true;
                dipRef.peaceLockTurns = treatyCooldown;
                syncTreatyCooldown(state, aiNation, humanNation, dipRef.peaceLockTurns);
                dipRef.lastOutcomeDialog = "GIFTS";
            } else {
                CombatSystem::setWar(state, static_cast<uint8_t>(aiNation), static_cast<uint8_t>(humanNation), true);
                CombatSystem::setPeaceTreaty(state, static_cast<uint8_t>(aiNation), static_cast<uint8_t>(humanNation), false);
                dipRef.hostileScore = 100;
                dipRef.peaceLockTurns = 0;
                syncTreatyCooldown(state, aiNation, humanNation, 0);
                dipRef.hasGrudge = true;
                dipRef.lastOutcomeDialog = (!isInd && aggression >= 0 && !atWar) ? "WARMANLY" : "THREATS";
            }
        } else if (optionIndex == 3) {
            CombatSystem::setWar(state, static_cast<uint8_t>(aiNation), static_cast<uint8_t>(humanNation), false);
            CombatSystem::setPeaceTreaty(state, static_cast<uint8_t>(aiNation), static_cast<uint8_t>(humanNation), true);
            dipRef.ceasefireActive = true;
            dipRef.peaceLockTurns = treatyCooldown;
            syncTreatyCooldown(state, aiNation, humanNation, dipRef.peaceLockTurns);
            dipRef.tradeAgreement = true;
            dipRef.reputation = std::min(100, dipRef.reputation + 15);

            // Identify best third-party war target for MS-DOS @SMITEEUROPE / @SMITEINDIANS mercenary alliance
            int candidateTarget = -1;
            int alreadyAtWarTarget = -1;
            for (int n = 0; n < 4; ++n) {
                if (n == aiNation || n == humanNation) continue;
                if (state.getPlayerControl(n) != Colonize::PlayerControl::AI) continue;
                if (!bb.nations[aiNation].diplomacyWith[n].firstContactDone && countNationColonies(state, n) == 0) continue;
                if (CombatSystem::isAtWar(state, static_cast<uint8_t>(aiNation), static_cast<uint8_t>(n))) {
                    if (alreadyAtWarTarget < 0) alreadyAtWarTarget = n;
                } else {
                    candidateTarget = n;
                    if (CombatSystem::isAtWar(state, static_cast<uint8_t>(humanNation), static_cast<uint8_t>(n))) break;
                }
            }
            if (candidateTarget < 0) {
                for (int t = 0; t < 8; ++t) {
                    bool hasVillage = false;
                    for (const auto& v : state.getTribes()) {
                        if (static_cast<int>(NativeSystem::getNormalizedNation(v.nation)) == t && v.population > 0) {
                            hasVillage = true;
                            break;
                        }
                    }
                    if (!hasVillage) continue;
                    const uint8_t tribeNat = static_cast<uint8_t>(4 + t);
                    if (CombatSystem::isAtWar(state, static_cast<uint8_t>(aiNation), tribeNat)) {
                        if (alreadyAtWarTarget < 0) alreadyAtWarTarget = tribeNat;
                    } else {
                        candidateTarget = tribeNat;
                        break;
                    }
                }
            }

            if (candidateTarget < 0) {
                dipRef.pendingMercenaryTarget = -1;
                dipRef.pendingMercenaryCost = 0;
                dipRef.lastOutcomeDialog = (alreadyAtWarTarget >= 0) ? "ALREADYSMITE" : "NOCONTACT";
            } else {
                const uint32_t humanGold = state.getGold(hEnum);
                const int mercCost = std::clamp(static_cast<int>((humanGold / 100) * 50), 500, 10000);
                if (humanGold < static_cast<uint32_t>(mercCost)) {
                    dipRef.pendingMercenaryTarget = -1;
                    dipRef.pendingMercenaryCost = 0;
                    dipRef.lastOutcomeDialog = "UNFORTUNATE";
                } else {
                    // Execute DOS mercenary contract payment + war declaration
                    state.setGold(hEnum, humanGold - static_cast<uint32_t>(mercCost));
                    state.setGold(aEnum, state.getGold(aEnum) + static_cast<uint32_t>(mercCost));
                    CombatSystem::setWar(state, static_cast<uint8_t>(aiNation), static_cast<uint8_t>(candidateTarget), true);
                    CombatSystem::setPeaceTreaty(state, static_cast<uint8_t>(aiNation), static_cast<uint8_t>(candidateTarget), false);
                    dipRef.pendingMercenaryTarget = candidateTarget;
                    dipRef.pendingMercenaryCost = mercCost;
                    dipRef.lastOutcomeDialog = (candidateTarget < 4) ? "SMITEEUROPE" : "SMITEINDIANS";
                }
            }
        }
    };

    ctx.report.prompts.push_back(p);
    ctx.eventSink.onDiplomacyPrompt(p);
}

void ClassicDiplomacyStrategy::resolveScoutColonyEntry(
    AIContext& ctx,
    int unitIndex,
    int colonyIndex
) {
    const auto* col = ctx.state.getColony(colonyIndex);
    const auto* u = ctx.state.getUnit(unitIndex);
    if (!col || !u || col->nation >= 4 || u->owner >= Colonize::NUM_NATIONS) return;

    const int aiNation = static_cast<int>(col->nation);
    const int humanNation = static_cast<int>(u->owner);

    AIDiplomacyPrompt p;
    p.kind = AIDiplomacyPromptKind::EuropeanTradeVisit;
    p.dialogName = "SCOUTCOLONY";
    p.dismissOptionIndex = 3;
    p.actorNation = aiNation;
    p.targetNation = humanNation;
    p.colonyIndex = colonyIndex;
    p.unitIndex = unitIndex;
    p.advisorAsset = "MSS3.SS";
    p.stringTokens = {col->name};

    // Options from @SCOUTCOLONY: 0=Meet With Mayor, 1=Infiltrate Colony, 2=Attack Colony, 3=Nothing
    p.onResponse = [&state = ctx.state, &gd = ctx.gameData, &bb = ctx.blackboard, &rng = ctx.rng,
                    aiNation, humanNation, unitIndex, colonyIndex](int opt) {
        auto& dipRef = bb.nations[aiNation].diplomacyWith[humanNation];
        if (opt == 0) {
            if (state.isRevolution()) {
                dipRef.lastOutcomeDialog = "NOMAYORSDURINGREV";
            } else {
                const bool atWarNow = CombatSystem::isAtWar(
                    state, static_cast<uint8_t>(aiNation), static_cast<uint8_t>(humanNation));
                const auto& leaders = gd.getLeaders();
                const bool agg = (aiNation < static_cast<int>(leaders.size())) ? (leaders[aiNation].aggressive >= 0) : true;
                dipRef.lastOutcomeDialog = atWarNow
                    ? (isIndependentNation(state, aiNation) ? "PEACEUSA" : (agg ? "PEACEMANLY" : "PEACEMEEK"))
                    : (agg ? "OLDPEACEMANLY" : "OLDPEACEMEEK");
            }
            if (auto* unit = state.getUnit(unitIndex)) {
                unit->moves = 255;
            }
        } else if (opt == 1) {
            auto* colMut = state.getColony(colonyIndex);
            auto* scout = state.getUnit(unitIndex);
            if (!colMut || !scout) return;

            const int colX = colMut->x;
            const int colY = colMut->y;
            const int fort = Colony::getBuildingTier(colMut->buildings.stockade);
            const bool seasoned = (scout->profession == static_cast<uint8_t>(Colonize::Profession::SeasonedScout));
            const int captureThreshold = (fort + 6) * (seasoned ? 1 : 2);
            const int roll = rng.nextInt(1, 36);

            if (roll <= captureThreshold) {
                colMut->stock[static_cast<int>(Colonize::CargoType::Horses)] =
                    static_cast<int16_t>(colMut->stock[static_cast<int>(Colonize::CargoType::Horses)] + 50);
                state.removeUnit(unitIndex);
                dipRef.lastOutcomeDialog = "LOSTOURSCOUTS";
            } else {
                if (humanNation >= 0 && humanNation < Colonize::NUM_NATIONS) {
                    colMut->seenPopulation[humanNation] = colMut->population;
                    colMut->seenFortLevel[humanNation] = static_cast<uint8_t>(fort);
                }
                for (int dy = -1; dy <= 1; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        const int tx = colX + dx;
                        const int ty = colY + dy;
                        if (tx >= 0 && tx < state.getMapWidth() && ty >= 0 && ty < state.getMapHeight()) {
                            FogOfWarSystem::revealTile(state, humanNation, tx, ty);
                        }
                    }
                }
                if (auto* unit = state.getUnit(unitIndex)) {
                    unit->moves = 255;
                }
                dipRef.lastOutcomeDialog.clear();
            }
        } else if (opt == 2) {
            if (state.isRevolution()) {
                dipRef.lastOutcomeDialog = "NOWARSDURINGREV";
            } else {
                CombatSystem::setWar(state, static_cast<uint8_t>(humanNation), static_cast<uint8_t>(aiNation), true);
                CombatSystem::setPeaceTreaty(state, static_cast<uint8_t>(humanNation), static_cast<uint8_t>(aiNation), false);
            }
            if (auto* unit = state.getUnit(unitIndex)) {
                unit->moves = 255;
            }
        } else {
            if (auto* unit = state.getUnit(unitIndex)) {
                unit->moves = 255;
            }
        }
    };

    ctx.report.prompts.push_back(p);
    ctx.eventSink.onDiplomacyPrompt(p);
}

void ClassicDiplomacyStrategy::resolveMerchantColonyEntry(
    AIContext& ctx,
    int unitIndex,
    int colonyIndex
) {
    const auto* col = ctx.state.getColony(colonyIndex);
    auto* u = ctx.state.getUnit(unitIndex);
    if (!col || !u || col->nation >= 4 || u->owner >= Colonize::NUM_NATIONS) return;

    const int aiNation = static_cast<int>(col->nation);
    const int humanNation = static_cast<int>(u->owner);

    const bool atWar = CombatSystem::isAtWar(
        ctx.state, static_cast<uint8_t>(humanNation), static_cast<uint8_t>(aiNation));
    const bool firstContact = ctx.blackboard.nations[aiNation].diplomacyWith[humanNation].firstContactDone;

    if (atWar || !firstContact) {
        AIDiplomacyPrompt blocked;
        blocked.kind = AIDiplomacyPromptKind::EuropeanTradeVisit;
        blocked.dialogName = "TRADEATWAR";
        blocked.actorNation = aiNation;
        blocked.targetNation = humanNation;
        blocked.colonyIndex = colonyIndex;
        blocked.unitIndex = unitIndex;
        blocked.advisorAsset = "MSS1.SS";
        ctx.report.prompts.push_back(blocked);
        ctx.eventSink.onDiplomacyPrompt(blocked);
        return;
    }

    // Check Mercantilism restriction unless human recruited Jan de Witt or AI declared independence
    const bool hasJanDeWitt = ctx.state.hasFoundingFather(
        static_cast<uint8_t>(humanNation),
        Colonize::FoundingFatherId::JanDeWitt);
    if (!isIndependentNation(ctx.state, aiNation) && !hasJanDeWitt) {
        AIDiplomacyPrompt blocked;
        blocked.kind = AIDiplomacyPromptKind::EuropeanTradeVisit;
        blocked.dialogName = "TRADEMERCANTILISM";
        blocked.actorNation = aiNation;
        blocked.targetNation = humanNation;
        blocked.colonyIndex = colonyIndex;
        blocked.unitIndex = unitIndex;
        blocked.advisorAsset = "MSS2.SS";
        blocked.stringTokens = {getCountryName(ctx.gameData, aiNation)};
        ctx.report.prompts.push_back(blocked);
        ctx.eventSink.onDiplomacyPrompt(blocked);
        return;
    }

    // Locate first carried cargo hold
    int offHold = -1;
    int offCargo = -1;
    int offAmt = 0;
    const int activeHolds = static_cast<int>(u->getActiveCommodityHoldCount());
    for (int hold = 0; hold < activeHolds; ++hold) {
        if (u->cargoHold[hold] > 0) {
            offHold = hold;
            offCargo = static_cast<int>(u->getCargoItem(hold));
            offAmt = static_cast<int>(u->cargoHold[hold]);
            break;
        }
    }
    if (offHold < 0 || offAmt <= 0) {
        AIDiplomacyPrompt empty;
        empty.kind = AIDiplomacyPromptKind::EuropeanTradeVisit;
        empty.dialogName = "TRADENOCARGO";
        empty.actorNation = aiNation;
        empty.targetNation = humanNation;
        empty.colonyIndex = colonyIndex;
        empty.unitIndex = unitIndex;
        empty.advisorAsset = "MSS2.SS";
        ctx.report.prompts.push_back(empty);
        ctx.eventSink.onDiplomacyPrompt(empty);
        return;
    }

    const auto* offInfo = ctx.gameData.getCargoByIndex(offCargo);
    const std::string offName = offInfo ? offInfo->name : "Cargo";

    // Appraise foreign colony warehouse stock (10..100 tons available, colony wants offered cargo if stock < 100)
    int retCargo = -1;
    int retAmt = 0;
    int bestRetScore = 0;
    if (col->stock[offCargo] < 100) {
        for (int c = 1; c < 16; ++c) {
            if (c == offCargo) continue;
            const auto* cInfo = ctx.gameData.getCargoByIndex(c);
            if (!cInfo || !cInfo->tradeable) continue;
            const int avail = static_cast<int>(col->stock[c]);
            if (avail >= 10 && avail <= 100) {
                const int bid = std::max(1, TradeRouteSystem::getEuroBidPrice(
                    ctx.state, static_cast<Colonize::Nation>(aiNation), static_cast<Colonize::CargoType>(c)));
                const int score = avail * bid;
                if (score > bestRetScore) {
                    bestRetScore = score;
                    retCargo = c;
                    retAmt = std::min(100, avail);
                }
            }
        }
    }

    if (retCargo < 0) {
        AIDiplomacyPrompt unwanted;
        unwanted.kind = AIDiplomacyPromptKind::EuropeanTradeVisit;
        unwanted.dialogName = "TRADENOWANT";
        unwanted.actorNation = aiNation;
        unwanted.targetNation = humanNation;
        unwanted.colonyIndex = colonyIndex;
        unwanted.unitIndex = unitIndex;
        unwanted.cargoType = offCargo;
        unwanted.cargoAmount = offAmt;
        unwanted.advisorAsset = "MSS2.SS";
        unwanted.numberTokens = {offAmt};
        unwanted.stringTokens = {offName};
        ctx.report.prompts.push_back(unwanted);
        ctx.eventSink.onDiplomacyPrompt(unwanted);
        return;
    }

    const auto* retInfo = ctx.gameData.getCargoByIndex(retCargo);
    const std::string retName = retInfo ? retInfo->name : "Goods";
    const int offBid = std::max(1, TradeRouteSystem::getEuroBidPrice(
        ctx.state, static_cast<Colonize::Nation>(aiNation), static_cast<Colonize::CargoType>(offCargo)));
    const int cashAlt = std::max(10, (offAmt * offBid * 3) / 4);

    AIDiplomacyPrompt offer;
    offer.kind = AIDiplomacyPromptKind::EuropeanTradeVisit;
    offer.dialogName = "TRADEWITH";
    offer.dismissOptionIndex = 2;
    offer.actorNation = aiNation;
    offer.targetNation = humanNation;
    offer.colonyIndex = colonyIndex;
    offer.unitIndex = unitIndex;
    offer.cargoType = offCargo;
    offer.cargoAmount = offAmt;
    offer.goldAmount = cashAlt;
    offer.advisorAsset = "MSS1.SS";
    offer.stringTokens = {retName, offName};
    offer.numberTokens = {retAmt, offAmt, cashAlt};

    // Options from @TRADEWITH: 0=Barter return cargo, 1=Accept cash offer, 2=Decline
    offer.onResponse = [&state = ctx.state, &gd = ctx.gameData,
                        aiNation, humanNation, unitIndex, colonyIndex, offHold, offCargo, offAmt, retCargo, retAmt, cashAlt](int opt) {
        auto* colMut = state.getColony(colonyIndex);
        auto* merch = state.getUnit(unitIndex);
        if (!colMut || !merch) return;
        int holdSlot = (offHold >= 0 && offHold < merch->getActiveCommodityHoldCount() &&
                        merch->getCargoItem(offHold) == static_cast<uint8_t>(offCargo))
                           ? offHold
                           : -1;
        if (holdSlot < 0) {
            const int nHolds = static_cast<int>(merch->getActiveCommodityHoldCount());
            for (int h = 0; h < nHolds; ++h) {
                if (merch->cargoHold[h] > 0 && merch->getCargoItem(h) == static_cast<uint8_t>(offCargo)) {
                    holdSlot = h;
                    break;
                }
            }
        }
        if (holdSlot >= 0) {
            if (opt == 0) {
                colMut->stock[offCargo] = static_cast<int16_t>(colMut->stock[offCargo] + offAmt);
                colMut->stock[retCargo] = static_cast<int16_t>(std::max(0, static_cast<int>(colMut->stock[retCargo]) - retAmt));
                merch->setCargoItem(holdSlot, static_cast<uint8_t>(retCargo));
                merch->cargoHold[holdSlot] = static_cast<uint8_t>(retAmt);
                MovementSystem::recalculateHoldsOccupied(state, gd, unitIndex);
            } else if (opt == 1) {
                colMut->stock[offCargo] = static_cast<int16_t>(colMut->stock[offCargo] + offAmt);
                merch->removeCommodityHoldSlot(holdSlot);
                MovementSystem::recalculateHoldsOccupied(state, gd, unitIndex);
                const auto aiEnum = static_cast<Colonize::Nation>(aiNation);
                const auto hEnum = static_cast<Colonize::Nation>(humanNation);
                const uint32_t aiGold = state.getGold(aiEnum);
                const uint32_t paidGold = std::min<uint32_t>(aiGold, static_cast<uint32_t>(std::max(0, cashAlt)));
                state.setGold(aiEnum, aiGold - paidGold);
                state.setGold(hEnum, state.getGold(hEnum) + paidGold);
            }
        }
        merch->moves = 255;
    };

    ctx.report.prompts.push_back(offer);
    ctx.eventSink.onDiplomacyPrompt(offer);
}

} // namespace Viceroy::AI
