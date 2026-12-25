#include "colonize/GameData.h"
#include "colonize/Map.h"
#include "game/CombatSystem.h"
#include "game/ExplorationSystem.h"
#include "game/FogOfWarSystem.h"
#include "game/GameState.h"
#include "game/MovementSystem.h"
#include "game/NativeSystem.h"
#include "game/NewGameSetupSystem.h"
#include "game/SaveGameLoader.h"
#include "game/TradeRouteSystem.h"
#include "game/TurnSystem.h"
#include "game/UnitActionSystem.h"
#include "game/mapgen/ClassicDosMapGenerator.h"
#include "game/mapgen/TribePlacementSystem.h"
#include "game/ai/AIBlackboard.h"
#include "game/ai/AIEventSink.h"
#include "game/ai/AIPersonality.h"
#include "game/ai/AIRandom.h"
#include "game/ai/AITurnManager.h"
#include "game/ai/ClassicColonyGovernor.h"
#include "game/ai/ClassicDiplomacyStrategy.h"
#include "game/ai/ClassicEuropeLogistics.h"
#include "game/ai/ClassicSiteEvaluator.h"
#include "game/ai/ClassicUnitTactics.h"
#include "models/Colony.h"
#include "TestFixturePaths.h"

#include <algorithm>
#include <cassert>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace Viceroy;
using namespace Viceroy::AI;

namespace {

Colonize::GameData loadGameData() {
  Colonize::GameData gd;
  std::filesystem::path assets = ViceroyTest::getAssetsDir();
  bool ok = gd.load(assets.string());
  assert(ok && "Failed to load Colonize GameData from assets/");
  return gd;
}

void paintOceanAndIsland(GameState &state, int landX0, int landY0, int landX1,
                         int landY1) {
  const int w = static_cast<int>(state.getMapWidth());
  const int h = static_cast<int>(state.getMapHeight());

  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      Colonize::MapTile t{};
      if (x == 0 || x == w - 1 || x == w - 2) {
        t.full =
            static_cast<uint8_t>(Colonize::TerrainFeature::Sea | 2); // SeaLane
      } else {
        t.full =
            static_cast<uint8_t>(Colonize::TerrainFeature::Sea | 1); // Ocean
      }
      state.setTile(0, x, y, t);
      Colonize::MapTile zero{};
      state.setTile(1, x, y, zero);
      Colonize::MapTile l2{};
      l2.full = 0xF0;
      state.setTile(2, x, y, l2);
    }
  }

  for (int y = landY0; y <= landY1; ++y) {
    for (int x = landX0; x <= landX1; ++x) {
      Colonize::MapTile t{};
      // Grassland = 4; add river along x == (landX0 + landX1) / 2
      t.full = 4;
      if (x == (landX0 + landX1) / 2) {
        t.full |= Colonize::TerrainFeature::River;
      }
      state.setTile(0, x, y, t);
    }
  }
}

std::unique_ptr<GameState>
makeTestWorld(const Colonize::GameData &gd,
              Colonize::Difficulty diff = Colonize::Difficulty::Explorer) {
  auto state =
      GameState::createNewGame(diff, Colonize::Nation::English, "John");
  state->setGameData(&gd);
  paintOceanAndIsland(*state, 10, 10, 26, 26);
  for (int n = 0; n < 4; ++n) {
    state->setPlayerControl(n, n == 0 ? Colonize::PlayerControl::Human
                                      : Colonize::PlayerControl::AI);
    state->setLastSeaLane(static_cast<Colonize::Nation>(n), 27, 18);
  }
  return state;
}

Colonize::ColonyData makeColony(uint8_t nation, int x, int y, const char *name,
                                int pop = 3) {
  Colonize::ColonyData c{};
  c.nation = nation;
  c.x = static_cast<uint8_t>(x);
  c.y = static_cast<uint8_t>(y);
  std::snprintf(c.name, sizeof(c.name), "%s", name);
  c.population = static_cast<uint8_t>(pop);
  c.buildings.townHall = 1;
  for (int t = 0; t < 8; ++t)
    c.tiles[t] = -1;
  for (int i = 0; i < 32; ++i) {
    c.occupation[i] = 255;
    c.profession[i] = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
  }
  c.buildingInProduction = 255;
  c.rebelDivisor = static_cast<uint32_t>(std::max(1, pop) * 100);
  c.rebelDividend = 0;
  return c;
}

Colonize::UnitData makeUnit(uint8_t owner, Colonize::UnitType type,
                            Colonize::Profession prof, int x, int y) {
  Colonize::UnitData u{};
  u.owner = owner;
  u.type = static_cast<uint8_t>(type);
  u.profession = static_cast<uint8_t>(prof);
  u.x = static_cast<uint8_t>(x);
  u.y = static_cast<uint8_t>(y);
  u.order = UnitActionSystem::kOrderNone;
  return u;
}

bool hasDialog(const std::vector<AIDiplomacyPrompt> &prompts,
               const std::string &name) {
  for (const auto &p : prompts) {
    if (p.dialogName == name)
      return true;
  }
  return false;
}

// ============================================================================
// Tests
// ============================================================================

void test_personality_profiles_registry_and_swapping(
    const Colonize::GameData &gd) {
  std::cout << "[Test] Personality profiles, @LEADERNAME traits, Builders & "
               "hot-swapping..."
            << std::endl;
  auto reg = AIPersonalityRegistry::createDefault();
  assert(reg.hasEuropean("classic_english"));
  assert(reg.hasEuropean("classic_french"));
  assert(reg.hasEuropean("classic_spanish"));
  assert(reg.hasEuropean("classic_dutch"));
  assert(reg.hasEuropean("peaceful_builder"));
  assert(reg.hasEuropean("hyper_aggressive"));
  assert(reg.hasEuropean("colonial_merchant"));
  assert(reg.hasNative("classic_native"));
  assert(reg.hasNative("peaceful_native"));
  assert(reg.hasNative("hostile_native"));

  // Verify MS-DOS @LEADERNAME dynamic loading
  auto eng = reg.createEuropean("classic_english", 0, gd);
  auto fra = reg.createEuropean("classic_french", 1, gd);
  auto spa = reg.createEuropean("classic_spanish", 2, gd);
  auto dut = reg.createEuropean("classic_dutch", 3, gd);
  assert(eng->getProfile().aggression == gd.getLeaders()[0].aggressive);
  assert(fra->getProfile().expansionism == gd.getLeaders()[1].expansionist);
  assert(spa->getProfile().aggression == gd.getLeaders()[2].aggressive);
  assert(dut->getProfile().mercantile == gd.getLeaders()[3].militaristic);

  // Custom personality via fluent Builders
  auto customEuro = EuropeanPersonalityBuilder{}
                        .withId("custom_fortifier")
                        .withDisplayName("Bastion Commander")
                        .withAggression(1)
                        .withExpansionDrive(0.75f)
                        .withWarReadinessThreshold(0.85f)
                        .build();
  assert(customEuro->getId() == "custom_fortifier");
  assert(customEuro->getWarDispositionModifier() > 0);

  auto customNative = NativePersonalityBuilder{}
                          .withId("custom_peace_tribe")
                          .withBaseAggressionMod(-4)
                          .withAmbushEnabled(false)
                          .build();
  assert(customNative->getId() == "custom_peace_tribe");
  assert(customNative->getProfile().enableAmbush == false);

  // Swap personality on AITurnManager and confirm measurable behavioral
  // divergence
  auto stateA = makeTestWorld(gd);
  auto stateB = makeTestWorld(gd);

  for (auto *st : {stateA.get(), stateB.get()}) {
    st->getHeader().turn = 100; // Past OVL15 early-game diplomacy grace window
    st->setPlayerControl(1, Colonize::PlayerControl::Withdrawn);
    st->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);
    st->setGold(Colonize::Nation::English, 0);
    st->setGold(Colonize::Nation::Spanish, 0);
    st->addUnit(makeUnit(0, Colonize::UnitType::Colonist,
                         Colonize::Profession::FreeColonist, 15, 15));
    st->addUnit(makeUnit(2, Colonize::UnitType::Dragoon,
                         Colonize::Profession::VeteranDragoon, 16, 15));
    st->addUnit(makeUnit(2, Colonize::UnitType::Dragoon,
                         Colonize::Profession::VeteranDragoon, 16, 16));
    st->addUnit(makeUnit(2, Colonize::UnitType::Soldier,
                         Colonize::Profession::VeteranSoldier, 17, 15));
  }

  auto rngA = std::make_unique<DeterministicRandomSource>(42);
  rngA->pushRoll(20); // 20 < 80 (triggers hyper_aggressive war declaration)
  AITurnManager mgrA;
  mgrA.initializeDefaults(*stateA, gd);
  // Keep annual subsidy off in this divergence check so gold stays
  // deterministic
  mgrA.setRandomSource(std::move(rngA));
  assert(mgrA.setEuropeanPersonalityById(2, "hyper_aggressive", gd));

  auto rngB = std::make_unique<DeterministicRandomSource>(42);
  rngB->pushRoll(20); // 20 >= 5 (peaceful_builder does NOT declare war)
  AITurnManager mgrB;
  mgrB.initializeDefaults(*stateB, gd);
  mgrB.setRandomSource(std::move(rngB));
  assert(mgrB.setEuropeanPersonalityById(2, "peaceful_builder", gd));

  mgrA.executeAITurn(*stateA, gd);
  mgrB.executeAITurn(*stateB, gd);

  // Hyper-aggressive Spain attacks or goes to war with weak contact; peaceful
  // builder does not!
  assert(CombatSystem::isAtWar(*stateA, 2, 0));
  assert(!CombatSystem::isAtWar(*stateB, 2, 0));
}

void test_site_evaluator_and_colony_founding(const Colonize::GameData &gd) {
  std::cout << "[Test] Colony Site Evaluation (OVL13) & Autonomous Settlement "
               "(AI5)..."
            << std::endl;
  auto state = makeTestWorld(gd);
  AITurnManager mgr;
  mgr.initializeDefaults(*state, gd);
  mgr.setRandomSource(std::make_unique<DeterministicRandomSource>(100));

  // Place coastal + river French colonist (x=10 is west coast adjacent to x=9
  // Ocean, and river at x=18)
  int sIdx =
      state->addUnit(makeUnit(1, Colonize::UnitType::Colonist,
                              Colonize::Profession::FreeColonist, 10, 18));
  assert(sIdx >= 0);

  // Also evaluate via ClassicSiteEvaluator directly
  ClassicSiteEvaluator eval;
  NullAIEventSink nullSink;
  AITurnReport rep;
  DeterministicRandomSource rng(1);
  AIContext ctx{*state, gd, mgr.getBlackboard(), rng, nullSink, rep};
  const auto &frenchProf = *mgr.getEuropeanPersonality(1);

  int coastalRiverScore = eval.evaluateColonySite(ctx, 1, 10, 18, frenchProf);
  int oceanScore = eval.evaluateColonySite(ctx, 1, 9, 18, frenchProf);
  assert(coastalRiverScore > 0);
  assert(oceanScore == -1);

  // Execute turn: AI5 should found a French colony with authentic COLONY.TXT
  // name
  auto turnRep = mgr.executeAITurn(*state, gd);
  assert(turnRep.coloniesFounded >= 1);
  assert(state->getColonies().size() == 1);
  const auto &col = state->getColonies()[0];
  assert(col.nation == 1);
  assert(col.x == 10 && col.y == 18);
  assert(std::string(col.name).size() > 0);

  // Spacing rule: adjacent/near tile < colonySpacingMin should be rejected
  assert(eval.evaluateColonySite(ctx, 1, 11, 18, frenchProf) == -1);
}

void test_colony_governor_labor_buildings_rush_equip(
    const Colonize::GameData &gd) {
  std::cout << "[Test] Colony Governor (OVL14): labor, 22-step build queue, "
               "rush-buy, arming..."
            << std::endl;
  auto state = makeTestWorld(gd);
  int colIdx = state->addColony(makeColony(1, 10, 18, "Quebec", 4));
  auto &col = state->getColonies()[colIdx];
  col.stock[static_cast<int>(Colonize::CargoType::Muskets)] = 100;
  col.stock[static_cast<int>(Colonize::CargoType::Horses)] = 100;
  col.stock[static_cast<int>(Colonize::CargoType::Lumber)] = 80;
  col.hammers = 40;
  state->setGold(Colonize::Nation::French, 5000);

  // Place a war enemy close by on same continent to trigger threatened defense
  // arming
  CombatSystem::setWar(*state, 1, 2, true);
  state->addUnit(makeUnit(2, Colonize::UnitType::Soldier,
                          Colonize::Profession::VeteranSoldier, 12, 18));

  AITurnManager mgr;
  mgr.initializeDefaults(*state, gd);
  mgr.setRandomSource(std::make_unique<DeterministicRandomSource>(7));

  mgr.executeAITurn(*state, gd);

  const auto &updatedCol = state->getColonies()[colIdx];
  // Citizens should guarantee non-negative food surplus for survival/growth
  int grossFood =
      Colony::calculateGrossFoodProduction(updatedCol, *state, &gd) +
      Colony::calculateGrossFishProduction(updatedCol, *state, &gd);
  assert(grossFood >= updatedCol.population * 2);

  // Construction project chosen (or rush-bought & completed!)
  assert(updatedCol.buildingInProduction != 255 ||
         updatedCol.buildings.stockade > 0 ||
         updatedCol.buildings.carpentersShop > 0 ||
         updatedCol.buildings.docks > 0);

  // Because colony was threatened with Muskets/Horses stock >= 50, at least one
  // AI military defender spawned!
  int frenchCombatUnits = 0;
  for (const auto &u : state->getUnits()) {
    if (u.owner == 1 &&
        (u.type == static_cast<uint8_t>(Colonize::UnitType::Dragoon) ||
         u.type == static_cast<uint8_t>(Colonize::UnitType::Soldier))) {
      ++frenchCombatUnits;
    }
  }
  assert(frenchCombatUnits >= 1);
}

void test_europe_logistics_subsidy_procure_dispatch(
    const Colonize::GameData &gd) {
  std::cout << "[Test] Europe Logistics (OVL13:5c8c): subsidies, sales, ship "
               "buy, dock dispatch..."
            << std::endl;
  auto state = makeTestWorld(gd);
  state->setGold(Colonize::Nation::Spanish, 4500);
  state->setRecruit(Colonize::Nation::Spanish, 0,
                    static_cast<uint8_t>(Colonize::Profession::FreeColonist));

  // Docked Spanish Galleon in Europe carrying 100 Sugar
  auto ship = makeUnit(2, Colonize::UnitType::Galleon,
                       Colonize::Profession::FreeColonist, 0, 0);
  ship.setEuropeTransitState(Colonize::EuropeTransitState::InEurope, 2);
  ship.setCargoItem(0, static_cast<uint8_t>(Colonize::CargoType::Sugar));
  ship.cargoHold[0] = 100;
  ship.holdsOccupied = 1;
  state->addUnit(ship);

  AITurnManager mgr;
  mgr.initializeDefaults(*state, gd);
  mgr.setRandomSource(std::make_unique<DeterministicRandomSource>(9));

  uint32_t initialGold = state->getGold(Colonize::Nation::Spanish);
  auto rep = mgr.executeAITurn(*state, gd);

  // Cargo liquidated in Europe (+gold), extra ships/recruits procured, and
  // ships dispatched to New World!
  assert(rep.shipsDispatched >= 1);
  bool foundInTransit = false;
  int spanishShips = 0;
  for (const auto &u : state->getUnits()) {
    if (u.owner == 2 && MovementSystem::isNavalUnit(gd, u.type)) {
      ++spanishShips;
      if (u.isInEuropeOrTransit() &&
          (u.getEuropeTransitState() ==
               Colonize::EuropeTransitState::BoundForAmerica ||
           u.getEuropeTransitState() ==
               Colonize::EuropeTransitState::ExpectedSoonInAmerica)) {
        foundInTransit = true;
      }
    }
  }
  assert(spanishShips >= 2);
  assert(foundInTransit);
  assert(state->getGold(Colonize::Nation::Spanish) != initialGold);
}

void test_continental_tactics_and_ref_invasion(const Colonize::GameData &gd) {
  std::cout << "[Test] Continental Unit Tactics (AI1..AI19) & REF Amphibious "
               "Invasion..."
            << std::endl;
  auto state = makeTestWorld(gd);

  // Rebel human English colony on east coast of island
  state->addColony(makeColony(0, 26, 18, "Jamestown", 4));
  state->setRevolution(true);
  state->setIndependenceSigned(true);

  // Spawn Tory Regulars at x=22, y=18 on same island
  auto tory = makeUnit(0, Colonize::UnitType::ToryRegular,
                       Colonize::Profession::VeteranSoldier, 22, 18);
  tory.royalFlags = 0xF;
  state->addUnit(tory);

  // Also place a Dutch Scout away from Dutch colony to test AI3
  // assignment/movement
  state->addUnit(makeUnit(3, Colonize::UnitType::Scout,
                          Colonize::Profession::SeasonedScout, 14, 14));

  AITurnManager mgr;
  mgr.initializeDefaults(*state, gd);
  mgr.setRandomSource(std::make_unique<DeterministicRandomSource>(11));

  auto rep = mgr.executeAITurn(*state, gd);
  assert(rep.unitsMoved >= 1);

  // Tory unit must march toward Jamestown (x > 22) and carry AI15 order
  bool foundAdvancedTory = false;
  for (const auto &u : state->getUnits()) {
    if (u.type == static_cast<uint8_t>(Colonize::UnitType::ToryRegular) &&
        u.royalFlags == 0xF) {
      if (u.x > 22 && u.order == kOrderAI15) {
        foundAdvancedTory = true;
      }
    }
  }
  assert(foundAdvancedTory);
}

