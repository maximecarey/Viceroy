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
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>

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
 * SidePanelWidget encapsulates all rendering and interaction for the right-hand sidebar.
 * The sidebar anchors to the right edge of the screen with a fixed virtual width of 80px
 * (at 320x200 virtual resolution: X=240..320, Y=7..200). All internal layout coordinates
 * are expressed relative to the side panel's dynamic origin (PanelLayout::screenX, screenY).
 * - 1px vertical black divider along the left edge
 * - Embedded MiniMapWidget
 * - 1px horizontal black bar
 * - Season & Year header
 * - Gold & Tax header
 * - Contextual Information:
 *     Case 1: Active Unit Selected (icon, moves, location, unit type, profession/veteran, orders, terrain type/features/resources, carrier With: commodity cargo, settlement info if on settlement, and vertical unit list (carried passengers + other units on tile))
 *     Case 2: No Unit Selected & Cell Selected (location, territory owner, terrain type, features, resources, settlements, unit listing)
 */
class SidePanelWidget {
public:
    // Virtual reference dimensions (width 80px anchored to right edge; starts below 7px menu bar)
    static constexpr int kVirtualX = 240;
    static constexpr int kVirtualY = 7;
    static constexpr int kVirtualWidth = 80;
    static constexpr int kVirtualHeight = 193;
    static constexpr int kVirtualDividerThickness = 1;

    // Panel-relative virtual offsets (relative to panel origin (0, 0))
    static constexpr int kMiniMapOffsetX = MiniMapWidget::kPanelOffsetX;
    static constexpr int kMiniMapOffsetY = MiniMapWidget::kPanelOffsetY;
    static constexpr int kHorizontalBarOffsetY = kMiniMapOffsetY + MiniMapWidget::kVirtualHeight;
    static constexpr int kContentLeftPad = 2;
    static constexpr int kSeasonOffsetY = 44;
    static constexpr int kGoldOffsetY = 51;
    static constexpr int kContextStartOffsetY = 61;
    static constexpr int kHeaderMaxTextWidth = kVirtualWidth - 5;
    static constexpr int kActiveUnitTextOffsetX = 20;
    static constexpr int kUnitListTextOffsetX = 20;
    static constexpr int kSettlementTextOffsetX = 24;
    static constexpr int kUnitListBottomMargin = 6;
    static constexpr int kSettlementClickTopOffsetY = 63;
    static constexpr int kSettlementClickBottomOffsetY = 153;
    static constexpr int kForeignTurnStripeHeight = 8;

    struct PanelLayout {
        int screenX = kVirtualX;
        int screenY = kVirtualY;
        int screenW = kVirtualWidth;
        int screenH = kVirtualHeight;
        int virtualHeight = kVirtualHeight;
        float scaleX = 1.0f;
        float scaleY = 1.0f;

        int toScreenX(int localX) const {
            return screenX + static_cast<int>(std::lround(localX * scaleX));
        }

        int toScreenY(int localY) const {
            return screenY + static_cast<int>(std::lround(localY * scaleY));
        }

        int screenToLocalX(int sx) const {
            return (scaleX > 0.0f) ? static_cast<int>(std::floor((sx - screenX) / scaleX)) : 0;
        }

        int screenToLocalY(int sy) const {
            return (scaleY > 0.0f) ? static_cast<int>(std::floor((sy - screenY) / scaleY)) : 0;
        }
    };

    static PanelLayout computeLayout(int screenWidth, int screenHeight, float scaleX, float scaleY);
    PanelLayout getPanelLayout(SDL_Renderer* renderer = nullptr) const;
    static bool isPointInPanel(int screenX, int screenY, const PanelLayout& layout);
    bool isPointInPanel(int screenX, int screenY) const;
    static bool isPointInSettlementArea(int screenX, int screenY, const PanelLayout& layout);
    bool isPointInSettlementArea(int screenX, int screenY) const;
    static bool isPointInInfoArea(int screenX, int screenY, const PanelLayout& layout);
    bool isPointInInfoArea(int screenX, int screenY) const;

    void setAwaitingEndOfTurn(bool awaiting) { _awaitingEndOfTurn = awaiting; }
    bool isAwaitingEndOfTurn() const { return _awaitingEndOfTurn; }

    void setForeignTurnOwner(int owner) { _foreignTurnOwner = owner; }
    void clearForeignTurnOwner() { _foreignTurnOwner = -1; }
    int getForeignTurnOwner() const { return _foreignTurnOwner; }

