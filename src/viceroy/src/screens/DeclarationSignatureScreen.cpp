#include "screens/DeclarationSignatureScreen.h"
#include "AssetManager.h"
#include "PaletteConstants.h"
#include <cctype>
#include <algorithm>
#include <cassert>

namespace Viceroy {

std::string DeclarationSignatureScreen::getLetterAssetPath(char c) {
    if (std::isupper(static_cast<unsigned char>(c))) {
        char upper = static_cast<char>(c);
        return std::string("DEC-UPP") + upper + ".SS";
    } else if (std::islower(static_cast<unsigned char>(c))) {
        char upper = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return std::string("DEC-LOW") + upper + ".SS";
    }
    return "";
}

DeclarationSignatureScreen::DeclarationSignatureScreen(std::string leaderName, std::string countryName, std::function<void()> onSigned)
    : _leaderName(std::move(leaderName)), _countryName(std::move(countryName)), _onSigned(std::move(onSigned)) {
    if (_leaderName.empty()) {
        _leaderName = "George Washington";
    }
    if (_countryName.empty()) {
        _countryName = "United States of America";
    }
}

void DeclarationSignatureScreen::prepareCalligraphySequence() {
    _letters.clear();
    _activeLetterIndex = 0;
    _isSquiggleStarted = false;
    _isSquiggleFinished = false;
    _isFullySigned = false;
    
    // In original Colonization (assets/VICEROY.EXE @ 0x3da40):
    // Signature starting pen position on DECOIND.PIK is X = 126 (0x7e), Y = 148 (0x94).
    int curX = 126;
    int curY = 148;

    // Format leader name into title case (capitalize each word)
    std::string formattedName = _leaderName;
    bool capitalizeNext = true;
    for (char& ch : formattedName) {
        if (std::isalpha(static_cast<unsigned char>(ch))) {
            if (capitalizeNext) {
                ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
                capitalizeNext = false;
            } else {
                ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            }
        } else {
            capitalizeNext = true;
        }
    }
    
    for (char c : formattedName) {
        if (c == ' ') {
            curX += 3; // Space advance: 3 pixels
            curY -= 1; // Slight upward slant: -1 pixel
            continue;
        }
        
        std::string asset = getLetterAssetPath(c);
        if (asset.empty()) {
            continue;
        }
        
        auto sheet = _assetManager ? _assetManager->loadSpriteSheet(asset) : nullptr;
        size_t count = sheet ? sheet->getSpriteCount() : 1;
        
        int spriteWidth = 10;
        if (sheet && sheet->getSpriteCount() > 0) {
            spriteWidth = sheet->sprites[0].width;
        } else if (std::islower(static_cast<unsigned char>(c))) {
            spriteWidth = 7;
        }
        
        CalligraphyLetter letter;
        letter.character = c;
        letter.assetPath = asset;
        letter.posX = curX;
        letter.posY = curY;
        letter.currentFrame = 0;
        letter.totalFrames = count;
        letter.active = false;
        letter.completed = false;
        
        _letters.push_back(letter);
        
        // Ground-truth pen advancement:
        curX += spriteWidth;
        curY += std::isupper(static_cast<unsigned char>(c)) ? -3 : -2;
    }
    
    // Position underline flourish squiggle directly following / beneath the signature
    _squiggleX = curX;
    _squiggleY = curY;
    auto sqigSheet = _assetManager ? _assetManager->loadSpriteSheet(_squiggleAsset) : nullptr;
    _squiggleTotalFrames = sqigSheet ? sqigSheet->getSpriteCount() : 1;
    _squiggleFrame = 0;
    
    if (!_letters.empty()) {
        _letters[0].active = true;
    } else {
        _isFullySigned = true;
    }
}

void DeclarationSignatureScreen::onEnter() {
    prepareCalligraphySequence();
}

ScreenResult DeclarationSignatureScreen::handleEvent(const SDL_Event& event) {
    if (_dismissed) {
        return ScreenResult::Continue;
    }

    if (event.type == SDL_KEYDOWN) {
        if (event.key.keysym.sym == SDLK_ESCAPE ||
            event.key.keysym.sym == SDLK_RETURN ||
            event.key.keysym.sym == SDLK_SPACE) {
            
            // If still animating, first press fast-forwards to fully signed
            if (!_isFullySigned) {
                for (auto& l : _letters) {
                    l.completed = true;
                    l.currentFrame = (l.totalFrames > 0) ? l.totalFrames - 1 : 0;
                }
                _isSquiggleFinished = true;
                _squiggleFrame = (_squiggleTotalFrames > 0) ? _squiggleTotalFrames - 1 : 0;
                _isFullySigned = true;
                return ScreenResult::Continue;
            }
            
            // Second press confirms and continues
            _dismissed = true;
            if (_onSigned) {
                auto cb = std::move(_onSigned);
                cb();
            }
            return ScreenResult::PopScreen;
        }
    } else if (event.type == SDL_MOUSEBUTTONDOWN) {
        if (!_isFullySigned) {
            for (auto& l : _letters) {
                l.completed = true;
                l.currentFrame = (l.totalFrames > 0) ? l.totalFrames - 1 : 0;
            }
            _isSquiggleFinished = true;
            _squiggleFrame = (_squiggleTotalFrames > 0) ? _squiggleTotalFrames - 1 : 0;
            _isFullySigned = true;
            return ScreenResult::Continue;
        }
        
        _dismissed = true;
        if (_onSigned) {
            auto cb = std::move(_onSigned);
            cb();
        }
        return ScreenResult::PopScreen;
    }
    
    return ScreenResult::Continue;
}

ScreenResult DeclarationSignatureScreen::update(float deltaTime) {
    if (_isFullySigned) {
        return ScreenResult::Continue;
    }
    
    _strokeTimer += deltaTime;
    while (_strokeTimer >= _strokeSpeed) {
        _strokeTimer -= _strokeSpeed;
        
        // 1. Advance active letter strokes
        if (_activeLetterIndex < _letters.size()) {
            auto& activeLetter = _letters[_activeLetterIndex];
            if (activeLetter.currentFrame + 1 < activeLetter.totalFrames) {
                activeLetter.currentFrame++;
            } else {
                activeLetter.completed = true;
                _activeLetterIndex++;
                if (_activeLetterIndex < _letters.size()) {
                    _letters[_activeLetterIndex].active = true;
                } else {
                    _isSquiggleStarted = true;
                }
            }
        }
        // 2. Animate calligraphic underline flourish
        else if (_isSquiggleStarted && !_isSquiggleFinished) {
            if (_squiggleFrame + 1 < _squiggleTotalFrames) {
                _squiggleFrame++;
            } else {
                _isSquiggleFinished = true;
                _isFullySigned = true;
            }
        }
    }
    
    return ScreenResult::Continue;
}

void DeclarationSignatureScreen::render(SDL_Renderer* renderer) {
    assert(renderer != nullptr && "DeclarationSignatureScreen::render called with null renderer");
    setRenderer(renderer);
    int screenW = 0, screenH = 0;
    getScreenSize(renderer, screenW, screenH);
    
    // 1. Clear active viewport
    const SDL_Color black = getColor(PaletteIndex::Black);
    SDL_SetRenderDrawColor(renderer, black.r, black.g, black.b, black.a);
    SDL_Rect clearRect{0, 0, screenW, screenH};
    SDL_RenderFillRect(renderer, &clearRect);
    
    // 2. Compute 320x200 letterbox coordinates
    float scaleX = static_cast<float>(screenW) / 320.0f;
    float scaleY = static_cast<float>(screenH) / 200.0f;
    float scale = std::min(scaleX, scaleY);
    
    int viewW = static_cast<int>(320.0f * scale);
    int viewH = static_cast<int>(200.0f * scale);
    int originX = (screenW - viewW) / 2;
    int originY = (screenH - viewH) / 2;
    SDL_Rect viewRect{originX, originY, viewW, viewH};
    
    // 3. Render Declaration Parchment document (DECOIND.PIK, fallback DECLARAT.PIK)
    auto pik = _assetManager ? _assetManager->loadPicture("DECOIND.PIK") : nullptr;
    if (!pik) {
        pik = _assetManager ? _assetManager->loadPicture("DECLARAT.PIK") : nullptr;
    }
    if (pik && pik->texture) {
        SDL_RenderCopy(renderer, pik->texture, nullptr, &viewRect);
    }
    
    // 4. Render nation name heading on parchment if available
    if (!_countryName.empty()) {
        const SDL_Color black = Screen::getColor(PaletteIndex::Black);
        drawText(renderer, _countryName, originX + static_cast<int>(160 * scale), originY + static_cast<int>(52 * scale), black, FontType::Normal, TextAlign::Center);
    }
    
    // 5. Render animated cursive letters (cumulative stroke frames)
    for (const auto& letter : _letters) {
        if (!letter.active && !letter.completed) {
            continue;
        }
        
        auto sheet = _assetManager ? _assetManager->loadSpriteSheet(letter.assetPath) : nullptr;
        size_t frameToDraw = letter.completed ? (letter.totalFrames > 0 ? letter.totalFrames - 1 : 0) : letter.currentFrame;
        if (sheet && frameToDraw < sheet->getSpriteCount()) {
            SDL_Texture* tex = sheet->getSprite(frameToDraw);
            if (tex) {
                int sw = 0, sh = 0;
                SDL_QueryTexture(tex, nullptr, nullptr, &sw, &sh);
                SDL_Rect dst;
                dst.x = originX + static_cast<int>(letter.posX * scale);
                dst.y = originY + static_cast<int>((letter.posY + 2) * scale);
                dst.w = static_cast<int>(sw * scale);
                dst.h = static_cast<int>(sh * scale);
                SDL_RenderCopy(renderer, tex, nullptr, &dst);
            }
        }
    }
    
    // 6. Render animated underline flourish squiggle
    if (_isSquiggleStarted) {
        auto sheet = _assetManager ? _assetManager->loadSpriteSheet(_squiggleAsset) : nullptr;
        size_t sqigFrameToDraw = _isSquiggleFinished ? (_squiggleTotalFrames > 0 ? _squiggleTotalFrames - 1 : 0) : _squiggleFrame;
        if (sheet && sqigFrameToDraw < sheet->getSpriteCount()) {
            SDL_Texture* tex = sheet->getSprite(sqigFrameToDraw);
            if (tex) {
                int sw = 0, sh = 0;
                SDL_QueryTexture(tex, nullptr, nullptr, &sw, &sh);
                SDL_Rect dst;
                dst.x = originX + static_cast<int>(_squiggleX * scale);
                dst.y = originY + static_cast<int>((_squiggleY + 2) * scale);
                dst.w = static_cast<int>(sw * scale);
                dst.h = static_cast<int>(sh * scale);
                SDL_RenderCopy(renderer, tex, nullptr, &dst);
            }
        }
    }
}

} // namespace Viceroy

