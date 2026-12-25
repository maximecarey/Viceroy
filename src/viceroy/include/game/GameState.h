#pragma once

#include "colonize/SaveGame.h"
#include "colonize/Map.h"
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace Colonize {
class GameData;
}

namespace Viceroy {

/**
 * Runtime game state class.
 * 
 * Represents the complete state of a running Colonization game.
 * Mirrors the save file structure from SaveGame.h but designed for
 * runtime manipulation during gameplay.
 */
class GameState {
public:
    GameState();
    ~GameState() = default;
    
    // Non-copyable, movable
    GameState(const GameState&) = delete;
    GameState& operator=(const GameState&) = delete;
    GameState(GameState&&) = default;
    GameState& operator=(GameState&&) = default;
    
    /**
     * Create a new game with the specified settings.
     * Initializes year 1492, spring, empty ocean map.
     */
    static std::unique_ptr<GameState> createNewGame(
        Colonize::Difficulty difficulty,
        Colonize::Nation nation,
        const std::string& leaderName,
        int mapWidth = Colonize::MAP_WIDTH,
        int mapHeight = Colonize::MAP_HEIGHT,
        bool initializeEmptyMap = true
    );
    
    /**
     * Load game state from a parsed save file.
     */
    static std::unique_ptr<GameState> loadFromSaveGame(
        const Colonize::SaveGame& save
    );
    
    /**
     * Serialize game state to a save file format.
     */
    Colonize::SaveGame toSaveGame() const;
    
    // ========================================================================
    // Time & Turn
    // ========================================================================
    
    uint16_t getYear() const { return _header.year; }
    void setYear(uint16_t year) { _header.year = year; }
    
    bool isAutumn() const { return _header.autumn != 0; }
    void setAutumn(bool autumn) { _header.autumn = autumn ? 1 : 0; }
    
    uint16_t getTurn() const { return _header.turn; }
    void setTurn(uint16_t turn) { _header.turn = turn; }

    uint16_t getMapWidth() const { return static_cast<uint16_t>(_map.width); }
    uint16_t getMapHeight() const { return static_cast<uint16_t>(_map.height); }
    
    /**
     * Advance to the next turn/season.
     */
    void advanceTurn();

    void setGameData(const Colonize::GameData* gameData) { _gameData = gameData; }
    const Colonize::GameData* getGameData() const { return _gameData; }
    
    // ========================================================================
    // Difficulty
    // ========================================================================
    
    Colonize::Difficulty getDifficulty() const { 
        return static_cast<Colonize::Difficulty>(_header.difficulty); 
    }
    void setDifficulty(Colonize::Difficulty difficulty) { 
        _header.difficulty = static_cast<uint8_t>(difficulty); 
    }
    
    // ========================================================================
    // Players
    // ========================================================================
    
    /**
     * Find which nation the human player controls.
     * @return Nation index (0-3) or -1 if none.
     */
    int getHumanPlayerIndex() const;
    
    Colonize::Nation getHumanNation() const;
    
    const Colonize::PlayerData& getPlayer(int index) const { return _players[index]; }
    Colonize::PlayerData& getPlayer(int index) { return _players[index]; }

    std::string getNewWorldName(int nationIndex) const;
    void setNewWorldName(int nationIndex, const std::string& name);

    bool hasPendingNewWorldDiscovery() const { return _pendingNewWorldDiscovery; }
    void setPendingNewWorldDiscovery(bool pending) { _pendingNewWorldDiscovery = pending; }

    Colonize::PlayerControl getPlayerControl(int index) const;
    void setPlayerControl(int index, Colonize::PlayerControl control);
    
    const std::array<Colonize::PlayerData, Colonize::NUM_NATIONS>& getPlayers() const { return _players; }

    int8_t getFoundingFatherOwner(int fatherIndex) const;
    int8_t getFoundingFatherOwner(Colonize::FoundingFatherId father) const;
    bool hasFoundingFather(uint8_t nation, Colonize::FoundingFatherId father) const;
    void setFoundingFatherOwner(int fatherIndex, int8_t nationIndex);
    void setFoundingFatherOwner(Colonize::FoundingFatherId father, int8_t nationIndex);

    int16_t getEuropeMarketVolume(int cargoIndex) const;
    void setEuropeMarketVolume(int cargoIndex, int16_t value);
    
    // ========================================================================
    // Nations
    // ========================================================================
    
    const Colonize::NationData& getNation(int index) const {
        return _nations[std::clamp(index, 0, Colonize::NUM_NATIONS - 1)];
    }
    Colonize::NationData& getNation(int index) {
        return _nations[std::clamp(index, 0, Colonize::NUM_NATIONS - 1)];
    }
    
