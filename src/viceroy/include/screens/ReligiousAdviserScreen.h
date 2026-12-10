#pragma once

#include "Screen.h"
#include "game/GameState.h"
#include "colonize/GameData.h"
#include <functional>
#include <string>
#include <vector>

namespace Viceroy {

/**
 * F2 Religious Adviser Screen.
 *
 * Displays national religious output, crosses needed for European immigration,
 * current recruits on the European docks, and active church congregations across colonies.
 */
class ReligiousAdviserScreen : public Screen {
public:
    using ZoomToColonyCallback = std::function<void(int colonyIndex)>;

    struct ColonyChurchEntry {
        int colonyIndex;
        std::string colonyName;
        int buildingTier; // 0=None, 1=Church, 2=Cathedral
        int preachersCount;
        int crossesPerTurn;
        SDL_Rect clickRect;
    };

    ReligiousAdviserScreen(
        const GameState& gameState,
        const Colonize::GameData* gameData = nullptr,
        ZoomToColonyCallback onZoomToColony = nullptr
    );
    ~ReligiousAdviserScreen() override = default;

    void onEnter() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;
    bool supportsWindowedSubScreen() const override { return true; }

    const std::vector<ColonyChurchEntry>& getColonyEntries() const { return _colonyEntries; }

private:
    std::string getLabel(size_t index, const std::string& fallback = "") const;

    const GameState& _gameState;
    const Colonize::GameData* _gameData;
    ZoomToColonyCallback _onZoomToColony;

    std::vector<ColonyChurchEntry> _colonyEntries;
};

} // namespace Viceroy
