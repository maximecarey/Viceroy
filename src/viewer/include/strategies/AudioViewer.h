#pragma once

#include "ViewerContext.h"
#include <string>

class AudioViewer {
public:
    AudioViewer() = default;

    void view(const std::string& binFilePath, ViewerContext& ctx);
};