    uint32_t getGold(Colonize::Nation nation) const {
        const int n = static_cast<int>(nation);
        return (n >= 0 && n < Colonize::NUM_NATIONS) ? _nations[n].gold : 0;
    }
    void setGold(Colonize::Nation nation, uint32_t gold) {
        const int n = static_cast<int>(nation);
        if (n >= 0 && n < Colonize::NUM_NATIONS) _nations[n].gold = gold;
    }

    uint8_t getTaxRate(Colonize::Nation nation) const {
        const int n = static_cast<int>(nation);
        return (n >= 0 && n < Colonize::NUM_NATIONS) ? _nations[n].taxRate : 0;
    }
    void setTaxRate(Colonize::Nation nation, uint8_t rate) {
        const int n = static_cast<int>(nation);
        if (n >= 0 && n < Colonize::NUM_NATIONS) _nations[n].taxRate = rate;
    }

    uint8_t getRecruit(Colonize::Nation nation, int slotIndex) const;
    void setRecruit(Colonize::Nation nation, int slotIndex, uint8_t recruitProfession);

    uint8_t getRecruitCount(Colonize::Nation nation) const {
        const int n = static_cast<int>(nation);
        return (n >= 0 && n < Colonize::NUM_NATIONS) ? _nations[n].recruitCount : 0;
    }
    void setRecruitCount(Colonize::Nation nation, uint8_t count) {
        const int n = static_cast<int>(nation);
        if (n >= 0 && n < Colonize::NUM_NATIONS) _nations[n].recruitCount = count;
    }

    uint16_t getLibertyBellsTotal(Colonize::Nation nation) const {
        const int n = static_cast<int>(nation);
        return (n >= 0 && n < Colonize::NUM_NATIONS) ? _nations[n].libertyBellsTotal : 0;
    }
    void setLibertyBellsTotal(Colonize::Nation nation, uint16_t value) {
        const int n = static_cast<int>(nation);
        if (n >= 0 && n < Colonize::NUM_NATIONS) _nations[n].libertyBellsTotal = value;
    }

    uint16_t getLibertyBellsLastTurn(Colonize::Nation nation) const {
        const int n = static_cast<int>(nation);
        return (n >= 0 && n < Colonize::NUM_NATIONS) ? _nations[n].libertyBellsLastTurn : 0;
    }
    void setLibertyBellsLastTurn(Colonize::Nation nation, uint16_t value) {
        const int n = static_cast<int>(nation);
        if (n >= 0 && n < Colonize::NUM_NATIONS) _nations[n].libertyBellsLastTurn = value;
    }

    uint16_t getArtilleryCount(Colonize::Nation nation) const {
        const int n = static_cast<int>(nation);
        return (n >= 0 && n < Colonize::NUM_NATIONS) ? _nations[n].artilleryCount : 0;
    }
    void setArtilleryCount(Colonize::Nation nation, uint16_t value) {
        const int n = static_cast<int>(nation);
        if (n >= 0 && n < Colonize::NUM_NATIONS) _nations[n].artilleryCount = value;
    }

    uint8_t getVillagesBurned(Colonize::Nation nation) const {
        const int n = static_cast<int>(nation);
        return (n >= 0 && n < Colonize::NUM_NATIONS) ? _nations[n].villagesBurned : 0;
    }
    void setVillagesBurned(Colonize::Nation nation, uint8_t value) {
        const int n = static_cast<int>(nation);
        if (n >= 0 && n < Colonize::NUM_NATIONS) _nations[n].villagesBurned = value;
    }

    uint16_t getBoycottBitmap(Colonize::Nation nation) const {
        const int n = static_cast<int>(nation);
        return (n >= 0 && n < Colonize::NUM_NATIONS) ? _nations[n].boycottBitmap : 0;
    }
    void setBoycottBitmap(Colonize::Nation nation, uint16_t bitmap) {
        const int n = static_cast<int>(nation);
        if (n >= 0 && n < Colonize::NUM_NATIONS) _nations[n].boycottBitmap = bitmap;
    }

    bool isCargoBoycotted(Colonize::Nation nation, Colonize::CargoType cargo) const;
    void setCargoBoycotted(Colonize::Nation nation, Colonize::CargoType cargo, bool boycotted);

    int16_t getNextFoundingFather(Colonize::Nation nation) const {
        const int n = static_cast<int>(nation);
        return (n >= 0 && n < Colonize::NUM_NATIONS) ? _nations[n].nextFoundingFather : -1;
    }
    void setNextFoundingFather(Colonize::Nation nation, int16_t fatherIndex) {
        const int n = static_cast<int>(nation);
        if (n >= 0 && n < Colonize::NUM_NATIONS) _nations[n].nextFoundingFather = fatherIndex;
    }

    uint16_t getFoundingFatherCount(Colonize::Nation nation) const {
        const int n = static_cast<int>(nation);
        return (n >= 0 && n < Colonize::NUM_NATIONS) ? _nations[n].foundingFatherCount : 0;
    }
    void setFoundingFatherCount(Colonize::Nation nation, uint16_t count) {
        const int n = static_cast<int>(nation);
        if (n >= 0 && n < Colonize::NUM_NATIONS) _nations[n].foundingFatherCount = count;
    }

