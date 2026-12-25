#pragma once

#include "Screen.h"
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
 * Royal audience overlay screen displaying the animated King portrait
 * (KING.SS base + KING2.SS 8-frame pinky-ring animation) alongside a
 * data-driven GAME.TXT decree dialog rendered via DialogRenderer.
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
    bool isOverlay() const override { return true; }
    bool isResponsiveFullWindow() const override { return true; }
    bool supportsWindowedSubScreen() const override { return false; }

    const Dialog* getDialog() const { return _dialog.get(); }

private:
    void initDialog();
    void finishDecision(int optionIndex);

    KingAudienceType _type;
    std::string _dialogName;
    std::unordered_map<std::string, std::string> _placeholders;
    std::vector<std::string> _extraOptions;
    std::function<void(int optionIndex)> _onDecision;

    std::unique_ptr<Dialog> _dialog;
    bool _isDismissed = false;
};

} // namespace Viceroy

