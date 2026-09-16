#pragma once

#include "ViewerContext.h"
#include <string>

class PaletteViewer {
public:
    PaletteViewer() = default;

    void view(const std::string& palFilePath, ViewerContext& ctx);
};