    uint16_t getCrosses(Colonize::Nation nation) const {
        const int n = static_cast<int>(nation);
        return (n >= 0 && n < Colonize::NUM_NATIONS) ? _nations[n].crosses : 0;
    }
    void setCrosses(Colonize::Nation nation, uint16_t crosses) {
        const int n = static_cast<int>(nation);
        if (n >= 0 && n < Colonize::NUM_NATIONS) _nations[n].crosses = crosses;
    }

    uint16_t getLastSeaLaneX(Colonize::Nation nation) const {
        const int n = static_cast<int>(nation);
        return (n >= 0 && n < Colonize::NUM_NATIONS) ? _nations[n].lastSeaLaneX : 0;
    }
    uint16_t getLastSeaLaneY(Colonize::Nation nation) const {
        const int n = static_cast<int>(nation);
        return (n >= 0 && n < Colonize::NUM_NATIONS) ? _nations[n].lastSeaLaneY : 0;
    }
    void setLastSeaLane(Colonize::Nation nation, uint16_t x, uint16_t y) {
        const int n = static_cast<int>(nation);
        if (n >= 0 && n < Colonize::NUM_NATIONS) {
            _nations[n].lastSeaLaneX = x;
            _nations[n].lastSeaLaneY = y;
        }
    }

    const Colonize::TradeData& getTradeData(Colonize::Nation nation) const {
        return _nations[std::clamp(static_cast<int>(nation), 0, Colonize::NUM_NATIONS - 1)].trade;
    }
    Colonize::TradeData& getTradeData(Colonize::Nation nation) {
        return _nations[std::clamp(static_cast<int>(nation), 0, Colonize::NUM_NATIONS - 1)].trade;
    }

    uint8_t getEuroPrice(Colonize::Nation nation, Colonize::CargoType cargo) const;
    void setEuroPrice(Colonize::Nation nation, Colonize::CargoType cargo, uint8_t value);

    int16_t getTradeCounterNr(Colonize::Nation nation, Colonize::CargoType cargo) const;
    void setTradeCounterNr(Colonize::Nation nation, Colonize::CargoType cargo, int16_t value);

    int32_t getTradeGold(Colonize::Nation nation, Colonize::CargoType cargo) const;
    void setTradeGold(Colonize::Nation nation, Colonize::CargoType cargo, int32_t value);

    int32_t getTradeTons(Colonize::Nation nation, Colonize::CargoType cargo) const;
    void setTradeTons(Colonize::Nation nation, Colonize::CargoType cargo, int32_t value);

    int32_t getTradeTons2(Colonize::Nation nation, Colonize::CargoType cargo) const;
    void setTradeTons2(Colonize::Nation nation, Colonize::CargoType cargo, int32_t value);

    uint8_t getIndianRelation(Colonize::Nation nation, int tribeIndex) const;
    void setIndianRelation(Colonize::Nation nation, int tribeIndex, uint8_t relation);

    int16_t getNationRelation(int nationIndex) const;
    void setNationRelation(int nationIndex, int16_t relation);

    uint16_t getExpeditionaryForce(int unitTypeIndex) const;
    void setExpeditionaryForce(int unitTypeIndex, uint16_t count);

    uint16_t getInterventionForce(int unitTypeIndex) const;
    void setInterventionForce(int unitTypeIndex, uint16_t count);

    // ========================================================================
    // Revolution & Independence State (Epic 7)
    // ========================================================================

    bool isRevolution() const {
        return _header.gameOptions.revolutionActive != 0 || (_header.revolutionFlags & 0x01) != 0;
    }
    void setRevolution(bool rev) {
        _header.gameOptions.revolutionActive = rev ? 1 : 0;
        if (!rev) {
            _header.revolutionFlags &= ~0x01;
        }
    }

    bool isIndependenceSigned() const { return (_header.revolutionFlags & 0x02) != 0; }
    void setIndependenceSigned(bool signedState) {
        if (signedState) {
            _header.revolutionFlags |= 0x02;
        } else {
            _header.revolutionFlags &= ~0x02;
        }
    }

    bool isInterventionConsidered() const {
        return _header.gameOptions.interventionConsidered != 0 || (_header.revolutionFlags & 0x04) != 0;
    }
    void setInterventionConsidered(bool v) {
        _header.gameOptions.interventionConsidered = v ? 1 : 0;
        if (!v) _header.revolutionFlags &= ~0x04;
    }

