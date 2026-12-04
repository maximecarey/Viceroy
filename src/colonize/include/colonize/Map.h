#pragma once

#include "SaveGame.h"
#include <string>
#include <vector>
#include <optional>

namespace Colonize {

// ============================================================================
// Map File Format
// ============================================================================

/**
 * The .MP map file format based on analysis:
 * 
 * Offset 0x0000: uint16_t mapWidth (0x3a = 58)
 * Offset 0x0002: uint16_t mapHeight (0x48 = 72)
 * Offset 0x0004: uint16_t unknown/flags
 * Offset 0x0006: Tiles[width * height] - terrain data
 * Offset 0x0006 + (width * height * 2): ContiguousBody[width * height]
 * 
 * TerrainType (lower bits 0-2):
 *   0x0 = Tundra, 0x1 = Desert, 0x2 = Plains, 0x3 = Prairie
 *   0x4 = Grassland, 0x5 = Savannah, 0x6 = Marsh, 0x7 = Swamp
 *   For water: 0x1 = Sea, 0x2 = Sea Lane
 * 
 * TerrainFeature (flags in higher bits):
 *   0x08 = Light Forest
 *   0x10 = Heavy Forest
 *   0x18 = Sea (water flag)
 *   0x20 = Hills
 *   0x40 = River
 *   0x80 = Mountain
 *   0xC0 = Major River (River + Mountain bits)
 */

#pragma pack(push, 1)

/**
 * Compact map file header (6 bytes).
 */
struct CompactMapHeader {
    uint16_t width;                 // Usually 58
    uint16_t height;                // Usually 72
    uint16_t flags;                 // Unknown flags
};
static_assert(sizeof(CompactMapHeader) == 6, "CompactMapHeader must be 6 bytes");

#pragma pack(pop)

// ============================================================================
// Terrain Feature Flags (from the C# enum)
// ============================================================================

namespace TerrainFeature {
    constexpr uint8_t LightForest = 0x08;
    constexpr uint8_t HeavyForest = 0x10;
    constexpr uint8_t Sea = 0x18;           // Water flag
    constexpr uint8_t Hills = 0x20;
    constexpr uint8_t River = 0x40;
    constexpr uint8_t Mountain = 0x80;
    constexpr uint8_t MajorRiver = 0xC0;    // River + Mountain
    
    // Masks
    constexpr uint8_t TerrainTypeMask = 0x07;  // Lower 3 bits for terrain type
    constexpr uint8_t ForestMask = 0x18;       // Forest bits
    constexpr uint8_t FeatureMask = 0xE0;      // Hills, River, Mountain bits
}

/**
 * Check whether a compact Layer 0 tile byte encodes polar Arctic ice (0x18).
 */
inline constexpr bool isArcticTile(uint8_t l0) {
    return (l0 & TerrainFeature::Sea) == TerrainFeature::Sea &&
           (l0 & TerrainFeature::TerrainTypeMask) == 0;
}

/**
 * Check whether a compact Layer 0 tile byte encodes navigable water (Ocean / Sea Lane),
 * excluding Arctic (0x18).
 */
inline constexpr bool isWaterTile(uint8_t l0) {
    return (l0 & TerrainFeature::Sea) == TerrainFeature::Sea &&
           (l0 & TerrainFeature::TerrainTypeMask) != 0;
}

// ============================================================================
// High-Level Map Class
// ============================================================================

/**
 * Terrain information extracted from a map tile.
 */
struct TerrainInfo {
    int tileType = 0;               // Base terrain type (0-7)
    bool hasLightForest = false;    // Light forest
    bool hasHeavyForest = false;    // Heavy/dense forest
    bool isWater = false;           // Is water tile
    bool hasHills = false;
    bool hasRiver = false;
    bool hasMountain = false;
    bool hasMajorRiver = false;
    
    // Convenience methods
    bool hasForest() const { return hasLightForest || hasHeavyForest; }
    bool isOcean() const { return isWater && tileType >= 1; }
    bool isArctic() const { return isWater && tileType == 0; }
    bool isSeaLane() const { return isWater && tileType == 2; }
};

/**
 * Represents a Colonization map file (.MP).
 */
class Map {
public:
    Map() = default;
    
