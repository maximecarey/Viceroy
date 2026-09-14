#include "SDLViewer.h"
#include "RenderedTextTexture.h"
#include "TextureUtils.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#include <stdexcept>
#include <iostream>
#include <fstream>
#include <string>
#include <cstring>
#include <filesystem>
#include <map>
#include <algorithm>

std::string SDLViewer::resolveAssetPath(const std::string& filename) const {
    if (!_assetsPath.empty()) {
        std::filesystem::path p = std::filesystem::path(_assetsPath) / filename;
        if (std::filesystem::exists(p)) {
            return p.string();
        }
    }
    if (std::filesystem::exists(filename)) {
        return filename;
    }
    std::filesystem::path assetsSubdir = std::filesystem::path("assets") / filename;
    if (std::filesystem::exists(assetsSubdir)) {
        return assetsSubdir.string();
    }
    return filename;
}

SDLViewer::SDLViewer(const std::string& assetsPath) 
   : _assetsPath(assetsPath), _window(nullptr), _renderer(nullptr), _running(false), _currentFrame(0) {
   // Load the palette first
   std::string palPath = resolveAssetPath(DEFAULT_PALETTE);
   std::ifstream palFile(palPath, std::ios::binary);
   if (!palFile) {
       throw std::runtime_error("Cannot open " + palPath);
   }
   _palette = std::make_unique<Colonize::Palette>(palFile);

   // Initialize SDL
   if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) < 0) {
       throw std::runtime_error("SDL initialization failed: " + std::string(SDL_GetError()));
   }

   _window = SDL_CreateWindow(
       "Colonization Asset Viewer",
       SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
       800, 600,
       SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE
   );

   if (!_window) {
       SDL_Quit();
       throw std::runtime_error("Window creation failed: " + std::string(SDL_GetError()));
   }

   _renderer = SDL_CreateRenderer(_window, -1, SDL_RENDERER_ACCELERATED);
   if (!_renderer) {
       SDL_DestroyWindow(_window);
       SDL_Quit();
       throw std::runtime_error("Renderer creation failed: " + std::string(SDL_GetError()));
   }
}

SDLViewer::~SDLViewer() {
   // Clean up terrain textures
   for (auto* tex : _terrainTextures) {
       if (tex) SDL_DestroyTexture(tex);
   }
   _terrainTextures.clear();
   
   // Clean up phys textures
   for (auto* tex : _physTextures) {
       if (tex) SDL_DestroyTexture(tex);
   }
   _physTextures.clear();
    
   clearTextCache();

   if (_renderer) SDL_DestroyRenderer(_renderer);
   if (_window) SDL_DestroyWindow(_window);
   SDL_Quit();
}

void SDLViewer::clearTextCache() {
    for (auto& [key, entry] : _textCache) {
        if (entry.texture) {
            SDL_DestroyTexture(entry.texture);
        }
    }
    _textCache.clear();
}

void SDLViewer::handleBasicEvent(const SDL_Event& event) {
   if (event.type == SDL_QUIT || 
       (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE)) {
       _running = false;
   }
}

void SDLViewer::loadUIFont() {
    if (_uiFont) return;  // Already loaded
    
    try {
        std::string fontPath = resolveAssetPath("FONTTINY.FF");
        std::ifstream fontFile(fontPath, std::ios::binary);
        if (!fontFile) {
            std::cerr << "Warning: Could not load UI font " << fontPath << "\n";
            return;
        }
        auto fontPack = std::make_unique<Colonize::MadsPack>(fontFile);
        _uiFont = std::make_unique<Colonize::Font>(*fontPack);
    } catch (const std::exception& e) {
        std::cerr << "Warning: Failed to load UI font: " << e.what() << "\n";
    }
}

void SDLViewer::renderText(const std::string& text, int x, int y, bool alignRight, int scale,
                           const Colonize::Font* font) {
    loadUIFont();
    const Colonize::Font* activeFont = font ? font : _uiFont.get();
    if (!activeFont || text.empty()) {
        return;
    }

    ViewerTextCacheKey key{text, activeFont, scale};
    auto it = _textCache.find(key);
    if (it == _textCache.end()) {
        Colonize::TextRenderOptions options;
        options.textColor = {255, 255, 255, 255};
        options.highlightColor = {200, 200, 200, 255};
        options.shadowColor = {0, 0, 0, 255};

        Colonize::RenderedText renderedText = activeFont->renderText(text, options);
        SDL_Texture* texture = SDLUtil::createTextureFromRenderedText(_renderer, renderedText);
        if (!texture) {
            return;
        }
        ViewerCachedText cached;
        cached.texture = texture;
        cached.width = renderedText.width;
        cached.height = renderedText.height;
        it = _textCache.emplace(std::move(key), cached).first;
    }

    const auto& cached = it->second;
    if (!cached.texture) {
        return;
    }

    int drawScale = std::max(scale, 1);
    int drawX = alignRight ? x - cached.width * drawScale : x;
    SDL_Rect dstRect = {drawX, y, cached.width * drawScale, cached.height * drawScale};
    SDL_RenderCopy(_renderer, cached.texture, nullptr, &dstRect);
}

void SDLViewer::renderPaletteText(const std::string& text, int x, int y) {
    renderText(text, x, y, false, 1);
}

void SDLViewer::viewPalette(const std::string& palFilePath) {
    // Load the palette from file
    std::ifstream palFile(palFilePath, std::ios::binary);
    if (!palFile) {
        throw std::runtime_error("Cannot open palette file: " + palFilePath);
    }
    
    Colonize::Palette palette(palFile);
    
    _running = true;
    _scrollX = 0;
    _scrollY = 0;
    
    // Layout constants
    const int colorSize = 64;        // 64x64 color squares
    const int textHeight = 20;       // Height for text below color (2 lines)
    const int cellWidth = 110;       // Width of each cell (color + text)
    const int cellHeight = colorSize + textHeight + 4;  // Total cell height
    const int margin = 10;           // Margin around the grid
    
    while (_running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            handleBasicEvent(event);
            
            if (event.type == SDL_KEYDOWN) {
                const int scrollSpeed = 50;
                switch (event.key.keysym.sym) {
                    case SDLK_UP:
                        _scrollY = std::max(0, _scrollY - scrollSpeed);
                        break;
                    case SDLK_DOWN:
                        _scrollY += scrollSpeed;
                        break;
                    case SDLK_HOME:
                        _scrollY = 0;
                        break;
                }
            } else if (event.type == SDL_MOUSEWHEEL) {
                _scrollY = std::max(0, _scrollY - event.wheel.y * 30);
            }
        }
        
        // Clear screen with dark gray background
        SDL_SetRenderDrawColor(_renderer, 32, 32, 32, 255);
        SDL_RenderClear(_renderer);
        
        int windowWidth, windowHeight;
        SDL_GetWindowSize(_window, &windowWidth, &windowHeight);
        
        // Calculate how many columns fit in the window
        int colsPerRow = std::max(1, (windowWidth - margin) / cellWidth);
        
        // Render each color
        for (size_t i = 0; i < palette.size(); ++i) {
            int col = i % colsPerRow;
            int row = i / colsPerRow;
            
            int x = margin + col * cellWidth;
            int y = margin + row * cellHeight - _scrollY;
            
            // Skip if off-screen
            if (y + cellHeight < 0 || y > windowHeight) continue;
            
            // Get the color
            Colonize::Color color = palette.getColor(static_cast<uint8_t>(i));
            
            // Draw color square
            SDL_Rect colorRect = { x, y, colorSize, colorSize };
            SDL_SetRenderDrawColor(_renderer, color.r, color.g, color.b, 255);
            SDL_RenderFillRect(_renderer, &colorRect);
            
            // Draw border around color square
            SDL_SetRenderDrawColor(_renderer, 128, 128, 128, 255);
            SDL_RenderDrawRect(_renderer, &colorRect);
            
            // Render palette index and RGB below color
            char indexStr[8];
            snprintf(indexStr, sizeof(indexStr), "%3d", static_cast<int>(i));
            renderPaletteText(indexStr, x, y + colorSize + 2);
            
            char rgbStr[20];
            snprintf(rgbStr, sizeof(rgbStr), "(%d,%d,%d)", color.r, color.g, color.b);
            renderPaletteText(rgbStr, x, y + colorSize + 11);
        }
        
        // Update title
        std::string title = "Palette Viewer | " + 
                           std::to_string(palette.size()) + " colors" +
                           " | Arrow keys/scroll: navigate, Esc: exit";
        SDL_SetWindowTitle(_window, title.c_str());
        
        SDL_RenderPresent(_renderer);
        SDL_Delay(16);
    }
}

SDL_Texture* SDLViewer::createTextureFromPixels(const std::vector<uint8_t>& pixels, int width, int height, const Colonize::Palette& palette, bool transparentGray) 
{
    SDL_Texture* texture = SDLUtil::createTextureFromIndexedPixels(
        _renderer, pixels, width, height, palette, 0, transparentGray, transparentGray
    );
    if (!texture) {
        throw std::runtime_error("Failed to create texture: " + std::string(SDL_GetError()));
    }
    return texture;
}

void SDLViewer::renderPicture(const Colonize::Picture& picture) {

    SDL_Texture* texture = this->createTextureFromPixels(picture.getPixels(), 
        picture.getWidth(), 
        picture.getHeight(), 
        picture.hasPalette() ? picture.getPalette() : *_palette);

    // Get window size for scaling
    int windowWidth, windowHeight;
    SDL_GetWindowSize(_window, &windowWidth, &windowHeight);

    // Calculate destination rectangle with zoom
    SDL_Rect dstRect;
    dstRect.w = static_cast<int>(picture.getWidth() * _zoomLevel);
    dstRect.h = static_cast<int>(picture.getHeight() * _zoomLevel);
    dstRect.x = (windowWidth - dstRect.w) / 2;
    dstRect.y = (windowHeight - dstRect.h) / 2;

    // Clear screen
    SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
    SDL_RenderClear(_renderer);

    // Render the texture
    SDL_RenderCopy(_renderer, texture, nullptr, &dstRect);
    SDL_DestroyTexture(texture);
}

void SDLViewer::viewPicture(const Colonize::MadsPack& pack) {
    _running = true;
    _zoomLevel = 1;  // Start at 1x for pictures
    _showOverlay = true;
    
    Colonize::Picture *picture = new Colonize::Picture(pack);

    while (_running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            handleSpriteEvent(event, 1);  // Reuse sprite event handler for zoom
        }

        renderPicture(*picture);
        
        // Render overlay
        if (_showOverlay) {
            int windowWidth, windowHeight;
            SDL_GetWindowSize(_window, &windowWidth, &windowHeight);
            
            std::string info = std::to_string(picture->getWidth()) + "x" + std::to_string(picture->getHeight());
            renderText(info, windowWidth - 10, 10, true);
        }
        
        // Update title
        std::string title = "Picture Viewer | " + 
                           std::to_string(picture->getWidth()) + "x" + 
                           std::to_string(picture->getHeight()) +
                           " | Zoom: " + std::to_string(_zoomLevel) + "x" +
                           " | +/-: zoom, T: toggle overlay";
        SDL_SetWindowTitle(_window, title.c_str());
        
        SDL_RenderPresent(_renderer);
        SDL_Delay(16);  // ~60 FPS cap
    }

    delete picture;
}


