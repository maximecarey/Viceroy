#include "game/GameState.h"
#include "game/TurnSystem.h"
#include "game/UnitActionSystem.h"
#include "game/MovementSystem.h"
#include "game/HallOfFame.h"
#include "managers/MusicScheduler.h"
#include "managers/SoundManager.h"
#include "models/Colony.h"
#include "screens/KingAudienceScreen.h"
#include "widgets/Dialog.h"
#include "colonize/GameData.h"

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <vector>
#include "TestFixturePaths.h"

using namespace Viceroy;

namespace {

Colonize::GameData loadGameData() {
    Colonize::GameData gd;
    assert(gd.load(ViceroyTest::getAssetsDirString()));
    return gd;
}

std::unique_ptr<GameState> createBlankMapState(int w = 40, int h = 40, uint8_t defaultTileL0 = 0x02) {
    auto state = GameState::createNewGame(
        Colonize::Difficulty::Conquistador, Colonize::Nation::English, "Washington");
    const int mapW = std::min<int>(w, state->getMapWidth());
    const int mapH = std::min<int>(h, state->getMapHeight());
    for (int y = 0; y < mapH; ++y) {
        for (int x = 0; x < mapW; ++x) {
            Colonize::MapTile t0{};
            t0.full = defaultTileL0;
            state->setTile(0, x, y, t0);
        }
    }
    return state;
}

} // namespace

// Story 12.2: Optional classic DOS limits (300 units / 100 colonies) & unlimited bypass
void test_classic_limits_optional() {
    std::cout << "[12.2] Testing optional classic limits & unlimited toggle...\n";
    auto state = createBlankMapState();
    assert(state->isEnforceClassicLimitsEnabled() && "Default classic limits must be ON");

    // 1. Classic unit limit = 300
    for (int i = 0; i < 300; ++i) {
        Colonize::UnitData u{};
        u.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
        u.owner = 0;
        u.x = static_cast<uint8_t>(10 + (i % 10));
        u.y = static_cast<uint8_t>(10 + (i / 30));
        assert(state->canCreateUnit());
        int idx = state->addUnit(u);
        assert(idx >= 0);
    }
    assert(!state->canCreateUnit() && "Unit #301 must be blocked when classic limits enforced");
    {
        Colonize::UnitData extra{};
        extra.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
        extra.owner = 0;
        extra.x = 5;
        extra.y = 5;
        assert(state->addUnit(extra) == -1);
    }

    // 2. Classic colony limit = 100
    for (int c = 0; c < 100; ++c) {
        Colonize::ColonyData col{};
        std::snprintf(col.name, sizeof(col.name), "Col%d", c);
        col.nation = 0;
        col.population = 1;
        col.x = static_cast<uint8_t>(c % 30 + 2);
        col.y = static_cast<uint8_t>(c / 30 + 2);
        assert(state->canCreateColony());
        int cid = state->addColony(col);
        assert(cid >= 0);
    }
    assert(!state->canCreateColony() && "Colony #101 must be blocked when classic limits enforced");
    {
        Colonize::ColonyData extra{};
        std::snprintf(extra.name, sizeof(extra.name), "ExtraCol");
        extra.nation = 0;
        extra.population = 1;
        assert(state->addColony(extra) == -1);
    }

    // 3. Disable classic limits -> unlimited creation allowed
    state->setEnforceClassicLimitsEnabled(false);
    assert(state->canCreateUnit(5));
    assert(state->canCreateColony());
    for (int i = 0; i < 5; ++i) {
        Colonize::UnitData u{};
        u.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
        u.owner = 0;
        assert(state->addUnit(u) >= 0);
    }
    assert(state->getUnits().size() == 305);

    for (int c = 0; c < 5; ++c) {
        Colonize::ColonyData col{};
        std::snprintf(col.name, sizeof(col.name), "Unlim%d", c);
        col.nation = 0;
        col.population = 1;
        assert(state->addColony(col) >= 0);
    }
    assert(state->getColonies().size() == 105);
    std::cout << "  PASS test_classic_limits_optional\n";
}

// Story 12.3: MusicScheduler non-repeating LRU pools & SoundManager headless toggle sync
void test_music_scheduler_and_sound_sync() {
    std::cout << "[12.3] Testing MusicScheduler LRU & SoundManager sync...\n";
    MusicScheduler sched(0x1492u);
    std::vector<Colonize::MusicId> last3;
    for (int i = 0; i < 30; ++i) {
        Colonize::MusicId pick = sched.selectNextTrack(MusicContext::Colonial);
        for (Colonize::MusicId prev : last3) {
            assert(pick != prev && "Colonial pool must exclude last K=3 tracks");
        }
        last3.push_back(pick);
        if (last3.size() > 3) {
            last3.erase(last3.begin());
        }
    }

    auto verifyK1 = [&](MusicContext ctx) {
        Colonize::MusicId prev = sched.selectNextTrack(ctx);
        for (int i = 0; i < 15; ++i) {
            Colonize::MusicId next = sched.selectNextTrack(ctx);
            assert(next != prev && "Pool must exclude last K=1 track");
            prev = next;
        }
    };
    verifyK1(MusicContext::Independence);
    verifyK1(MusicContext::Military);
    verifyK1(MusicContext::Indian);

    auto state = createBlankMapState();
    state->setBackgroundMusicEnabled(false);
    state->setEventMusicEnabled(false);
    state->setSoundEffectsEnabled(false);

    SoundManager sm;
    assert(!sm.isInitialized());
    sm.syncFromGameState(*state);
    assert(!sm.isBackgroundMusicEnabled());
    assert(!sm.isEventMusicEnabled());
    assert(!sm.isSoundEffectsEnabled());

    state->setBackgroundMusicEnabled(true);
    state->setEventMusicEnabled(true);
    state->setSoundEffectsEnabled(true);
    sm.syncFromGameState(*state);
    assert(sm.isBackgroundMusicEnabled());
    assert(sm.isEventMusicEnabled());
    assert(sm.isSoundEffectsEnabled());
    std::cout << "  PASS test_music_scheduler_and_sound_sync\n";
}