    /**
     * Create a new empty map with the given dimensions.
     * @param width Map width (default 58)
     * @param height Map height (default 72)
     */
    void create(int width = MAP_WIDTH, int height = MAP_HEIGHT);
    
    /**
     * Load a map from a file.
     * @param path Path to the .MP file.
     * @return True if loading succeeded.
     */
    bool load(const std::string& path);
    
    /**
     * Save the map to a file.
     * @param path Path to the .MP file.
     * @return True if saving succeeded.
     */
    bool save(const std::string& path) const;
    
    /**
     * Check if this map is valid.
     */
    bool isValid() const { return valid_; }
    
    /**
     * Get map dimensions.
     */
    int getWidth() const { return width_; }
    int getHeight() const { return height_; }
    
    /**
     * Get visible map dimensions (without border).
     */
    int getVisibleWidth() const { return width_ - 2; }
    int getVisibleHeight() const { return height_ - 2; }
    
    /**
     * Get raw tile byte at coordinates.
     * @param x X coordinate
     * @param y Y coordinate
     */
    uint8_t getTile(int x, int y) const;
    void setTile(int x, int y, uint8_t value);
    
    /**
     * Get contiguous body byte at coordinates (second layer).
     */
    uint8_t getContiguousBody(int x, int y) const;
    void setContiguousBody(int x, int y, uint8_t value);
    
    /**
     * Get terrain information at a coordinate.
     */
    TerrainInfo getTerrain(int x, int y) const;
    
    /**
     * Check if coordinates are valid.
     */
    bool isValidCoord(int x, int y) const {
        return x >= 0 && x < width_ && y >= 0 && y < height_;
    }
    
    /**
     * Check if coordinates are within visible area.
     */
    bool isVisibleCoord(int x, int y) const {
        return x >= 1 && x < width_ - 1 && y >= 1 && y < height_ - 1;
    }
    
    /**
     * Get terrain name for a terrain type.
     */
    static const char* getTerrainName(int tileType, bool forested, bool water);
    
    /**
     * Generate a text-based preview of the map.
     * @return Multi-line string representation.
     */
    std::string generatePreview() const;
    
    /**
     * Convert to a savegame MapData format (for starting a new game from a map).
     * This converts the compact 3-layer format to the savegame 4-layer format.
     */
    MapData toSaveGameMapData() const;
    
    /**
     * Raw data access for advanced use.
     */
    const std::vector<uint8_t>& getTiles() const { return tiles_; }
    const std::vector<uint8_t>& getContiguousBody() const { return contiguousBody_; }
    
private:
    int width_ = 0;
    int height_ = 0;
    uint16_t flags_ = 0;
    bool valid_ = false;
    
    std::vector<uint8_t> tiles_;           // Terrain data
    std::vector<uint8_t> contiguousBody_;  // Second layer (land mass IDs or similar)
};

// ============================================================================
// Terrain Type Constants
// ============================================================================

/**
 * Land terrain types (lower 3 bits).
 */
enum class LandTerrain : uint8_t {
    Tundra = 0,
    Desert = 1,
    Plains = 2,
    Prairie = 3,
    Grassland = 4,
    Savannah = 5,
    Marsh = 6,
    Swamp = 7
};

/**
 * Water terrain types (lower 3 bits when Sea flag is set).
 */
enum class WaterTerrain : uint8_t {
    Sea = 1,
    SeaLane = 2
};

// ============================================================================
// Map Utility Functions
// ============================================================================

/**
 * Get the name of a land terrain type.
 */
const char* getLandTerrainName(LandTerrain terrain, bool forested);

/**
 * Get the name of a water terrain type.
 */
const char* getWaterTerrainName(WaterTerrain terrain);

/**
 * Calculate movement cost for a terrain tile.
 */
int calculateMovementCost(const TerrainInfo& terrain);

/**
 * Check if a tile can support a colony.
 */
bool canBuildColony(const TerrainInfo& terrain);

/**
 * Check if a tile can be improved (plowed/roaded).
 */
bool canImprove(const TerrainInfo& terrain);

} // namespace Colonize
