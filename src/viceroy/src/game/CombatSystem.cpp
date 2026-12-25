#include "game/CombatSystem.h"
#include "game/NativeSystem.h"
#include "game/MovementSystem.h"
#include "game/UnitActionSystem.h"
#include "models/Colony.h"
#include "colonize/SaveGame.h"
#include <algorithm>
#include <cmath>
#include <random>

namespace Viceroy {

static bool isMilitaryLandUnit(uint8_t type) {
    const auto t = static_cast<Colonize::UnitType>(type);
    return t == Colonize::UnitType::Soldier ||
           t == Colonize::UnitType::Dragoon ||
           t == Colonize::UnitType::Artillery ||
           t == Colonize::UnitType::ToryRegular ||
           t == Colonize::UnitType::ToryCavalry ||
           t == Colonize::UnitType::ContinentalArmy ||
           t == Colonize::UnitType::ContinentalCavalry ||
           t == Colonize::UnitType::Brave ||
           t == Colonize::UnitType::ArmedBrave ||
           t == Colonize::UnitType::MountedBrave ||
           t == Colonize::UnitType::MountedWarrior;
}

static bool isToryUnit(const GameState& state, const Colonize::UnitData& u) {
    return UnitActionSystem::isREFUnit(state, u);
}

static const Colonize::TerrainType* getTerrainAtTile(
    int tileX, int tileY,
    const GameState& gameState,
    const Colonize::GameData* gameData
) {
    if (!gameData) {
        gameData = gameState.getGameData();
    }
    if (!gameData) {
        return nullptr;
    }
    if (tileX < 0 || tileX >= gameState.getMapWidth() || tileY < 0 || tileY >= gameState.getMapHeight()) {
        return nullptr;
    }
    const uint8_t l0 = gameState.getTile(0, tileX, tileY).full;
    if (tileY == 0 || tileY == gameState.getMapHeight() - 1 || Colonize::isArcticTile(l0)) {
        if (!gameData->getOtherTerrain().empty()) {
            return &gameData->getOtherTerrain()[0]; // Arctic
        }
        return nullptr;
    }

    const uint8_t forestBits = l0 & 0x18;
    const bool isWater = Colonize::isWaterTile(l0);
    if (isWater) {
        const int seaType = (l0 & 0x07);
        if (seaType == 2 && gameData->getOtherTerrain().size() > 2) {
            return &gameData->getOtherTerrain()[2]; // Sea Lane
        }
        if (gameData->getOtherTerrain().size() > 1) {
            return &gameData->getOtherTerrain()[1]; // Ocean
        }
        return nullptr;
    }

    const bool isMountain = (l0 & 0xA0) == 0xA0;
    if (isMountain && gameData->getOtherTerrain().size() > 3) {
        return &gameData->getOtherTerrain()[3]; // Mountains
    }

    const bool isForest = (forestBits == 0x08 || forestBits == 0x10);
    const bool isHill = !isForest && (l0 & 0x20) != 0 && (l0 & 0x80) == 0;
    if (isHill && gameData->getOtherTerrain().size() > 4) {
        return &gameData->getOtherTerrain()[4]; // Hills
    }

    const int baseType = (l0 & 0x07);
    if (isForest) {
        if (baseType < static_cast<int>(gameData->getForestedTerrain().size())) {
            return &gameData->getForestedTerrain()[baseType];
        }
    } else {
        if (baseType < static_cast<int>(gameData->getUnforestedTerrain().size())) {
            return &gameData->getUnforestedTerrain()[baseType];
        }
    }
    return nullptr;
}

// =============================================================================
// 1. Diplomatic Stance & Hostility Detection
// =============================================================================

bool CombatSystem::isAtWar(const GameState& state, uint8_t nationA, uint8_t nationB) {
    if (nationA == nationB) {
        return false;
    }

    const bool isAIndian = (nationA >= 4);
    const bool isBIndian = (nationB >= 4);

    if (isAIndian && isBIndian) {
        return false;
    }

    if (isAIndian || isBIndian) {
        const uint8_t indNation = isAIndian ? nationA : nationB;
        const uint8_t euroNation = isAIndian ? nationB : nationA;
        return NativeSystem::getAttitude(state, indNation, euroNation) == TribalAttitude::War;
    }

    if (nationA < Colonize::NUM_NATIONS && nationB < Colonize::NUM_NATIONS) {
        const auto& natA = state.getNation(nationA);
        const auto& natB = state.getNation(nationB);
        const uint8_t relAB = natA.euroRelation[nationB];
        const uint8_t relBA = natB.euroRelation[nationA];

        // Active mutual peace treaty (0x40 on both) means not at war
        if ((relAB & Colonize::kEuroRelPeaceTreaty) != 0 &&
            (relBA & Colonize::kEuroRelPeaceTreaty) != 0) {
            return false;
        }

        // Explicit MS-DOS war/hostility bits (0x02 hostile, 0x08 war intent, 0x10 King's war).
        // Note: 0x80 is Privateer piracy suspicion (kEuroRelPiracy), NOT war.
        constexpr uint8_t kWarBits =
            Colonize::kEuroRelHostile | Colonize::kEuroRelWarIntent | Colonize::kEuroRelKingsWar;
        if ((relAB & kWarBits) != 0 || (relBA & kWarBits) != 0) {
            return true;
        }

        // Met on both sides (0x20) with neither active peace (0x40) nor broken-treaty flag (0x01)
        if ((relAB & Colonize::kEuroRelMet) != 0 &&
            (relBA & Colonize::kEuroRelMet) != 0 &&
            (relAB & Colonize::kEuroRelPeaceTreaty) == 0 &&
            (relBA & Colonize::kEuroRelPeaceTreaty) == 0 &&
            (relAB & Colonize::kEuroRelBrokenTreaty) == 0 &&
            (relBA & Colonize::kEuroRelBrokenTreaty) == 0) {
            return true;
        }

        if ((state.getPlayer(nationA).diplomacy & (1 << nationB)) != 0 ||
            (state.getPlayer(nationB).diplomacy & (1 << nationA)) != 0) {
            return true;
        }
    }

    return false;
}

void CombatSystem::setWar(GameState& state, uint8_t nationA, uint8_t nationB, bool atWar) {
    if (nationA == nationB) {
        return;
    }

    const bool isAIndian = (nationA >= 4);
    const bool isBIndian = (nationB >= 4);

    if (isAIndian || isBIndian) {
        const uint8_t indNation = isAIndian ? nationA : nationB;
        const uint8_t euroNation = isAIndian ? nationB : nationA;
        NativeSystem::setAttitude(state, indNation, euroNation,
                                  atWar ? TribalAttitude::War : TribalAttitude::Content);
        return;
    }

    if (nationA < Colonize::NUM_NATIONS && nationB < Colonize::NUM_NATIONS) {
        auto& natA = state.getNation(nationA);
        auto& natB = state.getNation(nationB);
        constexpr uint8_t kClearWarBits =
            Colonize::kEuroRelHostile | Colonize::kEuroRelWarIntent | Colonize::kEuroRelKingsWar;
        if (atWar) {
            constexpr uint8_t kClearNonWarBits =
                Colonize::kEuroRelPeaceTreaty | Colonize::kEuroRelBrokenTreaty;
            natA.euroRelation[nationB] = static_cast<uint8_t>(
                (natA.euroRelation[nationB] & ~kClearNonWarBits) |
                Colonize::kEuroRelHostile | Colonize::kEuroRelMet);
            natB.euroRelation[nationA] = static_cast<uint8_t>(
                (natB.euroRelation[nationA] & ~kClearNonWarBits) |
                Colonize::kEuroRelHostile | Colonize::kEuroRelMet);
            state.getPlayer(nationA).diplomacy |= static_cast<uint8_t>(1 << nationB);
            state.getPlayer(nationB).diplomacy |= static_cast<uint8_t>(1 << nationA);
        } else {
            natA.euroRelation[nationB] = static_cast<uint8_t>(
                (natA.euroRelation[nationB] & ~kClearWarBits) | Colonize::kEuroRelMet);
            natB.euroRelation[nationA] = static_cast<uint8_t>(
                (natB.euroRelation[nationA] & ~kClearWarBits) | Colonize::kEuroRelMet);
            if ((natA.euroRelation[nationB] & Colonize::kEuroRelPeaceTreaty) == 0) {
                natA.euroRelation[nationB] |= Colonize::kEuroRelBrokenTreaty;
            }
            if ((natB.euroRelation[nationA] & Colonize::kEuroRelPeaceTreaty) == 0) {
                natB.euroRelation[nationA] |= Colonize::kEuroRelBrokenTreaty;
            }
            state.getPlayer(nationA).diplomacy &= static_cast<uint8_t>(~(1 << nationB));
            state.getPlayer(nationB).diplomacy &= static_cast<uint8_t>(~(1 << nationA));
        }

        const int humanIdx = state.getHumanPlayerIndex();
        if (humanIdx >= 0) {
            const auto humanNat = static_cast<uint8_t>(humanIdx);
            const int16_t rel = atWar ? 0 : static_cast<int16_t>(std::max<int>(1, state.getTurn()));
            if (nationA == humanNat) {
                state.setNationRelation(nationB, rel);
            } else if (nationB == humanNat) {
                state.setNationRelation(nationA, rel);
            }
        }
    }
}

bool CombatSystem::hasPeaceTreaty(const GameState& state, uint8_t nationA, uint8_t nationB) {
    if (nationA == nationB) {
        return true;
    }
    if (nationA >= Colonize::NUM_NATIONS || nationB >= Colonize::NUM_NATIONS) {
        return !isAtWar(state, nationA, nationB);
    }
    if (isAtWar(state, nationA, nationB)) {
        return false;
    }
    return (state.getNation(nationA).euroRelation[nationB] & Colonize::kEuroRelPeaceTreaty) != 0 &&
           (state.getNation(nationB).euroRelation[nationA] & Colonize::kEuroRelPeaceTreaty) != 0;
}

void CombatSystem::setPeaceTreaty(GameState& state, uint8_t nationA, uint8_t nationB, bool hasTreaty) {
    if (nationA == nationB) {
        return;
    }
    if (nationA >= Colonize::NUM_NATIONS || nationB >= Colonize::NUM_NATIONS) {
        setWar(state, nationA, nationB, !hasTreaty);
        return;
    }
    if (hasTreaty) {
        setWar(state, nationA, nationB, false);
        state.getNation(nationA).euroRelation[nationB] = static_cast<uint8_t>(
            (state.getNation(nationA).euroRelation[nationB] & ~Colonize::kEuroRelBrokenTreaty) |
            Colonize::kEuroRelPeaceTreaty | Colonize::kEuroRelMet);
        state.getNation(nationB).euroRelation[nationA] = static_cast<uint8_t>(
            (state.getNation(nationB).euroRelation[nationA] & ~Colonize::kEuroRelBrokenTreaty) |
            Colonize::kEuroRelPeaceTreaty | Colonize::kEuroRelMet);
        const int humanIdx = state.getHumanPlayerIndex();
        if (humanIdx >= 0) {
            const auto humanNat = static_cast<uint8_t>(humanIdx);
            const int16_t treatyRef = static_cast<int16_t>(state.getTurn() + 16);
            if (nationA == humanNat) {
                state.setNationRelation(nationB, treatyRef);
            } else if (nationB == humanNat) {
                state.setNationRelation(nationA, treatyRef);
            }
        }
    } else {
        state.getNation(nationA).euroRelation[nationB] = static_cast<uint8_t>(
            (state.getNation(nationA).euroRelation[nationB] & ~Colonize::kEuroRelPeaceTreaty) |
            Colonize::kEuroRelBrokenTreaty | Colonize::kEuroRelMet);
        state.getNation(nationB).euroRelation[nationA] = static_cast<uint8_t>(
            (state.getNation(nationB).euroRelation[nationA] & ~Colonize::kEuroRelPeaceTreaty) |
            Colonize::kEuroRelBrokenTreaty | Colonize::kEuroRelMet);
    }
}

CombatIntent CombatSystem::checkCombatIntent(
    const GameState& state,
    const Colonize::GameData& gameData,
    int attackingUnitIndex,
    int toX, int toY
) {
    CombatIntent intent;
    const auto* attacker = state.getUnit(attackingUnitIndex);
    if (!attacker || attacker->type == 0xFF) {
        return intent;
    }

    const bool isNavalAttacker = MovementSystem::isNavalUnit(gameData, attacker->type);
    const auto* attInfo = gameData.getUnitByIndex(attacker->type);
    const bool canLandAttack = (attInfo != nullptr && attInfo->attack > 0);

    // 1. Check Indian Village
    const int vIdx = state.getTribeIndexAt(toX, toY);
    if (vIdx >= 0) {
        const auto& village = state.getTribes()[vIdx];
        intent.targetVillageIndex = vIdx;
        intent.targetNation = village.nation;

        const bool isMissionary =
            (attacker->type == static_cast<uint8_t>(Colonize::UnitType::Missionary));
        if (isAtWar(state, attacker->owner, village.nation)) {
            if (isMissionary) {
                intent.status = CombatIntentStatus::IndianAttackPrompt;
            } else if (isNavalAttacker || !canLandAttack) {
                intent.status = CombatIntentStatus::CannotAttack;
            } else {
                intent.status = CombatIntentStatus::AttackHostileVillage;
            }
        } else {
            intent.status = CombatIntentStatus::IndianAttackPrompt;
        }
        return intent;
    }

    // 2. Check Foreign Colony (or REF vs Rebel colony during Revolution)
    const auto* col = state.getColonyAt(toX, toY);
    if (col) {
        const bool unitIsRef = state.isRevolution() && isToryUnit(state, *attacker);
        const bool colIsRef = state.isRevolution() && UnitActionSystem::isRefOccupiedColony(state, *col);
        const bool sameRefFaction = (unitIsRef && colIsRef);
        const bool revMismatch = state.isRevolution() &&
                                 (unitIsRef != colIsRef) &&
                                 (col->nation == attacker->owner ||
                                  (colIsRef && static_cast<int>(attacker->owner) == state.getHumanPlayerIndex()));
        if (!sameRefFaction && (col->nation != attacker->owner || revMismatch)) {
            const int colIdx = state.getColonyIndexAt(toX, toY);
            intent.targetColonyIndex = colIdx;
            intent.targetNation = col->nation;

            if (revMismatch || isAtWar(state, attacker->owner, col->nation)) {
                if (isNavalAttacker || !canLandAttack) {
                    intent.status = CombatIntentStatus::CannotAttack;
                } else {
                    intent.status = CombatIntentStatus::AttackHostileColony;
                }
            } else {
                const auto attType = static_cast<Colonize::UnitType>(attacker->type);
                const bool isPeacefulColonyVisitor =
                    attType == Colonize::UnitType::Scout ||
                    attType == Colonize::UnitType::WagonTrain ||
                    attType == Colonize::UnitType::Caravel ||
                    attType == Colonize::UnitType::Merchantman ||
                    attType == Colonize::UnitType::Galleon;
                if (isPeacefulColonyVisitor) {
                    intent.status = CombatIntentStatus::PeaceTreatyPrompt;
                } else if (isNavalAttacker || !canLandAttack) {
                    intent.status = CombatIntentStatus::CannotAttack;
                } else {
                    intent.status = CombatIntentStatus::PeaceTreatyPrompt;
                }
            }
            return intent;
        }
    }

    // 3. Check Units on Tile
    const auto& units = state.getUnits();
    for (size_t i = 0; i < units.size(); ++i) {
        const auto& target = units[i];
        if (target.type == 0xFF || target.isInEuropeOrTransit()) {
            continue;
        }
        if (target.x != toX || target.y != toY) {
            continue;
        }

        const bool isNavalTarget = MovementSystem::isNavalUnit(gameData, target.type);
        if (!isNavalAttacker && !isNavalTarget &&
            ((col == nullptr && MovementSystem::isWaterTile(state, toX, toY)) ||
             MovementSystem::getCarrierUnitIndex(state, gameData, static_cast<int>(i)) >= 0)) {
            continue;
        }

        // Revolutionary War: Rebel and Tory forces are hostile even if sharing European nation ID
        if (state.isRevolution() && target.owner == attacker->owner) {
            const bool isAttackerTory = isToryUnit(state, *attacker);
            const bool isTargetTory = isToryUnit(state, target);
            if (isAttackerTory != isTargetTory) {
                if (isNavalAttacker != isNavalTarget) {
                    continue;
                }
                intent.targetUnitIndex = static_cast<int>(i);
                intent.targetNation = target.owner;
                if (isNavalAttacker) {
                    const bool isAttackerWarship = (attInfo != nullptr && attInfo->attack > 0);
                    intent.status = isAttackerWarship
                        ? CombatIntentStatus::AttackHostileUnit
                        : CombatIntentStatus::InvalidPrivateer;
                } else if (!canLandAttack) {
                    intent.status = CombatIntentStatus::CannotAttack;
                } else {
                    intent.status = CombatIntentStatus::AttackHostileUnit;
                }
                return intent;
            }
        }

        if (target.owner == attacker->owner) {
            continue;
        }

        // Naval attacker vs Naval target
        if (isNavalAttacker && isNavalTarget) {
            intent.targetUnitIndex = static_cast<int>(i);
            intent.targetNation = target.owner;

            const bool isAttackerWarship = (attInfo != nullptr && attInfo->attack > 0);
            if (!isAttackerWarship) {
                intent.status = CombatIntentStatus::InvalidPrivateer;
                return intent;
            }

            const bool isPrivateerAction = (attacker->type == static_cast<uint8_t>(Colonize::UnitType::Privateer) ||
                                            target.type == static_cast<uint8_t>(Colonize::UnitType::Privateer));
            if (isPrivateerAction) {
                intent.status = CombatIntentStatus::AttackHostileUnit;
                return intent;
            }

            if (isAtWar(state, attacker->owner, target.owner)) {
                intent.status = CombatIntentStatus::AttackHostileUnit;
            } else {
                intent.status = CombatIntentStatus::PeaceTreatyPrompt;
            }
            return intent;
        }

        // Land attacker vs Land target
        if (!isNavalAttacker && !isNavalTarget) {
            intent.targetUnitIndex = static_cast<int>(i);
            intent.targetNation = target.owner;

            if (!canLandAttack) {
                intent.status = CombatIntentStatus::CannotAttack;
                return intent;
            }

            if (target.owner >= 4) {
                if (isAtWar(state, attacker->owner, target.owner)) {
                    intent.status = CombatIntentStatus::AttackHostileUnit;
                } else {
                    intent.status = CombatIntentStatus::IndianAttackPrompt;
                }
            } else {
                if (isAtWar(state, attacker->owner, target.owner)) {
                    intent.status = CombatIntentStatus::AttackHostileUnit;
                } else {
                    intent.status = CombatIntentStatus::PeaceTreatyPrompt;
                }
            }
            return intent;
        }
    }

    return intent;
}

// =============================================================================
// 2. Strongest Defender Selection (Story 6.3 & Paul Revere)
// =============================================================================

int CombatSystem::findStrongestDefender(
    GameState& state,
    const Colonize::GameData& gameData,
    int toX, int toY,
    int attackingUnitIndex
) {
    int bestDefenderIdx = -1;
    float bestDefenseValue = -1.0f;

    const auto* col = state.getColonyAt(toX, toY);
    const int colIdx = col ? state.getColonyIndexAt(toX, toY) : -1;
    const auto* attacker = (attackingUnitIndex >= 0) ? state.getUnit(attackingUnitIndex) : nullptr;
    const bool hasExplicitAttacker = (attacker != nullptr && attacker->type != 0xFF);
    const bool attackerIsNaval = hasExplicitAttacker && MovementSystem::isNavalUnit(gameData, attacker->type);

    // Check outside garrison units on the tile
    const auto& units = state.getUnits();
    for (size_t i = 0; i < units.size(); ++i) {
        const auto& u = units[i];
        if (u.type == 0xFF || u.isInEuropeOrTransit() || u.x != toX || u.y != toY) {
            continue;
        }
        const bool uIsNaval = MovementSystem::isNavalUnit(gameData, u.type);
        if (hasExplicitAttacker) {
            if (uIsNaval != attackerIsNaval) {
                continue;
            }
        } else if (col != nullptr && uIsNaval) {
            continue;
        }
        if (col) {
            const bool colIsRef = UnitActionSystem::isRefOccupiedColony(state, *col);
            const bool unitIsRef = isToryUnit(state, u);
            if (u.owner != col->nation) {
                if (!(state.isRevolution() && colIsRef && unitIsRef)) {
                    continue;
                }
            } else if (state.isRevolution() && unitIsRef != colIsRef) {
                continue;
            }
        }

        const float baseDef = getBaseDefense(gameData, u.type);
        float defScore = baseDef;
        if (isVeteran(u)) {
            defScore *= 1.5f;
        }
        if (u.order == UnitActionSystem::kOrderFortified) {
            defScore *= 1.5f;
        }

        if (defScore > bestDefenseValue) {
            bestDefenseValue = defScore;
            bestDefenderIdx = static_cast<int>(i);
        }
    }

    // Paul Revere Founding Father Trait:
    // If a colony with no military defenders is attacked, and warehouse has >= 50 muskets,
    // an unarmed colonist inside the settlement equips 50 muskets to defend as a Soldier (minuteman)!
    if (col && colIdx >= 0) {
        bool hasMilitaryGarrison = false;
        if (bestDefenderIdx >= 0) {
            const auto* bestU = state.getUnit(bestDefenderIdx);
            if (bestU) {
                const auto uType = static_cast<Colonize::UnitType>(bestU->type);
                if (uType == Colonize::UnitType::Soldier ||
                    uType == Colonize::UnitType::Dragoon ||
                    uType == Colonize::UnitType::Artillery ||
                    uType == Colonize::UnitType::ToryRegular ||
                    uType == Colonize::UnitType::ToryCavalry ||
                    uType == Colonize::UnitType::ContinentalArmy ||
                    uType == Colonize::UnitType::ContinentalCavalry) {
                    hasMilitaryGarrison = true;
                }
            }
        }

        if (!hasMilitaryGarrison &&
            state.hasFoundingFather(col->nation, Colonize::FoundingFatherId::PaulRevere)) {
            auto& mutableCol = state.getColonies()[colIdx];
            const size_t kMusketsCargoIndex = static_cast<size_t>(Colonize::CargoType::Muskets);
            if (kMusketsCargoIndex < 16 && mutableCol.stock[kMusketsCargoIndex] >= 50) {
                if (bestDefenderIdx >= 0) {
                    auto* bestU = state.getUnit(bestDefenderIdx);
                    if (bestU && bestU->type == static_cast<uint8_t>(Colonize::UnitType::Colonist)) {
                        mutableCol.stock[kMusketsCargoIndex] -= 50;
                        bestU->type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
                        bestDefenseValue = getBaseDefense(gameData, bestU->type) * 1.5f;
                    }
                } else if (mutableCol.population > 0) {
                    mutableCol.stock[kMusketsCargoIndex] -= 50;

                    Colonize::UnitData minuteman{};
                    minuteman.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
                    minuteman.owner = col->nation;
                    minuteman.x = static_cast<uint16_t>(toX);
                    minuteman.y = static_cast<uint16_t>(toY);
                    minuteman.profession = 19; // Free Colonist base
                    minuteman.order = UnitActionSystem::kOrderFortified;

                    const int newUnitIdx = state.addUnit(minuteman);
                    bestDefenderIdx = newUnitIdx;
                    bestDefenseValue = getBaseDefense(gameData, minuteman.type) * 1.5f;
                }
            }
        }
    }

    return bestDefenderIdx;
}

// =============================================================================
// 3. Combat Strength & Odds Calculation (Story 6.1)
// =============================================================================

float CombatSystem::getBaseAttack(const Colonize::GameData& gameData, uint8_t unitType) {
    const auto* info = gameData.getUnitByIndex(unitType);
    if (info) {
        return static_cast<float>(info->attack);
    }
    return 1.0f;
}

float CombatSystem::getBaseDefense(const Colonize::GameData& gameData, uint8_t unitType) {
    const auto* info = gameData.getUnitByIndex(unitType);
    if (info) {
        return static_cast<float>(info->combat);
    }
    return 1.0f;
}

bool CombatSystem::isVeteran(const Colonize::UnitData& unit) {
    if (unit.profession == static_cast<uint8_t>(Colonize::Profession::VeteranSoldier) ||
        unit.profession == static_cast<uint8_t>(Colonize::Profession::VeteranDragoon)) {
        return true;
    }
    const auto uType = static_cast<Colonize::UnitType>(unit.type);
    return (uType == Colonize::UnitType::ToryRegular ||
            uType == Colonize::UnitType::ToryCavalry ||
            uType == Colonize::UnitType::ContinentalArmy ||
            uType == Colonize::UnitType::ContinentalCavalry);
}

CombatOdds CombatSystem::calculateCombatOdds(
    const GameState& state,
    const Colonize::GameData& gameData,
    int attackerUnitIndex,
    int defenderUnitIndex,
    int defenderColonyIndex,
    int defenderVillageIndex
) {
    CombatOdds odds;
    odds.attackerUnitIndex = attackerUnitIndex;
    odds.defenderUnitIndex = defenderUnitIndex;
    odds.defenderColonyIndex = defenderColonyIndex;
    odds.defenderVillageIndex = defenderVillageIndex;

    const auto* attacker = state.getUnit(attackerUnitIndex);
    const auto* defender = (defenderUnitIndex >= 0) ? state.getUnit(defenderUnitIndex) : nullptr;

    if (!attacker) {
        return odds;
    }

    odds.attackerType = attacker->type;
    odds.attackerOwner = attacker->owner;
    const auto* attInfo = gameData.getUnitByIndex(attacker->type);
    odds.attackerName = attInfo ? attInfo->name : "Attacker";

    int targetX = attacker->x;
    int targetY = attacker->y;

    if (defender) {
        odds.defenderType = defender->type;
        odds.defenderOwner = defender->owner;
        const auto* defInfo = gameData.getUnitByIndex(defender->type);
        odds.defenderName = defInfo ? defInfo->name : "Defender";
        targetX = defender->x;
        targetY = defender->y;
    } else if (defenderColonyIndex >= 0 && defenderColonyIndex < static_cast<int>(state.getColonies().size())) {
        const auto& col = state.getColonies()[defenderColonyIndex];
        odds.defenderOwner = col.nation;
        odds.defenderName = col.name;
        targetX = col.x;
        targetY = col.y;
    } else if (defenderVillageIndex >= 0 && defenderVillageIndex < static_cast<int>(state.getTribes().size())) {
        const auto& tr = state.getTribes()[defenderVillageIndex];
        odds.defenderOwner = tr.nation;
        const uint8_t indNorm = NativeSystem::getNormalizedNation(tr.nation);
        if (indNorm < gameData.getTribes().size()) {
            odds.defenderName = gameData.getTribes()[indNorm].singularName + " Village";
        } else {
            odds.defenderName = "Indian Village";
        }
        targetX = tr.x;
        targetY = tr.y;
    }

    const auto& miscLabels = gameData.getLabelSectionLines("MISC");
    auto getCombatLabel = [&miscLabels](size_t idx, const char* fallback) -> std::string {
        if (idx < miscLabels.size() && !miscLabels[idx].empty()) {
            return miscLabels[idx];
        }
        return fallback;
    };

    // 1. Base Strengths
    odds.baseAttack = getBaseAttack(gameData, attacker->type);
    odds.baseDefense = defender ? getBaseDefense(gameData, defender->type) : 1.0f;

    // Francis Drake Founding Father Trait (+50% on Privateer)
    if (attacker->type == static_cast<uint8_t>(Colonize::UnitType::Privateer) &&
        state.hasFoundingFather(attacker->owner, Colonize::FoundingFatherId::FrancisDrake)) {
        odds.attackModifiers.push_back({ getCombatLabel(90, "Drake"), 50 });
    }
    if (defender && defender->type == static_cast<uint8_t>(Colonize::UnitType::Privateer) &&
        state.hasFoundingFather(defender->owner, Colonize::FoundingFatherId::FrancisDrake)) {
        odds.defenseModifiers.push_back({ getCombatLabel(90, "Drake"), 50 });
    }

    // 2. Attacker Modifiers
    if (isVeteran(*attacker)) {
        odds.attackModifiers.push_back({ getCombatLabel(65, "Veteran"), 50 });
    }

    const auto attType = static_cast<Colonize::UnitType>(attacker->type);
    const auto t0 = state.getTile(0, targetX, targetY);
    const auto* terrain = getTerrainAtTile(targetX, targetY, state, &gameData);
    const bool isOpenLand = (!Colonize::isWaterTile(t0.full) && terrain && !terrain->forested &&
                             terrain->name != "Mountains" && terrain->name != "Hills" &&
                             defenderColonyIndex < 0 && defenderVillageIndex < 0);
    const bool isLandAttacker = !MovementSystem::isNavalUnit(gameData, attacker->type);

    const bool isMountedAttacker = (attType == Colonize::UnitType::Dragoon ||
                                    attType == Colonize::UnitType::ContinentalCavalry ||
                                    attType == Colonize::UnitType::ToryCavalry ||
                                    attType == Colonize::UnitType::MountedBrave ||
                                    attType == Colonize::UnitType::MountedWarrior);

    if (attType == Colonize::UnitType::Artillery) {
        if (defenderColonyIndex >= 0 || isOpenLand) {
            odds.attackModifiers.push_back({ getCombatLabel(77, "Attack Bonus"), 100 });
        }
    } else if (isLandAttacker) {
        // MicroProse Colonization manual: surprise attacker always receives +50%
        odds.attackModifiers.push_back({ getCombatLabel(77, "Attack Bonus"), 50 });
        if (isMountedAttacker && isOpenLand) {
            odds.attackModifiers.push_back({ "Mounted Charge", 50 });
        }
    }

    const bool isRoughTerrain = (terrain && (terrain->forested || terrain->name == "Mountains" || terrain->name == "Hills"));
    const int terrainDefPercent = terrain ? (terrain->defensiveBonus * 25) : 0;

    if (attacker->owner >= 4 && isRoughTerrain && defender && defender->owner < 4) {
        const bool isScout = (defender->type == static_cast<uint8_t>(Colonize::UnitType::Scout));
        if (!isScout && terrainDefPercent > 0) {
            odds.attackModifiers.push_back({ getCombatLabel(78, "Ambush"), terrainDefPercent });
        }
    } else if (defender && (defender->type == static_cast<uint8_t>(Colonize::UnitType::ToryRegular) ||
                            defender->type == static_cast<uint8_t>(Colonize::UnitType::ToryCavalry)) &&
               isRoughTerrain && defenderColonyIndex < 0) {
        if (terrainDefPercent > 0) {
            odds.attackModifiers.push_back({ getCombatLabel(78, "Ambush"), terrainDefPercent });
        }
    }

    if (attacker->owner == static_cast<uint8_t>(Colonize::Nation::Spanish) &&
        (defenderVillageIndex >= 0 || (defender && defender->owner >= 4))) {
        odds.attackModifiers.push_back({ getCombatLabel(82, "Spain Bonus"), 50 });
    }

    const int remSubPoints = MovementSystem::getRemainingSubPoints(gameData, *attacker, state);
    if (remSubPoints < MovementSystem::kSubPointsPerMove) {
        const int fatiguePenalty = static_cast<int>(std::round((1.0f - static_cast<float>(remSubPoints) / static_cast<float>(MovementSystem::kSubPointsPerMove)) * -100.0f));
        if (fatiguePenalty < 0) {
            odds.attackModifiers.push_back({ getCombatLabel(76, "Fatigue"), fatiguePenalty });
        }
    }

    // 3. Defender Modifiers
    if (defender) {
        if (isVeteran(*defender)) {
            odds.defenseModifiers.push_back({ getCombatLabel(65, "Veteran"), 50 });
        }

        if (defender->order == UnitActionSystem::kOrderFortified) {
            odds.defenseModifiers.push_back({ getCombatLabel(81, "Fortified"), 50 });
        }

        if (defender->type == static_cast<uint8_t>(Colonize::UnitType::Artillery)) {
            if (defenderColonyIndex < 0) {
                odds.defenseModifiers.push_back({ getCombatLabel(84, "Artillery In Open"), -75 });
            } else {
                odds.defenseModifiers.push_back({ "Artillery Defense", 100 });
            }
        }
    }

    if (defenderColonyIndex < 0 && terrainDefPercent > 0) {
        odds.defenseModifiers.push_back({ getCombatLabel(79, "Terrain"), terrainDefPercent });
    }

    if (defenderColonyIndex >= 0 && defenderColonyIndex < static_cast<int>(state.getColonies().size())) {
        const auto& col = state.getColonies()[defenderColonyIndex];
        const int stockadeTier = Colony::getBuildingTier(col.buildings.stockade);
        if (stockadeTier >= 3) {
            odds.defenseModifiers.push_back({ getCombatLabel(80, "Colony"), 200 });
        } else if (stockadeTier == 2) {
            odds.defenseModifiers.push_back({ getCombatLabel(80, "Colony"), 150 });
        } else if (stockadeTier == 1) {
            odds.defenseModifiers.push_back({ getCombatLabel(80, "Colony"), 100 });
        }

        // Note that artillery defending in a fortified colony receives a 75% bonus against Indian raids
        if (defender && defender->type == static_cast<uint8_t>(Colonize::UnitType::Artillery) &&
            stockadeTier >= 1 && attacker && attacker->owner >= 4) {
            odds.defenseModifiers.push_back({ getCombatLabel(129, "Artillery Vs. Raid"), 75 });
        }

        // Revolutionary War colony modifiers (Story 7.3)
        if (state.isRevolution()) {
            const int solPct = Colony::getSonsOfLibertyPercent(col, state);
            const bool isAttackerTory = (attacker && isToryUnit(state, *attacker));
            const bool isDefenderTory = (defender && isToryUnit(state, *defender));

            // Popular Support combat bonus: Rebel forces get SoL %, Tory forces get Tory % (100 - SoL %)
            if (isAttackerTory) {
                if (100 - solPct > 0) {
                    odds.attackModifiers.push_back({ "Tory Support", 100 - solPct });
                }
            } else {
                if (solPct > 0) {
                    odds.attackModifiers.push_back({ "Popular Support", solPct });
                }
            }

            if (isDefenderTory) {
                if (100 - solPct > 0) {
                    odds.defenseModifiers.push_back({ "Tory Support", 100 - solPct });
                }
            } else {
                if (solPct > 0) {
                    odds.defenseModifiers.push_back({ "Popular Support", solPct });
                }
            }

            // REF Bombardment bonus (+50% for King's troops attacking colony)
            if (isAttackerTory) {
                odds.attackModifiers.push_back({ "REF Bombardment", 50 });
            }

            // Allied Bombardment bonus (+50% for Rebel troops attacking Tory-held colonies if foreign intervention occurred)
            if (!isAttackerTory && isDefenderTory && state.isForeignInterventionOccurred()) {
                odds.attackModifiers.push_back({ "Allied Bombardment", 50 });
            }
        }
    }

    // 4. Effective Values Computation
    float attMult = 1.0f;
    for (const auto& m : odds.attackModifiers) {
        attMult += (static_cast<float>(m.percent) / 100.0f);
    }
    attMult = std::max(0.1f, attMult);
    odds.effectiveAttack = odds.baseAttack * attMult;

    float defMult = 1.0f;
    for (const auto& m : odds.defenseModifiers) {
        defMult += (static_cast<float>(m.percent) / 100.0f);
    }
    defMult = std::max(0.1f, defMult);
    odds.effectiveDefense = odds.baseDefense * defMult;

    const float totalStr = odds.effectiveAttack + odds.effectiveDefense;
    if (totalStr > 0.001f) {
        odds.attackerWinProbability = odds.effectiveAttack / totalStr;
    } else {
        odds.attackerWinProbability = 0.5f;
    }
    odds.attackerWinPercent = static_cast<int>(std::round(odds.attackerWinProbability * 100.0f));
    odds.attackerWinPercent = std::clamp(odds.attackerWinPercent, 1, 99);

    return odds;
}

// =============================================================================
// 4. Battle Resolution & Loss Cascade Hierarchy (Story 6.2)
// =============================================================================

CombatResult CombatSystem::resolveCombat(
    GameState& state,
    const Colonize::GameData& gameData,
    const CombatOdds& odds,
    std::optional<bool> forceAttackerWin
) {
    CombatResult result;
    result.odds = odds;

    if (forceAttackerWin.has_value()) {
        result.attackerWon = forceAttackerWin.value();
    } else {
        static std::random_device rd;
        static std::mt19937 gen(rd());
        std::uniform_real_distribution<float> dis(0.0f, 1.0f);
        result.attackerWon = (dis(gen) < odds.attackerWinProbability);
    }

    int curAttackerIdx = odds.attackerUnitIndex;
    auto* attacker = state.getUnit(curAttackerIdx);
    const auto attackerTypeSaved = attacker ? static_cast<Colonize::UnitType>(attacker->type) : Colonize::UnitType::Colonist;
    if (attacker) {
        const int maxMoves = MovementSystem::getMaxSubPoints(gameData, *attacker, state);
        attacker->moves = static_cast<uint8_t>(maxMoves);
    }

    int losingUnitIdx = result.attackerWon ? odds.defenderUnitIndex : odds.attackerUnitIndex;
    auto* loser = state.getUnit(losingUnitIdx);
    const int winningUnitIdx = result.attackerWon ? odds.attackerUnitIndex : odds.defenderUnitIndex;
    auto* winner = state.getUnit(winningUnitIdx);
    bool shouldRemoveLoser = false;
    std::vector<int> lostShipPassengers;

    if (loser) {
        const auto loserType = static_cast<Colonize::UnitType>(loser->type);
        const uint8_t preDemoteType = loser->type;
        CombatLossType lossType = CombatLossType::None;

        auto getUnitDisplayName = [&gameData](uint8_t unitTypeIdx) -> std::string {
            const auto* uInfo = gameData.getUnitByIndex(unitTypeIdx);
            return uInfo ? uInfo->name : "";
        };
        auto getOwnerLabel = [&gameData](uint8_t owner) -> std::string {
            if (owner < gameData.getCountries().size()) {
                return gameData.getCountries()[owner].nationality;
            }
            if (owner >= 4) {
                const uint8_t indNorm = NativeSystem::getNormalizedNation(owner);
                if (indNorm < gameData.getTribes().size()) {
                    return gameData.getTribes()[indNorm].singularName;
                }
            }
            return "";
        };

        if (loserType == Colonize::UnitType::Dragoon ||
            loserType == Colonize::UnitType::ToryCavalry ||
            loserType == Colonize::UnitType::ContinentalCavalry) {
            if (loserType == Colonize::UnitType::Dragoon) {
                loser->type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
            } else if (loserType == Colonize::UnitType::ToryCavalry) {
                loser->type = static_cast<uint8_t>(Colonize::UnitType::ToryRegular);
            } else {
                loser->type = static_cast<uint8_t>(Colonize::UnitType::ContinentalArmy);
            }
            lossType = CombatLossType::Demoted;

            if (winner && winner->owner >= 4) {
                // Indian winner seizes horses from cavalry (manual p. 85)
                result.dialogName = "INDIANWIN2";
                if (winner->type == static_cast<uint8_t>(Colonize::UnitType::Brave)) {
                    winner->type = static_cast<uint8_t>(Colonize::UnitType::MountedBrave);
                } else if (winner->type == static_cast<uint8_t>(Colonize::UnitType::ArmedBrave)) {
                    winner->type = static_cast<uint8_t>(Colonize::UnitType::MountedWarrior);
                }
            } else {
                result.dialogName = "DEMOTE";
                result.stringTokens = {
                    getOwnerLabel(loser->owner),
                    getUnitDisplayName(preDemoteType),
                    getUnitDisplayName(loser->type)
                };
            }
        } else if (loserType == Colonize::UnitType::MountedWarrior) {
            loser->type = static_cast<uint8_t>(Colonize::UnitType::ArmedBrave);
            lossType = CombatLossType::Demoted;
            result.dialogName = "DEMOTE";
            result.stringTokens = {
                getOwnerLabel(loser->owner),
                getUnitDisplayName(preDemoteType),
                getUnitDisplayName(loser->type)
            };
        } else if (loserType == Colonize::UnitType::MountedBrave) {
            loser->type = static_cast<uint8_t>(Colonize::UnitType::Brave);
            lossType = CombatLossType::Demoted;
            result.dialogName = "DEMOTE";
            result.stringTokens = {
                getOwnerLabel(loser->owner),
                getUnitDisplayName(preDemoteType),
                getUnitDisplayName(loser->type)
            };
        } else if (UnitActionSystem::isREFUnit(state, *loser)) {
            // Royal units are eliminated when defeated in battle
            lossType = CombatLossType::Captured;
            shouldRemoveLoser = true;
            result.dialogName = "DEMOTE";
            result.stringTokens = {
                getOwnerLabel(loser->owner),
                getUnitDisplayName(preDemoteType),
                getUnitDisplayName(static_cast<uint8_t>(Colonize::UnitType::Colonist))
            };
        } else if (loserType == Colonize::UnitType::Soldier ||
                   loserType == Colonize::UnitType::ContinentalArmy) {
            loser->type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
            lossType = CombatLossType::Demoted;

            if (winner && winner->owner >= 4) {
                // Indian winner seizes muskets from infantry (manual p. 85)
                result.dialogName = "INDIANWIN1";
                if (winner->type == static_cast<uint8_t>(Colonize::UnitType::Brave)) {
                    winner->type = static_cast<uint8_t>(Colonize::UnitType::ArmedBrave);
                } else if (winner->type == static_cast<uint8_t>(Colonize::UnitType::MountedBrave)) {
                    winner->type = static_cast<uint8_t>(Colonize::UnitType::MountedWarrior);
                }
            } else {
                result.dialogName = "DEMOTE";
                result.stringTokens = {
                    getOwnerLabel(loser->owner),
                    getUnitDisplayName(preDemoteType),
                    getUnitDisplayName(loser->type)
                };
            }
        } else if (loserType == Colonize::UnitType::ArmedBrave) {
            loser->type = static_cast<uint8_t>(Colonize::UnitType::Brave);
            lossType = CombatLossType::Demoted;
            result.dialogName = "DEMOTE";
            result.stringTokens = {
                getOwnerLabel(loser->owner),
                getUnitDisplayName(preDemoteType),
                getUnitDisplayName(loser->type)
            };
        } else if (loserType == Colonize::UnitType::Colonist ||
                   loserType == Colonize::UnitType::Pioneer ||
                   loserType == Colonize::UnitType::Scout ||
                   loserType == Colonize::UnitType::Missionary ||
                   loserType == Colonize::UnitType::Brave) {
            lossType = CombatLossType::Captured;
            if (winner && winner->owner >= 4) {
                result.dialogName = "INDIANWIN0";
            } else {
                result.dialogName = "COLONISTCAPTURE";
                std::string loserNat = (loser->owner < gameData.getCountries().size())
                    ? gameData.getCountries()[loser->owner].nationality : "European";
                std::string winnerNat = (winner && winner->owner < gameData.getCountries().size())
                    ? gameData.getCountries()[winner->owner].nationality : "Foreign";
                result.stringTokens = { loserNat, winnerNat };
            }
            shouldRemoveLoser = true;
        } else if (loserType == Colonize::UnitType::Artillery) {
            if (!loser->isDamaged()) {
                loser->setDamaged(true);
                lossType = CombatLossType::DamagedArtillery;
                result.dialogName = "ARTILLERY";
                result.stringTokens = {
                    getOwnerLabel(loser->owner),
                    getUnitDisplayName(preDemoteType)
                };
            } else {
                lossType = CombatLossType::DestroyedArtillery;
                result.dialogName = "ARTILLERY2";
                result.stringTokens = {
                    getOwnerLabel(loser->owner),
                    getUnitDisplayName(preDemoteType)
                };
                shouldRemoveLoser = true;
            }
        } else if (loserType == Colonize::UnitType::Privateer) {
            lossType = CombatLossType::SunkPrivateer;
            result.dialogName = "SHIPSUNK";
            result.soundName = "ShipSinking";
            shouldRemoveLoser = true;
            lostShipPassengers = MovementSystem::getContainedUnits(state, gameData, losingUnitIdx);

            std::string loserNation = ""; // Privateer nationality is never disclosed
            std::string loserShipName = "Privateer";
            std::string winnerNation = "";
            std::string winnerShipName = "Warship";
            if (winner) {
                if (winner->type == static_cast<uint8_t>(Colonize::UnitType::Privateer)) {
                    winnerNation = "";
                    winnerShipName = "Privateer";
                } else {
                    if (winner->owner < gameData.getCountries().size()) {
                        winnerNation = gameData.getCountries()[winner->owner].nationality;
                    }
                    const auto* wInfo = gameData.getUnitByIndex(winner->type);
                    if (wInfo) winnerShipName = wInfo->name;
                }
            }
            result.stringTokens = { loserNation, loserShipName, winnerNation, winnerShipName };
        } else if (MovementSystem::isNavalUnit(gameData, loser->type)) {
            lossType = CombatLossType::DamagedShip;
            result.dialogName = "SHIPDAMAGE";
            result.soundName = "ShipDamaged";
            lostShipPassengers = MovementSystem::getContainedUnits(state, gameData, losingUnitIdx);
            loser->setDamaged(true);

            std::string damagedNation = "";
            if (loser->type != static_cast<uint8_t>(Colonize::UnitType::Privateer)) {
                if (loser->owner < gameData.getCountries().size()) {
                    damagedNation = gameData.getCountries()[loser->owner].nationality;
                }
            }
            const auto* lInfo = gameData.getUnitByIndex(loser->type);
            std::string damagedShipName = lInfo ? lInfo->name : "Ship";
            std::string repairPort = "home port";

            // Find nearest friendly colony with a drydock or shipyard (Story 6.2 & manual p. 86)
            const bool loserIsRef = state.isRevolution() && isToryUnit(state, *loser);
            int nearestDrydockColIdx = -1;
            int bestDist = 9999;
            for (size_t ci = 0; ci < state.getColonies().size(); ++ci) {
                const auto& col = state.getColonies()[ci];
                const bool colIsRef = state.isRevolution() && UnitActionSystem::isRefOccupiedColony(state, col);
                const bool sameFaction = loserIsRef ? colIsRef : (col.nation == loser->owner && !colIsRef);
                if (sameFaction && col.buildings.docks >= 2) {
                    int d = std::max(std::abs(col.x - loser->x), std::abs(col.y - loser->y));
                    if (d < bestDist) {
                        bestDist = d;
                        nearestDrydockColIdx = static_cast<int>(ci);
                    }
                }
            }

            const int oldShipX = static_cast<int>(loser->x);
            const int oldShipY = static_cast<int>(loser->y);
            const bool shipWasOnMap = !loser->isInEuropeOrTransit();
            if (nearestDrydockColIdx >= 0) {
                const auto& col = state.getColonies()[nearestDrydockColIdx];
                repairPort = col.name;
                loser->setMapPosition(col.x, col.y);
                loser->order = UnitActionSystem::kOrderSentry;
            } else {
                if (loser->type != static_cast<uint8_t>(Colonize::UnitType::Privateer)) {
                    if (loser->owner < gameData.getCountries().size()) {
                        repairPort = gameData.getCountries()[loser->owner].homePort;
                    }
                }
                loser->setEuropeTransitState(Colonize::EuropeTransitState::Docks, loser->owner);
                loser->order = UnitActionSystem::kOrderSentry;
            }
            if (shipWasOnMap) {
                state.updateUnitLayer1Bit(oldShipX, oldShipY);
            }
            if (!loser->isInEuropeOrTransit()) {
                state.updateUnitLayer1Bit(loser->x, loser->y);
            }
            result.stringTokens = { damagedNation, damagedShipName, repairPort };

            if (winner && MovementSystem::isNavalUnit(gameData, winner->type)) {
                const int emptyHolds = getAvailableCargoHolds(state, gameData, winningUnitIdx);
                const auto seizable = getSeizableCargoes(state, gameData, losingUnitIdx);

                const int humanIdx = state.getHumanPlayerIndex();
                const bool isHumanWinner = (humanIdx >= 0 && winner->owner == static_cast<uint8_t>(humanIdx));

                if (emptyHolds > 0 && !seizable.empty()) {
                    if (isHumanWinner && seizable.size() > static_cast<size_t>(emptyHolds)) {
                        // Human player has fewer empty holds than available cargo on defeated ship: prompt @PICKACARGO
                        result.requiresCargoChoice = true;
                        result.victorShipIndex = winningUnitIdx;
                        result.defeatedShipIndex = losingUnitIdx;
                        result.victorEmptyHolds = emptyHolds;
                        result.seizableCargoes = seizable;
                    } else {
                        // Auto-transfer up to emptyHolds (descending holdIndex to avoid compaction shifts)
                        std::vector<SeizableCargo> toTransfer(
                            seizable.begin(),
                            seizable.begin() + std::min<size_t>(seizable.size(), static_cast<size_t>(emptyHolds)));
                        std::sort(toTransfer.begin(), toTransfer.end(),
                                  [](const SeizableCargo& a, const SeizableCargo& b) {
                                      return a.holdIndex > b.holdIndex;
                                  });
                        for (const auto& item : toTransfer) {
                            int cType = -1, cAmt = 0;
                            if (transferSeizedCargo(state, winningUnitIdx, losingUnitIdx, item.holdIndex, cType, cAmt)) {
                                result.plunderedCargoType = cType;
                                result.plunderedCargoAmount = cAmt;
                            }
                        }

                        if (result.plunderedCargoAmount > 0) {
                            result.dialogName = "CARGOCAPTURE";
                            std::string loserNation = "";
                            if (loser->type != static_cast<uint8_t>(Colonize::UnitType::Privateer)) {
                                if (loser->owner < gameData.getCountries().size()) {
                                    loserNation = gameData.getCountries()[loser->owner].nationality;
                                } else {
                                    loserNation = "Foreign";
                                }
                            }
                            std::string winnerNation = "";
                            if (winner->type != static_cast<uint8_t>(Colonize::UnitType::Privateer)) {
                                if (winner->owner < gameData.getCountries().size()) {
                                    winnerNation = gameData.getCountries()[winner->owner].nationality;
                                } else {
                                    winnerNation = "Friendly";
                                }
                            }
                            const auto* wInfo = gameData.getUnitByIndex(winner->type);
                            std::string winnerShipName = wInfo ? wInfo->name : "Warship";
                            std::string cName = (result.plunderedCargoType >= 0 &&
                                                 result.plunderedCargoType < static_cast<int>(gameData.getCargos().size()))
                                ? gameData.getCargos()[result.plunderedCargoType].name : "Cargo";

                            result.stringTokens = { loserNation, cName, winnerNation, winnerShipName };
                            result.numberTokens = { result.plunderedCargoAmount };
                        }
                    }
                }
            }
        } else if (loserType == Colonize::UnitType::WagonTrain) {
            lossType = CombatLossType::CapturedWagon;
            std::string loserNat = (loser->owner < gameData.getCountries().size())
                ? gameData.getCountries()[loser->owner].nationality : "European";
            if (winner && winner->owner >= 4) {
                result.dialogName = "LOOTWAGONS";
                const uint8_t indNorm = NativeSystem::getNormalizedNation(winner->owner);
                std::string tribePlural = (indNorm < gameData.getTribes().size())
                    ? gameData.getTribes()[indNorm].pluralName : "Indians";
                std::string locName = "the wilderness";
                int bestDist = 999;
                for (const auto& c : state.getColonies()) {
                    int d = std::max(std::abs(c.x - loser->x), std::abs(c.y - loser->y));
                    if (d < bestDist && d <= 6) {
                        bestDist = d;
                        locName = c.name;
                    }
                }
                result.stringTokens = { tribePlural, "", "", locName };
                shouldRemoveLoser = true;
            } else {
                result.dialogName = "WAGONCAPTURE";
                std::string winnerNat = (winner && winner->owner < gameData.getCountries().size())
                    ? gameData.getCountries()[winner->owner].nationality : "Foreign";
                result.stringTokens = { loserNat, winnerNat };
                if (winner) {
                    loser->owner = winner->owner;
                }
            }
        } else if (loserType == Colonize::UnitType::Treasure) {
            lossType = CombatLossType::CapturedTreasure;
            result.dialogName = "LOOTCAPTURE";
            result.plunderedGold = static_cast<int>(loser->profession) * 100;
            std::string loserNat = (loser->owner < gameData.getCountries().size())
                ? gameData.getCountries()[loser->owner].nationality : "European";
            std::string winnerNat = (winner && winner->owner < gameData.getCountries().size())
                ? gameData.getCountries()[winner->owner].nationality : "Foreign";
            result.stringTokens = { loserNat, winnerNat };
            result.numberTokens = { result.plunderedGold };
            if (winner && winner->owner < Colonize::NUM_NATIONS) {
                const auto nat = static_cast<Colonize::Nation>(winner->owner);
                state.setGold(nat, state.getGold(nat) + result.plunderedGold);
            }
            shouldRemoveLoser = true;
        }

        const int loserNewType = shouldRemoveLoser ? -1 : loser->type;
        if (result.attackerWon) {
            result.defenderLoss = lossType;
            result.defenderNewType = loserNewType;
        } else {
            result.attackerLoss = lossType;
            result.attackerNewType = loserNewType;
        }
    }

    if (winner) {
        const auto winType = static_cast<Colonize::UnitType>(winner->type);
        if (winType == Colonize::UnitType::Soldier || winType == Colonize::UnitType::Dragoon) {
            const auto* winInfo = gameData.getUnitByIndex(static_cast<uint8_t>(winType));
            const std::string winUnitName = winInfo ? winInfo->name : "";
            if (isVeteran(*winner)) {
                // During revolution, Veteran troops harden into the Continental Army / Cavalry upon victory
                if (state.isRevolution() && winner->owner < 4) {
                    if (winType == Colonize::UnitType::Dragoon ||
                        winner->profession == static_cast<uint8_t>(Colonize::Profession::VeteranDragoon)) {
                        winner->type = static_cast<uint8_t>(Colonize::UnitType::ContinentalCavalry);
                        result.dialogName = "CONTINENTAL";
                        result.stringTokens = { winUnitName };
                        result.numberTokens.clear();
                    } else if (winType == Colonize::UnitType::Soldier ||
                               winner->profession == static_cast<uint8_t>(Colonize::Profession::VeteranSoldier)) {
                        winner->type = static_cast<uint8_t>(Colonize::UnitType::ContinentalArmy);
                        result.dialogName = "CONTINENTAL";
                        result.stringTokens = { winUnitName };
                        result.numberTokens.clear();
                    }
                }
            } else {
                const bool hasWashington = state.hasFoundingFather(winner->owner, Colonize::FoundingFatherId::GeorgeWashington);
                if (hasWashington) {
                    winner->profession = (winType == Colonize::UnitType::Dragoon)
                        ? static_cast<uint8_t>(Colonize::Profession::VeteranDragoon)
                        : static_cast<uint8_t>(Colonize::Profession::VeteranSoldier);
                    if (result.attackerWon) {
                        result.attackerPromotedToVeteran = true;
                    } else {
                        result.defenderPromotedToVeteran = true;
                    }
                    result.dialogName = "VETERAN";
                    result.stringTokens = { winUnitName };
                    result.numberTokens.clear();
                }
            }
        }
    }

    if (winner && winner->owner >= 4 && loser && loser->owner < 4 &&
        (result.dialogName == "INDIANWIN0" || result.dialogName == "INDIANWIN1" || result.dialogName == "INDIANWIN2")) {
        std::string tribePlural = "Indians";
        std::string tribeSingular = "Indian";
        const uint8_t indNorm = NativeSystem::getNormalizedNation(winner->owner);
        if (indNorm < gameData.getTribes().size()) {
            tribePlural = gameData.getTribes()[indNorm].pluralName;
            tribeSingular = gameData.getTribes()[indNorm].singularName;
        }

        std::string loserNation = "European";
        if (loser->owner < gameData.getCountries().size()) {
            loserNation = gameData.getCountries()[loser->owner].nationality;
        }
        const auto* lInfo = gameData.getUnitByIndex(odds.defenderUnitIndex == losingUnitIdx ? odds.defenderType : odds.attackerType);
        std::string loserUnitName = lInfo ? lInfo->name : "Unit";

        std::string locationName = "the wilderness";
        int bestDist = 999;
        for (const auto& c : state.getColonies()) {
            int d = std::max(std::abs(c.x - loser->x), std::abs(c.y - loser->y));
            if (d < bestDist && d <= 6) {
                bestDist = d;
                locationName = c.name;
            }
        }

        result.stringTokens = { tribePlural, loserNation, loserUnitName, locationName, tribeSingular };
    }

    int trackedRefIdx = odds.attackerUnitIndex;
    auto recordRemoval = [&](int remIdx) {
        if (trackedRefIdx >= 0 && remIdx <= trackedRefIdx) {
            ++result.removedAtOrBeforeAttacker;
            --trackedRefIdx;
        }
    };

    // Remove any passengers lost aboard a sunk or damaged ship (manual p. 86) so they are
    // never left stranded on open water.
    if (!lostShipPassengers.empty()) {
        std::sort(lostShipPassengers.rbegin(), lostShipPassengers.rend());
        lostShipPassengers.erase(
            std::unique(lostShipPassengers.begin(), lostShipPassengers.end()),
            lostShipPassengers.end());
        for (int pIdx : lostShipPassengers) {
            if (pIdx < 0 || pIdx >= static_cast<int>(state.getUnits().size()) || pIdx == losingUnitIdx) {
                continue;
            }
            state.removeUnit(pIdx);
            recordRemoval(pIdx);
            if (pIdx < losingUnitIdx) {
                --losingUnitIdx;
            }
            if (pIdx == curAttackerIdx) {
                curAttackerIdx = -1;
            } else if (pIdx < curAttackerIdx) {
                --curAttackerIdx;
            }
            if (result.victorShipIndex >= 0 && pIdx < result.victorShipIndex) {
                --result.victorShipIndex;
            }
            if (result.defeatedShipIndex >= 0 && pIdx < result.defeatedShipIndex) {
                --result.defeatedShipIndex;
            }
        }
    }

    // Safely remove the loser after winner promotion processing
    if (shouldRemoveLoser && losingUnitIdx >= 0) {
        state.removeUnit(losingUnitIdx);
        recordRemoval(losingUnitIdx);
        if (losingUnitIdx == curAttackerIdx) {
            curAttackerIdx = -1;
        } else if (losingUnitIdx < curAttackerIdx) {
            --curAttackerIdx;
        }
    }
    attacker = (curAttackerIdx >= 0) ? state.getUnit(curAttackerIdx) : nullptr;

    // Colony Siege & Conquest
    if (result.attackerWon && odds.defenderColonyIndex >= 0 &&
        odds.defenderColonyIndex < static_cast<int>(state.getColonies().size())) {
        const int colIdx = odds.defenderColonyIndex;
        bool defendersRemain = false;
        for (const auto& u : state.getUnits()) {
            if (u.type != 0xFF && !u.isInEuropeOrTransit() &&
                u.owner == odds.defenderOwner &&
                u.x == state.getColonies()[colIdx].x &&
                u.y == state.getColonies()[colIdx].y) {
                if (isMilitaryLandUnit(u.type) ||
                    u.type == static_cast<uint8_t>(Colonize::UnitType::Colonist) ||
                    u.type == static_cast<uint8_t>(Colonize::UnitType::Pioneer) ||
                    u.type == static_cast<uint8_t>(Colonize::UnitType::Scout) ||
                    u.type == static_cast<uint8_t>(Colonize::UnitType::Missionary)) {
                    defendersRemain = true;
                    break;
                }
            }
        }

        if (!defendersRemain && attacker) {
            if (attacker->owner >= 4) {
                // Attacker is a Native American Tribe (Story 6.3 & Native System)
                auto& col = state.getColonies()[colIdx];
                const std::string colonyName = col.name;
                const int colonyX = col.x;
                const int colonyY = col.y;

                std::string tribePlural = "Indians";
                std::string tribeSingular = "Indian";
                const uint8_t indNorm = NativeSystem::getNormalizedNation(attacker->owner);
                if (indNorm < gameData.getTribes().size()) {
                    tribePlural = gameData.getTribes()[indNorm].pluralName;
                    tribeSingular = gameData.getTribes()[indNorm].singularName;
                }

                std::string victimNation = "European";
                if (odds.defenderOwner < gameData.getCountries().size()) {
                    victimNation = gameData.getCountries()[odds.defenderOwner].nationality;
                }

                if (col.population <= 1) {
                    // Colony burned to the ground!
                    result.burnedColony = true;
                    result.dialogName = "INDIANBURNCOLONY";
                    result.soundName = "ColonyBurning";
                    result.stringTokens = { tribePlural, victimNation, "", colonyName };

                    // Clear surrounding layer 2 territory ownership
                    for (int dy = -1; dy <= 1; ++dy) {
                        for (int dx = -1; dx <= 1; ++dx) {
                            const int cx = colonyX + dx;
                            const int cy = colonyY + dy;
                            if (cx >= 0 && cx < state.getMapWidth() && cy >= 0 && cy < state.getMapHeight()) {
                                auto t2 = state.getTile(2, cx, cy);
                                if (((t2.full >> 4) & 0x0F) == odds.defenderOwner) {
                                    t2.full = static_cast<uint8_t>(0xF0u | (t2.full & 0x0Fu));
                                    state.setTile(2, cx, cy, t2);
                                }
                            }
                        }
                    }

                    // Remove colony from state
                    state.removeColony(colIdx);
                } else {
                    // Colony raided!
                    result.raidedColony = true;
                    result.dialogName = "INDIANSURPRISE";
                    result.soundName = "ColonyBurning";
                    result.stringTokens = { tribePlural, colonyName, tribeSingular };

                    // Check if colony warehouse has muskets or horses that can be seized (manual p. 85)
                    const size_t kMusketsIdx = static_cast<size_t>(Colonize::CargoType::Muskets);
                    const size_t kHorsesIdx = static_cast<size_t>(Colonize::CargoType::Horses);

                    if (attacker->type == static_cast<uint8_t>(Colonize::UnitType::Brave) ||
                        attacker->type == static_cast<uint8_t>(Colonize::UnitType::MountedBrave)) {
                        if (kMusketsIdx < 16 && col.stock[kMusketsIdx] >= 25) {
                            col.stock[kMusketsIdx] -= 25;
                            if (attacker->type == static_cast<uint8_t>(Colonize::UnitType::Brave)) {
                                attacker->type = static_cast<uint8_t>(Colonize::UnitType::ArmedBrave);
                            } else {
                                attacker->type = static_cast<uint8_t>(Colonize::UnitType::MountedWarrior);
                            }
                        }
                    }
                    if (attacker->type == static_cast<uint8_t>(Colonize::UnitType::Brave) ||
                        attacker->type == static_cast<uint8_t>(Colonize::UnitType::ArmedBrave)) {
                        if (kHorsesIdx < 16 && col.stock[kHorsesIdx] >= 25) {
                            col.stock[kHorsesIdx] -= 25;
                            if (attacker->type == static_cast<uint8_t>(Colonize::UnitType::Brave)) {
                                attacker->type = static_cast<uint8_t>(Colonize::UnitType::MountedBrave);
                            } else {
                                attacker->type = static_cast<uint8_t>(Colonize::UnitType::MountedWarrior);
                            }
                        }
                    }

                    // Reduce colony population by 1 and clear vacated tile/school slots
                    const int removedIdx = static_cast<int>(col.population) - 1;
                    if (col.population > 1) {
                        --col.population;
                        col.rebelDivisor = (col.rebelDivisor > 100) ? (col.rebelDivisor - 100) : 1;
                    }
                    if (removedIdx >= 1 && removedIdx < 32) {
                        col.occupation[removedIdx] = 0xFF;
                        col.profession[removedIdx] = 0xFF;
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
                    }
                }
            } else {
                // European or REF conquest
                const bool attackerIsRef = isToryUnit(state, *attacker);
                uint8_t conquerorNation = attacker->owner;
                if (attackerIsRef) {
                    if (state.getHeader().kingRefNation < 0) {
                        const int humanIdx = state.getHumanPlayerIndex();
                        int pickedRef = -1;
                        for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
                            if (n != humanIdx && state.getPlayerControl(n) == Colonize::PlayerControl::Withdrawn) {
                                pickedRef = n;
                                break;
                            }
                        }
                        if (pickedRef < 0) {
                            for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
                                if (n != static_cast<int>(attacker->owner) && n != humanIdx) {
                                    pickedRef = n;
                                    break;
                                }
                            }
                        }
                        if (pickedRef >= 0) {
                            state.getHeader().kingRefNation = static_cast<int16_t>(pickedRef);
                        }
                    }
                    if (state.getHeader().kingRefNation >= 0) {
                        conquerorNation = static_cast<uint8_t>(state.getHeader().kingRefNation);
                    }
                }
                resolveColonyCapture(state, gameData, colIdx, conquerorNation, result.plunderedGold);
                result.capturedColony = true;
                result.dialogName = "CAPTURED";

                const int oldAttX = static_cast<int>(attacker->x);
                const int oldAttY = static_cast<int>(attacker->y);
                attacker->setMapPosition(state.getColonies()[colIdx].x, state.getColonies()[colIdx].y);
                state.updateUnitLayer1Bit(oldAttX, oldAttY);
                state.updateUnitLayer1Bit(attacker->x, attacker->y);

                std::string conquerorNationName = "Foreign Power";
                if (attacker->owner < gameData.getCountries().size()) {
                    conquerorNationName = gameData.getCountries()[attacker->owner].nationality;
                }
                std::string colonyName = state.getColonies()[colIdx].name;
                result.stringTokens = { conquerorNationName, "", colonyName };
                result.numberTokens = { result.plunderedGold };
            }
        }
    }

    // Indian Village Destruction & Treasure Plunder
    if (result.attackerWon && odds.defenderVillageIndex >= 0 &&
        odds.defenderVillageIndex < static_cast<int>(state.getTribes().size()) && attacker) {
        result.destroyedVillage = true;
        const auto& tr = state.getTribes()[odds.defenderVillageIndex];
        const uint8_t attOwner = attacker->owner;
        if (attOwner < Colonize::NUM_NATIONS) {
            state.getNation(attOwner).villagesBurned++;
        }

        const uint8_t indNorm = NativeSystem::getNormalizedNation(tr.nation);
        int baseGold = (indNorm < 2) ? 5000 : 800;
        if (state.hasFoundingFather(attOwner, Colonize::FoundingFatherId::HernanCortes)) {
            baseGold = (baseGold * 150) / 100;
        }
        result.treasureSpawnGold = baseGold;

        Colonize::UnitData treasure{};
        treasure.type = static_cast<uint8_t>(Colonize::UnitType::Treasure);
        treasure.owner = attOwner;
        treasure.x = tr.x;
        treasure.y = tr.y;
        treasure.profession = static_cast<uint8_t>(std::clamp(baseGold / 100, 1, 255));
        state.addUnit(treasure);
        attacker = (curAttackerIdx >= 0) ? state.getUnit(curAttackerIdx) : nullptr;

        state.removeTribe(odds.defenderVillageIndex);
        result.dialogName = "LOOT";
        std::string attNat = (attOwner < gameData.getCountries().size())
            ? gameData.getCountries()[attOwner].nationality : "Spanish";
        std::string tribeName = (indNorm < gameData.getTribes().size())
            ? gameData.getTribes()[indNorm].singularName : "Indian";
        std::string villageNoun = (indNorm < 2) ? "city" : "village";
        result.stringTokens = { attNat, tribeName, villageNoun };
        result.numberTokens = { baseGold };
    }

    // Land Combat Sound Effects (Story 6.2 & Story 6.3)
    if (result.soundName.empty()) {
        const auto attType = attackerTypeSaved;

        if (attType == Colonize::UnitType::Dragoon ||
            attType == Colonize::UnitType::ContinentalCavalry ||
            attType == Colonize::UnitType::ToryCavalry ||
            attType == Colonize::UnitType::MountedBrave ||
            attType == Colonize::UnitType::MountedWarrior) {
            result.soundName = "DragoonAttackGunfire";
        } else if (attType == Colonize::UnitType::Artillery) {
            result.soundName = "SmallCannonClose";
        } else if (attType == Colonize::UnitType::Soldier ||
                   attType == Colonize::UnitType::ContinentalArmy ||
                   attType == Colonize::UnitType::ToryRegular ||
                   attType == Colonize::UnitType::ArmedBrave) {
            result.soundName = "MusketVolley";
        } else if (shouldRemoveLoser) {
            result.soundName = "UnitPerishing";
        }
    }

    return result;
}