    bool isForeignInterventionOccurred() const {
        return _header.gameOptions.foreignIntervention != 0 || (_header.revolutionFlags & 0x08) != 0;
    }
    void setForeignInterventionOccurred(bool v) {
        _header.gameOptions.foreignIntervention = v ? 1 : 0;
        if (v) {
            const int human = getHumanPlayerIndex();
            const int idx = (human >= 0 && human < Colonize::NUM_NATIONS) ? human : 0;
            _nations[idx].libertyBellsTotal = 0;
            _postInterventionBells = 0;
        } else {
            _header.revolutionFlags &= ~0x08;
        }
    }

    bool isRevolutionVictory() const {
        return _header.gameOptions.revolutionVictory != 0 || (_header.revolutionFlags & 0x10) != 0;
    }
    void setRevolutionVictory(bool v) {
        _header.gameOptions.revolutionVictory = v ? 1 : 0;
        if (!v) _header.revolutionFlags &= ~0x10;
    }

    bool isRevolutionDefeat() const {
        return _header.gameOptions.revolutionDefeat != 0 || (_header.revolutionFlags & 0x20) != 0;
    }
    void setRevolutionDefeat(bool v) {
        _header.gameOptions.revolutionDefeat = v ? 1 : 0;
        if (!v) _header.revolutionFlags &= ~0x20;
    }

    bool isRetirementScored() const {
        return (_header.revolutionFlags & 0x40) != 0;
    }
    void setRetirementScored(bool v) {
        if (v) {
            _header.revolutionFlags |= 0x40;
        } else {
            _header.revolutionFlags &= ~0x40;
        }
    }

    int getPostDeclarationBells() const { return _postDeclarationBells; }
    void setPostDeclarationBells(int bells) {
        _postDeclarationBells = bells;
        if (isRevolution() && !isForeignInterventionOccurred()) {
            const int human = getHumanPlayerIndex();
            const int idx = (human >= 0 && human < Colonize::NUM_NATIONS) ? human : 0;
            _nations[idx].libertyBellsTotal = static_cast<uint16_t>(std::max(0, std::min(65535, _postDeclarationBells)));
        }
    }
    void addPostDeclarationBells(int bells) {
        setPostDeclarationBells(_postDeclarationBells + bells);
    }

    int getPostInterventionBells() const { return _postInterventionBells; }
    void addPostInterventionBells(int bells) {
        _postInterventionBells += bells;
        if (isRevolution() && isForeignInterventionOccurred()) {
            const int human = getHumanPlayerIndex();
            const int idx = (human >= 0 && human < Colonize::NUM_NATIONS) ? human : 0;
            _nations[idx].libertyBellsTotal = static_cast<uint16_t>(std::max(0, std::min(65535, _postInterventionBells)));
        }
    }

    int getInterventionBellsThreshold() const { return _interventionBellsThreshold; }
    void setInterventionBellsThreshold(int bells) { _interventionBellsThreshold = bells; }

    int getLastKingBuyBells() const { return _lastKingBuyBells; }
    void setLastKingBuyBells(int bells) { _lastKingBuyBells = bells; }

    /**
     * Calculate nationwide Sons of Liberty sentiment (0-100%).
     */
    int calculateRebelSentiment(Colonize::Nation nation) const;

    /**
     * Count other European nations that have already declared/won independence (0..3).
     */
    int getIndependenceOrder(Colonize::Nation nation) const;

    /**
     * Calculate final game score according to official Colonization scoring rules.
     */
    int calculateFinalScore(Colonize::Nation nation, const Colonize::GameData& gameData) const;

    /**
     * Calculate Colonization Rating percentage (0..100%+) from raw score and difficulty
     * matching DOS VICEROY.EXE (0x3A84A): doubled = (mult * score) / 100, rating = doubled / 2.
     */
    static int calculateColonizationRating(int score, Colonize::Difficulty difficulty);

    /**
     * Determine historical/humorous epitaph rank index (-1..23) from @SCORE
     * matching DOS VICEROY.EXE (0x3A84A): largest i-1 in 0..23 where (i*i)/3 < doubled,
     * or -1 when unranked (doubled <= 0).
     */
    static int calculateEpitaphRank(int score, Colonize::Difficulty difficulty);

    /**
     * Legacy overload assuming Discoverer difficulty and clamping to 0..23.
     */
    static int calculateEpitaphRank(int score);
    
    // ========================================================================
    // Map
    // ========================================================================
    
    const Colonize::MapData& getMapData() const { return _map; }
    Colonize::MapData& getMapData() { return _map; }
    void resizeMap(int width, int height);
    void setMapData(const Colonize::MapData& map);
    
    Colonize::MapTile getTile(int layer, int x, int y) const;
    void setTile(int layer, int x, int y, Colonize::MapTile tile);

    // ========================================================================
    // MS-DOS Derived Summary & Connectivity Sync
    // ========================================================================

