#pragma once

#include "ViewerContext.h"
#include <colonize/MadsPack.h>
#include <colonize/Picture.h>

class PictureViewer {
public:
    PictureViewer() = default;

    void view(const Colonize::MadsPack& pack, ViewerContext& ctx);
    void renderPicture(const Colonize::Picture& picture, int zoomLevel, ViewerContext& ctx);

private:
    int _zoomLevel = 1;
    bool _showOverlay = true;
};

