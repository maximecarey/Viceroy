#include "game/NativeSystem.h"
#include "game/FogOfWarSystem.h"
#include "game/UnitActionSystem.h"
#include "game/CongressSystem.h"
#include "game/MovementSystem.h"
#include "models/Colony.h"
#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace Viceroy {

// =============================================================================
// 1. Village & Tribal Identification
// =============================================================================

const Colonize::TribeData* NativeSystem::getVillageAt(const GameState& state, int x, int y) {
    return state.getTribeAt(x, y);
}

int NativeSystem::getVillageIndexAt(const GameState& state, int x, int y) {
    return state.getTribeIndexAt(x, y);
}

uint8_t NativeSystem::getNormalizedNation(uint8_t rawNation) {
    if (rawNation >= 4 && rawNation <= 11) {
        return rawNation - 4;
    }
    return (rawNation < 8) ? rawNation : 0;
}

int NativeSystem::octagonalDistance(int x1, int y1, int x2, int y2) {
    const int dx = std::abs(x1 - x2);
    const int dy = std::abs(y1 - y2);
    return std::max(dx, dy) + std::min(dx, dy) / 2;
}

int NativeSystem::getClaimRadius(uint8_t techLevel) {
    if (techLevel <= 1) return 1;
    if (techLevel == 2) return 2;
    return 3;
}

int NativeSystem::getIndianLandClaimTribe(const GameState& state,
                                          const Colonize::ColonyData& colony,
                                          int tileX, int tileY) {
    if (tileX < 0 || tileX >= state.getMapWidth() ||
        tileY < 0 || tileY >= state.getMapHeight()) {
        return -1;
    }

    const uint8_t l0 = state.getTile(0, tileX, tileY).full;
    if (Colonize::isWaterTile(l0)) {
        return -1;
    }

    if (state.hasFoundingFather(colony.nation, Colonize::FoundingFatherId::PeterMinuit)) {
        return -1;
    }

    const uint8_t l1 = state.getTile(1, tileX, tileY).full;
    if ((l1 & 0x10) != 0) {
        return -1;
    }

    const uint8_t colonyContinent = state.getTile(2, colony.x, colony.y).full & 0x0F;

    int bestDist = 9999;
    const Colonize::TribeData* bestVillage = nullptr;
    for (const auto& tribe : state.getTribes()) {
        if (tribe.population == 0) {
            continue;
        }
        const uint8_t tribeContinent = state.getTile(2, tribe.x, tribe.y).full & 0x0F;
        if (tribeContinent != colonyContinent) {
            continue;
        }
        const int dist = octagonalDistance(tileX, tileY, tribe.x, tribe.y);
        if (dist <= bestDist) {
            bestDist = dist;
            bestVillage = &tribe;
        }
    }

    if (!bestVillage) {
        return -1;
    }

    const uint8_t tribeIdx = getNormalizedNation(bestVillage->nation);
    if (tribeIdx >= Colonize::NUM_INDIAN_NATIONS) {
        return -1;
    }

    const auto* rel = state.getIndianRelations(tribeIdx);
    const uint8_t techLevel = rel ? rel->level : 0;
    if (bestDist > getClaimRadius(techLevel)) {
        return -1;
    }

    if (colony.nation < 4 && rel && (rel->meeting[colony.nation].met & 0x20) == 0) {
        return -1;
    }

    return static_cast<int>(tribeIdx);
}

bool NativeSystem::isTileBlockedForColonyTotem(const GameState& state,
                                               const Colonize::ColonyData& colony,
                                               int tileX, int tileY) {
    if (tileX < 0 || tileX >= state.getMapWidth() ||
        tileY < 0 || tileY >= state.getMapHeight()) {
        return true;
    }

    if (colony.nation < 4) {
        const uint8_t vis = state.getTile(3, tileX, tileY).full;
        if ((vis & (0x10 << colony.nation)) == 0) {
            return true;
        }
    }

    if (const auto* village = getVillageAt(state, tileX, tileY)) {
        if (village->population > 0) {
            return true;
        }
    }

    for (const auto& other : state.getColonies()) {
        if (other.x == colony.x && other.y == colony.y) {
            continue;
        }
        if (other.x == tileX && other.y == tileY) {
            return true;
        }
        const int dx = tileX - other.x;
        const int dy = tileY - other.y;
        if (std::abs(dx) <= 1 && std::abs(dy) <= 1) {
            const int slot = Colony::getTileIndexFromOffset(dx, dy);
            if (slot >= 0 && slot < 8 && other.tiles[slot] >= 0) {
                return true;
            }
        }
    }

    return false;
}

TribalAttitude NativeSystem::getAttitude(const GameState& state, uint8_t indianNation, uint8_t europeanNation) {
    uint8_t indNorm = getNormalizedNation(indianNation);
    if (indNorm >= Colonize::NUM_INDIAN_NATIONS || europeanNation >= 4) {
        return TribalAttitude::Content;
    }

    const auto* rel = state.getIndianRelations(indNorm);
    if (!rel) return TribalAttitude::Content;

    uint8_t aggr = rel->aggr[europeanNation].aggr;
    if (aggr >= 100) return TribalAttitude::War;
    if (aggr >= 70)  return TribalAttitude::Angry;
    if (aggr >= 40)  return TribalAttitude::Restless;
    if (aggr >= 20)  return TribalAttitude::Uneasy;
    return TribalAttitude::Content;
}

void NativeSystem::setAttitude(GameState& state, uint8_t indianNation, uint8_t europeanNation, TribalAttitude attitude) {
    uint8_t indNorm = getNormalizedNation(indianNation);
    if (indNorm >= Colonize::NUM_INDIAN_NATIONS || europeanNation >= 4) {
        return;
    }

    auto* rel = state.getIndianRelations(indNorm);
    if (!rel) return;

    uint8_t val = 0;
    switch (attitude) {
        case TribalAttitude::Content:  val = 0;   break;
        case TribalAttitude::Uneasy:   val = 25;  break;
        case TribalAttitude::Restless: val = 50;  break;
        case TribalAttitude::Angry:    val = 75;  break;
        case TribalAttitude::War:      val = 100; break;
    }
    rel->aggr[europeanNation].aggr = val;
}

std::string NativeSystem::getPortraitAsset(const GameState& state, int villageIndex, uint8_t playerNation) {
    const auto& tribes = state.getTribes();
    if (villageIndex < 0 || villageIndex >= static_cast<int>(tribes.size())) {
        return "IND0A0.SS";
    }

    uint8_t indNorm = getNormalizedNation(tribes[villageIndex].nation);
    return getPortraitAssetForTribe(state, indNorm, playerNation);
}

std::string NativeSystem::getPortraitAssetForTribe(const GameState& state, uint8_t tribeIdx, uint8_t playerNation) {
    if (tribeIdx >= Colonize::NUM_INDIAN_NATIONS) {
        return "IND0A0.SS";
    }
    TribalAttitude att = getAttitude(state, static_cast<uint8_t>(tribeIdx + 4), playerNation);
    int attIdx = std::clamp(static_cast<int>(att), 0, 3);

    return "IND" + std::to_string(tribeIdx) + "A" + std::to_string(attIdx) + ".SS";
}

