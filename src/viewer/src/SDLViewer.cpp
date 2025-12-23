#include "SDLViewer.h"
#include <stdexcept>
#include <iostream>
#include <fstream>
#include <string>
#include <cstring>
#include <filesystem>
#include <map>

SDLViewer::SDLViewer() 
   : _window(nullptr), _renderer(nullptr), _running(false), _currentFrame(0) {
   // Load the palette first
   std::ifstream palFile(DEFAULT_PALETTE, std::ios::binary);
   if (!palFile) {
       throw std::runtime_error("Cannot open " + std::string(DEFAULT_PALETTE));
   }
   _palette = std::make_unique<Colonize::Palette>(palFile);

   // Initialize SDL
   if (SDL_Init(SDL_INIT_VIDEO) < 0) {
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
   
   if (_renderer) SDL_DestroyRenderer(_renderer);
   if (_window) SDL_DestroyWindow(_window);
   SDL_Quit();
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
        std::ifstream fontFile("FONTSMAL.FF", std::ios::binary);
        if (!fontFile) {
            std::cerr << "Warning: Could not load UI font FONTSMAL.FF\n";
            return;
        }
        auto fontPack = std::make_unique<Colonize::MadsPack>(fontFile);
        _uiFont = std::make_unique<Colonize::Font>(*fontPack);
    } catch (const std::exception& e) {
        std::cerr << "Warning: Failed to load UI font: " << e.what() << "\n";
    }
}