void test_native_tribe_turn_raids_gifts_burn_extinct(
    const Colonize::GameData &gd) {
  std::cout << "[Test] Native Tribal AI (OVL12 / OVL16): @EXTINCT, "
               "@INDIANBURN, @INDIANGRUDGE, Gifts & Raids..."
            << std::endl;

  // 1. Extinction (@EXTINCT)
  {
    auto state = makeTestWorld(gd);
    Colonize::TribeData dead{};
    dead.nation = 4 + 0; // Inca
    dead.x = 16;
    dead.y = 16;
    dead.population = 0;
    dead.mission = -1;
    state->getTribes().push_back(dead);

    AITurnManager mgr;
    mgr.initializeDefaults(*state, gd);
    mgr.setRandomSource(std::make_unique<DeterministicRandomSource>(1));
    CollectingAIEventSink sink;

    auto r1 = mgr.executeAITurn(*state, gd, &sink);
    assert(hasDialog(r1.prompts, "EXTINCT"));

    // Must fire only once per extinct tribe
    sink.clear();
    auto r2 = mgr.executeAITurn(*state, gd, &sink);
    assert(!hasDialog(r2.prompts, "EXTINCT"));
  }

  // 2. Mission burning (@INDIANBURN) & Grudge council (@INDIANGRUDGE)
  {
    auto state = makeTestWorld(gd);
    state->setPlayerControl(1, Colonize::PlayerControl::Withdrawn);
    state->setPlayerControl(2, Colonize::PlayerControl::Withdrawn);
    state->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);
    state->setRevolution(true);
    Colonize::TribeData v{};
    v.nation = 4 + 1; // Aztec
    v.x = 18;
    v.y = 18;
    v.population = 5;
    v.mission = 0; // English mission
    v.alarm[0] = 90;
    state->getTribes().push_back(v);

    AITurnManager mgr;
    mgr.initializeDefaults(*state, gd);
    mgr.setNativePersonalityById(1, "hostile_native", gd);
    mgr.getBlackboard().tribes[1].alarmTowardNation[0] = 95;
    mgr.getBlackboard().tribes[1].hasGrudge[0] = true;
    auto rng = std::make_unique<DeterministicRandomSource>(3);
    rng->pushRoll(0); // Tory War Council roll(2*(5-diff)+1) == 0
    mgr.setRandomSource(std::move(rng));

    auto rep = mgr.executeAITurn(*state, gd);
    assert(hasDialog(rep.prompts, "INDIANBURN"));
    assert(hasDialog(rep.prompts, "INDIANGRUDGE"));
    assert(state->getTribes()[0].mission == -1);
  }

  // 3. Peaceful Gift (@INDIANGIVEFOOD)
  {
    auto state = makeTestWorld(gd);
    state->setPlayerControl(1, Colonize::PlayerControl::Withdrawn);
    state->setPlayerControl(2, Colonize::PlayerControl::Withdrawn);
    state->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);
    auto col = makeColony(0, 12, 18, "Plymouth", 2);
    col.stock[static_cast<int>(Colonize::CargoType::Food)] = 5;
    state->addColony(col);

    Colonize::TribeData v{};
    v.nation = 4 + 2; // Arawak
    v.x = 13;
    v.y = 18;
    v.population = 4;
    v.mission = -1;
    state->getTribes().push_back(v);
    state->addUnit(makeUnit(4 + 2, Colonize::UnitType::Brave,
                            Colonize::Profession::FreeColonist, 13, 19));

    AITurnManager mgr;
    mgr.initializeDefaults(*state, gd);
    mgr.setNativePersonalityById(2, "peaceful_native", gd);
    auto rng = std::make_unique<DeterministicRandomSource>(5);
    rng->pushRoll(0); // trigger gift chance < 60%
    mgr.setRandomSource(std::move(rng));

    auto rep = mgr.executeAITurn(*state, gd);
    assert(hasDialog(rep.prompts, "INDIANGIVEFOOD"));
    assert(state->getColonies()[0]
               .stock[static_cast<int>(Colonize::CargoType::Food)] >= 25);
  }

  // 4. Hostile Ambush & Surprise Colony Raid (@INDIANSURPRISE + @RAID*)
  {
    auto state = makeTestWorld(gd);
    state->setPlayerControl(1, Colonize::PlayerControl::Withdrawn);
    state->setPlayerControl(2, Colonize::PlayerControl::Withdrawn);
    state->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);
    auto col = makeColony(0, 15, 18, "Roanoke", 2);
    col.stock[static_cast<int>(Colonize::CargoType::Coats)] = 40;
    state->addColony(col);
    state->setGold(Colonize::Nation::English, 1000);

    Colonize::TribeData v{};
    v.nation = 4 + 5; // Apache
    v.x = 18;
    v.y = 18;
    v.population = 5;
    v.mission = -1;
    state->getTribes().push_back(v);
    NativeSystem::setAttitude(*state, 4 + 5, 0, TribalAttitude::War);
    state->addUnit(makeUnit(4 + 5, Colonize::UnitType::MountedWarrior,
                            Colonize::Profession::FreeColonist, 16, 18));

    AITurnManager mgr;
    mgr.initializeDefaults(*state, gd);
    mgr.setNativePersonalityById(5, "hostile_native", gd);
    auto rng = std::make_unique<DeterministicRandomSource>(13);
    rng->pushRoll(0);  // ambush chance < 55%
    rng->pushRoll(12); // raidAttack >= raidDefense
    rng->pushRoll(0);  // outcome = 1 (Stores)
    mgr.setRandomSource(std::move(rng));

    auto rep = mgr.executeAITurn(*state, gd);
    assert(rep.raidsExecuted >= 1);
    assert(hasDialog(rep.prompts, "INDIANSURPRISE"));
  }
}

void test_diplomacy_audience_scout_trade_and_macro_events(
    const Colonize::GameData &gd) {
  std::cout << "[Test] Diplomacy (OVL15), @SCOUTCOLONY, @TRADEATWAR, "
               "@KINGNEWWAR, @SUCCESSION, @OTHERGRANTED..."
            << std::endl;

  // 1. First contact, interactive Audience Peace/War callbacks, Scout & Trade
  // colony visit
  {
    auto state = makeTestWorld(gd);
    state->addColony(makeColony(1, 20, 18, "Montreal", 3));
    int scoutIdx =
        state->addUnit(makeUnit(0, Colonize::UnitType::Scout,
                                Colonize::Profession::SeasonedScout, 19, 18));
    auto wag = makeUnit(0, Colonize::UnitType::WagonTrain,
                        Colonize::Profession::FreeColonist, 19, 17);
    wag.setCargoItem(0, static_cast<uint8_t>(Colonize::CargoType::Coats));
    wag.cargoHold[0] = 50;
    wag.holdsOccupied = 1;
    int wagIdx = state->addUnit(wag);

    AITurnManager mgr;
    mgr.initializeDefaults(*state, gd);

    // First contact when AI unit/colony is near human unit
    auto r1 = mgr.executeAITurn(*state, gd);
    assert(hasDialog(r1.prompts, "HELLOFIRST"));

    // Scout visiting French colony emits @SCOUTCOLONY
    auto scoutRep = mgr.handleScoutColonyEntry(*state, gd, scoutIdx, 0);
    assert(hasDialog(scoutRep.prompts, "SCOUTCOLONY"));

    // Interactive European Audience -> option 2 declares war; then option 0
    // signs peace treaty
    CombatSystem::setWar(*state, 1, 0, false);
    auto aud1 = mgr.openEuropeanAudience(*state, gd, 1, 0);
    assert(!aud1.prompts.empty());
    aud1.prompts[0].onResponse(2);
    assert(CombatSystem::isAtWar(*state, 1, 0));

    // Merchant wagon blocked at war -> @TRADEATWAR
    auto tradeRep = mgr.handleMerchantColonyEntry(*state, gd, wagIdx, 0);
    assert(hasDialog(tradeRep.prompts, "TRADEATWAR"));

    // Sign peace via audience callback -> restores peace & unlocks treaty
    auto aud2 = mgr.openEuropeanAudience(*state, gd, 1, 0);
    assert(hasDialog(aud2.prompts, "PEACEMANLY") ||
           hasDialog(aud2.prompts, "PEACEMEEK"));
    aud2.prompts[0].onResponse(0);
    assert(!CombatSystem::isAtWar(*state, 1, 0));
    assert(CombatSystem::hasPeaceTreaty(*state, 1, 0));
  }

  // 2. War of the Spanish Succession (OVL06:0d3c) -> weakest AI ceded to
  // strongest AI
  {
    auto state = makeTestWorld(gd);
    state->setPlayerControl(1, Colonize::PlayerControl::Withdrawn);
    // Human England has 3 high-SoL colonies (>= 50% SoL total)
    for (int k = 0; k < 3; ++k) {
      auto c = makeColony(0, 12 + k * 4, 14, "EngCol", 4);
      c.rebelDividend = 80;
      c.rebelDivisor = 100;
      state->addColony(c);
    }
    // Spain (strong AI): 2 colonies + 2 Veteran Soldiers (3*mil + 2*col + pop
    // clearly exceeds Dutch)
    state->addColony(makeColony(2, 12, 22, "Santo Domingo", 4));
    state->addColony(makeColony(2, 16, 22, "Isabella", 3));
    state->addUnit(makeUnit(2, Colonize::UnitType::Soldier,
                            Colonize::Profession::VeteranSoldier, 12, 23));
    state->addUnit(makeUnit(2, Colonize::UnitType::Soldier,
                            Colonize::Profession::VeteranSoldier, 16, 23));
    // Dutch (weakest AI): 1 colony with non-zero rebel dividend + 1 soldier + 1
    // Dutch Native mission
    auto dutchCol = makeColony(3, 22, 22, "New Amsterdam", 2);
    dutchCol.rebelDividend = 50;
    dutchCol.rebelDivisor = 100;
    state->addColony(dutchCol);
    state->addUnit(makeUnit(3, Colonize::UnitType::Soldier,
                            Colonize::Profession::VeteranSoldier, 22, 23));
    Colonize::TribeData dutchMissionVillage{};
    dutchMissionVillage.nation = 4 + 0;
    dutchMissionVillage.x = 24;
    dutchMissionVillage.y = 22;
    dutchMissionVillage.population = 4;
    dutchMissionVillage.mission = 3;
    state->getTribes().push_back(dutchMissionVillage);

    AITurnManager mgr;
    mgr.initializeDefaults(*state, gd);
    mgr.setRandomSource(std::make_unique<DeterministicRandomSource>(1));

    auto rep = mgr.executeAITurn(*state, gd);
    assert(hasDialog(rep.prompts, "SUCCESSION"));
    // Weakest AI (Dutch) withdrawn and colonies/missions transferred to
    // strongest AI (Spain) with rebel reset
    assert(state->getPlayerControl(3) == Colonize::PlayerControl::Withdrawn);
    int dutchColonies = 0, spanishColonies = 0;
    for (const auto &c : state->getColonies()) {
      if (c.nation == 3)
        ++dutchColonies;
      if (c.nation == 2) {
        ++spanishColonies;
        if (std::string(c.name) == "New Amsterdam") {
          assert(c.rebelDividend == 0);
        }
      }
    }
    assert(dutchColonies == 0);
    assert(spanishColonies >= 3);
    assert(state->getTribes()[0].mission == 2);
  }

  // 3. AI Declaration of Independence (OVL03:1e64) -> @OTHERGRANTED &
  // NationData::nationFlags
  {
    auto state = makeTestWorld(gd);
    // On Explorer (diff=1), requiredRebels = (8 - 1) * 10 = 70. Three pop-25
    // colonies at 100% -> 75 rebels.
    for (int k = 0; k < 3; ++k) {
      auto c = makeColony(1, 12 + k * 5, 18, "FraIndep", 25);
      c.rebelDividend = 100;
      c.rebelDivisor = 100;
      state->addColony(c);
    }

    AITurnManager mgr;
    mgr.initializeDefaults(*state, gd);
    mgr.setRandomSource(std::make_unique<DeterministicRandomSource>(1));

    auto rep = mgr.executeAITurn(*state, gd);
    assert(hasDialog(rep.prompts, "OTHERGRANTED"));
    assert((state->getNation(1).nationFlags &
            Colonize::kNationFlagIndependent) != 0);
  }

  // 4. King's Foreign War (@KINGNEWWAR)
  {
    auto state = makeTestWorld(gd, Colonize::Difficulty::Viceroy);
    state->getHeader().turn = 150; // (4 + 2) * 150 = 900 >= 800
    state->setPlayerControl(1, Colonize::PlayerControl::Withdrawn);
    state->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);
    state->setGold(Colonize::Nation::English, 0);
    state->setGold(Colonize::Nation::Spanish, 0);
    state->addUnit(makeUnit(0, Colonize::UnitType::Soldier,
                            Colonize::Profession::VeteranSoldier, 15, 15));
    state->addUnit(makeUnit(2, Colonize::UnitType::Soldier,
                            Colonize::Profession::VeteranSoldier, 17, 15));

    AITurnManager mgr;
    mgr.initializeDefaults(*state, gd);
    mgr.setEuropeanPersonalityById(2, "peaceful_builder", gd);
    mgr.getBlackboard().nations[2].diplomacyWith[0].firstContactDone = true;
    mgr.getBlackboard().nations[2].diplomacyWith[0].peaceLockTurns = 5;
    auto rng = std::make_unique<DeterministicRandomSource>(21);
    rng->pushRoll(0); // nextInt(0, maxRoll) == 0 <= diff -> trigger @KINGNEWWAR
    mgr.setRandomSource(std::move(rng));

    auto rep = mgr.executeAITurn(*state, gd);
    assert(hasDialog(rep.prompts, "KINGNEWWAR"));
    assert(CombatSystem::isAtWar(*state, 0, 2));
  }
}

void test_turn_system_overloads_and_25_turn_simulation(
    const Colonize::GameData &gd) {
  std::cout << "[Test] TurnSystem 2-arg vs 3-arg & 25-turn Multi-Faction "
               "Simulation..."
            << std::endl;

  // Verify backward-compatible 2-arg TurnSystem::advanceTurn does NOT run AI
  {
    auto state = makeTestWorld(gd);
    int settlerIdx =
        state->addUnit(makeUnit(1, Colonize::UnitType::Colonist,
                                Colonize::Profession::FreeColonist, 14, 18));
    assert(settlerIdx == 0);
    TurnSystem::advanceTurn(*state, gd);
    assert(state->getColonies().empty()); // AI did NOT run under 2-arg overload
  }

  // Verify 3-arg TurnSystem::advanceTurn runs AI and converts prompts into
  // TurnAlertKind::AIEvent
  {
    auto state = makeTestWorld(gd);
    state->addUnit(makeUnit(0, Colonize::UnitType::Scout,
                            Colonize::Profession::SeasonedScout, 14, 18));
    state->addUnit(makeUnit(1, Colonize::UnitType::Colonist,
                            Colonize::Profession::FreeColonist, 15, 18));

    // Add Native villages + Braves for 25-turn ecosystem
    Colonize::TribeData t1{};
    t1.nation = 4 + 3; // Iroquois
    t1.x = 22;
    t1.y = 22;
    t1.population = 5;
    t1.mission = -1;
    state->getTribes().push_back(t1);
    state->addUnit(makeUnit(4 + 3, Colonize::UnitType::Brave,
                            Colonize::Profession::FreeColonist, 22, 21));

    // Add Spanish & Dutch starting settlers + docked ships
    state->addUnit(makeUnit(2, Colonize::UnitType::Colonist,
                            Colonize::Profession::FreeColonist, 18, 22));
    state->addUnit(makeUnit(3, Colonize::UnitType::Colonist,
                            Colonize::Profession::FreeColonist, 22, 14));

    AITurnManager mgr;
    mgr.initializeDefaults(*state, gd);
    mgr.setRandomSource(std::make_unique<DeterministicRandomSource>(1492));

    bool sawAIEventAlert = false;
    for (int turn = 0; turn < 25; ++turn) {
      auto res = TurnSystem::advanceTurn(*state, gd, &mgr);
      for (const auto &alert : res.alerts) {
        if (alert.kind == TurnAlertKind::AIEvent) {
          sawAIEventAlert = true;
        }
      }
      // Verify invariants after every turn
      for (const auto &u : state->getUnits()) {
        if (u.type == 0xFF || u.isInEuropeOrTransit())
          continue;
        assert(u.x < state->getMapWidth());
        assert(u.y < state->getMapHeight());
      }
      for (const auto &c : state->getColonies()) {
        assert(c.x < state->getMapWidth());
        assert(c.y < state->getMapHeight());
        assert(c.population >= 1 && c.population <= 32);
      }
    }

    assert(sawAIEventAlert);
    // At least some AI colonies were founded & built up across 25 turns
    assert(state->getColonies().size() >= 2);
  }
}

