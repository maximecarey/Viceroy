#include "screens/WoodcutScreen.h"
#include "AssetManager.h"
#include "PaletteConstants.h"
#include "colonize/TextParser.h"
#include "colonize/MusicId.h"
#include "rendering/EntityRenderer.h"
#include "rendering/RenderUtils.h"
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

WoodcutScreen::PlaqueFontColors WoodcutScreen::resolvePlaqueFontColors(
    const Colonize::Palette* plaquePalette,
    const Colonize::Palette* fallbackPalette) {
    PlaqueFontColors result;
    if (plaquePalette != nullptr) {
        result.textColor = EntityRenderer::getPaletteColor(plaquePalette, kPlaqueFontColor1Index);
        result.highlightColor = EntityRenderer::getPaletteColor(plaquePalette, kPlaqueFontColor2Index);
        result.shadowColor = EntityRenderer::getPaletteColor(plaquePalette, kPlaqueFontColor3Index);
    } else {
        result.textColor = EntityRenderer::getPaletteColor(fallbackPalette, PaletteIndex::BrownHighlight);
        result.highlightColor = EntityRenderer::getPaletteColor(fallbackPalette, PaletteIndex::BrownBorder);
        result.shadowColor = EntityRenderer::getPaletteColor(fallbackPalette, PaletteIndex::BrownSelection);
    }
    return result;
}

WoodcutScreen::WoodcutScreen(WoodcutEvent eventType, std::string customTitle, std::string customMessage, std::function<void()> onDismiss)
    : _eventType(eventType), _title(std::move(customTitle)), _message(std::move(customMessage)), _onDismiss(std::move(onDismiss)) {
}

void WoodcutScreen::onEnter() {
    _dismissed = false;

    // Load dynamic title from WOODCUT.TXT (merged with overlays) if not provided
    if (_title.empty()) {
        try {
            const Colonize::TextEntry* entry = nullptr;
            Colonize::TextFile fallbackFile;
            if (getGameData()) {
                entry = getGameData()->getWoodcutText().getEntry("WOODCUT");
            }
            if (!entry) {
                Colonize::TextParser parser;
                fallbackFile = parser.parseFileWithCompanionExt(getAssetsPath() + "/WOODCUT.TXT");
                entry = fallbackFile.getEntry("WOODCUT");
            }
            const int id = static_cast<int>(_eventType);
            // In WOODCUT.TXT, lines[0] is "A NEW WORLD", lines[1..13] map 1:1 to WDCUT01.SS..WDCUT13.SS
            if (entry && id >= 1 && id < static_cast<int>(entry->lines.size())) {
                _title = entry->lines[id].getPlainText();
            }
        } catch (...) {
            // Fallback handled below
        }
    }

    if (_title.empty()) {
        switch (_eventType) {
            case WoodcutEvent::DiscoveryOfNewWorld: _title = "DISCOVERY OF THE NEW WORLD"; break;
            case WoodcutEvent::BuildingAColony: _title = "BUILDING A COLONY"; break;
            case WoodcutEvent::MeetingTheNatives: _title = "MEETING THE NATIVES"; break;
            case WoodcutEvent::TheAztecEmpire: _title = "THE AZTEC EMPIRE"; break;
            case WoodcutEvent::TheIncaNation: _title = "THE INCA NATION"; break;
            case WoodcutEvent::PacificOcean: _title = "DISCOVERY OF THE PACIFIC OCEAN"; break;
            case WoodcutEvent::EnteringIndianVillage: _title = "ENTERING INDIAN VILLAGE"; break;
            case WoodcutEvent::FountainOfYouth: _title = "THE FOUNTAIN OF YOUTH"; break;
            case WoodcutEvent::CargoFromNewWorld: _title = "CARGO FROM THE NEW WORLD"; break;
            case WoodcutEvent::MeetingFellowEuropeans: _title = "MEETING FELLOW EUROPEANS"; break;
            case WoodcutEvent::ColonyBurning: _title = "COLONY BURNING"; break;
            case WoodcutEvent::ColonyDestroyed: _title = "COLONY DESTROYED"; break;
            case WoodcutEvent::IndianRaid: _title = "INDIAN RAID"; break;
        }
    }

    // Play milestone fanfare or music track
    if (_soundManager) {
        switch (_eventType) {
            case WoodcutEvent::FountainOfYouth:
                _soundManager->playEventMusic(Colonize::MusicId::FountainOfYouth);
                break;
            case WoodcutEvent::TheAztecEmpire:
                _soundManager->playEventMusic(Colonize::MusicId::Tenochtitlan);
                break;
            case WoodcutEvent::TheIncaNation:
                _soundManager->playEventMusic(Colonize::MusicId::PizarroAtCuzco);
                break;
            case WoodcutEvent::MeetingTheNatives:
            case WoodcutEvent::EnteringIndianVillage:
            case WoodcutEvent::IndianRaid:
                _soundManager->playEventMusic(Colonize::MusicId::Natives);
                break;
            case WoodcutEvent::BuildingAColony:
                // ColonyFounded SFX plays instead of SuccessfulCampaign music (DOS 0x40bad + 0x547c)
                break;
            default:
                _soundManager->playEventMusic(Colonize::MusicId::SuccessfulCampaign);
                break;
        }
    }
}

