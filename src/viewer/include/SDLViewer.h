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
#include <colonize/PhysSprites.h>
#include <colonize/SaveGame.h>
#include <colonize/Coldig.h>
#include <colonize/SoundId.h>

static constexpr const char* DEFAULT_PALETTE = "VICEROY.PAL";
static constexpr const char* TERRAIN_SPRITES = "TERRAIN.SS";
static constexpr const char* PHYS_SPRITES = "PHYS0.SS";
static constexpr int TILE_SIZE = 16;

class SDLViewer {
public:
    explicit SDLViewer(const std::string& assetsPath = "");
    ~SDLViewer();

    void setAssetsPath(const std::string& assetsPath) { _assetsPath = assetsPath; }
    std::string resolveAssetPath(const std::string& filename) const;

    void viewSprites(const Colonize::MadsPack& pack);
    void viewFont(const Colonize::MadsPack& pack);
    void viewAnimation(const std::string& txtFilePath);
    void viewPicture(const Colonize::MadsPack& pack);
    void viewMap(const std::string& mapFilePath);
    void viewPalette(const std::string& palFilePath);
    void viewAudio(const std::string& binFilePath);
    
    // Export map to BMP file without running event loop
    void exportMap(const std::string& mapFilePath, const std::string& outputPath);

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
    void loadPhysSprites();
    void createBlendMasks();  // Create blend mask textures from PHYS sprites
    
    // Get the tile index for a terrain byte
    int getTileIndex(uint8_t terrainByte, int y, int mapHeight) const;
    
    // Get base terrain type (0-7) from a terrain byte, -1 if water
    int getBaseTerrainType(uint8_t terrainByte) const;
    
    // Get terrain byte at coordinates (handles both Map and SaveGame)
    uint8_t getTerrainAt(int x, int y) const;
    
    // Render terrain blending for a tile
    void renderTerrainBlending(int x, int y, int scaledTileSize);
    
    // Get PHYS sprite indices for terrain features at a tile
    
    // Get PHYS sprite indices for terrain features at a tile
    std::vector<int> getPhysSpriteIndices(int x, int y) const;
    
    // Render shorelines for a water tile (8x8 sprites at corners)
    void renderShorelines(int x, int y, int scaledTileSize);
    
    // Export current map view to a BMP file
    void exportMapToBMP(const std::string& filename);
    
    // Check if neighbor has the same feature (for connected sprites)
    bool hasFeatureAt(int x, int y, uint8_t featureMask) const;
    
    // Get resource sprite index for a tile (-1 if no resource)
    int getResourceSpriteIndex(int x, int y) const;
    
    // Helper to load sprite sheets for animation
    std::string getSpriteSheetPath(int seriesNum, const std::string& baseName);
    void loadSpriteSheets(const Colonize::Animation& animation, const std::string& basePath);

    SDL_Texture* createTextureFromPixels(const std::vector<uint8_t>& pixels, int width, int height, 
                                         const Colonize::Palette& palette, bool transparentGray = false);
    std::string _assetsPath;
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
    std::unique_ptr<Colonize::SaveGame> _saveGame;  // For save game viewing
    std::unique_ptr<Colonize::SpriteSheet> _terrainSprites;
    std::unique_ptr<Colonize::SpriteSheet> _physSprites;
    std::vector<SDL_Texture*> _terrainTextures;
    std::vector<SDL_Texture*> _physTextures;
    std::vector<SDL_Texture*> _blendMasks;  // Blend masks for terrain transitions (N, E, S, W)
    int _scrollX = 0;
    int _scrollY = 0;
    int _zoomLevel = 4;  // Default zoom for sprites
    float _mapZoom = 1.0f;  // Zoom for map view
    bool _showFeatures = true;  // Toggle terrain feature overlays
    bool _showResources = true; // Toggle resource overlays
    
    // UI overlay
    bool _showOverlay = true;
    std::unique_ptr<Colonize::Font> _uiFont;
    size_t _totalFrames = 0;  // For sprite viewer
    
    // Helper for text rendering
    void loadUIFont();
    void renderText(const std::string& text, int x, int y, bool alignRight = false, int scale = 2,
                    const Colonize::Font* font = nullptr);
    void renderPaletteText(const std::string& text, int x, int y);
    void clearTextCache();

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