// Story 12.4: Hall of Fame binary R/W, REF colony occupation defeat, calendar retirement & elimination
void test_hall_of_fame_and_endgame() {
    std::cout << "[12.4] Testing HallOfFame & endgame triggers...\n";
    const std::string tempPath = ViceroyTest::getTempArtifactPath("test_epic12_hallfame.dat").string();

    {
        HallOfFame hof;
        for (int i = 0; i < 6; ++i) {
            HallOfFameEntry e{};
            std::snprintf(e.name, sizeof(e.name), "Leader%d", i);
            e.nation = static_cast<int16_t>(i % 4);
            e.year = static_cast<int16_t>(1600 + i * 20);
            e.season = (i % 2);
            e.inRevolution = (i >= 3) ? 1 : 0;
            e.wonIndependence = (i >= 4) ? 1 : 0;
            e.difficulty = 2;
            e.score = static_cast<int16_t>(100 + i * 50);
            e.ratingPercent = static_cast<int16_t>(GameState::calculateColonizationRating(
                e.score, Colonize::Difficulty::Conquistador));
            e.rankIndex = static_cast<int16_t>(GameState::calculateEpitaphRank(
                e.score, Colonize::Difficulty::Conquistador));
            hof.recordEntry(e);
        }
        auto valid = hof.getValidEntries();
        assert(valid.size() == 5);
        assert(valid[0].ratingPercent == 21 / 2); // score 350, mult 6 => doubled=21 => 10%
        assert(valid[0].score == 350);
        assert(valid[4].score == 150);

        // Tie-breaking keeps existing entry ahead of new entry with same ratingPercent
        HallOfFameEntry tied{};
        std::snprintf(tied.name, sizeof(tied.name), "TiedLeader");
        tied.nation = 0;
        tied.year = 1700;
        tied.difficulty = 2;
        tied.score = 360; // mult 6 => doubled=21 => 10% (ties valid[0])
        tied.ratingPercent = 10;
        tied.rankIndex = static_cast<int16_t>(GameState::calculateEpitaphRank(
            360, Colonize::Difficulty::Conquistador));
        int tiedIdx = hof.recordEntryWithIndex(tied);
        assert(tiedIdx == 1);

        // 6th-place overflow does not displace top 5 and returns index 5
        HallOfFameEntry low{};
        std::snprintf(low.name, sizeof(low.name), "LowLeader");
        low.nation = 1;
        low.year = 1492;
        low.difficulty = 0;
        low.score = 5;
        low.ratingPercent = 0;
        low.rankIndex = -1;
        assert(hof.recordEntryWithIndex(low) == 5);

        assert(hof.saveToFile(tempPath));
        assert(std::filesystem::file_size(tempPath) == 210);

        HallOfFame loaded;
        assert(loaded.loadFromFile(tempPath));
        auto validLoaded = loaded.getValidEntries();
        assert(validLoaded.size() == 5);
        assert(validLoaded[0].score == 350);
        assert(std::string(validLoaded[0].name) == "Leader5");
        assert(std::string(validLoaded[1].name) == "TiedLeader");
    }
    std::filesystem::remove(tempPath);

    // Authentic DOS HALLFAME.DAT 210-byte binary layout & Rating/Rank formulas (DOS 0x3A84A)
    {
        assert(GameState::calculateColonizationRating(210, Colonize::Difficulty::Discoverer) == 4);
        assert(GameState::calculateEpitaphRank(210, Colonize::Difficulty::Discoverer) == 3);
        assert(GameState::calculateColonizationRating(88, Colonize::Difficulty::Discoverer) == 1);
        assert(GameState::calculateEpitaphRank(88, Colonize::Difficulty::Discoverer) == 1);
        assert(GameState::calculateColonizationRating(5, Colonize::Difficulty::Discoverer) == 0);
        assert(GameState::calculateEpitaphRank(5, Colonize::Difficulty::Discoverer) == -1);

        // Verify exact 210-byte little-endian DOS wire layout independently of user-local HALLFAME.DAT
        {
            const std::string dosHofPath =
                ViceroyTest::getTempArtifactPath("test_epic12_dos_hallfame.dat").string();
            std::array<uint8_t, 210> raw{};
            auto writeI16 = [&](size_t off, int16_t val) {
                uint16_t u = static_cast<uint16_t>(val);
                raw[off] = static_cast<uint8_t>(u & 0xFF);
                raw[off + 1] = static_cast<uint8_t>((u >> 8) & 0xFF);
            };
            auto writeSlot = [&](size_t slotIdx, const char* name, int16_t nation, int16_t inRev,
                                 int16_t won, int16_t year, int16_t season, int16_t diff,
                                 int16_t score, int16_t rating, int16_t rank) {
                size_t base = slotIdx * 42;
                if (name) {
                    std::strncpy(reinterpret_cast<char*>(&raw[base]), name, 24);
                }
                writeI16(base + 24, nation);
                writeI16(base + 26, inRev);
                writeI16(base + 28, won);
                writeI16(base + 30, year);
                writeI16(base + 32, season);
                writeI16(base + 34, diff);
                writeI16(base + 36, score);
                writeI16(base + 38, rating);
                writeI16(base + 40, rank);
            };
            writeSlot(0, "Werfu", 0, 1, 1, 1633, 0, 0, 210, 4, 3);
            writeSlot(1, "RunnerUp", 1, 0, 0, 1620, 1, 0, 150, 3, 2);
            writeSlot(2, "Third", 2, 0, 0, 1610, 0, 0, 88, 1, 1);
            writeSlot(3, "Fourth", 3, 0, 0, 1590, 0, 0, 5, 0, -1);
            writeSlot(4, nullptr, -1, 0, 0, 0, 0, -1, -1, -1, -1);

            {
                std::ofstream out(dosHofPath, std::ios::binary | std::ios::trunc);
                assert(out.is_open());
                out.write(reinterpret_cast<const char*>(raw.data()),
                          static_cast<std::streamsize>(raw.size()));
            }

            HallOfFame dosHof;
            assert(dosHof.loadFromFile(dosHofPath));
            auto dosEntries = dosHof.getValidEntries();
            assert(dosEntries.size() == 4);
            assert(std::string(dosEntries[0].name) == "Werfu");
            assert(dosEntries[0].year == 1633);
            assert(dosEntries[0].score == 210);
            assert(dosEntries[0].ratingPercent == 4);
            assert(dosEntries[0].rankIndex == 3);
            assert(dosEntries[2].score == 88);
            assert(dosEntries[2].ratingPercent == 1);
            assert(dosEntries[3].score == 5);
            assert(dosEntries[3].ratingPercent == 0);
            assert(dosEntries[3].rankIndex == -1);
            assert(dosHof.getRawEntries()[4].nation == -1);

            std::error_code ec;
            std::filesystem::remove(dosHofPath, ec);
        }

        HallOfFame realHof;
        if (realHof.loadFromAssetsDir(ViceroyTest::getAssetsDirString())) {
            auto realEntries = realHof.getValidEntries();
            assert(realEntries.size() <= HallOfFame::kMaxEntries);
            for (const auto& e : realEntries) {
                assert(e.nation >= 0 && e.nation < 4);
                assert(e.name[0] != '\0');
            }
        }
    }

    auto gd = loadGameData();

    // Revolution Defeat 1: All colonies occupied by kingRefNation (@LOSING2)
    {
        auto state = createBlankMapState(30, 30, 0x02);
        state->setRevolution(true);
        state->getHeader().kingRefNation = 1;
        Colonize::ColonyData col{};
        std::snprintf(col.name, sizeof(col.name), "Jamestown");
        col.nation = 1; // Captured by kingRefNation
        col.population = 5;
        col.x = 15;
        col.y = 15;
        state->addColony(col);

        auto res = TurnSystem::advanceTurn(*state, gd);
        assert(state->isRevolutionDefeat());
        bool foundLosing2 = false;
        for (const auto& a : res.alerts) {
            if (a.kind == TurnAlertKind::RevolutionDefeatColonies && a.dialogName == "LOSING2") {
                foundLosing2 = true;
            }
        }
        assert(foundLosing2);
    }

    // Revolution Defeat 2: Last coastal port occupied by kingRefNation, inland colony still held (@LOSING1)
    {
        auto state = createBlankMapState(30, 30, 0x02);
        Colonize::MapTile water{};
        water.water = 1;
        state->setTile(0, 5, 10, water);
        state->setRevolution(true);
        state->getHeader().kingRefNation = 1;

        Colonize::ColonyData portCol{};
        std::snprintf(portCol.name, sizeof(portCol.name), "PortTown");
        portCol.nation = 1; // Occupied by kingRefNation
        portCol.population = 3;
        portCol.x = 6;
        portCol.y = 10;
        portCol.statusFlags |= Colony::kColonyFlagCoastalPort;
        state->addColony(portCol);

        Colonize::ColonyData inlandCol{};
        std::snprintf(inlandCol.name, sizeof(inlandCol.name), "Inland");
        inlandCol.nation = 0;
        inlandCol.population = 6; // REF pop = 3/9 = 33% (< 90%)
        inlandCol.x = 20;
        inlandCol.y = 20;
        state->addColony(inlandCol);

        auto res = TurnSystem::advanceTurn(*state, gd);
        assert(state->isRevolutionDefeat());
        bool foundLosing1 = false;
        for (const auto& a : res.alerts) {
            if (a.kind == TurnAlertKind::RevolutionDefeatPorts && a.dialogName == "LOSING1") {
                foundLosing1 = true;
            }
        }
        assert(foundLosing1);
    }

    // Revolution Defeat 3: REF holds >= 90% population while a port remains (@LOSING3)
    {
        auto state = createBlankMapState(30, 30, 0x02);
        Colonize::MapTile water{};
        water.water = 1;
        state->setTile(0, 5, 10, water);
        state->setRevolution(true);
        state->getHeader().kingRefNation = 1;

        Colonize::ColonyData portCol{};
        std::snprintf(portCol.name, sizeof(portCol.name), "TinyPort");
        portCol.nation = 0;
        portCol.population = 1;
        portCol.x = 6;
        portCol.y = 10;
        portCol.statusFlags |= Colony::kColonyFlagCoastalPort;
        state->addColony(portCol);

        Colonize::ColonyData refCol{};
        std::snprintf(refCol.name, sizeof(refCol.name), "BigRefCity");
        refCol.nation = 1; // Occupied by kingRefNation
        refCol.population = 9; // 9/10 = 90%
        refCol.x = 20;
        refCol.y = 20;
        state->addColony(refCol);

        auto res = TurnSystem::advanceTurn(*state, gd);
        assert(state->isRevolutionDefeat());
        bool foundLosing3 = false;
        for (const auto& a : res.alerts) {
            if (a.kind == TurnAlertKind::RevolutionDefeatPopulation && a.dialogName == "LOSING3") {
                foundLosing3 = true;
            }
        }
        assert(foundLosing3);
    }

    // Calendar triggers: 1600 TIMECHANGE, 1790 SOONRETIRING0, 1800 RETIRING, 1840 SOONRETIRING1, 1850 RETIRING2
    auto checkCalendarAlert = [&](uint16_t startYear, uint16_t autumn, bool rev,
                                  TurnAlertKind expectedKind, const std::string& expectedDlg) {
        auto state = createBlankMapState();
        Colonize::ColonyData col{};
        std::snprintf(col.name, sizeof(col.name), "ColonyA");
        col.nation = 0;
        col.population = 2;
        col.x = 15;
        col.y = 15;
        state->addColony(col);
        state->getHeader().year = startYear;
        state->getHeader().autumn = autumn;
        state->getHeader().turn = 2;
        state->setRevolution(rev);
        auto res = TurnSystem::advanceTurn(*state, gd);
        bool matched = false;
        for (const auto& a : res.alerts) {
            if (a.kind == expectedKind && a.dialogName == expectedDlg) {
                matched = true;
            }
        }
        assert(matched);
    };
    checkCalendarAlert(1599, 0, false, TurnAlertKind::TimeScaleChange, "TIMECHANGE");
    checkCalendarAlert(1789, 1, false, TurnAlertKind::RetiringSoon, "SOONRETIRING0");
    checkCalendarAlert(1799, 1, false, TurnAlertKind::MandatoryRetirement, "RETIRING");
    checkCalendarAlert(1839, 1, true, TurnAlertKind::RetiringSoon, "SOONRETIRING1");
    checkCalendarAlert(1849, 1, true, TurnAlertKind::MandatoryRetirement, "RETIRING2");

    // Continuing past 1800 / 1850 after MandatoryRetirement must not re-trigger retirement alerts
    {
        auto checkNoRepeatAfterContinue = [&](uint16_t startYear, bool rev, const std::string& expectedDlg) {
            auto state = createBlankMapState();
            Colonize::ColonyData col{};
            std::snprintf(col.name, sizeof(col.name), "ColonyA");
            col.nation = 0;
            col.population = 2;
            col.x = 15;
            col.y = 15;
            state->addColony(col);
            state->getHeader().year = startYear;
            state->getHeader().autumn = 1;
            state->getHeader().turn = 2;
            state->setRevolution(rev);

            auto res1 = TurnSystem::advanceTurn(*state, gd);
            assert(state->isRetirementScored());
            assert(res1.isGameOver);
            bool foundFirst = false;
            for (const auto& a : res1.alerts) {
                if (a.kind == TurnAlertKind::MandatoryRetirement && a.dialogName == expectedDlg) {
                    foundFirst = true;
                }
            }
            assert(foundFirst);

            // Subsequent turns after choosing "Keep playing anyway." should not re-emit retirement
            auto res2 = TurnSystem::advanceTurn(*state, gd);
            assert(!res2.isGameOver);
            for (const auto& a : res2.alerts) {
                assert(a.kind != TurnAlertKind::MandatoryRetirement);
                assert(a.kind != TurnAlertKind::RetiringSoon);
            }
            auto res3 = TurnSystem::advanceTurn(*state, gd);
            assert(!res3.isGameOver);
            for (const auto& a : res3.alerts) {
                assert(a.kind != TurnAlertKind::MandatoryRetirement);
                assert(a.kind != TurnAlertKind::RetiringSoon);
            }
        };
        checkNoRepeatAfterContinue(1799, false, "RETIRING");
        checkNoRepeatAfterContinue(1849, true, "RETIRING2");
    }

    // Pre-revolution elimination (@LOSENOCOLONIES, DOS 0x2F2CF: requires year >= 1600)
    {
        auto stateEarly = createBlankMapState();
        stateEarly->getHeader().year = 1598;
        stateEarly->getHeader().turn = 5;
        auto resEarly = TurnSystem::advanceTurn(*stateEarly, gd);
        assert(!stateEarly->isRevolutionDefeat());
        for (const auto& a : resEarly.alerts) {
            assert(a.kind != TurnAlertKind::LoseNoColonies);
        }

        auto state = createBlankMapState();
        state->getHeader().year = 1599;
        state->getHeader().turn = 107; // Advances calendar to 1600
        Colonize::UnitData ship{};
        ship.owner = 0;
        ship.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
        ship.x = 5;
        ship.y = 5;
        state->addUnit(ship);
        auto res = TurnSystem::advanceTurn(*state, gd);
        bool foundElim = false;
        for (const auto& a : res.alerts) {
            if (a.kind == TurnAlertKind::LoseNoColonies && a.dialogName == "LOSENOCOLONIES") {
                foundElim = true;
            }
        }
        assert(foundElim);
        assert(res.isGameOver);
    }
    std::cout << "  PASS test_hall_of_fame_and_endgame\n";
}

