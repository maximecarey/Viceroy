#pragma once

#include "Screen.h"
#include "AnimationCompositor.h"
#include <string>
#include <functional>

namespace Viceroy {

/**
 * Reason / Context for King audience.
 */
enum class KingAudienceType {
    TaxDemand,          // King demands tax hike
    TeaPartyBoycott,    // Player threw tea in harbor; King is angry and institutes boycott
    TroopMobilization,  // King sends Expeditionary Force reinforcements
    WarDeclaration,     // European War declared
    RoyalPraise         // Positive congratulatory message
};

/**
 * Royal audience screen displaying the throne room (KINGLSS1.PIK),
 * animated King portrait/reaction (KING.SS, KINGLOSE.SS, KINGWIN.SS),
 * and royal decree dialog options.
 */
class KingAudienceScreen : public Screen {
public:
    KingAudienceScreen(KingAudienceType type,
                       int nationIndex = 0,
                       int taxHikePercent = 0,
                       std::string cargoName = "",
                       std::function<void(bool accepted)> onDecision = nullptr);
    
    void onEnter() override;
    void onExit() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    ScreenResult update(float deltaTime) override;
    void render(SDL_Renderer* renderer) override;

private:
    void initKingAnimation();

    KingAudienceType _type;
    int _nationIndex;
    int _taxHikePercent;
    std::string _cargoName;
    std::function<void(bool accepted)> _onDecision;
    
    AnimationCompositor _compositor;
    
    int _selectedOption = 0; // 0 = Accept, 1 = Refuse
    bool _hasChoice = false;
    bool _isDismissed = false;
};

} // namespace Viceroy

