#pragma once

#include "Screen.h"
#include "game/GameState.h"
#include "colonize/GameData.h"
#include <string>
#include <vector>

namespace Viceroy {

/**
 * F8 Foreign Affairs Adviser Screen.
 *
 * Displays diplomatic relationships and military/economic intelligence
 * regarding rival European colonial empires. Enhanced by Jan de Witt.
 */
class ForeignAffairsScreen : public Screen {
public:
    struct RivalPowerData {
        int nationIndex;
        std::string countryName;
        std::string leaderName;
        bool isAtWar;
        int colonyCount;
        int population;
        int militaryCount;
        int navalCount;
        int merchantCount;
    };

    ForeignAffairsScreen(
        const GameState& gameState,
        const Colonize::GameData* gameData = nullptr
    );
    ~ForeignAffairsScreen() override = default;

    void onEnter() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;
    bool supportsWindowedSubScreen() const override { return true; }

    const std::vector<RivalPowerData>& getRivals() const { return _rivals; }
    bool hasJanDeWitt() const { return _hasJanDeWitt; }

private:
    std::string getLabel(size_t index, const std::string& fallback = "") const;

    const GameState& _gameState;
    const Colonize::GameData* _gameData;
    std::vector<RivalPowerData> _rivals;
    bool _hasJanDeWitt = false;
};

} // namespace Viceroy
