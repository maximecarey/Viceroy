#include "screens/WoodcutScreen.h"
#include "AssetManager.h"
#include <cstdio>
#include <algorithm>
#include <cassert>

namespace Viceroy {

std::string WoodcutScreen::getWoodcutSpritePath(WoodcutEvent eventType) {
    int id = static_cast<int>(eventType);
    if (id < 1) id = 1;
    if (id > 13) id = 13;
    char buf[64];
    std::snprintf(buf, sizeof(buf), "WDCUT%02d.SS", id);
    return std::string(buf);
}

WoodcutScreen::WoodcutScreen(WoodcutEvent eventType, std::string customTitle, std::string customMessage, std::function<void()> onDismiss)
    : _eventType(eventType), _title(std::move(customTitle)), _message(std::move(customMessage)), _onDismiss(std::move(onDismiss)) {
    
    if (_title.empty()) {
        switch (_eventType) {
            case WoodcutEvent::NewWorld: _title = "A New World"; break;
            case WoodcutEvent::DiscoveryOfNewWorld: _title = "Discovery of the New World"; break;
            case WoodcutEvent::BuildingAColony: _title = "Building a Colony"; break;
            case WoodcutEvent::MeetingTheNatives: _title = "Meeting the Natives"; break;
            case WoodcutEvent::TheAztecEmpire: _title = "The Aztec Empire"; break;
            case WoodcutEvent::TheIncaNation: _title = "The Inca Nation"; break;
            case WoodcutEvent::PacificOcean: _title = "Discovery of the Pacific Ocean"; break;
            case WoodcutEvent::EnteringIndianVillage: _title = "Entering Indian Village"; break;
            case WoodcutEvent::FountainOfYouth: _title = "The Fountain of Youth"; break;
            case WoodcutEvent::CargoFromNewWorld: _title = "Cargo from the New World"; break;
            case WoodcutEvent::MeetingFellowEuropeans: _title = "Meeting Fellow Europeans"; break;
            case WoodcutEvent::ColonyBurning: _title = "Colony Burning"; break;
            case WoodcutEvent::IndianRaid: _title = "Indian Raid"; break;
        }
    }
}

void WoodcutScreen::onEnter() {
    _dismissed = false;
    
    // AUDIO TRIGGER: Play woodcut event fanfare / stinger based on milestone type
    // Example: Audio::SoundManager::playStinger(StingerId::MilestoneFanfare);
    // If FountainOfYouth: Audio::SoundManager::playStinger(StingerId::FountainOfYouth);
    // If Indian contact: Audio::SoundManager::playMusicTrack(MusicTrack::Natives);
}

ScreenResult WoodcutScreen::handleEvent(const SDL_Event& event) {
    if (event.type == SDL_KEYDOWN) {
        if (event.key.keysym.sym == SDLK_ESCAPE ||
            event.key.keysym.sym == SDLK_RETURN ||
            event.key.keysym.sym == SDLK_SPACE) {
            _dismissed = true;
            if (_onDismiss) {
                _onDismiss();
            }
            return ScreenResult::PopScreen;
        }
    } else if (event.type == SDL_MOUSEBUTTONDOWN) {
        _dismissed = true;
        if (_onDismiss) {
            _onDismiss();
        }
        return ScreenResult::PopScreen;
    }
    
    return ScreenResult::Continue;
}

ScreenResult WoodcutScreen::update(float deltaTime) {
    (void)deltaTime;
    if (_dismissed) {
        return ScreenResult::PopScreen;
    }
    return ScreenResult::Continue;
}

void WoodcutScreen::render(SDL_Renderer* renderer) {
    assert(renderer != nullptr && "WoodcutScreen::render called with null renderer");
    setRenderer(renderer);
    int screenW = 0, screenH = 0;
    SDL_GetRendererOutputSize(renderer, &screenW, &screenH);
    
    // 1. Semi-transparent backdrop
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 220);
    SDL_Rect fullRect{0, 0, screenW, screenH};
    SDL_RenderFillRect(renderer, &fullRect);
    
    // 2. Compute 320x200 letterbox scaling
    float scaleX = static_cast<float>(screenW) / 320.0f;
    float scaleY = static_cast<float>(screenH) / 200.0f;
    float scale = std::min(scaleX, scaleY);
    
    int viewW = static_cast<int>(320.0f * scale);
    int viewH = static_cast<int>(200.0f * scale);
    int originX = (screenW - viewW) / 2;
    int originY = (screenH - viewH) / 2;
    
    // 3. Render decorative woodcut frame
    std::string ssPath = getWoodcutSpritePath(_eventType);
    auto sheet = _assetManager ? _assetManager->loadSpriteSheet(ssPath) : nullptr;
    
    int woodcutW = 192;
    int woodcutH = 115;
    int woodcutX = (320 - woodcutW) / 2;
    int woodcutY = 22;
    
    SDL_Rect frameBox;
    frameBox.x = originX + static_cast<int>((woodcutX - 4) * scale);
    frameBox.y = originY + static_cast<int>((woodcutY - 4) * scale);
    frameBox.w = static_cast<int>((woodcutW + 8) * scale);
    frameBox.h = static_cast<int>((woodcutH + 8) * scale);
    
    SDL_SetRenderDrawColor(renderer, 116, 76, 36, 255); // Rich wood brown
    SDL_RenderFillRect(renderer, &frameBox);
    
    SDL_SetRenderDrawColor(renderer, 220, 180, 120, 255); // Gold inner trim
    SDL_RenderDrawRect(renderer, &frameBox);
    
    // 4. Render the single still woodcut illustration (Sprite 0)
    if (sheet && sheet->getSpriteCount() > 0) {
        SDL_Texture* tex = sheet->getSprite(0);
        if (tex) {
            SDL_Rect dstRect;
            dstRect.x = originX + static_cast<int>(woodcutX * scale);
            dstRect.y = originY + static_cast<int>(woodcutY * scale);
            dstRect.w = static_cast<int>(woodcutW * scale);
            dstRect.h = static_cast<int>(woodcutH * scale);
            SDL_RenderCopy(renderer, tex, nullptr, &dstRect);
        }
    }
    
    // 5. Render event title and message
    SDL_Color white{255, 255, 255, 255};
    SDL_Color yellow{255, 255, 140, 255};
    
    if (!_title.empty()) {
        drawText(renderer, _title, originX + static_cast<int>(160 * scale), originY + static_cast<int>(148 * scale), white, FontType::Normal, TextAlign::Center);
    }
    if (!_message.empty()) {
        drawText(renderer, _message, originX + static_cast<int>(160 * scale), originY + static_cast<int>(165 * scale), yellow, FontType::Normal, TextAlign::Center);
    }
}

} // namespace Viceroy

