#pragma once

#include "ViewerContext.h"
#include <colonize/MadsPack.h>
#include <colonize/Font.h>

class FontViewer {
public:
    FontViewer() = default;

    void view(const Colonize::MadsPack& pack, ViewerContext& ctx);
    void renderFontGrid(const Colonize::Font& font, int zoomLevel, ViewerContext& ctx);

private:
    int _zoomLevel = 2;
    bool _showOverlay = true;
};

