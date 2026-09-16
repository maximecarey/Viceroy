#pragma once

#include "ViewerContext.h"
#include <colonize/MadsPack.h>
#include <colonize/SpriteSheet.h>

class SpriteViewer {
public:
    SpriteViewer() = default;

    void view(const Colonize::MadsPack& pack, ViewerContext& ctx);
    void renderSprite(const Colonize::Sprite& sprite, int zoomLevel, const Colonize::Palette& palette, ViewerContext& ctx);
    void handleSpriteEvent(const SDL_Event& event, size_t maxFrames, bool& running);

private:
    int _currentFrame = 0;
    int _zoomLevel = 4;
    bool _showOverlay = true;
};