void SDLViewer::viewSprites(const Colonize::MadsPack& pack) {
    _running = true;
    _currentFrame = 0;
    _zoomLevel = 4;  // Start at 4x zoom for small sprites
    _showOverlay = true;
 
    Colonize::SpriteSheet *spriteSheet = new Colonize::SpriteSheet(pack);
    _totalFrames = spriteSheet->getSpriteCount();
 
    if (spriteSheet->hasPalette()) {
       _palette = std::make_unique<Colonize::Palette>(spriteSheet->getPalette()); 
    }
    
    while (_running) {
        SDL_Event event;

        while(SDL_PollEvent(&event)) {
            handleSpriteEvent(event, spriteSheet->getSpriteCount());
        }

        SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
        SDL_RenderClear(_renderer);
        
        // Update window title with sprite info
        const auto& sprite = spriteSheet->getSprite(_currentFrame);
        std::string title = "Sprite Viewer | " + 
                           std::to_string(sprite.getWidth()) + "x" + 
                           std::to_string(sprite.getHeight()) +
                           " | Zoom: " + std::to_string(_zoomLevel) + "x" +
                           " | +/-: zoom, arrows: navigate, T: toggle overlay";
        SDL_SetWindowTitle(_window, title.c_str());
        
        // Render the current sprite frame
        renderSprite(sprite);
        
        // Render overlay text
        if (_showOverlay) {
            int windowWidth, windowHeight;
            SDL_GetWindowSize(_window, &windowWidth, &windowHeight);
            
            std::string counter = std::to_string(_currentFrame + 1) + "/" + std::to_string(_totalFrames);
            renderText(counter, windowWidth - 10, 10, true);
        }
        
        SDL_RenderPresent(_renderer);
        SDL_Delay(16);  // ~60 FPS cap
    }
    
    delete spriteSheet;
 }
 
 void SDLViewer::handleSpriteEvent(const SDL_Event& event, size_t maxFrames) {
    switch (event.type) {
        case SDL_QUIT:
            _running = false;
            break;
        case SDL_KEYDOWN:
            switch (event.key.keysym.sym) {
                case SDLK_ESCAPE:
                    _running = false;
                    break;
                case SDLK_RIGHT:
                case SDLK_DOWN:
                case SDLK_SPACE:
                    _currentFrame = (_currentFrame + 1) % maxFrames;
                    break;
                case SDLK_LEFT:
                case SDLK_UP:
                    _currentFrame = (_currentFrame - 1 + maxFrames) % maxFrames;
                    break;
                case SDLK_PLUS:
                case SDLK_EQUALS:
                case SDLK_KP_PLUS:
                    _zoomLevel = std::min(_zoomLevel + 1, 16);
                    break;
                case SDLK_MINUS:
                case SDLK_KP_MINUS:
                    _zoomLevel = std::max(_zoomLevel - 1, 1);
                    break;
                case SDLK_1: _zoomLevel = 1; break;
                case SDLK_2: _zoomLevel = 2; break;
                case SDLK_3: _zoomLevel = 4; break;
                case SDLK_4: _zoomLevel = 8; break;
                case SDLK_5: _zoomLevel = 16; break;
                case SDLK_t: _showOverlay = !_showOverlay; break;
                case SDLK_e: exportMapToBMP("/tmp/map_export.bmp"); break;
            }
            break;
        case SDL_MOUSEWHEEL:
            if (event.wheel.y > 0) {
                _zoomLevel = std::min(_zoomLevel + 1, 16);
            } else if (event.wheel.y < 0) {
                _zoomLevel = std::max(_zoomLevel - 1, 1);
            }
            break;
    }
 }

void SDLViewer::renderSprite(const Colonize::Sprite& sprite) {
    // Skip rendering if sprite has invalid dimensions
    if (sprite.getWidth() == 0 || sprite.getHeight() == 0) {
        return;
    }
    
    SDL_Texture* texture = createTextureFromPixels(sprite.getPixels(), 
        sprite.getWidth(), 
        sprite.getHeight(), 
        *_palette);

    // Get window size
    int windowWidth, windowHeight;
    SDL_GetWindowSize(_window, &windowWidth, &windowHeight);

    // Render the texture with zoom, centered
    SDL_Rect dstRect;
    dstRect.w = sprite.getWidth() * _zoomLevel;
    dstRect.h = sprite.getHeight() * _zoomLevel;
    dstRect.x = (windowWidth - dstRect.w) / 2;
    dstRect.y = (windowHeight - dstRect.h) / 2;

    SDL_RenderCopy(_renderer, texture, nullptr, &dstRect);
    SDL_DestroyTexture(texture);
    // Note: SDL_RenderPresent is called by the caller after overlay rendering
}

void SDLViewer::viewFont(const Colonize::MadsPack& pack) {
    _running = true;
    _zoomLevel = 2;  // Start at 2x for fonts (they're usually small)
    _showOverlay = true;
    
    Colonize::Font *font = new Colonize::Font(pack);

    while (_running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            handleSpriteEvent(event, 1);  // Reuse sprite event handler for zoom
        }

        SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);  // Black background
        SDL_RenderClear(_renderer);

        renderFontGrid(pack);
        
        // Render overlay
        if (_showOverlay) {
            int windowWidth, windowHeight;
            SDL_GetWindowSize(_window, &windowWidth, &windowHeight);
            
            std::string info = "H:" + std::to_string(font->getMaxHeight());
            renderText(info, windowWidth - 10, 10, true);
        }
        
        // Update title
        std::string title = "Font Viewer | Height: " + 
                           std::to_string(font->getMaxHeight()) +
                           " | Zoom: " + std::to_string(_zoomLevel) + "x" +
                           " | +/-: zoom, T: toggle overlay";
        SDL_SetWindowTitle(_window, title.c_str());
        
        SDL_RenderPresent(_renderer);
        SDL_Delay(16);  // ~60 FPS cap
    }
    
    delete font;
 }
 

void SDLViewer::renderFontGrid(const Colonize::MadsPack& pack) {
    const char characters[] = "!\"$%()+,-./:;?01234567890ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    const size_t numChars = sizeof(characters) - 1; // Exclude null terminator

    Colonize::Font *font = new Colonize::Font(pack);

    uint8_t height = font->getMaxHeight();
    uint8_t width = font->getMaxWidth();
    
    int scaledWidth = width * _zoomLevel;
    int scaledHeight = height * _zoomLevel;

    int windowWidth, windowHeight;
    SDL_GetWindowSize(_window, &windowWidth, &windowHeight);

    int x = 0;
    int y = 0;

    for(int i = 0; i < numChars; ++i) {
        char c = characters[i];
        Colonize::TextRenderOptions options;
        options.textColor = {255, 255, 255, 255};
        options.highlightColor = {192, 192, 192, 255};
        options.shadowColor = {0, 0, 0, 255};
        Colonize::RenderedText renderedGlyph = font->renderText(std::string(1, c), options);
        if (renderedGlyph.width <= 0 || renderedGlyph.height <= 0 || renderedGlyph.pixels.empty()) continue;

        uint8_t charWidth = font->getCharWidth(c);
        SDL_Texture* texture = SDLUtil::createTextureFromRenderedText(_renderer, renderedGlyph);
        if (!texture) continue;

        int divider = windowWidth / (scaledWidth + 2);
        if (divider < 1) divider = 1;
        
        // Calculate position
        x = (i % divider) * (scaledWidth + 2); 
        y = (i / divider) * (scaledHeight + 2); // Move to next row
        if (y >= windowHeight) break; // Prevent going out of window bounds
        // Set the destination rectangle for rendering    

        // Render the texture (use charWidth for display, not pixelWidth)
        SDL_Rect dstRect;
        dstRect.x = x; // Position on screen
        dstRect.y = y;
        dstRect.w = charWidth * _zoomLevel;
        dstRect.h = height * _zoomLevel;
        
        // Source rect to clip to actual charWidth
        SDL_Rect srcRect;
        srcRect.x = 0;
        srcRect.y = 0;
        srcRect.w = std::min<int>(charWidth, renderedGlyph.width);
        srcRect.h = renderedGlyph.height;

        SDL_RenderCopy(_renderer, texture, &srcRect, &dstRect);
        SDL_DestroyTexture(texture);
    }
    
    delete font;
}

void SDLViewer::viewAnimation(const std::string& txtFilePath) {
    _running = true;
    _currentFrame = 0;
    _lastFrameTime = std::chrono::steady_clock::now();
    
    // Load the animation script
    Colonize::Animation animation;
    animation.load(txtFilePath);
    
    // Determine base path for loading sprite sheets
    std::filesystem::path path(txtFilePath);
    std::string basePath = path.parent_path().string();
    if (!basePath.empty() && basePath.back() != '/') {
        basePath += '/';
    }
    
    // Load required sprite sheets
    loadSpriteSheets(animation, basePath);
    
    // For woodcut animations, just display titles
    if (animation.getType() == Colonize::AnimationType::Woodcut) {
        std::cout << "Woodcut animation with " << animation.getWoodcuts().size() << " entries:\n";
        for (const auto& title : animation.getWoodcuts()) {
            std::cout << "  - " << title << "\n";
        }
        // For now, just wait for escape
        while (_running) {
            SDL_Event event;
            while (SDL_PollEvent(&event)) {
                handleBasicEvent(event);
            }
            SDL_Delay(16);
        }
        return;
    }
    
    // Animation loop
    constexpr int DEFAULT_FPS = 15;
    const auto& sequences = animation.getSequences();
    
    if (sequences.empty()) {
        std::cout << "No animation sequences found\n";
        return;
    }
    
    size_t currentSeq = 0;
    
    while (_running && currentSeq < sequences.size()) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            handleBasicEvent(event);
            // Allow skipping with space
            if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_SPACE) {
                currentSeq++;
                _currentFrame = 0;
            }
        }
        
        auto currentTime = std::chrono::steady_clock::now();
        const auto& seq = sequences[currentSeq];
        int frameDelay = seq.delay > 0 ? seq.delay : (1000 / DEFAULT_FPS);
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>
                      (currentTime - _lastFrameTime).count();
        if (elapsed > frameDelay) {
            auto it = _spriteSheets.find(seq.series);
            if (it != _spriteSheets.end()) {
                SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
                SDL_RenderClear(_renderer);
                size_t frameCount = it->second->getSpriteCount();
                size_t spriteIdx = seq.frame;
                if (seq.repeats > 0) {
                    spriteIdx += _currentFrame;
                }
                // For infinite repeat (-1), always show starting frame
                if (seq.repeats < 0) {
                    spriteIdx = seq.frame;
                }
                // Clamp spriteIdx to frameCount
                if (spriteIdx >= frameCount) {
                    spriteIdx = frameCount - 1;
                }
                const auto& sprite = it->second->getSprite(spriteIdx);
                if (sprite.getWidth() > 0 && sprite.getHeight() > 0) {
                    SDL_Texture* texture = createTextureFromPixels(sprite.getPixels(), 
                        sprite.getWidth(), 
                        sprite.getHeight(), 
                        *_palette);
                    int windowWidth, windowHeight;
                    SDL_GetWindowSize(_window, &windowWidth, &windowHeight);
                    SDL_Rect dstRect;
                    dstRect.w = sprite.getWidth();
                    dstRect.h = sprite.getHeight();
                    dstRect.x = (windowWidth - dstRect.w) / 2;
                    dstRect.y = (windowHeight - dstRect.h) / 2;
                    SDL_RenderCopy(_renderer, texture, nullptr, &dstRect);
                    SDL_DestroyTexture(texture);
                }
                SDL_RenderPresent(_renderer);
                // Advance frame
                if (seq.repeats < 0) {
                    // Infinite repeat: do not advance sequence or frame
                    // Only handle events (ESC/SPACE)
                } else if (seq.repeats == 0) {
                    // Only show starting frame, advance immediately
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
                // Sprite sheet not found, skip to next
                currentSeq++;
                _currentFrame = 0;
            }
            _lastFrameTime = currentTime;
        }
        
        SDL_Delay(1);
    }
    
    // Clear sprite sheets
    _spriteSheets.clear();
}

std::string SDLViewer::getSpriteSheetPath(int seriesNum, const std::string& baseName) {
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

void SDLViewer::loadSpriteSheets(const Colonize::Animation& animation, const std::string& basePath) {
    auto requiredSeries = animation.getRequiredSeries();
    
    // Determine which animation type to get proper sprite sheet names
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
            
            // Update palette if sprite sheet has one
            if (spriteSheet->hasPalette()) {
                _palette = std::make_unique<Colonize::Palette>(spriteSheet->getPalette());
            }
            
            _spriteSheets[series] = std::move(spriteSheet);
            std::cout << "Loaded sprite sheet " << filename << " for series " << series << "\n";
            
        } catch (const std::exception& e) {
            std::cout << "Error loading " << fullPath << ": " << e.what() << "\n";
        }
    }
}

// ============================================================================
// Map Viewing
// ============================================================================

void SDLViewer::loadTerrainSprites() {
    std::string terrainPath = resolveAssetPath(TERRAIN_SPRITES);
    std::ifstream file(terrainPath, std::ios::binary);
    if (!file) {
        throw std::runtime_error("Cannot open " + terrainPath);
    }
    
    auto madsPack = std::make_unique<Colonize::MadsPack>(file);
    _terrainSprites = std::make_unique<Colonize::SpriteSheet>(*madsPack);
    
    // Pre-create textures for all terrain tiles
    _terrainTextures.clear();
    for (size_t i = 0; i < _terrainSprites->getSpriteCount(); ++i) {
        const auto& sprite = _terrainSprites->getSprite(i);
        SDL_Texture* tex = createTextureFromPixels(
            sprite.getPixels(),
            sprite.getWidth(),
            sprite.getHeight(),
            *_palette
        );
        _terrainTextures.push_back(tex);
    }
    
    std::cout << "Loaded " << _terrainTextures.size() << " terrain tiles from " << terrainPath << "\n";
}

