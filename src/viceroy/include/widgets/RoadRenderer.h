#pragma once

#include <vector>
#include <cstdint>

namespace Viceroy {
class GameState;

class RoadRenderer {
public:
    static bool isRoadAt(const GameState& gameState, int tileX, int tileY);
    static bool isRoadOrColonyAt(const GameState& gameState, int tileX, int tileY);
    static std::vector<int> getRoadSpriteIndices(const GameState& gameState, int tileX, int tileY);
};

} // namespace Viceroy