void test_dos_difficulty_parity(const Colonize::GameData &gd) {
  std::cout << "[Test] 1:1 MS-DOS Difficulty Formulas (Discoverer vs Governor "
               "vs Viceroy)..."
            << std::endl;

  // 1. Native Musket Preservation: consumes armedBraves with probability 1 /
  // (diff + 1)
  {
    auto runSpawn = [&](Colonize::Difficulty diff, int rollVal) -> int {
      auto st = makeTestWorld(gd, diff);
      for (int n = 1; n < 4; ++n)
        st->setPlayerControl(n, Colonize::PlayerControl::Withdrawn);
      Colonize::TribeData v{};
      v.nation = 4 + 5; // Apache (L = 0 -> non-capital popCap = 3)
      v.x = 18;
      v.y = 18;
      v.population = 3;
      v.growthProgress = 18; // 18 + 3 = 21 >= 20 -> triggers spawn at cap
      v.mission = -1;
      st->getTribes().push_back(v);
      if (auto *rel = st->getIndianRelations(5)) {
        rel->level = 0;
        rel->armedBraves = 3;
      }
      AITurnManager mgr;
      mgr.initializeDefaults(*st, gd);
      auto rng = std::make_unique<DeterministicRandomSource>(7);
      rng->pushRoll(rollVal);
      mgr.setRandomSource(std::move(rng));
      mgr.executeAITurn(*st, gd);
      // Spawned brave should be ArmedBrave
      bool foundArmed = false;
      for (const auto &u : st->getUnits()) {
        if (u.owner == 4 + 5 &&
            u.type == static_cast<uint8_t>(Colonize::UnitType::ArmedBrave)) {
          foundArmed = true;
        }
      }
      assert(foundArmed);
      return st->getIndianRelations(5)->armedBraves;
    };

    assert(runSpawn(Colonize::Difficulty::Discoverer, 0) ==
           2); // 0 % 1 == 0 -> consumed
    assert(runSpawn(Colonize::Difficulty::Viceroy, 3) ==
           3); // 3 % 5 != 0 -> preserved!
    assert(runSpawn(Colonize::Difficulty::Viceroy, 0) ==
           2); // 0 % 5 == 0 -> consumed
  }

  // 2. Native Tory War Council: P(join) = 1 / (2 * (5 - diff) + 1)
  {
    auto tryCouncil = [&](Colonize::Difficulty diff, int rollVal) -> bool {
      auto st = makeTestWorld(gd, diff);
      for (int n = 1; n < 4; ++n)
        st->setPlayerControl(n, Colonize::PlayerControl::Withdrawn);
      st->setRevolution(true);
      Colonize::TribeData v{};
      v.nation = 4 + 1; // Aztec
      v.x = 18;
      v.y = 18;
      v.population = 5;
      v.mission = -1;
      st->getTribes().push_back(v);
      if (auto *rel = st->getIndianRelations(1))
        rel->armedBraves = 2;

      AITurnManager mgr;
      mgr.initializeDefaults(*st, gd);
      mgr.getBlackboard().tribes[1].hasGrudge[0] = true;
      auto rng = std::make_unique<DeterministicRandomSource>(7);
      rng->pushRoll(rollVal);
      mgr.setRandomSource(std::move(rng));
      auto rep = mgr.executeAITurn(*st, gd);
      if (diff == Colonize::Difficulty::Viceroy && rollVal == 3) {
        assert(st->getIndianRelations(1)->armedBraves ==
               8); // Quadrupled (2 * 4)
        assert(mgr.getBlackboard().tribes[1].horsePool >= 100);
      }
      return hasDialog(rep.prompts, "INDIANGRUDGE");
    };

    assert(!tryCouncil(Colonize::Difficulty::Discoverer,
                       3)); // 3 % 11 != 0 -> fails (1/11)
    assert(tryCouncil(Colonize::Difficulty::Viceroy,
                      3)); // 3 % 3 == 0  -> joins (1/3)
  }

  // 3. Native Raid Burn Early-Game Protection: diff <= 1 && turn < (2 - diff) *
  // 40
  {
    auto runBurnRaid = [&](Colonize::Difficulty diff, int turn) -> int {
      auto st = makeTestWorld(gd, diff);
      for (int n = 1; n < 4; ++n)
        st->setPlayerControl(n, Colonize::PlayerControl::Withdrawn);
      st->getHeader().turn = static_cast<uint16_t>(turn);
      auto col = makeColony(0, 15, 18, "Jamestown", 2);
      col.buildings.carpentersShop = 1;
      st->addColony(col);
      Colonize::TribeData v{};
      v.nation = 4 + 5;
      v.x = 18;
      v.y = 18;
      v.population = 5;
      v.mission = -1;
      st->getTribes().push_back(v);
      NativeSystem::setAttitude(*st, 4 + 5, 0, TribalAttitude::War);
      st->addUnit(makeUnit(4 + 5, Colonize::UnitType::MountedWarrior,
                           Colonize::Profession::FreeColonist, 16, 18));

      AITurnManager mgr;
      mgr.initializeDefaults(*st, gd);
      mgr.setNativePersonalityById(5, "hostile_native", gd);
      auto rng = std::make_unique<DeterministicRandomSource>(13);
      rng->pushRoll(0);  // surprise
      rng->pushRoll(12); // raidAttack >= 1
      rng->pushRoll(1);  // nextInt(1, 4) -> 2 (Burn)
      mgr.setRandomSource(std::move(rng));
      mgr.executeAITurn(*st, gd);
      return static_cast<int>(st->getColonies()[0].buildings.carpentersShop);
    };

    assert(runBurnRaid(Colonize::Difficulty::Discoverer, 60) ==
           1); // Protected (< 80 turns)
    assert(runBurnRaid(Colonize::Difficulty::Viceroy, 60) ==
           0); // Vulnerable -> burned!
  }

  // 4. European Early-Game Diplomacy Grace, Franklin Shield & Cooldown (6 -
  // diff vs 2*(6 - diff))
  {
    auto testWarAtTurn = [&](Colonize::Difficulty diff, int turn,
                             bool withGrudge, bool withFranklin) -> bool {
      auto st = makeTestWorld(gd, diff);
      st->getHeader().turn = static_cast<uint16_t>(turn);
      st->setPlayerControl(1, Colonize::PlayerControl::Withdrawn);
      st->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);
      st->setGold(Colonize::Nation::English, 0);
      st->setGold(Colonize::Nation::Spanish, 0);
      if (withFranklin) {
        st->setFoundingFatherOwner(Colonize::FoundingFatherId::BenjaminFranklin,
                                   0);
      }
      st->addUnit(makeUnit(0, Colonize::UnitType::Colonist,
                           Colonize::Profession::FreeColonist, 15, 15));
      st->addUnit(makeUnit(2, Colonize::UnitType::Dragoon,
                           Colonize::Profession::VeteranDragoon, 16, 15));
      st->addUnit(makeUnit(2, Colonize::UnitType::Dragoon,
                           Colonize::Profession::VeteranDragoon, 16, 16));

      AITurnManager mgr;
      mgr.initializeDefaults(*st, gd);
      mgr.setEuropeanPersonalityById(2, "hyper_aggressive", gd);
      mgr.getBlackboard().nations[2].diplomacyWith[0].hasGrudge = withGrudge;
      auto rng = std::make_unique<DeterministicRandomSource>(42);
      rng->pushRoll(10);
      mgr.setRandomSource(std::move(rng));
      mgr.executeAITurn(*st, gd);
      return CombatSystem::isAtWar(*st, 2, 0);
    };

    assert(!testWarAtTurn(Colonize::Difficulty::Explorer, 70, false,
                          false)); // 70 < 90 grace
    assert(testWarAtTurn(Colonize::Difficulty::Viceroy, 70, false,
                         false)); // 70 >= 60 grace
    assert(testWarAtTurn(Colonize::Difficulty::Explorer, 70, true,
                         false)); // Grudge bypasses grace
    assert(!testWarAtTurn(Colonize::Difficulty::Viceroy, 70, true,
                          true)); // Franklin blocks war

    auto checkCooldown = [&](Colonize::Difficulty diff,
                             bool withFranklin) -> int {
      auto st = makeTestWorld(gd, diff);
      if (withFranklin) {
        st->setFoundingFatherOwner(Colonize::FoundingFatherId::BenjaminFranklin,
                                   0);
      }
      AITurnManager mgr;
      mgr.initializeDefaults(*st, gd);
      auto aud = mgr.openEuropeanAudience(*st, gd, 1, 0);
      aud.prompts[0].onResponse(0);
      assert(st->getNation(1).treatyCooldown[0] ==
             mgr.getBlackboard().nations[1].diplomacyWith[0].peaceLockTurns);
      return mgr.getBlackboard().nations[1].diplomacyWith[0].peaceLockTurns;
    };
    assert(checkCooldown(Colonize::Difficulty::Explorer, false) ==
           10); // 2 * (6 - 1)
    assert(checkCooldown(Colonize::Difficulty::Explorer, true) == 5); // 6 - 1
    assert(checkCooldown(Colonize::Difficulty::Viceroy, false) ==
           4); // 2 * (6 - 4)
    assert(checkCooldown(Colonize::Difficulty::Viceroy, true) == 2); // 6 - 4
  }

  // 5. King's Foreign Wars Earliest Turn (diff + 2) * turn >= 800 & Caps
  {
    auto testKingWar = [&](Colonize::Difficulty diff, int turn,
                           bool withFranklin) -> bool {
      auto st = makeTestWorld(gd, diff);
      st->getHeader().turn = static_cast<uint16_t>(turn);
      st->setPlayerControl(1, Colonize::PlayerControl::Withdrawn);
      st->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);
      st->setGold(Colonize::Nation::English, 0);
      st->setGold(Colonize::Nation::Spanish, 0);
      if (withFranklin) {
        st->setFoundingFatherOwner(Colonize::FoundingFatherId::BenjaminFranklin,
                                   0);
      }
      st->addUnit(makeUnit(0, Colonize::UnitType::Soldier,
                           Colonize::Profession::VeteranSoldier, 15, 15));
      st->addUnit(makeUnit(2, Colonize::UnitType::Soldier,
                           Colonize::Profession::VeteranSoldier, 17, 15));

      AITurnManager mgr;
      mgr.initializeDefaults(*st, gd);
      mgr.setEuropeanPersonalityById(2, "peaceful_builder", gd);
      mgr.getBlackboard().nations[2].diplomacyWith[0].firstContactDone = true;
      mgr.getBlackboard().nations[2].diplomacyWith[0].peaceLockTurns = 5;
      auto rng = std::make_unique<DeterministicRandomSource>(21);
      rng->pushRoll(0);
      mgr.setRandomSource(std::move(rng));
      auto rep = mgr.executeAITurn(*st, gd);
      if (hasDialog(rep.prompts, "KINGNEWWAR") &&
          diff == Colonize::Difficulty::Viceroy) {
        // Viceroy caps grant at (5 - 4) * 500 = 500 gold and (6 - 4) = 2
        // veterans
        assert(st->getGold(Colonize::Nation::English) <= 500);
      }
      return hasDialog(rep.prompts, "KINGNEWWAR");
    };

    assert(!testKingWar(Colonize::Difficulty::Explorer, 150,
                        false)); // 3 * 150 = 450 < 800
    assert(testKingWar(Colonize::Difficulty::Viceroy, 150,
                       false)); // 6 * 150 = 900 >= 800
    assert(!testKingWar(Colonize::Difficulty::Viceroy, 300,
                        true)); // Franklin blocks
  }

  // 6. AI Rival Independence Threshold: (8 - diff) * 10
  {
    auto testIndep = [&](Colonize::Difficulty diff) -> bool {
      auto st = makeTestWorld(gd, diff);
      for (int k = 0; k < 2; ++k) {
        auto c = makeColony(1, 12 + k * 5, 18, "FraTest", 25);
        c.rebelDividend =
            90; // 50 * 90% = 45 aiRebels (Viceroy >= 40, Discoverer < 80)
        c.rebelDivisor = 100;
        st->addColony(c);
      }
      AITurnManager mgr;
      mgr.initializeDefaults(*st, gd);
      mgr.setRandomSource(std::make_unique<DeterministicRandomSource>(1));
      auto rep = mgr.executeAITurn(*st, gd);
      return hasDialog(rep.prompts, "OTHERGRANTED");
    };

    assert(!testIndep(Colonize::Difficulty::Discoverer)); // 45 < 80
    assert(testIndep(Colonize::Difficulty::Viceroy));     // 45 >= 40
  }

  // 7. Europe Subsidy Formula (OVL13:5c8c) & Artillery Cost Cap ((10 - diff) *
  // 100, turn > 40)
  {
    auto calcSubsidyDelta = [&](Colonize::Difficulty diff, int turn,
                                uint16_t year) -> int {
      auto st = makeTestWorld(gd, diff);
      st->getHeader().turn = static_cast<uint16_t>(turn);
      st->getHeader().year = year;
      st->setPlayerControl(1, Colonize::PlayerControl::Withdrawn);
      st->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);
      st->setGold(Colonize::Nation::Spanish, 100);
      st->setRecruitCount(
          Colonize::Nation::Spanish,
          20); // Prevent dock recruit from spending subsidy on same turn
      st->addColony(makeColony(2, 12, 22, "Santo Domingo", 3));
      st->addColony(makeColony(2, 16, 22, "Isabella", 3));

      AITurnManager mgr;
      mgr.initializeDefaults(*st, gd);
      mgr.setRandomSource(std::make_unique<DeterministicRandomSource>(1));
      mgr.executeAITurn(*st, gd);
      return static_cast<int>(st->getGold(Colonize::Nation::Spanish)) - 100;
    };

    // s = 2 colonies + (1700 - 1500) / 50 = 6; year >= 1700 doubles to s = 12.
    assert(calcSubsidyDelta(Colonize::Difficulty::Viceroy, 10, 1700) ==
           0); // turn < 20 -> 0
    assert(calcSubsidyDelta(Colonize::Difficulty::Discoverer, 50, 1700) ==
           0); // 12 * 0 * 4 = 0
    assert(calcSubsidyDelta(Colonize::Difficulty::Explorer, 50, 1700) ==
           48); // 12 * 1 * 4 = 48
    assert(calcSubsidyDelta(Colonize::Difficulty::Governor, 50, 1700) ==
           216); // (12*3 * 1.5) * 4 = 216
    assert(calcSubsidyDelta(Colonize::Difficulty::Viceroy, 50, 1700) ==
           384); // (12*4 * 2) * 4 = 384

    auto didBuyArtillery = [&](Colonize::Difficulty diff, int turn,
                               uint16_t priorArtCount) -> bool {
      auto st = makeTestWorld(gd, diff);
      st->getHeader().turn = static_cast<uint16_t>(turn);
      st->getHeader().year = 1520;
      st->setPlayerControl(1, Colonize::PlayerControl::Withdrawn);
      st->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);
      st->setGold(Colonize::Nation::Spanish, 12000);
      st->setArtilleryCount(Colonize::Nation::Spanish, priorArtCount);

      AITurnManager mgr;
      mgr.initializeDefaults(*st, gd);
      mgr.setRandomSource(std::make_unique<DeterministicRandomSource>(1));
      mgr.executeAITurn(*st, gd);
      return st->getArtilleryCount(Colonize::Nation::Spanish) > priorArtCount;
    };

    assert(!didBuyArtillery(Colonize::Difficulty::Explorer, 35,
                            0)); // turn <= 40 -> blocked
    assert(!didBuyArtillery(Colonize::Difficulty::Viceroy, 50,
                            2)); // cost=700 > (10-4)*100=600 -> blocked
    assert(didBuyArtillery(Colonize::Difficulty::Discoverer, 50,
                           2)); // cost=700 <= (10-0)*100=1000 -> bought!
  }
}

