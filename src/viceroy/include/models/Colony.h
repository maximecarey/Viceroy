#pragma once

#include "colonize/SaveGame.h"
#include "colonize/GameData.h"
#include <vector>
#include <array>
#include <cstdint>
#include <string>

namespace Viceroy {

class GameState;

/**
 * Result of calculating a resource yield on a map tile.
 */
struct TileYield {
    int count = 0;                                         // Quantity of resource produced
    Colonize::CargoType cargo = Colonize::CargoType::Food; // Cargo type produced
    size_t spriteIndex = 22;                               // Sprite index in ICONS.SS (22=Food, 23=Sugar, etc.)
};

/**
 * Domain model representing a colony settlement and its economic simulation.
 * Encapsulates outdoor/indoor work, tile resource yields, and turn production deltas.
 */
class Colony {
public:
    Colony(Colonize::ColonyData& data, const GameState& gameState, const Colonize::GameData* gameData = nullptr);

    const Colonize::ColonyData& data() const { return _data; }
    Colonize::ColonyData& data() { return _data; }

    // --- Tile Index & Offset Mapping ---
    static int getTileIndexFromOffset(int dx, int dy);
    static void getOffsetFromTileIndex(int index, int& outDx, int& outDy);

    // --- Static Yield Calculation Helpers ---
    static TileYield calculateWorkedTileYield(const Colonize::ColonyData& colony, int offsetIdx,
                                              const GameState& gameState, const Colonize::GameData* gameData);

    static std::vector<TileYield> calculateCenterTileYield(const Colonize::ColonyData& colony,
                                                          const GameState& gameState, const Colonize::GameData* gameData);

    // --- Static Turn Production Helpers ---
    static std::array<int, 16> calculateTurnProduction(const Colonize::ColonyData& colony,
                                                       const GameState& gameState, const Colonize::GameData* gameData);

    static int calculateCrossProduction(const Colonize::ColonyData& colony,
                                        const GameState& gameState, const Colonize::GameData* gameData);
    static int calculateBellProduction(const Colonize::ColonyData& colony,
                                       const GameState& gameState, const Colonize::GameData* gameData);

    static int calculateGrossFoodProduction(const Colonize::ColonyData& colony,
                                            const GameState& gameState, const Colonize::GameData* gameData);
    static int getWarehouseCapacity(const Colonize::ColonyData& colony);

    static void applyTurnProduction(Colonize::ColonyData& colony,
                                    const GameState& gameState, const Colonize::GameData* gameData);

    // --- Member Yield and Production Methods ---
    TileYield calculateWorkedTileYield(int offsetIdx) const;
    std::vector<TileYield> calculateCenterTileYield() const;
    TileYield calculateTileYield(int dx, int dy) const;

    int calculateGrossFoodProduction() const;
    int calculateCrossProduction() const;
    int calculateBellProduction() const;

    int getWarehouseCapacity() const;

    std::array<int, 16> calculateTurnProduction() const;
    void applyTurnProduction();

    // --- Status Helpers ---
    bool isTileWorked(int offsetIdx) const;
    int getWorkerCitizenIndex(int offsetIdx) const;

private:
    Colonize::ColonyData& _data;
    const GameState& _gameState;
    const Colonize::GameData* _gameData = nullptr;
};

} // namespace Viceroy

