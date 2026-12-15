#include "game/GameState.h"
#include "game/CombatSystem.h"
#include "game/MovementSystem.h"
#include "game/CongressSystem.h"
#include "game/TurnSystem.h"
#include "screens/DeclarationSignatureScreen.h"
#include "colonize/GameData.h"
#include <iostream>
#include <cassert>
#include <fstream>

using namespace Viceroy;

void testSignatureLetterMapping() {
    std::cout << "Testing signature letter asset path mapping...\n";
    assert(DeclarationSignatureScreen::getLetterAssetPath('A') == "DEC-UPPA.SS");
    assert(DeclarationSignatureScreen::getLetterAssetPath('Z') == "DEC-UPPZ.SS");
    assert(DeclarationSignatureScreen::getLetterAssetPath('a') == "DEC-LOWA.SS");
    assert(DeclarationSignatureScreen::getLetterAssetPath('z') == "DEC-LOWZ.SS");
    assert(DeclarationSignatureScreen::getLetterAssetPath(' ') == "");
    assert(DeclarationSignatureScreen::getLetterAssetPath('.') == "");
    std::cout << "Signature letter mapping passed.\n";
}

void testRevolutionStateAndSerialization() {
    std::cout << "Testing revolution state & serialization...\n";
    auto state = GameState::createNewGame(Colonize::Difficulty::Conquistador, Colonize::Nation::English, "Washington");
    assert(!state->isRevolution());
    assert(!state->isIndependenceSigned());

    state->setRevolution(true);
    assert(state->isRevolution());
    assert(!state->isIndependenceSigned());

    state->setIndependenceSigned(true);
    state->setInterventionConsidered(true);
    state->setForeignInterventionOccurred(true);
    state->setRevolutionVictory(true);
    state->setRevolutionDefeat(true);
    state->addPostInterventionBells(45);
    state->setInterventionBellsThreshold(80);
    state->setLastKingBuyBells(200);
    assert(state->isRevolution());
    assert(state->isIndependenceSigned());
    assert(state->isInterventionConsidered());
    assert(state->isForeignInterventionOccurred());
    assert(state->isRevolutionVictory());
    assert(state->isRevolutionDefeat());

    // Serialize to SaveGame, write to disk .SAV, and reload
    auto save = state->toSaveGame();
    assert(save.getHeader().gameOptions.revolutionActive == 1);
    assert(save.getHeader().gameOptions.interventionConsidered == 1);
    assert(save.getHeader().gameOptions.foreignIntervention == 1);
    assert(save.getHeader().gameOptions.revolutionVictory == 1);
    assert(save.getHeader().gameOptions.revolutionDefeat == 1);
    assert(save.getNations()[0].libertyBellsTotal == 45);

    const std::string tmpPath = "/tmp/test_revolution_state_roundtrip.sav";
    assert(save.save(tmpPath));
    Colonize::SaveGame diskSave;
    assert(diskSave.load(tmpPath));
    std::remove(tmpPath.c_str());

    auto reloaded = GameState::loadFromSaveGame(diskSave);
    assert(reloaded->isRevolution());
    assert(reloaded->isIndependenceSigned());
    assert(reloaded->isInterventionConsidered());
    assert(reloaded->isForeignInterventionOccurred());
    assert(reloaded->isRevolutionVictory());
    assert(reloaded->isRevolutionDefeat());
    assert(reloaded->getPostInterventionBells() == 45);

    reloaded->setRevolution(false);
    assert(!reloaded->isRevolution());
    std::cout << "Revolution state & serialization passed.\n";
}

void testRebelSentimentCalculation() {
    std::cout << "Testing rebel sentiment calculation...\n";
    auto state = GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Washington");
    
    // No colonies = 0%
    assert(state->calculateRebelSentiment(Colonize::Nation::English) == 0);

    // Add colony 1: 50% SoL (pop 4)
    Colonize::ColonyData col1{};
    col1.nation = 0; // English
    col1.population = 4;
    col1.rebelDividend = 50;
    col1.rebelDivisor = 100;
    state->addColony(col1);

    // Add colony 2: 100% SoL (pop 4)
    Colonize::ColonyData col2{};
    col2.nation = 0; // English
    col2.population = 4;
    col2.rebelDividend = 100;
    col2.rebelDivisor = 100;
    state->addColony(col2);

    // Overall: (2 rebels in col1 + 4 rebels in col2) / 8 pop = 6/8 = 75%
    int sol = state->calculateRebelSentiment(Colonize::Nation::English);
    assert(sol == 75);

    // Bolivar founding father adds +20%
    state->setFoundingFatherOwner(Colonize::FoundingFatherId::SimonBolivar, 0);
    int solBolivar = state->calculateRebelSentiment(Colonize::Nation::English);
    // col1 becomes 50+20=70% (2.8 -> 3 rebels), col2 remains capped at 100% (4 rebels) -> 7/8 = 87%
    assert(solBolivar >= 85);
    std::cout << "Rebel sentiment calculation passed.\n";
}