// =============================================================================
// 2. Alarm, Tension & Exclam Indicators
// =============================================================================

int NativeSystem::calculateVillageAlarm(const GameState& state, const Colonize::GameData& /*gameData*/, int villageIndex, uint8_t europeanNation) {
    const auto& tribes = state.getTribes();
    if (villageIndex < 0 || villageIndex >= static_cast<int>(tribes.size())) {
        return 0;
    }

    const auto& village = tribes[villageIndex];
    int baseAlarm = village.getAlarm(europeanNation);

    // Check proximity to European colonies
    const auto& colonies = state.getColonies();
    for (const auto& col : colonies) {
        if (col.nation != europeanNation) continue;

        int dist = std::max(std::abs(col.x - village.x), std::abs(col.y - village.y));
        if (dist <= 6) {
            int popPressure = col.population * 4 / std::max(1, dist);
            baseAlarm += popPressure;
        }
    }

    // Check proximity to armed soldiers/dragoons/artillery
    const auto& units = state.getUnits();
    for (const auto& u : units) {
        if (u.type == 0xFF || u.owner != europeanNation) continue;
        int dist = std::max(std::abs(u.x - village.x), std::abs(u.y - village.y));
        if (dist <= 3) {
            bool isArmed = (u.type == static_cast<uint8_t>(Colonize::UnitType::Soldier) ||
                            u.type == static_cast<uint8_t>(Colonize::UnitType::Dragoon) ||
                            u.type == static_cast<uint8_t>(Colonize::UnitType::Artillery));
            if (isArmed) {
                baseAlarm += 10 / std::max(1, dist);
            }
        }
    }

    // Active mission alleviates alarm
    if (village.mission >= 0 && (village.mission & 0x0F) == europeanNation) {
        baseAlarm = std::max(0, baseAlarm - 25);
    }

    // Pocahontas reduces alarm generation by 50%
    if (state.hasFoundingFather(europeanNation, Colonize::FoundingFatherId::Pocahontas)) {
        baseAlarm /= 2;
    }

    return std::clamp(baseAlarm, 0, 100);
}

int NativeSystem::calculateVillageThreat(
    const GameState& state,
    const Colonize::GameData& gameData,
    int villageIndex,
    int* outThreatValue
) {
    if (outThreatValue) *outThreatValue = 0;
    const auto& tribes = state.getTribes();
    if (villageIndex < 0 || villageIndex >= static_cast<int>(tribes.size())) {
        return -1;
    }

    const auto& village = tribes[villageIndex];
    const int vx = village.x;
    const int vy = village.y;
    const uint8_t vCont = state.getTile(2, vx, vy).full & 0x0F;
    const uint8_t indNorm = getNormalizedNation(village.nation);
    const auto* rel = state.getIndianRelations(indNorm);
    const int techLevel = rel ? static_cast<int>(rel->level) : 1;

    // 1. Surrounding unit threat across the 20 non-water tiles in the 5x5 city-radius spiral (0x45f07..0x46025)
    static constexpr int8_t dxSpiral[20] = {
        0, 1, 0, -1, -1, 1, 1, -1, 0, 2, 0, -2, -1, 1, -1, 1, -2, -2, 2, 2
    };
    static constexpr int8_t dySpiral[20] = {
        -1, 0, 1, 0, -1, -1, 1, 1, -2, 0, 2, 0, -2, -2, 2, 2, -1, 1, -1, 1
    };

    const auto& unitDefs = gameData.getUnits();
    auto getUnitCombat = [&](uint8_t unitType) -> int {
        if (unitType < unitDefs.size()) {
            return unitDefs[unitType].combat;
        }
        switch (static_cast<Colonize::UnitType>(unitType)) {
            case Colonize::UnitType::Soldier:   return 2;
            case Colonize::UnitType::Dragoon:   return 3;
            case Colonize::UnitType::Artillery: return 5;
            case Colonize::UnitType::Scout:     return 1;
            default: return 0;
        }
    };

    int unitThreat[4]{ 0, 0, 0, 0 };
    for (int i = 0; i < 20; ++i) {
        const int tx = vx + dxSpiral[i];
        const int ty = vy + dySpiral[i];
        if (tx < 0 || tx >= state.getMapWidth() || ty < 0 || ty >= state.getMapHeight()) {
            continue;
        }
        if (Colonize::isWaterTile(state.getTile(0, tx, ty).full)) {
            continue;
        }

        int uNation = -1;
        int tileThreat = 0;
        for (const auto& u : state.getUnits()) {
            if (u.type == 0xFF || u.x != tx || u.y != ty) continue;
            const int owner = u.owner & 0x0F;
            if (owner >= 4) continue;
            if (uNation < 0) uNation = owner;
            if (u.type >= 13 && u.type <= 18) continue; // Naval units do not add land threat
            const int combat = getUnitCombat(u.type);
            if (combat > 1) {
                tileThreat += combat;
            }
        }

        if (uNation >= 0 && uNation < 4 && tileThreat > 0) {
            if (state.getTile(1, tx, ty).full & 0x02) { // City/colony flag halves garrison threat
                tileThreat >>= 1;
            }
            if (std::abs(dxSpiral[i]) > 1 || std::abs(dySpiral[i]) > 1) { // Outer ring halved
                tileThreat >>= 1;
            }
            unitThreat[uNation] += tileThreat;
        }
    }

    // 2. Colony proximity, population, and fortification threat (0x46026..0x461ff)
    int maxThreat = 0;
    int bestColonyNation = -1;
    const int difficulty = static_cast<int>(state.getDifficulty());

    for (const auto& col : state.getColonies()) {
        const int adx = std::abs(static_cast<int>(col.x) - vx);
        const int ady = std::abs(static_cast<int>(col.y) - vy);
        const int dist = (adx > ady) ? (adx + (ady >> 1)) : (ady + (adx >> 1));
        if (dist > 6) continue;

        const uint8_t colNation = col.nation;
        if (colNation >= 4) continue;
        const uint8_t colCont = state.getTile(2, col.x, col.y).full & 0x0F;

        int diffVal = 0;
        int mult = 1;
        int div = 1;
        if (state.getPlayerControl(colNation) == Colonize::PlayerControl::Human) {
            diffVal = difficulty;
            switch (difficulty) {
                case 0: mult = 1; div = 2; break;
                case 1: mult = 3; div = 4; break;
                case 2: mult = 1; div = 1; break;
                case 3: mult = 3; div = 2; break;
                case 4: mult = 2; div = 1; break;
            }
        }

        std::array<uint8_t, sizeof(Colonize::BuildingFlags)> bBytes{};
        std::memcpy(bBytes.data(), &col.buildings, sizeof(bBytes));
        int bitCount = 0;
        for (uint8_t byte : bBytes) {
            bitCount += static_cast<int>(std::bitset<8>(byte).count());
        }
        const int buildingScore = (bitCount * mult) / div;
        const int diffMod = diffVal + ((buildingScore - 8) >> 2);

        const int pop = static_cast<int>(col.population);
        const int cappedPop = std::min(pop, 6);
        const int excessPop = pop - cappedPop;
        const int halfPop = std::min(pop >> 1, techLevel);
        const int score = ((excessPop * 2) + halfPop + cappedPop + diffMod) * 2;
        int colThreat = (score - dist - 1) / (dist + 4);

        if (colCont != vCont) {
            colThreat >>= 1;
        }
        colThreat += unitThreat[colNation];
        if (colNation == static_cast<uint8_t>(Colonize::Nation::French)) {
            colThreat >>= 1;
        }
        if (state.hasFoundingFather(colNation, Colonize::FoundingFatherId::Pocahontas)) {
            colThreat >>= 1;
        }

        if (colThreat > maxThreat) {
            maxThreat = colThreat;
            bestColonyNation = static_cast<int>(colNation);
        }
    }

    // 3. Apply mission modifier (0x46200..0x46262)
    if (maxThreat <= 0 || bestColonyNation < 0) {
        if (outThreatValue) *outThreatValue = maxThreat;
        return -1;
    }

    if (village.mission >= 0 && static_cast<uint8_t>(village.mission) != 0xFF) {
        const int missionNation = village.mission & 0x0F;
        const bool isJesuit = (village.mission & 0x10) != 0;
        if (bestColonyNation == missionNation) {
            if (isJesuit) {
                maxThreat >>= 1;
            } else {
                maxThreat -= (maxThreat >> 2);
            }
        } else {
            if (isJesuit) {
                maxThreat <<= 1;
            } else {
                maxThreat += (maxThreat >> 1);
            }
        }
    }

    if (outThreatValue) *outThreatValue = maxThreat;
    return bestColonyNation;
}