// Story 12.5: Galleon Treasure liquidation, Silver mine depletion, Brewster RecruitChoice & Royal events
void test_economy_trade_and_crown_events() {
    std::cout << "[12.5] Testing Treasure liquidation, Silver depletion, Brewster & Crown events...\n";
    auto gd = loadGameData();

    // 1. Galleon carrying Treasure arriving ExpectedSoonInEurope -> InPort
    {
        auto state = createBlankMapState();
        state->setTaxRate(Colonize::Nation::English, 10);
        state->setGold(Colonize::Nation::English, 100);

        Colonize::UnitData galleon{};
        galleon.owner = 0;
        galleon.type = static_cast<uint8_t>(Colonize::UnitType::Galleon);
        galleon.setEuropeTransitState(Colonize::EuropeTransitState::ExpectedSoonInEurope, 0);
        galleon.setTransitTurns(1);
        int gIdx = state->addUnit(galleon);

        Colonize::UnitData treasure{};
        treasure.owner = 0;
        treasure.type = static_cast<uint8_t>(Colonize::UnitType::Treasure);
        treasure.profession = 20; // 2000 gold
        treasure.setEuropeTransitState(Colonize::EuropeTransitState::ExpectedSoonInEurope, 0);
        treasure.transportChain.nextUnitIdx = static_cast<int16_t>(gIdx);
        treasure.transportChain.prevUnitIdx = -1;
        int tIdx = state->addUnit(treasure);
        state->getUnit(gIdx)->transportChain.prevUnitIdx = static_cast<int16_t>(tIdx);

        // Keep one colonist so LOSENOCOLONIES doesn't fire
        Colonize::UnitData dummy{};
        dummy.owner = 0;
        dummy.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
        dummy.x = 10;
        dummy.y = 10;
        state->addUnit(dummy);

        auto res = TurnSystem::advanceTurn(*state, gd);
        assert(state->getGold(Colonize::Nation::English) == 100 + 1800);
        bool foundLoot = false;
        for (const auto& a : res.alerts) {
            if (a.kind == TurnAlertKind::TreasureDelivered && a.dialogName == "LOOTCASH") {
                foundLoot = true;
                assert(a.placeholderNumber0 == 2000);
                assert(a.placeholderNumber1 == 10);
                assert(a.placeholderNumber2 == 1800);
            }
        }
        assert(foundLoot);
        // Treasure unit should be removed
        for (const auto& u : state->getUnits()) {
            assert(u.type != static_cast<uint8_t>(Colonize::UnitType::Treasure));
        }
    }

    // 2. Silver mine depletion helper & colonyTickAccum mod 50 simulation (DOS 0x2E952)
    {
        auto state = createBlankMapState();
        assert(TurnSystem::depleteSilverMine(*state, 12, 12));
        assert((state->getTile(1, 12, 12).full & 0x04) != 0);
        assert(!TurnSystem::depleteSilverMine(*state, 12, 12));

        // Simulation depletion when colonyTickAccum >= 50 with worked silver deposit
        Colonize::MapTile mtn{};
        mtn.full = 0xA2; // Mountain (0xA0) + Grassland base (non-forest, non-arctic)
        int silverX = -1, silverY = -1;
        for (int ty = 4; ty <= 35 && silverX < 0; ++ty) {
            for (int tx = 4; tx <= 35; ++tx) {
                state->setTile(0, tx, ty, mtn);
                if (Colony::getPrimeResourceAtTile(tx, ty, *state, &gd) == 12) {
                    silverX = tx;
                    silverY = ty;
                    break;
                }
            }
        }
        assert(silverX >= 4 && silverY >= 4);
        Colonize::ColonyData col{};
        std::snprintf(col.name, sizeof(col.name), "Potosi");
        col.nation = 0;
        col.population = 1;
        col.x = static_cast<uint8_t>(silverX - 1);
        col.y = static_cast<uint8_t>(silverY);
        col.stock[0] = 50;
        col.occupation[0] = 7; // Silver Miner
        col.profession[0] = 7;
        col.tiles[1] = 0;      // East tile (silverX, silverY)
        col.colonyTickAccum = 50;
        state->addColony(col);
        auto depRes = TurnSystem::advanceTurn(*state, gd);
        assert((state->getTile(1, silverX, silverY).full & 0x04) != 0);
        assert(state->getColonies()[0].colonyTickAccum < 50);
        bool sawDepletion = false;
        for (const auto& a : depRes.alerts) {
            if (a.kind == TurnAlertKind::MineDepleted && a.dialogName == "DEPLETION") {
                sawDepletion = true;
            }
        }
        assert(sawDepletion);
    }

    // 3. William Brewster cross immigration choice (@RECRUITCHOOSE)
    {
        auto state = createBlankMapState();
        state->setFoundingFatherOwner(Colonize::FoundingFatherId::WilliamBrewster, 0);
        state->setCrosses(Colonize::Nation::English, 20);
        Colonize::UnitData dummy{};
        dummy.owner = 0;
        dummy.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
        dummy.x = 10;
        dummy.y = 10;
        state->addUnit(dummy);

        auto res = TurnSystem::advanceTurn(*state, gd);
        bool foundBrewster = false;
        for (const auto& a : res.alerts) {
            if (a.kind == TurnAlertKind::BrewsterRecruitChoice && a.dialogName == "RECRUITCHOOSE") {
                foundBrewster = true;
            }
        }
        assert(foundBrewster);
    }

    // 4. DOS Royal Tax cadence, pressure, grant & petition formulas (0x35F73 & 0x348CA)
    {
        assert(TurnSystem::calculateRoyalTaxInterval(1550, Colonize::Difficulty::Discoverer, true) == 22);
        assert(TurnSystem::calculateRoyalTaxInterval(1550, Colonize::Difficulty::Conquistador, true) == 18);
        assert(TurnSystem::calculateRoyalTaxInterval(1550, Colonize::Difficulty::Viceroy, true) == 14);
        assert(TurnSystem::calculateRoyalTaxInterval(1760, Colonize::Difficulty::Viceroy, true) == 5);
        assert(TurnSystem::calculateRoyalTaxPressure(500, 1200, 30, 10, 4, 60) == 768);

        int taxInc = 0;
        assert(TurnSystem::calculateRoyalGrant(0, Colonize::Difficulty::Conquistador, true, taxInc) == 400);
        assert(taxInc == 6);

        auto pRaise = TurnSystem::evaluateRoyalTaxPetition(5, 12, Colonize::Difficulty::Conquistador, -1, 1);
        assert(pRaise.dialogName == "KINGRAISE" && pRaise.taxDelta == 2);
        auto pLower = TurnSystem::evaluateRoyalTaxPetition(20, 12, Colonize::Difficulty::Conquistador, 1, 2);
        assert(pLower.dialogName == "KINGLOWER" && pLower.taxDelta == -2);
        auto pNone = TurnSystem::evaluateRoyalTaxPetition(20, 12, Colonize::Difficulty::Conquistador, 2, 1);
        assert(pNone.dialogName == "KINGNOTHING" && pNone.taxDelta == 0);

        auto state = createBlankMapState();
        // Conquistador pre-1600 interval = 18; turn 35 -> 36 (>= 30 && 36 % 18 == 0)
        state->getHeader().year = 1527;
        state->getHeader().turn = 35;
        state->setTaxRate(Colonize::Nation::English, 10);
        state->setGold(Colonize::Nation::English, 5000);
        Colonize::ColonyData col{};
        std::snprintf(col.name, sizeof(col.name), "Boston");
        col.nation = 0;
        col.population = 2;
        col.x = 15;
        col.y = 15;
        state->addColony(col);

        auto res = TurnSystem::advanceTurn(*state, gd);
        bool foundTaxOrVictory = false;
        for (const auto& a : res.alerts) {
            if (a.kind == TurnAlertKind::TaxHikeDemand ||
                (a.kind == TurnAlertKind::RoyalEvent && a.dialogName == "KINGVICTORY")) {
                foundTaxOrVictory = true;
            }
        }
        assert(foundTaxOrVictory);
    }
    std::cout << "  PASS test_economy_trade_and_crown_events\n";
}

