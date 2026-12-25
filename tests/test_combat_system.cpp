#include "colonize/GameData.h"
#include "game/CombatSystem.h"
#include "game/GameState.h"
#include "game/MovementSystem.h"
#include "game/TurnSystem.h"
#include "game/UnitActionSystem.h"
#include <cassert>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <iostream>
#include "TestFixturePaths.h"

using namespace Viceroy;

static Colonize::GameData loadTestData() {
  Colonize::GameData gameData;
  std::filesystem::path assets = ViceroyTest::getAssetsDir();
  bool ok = gameData.load(assets.string());
  assert(ok && "Failed to load game data");
  return gameData;
}

static void setupNations(GameState &state) {
  for (int i = 0; i < 4; ++i) {
    state.setPlayerControl(i, Colonize::PlayerControl::AI);
    state.setGold(static_cast<Colonize::Nation>(i), 1000);
  }
  state.setPlayerControl(0, Colonize::PlayerControl::Human);
}

// ============================================================================
// Story 6.1: Combat Odds & Modifiers Evaluation
// ============================================================================
void testCombatBaseStrengthAndModifiers() {
  GameState state;
  setupNations(state);
  Colonize::GameData gameData = loadTestData();

  // 1. Veteran Soldier (profession VeteranSoldier) vs Free Colonist
  Colonize::UnitData vetSoldier{};
  vetSoldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
  vetSoldier.profession =
      static_cast<uint8_t>(Colonize::Profession::VeteranSoldier);
  vetSoldier.owner = 0; // English
  vetSoldier.x = 10;
  vetSoldier.y = 10;
  vetSoldier.moves = 0;
  state.getUnits().push_back(vetSoldier);
  const int vetSoldierIdx = 0;

  Colonize::UnitData colonist{};
  colonist.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
  colonist.owner = 1; // French
  colonist.x = 11;
  colonist.y = 10;
  state.getUnits().push_back(colonist);
  const int colonistIdx = 1;

  CombatOdds odds = CombatSystem::calculateCombatOdds(
      state, gameData, vetSoldierIdx, colonistIdx);
  // Base attack of soldier from NAMES.TXT is 2, +50% for veteran = 3.0
  assert(odds.baseAttack >= 2.0f);
  assert(odds.effectiveAttack >= 3.0f);
  assert(odds.attackerWinProbability > 0.6f);

  // 2. Dragoon mounted charge bonus vs infantry in open
  Colonize::UnitData vetDragoon{};
  vetDragoon.type = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
  vetDragoon.profession =
      static_cast<uint8_t>(Colonize::Profession::VeteranDragoon);
  vetDragoon.owner = 0;
  vetDragoon.x = 10;
  vetDragoon.y = 10;
  vetDragoon.moves = 0;
  state.getUnits().push_back(vetDragoon);
  const int dragoonIdx = 2;

  CombatOdds dragoonOdds = CombatSystem::calculateCombatOdds(
      state, gameData, dragoonIdx, colonistIdx);
  bool hasAttackBonus = false;
  bool hasMountedCharge = false;
  for (const auto &mod : dragoonOdds.attackModifiers) {
    if (mod.label == "Attack Bonus") {
      hasAttackBonus = true;
      assert(mod.percent == 50);
    }
    if (mod.label == "Mounted Charge") {
      hasMountedCharge = true;
      assert(mod.percent == 50);
    }
  }
  assert(hasAttackBonus);
  assert(hasMountedCharge);

  // 3. Artillery attacking a settlement / fortified defense
  Colonize::UnitData artillery{};
  artillery.type = static_cast<uint8_t>(Colonize::UnitType::Artillery);
  artillery.owner = 0;
  artillery.x = 10;
  artillery.y = 10;
  artillery.moves = 0;
  state.getUnits().push_back(artillery);
  const int artIdx = 3;

  // Put defender in a colony with Stockade
  Colonize::ColonyData col{};
  col.x = 11;
  col.y = 10;
  col.nation = 1;
  col.buildings.stockade = 1; // Stockade
  std::snprintf(col.name, sizeof(col.name), "%s", "Fortified Town");
  state.getColonies().push_back(col);
  const int colonyIdx = 0;

  CombatOdds siegeOdds = CombatSystem::calculateCombatOdds(
      state, gameData, artIdx, colonistIdx, colonyIdx);
  bool hasStockadeBonus = false;
  for (const auto &mod : siegeOdds.defenseModifiers) {
    if (mod.label.find("Colony") != std::string::npos ||
        mod.label.find("Stockade") != std::string::npos) {
      hasStockadeBonus = true;
      assert(mod.percent >= 100);
    }
  }
  assert(hasStockadeBonus);

  // 4. Francis Drake Privateer bonus (+50%)
  Colonize::UnitData privateer{};
  privateer.type = static_cast<uint8_t>(Colonize::UnitType::Privateer);
  privateer.owner = 0; // English
  privateer.x = 5;
  privateer.y = 5;
  state.getUnits().push_back(privateer);
  const int privIdx = 4;

  Colonize::UnitData enemyShip{};
  enemyShip.type = static_cast<uint8_t>(Colonize::UnitType::Merchantman);
  enemyShip.owner = 1;
  enemyShip.x = 6;
  enemyShip.y = 5;
  state.getUnits().push_back(enemyShip);
  const int enemyShipIdx = 5;

  // Give England Francis Drake in Congress
  state.setFoundingFatherOwner(Colonize::FoundingFatherId::FrancisDrake, 0);
  CombatOdds drakeOdds =
      CombatSystem::calculateCombatOdds(state, gameData, privIdx, enemyShipIdx);
  bool hasDrakeBonus = false;
  for (const auto &mod : drakeOdds.attackModifiers) {
    if (mod.label.find("Drake") != std::string::npos) {
      hasDrakeBonus = true;
      assert(mod.percent == 50);
    }
  }
  assert(hasDrakeBonus);

  std::cout << "[PASS] testCombatBaseStrengthAndModifiers\n";
}

// ============================================================================
// Story 6.2: Probabilistic Resolution & Loss Cascade Hierarchy
// ============================================================================
void testUnitLossCascadeHierarchy() {
  GameState state;
  setupNations(state);
  Colonize::GameData gameData = loadTestData();

  // 1. Dragoon defeated -> loses horses, becomes Soldier
  Colonize::UnitData dragoon{};
  dragoon.type = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
  dragoon.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
  dragoon.owner = 0;
  dragoon.x = 10;
  dragoon.y = 10;
  const int dragoonIdx = state.addUnit(dragoon);

  Colonize::UnitData enemy{};
  enemy.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
  enemy.owner = 1;
  enemy.x = 11;
  enemy.y = 10;
  const int enemyIdx = state.addUnit(enemy);

  CombatOdds oddsDragoon =
      CombatSystem::calculateCombatOdds(state, gameData, dragoonIdx, enemyIdx);
  // Force attacker loss
  CombatResult resultDragoon =
      CombatSystem::resolveCombat(state, gameData, oddsDragoon, false);
  assert(resultDragoon.attackerLoss == CombatLossType::Demoted);
  assert(state.getUnit(dragoonIdx)->type ==
         static_cast<uint8_t>(Colonize::UnitType::Soldier));

  // 2. Veteran Dragoon defeated -> loses horses, becomes Veteran Soldier
  Colonize::UnitData vetDragoon{};
  vetDragoon.type = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
  vetDragoon.profession =
      static_cast<uint8_t>(Colonize::Profession::VeteranDragoon);
  vetDragoon.owner = 0;
  vetDragoon.x = 10;
  vetDragoon.y = 10;
  const int vetDragoonIdx = state.addUnit(vetDragoon);

  CombatOdds oddsVetDragoon = CombatSystem::calculateCombatOdds(
      state, gameData, vetDragoonIdx, enemyIdx);
  CombatResult resultVetDragoon =
      CombatSystem::resolveCombat(state, gameData, oddsVetDragoon, false);
  assert(resultVetDragoon.attackerLoss == CombatLossType::Demoted);
  assert(state.getUnit(vetDragoonIdx)->type ==
         static_cast<uint8_t>(Colonize::UnitType::Soldier));

  // 3. Soldier defeated -> loses muskets, becomes unarmed colonist
  Colonize::UnitData soldier{};
  soldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
  soldier.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
  soldier.owner = 0;
  soldier.x = 10;
  soldier.y = 10;
  const int soldierIdx = state.addUnit(soldier);

  CombatOdds oddsSoldier =
      CombatSystem::calculateCombatOdds(state, gameData, soldierIdx, enemyIdx);
  CombatResult resultSoldier =
      CombatSystem::resolveCombat(state, gameData, oddsSoldier, false);
  assert(resultSoldier.attackerLoss == CombatLossType::Demoted);
  assert(state.getUnit(soldierIdx)->type ==
         static_cast<uint8_t>(Colonize::UnitType::Colonist));

  // 4. Colonist defeated -> Captured
  Colonize::UnitData colonist{};
  colonist.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
  colonist.owner = 0;
  colonist.x = 10;
  colonist.y = 10;
  const int colIdx = state.addUnit(colonist);

  CombatOdds oddsColonist =
      CombatSystem::calculateCombatOdds(state, gameData, colIdx, enemyIdx);
  CombatResult resultColonist =
      CombatSystem::resolveCombat(state, gameData, oddsColonist, false);
  assert(resultColonist.attackerLoss == CombatLossType::Captured);

  // 5. Wagon Train defeated -> Captured
  Colonize::UnitData wagon{};
  wagon.type = static_cast<uint8_t>(Colonize::UnitType::WagonTrain);
  wagon.owner = 0;
  wagon.x = 10;
  wagon.y = 10;
  const int wagonIdx = state.addUnit(wagon);

  CombatOdds oddsWagon =
      CombatSystem::calculateCombatOdds(state, gameData, wagonIdx, enemyIdx);
  CombatResult resultWagon =
      CombatSystem::resolveCombat(state, gameData, oddsWagon, false);
  assert(resultWagon.attackerLoss == CombatLossType::CapturedWagon);

  // 6. Artillery defeated -> Damaged, then Destroyed
  Colonize::UnitData artillery{};
  artillery.type = static_cast<uint8_t>(Colonize::UnitType::Artillery);
  artillery.owner = 0;
  artillery.x = 10;
  artillery.y = 10;
  const int artIdx = state.addUnit(artillery);

  CombatOdds oddsArt1 =
      CombatSystem::calculateCombatOdds(state, gameData, artIdx, enemyIdx);
  CombatResult resultArt1 =
      CombatSystem::resolveCombat(state, gameData, oddsArt1, false);
  assert(resultArt1.attackerLoss == CombatLossType::DamagedArtillery);
  assert(state.getUnit(artIdx)->isDamaged());

  CombatOdds oddsArt2 =
      CombatSystem::calculateCombatOdds(state, gameData, artIdx, enemyIdx);
  CombatResult resultArt2 =
      CombatSystem::resolveCombat(state, gameData, oddsArt2, false);
  assert(resultArt2.attackerLoss == CombatLossType::DestroyedArtillery);

  // 7. Naval Ship defeated -> Damaged to port
  Colonize::UnitData galleon{};
  galleon.type = static_cast<uint8_t>(Colonize::UnitType::Galleon);
  galleon.owner = 0;
  galleon.x = 10;
  galleon.y = 10;
  const int shipIdx = state.addUnit(galleon);

  Colonize::UnitData enemyShip{};
  enemyShip.type = static_cast<uint8_t>(Colonize::UnitType::Frigate);
  enemyShip.owner = 1;
  enemyShip.x = 11;
  enemyShip.y = 10;
  const int enemyShipIdx = state.addUnit(enemyShip);

  CombatOdds oddsShip =
      CombatSystem::calculateCombatOdds(state, gameData, shipIdx, enemyShipIdx);
  CombatResult resultShip =
      CombatSystem::resolveCombat(state, gameData, oddsShip, false);
  assert(resultShip.attackerLoss == CombatLossType::DamagedShip);
  assert(state.getUnit(shipIdx)->isDamaged());

  // 8. Privateer defeated -> Sunk
  Colonize::UnitData priv{};
  priv.type = static_cast<uint8_t>(Colonize::UnitType::Privateer);
  priv.owner = 0;
  priv.x = 10;
  priv.y = 10;
  const int privIdx = state.addUnit(priv);

  CombatOdds oddsPriv =
      CombatSystem::calculateCombatOdds(state, gameData, privIdx, enemyShipIdx);
  CombatResult resultPriv =
      CombatSystem::resolveCombat(state, gameData, oddsPriv, false);
  assert(resultPriv.attackerLoss == CombatLossType::SunkPrivateer);

  std::cout << "[PASS] testUnitLossCascadeHierarchy\n";
}