void testCombatPromotionDuringRevolution() {
    std::cout << "Testing combat promotion during revolution...\n";
    auto state = GameState::createNewGame(Colonize::Difficulty::Conquistador, Colonize::Nation::English, "Washington");
    
    std::filesystem::path assets = "assets";
    if (!std::filesystem::exists(assets)) {
        assets = "../assets";
    }
    Colonize::GameData gameData;
    bool ok = gameData.load(assets.string());
    assert(ok && "Failed to load game data");

    // Add human Veteran Soldier
    Colonize::UnitData vetSoldier{};
    vetSoldier.owner = 0;
    vetSoldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    vetSoldier.profession = static_cast<uint8_t>(Colonize::Profession::VeteranSoldier);
    vetSoldier.x = 10;
    vetSoldier.y = 10;
    int attIdx = state->addUnit(vetSoldier);

    // Add enemy Tory Regular
    Colonize::UnitData tory{};
    tory.owner = 1;
    tory.type = static_cast<uint8_t>(Colonize::UnitType::ToryRegular);
    tory.x = 10;
    tory.y = 11;
    int defIdx = state->addUnit(tory);

    // Before revolution: winning does NOT promote veteran to Continental Army
    state->setRevolution(false);
    CombatOdds oddsPre = CombatSystem::calculateCombatOdds(*state, gameData, attIdx, defIdx);
    auto resPre = CombatSystem::resolveCombat(*state, gameData, oddsPre, true);
    if (resPre.attackerWon) {
        assert(state->getUnit(attIdx)->type == static_cast<uint8_t>(Colonize::UnitType::Soldier));
    }

    // During revolution: winning promotes Veteran Soldier to Continental Army!
    state->setRevolution(true);
    CombatOdds oddsPost = CombatSystem::calculateCombatOdds(*state, gameData, attIdx, defIdx);
    auto resPost = CombatSystem::resolveCombat(*state, gameData, oddsPost, true);
    assert(resPost.attackerWon);
    assert(state->getUnit(attIdx)->type == static_cast<uint8_t>(Colonize::UnitType::ContinentalArmy));
    assert(resPost.dialogName == "CONTINENTAL");

    // Add human Veteran Dragoon
    Colonize::UnitData vetDragoon{};
    vetDragoon.owner = 0;
    vetDragoon.type = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
    vetDragoon.profession = static_cast<uint8_t>(Colonize::Profession::VeteranDragoon);
    vetDragoon.x = 12;
    vetDragoon.y = 10;
    int dragIdx = state->addUnit(vetDragoon);

    int def2Idx = state->addUnit(tory);
    CombatOdds oddsDrag = CombatSystem::calculateCombatOdds(*state, gameData, dragIdx, def2Idx);
    auto resDrag = CombatSystem::resolveCombat(*state, gameData, oddsDrag, true);
    assert(resDrag.attackerWon);
    assert(state->getUnit(dragIdx)->type == static_cast<uint8_t>(Colonize::UnitType::ContinentalCavalry));
    assert(resDrag.dialogName == "CONTINENTAL");

    std::cout << "Combat promotion during revolution passed.\n";
}

void testRefScalingAndInitialization() {
    std::cout << "Testing REF initialization and dynamic scaling...\n";
    auto state = GameState::createNewGame(Colonize::Difficulty::Conquistador, Colonize::Nation::English, "Washington");
    assert(state->getExpeditionaryForce(0) == 31); // Conquistador Regulars
    assert(state->getExpeditionaryForce(1) == 15); // Conquistador Cavalry
    assert(state->getExpeditionaryForce(2) == 8);  // Conquistador Man-O-War
    assert(state->getExpeditionaryForce(3) == 14); // Conquistador Artillery

    std::filesystem::path assets = "assets";
    if (!std::filesystem::exists(assets)) {
        assets = "../assets";
    }
    Colonize::GameData gameData;
    bool ok = gameData.load(assets.string());
    assert(ok && "Failed to load game data");

    // Add 100 bells produced -> advance turn triggers KingBuyForce
    state->setLibertyBellsTotal(Colonize::Nation::English, 105);
    state->setLastKingBuyBells(0);
    auto res = TurnSystem::advanceTurn(*state, gameData);
    bool hasKingBuy = false;
    for (const auto& alert : res.alerts) {
        if (alert.kind == TurnAlertKind::KingBuyForce) {
            hasKingBuy = true;
            assert(!alert.placeholderString0.empty());
        }
    }
    assert(hasKingBuy);
    assert(state->getLastKingBuyBells() == 105);
    assert(state->getExpeditionaryForce(0) == 32); // Increased by 1

    std::cout << "REF scaling and initialization passed.\n";
}