void test_dos_1to1_parity(const Colonize::GameData &gd) {
  std::cout << "[Test] MS-DOS 1:1 Fidelity Pass (.SAV sync, OVL16 raids, 4x4 "
               "diplomacy, @TRADEWITH, AI9..AI12 & REF landing)..."
            << std::endl;

  // 1. Native .SAV IndianRelationsData hydration + Native-first turn order
  {
    auto st = makeTestWorld(gd);
    st->setPlayerControl(1, Colonize::PlayerControl::Withdrawn);
    st->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);
    Colonize::TribeData v{};
    v.nation = 4 + 0;
    v.x = 18;
    v.y = 18;
    v.population = 4;
    v.mission = -1;
    st->getTribes().push_back(v);
    if (auto *rel = st->getIndianRelations(0)) {
      rel->aiFlags = Colonize::kIndianAiFlagJoinedTories |
                     Colonize::kIndianAiFlagGrudge |
                     Colonize::kIndianAiFlagExtinct;
      rel->horsePool = 75;
    }

    st->addColony(makeColony(2, 14, 18, "San Juan", 2));
    NativeSystem::setAttitude(*st, 4 + 0, 2, TribalAttitude::War);
    st->addUnit(makeUnit(4 + 0, Colonize::UnitType::MountedWarrior,
                         Colonize::Profession::FreeColonist, 16, 18));
    // Place Spanish scout with goto so it also records a visible move after
    // Natives
    auto spScout = makeUnit(2, Colonize::UnitType::Scout,
                            Colonize::Profession::FreeColonist, 22, 18);
    st->addUnit(spScout);

    AITurnManager mgr;
    mgr.initializeDefaults(*st, gd);
    const auto &tAI = mgr.getBlackboard().tribes[0];
    assert(tAI.horsePool == 75);
    assert(tAI.joinedTories);
    assert(tAI.extinctNotified);
    assert(tAI.hasGrudge[0]);

    auto rep = mgr.executeAITurn(*st, gd);
    assert(!rep.visibleMoves.empty());
    assert(rep.visibleMoves.front().owner ==
           4); // Native tribe executed before European AI
  }

  // 2. Full OVL16:0eda Raids (@RAIDSTORES Muskets/Horses arming, @RAIDBURN,
  // Stockade @RAIDGOLD, alarm=0)
  {
    // 2a. @RAIDSTORES steals Muskets and clears home village alarm
    {
      auto st = makeTestWorld(gd, Colonize::Difficulty::Governor);
      for (int n = 1; n < 4; ++n)
        st->setPlayerControl(n, Colonize::PlayerControl::Withdrawn);
      st->getHeader().turn = 100;
      auto col = makeColony(0, 15, 18, "Jamestown", 5);
      col.stock[static_cast<int>(Colonize::CargoType::Muskets)] = 100;
      st->addColony(col);
      Colonize::TribeData v{};
      v.nation = 4 + 2;
      v.x = 18;
      v.y = 18;
      v.population = 5;
      v.alarm[0] = 60;
      v.mission = -1;
      st->getTribes().push_back(v);
      NativeSystem::setAttitude(*st, 4 + 2, 0, TribalAttitude::War);
      st->addUnit(makeUnit(4 + 2, Colonize::UnitType::MountedWarrior,
                           Colonize::Profession::FreeColonist, 16, 18));

      AITurnManager mgr;
      mgr.initializeDefaults(*st, gd);
      mgr.setNativePersonalityById(2, "hostile_native", gd);
      auto rng = std::make_unique<DeterministicRandomSource>(5);
      rng->pushRoll(0);  // surprise
      rng->pushRoll(12); // raidAttack >= raidDefense
      rng->pushRoll(0);  // nextInt(1, 4) -> 1 (@RAIDSTORES)
      mgr.setRandomSource(std::move(rng));
      auto rep = mgr.executeAITurn(*st, gd);
      assert(hasDialog(rep.prompts, "RAIDSTORES"));
      assert(st->getColonies()[0]
                 .stock[static_cast<int>(Colonize::CargoType::Muskets)] < 100);
      assert(st->getIndianRelations(2)->armedBraves >= 1);
      assert(st->getTribes()[0].alarm[0] == 0);
    }

    // 2b. @RAIDGOLD scales inversely with Stockade protection
    auto runGoldRaid = [&](bool withStockade) -> int {
      auto st = makeTestWorld(gd, Colonize::Difficulty::Governor);
      for (int n = 1; n < 4; ++n)
        st->setPlayerControl(n, Colonize::PlayerControl::Withdrawn);
      st->getHeader().turn = 100;
      st->setGold(Colonize::Nation::English, 1000);
      auto col = makeColony(0, 15, 18, "Jamestown", 5);
      if (withStockade)
        col.buildings.stockade = 1;
      st->addColony(col);
      Colonize::TribeData v{};
      v.nation = 4 + 2;
      v.x = 18;
      v.y = 18;
      v.population = 5;
      v.mission = -1;
      st->getTribes().push_back(v);
      NativeSystem::setAttitude(*st, 4 + 2, 0, TribalAttitude::War);
      st->addUnit(makeUnit(4 + 2, Colonize::UnitType::MountedWarrior,
                           Colonize::Profession::FreeColonist, 16, 18));

      AITurnManager mgr;
      mgr.initializeDefaults(*st, gd);
      mgr.setNativePersonalityById(2, "hostile_native", gd);
      auto rng = std::make_unique<DeterministicRandomSource>(5);
      rng->pushRoll(0);   // surprise
      rng->pushRoll(12);  // raidAttack >= raidDefense
      rng->pushRoll(3);   // nextInt(1, 4) -> 4 (@RAIDGOLD)
      rng->pushRoll(700); // Scales cleanly with upper ceiling (750 vs 378)
      mgr.setRandomSource(std::move(rng));
      auto rep = mgr.executeAITurn(*st, gd);
      assert(hasDialog(rep.prompts, "RAIDGOLD"));
      return 1000 - static_cast<int>(st->getGold(Colonize::Nation::English));
    };
    assert(runGoldRaid(false) > runGoldRaid(true));
  }

  // 3. 4x4 Bilateral Diplomacy Isolation, AI-vs-AI 3-Turn Tick, Sequential
  // Grievances, & Audience Options 1/2/3
  {
    auto st = makeTestWorld(gd, Colonize::Difficulty::Governor);
    CombatSystem::setWar(*st, 2, 3, true);
    assert(CombatSystem::isAtWar(*st, 2, 3));
    assert(!CombatSystem::isAtWar(*st, 0, 2));
    assert(!CombatSystem::isAtWar(*st, 0, 3));
    CombatSystem::setPeaceTreaty(*st, 1, 2, true);
    assert(CombatSystem::hasPeaceTreaty(*st, 1, 2));
    CombatSystem::setPeaceTreaty(*st, 1, 2, false);
    assert(!CombatSystem::hasPeaceTreaty(*st, 1, 2));
    assert(!CombatSystem::isAtWar(*st, 1, 2));

    // 3a. AI-vs-AI 3-turn tick: @SIGNTREATY -> @CANCELPEACE -> @DECLAREWAR
    st->getHeader().turn = 3; // (1 + 2 + 3) % 3 == 0
    st->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);
    st->setGold(Colonize::Nation::French, 0);
    st->setGold(Colonize::Nation::Spanish, 0);
    st->addColony(makeColony(1, 18, 18, "Quebec", 4));
    st->addColony(makeColony(2, 26, 26, "Havana", 2));
    for (int k = 0; k < 4; ++k) {
      st->addUnit(makeUnit(1, Colonize::UnitType::Dragoon,
                           Colonize::Profession::VeteranDragoon, 18, 19));
    }
    CombatSystem::setWar(*st, 1, 2, true);
    AITurnManager mgr;
    mgr.initializeDefaults(*st, gd);
    mgr.getBlackboard().nations[1].diplomacyWith[2].peaceLockTurns = 0;
    mgr.getBlackboard().nations[2].diplomacyWith[1].peaceLockTurns = 0;
    auto rng = std::make_unique<DeterministicRandomSource>(9);
    rng->pushRoll(0); // chance(25) -> sign treaty
    mgr.setRandomSource(std::move(rng));
    auto rSign = mgr.executeAITurn(*st, gd);
    assert(hasDialog(rSign.prompts, "SIGNTREATY"));
    assert(!CombatSystem::isAtWar(*st, 1, 2));
    assert(CombatSystem::hasPeaceTreaty(*st, 1, 2));

    // Turn 6 with cleared cooldown -> French strength overwhelms Spain ->
    // @CANCELPEACE without war
    st->getHeader().turn = 6;
    mgr.getBlackboard().nations[1].diplomacyWith[2].peaceLockTurns = 0;
    mgr.getBlackboard().nations[2].diplomacyWith[1].peaceLockTurns = 0;
    auto rng2 = std::make_unique<DeterministicRandomSource>(9);
    rng2->pushRoll(0); // chance(20) -> cancel treaty
    mgr.setRandomSource(std::move(rng2));
    auto rCancel = mgr.executeAITurn(*st, gd);
    assert(hasDialog(rCancel.prompts, "CANCELPEACE"));
    assert(!CombatSystem::hasPeaceTreaty(*st, 1, 2));
    assert(!CombatSystem::isAtWar(*st, 1, 2));

    // Turn 9 with cleared cooldown -> @DECLAREWAR between France and Spain
    st->getHeader().turn = 9;
    mgr.getBlackboard().nations[1].diplomacyWith[2].peaceLockTurns = 0;
    mgr.getBlackboard().nations[2].diplomacyWith[1].peaceLockTurns = 0;
    auto rng3 = std::make_unique<DeterministicRandomSource>(9);
    rng3->pushRoll(0); // chance(20) -> declare war
    mgr.setRandomSource(std::move(rng3));
    auto rWar = mgr.executeAITurn(*st, gd);
    assert(hasDialog(rWar.prompts, "DECLAREWAR"));
    assert(CombatSystem::isAtWar(*st, 1, 2));
    assert(!CombatSystem::isAtWar(*st, 0, 1));
  }

  // 3b. Sequential grievances (@PIRACY, @SIEGES, @APOSTATES) & Audience Options
  // 1/2/3
  {
    auto st = makeTestWorld(gd, Colonize::Difficulty::Governor);
    st->getHeader().turn = 100;
    st->setPlayerControl(2, Colonize::PlayerControl::Withdrawn);
    st->setPlayerControl(3, Colonize::PlayerControl::AI);
    st->setGold(Colonize::Nation::French, 0);
    st->setGold(Colonize::Nation::Dutch, 0);
    st->addColony(
        makeColony(1, 10, 18, "Quebec", 3)); // Coastal (x=10 next to x=9 ocean)
    int privIdx =
        st->addUnit(makeUnit(0, Colonize::UnitType::Privateer,
                             Colonize::Profession::FreeColonist, 9, 18));

    AITurnManager mgr;
    mgr.initializeDefaults(*st, gd);
    mgr.getBlackboard().nations[1].diplomacyWith[0].firstContactDone = true;
    mgr.getBlackboard().nations[1].diplomacyWith[0].peaceLockTurns = 0;
    mgr.getBlackboard().nations[3].diplomacyWith[0].firstContactDone = false;

    // @PIRACY -> opt 1 withdraws Privateer to Europe
    {
      auto rng = std::make_unique<DeterministicRandomSource>(11);
      rng->pushRoll(0);
      mgr.setRandomSource(std::move(rng));
      auto rep = mgr.executeAITurn(*st, gd);
      assert(hasDialog(rep.prompts, "PIRACY"));
      for (const auto &pr : rep.prompts) {
        if (pr.dialogName == "PIRACY")
          pr.onResponse(1);
      }
      assert(st->getUnit(privIdx)->getEuropeTransitState() ==
             Colonize::EuropeTransitState::InEurope);
    }

    // @SIEGES -> opt 1 withdraws besieging Soldier to Europe
    int soldIdx =
        st->addUnit(makeUnit(0, Colonize::UnitType::Soldier,
                             Colonize::Profession::VeteranSoldier, 11, 18));
    mgr.getBlackboard().nations[1].diplomacyWith[0].peaceLockTurns = 0;
    {
      auto rng = std::make_unique<DeterministicRandomSource>(11);
      rng->pushRoll(0);
      mgr.setRandomSource(std::move(rng));
      auto rep = mgr.executeAITurn(*st, gd);
      assert(hasDialog(rep.prompts, "SIEGES"));
      for (const auto &pr : rep.prompts) {
        if (pr.dialogName == "SIEGES")
          pr.onResponse(1);
      }
      assert(st->getUnit(soldIdx)->getEuropeTransitState() ==
             Colonize::EuropeTransitState::InEurope);
    }

    // @APOSTATES -> opt 1 breaks treaty with Dutch (3) and joins war
    CombatSystem::setWar(*st, 1, 3, true);
    CombatSystem::setPeaceTreaty(*st, 0, 3, true);
    mgr.getBlackboard().nations[1].diplomacyWith[0].peaceLockTurns = 0;
    {
      auto rng = std::make_unique<DeterministicRandomSource>(11);
      rng->pushRoll(0);
      mgr.setRandomSource(std::move(rng));
      auto rep = mgr.executeAITurn(*st, gd);
      assert(hasDialog(rep.prompts, "APOSTATES"));
      for (const auto &pr : rep.prompts) {
        if (pr.dialogName == "APOSTATES")
          pr.onResponse(1);
      }
      assert(!CombatSystem::hasPeaceTreaty(*st, 0, 3));
      assert(CombatSystem::isAtWar(*st, 0, 3));
    }

    // Peace Menu Option 1 (@NOTHINGWITHDRAW vs @WITHDRAW) & Option 2 (@GIFTS) &
    // Option 3 (@SMITEEUROPE / @UNFORTUNATE)
    st->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);
    st->setPlayerControl(2, Colonize::PlayerControl::AI);
    st->addColony(makeColony(0, 15, 18, "Jamestown", 3));
    auto audNothing = mgr.openEuropeanAudience(*st, gd, 1, 0);
    audNothing.prompts[0].onResponse(1);
    assert(mgr.getBlackboard().nations[1].diplomacyWith[0].lastOutcomeDialog ==
           "NOTHINGWITHDRAW");

    int frSolIdx =
        st->addUnit(makeUnit(1, Colonize::UnitType::Soldier,
                             Colonize::Profession::FreeColonist, 16, 18));
    auto audWithdraw = mgr.openEuropeanAudience(*st, gd, 1, 0);
    audWithdraw.prompts[0].onResponse(1);
    assert(mgr.getBlackboard().nations[1].diplomacyWith[0].lastOutcomeDialog ==
           "WITHDRAW");
    assert(st->getUnit(frSolIdx)->getEuropeTransitState() ==
           Colonize::EuropeTransitState::InEurope);

    // Option 2: human stronger -> AI pays @GIFTS
    st->setGold(Colonize::Nation::English, 100);
    st->setGold(Colonize::Nation::French, 500);
    st->addUnit(makeUnit(0, Colonize::UnitType::Soldier,
                         Colonize::Profession::FreeColonist, 14, 14));
    st->addUnit(makeUnit(0, Colonize::UnitType::Soldier,
                         Colonize::Profession::FreeColonist, 14, 14));
    mgr.getBlackboard().nations[0].continents.clear();
    mgr.getBlackboard().nations[0].continents.push_back(
        ContinentSummary{0, ContinentPosture::Aggressive, 1, 2, 10});
    mgr.getBlackboard().nations[1].continents.clear();
    mgr.getBlackboard().nations[1].continents.push_back(
        ContinentSummary{0, ContinentPosture::Defensive, 1, 0, 0});
    auto audGift = mgr.openEuropeanAudience(*st, gd, 1, 0);
    audGift.prompts[0].onResponse(2);
    assert(mgr.getBlackboard().nations[1].diplomacyWith[0].lastOutcomeDialog ==
           "GIFTS");
    assert(st->getGold(Colonize::Nation::English) > 100);

    // Option 3: broken treasury -> @UNFORTUNATE; sufficient treasury ->
    // @SMITEEUROPE + war on Spain (2)
    mgr.getBlackboard().nations[1].diplomacyWith[2].firstContactDone = true;
    st->addColony(makeColony(2, 22, 22, "Havana", 2));
    st->setGold(Colonize::Nation::English, 100);
    auto audPoor = mgr.openEuropeanAudience(*st, gd, 1, 0);
    audPoor.prompts[0].onResponse(3);
    assert(mgr.getBlackboard().nations[1].diplomacyWith[0].lastOutcomeDialog ==
           "UNFORTUNATE");

    st->setGold(Colonize::Nation::English, 2000);
    auto audMerc = mgr.openEuropeanAudience(*st, gd, 1, 0);
    audMerc.prompts[0].onResponse(3);
    assert(mgr.getBlackboard().nations[1].diplomacyWith[0].lastOutcomeDialog ==
           "SMITEEUROPE");
    assert(CombatSystem::isAtWar(*st, 1, 2));
    assert(st->getGold(Colonize::Nation::English) < 2000);
  }

  // 4. @SCOUTCOLONY Opt 1 Infiltration Capture / Reveal & Revolution Guards
  {
    auto st = makeTestWorld(gd);
    st->addColony(makeColony(1, 20, 18, "Montreal", 3));
    int scout1 =
        st->addUnit(makeUnit(0, Colonize::UnitType::Scout,
                             Colonize::Profession::FreeColonist, 19, 18));

    AITurnManager mgr;
    mgr.initializeDefaults(*st, gd);

    // Captured scout: fort=0 -> threshold 12, roll 4 -> nextInt(1,36)=5 <= 12
    {
      auto rng = std::make_unique<DeterministicRandomSource>(3);
      rng->pushRoll(4);
      mgr.setRandomSource(std::move(rng));
      auto rep = mgr.handleScoutColonyEntry(*st, gd, scout1, 0);
      assert(!rep.prompts.empty());
      size_t beforeCount = st->getUnits().size();
      rep.prompts[0].onResponse(1);
      assert(st->getUnits().size() < beforeCount ||
             st->getUnit(scout1) == nullptr);
      assert(st->getColonies()[0]
                 .stock[static_cast<int>(Colonize::CargoType::Horses)] == 50);
      assert(
          mgr.getBlackboard().nations[1].diplomacyWith[0].lastOutcomeDialog ==
          "LOSTOURSCOUTS");
    }

    // Successful infiltration: roll 24 -> nextInt(1,36)=25 > 12 -> reveals 3x3
    // around (20, 18)
    int scout2 =
        st->addUnit(makeUnit(0, Colonize::UnitType::Scout,
                             Colonize::Profession::SeasonedScout, 19, 18));
    {
      auto rng = std::make_unique<DeterministicRandomSource>(3);
      rng->pushRoll(24);
      mgr.setRandomSource(std::move(rng));
      auto rep = mgr.handleScoutColonyEntry(*st, gd, scout2, 0);
      rep.prompts[0].onResponse(1);
      assert(
          mgr.getBlackboard().nations[1].diplomacyWith[0].lastOutcomeDialog.empty());
      assert(st->getColonies()[0].seenPopulation[0] == 3);
      assert(st->getColonies()[0].seenFortLevel[0] == 0);
      assert(FogOfWarSystem::isTileVisible(*st, 0, 19, 17));
      assert(FogOfWarSystem::isTileVisible(*st, 0, 21, 19));
    }

    // During Revolution -> @NOMAYORSDURINGREV (opt 0) & @NOWARSDURINGREV (opt
    // 2)
    st->setRevolution(true);
    auto revRep = mgr.handleScoutColonyEntry(*st, gd, scout2, 0);
    revRep.prompts[0].onResponse(0);
    assert(mgr.getBlackboard().nations[1].diplomacyWith[0].lastOutcomeDialog ==
           "NOMAYORSDURINGREV");
    revRep.prompts[0].onResponse(2);
    assert(mgr.getBlackboard().nations[1].diplomacyWith[0].lastOutcomeDialog ==
           "NOWARSDURINGREV");
    assert(!CombatSystem::isAtWar(*st, 0, 1));
  }

  // 5. @TRADEMERCANTILISM & Jan de Witt @TRADEWITH (Barter & Cash)
  {
    auto st = makeTestWorld(gd);
    int colIdx = st->addColony(makeColony(1, 20, 18, "Montreal", 3));
    st->getColonies()[colIdx]
        .stock[static_cast<int>(Colonize::CargoType::Rum)] = 50;

    auto wag = makeUnit(0, Colonize::UnitType::WagonTrain,
                        Colonize::Profession::FreeColonist, 19, 18);
    wag.setCargoItem(0, static_cast<uint8_t>(Colonize::CargoType::Coats));
    wag.cargoHold[0] = 100;
    wag.holdsOccupied = 1;
    int wagIdx = st->addUnit(wag);
    MovementSystem::recalculateHoldsOccupied(*st, gd, wagIdx);

    AITurnManager mgr;
    mgr.initializeDefaults(*st, gd);
    mgr.getBlackboard().nations[1].diplomacyWith[0].firstContactDone = true;

    // Without Jan de Witt -> @TRADEMERCANTILISM
    auto rMerc = mgr.handleMerchantColonyEntry(*st, gd, wagIdx, colIdx);
    assert(hasDialog(rMerc.prompts, "TRADEMERCANTILISM"));

    // With Jan de Witt: surplus coats already saturated -> @TRADENOWANT
    st->setFoundingFatherOwner(Colonize::FoundingFatherId::JanDeWitt, 0);
    st->getColonies()[colIdx]
        .stock[static_cast<int>(Colonize::CargoType::Coats)] = 150;
    auto rNoWant = mgr.handleMerchantColonyEntry(*st, gd, wagIdx, colIdx);
    assert(hasDialog(rNoWant.prompts, "TRADENOWANT"));

    // Reset saturation -> @TRADEWITH barter (opt 0), then reload and test cash
    // (opt 1)
    st->getColonies()[colIdx]
        .stock[static_cast<int>(Colonize::CargoType::Coats)] = 0;
    auto rTrade = mgr.handleMerchantColonyEntry(*st, gd, wagIdx, colIdx);
    assert(hasDialog(rTrade.prompts, "TRADEWITH"));
    rTrade.prompts[0].onResponse(0);
    assert(st->getColonies()[colIdx]
               .stock[static_cast<int>(Colonize::CargoType::Coats)] == 100);
    assert(st->getColonies()[colIdx]
               .stock[static_cast<int>(Colonize::CargoType::Rum)] == 0);
    assert(st->getUnit(wagIdx)->getCargoItem(0) ==
           static_cast<uint8_t>(Colonize::CargoType::Rum));
    assert(st->getUnit(wagIdx)->cargoHold[0] == 50);

    st->getColonies()[colIdx]
        .stock[static_cast<int>(Colonize::CargoType::Tobacco)] = 40;
    st->getUnit(wagIdx)->moves = 0;
    st->getUnit(wagIdx)->setCargoItem(
        0, static_cast<uint8_t>(Colonize::CargoType::Furs));
    st->getUnit(wagIdx)->cargoHold[0] = 50;
    st->getUnit(wagIdx)->holdsOccupied = 1;
    MovementSystem::recalculateHoldsOccupied(*st, gd, wagIdx);
    st->setGold(Colonize::Nation::French, 2000);
    uint32_t beforeFrenchGold = st->getGold(Colonize::Nation::French);
    uint32_t beforeGold = st->getGold(Colonize::Nation::English);
    auto rCash = mgr.handleMerchantColonyEntry(*st, gd, wagIdx, colIdx);
    assert(hasDialog(rCash.prompts, "TRADEWITH"));
    rCash.prompts[0].onResponse(1);
    assert(st->getGold(Colonize::Nation::English) > beforeGold);
    assert(st->getGold(Colonize::Nation::French) < beforeFrenchGold);
    assert(st->getUnit(wagIdx)->holdsOccupied == 0);

    // Empty merchant -> @TRADENOCARGO
    auto rEmpty = mgr.handleMerchantColonyEntry(*st, gd, wagIdx, colIdx);
    assert(hasDialog(rEmpty.prompts, "TRADENOCARGO"));
  }

  // 6. Europe Reserves, Uncapped Subsidy, Turn 50+7 Missionary, AI9 Retreat,
  // Wagon, Treasure, Missionary, REF Disembark
  {
    // 6a-i. Uncapped Crown Subsidy above 10,000 gold (removed artificial cap)
    {
      auto st = makeTestWorld(gd, Colonize::Difficulty::Explorer);
      st->getHeader().turn = 50;
      st->getHeader().year = 1700;
      st->setPlayerControl(1, Colonize::PlayerControl::Withdrawn);
      st->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);
      st->setGold(Colonize::Nation::Spanish, 15000);
      st->setRecruitCount(Colonize::Nation::Spanish, 20);
      st->setArtilleryCount(Colonize::Nation::Spanish, 10);
      st->addColony(makeColony(2, 12, 22, "Santo Domingo", 3));
      st->addColony(makeColony(2, 16, 22, "Isabella", 3));
      st->addUnit(makeUnit(2, Colonize::UnitType::Merchantman,
                           Colonize::Profession::FreeColonist, 5, 20));
      st->addUnit(makeUnit(2, Colonize::UnitType::Merchantman,
                           Colonize::Profession::FreeColonist, 6, 20));
      st->addUnit(makeUnit(2, Colonize::UnitType::Frigate,
                           Colonize::Profession::FreeColonist, 7, 20));
      st->addUnit(makeUnit(2, Colonize::UnitType::Frigate,
                           Colonize::Profession::FreeColonist, 8, 20));
      for (int d = 0; d < 2; ++d) {
        auto dockU = makeUnit(2, Colonize::UnitType::Colonist,
                              Colonize::Profession::FreeColonist, 0, 0);
        dockU.setEuropeTransitState(Colonize::EuropeTransitState::InEurope, 2);
        st->addUnit(dockU);
      }

      AITurnManager mgr;
      mgr.initializeDefaults(*st, gd);
      NullAIEventSink nullSink;
      AITurnReport rep;
      DeterministicRandomSource rng(1);
      AIContext ctx{*st, gd, mgr.getBlackboard(), rng, nullSink, rep};
      ClassicEuropeLogistics log;
      log.manageEuropeAndSubsidies(ctx, 2, *mgr.getEuropeanPersonality(2));
      assert(st->getGold(Colonize::Nation::Spanish) ==
             15048); // s=12, multiplier=1, *4 -> +48 above 15000!
    }

    // 6a-ii. Europe Muskets/Horses reserves & post-turn-50 every-7-turns
    // Missionary
    auto st = makeTestWorld(gd, Colonize::Difficulty::Explorer);
    st->getHeader().turn = 56; // >= 50 and 56 % 7 == 0
    st->getHeader().year = 1700;
    st->setPlayerControl(1, Colonize::PlayerControl::Withdrawn);
    st->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);
    st->setGold(Colonize::Nation::Spanish, 15000);
    st->addColony(makeColony(2, 12, 22, "Santo Domingo", 3));
    st->addColony(makeColony(2, 16, 22, "Isabella", 3));
    Colonize::TribeData uv{};
    uv.nation = 4 + 0;
    uv.x = 25;
    uv.y = 25;
    uv.population = 4;
    uv.mission = -1;
    st->getTribes().push_back(uv);

    auto gal = makeUnit(2, Colonize::UnitType::Galleon,
                        Colonize::Profession::FreeColonist, 0, 0);
    gal.setEuropeTransitState(Colonize::EuropeTransitState::InEurope, 2);
    gal.setCargoItem(0, static_cast<uint8_t>(Colonize::CargoType::Muskets));
    gal.cargoHold[0] = 100; // 2 batches -> reserve
    gal.setCargoItem(1, static_cast<uint8_t>(Colonize::CargoType::Horses));
    gal.cargoHold[1] = 50; // 50 horses -> reserve
    gal.holdsOccupied = 2;
    int galIdx = st->addUnit(gal);
    MovementSystem::recalculateHoldsOccupied(*st, gd, galIdx);

    AITurnManager mgr;
    mgr.initializeDefaults(*st, gd);
    mgr.setRandomSource(std::make_unique<DeterministicRandomSource>(42));
    mgr.executeAITurn(*st, gd);
    bool sawDragoon = false, sawMissionary = false;
    for (const auto &u : st->getUnits()) {
      if (u.owner == 2 &&
          u.type == static_cast<uint8_t>(Colonize::UnitType::Dragoon))
        sawDragoon = true;
      if (u.owner == 2 &&
          u.type == static_cast<uint8_t>(Colonize::UnitType::Missionary))
        sawMissionary = true;
    }
    assert(sawDragoon);
    assert(sawMissionary);
    assert(mgr.getBlackboard().nations[2].europeMusketsReserve == 1);
    assert(mgr.getBlackboard().nations[2].europeHorsesReserve == 0);
    assert(st->getNation(2).aiEuropeMusketsReserve == 1);
    assert(st->getNation(2).aiEuropeHorsesReserve == 0);
  }

  // 6b. Damaged Ship Retreat (AI9), Wagon Haulage (AI17), Treasure Liquidation
  // (AI9), Missionary (AI16), REF Landing
  {
    auto st = makeTestWorld(gd);
    st->setPlayerControl(1, Colonize::PlayerControl::Withdrawn);
    st->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);
    st->setGold(Colonize::Nation::Spanish, 100);
    st->setRecruitCount(Colonize::Nation::Spanish,
                        20); // Prevent dock spend altering Treasure gold assert
    st->addColony(makeColony(0, 10, 14, "Jamestown",
                             2)); // Rebel coastal colony for REF landing
    auto portCol =
        makeColony(2, 10, 22, "PortRoyal", 3);          // Coastal Spanish port
    Colony::applyBuildingUpgrade(portCol.buildings, 7); // Drydock
    st->addColony(portCol);

    auto inlCol = makeColony(2, 16, 22, "InlandMine", 3);
    inlCol.stock[static_cast<int>(Colonize::CargoType::Tobacco)] = 60;
    st->addColony(inlCol);

    Colonize::TribeData v{};
    v.nation = 4 + 3;
    v.x = 20;
    v.y = 22;
    v.population = 4;
    v.mission = -1;
    st->getTribes().push_back(v);

    auto frig = makeUnit(2, Colonize::UnitType::Frigate,
                         Colonize::Profession::FreeColonist, 6, 22);
    frig.setDamaged(true);
    int frigIdx = st->addUnit(frig);

    int wagIdx =
        st->addUnit(makeUnit(2, Colonize::UnitType::WagonTrain,
                             Colonize::Profession::FreeColonist, 16, 22));
    auto tr = makeUnit(2, Colonize::UnitType::Treasure,
                       Colonize::Profession::FreeColonist, 10, 22);
    tr.profession = 8; // 800 gold
    int trIdx = st->addUnit(tr);
    int missIdx =
        st->addUnit(makeUnit(2, Colonize::UnitType::Missionary,
                             Colonize::Profession::JesuitMissionary, 19, 22));

    // REF Man-O-War with boarded ToryRegular outside rebel port (9, 14) ->
    // coast (10, 14) / landing tile
    st->setRevolution(true);
    auto refShip = makeUnit(4, Colonize::UnitType::ManOWar,
                            Colonize::Profession::FreeColonist, 7, 14);
    refShip.royalFlags = 1;
    int refShipIdx = st->addUnit(refShip);
    int toryIdx =
        st->addUnit(makeUnit(4, Colonize::UnitType::ToryRegular,
                             Colonize::Profession::VeteranSoldier, 7, 14));
    st->getUnits()[toryIdx].royalFlags = 1;
    MovementSystem::boardUnitOntoShip(*st, gd, toryIdx, refShipIdx);
    (void)trIdx;
    (void)missIdx;

    uint32_t beforeSpanishGold = st->getGold(Colonize::Nation::Spanish);
    AITurnManager mgr;
    mgr.initializeDefaults(*st, gd);
    mgr.setRandomSource(std::make_unique<DeterministicRandomSource>(42));
    mgr.executeAITurn(*st, gd);

    assert(st->getUnit(frigIdx)->x >
           6); // Damaged Frigate headed east toward Drydock
    assert(st->getUnit(wagIdx)->holdsOccupied >
           0); // Wagon loaded Tobacco and departed west
    assert(st->getUnit(wagIdx)->x < 16);
    assert(st->getGold(Colonize::Nation::Spanish) >=
           beforeSpanishGold + 800); // Treasure cashed in
    assert((st->getTribes()[0].mission & 0x0F) == 2 &&
           (st->getTribes()[0].mission & 0x10) !=
               0); // Jesuit Missionary established Jesuit mission on village
    // Disembark check: ToryRegular should be unboarded on passable shore near
    // rebel colony
    bool foundDisembarkedTory = false;
    for (const auto &u : st->getUnits()) {
      if (u.type == static_cast<uint8_t>(Colonize::UnitType::ToryRegular) &&
          !MovementSystem::isWaterTile(*st, u.x, u.y)) {
        foundDisembarkedTory = true;
      }
    }
    assert(foundDisembarkedTory);
  }
}

