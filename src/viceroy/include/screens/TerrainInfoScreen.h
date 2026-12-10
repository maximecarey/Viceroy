#pragma once

#include "Screen.h"
#include "game/GameState.h"
#include "colonize/GameData.h"

namespace Viceroy {

/**
 * F1 Terrain Information Screen.
 *
 * Displays detailed geographical, movement, defense, improvement,
 * and commodity yield analysis for a specific map tile.
 */
class TerrainInfoScreen : public Screen {
public:
    TerrainInfoScreen(
        const GameState& gameState,
        const Colonize::GameData* gameData,
        int tileX,
        int tileY
    );
    ~TerrainInfoScreen() override = default;

    void onEnter() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;
    bool supportsWindowedSubScreen() const override { return true; }

    int getTileX() const { return _tileX; }
    int getTileY() const { return _tileY; }

private:
    std::string getLabel(size_t index, const std::string& fallback = "") const;
    std::vector<std::string> wrapText(const std::string& text, int maxWidth, FontType fontType) const;

    const GameState& _gameState;
    const Colonize::GameData* _gameData;
    int _tileX = 0;
    int _tileY = 0;
};

} // namespace Viceroy
