#pragma once

#include "Screen.h"
#include "game/GameState.h"
#include "colonize/GameData.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace Viceroy {

/**
 * Colonist Location Record for Labor Adviser Zoom Navigation.
 */
struct ColonistLocation {
    enum class Type {
        InColony,
        OnMap,
        InEurope
    };

    Type type;
    int colonyIndex = -1;
    int unitIndex = -1;
    std::string displayName;
};

/**
 * Labor Adviser Report Screen (F4 / REPORT4.PIK).
 *
 * Displays a 3-column breakdown of all player colonists across 26 professions.
 * Clicking any profession opens a full detail screen breaking down counts
 * by Off Mapboard (Europe), On Mapboard, In Colonies, and individual colonies.
 */
class LaborAdviserScreen : public Screen {
public:
    struct ProfessionEntry {
        uint8_t professionId;
        int col;
        int row;
    };

    struct ColonyBreakdownItem {
        int colonyIndex;
        int count;
    };

    struct ColonyClickArea {
        SDL_Rect rect;
        int colonyIndex;
    };

    using ZoomToColonyCallback = std::function<void(int colonyIndex)>;
    using ZoomToUnitCallback = std::function<void(int unitIndex)>;

    LaborAdviserScreen(
        const GameState& gameState,
        const Colonize::GameData* gameData = nullptr,
        ZoomToColonyCallback onZoomToColony = nullptr,
        ZoomToUnitCallback onZoomToUnit = nullptr
    );
    ~LaborAdviserScreen() override = default;

    void onEnter() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;
    bool supportsWindowedSubScreen() const override { return true; }

    int getSelectedProfession() const { return _selectedProfession; }
    void setSelectedProfession(int prof);

private:
    void gatherLaborData();
    void updateDetailClickAreas(int prof);
    bool handleMouseClick(int x, int y);
    void renderMain(SDL_Renderer* renderer);
    void renderDetail(SDL_Renderer* renderer);
    std::string getLabel(const std::string& section, size_t index, const std::string& fallback = "") const;
    const Colonize::GameData* getEffectiveGameData() const;

    const GameState& _gameState;
    const Colonize::GameData* _gameData;
    ZoomToColonyCallback _onZoomToColony;
    ZoomToUnitCallback _onZoomToUnit;

    int _selectedProfession = -1; // -1 = main report, 0..31 = detail report for profession

    std::vector<ColonistLocation> _locationsByProfession[32];
    int _countsByProfession[32]{};
    int _europeCounts[32]{};
    int _mapboardCounts[32]{};
    int _colonyTotalCounts[32]{};
    std::vector<ColonyBreakdownItem> _colonyBreakdown[32];

    std::vector<ColonyClickArea> _detailColonyClickAreas;
};

} // namespace Viceroy