void testGeorgeWashingtonPromotion() {
  GameState state;
  setupNations(state);
  Colonize::GameData gameData = loadTestData();

  // Regular soldier wins battle with George Washington
  Colonize::UnitData soldier{};
  soldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
  soldier.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
  soldier.owner = 0;
  soldier.x = 10;
  soldier.y = 10;
  state.getUnits().push_back(soldier);
  const int soldierIdx = 0;

  Colonize::UnitData enemy{};
  enemy.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
  enemy.owner = 1;
  enemy.x = 11;
  enemy.y = 10;
  state.getUnits().push_back(enemy);
  const int enemyIdx = 1;

  // Grant George Washington
  state.setFoundingFatherOwner(Colonize::FoundingFatherId::GeorgeWashington, 0);

  CombatOdds odds =
      CombatSystem::calculateCombatOdds(state, gameData, soldierIdx, enemyIdx);
  // Force attacker win
  CombatResult result =
      CombatSystem::resolveCombat(state, gameData, odds, true);
  assert(result.attackerWon);
  assert(result.attackerPromotedToVeteran);
  assert(state.getUnit(soldierIdx)->profession ==
         static_cast<uint8_t>(Colonize::Profession::VeteranSoldier));

  std::cout << "[PASS] testGeorgeWashingtonPromotion\n";
}

// ============================================================================
// Story 6.3: Colony Sieges & Capturing Settlements & Paul Revere
// ============================================================================
void testPaulRevereMinutemanResponse() {
  GameState state;
  setupNations(state);
  Colonize::GameData gameData = loadTestData();

  // Setup colony with an unarmed colonist and 100 muskets in warehouse
  Colonize::ColonyData col{};
  col.x = 15;
  col.y = 15;
  col.nation = 0; // English
  std::snprintf(col.name, sizeof(col.name), "%s", "Boston");
  constexpr size_t musketsIdx =
      static_cast<size_t>(Colonize::CargoType::Muskets);
  col.stock[musketsIdx] = 100; // 100 Muskets in warehouse
  state.getColonies().push_back(col);

  Colonize::UnitData unarmedColonist{};
  unarmedColonist.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
  unarmedColonist.profession =
      static_cast<uint8_t>(Colonize::Profession::FreeColonist);
  unarmedColonist.owner = 0;
  unarmedColonist.x = 15;
  unarmedColonist.y = 15;
  state.getUnits().push_back(unarmedColonist);
  const int colonistIdx = 0;

  Colonize::UnitData attacker{};
  attacker.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
  attacker.owner = 1; // French
  attacker.x = 16;
  attacker.y = 15;
  state.getUnits().push_back(attacker);
  const int attackerIdx = 1;

  // Without Paul Revere, unarmed colonist defends as colonist
  int defenderIdx =
      CombatSystem::findStrongestDefender(state, gameData, 15, 15, attackerIdx);
  assert(defenderIdx == colonistIdx);
  assert(state.getUnit(defenderIdx)->type ==
         static_cast<uint8_t>(Colonize::UnitType::Colonist));

  // With Paul Revere in Congress
  state.setFoundingFatherOwner(Colonize::FoundingFatherId::PaulRevere, 0);
  defenderIdx =
      CombatSystem::findStrongestDefender(state, gameData, 15, 15, attackerIdx);
  assert(defenderIdx == colonistIdx);
  // Colonist should now be armed as Soldier and warehouse muskets reduced by 50
  assert(state.getUnit(defenderIdx)->type ==
         static_cast<uint8_t>(Colonize::UnitType::Soldier));
  assert(state.getColonies()[0].stock[musketsIdx] == 50);

  std::cout << "[PASS] testPaulRevereMinutemanResponse\n";
}

void testColonyCaptureAndPlunder() {
  GameState state;
  setupNations(state);
  Colonize::GameData gameData = loadTestData();

  // Test 1: Single colony captures 100% of the victim's treasury
  state.setGold(Colonize::Nation::French, 2000);
  state.setGold(Colonize::Nation::English, 500);

  Colonize::ColonyData col{};
  col.x = 20;
  col.y = 20;
  col.nation = 1; // French
  std::snprintf(col.name, sizeof(col.name), "%s", "New Orleans");
  col.population = 3;
  col.stock[0] = 100; // 100 food in warehouse
  col.stock[4] = 75;  // 75 tobacco
  state.getColonies().push_back(col);

  // Station a French Wagon Train in the colony
  Colonize::UnitData wagon{};
  wagon.type = static_cast<uint8_t>(Colonize::UnitType::WagonTrain);
  wagon.owner = 1; // French
  wagon.x = 20;
  wagon.y = 20;
  state.addUnit(wagon);

  // Capture the single colony
  int plunderedGold = 0;
  bool captured =
      CombatSystem::resolveColonyCapture(state, gameData, 0, 0, plunderedGold);
  assert(captured);
  assert(state.getColonies()[0].nation == 0); // Transferred to England
  assert(plunderedGold == 2000);              // 100% of treasury plundered
  assert(state.getGold(Colonize::Nation::English) == 2500);
  assert(state.getGold(Colonize::Nation::French) == 0);
  // Warehouse stock preserved
  assert(state.getColonies()[0].stock[0] == 100);
  assert(state.getColonies()[0].stock[4] == 75);
  // Colony population preserved
  assert(state.getColonies()[0].population == 3);
  // Stationed wagon train captured
  assert(state.getUnits()[0].owner == 0); // Transferred to England

  // Test 2: Proportional plunder with multiple colonies
  // Spanish empire has 1000 gold and two colonies:
  // Colony A: pop 4
  // Colony B: pop 6
  // Total pop = 10. Capturing Colony A plunders 1000 * 4 / 10 = 400 gold!
  state.getColonies().clear();
  state.getUnits().clear();
  state.setGold(Colonize::Nation::Spanish, 1000);
  state.setGold(Colonize::Nation::English, 100);

  Colonize::ColonyData colA{};
  colA.x = 30;
  colA.y = 30;
  colA.nation = 2; // Spanish
  std::snprintf(colA.name, sizeof(colA.name), "%s", "Isabella");
  colA.population = 4;
  colA.stock[1] = 50; // 50 sugar
  state.getColonies().push_back(colA);

  Colonize::ColonyData colB{};
  colB.x = 35;
  colB.y = 35;
  colB.nation = 2; // Spanish
  std::snprintf(colB.name, sizeof(colB.name), "%s", "Santo Domingo");
  colB.population = 6;
  state.getColonies().push_back(colB);

  int plunderedA = 0;
  bool capturedA =
      CombatSystem::resolveColonyCapture(state, gameData, 0, 0, plunderedA);
  assert(capturedA);
  assert(plunderedA == 400); // 1000 * 4 / 10 = 400
  assert(state.getGold(Colonize::Nation::Spanish) == 600);
  assert(state.getGold(Colonize::Nation::English) == 500);
  assert(state.getColonies()[0].stock[1] == 50);

  // Capturing remaining Colony B plunders 600 * 6 / 6 = 600 gold!
  int plunderedB = 0;
  bool capturedB =
      CombatSystem::resolveColonyCapture(state, gameData, 1, 0, plunderedB);
  assert(capturedB);
  assert(plunderedB == 600);
  assert(state.getGold(Colonize::Nation::Spanish) == 0);
  assert(state.getGold(Colonize::Nation::English) == 1100);

  // Test 3: Combat conquest with resolveCombat and @CAPTURED dialog tokens
  state.getColonies().clear();
  state.getUnits().clear();
  state.setGold(Colonize::Nation::Dutch, 800);
  state.setGold(Colonize::Nation::English, 200);

  Colonize::ColonyData dutchCol{};
  dutchCol.x = 10;
  dutchCol.y = 10;
  dutchCol.nation = 3; // Dutch
  std::snprintf(dutchCol.name, sizeof(dutchCol.name), "%s", "New Amsterdam");
  dutchCol.population = 2;
  state.getColonies().push_back(dutchCol);

  // English veteran dragoon at (9, 10)
  Colonize::UnitData attackerUnit{};
  attackerUnit.type = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
  attackerUnit.owner = 0; // English
  attackerUnit.x = 9;
  attackerUnit.y = 10;
  state.addUnit(attackerUnit);

  // Dutch colonist defending at (10, 10)
  Colonize::UnitData defenderUnit{};
  defenderUnit.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
  defenderUnit.owner = 3; // Dutch
  defenderUnit.x = 10;
  defenderUnit.y = 10;
  state.addUnit(defenderUnit);

  CombatOdds odds =
      CombatSystem::calculateCombatOdds(state, gameData, 0, 1, 0, -1);
  CombatResult res =
      CombatSystem::resolveCombat(state, gameData, odds, true); // force win
  assert(res.attackerWon);
  assert(res.capturedColony);
  assert(res.dialogName == "CAPTURED");
  assert(res.plunderedGold == 800);
  assert(res.stringTokens.size() >= 3);
  assert(res.stringTokens[0] == "English");
  assert(res.stringTokens[2] == "New Amsterdam");
  assert(res.numberTokens.size() >= 1);
  assert(res.numberTokens[0] == 800);
  // Attacker marched into the colony
  assert(state.getUnit(0)->x == 10 && state.getUnit(0)->y == 10);
  assert(state.getColonies()[0].nation == 0); // Now English

  std::cout << "[PASS] testColonyCaptureAndPlunder\n";
}

