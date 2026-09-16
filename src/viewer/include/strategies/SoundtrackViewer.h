#pragma once

#include "ViewerContext.h"
#include <string>

class SoundtrackViewer {
public:
    SoundtrackViewer() = default;

    void view(const std::string& colFilePath, ViewerContext& ctx);
};

