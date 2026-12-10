#pragma once

#include "Screen.h"
#include "rendering/WindowFrameRenderer.h"
#include <string>
#include <functional>

namespace Viceroy {

/**
 * Milestone woodcut event identifiers matching WDCUT01.SS through WDCUT13.SS.
 */
enum class WoodcutEvent {
    DiscoveryOfNewWorld = 1,    // WDCUT01.SS - WOODCUT.TXT line 1: "DISCOVERY OF THE NEW WORLD"
    NewWorld = 1,               // Alias for DiscoveryOfNewWorld
    BuildingAColony = 2,        // WDCUT02.SS - WOODCUT.TXT line 2: "BUILDING A COLONY"
    MeetingTheNatives = 3,      // WDCUT03.SS - WOODCUT.TXT line 3: "MEETING THE NATIVES"
    TheAztecEmpire = 4,         // WDCUT04.SS - WOODCUT.TXT line 4: "THE AZTEC EMPIRE"
    TheIncaNation = 5,          // WDCUT05.SS - WOODCUT.TXT line 5: "THE INCA NATION"
    PacificOcean = 6,           // WDCUT06.SS - WOODCUT.TXT line 6: "DISCOVERY OF THE PACIFIC OCEAN"
    EnteringIndianVillage = 7,  // WDCUT07.SS - WOODCUT.TXT line 7: "ENTERING INDIAN VILLAGE"
    FountainOfYouth = 8,        // WDCUT08.SS - WOODCUT.TXT line 8: "THE FOUNTAIN OF YOUTH"
    CargoFromNewWorld = 9,      // WDCUT09.SS - WOODCUT.TXT line 9: "CARGO FROM THE NEW WORLD"
    MeetingFellowEuropeans = 10,// WDCUT10.SS - WOODCUT.TXT line 10: "MEETING FELLOW EUROPEANS"
    ColonyBurning = 11,         // WDCUT11.SS - WOODCUT.TXT line 11: "COLONY BURNING"
    ColonyDestroyed = 12,       // WDCUT12.SS - WOODCUT.TXT line 12: "COLONY DESTROYED"
    IndianRaid = 13             // WDCUT13.SS - WOODCUT.TXT line 13: "INDIAN RAID"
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
    bool isOverlay() const override { return true; }
    bool isResponsiveFullWindow() const override { return true; }

    static std::string getWoodcutSpritePath(WoodcutEvent eventType);

    static constexpr uint8_t kPlaqueFontColor1Index = 0x5C; // Light brass anti-alias (FONT-NP value 1 / 0x0F)
    static constexpr uint8_t kPlaqueFontColor2Index = 0x5E; // Medium engraved brown body (FONT-NP value 2 / 0x07)
    static constexpr uint8_t kPlaqueFontColor3Index = 0x5D; // Deep dark engraved core (FONT-NP value 3 / 0x08)

    struct PlaqueFontColors {
        SDL_Color textColor{};
        SDL_Color highlightColor{};
        SDL_Color shadowColor{};
    };

    static PlaqueFontColors resolvePlaqueFontColors(const Colonize::Palette* plaquePalette,
                                                    const Colonize::Palette* fallbackPalette);

private:
    WoodcutEvent _eventType;
    std::string _title;
    std::string _message;
    std::function<void()> _onDismiss;
    bool _dismissed = false;
};

} // namespace Viceroy