void testRevolutionaryCombatModifiers() {
    std::cout << "Testing revolutionary combat modifiers (Popular Support & Bombardment)...\n";
    auto state = GameState::createNewGame(Colonize::Difficulty::Conquistador, Colonize::Nation::English, "Washington");

    std::filesystem::path assets = "assets";
    if (!std::filesystem::exists(assets)) {
        assets = "../assets";
    }
    Colonize::GameData gameData;
    bool ok = gameData.load(assets.string());
    assert(ok && "Failed to load game data");

    // Add colony with 80% SoL
    Colonize::ColonyData col{};
    col.nation = 0; // English
    col.x = 10;
    col.y = 10;
    col.population = 10;
    col.rebelDividend = 80;
    col.rebelDivisor = 100;
    col.buildings.stockade = 1;
    int colIdx = state->addColony(col);

    // Human Rebel soldier defending inside colony
    Colonize::UnitData rebelSoldier{};
    rebelSoldier.owner = 0;
    rebelSoldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    rebelSoldier.x = 10;
    rebelSoldier.y = 10;
    int defIdx = state->addUnit(rebelSoldier);

    // Enemy Tory Regular attacking colony
    Colonize::UnitData toryAttacker{};
    toryAttacker.owner = 1;
    toryAttacker.type = static_cast<uint8_t>(Colonize::UnitType::ToryRegular);
    toryAttacker.x = 10;
    toryAttacker.y = 11;
    int attIdx = state->addUnit(toryAttacker);

    // During revolution:
    state->setRevolution(true);
    CombatOdds odds = CombatSystem::calculateCombatOdds(*state, gameData, attIdx, defIdx, colIdx);

    bool hasPopularSupport = false;
    bool hasTorySupport = false;
    bool hasRefBombardment = false;

    for (const auto& mod : odds.defenseModifiers) {
        if (mod.label == "Popular Support") {
            hasPopularSupport = true;
            assert(mod.percent == 80);
        }
    }
    for (const auto& mod : odds.attackModifiers) {
        if (mod.label == "Tory Support") {
            hasTorySupport = true;
            assert(mod.percent == 20); // 100 - 80
        }
        if (mod.label == "REF Bombardment") {
            hasRefBombardment = true;
            assert(mod.percent == 50);
        }
    }

    assert(hasPopularSupport);
    assert(hasTorySupport);
    assert(hasRefBombardment);

    std::cout << "Revolutionary combat modifiers passed.\n";
}

void testCustomHouseExportDuringRevolution() {
    std::cout << "Testing Custom House automated export and smuggling during revolution...\n";
    auto state = GameState::createNewGame(Colonize::Difficulty::Conquistador, Colonize::Nation::English, "Washington");

    std::filesystem::path assets = "assets";
    if (!std::filesystem::exists(assets)) {
        assets = "../assets";
    }
    Colonize::GameData gameData;
    bool ok = gameData.load(assets.string());
    assert(ok && "Failed to load game data");

    // Add colony with Custom House
    Colonize::ColonyData col{};
    col.nation = 0;
    col.x = 10;
    col.y = 10;
    col.population = 4;
    col.buildings.customHouse = 1;
    // Check Cargo 1 (Sugar) for export
    col.customHouse.sugar = 1;
    col.stock[1] = 120;
    state->addColony(col);

    state->setGold(Colonize::Nation::English, 100);
    state->setEuroPrice(Colonize::Nation::English, Colonize::CargoType::Sugar, 5);

    // Before revolution: tax applies, exports stock - 50 (= 70) at bid (5 - 1 = 4)
    state->setRevolution(false);
    state->setTaxRate(Colonize::Nation::English, 10);
    auto resPre = TurnSystem::advanceTurn(*state, gameData);
    assert(state->getColonies()[0].stock[1] == 50);
    // Gross: 70 * 4 = 280. Net after 10% tax (28) = 252. Gold: 100 + 252 = 352
    assert(state->getGold(Colonize::Nation::English) == 352);

    // During revolution: 0% King tax AND Custom House bypasses parliamentary boycotts
    state->getColonies()[0].stock[1] = 120;
    state->setCargoBoycotted(Colonize::Nation::English, Colonize::CargoType::Sugar, true);
    state->setRevolution(true);
    auto resPost = TurnSystem::advanceTurn(*state, gameData);
    assert(state->getColonies()[0].stock[1] == 50);
    // Gross: 70 * 4 = 280. 0% tax -> net = 280. Gold: 352 + 280 = 632
    assert(state->getGold(Colonize::Nation::English) == 632);

    std::cout << "Custom House export during revolution passed.\n";
}

