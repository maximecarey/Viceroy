#include "AnimationCompositor.h"
#include "AssetManager.h"
#include "PaletteConstants.h"
#include "rendering/EntityRenderer.h"
#include <algorithm>

namespace Viceroy {

void SpriteTrack::reset() {
    currentFrame = startFrame;
    currentIteration = 0;
    elapsedTime = 0.0f;
    finished = false;
    active = true;
}

void SpriteTrack::update(float deltaTime) {
    if (!active || finished) {
        return;
    }
    
    if (initialDelay > 0.0f) {
        initialDelay -= deltaTime;
        if (initialDelay > 0.0f) {
            return;
        }
        // Excess delta after initial delay
        deltaTime = -initialDelay;
        initialDelay = 0.0f;
    }
    
    elapsedTime += deltaTime;
    while (elapsedTime >= frameDuration && frameDuration > 0.0f) {
        elapsedTime -= frameDuration;
        
        size_t nextFrame = currentFrame + 1;
        if (nextFrame > endFrame) {
            currentIteration++;
            if (repeatCount >= 0 && currentIteration >= repeatCount) {
                currentFrame = endFrame;
                finished = true;
                if (onCompleted) {
                    onCompleted(*this);
                }
                break;
            } else {
                currentFrame = startFrame;
            }
        } else {
            currentFrame = nextFrame;
        }
        
        if (onFrameAdvance) {
            onFrameAdvance(*this);
        }
    }
}

void SpriteTrack::render(SDL_Renderer* renderer, const CachedSpriteSheet& spriteSheet, const SDL_Rect& viewportRect, float scaleX, float scaleY) const {
    if (!visible) {
        return;
    }
    
    if (currentFrame >= spriteSheet.getSpriteCount()) {
        return;
    }
    
    SDL_Texture* tex = spriteSheet.getSprite(currentFrame);
    if (!tex) {
        return;
    }
    
    int spriteW = 0;
    int spriteH = 0;
    int drawX = posX;
    int drawY = posY;

    if (spriteSheet.getSpriteData()) {
        const auto& s = spriteSheet.getSpriteData()->getSprite(currentFrame);
        spriteW = s.getWidth();
        spriteH = s.getHeight();
        if (useAnchors) {
            // Exact OPENING.EXE formula (0x10f6-0x1116):
            // screenX = BaseX - cameraX + anchorX - width / 2
            // screenY = anchorY - height + 1
            drawX = (baseX - cameraX) + (s.getAnchorX() - spriteW / 2);
            drawY = s.getAnchorY() - spriteH + 1;
        }
    } else {
        SDL_QueryTexture(tex, nullptr, nullptr, &spriteW, &spriteH);
    }
    
    if (spriteW <= 0 || spriteH <= 0) {
        return;
    }
    
    SDL_Rect dstRect;
    dstRect.x = viewportRect.x + static_cast<int>(drawX * scaleX);
    dstRect.y = viewportRect.y + static_cast<int>(drawY * scaleY);
    dstRect.w = static_cast<int>(spriteW * scaleX);
    dstRect.h = static_cast<int>(spriteH * scaleY);
    
    SDL_RenderCopy(renderer, tex, nullptr, &dstRect);
}

void AnimationCompositor::setBackgroundPicture(std::string pikAssetPath) {
    _backgroundPikPath = std::move(pikAssetPath);
}

void AnimationCompositor::clearBackground() {
    _backgroundPikPath.clear();
}

size_t AnimationCompositor::addTrack(const SpriteTrack& track) {
    _tracks.push_back(track);
    return _tracks.size() - 1;
}

SpriteTrack* AnimationCompositor::getTrack(size_t index) {
    return index < _tracks.size() ? &_tracks[index] : nullptr;
}

const SpriteTrack* AnimationCompositor::getTrack(size_t index) const {
    return index < _tracks.size() ? &_tracks[index] : nullptr;
}

void AnimationCompositor::clearTracks() {
    _tracks.clear();
}

void AnimationCompositor::update(float deltaTime) {
    for (auto& track : _tracks) {
        track.update(deltaTime);
    }
    _tracks.erase(
        std::remove_if(_tracks.begin(), _tracks.end(),
                       [](const SpriteTrack& t) {
                           return t.finished && t.repeatCount >= 0 && !t.onCompleted;
                       }),
        _tracks.end());
}

SDL_Rect AnimationCompositor::calculateViewport(int screenWidth, int screenHeight) const {
    float scaleX = static_cast<float>(screenWidth) / static_cast<float>(kNativeWidth);
    float scaleY = static_cast<float>(screenHeight) / static_cast<float>(kNativeHeight);
    float scale = std::min(scaleX, scaleY);
    
    int viewW = static_cast<int>(kNativeWidth * scale);
    int viewH = static_cast<int>(kNativeHeight * scale);
    
    SDL_Rect rect;
    rect.x = (screenWidth - viewW) / 2;
    rect.y = (screenHeight - viewH) / 2;
    rect.w = viewW;
    rect.h = viewH;
    return rect;
}

void AnimationCompositor::render(SDL_Renderer* renderer, AssetManager& assetManager, int screenWidth, int screenHeight) {
    SDL_Rect viewportRect = calculateViewport(screenWidth, screenHeight);
    float scaleX = static_cast<float>(viewportRect.w) / static_cast<float>(kNativeWidth);
    float scaleY = static_cast<float>(viewportRect.h) / static_cast<float>(kNativeHeight);
    
    // 1. Fill only the active viewport with palette black (preserves underlying screen if windowed)
    const SDL_Rect fullRect{0, 0, screenWidth, screenHeight};
    const SDL_Color black = EntityRenderer::getPaletteColor(
        assetManager.getDefaultPalette().get(), PaletteIndex::Black);
    SDL_SetRenderDrawColor(renderer, black.r, black.g, black.b, 255);
    SDL_RenderFillRect(renderer, &fullRect);
    
    // 2. Render background picture (.PIK) if assigned
    if (!_backgroundPikPath.empty()) {
        auto pik = assetManager.loadPicture(_backgroundPikPath);
        if (pik && pik->texture) {
            SDL_RenderCopy(renderer, pik->texture, nullptr, &viewportRect);
        }
    }
    
    // 3. Render all active sprite tracks
    for (const auto& track : _tracks) {
        if (!track.visible || track.assetPath.empty()) {
            continue;
        }
        auto sheet = assetManager.loadSpriteSheet(track.assetPath);
        if (sheet) {
            track.render(renderer, *sheet, viewportRect, scaleX, scaleY);
        }
    }
}

bool AnimationCompositor::areAllTracksFinished() const {
    for (const auto& track : _tracks) {
        if (track.active && !track.finished && track.repeatCount >= 0) {
            return false;
        }
    }
    return true;
}

} // namespace Viceroy
