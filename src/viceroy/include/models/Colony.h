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

    uint16_t getHammers() const { return _data.hammers; }
    void setHammers(uint16_t hammers) { _data.hammers = hammers; }
    void addHammers(int amount) {
        int next = static_cast<int>(_data.hammers) + amount;
        _data.hammers = static_cast<uint16_t>(std::clamp(next, 0, 65535));
    }

    static constexpr uint8_t kColonyFlagSol100 = 0x02;
    static constexpr uint8_t kColonyFlagSol50 = 0x04;
    static constexpr uint8_t kColonyFlagToryInefficient = 0x08;
    static constexpr uint8_t kColonyFlagCoastalPort = 0x40;
    static constexpr uint8_t kColonyFlagFlashChange = 0x80;
    static bool shouldFlashChangeButton(const Colonize::ColonyData& colony) {
        return (colony.statusFlags & kColonyFlagFlashChange) != 0;
    }
    static void setFlashChangeButton(Colonize::ColonyData& colony, bool flash) {
        if (flash) {
            colony.statusFlags |= kColonyFlagFlashChange;
        } else {
            colony.statusFlags &= static_cast<uint8_t>(~kColonyFlagFlashChange);
        }
    }

    // --- Tile Index & Offset Mapping ---
    static int getTileIndexFromOffset(int dx, int dy);
    static void getOffsetFromTileIndex(int index, int& outDx, int& outDy);
    static Colonize::CargoType getCargoForJob(uint8_t job);
    static bool isCoastal(const Colonize::ColonyData& colony, const GameState& gameState);
    static int getPrimeResourceAtTile(int tx, int ty, const GameState& gameState, const Colonize::GameData* gameData = nullptr);

    // --- Static Yield Calculation Helpers ---
    static TileYield calculateWorkedTileYield(const Colonize::ColonyData& colony, int offsetIdx,
                                              const GameState& gameState, const Colonize::GameData* gameData);
    static TileYield calculatePotentialWorkedTileYield(const Colonize::ColonyData& colony, int offsetIdx,
                                                        uint8_t job, uint8_t citizenProfession,
                                                        const GameState& gameState, const Colonize::GameData* gameData);
    static int calculateIndoorWorkerProduction(const Colonize::ColonyData& colony, uint8_t occupation,
                                                uint8_t citizenProfession, const GameState& gameState,
                                                const Colonize::GameData* gameData);

    static std::vector<TileYield> calculateCenterTileYield(const Colonize::ColonyData& colony,
                                                          const GameState& gameState, const Colonize::GameData* gameData);

    // --- Static Turn Production Helpers ---
    static std::array<int, 16> calculateTurnProduction(const Colonize::ColonyData& colony,
                                                       const GameState& gameState, const Colonize::GameData* gameData);

    static int calculateHammerProduction(const Colonize::ColonyData& colony,
                                         const GameState& gameState, const Colonize::GameData* gameData);
    static int calculateHammerProductionCapacity(const Colonize::ColonyData& colony,
                                                 const GameState& gameState, const Colonize::GameData* gameData);

    static int calculateCrossProduction(const Colonize::ColonyData& colony,
                                        const GameState& gameState, const Colonize::GameData* gameData);
    static int calculateBellProduction(const Colonize::ColonyData& colony,
                                       const GameState& gameState, const Colonize::GameData* gameData);
    static int calculateBuildingProduction(const Colonize::ColonyData& colony, uint8_t occupation,
                                           const GameState& gameState, const Colonize::GameData* gameData);

    static int calculateGrossFoodProduction(const Colonize::ColonyData& colony,
                                            const GameState& gameState, const Colonize::GameData* gameData);
    static int calculateGrossFishProduction(const Colonize::ColonyData& colony,
                                            const GameState& gameState, const Colonize::GameData* gameData);
    static int calculateHorseBreeding(const Colonize::ColonyData& colony,
                                      const GameState& gameState, const Colonize::GameData* gameData,
                                      int& outCapacity);
    static int getWarehouseCapacity(const Colonize::ColonyData& colony);

    static void applyTurnProduction(Colonize::ColonyData& colony,
                                    const GameState& gameState, const Colonize::GameData* gameData);
    static void applyBuildingUpgrade(Colonize::BuildingFlags& b, int buildingIndex);
    static int getSonsOfLibertyPercent(const Colonize::ColonyData& colony, const GameState& gameState);
    static int getBuildingTier(uint8_t bitmask);
    static uint8_t downgradeBuildingMask(uint8_t bitmask);
    static int downgradeBuilding(Colonize::ColonyData& colony, int family = -1);

    // --- Citizen Assignment & Specialty (Story 2.2) ---
    static bool canAssignToTile(const Colonize::ColonyData& colony, int offsetIdx, int citizenIdx,
                                const GameState& gameState, const Colonize::GameData* gameData);
    static void assignToTile(Colonize::ColonyData& colony, int offsetIdx, int citizenIdx,
                             const GameState& gameState, const Colonize::GameData* gameData);

    static bool canAssignToBuilding(const Colonize::ColonyData& colony, uint8_t occupation);
    static void assignToBuilding(Colonize::ColonyData& colony, int citizenIdx, uint8_t occupation);

    static void assignToGrass(Colonize::ColonyData& colony, int citizenIdx);

    static bool canClearSpecialty(const Colonize::ColonyData& colony, int citizenIdx);
    static bool clearSpecialty(Colonize::ColonyData& colony, int citizenIdx);

    // --- Construction Projects & Rush Buy (Story 2.5) ---
    static std::vector<int> getAvailableConstructionProjects(const Colonize::ColonyData& colony,
                                                             const GameState& gameState,
                                                             const Colonize::GameData* gameData);
    static bool hasBuilding(const Colonize::BuildingFlags& b, int buildingIndex);
    static Colonize::UnitType getProjectUnitType(int projectIdx);
    static int getProjectCost(int projectIdx, const Colonize::GameData* gameData);
    static int getProjectToolsRequired(int projectIdx, const Colonize::GameData* gameData);
    static std::string getProjectName(int projectIdx, const Colonize::GameData* gameData);

    static int calculateRushBuyCost(const Colonize::ColonyData& colony, const GameState* gameState, const Colonize::GameData* gameData);
    static int calculateRushBuyCost(const Colonize::ColonyData& colony, const Colonize::GameData* gameData);
    static bool rushBuyConstruction(Colonize::ColonyData& colony, GameState& gameState, const Colonize::GameData* gameData);

    // --- Equipping, Arming & Changing Professions (Story 2.10) ---
    struct UnitEquipment {
        int tools = 0;
        int muskets = 0;
        int horses = 0;
    };
    static UnitEquipment getUnitHeldEquipment(const Colonize::UnitData& unit);

    static bool canArmSoldier(const Colonize::ColonyData& colony, int citizenIdx, bool allowAbandonFortified = false);
    static bool armSoldier(Colonize::ColonyData& colony, GameState& gameState, int citizenIdx);

    static bool canEquipScout(const Colonize::ColonyData& colony, int citizenIdx, bool allowAbandonFortified = false);
    static bool equipScout(Colonize::ColonyData& colony, GameState& gameState, int citizenIdx);

    static bool canArmDragoon(const Colonize::ColonyData& colony, int citizenIdx, bool allowAbandonFortified = false);
    static bool armDragoon(Colonize::ColonyData& colony, GameState& gameState, int citizenIdx);

    static bool canMountDragoon(const Colonize::ColonyData& colony, int unitIdx, const GameState& gameState);
    static bool mountDragoon(Colonize::ColonyData& colony, GameState& gameState, int unitIdx);

    static bool canEquipPioneer(const Colonize::ColonyData& colony, int citizenIdx, int toolAmount = 100, bool allowAbandonFortified = false);
    static bool equipPioneer(Colonize::ColonyData& colony, GameState& gameState, int citizenIdx, int toolAmount = 100);

    static bool canBlessMissionary(const Colonize::ColonyData& colony, int citizenIdx, bool allowAbandonFortified = false);
    static bool blessMissionary(Colonize::ColonyData& colony, GameState& gameState, int citizenIdx);

    static bool canDisarmUnit(const Colonize::ColonyData& colony, int unitIdx, const GameState& gameState);
    static bool disarmUnit(Colonize::ColonyData& colony, GameState& gameState, int unitIdx);

    static bool canChangeOutsideUnitProfession(const Colonize::ColonyData& colony, const GameState& gameState, int unitIdx, Colonize::UnitType targetType);
    static bool changeOutsideUnitProfession(Colonize::ColonyData& colony, GameState& gameState, int unitIdx, Colonize::UnitType targetType, int pioneerTools = 100);

    static bool canAddUnitToColony(const Colonize::ColonyData& colony, int unitIdx, const GameState& gameState);
    static int addUnitToColony(Colonize::ColonyData& colony, GameState& gameState, int unitIdx);

    // --- Cargo & Carrier Transfer (Story 3.2 / Ground-Truth) ---
    static int getCarrierCargoCapacity(uint8_t unitType, const Colonize::GameData* gameData = nullptr);
    static int getCarrierCargoCapacity(const Colonize::UnitData& unit, const Colonize::GameData* gameData = nullptr);
    static bool isCarrierUnit(uint8_t unitType, const Colonize::GameData* gameData = nullptr);
    static bool isCarrierUnit(const Colonize::UnitData& unit, const Colonize::GameData* gameData = nullptr);
    static bool transferCargoToCarrier(Colonize::ColonyData& colony,
                                       GameState& gameState,
                                       int cargoBin,
                                       int carrierUnitIndex,
                                       int targetSlot = -1,
                                       const Colonize::GameData* gameData = nullptr,
                                       int customAmount = -1);
    static bool unloadCargoFromCarrier(Colonize::ColonyData& colony,
                                       GameState& gameState,
                                       int carrierUnitIndex,
                                       int slot,
                                       const Colonize::GameData* gameData = nullptr,
                                       int customAmount = -1);

    // --- Education & Specialty Training (Story 2.9) ---
    struct SchoolSlot {
        uint8_t teacherIdx = 255;
        uint8_t studentIdx = 255;
        uint8_t turnsWorked = 0;
        uint8_t turnsRequired = 0;
    };
    static int getSchoolCapacity(const Colonize::ColonyData& colony);
    static SchoolSlot getSchoolSlot(const Colonize::ColonyData& colony, int slotIndex);
    static void setSchoolSlot(Colonize::ColonyData& colony, int slotIndex, const SchoolSlot& slot);
    static int getTurnsRequiredForEducation(uint8_t studentProfession, uint8_t targetProfession, const Colonize::GameData* gameData);

    // --- Colonist Removal & Colony Founding Assignment ---
    static void autoAssignFoundingCitizen(Colonize::ColonyData& colony, const GameState& gameState, const Colonize::GameData* gameData);
    static bool canRemoveColonistToBarrier(const Colonize::ColonyData& colony,
                                           bool allowAbandonFortified = false);
    static bool removeColonistToMap(Colonize::ColonyData& colony, GameState& gameState, int citizenIdx);
    static bool abandonColony(int colonyIndex, GameState& gameState, int citizenIdx = 0);

    // --- Member Yield and Production Methods ---
    TileYield calculateWorkedTileYield(int offsetIdx) const;
    std::vector<TileYield> calculateCenterTileYield() const;
    TileYield calculateTileYield(int dx, int dy) const;

    int calculateGrossFoodProduction() const;
    int calculateGrossFishProduction() const;
    int calculateHorseBreeding(int& outCapacity) const;
    int calculateHammerProduction() const;
    int calculateHammerProductionCapacity() const;
    int calculateCrossProduction() const;
    int calculateBellProduction() const;
    int getBuildingProduction(uint8_t occupation) const;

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