// Story 12.6: Pillage terrain improvements & JoinColony
void test_pillage_and_join_colony() {
    std::cout << "[12.6] Testing executePillage & joinColony...\n";
    auto gd = loadGameData();
    auto state = createBlankMapState();

    // Put plowed (0x20|0x40) + road (0x08) on tile (12, 12)
    auto t1 = state->getTile(1, 12, 12);
    t1.full |= (0x08 | 0x20 | 0x40);
    state->setTile(1, 12, 12, t1);

    Colonize::UnitData soldier{};
    soldier.owner = 0;
    soldier.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    soldier.x = 12;
    soldier.y = 12;
    int sIdx = state->addUnit(soldier);

    assert(UnitActionSystem::canPillage(*state, 12, 12));
    assert(UnitActionSystem::executePillage(*state, gd, sIdx));
    // First pillage strips plowed
    assert((state->getTile(1, 12, 12).full & (0x20 | 0x40)) == 0);
    assert((state->getTile(1, 12, 12).full & 0x08) != 0);

    // Second pillage strips road
    assert(UnitActionSystem::executePillage(*state, gd, sIdx));
    assert((state->getTile(1, 12, 12).full & 0x08) == 0);
    assert(!UnitActionSystem::canPillage(*state, 12, 12));

    // JoinColony
    Colonize::ColonyData col{};
    std::snprintf(col.name, sizeof(col.name), "Roanoke");
    col.nation = 0;
    col.population = 1;
    col.x = 14;
    col.y = 14;
    int cid = state->addColony(col);
    state->getUnit(sIdx)->x = 14;
    state->getUnit(sIdx)->y = 14;

    auto* colPtr = state->getColony(cid);
    assert(Colony::canAddUnitToColony(*colPtr, sIdx, *state));
    assert(Colony::addUnitToColony(*colPtr, *state, sIdx) >= 0);
    assert(colPtr->population == 2);
    assert(state->getUnit(sIdx) == nullptr && state->getUnits().empty());
    std::cout << "  PASS test_pillage_and_join_colony\n";
}

