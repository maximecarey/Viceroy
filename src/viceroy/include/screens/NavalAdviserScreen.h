#pragma once

#include "Screen.h"
#include "game/GameState.h"
#include "colonize/GameData.h"
#include <functional>
#include <string>
#include <vector>

namespace Viceroy {

/**
 * F7 Naval Adviser Screen.
 *
 * Displays fleet status, ship locations, destinations, and cargo holds breakdown.
 * Allows quick navigation to ships on the high seas or in port.
 */
class NavalAdviserScreen : public Screen {
public:
    using ZoomToUnitCallback = std::function<void(int unitIndex)>;
    using OpenEuropeCallback = std::function<void()>;

    struct ShipRow {
        int unitIndex;
        std::string shipType;
        size_t iconIndex;
        std::string location;
        std::string destination;
        std::string cargoSummary;
        std::vector<int> cargoSprites;
        bool isInEurope;
        SDL_Rect clickRect;
    };

    NavalAdviserScreen(
        const GameState& gameState,
        const Colonize::GameData* gameData = nullptr,
        ZoomToUnitCallback onZoomToUnit = nullptr,
        OpenEuropeCallback onOpenEurope = nullptr
    );
    ~NavalAdviserScreen() override = default;

    void onEnter() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;
    bool supportsWindowedSubScreen() const override { return true; }

    const std::vector<ShipRow>& getShips() const { return _ships; }
    int getCurrentPage() const { return _currentPage; }

private:
    std::string getLabel(size_t index, const std::string& fallback = "") const;

    const GameState& _gameState;
    const Colonize::GameData* _gameData;
    ZoomToUnitCallback _onZoomToUnit;
    OpenEuropeCallback _onOpenEurope;

    std::vector<ShipRow> _ships;
    int _currentPage = 0;
    static constexpr int kRowsPerPage = 7;
};

} // namespace Viceroy