void testForeignInterventionAndVictoryScoring() {
    std::cout << "Testing French Foreign Intervention, Victory and Scoring...\n";
    auto state = GameState::createNewGame(Colonize::Difficulty::Conquistador, Colonize::Nation::English, "Washington");

    std::filesystem::path assets = "assets";
    if (!std::filesystem::exists(assets)) {
        assets = "../assets";
    }
    Colonize::GameData gameData;
    bool ok = gameData.load(assets.string());
    assert(ok && "Failed to load game data");

    state->setRevolution(true);
    state->setIndependenceSigned(true);
    state->setInterventionBellsThreshold(100);

    // Verify Revolution bell trackers no longer alias header.europeMarketVolume[12..15]
    for (int i = 12; i < 16; ++i) {
        assert(state->getHeader().europeMarketVolume[i] == 0);
    }

    // Accumulated 105 bells
    state->addPostDeclarationBells(105);
    for (int i = 12; i < 16; ++i) {
        assert(state->getHeader().europeMarketVolume[i] == 0);
    }

    // Add coastal port colony
    Colonize::ColonyData col{};
    col.nation = 0;
    col.x = 10;
    col.y = 10;
    col.population = 6;
    col.rebelDividend = 100;
    col.rebelDivisor = 100;
    col.buildings.docks = 1;
    state->addColony(col);

    auto res = TurnSystem::advanceTurn(*state, gameData);
    assert(state->isForeignInterventionOccurred());
    for (int i = 12; i < 16; ++i) {
        assert(state->getHeader().europeMarketVolume[i] == 0);
    }
    assert(state->getPostDeclarationBells() >= 105);
    assert(state->getInterventionBellsThreshold() == 100);

    // Verify donated fleet: 2 Men-O'-War + 2 Continental Army + 2 Continental Cavalry
    int mowCount = 0;
    int contArmyCount = 0;
    int contCavCount = 0;
    for (const auto& u : state->getUnits()) {
        if (u.type == static_cast<uint8_t>(Colonize::UnitType::ManOWar) && u.owner == 0) mowCount++;
        if (u.type == static_cast<uint8_t>(Colonize::UnitType::ContinentalArmy) && u.owner == 0) contArmyCount++;
        if (u.type == static_cast<uint8_t>(Colonize::UnitType::ContinentalCavalry) && u.owner == 0) contCavCount++;
    }
    assert(mowCount >= 2);
    assert(contArmyCount >= 2);
    assert(contCavCount >= 2);

    // Eliminate all REF forces (both pool and landed on map)
    for (int t = 0; t < 4; ++t) {
        state->setExpeditionaryForce(t, 0);
    }
    for (size_t u = 0; u < state->getUnits().size(); ++u) {
        auto& unit = state->getUnits()[u];
        if (unit.type == static_cast<uint8_t>(Colonize::UnitType::ToryRegular) ||
            unit.type == static_cast<uint8_t>(Colonize::UnitType::ToryCavalry) ||
            ((unit.type == static_cast<uint8_t>(Colonize::UnitType::Artillery) ||
              unit.type == static_cast<uint8_t>(Colonize::UnitType::ManOWar)) && unit.royalFlags != 0)) {
            state->removeUnit(u);
            u--;
        }
    }
    auto resVic = TurnSystem::advanceTurn(*state, gameData);
    assert(state->isRevolutionVictory());

    // Test scoring
    state->setGold(Colonize::Nation::English, 5000);
    int finalScore = state->calculateFinalScore(Colonize::Nation::English, gameData);
    assert(finalScore > 0);
    int rank = state->calculateEpitaphRank(finalScore);
    assert(rank >= 0 && rank <= 23);

    std::cout << "Foreign intervention and victory scoring passed.\n";
}