// Story 12.7: Tutorial bitfields (1..19) & ColonyReportOptions alert gating
void test_tutorials_and_colony_report_options() {
    std::cout << "[12.7] Testing Tutorial flags 1..19 & ColonyReportOptions gating...\n";
    auto gd = loadGameData();
    auto state = createBlankMapState();

    // All 19 tutorial bits independently round-trip
    for (int id = 1; id <= 19; ++id) {
        assert(!state->isTutorialShown(id));
        state->setTutorialShown(id, true);
        assert(state->isTutorialShown(id));
        for (int other = id + 1; other <= 19; ++other) {
            assert(!state->isTutorialShown(other));
        }
    }

    // ColonyReportOptions gating
    state->setReportToolsNeededForProductionEnabled(false);
    state->setReportFoodShortagesEnabled(false);
    state->setReportRawMaterialsShortagesEnabled(true);

    Colonize::ColonyData col{};
    std::snprintf(col.name, sizeof(col.name), "Plymouth");
    col.nation = 0;
    col.population = 2;
    col.x = 16;
    col.y = 16;
    col.buildingInProduction = 1; // Fort requires 100 tools
    col.hammers = 120;
    col.stock[0] = 0; // food starving
    col.occupation[0] = 13; // Master Carpenter -> Lumber
    col.profession[0] = static_cast<uint8_t>(Colonize::Profession::MasterCarpenter);
    col.occupation[1] = 17; // Statesman
    col.profession[1] = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    col.buildings.carpentersShop = 1;
    col.buildings.townHall = 1;
    state->addColony(col);

    auto res = TurnSystem::advanceTurn(*state, gd);
    bool hasNeedTools = false;
    bool hasFoodAlert = false;
    bool hasLumberShortage = false;
    for (const auto& a : res.alerts) {
        if (a.kind == TurnAlertKind::NeedTools) hasNeedTools = true;
        if (a.kind == TurnAlertKind::FoodDepleting ||
            a.kind == TurnAlertKind::ColonyStarvation ||
            a.kind == TurnAlertKind::ColonyVanished) hasFoodAlert = true;
        if (a.kind == TurnAlertKind::RawMaterialShortage && a.dialogName == "LUMBER") {
            hasLumberShortage = true;
        }
    }
    assert(!hasNeedTools && "NeedTools must be suppressed when reportToolsNeededForProduction=0");
    assert(!hasFoodAlert && "Food shortage alert must be suppressed when reportFoodShortages=0");
    assert(hasLumberShortage && "Carpenter with 0 lumber must emit LUMBER shortage when enabled");
    std::cout << "  PASS test_tutorials_and_colony_report_options\n";
}

// Story 12.8: Aztec / Inca discovery WoodcutEvent triggers
void test_empire_woodcut_triggers() {
    std::cout << "[12.8] Testing Inca & Aztec map explore woodcut triggers...\n";
    auto state = createBlankMapState();

    Colonize::TribeData inca{};
    inca.nation = 4; // Normalized 0 -> Inca
    inca.x = 10;
    inca.y = 10;
    state->getTribes().push_back(inca);

    Colonize::TribeData aztec{};
    aztec.nation = 5; // Normalized 1 -> Aztec
    aztec.x = 20;
    aztec.y = 20;
    state->getTribes().push_back(aztec);

    auto ev1 = TurnSystem::checkMapExploreMilestones(*state, 10, 10);
    assert(ev1.has_value() && *ev1 == WoodcutEvent::TheIncaNation);
    assert(state->getHeader().events.theIncaNation == 1);

    auto ev2 = TurnSystem::checkMapExploreMilestones(*state, 20, 20);
    assert(ev2.has_value() && *ev2 == WoodcutEvent::TheAztecEmpire);
    assert(state->getHeader().events.theAztecEmpire == 1);

    // Subsequent reveal does not re-trigger
    assert(!TurnSystem::checkMapExploreMilestones(*state, 10, 10).has_value());
    assert(!TurnSystem::checkMapExploreMilestones(*state, 20, 20).has_value());
    std::cout << "  PASS test_empire_woodcut_triggers\n";
}

