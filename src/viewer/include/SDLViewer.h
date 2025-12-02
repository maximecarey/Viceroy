#pragma once
#include <SDL2/SDL.h>
#include <chrono>
#include <memory>
#include <map>
#include <colonize/MadsPack.h>
#include <colonize/Palette.h>
#include <colonize/Picture.h>
#include <colonize/SpriteSheet.h>
#include <colonize/Font.h>
#include <colonize/Animation.h>
#include <colonize/Map.h>

static constexpr const char* DEFAULT_PALETTE = "VICEROY.PAL";
static constexpr const char* TERRAIN_SPRITES = "TERRAIN.SS";
static constexpr int TILE_SIZE = 16;

class SDLViewer {
public:
    SDLViewer();
    ~SDLViewer();

    void viewSprites(const Colonize::MadsPack& pack);
    void viewFont(const Colonize::MadsPack& pack);
    void viewAnimation(const std::string& txtFilePath);
    void viewPicture(const Colonize::MadsPack& pack);
    void viewMap(const std::string& mapFilePath);

private:
    void handleSpriteEvent(const SDL_Event& event, size_t maxFrames);
    void handleBasicEvent(const SDL_Event& event);
    void handleMapEvent(const SDL_Event& event);
    void renderSprite(const Colonize::Sprite& sprite);
    void renderFontGrid(const Colonize::MadsPack& pack);
    void renderPicture(const Colonize::Picture& picture);
    void renderMap();
    
    // Load terrain sprites for map rendering
    void loadTerrainSprites();
    
    // Get the tile index for a terrain byte
    int getTileIndex(uint8_t terrainByte, int y, int mapHeight) const;
    
    // Helper to load sprite sheets for animation
    std::string getSpriteSheetPath(int seriesNum, const std::string& baseName);
    void loadSpriteSheets(const Colonize::Animation& animation, const std::string& basePath);

    SDL_Texture* createTextureFromPixels(const std::vector<uint8_t>& pixels, int width, int height, 
                                         const Colonize::Palette& palette, bool transparentGray = false);

    SDL_Window* _window;
    SDL_Renderer* _renderer;
    bool _running;
    int _currentFrame;
    std::chrono::steady_clock::time_point _lastFrameTime;
    std::unique_ptr<Colonize::Palette> _palette;
    
    // Cache loaded sprite sheets for animation
    std::map<int, std::unique_ptr<Colonize::SpriteSheet>> _spriteSheets;
    
    // Map rendering
    std::unique_ptr<Colonize::Map> _map;
    std::unique_ptr<Colonize::SpriteSheet> _terrainSprites;
    std::vector<SDL_Texture*> _terrainTextures;
    int _scrollX = 0;
    int _scrollY = 0;
    int _zoomLevel = 4;  // Default zoom for sprites
    float _mapZoom = 1.0f;  // Zoom for map view
    
    // UI overlay
    bool _showOverlay = true;
    std::unique_ptr<Colonize::Font> _uiFont;
    size_t _totalFrames = 0;  // For sprite viewer
    
    // Helper for text rendering
    void loadUIFont();
    void renderText(const std::string& text, int x, int y, bool alignRight = false);
};