// =============================================================================
// 5. Colony Sieges, Capture & Coastal Fort Bombardment (Story 6.3)
// =============================================================================

bool CombatSystem::resolveColonyCapture(
    GameState& state,
    const Colonize::GameData& gameData,
    int colonyIndex,
    uint8_t conquerorNation,
    int& outPlunderedGold
) {
    (void)gameData;
    if (colonyIndex < 0 || colonyIndex >= static_cast<int>(state.getColonies().size())) {
        return false;
    }

    auto& col = state.getColonies()[colonyIndex];
    const uint8_t oldOwner = col.nation;

    // Calculate total national population across all colonies belonging to the victim nation
    // BEFORE transferring colony ownership (ground truth from VICEROY.EXE 0x5da20-0x5dab0)
    int victimTotalPop = 0;
    for (const auto& c : state.getColonies()) {
        if (c.nation == oldOwner) {
            victimTotalPop += std::max(1, static_cast<int>(c.population));
        }
    }
    const int capturedColPop = std::max(1, static_cast<int>(col.population));
    victimTotalPop = std::max(capturedColPop, victimTotalPop);

    outPlunderedGold = 0;
    if (oldOwner != conquerorNation &&
        oldOwner < Colonize::NUM_NATIONS && conquerorNation < Colonize::NUM_NATIONS) {
        const auto oldNat = static_cast<Colonize::Nation>(oldOwner);
        const auto newNat = static_cast<Colonize::Nation>(conquerorNation);
        const uint32_t currentGold = state.getGold(oldNat);

        // Ground truth formula from VICEROY.EXE 0x5da20-0x5dab0:
        // Plundered Gold = floor((Victim Treasury * Captured Colony Population) / Total National Population)
        if (victimTotalPop > 0 && currentGold > 0) {
            const uint64_t calc = (static_cast<uint64_t>(currentGold) * static_cast<uint64_t>(capturedColPop)) / static_cast<uint64_t>(victimTotalPop);
            outPlunderedGold = static_cast<int>(std::min(calc, static_cast<uint64_t>(currentGold)));
        }

        state.setGold(oldNat, currentGold >= static_cast<uint32_t>(outPlunderedGold) ? currentGold - outPlunderedGold : 0);
        state.setGold(newNat, state.getGold(newNat) + outPlunderedGold);
    }

    // Transfer colony allegiance (warehouse cargo stock and colonist occupations/professions remain intact)
    col.nation = conquerorNation;

    // Any remaining non-naval units stationed at the colony (e.g. Wagon Trains)
    // belonging to the old owner transfer allegiance to the conqueror.
    for (size_t i = 0; i < state.getUnits().size(); ++i) {
        auto* u = state.getUnit(static_cast<int>(i));
        if (u && u->type != 0xFF && !u->isInEuropeOrTransit() &&
            u->owner == oldOwner && u->x == col.x && u->y == col.y &&
            !MovementSystem::isNavalUnit(gameData, u->type)) {
            u->owner = conquerorNation;
        }
    }

    // Update surrounding territory control (layer 2)
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            const int cx = col.x + dx;
            const int cy = col.y + dy;
            if (cx >= 0 && cx < state.getMapWidth() && cy >= 0 && cy < state.getMapHeight()) {
                auto t2 = state.getTile(2, cx, cy);
                const int currentOwner = (t2.full >> 4) & 0x0F;
                if (currentOwner == oldOwner) {
                    t2.full = (conquerorNation << 4) | (t2.full & 0x0F);
                    state.setTile(2, cx, cy, t2);
                }
            }
        }
    }

    return true;
}