int NativeSystem::getExclamCount(const GameState& state, int villageIndex, uint8_t europeanNation) {
    const auto& tribes = state.getTribes();
    if (villageIndex < 0 || villageIndex >= static_cast<int>(tribes.size())) {
        return 0;
    }

    Colonize::GameData fallbackData;
    const auto* gd = state.getGameData() ? state.getGameData() : &fallbackData;
    int threatVal = 0;
    int hatedNation = calculateVillageThreat(state, *gd, villageIndex, &threatVal);
    if (hatedNation < 0 || threatVal < 0) {
        return 0;
    }
    if (hatedNation != static_cast<int>(europeanNation)) {
        return 1;
    }
    return (threatVal / 4) + 1;
}

uint8_t NativeSystem::getExclamColor(const GameState& state, int villageIndex, uint8_t europeanNation) {
    const auto& tribes = state.getTribes();
    if (villageIndex < 0 || villageIndex >= static_cast<int>(tribes.size())) {
        return PaletteIndex::LightBeige;
    }

    const auto& v = tribes[villageIndex];
    TribalAttitude att = getAttitude(state, v.nation, europeanNation);
    int panicTier = std::clamp(static_cast<int>(v.getAlarm(europeanNation)) >> 5, 0, 3);
    int attTier = std::clamp(static_cast<int>(att), 0, 3);
    int tier = std::max(panicTier, attTier);

    uint8_t baseColor = PaletteIndex::SelectionGreen;
    switch (tier) {
        case 0:  baseColor = PaletteIndex::SelectionGreen; break;   // 10 (Bright Green)
        case 1:  baseColor = PaletteIndex::ExclamCyanBright; break; // 11 (Bright Cyan)
        case 2:  baseColor = PaletteIndex::ExclamYellowBright; break; // 14 (Bright Yellow)
        default: baseColor = PaletteIndex::NationEngland; break;    // 12 (Bright Red)
    }

    Colonize::GameData fallbackData;
    const auto* gd = state.getGameData() ? state.getGameData() : &fallbackData;
    int threatVal = 0;
    int hatedNation = calculateVillageThreat(state, *gd, villageIndex, &threatVal);
    if (hatedNation == static_cast<int>(europeanNation) && threatVal >= 0 && threatVal <= 2 && baseColor >= 8) {
        return static_cast<uint8_t>(baseColor - 8); // Dark tone: 10->2, 11->3, 14->6, 12->4
    }
    return baseColor;
}

int NativeSystem::getRivalAlarmNation(const GameState& state, int villageIndex, uint8_t playerNation) {
    const auto& tribes = state.getTribes();
    if (villageIndex < 0 || villageIndex >= static_cast<int>(tribes.size())) {
        return -1;
    }

    Colonize::GameData fallbackData;
    const auto* gd = state.getGameData() ? state.getGameData() : &fallbackData;
    int threatVal = 0;
    int hatedNation = calculateVillageThreat(state, *gd, villageIndex, &threatVal);
    if (hatedNation >= 0 && hatedNation != static_cast<int>(playerNation)) {
        return hatedNation;
    }

    uint8_t indNorm = getNormalizedNation(tribes[villageIndex].nation);
    const auto* rel = state.getIndianRelations(indNorm);
    if (!rel) return -1;

    uint8_t playerAggr = (playerNation < 4) ? rel->aggr[playerNation].aggr : 0;
    int highestRival = -1;
    uint8_t highestAggr = 0;

    for (int n = 0; n < 4; ++n) {
        if (n == playerNation) continue;
        uint8_t rivalAggr = rel->aggr[n].aggr;
        if (rivalAggr > 40 && rivalAggr > playerAggr && rivalAggr > highestAggr) {
            highestAggr = rivalAggr;
            highestRival = n;
        }
    }

    return highestRival;
}

void NativeSystem::updateAlarmTurn(GameState& state, const Colonize::GameData& gameData) {
    (void)gameData;
    auto& tribes = state.getTribes();
    for (size_t i = 0; i < tribes.size(); ++i) {
        auto& tr = tribes[i];
        for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
            int cur = tr.alarm[n];
            if (cur > 0) {
                // Natural cooldown: decay by 2 per turn
                cur = std::max(0, cur - 2);
            }
            // Mission further calms the village toward mission owner
            if (tr.mission >= 0 && (tr.mission & 0x0F) == n) {
                cur = std::max(0, cur - 5);
            }
            tr.alarm[n] = static_cast<int16_t>(cur);
        }
    }
}

void NativeSystem::applyPocahontas(GameState& state, int nationIdx) {
    const bool singleNation = (nationIdx >= 0 && nationIdx < Colonize::NUM_NATIONS);
    for (int t = 0; t < Colonize::NUM_INDIAN_NATIONS; ++t) {
        for (int p = 0; p < Colonize::NUM_NATIONS; ++p) {
            if (singleNation && p != nationIdx) continue;
            if (auto* rel = state.getIndianRelations(t)) {
                rel->aggr[p].aggr = 0;
            }
        }
    }
    for (auto& tr : state.getTribes()) {
        for (int p = 0; p < Colonize::NUM_NATIONS; ++p) {
            if (singleNation && p != nationIdx) continue;
            tr.alarm[p] = 0;
        }
    }
}