    bool isDosStatsDirty() const { return _dosStatsDirty; }
    void markDosStatsDirty(bool dirty = true) { _dosStatsDirty = dirty; }
    bool isTailConnectivityDirty() const { return _tailConnectivityDirty; }
    void markTailConnectivityDirty(bool dirty = true) { _tailConnectivityDirty = dirty; }
    void refreshDosSummaryTables(const Colonize::GameData* gameData = nullptr);
    void recomputeTailConnectivity();
    void updateUnitLayer1Bit(int x, int y);
    void updateSettlementLayer1Bit(int x, int y);
    void syncUnitPresenceLayer1();
    void syncDosMapFlags();
    bool hasInvalidDosMapFlags() const;
    
    // ========================================================================
    // Units
    // ========================================================================
    
    const std::vector<Colonize::UnitData>& getUnits() const { return _units; }
    std::vector<Colonize::UnitData>& getUnits() { return _units; }
    
    const Colonize::UnitData* getUnit(int index) const;
    Colonize::UnitData* getUnit(int index);
    
    /**
     * Add a new unit.
     * @return Index of the new unit.
     */
    int addUnit(const Colonize::UnitData& unit);
    
    /**
     * Remove a unit by index.
     */
    void removeUnit(int index);
    
    int getActiveUnitIndex() const { return _header.activeUnit == 0xFFFF ? -1 : static_cast<int>(_header.activeUnit); }
    void setActiveUnitIndex(int index) { _header.activeUnit = (index < 0) ? 0xFFFF : static_cast<uint16_t>(index); }
    // Colonies
    // ========================================================================
    
    const std::vector<Colonize::ColonyData>& getColonies() const { return _colonies; }
    std::vector<Colonize::ColonyData>& getColonies() { return _colonies; }
    
    const Colonize::ColonyData* getColony(int index) const;
    Colonize::ColonyData* getColony(int index);

    int getColonyIndexAt(int x, int y) const;
    const Colonize::ColonyData* getColonyAt(int x, int y) const;
    Colonize::ColonyData* getColonyAt(int x, int y);
    
    /**
     * Add a new colony.
     * @return Index of the new colony.
     */
    int addColony(const Colonize::ColonyData& colony);
    void removeColony(int index);
    
    // ========================================================================
    // Tribes
    // ========================================================================
    
    const std::vector<Colonize::TribeData>& getTribes() const { return _tribes; }
    std::vector<Colonize::TribeData>& getTribes() { return _tribes; }

    int getTribeIndexAt(int x, int y) const;
    const Colonize::TribeData* getTribeAt(int x, int y) const;
    Colonize::TribeData* getTribeAt(int x, int y);
    void removeTribe(int index);
    
    // ========================================================================
    // Trade Routes
    // ========================================================================
    
    uint16_t getTradeRouteCount() const { return _header.tradeRouteCount; }
    void setTradeRouteCount(uint16_t count) {
        _header.tradeRouteCount = (count <= Colonize::MAX_TRADE_ROUTES) ? count : static_cast<uint16_t>(Colonize::MAX_TRADE_ROUTES);
    }

    const Colonize::TradeRouteData* getTradeRoute(int index) const {
        if (index >= 0 && index < static_cast<int>(_header.tradeRouteCount) && index < Colonize::MAX_TRADE_ROUTES) {
            return &_tradeRoutes[index];
        }
        return nullptr;
    }
    Colonize::TradeRouteData* getTradeRoute(int index) {
        if (index >= 0 && index < static_cast<int>(_header.tradeRouteCount) && index < Colonize::MAX_TRADE_ROUTES) {
            return &_tradeRoutes[index];
        }
        return nullptr;
    }

    const std::array<Colonize::TradeRouteData, Colonize::MAX_TRADE_ROUTES>& getTradeRoutes() const { 
        return _tradeRoutes; 
    }
    std::array<Colonize::TradeRouteData, Colonize::MAX_TRADE_ROUTES>& getTradeRoutes() { 
        return _tradeRoutes; 
    }
    
    // ========================================================================
    // Viewport / UI State
    // ========================================================================
    
    int getViewportX() const { return _stuff.viewportX; }
    int getViewportY() const { return _stuff.viewportY; }
    void setViewport(int x, int y);

    int getZoomLevel() const { return static_cast<int>(_stuff.zoomLevel); }
    void setZoomLevel(int level);

    uint16_t getActiveUnitMapX() const { return _stuff.x; }
    uint16_t getActiveUnitMapY() const { return _stuff.y; }
    void setActiveUnitMapPosition(uint16_t x, uint16_t y) {
        if (_map.width <= Colonize::MAX_MAP_WIDTH && x >= 228 && x <= 247) {
            _stuff.x = x;
            _stuff.y = y;
        } else {
            _stuff.x = static_cast<uint16_t>(std::clamp<int>(x, 0, std::max(0, _map.width - 1)));
            _stuff.y = static_cast<uint16_t>(std::clamp<int>(y, 0, std::max(0, _map.height - 1)));
        }
    }