void test_dos_save_persistence_wiring(const Colonize::GameData &gd) {
  // 1. Viewport, Zoom, Founding Father bitmap, Market Volume &
  // homeSettlementIdx round-trip
  {
    auto st = makeTestWorld(gd);
    st->setViewport(21, 33);
    st->setZoomLevel(2);
    assert(st->getOther().nationViewport[0].viewportX == 21);
    assert(st->getOther().nationViewport[0].viewportY == 33);
    assert(st->getOther().nationViewport[0].zoomLevel == 2);
    assert(st->getStuff().zoomLevel == 2);

    st->setFoundingFatherOwner(Colonize::FoundingFatherId::BenjaminFranklin, 0);
    const int bfIdx =
        static_cast<int>(Colonize::FoundingFatherId::BenjaminFranklin);
    assert((st->getNation(0).foundingFatherBitmap[bfIdx / 8] &
            (1u << (bfIdx % 8))) != 0);

    st->addColony(makeColony(0, 12, 12, "Jamestown", 3));
    st->addColony(makeColony(0, 16, 16, "Plymouth", 3));
    auto u0 = makeUnit(0, Colonize::UnitType::Colonist,
                       Colonize::Profession::FreeColonist, 0, 0);
    u0.setEuropeTransitState(Colonize::EuropeTransitState::InEurope, 0);
    u0.homeSettlementIdx = 0;
    int u0Idx = st->addUnit(u0);

    auto u1 = makeUnit(0, Colonize::UnitType::Colonist,
                       Colonize::Profession::FreeColonist, 0, 0);
    u1.setEuropeTransitState(Colonize::EuropeTransitState::InEurope, 0);
    u1.homeSettlementIdx = 1;
    int u1Idx = st->addUnit(u1);

    st->removeColony(0);
    assert(st->getUnit(u0Idx)->homeSettlementIdx == -1);
    assert(st->getUnit(u1Idx)->homeSettlementIdx == 0);

    TradeRouteSystem::applyMarketVolumeDrift(*st, gd, Colonize::Nation::English,
                                             Colonize::CargoType::Sugar, 42);
    assert(st->getEuropeMarketVolume(
               static_cast<int>(Colonize::CargoType::Sugar)) == 42);
    assert(st->getHeader().europeMarketVolume[static_cast<int>(
               Colonize::CargoType::Sugar)] == 42);

    auto saved = st->toSaveGame();
    auto reloaded = GameState::loadFromSaveGame(saved);
    assert(reloaded != nullptr);
    assert(reloaded->getOther().nationViewport[0].viewportX == 21);
    assert(reloaded->getOther().nationViewport[0].viewportY == 33);
    assert(reloaded->getOther().nationViewport[0].zoomLevel == 2);
    assert(reloaded->getStuff().zoomLevel == 2);
    assert(reloaded->getFoundingFatherOwner(
               Colonize::FoundingFatherId::BenjaminFranklin) == 0);
    assert((reloaded->getNation(0).foundingFatherBitmap[bfIdx / 8] &
            (1u << (bfIdx % 8))) != 0);
    assert(reloaded->getEuropeMarketVolume(
               static_cast<int>(Colonize::CargoType::Sugar)) == 42);
    assert(reloaded->getUnit(u1Idx)->homeSettlementIdx == 0);
  }

  // 2. AI blackboard hydration, per-nation alarm isolation & lost city
  // discovery flags
  {
    auto st = makeTestWorld(gd);
    st->getNation(1).treatyCooldown[0] = 6;
    st->getNation(2).aiEuropeMusketsReserve = 2;
    st->getNation(2).aiEuropeHorsesReserve = 1;
    st->getHeader().kingRefNation = 2;

    Colonize::TribeData v{};
    v.nation = 4 + 2; // Maya
    v.x = 20;
    v.y = 20;
    v.population = 4;
    v.setAlarm(0, 55);
    v.setAlarm(3, 12);
    st->getTribes().push_back(v);

    AITurnManager mgr;
    mgr.initializeDefaults(*st, gd);
    assert(mgr.getBlackboard().nations[1].diplomacyWith[0].peaceLockTurns == 6);
    assert(mgr.getBlackboard().nations[2].europeMusketsReserve == 2);
    assert(mgr.getBlackboard().nations[2].europeHorsesReserve == 1);
    assert(mgr.getBlackboard().nations[0].spanishSuccessionHandled);
    assert(mgr.getBlackboard().tribes[2].alarmTowardNation[0] == 55);
    assert(mgr.getBlackboard().tribes[2].alarmTowardNation[3] == 12);

    NativeSystem::applyPocahontas(*st);
    assert(st->getTribes()[0].alarm[0] == 0);
    assert(st->getTribes()[0].alarm[3] == 0);

    ExplorationSystem::escalateIndianAlarm(*st, 0, 10, 20, 20);
    assert(st->getTribes()[0].alarm[0] >= 1);
    assert(st->getTribes()[0].alarm[3] == 0);

    int rx = -1, ry = -1;
    for (int y = 10; y <= 26 && rx < 0; ++y) {
      for (int x = 10; x <= 26 && rx < 0; ++x) {
        if (ExplorationSystem::hasRumorAt(*st, x, y)) {
          rx = x;
          ry = y;
        }
      }
    }
    assert(rx >= 0 && ry >= 0);
    int scoutIdx =
        st->addUnit(makeUnit(0, Colonize::UnitType::Scout,
                             Colonize::Profession::SeasonedScout, rx, ry));
    ExplorationSystem::resolveRumor(*st, gd, scoutIdx, rx, ry, 3);
    assert((st->getPlayer(0).discoveryFlags & Colonize::kPlayerFlagLostCity) !=
           0);

    auto saved = st->toSaveGame();
    auto rt = GameState::loadFromSaveGame(saved);
    assert(rt != nullptr);
    assert(rt->getHeader().kingRefNation == 2);
    assert(rt->getNation(1).treatyCooldown[0] == 6);
    assert(rt->getNation(2).aiEuropeMusketsReserve == 2);
    assert(rt->getNation(2).aiEuropeHorsesReserve == 1);
    assert((rt->getPlayer(0).discoveryFlags & Colonize::kPlayerFlagLostCity) !=
           0);
  }
}


struct StubNativeControllerOnly final : public INativeTribeController {
  void executeNativeTurn(AIContext &, int,
                         const INativePersonality &) override {}
};