// =============================================================================
// 3. Village Entry Contextual Actions (NAMES.TXT @ACTIONS)
// =============================================================================

std::vector<VillageActionOption> NativeSystem::getAvailableActions(
    const GameState& state,
    const Colonize::GameData& gameData,
    const Colonize::UnitData& unit,
    int villageIndex
) {
    std::vector<VillageActionOption> options;
    const auto& tribes = state.getTribes();
    if (villageIndex < 0 || villageIndex >= static_cast<int>(tribes.size())) {
        return options;
    }

    const auto& village = tribes[villageIndex];
    TribalAttitude att = getAttitude(state, village.nation, unit.owner);

    const auto& actions = gameData.getActions();
    auto getActionLabel = [&actions](size_t idx, const char* fallback) -> std::string {
        if (idx < actions.size() && !actions[idx].name.empty()) {
            return actions[idx].name;
        }
        return fallback;
    };

    // Scout Unit
    if (unit.type == static_cast<uint8_t>(Colonize::UnitType::Scout)) {
        options.push_back({ VillageAction::AskToSpeakWithChief, getActionLabel(5, "Ask to Speak With Chief"), true });
        options.push_back({ VillageAction::DemandTribute, getActionLabel(7, "Demand Tribute"), true });
        options.push_back({ VillageAction::AttackVillage, getActionLabel(8, "Attack Village"), true });
        options.push_back({ VillageAction::CancelAction, getActionLabel(9, "Cancel Action"), true });
        return options;
    }

    // Missionary Unit
    if (unit.type == static_cast<uint8_t>(Colonize::UnitType::Missionary)) {
        if (village.mission < 0) {
            options.push_back({ VillageAction::EstablishMission, getActionLabel(2, "Establish Mission"), true });
        } else if ((village.mission & 0x0F) != unit.owner) {
            const int missionOwner = village.mission & 0x0F;
            const auto* country = gameData.getCountryByIndex(missionOwner);
            const std::string natPossessive = country ? (country->nationality + "'s") : "Foreign";
            std::string label = getActionLabel(3, "Denounce Heresy of %Fs Mission");
            const size_t pos = label.find("%Fs");
            if (pos != std::string::npos) {
                label.replace(pos, 3, natPossessive);
            }
            options.push_back({ VillageAction::DenounceHeresy, std::move(label), true });
        }
        options.push_back({ VillageAction::InciteIndians, getActionLabel(6, "Incite Indians"), true });
        options.push_back({ VillageAction::CancelAction, getActionLabel(9, "Cancel Action"), true });
        return options;
    }

    // Trade Carrier: Wagon Train or Merchant Ship
    if (unit.type == static_cast<uint8_t>(Colonize::UnitType::WagonTrain) ||
        MovementSystem::isNavalUnit(gameData, unit.type)) {
        options.push_back({ VillageAction::TradeWithVillage, getActionLabel(0, "Trade With Village"), true });
        options.push_back({ VillageAction::CancelAction, getActionLabel(9, "Cancel Action"), true });
        return options;
    }

    // Unarmed Colonist or Indentured Servant
    if (unit.type == static_cast<uint8_t>(Colonize::UnitType::Colonist)) {
        options.push_back({ VillageAction::LiveAmongNatives, getActionLabel(4, "Live Among The Natives"), true });
        options.push_back({ VillageAction::CancelAction, getActionLabel(9, "Cancel Action"), true });
        return options;
    }

    const auto* unitInfo = gameData.getUnitByIndex(unit.type);
    const bool canAttackVillage = unitInfo
        ? (unitInfo->attack > 0)
        : (unit.type != static_cast<uint8_t>(Colonize::UnitType::Pioneer) &&
           unit.type != static_cast<uint8_t>(Colonize::UnitType::Treasure));
    if (!canAttackVillage) {
        options.push_back({ VillageAction::CancelAction, getActionLabel(9, "Cancel Action"), true });
        return options;
    }

    // Armed Military Units (Soldier, Dragoon, Artillery)
    if (att == TribalAttitude::War || att == TribalAttitude::Angry) {
        options.push_back({ VillageAction::EnterHostileVillage, getActionLabel(1, "Enter Hostile Village"), true });
    }
    options.push_back({ VillageAction::DemandTribute, getActionLabel(7, "Demand Tribute"), true });
    options.push_back({ VillageAction::AttackVillage, getActionLabel(8, "Attack Village"), true });
    options.push_back({ VillageAction::CancelAction, getActionLabel(9, "Cancel Action"), true });
    return options;
}

// =============================================================================
// 4. Scout Chieftain Audiences
// =============================================================================

