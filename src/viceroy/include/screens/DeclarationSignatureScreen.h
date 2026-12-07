#pragma once

#include "Screen.h"
#include <string>
#include <vector>
#include <functional>

namespace Viceroy {

/**
 * Letter stroke state for calligraphic cursive signature animation.
 */
struct CalligraphyLetter {
    char character = '\0';
    std::string assetPath;                  // e.g. DEC-UPPG.SS or DEC-LOWe.SS
    int posX = 0;
    int posY = 0;
    size_t currentFrame = 0;
    size_t totalFrames = 0;
    bool active = false;
    bool completed = false;
};

/**
 * Declaration of Independence screen rendering the DECLARAT.PIK document
 * and dynamically animating cursive quill strokes for the leader/signatory name.
 */
class DeclarationSignatureScreen : public Screen {
public:
    DeclarationSignatureScreen(std::string leaderName = "George Washington",
                               std::string countryName = "United States of America",
                               std::function<void()> onSigned = nullptr);
    
    void onEnter() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    ScreenResult update(float deltaTime) override;
    void render(SDL_Renderer* renderer) override;

    static std::string getLetterAssetPath(char c);

private:
    void prepareCalligraphySequence();

    std::string _leaderName;
    std::string _countryName;
    std::function<void()> _onSigned;
    
    std::vector<CalligraphyLetter> _letters;
    size_t _activeLetterIndex = 0;
    
    float _strokeTimer = 0.0f;
    float _strokeSpeed = 1.0f / 24.0f;     // Cursive stroke frame speed (~24 FPS)
    
    bool _isSquiggleStarted = false;
    bool _isSquiggleFinished = false;
    std::string _squiggleAsset = "DEC-SQIG.SS";
    int _squiggleX = 0;
    int _squiggleY = 0;
    size_t _squiggleFrame = 0;
    size_t _squiggleTotalFrames = 0;
    
    bool _isFullySigned = false;
    bool _dismissed = false;
};

} // namespace Viceroy

