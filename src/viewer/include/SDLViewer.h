#pragma once

#include <SDL2/SDL.h>
#include <memory>
#include <string>
#include <vector>
#include <unordered_map>

#include <colonize/MadsPack.h>
#include <colonize/Palette.h>
#include <colonize/Picture.h>
#include <colonize/SpriteSheet.h>
#include <colonize/Font.h>
#include <colonize/Animation.h>
#include <colonize/Map.h>
#include <colonize/PhysSprites.h>
#include <colonize/SaveGame.h>
#include <colonize/Coldig.h>
#include <colonize/SoundId.h>

#include "strategies/ViewerContext.h"
#include "strategies/PaletteViewer.h"
#include "strategies/PictureViewer.h"
#include "strategies/SpriteViewer.h"
#include "strategies/FontViewer.h"
#include "strategies/AnimationViewer.h"
#include "strategies/MapViewer.h"
#include "strategies/AudioViewer.h"
#include "strategies/SoundtrackViewer.h"

static constexpr const char* DEFAULT_PALETTE = "VICEROY.PAL";
static constexpr const char* TERRAIN_SPRITES = "TERRAIN.SS";
static constexpr const char* PHYS_SPRITES = "PHYS0.SS";
static constexpr int TILE_SIZE = 16;

class SDLViewer : public ViewerContext {
public:
    explicit SDLViewer(const std::string& assetsPath = "");
    ~SDLViewer() override;

    void setAssetsPath(const std::string& assetsPath) { _assetsPath = assetsPath; }

    // Facade API delegated to dedicated strategies
    void viewSprites(const Colonize::MadsPack& pack);
    void viewFont(const Colonize::MadsPack& pack);
    void viewAnimation(const std::string& txtFilePath);
    void viewPicture(const Colonize::MadsPack& pack);
    void viewMap(const std::string& mapFilePath);
    void viewPalette(const std::string& palFilePath);
    void viewAudio(const std::string& binFilePath);
    void viewSoundtrack(const std::string& colFilePath);
    void exportMap(const std::string& mapFilePath, const std::string& outputPath);

    // ViewerContext interface implementation
    SDL_Window* getWindow() const override { return _window; }
    SDL_Renderer* getRenderer() const override { return _renderer; }
    const std::string& getAssetsPath() const override { return _assetsPath; }
    std::string resolveAssetPath(const std::string& filename) const override;
    const Colonize::Palette& getDefaultPalette() const override { return *_palette; }
    Colonize::Font* getUIFont() override;
    SDL_Texture* createTextureFromPixels(const std::vector<uint8_t>& pixels, int width, int height,
                                         const Colonize::Palette& palette, bool transparentGray = false) override;
    void renderText(const std::string& text, int x, int y, bool alignRight = false, int scale = 2,
                    const Colonize::Font* font = nullptr) override;
    void renderPaletteText(const std::string& text, int x, int y) override;
    void handleBasicEvent(const SDL_Event& event, bool& running) override;

private:
    void loadUIFont();
    void clearTextCache();

    std::string _assetsPath;
    SDL_Window* _window = nullptr;
    SDL_Renderer* _renderer = nullptr;
    std::unique_ptr<Colonize::Palette> _palette;
    std::unique_ptr<Colonize::Font> _uiFont;

    // Strategies
    SpriteViewer _spriteViewer;
    PictureViewer _pictureViewer;
    FontViewer _fontViewer;
    AnimationViewer _animationViewer;
    MapViewer _mapViewer;
    PaletteViewer _paletteViewer;
    AudioViewer _audioViewer;
    SoundtrackViewer _soundtrackViewer;

    struct ViewerTextCacheKey {
        std::string text;
        const Colonize::Font* font = nullptr;
        int scale = 1;

        bool operator==(const ViewerTextCacheKey& other) const {
            return font == other.font && scale == other.scale && text == other.text;
        }
    };

    struct ViewerTextCacheKeyHash {
        size_t operator()(const ViewerTextCacheKey& k) const noexcept {
            size_t h1 = std::hash<std::string>{}(k.text);
            size_t h2 = std::hash<const void*>{}(k.font);
            size_t h3 = std::hash<int>{}(k.scale);
            return h1 ^ (h2 << 1) ^ (h3 << 2);
        }
    };

    struct ViewerCachedText {
        SDL_Texture* texture = nullptr;
        int width = 0;
        int height = 0;
    };

    std::unordered_map<ViewerTextCacheKey, ViewerCachedText, ViewerTextCacheKeyHash> _textCache;
};