ChiefAudienceResult NativeSystem::resolveChiefAudience(
    GameState& state,
    const Colonize::GameData& gameData,
    int unitIndex,
    int villageIndex,
    int forcedRoll
) {
    ChiefAudienceResult res;
    auto& tribes = state.getTribes();
    if (villageIndex < 0 || villageIndex >= static_cast<int>(tribes.size())) {
        return res;
    }

    auto* scout = state.getUnit(unitIndex);
    if (!scout) {
        return res;
    }

    auto& village = tribes[villageIndex];
    uint8_t indNorm = getNormalizedNation(village.nation);
    TribalAttitude att = getAttitude(state, village.nation, scout->owner);
    res.advisorAsset = getPortraitAsset(state, villageIndex, scout->owner);

    // Hostile execution check: Angry/War tribes with high alarm may execute the scout
    if ((att == TribalAttitude::War || att == TribalAttitude::Angry) && village.getAlarm(scout->owner) > 70) {
        res.outcome = ChiefAudienceOutcome::Kill;
        res.dialogName = "CHIEFKILL";
        res.scoutKilled = true;
        state.removeUnit(unitIndex);
        return res;
    }

    // Determine skill taught & trade demands
    res.skillTaught = getVillageSkill(state, gameData, villageIndex);
    if (res.skillTaught < static_cast<int>(gameData.getProfessions().size())) {
        res.skillName = gameData.getProfessions()[res.skillTaught].expertTitle;
    }

    // 3 demanded trade goods based on terrain
    res.demandedCargos[0] = static_cast<int>(Colonize::CargoType::Muskets);
    res.demandedCargos[1] = static_cast<int>(Colonize::CargoType::Tools);
    res.demandedCargos[2] = static_cast<int>(Colonize::CargoType::TradeGoods);

    // If village was already scouted, Chief greets with CHIEFBORED
    if (village.state.scouted) {
        res.outcome = ChiefAudienceOutcome::Bored;
        res.dialogName = "CHIEFBORED";
        return res;
    }

    // First time audience: mark village as scouted
    village.state.scouted = true;

    // Roll 1..3 for outcome:
    // 1: Guides (Seasoned Scout promotion)
    // 2: Tales of nearby lands (fog shroud reveal: radius 6 on same continent)
    // 3: Peace gift of gold
    int roll = (forcedRoll >= 1 && forcedRoll <= 3) ? forcedRoll : ((std::rand() % 3) + 1); // 1, 2, or 3
    if (roll == 1 && scout->profession == 22) {
        // If scout is already a Seasoned Scout, reroll to Tales or Gift
        roll = (forcedRoll >= 2 && forcedRoll <= 3) ? forcedRoll : ((std::rand() % 2) + 2); // 2 or 3
    }

    if (roll == 1) {
        res.outcome = ChiefAudienceOutcome::Guides;
        res.dialogName = "CHIEFGUIDES";
        if (scout->profession != 22) {
            scout->profession = 22; // Promote to Seasoned Scout
            res.scoutPromoted = true;
        }
    } else if (roll == 2) {
        res.outcome = ChiefAudienceOutcome::Tales;
        res.dialogName = "CHIEFAREA";

        // Center around village and reveal 6-tile radius box (13x13 tiles)
        int vX = village.x;
        int vY = village.y;
        uint8_t villageContinent = state.getTile(2, vX, vY).full & 0x0F;

        const int radius = 6;
        for (int dy = -radius; dy <= radius; ++dy) {
            for (int dx = -radius; dx <= radius; ++dx) {
                int tx = vX + dx;
                int ty = vY + dy;
                if (tx < 0 || tx >= state.getMapWidth() || ty < 0 || ty >= state.getMapHeight()) {
                    continue;
                }

                bool isInnerCore = (std::abs(dx) <= 1 && std::abs(dy) <= 1);
                if (isInnerCore) {
                    // Immediate 3x3 village core is always revealed
                    if (FogOfWarSystem::revealTile(state, scout->owner, tx, ty)) {
                        res.tilesRevealed++;
                    }
                } else {
                    // Outer area: only revealed if tile is LAND and belongs to the SAME CONTINENT
                    bool isWater = Colonize::isWaterTile(state.getTile(0, tx, ty).full);
                    uint8_t tileContinent = state.getTile(2, tx, ty).full & 0x0F;
                    if (!isWater && tileContinent == villageContinent) {
                        if (FogOfWarSystem::revealTile(state, scout->owner, tx, ty)) {
                            res.tilesRevealed++;
                        }
                    }
                }
            }
        }
    } else {
        res.outcome = ChiefAudienceOutcome::Gift;
        res.dialogName = "CHIEFGIFT";
        // MS-DOS formula: scales with difficulty and tribe level (Incas/Aztecs give 3x-5x)
        int difficulty = static_cast<int>(state.getDifficulty());
        int si = std::max(1, 10 - difficulty);
        int di = (std::rand() % si + 1) + (std::rand() % si + 1) + (std::rand() % si + 1);
        int tribeLevel = (indNorm < 2) ? 4 : 1; // Aztec/Inca vs Woodland
        res.goldGift = di * ((std::rand() % 6) + 1) * 4 * (tribeLevel + 1);
        if (res.goldGift < 50) res.goldGift = 50;

        auto nat = static_cast<Colonize::Nation>(scout->owner);
        state.setGold(nat, state.getGold(nat) + res.goldGift);
    }

    return res;
}

// =============================================================================
// 5. Skill Education in Indian Villages ("Live Among The Natives")
// =============================================================================

int NativeSystem::getVillageSkill(const GameState& state, const Colonize::GameData& /*gameData*/, int villageIndex) {
    const auto& tribes = state.getTribes();
    if (villageIndex < 0 || villageIndex >= static_cast<int>(tribes.size())) {
        return 0; // Expert Farmer
    }

    const auto& v = tribes[villageIndex];
    uint8_t indNorm = getNormalizedNation(v.nation);

    // Dynamic selection based on surrounding terrain:
    // Mountain -> Silver Miner (7)
    // Hills -> Ore Miner (6)
    // Forest -> Fur Trapper (4)
    // Ocean/Coast -> Fisherman (8)
    // Swamp/Savannah -> Sugar Planter (1)
    // Plains/Prairie -> Tobacco Planter (2) or Cotton (3)
    bool hasMountain = false;
    bool hasOcean = false;
    bool hasForest = false;

    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            int nx = v.x + dx;
            int ny = v.y + dy;
            if (nx >= 0 && nx < state.getMapWidth() && ny >= 0 && ny < state.getMapHeight()) {
                if (MovementSystem::isWaterTile(state, nx, ny)) hasOcean = true;
                const auto t0 = state.getTile(0, nx, ny);
                const uint8_t forestBits = t0.full & Colonize::TerrainFeature::ForestMask;
                if (forestBits == Colonize::TerrainFeature::LightForest ||
                    forestBits == Colonize::TerrainFeature::HeavyForest) {
                    hasForest = true;
                }
                if ((t0.full & 0x80) != 0 && (t0.full & 0xC0) != 0xC0) hasMountain = true;
            }
        }
    }

    if (hasMountain && (indNorm == 0 || indNorm == 1)) return 7; // Expert Silver Miner (Inca/Aztec)
    if (hasOcean) return 8;  // Expert Fisherman
    if (hasForest) return 4; // Expert Fur Trapper

    // Biome agricultural specialties
    if (v.y > 45) return 1; // Master Sugar Planter (South)
    if (v.y > 30) return 3; // Master Cotton Planter
    if (v.y > 15) return 2; // Master Tobacco Planter
    return 0;               // Expert Farmer
}

SkillLearningResult NativeSystem::checkSkillLearning(
    const GameState& state,
    const Colonize::GameData& gameData,
    const Colonize::UnitData& unit,
    int villageIndex
) {
    SkillLearningResult res;
    const auto& tribes = state.getTribes();
    if (villageIndex < 0 || villageIndex >= static_cast<int>(tribes.size())) {
        res.status = SkillLearningStatus::SkillExhausted;
        return res;
    }

    const auto& v = tribes[villageIndex];
    TribalAttitude att = getAttitude(state, v.nation, unit.owner);
    res.advisorAsset = getPortraitAsset(state, villageIndex, unit.owner);
    res.skillTaught = getVillageSkill(state, gameData, villageIndex);
    if (res.skillTaught < static_cast<int>(gameData.getProfessions().size())) {
        res.skillName = gameData.getProfessions()[res.skillTaught].expertTitle;
    }

    // 1. Indian Converts already know Indian ways
    if (unit.profession == 27) {
        res.status = SkillLearningStatus::AlreadyKnowsWays;
        res.dialogName = "TEACHCONVERT";
        return res;
    }

    // 2. Petty Criminals are refused
    if (unit.profession == 26) {
        res.status = SkillLearningStatus::CriminalRefused;
        res.dialogName = "LEARNCRIMINAL";
        return res;
    }

    // 3. Already master of a skill
    if (unit.profession != 19 && unit.profession != 25) {
        res.status = SkillLearningStatus::AlreadyMaster;
        res.dialogName = "LEARNMASTER";
        return res;
    }

    // 4. Village skill already exhausted
    if (v.state.learned) {
        res.status = SkillLearningStatus::SkillExhausted;
        res.dialogName = "LEARNALREADY";
        return res;
    }

    // 5. Angry natives refuse
    if (att == TribalAttitude::Angry || att == TribalAttitude::War) {
        res.status = SkillLearningStatus::TribalAnger;
        res.dialogName = "LEARNMAD";
        return res;
    }

    res.status = SkillLearningStatus::CanLearn;
    res.dialogName = "LEARNSTAY";
    return res;
}

