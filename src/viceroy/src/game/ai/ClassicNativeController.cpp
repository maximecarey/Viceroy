#include "ClassicNativeController.h"
#include "AITurnManager.h"
#include "../../models/Colony.h"
#include "../CombatSystem.h"
#include "../GameState.h"
#include "../MovementSystem.h"
#include "../NativeSystem.h"
#include "../TurnSystem.h"
#include "../UnitActionSystem.h"
#include <algorithm>
#include <array>
#include <limits>
#include <vector>

namespace Viceroy::AI {

namespace {

constexpr int kMaxBraveStepsPerTurn = 8;

bool isNativeUnitType(uint8_t type) {
  const auto t = static_cast<Colonize::UnitType>(type);
  return t == Colonize::UnitType::Brave ||
         t == Colonize::UnitType::ArmedBrave ||
         t == Colonize::UnitType::MountedBrave ||
         t == Colonize::UnitType::MountedWarrior;
}

std::string getTribePlural(const Colonize::GameData &gameData, int tribeId) {
  const auto *t = gameData.getTribeByIndex(tribeId);
  return t ? t->pluralName : ("Tribe " + std::to_string(tribeId));
}

std::string getTribeSingular(const Colonize::GameData &gameData, int tribeId) {
  const auto *t = gameData.getTribeByIndex(tribeId);
  return t ? t->singularName : ("Tribe " + std::to_string(tribeId));
}

std::string getNationality(const Colonize::GameData &gameData, int nation) {
  const auto *c = gameData.getCountryByIndex(nation);
  return c ? c->nationality : ("Nation " + std::to_string(nation));
}

int readSavHorsePool(const Colonize::IndianRelationsData *rel) {
  if (!rel)
    return 0;
  return std::max(0, static_cast<int>(rel->horsePool));
}

void writeSavHorsePool(Colonize::IndianRelationsData *rel, int val) {
  if (!rel)
    return;
  rel->horsePool = static_cast<int16_t>(std::clamp(val, 0, 32767));
}

void setSavTribeFlagBit(Colonize::IndianRelationsData *rel, uint8_t bit) {
  if (!rel)
    return;
  rel->aiFlags |= bit;
}

void emitNativeMoveEvent(AIContext &ctx, const Colonize::UnitData &snapshot,
                         int unitIndex, int fromX, int fromY, int toX,
                         int toY, bool isCombat) {
  AIMoveEvent ev;
  ev.owner = snapshot.owner;
  ev.unitIndex = unitIndex;
  ev.fromX = fromX;
  ev.fromY = fromY;
  ev.toX = toX;
  ev.toY = toY;
  ev.aiOrder = snapshot.order;
  ev.unitSnapshot = snapshot;
  ev.isCombat = isCombat;
  ev.visibleToHuman = AITurnManager::isForeignMoveVisibleToPlayer(
      ctx.state, snapshot.owner, fromX, fromY, toX, toY, isCombat,
      ctx.cheatMapRevealed);
  ctx.report.visibleMoves.push_back(ev);
  ctx.eventSink.onAIMove(ev);
}

void resetHomeVillageAlarmAfterRaid(AIContext &ctx, int tribeId,
                                    int homeVillageIdx, int braveX, int braveY,
                                    int targetNation) {
  if (targetNation < 0 || targetNation >= Colonize::NUM_NATIONS) {
    return;
  }
  auto &tribes = ctx.state.getTribes();
  bool resetAny = false;
  if (homeVillageIdx >= 0 &&
      homeVillageIdx < static_cast<int>(tribes.size()) &&
      tribes[homeVillageIdx].population > 0 &&
      static_cast<int>(NativeSystem::getNormalizedNation(
          tribes[homeVillageIdx].nation)) == tribeId) {
    tribes[homeVillageIdx].setAlarm(targetNation, 0);
    resetAny = true;
  }
  if (!resetAny) {
    for (auto &tv : tribes) {
      if (tv.population > 0 &&
          static_cast<int>(NativeSystem::getNormalizedNation(tv.nation)) ==
              tribeId &&
          NativeSystem::octagonalDistance(braveX, braveY, tv.x, tv.y) <= 8) {
        tv.setAlarm(targetNation, 0);
        break;
      }
    }
  }
  int maxAlarm = 0;
  for (const auto &tv : tribes) {
    if (tv.population > 0 &&
        static_cast<int>(NativeSystem::getNormalizedNation(tv.nation)) ==
            tribeId) {
      maxAlarm = std::max(maxAlarm, static_cast<int>(tv.getAlarm(targetNation)));
    }
  }
  ctx.blackboard.tribes[tribeId].alarmTowardNation[targetNation] = maxAlarm;
}

void wipeOutRaidingBrave(AIContext &ctx, int braveIdx,
                         int *outRemovedAtOrBeforeCount) {
  if (braveIdx < 0 ||
      braveIdx >= static_cast<int>(ctx.state.getUnits().size())) {
    return;
  }
  if (ctx.state.getUnits()[braveIdx].type == 0xFF) {
    return;
  }
  ctx.state.removeUnit(braveIdx);
  if (outRemovedAtOrBeforeCount) {
    ++(*outRemovedAtOrBeforeCount);
  }
}

} // namespace

void ClassicNativeController::executeNativeTurn(
    AIContext &ctx, int tribeId, const INativePersonality &personality) {
  if (tribeId < 0 ||
      tribeId >= static_cast<int>(Colonize::NUM_INDIAN_NATIONS)) {
    return;
  }

  updateTribalVillagesAndAlarm(ctx, tribeId, personality);
  executeTribalBraves(ctx, tribeId, personality);
}

void ClassicNativeController::updateTribalVillagesAndAlarm(
    AIContext &ctx, int tribeId, const INativePersonality &personality) const {
  const auto &prof = personality.getProfile();
  auto &tribeAI = ctx.blackboard.tribes[tribeId];
  const auto *tribeInfo = ctx.gameData.getTribeByIndex(tribeId);
  auto *rel = ctx.state.getIndianRelations(tribeId);
  const int civLevel = rel ? static_cast<int>(rel->level)
                           : (tribeInfo ? tribeInfo->techLevel : 1);
  const int L = std::clamp(civLevel, 0, 3);
  const int diff =
      std::clamp(static_cast<int>(ctx.state.getDifficulty()), 0, 4);
  if (rel) {
    tribeAI.horsePool = std::max(tribeAI.horsePool, readSavHorsePool(rel));
    if ((rel->aiFlags & Colonize::kIndianAiFlagJoinedTories) != 0)
      tribeAI.joinedTories = true;
    if ((rel->aiFlags & Colonize::kIndianAiFlagExtinct) != 0)
      tribeAI.extinctNotified = true;
  }

  int activeVillages = 0;
  const auto &colonies = ctx.state.getColonies();
  const uint8_t tribeOwnerByte = static_cast<uint8_t>(4 + tribeId);

  auto &tribes = ctx.state.getTribes();
  std::vector<int> bravesPerVillage(tribes.size(), 0);
  for (const auto &u : ctx.state.getUnits()) {
    if (u.type == 0xFF || u.owner != tribeOwnerByte ||
        !isNativeUnitType(u.type)) {
      continue;
    }
    if (u.homeSettlementIdx >= 0 &&
        u.homeSettlementIdx < static_cast<int16_t>(tribes.size())) {
      ++bravesPerVillage[u.homeSettlementIdx];
    }
  }

  for (int vi = 0; vi < static_cast<int>(tribes.size()); ++vi) {
    auto &v = tribes[vi];
    if (static_cast<int>(NativeSystem::getNormalizedNation(v.nation)) !=
        tribeId) {
      continue;
    }
    if (v.population == 0)
      continue;
    ++activeVillages;

    const int popCap = (2 * L + 3) + (v.state.capital != 0 ? (L + 1) : 0);
    const bool needsBrave = (bravesPerVillage[vi] == 0);
    v.state.needsBrave = needsBrave ? 1 : 0;

    // DOS OVL12:154D..1602: 1 = spawn missing brave (priority), 2 = pop growth, 0 = idle
    int growthAction = 0;
    if (v.population < popCap) {
      growthAction = 2;
    }
    if (needsBrave) {
      growthAction = 1;
    }
    if (growthAction == 0) {
      continue;
    }

    int growth =
        static_cast<int>(v.growthProgress) + static_cast<int>(v.population);
    if (growth >= 20) {
      growth = 0;
      if (growthAction == 2) {
        ++v.population;
      } else if (ctx.state.canCreateUnit()) {
        Colonize::UnitData spawned{};
        spawned.x = v.x;
        spawned.y = v.y;
        spawned.owner = tribeOwnerByte;
        spawned.homeSettlementIdx =
            static_cast<int16_t>(std::clamp(vi, 0, Colonize::MAX_VSV_TRIBES - 1));
        spawned.type = static_cast<uint8_t>(Colonize::UnitType::Brave);
        spawned.profession =
            static_cast<uint8_t>(Colonize::Profession::FreeColonist);
        if (rel && rel->armedBraves > 0) {
          ++spawned.type; // ArmedBrave (20)
          if (ctx.rng.roll(diff + 1) == 0) {
            --rel->armedBraves;
          }
        }
        if (tribeAI.horsePool >= 50) {
          spawned.type = static_cast<uint8_t>(
              spawned.type + 2); // MountedBrave / MountedWarrior
          tribeAI.horsePool -= 50;
          writeSavHorsePool(rel, tribeAI.horsePool);
        }
        Colonize::UnitData::initDosDefaults(
            spawned, static_cast<uint16_t>(ctx.state.getTurn()));
        if (ctx.state.addUnit(spawned) >= 0) {
          ++bravesPerVillage[vi];
          v.state.needsBrave = 0;
        }
      }
    }
    v.growthProgress = static_cast<uint8_t>(std::min(255, growth));
  }

  std::array<int, Colonize::NUM_NATIONS> maxAlarm{};
  for (int vi = 0; vi < static_cast<int>(tribes.size()); ++vi) {
    auto &v = tribes[vi];
    if (static_cast<int>(NativeSystem::getNormalizedNation(v.nation)) !=
        tribeId ||
        v.population == 0) {
      continue;
    }

    const uint8_t villageCont = ctx.state.getTile(2, v.x, v.y).full & 0x0F;
    int threatVal = 0;
    const int threatNation =
        NativeSystem::calculateVillageThreat(ctx.state, ctx.gameData, vi, &threatVal);

    // Update alarm per active European nation
    for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
      if (ctx.state.getPlayerControl(n) == Colonize::PlayerControl::Withdrawn) {
        continue;
      }

      int adjusted = static_cast<int>(v.getAlarm(n));
      if (threatNation == n && threatVal > 0) {
        adjusted += personality.adjustAlarmDelta(std::min(threatVal, 4), L);
      }

      // Same-continent border encroachment check: European colonies within claim radius + 1
      for (const auto &col : colonies) {
        if (static_cast<int>(col.nation) == n &&
            (ctx.state.getTile(2, col.x, col.y).full & 0x0F) == villageCont) {
          int dist = NativeSystem::octagonalDistance(v.x, v.y, col.x, col.y);
          if (dist <=
              NativeSystem::getClaimRadius(static_cast<uint8_t>(L)) + 1) {
            adjusted +=
                personality.adjustAlarmDelta(prof.borderEncroachmentAlarm, L);
          }
        }
      }

      // Mission calming effect (-2 regular mission, -4 Jesuit mission)
      if (v.mission >= 0 && (v.mission & 0x0F) == n) {
        adjusted -= (v.mission & 0x10) ? 4 : 2;
      }

      // Passive turn alarm decay (enhanced with Pocahontas)
      int decay = prof.alarmDecayPerTurn;
      if (ctx.state.hasFoundingFather(static_cast<uint8_t>(n),
                                      Colonize::FoundingFatherId::Pocahontas)) {
        decay *= 2;
      }
      adjusted = std::clamp(adjusted - decay, 0, 100);
      v.setAlarm(n, static_cast<int16_t>(adjusted));
      maxAlarm[n] = std::max(maxAlarm[n], adjusted);

      // Mission burning on critical fury (@INDIANBURN)
      if (v.mission >= 0 && (v.mission & 0x0F) == n &&
          adjusted >= prof.burnMissionThreshold && !tribeAI.burnWarned[n]) {
        v.mission = -1;
        tribeAI.burnWarned[n] = true;
        if (n == ctx.state.getHumanPlayerIndex()) {
          AIDiplomacyPrompt p;
          p.kind = AIDiplomacyPromptKind::NativeRaidAlert;
          p.dialogName = "INDIANBURN";
          p.tribeId = tribeId;
          p.villageIndex = vi;
          p.targetNation = n;
          p.advisorAsset = "MSS4.SS";
          p.stringTokens = {getTribePlural(ctx.gameData, tribeId),
                            getNationality(ctx.gameData, n)};
          p.afterMoveIndex = static_cast<int>(ctx.report.visibleMoves.size());
          ctx.report.prompts.push_back(p);
          ctx.eventSink.onDiplomacyPrompt(p);
        }
      }

      // Escalate TribalAttitude bit in GameState when critical hostility holds
      TribalAttitude curAtt = NativeSystem::getAttitude(
          ctx.state, static_cast<uint8_t>(4 + tribeId),
          static_cast<uint8_t>(n));
      if (adjusted >= prof.burnMissionThreshold &&
          curAtt < TribalAttitude::War) {
        NativeSystem::setAttitude(ctx.state, static_cast<uint8_t>(4 + tribeId),
                                  static_cast<uint8_t>(n), TribalAttitude::War);
      } else if (adjusted >= prof.raidTriggerAlarm &&
                 curAtt < TribalAttitude::Angry) {
        NativeSystem::setAttitude(ctx.state, static_cast<uint8_t>(4 + tribeId),
                                  static_cast<uint8_t>(n),
                                  TribalAttitude::Angry);
      }
    }
  }
  for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
    tribeAI.alarmTowardNation[n] =
        (activeVillages > 0) ? maxAlarm[n] : std::max(tribeAI.alarmTowardNation[n], 0);
  }
  if (rel && rel->horseHerds > 0 && activeVillages > 0) {
    const int horseCap = (activeVillages + 25) * 2;
    if (tribeAI.horsePool < horseCap) {
      tribeAI.horsePool = std::min(
          horseCap,
          tribeAI.horsePool + static_cast<int>(rel->horseHerds));
    }
  }
  writeSavHorsePool(rel, tribeAI.horsePool);

  // OVL12:1816 Tory-Indian Revolution War Council (@INDIANGRUDGE + P = 1 / (2 *
  // (5 - diff) + 1))
  const int human = ctx.state.getHumanPlayerIndex();
  if (human >= 0 && human < 4 && tribeAI.hasGrudge[human]) {
    setSavTribeFlagBit(rel, Colonize::kIndianAiFlagGrudge);
  }
  if (ctx.state.isRevolution() && activeVillages > 0 && !tribeAI.joinedTories &&
      human >= 0 && human < 4) {
    const int effAggr =
        std::max(rel ? static_cast<int>(rel->aggr[human].aggr) : 0,
                 tribeAI.alarmTowardNation[human]);
    const bool triggered =
        tribeAI.hasGrudge[human] ||
        (effAggr >= 25 && ctx.rng.nextInt(1, 400) <= effAggr);
    if (triggered && ctx.rng.roll(2 * (5 - diff) + 1) == 0) {
      tribeAI.joinedTories = true;
      tribeAI.grudgeWarned[human] = true;
      setSavTribeFlagBit(rel, Colonize::kIndianAiFlagJoinedTories);
      if (rel) {
        rel->aggr[human].aggr = 255;
        rel->armedBraves = static_cast<uint8_t>(
            std::min(255, std::max(static_cast<int>(rel->armedBraves) * 4,
                                   static_cast<int>(rel->armedBraves) + 4)));
      }
      tribeAI.horsePool = std::max(tribeAI.horsePool, 100);
      writeSavHorsePool(rel, tribeAI.horsePool);
      NativeSystem::setAttitude(ctx.state, static_cast<uint8_t>(4 + tribeId),
                                static_cast<uint8_t>(human),
                                TribalAttitude::War);

      AIDiplomacyPrompt p;
      p.kind = AIDiplomacyPromptKind::NativeRaidAlert;
      p.dialogName = "INDIANGRUDGE";
      p.tribeId = tribeId;
      p.targetNation = human;
      const std::string tPlural = getTribePlural(ctx.gameData, tribeId);
      p.stringTokens = {tPlural, tPlural};
      p.afterMoveIndex = static_cast<int>(ctx.report.visibleMoves.size());
      for (int vi = 0; vi < static_cast<int>(tribes.size()); ++vi) {
        if (tribes[vi].population > 0 &&
            static_cast<int>(NativeSystem::getNormalizedNation(
                tribes[vi].nation)) == tribeId) {
          p.villageIndex = vi;
          p.advisorAsset = NativeSystem::getPortraitAsset(
              ctx.state, vi, static_cast<uint8_t>(human));
          break;
        }
      }
      ctx.report.prompts.push_back(p);
      ctx.eventSink.onDiplomacyPrompt(p);

      for (auto &v : tribes) {
        if (v.population > 0 &&
            static_cast<int>(NativeSystem::getNormalizedNation(v.nation)) ==
                tribeId &&
            v.mission >= 0 && (v.mission & 0x0F) == human) {
          v.mission = -1;
        }
      }
    }
  }

  // Check extinction (@EXTINCT)
  if (activeVillages == 0 && !tribeAI.extinctNotified) {
    bool hadPriorPresence = (rel && (rel->capitalX != 0 || rel->capitalY != 0));
    if (!hadPriorPresence) {
      for (const auto &t : tribes) {
        if (static_cast<int>(NativeSystem::getNormalizedNation(t.nation)) ==
            tribeId) {
          hadPriorPresence = true;
          break;
        }
      }
    }
    if (!hadPriorPresence) {
      for (const auto &u : ctx.state.getUnits()) {
        if (u.type != 0xFF && u.owner == static_cast<uint8_t>(4 + tribeId)) {
          hadPriorPresence = true;
          break;
        }
      }
    }
    if (hadPriorPresence) {
      tribeAI.extinctNotified = true;
      setSavTribeFlagBit(rel, Colonize::kIndianAiFlagExtinct);
      AIDiplomacyPrompt p;
      p.kind = AIDiplomacyPromptKind::NativeRaidAlert;
      p.dialogName = "EXTINCT";
      p.tribeId = tribeId;
      p.targetNation = ctx.state.getHumanPlayerIndex();
      p.advisorAsset = "MSS3.SS";
      p.stringTokens = {getTribePlural(ctx.gameData, tribeId)};
      p.afterMoveIndex = static_cast<int>(ctx.report.visibleMoves.size());
      ctx.report.prompts.push_back(p);
      ctx.eventSink.onDiplomacyPrompt(p);
    }
  }
}