void testIndianVillageConquestAndCortes() {
  GameState state;
  setupNations(state);
  Colonize::GameData gameData = loadTestData();

  // Setup an Indian village
  Colonize::TribeData village{};
  village.x = 25;
  village.y = 25;
  village.nation = static_cast<uint8_t>(Colonize::IndianNation::Aztec);
  village.alarm[0] = 0;
  state.getTribes().push_back(village);

  // Attacker without Cortes
  Colonize::UnitData attacker{};
  attacker.type = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
  attacker.profession =
      static_cast<uint8_t>(Colonize::Profession::VeteranDragoon);
  attacker.owner = 0;
  attacker.x = 24;
  attacker.y = 25;
  state.getUnits().push_back(attacker);
  const int attackerIdx = 0;

  CombatOdds odds = CombatSystem::calculateCombatOdds(state, gameData,
                                                      attackerIdx, -1, -1, 0);
  CombatResult result =
      CombatSystem::resolveCombat(state, gameData, odds, true);
  assert(result.attackerWon);
  assert(result.destroyedVillage);
  assert(result.treasureSpawnGold >= 1000); // Aztec gives substantial plunder

  // With Hernan Cortes in Congress
  state.setFoundingFatherOwner(Colonize::FoundingFatherId::HernanCortes, 0);
  Colonize::TribeData incaVillage{};
  incaVillage.x = 30;
  incaVillage.y = 30;
  incaVillage.nation = static_cast<uint8_t>(Colonize::IndianNation::Inca);
  incaVillage.alarm[0] = 0;
  state.getTribes().push_back(incaVillage);

  const int incaIdx = static_cast<int>(state.getTribes().size()) - 1;
  CombatOdds oddsCortes = CombatSystem::calculateCombatOdds(
      state, gameData, attackerIdx, -1, -1, incaIdx);
  CombatResult resultCortes =
      CombatSystem::resolveCombat(state, gameData, oddsCortes, true);
  assert(resultCortes.attackerWon);
  assert(resultCortes.destroyedVillage);
  // Cortes should give 50% bonus gold
  assert(resultCortes.treasureSpawnGold > result.treasureSpawnGold);

  std::cout << "[PASS] testIndianVillageConquestAndCortes\n";
}

// ============================================================================
// Story 6.4: Naval Warfare, Bombardment & Privateer Commerce Raiding
// ============================================================================
void testCoastalFortBombardment() {
  GameState state;
  setupNations(state);
  Colonize::GameData gameData = loadTestData();

  // Colony at (10, 10) with Fort (stockade = 2)
  Colonize::ColonyData col{};
  col.x = 10;
  col.y = 10;
  col.nation = 0; // English
  std::snprintf(col.name, sizeof(col.name), "%s", "Portsmouth");
  col.buildings.stockade = 2; // Fort
  state.getColonies().push_back(col);

  // Enemy ship adjacent at (11, 10)
  Colonize::UnitData frenchShip{};
  frenchShip.type = static_cast<uint8_t>(Colonize::UnitType::Merchantman);
  frenchShip.owner = 1; // French
  frenchShip.x = 11;
  frenchShip.y = 10;
  frenchShip.moves = 0;
  state.getUnits().push_back(frenchShip);
  const int shipIdx = 0;

  // Set war between English and French
  CombatSystem::setWar(state, 0, 1, true);

  CombatResult result;
  bool bombarded = CombatSystem::checkCoastalFortBombardment(
      state, gameData, shipIdx, 11, 10, &result);
  assert(bombarded);
  assert(result.odds.baseAttack == 8.0f); // Fort intrinsic battery strength
  const int maxSub = MovementSystem::getMaxSubPoints(gameData, frenchShip.type);
  assert(state.getUnit(shipIdx)->moves ==
         maxSub); // Moves consumed by coastal fort patrol zone

  if (result.attackerWon) {
    assert(result.dialogName == "SHIPDAMAGE");
    assert(result.soundName == "ShipDamaged");
    assert(result.stringTokens.size() == 3);
    assert(result.stringTokens[0] == "French");
    assert(result.stringTokens[1] == "Merchantman");
  } else {
    assert(result.dialogName == "FORTFIRE");
    assert(result.soundName == "NavalCannonBlast");
    assert(result.stringTokens.size() == 4);
    assert(result.stringTokens[0] == "Fort");
    assert(result.stringTokens[1] == "Portsmouth");
    assert(result.stringTokens[2] == "French");
    assert(result.stringTokens[3] == "Merchantman");
  }

  // Fortress upgrade (stockade = 7 cumulative bitmask) with garrisoned Artillery bonus (+6 per
  // artillery)
  state.getColonies()[0].buildings.stockade = 7;
  Colonize::UnitData art{};
  art.type = static_cast<uint8_t>(Colonize::UnitType::Artillery);
  art.owner = 0; // English
  art.x = 10;
  art.y = 10;
  state.getUnits().push_back(art);

  auto *ship = state.getUnit(shipIdx);
  ship->x = 11;
  ship->y = 10;
  ship->setDamaged(false);
  ship->moves = 0;

  bombarded = CombatSystem::checkCoastalFortBombardment(
      state, gameData, shipIdx, 11, 10, &result);
  assert(bombarded);
  // Fortress base (12.0) + garrisoned artillery (6.0) = 18.0
  assert(result.odds.baseAttack == 18.0f);
  assert(state.getUnit(shipIdx)->moves == maxSub);

  // Non-adjacent ship at (15, 15) should not be bombarded
  ship = state.getUnit(shipIdx);
  ship->x = 15;
  ship->y = 15;
  bombarded = CombatSystem::checkCoastalFortBombardment(
      state, gameData, shipIdx, 15, 15, &result);
  assert(!bombarded);

  std::cout << "[PASS] testCoastalFortBombardment\n";
}