bool NativeSystem::executeLearnSkill(
    GameState& state,
    const Colonize::GameData& gameData,
    int unitIndex,
    int villageIndex
) {
    auto& tribes = state.getTribes();
    if (villageIndex < 0 || villageIndex >= static_cast<int>(tribes.size())) {
        return false;
    }

    auto* unit = state.getUnit(unitIndex);
    if (!unit) return false;

    int skill = getVillageSkill(state, gameData, villageIndex);
    unit->profession = static_cast<uint8_t>(skill);
    unit->type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    unit->order = UnitActionSystem::kOrderNone;

    tribes[villageIndex].state.learned = true;
    return true;
}

// =============================================================================
// 6. Jesuit Missions, Converts & Heresy Trials
// =============================================================================

MissionEstablishResult NativeSystem::establishMission(
    GameState& state,
    const Colonize::GameData& /*gameData*/,
    int unitIndex,
    int villageIndex
) {
    MissionEstablishResult res;
    auto& tribes = state.getTribes();
    if (villageIndex < 0 || villageIndex >= static_cast<int>(tribes.size())) {
        return res;
    }

    auto* unit = state.getUnit(unitIndex);
    if (!unit || unit->type != static_cast<uint8_t>(Colonize::UnitType::Missionary)) {
        return res;
    }

    auto& v = tribes[villageIndex];
    TribalAttitude att = getAttitude(state, v.nation, unit->owner);

    int8_t missionVal = static_cast<int8_t>(unit->owner & 0x0F);
    if (unit->profession == 24) {
        missionVal |= 0x10; // Jesuit Missionary bit
    }
    v.mission = missionVal;
    v.setAlarm(unit->owner, static_cast<int16_t>(v.getAlarm(unit->owner) - 20));

    res.success = true;
    res.advisorAsset = "MSS4.SS"; // Religious advisor portrait

    // Map attitude to reception tone
    switch (att) {
        case TribalAttitude::Content:  res.tone = 0; res.dialogName = "MISSION0"; break; // Curious
        case TribalAttitude::Uneasy:   res.tone = 1; res.dialogName = "MISSION1"; break; // Cautious
        case TribalAttitude::Restless: res.tone = 2; res.dialogName = "MISSION2"; break; // Offended
        default:                       res.tone = 3; res.dialogName = "MISSION3"; break; // Hostile
    }

    // Missionary unit is consumed into the mission
    state.removeUnit(unitIndex);
    return res;
}

HeresyTrialResult NativeSystem::resolveHeresyTrial(
    GameState& state,
    const Colonize::GameData& /*gameData*/,
    int unitIndex,
    int villageIndex
) {
    HeresyTrialResult res;
    auto& tribes = state.getTribes();
    if (villageIndex < 0 || villageIndex >= static_cast<int>(tribes.size())) {
        return res;
    }

    auto* unit = state.getUnit(unitIndex);
    if (!unit) return res;

    auto& v = tribes[villageIndex];
    res.advisorAsset = "MSS4.SS"; // Religious advisor

    // Father Jean de Brebeuf trait: Heresy trials guaranteed victory, no martyrdom
    bool hasBrebeuf = state.hasFoundingFather(unit->owner, Colonize::FoundingFatherId::JeanDeBrebeuf);

    int playerFavor = 50;
    int rivalFavor = 50;
    if (unit->profession == 24) playerFavor += 30; // Jesuit Missionary bonus

    int roll = std::rand() % (playerFavor + rivalFavor);
    if (hasBrebeuf || roll < playerFavor) {
        // Success: rival mission burned, player mission established
        res.success = true;
        res.dialogName = "HERESY0";
        int8_t missionVal = static_cast<int8_t>(unit->owner & 0x0F);
        if (unit->profession == 24) {
            missionVal |= 0x10;
        }
        v.mission = missionVal;
        state.removeUnit(unitIndex);
    } else {
        // Failure: missionary burned at stake
        res.success = false;
        res.dialogName = "HERESY1";
        res.missionaryMartyred = true;
        state.removeUnit(unitIndex);
    }

    return res;
}

void NativeSystem::processMissionConvertsTurn(
    GameState& state,
    const Colonize::GameData& gameData,
    std::vector<int>& outNewConverts,
    std::vector<int>& outLostFaithConverts,
    std::vector<uint8_t>* outLostFaithOwners
) {
    (void)gameData;
    const auto& tribes = state.getTribes();

    for (size_t vIdx = 0; vIdx < tribes.size(); ++vIdx) {
        const auto& v = tribes[vIdx];
        if (v.mission < 0 || static_cast<uint8_t>(v.mission) == 0xFF) continue;

        int owner = v.mission & 0x0F;
        if (owner >= 4) continue;
        int chance = 5; // Base 5% chance per turn

        if (state.hasFoundingFather(static_cast<uint8_t>(owner), Colonize::FoundingFatherId::JuanDeSepulveda)) {
            chance *= 2; // +100% Sepulveda bonus
        }

        if ((std::rand() % 100) < chance) {
            // Spawn Indian Convert unit at village tile
            Colonize::UnitData newConvert{};
            newConvert.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
            newConvert.profession = 27; // Indian Convert
            newConvert.owner = static_cast<uint8_t>(owner);
            newConvert.x = v.x;
            newConvert.y = v.y;
            newConvert.turnsWorked = 0; // Tracks 8-turn countdown

            int addedIdx = state.addUnit(newConvert);
            if (addedIdx >= 0) {
                outNewConverts.push_back(addedIdx);
            }
        }
    }

    // 8-turn Loss of Faith check for active converts on world map
    auto& units = state.getUnits();
    for (int i = static_cast<int>(units.size()) - 1; i >= 0; --i) {
        auto& u = units[i];
        if (u.type != 0xFF && u.profession == 27) {
            u.turnsWorked++;
            if (u.turnsWorked >= 8) {
                outLostFaithConverts.push_back(i);
                if (outLostFaithOwners) {
                    outLostFaithOwners->push_back(u.owner);
                }
                state.removeUnit(i);
            }
        }
    }
}

void NativeSystem::applyLasCasas(GameState& state) {
    auto& colonies = state.getColonies();
    for (auto& col : colonies) {
        for (int p = 0; p < static_cast<int>(col.population); ++p) {
            if (col.profession[p] == 27) {
                col.profession[p] = 19; // Convert into Free Colonist
            }
        }
    }
}