    const Colonize::StuffData& getStuff() const { return _stuff; }
    Colonize::StuffData& getStuff() { return _stuff; }

    // ========================================================================
    // Additional mirrored structures
    // ========================================================================

    const Colonize::OtherData& getOther() const { return _other; }
    Colonize::OtherData& getOther() { return _other; }

    const std::array<Colonize::IndianRelationsData, Colonize::NUM_INDIAN_NATIONS>& getIndianRelations() const {
        return _indianRelations;
    }
    std::array<Colonize::IndianRelationsData, Colonize::NUM_INDIAN_NATIONS>& getIndianRelations() {
        return _indianRelations;
    }
    const Colonize::IndianRelationsData* getIndianRelations(int tribeIndex) const;
    Colonize::IndianRelationsData* getIndianRelations(int tribeIndex);

    const Colonize::TailData& getTail() const { return _tail; }
    Colonize::TailData& getTail() { return _tail; }
    
    // ========================================================================
    // Header Access (for advanced usage)
    // ========================================================================
    
    const Colonize::SaveGameHeader& getHeader() const { return _header; }
    Colonize::SaveGameHeader& getHeader() { return _header; }

    const Colonize::GameOptions& getGameOptions() const { return _header.gameOptions; }
    Colonize::GameOptions& getGameOptions() { return _header.gameOptions; }

    bool isTutorialHintsEnabled() const { return _header.gameOptions.tutorialHints != 0; }
    void setTutorialHintsEnabled(bool enabled) { _header.gameOptions.tutorialHints = enabled ? 1 : 0; }
    bool isAutosaveEnabled() const { return _header.gameOptions.autosave != 0; }
    void setAutosaveEnabled(bool enabled) { _header.gameOptions.autosave = enabled ? 1 : 0; }
    bool isFastPieceSlideEnabled() const { return _header.gameOptions.fastPieceSlide != 0; }
    void setFastPieceSlideEnabled(bool enabled) { _header.gameOptions.fastPieceSlide = enabled ? 1 : 0; }
    bool isEndOfTurnEnabled() const { return _header.gameOptions.endOfTurn != 0; }
    void setEndOfTurnEnabled(bool enabled) { _header.gameOptions.endOfTurn = enabled ? 1 : 0; }
    bool isCombatAnalysisEnabled() const { return _header.gameOptions.combatAnalysis != 0; }
    void setCombatAnalysisEnabled(bool enabled) { _header.gameOptions.combatAnalysis = enabled ? 1 : 0; }
    bool isWaterColorCyclingEnabled() const { return _header.gameOptions.waterColorCycling == 0; }
    void setWaterColorCyclingEnabled(bool enabled) { _header.gameOptions.waterColorCycling = enabled ? 0 : 1; }

    // TODO: Future improvement: allow naval units to navigate rivers as a configurable gameplay option
    bool isRiverNavigationAllowed() const { return _allowRiverNavigation; }
    void setRiverNavigationAllowed(bool allowed) { _allowRiverNavigation = allowed; }

    bool isAbandonFortifiedColonyAllowed() const {
        return getCustomBoolOption("allow_abandon_fortified_colony", false);
    }
    void setAbandonFortifiedColonyAllowed(bool allowed) {
        if (allowed) {
            setCustomBoolOption("allow_abandon_fortified_colony", true);
        } else {
            _customBoolOptions.erase("allow_abandon_fortified_colony");
        }
    }
    int getForeignMoveSightRadius() const {
        const int val = static_cast<int>(getCustomIntOption("foreign_move_sight_radius", 1));
        return (val < 1) ? 1 : val;
    }
    void setForeignMoveSightRadius(int radius) {
        const int clamped = (radius < 1) ? 1 : radius;
        if (clamped != 1) {
            setCustomIntOption("foreign_move_sight_radius", clamped);
        } else {
            _customIntOptions.erase("foreign_move_sight_radius");
        }
    }
    bool isShowForeignMovesEnabled() const { return _header.gameOptions.showForeignMoves != 0; }
    void setShowForeignMovesEnabled(bool enabled) { _header.gameOptions.showForeignMoves = enabled ? 1 : 0; }
    bool isShowIndianMovesEnabled() const { return _header.gameOptions.showIndianMoves != 0; }
    void setShowIndianMovesEnabled(bool enabled) { _header.gameOptions.showIndianMoves = enabled ? 1 : 0; }

    const Colonize::ColonyReportOptions& getColonyReportOptions() const { return _header.colonyReportOptions; }
    Colonize::ColonyReportOptions& getColonyReportOptions() { return _header.colonyReportOptions; }