void testPrivateerCommerceRaiding() {
  GameState state;
  setupNations(state);
  Colonize::GameData gameData = loadTestData();

  // Privateer can attack without war declaration
  Colonize::UnitData priv{};
  priv.type = static_cast<uint8_t>(Colonize::UnitType::Privateer);
  priv.owner = 0; // English (human player 0)
  priv.x = 10;
  priv.y = 10;
  state.getUnits().push_back(priv);
  const int privIdx = 0;

  // Available holds check
  assert(CombatSystem::getAvailableCargoHolds(state, gameData, privIdx) == 2);

  Colonize::UnitData merchant{};
  merchant.type = static_cast<uint8_t>(Colonize::UnitType::Merchantman);
  merchant.owner = 1; // French
  merchant.x = 11;
  merchant.y = 10;
  // Load 100 Rum in hold 0, 100 Silver in hold 1, 50 Cigars in hold 2
  merchant.setCargoItem(0, 9); // Rum
  merchant.cargoHold[0] = 100;
  merchant.setCargoItem(1, 7); // Silver
  merchant.cargoHold[1] = 100;
  merchant.setCargoItem(2, 10); // Cigars
  merchant.cargoHold[2] = 50;
  merchant.holdsOccupied = 3;
  state.getUnits().push_back(merchant);
  const int merchantIdx = 1;

  // Verify seizable cargo enumeration
  auto seizable =
      CombatSystem::getSeizableCargoes(state, gameData, merchantIdx);
  assert(seizable.size() == 3);
  assert(seizable[0].holdIndex == 0 && seizable[0].cargoType == 9 &&
         seizable[0].amount == 100);
  assert(seizable[1].holdIndex == 1 && seizable[1].cargoType == 7 &&
         seizable[1].amount == 100);
  assert(seizable[2].holdIndex == 2 && seizable[2].cargoType == 10 &&
         seizable[2].amount == 50);

  // Privateer has 1 hold pre-filled with 100 Food -> only 1 hold remaining!
  state.getUnit(privIdx)->setCargoItem(0, 0); // Food
  state.getUnit(privIdx)->cargoHold[0] = 100;
  state.getUnit(privIdx)->holdsOccupied = 1;
  assert(CombatSystem::getAvailableCargoHolds(state, gameData, privIdx) == 1);

  // Resolve combat with forced victory: 1 hold vs 3 cargoes -> requires player
  // cargo choice (@PICKACARGO)!
  CombatOdds odds =
      CombatSystem::calculateCombatOdds(state, gameData, privIdx, merchantIdx);
  CombatResult result =
      CombatSystem::resolveCombat(state, gameData, odds, true);
  assert(result.attackerWon);
  assert(result.requiresCargoChoice);
  assert(result.victorShipIndex == privIdx);
  assert(result.defeatedShipIndex == merchantIdx);
  assert(result.victorEmptyHolds == 1);
  assert(result.seizableCargoes.size() == 3);

  // Simulate player picking Silver (hold 1) -> compacts merchant's Cigars into hold 1
  int plunderedType = -1;
  int plunderedAmount = 0;
  bool transferred = CombatSystem::transferSeizedCargo(
      state, privIdx, merchantIdx, 1, plunderedType, plunderedAmount);
  assert(transferred);
  assert(plunderedType == 7);
  assert(plunderedAmount == 100);
  assert(state.getUnit(privIdx)->cargoHold[1] == 100);
  assert(state.getUnit(privIdx)->getCargoItem(1) == 7);
  assert(state.getUnit(privIdx)->holdsOccupied == 2);
  assert(state.getUnit(merchantIdx)->holdsOccupied == 2);
  assert(state.getUnit(merchantIdx)->cargoHold[0] == 100); // Rum still present
  assert(state.getUnit(merchantIdx)->cargoHold[1] == 50);  // Cigars compacted to slot 1
  assert(state.getUnit(merchantIdx)->getCargoItem(1) == 10);

  // Now privateer is completely full (2/2 holds occupied)
  assert(CombatSystem::getAvailableCargoHolds(state, gameData, privIdx) == 0);

  // Case: Empty privateer attacking ship with single cargo -> auto-transferred
  // without modal prompt
  state.getUnit(privIdx)->cargoHold[0] = 0;
  state.getUnit(privIdx)->cargoHold[1] = 0;
  state.getUnit(privIdx)->holdsOccupied = 0;
  state.getUnit(merchantIdx)->cargoHold[0] = 100;
  state.getUnit(merchantIdx)->cargoHold[1] = 0;
  state.getUnit(merchantIdx)->cargoHold[2] = 0; // Only Rum left
  state.getUnit(merchantIdx)->holdsOccupied = 1;

  result = CombatSystem::resolveCombat(state, gameData, odds, true);
  assert(result.attackerWon);
  assert(!result.requiresCargoChoice);
  assert(result.dialogName == "CARGOCAPTURE");
  assert(result.stringTokens.size() == 4);
  assert(result.stringTokens[0] == "French");
  assert(result.stringTokens[2]
             .empty()); // Privateer nationality is never disclosed!
  assert(result.stringTokens[3] == "Privateer");
  assert(result.numberTokens.size() == 1);
  assert(result.numberTokens[0] == 100);
  assert(state.getUnit(privIdx)->cargoHold[0] == 100);
  assert(state.getUnit(privIdx)->getCargoItem(0) == 9);

  // Case: Player attacked by enemy Privateer -> enemy nation is NOT mentioned
  Colonize::UnitData enemyPriv{};
  enemyPriv.type = static_cast<uint8_t>(Colonize::UnitType::Privateer);
  enemyPriv.owner = 1; // French Privateer
  enemyPriv.x = 20;
  enemyPriv.y = 20;
  state.getUnits().push_back(enemyPriv);
  const int enemyPrivIdx = static_cast<int>(state.getUnits().size() - 1);

  Colonize::UnitData playerShip{};
  playerShip.type = static_cast<uint8_t>(Colonize::UnitType::Merchantman);
  playerShip.owner = 0; // English player
  playerShip.x = 21;
  playerShip.y = 20;
  playerShip.setCargoItem(0, 7); // Silver
  playerShip.cargoHold[0] = 100;
  playerShip.holdsOccupied = 1;
  state.getUnits().push_back(playerShip);
  const int playerShipIdx = static_cast<int>(state.getUnits().size() - 1);

  CombatOdds enemyAtkOdds = CombatSystem::calculateCombatOdds(
      state, gameData, enemyPrivIdx, playerShipIdx);
  CombatResult enemyAtkRes =
      CombatSystem::resolveCombat(state, gameData, enemyAtkOdds, true);
  assert(enemyAtkRes.attackerWon);
  assert(enemyAtkRes.dialogName == "CARGOCAPTURE");
  assert(enemyAtkRes.stringTokens[0] == "English");
  assert(enemyAtkRes.stringTokens[1] == "Silver");
  assert(enemyAtkRes.stringTokens[2]
             .empty()); // Enemy Privateer country is NOT revealed!
  assert(enemyAtkRes.stringTokens[3] == "Privateer");

  // Case: Privateer sunk -> Privateer country is NOT mentioned
  CombatOdds sinkOdds = CombatSystem::calculateCombatOdds(
      state, gameData, playerShipIdx, enemyPrivIdx);
  CombatResult sinkRes =
      CombatSystem::resolveCombat(state, gameData, sinkOdds, true);
  assert(sinkRes.attackerWon);
  assert(sinkRes.dialogName == "SHIPSUNK");
  assert(sinkRes.stringTokens[0]
             .empty()); // Sunk Privateer country is NOT revealed!
  assert(sinkRes.stringTokens[1] == "Privateer");

  std::cout << "[PASS] testPrivateerCommerceRaiding\n";
}

// ============================================================================
// Story 6.5: Mercenary Combined Arms Packages
// ============================================================================
void testMercenaryOffers() {
  GameState state;
  setupNations(state);
  Colonize::GameData gameData = loadTestData();

  // Player with 1000 gold -> Not eligible (< 5000)
  state.setGold(Colonize::Nation::English, 1000);
  assert(!CombatSystem::isEligibleForMercenaries(state, 0));

  // Player with 6000 gold -> Mercenary offer eligible
  state.setGold(Colonize::Nation::English, 6000);
  assert(CombatSystem::isEligibleForMercenaries(state, 0));

  // Generate package
  MercenaryPackage pkg = CombatSystem::getMercenaryOffer(state, 0);
  assert(pkg.goldCost > 0 && pkg.goldCost <= 6000);
  assert(pkg.veteranSoldiers > 0 || pkg.veteranDragoons > 0 ||
         pkg.artillery > 0);

  // Accept package
  const int preUnitsCount = static_cast<int>(state.getUnits().size());
  bool accepted =
      CombatSystem::executeMercenaryPurchase(state, gameData, 0, pkg);
  assert(accepted);
  assert(state.getGold(Colonize::Nation::English) ==
         6000 - static_cast<uint32_t>(pkg.goldCost));
  assert(static_cast<int>(state.getUnits().size()) > preUnitsCount);

  std::cout << "[PASS] testMercenaryOffers\n";
}

// ============================================================================
// Story 6.1 Polish: Combat Analysis Layout & Multiple Bonuses Geometry
// ============================================================================
void testCombatAnalysisLayoutAndMultipleBonuses() {
  GameState state;
  setupNations(state);
  Colonize::GameData gameData = loadTestData();

  // Attacker: Soldiers at (10, 10)
  Colonize::UnitData soldier{};
  soldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
  soldier.owner = 0; // English
  soldier.x = 10;
  soldier.y = 10;
  soldier.moves = 0;
  state.getUnits().push_back(soldier);
  const int atkIdx = 0;

  // Defender: Braves on Mountain tile (11, 10)
  Colonize::UnitData brave{};
  brave.type = static_cast<uint8_t>(Colonize::UnitType::Brave);
  brave.owner = 4; // Native
  brave.x = 11;
  brave.y = 10;
  brave.moves = 0;
  state.getUnits().push_back(brave);
  const int defIdx = 1;

  // Set tile (11, 10) to Mountains (0x80)
  Colonize::MapTile t0{};
  t0.full = 0x80; // Mountain
  state.setTile(0, 11, 10, t0);

  // 1. Single Modifier on each side (Ground Truth Screenshot match)
  CombatOdds odds1 =
      CombatSystem::calculateCombatOdds(state, gameData, atkIdx, defIdx);
  assert(odds1.baseAttack == 2.0f);
  assert(odds1.baseDefense == 1.0f);
  assert(odds1.attackModifiers.size() == 1);
  assert(odds1.attackModifiers[0].label == "Attack Bonus");
  assert(odds1.attackModifiers[0].percent == 50);

  // Check dialog dimensions for 1 modifier
  const int maxMods1 =
      std::max(1, static_cast<int>(std::max(odds1.attackModifiers.size(),
                                            odds1.defenseModifiers.size())));
  assert(maxMods1 == 1);
  const int width1 = 214;
  const int height1 = 22 + 18 + (maxMods1 * 16) + 10;
  assert(height1 == 66); // Exactly 66 pixels in 320x200 space!
  const int x1 = (320 - width1) / 2;
  const int y1 = (200 - height1) / 2;
  assert(x1 == 53); // Exactly x=53 from ground truth!
  assert(y1 == 67); // Exactly y=67 from ground truth!

  // 2. Multiple Modifiers on Defender: Colony + Stockade + Fortified
  Colonize::ColonyData col{};
  std::strncpy(col.name, "Fort Orange", sizeof(col.name));
  col.nation = 1; // French
  col.x = 11;
  col.y = 10;
  col.population = 4;
  col.buildings.stockade = 1; // Stockade (+100%)
  state.getColonies().push_back(col);
  const int colIdx = 0;

  // Fortify defending brave
  state.getUnits()[defIdx].order = UnitActionSystem::kOrderFortified;

  CombatOdds oddsMulti = CombatSystem::calculateCombatOdds(
      state, gameData, atkIdx, defIdx, colIdx);
  assert(oddsMulti.defenseModifiers.size() >=
         2); // Fortified and Colony/Stockade
  const int maxModsMulti = std::max(
      1, static_cast<int>(std::max(oddsMulti.attackModifiers.size(),
                                   oddsMulti.defenseModifiers.size())));
  assert(maxModsMulti >= 2);

  const int heightMulti = 22 + 18 + (maxModsMulti * 16) + 10;
  assert(heightMulti >= 82);
  const int yMulti = (200 - heightMulti) / 2;
  assert(yMulti <= 59);

  std::cout << "[PASS] testCombatAnalysisLayoutAndMultipleBonuses\n";
}