void SDLViewer::loadPhysSprites() {
    std::string physPath = resolveAssetPath(PHYS_SPRITES);
    std::ifstream file(physPath, std::ios::binary);
    if (!file) {
        std::cerr << "Warning: Cannot open " << physPath << " - terrain features will not be rendered\n";
        return;
    }
    
    auto madsPack = std::make_unique<Colonize::MadsPack>(file);
    _physSprites = std::make_unique<Colonize::SpriteSheet>(*madsPack);
    
    // Use the sprite sheet's palette if it has one, otherwise use the global palette
    const Colonize::Palette& palette = _physSprites->hasPalette() ? _physSprites->getPalette() : *_palette;
    
    // Pre-create textures for all phys tiles with transparency (index 0 = transparent)
    _physTextures.clear();
    for (size_t i = 0; i < _physSprites->getSpriteCount(); ++i) {
        const auto& sprite = _physSprites->getSprite(i);
        SDL_Texture* tex = SDLUtil::createTextureFromIndexedPixels(
            _renderer, sprite.getPixels(), sprite.getWidth(), sprite.getHeight(), palette, 0, true, true
        );
        _physTextures.push_back(tex);
    }
    
    std::cout << "Loaded " << _physTextures.size() << " physical feature tiles from " << physPath << "\n";
    if (_physSprites->hasPalette()) {
        std::cout << " (using embedded palette)";
    }
    std::cout << "\n";
    
    // Create blend mask textures
    createBlendMasks();
}

void SDLViewer::createBlendMasks() {
    // Blend masks are at indices 104-107 (BlendNorth, BlendEast, BlendSouth, BlendWest)
    // We need to create special textures where the grayscale value becomes alpha
    
    if (!_physSprites || _physSprites->getSpriteCount() < 108) {
        std::cerr << "Warning: PHYS sprites don't have blend masks\n";
        return;
    }
    
    const Colonize::Palette& palette = _physSprites->hasPalette() ? _physSprites->getPalette() : *_palette;
    
    _blendMasks.clear();
    
    // Create 4 blend mask textures (N, E, S, W)
    for (int dir = 0; dir < 4; ++dir) {
        int spriteIdx = Colonize::PhysSpecial::BlendNorth + dir;  // 104, 105, 106, 107
        const auto& sprite = _physSprites->getSprite(spriteIdx);
        
        int width = sprite.getWidth();
        int height = sprite.getHeight();
        const auto& pixels = sprite.getPixels();
        
        SDL_Surface* surface = SDL_CreateRGBSurface(0, width, height, 32,
            0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000);
        
        if (!surface) {
            _blendMasks.push_back(nullptr);
            continue;
        }
        
        uint8_t* surfaceBytes = static_cast<uint8_t*>(surface->pixels);
        int pitch = surface->pitch;
        
        for (int y = 0; y < height; ++y) {
            uint32_t* row = reinterpret_cast<uint32_t*>(surfaceBytes + y * pitch);
            for (int x = 0; x < width; ++x) {
                size_t srcIdx = y * width + x;
                if (srcIdx >= pixels.size()) break;
                
                uint8_t paletteIdx = pixels[srcIdx];
                const auto& color = palette.getColor(paletteIdx);
                
                // Use the grayscale luminance as alpha
                // White (255,255,255) = fully opaque, Black (0,0,0) = fully transparent
                uint8_t alpha = (color.r + color.g + color.b) / 3;
                
                // Store white color with computed alpha (will be modulated by texture color)
                row[x] = 0xFF | (0xFF << 8) | (0xFF << 16) | (alpha << 24);
            }
        }
        
        SDL_Texture* tex = SDL_CreateTextureFromSurface(_renderer, surface);
        SDL_FreeSurface(surface);
        
        if (tex) {
            SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
        }
        _blendMasks.push_back(tex);
    }
    
    std::cout << "Created " << _blendMasks.size() << " blend masks\n";
}

