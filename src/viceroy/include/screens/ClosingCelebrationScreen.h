#pragma once

#include "Screen.h"
#include "AnimationCompositor.h"
#include <functional>
#include <random>

namespace Viceroy {

/**
 * Victory closing celebration screen running 7 concurrent animation layers
 * (Liberty Bell swinging, random fireworks, and cheering crowd) over CLOS-BKG.PIK.
 */
class ClosingCelebrationScreen : public Screen {
public:
    ClosingCelebrationScreen(std::function<void()> onFinished = nullptr);
    
    void onEnter() override;
    void onExit() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    ScreenResult update(float deltaTime) override;
    void render(SDL_Renderer* renderer) override;

private:
    void initConcurrentLayers();
    void triggerRandomFirework();

    std::function<void()> _onFinished;
    AnimationCompositor _compositor;
    
    float _fireworkTimer = 0.0f;
    float _nextFireworkDelay = 0.5f;
    std::mt19937 _rng{1776};
    
    bool _isFinished = false;
};

} // namespace Viceroy

