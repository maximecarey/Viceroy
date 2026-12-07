#pragma once

#include <SDL2/SDL.h>
#include <string>
#include <vector>
#include <cstdint>
#include <colonize/Palette.h>
#include <colonize/Font.h>

class ViewerContext {
public:
    virtual ~ViewerContext() = default;

    virtual SDL_Window* getWindow() const = 0;
    virtual SDL_Renderer* getRenderer() const = 0;
    virtual const std::string& getAssetsPath() const = 0;
    virtual std::string resolveAssetPath(const std::string& filename) const = 0;

    virtual const Colonize::Palette& getDefaultPalette() const = 0;
    virtual SDL_Color getPaletteColor(uint8_t index, uint8_t alpha = 255) const {
        const auto c = getDefaultPalette().getColor(index);
        return SDL_Color{c.r, c.g, c.b, alpha};
    }
    virtual Colonize::Font* getUIFont() = 0;

    virtual SDL_Texture* createTextureFromPixels(const std::vector<uint8_t>& pixels, int width, int height,
                                                 const Colonize::Palette& palette, bool transparentGray = false) = 0;
    virtual void renderText(const std::string& text, int x, int y, bool alignRight = false, int scale = 2,
                            const Colonize::Font* font = nullptr) = 0;
    virtual void renderPaletteText(const std::string& text, int x, int y) = 0;
    virtual void handleBasicEvent(const SDL_Event& event, bool& running) = 0;
};