void ClassicNativeController::executeTribalBraves(
    AIContext &ctx, int tribeId, const INativePersonality &personality) {
  const auto &prof = personality.getProfile();
  const auto *tribeInfo = ctx.gameData.getTribeByIndex(tribeId);
  const int civLevel = tribeInfo ? tribeInfo->techLevel : 1;
  const uint8_t tribeOwnerByte = static_cast<uint8_t>(4 + tribeId);

  const int w = static_cast<int>(ctx.state.getMapWidth());
  const int h = static_cast<int>(ctx.state.getMapHeight());

  // Dedicated pre-pass: refresh tribal brave moves before combat mutates units
  for (auto &u : ctx.state.getUnits()) {
    if (u.type != 0xFF && u.owner == tribeOwnerByte &&
        isNativeUnitType(u.type)) {
      u.moves = 0;
    }
  }

  size_t i = 0;
  while (i < ctx.state.getUnits().size()) {
    auto &brave = ctx.state.getUnits()[i];
    if (brave.type == 0xFF || brave.owner != tribeOwnerByte ||
        !isNativeUnitType(brave.type)) {
      ++i;
      continue;
    }

    // Resolve home village coordinates (prefer homeSettlementIdx, fallback to nearest living village)
    int homeX = brave.x, homeY = brave.y, homeVillageIdx = -1;
    const auto &tribes = ctx.state.getTribes();
    if (brave.homeSettlementIdx >= 0 &&
        brave.homeSettlementIdx < static_cast<int>(tribes.size()) &&
        tribes[brave.homeSettlementIdx].population > 0 &&
        static_cast<int>(NativeSystem::getNormalizedNation(
            tribes[brave.homeSettlementIdx].nation)) == tribeId) {
      homeVillageIdx = brave.homeSettlementIdx;
      homeX = tribes[homeVillageIdx].x;
      homeY = tribes[homeVillageIdx].y;
    } else {
      int bestVDist = std::numeric_limits<int>::max();
      for (int vi = 0; vi < static_cast<int>(tribes.size()); ++vi) {
        if (tribes[vi].population > 0 &&
            static_cast<int>(NativeSystem::getNormalizedNation(
                tribes[vi].nation)) == tribeId) {
          int d = NativeSystem::octagonalDistance(brave.x, brave.y, tribes[vi].x,
                                                  tribes[vi].y);
          if (d < bestVDist) {
            bestVDist = d;
            homeX = tribes[vi].x;
            homeY = tribes[vi].y;
            homeVillageIdx = vi;
          }
        }
      }
    }

    // Determine highest hostility European nation & nearest hostile target
    int hostileColonyIdx = -1;
    int hostileUnitIdx = -1;
    int targetX = -1, targetY = -1;
    int bestTargetScore = std::numeric_limits<int>::min();

    for (int ci = 0; ci < static_cast<int>(ctx.state.getColonies().size());
         ++ci) {
      const auto &col = ctx.state.getColonies()[ci];
      int n = static_cast<int>(col.nation);
      if (n < 0 || n >= 4)
        continue;
      TribalAttitude att = NativeSystem::getAttitude(
          ctx.state, static_cast<uint8_t>(4 + tribeId), col.nation);
      const int localAlarm =
          (homeVillageIdx >= 0) ? static_cast<int>(tribes[homeVillageIdx].getAlarm(n))
                                : 0;
      const bool atWar = (att == TribalAttitude::War);
      const int raidScore =
          personality.getRaidAggressionScore(localAlarm, civLevel);
      const bool canRaid =
          atWar || (localAlarm >= 45 && raidScore >= prof.raidTriggerAlarm);
      if (canRaid) {
        int dist =
            NativeSystem::octagonalDistance(brave.x, brave.y, col.x, col.y);
        const int effectiveScore =
            atWar ? std::max(raidScore, prof.raidTriggerAlarm) : raidScore;
        int score = effectiveScore * 2 - dist * 5;
        if (score > bestTargetScore && dist <= 12) {
          bestTargetScore = score;
          hostileColonyIdx = ci;
          hostileUnitIdx = -1;
          targetX = col.x;
          targetY = col.y;
        }
      } else if (NativeSystem::octagonalDistance(brave.x, brave.y, col.x,
                                                 col.y) <= 1 &&
                 att <= TribalAttitude::Uneasy && homeVillageIdx >= 0) {
        const size_t promptsBefore = ctx.report.prompts.size();
        const Colonize::UnitData braveSnap = brave;
        evaluateGiftOrWarningInternal(ctx, tribeId, homeVillageIdx, n,
                                      personality, ci, &braveSnap,
                                      static_cast<int>(i));
        if (ctx.report.prompts.size() > promptsBefore) {
          ctx.state.getUnits()[i].moves = static_cast<uint8_t>(
              MovementSystem::getMaxSubPoints(ctx.gameData, brave.type));
          break;
        }
      }
    }

    for (int ui = 0; ui < static_cast<int>(ctx.state.getUnits().size()); ++ui) {
      const auto &u = ctx.state.getUnits()[ui];
      if (u.type == 0xFF || u.owner >= 4 || u.isInEuropeOrTransit())
        continue;
      if (MovementSystem::isNavalUnit(ctx.gameData, u.type))
        continue;
      if (ctx.state.getColonyAt(u.x, u.y) != nullptr)
        continue;
      TribalAttitude att = NativeSystem::getAttitude(
          ctx.state, static_cast<uint8_t>(4 + tribeId), u.owner);
      const int localAlarm =
          (homeVillageIdx >= 0)
              ? static_cast<int>(tribes[homeVillageIdx].getAlarm(u.owner))
              : 0;
      const bool atWar = (att == TribalAttitude::War);
      const int raidScore =
          personality.getRaidAggressionScore(localAlarm, civLevel);
      const bool canRaid =
          atWar || (localAlarm >= 45 && raidScore >= prof.raidTriggerAlarm);
      if (canRaid) {
        int dist = NativeSystem::octagonalDistance(brave.x, brave.y, u.x, u.y);
        const auto *uInfo = ctx.gameData.getUnitByIndex(u.type);
        int bonus =
            (u.type == static_cast<uint8_t>(Colonize::UnitType::Colonist) ||
             u.type == static_cast<uint8_t>(Colonize::UnitType::Pioneer) ||
             u.type == static_cast<uint8_t>(Colonize::UnitType::Missionary))
                ? 50
                : (u.type ==
                           static_cast<uint8_t>(Colonize::UnitType::WagonTrain)
                       ? 35
                       : 0);
        if (u.holdsOccupied > 0)
          bonus += 10;
        if (uInfo && uInfo->attack == 0)
          bonus += 15;
        const int effectiveScore =
            atWar ? std::max(raidScore, prof.raidTriggerAlarm) : raidScore;
        int score = effectiveScore * 2 - dist * 4 + bonus;
        if (score > bestTargetScore && dist <= 8) {
          bestTargetScore = score;
          hostileColonyIdx = -1;
          hostileUnitIdx = ui;
          targetX = u.x;
          targetY = u.y;
        }
      }
    }

    int removedAtOrBeforeCount = 0;
    int steps = 0;
    while (steps < kMaxBraveStepsPerTurn && i < ctx.state.getUnits().size() &&
           ctx.state.getUnits()[i].type != 0xFF &&
           ctx.state.getUnits()[i].owner == tribeOwnerByte &&
           MovementSystem::hasMovesRemaining(ctx.gameData,
                                             ctx.state.getUnits()[i])) {
      auto &cur = ctx.state.getUnits()[i];

      // If hostile colony adjacent -> trigger OVL16:0eda ambush / raid!
      if (hostileColonyIdx >= 0 &&
          hostileColonyIdx < static_cast<int>(ctx.state.getColonies().size())) {
        const auto &col = ctx.state.getColonies()[hostileColonyIdx];
        if (NativeSystem::octagonalDistance(cur.x, cur.y, col.x, col.y) <= 1) {
          executeSurpriseColonyRaid(ctx, tribeId, static_cast<int>(i),
                                    hostileColonyIdx, homeVillageIdx,
                                    personality, &removedAtOrBeforeCount);
          break;
        }
      }

      // If hostile land unit adjacent -> resolve brave attack
      if (hostileUnitIdx >= 0 &&
          hostileUnitIdx < static_cast<int>(ctx.state.getUnits().size())) {
        const auto &enemy = ctx.state.getUnits()[hostileUnitIdx];
        if (enemy.type != 0xFF && NativeSystem::octagonalDistance(
                                      cur.x, cur.y, enemy.x, enemy.y) <= 1) {
          const Colonize::UnitData curSnap = cur;
          const int ex = enemy.x;
          const int ey = enemy.y;
          auto odds = CombatSystem::calculateCombatOdds(ctx.state, ctx.gameData,
                                                        static_cast<int>(i),
                                                        hostileUnitIdx, -1, -1);
          const bool attackerWins =
              (ctx.rng.nextDouble() < odds.attackerWinProbability);
          auto cres = CombatSystem::resolveCombat(ctx.state, ctx.gameData, odds,
                                                  attackerWins);
          ++ctx.report.battlesInitiated;
          emitNativeMoveEvent(ctx, curSnap, static_cast<int>(i), curSnap.x,
                              curSnap.y, ex, ey, true);
          removedAtOrBeforeCount += cres.removedAtOrBeforeAttacker;
          break;
        }
      }

      // OVL12:021a 9-direction utility evaluator (base 200)
      int bestDx = 0, bestDy = 0;
      int bestDirScore = std::numeric_limits<int>::min();
      auto *rel = ctx.state.getIndianRelations(tribeId);
      const bool isMounted =
          (cur.type == static_cast<uint8_t>(Colonize::UnitType::MountedBrave) ||
           cur.type ==
               static_cast<uint8_t>(Colonize::UnitType::MountedWarrior));
      const bool isArmed =
          (cur.type == static_cast<uint8_t>(Colonize::UnitType::ArmedBrave) ||
           cur.type ==
               static_cast<uint8_t>(Colonize::UnitType::MountedWarrior));
      const bool canUpgradeArms = rel && rel->armedBraves > 0 && !isArmed;
      const bool canUpgradeMount =
          ctx.blackboard.tribes[tribeId].horsePool >= 25 && !isMounted;

      for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
          int nx = cur.x + dx;
          int ny = cur.y + dy;
          if (nx < 0 || nx >= w || ny < 0 || ny >= h)
            continue;
          if (dx != 0 || dy != 0) {
            if (MovementSystem::isWaterTile(ctx.state, nx, ny) ||
                !MovementSystem::canTraverse(ctx.state, ctx.gameData, cur, nx,
                                             ny)) {
              continue;
            }
            if (ctx.state.getColonyAt(nx, ny) != nullptr)
              continue;
            bool occupiedByForeignUnit = false;
            for (const auto &otherU : ctx.state.getUnits()) {
              if (otherU.type != 0xFF && !otherU.isInEuropeOrTransit() &&
                  otherU.x == nx && otherU.y == ny &&
                  otherU.owner != tribeOwnerByte) {
                occupiedByForeignUnit = true;
                break;
              }
            }
            if (occupiedByForeignUnit)
              continue;
          }

          int dirScore = 200;

          // Anti-stacking penalty (-40) if friendly brave already occupies
          // target cell
          if (dx != 0 || dy != 0) {
            for (const auto &otherU : ctx.state.getUnits()) {
              if (otherU.type != 0xFF && otherU.owner == tribeOwnerByte &&
                  !otherU.isInEuropeOrTransit() && otherU.x == nx &&
                  otherU.y == ny) {
                dirScore -= 40;
                break;
              }
            }
          }

          // Road / River terrain bonus (+4)
          if ((ctx.state.getTile(1, nx, ny).full & 0x08) != 0 ||
              MovementSystem::hasRiverAt(ctx.state, nx, ny)) {
            dirScore += 4;
          }

          // Own village upgrade incentive (+20)
          const auto *vAt = ctx.state.getTribeAt(nx, ny);
          if (vAt && vAt->population > 0 &&
              static_cast<int>(
                  NativeSystem::getNormalizedNation(vAt->nation)) == tribeId &&
              (canUpgradeArms || canUpgradeMount)) {
            dirScore += 20;
          }

          if (targetX >= 0) {
            const int distT =
                NativeSystem::octagonalDistance(nx, ny, targetX, targetY);
            dirScore += (12 - distT) * 15;
            if (hostileColonyIdx >= 0 && distT <= 1) {
              dirScore += 500; // Adjacent hostile colony raid readiness
            }
          } else {
            const int dHome =
                NativeSystem::octagonalDistance(nx, ny, homeX, homeY);
            if (dHome > 2) {
              int tetherDiv = 1;
              if (isMounted)
                tetherDiv *= 2;
              if (isArmed)
                tetherDiv *= 4;
              dirScore -= (3 * dHome) / std::max(1, tetherDiv);
            }
            if (dHome <= prof.patrolRadius && (dx != 0 || dy != 0)) {
              dirScore += ctx.rng.nextInt(1, 5);
            }
          }

          if (dirScore > bestDirScore) {
            bestDirScore = dirScore;
            bestDx = dx;
            bestDy = dy;
          }
        }
      }

      if (bestDx == 0 && bestDy == 0) {
        // OVL12:021a Stay-put self-upgrade on own living village
        const auto *hereVillage = ctx.state.getTribeAt(cur.x, cur.y);
        if (hereVillage && hereVillage->population > 0 &&
            static_cast<int>(NativeSystem::getNormalizedNation(
                hereVillage->nation)) == tribeId) {
          auto &tAI = ctx.blackboard.tribes[tribeId];
          const int diff =
              std::clamp(static_cast<int>(ctx.state.getDifficulty()), 0, 4);
          if (rel && rel->armedBraves > 0 &&
              (cur.type == static_cast<uint8_t>(Colonize::UnitType::Brave) ||
               cur.type ==
                   static_cast<uint8_t>(Colonize::UnitType::MountedBrave))) {
            ++cur.type;
            if (ctx.rng.roll(diff + 1) == 0) {
              --rel->armedBraves;
            }
          }
          if (tAI.horsePool >= 25 &&
              (cur.type == static_cast<uint8_t>(Colonize::UnitType::Brave) ||
               cur.type ==
                   static_cast<uint8_t>(Colonize::UnitType::ArmedBrave))) {
            cur.type = static_cast<uint8_t>(cur.type + 2);
            tAI.horsePool -= 25;
            writeSavHorsePool(rel, tAI.horsePool);
          }
        }
        break;
      }
      const int fromX = cur.x, fromY = cur.y;
      const int toX = fromX + bestDx, toY = fromY + bestDy;
      const Colonize::UnitData preSnap = cur;
      auto mres = MovementSystem::executeMove(ctx.state, ctx.gameData,
                                              static_cast<int>(i), toX, toY);
      if (mres.status == MoveResultStatus::Success) {
        ++ctx.report.unitsMoved;
        const auto *postU = ctx.state.getUnit(static_cast<int>(i));
        const Colonize::UnitData snap =
            (postU && postU->type != 0xFF) ? *postU : preSnap;
        emitNativeMoveEvent(ctx, snap, static_cast<int>(i), fromX, fromY, toX,
                            toY, false);
        auto contact = TurnSystem::checkNativeContactFromBraveMoveDetailed(
            ctx.state, ctx.gameData, toX, toY, tribeOwnerByte);
        if (contact.woodcut.has_value()) {
          ctx.report.woodcutEvents.push_back(*contact.woodcut);
        }
        for (int metTribeId : contact.newlyMetTribes) {
          AIDiplomacyPrompt p;
          p.kind = AIDiplomacyPromptKind::NativeFirstContact;
          p.dialogName = "INDIANWELCOME";
          p.tribeId = metTribeId;
          p.targetNation = ctx.state.getHumanPlayerIndex();
          p.advisorAsset = NativeSystem::getPortraitAssetForTribe(
              ctx.state, static_cast<uint8_t>(metTribeId),
              static_cast<uint8_t>(ctx.state.getHumanPlayerIndex()));
          p.afterMoveIndex = static_cast<int>(ctx.report.visibleMoves.size());
          ctx.report.prompts.push_back(p);
          ctx.eventSink.onDiplomacyPrompt(p);
        }
        ++steps;
      } else {
        break;
      }
    }

    if (removedAtOrBeforeCount <= 0) {
      ++i;
    } else if (removedAtOrBeforeCount > 1) {
      const size_t stepBack = static_cast<size_t>(removedAtOrBeforeCount - 1);
      i = (i > stepBack) ? (i - stepBack) : 0;
    }
  }
}

