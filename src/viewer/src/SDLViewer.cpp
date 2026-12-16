#include "SDLViewer.h"
#include "RenderedTextTexture.h"
#include "TextureUtils.h"
#include "game/ClientConfig.h"

#include <stdexcept>
#include <iostream>
#include <fstream>
#include <filesystem>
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
    const std::string configuredAssets = Viceroy::ClientConfig::loadDefaultAssetsPath();
    if (!configuredAssets.empty()) {
        std::filesystem::path configuredFile = std::filesystem::path(configuredAssets) / filename;
        if (std::filesystem::exists(configuredFile)) {
            return configuredFile.string();
        }
    }
    return filename;
}

SDLViewer::SDLViewer(const std::string& assetsPath) 
    : _assetsPath(assetsPath), _window(nullptr), _renderer(nullptr) {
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

void SDLViewer::handleBasicEvent(const SDL_Event& event, bool& running) {
    if (event.type == SDL_QUIT || 
        (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE)) {
        running = false;
    }
}

void SDLViewer::loadUIFont() {
    if (_uiFont) return;
    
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

Colonize::Font* SDLViewer::getUIFont() {
    loadUIFont();
    return _uiFont.get();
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
        if (_textCache.size() >= 256) {
            clearTextCache();
        }
        auto palRGBA = [this](uint8_t idx) {
            const auto c = getDefaultPalette().getColor(idx);
            return Colonize::RGBA{c.r, c.g, c.b, 255};
        };
        Colonize::TextRenderOptions options;
        options.textColor = palRGBA(15);      // White
        options.highlightColor = palRGBA(20); // Light gray highlight
        options.shadowColor = palRGBA(0);     // Black shadow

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

SDL_Texture* SDLViewer::createTextureFromPixels(const std::vector<uint8_t>& pixels, int width, int height,
                                                const Colonize::Palette& palette, bool transparentGray) {
    SDL_Texture* texture = SDLUtil::createTextureFromIndexedPixels(
        _renderer, pixels, width, height, palette, 0, transparentGray, transparentGray
    );
    if (!texture) {
        throw std::runtime_error("Failed to create texture: " + std::string(SDL_GetError()));
    }
    return texture;
}

void SDLViewer::viewSprites(const Colonize::MadsPack& pack) {
    _spriteViewer.view(pack, *this);
}

void SDLViewer::viewFont(const Colonize::MadsPack& pack) {
    _fontViewer.view(pack, *this);
}

void SDLViewer::viewAnimation(const std::string& txtFilePath) {
    _animationViewer.view(txtFilePath, *this);
}

void SDLViewer::viewPicture(const Colonize::MadsPack& pack) {
    _pictureViewer.view(pack, *this);
}

void SDLViewer::viewMap(const std::string& mapFilePath) {
    _mapViewer.view(mapFilePath, *this);
}

void SDLViewer::viewPalette(const std::string& palFilePath) {
    _paletteViewer.view(palFilePath, *this);
}

void SDLViewer::viewAudio(const std::string& binFilePath) {
    _audioViewer.view(binFilePath, *this);
}

void SDLViewer::viewSoundtrack(const std::string& colFilePath) {
    _soundtrackViewer.view(colFilePath, *this);
}

void SDLViewer::exportMap(const std::string& mapFilePath, const std::string& outputPath) {
    _mapViewer.exportMap(mapFilePath, outputPath, *this);
}
