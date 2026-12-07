#include "strategies/AnimationViewer.h"
#include <iostream>
#include <fstream>
#include <filesystem>

std::string AnimationViewer::getSpriteSheetPath(int seriesNum, const std::string& baseName) {
    if (baseName == "OPENING" || baseName.find("OPEN") != std::string::npos) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "CC-%02d.SS", seriesNum);
        return std::string(buf);
    }

    std::map<std::string, std::map<int, std::string>> seriesMap = {
        {"CLOSING", {
            {0, "CLOS-HAT.SS"},
            {1, "CLOS-LDY.SS"},
            {2, "CLOS-MAN.SS"},
            {3, "CLOS-MIL.SS"},
            {4, "CLOS-FWK.SS"},
            {5, "CLOS-ROC.SS"},
            {6, "CLOS-BEL.SS"}
        }}
    };

    auto baseIt = seriesMap.find(baseName);
    if (baseIt != seriesMap.end()) {
        auto seriesIt = baseIt->second.find(seriesNum);
        if (seriesIt != baseIt->second.end()) {
            return seriesIt->second;
        }
    }

    return "";
}

void AnimationViewer::loadSpriteSheets(const Colonize::Animation& animation, const std::string& basePath, ViewerContext& ctx) {
    auto requiredSeries = animation.getRequiredSeries();

    std::string animBaseName;
    if (animation.getType() == Colonize::AnimationType::Opening) {
        animBaseName = "OPENING";
    } else if (animation.getType() == Colonize::AnimationType::Closing) {
        animBaseName = "CLOSING";
    }

    for (int series : requiredSeries) {
        std::string filename = getSpriteSheetPath(series, animBaseName);
        if (filename.empty()) {
            std::cout << "Warning: No sprite sheet mapping for series " << series << "\n";
            continue;
        }

        std::string fullPath = basePath + filename;

        try {
            std::ifstream file(fullPath, std::ios::binary);
            if (!file) {
                std::cout << "Warning: Could not open " << fullPath << "\n";
                continue;
            }

            auto madsPack = std::make_unique<Colonize::MadsPack>(file);
            auto spriteSheet = std::make_unique<Colonize::SpriteSheet>(*madsPack);

            if (spriteSheet->hasPalette()) {
                _palette = std::make_unique<Colonize::Palette>(spriteSheet->getPalette());
            }

            _spriteSheets[series] = std::move(spriteSheet);
            std::cout << "Loaded sprite sheet " << filename << " for series " << series << "\n";

        } catch (const std::exception& e) {
            std::cout << "Error loading " << fullPath << ": " << e.what() << "\n";
        }
    }

    if (!_palette) {
        _palette = std::make_unique<Colonize::Palette>(ctx.getDefaultPalette());
    }
}

void AnimationViewer::view(const std::string& txtFilePath, ViewerContext& ctx) {
    bool running = true;
    _currentFrame = 0;
    _lastFrameTime = std::chrono::steady_clock::now();

    Colonize::Animation animation;
    animation.load(txtFilePath);

    std::filesystem::path path(txtFilePath);
    std::string basePath = path.parent_path().string();
    if (!basePath.empty() && basePath.back() != '/') {
        basePath += '/';
    }

    loadSpriteSheets(animation, basePath, ctx);

    SDL_Window* window = ctx.getWindow();
    SDL_Renderer* renderer = ctx.getRenderer();

    if (animation.getType() == Colonize::AnimationType::Woodcut) {
        std::cout << "Woodcut animation with " << animation.getWoodcuts().size() << " entries:\n";
        for (const auto& title : animation.getWoodcuts()) {
            std::cout << "  - " << title << "\n";
        }
        while (running) {
            SDL_Event event;
            while (SDL_PollEvent(&event)) {
                ctx.handleBasicEvent(event, running);
            }
            SDL_Delay(16);
        }
        _spriteSheets.clear();
        return;
    }

    constexpr int DEFAULT_FPS = 15;
    const auto& sequences = animation.getSequences();

    if (sequences.empty()) {
        std::cout << "No animation sequences found\n";
        _spriteSheets.clear();
        return;
    }

    size_t currentSeq = 0;

    while (running && currentSeq < sequences.size()) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ctx.handleBasicEvent(event, running);
            if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_SPACE) {
                currentSeq++;
                _currentFrame = 0;
            }
        }

        if (currentSeq >= sequences.size()) {
            break;
        }
        auto currentTime = std::chrono::steady_clock::now();
        const auto& seq = sequences[currentSeq];
        int frameDelay = seq.delay > 0 ? seq.delay : (1000 / DEFAULT_FPS);
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>
                      (currentTime - _lastFrameTime).count();
        if (elapsed > frameDelay) {
            auto it = _spriteSheets.find(seq.series);
            if (it != _spriteSheets.end()) {
                const SDL_Color black = ctx.getPaletteColor(0);
                SDL_SetRenderDrawColor(renderer, black.r, black.g, black.b, black.a);
                SDL_RenderClear(renderer);
                size_t frameCount = it->second->getSpriteCount();
                if (frameCount == 0) {
                    _lastFrameTime = currentTime;
                    continue;
                }
                size_t spriteIdx = seq.frame;
                if (seq.repeats > 0) {
                    spriteIdx += _currentFrame;
                }
                if (seq.repeats < 0) {
                    spriteIdx = seq.frame;
                }
                if (spriteIdx >= frameCount) {
                    spriteIdx = frameCount - 1;
                }
                const auto& sprite = it->second->getSprite(spriteIdx);
                if (sprite.getWidth() > 0 && sprite.getHeight() > 0) {
                    const Colonize::Palette& palette = _palette ? *_palette : ctx.getDefaultPalette();
                    SDL_Texture* texture = ctx.createTextureFromPixels(sprite.getPixels(),
                                                                      sprite.getWidth(),
                                                                      sprite.getHeight(),
                                                                      palette);
                    int windowWidth, windowHeight;
                    SDL_GetWindowSize(window, &windowWidth, &windowHeight);
                    SDL_Rect dstRect;
                    dstRect.w = sprite.getWidth();
                    dstRect.h = sprite.getHeight();
                    dstRect.x = (windowWidth - dstRect.w) / 2;
                    dstRect.y = (windowHeight - dstRect.h) / 2;
                    SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
                    SDL_DestroyTexture(texture);
                }
                SDL_RenderPresent(renderer);
                if (seq.repeats < 0) {
                    // Infinite repeat: wait for key
                } else if (seq.repeats == 0) {
                    currentSeq++;
                    _currentFrame = 0;
                } else {
                    _currentFrame++;
                    if (_currentFrame >= seq.repeats) {
                        currentSeq++;
                        _currentFrame = 0;
                    }
                }
            } else {
                currentSeq++;
                _currentFrame = 0;
            }
            _lastFrameTime = currentTime;
        }

        SDL_Delay(1);
    }

    _spriteSheets.clear();
}