void ClassicNativeController::executeSurpriseColonyRaid(
    AIContext &ctx, int tribeId, int braveIdx, int colonyIdx,
    int homeVillageIdx, const INativePersonality &personality,
    int *outRemovedAtOrBeforeCount) const {
  if (outRemovedAtOrBeforeCount)
    *outRemovedAtOrBeforeCount = 0;
  auto *col = ctx.state.getColony(colonyIdx);
  auto *brave = ctx.state.getUnit(braveIdx);
  if (!col || !brave)
    return;

  const int targetNation = static_cast<int>(col->nation);
  const int humanNation = ctx.state.getHumanPlayerIndex();
  const int braveX = brave->x;
  const int braveY = brave->y;
  const int colX = col->x;
  const int colY = col->y;
  const Colonize::UnitData braveSnap = *brave;
  const std::string tPlural = getTribePlural(ctx.gameData, tribeId);
  const std::string tSing = getTribeSingular(ctx.gameData, tribeId);
  const std::string colName = col->name;

  ++ctx.report.raidsExecuted;
  emitNativeMoveEvent(ctx, braveSnap, braveIdx, braveX, braveY, colX, colY,
                      true);

  // Emit ambush surprise warning if peaceful/ambush triggered
  if (personality.getProfile().enableAmbush &&
      ctx.rng.chance(personality.getProfile().ambushSurpriseChancePercent) &&
      targetNation == humanNation) {
    AIDiplomacyPrompt surp;
    surp.kind = AIDiplomacyPromptKind::NativeRaidAlert;
    surp.dialogName = "INDIANSURPRISE";
    surp.tribeId = tribeId;
    surp.colonyIndex = colonyIdx;
    surp.targetNation = targetNation;
    surp.advisorAsset = "MSS1.SS";
    surp.stringTokens = {tPlural, colName, tSing};
    surp.afterMoveIndex = static_cast<int>(ctx.report.visibleMoves.size());
    ctx.report.prompts.push_back(surp);
    ctx.eventSink.onDiplomacyPrompt(surp);
  }

  const int maxBraveMoves =
      MovementSystem::getMaxSubPoints(ctx.gameData, brave->type);
  brave->moves = static_cast<uint8_t>(maxBraveMoves);

  int defIdx = CombatSystem::findStrongestDefender(ctx.state, ctx.gameData,
                                                   col->x, col->y, braveIdx);
  if (defIdx >= 0) {
    const size_t beforeCount = ctx.state.getUnits().size();
    auto odds = CombatSystem::calculateCombatOdds(
        ctx.state, ctx.gameData, braveIdx, defIdx, colonyIdx, -1);
    const bool attackerWins =
        (ctx.rng.nextDouble() < odds.attackerWinProbability);
    auto cres = CombatSystem::resolveCombat(ctx.state, ctx.gameData, odds,
                                            attackerWins);
    ++ctx.report.battlesInitiated;

    if (!cres.attackerWon) {
      resetHomeVillageAlarmAfterRaid(ctx, tribeId, homeVillageIdx, braveX,
                                     braveY, targetNation);
      if (outRemovedAtOrBeforeCount &&
          ctx.state.getUnits().size() < beforeCount &&
          (!cres.attackerWon && cres.attackerNewType < 0)) {
        *outRemovedAtOrBeforeCount +=
            static_cast<int>(beforeCount - ctx.state.getUnits().size());
      }
      if (targetNation == humanNation && !cres.burnedColony) {
        AIDiplomacyPrompt raidAlert;
        raidAlert.kind = AIDiplomacyPromptKind::NativeRaidAlert;
        raidAlert.tribeId = tribeId;
        raidAlert.colonyIndex = colonyIdx;
        raidAlert.targetNation = targetNation;
        raidAlert.advisorAsset = "MSS1.SS";
        raidAlert.dialogName = "RAIDNOTHING";
        raidAlert.stringTokens = {tPlural, colName};
        raidAlert.afterMoveIndex =
            static_cast<int>(ctx.report.visibleMoves.size());
        ctx.report.prompts.push_back(raidAlert);
        ctx.eventSink.onDiplomacyPrompt(raidAlert);
      }
      return;
    }
    if (ctx.state.getUnits().size() < beforeCount && defIdx < braveIdx) {
      const int removed = static_cast<int>(beforeCount - ctx.state.getUnits().size());
      braveIdx -= removed;
      if (outRemovedAtOrBeforeCount) {
        *outRemovedAtOrBeforeCount += removed;
      }
    }
    if (cres.burnedColony || cres.raidedColony) {
      if (cres.burnedColony) {
        for (auto &pr : ctx.report.prompts) {
          if (pr.colonyIndex == colonyIdx) {
            pr.colonyIndex = -1;
          } else if (pr.colonyIndex > colonyIdx) {
            --pr.colonyIndex;
          }
        }
      }
      if (targetNation == humanNation && !cres.dialogName.empty()) {
        AIDiplomacyPrompt colonyAlert;
        colonyAlert.kind = AIDiplomacyPromptKind::NativeRaidAlert;
        colonyAlert.tribeId = tribeId;
        colonyAlert.colonyIndex = cres.burnedColony ? -1 : colonyIdx;
        colonyAlert.targetNation = targetNation;
        colonyAlert.advisorAsset = "MSS1.SS";
        colonyAlert.dialogName = cres.dialogName;
        colonyAlert.stringTokens = cres.stringTokens;
        colonyAlert.numberTokens = cres.numberTokens;
        colonyAlert.afterMoveIndex =
            static_cast<int>(ctx.report.visibleMoves.size());
        ctx.report.prompts.push_back(colonyAlert);
        ctx.eventSink.onDiplomacyPrompt(colonyAlert);
      }
      // CombatSystem::resolveCombat already executed burned/raided colony consequences
      resetHomeVillageAlarmAfterRaid(ctx, tribeId, homeVillageIdx, braveX,
                                     braveY, targetNation);
      return;
    }

    // Colony refetched safely if still intact
    col = ctx.state.getColony(colonyIdx);
    if (!col) {
      resetHomeVillageAlarmAfterRaid(ctx, tribeId, homeVillageIdx, braveX,
                                     braveY, targetNation);
      return;
    }
    if (CombatSystem::findStrongestDefender(ctx.state, ctx.gameData, col->x,
                                            col->y, braveIdx) >= 0) {
      // Other garrison defenders remain; do not fall through to unguarded loot
      resetHomeVillageAlarmAfterRaid(ctx, tribeId, homeVillageIdx, braveX,
                                     braveY, targetNation);
      return;
    }
  }

  AIDiplomacyPrompt raidAlert;
  raidAlert.kind = AIDiplomacyPromptKind::NativeRaidAlert;
  raidAlert.tribeId = tribeId;
  raidAlert.colonyIndex = colonyIdx;
  raidAlert.targetNation = targetNation;
  raidAlert.advisorAsset = "MSS1.SS";
  raidAlert.afterMoveIndex = static_cast<int>(ctx.report.visibleMoves.size());

  if (targetNation != humanNation) {
    resetHomeVillageAlarmAfterRaid(ctx, tribeId, homeVillageIdx, braveX, braveY,
                                   targetNation);
    // Apply tangible raid damage to the raided AI colony (steal top warehouse stock or burn a building)
    int bestCargo = -1;
    int bestQty = 0;
    for (int c = 1; c < 16; ++c) {
      if (col->stock[c] > bestQty) {
        bestQty = col->stock[c];
        bestCargo = c;
      }
    }
    if (bestCargo >= 0 && bestQty > 0) {
      const int stolen = std::max(1, bestQty / 2);
      col->stock[bestCargo] = static_cast<int16_t>(bestQty - stolen);
      auto *rel = ctx.state.getIndianRelations(tribeId);
      if (bestCargo == static_cast<int>(Colonize::CargoType::Muskets) && rel) {
        const int gain = std::max(1, (stolen / 50) * 2);
        rel->armedBraves = static_cast<uint8_t>(
            std::min(255, static_cast<int>(rel->armedBraves) + gain));
      } else if (bestCargo == static_cast<int>(Colonize::CargoType::Horses)) {
        auto &tAI = ctx.blackboard.tribes[tribeId];
        tAI.horsePool += stolen;
        writeSavHorsePool(rel, tAI.horsePool);
        if (rel && rel->horseHerds == 0) {
          rel->horseHerds = 1;
        }
      }
    } else if (Colony::getBuildingTier(col->buildings.stockade) < 2) {
      Colony::downgradeBuilding(*col);
    }
    raidAlert.dialogName = "RAIDWREAK";
    raidAlert.stringTokens = {tPlural, colName, "",
                              getNationality(ctx.gameData, targetNation)};
    ctx.report.prompts.push_back(raidAlert);
    ctx.eventSink.onDiplomacyPrompt(raidAlert);
    return;
  }

  // Select OVL16:0eda raid consequence for winning attacker on human colony
  const int diff =
      std::clamp(static_cast<int>(ctx.state.getDifficulty()), 0, 4);
  const int fortLevel = Colony::getBuildingTier(col->buildings.stockade);
  const int raidDefense = 3 * fortLevel + 1;
  const int raidAttack = ctx.rng.roll(13) - 1 + (diff - 2);
  if (raidAttack < raidDefense) {
    resetHomeVillageAlarmAfterRaid(ctx, tribeId, homeVillageIdx, braveX, braveY,
                                   targetNation);
    wipeOutRaidingBrave(ctx, braveIdx, outRemovedAtOrBeforeCount);
    raidAlert.dialogName = "RAIDNOTHING";
    raidAlert.stringTokens = {tPlural, colName};
    ctx.report.prompts.push_back(raidAlert);
    ctx.eventSink.onDiplomacyPrompt(raidAlert);
    return;
  }

  int outcome = ctx.rng.nextInt(1, 4); // 1=Stores, 2=Burn, 3=Ship, 4=Gold
  const int turn = static_cast<int>(ctx.state.getTurn());
  if (diff <= 1 && turn < (2 - diff) * 40 && (outcome == 2 || outcome == 3)) {
    resetHomeVillageAlarmAfterRaid(ctx, tribeId, homeVillageIdx, braveX, braveY,
                                   targetNation);
    wipeOutRaidingBrave(ctx, braveIdx, outRemovedAtOrBeforeCount);
    raidAlert.dialogName = "RAIDNOTHING";
    raidAlert.stringTokens = {tPlural, colName};
    ctx.report.prompts.push_back(raidAlert);
    ctx.eventSink.onDiplomacyPrompt(raidAlert);
    return;
  }

  // Reset home village alarm toward raided nation upon raid execution (OVL16:0eda)
  resetHomeVillageAlarmAfterRaid(ctx, tribeId, homeVillageIdx, braveX, braveY,
                                 targetNation);

  if (outcome == 4) {
    uint32_t curGold =
        ctx.state.getGold(static_cast<Colonize::Nation>(targetNation));
    int totalNationPop = 0;
    for (const auto &c : ctx.state.getColonies()) {
      if (static_cast<int>(c.nation) == targetNation) {
        totalNationPop += c.population;
      }
    }
    int upper = std::max(50, static_cast<int>(curGold) *
                                     static_cast<int>(col->population) /
                                     std::max(1, totalNationPop + 1) +
                                 10);
    if (fortLevel >= 1) {
      upper = std::max(50, upper / 2); // Stockade halves gold loot ceiling
    }
    int plunder =
        std::min<int>(static_cast<int>(curGold), ctx.rng.nextInt(50, upper));
    if (plunder > 0) {
      ctx.state.setGold(static_cast<Colonize::Nation>(targetNation),
                        curGold - static_cast<uint32_t>(plunder));
      raidAlert.dialogName = "RAIDGOLD";
      raidAlert.goldAmount = plunder;
      raidAlert.stringTokens = {tPlural, colName};
      raidAlert.numberTokens = {plunder};
      ctx.report.prompts.push_back(raidAlert);
      ctx.eventSink.onDiplomacyPrompt(raidAlert);
      return;
    }
    outcome = 1;
  }
  if (outcome == 1) {
    // Plunder largest non-food warehouse stockpile (Muskets/Horses arm the
    // raiding tribe!)
    int bestCargo = -1;
    int bestQty = 0;
    for (int c = 1; c < 16; ++c) {
      if (col->stock[c] > bestQty) {
        bestQty = col->stock[c];
        bestCargo = c;
      }
    }
    if (bestCargo >= 0 && bestQty > 0) {
      int stolen = std::max(1, bestQty / 2);
      col->stock[bestCargo] = static_cast<int16_t>(bestQty - stolen);
      auto *rel = ctx.state.getIndianRelations(tribeId);
      if (bestCargo == static_cast<int>(Colonize::CargoType::Muskets) && rel) {
        int gain = std::max(1, (stolen / 50) * 2);
        rel->armedBraves = static_cast<uint8_t>(
            std::min(255, static_cast<int>(rel->armedBraves) + gain));
      } else if (bestCargo == static_cast<int>(Colonize::CargoType::Horses)) {
        auto &tAI = ctx.blackboard.tribes[tribeId];
        tAI.horsePool += stolen;
        writeSavHorsePool(rel, tAI.horsePool);
        if (rel && rel->horseHerds == 0) {
          rel->horseHerds = 1;
        }
      }
      const auto *cInfo = ctx.gameData.getCargoByIndex(bestCargo);
      raidAlert.dialogName = "RAIDSTORES";
      raidAlert.cargoType = bestCargo;
      raidAlert.cargoAmount = stolen;
      raidAlert.stringTokens = {tPlural, colName,
                                cInfo ? cInfo->name : "Goods"};
      ctx.report.prompts.push_back(raidAlert);
      ctx.eventSink.onDiplomacyPrompt(raidAlert);
      return;
    }
  }
  if (outcome == 2) {
    if (fortLevel >= 2) {
      wipeOutRaidingBrave(ctx, braveIdx, outRemovedAtOrBeforeCount);
      raidAlert.dialogName = "RAIDNOTHING";
      raidAlert.stringTokens = {tPlural, colName};
      ctx.report.prompts.push_back(raidAlert);
      ctx.eventSink.onDiplomacyPrompt(raidAlert);
      return;
    }
    // DOS priority non-essential building destruction (excludes Stockade/Town Hall/Custom House)
    const int burnedIdx = Colony::downgradeBuilding(*col);
    if (burnedIdx >= 0) {
      const auto &buildings = ctx.gameData.getBuildings();
      const std::string bName = (burnedIdx < static_cast<int>(buildings.size()))
                                    ? buildings[burnedIdx].name
                                    : std::string();
      raidAlert.dialogName = "RAIDBURN";
      raidAlert.stringTokens = {tPlural, colName, bName};
      ctx.report.prompts.push_back(raidAlert);
      ctx.eventSink.onDiplomacyPrompt(raidAlert);
      return;
    }
    wipeOutRaidingBrave(ctx, braveIdx, outRemovedAtOrBeforeCount);
    raidAlert.dialogName = "RAIDNOTHING";
    raidAlert.stringTokens = {tPlural, colName};
    ctx.report.prompts.push_back(raidAlert);
    ctx.eventSink.onDiplomacyPrompt(raidAlert);
    return;
  }
  if (outcome == 3 && fortLevel < 3) {
    for (size_t sui = 0; sui < ctx.state.getUnits().size(); ++sui) {
      auto &su = ctx.state.getUnits()[sui];
      if (su.type != 0xFF && static_cast<int>(su.owner) == targetNation &&
          MovementSystem::isNavalUnit(ctx.gameData, su.type) &&
          !su.isInEuropeOrTransit() && su.x == col->x && su.y == col->y) {
        su.setDamaged(true);
        const int oldShipX = su.x;
        const int oldShipY = su.y;
        const auto passengers =
            MovementSystem::getContainedUnits(ctx.state, ctx.gameData, static_cast<int>(sui));
        for (int pIdx : passengers) {
          MovementSystem::disembarkUnitFromShip(ctx.state, ctx.gameData, pIdx, oldShipX, oldShipY);
        }
        MovementSystem::unlinkUnitFromTransportChain(ctx.state, static_cast<int>(sui));
        int nearestDrydockColIdx = -1;
        int bestPortDist = std::numeric_limits<int>::max();
        for (size_t ci = 0; ci < ctx.state.getColonies().size(); ++ci) {
          const auto &dc = ctx.state.getColonies()[ci];
          if (static_cast<int>(dc.nation) == targetNation &&
              Colony::getBuildingTier(dc.buildings.docks) >= 2) {
            const int d = NativeSystem::octagonalDistance(dc.x, dc.y, oldShipX, oldShipY);
            if (d < bestPortDist) {
              bestPortDist = d;
              nearestDrydockColIdx = static_cast<int>(ci);
            }
          }
        }
        if (nearestDrydockColIdx >= 0) {
          const auto &dc = ctx.state.getColonies()[nearestDrydockColIdx];
          su.x = dc.x;
          su.y = dc.y;
          su.order = UnitActionSystem::kOrderSentry;
          ctx.state.updateUnitLayer1Bit(oldShipX, oldShipY);
          ctx.state.updateUnitLayer1Bit(dc.x, dc.y);
        } else if (!ctx.state.isRevolution() &&
                   su.type != static_cast<uint8_t>(Colonize::UnitType::Privateer) &&
                   targetNation < Colonize::NUM_NATIONS) {
          su.setEuropeTransitState(Colonize::EuropeTransitState::InPort,
                                   static_cast<uint8_t>(targetNation));
          su.order = UnitActionSystem::kOrderNone;
          ctx.state.updateUnitLayer1Bit(oldShipX, oldShipY);
        }
        const auto *uInfo = ctx.gameData.getUnitByIndex(su.type);
        raidAlert.dialogName = "RAIDSHIP";
        raidAlert.stringTokens = {tPlural, colName,
                                  uInfo ? uInfo->name : "Ship"};
        ctx.report.prompts.push_back(raidAlert);
        ctx.eventSink.onDiplomacyPrompt(raidAlert);
        return;
      }
    }
  }

  raidAlert.dialogName = "RAIDSCALP";
  raidAlert.stringTokens = {tPlural, colName};
  ctx.report.prompts.push_back(raidAlert);
  ctx.eventSink.onDiplomacyPrompt(raidAlert);
}