void SDLViewer::renderText(const std::string& text, int x, int y, bool alignRight) {
    // Simple bitmap font for digits and basic characters
    // Each character is 5x7 pixels, scaled up
    const int charWidth = 5;
    const int charHeight = 7;
    const int scale = 3;
    const int spacing = 2;
    
    // Simple 5x7 bitmap patterns for digits and slash
    static const uint8_t digits[11][7] = {
        {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, // 0
        {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}, // 1
        {0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F}, // 2
        {0x0E, 0x11, 0x01, 0x06, 0x01, 0x11, 0x0E}, // 3
        {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, // 4
        {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}, // 5
        {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, // 6
        {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}, // 7
        {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, // 8
        {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}, // 9
        {0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x00}, // / (slash)
    };
    
    // Calculate total width if right-aligned
    int totalWidth = 0;
    if (alignRight) {
        for (char c : text) {
            if ((c >= '0' && c <= '9') || c == '/') {
                totalWidth += (charWidth + spacing) * scale;
            } else if (c == ' ') {
                totalWidth += charWidth * scale;
            }
        }
        x -= totalWidth;
    }
    
    int curX = x;
    
    // Set color to white
    SDL_SetRenderDrawColor(_renderer, 255, 255, 255, 255);
    
    for (char c : text) {
        const uint8_t* pattern = nullptr;
        
        if (c >= '0' && c <= '9') {
            pattern = digits[c - '0'];
        } else if (c == '/') {
            pattern = digits[10];
        } else if (c == ' ') {
            curX += charWidth * scale;
            continue;
        } else {
            curX += (charWidth + spacing) * scale;
            continue;
        }
        
        // Draw the character
        for (int row = 0; row < charHeight; ++row) {
            for (int col = 0; col < charWidth; ++col) {
                if (pattern[row] & (0x10 >> col)) {
                    SDL_Rect rect = {
                        curX + col * scale,
                        y + row * scale,
                        scale,
                        scale
                    };
                    SDL_RenderFillRect(_renderer, &rect);
                }
            }
        }
        
        curX += (charWidth + spacing) * scale;
    }
}

SDL_Texture* SDLViewer::createTextureFromPixels(const std::vector<uint8_t>& pixels, int width, int height, const Colonize::Palette& palette, bool transparentGray) 
{
    if (transparentGray) {
        // Use 32-bit RGBA surface for transparency support
        SDL_Surface* surface = SDL_CreateRGBSurface(0, width, height, 32,
            0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000);  // RGBA masks
        
        if (!surface) {
            throw std::runtime_error("Failed to create surface: " + std::string(SDL_GetError()));
        }
        
        // Must account for pitch (row stride) which may differ from width * 4
        uint8_t* surfaceBytes = static_cast<uint8_t*>(surface->pixels);
        int pitch = surface->pitch;
        
        for (int y = 0; y < height; ++y) {
            uint32_t* row = reinterpret_cast<uint32_t*>(surfaceBytes + y * pitch);
            for (int x = 0; x < width; ++x) {
                size_t srcIdx = y * width + x;
                if (srcIdx >= pixels.size()) break;
                
                const auto& color = palette.getColor(pixels[srcIdx]);
                // Make gray (206, 206, 206) transparent
                if (color.r == 206 && color.g == 206 && color.b == 206) {
                    row[x] = 0;  // Fully transparent
                } else {
                    row[x] = color.r | (color.g << 8) | (color.b << 16) | (0xFF << 24);
                }
            }
        }
        
        SDL_Texture* texture = SDL_CreateTextureFromSurface(_renderer, surface);
        SDL_FreeSurface(surface);
        
        if (!texture) {
            throw std::runtime_error("Failed to create texture: " + std::string(SDL_GetError()));
        }
        
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
        return texture;
    }
    
    // Original indexed color path
    SDL_Surface* surface = SDL_CreateRGBSurface(0, 
        width, 
        height, 
        8,  // 8 bits per pixel for indexed color
        0, 0, 0, 0);

    if (!surface) {
        throw std::runtime_error("Failed to create surface: " + std::string(SDL_GetError()));
    }

    // Set up the palette
    SDL_Color sdlPalette[256];
    
    for (size_t i = 0; i < palette.size(); ++i) {
        const auto& color = palette.getColor(i);
        sdlPalette[i] = {color.r, color.g, color.b, 255};
    }
    SDL_SetPaletteColors(surface->format->palette, sdlPalette, 0, 256);

    // Copy the pixel data row by row, accounting for pitch
    uint8_t* surfacePixels = static_cast<uint8_t*>(surface->pixels);
    int pitch = surface->pitch;
    for (int y = 0; y < height; ++y) {
        std::memcpy(surfacePixels + y * pitch, pixels.data() + y * width, width);
    }

    // Create texture from surface
    SDL_Texture* texture = SDL_CreateTextureFromSurface(_renderer, surface);
    SDL_FreeSurface(surface);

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
        // Get the pixel data for the character
        auto pixels = font->getCharacterPixels(c);
        if (pixels.empty()) continue;

        uint8_t charWidth = font->getCharWidth(c);
        int pixelWidth = font->getCharPixelWidth(c);

        SDL_Texture* texture = createTextureFromPixels(pixels, 
            pixelWidth, 
            font->getMaxHeight(), 
            *_palette,
            true);  // Make gray background transparent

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
        srcRect.w = charWidth;
        srcRect.h = font->getMaxHeight();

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
    // Animation sprite sheet naming patterns:
    // OPENING: OPEN* files (OPENFISH.SS, OPENGUY.SS, OPENMON1.SS, etc.)
    // CLOSING: CLOS-* files (CLOS-BEL.SS, CLOS-FWK.SS, etc.)
    
    std::map<std::string, std::map<int, std::string>> seriesMap = {
        {"OPENING", {
            {0, "OPENWND1.SS"},
            {1, "OPENSUN.SS"},
            {2, "OPENMON1.SS"},
            {3, "OPENMON2.SS"},
            {4, "OPENMON3.SS"},
            {5, "OPENMON3.SS"},
            {6, "OPENFISH.SS"},
            {7, "OPENGUY.SS"},
            {8, "OPENLOGO.SS"},
            {9, "OPENBONK.SS"}
        }},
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
    std::ifstream file(TERRAIN_SPRITES, std::ios::binary);
    if (!file) {
        throw std::runtime_error("Cannot open " + std::string(TERRAIN_SPRITES));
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
    
    std::cout << "Loaded " << _terrainTextures.size() << " terrain tiles from " << TERRAIN_SPRITES << "\n";
}

int SDLViewer::getTileIndex(uint8_t terrainByte, int y, int mapHeight) const {
    // Based on the C# logic from Form1.cs:
    // baseTile = tile & 7 (terrain type 0-7)
    // if SEA flag (0x18): baseTile += 9
    // if baseTile == 1 (desert) and has forest: baseTile = 8 (arctic)
    // if first or last row: baseTile = 9 (arctic ocean)
    
    int baseTile = terrainByte & 0x07;
    
    // Check for sea (0x18 flag)
    bool isSea = (terrainByte & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    
    if (isSea) {
        baseTile += 9;
    }
    
    // Special case: desert with forest becomes arctic (tile 8)
    if (baseTile == 1) {
        bool hasForest = (terrainByte & Colonize::TerrainFeature::LightForest) ||
                        (terrainByte & Colonize::TerrainFeature::HeavyForest);
        if (hasForest) {
            baseTile = 8;
        }
    }
    
    // First and last rows are arctic ocean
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
            }
            break;
    }
    
    // Clamp scroll position
    if (_map && _map->isValid()) {
        int windowWidth, windowHeight;
        SDL_GetWindowSize(_window, &windowWidth, &windowHeight);
        
        int scaledTileSize = TILE_SIZE * _zoomLevel;
        int mapPixelWidth = (_map->getWidth() - 2) * scaledTileSize;
        int mapPixelHeight = _map->getHeight() * scaledTileSize;
        
        int maxScrollX = std::max(0, mapPixelWidth - windowWidth);
        int maxScrollY = std::max(0, mapPixelHeight - windowHeight);
        
        _scrollX = std::max(0, std::min(_scrollX, maxScrollX));
        _scrollY = std::max(0, std::min(_scrollY, maxScrollY));
    }
}

void SDLViewer::renderMap() {
    if (!_map || !_map->isValid()) return;
    
    int windowWidth, windowHeight;
    SDL_GetWindowSize(_window, &windowWidth, &windowHeight);
    
    int scaledTileSize = TILE_SIZE * _zoomLevel;
    
    // Clear screen
    SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
    SDL_RenderClear(_renderer);
    
    // Calculate visible tile range
    int startTileX = _scrollX / scaledTileSize;
    int startTileY = _scrollY / scaledTileSize;
    int endTileX = std::min(startTileX + (windowWidth / scaledTileSize) + 2, _map->getWidth() - 1);
    int endTileY = std::min(startTileY + (windowHeight / scaledTileSize) + 2, _map->getHeight());
    
    // Render visible tiles
    for (int y = startTileY; y < endTileY; ++y) {
        for (int x = std::max(1, startTileX); x < endTileX; ++x) {
            uint8_t terrainByte = _map->getTile(x, y);
            int tileIndex = getTileIndex(terrainByte, y, _map->getHeight());
            
            if (tileIndex >= 0 && tileIndex < static_cast<int>(_terrainTextures.size())) {
                SDL_Rect dstRect;
                dstRect.x = (x - 1) * scaledTileSize - _scrollX;
                dstRect.y = y * scaledTileSize - _scrollY;
                dstRect.w = scaledTileSize;
                dstRect.h = scaledTileSize;
                
                SDL_RenderCopy(_renderer, _terrainTextures[tileIndex], nullptr, &dstRect);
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
    std::string info = "Map: " + std::to_string(_map->getWidth()) + "x" + std::to_string(_map->getHeight()) +
                      " | Zoom: " + std::to_string(_zoomLevel) + "x" +
                      " | +/-/wheel: zoom, WASD: scroll, T: toggle overlay, ESC: quit";
    SDL_SetWindowTitle(_window, info.c_str());
    
    SDL_RenderPresent(_renderer);
}

void SDLViewer::viewMap(const std::string& mapFilePath) {
    _running = true;
    _scrollX = 0;
    _scrollY = 0;
    _zoomLevel = 2;  // Start at 2x for maps
    _showOverlay = true;
    
    // Load terrain sprites
    loadTerrainSprites();
    
    // Load the map
    _map = std::make_unique<Colonize::Map>();
    if (!_map->load(mapFilePath)) {
        throw std::runtime_error("Failed to load map: " + mapFilePath);
    }
    
    std::cout << "Loaded map: " << _map->getWidth() << "x" << _map->getHeight() << "\n";
    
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