void testRefAmphibiousLandingAndToryUprising() {
    std::cout << "Testing REF amphibious invasion landing waves and Tory uprisings...\n";
    auto state = GameState::createNewGame(Colonize::Difficulty::Conquistador, Colonize::Nation::English, "Washington");

    std::filesystem::path assets = "assets";
    if (!std::filesystem::exists(assets)) {
        assets = "../assets";
    }
    Colonize::GameData gameData;
    bool ok = gameData.load(assets.string());
    assert(ok && "Failed to load game data");

    // Add coastal colony with 50% SoL (Tory presence)
    Colonize::ColonyData col{};
    std::strncpy(col.name, "Boston", sizeof(col.name));
    col.nation = 0;
    col.x = 10;
    col.y = 10;
    col.population = 4;
    col.rebelDividend = 50;
    col.rebelDivisor = 100;
    col.buildings.docks = 1;
    state->addColony(col);

    // Set Revolution active
    state->setRevolution(true);
    state->setIndependenceSigned(true);

    int initialPool = state->getExpeditionaryForce(0) + state->getExpeditionaryForce(1) +
                      state->getExpeditionaryForce(2) + state->getExpeditionaryForce(3);
    assert(initialPool > 0);

    // Advance turn to trigger invasion landing wave
    auto res = TurnSystem::advanceTurn(*state, gameData);

    // Check that an invasion alert was queued
    bool hasInvasionAlert = false;
    for (const auto& a : res.alerts) {
        if (a.kind == TurnAlertKind::RevolutionInvasionWave && a.dialogName == "INVASION") {
            hasInvasionAlert = true;
            assert(a.placeholderString0 == "Boston");
        }
    }
    assert(hasInvasionAlert && "Expected @INVASION alert for amphibious landing wave");

    // Check that REF units were landed onto map and deducted from pool
    int remainingPool = state->getExpeditionaryForce(0) + state->getExpeditionaryForce(1) +
                        state->getExpeditionaryForce(2) + state->getExpeditionaryForce(3);
    assert(remainingPool < initialPool && "Units should have been deducted from pool");

    int refOnMap = 0;
    for (const auto& u : state->getUnits()) {
        if (u.type == static_cast<uint8_t>(Colonize::UnitType::ToryRegular) ||
            u.type == static_cast<uint8_t>(Colonize::UnitType::ToryCavalry) ||
            ((u.type == static_cast<uint8_t>(Colonize::UnitType::Artillery) ||
              u.type == static_cast<uint8_t>(Colonize::UnitType::ManOWar)) && u.royalFlags != 0)) {
            refOnMap++;
        }
    }
    assert(refOnMap > 0 && "Expected landed REF units on map");

    // Check hostility in combat system
    Colonize::UnitData rebelSoldier{};
    rebelSoldier.type = static_cast<uint8_t>(Colonize::UnitType::ContinentalArmy);
    rebelSoldier.owner = 0;
    rebelSoldier.x = 10;
    rebelSoldier.y = 10;
    state->addUnit(rebelSoldier);
    int rebelIdx = static_cast<int>(state->getUnits().size()) - 1;

    // Check intent against a landed Tory unit (skipping offshore Man-O'-Wars)
    const Colonize::UnitData* landedTory = nullptr;
    const Colonize::UnitData* offshoreMow = nullptr;
    for (const auto& u : state->getUnits()) {
        if (u.royalFlags == 0) continue;
        if (!MovementSystem::isNavalUnit(gameData, u.type) && !landedTory) {
            landedTory = &u;
        } else if (MovementSystem::isNavalUnit(gameData, u.type) && !offshoreMow) {
            offshoreMow = &u;
        }
    }
    assert(landedTory != nullptr && "Expected at least one landed Tory land unit");
    auto intent = CombatSystem::checkCombatIntent(*state, gameData, rebelIdx, landedTory->x, landedTory->y);
    assert(intent.status == CombatIntentStatus::AttackHostileUnit);
    if (offshoreMow && (offshoreMow->x != landedTory->x || offshoreMow->y != landedTory->y)) {
        auto navalIntent = CombatSystem::checkCombatIntent(*state, gameData, rebelIdx, offshoreMow->x, offshoreMow->y);
        assert(navalIntent.status == CombatIntentStatus::None);
    }

    std::cout << "REF amphibious invasion landing waves and Tory uprisings passed.\n";
}

int main() {
    testSignatureLetterMapping();
    testRevolutionStateAndSerialization();
    testRebelSentimentCalculation();
    testCombatPromotionDuringRevolution();
    testRefScalingAndInitialization();
    testRevolutionaryCombatModifiers();
    testCustomHouseExportDuringRevolution();
    testForeignInterventionAndVictoryScoring();
    testRefAmphibiousLandingAndToryUprising();
    std::cout << "\nALL REVOLUTION SYSTEM TESTS PASSED SUCCESSFULLY!\n";
    return 0;
}