void ClassicNativeController::evaluateGiftOrWarning(
    AIContext &ctx, int tribeId, int villageIndex, int targetNation,
    const INativePersonality &personality) {
  evaluateGiftOrWarningInternal(ctx, tribeId, villageIndex, targetNation,
                                personality, -1, nullptr, -1);
}

void ClassicNativeController::evaluateGiftOrWarningInternal(
    AIContext &ctx, int tribeId, int villageIndex, int targetNation,
    const INativePersonality &personality, int preferredColonyIdx,
    const Colonize::UnitData *visitingBraveSnap, int visitingBraveIdx) {
  if (targetNation != ctx.state.getHumanPlayerIndex())
    return;
  auto &tribeAI = ctx.blackboard.tribes[tribeId];
  const int turn = static_cast<int>(ctx.state.getTurn());
  if (turn - tribeAI.lastGiftTurn < 4)
    return;
  if (!ctx.rng.chance(personality.getProfile().giftFrequencyPercent))
    return;

  // Locate target human colony near village (or use the exact adjacent colony if specified)
  const auto *v =
      (villageIndex >= 0 &&
       villageIndex < static_cast<int>(ctx.state.getTribes().size()))
          ? &ctx.state.getTribes()[villageIndex]
          : nullptr;
  if (!v)
    return;

  int colIdx = -1;
  if (preferredColonyIdx >= 0 &&
      preferredColonyIdx < static_cast<int>(ctx.state.getColonies().size()) &&
      static_cast<int>(ctx.state.getColonies()[preferredColonyIdx].nation) ==
          targetNation) {
    colIdx = preferredColonyIdx;
  } else {
    int bestD = 9;
    for (int ci = 0; ci < static_cast<int>(ctx.state.getColonies().size());
         ++ci) {
      const auto &c = ctx.state.getColonies()[ci];
      if (static_cast<int>(c.nation) == targetNation) {
        int d = NativeSystem::octagonalDistance(v->x, v->y, c.x, c.y);
        if (d < bestD) {
          bestD = d;
          colIdx = ci;
        }
      }
    }
  }
  if (colIdx < 0)
    return;

  auto &col = ctx.state.getColonies()[colIdx];
  tribeAI.lastGiftTurn = turn;
  const std::string tPlural = getTribePlural(ctx.gameData, tribeId);

  AIDiplomacyPrompt p;
  p.kind = AIDiplomacyPromptKind::NativeGiftOffer;
  p.tribeId = tribeId;
  p.villageIndex = villageIndex;
  p.colonyIndex = colIdx;
  p.targetNation = targetNation;
  p.advisorAsset = NativeSystem::getPortraitAsset(
      ctx.state, villageIndex, static_cast<uint8_t>(targetNation));

  if (col.stock[static_cast<int>(Colonize::CargoType::Food)] < 20) {
    int foodGift = 25;
    col.stock[static_cast<int>(Colonize::CargoType::Food)] +=
        static_cast<int16_t>(foodGift);
    p.dialogName = "INDIANGIVEFOOD";
    p.cargoType = static_cast<int>(Colonize::CargoType::Food);
    p.cargoAmount = foodGift;
    p.stringTokens = {tPlural};
    p.numberTokens = {foodGift};
  } else if (col.stock[static_cast<int>(Colonize::CargoType::Food)] > 80 &&
             ctx.rng.chance(30)) {
    int requested = 20;
    int curFood = col.stock[static_cast<int>(Colonize::CargoType::Food)];
    p.dialogName = "INDIANBEGFOOD";
    p.cargoType = static_cast<int>(Colonize::CargoType::Food);
    p.cargoAmount = requested;
    p.stringTokens = {tPlural, col.name};
    p.numberTokens = {requested, curFood};
    const uint16_t colX = col.x;
    const uint16_t colY = col.y;
    p.onResponse = [&state = ctx.state, &tribeAI, colX, colY, targetNation, tribeId,
                    requested](int opt) {
      auto *c = state.getColonyAt(colX, colY);
      const bool accepted = (opt == 1 && c && c->stock[0] >= requested);
      if (accepted) {
        c->stock[0] -= static_cast<int16_t>(requested);
        tribeAI.alarmTowardNation[targetNation] =
            std::max(0, tribeAI.alarmTowardNation[targetNation] - 15);
      } else {
        tribeAI.alarmTowardNation[targetNation] =
            std::min(100, tribeAI.alarmTowardNation[targetNation] + 10);
      }
      const int16_t delta = accepted ? -15 : 10;
      for (auto &tv : state.getTribes()) {
        if (tv.population > 0 &&
            static_cast<int>(NativeSystem::getNormalizedNation(tv.nation)) ==
                tribeId) {
          const int nextAlarm =
              std::clamp(static_cast<int>(tv.getAlarm(targetNation)) + delta, 0, 100);
          tv.setAlarm(targetNation, static_cast<int16_t>(nextAlarm));
        }
      }
      if (!accepted) {
        if (tribeAI.alarmTowardNation[targetNation] >= 65) {
          NativeSystem::setAttitude(state, static_cast<uint8_t>(4 + tribeId),
                                    static_cast<uint8_t>(targetNation),
                                    TribalAttitude::Angry);
        }
      }
    };
  } else {
    int giftCargo = static_cast<int>(Colonize::CargoType::Furs);
    int amount = 15;
    col.stock[giftCargo] += static_cast<int16_t>(amount);
    const auto *cInfo = ctx.gameData.getCargoByIndex(giftCargo);
    p.dialogName = "INDIANGIVESTUFF";
    p.cargoType = giftCargo;
    p.cargoAmount = amount;
    p.stringTokens = {tPlural, col.name, cInfo ? cInfo->name : "Furs"};
    p.numberTokens = {amount};
  }

  if (visitingBraveSnap != nullptr) {
    emitNativeMoveEvent(ctx, *visitingBraveSnap, visitingBraveIdx,
                        visitingBraveSnap->x, visitingBraveSnap->y, col.x,
                        col.y, true);
  }
  p.afterMoveIndex = static_cast<int>(ctx.report.visibleMoves.size());
  ctx.report.prompts.push_back(p);
  ctx.eventSink.onDiplomacyPrompt(p);
}

