#include "screens/OpeningCinematicScreen.h"
#include "AssetManager.h"
#include <cstdio>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cassert>

namespace Viceroy {

std::string OpeningCinematicScreen::getAnimationFilename(int seriesNum) {
    switch (seriesNum) {
        case 0: return "OPENWND1.SS"; // Wind 1
        case 1: return "OPENSUN.SS";  // Sun
        case 2: return "OPENMON1.SS"; // Monster 1
        case 3: return "OPENWND2.SS"; // Wind 2
        case 4: return "OPENMON2.SS"; // Monster 2
        case 5: return "OPENMON3.SS"; // Monster 3
        case 6: return "OPENFISH.SS"; // Fish
        case 7: return "OPENGUY.SS";  // Columbus landing
        case 8: return "OPENLOGO.SS"; // Colonization title logo
        case 9: return "OPENBONK.SS"; // Ship bonking into land
        default: return "";
    }
}

std::string OpeningCinematicScreen::getCreditCardFilename(int seriesNum) {
    switch (seriesNum) {
        case 0: return "OPENCRD1.SS";
        case 1: return "OPENCRD2.SS";
        case 2: return "OPENCRD3.SS";
        default: return "";
    }
}

OpeningCinematicScreen::OpeningCinematicScreen(std::function<void()> onFinished)
    : _onFinished(std::move(onFinished)) {
    initTimelineEvents();
}

void OpeningCinematicScreen::initTimelineEvents() {
    // 1. Credits schedule from OPENING.TXT @CREDITS
    _credits = {
        {25, 50, 0, 1},   // Microprose presentation
        {120, 135, 0, 2}, // Game design by
        {140, 155, 1, 1}, // Sid Meier
        {160, 175, 1, 2}, // Brian Reynolds
        {185, 200, 0, 3}, // Programming by
        {205, 220, 1, 3},
        {250, 265, 0, 4}, // Computer Graphics by
        {270, 285, 1, 5},
        {290, 305, 1, 6},
        {310, 325, 1, 7},
        {350, 365, 0, 5}, // Original Music by
        {370, 385, 1, 4},
        {450, 465, 0, 6}, // Sound by
        {470, 485, 2, 1},
        {490, 505, 2, 2},
        {550, 565, 0, 7}, // Quality Assurance by
        {570, 585, 2, 3},
        {590, 605, 2, 4},
        {610, 625, 2, 5}
    };
    
    // 2. Timeline keyframe events from OPENING.TXT @OPENING
    _events = {
        {0, 78, 1, 640, false},   // Wind 1
        {0, 97, 1, 640, false},
        {1, 40, 0, 640, false},   // Sun
        {2, 200, 2, 320, false},  // Monster 1
        {3, 248, 1, 320, false},  // Wind 2
        {4, 255, 1, 320, false},  // Monster 2
        {5, 485, 1, 320, false},  // Monster 3
        {6, 502, 3, 320, false},  // Fish
        {9, 701, 0, 0, false},    // Bonk into land
        {7, 720, 0, 0, false},    // Columbus landing
        {8, 767, 0, 0, false}     // Title logo reveal
    };
}

void OpeningCinematicScreen::loadShipPath() {
    if (!_shipPath.empty()) return;
    
    std::string pathFile = _assetsPath.empty() ? "assets/PATH.DAT" : _assetsPath + "PATH.DAT";
    std::ifstream file(pathFile);
    if (!file) {
        file.open("assets/PATH.DAT");
    }
    
    if (file) {
        std::string line;
        while (std::getline(file, line)) {
            if (line.empty() || line[0] == ';' || line[0] == '#') continue;
            int x = 0, y = 0;
            if (sscanf(line.c_str(), "%d , %d", &x, &y) == 2 ||
                sscanf(line.c_str(), "%d, %d", &x, &y) == 2) {
                _shipPath.push_back({x, y});
            }
        }
    }
}

void OpeningCinematicScreen::onEnter() {
    _currentTimelineFrame = 0;
    _timeAccumulator = 0.0f;
    _elapsedTotalTime = 0.0f;
    _isFinished = false;
    
    loadShipPath();
    
    _compositor.clearBackground();
    _compositor.clearTracks();
    
    // Add base sailing ship (OPENSHIP.SS) cruising across ocean
    if (_assetManager) {
        auto shipSheet = _assetManager->loadSpriteSheet("OPENSHIP.SS");
        if (shipSheet && shipSheet->getSpriteCount() > 0) {
            SpriteTrack shipTrack;
            shipTrack.assetPath = "OPENSHIP.SS";
            shipTrack.seriesId = 100;
            shipTrack.posX = 140;
            shipTrack.posY = 86;
            shipTrack.startFrame = 0;
            shipTrack.endFrame = shipSheet->getSpriteCount() - 1;
            shipTrack.repeatCount = -1; // Looping sailing caravel
            shipTrack.frameDuration = 1.0f / 8.0f;
            shipTrack.reset();
            _compositor.addTrack(shipTrack);
        }
    }
    
    // AUDIO TRIGGER: Start opening theme music track
    playMusic(MusicTrack::OpeningVoyage);
}

void OpeningCinematicScreen::onExit() {
    stopMusic();
    if (_soundManager) {
        _soundManager->stopAllSounds();
    }
}

ScreenResult OpeningCinematicScreen::handleEvent(const SDL_Event& event) {
    if (_isFinished) {
        return ScreenResult::Continue;
    }

    if (event.type == SDL_KEYDOWN || event.type == SDL_MOUSEBUTTONDOWN) {
        // Ignore input during initial 0.5s grace period so terminal launch keystrokes don't immediately skip
        if (_elapsedTotalTime < 0.5f) {
            return ScreenResult::Continue;
        }
        
        stopMusic();
        
        _isFinished = true;
        if (_onFinished) {
            auto cb = std::move(_onFinished);
            cb();
        }
        return ScreenResult::PopScreen;
    }
    
    return ScreenResult::Continue;
}

void OpeningCinematicScreen::updateTimeline(int frame) {
    if (!_assetManager) return;
    
    // Determine world coordinates and camera offset from PATH.DAT
    int worldX = 640;
    int worldY = 89;
    if (frame < static_cast<int>(_shipPath.size())) {
        worldX = _shipPath[frame].x;
        worldY = _shipPath[frame].y;
    } else if (!_shipPath.empty()) {
        worldX = _shipPath.back().x;
        worldY = _shipPath.back().y;
    }
    // In OPENING.EXE (0x116a), cameraX starts at 640 and linearly pans west to 0
    int cameraX = std::max(0, 640 - frame);
    
    // 1. Update open-sea sailing ship position from PATH.DAT (formula from _ship_at at 0x0f80)
    auto ship = _compositor.getTrack(0);
    if (ship && ship->seriesId == 100) {
        if (frame < 701) {
            ship->visible = true;
            ship->posX = worldX - 11 - cameraX;
            ship->posY = worldY - 13;
        } else {
            // At frame 701, OPENBONK.SS takes over
            ship->visible = false;
        }
    }
    
    // 2. Update camera offset for all active tracks
    for (size_t i = 0; i < _compositor.getTrackCount(); ++i) {
        auto* t = _compositor.getTrack(i);
        if (t) {
            t->cameraX = cameraX;
        }
    }
    
    // 3. Check for newly triggered keyframe animation events
    for (auto& ev : _events) {
        if (!ev.fired && frame >= ev.triggerFrame) {
            ev.fired = true;
            
            std::string ssFile = getAnimationFilename(ev.series);
            if (ssFile.empty()) continue;
            
            auto sheet = _assetManager->loadSpriteSheet(ssFile);
            if (sheet && sheet->getSpriteCount() > 0) {
                SpriteTrack track;
                track.assetPath = ssFile;
                track.seriesId = ev.series;
                track.baseX = ev.baseX;
                track.cameraX = cameraX;
                
                // All cutscene sprites evaluate per-frame native anchors via OPENING.EXE formula.
                // Title Logo renders higher up near the top border (anchorY=83, h=50 -> 83-50+1=34)
                if (ev.series == 8) { // Title Logo
                    track.useAnchors = false;
                    track.posX = (320 - 276) / 2; // 22
                    track.posY = 34;              // Higher up (Y=34), leaving bottom beach scene visible
                } else {
                    track.useAnchors = true;
                }
                
                track.onCompleted = [](SpriteTrack& t) {
                    // Transient sprites disappear on completion; landing and logo remain visible
                    if (t.seriesId != 7 && t.seriesId != 8 && t.seriesId != 9) {
                        t.visible = false;
                    }
                };
                
                track.startFrame = 0;
                track.endFrame = sheet->getSpriteCount() - 1;
                track.repeatCount = ev.repeats;
                track.frameDuration = 1.0f / _frameRate;
                track.reset();
                
                // AUDIO TRIGGER: Play specific sound effect for keyframe event
                if (ev.series == 9) { // Ship Bonk
                    playSound(Colonize::SoundId::ShipDamaged);
                } else if (ev.series == 7) { // Columbus landing
                    playSound(Colonize::SoundId::ColonyFounded);
                }
                
                _compositor.addTrack(track);
            }
        }
    }
}

ScreenResult OpeningCinematicScreen::update(float deltaTime) {
    if (_isFinished) {
        return ScreenResult::PopScreen;
    }
    
    _elapsedTotalTime += deltaTime;
    _timeAccumulator += deltaTime;
    float framePeriod = 1.0f / _frameRate;
    
    while (_timeAccumulator >= framePeriod) {
        _timeAccumulator -= framePeriod;
        _currentTimelineFrame++;
        
        updateTimeline(_currentTimelineFrame);
        
        if (_currentTimelineFrame >= kMaxTimelineFrames) {
            _isFinished = true;
            if (_onFinished) {
                auto cb = std::move(_onFinished);
                cb();
            }
            return ScreenResult::PopScreen;
        }
    }
    
    _compositor.update(deltaTime);
    return ScreenResult::Continue;
}

void OpeningCinematicScreen::render(SDL_Renderer* renderer) {
    assert(renderer != nullptr && "OpeningCinematicScreen::render called with null renderer");
    setRenderer(renderer);
    if (!_assetManager) return;
    
    int screenW = 0, screenH = 0;
    getScreenSize(renderer, screenW, screenH);
    
    // 1. Calculate aspect-correct 320x200 viewport within window
    SDL_Rect viewRect = _compositor.calculateViewport(screenW, screenH);
    float scaleX = static_cast<float>(viewRect.w) / 320.0f;
    float scaleY = static_cast<float>(viewRect.h) / 200.0f;
    
    // Clear letterbox borders to black inside active viewport
    const SDL_Color black = getColor(PaletteIndex::Black);
    SDL_SetRenderDrawColor(renderer, black.r, black.g, black.b, black.a);
    SDL_Rect clearRect{0, 0, screenW, screenH};
    SDL_RenderFillRect(renderer, &clearRect);
    
    // 2. Render scrolling panoramic ocean/sky landscape (OPENING.PIK, 960x132)
    int cameraX = std::max(0, 640 - _currentTimelineFrame);
    
    auto openingPik = _assetManager->loadPicture("OPENING.PIK");
    if (openingPik && openingPik->texture) {
        SDL_Rect srcRect{ cameraX, 0, 320, 132 };
        SDL_Rect dstRect{
            viewRect.x,
            viewRect.y + static_cast<int>(24 * scaleY),
            viewRect.w,
            static_cast<int>(132 * scaleY)
        };
        SDL_RenderCopy(renderer, openingPik->texture, &srcRect, &dstRect);
    }
    
    // 3. Render animated sprite tracks (ship, monsters, wind, sun, fish, columbus, logo)
    for (auto& track : _compositor.getTracks()) {
        if (!track.visible || track.assetPath.empty()) continue;
        track.cameraX = cameraX;
        
        auto sheet = _assetManager->loadSpriteSheet(track.assetPath);
        if (sheet) {
            track.render(renderer, *sheet, viewRect, scaleX, scaleY);
        }
    }
    
    // 4. Render decorative wooden border frame (OPENBORD.PIK, 320x200) on top
    auto bordPik = _assetManager->loadPicture("OPENBORD.PIK");
    if (bordPik && bordPik->texture) {
        SDL_RenderCopy(renderer, bordPik->texture, nullptr, &viewRect);
    }
    
    // 5. Render active Credit Card overlay in the bottom border area
    for (const auto& credit : _credits) {
        if (_currentTimelineFrame >= credit.startFrame && _currentTimelineFrame <= credit.endFrame) {
            std::string creditSheet = getCreditCardFilename(credit.series);
            if (creditSheet.empty()) continue;
            
            auto sheet = _assetManager->loadSpriteSheet(creditSheet);
            if (sheet && static_cast<size_t>(credit.sprite) < sheet->getSpriteCount()) {
                SDL_Texture* tex = sheet->getSprite(credit.sprite);
                if (tex) {
                    int sw = 0, sh = 0;
                    SDL_QueryTexture(tex, nullptr, nullptr, &sw, &sh);
                    SDL_Rect dst;
                    dst.w = static_cast<int>(sw * scaleX);
                    dst.h = static_cast<int>(sh * scaleY);
                    dst.x = viewRect.x + (viewRect.w - dst.w) / 2;
                    dst.y = viewRect.y + static_cast<int>(164 * scaleY);
                    SDL_RenderCopy(renderer, tex, nullptr, &dst);
                }
            }
        }
    }
}

} // namespace Viceroy
