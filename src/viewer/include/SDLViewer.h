#pragma once
#include <SDL2/SDL.h>
#include <chrono>
#include <memory>
#include <colonize/MadsPack.h>
#include <colonize/Palette.h>
#include <colonize/Picture.h>
#include <colonize/SpriteSheet.h>
#include <colonize/Font.h>

static constexpr const char* DEFAULT_PALETTE = "VICEROY.PAL";

class SDLViewer {
public:
    SDLViewer();
    ~SDLViewer();

    void viewSprites(const Colonize::MadsPack& pack);
    void viewFont(const Colonize::MadsPack& pack);
    void viewAnimation(const Colonize::MadsPack& pack);
    void viewPicture(const Colonize::MadsPack& pack);

private:
    void handleSpriteEvent(const SDL_Event& event, size_t maxFrames);
    void handleBasicEvent(const SDL_Event& event);
    void renderSprite(const Colonize::Sprite& sprite);
    void renderFontGrid(const Colonize::MadsPack& pack);
    void renderFrame(const Colonize::MadsPackEntry& entry);
    void renderPicture(const Colonize::Picture& picture);

    SDL_Texture* createTextureFromPixels(const std::vector<uint8_t>& pixels, int width, int height, 
                                         const Colonize::Palette& palette);

    SDL_Window* _window;
    SDL_Renderer* _renderer;
    bool _running;
    int _currentFrame;
    std::chrono::steady_clock::time_point _lastFrameTime;
    std::unique_ptr<Colonize::Palette> _palette;
};