// Regression checks for code review fixes
void test_code_review_regressions() {
    std::cout << "[Review] Running Epic 12 code review regression tests...\n";
    auto gd = loadGameData();

    // 1. HallOfFame: truncated file keeps unread slots invalid; 5th-place tie returns false
    {
        const std::string truncPath = ViceroyTest::getTempArtifactPath("test_epic12_trunc_hof.dat").string();

        HallOfFame hof;
        for (int i = 0; i < 5; ++i) {
            HallOfFameEntry e{};
            std::snprintf(e.name, sizeof(e.name), "Rank%d", i);
            e.nation = 0;
            e.year = 1700;
            e.inRevolution = 1;
            e.wonIndependence = 1;
            e.difficulty = 2;
            e.score = static_cast<int16_t>(500 - i * 50); // 500, 450, 400, 350, 300
            e.ratingPercent = static_cast<int16_t>(GameState::calculateColonizationRating(
                e.score, Colonize::Difficulty::Conquistador));
            e.rankIndex = static_cast<int16_t>(GameState::calculateEpitaphRank(
                e.score, Colonize::Difficulty::Conquistador));
            assert(hof.recordEntry(e));
        }

        // Tie at 5th place (ratingPercent matching Rank4) should NOT displace existing 5th-place entry
        HallOfFameEntry tieEntry{};
        std::snprintf(tieEntry.name, sizeof(tieEntry.name), "TiedEntry");
        tieEntry.nation = 1;
        tieEntry.year = 1705;
        tieEntry.wonIndependence = 0;
        tieEntry.difficulty = 2;
        tieEntry.score = 300;
        tieEntry.ratingPercent = static_cast<int16_t>(GameState::calculateColonizationRating(
            tieEntry.score, Colonize::Difficulty::Conquistador));
        tieEntry.rankIndex = static_cast<int16_t>(GameState::calculateEpitaphRank(
            tieEntry.score, Colonize::Difficulty::Conquistador));
        assert(!hof.recordEntry(tieEntry) && "Tying 5th place must return false when not kept");
        assert(std::string(hof.getValidEntries()[4].name) == "Rank4");

        // Write a truncated 2-entry file (84 bytes < 210 bytes)
        {
            std::ofstream out(truncPath, std::ios::binary | std::ios::trunc);
            assert(out.is_open());
            auto valid = hof.getValidEntries();
            out.write(reinterpret_cast<const char*>(valid.data()),
                      static_cast<std::streamsize>(2 * sizeof(HallOfFameEntry)));
        }
        HallOfFame loaded;
        assert(loaded.loadFromFile(truncPath));
        assert(loaded.getValidEntries().size() == 2 && "Truncated HOF must keep unread slots invalid");

        // Partial trailing record (non-multiple of HallOfFameEntry) must fail and preserve prior entries
        {
            std::ofstream out(truncPath, std::ios::binary | std::ios::trunc);
            assert(out.is_open());
            auto valid = hof.getValidEntries();
            out.write(reinterpret_cast<const char*>(valid.data()),
                      static_cast<std::streamsize>(sizeof(HallOfFameEntry) + 17));
        }
        assert(!loaded.loadFromFile(truncPath));
        assert(loaded.getValidEntries().size() == 2);
        std::filesystem::remove(truncPath);
    }

    // 2. Galleon arriving with BOTH Colonist and Treasure liquidates Treasure & clears transport chains cleanly
    {
        auto state = createBlankMapState();
        state->setTaxRate(Colonize::Nation::English, 10);
        state->setGold(Colonize::Nation::English, 0);

        Colonize::UnitData galleon{};
        galleon.owner = 0;
        galleon.type = static_cast<uint8_t>(Colonize::UnitType::Galleon);
        galleon.setEuropeTransitState(Colonize::EuropeTransitState::ExpectedSoonInEurope, 0);
        galleon.setTransitTurns(1);
        int gIdx = state->addUnit(galleon);

        Colonize::UnitData colonist{};
        colonist.owner = 0;
        colonist.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
        colonist.setEuropeTransitState(Colonize::EuropeTransitState::ExpectedSoonInEurope, 0);
        int cIdx = state->addUnit(colonist);

        Colonize::UnitData treasure{};
        treasure.owner = 0;
        treasure.type = static_cast<uint8_t>(Colonize::UnitType::Treasure);
        treasure.profession = 15; // 1500g
        treasure.setEuropeTransitState(Colonize::EuropeTransitState::ExpectedSoonInEurope, 0);
        int tIdx = state->addUnit(treasure);

        // Link chain: gIdx <-> cIdx <-> tIdx
        state->getUnit(gIdx)->transportChain.prevUnitIdx = static_cast<int16_t>(cIdx);
        state->getUnit(gIdx)->transportChain.nextUnitIdx = -1;
        state->getUnit(cIdx)->transportChain.prevUnitIdx = static_cast<int16_t>(tIdx);
        state->getUnit(cIdx)->transportChain.nextUnitIdx = static_cast<int16_t>(gIdx);
        state->getUnit(tIdx)->transportChain.prevUnitIdx = -1;
        state->getUnit(tIdx)->transportChain.nextUnitIdx = static_cast<int16_t>(cIdx);

        TurnSystem::advanceTurn(*state, gd);
        assert(state->getGold(Colonize::Nation::English) == 1350);
        assert(state->getUnits().size() == 2); // Galleon + Colonist remain
        assert(state->getUnit(0)->getEuropeTransitState() == Colonize::EuropeTransitState::InPort ||
               state->getUnit(0)->getEuropeTransitState() == Colonize::EuropeTransitState::InEurope);
        assert(MovementSystem::getContainedUnits(*state, gd, 0).empty());
        assert(state->getUnit(1)->getEuropeTransitState() == Colonize::EuropeTransitState::Docks ||
               state->getUnit(1)->getEuropeTransitState() == Colonize::EuropeTransitState::InEurope);
        for (int i = 0; i < static_cast<int>(state->getUnits().size()); ++i) {
            const auto& u = state->getUnits()[i];
            assert(u.type != static_cast<uint8_t>(Colonize::UnitType::Treasure));
            const int16_t prv = u.transportChain.prevUnitIdx;
            const int16_t nxt = u.transportChain.nextUnitIdx;
            assert(prv == -1 || (prv >= 0 && prv < 2 && prv != i));
            assert(nxt == -1 || (nxt >= 0 && nxt < 2 && nxt != i));
        }
    }

    // 3. Dialog longest-key-first placeholder substitution (%NUMBER0%% vs %NUMBER0)
    {
        DialogSpec spec;
        spec.lines = {"Tax rate is {%NUMBER0%%}."};
        Dialog dlg(spec);
        dlg.setPlaceholder("%NUMBER0", "10");
        dlg.setPlaceholder("%NUMBER0%", "10%");
        dlg.setPlaceholder("%NUMBER0%%", "10%");
        auto processed = dlg.getProcessedLines();
        assert(processed.size() == 1);
        assert(processed[0].getPlainText() == "Tax rate is 10%.");
    }

    // 4. SoundManager mute/unmute invariant across background & event toggles
    {
        SoundManager sm;
        sm.setBackgroundMusicEnabled(false);
        sm.setEventMusicEnabled(false);
        assert(sm.isMusicMuted());
        sm.setBackgroundMusicEnabled(true);
        assert(!sm.isMusicMuted());
    }

    // 5. Silver mine depletion uses occupation == 7 (not profession == 7)
    {
        auto state = createBlankMapState(40, 40, 0x02);
        int silverX = -1, silverY = -1;
        for (int y = 10; y < 25 && silverX < 0; ++y) {
            for (int x = 10; x < 25; ++x) {
                Colonize::MapTile mt{};
                mt.full = 0xA2; // Mountain
                state->setTile(0, x, y, mt);
                if (Colony::getPrimeResourceAtTile(x, y, *state, &gd) == 12) {
                    silverX = x;
                    silverY = y;
                    break;
                }
            }
        }
        assert(silverX >= 0 && silverY >= 0 && "Must locate prime mountain tile");

        // Place colony at (silverX + 1, silverY) so (silverX, silverY) is West slot (dir 3)
        Colonize::ColonyData col{};
        std::snprintf(col.name, sizeof(col.name), "Potosi");
        col.nation = 0;
        col.population = 1;
        col.x = static_cast<uint8_t>(silverX + 1);
        col.y = static_cast<uint8_t>(silverY);
        std::memset(col.tiles, -1, sizeof(col.tiles));
        const int westDir = Colony::getTileIndexFromOffset(-1, 0);
        assert(westDir >= 0);
        col.tiles[westDir] = 0; // West tile = (silverX, silverY)

        // First: Expert Silver Miner (profession=7) doing Food (occupation=0) must NOT deplete mine
        col.profession[0] = 7;
        col.occupation[0] = 0;
        col.stock[0] = 100;
        int cid = state->addColony(col);
        std::srand(12345);
        for (int t = 0; t < 200; ++t) {
            TurnSystem::advanceTurn(*state, gd);
            state->getColony(cid)->stock[0] = 100;
        }
        assert((state->getTile(1, silverX, silverY).full & 0x04) == 0 &&
               "Non-silver occupation must not deplete silver mine");

        // Second: Non-specialist Free Colonist (profession=19) doing Silver (occupation=7) MUST deplete mine
        auto* cPtr = state->getColony(cid);
        cPtr->profession[0] = 19; // Free Colonist
        cPtr->occupation[0] = 7;  // Mining Silver
        bool depletedAlert = false;
        std::srand(12345);
        for (int t = 0; t < 500 && !depletedAlert; ++t) {
            cPtr->stock[0] = 100;
            auto res = TurnSystem::advanceTurn(*state, gd);
            for (const auto& a : res.alerts) {
                if (a.kind == TurnAlertKind::MineDepleted) {
                    depletedAlert = true;
                }
            }
        }
        assert(depletedAlert && "Silver occupation must deplete mountain silver deposit");
        assert((state->getTile(1, silverX, silverY).full & 0x04) != 0);
    }

    // 6. All 19 TUTORIAL entries exist in GAME.TXT
    for (int id = 1; id <= 19; ++id) {
        const std::string key = "TUTORIAL" + std::to_string(id);
        const auto* entry = gd.getGameEntry(key);
        assert(entry != nullptr && !entry->lines.empty() && "Missing TUTORIAL entry in GAME.TXT");
    }

    // 7. DOS Crown petition & Royal Grant formulas cover KINGLOWER, KINGNOTHING, KINGRAISE & KINGFUND
    {
        auto pLower = TurnSystem::evaluateRoyalTaxPetition(20, 12, Colonize::Difficulty::Conquistador, 1, 2);
        assert(pLower.dialogName == "KINGLOWER" && pLower.taxDelta == -2);

        auto pNone = TurnSystem::evaluateRoyalTaxPetition(20, 12, Colonize::Difficulty::Conquistador, 2, 1);
        assert(pNone.dialogName == "KINGNOTHING" && pNone.taxDelta == 0);

        auto pRaise = TurnSystem::evaluateRoyalTaxPetition(5, 12, Colonize::Difficulty::Conquistador, 1, 1);
        assert(pRaise.dialogName == "KINGRAISE" && pRaise.taxDelta == 2);

        int grantTaxInc = 0;
        assert(TurnSystem::calculateRoyalGrant(0, Colonize::Difficulty::Discoverer, true, grantTaxInc) == 600);
        assert(grantTaxInc == 5);
        assert(TurnSystem::calculateRoyalGrant(4, Colonize::Difficulty::Viceroy, true, grantTaxInc) == 100);
        assert(grantTaxInc == 11);
    }

    // 8. SoL 10%+4% hysteresis and 10 - difficulty Tory inefficiency thresholds (DOS 0x2DA80)
    {
        auto state = createBlankMapState(); // Conquistador => threshold = 10 - 2 = 8 Tories
        Colonize::ColonyData col{};
        std::snprintf(col.name, sizeof(col.name), "Roanoke");
        col.nation = 0;
        col.population = 10;
        col.x = 15;
        col.y = 15;
        col.stock[0] = 50;
        col.rebelDivisor = 1000;
        col.rebelDividend = 350; // 35% -> ~34% post-EMA -> 7 Tories (< 8) -> efficient
        state->addColony(col);
        TurnSystem::advanceTurn(*state, gd);
        assert((state->getColonies()[0].statusFlags & Colony::kColonyFlagToryInefficient) == 0);

        // Drop SoL to 10% -> 9 Tories (>= 8) -> sets Tory inefficiency bit & emits INEFFICIENT
        state->getColonies()[0].rebelDivisor = 1000;
        state->getColonies()[0].rebelDividend = 100;
        auto resIneff = TurnSystem::advanceTurn(*state, gd);
        assert((state->getColonies()[0].statusFlags & Colony::kColonyFlagToryInefficient) != 0);
        bool sawIneff = false;
        for (const auto& a : resIneff.alerts) {
            if (a.kind == TurnAlertKind::ToryInefficient && a.dialogName == "INEFFICIENT" && a.placeholderNumber0 == 8) {
                sawIneff = true;
            }
        }
        assert(sawIneff);

        // Increase SoL back to 40% -> ~39% post-EMA -> 6 Tories (< 8) -> clears Tory inefficiency bit & emits EFFICIENT
        state->getColonies()[0].rebelDivisor = 1000;
        state->getColonies()[0].rebelDividend = 400;
        auto resEff = TurnSystem::advanceTurn(*state, gd);
        assert((state->getColonies()[0].statusFlags & Colony::kColonyFlagToryInefficient) == 0);
        bool sawEff = false;
        for (const auto& a : resEff.alerts) {
            if (a.kind == TurnAlertKind::ToryEfficient && a.dialogName == "EFFICIENT") {
                sawEff = true;
            }
        }
        assert(sawEff);
    }

    // 9. calculateFinalScore does not double-count difficulty & uses (8 + (8 >> independenceOrder)) / 8
    {
        auto sDisc = GameState::createNewGame(Colonize::Difficulty::Discoverer, Colonize::Nation::English, "P1");
        auto sVice = GameState::createNewGame(Colonize::Difficulty::Viceroy, Colonize::Nation::English, "P2");
        sDisc->setGold(Colonize::Nation::English, 5000);
        sVice->setGold(Colonize::Nation::English, 5000);
        Colonize::UnitData c{};
        c.owner = 0;
        c.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
        c.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
        c.x = 10; c.y = 10;
        sDisc->addUnit(c);
        sVice->addUnit(c);
        int discScore = sDisc->calculateFinalScore(Colonize::Nation::English, gd);
        int viceScore = sVice->calculateFinalScore(Colonize::Nation::English, gd);
        assert(discScore == viceScore && "Total Score must not double-count difficulty");

        sDisc->setRevolutionVictory(true);
        sDisc->getHeader().year = 1785;
        int winFirst = sDisc->calculateFinalScore(Colonize::Nation::English, gd);
        assert(winFirst == discScore * 2);
        sDisc->getNation(1).nationFlags |= Colonize::kNationFlagIndependent;
        int winSecond = sDisc->calculateFinalScore(Colonize::Nation::English, gd);
        assert(winSecond == (discScore * 12) / 8); // 1.5x when 2nd to win independence

        // Post-declaration bells scale +1 per 100 bells, capped at +100 (DOS 0x3A544)
        sDisc->setIndependenceSigned(true);
        sDisc->setRevolutionVictory(false);
        sDisc->getNation(1).nationFlags = 0;
        sDisc->addPostInterventionBells(450); // +4 points before cap
        assert(sDisc->calculateFinalScore(Colonize::Nation::English, gd) == discScore + 4);
        sDisc->addPostInterventionBells(20000); // Capped at +100 points
        assert(sDisc->calculateFinalScore(Colonize::Nation::English, gd) == discScore + 100);
    }

    // 10. @KINGFRIGATE triggers every 8 turns with 0 human warships & enemy Privateer present
    {
        auto state = createBlankMapState();
        state->getHeader().turn = 7; // Advances to turn 8 (8 % 8 == 0)
        Colonize::ColonyData col{};
        std::snprintf(col.name, sizeof(col.name), "Plymouth");
        col.nation = 0;
        col.population = 1;
        col.x = 15; col.y = 15;
        col.stock[0] = 50;
        state->addColony(col);

        Colonize::UnitData priv{};
        priv.owner = 1;
        priv.type = static_cast<uint8_t>(Colonize::UnitType::Privateer);
        priv.x = 5; priv.y = 5;
        state->addUnit(priv);

        auto res = TurnSystem::advanceTurn(*state, gd);
        bool sawFrigate = false;
        for (const auto& a : res.alerts) {
            if (a.kind == TurnAlertKind::RoyalEvent && a.dialogName == "KINGFRIGATE") {
                sawFrigate = true;
            }
        }
        assert(sawFrigate && "KINGFRIGATE must fire when undefended against enemy Privateer");

        // Adding a human Frigate suppresses KINGFRIGATE
        Colonize::UnitData frig{};
        frig.owner = 0;
        frig.type = static_cast<uint8_t>(Colonize::UnitType::Frigate);
        frig.x = 6; frig.y = 6;
        state->addUnit(frig);
        state->getHeader().turn = 15; // Advances to turn 16
        auto res2 = TurnSystem::advanceTurn(*state, gd);
        for (const auto& a : res2.alerts) {
            assert(a.dialogName != "KINGFRIGATE");
        }
    }

    // 11. @KINGVICTORY uses kingWarOrIndepYearMod100 when available
    {
        std::string expectedCountry;
        if (const auto* countries = gd.getGameEntry("COUNTRIES")) {
            if (countries->lines.size() >= 2) {
                expectedCountry = countries->lines[1].getPlainText();
            }
        }
        bool sawVictory = false;
        for (unsigned seed = 1; seed <= 50 && !sawVictory; ++seed) {
            auto state = createBlankMapState();
            state->getHeader().year = 1527;
            state->getHeader().turn = 35; // Conquistador interval 18 -> turn 36 check
            state->getHeader().kingWarOrIndepYearMod100 = 2; // COUNTRIES[1]
            state->setTaxRate(Colonize::Nation::English, 80); // Negative tax pressure -> roll - ~398 < 100
            Colonize::ColonyData col{};
            std::snprintf(col.name, sizeof(col.name), "Jamestown");
            col.nation = 0;
            col.population = 1;
            col.x = 15; col.y = 15;
            col.stock[0] = 50;
            state->addColony(col);
            std::srand(seed);
            auto res = TurnSystem::advanceTurn(*state, gd);
            for (const auto& a : res.alerts) {
                if (a.kind == TurnAlertKind::RoyalEvent && a.dialogName == "KINGVICTORY") {
                    assert(a.placeholderString2 == expectedCountry);
                    sawVictory = true;
                }
            }
        }
        assert(sawVictory && "KINGVICTORY must use kingWarOrIndepYearMod100 opponent");
    }

    std::cout << "  PASS test_code_review_regressions\n";
}