    bool isColonyLabelsOnBuildingsEnabled() const { return _header.colonyReportOptions.labelsOnBuildings != 0; }
    void setColonyLabelsOnBuildingsEnabled(bool enabled) { _header.colonyReportOptions.labelsOnBuildings = enabled ? 1 : 0; }
    bool isColonyLabelsOnCargoAndTerrainEnabled() const { return _header.colonyReportOptions.labelsOnCargoAndTerrain != 0; }
    void setColonyLabelsOnCargoAndTerrainEnabled(bool enabled) { _header.colonyReportOptions.labelsOnCargoAndTerrain = enabled ? 1 : 0; }
    bool isColonyNumberModeEnabled() const { return _colonyNumberMode; }
    void setColonyNumberModeEnabled(bool enabled) { _colonyNumberMode = enabled; }
    bool isReportWhenColonistsTrainedEnabled() const { return _header.colonyReportOptions.reportWhenColonistsTrained != 0; }
    void setReportWhenColonistsTrainedEnabled(bool enabled) { _header.colonyReportOptions.reportWhenColonistsTrained = enabled ? 1 : 0; }
    bool isReportFoodShortagesEnabled() const { return _header.colonyReportOptions.reportFoodShortages != 0; }
    void setReportFoodShortagesEnabled(bool enabled) { _header.colonyReportOptions.reportFoodShortages = enabled ? 1 : 0; }
    bool isReportRawMaterialsShortagesEnabled() const { return _header.colonyReportOptions.reportRawMaterialsShortages != 0; }
    void setReportRawMaterialsShortagesEnabled(bool enabled) { _header.colonyReportOptions.reportRawMaterialsShortages = enabled ? 1 : 0; }
    bool isReportToolsNeededForProductionEnabled() const { return _header.colonyReportOptions.reportToolsNeededForProduction != 0; }
    void setReportToolsNeededForProductionEnabled(bool enabled) { _header.colonyReportOptions.reportToolsNeededForProduction = enabled ? 1 : 0; }
    bool isReportInefficientGovernmentEnabled() const { return _header.colonyReportOptions.reportInefficientGovernment != 0; }
    void setReportInefficientGovernmentEnabled(bool enabled) { _header.colonyReportOptions.reportInefficientGovernment = enabled ? 1 : 0; }
    bool isReportNewCargosAvailableEnabled() const { return _header.colonyReportOptions.reportNewCargosAvailable != 0; }
    void setReportNewCargosAvailableEnabled(bool enabled) { _header.colonyReportOptions.reportNewCargosAvailable = enabled ? 1 : 0; }
    bool isReportSonsOfLibertyMembershipEnabled() const { return _header.colonyReportOptions.reportSonsOfLibertyMembership != 0; }
    void setReportSonsOfLibertyMembershipEnabled(bool enabled) { _header.colonyReportOptions.reportSonsOfLibertyMembership = enabled ? 1 : 0; }
    bool isReportRebelMajoritiesEnabled() const { return _header.colonyReportOptions.reportRebelMajorities != 0; }
    void setReportRebelMajoritiesEnabled(bool enabled) { _header.colonyReportOptions.reportRebelMajorities = enabled ? 1 : 0; }

    bool isBackgroundMusicEnabled() const { return _header.tut2.backgroundMusic != 0; }
    void setBackgroundMusicEnabled(bool enabled) { _header.tut2.backgroundMusic = enabled ? 1 : 0; }
    bool isEventMusicEnabled() const { return _header.tut2.eventMusic != 0; }
    void setEventMusicEnabled(bool enabled) { _header.tut2.eventMusic = enabled ? 1 : 0; }
    bool isSoundEffectsEnabled() const { return _header.tut2.soundEffects != 0; }
    void setSoundEffectsEnabled(bool enabled) { _header.tut2.soundEffects = enabled ? 1 : 0; }

    const Colonize::EventFlags& getEventFlags() const { return _header.events; }
    Colonize::EventFlags& getEventFlags() { return _header.events; }

    bool isWoodcutEventShown(int eventIndex) const;
    void setWoodcutEventShown(int eventIndex, bool shown);

    bool isTutorialShown(int tutorialId) const;
    void setTutorialShown(int tutorialId, bool shown = true);


    // ========================================================================
    // Configurable Engine Limits (Story 2.1 & Story 12.2)
    // ========================================================================
    bool isEnforceClassicLimitsEnabled() const { return _enforceClassicLimits; }
    void setEnforceClassicLimitsEnabled(bool enabled) {
        _enforceClassicLimits = enabled;
        if (enabled) {
            _maxUnits = static_cast<uint32_t>(Colonize::MAX_UNITS);
            _maxColonies = static_cast<uint32_t>(Colonize::MAX_COLONIES);
        } else {
            if (_maxUnits <= static_cast<uint32_t>(Colonize::MAX_UNITS)) {
                _maxUnits = static_cast<uint32_t>(Colonize::MAX_VSV_UNITS);
            }
            if (_maxColonies <= static_cast<uint32_t>(Colonize::MAX_COLONIES)) {
                _maxColonies = static_cast<uint32_t>(Colonize::MAX_VSV_COLONIES);
            }
        }
    }