bool CombatSystem::checkCoastalFortBombardment(
    GameState& state,
    const Colonize::GameData& gameData,
    int shipUnitIndex,
    int shipX, int shipY,
    CombatResult* outResult
) {
    auto* ship = state.getUnit(shipUnitIndex);
    if (!ship || ship->type == 0xFF || !MovementSystem::isNavalUnit(gameData, ship->type)) {
        return false;
    }

    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0) continue;
            const int cx = shipX + dx;
            const int cy = shipY + dy;
            if (cx < 0 || cx >= state.getMapWidth() || cy < 0 || cy >= state.getMapHeight()) {
                continue;
            }

            const auto* col = state.getColonyAt(cx, cy);
            const int stockadeTier = col ? Colony::getBuildingTier(col->buildings.stockade) : 0;
            if (!col || stockadeTier < 2) {
                continue;
            }

            bool hostileToShip = isAtWar(state, col->nation, ship->owner);
            const bool colIsRef = state.isRevolution() && UnitActionSystem::isRefOccupiedColony(state, *col);
            if (state.isRevolution()) {
                const bool shipIsRef = isToryUnit(state, *ship);
                const int humanIdx = state.getHumanPlayerIndex();
                if (colIsRef && !shipIsRef && static_cast<int>(ship->owner) == humanIdx) {
                    hostileToShip = true;
                } else if (!colIsRef && static_cast<int>(col->nation) == humanIdx && shipIsRef) {
                    hostileToShip = true;
                } else if (colIsRef && shipIsRef) {
                    hostileToShip = false;
                }
            }
            if (!hostileToShip) {
                continue;
            }

            // Count garrisoned Artillery inside the colony (MicroProse Colonization manual p. 87)
            int garrisonArtilleryCount = 0;
            for (const auto& u : state.getUnits()) {
                const bool unitIsRef = state.isRevolution() && isToryUnit(state, u);
                const bool sameColFaction = colIsRef ? unitIsRef : (u.owner == col->nation && !unitIsRef);
                if (u.type == static_cast<uint8_t>(Colonize::UnitType::Artillery) &&
                    !u.isInEuropeOrTransit() &&
                    sameColFaction && u.x == col->x && u.y == col->y && !u.isDamaged()) {
                    garrisonArtilleryCount++;
                }
            }
            const float artBonusPerUnit = (stockadeTier >= 3) ? 6.0f : 4.0f;
            const float artilleryBonus = artBonusPerUnit * garrisonArtilleryCount;

            CombatOdds odds;
            odds.attackerUnitIndex = -1;
            odds.defenderUnitIndex = shipUnitIndex;
            odds.attackerName = (stockadeTier >= 3) ? "Coastal Fortress" : "Coastal Fort";
            const auto* shipInfo = gameData.getUnitByIndex(ship->type);
            const std::string shipName = shipInfo ? shipInfo->name : "Ship";
            odds.defenderName = shipName;
            odds.baseAttack = (stockadeTier >= 3 ? 12.0f : 8.0f) + artilleryBonus;
            odds.baseDefense = getBaseDefense(gameData, ship->type);
            if (garrisonArtilleryCount > 0) {
                odds.attackModifiers.push_back({ "Artillery", garrisonArtilleryCount * 50 });
            }
            odds.effectiveAttack = odds.baseAttack;
            odds.effectiveDefense = odds.baseDefense;
            odds.attackerWinProbability = odds.effectiveAttack / (odds.effectiveAttack + odds.effectiveDefense);
            odds.attackerWinPercent = static_cast<int>(std::round(odds.attackerWinProbability * 100.0f));

            // Ship enters the fort's zone of patrol - slows progress / expends all remaining moves (manual p. 87)
            const int maxSub = MovementSystem::getMaxSubPoints(gameData, *ship, state);
            ship->moves = static_cast<uint8_t>(maxSub);

            const std::string fortName = (stockadeTier >= 3) ? "Fortress" : "Fort";
            std::string shipNation = "";
            std::string shipHomePort = "home port";
            if (ship->type != static_cast<uint8_t>(Colonize::UnitType::Privateer)) {
                if (ship->owner < gameData.getCountries().size()) {
                    shipNation = gameData.getCountries()[ship->owner].nationality;
                    shipHomePort = gameData.getCountries()[ship->owner].homePort;
                } else {
                    shipNation = "Foreign";
                }
            }

            auto res = resolveCombat(state, gameData, odds);
            res.soundName = "NavalCannonBlast";

            if (res.attackerWon) {
                // Battery damaged or sank the vessel
                if (res.defenderLoss == CombatLossType::SunkPrivateer) {
                    res.dialogName = "SHIPSUNK";
                    res.soundName = "ShipSinking";
                    res.stringTokens = { shipNation, shipName, "Coastal", fortName };
                } else {
                    res.dialogName = "SHIPDAMAGE";
                    res.soundName = "ShipDamaged";
                    res.stringTokens = { shipNation, shipName, shipHomePort };
                }
            } else {
                // Battery fired upon passing vessel
                res.dialogName = "FORTFIRE";
                res.soundName = "NavalCannonBlast";
                res.stringTokens = { fortName, col->name, shipNation, shipName };
            }

            if (outResult) {
                *outResult = res;
            }
            return true;
        }
    }

    return false;
}