void test_regression_guardrails_round2(const Colonize::GameData &gd) {
  std::cout << "[Test] Regression guardrails (native controller swap, Europe multi-hold/boarding, RAIDBURN, Pioneer/Garrison)..."
            << std::endl;

  // Reg 2: AITurnManager::setNativeController with non-diplomacy controller + handleChiefAudience
  {
    auto st = makeTestWorld(gd);
    Colonize::TribeData v{};
    v.nation = 4 + 2;
    v.x = 18;
    v.y = 18;
    v.population = 3;
    st->getTribes().push_back(v);
    int scoutIdx = st->addUnit(makeUnit(0, Colonize::UnitType::Scout,
                                        Colonize::Profession::FreeColonist, 17, 18));

    AITurnManager mgr;
    mgr.initializeDefaults(*st, gd);
    mgr.setNativeController(std::make_unique<StubNativeControllerOnly>());
    auto rValid = mgr.handleChiefAudience(*st, gd, scoutIdx, 0);
    auto rOob = mgr.handleChiefAudience(*st, gd, scoutIdx, 99);
    assert(!rValid.prompts.empty());
    assert(rOob.prompts.empty());
  }

  // Reg 5: ClassicEuropeLogistics descending multi-hold liquidation + dock boarding & BoundForAmerica
  {
    auto st = makeTestWorld(gd, Colonize::Difficulty::Explorer);
    st->getHeader().turn = 5;
    st->setPlayerControl(1, Colonize::PlayerControl::Withdrawn);
    st->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);
    st->addColony(makeColony(2, 10, 22, "PortRoyal", 3));
    st->setGold(Colonize::Nation::Spanish, 500);
    st->setRecruitCount(Colonize::Nation::Spanish, 20);

    auto ship = makeUnit(2, Colonize::UnitType::Merchantman,
                         Colonize::Profession::FreeColonist, 0, 0);
    ship.setEuropeTransitState(Colonize::EuropeTransitState::InEurope, 2);
    ship.setCargoItem(0, static_cast<uint8_t>(Colonize::CargoType::Sugar));
    ship.cargoHold[0] = 50;
    ship.setCargoItem(1, static_cast<uint8_t>(Colonize::CargoType::Tobacco));
    ship.cargoHold[1] = 40;
    ship.setCargoItem(2, static_cast<uint8_t>(Colonize::CargoType::Cotton));
    ship.cargoHold[2] = 30;
    ship.holdsOccupied = 3;
    int shipIdx = st->addUnit(ship);

    std::vector<int> dockIds;
    for (int k = 0; k < 2; ++k) {
      auto colUnit = makeUnit(2, Colonize::UnitType::Colonist,
                              Colonize::Profession::FreeColonist, 0, 0);
      colUnit.setEuropeTransitState(Colonize::EuropeTransitState::InEurope, 2);
      dockIds.push_back(st->addUnit(colUnit));
    }

    AITurnManager mgr;
    mgr.initializeDefaults(*st, gd);
    NullAIEventSink nullSink;
    AITurnReport rep;
    DeterministicRandomSource rng(1);
    AIContext ctx{*st, gd, mgr.getBlackboard(), rng, nullSink, rep};
    ClassicEuropeLogistics log;
    log.manageEuropeAndSubsidies(ctx, 2, *mgr.getEuropeanPersonality(2));

    const auto *shipAfter = st->getUnit(shipIdx);
    assert(shipAfter != nullptr);
    assert(shipAfter->holdsOccupied == 0);
    assert(st->getGold(Colonize::Nation::Spanish) > 500);
    assert(shipAfter->getEuropeTransitState() ==
           Colonize::EuropeTransitState::BoundForAmerica);
    assert(rep.shipsDispatched >= 1);
    for (int dIdx : dockIds) {
      const auto *du = st->getUnit(dIdx);
      assert(du != nullptr);
      assert(du->getEuropeTransitState() ==
             Colonize::EuropeTransitState::BoundForAmerica);
      assert(du->order == UnitActionSystem::kOrderSentry);
      assert(MovementSystem::getCarrierUnitIndex(*st, gd, dIdx) == shipIdx);
    }
  }

  // Reg 6: ClassicNativeController RAIDBURN bitmask downgrades (7->3, 3->1, warehouseLevel synced)
  {
    auto st = makeTestWorld(gd, Colonize::Difficulty::Governor);
    for (int n = 1; n < 4; ++n)
      st->setPlayerControl(n, Colonize::PlayerControl::Withdrawn);
    st->getHeader().turn = 100;

    auto col = makeColony(0, 15, 18, "Jamestown", 5);
    col.buildings.stockade = 1;     // Stockade -> fortLevel = 1 (allows RAIDBURN)
    col.buildings.weaversHouse = 7; // Tier 3 Textile Mill -> 3 on first burn
    col.buildings.warehouse = 3;    // Warehouse Expansion -> 1 on next burn
    col.warehouseLevel = 2;
    st->addColony(col);

    Colonize::TribeData v{};
    v.nation = 4 + 2;
    v.x = 13;
    v.y = 18;
    v.population = 4;
    v.setAlarm(0, 200);
    st->getTribes().push_back(v);
    st->getIndianRelations(2)->aggr[0].aggr = 200;

    st->addUnit(makeUnit(4 + 2, Colonize::UnitType::ArmedBrave,
                         Colonize::Profession::FreeColonist, 16, 18));

    AITurnManager mgr;
    mgr.initializeDefaults(*st, gd);
    mgr.setNativePersonalityById(2, "hostile_native", gd);

    auto runBurn = [&]() {
      auto rng = std::make_unique<DeterministicRandomSource>(5);
      rng->pushRoll(0);  // surprise check
      rng->pushRoll(12); // raidAttack >= raidDefense
      rng->pushRoll(1);  // nextInt(1, 4) -> outcome 2 (@RAIDBURN)
      mgr.setRandomSource(std::move(rng));
      auto rep = mgr.executeAITurn(*st, gd);
      assert(hasDialog(rep.prompts, "RAIDBURN"));
    };

    // Burn 1: Tier 3 weaversHouse 7 -> 3
    runBurn();
    assert(st->getColonies()[0].buildings.weaversHouse == 3);
    assert(Colony::getBuildingTier(st->getColonies()[0].buildings.weaversHouse) == 2);

    // Clear weaversHouse -> Burn 2 hits Warehouse Expansion 3 -> 1 & syncs warehouseLevel = 1
    st->getColonies()[0].buildings.weaversHouse = 0;
    st->getTribes()[0].setAlarm(0, 200);
    st->getUnits().back().x = 16;
    st->getUnits().back().y = 18;
    runBurn();
    assert(st->getColonies()[0].buildings.warehouse == 1);
    assert(st->getColonies()[0].warehouseLevel == 1);
    assert(st->getColonies()[0].buildings.stockade == 1);

    // Also verify explicit Stockade downgrade bitmask progression 7 -> 3 -> 1
    st->getColonies()[0].buildings.stockade = 7;
    assert(Colony::downgradeBuilding(st->getColonies()[0], 0 /* Stockade */) >= 0);
    assert(st->getColonies()[0].buildings.stockade == 3);
    assert(Colony::downgradeBuilding(st->getColonies()[0], 0 /* Stockade */) >= 0);
    assert(st->getColonies()[0].buildings.stockade == 1);
  }

  // Reg 7: AI Pioneer completes multi-turn road without turnsWorked reset & garrison retains kOrderFortified
  {
    auto st = makeTestWorld(gd, Colonize::Difficulty::Explorer);
    st->setPlayerControl(1, Colonize::PlayerControl::Withdrawn);
    st->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);
    auto col = makeColony(2, 15, 18, "Isabella", 1);
    col.stock[static_cast<int>(Colonize::CargoType::Food)] = 100;
    st->addColony(col);

    auto garrison = makeUnit(2, Colonize::UnitType::Soldier,
                             Colonize::Profession::VeteranSoldier, 15, 18);
    garrison.order = UnitActionSystem::kOrderFortified;
    int garrisonIdx = st->addUnit(garrison);

    auto pion = makeUnit(2, Colonize::UnitType::Pioneer,
                         Colonize::Profession::FreeColonist, 16, 18);
    pion.cargoHold[5] = 100;
    int pionIdx = st->addUnit(pion);

    AITurnManager mgr;
    mgr.initializeDefaults(*st, gd);
    mgr.setRandomSource(std::make_unique<DeterministicRandomSource>(77));

    TurnSystem::advanceTurn(*st, gd, &mgr);
    assert(st->getUnit(pionIdx)->order == UnitActionSystem::kOrderBuildRoad);
    assert(st->getUnit(pionIdx)->turnsWorked == 0);
    assert(st->getUnit(garrisonIdx)->order == UnitActionSystem::kOrderFortified);

    TurnSystem::advanceTurn(*st, gd, &mgr);
    assert(st->getUnit(pionIdx)->order == UnitActionSystem::kOrderBuildRoad);
    assert(st->getUnit(pionIdx)->turnsWorked == 1);
    assert((st->getTile(1, 16, 18).full & 0x08) == 0);
    assert(st->getUnit(garrisonIdx)->order == UnitActionSystem::kOrderFortified);

    TurnSystem::advanceTurn(*st, gd, &mgr);
    assert(st->getUnit(pionIdx)->order == UnitActionSystem::kOrderBuildRoad);
    assert(st->getUnit(pionIdx)->turnsWorked == 2);
    assert(st->getUnit(garrisonIdx)->order == UnitActionSystem::kOrderFortified);

    TurnSystem::advanceTurn(*st, gd, &mgr);
    assert((st->getTile(1, 16, 18).full & 0x08) != 0);
    assert(st->getUnit(pionIdx)->getPioneerTools() == 80);
    assert(st->getUnit(garrisonIdx)->order == UnitActionSystem::kOrderFortified);
    assert(st->getUnit(garrisonIdx)->x == 15 && st->getUnit(garrisonIdx)->y == 18);
  }
}

std::filesystem::path resolveSaveAssetPath(const std::string& filename) {
  return ViceroyTest::getSaveFixturesDir() / filename;
}

void test_colony00_caravel_ocean_no_spurious_diplomacy(const Colonize::GameData& gd) {
  std::cout << "Running test_colony00_caravel_ocean_no_spurious_diplomacy...\n";

  // 1. Real COLONY00.SAV: unmet European powers (euroRelation == 0, nationRelation == -1)
  // must NOT be treated as at war, and Caravel sailing to ocean (46, 31) must NOT trigger @PEACEMANLY.
  {
    auto res = Viceroy::loadSaveGameFromFile(resolveSaveAssetPath("COLONY00.SAV").string());
    assert(res.status == Viceroy::LoadSaveGameStatus::Success && res.gameState != nullptr);
    auto& st = *res.gameState;
    st.setGameData(&gd);

    const int humanIdx = st.getHumanPlayerIndex();
    assert(humanIdx == 2); // Spain
    assert(st.getNationRelation(0) == -1);
    assert(st.getNationRelation(1) == -1);
    assert(st.getNationRelation(3) == -1);
    assert(!CombatSystem::isAtWar(st, 2, 0));
    assert(!CombatSystem::isAtWar(st, 2, 1));
    assert(!CombatSystem::isAtWar(st, 2, 3));

    int caravelIdx = -1;
    for (size_t i = 0; i < st.getUnits().size(); ++i) {
      const auto& u = st.getUnits()[i];
      if (u.owner == 2 && u.type == static_cast<uint8_t>(Colonize::UnitType::Caravel)) {
        caravelIdx = static_cast<int>(i);
        break;
      }
    }
    assert(caravelIdx >= 0);
    st.getUnit(caravelIdx)->x = 46;
    st.getUnit(caravelIdx)->y = 31;
    assert(MovementSystem::isWaterTile(st, 46, 31));

    AITurnManager mgr;
    mgr.initializeDefaults(st, gd);

    auto enc = mgr.handleEuropeanLandEncounter(st, gd, caravelIdx);
    assert(enc.prompts.empty());

    auto report = mgr.executeAITurn(st, gd);
    for (const auto& prompt : report.prompts) {
      assert(prompt.dialogName != "PEACEMANLY");
      assert(prompt.dialogName != "OLDPEACEMANLY");
      assert(prompt.dialogName != "PEACEMEEK");
      assert(prompt.dialogName != "HELLOFIRST");
      assert(prompt.dialogName != "HELLOAHOY");
    }
  }

  // 2. Real MS-DOS save diplomatic states (war vs peace vs unmet piracy-only 0x80)
  {
    auto s3 = Viceroy::loadSaveGameFromFile(resolveSaveAssetPath("COLONY03.SAV").string());
    assert(s3.status == Viceroy::LoadSaveGameStatus::Success && s3.gameState);
    assert(!CombatSystem::isAtWar(*s3.gameState, 0, 1));
    assert(CombatSystem::isAtWar(*s3.gameState, 1, 3));
    assert(CombatSystem::isAtWar(*s3.gameState, 2, 3));

    auto s4 = Viceroy::loadSaveGameFromFile(resolveSaveAssetPath("COLONY04.SAV").string());
    assert(s4.status == Viceroy::LoadSaveGameStatus::Success && s4.gameState);
    assert(!CombatSystem::isAtWar(*s4.gameState, 0, 1)); // 0xe0/0xe0 = peace + piracy
    assert(CombatSystem::isAtWar(*s4.gameState, 2, 3));

    auto s7 = Viceroy::loadSaveGameFromFile(resolveSaveAssetPath("COLONY07.SAV").string());
    assert(s7.status == Viceroy::LoadSaveGameStatus::Success && s7.gameState);
    assert(!CombatSystem::isAtWar(*s7.gameState, 0, 2)); // 0x80/0x00 = piracy suspicion only, unmet

    auto s9 = Viceroy::loadSaveGameFromFile(resolveSaveAssetPath("COLONY09.SAV").string());
    assert(s9.status == Viceroy::LoadSaveGameStatus::Success && s9.gameState);
    assert(!CombatSystem::isAtWar(*s9.gameState, 2, 3)); // 0x60/0x60 = peace
  }

  // 3. Synthetic coastal contact: adjacent sea unit ignores European contact;
  // adjacent land unit triggers @HELLOFIRST + @PEACEMANLY with MYR0.SS portrait.
  {
    auto st = makeTestWorld(gd, Colonize::Difficulty::Discoverer);
    st->setTurn(10);
    st->setPlayerControl(0, Colonize::PlayerControl::AI);
    st->setPlayerControl(2, Colonize::PlayerControl::Human);
    for (int i = 0; i < 4; ++i) {
      st->setNationRelation(i, -1);
    }

    // Coastal English colony at (20, 18); paint Ocean west of x=20 (so (19, 18) is Ocean)
    // and Grassland at x>=20 (so (20, 18) and (21, 18) are Grassland).
    paintOceanAndIsland(*st, 20, 10, 26, 26);

    const int engCol = st->addColony(makeColony(0, 20, 18, "Jamestown", 1));
    assert(engCol >= 0);

    // Add Spanish Caravel on ocean (19, 18) right next to Jamestown (20, 18)
    const int shipIdx = st->addUnit(makeUnit(
        2, Colonize::UnitType::Caravel, Colonize::Profession::FreeColonist, 19, 18));
    assert(shipIdx >= 0);

    AITurnManager mgr;
    mgr.initializeDefaults(*st, gd);

    auto shipEnc = mgr.handleEuropeanLandEncounter(*st, gd, shipIdx);
    assert(shipEnc.prompts.empty());
    auto turnRes = mgr.executeAITurn(*st, gd);
    assert(!hasDialog(turnRes.prompts, "HELLOFIRST"));
    assert(!hasDialog(turnRes.prompts, "HELLOAHOY"));
    assert(!hasDialog(turnRes.prompts, "PEACEMANLY"));

    // Now move a Spanish Scout onto land tile (21, 18) adjacent to Jamestown (20, 18)
    const int scoutIdx = st->addUnit(makeUnit(
        2, Colonize::UnitType::Scout, Colonize::Profession::SeasonedScout, 21, 18));
    assert(scoutIdx >= 0);

    auto landEnc = mgr.handleEuropeanLandEncounter(*st, gd, scoutIdx);
    assert(landEnc.prompts.size() == 2);
    assert(landEnc.prompts[0].dialogName == "HELLOFIRST");
    assert(landEnc.prompts[0].advisorAsset == "MYR0.SS");
    assert(landEnc.prompts[1].dialogName == "PEACEMANLY" ||
           landEnc.prompts[1].dialogName == "PEACEMEEK");
    assert(landEnc.prompts[1].advisorAsset == "MYR0.SS");
    assert((st->getNation(0).euroRelation[2] & Colonize::kEuroRelMet) != 0);
    assert((st->getNation(2).euroRelation[0] & Colonize::kEuroRelMet) != 0);
    assert(st->getNationRelation(0) > 0);

    // Accepting Option 0 signs peace treaty (sets kEuroRelPeaceTreaty = 0x40)
    if (landEnc.prompts[1].onResponse) {
      landEnc.prompts[1].onResponse(0);
    }
    assert(CombatSystem::hasPeaceTreaty(*st, 2, 0));
    assert(!CombatSystem::isAtWar(*st, 2, 0));

    // Re-checking on subsequent step does not re-trigger first contact
    auto repeatEnc = mgr.handleEuropeanLandEncounter(*st, gd, scoutIdx);
    assert(repeatEnc.prompts.empty());
  }
}

void test_ai_move_visibility_rules(const Colonize::GameData &gd) {
  std::cout << "Running test_ai_move_visibility_rules..." << std::endl;
  auto st = makeTestWorld(gd);
  st->setPlayerControl(0, Colonize::PlayerControl::Withdrawn);
  st->setPlayerControl(1, Colonize::PlayerControl::AI);
  st->setPlayerControl(2, Colonize::PlayerControl::Human);
  st->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);

  st->setShowForeignMovesEnabled(true);
  st->setShowIndianMovesEnabled(true);

  // Spanish colony at (10, 10) and Spanish Soldier at (20, 20)
  st->addColony(makeColony(2, 10, 10, "Isabella", 1));
  st->addUnit(makeUnit(2, Colonize::UnitType::Soldier,
                       Colonize::Profession::FreeColonist, 20, 20));
  // Tory/REF unit at (40, 40) must NOT act as human observer
  auto tory = makeUnit(2, Colonize::UnitType::ToryRegular,
                       Colonize::Profession::FreeColonist, 40, 40);
  tory.royalFlags = 0xF;
  st->addUnit(tory);

  // Mark distant tiles (30..31, 30) explored under Fog of War for Spain (nation 2)
  for (int x = 30; x <= 31; ++x) {
    auto l3 = st->getTile(3, x, 30);
    l3.full |= static_cast<uint8_t>(0x10 << 2);
    st->setTile(3, x, 30, l3);
  }

  // 1. Distant explored tiles are NOT observed (MS-DOS VICEROY.EXE 0x03f15a..0x03f2aa,
  // 0x007156 checks active 1-tile adjacency to human units/colonies, not Layer 3 exploration),
  // and unexplored distant tiles are also NOT visible
  assert(!AITurnManager::isForeignMoveVisibleToPlayer(*st, 1, 30, 30, 31, 30, false, false));
  assert(!AITurnManager::isForeignMoveVisibleToPlayer(*st, 6, 30, 30, 31, 30, false, false));
  assert(!AITurnManager::isForeignMoveVisibleToPlayer(*st, 1, 30, 30, 31, 30, true, false));
  assert(!AITurnManager::isForeignMoveVisibleToPlayer(*st, 1, 35, 35, 36, 35, false, false));
  // 2. Adjacent to Tory/REF unit (on unexplored tiles) is NOT visible
  assert(!AITurnManager::isForeignMoveVisibleToPlayer(*st, 1, 41, 40, 42, 40, false, false));

  // 3. Entering or leaving Chebyshev <= 1 around human colony or unit IS visible
  assert(AITurnManager::isForeignMoveVisibleToPlayer(*st, 1, 12, 10, 11, 10, false, false));
  assert(AITurnManager::isForeignMoveVisibleToPlayer(*st, 1, 21, 20, 22, 20, false, false));
  assert(AITurnManager::isForeignMoveVisibleToPlayer(*st, 6, 21, 20, 22, 20, false, false));

  // 4. Toggling showForeignMoves / showIndianMoves hides non-combat moves, not combat
  st->setShowForeignMovesEnabled(false);
  assert(!AITurnManager::isForeignMoveVisibleToPlayer(*st, 1, 21, 20, 22, 20, false, false));
  assert(AITurnManager::isForeignMoveVisibleToPlayer(*st, 1, 21, 20, 22, 20, true, false));
  assert(AITurnManager::isForeignMoveVisibleToPlayer(*st, 6, 21, 20, 22, 20, false, false));

  st->setShowIndianMovesEnabled(false);
  assert(!AITurnManager::isForeignMoveVisibleToPlayer(*st, 6, 21, 20, 22, 20, false, false));
  assert(AITurnManager::isForeignMoveVisibleToPlayer(*st, 6, 21, 20, 22, 20, true, false));

  // 5. Cheat reveal map makes distant moves visible (respecting option toggles)
  assert(!AITurnManager::isForeignMoveVisibleToPlayer(*st, 1, 30, 30, 31, 30, false, true));
  st->setShowForeignMovesEnabled(true);
  assert(AITurnManager::isForeignMoveVisibleToPlayer(*st, 1, 30, 30, 31, 30, false, true));

  // 6. Configurable Foreign Move Sight Radius (default 1 tile; >1 extends over explored tiles only)
  assert(st->getForeignMoveSightRadius() == 1);
  // Explore tiles (23..26, 20) — distances 3..6 from Spanish Soldier at (20, 20)
  for (int x = 23; x <= 26; ++x) {
    auto l3 = st->getTile(3, x, 20);
    l3.full |= static_cast<uint8_t>(0x10 << 2);
    st->setTile(3, x, 20, l3);
  }
  // At default radius 1, distance 3 explored move is NOT visible
  assert(!AITurnManager::isForeignMoveVisibleToPlayer(*st, 1, 23, 20, 24, 20, false, false));

  // Raise sight radius to 4 tiles:
  st->setForeignMoveSightRadius(4);
  assert(st->getForeignMoveSightRadius() == 4);
  // Explored move at distance 3..4 IS visible
  assert(AITurnManager::isForeignMoveVisibleToPlayer(*st, 1, 23, 20, 24, 20, false, false));
  // Unexplored move at distance 3 (20, 23 -> 20, 24) does NOT pierce Fog of War
  assert(!AITurnManager::isForeignMoveVisibleToPlayer(*st, 1, 20, 23, 20, 24, false, false));
  // Explored move beyond radius 4 (distance 5..6: 25,20 -> 26,20) is NOT visible
  assert(!AITurnManager::isForeignMoveVisibleToPlayer(*st, 1, 25, 20, 26, 20, false, false));
  // Resetting to 1 restores classic behavior and clears custom option
  st->setForeignMoveSightRadius(1);
  assert(st->getForeignMoveSightRadius() == 1);
  assert(!AITurnManager::isForeignMoveVisibleToPlayer(*st, 1, 23, 20, 24, 20, false, false));
}

