#include "SDLViewer.h"
#include <stdexcept>
#include <fstream>
#include <string>
#include <cstring>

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

SDL_Texture* SDLViewer::createTextureFromPixels(const std::vector<uint8_t>& pixels, int width, int height, const Colonize::Palette& palette) 
{
    // Create surface with indexed colors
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

    // Copy the pixel data
    std::memcpy(surface->pixels, pixels.data(), pixels.size());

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

    // Calculate scaling to fit window while maintaining aspect ratio
    float scaleX = static_cast<float>(windowWidth) / picture.getWidth();
    float scaleY = static_cast<float>(windowHeight) / picture.getHeight();
    float scale = std::min(scaleX, scaleY);

    // Calculate destination rectangle
    SDL_Rect dstRect;
    dstRect.w = static_cast<int>(picture.getWidth() * scale);
    dstRect.h = static_cast<int>(picture.getHeight() * scale);
    dstRect.x = (windowWidth - dstRect.w) / 2;   // Center horizontally
    dstRect.y = (windowHeight - dstRect.h) / 2;  // Center vertically

    // Clear screen
    SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
    SDL_RenderClear(_renderer);

    // Render the texture
    SDL_RenderCopy(_renderer, texture, nullptr, &dstRect);
    SDL_DestroyTexture(texture);

    SDL_RenderPresent(_renderer);
}

void SDLViewer::viewPicture(const Colonize::MadsPack& pack) {
    _running = true;
    
    Colonize::Picture *picture = new Colonize::Picture(pack);

    while (_running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            handleBasicEvent(event);
        }

        renderPicture(*picture);
    }

    delete picture;
}


void SDLViewer::viewSprites(const Colonize::MadsPack& pack) {
    _running = true;
    _currentFrame = 0;
 
    Colonize::SpriteSheet *spriteSheet = new Colonize::SpriteSheet(pack);
 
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
        // Render the current sprite frame
        renderSprite(spriteSheet->getSprite(_currentFrame));
    }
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
            }
            break;
    }
 }

void SDLViewer::renderSprite(const Colonize::Sprite& sprite) {
    SDL_Texture* texture = createTextureFromPixels(sprite.getPixels(), 
        sprite.getWidth(), 
        sprite.getHeight(), 
        *_palette);

    // Render the texture
    SDL_Rect dstRect;
    dstRect.x = 0; // Position on screen
    dstRect.y = 0;
    dstRect.w = sprite.getWidth();
    dstRect.h = sprite.getHeight();

    SDL_RenderCopy(_renderer, texture, nullptr, &dstRect);
    SDL_DestroyTexture(texture);
    SDL_RenderPresent(_renderer);
}

void SDLViewer::viewFont(const Colonize::MadsPack& pack) {
    _running = true;

    SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
    SDL_RenderClear(_renderer);

    renderFontGrid(pack);
    
    SDL_RenderPresent(_renderer);

    while (_running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            handleBasicEvent(event);
        }
    }
 }
 

void SDLViewer::renderFontGrid(const Colonize::MadsPack& pack) {
    const char characters[] = "!\"$%()+,-./:;?01234567890ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    const size_t numChars = sizeof(characters) - 1; // Exclude null terminator

    Colonize::Font *font = new Colonize::Font(pack);

    uint8_t height = font->getMaxHeight();
    uint8_t width = font->getMaxWidth();

    int x = 0;
    int y = 0;

    for(int i = 0; i < numChars; ++i) {
        char c = characters[i];
        // Get the pixel data for the character
        auto pixels = font->getCharacterPixels(c);
        if (pixels.empty()) continue;

        uint8_t charWidth = font->getCharWidth(c);

        SDL_Texture* texture = createTextureFromPixels(pixels, 
            charWidth, 
            font->getMaxHeight(), 
            *_palette);

        int divider = 800 / width;
        
        // Calculate position
        x = (i % divider) * (width + 1); 
        y = (i / divider) * (height + 1); // Move to next row after 16 characters
        if (y >= 600) break; // Prevent going out of window bounds
        // Set the destination rectangle for rendering    

        // Render the texture
        SDL_Rect dstRect;
        dstRect.x = x; // Position on screen
        dstRect.y = y;
        dstRect.w = font->getCharWidth(c);
        dstRect.h = font->getMaxHeight();

        SDL_RenderCopy(_renderer, texture, nullptr, &dstRect);
        SDL_DestroyTexture(texture);
    }
}

void SDLViewer::viewAnimation(const Colonize::MadsPack& pack) {
    _running = true;
    _currentFrame = 0;
    _lastFrameTime = std::chrono::steady_clock::now();
    constexpr int FPS = 15; // Adjust based on original game's FPS
    
    while (_running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            handleBasicEvent(event);
        }
 
        auto currentTime = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>
                      (currentTime - _lastFrameTime).count();
 
        if (elapsed > (1000 / FPS)) {
            _currentFrame = (_currentFrame + 1) % pack.getCount();
            _lastFrameTime = currentTime;
        }
 
        SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
        SDL_RenderClear(_renderer);
 
        renderFrame(pack.getItem(_currentFrame));
        
        SDL_RenderPresent(_renderer);
    }
 }

void SDLViewer::renderFrame(const Colonize::MadsPackEntry& entry) {
   // TODO: Implement animation frame rendering
   // Similar to sprite rendering but for animation frames
}