// =============================================================================
// 6. Naval Warfare & Privateer Commerce Raiding (Story 6.4)
// =============================================================================

int CombatSystem::getAvailableCargoHolds(
    const GameState& state,
    const Colonize::GameData& gameData,
    int shipIndex
) {
    const auto* ship = state.getUnit(shipIndex);
    if (!ship || ship->type == 0xFF) {
        return 0;
    }

    int maxHolds = 2;
    const auto* info = gameData.getUnitByIndex(ship->type);
    if (info && info->cargo > 0) {
        maxHolds = std::min(6, info->cargo);
    } else {
        const auto vType = static_cast<Colonize::UnitType>(ship->type);
        if (vType == Colonize::UnitType::Caravel || vType == Colonize::UnitType::Privateer) {
            maxHolds = 2;
        } else if (vType == Colonize::UnitType::Merchantman || vType == Colonize::UnitType::Frigate) {
            maxHolds = 4;
        } else if (vType == Colonize::UnitType::Galleon || vType == Colonize::UnitType::ManOWar) {
            maxHolds = 6;
        }
    }

    const int occupied = MovementSystem::getTotalUsedHolds(state, gameData, shipIndex);

    return std::max(0, maxHolds - occupied);
}

std::vector<SeizableCargo> CombatSystem::getSeizableCargoes(
    const GameState& state,
    const Colonize::GameData& gameData,
    int defeatedShipIndex
) {
    std::vector<SeizableCargo> list;
    const auto* ship = state.getUnit(defeatedShipIndex);
    if (!ship || ship->type == 0xFF) {
        return list;
    }

    const int activeHolds = ship->getActiveCommodityHoldCount();
    for (int h = 0; h < activeHolds; ++h) {
        if (ship->cargoHold[h] > 0) {
            const int cType = ship->getCargoItem(h);
            const int amt = ship->cargoHold[h];
            std::string cName = (cType >= 0 && cType < static_cast<int>(gameData.getCargos().size()))
                ? gameData.getCargos()[cType].name : "Cargo";
            list.push_back({ h, cType, amt, cName });
        }
    }
    return list;
}

