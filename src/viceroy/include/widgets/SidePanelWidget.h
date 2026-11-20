#pragma once

#include "GameState.h"
#include "MiniMapWidget.h"
#include "PaletteConstants.h"
#include "AssetManager.h"
#include "FontManager.h"
#include "LabelManager.h"
#include "EntityRenderer.h"
#include "rendering/UnitRenderer.h"
#include <SDL2/SDL.h>
#include <string>
#include <vector>
#include <unordered_map>

namespace Colonize {
class GameData;
}

namespace Viceroy {

struct CachedPanelText {
    SDL_Texture* texture = nullptr;
    int width = 0;
    int height = 0;
};

class Screen;
class MapViewportWidget;

/**
 * SidePanelWidget encapsulates all rendering and interaction for the right-hand sidebar
 * (virtual coordinates X=240 to 320, width 80):
 * - 1px vertical black divider
 * - Embedded MiniMapWidget
 * - 1px horizontal black bar
 * - Season & Year header
 * - Gold & Tax header
 * - Contextual Information:
 *     Case 1: Active Unit Selected (icon, moves, location, unit type, profession/veteran, orders, terrain features/resources, colony info if on colony)
 *     Case 2: No Unit Selected & Cell Selected (location, territory owner, terrain type, features, resources, settlements, unit listing)
 */
class SidePanelWidget {
public:
    // Virtual 320x200 layout coordinates
    static constexpr int kVirtualX = 240;
    static constexpr int kVirtualY = 7;
    static constexpr int kVirtualWidth = 80;
    static constexpr int kVirtualHeight = 193;
    static constexpr int kVirtualDividerThickness = 1;

    SidePanelWidget(Screen& screen, MapViewportWidget& viewport);
    SidePanelWidget();
    ~SidePanelWidget();

    // Non-copyable
    SidePanelWidget(const SidePanelWidget&) = delete;
    SidePanelWidget& operator=(const SidePanelWidget&) = delete;

    Screen& getScreen() const { return _screen; }
    MapViewportWidget& getViewport() const { return _viewport; }

    void bindGameState(GameState& gameState);
    void markDirty() { _miniMap.markDirty(); }
    void clearTextureCaches();

    MiniMapWidget& getMiniMap() { return _miniMap; }
    const MiniMapWidget& getMiniMap() const { return _miniMap; }

    bool handleEvent(const SDL_Event& event);
    void render(SDL_Renderer* renderer = nullptr);

    // Compatibility overloads
    [[deprecated("Use handleEvent(const SDL_Event&) instead")]]
    bool handleEvent(const SDL_Event& event, float scaleX, float scaleY, MapViewportWidget& viewport);

    [[deprecated("Use render(SDL_Renderer*) instead")]]
    void render(SDL_Renderer* renderer, AssetManager* assetManager, FontManager* fontManager,
                LabelManager* labelManager, const Colonize::GameData* gameData,
                const MapViewportWidget& viewport, float scaleX, float scaleY);

    // Factored string formatting helpers (public for testing and shared use)
    static std::string formatLocationString(int x, int y, const LabelManager* labels, const Colonize::GameData* gameData);
    static std::string getTerrainTypeName(int tileX, int tileY, const GameState& state, const Colonize::GameData* gameData);
    static std::string getTerrainOwnerName(int tileX, int tileY, const GameState& state, const Colonize::GameData* gameData);
    static std::vector<std::string> getTerrainFeatureStrings(int tileX, int tileY, const GameState& state, const Colonize::GameData* gameData, const LabelManager* labels, bool includeElevation = true);
    static std::vector<std::string> getTerrainResourceStrings(int tileX, int tileY, const GameState& state, const Colonize::GameData* gameData, const LabelManager* labels);
    static std::string formatUnitNationAndType(const Colonize::UnitData& unit, const Colonize::GameData* gameData);
    static std::string formatUnitMovesString(const Colonize::UnitData& unit, const LabelManager* labels, const Colonize::GameData* gameData);
    static std::string formatUnitOrderString(uint8_t order, const Colonize::GameData* gameData);
    static std::string formatColonistProfession(const Colonize::UnitData& unit, const Colonize::GameData* gameData);
    static std::string getUnitDisplayName(const Colonize::UnitData& unit, const Colonize::GameData* gameData, const LabelManager* labels = nullptr);
    static std::string getNativeHabitationType(uint8_t nation, bool isCapital, const Colonize::GameData* gameData);

    // Sprite resolution helpers
    static int getColonySpriteIndex(uint8_t stockadeLevel);
    static int getIndianVillageSpriteIndex(uint8_t nation);
    static int getResourceSpriteIndex(int tileX, int tileY, const GameState& state);
    static int getCargoSpriteIndex(int cargoType, int16_t quantity);
    static std::vector<std::pair<int, int16_t>> selectTopColonyCargos(const int16_t stock[16]);

private:
    void renderActiveUnitContext(SDL_Renderer* renderer, AssetManager* assetManager, const Colonize::Font* tinyFont,
                                 FontManager* fontManager, LabelManager* labelManager, const Colonize::GameData* gameData,
                                 const Colonize::UnitData& unit, int panelX, int& curY, float scaleX, float scaleY);

    void renderTileContext(SDL_Renderer* renderer, AssetManager* assetManager, const Colonize::Font* tinyFont,
                           FontManager* fontManager, LabelManager* labelManager, const Colonize::GameData* gameData,
                           int tileX, int tileY, int panelX, int& curY, float scaleX, float scaleY);

    void renderSettlementBlock(SDL_Renderer* renderer, AssetManager* assetManager, const Colonize::Font* tinyFont,
                               FontManager* fontManager, LabelManager* labelManager, const Colonize::GameData* gameData,
                               int tileX, int tileY, int panelX, int& curY, float scaleX, float scaleY,
                               bool activeUnitOnColony = false);

    void renderUnitCompositeIcon(SDL_Renderer* renderer, const CachedSpriteSheet& icons, const Colonize::Font* tinyFont,
                                 const Colonize::UnitData& unit, int virtualX, int virtualY, float scaleX, float scaleY,
                                 const Colonize::Palette* palette = nullptr, const Colonize::GameData* gameData = nullptr);

    void drawPanelText(SDL_Renderer* renderer, const Colonize::Font* font, const std::string& text,
                       int virtualX, int virtualY, SDL_Color color, float scaleX, float scaleY);

    Screen& _screen;
    MapViewportWidget& _viewport;
    GameState* _gameState = nullptr;
    MiniMapWidget _miniMap;

    UnitRenderer _unitRenderer;
    std::unordered_map<std::string, CachedPanelText> _textTextureCache;
};

} // namespace Viceroy
