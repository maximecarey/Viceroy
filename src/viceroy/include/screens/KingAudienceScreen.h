#pragma once

#include "Screen.h"
#include "AnimationCompositor.h"
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace Viceroy {

class Dialog;

/**
 * Reason / Context for King audience.
 */
enum class KingAudienceType {
    TaxDemand,          // King demands tax hike
    TeaPartyBoycott,    // Player threw tea in harbor; King is angry and institutes boycott
    TroopMobilization,  // King sends Expeditionary Force reinforcements
    WarDeclaration,     // European War declared
    RoyalPraise,        // Positive congratulatory message (@KINGVICTORY / @KINGMERCY)
    RoyalGrant,         // Royal Treasury grant (@KINGFUND)
    RoyalFrigate        // Free Royal Frigate offer (@KINGFRIGATE)
};

/**
 * Royal audience screen displaying the throne room (KINGLSS1.PIK),
 * animated King portrait/reaction (KING.SS, KINGLOSE.SS, KINGWIN.SS),
 * and a data-driven GAME.TXT decree dialog rendered via DialogRenderer.
 */
class KingAudienceScreen : public Screen {
public:
    KingAudienceScreen(KingAudienceType type,
                       std::string dialogName = "KINGTAX",
                       std::unordered_map<std::string, std::string> placeholders = {},
                       std::vector<std::string> extraOptions = {},
                       std::function<void(int optionIndex)> onDecision = nullptr);

    void onEnter() override;
    void onExit() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    ScreenResult update(float deltaTime) override;
    void render(SDL_Renderer* renderer) override;
    bool supportsWindowedSubScreen() const override { return true; }

private:
    void initKingAnimation();
    void initDialog();
    void finishDecision(int optionIndex);

    KingAudienceType _type;
    std::string _dialogName;
    std::unordered_map<std::string, std::string> _placeholders;
    std::vector<std::string> _extraOptions;
    std::function<void(int optionIndex)> _onDecision;

    AnimationCompositor _compositor;
    std::unique_ptr<Dialog> _dialog;
    bool _isDismissed = false;
};

} // namespace Viceroy

