#pragma once

#include "Screen.h"
#include "game/GameState.h"
#include "colonize/GameData.h"
#include <functional>
#include <string>
#include <vector>

namespace Viceroy {

/**
 * F6 Colony Adviser Screen.
 *
 * Displays a tabulated strategic overview of all player colonies:
 * population, food balances, construction projects, turns remaining, and Sons of Liberty sentiment.
 */
class ColonyAdviserScreen : public Screen {
public:
    using ZoomToColonyCallback = std::function<void(int colonyIndex)>;

    struct GarrisonUnit {
        int unitIndex;
        uint8_t type;
        size_t spriteIndex;
        bool fortified;
    };

    struct TownHallWorker {
        uint8_t profession;
        size_t spriteIndex;
    };

    struct ColonyRow {
        int colonyIndex;
        std::string name;
        int population;
        int foodDelta;
        int foodStock;
        std::string buildingName;
        int turnsRemaining;
        int solPercent;
        int bellsPerTurn = 1;
        int buildingTier = 0; // 0=Basic, 1=Stockade, 2=Fort, 3=Fortress
        int pressTier = 0;    // 0=None, 1=Press, 2=Newspaper
        std::vector<GarrisonUnit> garrisons;
        std::vector<TownHallWorker> townHallWorkers;
        SDL_Rect clickRect;
    };

    ColonyAdviserScreen(
        const GameState& gameState,
        const Colonize::GameData* gameData = nullptr,
        ZoomToColonyCallback onZoomToColony = nullptr
    );
    ~ColonyAdviserScreen() override = default;

    void onEnter() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;
    bool supportsWindowedSubScreen() const override { return true; }

    const std::vector<ColonyRow>& getRows() const { return _rows; }
    int getCurrentPage() const { return _currentPage; }
    int getAdviserMode() const { return _adviserMode; }

private:
    std::string getLabel(size_t index, const std::string& fallback = "") const;

    const GameState& _gameState;
    const Colonize::GameData* _gameData;
    ZoomToColonyCallback _onZoomToColony;

    std::vector<ColonyRow> _rows;
    int _currentPage = 0;
    int _adviserMode = 0; // 0 = Military Garrisons, 1 = Sons of Liberty
    static constexpr int kRowsPerPage = 7;
};

} // namespace Viceroy
