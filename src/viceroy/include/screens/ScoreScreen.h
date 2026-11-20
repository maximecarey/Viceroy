#pragma once

#include "Screen.h"
#include "game/GameState.h"
#include "colonize/GameData.h"

namespace Viceroy {

/**
 * F10 Colonization Score Screen.
 *
 * Displays current provisional colonization score breakdown across population,
 * Continental Congress, gold treasury, rebel sentiment, and historical ranking epitaph.
 */
class ScoreScreen : public Screen {
public:
    ScoreScreen(
        const GameState& gameState,
        const Colonize::GameData* gameData = nullptr
    );
    ~ScoreScreen() override = default;

    void onEnter() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;

private:
    std::string getLabel(size_t index, const std::string& fallback = "") const;

    const GameState& _gameState;
    const Colonize::GameData* _gameData;
};

} // namespace Viceroy