bool CombatSystem::transferSeizedCargo(
    GameState& state,
    int victorShipIndex,
    int defeatedShipIndex,
    int defeatedHoldIndex,
    int& outCargoType,
    int& outCargoAmount
) {
    outCargoType = -1;
    outCargoAmount = 0;

    auto* victor = state.getUnit(victorShipIndex);
    auto* defeated = state.getUnit(defeatedShipIndex);
    if (!victor || !defeated || defeatedHoldIndex < 0 ||
        defeatedHoldIndex >= defeated->getActiveCommodityHoldCount()) {
        return false;
    }

    if (defeated->cargoHold[defeatedHoldIndex] == 0) {
        return false;
    }

    int maxVictorHolds = 2;
    if (state.getGameData()) {
        const auto* vInfo = state.getGameData()->getUnitByIndex(victor->type);
        if (vInfo && vInfo->cargo > 0) {
            maxVictorHolds = std::min(6, vInfo->cargo);
        }
    } else {
        const auto vType = static_cast<Colonize::UnitType>(victor->type);
        if (vType == Colonize::UnitType::Caravel || vType == Colonize::UnitType::Privateer) {
            maxVictorHolds = 2;
        } else if (vType == Colonize::UnitType::Merchantman || vType == Colonize::UnitType::Frigate) {
            maxVictorHolds = 4;
        } else if (vType == Colonize::UnitType::Galleon || vType == Colonize::UnitType::ManOWar) {
            maxVictorHolds = 6;
        }
    }

    const int victorActive = victor->getActiveCommodityHoldCount();
    int victorTotalUsed = victorActive;
    for (int pidx : MovementSystem::getContainedUnits(state, victorShipIndex)) {
        const auto* pu = state.getUnit(pidx);
        if (pu && pu->type != 0xFF) {
            victorTotalUsed += (pu->type == static_cast<uint8_t>(Colonize::UnitType::Treasure)) ? 6 : 1;
        }
    }
    int targetVh = -1;
    for (int vh = 0; vh < victorActive; ++vh) {
        if (victor->cargoHold[vh] == 0) {
            targetVh = vh;
            break;
        }
    }
    const bool appending = (targetVh < 0);
    if (appending && victorActive < maxVictorHolds && victorTotalUsed < maxVictorHolds) {
        targetVh = victorActive;
    }

    if (targetVh >= 0) {
        const int cargo = defeated->getCargoItem(defeatedHoldIndex);
        const int amount = defeated->cargoHold[defeatedHoldIndex];

        victor->setCargoItem(targetVh, static_cast<uint8_t>(cargo));
        victor->cargoHold[targetVh] = static_cast<uint8_t>(amount);
        if (appending) {
            victor->holdsOccupied = static_cast<uint8_t>(targetVh + 1);
        }
        defeated->removeCommodityHoldSlot(defeatedHoldIndex);

        outCargoType = cargo;
        outCargoAmount = amount;
        return true;
    }

    return false;
}

