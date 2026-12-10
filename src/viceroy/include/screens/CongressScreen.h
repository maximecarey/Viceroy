#pragma once

#include "Screen.h"
#include "game/GameState.h"
#include "colonize/GameData.h"

namespace Viceroy {

enum class CongressScreenMode {
    ActivitiesReport, // Screen 1: REPORT3.PIK
    CongressRoom      // Screen 2: CCBKGD.PIK
};

/**
 * Interactive Continental Congress Screen (Story 4.5).
 *
 * Screen 1 (Report Mode): Renders REPORT3.PIK with Continental Congress Activities,
 * next session candidate, liberty bell progress, Rebel/Tory sentiments with crown
 * icons, Royal Expeditionary Force military composition, and elected Founding Fathers list.
 *
 * Screen 2 (Room Mode): Renders CCBKGD.PIK with all elected Founding Fathers
 * composited into the assembly hall according to ground-truth Z-index draw order.
 */
class CongressScreen : public Screen {
public:
    CongressScreen(const GameState& gameState, const Colonize::GameData* gameData = nullptr);
    ~CongressScreen() override = default;

    void onEnter() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;
    bool supportsWindowedSubScreen() const override { return true; }

    CongressScreenMode getMode() const { return _mode; }
    void setMode(CongressScreenMode mode);

private:
    void renderActivitiesReport(SDL_Renderer* renderer);
    void renderCongressRoom(SDL_Renderer* renderer);

    std::string getLabel(const std::string& section, size_t index, const std::string& fallback = "") const;
    const Colonize::GameData* getEffectiveGameData() const;

    const GameState& _gameState;
    const Colonize::GameData* _gameData;
    CongressScreenMode _mode{CongressScreenMode::ActivitiesReport};
};

} // namespace Viceroy
