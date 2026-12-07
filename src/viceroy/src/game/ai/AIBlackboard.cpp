#include "AIBlackboard.h"
#include "../GameState.h"
#include "../MovementSystem.h"
#include <algorithm>
#include <queue>
#include <utility>

namespace Viceroy::AI {

void AIBlackboard::resetForNewGame() {
    for (uint8_t i = 0; i < kMaxEuropeanPowers; ++i) {
        nations[i] = NationAIState{};
        nations[i].nation = i;
        for (auto& d : nations[i].diplomacyWith) {
            d = NationDiplomacyState{};
        }
    }
    for (uint8_t t = 0; t < kMaxTribes; ++t) {
        tribes[t] = TribeAIState{};
        tribes[t].tribe = t;
    }
    cachedMapWidth = 0;
    cachedMapHeight = 0;
    tileContinentCache.clear();
}

void AIBlackboard::rebuildContinentCache(const GameState& state) {
    const int w = static_cast<int>(state.getMapWidth());
    const int h = static_cast<int>(state.getMapHeight());
    if (w <= 0 || h <= 0) {
        cachedMapWidth = 0;
        cachedMapHeight = 0;
        tileContinentCache.clear();
        return;
    }

    cachedMapWidth = w;
    cachedMapHeight = h;
    tileContinentCache.assign(static_cast<size_t>(w) * static_cast<size_t>(h), -1);

    int nextContinentId = 0;
    std::queue<std::pair<int, int>> q;

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const size_t idx = static_cast<size_t>(y * w + x);
            if (tileContinentCache[idx] != -1) {
                continue;
            }
            if (y == 0 || y == h - 1 || MovementSystem::isWaterTile(state, x, y) ||
                Colonize::isArcticTile(state.getTile(0, x, y).full)) {
                continue;
            }

            const int cid = nextContinentId++;
            tileContinentCache[idx] = cid;
            q.emplace(x, y);

            while (!q.empty()) {
                auto [cx, cy] = q.front();
                q.pop();

                for (int dy = -1; dy <= 1; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        if (dx == 0 && dy == 0) continue;
                        int nx = cx + dx;
                        int ny = cy + dy;
                        if (nx < 0 || nx >= w || ny < 0 || ny >= h) continue;
                        const size_t nidx = static_cast<size_t>(ny * w + nx);
                        if (tileContinentCache[nidx] != -1) continue;
                        if (ny == 0 || ny == h - 1 ||
                            MovementSystem::isWaterTile(state, nx, ny) ||
                            Colonize::isArcticTile(state.getTile(0, nx, ny).full)) continue;
                        tileContinentCache[nidx] = cid;
                        q.emplace(nx, ny);
                    }
                }
            }
        }
    }
}

int AIBlackboard::getContinentId(int x, int y) const {
    if (x < 0 || y < 0 || x >= cachedMapWidth || y >= cachedMapHeight) {
        return -1;
    }
    const size_t idx = static_cast<size_t>(y * cachedMapWidth + x);
    if (idx >= tileContinentCache.size()) {
        return -1;
    }
    return tileContinentCache[idx];
}

} // namespace Viceroy::AI