void CombatSystem::plunderShipCargo(
    GameState& state,
    int victorShipIndex,
    int defeatedShipIndex,
    int& outCargoType,
    int& outCargoAmount
) {
    outCargoType = -1;
    outCargoAmount = 0;

    auto* defeated = state.getUnit(defeatedShipIndex);
    if (!defeated) {
        return;
    }

    const int activeHolds = defeated->getActiveCommodityHoldCount();
    for (int h = 0; h < activeHolds; ++h) {
        if (defeated->cargoHold[h] > 0) {
            if (transferSeizedCargo(state, victorShipIndex, defeatedShipIndex, h, outCargoType, outCargoAmount)) {
                return;
            }
        }
    }
}

bool CombatSystem::isBlockedByPatrolZone(
    const GameState& state,
    const Colonize::GameData& gameData,
    int movingShipIndex,
    int targetX, int targetY
) {
    const auto* mover = state.getUnit(movingShipIndex);
    if (!mover || !MovementSystem::isNavalUnit(gameData, mover->type)) {
        return false;
    }

    for (const auto& u : state.getUnits()) {
        if (u.type == 0xFF || u.isInEuropeOrTransit()) {
            continue;
        }
        const bool revHostile = state.isRevolution() && (u.owner == mover->owner) &&
                                (isToryUnit(state, u) != isToryUnit(state, *mover));
        if (u.owner == mover->owner && !revHostile) {
            continue;
        }
        if (!MovementSystem::isNavalUnit(gameData, u.type)) {
            continue;
        }

        const auto uType = static_cast<Colonize::UnitType>(u.type);
        const bool isArmedWarship = (uType == Colonize::UnitType::Privateer ||
                                     uType == Colonize::UnitType::Frigate ||
                                     uType == Colonize::UnitType::ManOWar);
        if (!isArmedWarship) {
            continue;
        }

        if (std::abs(u.x - targetX) <= 1 && std::abs(u.y - targetY) <= 1) {
            if (revHostile || uType == Colonize::UnitType::Privateer || isAtWar(state, mover->owner, u.owner)) {
                return true;
            }
        }
    }

    return false;
}