// =============================================================================
// 7. Tribal Bartering & Trading
// =============================================================================

TradeOfferResult NativeSystem::evaluateTradeOffer(
    const GameState& state,
    const Colonize::GameData& gameData,
    int carrierUnitIndex,
    int villageIndex,
    uint8_t cargoType,
    int amount,
    bool isHaggle
) {
    TradeOfferResult res;
    const auto& tribes = state.getTribes();
    if (villageIndex < 0 || villageIndex >= static_cast<int>(tribes.size())) {
        return res;
    }

    const auto* carrier = state.getUnit(carrierUnitIndex);
    if (!carrier) return res;

    const auto& v = tribes[villageIndex];
    TribalAttitude att = getAttitude(state, v.nation, carrier->owner);
    res.advisorAsset = getPortraitAsset(state, villageIndex, carrier->owner);

    if (amount <= 0) {
        res.hasNoCargo = true;
        res.dialogName = "DEFICIT";
        return res;
    }

    // Ship blocked by restless or angry natives
    if (MovementSystem::isNavalUnit(gameData, carrier->type)) {
        if (att >= TribalAttitude::Restless) {
            res.shipBlockedByAnger = true;
            res.dialogName = "BADHAGGLE0";
            return res;
        }
    }

    static constexpr uint8_t kMuskets = static_cast<uint8_t>(Colonize::CargoType::Muskets);
    static constexpr uint8_t kTools = static_cast<uint8_t>(Colonize::CargoType::Tools);
    static constexpr uint8_t kTradeGoods = static_cast<uint8_t>(Colonize::CargoType::TradeGoods);

    // Consecutive Trade Rule: refused if same cargo brought twice in a row, except Muskets
    if (v.lastCargoBought == static_cast<int8_t>(cargoType) && cargoType != kMuskets) {
        res.consecutiveTradeViolation = true;
        res.dialogName = "BADCARGO";
        res.demandedCargo = cargoType;
        res.alternateDemands[0] = kMuskets;
        res.alternateDemands[1] = kTools;
        res.alternateDemands[2] = kTradeGoods;
        return res;
    }

    // Base price per unit: 5 to 15 gold
    int basePrice = 8;
    if (cargoType == kMuskets) basePrice = 20; // Muskets highly valued
    if (cargoType == kTools) basePrice = 14;   // Tools
    if (cargoType == kTradeGoods) basePrice = 12; // Trade Goods

    res.initialOffer = (basePrice * amount) / 10;
    res.counterOffer = res.initialOffer + (res.initialOffer * 20 / 100);

    res.accepted = true;
    res.dialogName = isHaggle ? "TRADE1" : "TRADE0";
    return res;
}

bool NativeSystem::executeTrade(
    GameState& state,
    const Colonize::GameData& /*gameData*/,
    int carrierUnitIndex,
    int villageIndex,
    uint8_t cargoType,
    int amount,
    int goldAmount,
    bool isGift
) {
    auto& tribes = state.getTribes();
    if (villageIndex < 0 || villageIndex >= static_cast<int>(tribes.size())) {
        return false;
    }

    auto* carrier = state.getUnit(carrierUnitIndex);
    if (!carrier) return false;

    auto& v = tribes[villageIndex];
    uint8_t indNorm = getNormalizedNation(v.nation);

    // Record consecutive trade
    v.lastCargoBought = static_cast<int8_t>(cargoType);

    if (isGift) {
        // Gift reduces alarm and pacifies tribe
        v.setAlarm(carrier->owner, static_cast<int16_t>(v.getAlarm(carrier->owner) - 40));
        if (auto* rel = state.getIndianRelations(indNorm)) {
            rel->aggr[carrier->owner].aggr = (rel->aggr[carrier->owner].aggr > 15)
                                             ? (rel->aggr[carrier->owner].aggr - 15) : 0;
        }
    } else {
        // Add gold to player treasury
        auto nat = static_cast<Colonize::Nation>(carrier->owner);
        state.setGold(nat, state.getGold(nat) + goldAmount);

        // Arm braves if muskets or horses sold
        static constexpr uint8_t kMuskets = static_cast<uint8_t>(Colonize::CargoType::Muskets);
        static constexpr uint8_t kHorses = static_cast<uint8_t>(Colonize::CargoType::Horses);
        if (cargoType == kMuskets && amount >= 50) {
            if (auto* rel = state.getIndianRelations(indNorm)) {
                rel->armedBraves += static_cast<uint8_t>(amount / 50);
            }
        } else if (cargoType == kHorses && amount >= 50) {
            if (auto* rel = state.getIndianRelations(indNorm)) {
                rel->horseHerds += static_cast<uint8_t>(amount / 50);
            }
        }
    }

    // Deduct cargo from carrier hold
    const int activeHolds = carrier->getActiveCommodityHoldCount();
    for (int h = 0; h < activeHolds; ++h) {
        if (carrier->getCargoItem(h) == cargoType && carrier->cargoHold[h] > 0) {
            carrier->removeCommodityHoldSlot(h);
            break;
        }
    }

    return true;
}

std::vector<uint8_t> NativeSystem::getGoodsForSale(
    const GameState& state,
    const Colonize::GameData& gameData,
    int villageIndex
) {
    (void)gameData;
    std::vector<uint8_t> goods;
    const auto& tribes = state.getTribes();
    if (villageIndex < 0 || villageIndex >= static_cast<int>(tribes.size())) {
        return goods;
    }

    const auto& v = tribes[villageIndex];
    uint8_t indNorm = getNormalizedNation(v.nation);

    // Indian villages sell raw resources matching their biomes
    if (indNorm == 0 || indNorm == 1) { // Inca / Aztec: Silver & Gems
        goods = { 7 /* Silver */, 4 /* Furs */, 1 /* Sugar */ };
    } else if (v.y > 45) {
        goods = { 1 /* Sugar */, 4 /* Furs */, 0 /* Food */ };
    } else if (v.y > 30) {
        goods = { 3 /* Cotton */, 4 /* Furs */, 2 /* Tobacco */ };
    } else {
        goods = { 4 /* Furs */, 2 /* Tobacco */, 0 /* Food */ };
    }

    return goods;
}

int NativeSystem::calculateBuyPrice(
    const GameState& state,
    const Colonize::GameData& gameData,
    int villageIndex,
    uint8_t cargoType,
    int amount,
    bool isHaggle
) {
    (void)state;
    (void)gameData;
    (void)villageIndex;
    int unitPrice = 5;
    if (cargoType == 7) unitPrice = 12; // Silver
    if (cargoType == 4) unitPrice = 6;  // Furs

    int total = unitPrice * amount;
    if (isHaggle) {
        total = total * 85 / 100; // 15% discount on successful haggle
    }
    return total;
}

