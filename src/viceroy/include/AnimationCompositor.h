#pragma once

#include <vector>
#include <string>
#include <memory>
#include <cstdint>
#include <functional>
#include <SDL2/SDL.h>

namespace Viceroy {

class AssetManager;
struct CachedSpriteSheet;

/**
 * Represents an individual animated sprite layer in a composite scene.
 */
struct SpriteTrack {
    std::string assetPath;                  // Path to .SS sprite sheet
    int seriesId = 0;                       // Identifier for the series
    int posX = 0;                           // Target X position in 320x200 logical space
    int posY = 0;                           // Target Y position in 320x200 logical space
    
    size_t currentFrame = 0;                // Current sprite frame index
    size_t startFrame = 0;                  // Initial sprite frame
    size_t endFrame = 0;                    // Upper frame boundary
    
    int repeatCount = 0;                    // Total loops allowed (-1 = infinite loop)
    int currentIteration = 0;               // Completed iterations
    
    float frameDuration = 1.0f / 15.0f;     // Seconds per frame
    float elapsedTime = 0.0f;               // Seconds accumulated on current frame
    float initialDelay = 0.0f;              // Delay before track starts animating
    
    bool active = true;                     // Whether track is running
    bool visible = true;                    // Whether track is rendered
    bool finished = false;                  // Whether non-looping track completed all cycles
    
    int worldBaseX = 0;                     // Fixed X position in world panorama coordinates
    bool pinToBackground = false;           // If true, posX = worldBaseX - cameraX
    
    int baseX = 0;                          // BaseX from OPENING.TXT (640, 320, 0)
    int cameraX = 0;                        // Current camera scroll offset
    bool useAnchors = false;                // If true, evaluate screenX/screenY per-frame via OPENING.EXE formula
    
    std::function<void(SpriteTrack&)> onFrameAdvance;  // Callback on frame step
    std::function<void(SpriteTrack&)> onCompleted;     // Callback on all cycles complete
    
    void reset();
    void update(float deltaTime);
    void render(SDL_Renderer* renderer, const CachedSpriteSheet& spriteSheet, const SDL_Rect& viewportRect, float scaleX, float scaleY) const;
};

/**
 * Reusable compositor for multi-layer sprite animations over a background picture (.PIK).
 * Renders into a native 320x200 logical canvas scaled cleanly to any SDL window resolution.
 */
class AnimationCompositor {
public:
    static constexpr int kNativeWidth = 320;
    static constexpr int kNativeHeight = 200;
    
    AnimationCompositor() = default;
    
    void setBackgroundPicture(std::string pikAssetPath);
    void clearBackground();
    
    size_t addTrack(const SpriteTrack& track);
    SpriteTrack* getTrack(size_t index);
    const SpriteTrack* getTrack(size_t index) const;
    const std::vector<SpriteTrack>& getTracks() const { return _tracks; }
    std::vector<SpriteTrack>& getTracks() { return _tracks; }
    size_t getTrackCount() const { return _tracks.size(); }
    void clearTracks();
    
    void update(float deltaTime);
    void render(SDL_Renderer* renderer, AssetManager& assetManager, int screenWidth, int screenHeight);
    
    SDL_Rect calculateViewport(int screenWidth, int screenHeight) const;
    
    bool areAllTracksFinished() const;

private:
    std::string _backgroundPikPath;
    std::vector<SpriteTrack> _tracks;
};

} // namespace Viceroy