    uint32_t getMaxColonies() const { return _maxColonies; }
    void setMaxColonies(uint32_t limit) { _maxColonies = limit; }

    uint32_t getMaxUnits() const { return _maxUnits; }
    void setMaxUnits(uint32_t limit) { _maxUnits = limit; }

    uint32_t getEffectiveMaxUnits() const {
        if (_enforceClassicLimits) {
            return std::min<uint32_t>(
                std::max<uint32_t>(_maxUnits, 1u),
                static_cast<uint32_t>(Colonize::MAX_UNITS));
        }
        return std::clamp<uint32_t>(
            _maxUnits, 1u, static_cast<uint32_t>(Colonize::MAX_VSV_UNITS));
    }

    uint32_t getEffectiveMaxColonies() const {
        if (_enforceClassicLimits) {
            return std::min<uint32_t>(
                std::max<uint32_t>(_maxColonies, 1u),
                static_cast<uint32_t>(Colonize::MAX_COLONIES));
        }
        return std::clamp<uint32_t>(
            _maxColonies, 1u, static_cast<uint32_t>(Colonize::MAX_VSV_COLONIES));
    }

    // Classic MS-DOS .SAV compatibility & native .VSV routing
    bool getClassicSavIncompatibleFlag() const { return _classicSavIncompatible; }
    void setClassicSavIncompatible(bool incompatible) { _classicSavIncompatible = incompatible; }
    bool isClassicSavIncompatible() const;
    bool isClassicSavCompatible() const { return !isClassicSavIncompatible(); }
    bool requiresNativeSaveFormat() const { return isClassicSavIncompatible(); }

    bool canCreateUnit(int count = 1) const {
        const size_t nextCount = _units.size() + static_cast<size_t>(std::max(0, count));
        return nextCount <= getEffectiveMaxUnits();
    }

    bool canCreateColony() const {
        return _colonies.size() < getEffectiveMaxColonies();
    }

    // Extensible per-campaign options persisted via "VCRYEXT\0" .SAV trailer
    bool getCustomBoolOption(const std::string& key, bool defaultValue = false) const;
    void setCustomBoolOption(const std::string& key, bool value);
    int32_t getCustomIntOption(const std::string& key, int32_t defaultValue = 0) const;
    void setCustomIntOption(const std::string& key, int32_t value);
    const std::map<std::string, bool>& getCustomBoolOptions() const { return _customBoolOptions; }
    const std::map<std::string, int32_t>& getCustomIntOptions() const { return _customIntOptions; }
    bool hasNonDefaultExtensions() const;

private:
    /**
     * Initialize header with default new game values.
     */
    void initializeNewGameHeader(Colonize::Difficulty difficulty);
    
    /**
     * Initialize players for a new game.
     */
    void initializePlayers(Colonize::Nation humanNation, const std::string& leaderName);
    
    /**
     * Initialize nations for a new game.
     */
    void initializeNations(Colonize::Difficulty difficulty);
    
    /**
     * Generate an empty ocean map (placeholder for real generator).
     */
    void generateEmptyOceanMap();
    
    // Mirror of SaveGame structures
    Colonize::SaveGameHeader _header{};
    std::array<Colonize::PlayerData, Colonize::NUM_NATIONS> _players{};
    Colonize::OtherData _other{};
    std::array<Colonize::NationData, Colonize::NUM_NATIONS> _nations{};
    std::vector<Colonize::UnitData> _units;
    std::vector<Colonize::ColonyData> _colonies;
    std::vector<Colonize::TribeData> _tribes;
    std::array<Colonize::IndianRelationsData, Colonize::NUM_INDIAN_NATIONS> _indianRelations{};
    Colonize::StuffData _stuff{};
    Colonize::MapData _map{};
    Colonize::TailData _tail{};
    std::array<Colonize::TradeRouteData, Colonize::MAX_TRADE_ROUTES> _tradeRoutes{};
    const Colonize::GameData* _gameData = nullptr;

    bool _enforceClassicLimits = true;
    bool _classicSavIncompatible = false;
    uint32_t _maxColonies = 100;
    uint32_t _maxUnits = 300;
    bool _pendingNewWorldDiscovery = false;
    int _postDeclarationBells = 0;
    int _postInterventionBells = 0;
    int _interventionBellsThreshold = 0;
    int _lastKingBuyBells = 0;
    bool _dosStatsDirty = false;
    bool _tailConnectivityDirty = false;
    // TODO: Future improvement: allow naval units to navigate rivers as a configurable gameplay option
    bool _allowRiverNavigation = false;
    bool _colonyNumberMode = false;
    std::map<std::string, bool> _customBoolOptions;
    std::map<std::string, int32_t> _customIntOptions;
};

} // namespace Viceroy
