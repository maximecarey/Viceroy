#include "screens/ClosingCelebrationScreen.h"
#include "AssetManager.h"

namespace Viceroy {

ClosingCelebrationScreen::ClosingCelebrationScreen(std::function<void()> onFinished)
    : _onFinished(std::move(onFinished)) {
}

void ClosingCelebrationScreen::initConcurrentLayers() {
    if (!_assetManager) return;
    
    _compositor.setBackgroundPicture("CLOS-BKG.PIK");
    _compositor.clearTracks();
    
    // Layer 0: Liberty Bell swinging continuously (CLOS-BEL.SS)
    auto bellSheet = _assetManager->loadSpriteSheet("CLOS-BEL.SS");
    if (bellSheet && bellSheet->getSpriteCount() > 0) {
        SpriteTrack bellTrack;
        bellTrack.assetPath = "CLOS-BEL.SS";
        bellTrack.seriesId = 6;
        bellTrack.posX = 148;
        bellTrack.posY = 36;
        bellTrack.startFrame = 0;
        bellTrack.endFrame = bellSheet->getSpriteCount() - 1;
        bellTrack.repeatCount = -1; // Continuous loop
        bellTrack.frameDuration = 1.0f / 12.0f;
        bellTrack.reset();
        
        // AUDIO TRIGGER: Periodic Liberty Bell chime SFX on peak swing
        bellTrack.onFrameAdvance = [](SpriteTrack& track) {
            if (track.currentFrame == 0 || track.currentFrame == track.endFrame / 2) {
                // Audio::SoundManager::playSFX(SFXId::LibertyBellChime);
            }
        };
        
        _compositor.addTrack(bellTrack);
    }
    
    // Layer 1: Cheering Lady (CLOS-LDY.SS)
    auto ldySheet = _assetManager->loadSpriteSheet("CLOS-LDY.SS");
    if (ldySheet && ldySheet->getSpriteCount() > 0) {
        SpriteTrack ldyTrack;
        ldyTrack.assetPath = "CLOS-LDY.SS";
        ldyTrack.seriesId = 1;
        ldyTrack.posX = 40;
        ldyTrack.posY = 120;
        ldyTrack.startFrame = 0;
        ldyTrack.endFrame = ldySheet->getSpriteCount() - 1;
        ldyTrack.repeatCount = -1;
        ldyTrack.frameDuration = 1.0f / 10.0f;
        ldyTrack.reset();
        _compositor.addTrack(ldyTrack);
    }
    
    // Layer 2: Cheering Man (CLOS-MAN.SS)
    auto manSheet = _assetManager->loadSpriteSheet("CLOS-MAN.SS");
    if (manSheet && manSheet->getSpriteCount() > 0) {
        SpriteTrack manTrack;
        manTrack.assetPath = "CLOS-MAN.SS";
        manTrack.seriesId = 2;
        manTrack.posX = 110;
        manTrack.posY = 115;
        manTrack.startFrame = 0;
        manTrack.endFrame = manSheet->getSpriteCount() - 1;
        manTrack.repeatCount = -1;
        manTrack.frameDuration = 1.0f / 10.0f;
        manTrack.reset();
        _compositor.addTrack(manTrack);
    }
    
    // Layer 3: Military Officer (CLOS-MIL.SS)
    auto milSheet = _assetManager->loadSpriteSheet("CLOS-MIL.SS");
    if (milSheet && milSheet->getSpriteCount() > 0) {
        SpriteTrack milTrack;
        milTrack.assetPath = "CLOS-MIL.SS";
        milTrack.seriesId = 3;
        milTrack.posX = 210;
        milTrack.posY = 110;
        milTrack.startFrame = 0;
        milTrack.endFrame = milSheet->getSpriteCount() - 1;
        milTrack.repeatCount = -1;
        milTrack.frameDuration = 1.0f / 10.0f;
        milTrack.reset();
        _compositor.addTrack(milTrack);
    }
    
    // Layer 4: Waving Hat (CLOS-HAT.SS)
    auto hatSheet = _assetManager->loadSpriteSheet("CLOS-HAT.SS");
    if (hatSheet && hatSheet->getSpriteCount() > 0) {
        SpriteTrack hatTrack;
        hatTrack.assetPath = "CLOS-HAT.SS";
        hatTrack.seriesId = 0;
        hatTrack.posX = 260;
        hatTrack.posY = 125;
        hatTrack.startFrame = 0;
        hatTrack.endFrame = hatSheet->getSpriteCount() - 1;
        hatTrack.repeatCount = -1;
        hatTrack.frameDuration = 1.0f / 12.0f;
        hatTrack.reset();
        _compositor.addTrack(hatTrack);
    }
}

void ClosingCelebrationScreen::triggerRandomFirework() {
    if (!_assetManager) return;
    
    auto fwkSheet = _assetManager->loadSpriteSheet("CLOS-FWK.SS");
    if (fwkSheet && fwkSheet->getSpriteCount() > 0) {
        std::uniform_int_distribution<int> distX(20, 270);
        std::uniform_int_distribution<int> distY(10, 80);
        
        SpriteTrack fwkTrack;
        fwkTrack.assetPath = "CLOS-FWK.SS";
        fwkTrack.seriesId = 4;
        fwkTrack.posX = distX(_rng);
        fwkTrack.posY = distY(_rng);
        fwkTrack.startFrame = 0;
        fwkTrack.endFrame = fwkSheet->getSpriteCount() - 1;
        fwkTrack.repeatCount = 1; // Single burst
        fwkTrack.frameDuration = 1.0f / 14.0f;
        fwkTrack.reset();
        
        playSound((_rng() % 2 == 0) ? Colonize::SoundId::SmallCannonClose
                                    : Colonize::SoundId::HeavyCannonDistant,
                  0.6f);
        
        _compositor.addTrack(fwkTrack);
    }
}

void ClosingCelebrationScreen::onEnter() {
    _isFinished = false;
    _fireworkTimer = 0.0f;
    _nextFireworkDelay = 0.5f;
    initConcurrentLayers();
    
    playEventMusic(MusicTrack::VictoryCelebration);
}

void ClosingCelebrationScreen::onExit() {
    stopMusic();
}

ScreenResult ClosingCelebrationScreen::handleEvent(const SDL_Event& event) {
    if (_isFinished) {
        return ScreenResult::Continue;
    }
    if (event.type == SDL_KEYDOWN) {
        if (event.key.keysym.sym == SDLK_ESCAPE ||
            event.key.keysym.sym == SDLK_SPACE ||
            event.key.keysym.sym == SDLK_RETURN) {
            
            // AUDIO TRIGGER: Stop victory music / stingers on dismiss
            // Audio::SoundManager::stopMusic();
            
            _isFinished = true;
            if (_onFinished) {
                _onFinished();
            }
            return ScreenResult::PopScreen;
        }
    } else if (event.type == SDL_MOUSEBUTTONDOWN) {
        // AUDIO TRIGGER: Stop victory music on click
        // Audio::SoundManager::stopMusic();
        
        _isFinished = true;
        if (_onFinished) {
            _onFinished();
        }
        return ScreenResult::PopScreen;
    }
    
    return ScreenResult::Continue;
}

ScreenResult ClosingCelebrationScreen::update(float deltaTime) {
    if (_isFinished) {
        return ScreenResult::PopScreen;
    }
    
    _fireworkTimer += deltaTime;
    if (_fireworkTimer >= _nextFireworkDelay) {
        _fireworkTimer = 0.0f;
        std::uniform_real_distribution<float> distDelay(0.4f, 1.2f);
        _nextFireworkDelay = distDelay(_rng);
        triggerRandomFirework();
    }
    
    _compositor.update(deltaTime);
    return ScreenResult::Continue;
}

void ClosingCelebrationScreen::render(SDL_Renderer* renderer) {
    setRenderer(renderer);
    if (!_assetManager) return;
    
    int screenW = 0, screenH = 0;
    SDL_GetRendererOutputSize(renderer, &screenW, &screenH);
    _compositor.render(renderer, *_assetManager, screenW, screenH);
}

} // namespace Viceroy