void testNativeColonyRaidsAndBurning() {
  GameState state;
  setupNations(state);
  Colonize::GameData gameData = loadTestData();

  // Test 1: Native Brave defeats last defender of size 1 colony -> Burned to
  // the ground!
  Colonize::ColonyData smallCol{};
  smallCol.x = 15;
  smallCol.y = 15;
  smallCol.nation = 0; // English
  std::snprintf(smallCol.name, sizeof(smallCol.name), "%s", "Plymouth");
  smallCol.population = 1;
  state.getColonies().push_back(smallCol);

  // Set layer 2 ownership around Plymouth
  for (int dy = -1; dy <= 1; ++dy) {
    for (int dx = -1; dx <= 1; ++dx) {
      Colonize::MapTile t2{};
      t2.full = 0x00; // English (owner 0)
      state.setTile(2, 15 + dx, 15 + dy, t2);
    }
  }

  // Native Brave attacker (Iroquois = nation 4)
  Colonize::UnitData brave{};
  brave.type = static_cast<uint8_t>(Colonize::UnitType::Brave);
  brave.owner = 4; // Native (Iroquois)
  brave.x = 14;
  brave.y = 15;
  state.addUnit(brave);

  // Unarmed colonist defender
  Colonize::UnitData colonist{};
  colonist.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
  colonist.owner = 0; // English
  colonist.x = 15;
  colonist.y = 15;
  state.addUnit(colonist);

  CombatOdds odds1 =
      CombatSystem::calculateCombatOdds(state, gameData, 0, 1, 0, -1);
  CombatResult res1 = CombatSystem::resolveCombat(state, gameData, odds1,
                                                  true); // force brave win
  assert(res1.attackerWon);
  assert(res1.burnedColony);
  assert(res1.dialogName == "INDIANBURNCOLONY");
  assert(res1.soundName == "ColonyBurning");
  assert(state.getColonies().empty()); // Colony erased from state!

  // Test 2: Native Brave defeats defender of size 3 colony -> Raided!
  state.getColonies().clear();
  state.getUnits().clear();

  Colonize::ColonyData bigCol{};
  bigCol.x = 25;
  bigCol.y = 25;
  bigCol.nation = 0; // English
  std::snprintf(bigCol.name, sizeof(bigCol.name), "%s", "Jamestown");
  bigCol.population = 3;
  state.getColonies().push_back(bigCol);

  Colonize::UnitData brave2{};
  brave2.type = static_cast<uint8_t>(Colonize::UnitType::ArmedBrave);
  brave2.owner = 4;
  brave2.x = 24;
  brave2.y = 25;
  state.addUnit(brave2);

  Colonize::UnitData colonist2{};
  colonist2.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
  colonist2.owner = 0;
  colonist2.x = 25;
  colonist2.y = 25;
  state.addUnit(colonist2);

  CombatOdds odds2 =
      CombatSystem::calculateCombatOdds(state, gameData, 0, 1, 0, -1);
  CombatResult res2 = CombatSystem::resolveCombat(state, gameData, odds2, true);
  assert(res2.attackerWon);
  assert(res2.raidedColony);
  assert(res2.dialogName == "INDIANSURPRISE");
  assert(res2.soundName == "ColonyBurning");
  assert(!state.getColonies().empty());
  assert(state.getColonies()[0].population ==
         2); // Population reduced from 3 to 2
  assert(state.getColonies()[0].nation ==
         0); // Remains English! Not converted to Indian nation

  std::cout << "[PASS] testNativeColonyRaidsAndBurning\n";
}

void testNativeWeaponAndHorseCapture() {
  GameState state;
  setupNations(state);
  Colonize::GameData gameData = loadTestData();

  // 1. Indian Brave defeats Soldier -> Captures Muskets -> Becomes Armed Brave (@INDIANWIN1)
  Colonize::UnitData brave{};
  brave.type = static_cast<uint8_t>(Colonize::UnitType::Brave);
  brave.owner = 7; // Native (Iroquois: 7 - 4 = 3)
  brave.x = 10;
  brave.y = 10;
  state.addUnit(brave);

  Colonize::UnitData soldier{};
  soldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
  soldier.owner = 0; // English
  soldier.x = 11;
  soldier.y = 10;
  state.addUnit(soldier);

  CombatOdds odds1 = CombatSystem::calculateCombatOdds(state, gameData, 0, 1);
  CombatResult res1 = CombatSystem::resolveCombat(state, gameData, odds1, true); // force brave win
  assert(res1.attackerWon);
  assert(res1.dialogName == "INDIANWIN1");
  assert(state.getUnit(0)->type == static_cast<uint8_t>(Colonize::UnitType::ArmedBrave));
  assert(res1.stringTokens.size() >= 5);
  assert(res1.stringTokens[0] == "Iroquois");
  assert(res1.stringTokens[1] == "English");
  assert(res1.stringTokens[2] == "Soldiers");

  // 2. Indian Brave defeats Dragoon -> Captures Horses -> Becomes Mounted Brave (@INDIANWIN2)
  state.getUnits().clear();
  Colonize::UnitData brave2{};
  brave2.type = static_cast<uint8_t>(Colonize::UnitType::Brave);
  brave2.owner = 7;
  brave2.x = 10;
  brave2.y = 10;
  state.addUnit(brave2);

  Colonize::UnitData dragoon{};
  dragoon.type = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
  dragoon.owner = 0;
  dragoon.x = 11;
  dragoon.y = 10;
  state.addUnit(dragoon);

  CombatOdds odds2 = CombatSystem::calculateCombatOdds(state, gameData, 0, 1);
  CombatResult res2 = CombatSystem::resolveCombat(state, gameData, odds2, true); // force brave win
  assert(res2.attackerWon);
  assert(res2.dialogName == "INDIANWIN2");
  assert(state.getUnit(0)->type == static_cast<uint8_t>(Colonize::UnitType::MountedBrave));

  // 3. Indian Armed Brave defeats Dragoon -> Captures Horses -> Becomes Mounted Warrior (@INDIANWIN2)
  state.getUnits().clear();
  Colonize::UnitData armedBrave{};
  armedBrave.type = static_cast<uint8_t>(Colonize::UnitType::ArmedBrave);
  armedBrave.owner = 7;
  armedBrave.x = 10;
  armedBrave.y = 10;
  state.addUnit(armedBrave);

  Colonize::UnitData dragoon2{};
  dragoon2.type = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
  dragoon2.owner = 0;
  dragoon2.x = 11;
  dragoon2.y = 10;
  state.addUnit(dragoon2);

  CombatOdds odds3 = CombatSystem::calculateCombatOdds(state, gameData, 0, 1);
  CombatResult res3 = CombatSystem::resolveCombat(state, gameData, odds3, true);
  assert(res3.attackerWon);
  assert(res3.dialogName == "INDIANWIN2");
  assert(state.getUnit(0)->type == static_cast<uint8_t>(Colonize::UnitType::MountedWarrior));

  // 4. Colony raid plunders warehouse muskets & horses
  state.getColonies().clear();
  state.getUnits().clear();
  Colonize::ColonyData col{};
  col.x = 20;
  col.y = 20;
  col.nation = 0;
  col.population = 3;
  std::snprintf(col.name, sizeof(col.name), "%s", "New Haven");
  col.stock[static_cast<size_t>(Colonize::CargoType::Muskets)] = 50;
  col.stock[static_cast<size_t>(Colonize::CargoType::Horses)] = 50;
  state.getColonies().push_back(col);

  Colonize::UnitData raidingBrave{};
  raidingBrave.type = static_cast<uint8_t>(Colonize::UnitType::Brave);
  raidingBrave.owner = 7;
  raidingBrave.x = 19;
  raidingBrave.y = 20;
  state.addUnit(raidingBrave);

  Colonize::UnitData colonist{};
  colonist.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
  colonist.owner = 0;
  colonist.x = 20;
  colonist.y = 20;
  state.addUnit(colonist);

  CombatOdds oddsRaid = CombatSystem::calculateCombatOdds(state, gameData, 0, 1, 0, -1);
  CombatResult resRaid = CombatSystem::resolveCombat(state, gameData, oddsRaid, true);
  assert(resRaid.attackerWon);
  assert(resRaid.raidedColony);
  assert(state.getColonies()[0].stock[static_cast<size_t>(Colonize::CargoType::Muskets)] == 25);
  assert(state.getColonies()[0].stock[static_cast<size_t>(Colonize::CargoType::Horses)] == 25);
  // Brave equipped both and became Mounted Warrior!
  assert(state.getUnit(0)->type == static_cast<uint8_t>(Colonize::UnitType::MountedWarrior));

  std::cout << "[PASS] testNativeWeaponAndHorseCapture\n";
}

