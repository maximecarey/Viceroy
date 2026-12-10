#pragma once

#include "Screen.h"
#include "game/HallOfFame.h"
#include <functional>
#include <string>
#include <vector>

namespace Viceroy {

/**
 * Colonization Hall of Fame screen rendering the top 5 historical campaigns
 * from HALLFAME.DAT over WOODPANL.PIK.
 */
class HallOfFameScreen : public Screen {
public:
    explicit HallOfFameScreen(
        int highlightIndex = -1,
        const HallOfFameEntry* overflowEntry = nullptr,
        std::function<void()> onDismiss = {}
    );
    ~HallOfFameScreen() override = default;

    void onEnter() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;
    bool supportsWindowedSubScreen() const override { return true; }

private:
    std::string getMiscLabel(size_t index, const std::string& fallback) const;
    HallOfFame _hallOfFame;
    std::vector<HallOfFameEntry> _entries;
    int _highlightIndex = -1;
    bool _hasOverflowEntry = false;
    HallOfFameEntry _overflowEntry{};
    std::function<void()> _onDismiss;
    bool _dismissed = false;
};

} // namespace Viceroy
