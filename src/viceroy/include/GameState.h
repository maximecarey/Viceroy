#pragma once

#include "colonize/SaveGame.h"
#include "colonize/Map.h"
#include <memory>
#include <string>
#include <array>
#include <vector>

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
    GameState() = default;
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
        const std::string& leaderName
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
    
    /**
     * Advance to the next turn/season.
     */
    void advanceTurn();
    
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
    
    const std::array<Colonize::PlayerData, Colonize::NUM_NATIONS>& getPlayers() const { return _players; }
    
    // ========================================================================
    // Nations
    // ========================================================================
    
    const Colonize::NationData& getNation(int index) const { return _nations[index]; }
    Colonize::NationData& getNation(int index) { return _nations[index]; }
    
    uint32_t getGold(Colonize::Nation nation) const { 
        return _nations[static_cast<int>(nation)].gold; 
    }
    void setGold(Colonize::Nation nation, uint32_t gold) { 
        _nations[static_cast<int>(nation)].gold = gold; 
    }
    
    // ========================================================================
    // Map
    // ========================================================================
    
    const Colonize::MapData& getMapData() const { return _map; }
    Colonize::MapData& getMapData() { return _map; }
    
    Colonize::MapTile getTile(int layer, int x, int y) const;
    void setTile(int layer, int x, int y, Colonize::MapTile tile);
    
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
    
    int getActiveUnitIndex() const { return _header.activeUnit; }
    void setActiveUnitIndex(int index) { _header.activeUnit = static_cast<uint16_t>(index); }
    
    // ========================================================================
    // Colonies
    // ========================================================================
    
    const std::vector<Colonize::ColonyData>& getColonies() const { return _colonies; }
    std::vector<Colonize::ColonyData>& getColonies() { return _colonies; }
    
    const Colonize::ColonyData* getColony(int index) const;
    Colonize::ColonyData* getColony(int index);
    
    /**
     * Add a new colony.
     * @return Index of the new colony.
     */
    int addColony(const Colonize::ColonyData& colony);
    
    // ========================================================================
    // Tribes
    // ========================================================================
    
    const std::vector<Colonize::TribeData>& getTribes() const { return _tribes; }
    std::vector<Colonize::TribeData>& getTribes() { return _tribes; }
    
    // ========================================================================
    // Trade Routes
    // ========================================================================
    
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
    void setViewport(int x, int y) { 
        _stuff.viewportX = static_cast<uint16_t>(x); 
        _stuff.viewportY = static_cast<uint16_t>(y); 
    }
    
    int getZoomLevel() const { return _stuff.zoomLevel; }
    void setZoomLevel(int level) { _stuff.zoomLevel = static_cast<uint8_t>(level); }
    
    // ========================================================================
    // Header Access (for advanced usage)
    // ========================================================================
    
    const Colonize::SaveGameHeader& getHeader() const { return _header; }
    Colonize::SaveGameHeader& getHeader() { return _header; }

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
};

} // namespace Viceroy