void test_batch1_and_2_ai_regressions(const Colonize::GameData &gd) {
  std::cout << "[Test] Batch 1 & 2 AI regressions (kOrderAI18, Arctic continents, @EXTINCT)..."
            << std::endl;

  // 1. Arctic excluded from AIBlackboard continent cache
  {
    auto st = makeTestWorld(gd);
    Colonize::MapTile arctic{};
    arctic.full = Colonize::TerrainFeature::Sea; // 0x18 Arctic
    st->setTile(0, 15, 15, arctic);
    AIBlackboard bb;
    bb.rebuildContinentCache(*st);
    assert(bb.getContinentId(15, 15) == -1);
    assert(bb.getContinentId(14, 15) >= 0);
  }

  // 2. Loaded ship with kOrderAI18 keeps kOrderAI18 across assignUnitOrders
  {
    auto st = makeTestWorld(gd);
    auto ship = makeUnit(1, Colonize::UnitType::Caravel,
                         Colonize::Profession::FreeColonist, 5, 5);
    ship.order = kOrderAI18;
    ship.setCargoItem(0, static_cast<uint8_t>(Colonize::CargoType::Sugar));
    ship.cargoHold[0] = 50;
    ship.holdsOccupied = 1;
    st->addUnit(ship);

    AITurnManager mgr;
    mgr.initializeDefaults(*st, gd);
    mgr.executeEuropeanNationTurn(*st, gd, 1);
    // Still kOrderAI18 (not overwritten to kOrderAI8)
    assert(st->getUnits()[0].order == kOrderAI18);
  }

  // 3. @EXTINCT fires after last village and brave are removed (capitalX != 0)
  {
    auto st = makeTestWorld(gd);
    auto *rel = st->getIndianRelations(0);
    assert(rel != nullptr);
    rel->capitalX = 16;
    rel->capitalY = 16;
    rel->aiFlags = 0;

    AITurnManager mgr;
    mgr.initializeDefaults(*st, gd);
    auto rep1 = mgr.executeNativeTribeTurn(*st, gd, 0);
    bool sawExtinct = false;
    for (const auto &p : rep1.prompts) {
      if (p.dialogName == "EXTINCT" && p.tribeId == 0) {
        sawExtinct = true;
      }
    }
    assert(sawExtinct);
    assert((rel->aiFlags & Colonize::kIndianAiFlagExtinct) != 0);

    // Must not re-fire on subsequent turn
    auto rep2 = mgr.executeNativeTribeTurn(*st, gd, 0);
    for (const auto &p : rep2.prompts) {
      assert(p.dialogName != "EXTINCT");
    }
  }
}

void test_section7_bugs_30_31_32(const Colonize::GameData &gd) {
  std::cout << "[Test] Section 7 Bugs 30-32 (brave visit interleaving, raid alarm reset/@RAIDNOTHING, unalarmed Apache camp)..."
            << std::endl;

  // 1. Bug 32: Unalarmed Apache camp (alarm == 0, Content) must NOT raid even with hostile personality
  {
    auto state = makeTestWorld(gd);
    state->setPlayerControl(1, Colonize::PlayerControl::Withdrawn);
    state->setPlayerControl(2, Colonize::PlayerControl::Withdrawn);
    state->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);
    state->addColony(makeColony(0, 14, 18, "Jamestown", 2));

    Colonize::TribeData camp{};
    camp.nation = 4 + 5; // Apache
    camp.x = 18;
    camp.y = 18;
    camp.population = 3;
    camp.mission = -1;
    state->getTribes().push_back(camp);
    // Attitude stays Content, alarm stays 0
    state->addUnit(makeUnit(4 + 5, Colonize::UnitType::MountedBrave,
                            Colonize::Profession::FreeColonist, 16, 18));

    AITurnManager mgr;
    mgr.initializeDefaults(*state, gd);
    mgr.setNativePersonalityById(5, "hostile_native", gd);
    auto pers = mgr.getNativePersonality(5);
    assert(pers != nullptr);
    assert(pers->getRaidAggressionScore(0, 0) == 0);

    auto rep = mgr.executeNativeTribeTurn(*state, gd, 5);
    assert(rep.raidsExecuted == 0);
    assert(!hasDialog(rep.prompts, "INDIANSURPRISE"));
    assert(!hasDialog(rep.prompts, "RAIDGOLD"));
    assert(!hasDialog(rep.prompts, "RAIDNOTHING"));
  }

  // 2. Bug 30: Peaceful adjacent brave visit emits a colony visit move, consumes moves, and sets afterMoveIndex
  {
    auto state = makeTestWorld(gd);
    state->setPlayerControl(1, Colonize::PlayerControl::Withdrawn);
    state->setPlayerControl(2, Colonize::PlayerControl::Withdrawn);
    state->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);
    auto col = makeColony(0, 15, 18, "Plymouth", 2);
    col.stock[static_cast<int>(Colonize::CargoType::Food)] = 5;
    state->addColony(col);

    Colonize::TribeData camp{};
    camp.nation = 4 + 5; // Apache
    camp.x = 18;
    camp.y = 18;
    camp.population = 3;
    camp.mission = -1;
    state->getTribes().push_back(camp);

    auto brave = makeUnit(4 + 5, Colonize::UnitType::MountedBrave,
                          Colonize::Profession::FreeColonist, 16, 18);
    brave.homeSettlementIdx = 0;
    int braveIdx = state->addUnit(brave);

    AITurnManager mgr;
    mgr.initializeDefaults(*state, gd);
    auto rng = std::make_unique<DeterministicRandomSource>(5);
    rng->pushRoll(0); // trigger giftFrequencyPercent
    mgr.setRandomSource(std::move(rng));

    auto rep = mgr.executeNativeTribeTurn(*state, gd, 5);
    assert(hasDialog(rep.prompts, "INDIANGIVEFOOD"));
    bool sawVisitMove = false;
    for (const auto &mv : rep.visibleMoves) {
      if (mv.fromX == 16 && mv.fromY == 18 && mv.toX == 15 && mv.toY == 18 && mv.isCombat) {
        sawVisitMove = true;
      }
    }
    assert(sawVisitMove);
    for (const auto &p : rep.prompts) {
      if (p.dialogName == "INDIANGIVEFOOD") {
        assert(p.afterMoveIndex >= 1);
        assert(p.afterMoveIndex <= static_cast<int>(rep.visibleMoves.size()));
      }
    }
    const auto *postBrave = state->getUnit(braveIdx);
    assert(postBrave != nullptr);
    assert(!MovementSystem::hasMovesRemaining(gd, *postBrave));
  }

  // 3. Bug 31: Alarm-triggered @RAIDGOLD resets village alarm & blackboard so a 2nd brave does NOT trigger @RAIDNOTHING
  {
    auto state = makeTestWorld(gd);
    state->setPlayerControl(1, Colonize::PlayerControl::Withdrawn);
    state->setPlayerControl(2, Colonize::PlayerControl::Withdrawn);
    state->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);
    auto col = makeColony(0, 15, 18, "Roanoke", 3);
    state->addColony(col);
    state->setGold(Colonize::Nation::English, 1000);

    Colonize::TribeData village{};
    village.nation = 4 + 2; // Arawak (techLevel = 1)
    village.x = 18;
    village.y = 18;
    village.population = 4;
    village.mission = -1;
    village.setAlarm(0, 75);
    state->getTribes().push_back(village);

    auto b1 = makeUnit(4 + 2, Colonize::UnitType::ArmedBrave,
                       Colonize::Profession::FreeColonist, 16, 18);
    b1.homeSettlementIdx = 0;
    auto b2 = makeUnit(4 + 2, Colonize::UnitType::ArmedBrave,
                       Colonize::Profession::FreeColonist, 16, 19);
    b2.homeSettlementIdx = 0;
    state->addUnit(b1);
    state->addUnit(b2);

    AITurnManager mgr;
    mgr.initializeDefaults(*state, gd);
    auto rng = std::make_unique<DeterministicRandomSource>(7);
    rng->pushRoll(99); // enableAmbush skip (classical native ambush off anyway)
    rng->pushRoll(12); // raidAttack >= raidDefense
    rng->pushRoll(3);  // nextInt(1, 4) -> 4 (Gold)
    rng->pushRoll(10); // gold plunder roll
    mgr.setRandomSource(std::move(rng));

    auto rep = mgr.executeNativeTribeTurn(*state, gd, 2);
    assert(rep.raidsExecuted == 1);
    assert(hasDialog(rep.prompts, "RAIDGOLD"));
    assert(!hasDialog(rep.prompts, "RAIDNOTHING"));
    assert(state->getTribes()[0].getAlarm(0) == 0);
    assert(mgr.getBlackboard().tribes[2].alarmTowardNation[0] == 0);
  }

  // 4. Bug 31: Unguarded @RAIDNOTHING removes the raiding brave & resets alarm
  {
    auto state = makeTestWorld(gd);
    state->setPlayerControl(1, Colonize::PlayerControl::Withdrawn);
    state->setPlayerControl(2, Colonize::PlayerControl::Withdrawn);
    state->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);
    state->addColony(makeColony(0, 15, 18, "Jamestown", 2));

    Colonize::TribeData village{};
    village.nation = 4 + 2;
    village.x = 18;
    village.y = 18;
    village.population = 4;
    village.mission = -1;
    village.setAlarm(0, 75);
    state->getTribes().push_back(village);

    auto b1 = makeUnit(4 + 2, Colonize::UnitType::ArmedBrave,
                       Colonize::Profession::FreeColonist, 16, 18);
    b1.homeSettlementIdx = 0;
    state->addUnit(b1);
    assert(state->getUnits().size() == 1);

    AITurnManager mgr;
    mgr.initializeDefaults(*state, gd);
    auto rng = std::make_unique<DeterministicRandomSource>(11);
    rng->pushRoll(99); // skip @INDIANSURPRISE
    rng->pushRoll(0); // raidAttack = -2 < raidDefense (1) -> @RAIDNOTHING
    mgr.setRandomSource(std::move(rng));

    auto rep = mgr.executeNativeTribeTurn(*state, gd, 2);
    assert(rep.raidsExecuted == 1);
    assert(hasDialog(rep.prompts, "RAIDNOTHING"));
    assert(state->getTribes()[0].getAlarm(0) == 0);
    assert(state->getUnits().empty());
  }

  // 5. Bug 31: Defeating 1 of 2 defenders does not fall through to unguarded loot
  {
    auto state = makeTestWorld(gd);
    state->setPlayerControl(1, Colonize::PlayerControl::Withdrawn);
    state->setPlayerControl(2, Colonize::PlayerControl::Withdrawn);
    state->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);
    auto col = makeColony(0, 15, 18, "Fortified", 3);
    col.stock[static_cast<int>(Colonize::CargoType::Coats)] = 40;
    state->addColony(col);
    state->setGold(Colonize::Nation::English, 1000);

    state->addUnit(makeUnit(0, Colonize::UnitType::Colonist,
                            Colonize::Profession::FreeColonist, 15, 18));
    state->addUnit(makeUnit(0, Colonize::UnitType::Colonist,
                            Colonize::Profession::FreeColonist, 15, 18));

    Colonize::TribeData village{};
    village.nation = 4 + 2;
    village.x = 18;
    village.y = 18;
    village.population = 4;
    village.mission = -1;
    village.setAlarm(0, 75);
    state->getTribes().push_back(village);

    auto b1 = makeUnit(4 + 2, Colonize::UnitType::MountedWarrior,
                       Colonize::Profession::FreeColonist, 16, 18);
    b1.homeSettlementIdx = 0;
    state->addUnit(b1);

    AITurnManager mgr;
    mgr.initializeDefaults(*state, gd);
    auto rng = std::make_unique<DeterministicRandomSource>(13);
    rng->pushRoll(99); // skip @INDIANSURPRISE if ambush enabled
    mgr.setRandomSource(std::move(rng));
    auto rep = mgr.executeNativeTribeTurn(*state, gd, 2);
    assert(rep.raidsExecuted == 1);
    assert(rep.battlesInitiated == 1);
    assert(!hasDialog(rep.prompts, "RAIDGOLD"));
    assert(!hasDialog(rep.prompts, "RAIDSTORES"));
    assert(!hasDialog(rep.prompts, "RAIDBURN"));
    assert(!hasDialog(rep.prompts, "RAIDSCALP"));
    assert(state->getTribes()[0].getAlarm(0) == 0);
  }

  // 6. Code review #2: Erasure before/at brave index (defender erased & brave wiped) must NOT skip next brave
  {
    // 6A: Defender at index 0 (< braveIdx 1) defeated in colony raid -> b2 at index 2 (now 1) still moves
    auto state = makeTestWorld(gd);
    state->setPlayerControl(1, Colonize::PlayerControl::Withdrawn);
    state->setPlayerControl(2, Colonize::PlayerControl::Withdrawn);
    state->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);
    state->addColony(makeColony(0, 15, 18, "DefenderFirst", 2));

    Colonize::TribeData village{};
    village.nation = 4 + 2;
    village.x = 18;
    village.y = 18;
    village.population = 4;
    village.mission = -1;
    village.setAlarm(0, 75);
    state->getTribes().push_back(village);

    Colonize::TribeData v2{};
    v2.nation = 4 + 2;
    v2.x = 22;
    v2.y = 22;
    v2.population = 4;
    v2.mission = -1;
    state->getTribes().push_back(v2);

    state->addUnit(makeUnit(0, Colonize::UnitType::Colonist,
                            Colonize::Profession::FreeColonist, 15, 18));
    auto b1 = makeUnit(4 + 2, Colonize::UnitType::MountedWarrior,
                       Colonize::Profession::FreeColonist, 16, 18);
    b1.homeSettlementIdx = 0;
    state->addUnit(b1);
    auto b2 = makeUnit(4 + 2, Colonize::UnitType::Brave,
                       Colonize::Profession::FreeColonist, 22, 22);
    b2.homeSettlementIdx = 1;
    state->addUnit(b2);

    AITurnManager mgr;
    mgr.initializeDefaults(*state, gd);
    auto rng = std::make_unique<DeterministicRandomSource>(17);
    rng->pushRoll(99); // skip @INDIANSURPRISE
    mgr.setRandomSource(std::move(rng));

    auto rep = mgr.executeNativeTribeTurn(*state, gd, 2);
    assert(rep.raidsExecuted == 1);
    assert(rep.battlesInitiated == 1);
    assert(state->getUnits().size() == 2); // Colonist removed, b1 and b2 remain
    assert(rep.unitsMoved >= 1);           // b2 at shifted index 1 executed its move
  }
  {
    // 6B: Brave at index 0 wiped out by @RAIDNOTHING -> b2 at index 1 (now 0) still moves
    auto state = makeTestWorld(gd);
    state->setPlayerControl(1, Colonize::PlayerControl::Withdrawn);
    state->setPlayerControl(2, Colonize::PlayerControl::Withdrawn);
    state->setPlayerControl(3, Colonize::PlayerControl::Withdrawn);
    state->addColony(makeColony(0, 15, 18, "WipeoutFirst", 2));

    Colonize::TribeData village{};
    village.nation = 4 + 2;
    village.x = 18;
    village.y = 18;
    village.population = 4;
    village.mission = -1;
    village.setAlarm(0, 75);
    state->getTribes().push_back(village);

    Colonize::TribeData v2{};
    v2.nation = 4 + 2;
    v2.x = 22;
    v2.y = 22;
    v2.population = 4;
    v2.mission = -1;
    state->getTribes().push_back(v2);

    auto b1 = makeUnit(4 + 2, Colonize::UnitType::ArmedBrave,
                       Colonize::Profession::FreeColonist, 16, 18);
    b1.homeSettlementIdx = 0;
    state->addUnit(b1);
    auto b2 = makeUnit(4 + 2, Colonize::UnitType::Brave,
                       Colonize::Profession::FreeColonist, 22, 22);
    b2.homeSettlementIdx = 1;
    state->addUnit(b2);

    AITurnManager mgr;
    mgr.initializeDefaults(*state, gd);
    auto rng = std::make_unique<DeterministicRandomSource>(17);
    rng->pushRoll(99); // skip @INDIANSURPRISE
    rng->pushRoll(0);  // raidAttack < raidDefense -> @RAIDNOTHING & wipeOutRaidingBrave
    mgr.setRandomSource(std::move(rng));

    auto rep = mgr.executeNativeTribeTurn(*state, gd, 2);
    assert(hasDialog(rep.prompts, "RAIDNOTHING"));
    assert(state->getUnits().size() == 1);
    assert(rep.unitsMoved >= 1); // b2 shifted to index 0 still moved
  }
}

