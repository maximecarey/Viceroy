#include "RoadRenderer.h"
#include "GameState.h"
#include "colonize/PhysSprites.h"

namespace Viceroy {

bool RoadRenderer::isRoadAt(const GameState& gameState, int tileX, int tileY) {
    if (tileX < 0 || tileX >= Colonize::MAP_WIDTH || tileY < 0 || tileY >= Colonize::MAP_HEIGHT) {
        return false;
    }
    const uint8_t l0 = gameState.getTile(0, tileX, tileY).full;
    const bool isWater = (l0 & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    if (isWater) {
        return false;
    }
    const uint8_t l1 = gameState.getTile(1, tileX, tileY).full;
    return (l1 & 0x18) != 0;
}

bool RoadRenderer::isRoadOrColonyAt(const GameState& gameState, int tileX, int tileY) {
    if (tileX < 0 || tileX >= Colonize::MAP_WIDTH || tileY < 0 || tileY >= Colonize::MAP_HEIGHT) {
        return false;
    }
    if (isRoadAt(gameState, tileX, tileY)) {
        return true;
    }
    for (const auto& col : gameState.getColonies()) {
        if (col.x == tileX && col.y == tileY) {
            return true;
        }
    }
    return false;
}

std::vector<int> RoadRenderer::getRoadSpriteIndices(const GameState& gameState, int tileX, int tileY) {
    std::vector<int> indices;
    if (!isRoadAt(gameState, tileX, tileY)) {
        return indices;
    }

    // 8-directional road connections to adjacent roads or colonies
    if (isRoadOrColonyAt(gameState, tileX, tileY - 1))     indices.push_back(Colonize::PhysRoad::North);      // 81
    if (isRoadOrColonyAt(gameState, tileX + 1, tileY - 1)) indices.push_back(Colonize::PhysRoad::NorthEast);  // 82
    if (isRoadOrColonyAt(gameState, tileX + 1, tileY))     indices.push_back(Colonize::PhysRoad::East);       // 83
    if (isRoadOrColonyAt(gameState, tileX + 1, tileY + 1)) indices.push_back(Colonize::PhysRoad::SouthEast);  // 84
    if (isRoadOrColonyAt(gameState, tileX, tileY + 1))     indices.push_back(Colonize::PhysRoad::South);      // 85
    if (isRoadOrColonyAt(gameState, tileX - 1, tileY + 1)) indices.push_back(Colonize::PhysRoad::SouthWest);  // 86
    if (isRoadOrColonyAt(gameState, tileX - 1, tileY))     indices.push_back(Colonize::PhysRoad::West);       // 87
    if (isRoadOrColonyAt(gameState, tileX - 1, tileY - 1)) indices.push_back(Colonize::PhysRoad::NorthWest);  // 88

    // If completely isolated, render isolated road dot (80)
    if (indices.empty()) {
        indices.push_back(Colonize::PhysRoad::Isolated); // 80
    }

    return indices;
}

} // namespace Viceroy