ScreenResult WoodcutScreen::handleEvent(const SDL_Event& event) {
    if (_dismissed) {
        return ScreenResult::Continue;
    }

    if (event.type == SDL_KEYDOWN) {
        if (event.key.keysym.sym == SDLK_ESCAPE ||
            event.key.keysym.sym == SDLK_RETURN ||
            event.key.keysym.sym == SDLK_SPACE) {
            _dismissed = true;
            if (_onDismiss) {
                auto cb = std::move(_onDismiss);
                cb();
            }
            return ScreenResult::PopScreen;
        }
    } else if (event.type == SDL_MOUSEBUTTONDOWN) {
        _dismissed = true;
        if (_onDismiss) {
            auto cb = std::move(_onDismiss);
            cb();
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
    
    // Compute 320x200 letterbox scaling
    float scaleX = static_cast<float>(screenW) / 320.0f;
    float scaleY = static_cast<float>(screenH) / 200.0f;
    float scale = std::min(scaleX, scaleY);
    
    int viewW = static_cast<int>(320.0f * scale);
    int viewH = static_cast<int>(200.0f * scale);
    int originX = (screenW - viewW) / 2;
    int originY = (screenH - viewH) / 2;

    // Frame dimensions and centered position on 320x200 canvas
    const int frameW = 274;
    const int frameH = 170;
    const int frameX = (320 - frameW) / 2; // 23
    const int frameY = (200 - frameH) / 2; // 15
    
    // Drop shadow behind modal wooden panel
    SDL_Rect frameRect{originX + static_cast<int>(frameX * scale),
                       originY + static_cast<int>(frameY * scale),
                       static_cast<int>(frameW * scale),
                       static_cast<int>(frameH * scale)};
    WindowFrameRenderer::drawDropShadow(_renderer, frameRect, static_cast<int>(3 * scale), static_cast<int>(3 * scale), 160);
    
    // 1. Render the woodcut illustration (Sprite 0, 192x115) positioned inside the frame cutout
    // In WOODFRAM.SS, the transparent cutout window is located at relative (40, 24)
    const int woodcutW = 192;
    const int woodcutH = 115;
    const int woodcutX = frameX + 40; // 63
    const int woodcutY = frameY + 24; // 39
    
    std::string ssPath = getWoodcutSpritePath(_eventType);
    auto sheet = _assetManager ? _assetManager->loadSpriteSheet(ssPath) : nullptr;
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
    
    // 2. Render decorative wooden frame (WOODFRAM.SS, 274x170) on top of the art
    auto woodframSheet = _assetManager ? _assetManager->loadSpriteSheet("WOODFRAM.SS") : nullptr;
    if (woodframSheet && woodframSheet->getSpriteCount() > 0 && woodframSheet->getSprite(0)) {
        SDL_Rect frameDstRect;
        frameDstRect.x = originX + static_cast<int>(frameX * scale);
        frameDstRect.y = originY + static_cast<int>(frameY * scale);
        frameDstRect.w = static_cast<int>(frameW * scale);
        frameDstRect.h = static_cast<int>(frameH * scale);
        SDL_RenderCopy(renderer, woodframSheet->getSprite(0), nullptr, &frameDstRect);
    } else {
        SDL_Rect frameBox;
        frameBox.x = originX + static_cast<int>((woodcutX - 4) * scale);
        frameBox.y = originY + static_cast<int>((woodcutY - 4) * scale);
        frameBox.w = static_cast<int>((woodcutW + 8) * scale);
        frameBox.h = static_cast<int>((woodcutH + 8) * scale);
        
        const SDL_Color woodBg = getColor(PaletteIndex::BrownBorder);
        const SDL_Color woodBevel = getColor(PaletteIndex::BrownHighlight);
        drawFilledRect(frameBox, woodBg, false);
        drawStrokedRect(frameBox, woodBevel, 1, false);
    }
    
    // 3. Render authentic brass nameplate plaque (NAMEPLAT.SS) on the bottom wooden border
    // Centered at X=160, Y=162. Plaque height is 14 pixels.
    std::string displayTitle = _title;
    for (char& c : displayTitle) {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }

    const auto* fontNP = _fontManager ? _fontManager->getFont(FontType::NoPalette) : nullptr;
    int textW = 0;
    if (fontNP) {
        textW = fontNP->calculateStringWidth(displayTitle);
    } else {
        textW = measureText(displayTitle, FontType::NoPalette);
    }

    // Number of 16-pixel center repeating slices
    // Illustration cutout is 192px wide (12 slices * 16px).
    // Plaque is minimum 12 slices (228px total), expanding up to 14 slices (260px) for long titles.
    int numSlices = 12;
    if (textW > 187) {
        numSlices = std::clamp((textW + 15) / 16, 12, 14);
    }
    const int totalW = 18 + numSlices * 16 + 18;
    const int plaqueX = 160 - totalW / 2;
    const int plaqueY = 162;

    auto nameplatSheet = _assetManager ? _assetManager->loadSpriteSheet("NAMEPLAT.SS") : nullptr;
    if (nameplatSheet && nameplatSheet->getSpriteCount() >= 3) {
        const int y0 = originY + static_cast<int>(plaqueY * scale);
        const int y1 = originY + static_cast<int>((plaqueY + 14) * scale);
        const int ph = y1 - y0;

        // Left end cap (Sprite 0: 18x14)
        const int x0 = originX + static_cast<int>(plaqueX * scale);
        const int x1 = originX + static_cast<int>((plaqueX + 18) * scale);
        SDL_Rect leftDst{x0, y0, x1 - x0, ph};
        SDL_RenderCopy(renderer, nameplatSheet->getSprite(0), nullptr, &leftDst);

        // Center repeating body slices (Sprite 1: 16x14)
        for (int i = 0; i < numSlices; ++i) {
            const int sx0 = originX + static_cast<int>((plaqueX + 18 + i * 16) * scale);
            const int sx1 = originX + static_cast<int>((plaqueX + 18 + (i + 1) * 16) * scale);
            SDL_Rect midDst{sx0, y0, sx1 - sx0, ph};
            SDL_RenderCopy(renderer, nameplatSheet->getSprite(1), nullptr, &midDst);
        }

        // Right end cap (Sprite 2: 18x14)
        const int rx0 = originX + static_cast<int>((plaqueX + 18 + numSlices * 16) * scale);
        const int rx1 = originX + static_cast<int>((plaqueX + 18 + numSlices * 16 + 18) * scale);
        SDL_Rect rightDst{rx0, y0, rx1 - rx0, ph};
        SDL_RenderCopy(renderer, nameplatSheet->getSprite(2), nullptr, &rightDst);
    } else {
        // Fallback brass plaque if sprite sheet unavailable
        SDL_Rect pRect;
        pRect.x = originX + static_cast<int>(plaqueX * scale);
        pRect.y = originY + static_cast<int>(plaqueY * scale);
        pRect.w = static_cast<int>(totalW * scale);
        pRect.h = static_cast<int>(14 * scale);
        drawFilledRect(pRect, getColor(PaletteIndex::GoldEmphasis), false);
        drawStrokedRect(pRect, getColor(PaletteIndex::BrownHighlight), 1, false);
    }

    // 4. Render title text engraved on brass plaque (FONT-NP.FF, FontType::NoPalette)
    if (!displayTitle.empty()) {
        const Colonize::Palette* plaquePalette = nullptr;
        if (nameplatSheet && nameplatSheet->data && nameplatSheet->data->hasPalette()) {
            plaquePalette = &nameplatSheet->data->getPalette();
        } else if (sheet && sheet->data && sheet->data->hasPalette()) {
            plaquePalette = &sheet->data->getPalette();
        } else if (woodframSheet && woodframSheet->data && woodframSheet->data->hasPalette()) {
            plaquePalette = &woodframSheet->data->getPalette();
        }
        const Colonize::Palette* fallbackPalette = _palette ? _palette.get()
            : (_fontManager ? _fontManager->getPalette().get() : nullptr);
        const PlaqueFontColors plaqueColors = resolvePlaqueFontColors(plaquePalette, fallbackPalette);

        const int textX = originX + static_cast<int>((160 - textW / 2) * scale);
        const int textY = originY + static_cast<int>(165 * scale);
        Viceroy::drawText(renderer, _fontManager.get(), _textCache.get(), displayTitle,
                          textX, textY,
                          plaqueColors.textColor,
                          FontType::NoPalette,
                          TextAlign::Left,
                          scale, scale,
                          plaqueColors.highlightColor,
                          plaqueColors.shadowColor);
    }

    // 5. Render custom narrative message if present (below the frame)
    if (!_message.empty()) {
        const int msgX = originX + static_cast<int>(160 * scale);
        const int msgY = originY + static_cast<int>(187 * scale);
        drawText(renderer, _message, msgX, msgY, getColor(PaletteIndex::White), FontType::Small, TextAlign::Center);
    }
}

} // namespace Viceroy