void ClassicNativeController::initiateChiefAudience(
    AIContext &ctx, int unitIndex, int villageIndex,
    const INativePersonality & /*personality*/
) {
  const int roll = ctx.rng.nextInt(1, 3);
  auto res = NativeSystem::resolveChiefAudience(ctx.state, ctx.gameData,
                                                unitIndex, villageIndex, roll);
  const auto *v =
      (villageIndex >= 0 &&
       villageIndex < static_cast<int>(ctx.state.getTribes().size()))
          ? &ctx.state.getTribes()[villageIndex]
          : nullptr;
  const auto *u = ctx.state.getUnit(unitIndex);

  AIDiplomacyPrompt p;
  p.kind = AIDiplomacyPromptKind::NativeChiefAudience;
  p.dialogName = res.dialogName;
  p.tribeId =
      v ? static_cast<int>(NativeSystem::getNormalizedNation(v->nation)) : -1;
  p.villageIndex = villageIndex;
  p.unitIndex = unitIndex;
  p.targetNation =
      u ? static_cast<int>(u->owner) : ctx.state.getHumanPlayerIndex();
  p.goldAmount = res.goldGift;
  p.skillProfession = res.skillTaught;
  p.advisorAsset = res.advisorAsset;
  if (p.tribeId >= 0) {
    p.stringTokens.push_back(getTribePlural(ctx.gameData, p.tribeId));
  }
  if (!res.skillName.empty()) {
    p.stringTokens.push_back(res.skillName);
  }
  if (res.goldGift > 0) {
    p.numberTokens.push_back(res.goldGift);
  }

  ctx.report.prompts.push_back(p);
  ctx.eventSink.onDiplomacyPrompt(p);
}

} // namespace Viceroy::AI
