#pragma once

#include "ViewerContext.h"
#include <colonize/Animation.h>
#include <colonize/SpriteSheet.h>
#include <map>
#include <memory>
#include <chrono>

class AnimationViewer {
public:
    AnimationViewer() = default;

    void view(const std::string& txtFilePath, ViewerContext& ctx);

private:
    std::string getSpriteSheetPath(int seriesNum, const std::string& baseName);
    void loadSpriteSheets(const Colonize::Animation& animation, const std::string& basePath, ViewerContext& ctx);

    std::map<int, std::unique_ptr<Colonize::SpriteSheet>> _spriteSheets;
    std::unique_ptr<Colonize::Palette> _palette;
    int _currentFrame = 0;
    std::chrono::steady_clock::time_point _lastFrameTime;
};