void testCombatSoundEffects() {
  GameState state;
  setupNations(state);
  Colonize::GameData gameData = loadTestData();

  // 1. Dragoon attack -> DragoonAttackGunfire
  Colonize::UnitData dragoon{};
  dragoon.type = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
  dragoon.owner = 0;
  dragoon.x = 10;
  dragoon.y = 10;
  state.addUnit(dragoon);

  Colonize::UnitData enemy{};
  enemy.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
  enemy.owner = 1;
  enemy.x = 11;
  enemy.y = 10;
  state.addUnit(enemy);

  CombatOdds odds1 = CombatSystem::calculateCombatOdds(state, gameData, 0, 1);
  CombatResult res1 = CombatSystem::resolveCombat(state, gameData, odds1, true);
  assert(res1.soundName == "DragoonAttackGunfire");

  // 2. Infantry Soldier attack -> MusketVolley
  state.getUnits().clear();
  Colonize::UnitData soldier{};
  soldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
  soldier.owner = 0;
  soldier.x = 10;
  soldier.y = 10;
  state.addUnit(soldier);

  Colonize::UnitData enemy2{};
  enemy2.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
  enemy2.owner = 1;
  enemy2.x = 11;
  enemy2.y = 10;
  state.addUnit(enemy2);

  CombatOdds odds2 = CombatSystem::calculateCombatOdds(state, gameData, 0, 1);
  CombatResult res2 = CombatSystem::resolveCombat(state, gameData, odds2, true);
  assert(res2.soundName == "MusketVolley");

  // 3. Artillery attack -> SmallCannonClose
  state.getUnits().clear();
  Colonize::UnitData art{};
  art.type = static_cast<uint8_t>(Colonize::UnitType::Artillery);
  art.owner = 0;
  art.x = 10;
  art.y = 10;
  state.addUnit(art);

  Colonize::UnitData enemy3{};
  enemy3.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
  enemy3.owner = 1;
  enemy3.x = 11;
  enemy3.y = 10;
  state.addUnit(enemy3);

  CombatOdds odds3 = CombatSystem::calculateCombatOdds(state, gameData, 0, 1);
  CombatResult res3 = CombatSystem::resolveCombat(state, gameData, odds3, true);
  assert(res3.soundName == "SmallCannonClose");

  std::cout << "[PASS] testCombatSoundEffects\n";
}

void testTurnSystemMercenaryOffer() {
  GameState state;
  setupNations(state);
  Colonize::GameData gameData = loadTestData();

  state.setGold(Colonize::Nation::English, 6000);
  state.getHeader().turn = 9; // will advance to turn 10 (10 % 20 == 10)
  TurnExecutionResult res = TurnSystem::advanceTurn(state, gameData);

  bool foundMercAlert = false;
  for (const auto &a : res.alerts) {
    if (a.kind == TurnAlertKind::MercenaryOffer) {
      foundMercAlert = true;
      assert(a.dialogName == "MERCENARIES");
      assert(a.placeholderNumber0 == 3500);
      assert(!a.placeholderString0.empty());
      assert(!a.placeholderString1.empty());
      assert(!a.placeholderString2.empty());
      break;
    }
  }
  assert(foundMercAlert);
  std::cout << "[PASS] testTurnSystemMercenaryOffer\n";
}

void testCombatTokensAndDrydockRouting() {
  GameState state;
  setupNations(state);
  Colonize::GameData gameData = loadTestData();

  // 1. Artillery in fortified colony vs Native raid receives +75% bonus (Manual p. 132)
  Colonize::ColonyData col{};
  col.x = 10;
  col.y = 10;
  col.nation = 0; // English
  col.population = 3;
  col.buildings.stockade = 1; // Stockade
  std::snprintf(col.name, sizeof(col.name), "%s", "Jamestown");
  state.getColonies().push_back(col);

  Colonize::UnitData brave{};
  brave.type = static_cast<uint8_t>(Colonize::UnitType::Brave);
  brave.owner = 7; // Iroquois
  brave.x = 9;
  brave.y = 10;
  state.addUnit(brave);

  Colonize::UnitData art{};
  art.type = static_cast<uint8_t>(Colonize::UnitType::Artillery);
  art.owner = 0;
  art.x = 10;
  art.y = 10;
  state.addUnit(art);

  CombatOdds oddsArt = CombatSystem::calculateCombatOdds(state, gameData, 0, 1, 0, -1);
  bool foundArtVsNatives = false;
  for (const auto& m : oddsArt.defenseModifiers) {
    if (m.label == "Artillery Vs. Raid" && m.percent == 75) {
      foundArtVsNatives = true;
    }
  }
  assert(foundArtVsNatives);

  // 2. Damaged ship returns to nearest friendly colony with drydock
  state.getColonies().clear();
  state.getUnits().clear();

  Colonize::ColonyData drydockCol{};
  drydockCol.x = 15;
  drydockCol.y = 15;
  drydockCol.nation = 3; // Dutch
  drydockCol.population = 4;
  drydockCol.buildings.docks = 2; // Drydock
  std::snprintf(drydockCol.name, sizeof(drydockCol.name), "%s", "New Amsterdam");
  state.getColonies().push_back(drydockCol);

  Colonize::UnitData englishWarship{};
  englishWarship.type = static_cast<uint8_t>(Colonize::UnitType::ManOWar);
  englishWarship.owner = 0;
  englishWarship.x = 16;
  englishWarship.y = 15;
  state.addUnit(englishWarship);

  Colonize::UnitData dutchFrigate{};
  dutchFrigate.type = static_cast<uint8_t>(Colonize::UnitType::Frigate);
  dutchFrigate.owner = 3;
  dutchFrigate.x = 17;
  dutchFrigate.y = 15;
  state.addUnit(dutchFrigate);

  CombatOdds oddsNaval = CombatSystem::calculateCombatOdds(state, gameData, 0, 1);
  CombatResult resNaval = CombatSystem::resolveCombat(state, gameData, oddsNaval, true); // English win
  assert(resNaval.attackerWon);
  assert(resNaval.dialogName == "SHIPDAMAGE");
  assert(resNaval.stringTokens.size() >= 3);
  assert(resNaval.stringTokens[2] == "New Amsterdam");
  // Frigate moved to New Amsterdam drydock
  assert(state.getUnit(1)->x == 15);
  assert(state.getUnit(1)->y == 15);

  // 3. Wagon train captured by European vs looted by Indian
  state.getUnits().clear();
  Colonize::UnitData frenchSoldier{};
  frenchSoldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
  frenchSoldier.owner = 1; // French
  frenchSoldier.x = 20;
  frenchSoldier.y = 20;
  state.addUnit(frenchSoldier);

  Colonize::UnitData engWagon{};
  engWagon.type = static_cast<uint8_t>(Colonize::UnitType::WagonTrain);
  engWagon.owner = 0; // English
  engWagon.x = 21;
  engWagon.y = 20;
  state.addUnit(engWagon);

  CombatOdds oddsWagonEuro = CombatSystem::calculateCombatOdds(state, gameData, 0, 1);
  CombatResult resWagonEuro = CombatSystem::resolveCombat(state, gameData, oddsWagonEuro, true);
  assert(resWagonEuro.attackerWon);
  assert(resWagonEuro.dialogName == "WAGONCAPTURE");
  assert(resWagonEuro.stringTokens.size() >= 2);
  assert(resWagonEuro.stringTokens[0] == "English");
  assert(resWagonEuro.stringTokens[1] == "French");
  assert(state.getUnit(1)->owner == 1); // Switched to French

  // Indian looting wagon
  state.getUnits().clear();
  Colonize::UnitData braveWagon{};
  braveWagon.type = static_cast<uint8_t>(Colonize::UnitType::Brave);
  braveWagon.owner = 7; // Iroquois
  braveWagon.x = 20;
  braveWagon.y = 20;
  state.addUnit(braveWagon);

  Colonize::UnitData engWagon2{};
  engWagon2.type = static_cast<uint8_t>(Colonize::UnitType::WagonTrain);
  engWagon2.owner = 0;
  engWagon2.x = 21;
  engWagon2.y = 20;
  state.addUnit(engWagon2);

  CombatOdds oddsWagonInd = CombatSystem::calculateCombatOdds(state, gameData, 0, 1);
  CombatResult resWagonInd = CombatSystem::resolveCombat(state, gameData, oddsWagonInd, true);
  assert(resWagonInd.attackerWon);
  assert(resWagonInd.dialogName == "LOOTWAGONS");
  assert(resWagonInd.stringTokens.size() >= 4);
  assert(resWagonInd.stringTokens[0] == "Iroquois");
  assert(state.getUnits().size() == 1); // Wagon removed

  // 4. Treasure capture
  state.getUnits().clear();
  Colonize::UnitData frenchSoldier2{};
  frenchSoldier2.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
  frenchSoldier2.owner = 1;
  frenchSoldier2.x = 20;
  frenchSoldier2.y = 20;
  state.addUnit(frenchSoldier2);

  Colonize::UnitData treasure{};
  treasure.type = static_cast<uint8_t>(Colonize::UnitType::Treasure);
  treasure.owner = 0;
  treasure.profession = 15; // 1500 gold
  treasure.x = 21;
  treasure.y = 20;
  state.addUnit(treasure);

  const uint32_t frenchGoldBefore = state.getGold(Colonize::Nation::French);
  CombatOdds oddsTreasure = CombatSystem::calculateCombatOdds(state, gameData, 0, 1);
  CombatResult resTreasure = CombatSystem::resolveCombat(state, gameData, oddsTreasure, true);
  assert(resTreasure.attackerWon);
  assert(resTreasure.dialogName == "LOOTCAPTURE");
  assert(resTreasure.plunderedGold == 1500);
  assert(resTreasure.numberTokens.size() >= 1 && resTreasure.numberTokens[0] == 1500);
  assert(resTreasure.stringTokens.size() >= 2 && resTreasure.stringTokens[0] == "English" && resTreasure.stringTokens[1] == "French");
  assert(state.getGold(Colonize::Nation::French) == frenchGoldBefore + 1500u);

  std::cout << "[PASS] testCombatTokensAndDrydockRouting\n";
}

