#include "AssetManager.h"
#include "TextureUtils.h"
#include <fstream>
#include <iostream>

namespace Viceroy {

AssetManager::~AssetManager() {
    clearCache();
}

void AssetManager::initialize(SDL_Renderer* renderer, const std::string& assetsPath) {
    _renderer = renderer;
    _assetsPath = assetsPath;
    
    // Ensure path ends with separator
    if (!_assetsPath.empty() && _assetsPath.back() != '/') {
        _assetsPath += '/';
    }

    // Load CYCLE.DAT if available, keeping cycling disabled (phase 0) until ticked
    _waterColorCycle = Colonize::ColorCycle{};
    _waterColorCycle.loadFromFile(getFullPath("CYCLE.DAT"));
    _waterColorCycle.setEnabled(false);
    _appliedWaterCycleGeneration = _waterColorCycle.getGeneration();
}

void AssetManager::setDefaultPalette(std::shared_ptr<Colonize::Palette> palette) {
    _defaultPalette = palette;
}

std::string AssetManager::getFullPath(const std::string& filename) const {
    return _assetsPath + filename;
}

std::shared_ptr<const CachedTexture> AssetManager::loadPicture(const std::string& filename) {
    // Check if already loaded
    auto it = _pictures.find(filename);
    if (it != _pictures.end()) {
        return it->second;
    }
    
    if (!_renderer) {
        std::cerr << "AssetManager: Renderer not initialized" << std::endl;
        return nullptr;
    }
    
    std::string fullPath = getFullPath(filename);
    std::ifstream file(fullPath, std::ios::binary);
    if (!file) {
        std::cerr << "AssetManager: Could not open " << fullPath << std::endl;
        return nullptr;
    }
    
    try {
        Colonize::MadsPack pack(file);
        Colonize::Picture picture(pack);
        
        int width = picture.getWidth();
        int height = picture.getHeight();
        const auto& pixels = picture.getPixels();
        
        // Get palette (prefer embedded, fall back to default)
        const Colonize::Palette* palette = nullptr;
        if (picture.hasPalette()) {
            palette = &picture.getPalette();
        } else if (_defaultPalette) {
            palette = _defaultPalette.get();
        }
        
        if (!palette) {
            std::cerr << "AssetManager: No palette available for " << filename << std::endl;
            return nullptr;
        }
        
        // Create true RGB texture (converted from indexed at load time)
        bool useTrans = (filename == "OPENBORD.PIK");
        SDL_Texture* texture = SDLUtil::createTextureFromIndexedPixels(
            _renderer, pixels, width, height, *palette, 0, useTrans
        );
        if (!texture) {
            return nullptr;
        }
        
        // Cache it
        auto cached = std::make_shared<CachedTexture>();
        cached->texture = texture;
        cached->width = width;
        cached->height = height;
        
        _pictures[filename] = cached;
        return cached;
        
    } catch (const std::exception& e) {
        std::cerr << "AssetManager: Error loading " << filename << ": " << e.what() << std::endl;
        return nullptr;
    }
}

std::shared_ptr<const CachedSpriteSheet> AssetManager::loadSpriteSheet(const std::string& filename) {
    // Check if already loaded
    auto it = _spriteSheets.find(filename);
    if (it != _spriteSheets.end()) {
        return it->second;
    }
    
    if (!_renderer) {
        std::cerr << "AssetManager: Renderer not initialized" << std::endl;
        return nullptr;
    }
    
    std::string fullPath = getFullPath(filename);
    std::ifstream file(fullPath, std::ios::binary);
    if (!file) {
        std::cerr << "AssetManager: Could not open " << fullPath << std::endl;
        return nullptr;
    }
    
    try {
        Colonize::MadsPack pack(file);
        auto spriteSheetData = std::make_shared<Colonize::SpriteSheet>(pack);
        
        // Get palette (prefer embedded, fall back to default)
        const Colonize::Palette* palette = nullptr;
        if (spriteSheetData->hasPalette()) {
            palette = &spriteSheetData->getPalette();
        } else if (_defaultPalette) {
            palette = _defaultPalette.get();
        }
        
        if (!palette) {
            std::cerr << "AssetManager: No palette available for " << filename << std::endl;
            return nullptr;
        }
        
        // Create textures for each sprite
        auto cached = std::make_shared<CachedSpriteSheet>();
        cached->data = spriteSheetData;
        cached->sprites.reserve(spriteSheetData->getSpriteCount());
        const bool transparentGray = (filename != "TERRAIN.SS" && filename != "WOODTILE.SS");
        const bool trackWaterCycle = isWaterCycledSpriteSheet(filename) && _waterColorCycle.hasActiveBands();
        Colonize::Palette effectivePalette = trackWaterCycle ? getEffectiveMapPalette(palette) : *palette;

        for (size_t i = 0; i < spriteSheetData->getSpriteCount(); ++i) {
            const auto& sprite = spriteSheetData->getSprite(i);
            int width = sprite.getWidth();
            int height = sprite.getHeight();
            const auto& pixels = sprite.getPixels();

            if (trackWaterCycle) {
                for (uint8_t px : pixels) {
                    if (_waterColorCycle.isIndexCycled(px)) {
                        cached->cycledSpriteIndices.push_back(i);
                        break;
                    }
                }
            }
            
            // Create RGB texture with transparent gray/255 mask (index 0 is opaque black)
            SDL_Texture* texture = SDLUtil::createTextureFromIndexedPixels(
                _renderer, pixels, width, height, effectivePalette, 0, false, transparentGray
            );
            CachedTexture spriteTexture;
            spriteTexture.texture = texture;
            spriteTexture.width = width;
            spriteTexture.height = height;
            cached->sprites.push_back(std::move(spriteTexture));
        }
        
        _spriteSheets[filename] = cached;
        return cached;
        
    } catch (const std::exception& e) {
        std::cerr << "AssetManager: Error loading " << filename << ": " << e.what() << std::endl;
        return nullptr;
    }
}

std::shared_ptr<const CachedTexture> AssetManager::getPicture(const std::string& filename) const {
    auto it = _pictures.find(filename);
    return it != _pictures.end() ? it->second : nullptr;
}

std::shared_ptr<const CachedSpriteSheet> AssetManager::getSpriteSheet(const std::string& filename) const {
    auto it = _spriteSheets.find(filename);
    return it != _spriteSheets.end() ? it->second : nullptr;
}

void AssetManager::unloadPicture(const std::string& filename) {
    _pictures.erase(filename);
}

void AssetManager::unloadSpriteSheet(const std::string& filename) {
    _spriteSheets.erase(filename);
}

void AssetManager::clearCache() {
    _pictures.clear();
    _spriteSheets.clear();
}

bool AssetManager::isWaterCycledSpriteSheet(const std::string& filename) {
    return filename == "TERRAIN.SS" || filename == "PHYS0.SS";
}

Colonize::Palette AssetManager::getEffectiveMapPalette(const Colonize::Palette* baseSheetPalette) const {
    const Colonize::Palette* base = baseSheetPalette ? baseSheetPalette : _defaultPalette.get();
    if (!base) {
        return Colonize::Palette(std::vector<uint8_t>(768, 0));
    }
    if (!_waterColorCycle.hasActiveBands()) {
        return *base;
    }
    return _waterColorCycle.applyToPalette(*base, _defaultPalette.get());
}

bool AssetManager::updateWaterColorCycle(float deltaTime, bool enabled) {
    _waterColorCycle.setEnabled(enabled);
    _waterColorCycle.update(deltaTime);
    if (_waterColorCycle.getGeneration() != _appliedWaterCycleGeneration) {
        _appliedWaterCycleGeneration = _waterColorCycle.getGeneration();
        refreshCycledMapSprites();
        return true;
    }
    return false;
}

void AssetManager::refreshCycledMapSprites() {
    if (!_renderer || !_waterColorCycle.hasActiveBands()) {
        return;
    }

    for (const char* name : {"TERRAIN.SS", "PHYS0.SS"}) {
        auto it = _spriteSheets.find(name);
        if (it == _spriteSheets.end() || !it->second || !it->second->data) {
            continue;
        }
        auto& sheet = it->second;
        if (sheet->cycledSpriteIndices.empty()) {
            continue;
        }

        const Colonize::Palette* basePal = sheet->data->hasPalette()
            ? &sheet->data->getPalette()
            : _defaultPalette.get();
        if (!basePal) {
            continue;
        }

        const Colonize::Palette effectivePal = getEffectiveMapPalette(basePal);
        const bool transparentGray = (std::string(name) != "TERRAIN.SS" && std::string(name) != "WOODTILE.SS");

        for (size_t i : sheet->cycledSpriteIndices) {
            if (i >= sheet->sprites.size() || i >= sheet->data->getSpriteCount()) {
                continue;
            }
            const auto& sprite = sheet->data->getSprite(i);
            SDL_Texture* tex = SDLUtil::createTextureFromIndexedPixels(
                _renderer, sprite.getPixels(), sprite.getWidth(), sprite.getHeight(),
                effectivePal, 0, false, transparentGray
            );
            if (tex) {
                CachedTexture updated;
                updated.texture = tex;
                updated.width = sprite.getWidth();
                updated.height = sprite.getHeight();
                sheet->sprites[i] = std::move(updated);
            }
        }
    }
}

void AssetManager::setTextureScaleMode(bool linear) {
#if SDL_VERSION_ATLEAST(2, 0, 12)
    const SDL_ScaleMode mode = linear ? SDL_ScaleModeLinear : SDL_ScaleModeNearest;
    for (auto& [_, pic] : _pictures) {
        if (pic && pic->texture) {
            SDL_SetTextureScaleMode(pic->texture, mode);
        }
    }
    for (auto& [_, sheet] : _spriteSheets) {
        if (!sheet) {
            continue;
        }
        for (auto& spr : sheet->sprites) {
            if (spr.texture) {
                SDL_SetTextureScaleMode(spr.texture, mode);
            }
        }
    }
#else
    (void)linear;
#endif
}

} // namespace Viceroy