    void setCanSkipForeignTurn(bool canSkip) { _canSkipForeignTurn = canSkip; }
    bool canSkipForeignTurn() const { return _canSkipForeignTurn; }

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
    bool handleEvent(const SDL_Event& event, int screenWidth, int screenHeight,
                     float scaleX, float scaleY, MapViewportWidget& viewport);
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
    static std::string formatUnitOrderString(const Colonize::UnitData& unit, const GameState* state, const Colonize::GameData* gameData);
    static std::string formatColonistProfession(const Colonize::UnitData& unit, const Colonize::GameData* gameData);
    static std::string getUnitDisplayName(const Colonize::UnitData& unit, const Colonize::GameData* gameData, const LabelManager* labels = nullptr);
    static std::string formatUnitListLabel(const Colonize::UnitData& unit, const Colonize::GameData* gameData, const LabelManager* labels = nullptr);
    static std::string getNativeHabitationType(uint8_t nation, bool isCapital, const Colonize::GameData* gameData);
    static std::string getEndOfTurnLabel(const LabelManager* labels, const Colonize::GameData* gameData);
    static uint8_t getEndOfTurnBlinkColorIndex(bool blinkVisible);
    static std::string getWaitingForTurnLabel(const LabelManager* labels, const Colonize::GameData* gameData);
    static std::string getPressSpaceToSkipLabel(const LabelManager* labels, const Colonize::GameData* gameData);
    static std::string getForeignTurnFactionName(int owner, const Colonize::GameData* gameData);
    static uint8_t getForeignTurnColorIndex(int owner, const Colonize::GameData* gameData);
    static uint8_t getForeignTurnDarkColorIndex(int owner, const Colonize::GameData* gameData);

    // Sprite resolution helpers
    static int getColonySpriteIndex(uint8_t stockadeLevel);
    static int getIndianVillageSpriteIndex(uint8_t nation);
    static int getResourceSpriteIndex(int tileX, int tileY, const GameState& state);
    static int getCargoSpriteIndex(int cargoType, int16_t quantity);
    static std::vector<std::pair<int, int16_t>> selectTopColonyCargos(const int16_t stock[16]);

private:
    void renderImpl(SDL_Renderer* renderer, AssetManager* assetManager, FontManager* fontManager,
                    LabelManager* labelManager, const Colonize::GameData* gameData,
                    const MapViewportWidget& viewport, float scaleX, float scaleY);

    void renderActiveUnitContext(SDL_Renderer* renderer, AssetManager* assetManager, const Colonize::Font* tinyFont,
                                 FontManager* fontManager, LabelManager* labelManager, const Colonize::GameData* gameData,
                                 const Colonize::UnitData& unit, const PanelLayout& layout, int& curLocalY);

    void renderTileContext(SDL_Renderer* renderer, AssetManager* assetManager, const Colonize::Font* tinyFont,
                           FontManager* fontManager, LabelManager* labelManager, const Colonize::GameData* gameData,
                           int tileX, int tileY, const PanelLayout& layout, int& curLocalY);

    void renderSettlementBlock(SDL_Renderer* renderer, AssetManager* assetManager, const Colonize::Font* tinyFont,
                               FontManager* fontManager, LabelManager* labelManager, const Colonize::GameData* gameData,
                               int tileX, int tileY, const PanelLayout& layout, int& curLocalY,
                               bool activeUnitOnColony = false);

    void renderTileUnitList(SDL_Renderer* renderer, AssetManager* assetManager, const Colonize::Font* tinyFont,
                            const Colonize::Palette* palette, LabelManager* labelManager,
                            const Colonize::GameData* gameData, int tileX, int tileY,
                            const PanelLayout& layout, int& curLocalY,
                            int excludeUnitIdx = -1, const std::unordered_set<int>* excludeSet = nullptr,
                            const std::vector<int>* prioritizeUnits = nullptr);

    void renderUnitCompositeIcon(SDL_Renderer* renderer, const CachedSpriteSheet& icons, const Colonize::Font* tinyFont,
                                 const Colonize::UnitData& unit, const PanelLayout& layout, int localX, int localY,
                                 const Colonize::Palette* palette = nullptr, const Colonize::GameData* gameData = nullptr);

    void renderForeignTurnIndicator(SDL_Renderer* renderer, AssetManager* assetManager,
                                    const Colonize::Font* tinyFont, FontManager* fontManager,
                                    LabelManager* labelManager,
                                    const Colonize::GameData* gameData, const PanelLayout& layout);

    void drawPanelText(SDL_Renderer* renderer, const Colonize::Font* font, const std::string& text,
                       const PanelLayout& layout, int localX, int localY, SDL_Color color,
                       bool flatColor = false);

    Screen& _screen;
    MapViewportWidget& _viewport;
    GameState* _gameState = nullptr;
    MiniMapWidget _miniMap;

    UnitRenderer _unitRenderer;
    std::unordered_map<std::string, CachedPanelText> _textTextureCache;
    float _cachedTextScaleX = 0.0f;
    float _cachedTextScaleY = 0.0f;
    bool _awaitingEndOfTurn = false;
    int _foreignTurnOwner = -1;
    bool _canSkipForeignTurn = false;
};

} // namespace Viceroy