void test_village_one_brave_cap_and_needs_brave_replacement(
    const Colonize::GameData &gd) {
  std::cout << "[Test] Village 1-brave-per-village cap & needsBrave "
               "replacement priority (OVL12:152E)..."
            << std::endl;

  auto state = makeTestWorld(gd, Colonize::Difficulty::Discoverer);
  for (int n = 1; n < Colonize::NUM_NATIONS; ++n) {
    state->setPlayerControl(n, Colonize::PlayerControl::Withdrawn);
  }

  // Apache (tribe 5, L = 0 -> non-capital popCap = 3)
  Colonize::TribeData v{};
  v.nation = 4 + 5;
  v.x = 18;
  v.y = 18;
  v.population = 3;
  v.growthProgress = 18;
  v.mission = -1;
  state->getTribes().push_back(v);
  if (auto *rel = state->getIndianRelations(5)) {
    rel->level = 0;
  }

  auto b0 = makeUnit(4 + 5, Colonize::UnitType::Brave,
                     Colonize::Profession::FreeColonist, 18, 18);
  b0.homeSettlementIdx = 0;
  const int b0Idx = state->addUnit(b0);
  assert(b0Idx == 0);

  auto countApacheBraves = [&]() {
    int count = 0;
    for (const auto &u : state->getUnits()) {
      if (u.type != 0xFF && u.owner == 4 + 5 && u.homeSettlementIdx == 0) {
        ++count;
      }
    }
    return count;
  };

  AITurnManager mgr;
  mgr.initializeDefaults(*state, gd);
  mgr.setRandomSource(std::make_unique<DeterministicRandomSource>(42));

  // 1. Capped village with a living brave never spawns a duplicate over 25 turns
  for (int t = 0; t < 25; ++t) {
    mgr.executeNativeTribeTurn(*state, gd, 5);
    assert(countApacheBraves() == 1);
    assert(state->getTribes()[0].state.needsBrave == 0);
  }

  // 2. Killing the brave sets needsBrave == 1 and prioritizes replacement over pop growth
  assert(state->getUnits().size() == 1);
  state->removeUnit(0);
  assert(countApacheBraves() == 0);
  assert(state->getTribes()[0].state.needsBrave == 1);

  state->getTribes()[0].population = 2; // < popCap (3)
  state->getTribes()[0].growthProgress = 19;
  mgr.executeNativeTribeTurn(*state, gd, 5);
  assert(countApacheBraves() == 1);
  assert(state->getTribes()[0].population == 2); // Brave replacement took priority over pop growth
  assert(state->getTribes()[0].state.needsBrave == 0);
  assert(state->getTribes()[0].growthProgress == 0);
}

void test_ai_land_units_never_path_or_step_over_water(const Colonize::GameData& gd) {
  std::cout << "  [Test] AI land units never path through or step onto water..." << std::endl;

  auto state = makeTestWorld(gd);
  // Build two islands separated by a 1-tile water channel at x = 15:
  // Island A: x in [10..14], y in [10..14]
  // Water channel: x == 15
  // Island B: x in [16..20], y in [10..14]
  for (int y = 0; y < state->getMapHeight(); ++y) {
    for (int x = 0; x < state->getMapWidth(); ++x) {
      const bool onIslandA = (x >= 10 && x <= 14 && y >= 10 && y <= 14);
      const bool onIslandB = (x >= 16 && x <= 20 && y >= 10 && y <= 14);
      Colonize::MapTile t{};
      t.full = (onIslandA || onIslandB) ? 0x02 : 0x19; // Plains vs Ocean
      state->setTile(0, x, y, t);
    }
  }

  // Place a French land Soldier on Island A at (14, 12) and a friendly French Caravel on water at (15, 12)
  Colonize::UnitData soldier{};
  soldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
  soldier.owner = 1; // France
  soldier.x = 14;
  soldier.y = 12;
  soldier.setGotoTarget(16, 12);
  const int soldierIdx = state->addUnit(soldier);

  Colonize::UnitData ship{};
  ship.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
  ship.owner = 1; // France
  ship.x = 15;
  ship.y = 12;
  state->addUnit(ship);

  // Place a French colony on Island B at (16, 12) so AI land Soldier wants to garrison it
  Colonize::ColonyData col{};
  std::snprintf(col.name, sizeof(col.name), "Quebec");
  col.nation = 1;
  col.x = 16;
  col.y = 12;
  col.population = 1;
  state->addColony(col);

  // 1. MovementSystem::findPath must NOT route a land unit through an intermediate water tile
  //    even when a friendly ship is parked on that water tile.
  auto crossWaterPath = MovementSystem::findPath(*state, gd, state->getUnits()[soldierIdx], 16, 12);
  assert(crossWaterPath.empty());

  // 2. Explicitly targeting the ship's water tile to board it must still succeed in findPath.
  auto boardPath = MovementSystem::findPath(*state, gd, state->getUnits()[soldierIdx], 15, 12);
  assert(boardPath.size() == 1 && boardPath[0].x == 15 && boardPath[0].y == 12);

  // 3. Running a full French AI turn must NOT cause the land Soldier to step onto the water tile
  //    (neither via findPath nor via the greedy 1-step fallback in ClassicUnitTactics).
  AITurnManager mgr;
  mgr.executeEuropeanNationTurn(*state, gd, 1);
  assert(state->getUnits()[soldierIdx].x == 14 && state->getUnits()[soldierIdx].y == 12);
  assert(!MovementSystem::isWaterTile(*state, state->getUnits()[soldierIdx].x, state->getUnits()[soldierIdx].y));
}

void test_generated_map_ai_ships_sail_disembark_and_found_colonies(const Colonize::GameData& gd) {
  std::cout << "  [Test] Generated map foreign AI ships sail from sea lanes, disembark, and found colonies..." << std::endl;
  const uint32_t seeds[] = {1492u, 2026u, 7777u};
  for (uint32_t seed : seeds) {
    auto state = GameState::createNewGame(Colonize::Difficulty::Explorer, Colonize::Nation::English, "Raleigh");
    state->setGameData(&gd);

    ClassicDosMapGenerator gen;
    MapGenParams params;
    params.seed = seed;
    gen.generate(*state, params);
    TribePlacementSystem::populateTribes(*state, gd, false, seed ^ 0x5A5Au);
    NewGameSetupSystem::initializeStartingExpeditions(*state, gd, false, seed ^ 0xA5A5u);

    AITurnManager aiMgr;
    aiMgr.initializeDefaults(*state, gd);

    // Run 12 turns: AI ships arrive on Turn 1, sail west from Sea Lanes, disembark Pioneer+Soldier,
    // and found their first colonies.
    for (int t = 0; t < 12; ++t) {
      TurnSystem::advanceTurn(*state, gd, &aiMgr, false);
    }

    for (int n = 1; n < Colonize::NUM_NATIONS; ++n) {
      int colonies = 0;
      for (const auto& c : state->getColonies()) {
        if (static_cast<int>(c.nation) == n) {
          ++colonies;
        }
      }
      int startingLandUnitsAshore = 0;
      for (int ui = 0; ui < static_cast<int>(state->getUnits().size()); ++ui) {
        const auto& u = state->getUnits()[ui];
        if (u.type == 0xFF || static_cast<int>(u.owner) != n || u.isInEuropeOrTransit()) continue;
        if (!MovementSystem::isNavalUnit(gd, u.type) &&
            MovementSystem::getCarrierUnitIndex(*state, gd, ui) < 0) {
          ++startingLandUnitsAshore;
        }
      }
      if (colonies < 1 || startingLandUnitsAshore < 1) {
        std::cerr << "FAIL seed=" << seed << " nation=" << n
                  << " colonies=" << colonies << " ashore=" << startingLandUnitsAshore << std::endl;
        for (int ui = 0; ui < static_cast<int>(state->getUnits().size()); ++ui) {
          const auto& u = state->getUnits()[ui];
          if (u.type == 0xFF || static_cast<int>(u.owner) != n) continue;
          std::cerr << "  unit[" << ui << "] type=" << int(u.type)
                    << " pos=(" << u.x << "," << u.y << ") order=" << int(u.order)
                    << " moves=" << int(u.moves)
                    << " goto=(" << u.getGotoX() << "," << u.getGotoY() << ")"
                    << " transit=" << u.isInEuropeOrTransit()
                    << " carrier=" << MovementSystem::getCarrierUnitIndex(*state, gd, ui)
                    << std::endl;
        }
      }
      assert(colonies >= 1 && "Each foreign AI nation must found at least one colony on generated maps");
      assert(startingLandUnitsAshore >= 1 && "Starting expedition escort must disembark onto land");
    }
  }
}

void test_ai_logic_audit_fixes(const Colonize::GameData& gd) {
  std::cout << "  [Test] AI logic audit fixes (partial cargo export, reachable SeaLane, Pioneer tools, colonist join, school occ 18, horse cap, >100t trade)..." << std::endl;

  // 1 & 2. Partially loaded Merchantman (1/4 holds, no other colony surplus) switches to kOrderAI18
  //        and sails toward the water-reachable Atlantic SeaLane rather than a closer unreachable Pacific SeaLane.
  {
    auto st = GameState::createNewGame(Colonize::Difficulty::Explorer, Colonize::Nation::English, "John", 30, 20);
    st->setGameData(&gd);
    for (int n = 0; n < 4; ++n) {
      st->setPlayerControl(n, n == 0 ? Colonize::PlayerControl::Human : Colonize::PlayerControl::AI);
    }
    auto makeTile = [](uint8_t v) {
      Colonize::MapTile t{};
      t.full = v;
      return t;
    };
    for (int y = 0; y < 20; ++y) {
      for (int x = 0; x < 30; ++x) {
        st->setTile(0, x, y, makeTile(0x19)); // Ocean
        st->setTile(1, x, y, makeTile(0));
        st->setTile(2, x, y, makeTile(0));
        st->setTile(3, x, y, makeTile(0));
      }
    }
    // Vertical continent wall at x=12..14 separating west Pacific ocean (x=1..11) from east Atlantic (x=15..28)
    for (int y = 0; y < 20; ++y) {
      for (int x = 12; x <= 14; ++x) {
        st->setTile(0, x, y, makeTile(2)); // Grassland
      }
      if (y > 0 && y < 19) {
        // Closer SeaLane on the unreachable west side (x=10), reachable SeaLane on east side (x=25)
        st->setTile(0, 10, y, makeTile(0x1A));
        st->setTile(0, 25, y, makeTile(0x1A));
      }
    }
    auto col = makeColony(3, 14, 10, "NewAmsterdam", 1);
    st->addColony(col);

    auto ship = makeUnit(3, Colonize::UnitType::Merchantman, Colonize::Profession::FreeColonist, 15, 10);
    ship.setCargoItem(0, static_cast<uint8_t>(Colonize::CargoType::Furs));
    ship.cargoHold[0] = 80;
    ship.holdsOccupied = 1;
    int shipIdx = st->addUnit(ship);

    AITurnManager mgr;
    mgr.initializeDefaults(*st, gd);
    mgr.executeEuropeanNationTurn(*st, gd, 3);
    assert(st->getUnits()[shipIdx].order == kOrderAI18);
    assert(st->getUnits()[shipIdx].x > 15 && "Ship must sail east toward reachable Atlantic SeaLane");
  }

  // 3. AI-recruited HardyPioneer in Europe spawns with 100 tools
  {
    auto st = makeTestWorld(gd);
    st->setGold(Colonize::Nation::French, 2000);
    st->setRecruit(Colonize::Nation::French, 0, static_cast<uint8_t>(Colonize::Profession::HardyPioneer));
    AITurnManager mgr;
    mgr.initializeDefaults(*st, gd);
    mgr.executeEuropeanNationTurn(*st, gd, 1);
    bool foundPioneerWithTools = false;
    for (const auto& u : st->getUnits()) {
      if (u.owner == 1 && u.type == static_cast<uint8_t>(Colonize::UnitType::Pioneer)) {
        assert(u.getPioneerTools() == 100);
        foundPioneerWithTools = true;
      }
    }
    assert(foundPioneerWithTools);
  }

  // 4. Indoor-specialist Colonist joins existing friendly colony instead of wandering off
  {
    auto st = makeTestWorld(gd);
    auto col = makeColony(1, 14, 14, "Quebec", 1);
    col.occupation[0] = 0;
    col.buildings.carpentersShop = 1;
    int colIdx = st->addColony(col);

    auto carp = makeUnit(1, Colonize::UnitType::Colonist, Colonize::Profession::MasterCarpenter, 14, 14);
    st->addUnit(carp);

    AITurnManager mgr;
    mgr.initializeDefaults(*st, gd);
    mgr.executeEuropeanNationTurn(*st, gd, 1);
    assert(st->getColonies()[colIdx].population == 2);
    assert(st->getColonies().size() == 1);
  }

  // 5. ClassicColonyGovernor preserves school teacher occupation == 18 (not 20/21)
  {
    auto st = makeTestWorld(gd);
    auto col = makeColony(1, 14, 14, "Boston", 2);
    col.profession[0] = static_cast<uint8_t>(Colonize::Profession::MasterCarpenter);
    col.occupation[0] = 18;
    col.profession[1] = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    col.occupation[1] = 0;
    col.buildings.schoolhouse = 1;
    col.schoolSlots[0].teacherIdx = 0;
    col.schoolSlots[0].studentIdx = 1;
    col.schoolSlots[0].turnsWorked = 1;
    col.schoolSlots[0].turnsRequired = 4;
    int colIdx = st->addColony(col);

    AITurnManager mgr;
    mgr.initializeDefaults(*st, gd);
    mgr.executeEuropeanNationTurn(*st, gd, 1);
    assert(st->getColonies()[colIdx].occupation[0] == 18);
    assert(st->getColonies()[colIdx].occupation[1] != 21);
    assert(st->getColonies()[colIdx].schoolSlots[0].teacherIdx == 0);
  }

  // 6. Native tribe horse breeding respects OVL12:1816 cap (activeVillages + 25) * 2
  {
    auto st = makeTestWorld(gd);
    Colonize::TribeData v{};
    v.x = 14;
    v.y = 14;
    v.nation = 4; // Inca (tribe 0)
    v.population = 5;
    st->getTribes().push_back(v);
    auto* rel = st->getIndianRelations(0);
    assert(rel != nullptr);
    rel->horseHerds = 10;
    rel->horsePool = 48; // Cap for 1 village is (1 + 25) * 2 = 52

    AITurnManager mgr;
    mgr.initializeDefaults(*st, gd);
    mgr.executeNativeTribeTurn(*st, gd, 0);
    assert(mgr.getBlackboard().tribes[0].horsePool == 52);
    assert(rel->horsePool == 52);
  }

  // 7. Foreign colony trade (@TRADEWITH) accepts AI warehouse stock > 100 and caps return offer at 100
  {
    auto st = makeTestWorld(gd);
    st->setFoundingFatherOwner(static_cast<int>(Colonize::FoundingFatherId::JanDeWitt), 0);
    auto col = makeColony(1, 14, 14, "Montreal", 2);
    col.buildings.warehouse = 1;
    col.stock[static_cast<int>(Colonize::CargoType::Furs)] = 150;
    int colIdx = st->addColony(col);

    auto wagon = makeUnit(0, Colonize::UnitType::WagonTrain, Colonize::Profession::FreeColonist, 13, 14);
    wagon.setCargoItem(0, static_cast<uint8_t>(Colonize::CargoType::Tools));
    wagon.cargoHold[0] = 50;
    wagon.holdsOccupied = 1;
    int wagonIdx = st->addUnit(wagon);

    AITurnManager mgr;
    mgr.initializeDefaults(*st, gd);
    mgr.getBlackboard().nations[1].diplomacyWith[0].firstContactDone = true;
    auto rep = mgr.handleMerchantColonyEntry(*st, gd, wagonIdx, colIdx);
    assert(hasDialog(rep.prompts, "TRADEWITH"));
    assert(!rep.prompts.empty() && !rep.prompts[0].numberTokens.empty() && rep.prompts[0].numberTokens[0] == 100);
  }
}

} // namespace

int main() {
  auto gd = loadGameData();
  test_personality_profiles_registry_and_swapping(gd);
  test_site_evaluator_and_colony_founding(gd);
  test_colony_governor_labor_buildings_rush_equip(gd);
  test_europe_logistics_subsidy_procure_dispatch(gd);
  test_continental_tactics_and_ref_invasion(gd);
  test_native_tribe_turn_raids_gifts_burn_extinct(gd);
  test_diplomacy_audience_scout_trade_and_macro_events(gd);
  test_turn_system_overloads_and_25_turn_simulation(gd);
  test_dos_difficulty_parity(gd);
  test_dos_1to1_parity(gd);
  test_dos_save_persistence_wiring(gd);
  test_regression_guardrails_round2(gd);
  test_colony00_caravel_ocean_no_spurious_diplomacy(gd);
  test_ai_move_visibility_rules(gd);
  test_batch1_and_2_ai_regressions(gd);
  test_section7_bugs_30_31_32(gd);
  test_village_one_brave_cap_and_needs_brave_replacement(gd);
  test_ai_land_units_never_path_or_step_over_water(gd);
  test_generated_map_ai_ships_sail_disembark_and_found_colonies(gd);
  test_ai_logic_audit_fixes(gd);
  std::cout << "All Epic 8 AI system tests PASSED!" << std::endl;
  return 0;
}
