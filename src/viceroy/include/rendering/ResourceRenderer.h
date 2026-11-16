#pragma once

#include "managers/AssetManager.h"
#include "managers/FontManager.h"
#include "rendering/TextCache.h"

#include <SDL2/SDL.h>
#include <string>
#include <vector>

namespace Viceroy {

/**
 * Options for configuring resource icon fanning, spacing, and number badges.
 */
struct ResourceRenderOptions {
    int availableWidth = 1000;
    bool drawNumber = false;
    float scaleX = 1.0f;
    float scaleY = 1.0f;
    int overlaySpriteIdx = -1;
    bool center = false;
    int defaultStep = 0;
    int minStep = 0;
    bool suppressBadge = false;
};

/**
 * Unified resource rendering service.
 * Handles single or stacked resource icon layout, adaptive fanning,
 * compaction, compression, and high-visibility number badges.
 */
class ResourceRenderer {
public:
    ResourceRenderer() = default;
    ResourceRenderer(AssetManager* assetManager, FontManager* fontManager, TextCache* textCache)
        : _assetManager(assetManager), _fontManager(fontManager), _textCache(textCache) {}

    void setContext(AssetManager* assetManager, FontManager* fontManager, TextCache* textCache) {
        _assetManager = assetManager;
        _fontManager = fontManager;
        _textCache = textCache;
    }

    AssetManager* getAssetManager() const { return _assetManager; }
    FontManager* getFontManager() const { return _fontManager; }
    TextCache* getTextCache() const { return _textCache; }

    /**
     * Render a sequence of resource icons.
     * @return Virtual width consumed by rendered icons.
     */
    int renderSequence(SDL_Renderer* renderer,
                       const std::string& sheetName,
                       const std::vector<size_t>& spriteIndices,
                       int startX, int startY,
                       const ResourceRenderOptions& options = {}) const;

    /**
     * Render homogeneous resource icons (same sprite repeated `count` times).
     * @return Virtual width consumed by rendered icons.
     */
    int renderIcons(SDL_Renderer* renderer,
                    const std::string& sheetName,
                    size_t spriteIdx,
                    int count,
                    int startX, int startY,
                    const ResourceRenderOptions& options = {}) const;

private:
    AssetManager* _assetManager = nullptr;
    FontManager* _fontManager = nullptr;
    TextCache* _textCache = nullptr;
};

} // namespace Viceroy