int SDLViewer::getBaseTerrainType(uint8_t terrainByte) const {
    // Check for water first
    bool isWater = (terrainByte & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    if (isWater) return -1;  // Water tiles don't blend with land
    
    // Return base terrain type (0-7)
    return terrainByte & 0x07;
}

uint8_t SDLViewer::getTerrainAt(int x, int y) const {
    if (_saveGame) {
        if (x < 0 || x >= Colonize::MAP_WIDTH || y < 0 || y >= Colonize::MAP_HEIGHT) return 0xFF;
        auto tile = _saveGame->getTile(0, x, y);
        return tile.full;
    } else if (_map && _map->isValid()) {
        // For map files, x needs offset adjustment
        int mapX = x + 1;  // Account for edge column
        if (!_map->isValidCoord(mapX, y)) return 0xFF;
        return _map->getTile(mapX, y);
    }
    return 0xFF;
}

void SDLViewer::renderTerrainBlending(int x, int y, int scaledTileSize) {
    if (_blendMasks.size() < 4 || !_physSprites || !_terrainSprites) return;
    
    uint8_t centerTerrain = getTerrainAt(x, y);
    int centerType = getBaseTerrainType(centerTerrain);
    
    // Skip water tiles (they use shorelines, not blending)
    if (centerType < 0) return;
    
    // Get map height for tile index calculation
    int mapHeight = _saveGame ? Colonize::MAP_HEIGHT : (_map ? _map->getHeight() : 72);
    
    // Check each direction: North, East, South, West
    // Direction offsets: N=(0,-1), E=(1,0), S=(0,1), W=(-1,0)
    const int dx[] = {0, 1, 0, -1};
    const int dy[] = {-1, 0, 1, 0};
    
    const Colonize::Palette& palette = _physSprites->hasPalette() ? _physSprites->getPalette() : *_palette;
    const Colonize::Palette& terrainPalette = _terrainSprites->hasPalette() ? _terrainSprites->getPalette() : *_palette;
    
    SDL_Rect dstRect;
    dstRect.x = x * scaledTileSize - _scrollX;
    dstRect.y = y * scaledTileSize - _scrollY;
    dstRect.w = scaledTileSize;
    dstRect.h = scaledTileSize;
    
    for (int dir = 0; dir < 4; ++dir) {
        int nx = x + dx[dir];
        int ny = y + dy[dir];
        
        uint8_t neighborTerrain = getTerrainAt(nx, ny);
        int neighborType = getBaseTerrainType(neighborTerrain);
        
        // Skip if neighbor is water or same terrain type
        if (neighborType < 0 || neighborType == centerType) continue;
        
        // Get the neighbor's tile texture index
        int neighborTileIdx = getTileIndex(neighborTerrain, ny, mapHeight);
        if (neighborTileIdx < 0 || neighborTileIdx >= static_cast<int>(_terrainSprites->getSpriteCount())) continue;
        
        // Get blend mask sprite (indices 104-107)
        int maskSpriteIdx = Colonize::PhysSpecial::BlendNorth + dir;
        if (maskSpriteIdx >= static_cast<int>(_physSprites->getSpriteCount())) continue;
        
        const auto& maskSprite = _physSprites->getSprite(maskSpriteIdx);
        const auto& terrainSprite = _terrainSprites->getSprite(neighborTileIdx);
        const auto& maskPixels = maskSprite.getPixels();
        const auto& terrainPixels = terrainSprite.getPixels();
        
        int width = maskSprite.getWidth();
        int height = maskSprite.getHeight();
        
        // Create a surface with terrain pixels masked by blend mask alpha
        SDL_Surface* surface = SDL_CreateRGBSurface(0, width, height, 32,
            0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000);
        if (!surface) continue;
        
        uint8_t* surfaceBytes = static_cast<uint8_t*>(surface->pixels);
        int pitch = surface->pitch;
        
        for (int py = 0; py < height; ++py) {
            uint32_t* row = reinterpret_cast<uint32_t*>(surfaceBytes + py * pitch);
            for (int px = 0; px < width; ++px) {
                size_t idx = py * width + px;
                if (idx >= maskPixels.size() || idx >= terrainPixels.size()) break;
                
                // Blend masks use binary dithering:
                // - Index 255 (gray 129,129,129) = transparent (don't show neighbor)
                // - Index 0 (black) = opaque (show neighbor terrain)
                uint8_t maskIdx = maskPixels[idx];
                uint8_t alpha = (maskIdx == 0) ? 255 : 0;  // Black = opaque, anything else = transparent
                
                // Get terrain color
                uint8_t terrainIdx = terrainPixels[idx];
                const auto& terrainColor = terrainPalette.getColor(terrainIdx);
                
                // Combine: terrain RGB with mask-derived alpha
                row[px] = terrainColor.r | (terrainColor.g << 8) | (terrainColor.b << 16) | (alpha << 24);
            }
        }
        
        SDL_Texture* blendTex = SDL_CreateTextureFromSurface(_renderer, surface);
        SDL_FreeSurface(surface);
        
        if (blendTex) {
            SDL_SetTextureBlendMode(blendTex, SDL_BLENDMODE_BLEND);
            SDL_RenderCopy(_renderer, blendTex, nullptr, &dstRect);
            SDL_DestroyTexture(blendTex);
        }
    }
}

bool SDLViewer::hasFeatureAt(int x, int y, uint8_t featureMask) const {
    uint8_t tile = 0;
    
    if (_saveGame) {
        if (x < 0 || x >= Colonize::MAP_WIDTH || y < 0 || y >= Colonize::MAP_HEIGHT) return false;
        auto t = _saveGame->getTile(0, x, y);
        tile = t.full;
    } else if (_map) {
        if (!_map->isValidCoord(x, y)) return false;
        tile = _map->getTile(x, y);
    } else {
        return false;
    }
    
    // Check if it's water - water tiles don't have terrain features like mountains/hills
    // But rivers CAN exist on water tiles (river mouths)
    bool isWater = (tile & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    if (isWater && featureMask != Colonize::TerrainFeature::River) return false;
    
    // Special case for mountains: major rivers (0xC0) have the mountain bit set but aren't mountains
    if (featureMask == Colonize::TerrainFeature::Mountain) {
        bool isMajorRiver = (tile & Colonize::TerrainFeature::MajorRiver) == Colonize::TerrainFeature::MajorRiver;
        if (isMajorRiver) return false;
    }
    
    // Special case for hills: tiles with mountains shouldn't connect as hills
    // (mountains may have hills bit set but should only connect as mountains)
    if (featureMask == Colonize::TerrainFeature::Hills) {
        bool hasMountain = (tile & Colonize::TerrainFeature::Mountain) != 0;
        bool isMajorRiver = (tile & Colonize::TerrainFeature::MajorRiver) == Colonize::TerrainFeature::MajorRiver;
        if (hasMountain && !isMajorRiver) return false;
    }
    
    return (tile & featureMask) != 0;
}

std::vector<int> SDLViewer::getPhysSpriteIndices(int x, int y) const {
    std::vector<int> indices;
    
    uint8_t tile = 0;
    bool validCoord = false;
    
    if (_saveGame) {
        if (x >= 0 && x < Colonize::MAP_WIDTH && y >= 0 && y < Colonize::MAP_HEIGHT) {
            auto t = _saveGame->getTile(0, x, y);
            tile = t.full;
            validCoord = true;
        }
    } else if (_map && _map->isValidCoord(x, y)) {
        tile = _map->getTile(x, y);
        validCoord = true;
    }
    
    if (!validCoord) return indices;
    
    // Parse terrain info
    Colonize::TerrainInfo info;
    info.tileType = (tile & 0x07);
    info.hasLightForest = (tile & 0x08) != 0;
    info.hasHeavyForest = (tile & 0x10) != 0;
    info.isWater = (tile & 0x18) == 0x18;
    info.hasHills = (tile & 0x20) != 0;
    info.hasRiver = (tile & 0x40) != 0;
    info.hasMountain = (tile & 0x80) != 0;
    info.hasMajorRiver = (tile & 0xC0) == 0xC0;
    
    // Helper to check if a tile is water
    // Helper to check if a tile is land (not water)
    auto isLandAt = [this](int lx, int ly) -> bool {
        uint8_t ltile = 0;
        if (_saveGame) {
            if (lx < 0 || lx >= Colonize::MAP_WIDTH || ly < 0 || ly >= Colonize::MAP_HEIGHT) return false; // Out of bounds = water
            auto lt = _saveGame->getTile(0, lx, ly);
            ltile = lt.full;
        } else if (_map) {
            if (!_map->isValidCoord(lx, ly)) return false;
            ltile = _map->getTile(lx, ly);
        } else {
            return false;
        }
        return (ltile & 0x18) != 0x18;  // Not sea = land
    };
    
    // Shorelines are rendered separately (8x8 sprites at corners) - skip water tiles here
    if (info.isWater) {
        return indices;
    }
    
    // Helper to compute connection mask for a feature
    auto getConnections = [this](int cx, int cy, uint8_t featureMask) -> uint8_t {
        uint8_t connections = 0;
        if (hasFeatureAt(cx + 1, cy, featureMask)) connections |= Colonize::PhysConnection::East;
        if (hasFeatureAt(cx - 1, cy, featureMask)) connections |= Colonize::PhysConnection::West;
        if (hasFeatureAt(cx, cy + 1, featureMask)) connections |= Colonize::PhysConnection::South;
        if (hasFeatureAt(cx, cy - 1, featureMask)) connections |= Colonize::PhysConnection::North;
        return connections;
    };
    
    // Render order (bottom to top): Forests, Mountains/Hills, Rivers

    // 1. Forests (skip for desert+forest which uses cacti tile instead)
    bool isDesertWithForest = (info.tileType == 1) && info.hasForest();
    if (info.hasForest() && !isDesertWithForest) {
        // Check for forest connections - need to check both light and heavy forest
        // but exclude desert+cacti tiles (tile type 1 with forest) since they look different
        uint8_t connections = 0;
        auto hasForestAt = [this](int fx, int fy) -> bool {
            uint8_t ftile = 0;
            if (_saveGame) {
                if (fx < 0 || fx >= Colonize::MAP_WIDTH || fy < 0 || fy >= Colonize::MAP_HEIGHT) return false;
                auto ft = _saveGame->getTile(0, fx, fy);
                ftile = ft.full;
            } else if (_map) {
                if (!_map->isValidCoord(fx, fy)) return false;
                ftile = _map->getTile(fx, fy);
            } else {
                return false;
            }
            // Check for light forest (0x08) or heavy forest (0x10), but not water
            bool hasForest = ((ftile & 0x08) != 0 || (ftile & 0x10) != 0) && ((ftile & 0x18) != 0x18);
            // Exclude desert with cacti (tile type 1 with forest flag)
            bool isDesertCacti = (ftile & 0x07) == 1 && hasForest;
            return hasForest && !isDesertCacti;
        };
        if (hasForestAt(x + 1, y)) connections |= Colonize::PhysConnection::East;
        if (hasForestAt(x - 1, y)) connections |= Colonize::PhysConnection::West;
        if (hasForestAt(x, y + 1)) connections |= Colonize::PhysConnection::South;
        if (hasForestAt(x, y - 1)) connections |= Colonize::PhysConnection::North;
        indices.push_back(Colonize::PhysBase::Forest + connections);
    }
    
    // 2. Mountains (priority over hills)
    if (info.hasMountain && !info.hasMajorRiver) {
        uint8_t connections = getConnections(x, y, Colonize::TerrainFeature::Mountain);
        indices.push_back(Colonize::PhysBase::Mountain + connections);
    }
    // Hills
    else if (info.hasHills) {
        uint8_t connections = getConnections(x, y, Colonize::TerrainFeature::Hills);
        indices.push_back(Colonize::PhysBase::Hill + connections);
    }
    
    // 3. Rivers (rendered last, on top)
    if (info.hasMajorRiver) {
        // Major rivers use the first set (0-15)
        uint8_t connections = 0;
        // Check for major or minor river connections
        if (hasFeatureAt(x + 1, y, Colonize::TerrainFeature::River)) connections |= Colonize::PhysConnection::East;
        if (hasFeatureAt(x - 1, y, Colonize::TerrainFeature::River)) connections |= Colonize::PhysConnection::West;
        if (hasFeatureAt(x, y + 1, Colonize::TerrainFeature::River)) connections |= Colonize::PhysConnection::South;
        if (hasFeatureAt(x, y - 1, Colonize::TerrainFeature::River)) connections |= Colonize::PhysConnection::North;
        indices.push_back(Colonize::PhysBase::MajorRiver + connections);
    }
    else if (info.hasRiver) {
        // Small rivers use the second set (16-31)
        uint8_t connections = getConnections(x, y, Colonize::TerrainFeature::River);
        indices.push_back(Colonize::PhysBase::SmallRiver + connections);
    }
    
    return indices;
}

int SDLViewer::getResourceSpriteIndex(int x, int y) const {
    if (!_saveGame) return -1;
    
    // Get Layer 2 tile which contains resource info
    auto t2 = _saveGame->getTile(2, x, y);
    uint8_t val = t2.full;
    
    // Also get terrain to check if it's water
    auto t0 = _saveGame->getTile(0, x, y);
    bool isWater = (t0.full & 0x18) == 0x18;
    
    // Skip if it's fog of war, zero, or water tile
    if (val == 0 || (val & 0xF0) == 0xF0) return -1;
    
    int resourceType = -1;
    
    // Check for Lost City Rumour - only on LAND tiles with value 0x01
    // (0x01 on water is probably sea lane markers, not lost cities)
    if (val == 0x01 && !isWater) {
        resourceType = Colonize::PhysSpecial::LostCityRumour;  // Index 103
        return resourceType;
    }
    
    // Check for resources in 0x60-0x6F range only (only makes sense on land)
    if ((val & 0xF0) == 0x60 && !isWater) {
        int resIdx = (val & 0x0F);  // Extract resource index from low nibble
        
        // Map resource index to PHYS sprite index
        // NAMES.TXT order: 0=Depleted, 1=Oasis, 2=Wheat, 3=Cotton, 4=Tobacco,
        // 5=Sugar, 6=Minerals, 7=Fishery, 8=Beaver, 9=Game, 10=Timber, 11=Timber, 12=Silver, 13=Ore
        switch (resIdx) {
            case 1: resourceType = Colonize::PhysResource::Oasis; break;
            case 2: resourceType = Colonize::PhysResource::Wheat; break;
            case 3: resourceType = Colonize::PhysResource::Cotton; break;
            case 4: resourceType = Colonize::PhysResource::Tobacco; break;
            case 5: resourceType = Colonize::PhysResource::SugarCane; break;
            case 6: resourceType = Colonize::PhysResource::IronOre; break;      // Minerals
            case 7: resourceType = Colonize::PhysResource::Fishery; break;
            case 8: resourceType = Colonize::PhysResource::Fur; break;          // Beaver
            case 9: resourceType = Colonize::PhysResource::Deer; break;         // Game
            case 10: resourceType = Colonize::PhysResource::Pine; break;        // Prime Timber
            case 11: resourceType = Colonize::PhysResource::Pine; break;        // Prime Timber (duplicate)
            case 12: resourceType = Colonize::PhysResource::BigSilver; break;   // Silver
            case 13: resourceType = Colonize::PhysResource::SmallSilver; break; // Ore
            default: break;
        }
    }
    
    return resourceType;
}

void SDLViewer::renderShorelines(int x, int y, int scaledTileSize) {
    // Shorelines are rendered on WATER tiles that border land.
    // The shoreline sprites use masking:
    //   - Index 0 (black) = transparent, shows water beneath
    //   - Index 255 (gray) = sample from adjacent land tile's terrain texture
    //   - Other indices = actual colors (grass green, water blue)
    
    int dataX = _saveGame ? x : (x + 1);
    
    // Get tile info
    uint8_t tile = 0;
    bool validCoord = false;
    
    if (_saveGame) {
        if (dataX >= 0 && dataX < Colonize::MAP_WIDTH && y >= 0 && y < Colonize::MAP_HEIGHT) {
            auto t = _saveGame->getTile(0, dataX, y);
            tile = t.full;
            validCoord = true;
        }
    } else if (_map && _map->isValidCoord(dataX, y)) {
        tile = _map->getTile(dataX, y);
        validCoord = true;
    }
    
    if (!validCoord) return;
    
    int mapHeight = _saveGame ? Colonize::MAP_HEIGHT : _map->getHeight();
    
    // Only render shorelines on WATER tiles (but not arctic - first/last rows)
    bool isWater = (tile & 0x18) == 0x18;
    bool isArctic = (y == 0 || y == mapHeight - 1);
    if (!isWater || isArctic) return;
    
    // Check if this is a river mouth (water tile with river flags)
    bool hasRiver = (tile & 0x40) != 0;
    bool hasMajorRiver = (tile & 0xC0) == 0xC0;
    bool isRiverMouth = hasRiver || hasMajorRiver;
    
    // Helper to check if a land tile has a river coming from it
    auto hasRiverAt = [this](int rx, int ry) -> bool {
        uint8_t rtile = 0;
        if (_saveGame) {
            if (rx < 0 || rx >= Colonize::MAP_WIDTH || ry < 0 || ry >= Colonize::MAP_HEIGHT) return false;
            auto rt = _saveGame->getTile(0, rx, ry);
            rtile = rt.full;
        } else if (_map) {
            if (!_map->isValidCoord(rx, ry)) return false;
            rtile = _map->getTile(rx, ry);
        } else {
            return false;
        }
        // Must be land with river
        bool isLand = (rtile & 0x18) != 0x18;
        bool hasRiver = (rtile & 0x40) != 0 || (rtile & 0xC0) == 0xC0;
        return isLand && hasRiver;
    };
    
    // Helper to check if a tile is land and get its terrain byte
    // Arctic tiles (first/last row) are treated as land for shoreline purposes
    // Out of bounds Y (above/below map) is also arctic/land
    auto getLandTerrain = [this, mapHeight](int lx, int ly) -> std::pair<bool, uint8_t> {
        // Out of bounds Y = arctic = land
        if (ly < 0 || ly >= mapHeight) {
            return {true, 0};  // Treat as land (arctic)
        }
        
        uint8_t ltile = 0;
        if (_saveGame) {
            if (lx < 0 || lx >= Colonize::MAP_WIDTH) 
                return {false, 0};  // Out of bounds X = water (wrapping ocean)
            auto lt = _saveGame->getTile(0, lx, ly);
            ltile = lt.full;
        } else if (_map) {
            if (!_map->isValidCoord(lx, ly)) return {false, 0};
            ltile = _map->getTile(lx, ly);
        } else {
            return {false, 0};
        }
        // Arctic (first/last row) counts as land
        bool isArctic = (ly == 0 || ly == mapHeight - 1);
        bool isLand = isArctic || (ltile & 0x18) != 0x18;
        return {isLand, ltile};
    };
    
    // Check all 8 neighbors for land
    auto [landN, terrainN] = getLandTerrain(dataX, y - 1);
    auto [landS, terrainS] = getLandTerrain(dataX, y + 1);
    auto [landE, terrainE] = getLandTerrain(dataX + 1, y);
    auto [landW, terrainW] = getLandTerrain(dataX - 1, y);
    auto [landNE, terrainNE] = getLandTerrain(dataX + 1, y - 1);
    auto [landNW, terrainNW] = getLandTerrain(dataX - 1, y - 1);
    auto [landSE, terrainSE] = getLandTerrain(dataX + 1, y + 1);
    auto [landSW, terrainSW] = getLandTerrain(dataX - 1, y + 1);
    
    // Skip if no land neighbors
    if (!landN && !landS && !landE && !landW && !landNE && !landNW && !landSE && !landSW) return;
    
    // Calculate screen position
    int screenX = x * scaledTileSize - _scrollX;
    int screenY = y * scaledTileSize - _scrollY;
    int halfSize = scaledTileSize / 2;
    
    // Determine river mouth sprite to render AFTER shorelines (if this is a river mouth)
    int riverMouthSprite = -1;
    if (isRiverMouth) {
        // Find which cardinal direction has land with a river connecting to this water tile
        bool riverFromN = landN && hasRiverAt(dataX, y - 1);
        bool riverFromS = landS && hasRiverAt(dataX, y + 1);
        bool riverFromE = landE && hasRiverAt(dataX + 1, y);
        bool riverFromW = landW && hasRiverAt(dataX - 1, y);
        
        // Pick the appropriate river mouth sprite based on direction
        if (riverFromN) {
            riverMouthSprite = hasMajorRiver ? Colonize::PhysRiverMouth::BigNorth 
                                             : Colonize::PhysRiverMouth::SmallNorth;
        } else if (riverFromS) {
            riverMouthSprite = hasMajorRiver ? Colonize::PhysRiverMouth::BigSouth 
                                             : Colonize::PhysRiverMouth::SmallSouth;
        } else if (riverFromE) {
            riverMouthSprite = hasMajorRiver ? Colonize::PhysRiverMouth::BigEast 
                                             : Colonize::PhysRiverMouth::SmallEast;
        } else if (riverFromW) {
            riverMouthSprite = hasMajorRiver ? Colonize::PhysRiverMouth::BigWest 
                                             : Colonize::PhysRiverMouth::SmallWest;
        }
    }
    
    // Helper to render a full 16x16 cove tile with land texture masking
    // Gray (255) = sample from land, other colors are already rendered (including water)
    // Also applies blending mask if blendTerrain differs from landTerrain
    // blendDir: 0=North, 2=South
    auto renderCoveWithMask = [&](int spriteIdx, uint8_t landTerrain, int landY, 
                                   uint8_t blendTerrain, int blendY, int blendDir) -> bool {
        if (spriteIdx < 0 || !_physSprites || spriteIdx >= static_cast<int>(_physSprites->getSpriteCount())) return false;
        if (!_terrainSprites) return false;
        
        int landTileIdx = getTileIndex(landTerrain, landY, mapHeight);
        if (landTileIdx < 0 || landTileIdx >= static_cast<int>(_terrainSprites->getSpriteCount())) return false;
        
        const auto& coveSprite = _physSprites->getSprite(spriteIdx);
        const auto& covePixels = coveSprite.getPixels();
        int spriteW = coveSprite.getWidth();
        int spriteH = coveSprite.getHeight();
        const auto& physPalette = _physSprites->getPalette();
        
        const auto& landSprite = _terrainSprites->getSprite(landTileIdx);
        const auto& landPixels = landSprite.getPixels();
        int landW = landSprite.getWidth();
        int landH = landSprite.getHeight();
        
        // Check if we need blending with N/S terrain
        int landType = getBaseTerrainType(landTerrain);
        int blendType = getBaseTerrainType(blendTerrain);
        bool needsBlend = (landType >= 0 && blendType >= 0 && landType != blendType);
        
        // Get blend terrain sprite if needed
        const std::vector<uint8_t>* blendTerrainPixels = nullptr;
        const std::vector<uint8_t>* blendMaskPixels = nullptr;
        if (needsBlend) {
            int blendTileIdx = getTileIndex(blendTerrain, blendY, mapHeight);
            if (blendTileIdx >= 0 && blendTileIdx < static_cast<int>(_terrainSprites->getSpriteCount())) {
                blendTerrainPixels = &_terrainSprites->getSprite(blendTileIdx).getPixels();
            }
            // Get blend mask (104=N, 106=S)
            int maskSpriteIdx = Colonize::PhysSpecial::BlendNorth + blendDir;
            if (maskSpriteIdx < static_cast<int>(_physSprites->getSpriteCount())) {
                blendMaskPixels = &_physSprites->getSprite(maskSpriteIdx).getPixels();
            }
            if (!blendTerrainPixels || !blendMaskPixels) needsBlend = false;
        }
        
        SDL_Surface* surface = SDL_CreateRGBSurface(0, spriteW, spriteH, 32,
            0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000);
        if (!surface) return false;
        
        uint8_t* surfaceBytes = static_cast<uint8_t*>(surface->pixels);
        int pitch = surface->pitch;
        
        for (int py = 0; py < spriteH; ++py) {
            uint32_t* row = reinterpret_cast<uint32_t*>(surfaceBytes + py * pitch);
            for (int px = 0; px < spriteW; ++px) {
                uint8_t palIdx = covePixels[py * spriteW + px];
                
                if (palIdx == 255) {
                    // Gray mask - sample from land terrain texture
                    int sampleX = px < landW ? px : landW - 1;
                    int sampleY = py < landH ? py : landH - 1;
                    size_t sampleIdx = sampleY * landW + sampleX;
                    
                    uint8_t landPalIdx = landPixels[sampleIdx];
                    auto [r, g, b] = _palette->getColor(landPalIdx);
                    
                    // Apply blending if needed
                    if (needsBlend && sampleIdx < blendMaskPixels->size() && sampleIdx < blendTerrainPixels->size()) {
                        uint8_t maskIdx = (*blendMaskPixels)[sampleIdx];
                        if (maskIdx == 0) {  // Black = show blend terrain
                            uint8_t blendPalIdx = (*blendTerrainPixels)[sampleIdx];
                            auto blendColor = _palette->getColor(blendPalIdx);
                            r = blendColor.r;
                            g = blendColor.g;
                            b = blendColor.b;
                        }
                    }
                    
                    row[px] = r | (g << 8) | (b << 16) | (0xFF << 24);
                } else {
                    // Regular color (including water - no transparency)
                    auto [r, g, b] = physPalette.getColor(palIdx);
                    row[px] = r | (g << 8) | (b << 16) | (0xFF << 24);
                }
            }
        }
        
        SDL_Texture* tex = SDL_CreateTextureFromSurface(_renderer, surface);
        SDL_FreeSurface(surface);
        
        if (tex) {
            SDL_Rect dstRect = { screenX, screenY, scaledTileSize, scaledTileSize };
            SDL_RenderCopy(_renderer, tex, nullptr, &dstRect);
            SDL_DestroyTexture(tex);
        }
        return true;
    };
    
    // Check for cove patterns: water tile with land on two adjacent cardinals + the diagonal between them
    // These use full 16x16 tiles (150-153) with built-in water colors
    // Only apply if the OPPOSITE cardinal directions are water (to avoid overlapping patterns)
    // Use terrain texture from the WEST land when connecting west, EAST land when connecting east
    // Apply blending with N/S terrain if different
    bool renderedCove = false;
    if (landN && landNW && landW && !landS && !landE) {
        // Land on N, NW, W - water pocket in SE corner - use W terrain, blend with N
        renderCoveWithMask(Colonize::PhysMisc::CoveSE, terrainW, y, terrainN, y - 1, 0);
        renderedCove = true;
    }
    else if (landN && landNE && landE && !landS && !landW) {
        // Land on N, NE, E - water pocket in SW corner - use E terrain, blend with N
        renderCoveWithMask(Colonize::PhysMisc::CoveSW, terrainE, y, terrainN, y - 1, 0);
        renderedCove = true;
    }
    else if (landS && landSW && landW && !landN && !landE) {
        // Land on S, SW, W - water pocket in NE corner - use W terrain, blend with S
        renderCoveWithMask(Colonize::PhysMisc::CoveNE, terrainW, y, terrainS, y + 1, 2);
        renderedCove = true;
    }
    else if (landS && landSE && landE && !landN && !landW) {
        // Land on S, SE, E - water pocket in NW corner - use E terrain, blend with S
        renderCoveWithMask(Colonize::PhysMisc::CoveNW, terrainE, y, terrainS, y + 1, 2);
        renderedCove = true;
    }
    
    // If we rendered a cove, skip 8x8 shoreline rendering but still render river mouth on top
    if (renderedCove) {
        // Render river mouth sprite on top of cove if applicable
        if (riverMouthSprite >= 0 && riverMouthSprite < static_cast<int>(_physTextures.size()) && 
            _physTextures[riverMouthSprite]) {
            SDL_Rect dstRect = { screenX, screenY, scaledTileSize, scaledTileSize };
            SDL_RenderCopy(_renderer, _physTextures[riverMouthSprite], nullptr, &dstRect);
        }
        return;
    }
    
    // Helper to render an 8x8 shoreline sprite with land texture masking
    auto renderCornerWithMask = [&](int spriteIdx, int cornerX, int cornerY, uint8_t landTerrain, int landY) {
        if (spriteIdx < 0 || !_physSprites || spriteIdx >= static_cast<int>(_physSprites->getSpriteCount())) return;
        if (!_terrainSprites) return;
        
        // Get the land tile's terrain texture index
        int landTileIdx = getTileIndex(landTerrain, landY, mapHeight);
        if (landTileIdx < 0 || landTileIdx >= static_cast<int>(_terrainSprites->getSpriteCount())) {
            // Fallback: just render the sprite normally if no land texture
            if (spriteIdx < static_cast<int>(_physTextures.size()) && _physTextures[spriteIdx]) {
                SDL_Rect dstRect = { screenX + cornerX, screenY + cornerY, halfSize, halfSize };
                SDL_RenderCopy(_renderer, _physTextures[spriteIdx], nullptr, &dstRect);
            }
            return;
        }
        
        // Get the shoreline sprite data
        const auto& shoreSprite = _physSprites->getSprite(spriteIdx);
        const auto& shorePixels = shoreSprite.getPixels();
        int spriteW = shoreSprite.getWidth();
        int spriteH = shoreSprite.getHeight();
        const auto& physPalette = _physSprites->getPalette();
        
        // Get the land terrain sprite data for sampling
        const auto& landSprite = _terrainSprites->getSprite(landTileIdx);
        const auto& landPixels = landSprite.getPixels();
        int landW = landSprite.getWidth();
        int landH = landSprite.getHeight();
        
        // Create a temporary surface for the masked result
        SDL_Surface* surface = SDL_CreateRGBSurface(0, spriteW, spriteH, 32,
            0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000);
        if (!surface) return;
        
        uint8_t* surfaceBytes = static_cast<uint8_t*>(surface->pixels);
        int pitch = surface->pitch;
        
        // Determine which 8x8 region of the 16x16 land tile to sample from
        // based on which corner of the water tile we're rendering
        // cornerX/cornerY are: (0,0)=NW, (halfSize,0)=NE, (0,halfSize)=SW, (halfSize,halfSize)=SE
        // For NW corner of water tile, sample from SE corner of land tile (if land is to NW)
        // But actually we need to sample based on WHERE the land is relative to water
        int landOffsetX = 0;
        int landOffsetY = 0;
        
        // The shoreline is on a water tile. The land tile is adjacent.
        // We sample from the part of the land tile that's closest to this water tile.
        // cornerX/Y tells us which corner of the water tile.
        // If corner is NW (0,0), land could be N, W, or NW - sample from bottom/right of land tile
        if (cornerX == 0 && cornerY == 0) {
            // NW corner - land is likely N or W, sample from SE part of land tile
            landOffsetX = 8;
            landOffsetY = 8;
        } else if (cornerX == halfSize && cornerY == 0) {
            // NE corner - land is likely N or E, sample from SW part of land tile
            landOffsetX = 0;
            landOffsetY = 8;
        } else if (cornerX == 0 && cornerY == halfSize) {
            // SW corner - land is likely S or W, sample from NE part of land tile
            landOffsetX = 8;
            landOffsetY = 0;
        } else {
            // SE corner - land is likely S or E, sample from NW part of land tile
            landOffsetX = 0;
            landOffsetY = 0;
        }
        
        for (int py = 0; py < spriteH; ++py) {
            uint32_t* row = reinterpret_cast<uint32_t*>(surfaceBytes + py * pitch);
            for (int px = 0; px < spriteW; ++px) {
                uint8_t palIdx = shorePixels[py * spriteW + px];
                
                if (palIdx == 0) {
                    // Transparent - show water beneath
                    row[px] = 0;
                } else if (palIdx == 255) {
                    // Gray mask - sample from land terrain texture at corresponding position
                    int sampleX = landOffsetX + px;
                    int sampleY = landOffsetY + py;
                    if (sampleX >= landW) sampleX = landW - 1;
                    if (sampleY >= landH) sampleY = landH - 1;
                    
                    uint8_t landPalIdx = landPixels[sampleY * landW + sampleX];
                    auto [r, g, b] = _palette->getColor(landPalIdx);
                    row[px] = r | (g << 8) | (b << 16) | (0xFF << 24);
                } else {
                    // Regular color from shoreline palette
                    auto [r, g, b] = physPalette.getColor(palIdx);
                    row[px] = r | (g << 8) | (b << 16) | (0xFF << 24);
                }
            }
        }
        
        SDL_Texture* tex = SDL_CreateTextureFromSurface(_renderer, surface);
        SDL_FreeSurface(surface);
        
        if (tex) {
            SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
            SDL_Rect dstRect = { screenX + cornerX, screenY + cornerY, halfSize, halfSize };
            SDL_RenderCopy(_renderer, tex, nullptr, &dstRect);
            SDL_DestroyTexture(tex);
        }
    };
    
    // Simple helper for rendering without mask (when we have the pre-made texture)
    auto renderCorner = [&](int spriteIdx, int cornerX, int cornerY) {
        if (spriteIdx < 0 || spriteIdx >= static_cast<int>(_physTextures.size()) || !_physTextures[spriteIdx]) return;
        SDL_Rect dstRect = { screenX + cornerX, screenY + cornerY, halfSize, halfSize };
        SDL_RenderCopy(_renderer, _physTextures[spriteIdx], nullptr, &dstRect);
    };
    
    // Shoreline sprite selection:
    // For a WATER tile with land neighbors, we draw shoreline sprites showing land extending into water.
    //
    // Sprites 112-115 (Extend): Show grass extending from one cardinal direction
    //   112: Grass on left (land to W)
    //   113: Grass on top (land to N)  
    //   114: Grass on right (land to E)
    //   115: Grass on bottom (land to S)
    //
    // Sprites 116-119 (Corner): Small water corners when land is only diagonal
    // Sprites 128-131 (Inner): Grass fills corner when land on two adjacent cardinals
    
    // NW corner (top-left 8x8) of water tile
    {
        int sprite = -1;
        uint8_t landTerrain = 0;
        int landY = y;
        
        if (landN && landW) {
            // Land on both N and W - inner corner, grass fills from both directions
            sprite = Colonize::PhysShoreline::InnerSE;  // 128
            landTerrain = terrainN;  // Use north land's terrain
            landY = y - 1;
        } else if (landN) {
            sprite = Colonize::PhysShoreline::ExtendSouth;  // 113 - grass from N
            landTerrain = terrainN;
            landY = y - 1;
        } else if (landW) {
            sprite = Colonize::PhysShoreline::ExtendEast;  // 112 - grass from W
            landTerrain = terrainW;
            landY = y;
        } else if (landNW) {
            // Only diagonal - small corner sprite
            sprite = Colonize::PhysShoreline::CornerSE;  // 116
            landTerrain = terrainNW;
            landY = y - 1;
        }
        if (sprite >= 0) renderCornerWithMask(sprite, 0, 0, landTerrain, landY);
    }
    
    // NE corner (top-right 8x8) of water tile
    {
        int sprite = -1;
        uint8_t landTerrain = 0;
        int landY = y;
        
        if (landN && landE) {
            sprite = Colonize::PhysShoreline::InnerSW;  // 129
            landTerrain = terrainN;
            landY = y - 1;
        } else if (landN) {
            sprite = Colonize::PhysShoreline::ExtendSouth;  // 113
            landTerrain = terrainN;
            landY = y - 1;
        } else if (landE) {
            sprite = Colonize::PhysShoreline::ExtendWest;  // 114
            landTerrain = terrainE;
            landY = y;
        } else if (landNE) {
            sprite = Colonize::PhysShoreline::CornerSW;  // 117
            landTerrain = terrainNE;
            landY = y - 1;
        }
        if (sprite >= 0) renderCornerWithMask(sprite, halfSize, 0, landTerrain, landY);
    }
    
    // SW corner (bottom-left 8x8) of water tile
    {
        int sprite = -1;
        uint8_t landTerrain = 0;
        int landY = y;
        
        if (landS && landW) {
            sprite = Colonize::PhysShoreline::InnerNE;  // 131
            landTerrain = terrainS;
            landY = y + 1;
        } else if (landS) {
            sprite = Colonize::PhysShoreline::ExtendNorth;  // 115
            landTerrain = terrainS;
            landY = y + 1;
        } else if (landW) {
            sprite = Colonize::PhysShoreline::ExtendEast;  // 112
            landTerrain = terrainW;
            landY = y;
        } else if (landSW) {
            sprite = Colonize::PhysShoreline::CornerNE;  // 119
            landTerrain = terrainSW;
            landY = y + 1;
        }
        if (sprite >= 0) renderCornerWithMask(sprite, 0, halfSize, landTerrain, landY);
    }
    
    // SE corner (bottom-right 8x8) of water tile
    {
        int sprite = -1;
        uint8_t landTerrain = 0;
        int landY = y;
        
        if (landS && landE) {
            sprite = Colonize::PhysShoreline::InnerNW;  // 130
            landTerrain = terrainS;
            landY = y + 1;
        } else if (landS) {
            sprite = Colonize::PhysShoreline::ExtendNorth;  // 115
            landTerrain = terrainS;
            landY = y + 1;
        } else if (landE) {
            sprite = Colonize::PhysShoreline::ExtendWest;  // 114
            landTerrain = terrainE;
            landY = y;
        } else if (landSE) {
            sprite = Colonize::PhysShoreline::CornerNW;  // 118
            landTerrain = terrainSE;
            landY = y + 1;
        }
        if (sprite >= 0) renderCornerWithMask(sprite, halfSize, halfSize, landTerrain, landY);
    }
    
    // Render river mouth sprite on top of shorelines
    if (riverMouthSprite >= 0 && riverMouthSprite < static_cast<int>(_physTextures.size()) && 
        _physTextures[riverMouthSprite]) {
        SDL_Rect dstRect = { screenX, screenY, scaledTileSize, scaledTileSize };
        SDL_RenderCopy(_renderer, _physTextures[riverMouthSprite], nullptr, &dstRect);
    }
}

void SDLViewer::exportMapToBMP(const std::string& filename) {
    if (!_map && !_saveGame) return;
    
    // Get map dimensions
    int mapWidth = _saveGame ? Colonize::MAP_WIDTH : _map->getWidth();
    int mapHeight = _saveGame ? Colonize::MAP_HEIGHT : _map->getHeight();
    int tileSize = 16;  // Export at 1:1 scale
    
    int imageWidth = mapWidth * tileSize;
    int imageHeight = mapHeight * tileSize;
    
    // Create a render target texture
    SDL_Texture* renderTarget = SDL_CreateTexture(_renderer, SDL_PIXELFORMAT_RGBA8888,
                                                   SDL_TEXTUREACCESS_TARGET,
                                                   imageWidth, imageHeight);
    if (!renderTarget) {
        std::cerr << "Failed to create render target: " << SDL_GetError() << std::endl;
        return;
    }
    
    // Save current state
    int savedScrollX = _scrollX;
    int savedScrollY = _scrollY;
    int savedZoom = _zoomLevel;
    
    // Set up for export
    _scrollX = 0;
    _scrollY = 0;
    _zoomLevel = 1;
    
    // Set render target
    SDL_SetRenderTarget(_renderer, renderTarget);
    SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
    SDL_RenderClear(_renderer);
    
    // Render the entire map
    int scaledTileSize = tileSize * _zoomLevel;
    
    // Adjust x offset for Map files (they start at column 1, not 0)
    int xOffset = _saveGame ? 0 : -1;
    
    for (int y = 0; y < mapHeight; ++y) {
        for (int x = 0; x < mapWidth; ++x) {
            // Get tile
            uint8_t tile = 0;
            if (_saveGame) {
                auto t = _saveGame->getTile(0, x, y);
                tile = t.full;
            } else if (_map->isValidCoord(x + 1, y)) {
                tile = _map->getTile(x + 1, y);
            }
            
            // Get tile index and render base terrain
            int tileIdx = getTileIndex(tile, y, mapHeight);
            if (tileIdx >= 0 && tileIdx < static_cast<int>(_terrainTextures.size()) && _terrainTextures[tileIdx]) {
                SDL_Rect dstRect = { (x - xOffset) * scaledTileSize, y * scaledTileSize, scaledTileSize, scaledTileSize };
                SDL_RenderCopy(_renderer, _terrainTextures[tileIdx], nullptr, &dstRect);
            }
            
            // Render terrain blending
            renderTerrainBlending(x - xOffset, y, scaledTileSize);
            
            // Render shorelines
            renderShorelines(x - xOffset, y, scaledTileSize);
            
            // Render terrain features
            auto indices = getPhysSpriteIndices(x - xOffset, y);
            for (int idx : indices) {
                if (idx >= 0 && idx < static_cast<int>(_physTextures.size()) && _physTextures[idx]) {
                    SDL_Rect dstRect = { (x - xOffset) * scaledTileSize, y * scaledTileSize, scaledTileSize, scaledTileSize };
                    SDL_RenderCopy(_renderer, _physTextures[idx], nullptr, &dstRect);
                }
            }
            
            // Render resources
            int resourceIdx = getResourceSpriteIndex(x - xOffset, y);
            if (resourceIdx >= 0 && resourceIdx < static_cast<int>(_physTextures.size()) && _physTextures[resourceIdx]) {
                SDL_Rect dstRect = { (x - xOffset) * scaledTileSize, y * scaledTileSize, scaledTileSize, scaledTileSize };
                SDL_RenderCopy(_renderer, _physTextures[resourceIdx], nullptr, &dstRect);
            }
        }
    }
    
    // Create surface to hold the pixels (32-bit ARGB)
    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, imageWidth, imageHeight, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!surface) {
        std::cerr << "Failed to create surface: " << SDL_GetError() << std::endl;
        SDL_SetRenderTarget(_renderer, nullptr);
        SDL_DestroyTexture(renderTarget);
        _scrollX = savedScrollX;
        _scrollY = savedScrollY;
        _zoomLevel = savedZoom;
        return;
    }
    
    // Read pixels from render target (while still set as target)
    if (SDL_RenderReadPixels(_renderer, nullptr, SDL_PIXELFORMAT_ARGB8888,
                             surface->pixels, surface->pitch) != 0) {
        std::cerr << "Failed to read pixels: " << SDL_GetError() << std::endl;
        SDL_FreeSurface(surface);
        SDL_SetRenderTarget(_renderer, nullptr);
        SDL_DestroyTexture(renderTarget);
        _scrollX = savedScrollX;
        _scrollY = savedScrollY;
        _zoomLevel = savedZoom;
        return;
    }
    
    // Reset render target
    SDL_SetRenderTarget(_renderer, nullptr);
    
    // Convert ARGB to RGBA for stb_image_write
    uint32_t* pixels = static_cast<uint32_t*>(surface->pixels);
    std::vector<uint8_t> rgbaPixels(imageWidth * imageHeight * 4);
    for (int i = 0; i < imageWidth * imageHeight; ++i) {
        uint32_t p = pixels[i];
        rgbaPixels[i * 4 + 0] = (p >> 16) & 0xFF;  // R
        rgbaPixels[i * 4 + 1] = (p >> 8) & 0xFF;   // G
        rgbaPixels[i * 4 + 2] = (p >> 0) & 0xFF;   // B
        rgbaPixels[i * 4 + 3] = 255;               // A
    }
    
    // Save as PNG
    if (stbi_write_png(filename.c_str(), imageWidth, imageHeight, 4, rgbaPixels.data(), imageWidth * 4) == 0) {
        std::cerr << "Failed to save PNG" << std::endl;
    } else {
        std::cout << "Exported map to " << filename << " (" << imageWidth << "x" << imageHeight << ")" << std::endl;
    }
    
    // Cleanup
    SDL_FreeSurface(surface);
    SDL_DestroyTexture(renderTarget);
    
    // Restore state
    _scrollX = savedScrollX;
    _scrollY = savedScrollY;
    _zoomLevel = savedZoom;
}

int SDLViewer::getTileIndex(uint8_t terrainByte, int y, int mapHeight) const {
    // Based on the C# logic from Form1.cs:
    // baseTile = tile & 7 (terrain type 0-7)
    // if SEA flag (0x18): baseTile += 9
    // if baseTile == 1 (desert) and has forest: baseTile = 8 (cacti)
    // if first or last row: baseTile = 9 (arctic)
    
    int baseTile = terrainByte & 0x07;
    
    // Check for sea (0x18 flag)
    bool isSea = (terrainByte & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    
    if (isSea) {
        baseTile += 9;
    }
    
    // Special case: desert with forest becomes cacti (tile 8)
    if (baseTile == 1) {
        bool hasForest = (terrainByte & Colonize::TerrainFeature::LightForest) ||
                        (terrainByte & Colonize::TerrainFeature::HeavyForest);
        if (hasForest) {
            baseTile = 8;
        }
    }
    
    // First and last rows are arctic (tile 9)
    if (y == 0 || y == mapHeight - 1) {
        baseTile = 9;
    }
    
    // Clamp to available tiles
    if (baseTile >= static_cast<int>(_terrainTextures.size())) {
        baseTile = 0;
    }
    
    return baseTile;
}

void SDLViewer::handleMapEvent(const SDL_Event& event) {
    const int scrollSpeed = 16;
    
    switch (event.type) {
        case SDL_QUIT:
            _running = false;
            break;
        case SDL_MOUSEWHEEL:
            if (event.wheel.y > 0) {
                _zoomLevel = std::min(_zoomLevel + 1, 8);
            } else if (event.wheel.y < 0) {
                _zoomLevel = std::max(_zoomLevel - 1, 1);
            }
            break;
        case SDL_KEYDOWN:
            switch (event.key.keysym.sym) {
                case SDLK_ESCAPE:
                    _running = false;
                    break;
                case SDLK_LEFT:
                case SDLK_a:
                    _scrollX -= scrollSpeed;
                    break;
                case SDLK_RIGHT:
                case SDLK_d:
                    _scrollX += scrollSpeed;
                    break;
                case SDLK_UP:
                case SDLK_w:
                    _scrollY -= scrollSpeed;
                    break;
                case SDLK_DOWN:
                case SDLK_s:
                    _scrollY += scrollSpeed;
                    break;
                case SDLK_HOME:
                    _scrollX = 0;
                    _scrollY = 0;
                    break;
                case SDLK_PLUS:
                case SDLK_EQUALS:
                case SDLK_KP_PLUS:
                    _zoomLevel = std::min(_zoomLevel + 1, 8);
                    break;
                case SDLK_MINUS:
                case SDLK_KP_MINUS:
                    _zoomLevel = std::max(_zoomLevel - 1, 1);
                    break;
                case SDLK_1: _zoomLevel = 1; break;
                case SDLK_2: _zoomLevel = 2; break;
                case SDLK_3: _zoomLevel = 3; break;
                case SDLK_4: _zoomLevel = 4; break;
                case SDLK_5: _zoomLevel = 5; break;
                case SDLK_t:
                    _showOverlay = !_showOverlay;
                    break;
                case SDLK_f:
                    _showFeatures = !_showFeatures;
                    std::cout << "Terrain features: " << (_showFeatures ? "ON" : "OFF") << "\n";
                    break;
                case SDLK_r:
                    _showResources = !_showResources;
                    std::cout << "Resources: " << (_showResources ? "ON" : "OFF") << "\n";
                    break;
            }
            break;
    }
    
    // Clamp scroll position
    int mapWidth = 0, mapHeight = 0;
    if (_saveGame) {
        mapWidth = Colonize::MAP_WIDTH;
        mapHeight = Colonize::MAP_HEIGHT;
    } else if (_map && _map->isValid()) {
        mapWidth = _map->getWidth() - 2;  // Exclude edge columns
        mapHeight = _map->getHeight();
    }
    
    if (mapWidth > 0 && mapHeight > 0) {
        int windowWidth, windowHeight;
        SDL_GetWindowSize(_window, &windowWidth, &windowHeight);
        
        int scaledTileSize = TILE_SIZE * _zoomLevel;
        int mapPixelWidth = mapWidth * scaledTileSize;
        int mapPixelHeight = mapHeight * scaledTileSize;
        
        int maxScrollX = std::max(0, mapPixelWidth - windowWidth);
        int maxScrollY = std::max(0, mapPixelHeight - windowHeight);
        
        _scrollX = std::max(0, std::min(_scrollX, maxScrollX));
        _scrollY = std::max(0, std::min(_scrollY, maxScrollY));
    }
}

void SDLViewer::renderMap() {
    // Get dimensions from SaveGame or Map
    int mapWidth = 0, mapHeight = 0;
    if (_saveGame) {
        mapWidth = Colonize::MAP_WIDTH;
        mapHeight = Colonize::MAP_HEIGHT;
    } else if (_map && _map->isValid()) {
        mapWidth = _map->getWidth() - 2;  // Exclude edge columns for .MP files
        mapHeight = _map->getHeight();
    }
    
    if (mapWidth == 0 || mapHeight == 0) return;
    
    int windowWidth, windowHeight;
    SDL_GetWindowSize(_window, &windowWidth, &windowHeight);
    
    int scaledTileSize = TILE_SIZE * _zoomLevel;
    
    // Clear screen
    SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
    SDL_RenderClear(_renderer);
    
    // Calculate visible tile range
    int startTileX = _scrollX / scaledTileSize;
    int startTileY = _scrollY / scaledTileSize;
    int endTileX = std::min(startTileX + (windowWidth / scaledTileSize) + 2, mapWidth);
    int endTileY = std::min(startTileY + (windowHeight / scaledTileSize) + 2, mapHeight);
    
    // Render visible tiles - base terrain
    for (int y = startTileY; y < endTileY; ++y) {
        for (int x = startTileX; x < endTileX; ++x) {
            uint8_t terrainByte = 0;
            int actualMapHeight = mapHeight;
            
            if (_saveGame) {
                // Get terrain from SaveGame layer 0
                auto tile = _saveGame->getTile(0, x, y);
                terrainByte = tile.full;
            } else if (_map && _map->isValid()) {
                // Get terrain from Map (offset by 1 for edge column)
                terrainByte = _map->getTile(x + 1, y);
                actualMapHeight = _map->getHeight();
            }
            
            int tileIndex = getTileIndex(terrainByte, y, actualMapHeight);
            
            if (tileIndex >= 0 && tileIndex < static_cast<int>(_terrainTextures.size())) {
                SDL_Rect dstRect;
                dstRect.x = x * scaledTileSize - _scrollX;
                dstRect.y = y * scaledTileSize - _scrollY;
                dstRect.w = scaledTileSize;
                dstRect.h = scaledTileSize;
                
                SDL_RenderCopy(_renderer, _terrainTextures[tileIndex], nullptr, &dstRect);
            }
        }
    }
    
    // Render terrain blending between different terrain types
    for (int y = startTileY; y < endTileY; ++y) {
        for (int x = startTileX; x < endTileX; ++x) {
            renderTerrainBlending(x, y, scaledTileSize);
        }
    }
    
    // Render shorelines on land tiles (8x8 sprites at tile corners)
    if (_showFeatures && !_physTextures.empty()) {
        for (int y = startTileY; y < endTileY; ++y) {
            for (int x = startTileX; x < endTileX; ++x) {
                // For shorelines, x is both the screen position and data lookup position
                // (SaveGame has no offset, Map has offset handled inside renderShorelines)
                renderShorelines(x, y, scaledTileSize);
            }
        }
    }
    
    // Render terrain feature overlays (mountains, hills, rivers, forests)
    if (_showFeatures && !_physTextures.empty()) {
        for (int y = startTileY; y < endTileY; ++y) {
            for (int x = startTileX; x < endTileX; ++x) {
                // Use the appropriate x offset for the getPhysSpriteIndices lookup
                int lookupX = _saveGame ? x : (x + 1);
                std::vector<int> physIndices = getPhysSpriteIndices(lookupX, y);
                
                for (int physIdx : physIndices) {
                    if (physIdx >= 0 && physIdx < static_cast<int>(_physTextures.size()) && _physTextures[physIdx]) {
                        SDL_Rect dstRect;
                        dstRect.x = x * scaledTileSize - _scrollX;
                        dstRect.y = y * scaledTileSize - _scrollY;
                        dstRect.w = scaledTileSize;
                        dstRect.h = scaledTileSize;
                        
                        SDL_RenderCopy(_renderer, _physTextures[physIdx], nullptr, &dstRect);
                    }
                }
            }
        }
    }
    
    // Render resource overlays (only for SaveGame files)
    if (_showResources && _saveGame && !_physTextures.empty()) {
        for (int y = startTileY; y < endTileY; ++y) {
            for (int x = startTileX; x < endTileX; ++x) {
                int resourceIdx = getResourceSpriteIndex(x, y);
                
                if (resourceIdx >= 0 && resourceIdx < static_cast<int>(_physTextures.size()) && _physTextures[resourceIdx]) {
                    SDL_Rect dstRect;
                    dstRect.x = x * scaledTileSize - _scrollX;
                    dstRect.y = y * scaledTileSize - _scrollY;
                    dstRect.w = scaledTileSize;
                    dstRect.h = scaledTileSize;
                    
                    SDL_RenderCopy(_renderer, _physTextures[resourceIdx], nullptr, &dstRect);
                }
            }
        }
    }
    
    // Render overlay
    if (_showOverlay) {
        // Calculate current tile under center
        int centerTileX = (_scrollX + windowWidth / 2) / scaledTileSize;
        int centerTileY = (_scrollY + windowHeight / 2) / scaledTileSize;
        
        std::string info = std::to_string(centerTileX) + "," + std::to_string(centerTileY);
        renderText(info, windowWidth - 10, 10, true);
    }
    
    // Draw info text
    std::string info;
    if (_saveGame) {
        info = "SaveGame: " + std::to_string(mapWidth) + "x" + std::to_string(mapHeight);
    } else {
        info = "Map: " + std::to_string(mapWidth) + "x" + std::to_string(mapHeight);
    }
    info += " | Zoom: " + std::to_string(_zoomLevel) + "x" +
            " | Features: " + (_showFeatures ? "ON" : "OFF") +
            (_saveGame ? (" | Resources: " + std::string(_showResources ? "ON" : "OFF")) : "") +
            " | +/-: zoom, WASD: scroll, F: features" + 
            (_saveGame ? ", R: resources" : "") + ", T: overlay, ESC: quit";
    SDL_SetWindowTitle(_window, info.c_str());
    
    SDL_RenderPresent(_renderer);
}

void SDLViewer::viewMap(const std::string& mapFilePath) {
    _running = true;
    _scrollX = 0;
    _scrollY = 0;
    _zoomLevel = 2;  // Start at 2x for maps
    _showOverlay = true;
    _showFeatures = true;
    _showResources = true;
    
    // Load terrain sprites
    loadTerrainSprites();
    
    // Load physical feature sprites (mountains, hills, rivers, forests)
    loadPhysSprites();
    
    // Check if this is a .SAV file or .MP file
    std::string ext = std::filesystem::path(mapFilePath).extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
    
    if (ext == ".SAV") {
        // Load as save game
        _saveGame = std::make_unique<Colonize::SaveGame>();
        if (!_saveGame->load(mapFilePath)) {
            throw std::runtime_error("Failed to load save game: " + mapFilePath);
        }
        
        // Create a Map from the SaveGame data for terrain rendering
        _map = std::make_unique<Colonize::Map>();
        // Initialize with save game dimensions (58x72)
        // The map will be populated from save game layer 0 (terrain)
        
        std::cout << "Loaded save game: " << Colonize::MAP_WIDTH << "x" << Colonize::MAP_HEIGHT << "\n";
        std::cout << "  Press 'R' to toggle resource display\n";
    } else {
        // Load as map file
        _map = std::make_unique<Colonize::Map>();
        if (!_map->load(mapFilePath)) {
            throw std::runtime_error("Failed to load map: " + mapFilePath);
        }
        
        std::cout << "Loaded map: " << _map->getWidth() << "x" << _map->getHeight() << "\n";
    }
    
    // Main loop
    while (_running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            handleMapEvent(event);
        }
        
        renderMap();
        SDL_Delay(16);  // ~60 FPS
    }
}

void SDLViewer::exportMap(const std::string& mapFilePath, const std::string& outputPath) {
    _scrollX = 0;
    _scrollY = 0;
    _zoomLevel = 1;  // Export at 1:1 scale
    _showFeatures = true;
    _showResources = true;
    
    // Load terrain sprites
    loadTerrainSprites();
    
    // Load physical feature sprites
    loadPhysSprites();
    
    // Check if this is a .SAV file or .MP file
    std::string ext = std::filesystem::path(mapFilePath).extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
    
    if (ext == ".SAV") {
        _saveGame = std::make_unique<Colonize::SaveGame>();
        if (!_saveGame->load(mapFilePath)) {
            throw std::runtime_error("Failed to load save game: " + mapFilePath);
        }
        std::cout << "Loaded save game: " << Colonize::MAP_WIDTH << "x" << Colonize::MAP_HEIGHT << "\n";
    } else {
        _map = std::make_unique<Colonize::Map>();
        if (!_map->load(mapFilePath)) {
            throw std::runtime_error("Failed to load map: " + mapFilePath);
        }
        std::cout << "Loaded map: " << _map->getWidth() << "x" << _map->getHeight() << "\n";
    }
    
    // Get map dimensions
    int mapWidth = _saveGame ? Colonize::MAP_WIDTH : _map->getWidth();
    int mapHeight = _saveGame ? Colonize::MAP_HEIGHT : _map->getHeight();
    int tileSize = 16;
    int scaledTileSize = tileSize * _zoomLevel;
    
    int imageWidth = mapWidth * scaledTileSize;
    int imageHeight = mapHeight * scaledTileSize;
    
    std::cout << "Exporting " << imageWidth << "x" << imageHeight << " image to " << outputPath << "...\n";
    
    // Create a render target texture
    SDL_Texture* renderTarget = SDL_CreateTexture(_renderer, SDL_PIXELFORMAT_RGBA8888,
                                                   SDL_TEXTUREACCESS_TARGET,
                                                   imageWidth, imageHeight);
    if (!renderTarget) {
        throw std::runtime_error("Failed to create render target: " + std::string(SDL_GetError()));
    }
    
    // Set render target
    SDL_SetRenderTarget(_renderer, renderTarget);
    SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
    SDL_RenderClear(_renderer);
    
    // Render the entire map
    for (int y = 0; y < mapHeight; ++y) {
        for (int x = 0; x < mapWidth; ++x) {
            // For map display, screen coordinate matches data coordinate for SaveGame
            // For Map files, data is at x+1, screen is at x
            int dataX = _saveGame ? x : (x + 1);
            int screenX = x;
            
            // Get tile
            uint8_t tile = 0;
            if (_saveGame) {
                auto t = _saveGame->getTile(0, dataX, y);
                tile = t.full;
            } else if (_map->isValidCoord(dataX, y)) {
                tile = _map->getTile(dataX, y);
            }
            
            // Get tile index and render base terrain
            int tileIdx = getTileIndex(tile, y, mapHeight);
            if (tileIdx >= 0 && tileIdx < static_cast<int>(_terrainTextures.size()) && _terrainTextures[tileIdx]) {
                SDL_Rect dstRect = { screenX * scaledTileSize, y * scaledTileSize, scaledTileSize, scaledTileSize };
                SDL_RenderCopy(_renderer, _terrainTextures[tileIdx], nullptr, &dstRect);
            }
            
            // Render terrain blending
            renderTerrainBlending(screenX, y, scaledTileSize);
            
            // Render shorelines
            renderShorelines(screenX, y, scaledTileSize);
            
            // Render terrain features (forests, hills, mountains, rivers)
            auto indices = getPhysSpriteIndices(screenX, y);
            for (int idx : indices) {
                if (idx >= 0 && idx < static_cast<int>(_physTextures.size()) && _physTextures[idx]) {
                    SDL_Rect dstRect = { screenX * scaledTileSize, y * scaledTileSize, scaledTileSize, scaledTileSize };
                    SDL_RenderCopy(_renderer, _physTextures[idx], nullptr, &dstRect);
                }
            }
            
            // Render resources
            int resourceIdx = getResourceSpriteIndex(screenX, y);
            if (resourceIdx >= 0 && resourceIdx < static_cast<int>(_physTextures.size()) && _physTextures[resourceIdx]) {
                SDL_Rect dstRect = { screenX * scaledTileSize, y * scaledTileSize, scaledTileSize, scaledTileSize };
                SDL_RenderCopy(_renderer, _physTextures[resourceIdx], nullptr, &dstRect);
            }
        }
    }
    
    // Read pixels from render target
    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, imageWidth, imageHeight, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!surface) {
        SDL_DestroyTexture(renderTarget);
        throw std::runtime_error("Failed to create surface: " + std::string(SDL_GetError()));
    }
    
    if (SDL_RenderReadPixels(_renderer, nullptr, SDL_PIXELFORMAT_ARGB8888,
                             surface->pixels, surface->pitch) != 0) {
        SDL_FreeSurface(surface);
        SDL_DestroyTexture(renderTarget);
        throw std::runtime_error("Failed to read pixels: " + std::string(SDL_GetError()));
    }
    
    // Reset render target
    SDL_SetRenderTarget(_renderer, nullptr);
    
    // Convert ARGB to RGBA for stb_image_write
    uint32_t* pixels = static_cast<uint32_t*>(surface->pixels);
    std::vector<uint8_t> rgbaPixels(imageWidth * imageHeight * 4);
    for (int i = 0; i < imageWidth * imageHeight; ++i) {
        uint32_t p = pixels[i];
        rgbaPixels[i * 4 + 0] = (p >> 16) & 0xFF;  // R
        rgbaPixels[i * 4 + 1] = (p >> 8) & 0xFF;   // G
        rgbaPixels[i * 4 + 2] = (p >> 0) & 0xFF;   // B
        rgbaPixels[i * 4 + 3] = 255;               // A
    }
    
    // Save as PNG
    if (stbi_write_png(outputPath.c_str(), imageWidth, imageHeight, 4, rgbaPixels.data(), imageWidth * 4) == 0) {
        SDL_FreeSurface(surface);
        SDL_DestroyTexture(renderTarget);
        throw std::runtime_error("Failed to save PNG");
    }
    
    std::cout << "Exported to " << outputPath << "\n";
    
    SDL_FreeSurface(surface);
    SDL_DestroyTexture(renderTarget);
}