void testMultiHoldSeizureAndFatigueThreshold() {
  GameState state;
  setupNations(state);
  Colonize::GameData gameData = loadTestData();

  // Paint ocean for naval combat and land for Dragoon fatigue check
  for (int y = 8; y <= 14; ++y) {
    for (int x = 8; x <= 14; ++x) {
      Colonize::MapTile sea{};
      sea.full = Colonize::TerrainFeature::Sea | 1;
      state.setTile(0, x, y, sea);
    }
  }
  Colonize::MapTile plains{};
  plains.full = 2;
  state.setTile(0, 20, 20, plains);
  state.setTile(0, 21, 20, plains);

  // 1. Frigate defeats loaded Merchantman with 2 holds (Sugar + Tobacco) -> both seized
  Colonize::UnitData frigate{};
  frigate.type = static_cast<uint8_t>(Colonize::UnitType::Frigate);
  frigate.owner = 0;
  frigate.x = 10;
  frigate.y = 10;
  state.addUnit(frigate);

  Colonize::UnitData merchant{};
  merchant.type = static_cast<uint8_t>(Colonize::UnitType::Merchantman);
  merchant.owner = 1;
  merchant.x = 11;
  merchant.y = 10;
  merchant.setCargoItem(0, static_cast<uint8_t>(Colonize::CargoType::Sugar));
  merchant.cargoHold[0] = 40;
  merchant.setCargoItem(1, static_cast<uint8_t>(Colonize::CargoType::Tobacco));
  merchant.cargoHold[1] = 60;
  merchant.holdsOccupied = 2;
  state.addUnit(merchant);

  CombatOdds navalOdds = CombatSystem::calculateCombatOdds(state, gameData, 0, 1);
  CombatResult navalRes = CombatSystem::resolveCombat(state, gameData, navalOdds, true);
  assert(navalRes.attackerWon);
  assert(state.getUnit(0)->holdsOccupied == 2);
  int seizedSugar = 0, seizedTobacco = 0;
  for (int h = 0; h < 2; ++h) {
    if (state.getUnit(0)->getCargoItem(h) == static_cast<uint8_t>(Colonize::CargoType::Sugar)) {
      seizedSugar += state.getUnit(0)->cargoHold[h];
    } else if (state.getUnit(0)->getCargoItem(h) == static_cast<uint8_t>(Colonize::CargoType::Tobacco)) {
      seizedTobacco += state.getUnit(0)->cargoHold[h];
    }
  }
  assert(seizedSugar == 40 && seizedTobacco == 60);

  // 2. Fatigue modifier: only when remaining sub-points < 3 (< 1 MP)
  state.getUnits().clear();
  Colonize::UnitData dragoon{};
  dragoon.type = static_cast<uint8_t>(Colonize::UnitType::Dragoon); // 4 MP = 12 sub-points
  dragoon.owner = 0;
  dragoon.x = 20;
  dragoon.y = 20;
  dragoon.moves = 3; // 9 sub-points left (>= 3): NO fatigue
  state.addUnit(dragoon);

  Colonize::UnitData def{};
  def.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
  def.owner = 1;
  def.x = 21;
  def.y = 20;
  state.addUnit(def);

  auto hasFatigueMod = [](const CombatOdds& odds) {
    for (const auto& m : odds.attackModifiers) {
      if (m.label.find("Fatigue") != std::string::npos ||
          m.label.find("Movement") != std::string::npos) {
        return m.percent < 0;
      }
    }
    return false;
  };
  CombatOdds oddsRested = CombatSystem::calculateCombatOdds(state, gameData, 0, 1);
  assert(!hasFatigueMod(oddsRested));

  state.getUnits()[0].moves = 10; // 2 sub-points left (< 3): fatigued
  CombatOdds oddsTired = CombatSystem::calculateCombatOdds(state, gameData, 0, 1);
  assert(hasFatigueMod(oddsTired));
  assert(oddsTired.effectiveAttack < oddsRested.effectiveAttack);

  std::cout << "[PASS] testMultiHoldSeizureAndFatigueThreshold\n";
}

void testCombatIntentMixedNavalUnarmedAndRevolution() {
  Colonize::GameData gd;
  assert(gd.load(ViceroyTest::getAssetsDirString()));

  GameState state;
  state.setPlayerControl(0, Colonize::PlayerControl::Human);
  state.setPlayerControl(1, Colonize::PlayerControl::AI);

  // Peaceful French colony at (15, 15)
  Colonize::ColonyData col{};
  col.nation = 1;
  col.x = 15;
  col.y = 15;
  col.population = 2;
  state.addColony(col);

  // Peaceful Arawak village at (20, 20)
  Colonize::TribeData v{};
  v.nation = 4 + 2;
  v.x = 20;
  v.y = 20;
  v.population = 3;
  state.getTribes().push_back(v);

  auto addU = [&](uint8_t owner, Colonize::UnitType t, int x, int y,
                  uint8_t royal = 0) {
    Colonize::UnitData u{};
    u.owner = owner;
    u.type = static_cast<uint8_t>(t);
    u.x = static_cast<uint8_t>(x);
    u.y = static_cast<uint8_t>(y);
    u.royalFlags = royal;
    return state.addUnit(u);
  };

  int colonistIdx = addU(0, Colonize::UnitType::Colonist, 14, 15);
  int wagonIdx = addU(0, Colonize::UnitType::WagonTrain, 14, 15);
  int caravelIdx = addU(0, Colonize::UnitType::Caravel, 19, 20);
  int toryMowIdx = addU(0, Colonize::UnitType::ManOWar, 25, 25, 0xF);
  int rebelArmyIdx = addU(0, Colonize::UnitType::ContinentalArmy, 24, 25, 0);
  int rebelCaravelIdx = addU(0, Colonize::UnitType::Caravel, 24, 25, 0);

  // Unarmed Colonist onto peaceful foreign colony -> CannotAttack; WagonTrain -> PeaceTreatyPrompt
  assert(CombatSystem::checkCombatIntent(state, gd, colonistIdx, 15, 15).status ==
         CombatIntentStatus::CannotAttack);
  assert(CombatSystem::checkCombatIntent(state, gd, wagonIdx, 15, 15).status ==
         CombatIntentStatus::PeaceTreatyPrompt);

  // At-war Caravel onto village/colony -> CannotAttack
  CombatSystem::setWar(state, 0, 1, true);
  CombatSystem::setWar(state, 0, 4 + 2, true);
  assert(CombatSystem::checkCombatIntent(state, gd, caravelIdx, 20, 20).status ==
         CombatIntentStatus::CannotAttack);
  assert(CombatSystem::checkCombatIntent(state, gd, caravelIdx, 15, 15).status ==
         CombatIntentStatus::CannotAttack);

  // Revolution: land unit skips Tory warship, unarmed ship gets InvalidPrivateer
  state.setRevolution(true);
  assert(CombatSystem::checkCombatIntent(state, gd, rebelArmyIdx, 25, 25).status ==
         CombatIntentStatus::None);
  assert(CombatSystem::checkCombatIntent(state, gd, rebelCaravelIdx, 25, 25).status ==
         CombatIntentStatus::InvalidPrivateer);
  (void)toryMowIdx;

  // Pass-2 #15: Missionary targeting an at-war village is allowed (IndianAttackPrompt)
  int missionaryIdx = addU(0, Colonize::UnitType::Missionary, 19, 20);
  assert(CombatSystem::checkCombatIntent(state, gd, missionaryIdx, 20, 20).status ==
         CombatIntentStatus::IndianAttackPrompt);

  // Pass-2 #4 & #5: REF unit enters REF-occupied colony without combat and does not treat
  // peaceful third-party Europeans or natives as automatically hostile
  state.getHeader().kingRefNation = 2;
  Colonize::ColonyData refCol{};
  std::snprintf(refCol.name, sizeof(refCol.name), "ToryPort");
  refCol.nation = 2;
  refCol.x = 30;
  refCol.y = 30;
  refCol.population = 2;
  state.addColony(refCol);

  int toryRegIdx = addU(0, Colonize::UnitType::ToryRegular, 30, 29, 0xF);
  int portSolIdx = addU(3, Colonize::UnitType::Soldier, 31, 29, 0);
  int incaBraveIdx = addU(4, Colonize::UnitType::Brave, 29, 29, 0);
  (void)portSolIdx;
  (void)incaBraveIdx;

  assert(MovementSystem::canTraverse(state, gd, *state.getUnit(toryRegIdx), 30, 30));
  assert(CombatSystem::checkCombatIntent(state, gd, toryRegIdx, 30, 30).status ==
         CombatIntentStatus::None);
  assert(CombatSystem::checkCombatIntent(state, gd, toryRegIdx, 31, 29).status ==
         CombatIntentStatus::PeaceTreatyPrompt);
  assert(CombatSystem::checkCombatIntent(state, gd, toryRegIdx, 29, 29).status ==
         CombatIntentStatus::IndianAttackPrompt);

  // Pass-3 #3: Peaceful Portuguese Soldier approaching REF-occupied colony gets PeaceTreatyPrompt
  assert(CombatSystem::checkCombatIntent(state, gd, portSolIdx, 30, 30).status ==
         CombatIntentStatus::PeaceTreatyPrompt);

  // Pass-3 #15a: Unarmed Caravel targeting enemy Privateer gets InvalidPrivateer (not AttackHostileUnit)
  int frPrivIdx = addU(1, Colonize::UnitType::Privateer, 35, 35, 0);
  int engCaravelSea = addU(0, Colonize::UnitType::Caravel, 34, 35, 0);
  assert(CombatSystem::checkCombatIntent(state, gd, engCaravelSea, 35, 35).status ==
         CombatIntentStatus::InvalidPrivateer);
  (void)frPrivIdx;

  // Pass-3 #4 & #15b: Land attacker skips embarked passenger on sea tile; Rebel land cannot board REF ship
  int refMowIdx = addU(0, Colonize::UnitType::ManOWar, 36, 36, 0xF);
  int embarkedToryIdx = addU(0, Colonize::UnitType::ToryRegular, 36, 36, 0xF);
  state.getUnit(embarkedToryIdx)->order = UnitActionSystem::kOrderSentry;
  assert(MovementSystem::boardUnitOntoShip(state, gd, embarkedToryIdx, refMowIdx));
  int rebArmyShore = addU(0, Colonize::UnitType::ContinentalArmy, 36, 35, 0);
  assert(CombatSystem::checkCombatIntent(state, gd, rebArmyShore, 36, 36).status ==
         CombatIntentStatus::None);
  assert(!MovementSystem::canBoardTransport(state, gd, *state.getUnit(rebArmyShore), 36, 36));

  // Pass-3: findStrongestDefender ignores docked ships when land unit attacks coastal colony
  {
    Colonize::ColonyData coastCol{};
    std::snprintf(coastCol.name, sizeof(coastCol.name), "Plymouth");
    coastCol.nation = 3;
    coastCol.x = 40;
    coastCol.y = 40;
    coastCol.population = 1;
    state.addColony(coastCol);
    int dockedFrig = addU(3, Colonize::UnitType::Frigate, 40, 40, 0);
    int engAtt = addU(0, Colonize::UnitType::Soldier, 40, 41, 0);
    assert(CombatSystem::findStrongestDefender(state, gd, 40, 40, engAtt) != dockedFrig);
  }

  // Pass-3 #16: REF colony capture with kingRefNation == -1 assigns valid kingRefNation
  {
    state.getHeader().kingRefNation = -1;
    state.setPlayerControl(1, Colonize::PlayerControl::Withdrawn);
    Colonize::ColonyData rebCol{};
    std::snprintf(rebCol.name, sizeof(rebCol.name), "Lexington");
    rebCol.nation = 0;
    rebCol.x = 45;
    rebCol.y = 45;
    rebCol.population = 2;
    state.addColony(rebCol);
    int toryCapIdx = addU(0, Colonize::UnitType::ToryRegular, 45, 44, 0xF);
    CombatOdds capOdds = CombatSystem::calculateCombatOdds(state, gd, toryCapIdx, -1,
                                                           state.getColonyIndexAt(45, 45), -1);
    CombatResult capRes = CombatSystem::resolveCombat(state, gd, capOdds, true);
    assert(capRes.capturedColony);
    assert(state.getHeader().kingRefNation >= 0);
    assert(UnitActionSystem::isRefOccupiedColony(state, *state.getColonyAt(45, 45)));
  }

  std::cout << "[PASS] testCombatIntentMixedNavalUnarmedAndRevolution\n";
}

