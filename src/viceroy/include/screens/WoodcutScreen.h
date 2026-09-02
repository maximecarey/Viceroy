#pragma once

#include "Screen.h"
#include <string>
#include <functional>

namespace Viceroy {

/**
 * Milestone woodcut event identifiers matching WDCUT01.SS through WDCUT13.SS.
 */
enum class WoodcutEvent {
    NewWorld = 1,               // WDCUT01.SS - A New World / Discovery of the New World
    DiscoveryOfNewWorld = 2,    // WDCUT02.SS
    BuildingAColony = 3,        // WDCUT03.SS - First colony founded
    MeetingTheNatives = 4,      // WDCUT04.SS - First contact with Native Americans
    TheAztecEmpire = 5,         // WDCUT05.SS - Discovery of Aztec capital
    TheIncaNation = 6,          // WDCUT06.SS - Discovery of Inca capital
    PacificOcean = 7,           // WDCUT07.SS - Reaching the Pacific Ocean
    EnteringIndianVillage = 8,  // WDCUT08.SS - Entering Indian village
    FountainOfYouth = 9,        // WDCUT09.SS - Lost City / Fountain of Youth discovered
    CargoFromNewWorld = 10,     // WDCUT10.SS - First cargo arrival in Europe
    MeetingFellowEuropeans = 11,// WDCUT11.SS - First contact with another European power
    ColonyBurning = 12,         // WDCUT12.SS - Colony under siege / burning
    IndianRaid = 13             // WDCUT13.SS - Indian war party attack
};

/**
 * Modal screen displaying a framed 192x115 milestone woodcut illustration,
 * event title, narrative text, and audio fanfare stinger.
 */
class WoodcutScreen : public Screen {
public:
    WoodcutScreen(WoodcutEvent eventType, std::string customTitle = "", std::string customMessage = "", std::function<void()> onDismiss = nullptr);
    
    void onEnter() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    ScreenResult update(float deltaTime) override;
    void render(SDL_Renderer* renderer) override;

    static std::string getWoodcutSpritePath(WoodcutEvent eventType);

private:
    WoodcutEvent _eventType;
    std::string _title;
    std::string _message;
    std::function<void()> _onDismiss;
    bool _dismissed = false;
};

} // namespace Viceroy