void SDLViewer::viewAudio(const std::string& binFilePath) {
    Colonize::Coldig coldig;
    if (!coldig.load(binFilePath)) {
        throw std::runtime_error("Failed to load digital audio file: " + binFilePath);
    }

    if (coldig.soundCount() == 0) {
        throw std::runtime_error("No sound effects found in " + binFilePath);
    }

    size_t currentIdx = 0;
    bool autoPlay = false;
    bool isPlaying = false;
    std::string statusMsg = "";
    Uint32 statusMsgTime = 0;

    SDL_AudioDeviceID audioDevice = 0;
    uint32_t activeDeviceRate = 0;

    auto stopSound = [&]() {
        if (audioDevice) {
            SDL_ClearQueuedAudio(audioDevice);
            SDL_PauseAudioDevice(audioDevice, 1);
        }
        isPlaying = false;
    };

    auto playCurrentSound = [&]() {
        if (currentIdx >= coldig.soundCount()) return;
        const auto& sfx = coldig.getSound(currentIdx);

        if (!audioDevice || activeDeviceRate != sfx.sampleRate) {
            if (audioDevice) {
                SDL_CloseAudioDevice(audioDevice);
                audioDevice = 0;
            }
            SDL_AudioSpec want, have;
            SDL_zero(want);
            want.freq = sfx.sampleRate;
            want.format = AUDIO_U8;
            want.channels = 1;
            want.samples = 1024;
            audioDevice = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
            if (!audioDevice) {
                std::cerr << "Warning: SDL_OpenAudioDevice failed: " << SDL_GetError() << "\n";
                return;
            }
            activeDeviceRate = sfx.sampleRate;
        }

        SDL_ClearQueuedAudio(audioDevice);
        SDL_QueueAudio(audioDevice, sfx.pcmData.data(), sfx.pcmData.size());
        SDL_PauseAudioDevice(audioDevice, 0);
        isPlaying = true;
    };

    _running = true;
    SDL_Event event;

    // Start playing the first sound automatically
    playCurrentSound();

    while (_running) {
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                _running = false;
            } else if (event.type == SDL_KEYDOWN) {
                switch (event.key.keysym.sym) {
                    case SDLK_ESCAPE:
                    case SDLK_q:
                        _running = false;
                        break;
                    case SDLK_SPACE:
                        if (isPlaying) {
                            stopSound();
                            autoPlay = false;
                        } else {
                            playCurrentSound();
                        }
                        break;
                    case SDLK_RIGHT:
                    case SDLK_DOWN:
                    case SDLK_PAGEDOWN:
                        currentIdx = (currentIdx + 1) % coldig.soundCount();
                        playCurrentSound();
                        break;
                    case SDLK_LEFT:
                    case SDLK_UP:
                    case SDLK_PAGEUP:
                        currentIdx = (currentIdx == 0 ? coldig.soundCount() - 1 : currentIdx - 1);
                        playCurrentSound();
                        break;
                    case SDLK_HOME:
                        currentIdx = 0;
                        playCurrentSound();
                        break;
                    case SDLK_END:
                        currentIdx = coldig.soundCount() - 1;
                        playCurrentSound();
                        break;
                    case SDLK_a:
                        autoPlay = !autoPlay;
                        if (autoPlay) {
                            statusMsg = "Auto-play enabled";
                            statusMsgTime = SDL_GetTicks();
                            if (!isPlaying) {
                                playCurrentSound();
                            }
                        } else {
                            statusMsg = "Auto-play disabled";
                            statusMsgTime = SDL_GetTicks();
                        }
                        break;
                    case SDLK_e: {
                        const auto& sfx = coldig.getSound(currentIdx);
                        char fname[64];
                        snprintf(fname, sizeof(fname), "sound_%02zu_%s.wav", currentIdx, Colonize::getSoundName(sfx.id));
                        if (coldig.exportWav(currentIdx, fname)) {
                            statusMsg = std::string("Exported ") + fname;
                        } else {
                            statusMsg = "Failed to export WAV";
                        }
                        statusMsgTime = SDL_GetTicks();
                        break;
                    }
                    default:
                        break;
                }
            }
        }

        // Check if audio has finished playing
        if (audioDevice) {
            Uint32 queued = SDL_GetQueuedAudioSize(audioDevice);
            if (queued == 0 && isPlaying) {
                isPlaying = false;
                if (autoPlay) {
                    if (currentIdx + 1 < coldig.soundCount()) {
                        currentIdx++;
                        playCurrentSound();
                    } else {
                        autoPlay = false;
                        statusMsg = "Finished playing all sounds";
                        statusMsgTime = SDL_GetTicks();
                    }
                }
            }
        }

        // Render UI
        int windowWidth, windowHeight;
        SDL_GetWindowSize(_window, &windowWidth, &windowHeight);

        // Dark navy/charcoal background
        SDL_SetRenderDrawColor(_renderer, 24, 28, 36, 255);
        SDL_RenderClear(_renderer);

        const auto& sfx = coldig.getSound(currentIdx);

        // Header Panel (Card)
        SDL_Rect headerCard = { 20, 20, windowWidth - 40, 110 };
        SDL_SetRenderDrawColor(_renderer, 34, 40, 52, 255);
        SDL_RenderFillRect(_renderer, &headerCard);
        SDL_SetRenderDrawColor(_renderer, 60, 70, 90, 255);
        SDL_RenderDrawRect(_renderer, &headerCard);

        // Title and index
        char indexBuf[64];
        snprintf(indexBuf, sizeof(indexBuf), "Sound %02zu / %02zu: %s", 
                 currentIdx + 1, coldig.soundCount(), Colonize::getSoundName(sfx.id));
        renderText(indexBuf, 35, 32, false, 2);

        // Description
        renderText(Colonize::getSoundDescription(sfx.id), 35, 58, false, 1);

        // Audio technical stats
        char statsBuf[128];
        snprintf(statsBuf, sizeof(statsBuf), "Offset: 0x%05X (%u B) | Len: %u B | Rate: %u Hz | Dur: %.2fs",
                 sfx.offset, sfx.offset, sfx.length, sfx.sampleRate, sfx.duration);
        renderText(statsBuf, 35, 78, false, 1);

        // Status badge
        char statusBuf[64];
        snprintf(statusBuf, sizeof(statusBuf), "[%s]  Auto-Play: [%s]",
                 isPlaying ? "PLAYING" : "STOPPED",
                 autoPlay ? "ON" : "OFF");
        renderText(statusBuf, 35, 98, false, 1);

        // Waveform Box
        int waveX = 20;
        int waveY = 145;
        int waveW = windowWidth - 40;
        int waveH = windowHeight - 230;
        if (waveH < 100) waveH = 100;

        SDL_Rect waveCard = { waveX, waveY, waveW, waveH };
        SDL_SetRenderDrawColor(_renderer, 16, 20, 26, 255);
        SDL_RenderFillRect(_renderer, &waveCard);
        SDL_SetRenderDrawColor(_renderer, 60, 70, 90, 255);
        SDL_RenderDrawRect(_renderer, &waveCard);

        // Center line
        int centerY = waveY + waveH / 2;
        SDL_SetRenderDrawColor(_renderer, 45, 55, 70, 255);
        SDL_RenderDrawLine(_renderer, waveX, centerY, waveX + waveW, centerY);

        // Draw waveform
        if (!sfx.pcmData.empty() && waveW > 0) {
            size_t sampleCount = sfx.pcmData.size();
            double samplesPerPixel = static_cast<double>(sampleCount) / waveW;
            int halfH = waveH / 2 - 4;

            SDL_SetRenderDrawColor(_renderer, 80, 200, 140, 255); // Teal-green oscilloscope line
            for (int x = 0; x < waveW; ++x) {
                size_t startSample = static_cast<size_t>(x * samplesPerPixel);
                size_t endSample = static_cast<size_t>((x + 1) * samplesPerPixel);
                if (endSample > sampleCount) endSample = sampleCount;
                if (startSample >= endSample) startSample = endSample > 0 ? endSample - 1 : 0;

                uint8_t minVal = 255;
                uint8_t maxVal = 0;
                for (size_t s = startSample; s < endSample; ++s) {
                    uint8_t val = sfx.pcmData[s];
                    if (val < minVal) minVal = val;
                    if (val > maxVal) maxVal = val;
                }

                // Convert 8-bit unsigned (0..255, center 128) to pixel Y
                int yMin = centerY - static_cast<int>((static_cast<int>(maxVal) - 128) * halfH / 128.0);
                int yMax = centerY - static_cast<int>((static_cast<int>(minVal) - 128) * halfH / 128.0);
                if (yMin > yMax) std::swap(yMin, yMax);
                if (yMin == yMax) {
                    yMin = std::max(waveY + 2, yMin - 1);
                    yMax = std::min(waveY + waveH - 2, yMax + 1);
                }

                SDL_RenderDrawLine(_renderer, waveX + x, yMin, waveX + x, yMax);
            }
        }

        // Bottom Controls Bar
        int footerY = windowHeight - 70;
        renderText("[Space] Play/Stop    [< / >] Prev/Next Sound    [A] Toggle Auto-Play", 25, footerY, false, 1);
        renderText("[E] Export Current WAV    [Home/End] First/Last    [Q / Esc] Quit", 25, footerY + 18, false, 1);

        // Flash message if any
        if (!statusMsg.empty() && SDL_GetTicks() - statusMsgTime < 3000) {
            renderText(statusMsg, windowWidth - 25, footerY + 9, true, 1);
        }

        SDL_RenderPresent(_renderer);
        SDL_Delay(16); // ~60 fps
    }

    stopSound();
    if (audioDevice) {
        SDL_CloseAudioDevice(audioDevice);
    }
}