void testNavalLossRemovesEmbarkedPassengers() {
  Colonize::GameData gd = loadTestData();
  auto paintOcean = [](GameState& st) {
    Colonize::MapTile ocean{};
    ocean.full = 0x19;
    for (int y = 0; y < st.getMapHeight(); ++y) {
      for (int x = 0; x < st.getMapWidth(); ++x) {
        st.setTile(0, x, y, ocean);
      }
    }
  };

  GameState state;
  setupNations(state);
  state.setGameData(&gd);
  paintOcean(state);

  // 1. Damaged Caravel carrying an embarked Soldier: passenger is lost instead of stranded on water
  {
    Colonize::UnitData frigate{};
    frigate.type = static_cast<uint8_t>(Colonize::UnitType::Frigate);
    frigate.owner = 0;
    frigate.x = 20;
    frigate.y = 20;
    const int frigateIdx = state.addUnit(frigate);

    Colonize::UnitData caravel{};
    caravel.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    caravel.owner = 1;
    caravel.x = 21;
    caravel.y = 20;
    const int caravelIdx = state.addUnit(caravel);

    Colonize::UnitData soldier{};
    soldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    soldier.owner = 1;
    soldier.x = 21;
    soldier.y = 20;
    const int soldierIdx = state.addUnit(soldier);
    assert(MovementSystem::boardUnitOntoShip(state, gd, soldierIdx, caravelIdx));

    CombatOdds odds = CombatSystem::calculateCombatOdds(state, gd, frigateIdx, caravelIdx);
    CombatResult res = CombatSystem::resolveCombat(state, gd, odds, true);
    assert(res.defenderLoss == CombatLossType::DamagedShip);

    // No land unit should remain stranded on ocean at (21, 20)
    for (const auto& u : state.getUnits()) {
      assert(u.type != static_cast<uint8_t>(Colonize::UnitType::Soldier));
    }
  }

  // 2. Sunk Privateer carrying an embarked Colonist: passenger is lost along with the ship
  {
    GameState state2;
    setupNations(state2);
    state2.setGameData(&gd);
    paintOcean(state2);

    Colonize::UnitData frigate{};
    frigate.type = static_cast<uint8_t>(Colonize::UnitType::Frigate);
    frigate.owner = 0;
    frigate.x = 20;
    frigate.y = 20;
    const int frigateIdx = state2.addUnit(frigate);

    Colonize::UnitData priv{};
    priv.type = static_cast<uint8_t>(Colonize::UnitType::Privateer);
    priv.owner = 1;
    priv.x = 21;
    priv.y = 20;
    const int privIdx = state2.addUnit(priv);

    Colonize::UnitData col{};
    col.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    col.owner = 1;
    col.x = 21;
    col.y = 20;
    const int colIdx = state2.addUnit(col);
    assert(MovementSystem::boardUnitOntoShip(state2, gd, colIdx, privIdx));

    CombatOdds odds = CombatSystem::calculateCombatOdds(state2, gd, frigateIdx, privIdx);
    CombatResult res = CombatSystem::resolveCombat(state2, gd, odds, true);
    assert(res.defenderLoss == CombatLossType::SunkPrivateer);
    assert(state2.getUnits().size() == 1); // Only the victorious Frigate remains
    assert(state2.getUnits()[0].type == static_cast<uint8_t>(Colonize::UnitType::Frigate));
  }

  // 3. Passenger at index < attackerIdx removed on ship damage -> removedAtOrBeforeAttacker == 1
  {
    GameState state3;
    setupNations(state3);
    state3.setGameData(&gd);
    paintOcean(state3);

    Colonize::UnitData passenger{};
    passenger.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    passenger.owner = 1;
    passenger.x = 21;
    passenger.y = 20;
    const int pIdx = state3.addUnit(passenger); // index 0 (< attacker)

    Colonize::UnitData caravel{};
    caravel.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    caravel.owner = 1;
    caravel.x = 21;
    caravel.y = 20;
    const int caravelIdx = state3.addUnit(caravel); // index 1
    assert(MovementSystem::boardUnitOntoShip(state3, gd, pIdx, caravelIdx));

    Colonize::UnitData frigate{};
    frigate.type = static_cast<uint8_t>(Colonize::UnitType::Frigate);
    frigate.owner = 0;
    frigate.x = 20;
    frigate.y = 20;
    const int frigateIdx = state3.addUnit(frigate); // index 2 (> passenger)

    CombatOdds odds = CombatSystem::calculateCombatOdds(state3, gd, frigateIdx, caravelIdx);
    CombatResult res = CombatSystem::resolveCombat(state3, gd, odds, true);
    assert(res.defenderLoss == CombatLossType::DamagedShip);
    assert(res.removedAtOrBeforeAttacker == 1);
  }

  // 4. @DEMOTE, @ARTILLERY, @ARTILLERY2, and @VETERAN populate stringTokens cleanly
  {
    GameState state4;
    setupNations(state4);
    state4.setGameData(&gd);

    // Dragoon demotion -> @DEMOTE with 3 stringTokens
    Colonize::UnitData atk{};
    atk.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    atk.owner = 0;
    atk.x = 10;
    atk.y = 10;
    state4.addUnit(atk);

    Colonize::UnitData def{};
    def.type = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
    def.owner = 1;
    def.x = 11;
    def.y = 10;
    state4.addUnit(def);

    CombatOdds odds = CombatSystem::calculateCombatOdds(state4, gd, 0, 1);
    CombatResult res = CombatSystem::resolveCombat(state4, gd, odds, true);
    assert(res.dialogName == "DEMOTE");
    assert(res.stringTokens.size() == 3);
    assert(!res.stringTokens[0].empty());
    assert(!res.stringTokens[1].empty());
    assert(!res.stringTokens[2].empty());

    // Artillery damage -> @ARTILLERY, second hit -> @ARTILLERY2
    state4.getUnits().clear();
    state4.addUnit(atk);
    Colonize::UnitData art{};
    art.type = static_cast<uint8_t>(Colonize::UnitType::Artillery);
    art.owner = 1;
    art.x = 11;
    art.y = 10;
    state4.addUnit(art);

    CombatOdds oddsA1 = CombatSystem::calculateCombatOdds(state4, gd, 0, 1);
    CombatResult resA1 = CombatSystem::resolveCombat(state4, gd, oddsA1, true);
    assert(resA1.dialogName == "ARTILLERY");
    assert(resA1.stringTokens.size() == 2);

    CombatOdds oddsA2 = CombatSystem::calculateCombatOdds(state4, gd, 0, 1);
    CombatResult resA2 = CombatSystem::resolveCombat(state4, gd, oddsA2, true);
    assert(resA2.dialogName == "ARTILLERY2");
    assert(resA2.stringTokens.size() == 2);

    // Veteran promotion -> @VETERAN with 1 stringToken
    state4.getUnits().clear();
    state4.setFoundingFatherOwner(Colonize::FoundingFatherId::GeorgeWashington, 0);
    state4.addUnit(atk);
    state4.addUnit(def);
    CombatOdds oddsV = CombatSystem::calculateCombatOdds(state4, gd, 0, 1);
    CombatResult resV = CombatSystem::resolveCombat(state4, gd, oddsV, true);
    assert(resV.dialogName == "VETERAN");
    assert(resV.stringTokens.size() == 1);
    assert(!resV.stringTokens[0].empty());
  }

  std::cout << "[PASS] testNavalLossRemovesEmbarkedPassengers\n";
}

int main() {
  std::cout << "Running Viceroy Epic 6 Combat System Tests...\n";
  testCombatBaseStrengthAndModifiers();
  testUnitLossCascadeHierarchy();
  testGeorgeWashingtonPromotion();
  testPaulRevereMinutemanResponse();
  testColonyCaptureAndPlunder();
  testIndianVillageConquestAndCortes();
  testCoastalFortBombardment();
  testPrivateerCommerceRaiding();
  testMercenaryOffers();
  testCombatAnalysisLayoutAndMultipleBonuses();
  testNativeColonyRaidsAndBurning();
  testNativeWeaponAndHorseCapture();
  testCombatSoundEffects();
  testTurnSystemMercenaryOffer();
  testCombatTokensAndDrydockRouting();
  testMultiHoldSeizureAndFatigueThreshold();
  testCombatIntentMixedNavalUnarmedAndRevolution();
  testNavalLossRemovesEmbarkedPassengers();
  std::cout << "All Epic 6 Combat System Tests PASSED successfully!\n";
  return 0;
}