bool NativeSystem::executeBuy(
    GameState& state,
    const Colonize::GameData& gameData,
    int carrierUnitIndex,
    int villageIndex,
    uint8_t cargoType,
    int amount,
    int costGold
) {
    (void)gameData;
    (void)villageIndex;
    auto* carrier = state.getUnit(carrierUnitIndex);
    if (!carrier) return false;

    if (carrier->owner >= Colonize::NUM_NATIONS) {
        return false;
    }
    auto nat = static_cast<Colonize::Nation>(carrier->owner);
    if (costGold < 0 || state.getGold(nat) < static_cast<uint32_t>(costGold)) {
        return false;
    }

    // Validate capacity (including embarked passengers) and pick slot BEFORE deducting gold
    const int cap = std::min(6, Colonize::UnitData::getDefaultCargoCapacity(carrier->type));
    const int activeHolds = carrier->getActiveCommodityHoldCount();
    int emptySlot = -1;
    for (int h = 0; h < activeHolds; ++h) {
        if (carrier->cargoHold[h] == 0) {
            emptySlot = h;
            break;
        }
    }
    const bool canAppend = (emptySlot < 0) &&
                           (activeHolds < cap) &&
                           (MovementSystem::getTotalUsedHolds(state, gameData, carrierUnitIndex) < cap);
    if (emptySlot < 0 && !canAppend) {
        return false;
    }

    // Deduct gold and place purchased cargo
    state.setGold(nat, state.getGold(nat) - static_cast<uint32_t>(costGold));
    if (emptySlot >= 0) {
        carrier->setCargoItem(emptySlot, cargoType);
        carrier->cargoHold[emptySlot] = static_cast<uint8_t>(amount);
    } else {
        carrier->setCargoItem(activeHolds, cargoType);
        carrier->cargoHold[activeHolds] = static_cast<uint8_t>(amount);
        carrier->holdsOccupied = static_cast<uint8_t>(activeHolds + 1);
    }

    return true;
}

// =============================================================================
// 8. Demand Tribute (@EXTORTLAUGH, @EXTORTNO, @EXTORTPOOR, @EXTORTSTUFF)
// =============================================================================

DemandTributeResult NativeSystem::resolveDemandTribute(
    GameState& state,
    const Colonize::GameData& gameData,
    int unitIndex,
    int villageIndex
) {
    (void)gameData;
    DemandTributeResult res;
    auto& tribes = state.getTribes();
    if (villageIndex < 0 || villageIndex >= static_cast<int>(tribes.size())) {
        return res;
    }
    const auto* unit = state.getUnit(unitIndex);
    if (!unit) return res;

    auto& village = tribes[villageIndex];
    uint8_t indNorm = getNormalizedNation(village.nation);
    res.advisorAsset = getPortraitAsset(state, villageIndex, unit->owner);

    // Demanding tribute always provokes tribal anger and increases alarm
    village.setAlarm(unit->owner, static_cast<int16_t>(std::min(100, village.getAlarm(unit->owner) + 20)));

    // Unit power factor
    int unitStrength = 1;
    if (unit->type == static_cast<uint8_t>(Colonize::UnitType::Dragoon)) {
        unitStrength = 3;
    } else if (unit->type == static_cast<uint8_t>(Colonize::UnitType::Artillery)) {
        unitStrength = 4;
    } else if (unit->type == static_cast<uint8_t>(Colonize::UnitType::Soldier)) {
        unitStrength = 2;
    }

    // Village strength
    int armedBraves = 0;
    const auto* rel = state.getIndianRelations(indNorm);
    if (rel) {
        armedBraves = rel->armedBraves + rel->horseHerds;
    }

    // Evaluate response
    // 1. Weak unit facing strong/proud braves -> laugh
    if (unitStrength < 2 && armedBraves >= 2) {
        res.outcome = DemandTributeOutcome::Laugh;
        res.dialogName = "EXTORTLAUGH";
        return res;
    }

    // 2. High pride / low alarm -> refuse
    if (village.getAlarm(unit->owner) < 45) {
        res.outcome = DemandTributeOutcome::Refuse;
        res.dialogName = "EXTORTNO";
        return res;
    }

    // 3. Poor nomadic camp with no wealth
    int techLevel = (indNorm < 2) ? 4 : 1;
    if (techLevel == 1 && (std::rand() % 100 < 40)) {
        res.outcome = DemandTributeOutcome::Poverty;
        res.dialogName = "EXTORTPOOR";
        return res;
    }

    // 4. Yield tribute gold
    res.outcome = DemandTributeOutcome::Paid;
    res.dialogName = "EXTORTSTUFF";
    int baseTribute = (techLevel >= 4) ? 400 : 150;
    res.goldTribute = baseTribute + (std::rand() % 100);

    auto nat = static_cast<Colonize::Nation>(unit->owner);
    state.setGold(nat, state.getGold(nat) + res.goldTribute);
    return res;
}

// =============================================================================
// 9. Incite Indians (@INDIANWARPATH, @INDIANWARPATH2, @INDIANWARFARE)
// =============================================================================

int NativeSystem::calculateInciteBribePrice(
    const GameState& state,
    int villageIndex,
    uint8_t targetNation
) {
    const auto& tribes = state.getTribes();
    if (villageIndex < 0 || villageIndex >= static_cast<int>(tribes.size())) {
        return 300;
    }
    const auto& village = tribes[villageIndex];
    uint8_t indNorm = getNormalizedNation(village.nation);

    TribalAttitude att = getAttitude(state, village.nation, targetNation);
    int price = 300;
    if (att == TribalAttitude::Angry || att == TribalAttitude::Restless) {
        price = 150;
    } else if (att == TribalAttitude::Uneasy) {
        price = 250;
    } else {
        price = 450;
    }

    if (indNorm < 2) {
        price *= 2; // Advanced Inca/Aztec civilizations charge more
    }

    return price;
}

bool NativeSystem::executeInciteIndians(
    GameState& state,
    const Colonize::GameData& gameData,
    int missionaryUnitIndex,
    int villageIndex,
    uint8_t targetNation,
    int bribePaid
) {
    (void)gameData;
    auto* missionary = state.getUnit(missionaryUnitIndex);
    if (!missionary) return false;

    auto nat = static_cast<Colonize::Nation>(missionary->owner);
    if (state.getGold(nat) < static_cast<uint32_t>(bribePaid)) {
        return false;
    }

    const auto& tribes = state.getTribes();
    if (villageIndex < 0 || villageIndex >= static_cast<int>(tribes.size())) {
        return false;
    }

    // Deduct bribe
    state.setGold(nat, state.getGold(nat) - bribePaid);

    // Set War attitude and maximum aggression against target nation
    uint8_t indNorm = getNormalizedNation(tribes[villageIndex].nation);
    setAttitude(state, tribes[villageIndex].nation, targetNation, TribalAttitude::War);
    auto* rel = state.getIndianRelations(indNorm);
    if (rel && targetNation < 4) {
        rel->aggr[targetNation].aggr = 100;
        rel->aggr[targetNation].aggrHigh = 0;
    }

    return true;
}

} // namespace Viceroy
