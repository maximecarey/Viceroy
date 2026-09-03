#pragma once

#include "Screen.h"
#include "AnimationCompositor.h"
#include <string>
#include <vector>
#include <functional>

namespace Viceroy {

/**
 * Opening cinematic keyframe trigger from OPENING.TXT.
 */
struct OpeningEvent {
    int series = 0;              // Sprite series index
    int triggerFrame = 0;        // Master timeline frame mark (0 to 891)
    int repeats = 0;             // Number of loops
    int baseX = 0;               // X anchor position
    bool fired = false;          // Whether track has been spawned/activated
};

/**
 * Credit card entry from @CREDITS in OPENING.TXT.
 */
struct CreditCard {
    int startFrame = 0;
    int endFrame = 0;
    int series = 0;
    int sprite = 0;
};

/**
 * Opening cinematic sequence screen running the 891-frame master timeline.
 * Handles ocean backdrop, sailing caravel, credits cards, monsters, and logo reveal.
 */
class OpeningCinematicScreen : public Screen {
public:
    OpeningCinematicScreen(std::function<void()> onFinished = nullptr);
    
    void onEnter() override;
    void onExit() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    ScreenResult update(float deltaTime) override;
    void render(SDL_Renderer* renderer) override;

    static std::string getAnimationFilename(int seriesNum);
    static std::string getCreditCardFilename(int seriesNum);

private:
    void initTimelineEvents();
    void loadShipPath();
    void updateTimeline(int frame);

    std::function<void()> _onFinished;
    
    float _timeAccumulator = 0.0f;
    float _elapsedTotalTime = 0.0f;
    float _frameRate = 16.0f;           // Master timeline frame rate (~16 FPS)
    int _currentTimelineFrame = 0;      // Master timeline tick (0..891)
    static constexpr int kMaxTimelineFrames = 891;
    
    AnimationCompositor _compositor;
    std::vector<OpeningEvent> _events;
    std::vector<CreditCard> _credits;
    std::vector<SDL_Point> _shipPath;
    
    bool _isFinished = false;
};

} // namespace Viceroy
