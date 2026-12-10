#pragma once

#include "Screen.h"
#include "game/GameState.h"
#include "colonize/GameData.h"

namespace Viceroy {

/**
 * F5 Economic Adviser Screen.
 *
 * Displays trade statistics, European market prices, tax rates, boycotted commodities,
 * and building upkeep obligations across the empire.
 */
class EconomicAdviserScreen : public Screen {
public:
    EconomicAdviserScreen(
        const GameState& gameState,
        const Colonize::GameData* gameData = nullptr
    );
    ~EconomicAdviserScreen() override = default;

    void onEnter() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;
    bool supportsWindowedSubScreen() const override { return true; }

    int getTotalBuildingUpkeep() const { return calculateTotalBuildingUpkeep(); }
    int getCurrentPage() const { return _currentPage; }

private:
    std::string getLabel(size_t index, const std::string& fallback = "") const;
    int calculateTotalBuildingUpkeep() const;

    const GameState& _gameState;
    const Colonize::GameData* _gameData;
    int _currentPage = 0; // 0 = European Trade, 1 = Cargo in Port
};

} // namespace Viceroy
