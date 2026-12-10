#pragma once

#include "Screen.h"
#include <functional>
#include <string>

namespace Viceroy {

/**
 * DOS Endgame Rank / Exploits Screen (2nd screen in retirement / completion sequence).
 *
 * Renders @EXPLOITS header, SCORE%02d.SS portrait in a sunken wooden frame with the
 * @SCORE dedication caption underneath, and the bottom-right @SCORE rank ladder
 * ascending to the achieved rank.
 */
class RankScreen : public Screen {
public:
    RankScreen(
        int ratingPercent,
        int rankIndex,
        std::string countryName,
        std::string leaderName,
        std::function<void()> onDismiss = {}
    );
    ~RankScreen() override = default;

    void onEnter() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;
    bool supportsWindowedSubScreen() const override { return true; }

private:
    int _ratingPercent = 0;
    int _rankIndex = -1;
    std::string _countryName;
    std::string _leaderName;
    std::function<void()> _onDismiss;
    bool _dismissed = false;
};

} // namespace Viceroy