// =============================================================================
// 7. Mercenary Forces System (Story 6.5)
// =============================================================================

bool CombatSystem::isEligibleForMercenaries(const GameState& state, uint8_t nation) {
    if (nation >= Colonize::NUM_NATIONS) {
        return false;
    }
    const auto nat = static_cast<Colonize::Nation>(nation);
    return (state.getGold(nat) >= 5000);
}

MercenaryPackage CombatSystem::getMercenaryOffer(const GameState& state, uint8_t nation) {
    (void)state;
    (void)nation;
    MercenaryPackage pkg;
    pkg.goldCost = 3500;
    pkg.veteranDragoons = 1;
    pkg.veteranSoldiers = 1;
    pkg.artillery = 1;
    pkg.description = "1 Veteran Dragoon, 1 Veteran Soldier, 1 Artillery";
    return pkg;
}

bool CombatSystem::executeMercenaryPurchase(
    GameState& state,
    const Colonize::GameData& gameData,
    uint8_t nation,
    const MercenaryPackage& pkg
) {
    (void)gameData;
    if (nation >= Colonize::NUM_NATIONS) {
        return false;
    }
    const auto nat = static_cast<Colonize::Nation>(nation);
    if (state.getGold(nat) < static_cast<uint32_t>(pkg.goldCost)) {
        return false;
    }
    if (!state.canCreateUnit(3)) {
        return false;
    }

    state.setGold(nat, state.getGold(nat) - pkg.goldCost);

    Colonize::UnitData dragoon{};
    dragoon.type = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
    dragoon.owner = nation;
    dragoon.profession = static_cast<uint8_t>(Colonize::Profession::VeteranDragoon);
    dragoon.setEuropeTransitState(Colonize::EuropeTransitState::Docks, nation);
    dragoon.order = UnitActionSystem::kOrderSentry;
    state.addUnit(dragoon);

    Colonize::UnitData soldier{};
    soldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    soldier.owner = nation;
    soldier.profession = static_cast<uint8_t>(Colonize::Profession::VeteranSoldier);
    soldier.setEuropeTransitState(Colonize::EuropeTransitState::Docks, nation);
    soldier.order = UnitActionSystem::kOrderSentry;
    state.addUnit(soldier);

    Colonize::UnitData arty{};
    arty.type = static_cast<uint8_t>(Colonize::UnitType::Artillery);
    arty.owner = nation;
    arty.setEuropeTransitState(Colonize::EuropeTransitState::Docks, nation);
    arty.order = UnitActionSystem::kOrderSentry;
    state.addUnit(arty);

    return true;
}

} // namespace Viceroy