void test_king_audience_ring_animation() {
    std::cout << "[KingAudience] Testing KING.SS + KING2.SS ring animation and overlay...\n";

    assert(Dialog::isKingPortraitAsset("KING.SS"));
    assert(Dialog::isKingPortraitAsset("king.ss"));
    assert(!Dialog::isKingPortraitAsset("MSS0.SS"));
    assert(!Dialog::isKingPortraitAsset("KING2.SS"));

    for (const char* name : {"KINGTAX", "KINGWIFE", "KINGWAR", "KINGNAVACT",
                             "KINGSTAMPACT", "KINGVICTORY", "KINGMERCY",
                             "KINGFUND", "KINGFRIGATE", "KINGRAISE",
                             "KINGLOWER", "KINGNOTHING", "KINGNEWWAR"}) {
        assert(getAdvisorAssetForDialog(name) == "KING.SS");
    }

    // Authentic MS-DOS timing (VICEROY.EXE 0x6b965, 0x6e50d):
    // 240 ticks initial delay at 60.8766 Hz, then 10 ticks per frame 0 -> 7, holding on 7.
    assert(Dialog::computeKingRingFrame(0.0f) == 0);
    assert(Dialog::computeKingRingFrame(Dialog::kKingRingInitialDelaySec - 0.01f) == 0);
    assert(Dialog::computeKingRingFrame(Dialog::kKingRingInitialDelaySec + 0.001f) == 1);
    assert(Dialog::computeKingRingFrame(
               Dialog::kKingRingInitialDelaySec + Dialog::kKingRingFrameDurationSec + 0.001f) == 2);
    assert(Dialog::computeKingRingFrame(
               Dialog::kKingRingInitialDelaySec + 6.0f * Dialog::kKingRingFrameDurationSec + 0.001f) == 7);
    assert(Dialog::computeKingRingFrame(60.0f) == 7);

    DialogSpec spec;
    spec.name = "KINGTAX";
    Dialog dlg(spec);
    assert(dlg.getPortraitAsset() == "KING.SS");
    assert(!dlg.hasExplicitPortraitAnimation());
    assert(dlg.getPortraitOverlayFrame() == 0);

    dlg.updatePortraitAnimation(1.0f);
    assert(dlg.hasExplicitPortraitAnimation());
    assert(dlg.getPortraitOverlayFrame() == 0);

    dlg.updatePortraitAnimation(Dialog::kKingRingInitialDelaySec);
    assert(dlg.getPortraitOverlayFrame() >= 1);

    dlg.updatePortraitAnimation(5.0f);
    assert(dlg.getPortraitOverlayFrame() == Dialog::kKingRingFrameCount - 1);

    dlg.resetPortraitAnimation();
    assert(!dlg.hasExplicitPortraitAnimation());
    assert(dlg.getPortraitOverlayFrame() == 0);

    KingAudienceScreen screen(KingAudienceType::TaxDemand, "KINGTAX");
    assert(screen.isOverlay());
    assert(screen.isResponsiveFullWindow());
    assert(!screen.supportsWindowedSubScreen());

    std::cout << "  PASS test_king_audience_ring_animation\n";
}

int main() {
    test_classic_limits_optional();
    test_music_scheduler_and_sound_sync();
    test_hall_of_fame_and_endgame();
    test_economy_trade_and_crown_events();
    test_pillage_and_join_colony();
    test_tutorials_and_colony_report_options();
    test_empire_woodcut_triggers();
    test_code_review_regressions();
    test_king_audience_ring_animation();
    std::cout << "\nALL EPIC 12 TESTS PASSED SUCCESSFULLY!\n";
    return 0;
}
