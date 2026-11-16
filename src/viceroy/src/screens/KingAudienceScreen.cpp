#include "screens/KingAudienceScreen.h"
#include "AssetManager.h"
#include <cstdio>
#include <cassert>
#include "rendering/RenderUtils.h"

namespace Viceroy {

KingAudienceScreen::KingAudienceScreen(KingAudienceType type, int nationIndex, int taxHikePercent, std::string cargoName, std::function<void(bool accepted)> onDecision)
    : _type(type), _nationIndex(nationIndex), _taxHikePercent(taxHikePercent), _cargoName(std::move(cargoName)), _onDecision(std::move(onDecision)) {
    _hasChoice = (_type == KingAudienceType::TaxDemand);
}

void KingAudienceScreen::initKingAnimation() {
    if (!_assetManager) return;
    
    _compositor.setBackgroundPicture("KINGLSS1.PIK");
    _compositor.clearTracks();
    
    // Choose King sprite sheet based on emotion/context
    std::string kingSheet = "KING.SS";
    if (_type == KingAudienceType::TeaPartyBoycott || _type == KingAudienceType::WarDeclaration) {
        kingSheet = "KINGLOSE.SS"; // Angry / scowling King
    } else if (_type == KingAudienceType::RoyalPraise) {
        kingSheet = "KINGWIN.SS";  // Pleased / benevolent King
    }
    
    auto sheet = _assetManager->loadSpriteSheet(kingSheet);
    if (sheet && sheet->getSpriteCount() > 0) {
        SpriteTrack kingTrack;
        kingTrack.assetPath = kingSheet;
        kingTrack.seriesId = 0;
        kingTrack.posX = 110;
        kingTrack.posY = 35;
        kingTrack.startFrame = 0;
        kingTrack.endFrame = sheet->getSpriteCount() - 1;
        kingTrack.repeatCount = -1; // Looping breathing/talking animation
        kingTrack.frameDuration = 1.0f / 8.0f;
        kingTrack.reset();
        _compositor.addTrack(kingTrack);
    }
}

void KingAudienceScreen::onEnter() {
    _isDismissed = false;
    _selectedOption = 0;
    initKingAnimation();
    
    playMusic(MusicTrack::KingAudience);
}

void KingAudienceScreen::onExit() {
    stopMusic();
}

ScreenResult KingAudienceScreen::handleEvent(const SDL_Event& event) {
    if (event.type == SDL_KEYDOWN) {
        if (_hasChoice) {
            if (event.key.keysym.sym == SDLK_UP || event.key.keysym.sym == SDLK_w) {
                _selectedOption = 0;
            } else if (event.key.keysym.sym == SDLK_DOWN || event.key.keysym.sym == SDLK_s) {
                _selectedOption = 1;
            } else if (event.key.keysym.sym == SDLK_RETURN || event.key.keysym.sym == SDLK_SPACE) {
                _isDismissed = true;
                bool accepted = (_selectedOption == 0);
                
                // AUDIO TRIGGER: Selection sound
                // if (accepted) Audio::SoundManager::playSFX(SFXId::AcceptGold);
                // else Audio::SoundManager::playSFX(SFXId::TeaPartySplash);
                
                if (_onDecision) {
                    _onDecision(accepted);
                }
                return ScreenResult::PopScreen;
            } else if (event.key.keysym.sym == SDLK_ESCAPE) {
                // Default to refuse on escape
                _isDismissed = true;
                if (_onDecision) {
                    _onDecision(false);
                }
                return ScreenResult::PopScreen;
            }
        } else {
            if (event.key.keysym.sym == SDLK_RETURN ||
                event.key.keysym.sym == SDLK_SPACE ||
                event.key.keysym.sym == SDLK_ESCAPE) {
                _isDismissed = true;
                if (_onDecision) {
                    _onDecision(true);
                }
                return ScreenResult::PopScreen;
            }
        }
    } else if (event.type == SDL_MOUSEBUTTONDOWN) {
        _isDismissed = true;
        bool accepted = (_selectedOption == 0);
        if (_onDecision) {
            _onDecision(accepted);
        }
        return ScreenResult::PopScreen;
    }
    
    return ScreenResult::Continue;
}

ScreenResult KingAudienceScreen::update(float deltaTime) {
    if (_isDismissed) {
        return ScreenResult::PopScreen;
    }
    _compositor.update(deltaTime);
    return ScreenResult::Continue;
}

void KingAudienceScreen::render(SDL_Renderer* renderer) {
    assert(renderer != nullptr && "KingAudienceScreen::render called with null renderer");
    setRenderer(renderer);
    if (!_assetManager) return;
    
    int screenW = 0, screenH = 0;
    SDL_GetRendererOutputSize(renderer, &screenW, &screenH);
    
    // 1. Render Throne room background and animated King
    _compositor.render(renderer, *_assetManager, screenW, screenH);
    
    // 2. Render Royal decree dialogue box at bottom of screen
    SDL_Rect viewRect = _compositor.calculateViewport(screenW, screenH);
    float scaleX = static_cast<float>(viewRect.w) / 320.0f;
    float scaleY = static_cast<float>(viewRect.h) / 200.0f;
    
    SDL_Rect dialogBox;
    dialogBox.x = viewRect.x + static_cast<int>(20 * scaleX);
    dialogBox.y = viewRect.y + static_cast<int>(130 * scaleY);
    dialogBox.w = viewRect.w - static_cast<int>(40 * scaleX);
    dialogBox.h = static_cast<int>(60 * scaleY);
    
    // Dark brown panel with gold border
    SDL_Color boxBg = getColor(PaletteIndex::BrownSelection);
    boxBg.a = 235;
    drawFilledRect(dialogBox, boxBg, false);
    drawStrokedRect(dialogBox, getColor(PaletteIndex::GoldEmphasis), 1, false);
    
    // Format dialogue text based on audience reason
    std::string line1, line2, line3;
    if (_type == KingAudienceType::TaxDemand) {
        char buf[128];
        std::snprintf(buf, sizeof(buf), "His Majesty demands a tax increase of %d%% to support the Crown!", _taxHikePercent);
        line1 = buf;
        line2 = (_selectedOption == 0) ? "> 1. Pay the tax humbly." : "  1. Pay the tax humbly.";
        line3 = (_selectedOption == 1) ? "> 2. Refuse! Throw a Boston Tea Party!" : "  2. Refuse! Throw a Boston Tea Party!";
    } else if (_type == KingAudienceType::TeaPartyBoycott) {
        line1 = "Outrageous! We hereby decree a strict boycott on " + _cargoName + "!";
        line2 = "[Press Enter to acknowledge]";
    } else if (_type == KingAudienceType::TroopMobilization) {
        line1 = "To maintain order, Parliament has mobilized additional Royal Regulars.";
        line2 = "[Press Enter to acknowledge]";
    } else {
        line1 = "His Majesty greets his loyal colonial subjects.";
        line2 = "[Press Enter to continue]";
    }
    
    SDL_Color yellow{255, 255, 140, 255};
    SDL_Color white{255, 255, 255, 255};
    
    int centerX = viewRect.x + static_cast<int>(160 * scaleX);
    drawText(renderer, line1, centerX, viewRect.y + static_cast<int>(136 * scaleY), yellow, FontType::Normal, TextAlign::Center);
    drawText(renderer, line2, centerX, viewRect.y + static_cast<int>(154 * scaleY), white, FontType::Normal, TextAlign::Center);
    if (_hasChoice && !line3.empty()) {
        drawText(renderer, line3, centerX, viewRect.y + static_cast<int>(168 * scaleY), white, FontType::Normal, TextAlign::Center);
    }
}

} // namespace Viceroy

