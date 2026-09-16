#include "strategies/MapViewer.h"
#include "TextureUtils.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#include <iostream>
#include <fstream>
#include <stdexcept>
#include <algorithm>
#include <filesystem>

static constexpr int TILE_SIZE = 16;
static constexpr const char* TERRAIN_SPRITES = "TERRAIN.SS";
static constexpr const char* PHYS_SPRITES = "PHYS0.SS";

MapViewer::MapViewer() = default;

MapViewer::~MapViewer() {
    cleanupTextures();
}

void MapViewer::cleanupTextures() {
    for (auto* tex : _terrainTextures) {
        if (tex) SDL_DestroyTexture(tex);
    }
    _terrainTextures.clear();

    for (auto* tex : _physTextures) {
        if (tex) SDL_DestroyTexture(tex);
    }
    _physTextures.clear();

    for (auto* tex : _blendMasks) {
        if (tex) SDL_DestroyTexture(tex);
    }
    _blendMasks.clear();
}

void MapViewer::loadTerrainSprites(ViewerContext& ctx) {
    std::string terrainPath = ctx.resolveAssetPath(TERRAIN_SPRITES);
    std::ifstream file(terrainPath, std::ios::binary);
    if (!file) {
        throw std::runtime_error("Cannot open " + terrainPath);
    }

    auto madsPack = std::make_unique<Colonize::MadsPack>(file);
    _terrainSprites = std::make_unique<Colonize::SpriteSheet>(*madsPack);

    for (auto* tex : _terrainTextures) {
        if (tex) SDL_DestroyTexture(tex);
    }
    _terrainTextures.clear();

    const Colonize::Palette& palette = ctx.getDefaultPalette();
    for (size_t i = 0; i < _terrainSprites->getSpriteCount(); ++i) {
        const auto& sprite = _terrainSprites->getSprite(i);
        SDL_Texture* tex = ctx.createTextureFromPixels(
            sprite.getPixels(),
            sprite.getWidth(),
            sprite.getHeight(),
            palette
        );
        _terrainTextures.push_back(tex);
    }

    std::cout << "Loaded " << _terrainTextures.size() << " terrain tiles from " << terrainPath << "\n";
}

void MapViewer::loadPhysSprites(ViewerContext& ctx) {
    std::string physPath = ctx.resolveAssetPath(PHYS_SPRITES);
    std::ifstream file(physPath, std::ios::binary);
    if (!file) {
        std::cerr << "Warning: Cannot open " << physPath << " - terrain features will not be rendered\n";
        return;
    }

    auto madsPack = std::make_unique<Colonize::MadsPack>(file);
    _physSprites = std::make_unique<Colonize::SpriteSheet>(*madsPack);

    const Colonize::Palette& palette = _physSprites->hasPalette() ? _physSprites->getPalette() : ctx.getDefaultPalette();

    for (auto* tex : _physTextures) {
        if (tex) SDL_DestroyTexture(tex);
    }
    _physTextures.clear();

    SDL_Renderer* renderer = ctx.getRenderer();
    for (size_t i = 0; i < _physSprites->getSpriteCount(); ++i) {
        const auto& sprite = _physSprites->getSprite(i);
        SDL_Texture* tex = SDLUtil::createTextureFromIndexedPixels(
            renderer, sprite.getPixels(), sprite.getWidth(), sprite.getHeight(), palette, 0, true, true
        );
        _physTextures.push_back(tex);
    }

    std::cout << "Loaded " << _physTextures.size() << " physical feature tiles from " << physPath << "\n";
    if (_physSprites->hasPalette()) {
        std::cout << " (using embedded palette)";
    }
    std::cout << "\n";

    createBlendMasks(ctx);
}

void MapViewer::createBlendMasks(ViewerContext& ctx) {
    if (!_physSprites || _physSprites->getSpriteCount() < 108) {
        std::cerr << "Warning: PHYS sprites don't have blend masks\n";
        return;
    }

    const Colonize::Palette& palette = _physSprites->hasPalette() ? _physSprites->getPalette() : ctx.getDefaultPalette();

    for (auto* tex : _blendMasks) {
        if (tex) SDL_DestroyTexture(tex);
    }
    _blendMasks.clear();

    SDL_Renderer* renderer = ctx.getRenderer();

    for (int dir = 0; dir < 4; ++dir) {
        int spriteIdx = Colonize::PhysSpecial::BlendNorth + dir;
        const auto& sprite = _physSprites->getSprite(static_cast<size_t>(spriteIdx));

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
                size_t srcIdx = static_cast<size_t>(y * width + x);
                if (srcIdx >= pixels.size()) break;

                uint8_t paletteIdx = pixels[srcIdx];
                const auto& color = palette.getColor(paletteIdx);
                uint8_t alpha = (color.r + color.g + color.b) / 3;
                row[x] = 0xFF | (0xFF << 8) | (0xFF << 16) | (static_cast<uint32_t>(alpha) << 24);
            }
        }

        SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer, surface);
        SDL_FreeSurface(surface);

        if (tex) {
            SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
        }
        _blendMasks.push_back(tex);
    }

    std::cout << "Created " << _blendMasks.size() << " blend masks\n";
}

int MapViewer::getBaseTerrainType(uint8_t terrainByte) const {
    bool isWater = (terrainByte & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    if (isWater) return -1;
    return terrainByte & 0x07;
}

uint8_t MapViewer::getTerrainAt(int x, int y) const {
    if (_saveGame) {
        if (x < 0 || x >= Colonize::MAP_WIDTH || y < 0 || y >= Colonize::MAP_HEIGHT) return 0xFF;
        auto tile = _saveGame->getTile(0, x, y);
        return tile.full;
    } else if (_map && _map->isValid()) {
        int mapX = x + 1;
        if (!_map->isValidCoord(mapX, y)) return 0xFF;
        return _map->getTile(mapX, y);
    }
    return 0xFF;
}

int MapViewer::getTileIndex(uint8_t terrainByte, int y, int mapHeight) const {
    int baseTile = terrainByte & 0x07;
    bool isSea = (terrainByte & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;

    if (isSea) {
        baseTile += 9;
    }

    if (baseTile == 1) {
        bool hasForest = (terrainByte & Colonize::TerrainFeature::LightForest) ||
                        (terrainByte & Colonize::TerrainFeature::HeavyForest);
        if (hasForest) {
            baseTile = 8;
        }
    }

    if (y == 0 || y == mapHeight - 1) {
        baseTile = 9;
    }

    if (baseTile >= static_cast<int>(_terrainTextures.size())) {
        baseTile = 0;
    }

    return baseTile;
}

void MapViewer::renderTerrainBlending(int x, int y, int scaledTileSize, ViewerContext& ctx) {
    if (_blendMasks.size() < 4 || !_physSprites || !_terrainSprites) return;

    uint8_t centerTerrain = getTerrainAt(x, y);
    int centerType = getBaseTerrainType(centerTerrain);
    if (centerType < 0) return;

    int mapHeight = _saveGame ? Colonize::MAP_HEIGHT : (_map ? _map->getHeight() : 72);

    const int dx[] = {0, 1, 0, -1};
    const int dy[] = {-1, 0, 1, 0};

    const Colonize::Palette& terrainPalette = _terrainSprites->hasPalette() ? _terrainSprites->getPalette() : ctx.getDefaultPalette();

    SDL_Renderer* renderer = ctx.getRenderer();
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

        if (neighborType < 0 || neighborType == centerType) continue;

        int neighborTileIdx = getTileIndex(neighborTerrain, ny, mapHeight);
        if (neighborTileIdx < 0 || neighborTileIdx >= static_cast<int>(_terrainSprites->getSpriteCount())) continue;

        int maskSpriteIdx = Colonize::PhysSpecial::BlendNorth + dir;
        if (maskSpriteIdx >= static_cast<int>(_physSprites->getSpriteCount())) continue;

        const auto& maskSprite = _physSprites->getSprite(static_cast<size_t>(maskSpriteIdx));
        const auto& terrainSprite = _terrainSprites->getSprite(static_cast<size_t>(neighborTileIdx));
        const auto& maskPixels = maskSprite.getPixels();
        const auto& terrainPixels = terrainSprite.getPixels();

        int width = maskSprite.getWidth();
        int height = maskSprite.getHeight();

        SDL_Surface* surface = SDL_CreateRGBSurface(0, width, height, 32,
            0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000);
        if (!surface) continue;

        uint8_t* surfaceBytes = static_cast<uint8_t*>(surface->pixels);
        int pitch = surface->pitch;

        for (int py = 0; py < height; ++py) {
            uint32_t* row = reinterpret_cast<uint32_t*>(surfaceBytes + py * pitch);
            for (int px = 0; px < width; ++px) {
                size_t idx = static_cast<size_t>(py * width + px);
                if (idx >= maskPixels.size() || idx >= terrainPixels.size()) break;

                uint8_t maskIdx = maskPixels[idx];
                uint8_t alpha = (maskIdx == 0) ? 255 : 0;

                uint8_t terrainIdx = terrainPixels[idx];
                const auto& terrainColor = terrainPalette.getColor(terrainIdx);

                row[px] = terrainColor.r | (terrainColor.g << 8) | (terrainColor.b << 16) | (static_cast<uint32_t>(alpha) << 24);
            }
        }

        SDL_Texture* blendTex = SDL_CreateTextureFromSurface(renderer, surface);
        SDL_FreeSurface(surface);

        if (blendTex) {
            SDL_SetTextureBlendMode(blendTex, SDL_BLENDMODE_BLEND);
            SDL_RenderCopy(renderer, blendTex, nullptr, &dstRect);
            SDL_DestroyTexture(blendTex);
        }
    }
}

bool MapViewer::hasFeatureAt(int x, int y, uint8_t featureMask) const {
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

    bool isWater = (tile & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    if (isWater && featureMask != Colonize::TerrainFeature::River) return false;

    if (featureMask == Colonize::TerrainFeature::Mountain) {
        bool isMajorRiver = (tile & Colonize::TerrainFeature::MajorRiver) == Colonize::TerrainFeature::MajorRiver;
        if (isMajorRiver) return false;
    }

    if (featureMask == Colonize::TerrainFeature::Hills) {
        bool hasMountain = (tile & Colonize::TerrainFeature::Mountain) != 0;
        bool isMajorRiver = (tile & Colonize::TerrainFeature::MajorRiver) == Colonize::TerrainFeature::MajorRiver;
        if (hasMountain && !isMajorRiver) return false;
    }

    return (tile & featureMask) != 0;
}

std::vector<int> MapViewer::getPhysSpriteIndices(int x, int y) const {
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

    Colonize::TerrainInfo info;
    info.tileType = (tile & 0x07);
    info.hasLightForest = (tile & 0x08) != 0;
    info.hasHeavyForest = (tile & 0x10) != 0;
    info.isWater = (tile & 0x18) == 0x18;
    info.hasHills = (tile & 0x20) != 0;
    info.hasRiver = (tile & 0x40) != 0;
    info.hasMountain = (tile & 0x80) != 0;
    info.hasMajorRiver = (tile & 0xC0) == 0xC0;

    if (info.isWater) {
        return indices;
    }

    auto getConnections = [this](int cx, int cy, uint8_t featureMask) -> uint8_t {
        uint8_t connections = 0;
        if (hasFeatureAt(cx + 1, cy, featureMask)) connections |= Colonize::PhysConnection::East;
        if (hasFeatureAt(cx - 1, cy, featureMask)) connections |= Colonize::PhysConnection::West;
        if (hasFeatureAt(cx, cy + 1, featureMask)) connections |= Colonize::PhysConnection::South;
        if (hasFeatureAt(cx, cy - 1, featureMask)) connections |= Colonize::PhysConnection::North;
        return connections;
    };

    bool isDesertWithForest = (info.tileType == 1) && info.hasForest();
    if (info.hasForest() && !isDesertWithForest) {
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
            bool hasForest = ((ftile & 0x08) != 0 || (ftile & 0x10) != 0) && ((ftile & 0x18) != 0x18);
            bool isDesertCacti = (ftile & 0x07) == 1 && hasForest;
            return hasForest && !isDesertCacti;
        };
        if (hasForestAt(x + 1, y)) connections |= Colonize::PhysConnection::East;
        if (hasForestAt(x - 1, y)) connections |= Colonize::PhysConnection::West;
        if (hasForestAt(x, y + 1)) connections |= Colonize::PhysConnection::South;
        if (hasForestAt(x, y - 1)) connections |= Colonize::PhysConnection::North;
        indices.push_back(Colonize::PhysBase::Forest + connections);
    }

    if (info.hasMountain && !info.hasMajorRiver) {
        uint8_t connections = getConnections(x, y, Colonize::TerrainFeature::Mountain);
        indices.push_back(Colonize::PhysBase::Mountain + connections);
    } else if (info.hasHills) {
        uint8_t connections = getConnections(x, y, Colonize::TerrainFeature::Hills);
        indices.push_back(Colonize::PhysBase::Hill + connections);
    }

    if (info.hasMajorRiver) {
        uint8_t connections = 0;
        if (hasFeatureAt(x + 1, y, Colonize::TerrainFeature::River)) connections |= Colonize::PhysConnection::East;
        if (hasFeatureAt(x - 1, y, Colonize::TerrainFeature::River)) connections |= Colonize::PhysConnection::West;
        if (hasFeatureAt(x, y + 1, Colonize::TerrainFeature::River)) connections |= Colonize::PhysConnection::South;
        if (hasFeatureAt(x, y - 1, Colonize::TerrainFeature::River)) connections |= Colonize::PhysConnection::North;
        indices.push_back(Colonize::PhysBase::MajorRiver + connections);
    } else if (info.hasRiver) {
        uint8_t connections = getConnections(x, y, Colonize::TerrainFeature::River);
        indices.push_back(Colonize::PhysBase::SmallRiver + connections);
    }

    return indices;
}

int MapViewer::getResourceSpriteIndex(int x, int y) const {
    if (!_saveGame) return -1;

    auto t2 = _saveGame->getTile(2, x, y);
    uint8_t val = t2.full;

    auto t0 = _saveGame->getTile(0, x, y);
    bool isWater = (t0.full & 0x18) == 0x18;

    if (val == 0 || (val & 0xF0) == 0xF0) return -1;

    int resourceType = -1;

    if (val == 0x01 && !isWater) {
        resourceType = Colonize::PhysSpecial::LostCityRumour;
        return resourceType;
    }

    if ((val & 0xF0) == 0x60 && !isWater) {
        int resIdx = (val & 0x0F);
        switch (resIdx) {
            case 1: resourceType = Colonize::PhysResource::Oasis; break;
            case 2: resourceType = Colonize::PhysResource::Wheat; break;
            case 3: resourceType = Colonize::PhysResource::Cotton; break;
            case 4: resourceType = Colonize::PhysResource::Tobacco; break;
            case 5: resourceType = Colonize::PhysResource::SugarCane; break;
            case 6: resourceType = Colonize::PhysResource::IronOre; break;
            case 7: resourceType = Colonize::PhysResource::Fishery; break;
            case 8: resourceType = Colonize::PhysResource::Fur; break;
            case 9: resourceType = Colonize::PhysResource::Deer; break;
            case 10: resourceType = Colonize::PhysResource::Pine; break;
            case 11: resourceType = Colonize::PhysResource::Pine; break;
            case 12: resourceType = Colonize::PhysResource::BigSilver; break;
            case 13: resourceType = Colonize::PhysResource::SmallSilver; break;
            default: break;
        }
    }

    return resourceType;
}

void MapViewer::renderShorelines(int x, int y, int scaledTileSize, ViewerContext& ctx) {
    int dataX = _saveGame ? x : (x + 1);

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

    bool isWater = (tile & 0x18) == 0x18;
    bool isArctic = (y == 0 || y == mapHeight - 1);
    if (!isWater || isArctic) return;

    bool hasRiver = (tile & 0x40) != 0;
    bool hasMajorRiver = (tile & 0xC0) == 0xC0;
    bool isRiverMouth = hasRiver || hasMajorRiver;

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
        bool isLand = (rtile & 0x18) != 0x18;
        bool hasR = (rtile & 0x40) != 0 || (rtile & 0xC0) == 0xC0;
        return isLand && hasR;
    };

    auto getLandTerrain = [this, mapHeight](int lx, int ly) -> std::pair<bool, uint8_t> {
        if (ly < 0 || ly >= mapHeight) {
            return {true, 0};
        }

        uint8_t ltile = 0;
        if (_saveGame) {
            if (lx < 0 || lx >= Colonize::MAP_WIDTH) return {false, 0};
            auto lt = _saveGame->getTile(0, lx, ly);
            ltile = lt.full;
        } else if (_map) {
            if (!_map->isValidCoord(lx, ly)) return {false, 0};
            ltile = _map->getTile(lx, ly);
        } else {
            return {false, 0};
        }

        bool isArcticTile = (ly == 0 || ly == mapHeight - 1);
        bool isLand = isArcticTile || (ltile & 0x18) != 0x18;
        return {isLand, ltile};
    };

    auto [landN, terrainN] = getLandTerrain(dataX, y - 1);
    auto [landS, terrainS] = getLandTerrain(dataX, y + 1);
    auto [landE, terrainE] = getLandTerrain(dataX + 1, y);
    auto [landW, terrainW] = getLandTerrain(dataX - 1, y);
    auto [landNE, terrainNE] = getLandTerrain(dataX + 1, y - 1);
    auto [landNW, terrainNW] = getLandTerrain(dataX - 1, y - 1);
    auto [landSE, terrainSE] = getLandTerrain(dataX + 1, y + 1);
    auto [landSW, terrainSW] = getLandTerrain(dataX - 1, y + 1);

    if (!landN && !landS && !landE && !landW && !landNE && !landNW && !landSE && !landSW) return;

    int screenX = x * scaledTileSize - _scrollX;
    int screenY = y * scaledTileSize - _scrollY;
    int halfSize = scaledTileSize / 2;

    int riverMouthSprite = -1;
    if (isRiverMouth) {
        bool riverFromN = landN && hasRiverAt(dataX, y - 1);
        bool riverFromS = landS && hasRiverAt(dataX, y + 1);
        bool riverFromE = landE && hasRiverAt(dataX + 1, y);
        bool riverFromW = landW && hasRiverAt(dataX - 1, y);

        if (riverFromN) {
            riverMouthSprite = hasMajorRiver ? Colonize::PhysRiverMouth::BigNorth : Colonize::PhysRiverMouth::SmallNorth;
        } else if (riverFromS) {
            riverMouthSprite = hasMajorRiver ? Colonize::PhysRiverMouth::BigSouth : Colonize::PhysRiverMouth::SmallSouth;
        } else if (riverFromE) {
            riverMouthSprite = hasMajorRiver ? Colonize::PhysRiverMouth::BigEast : Colonize::PhysRiverMouth::SmallEast;
        } else if (riverFromW) {
            riverMouthSprite = hasMajorRiver ? Colonize::PhysRiverMouth::BigWest : Colonize::PhysRiverMouth::SmallWest;
        }
    }

    const Colonize::Palette& palette = ctx.getDefaultPalette();
    SDL_Renderer* renderer = ctx.getRenderer();

    auto renderCoveWithMask = [&](int spriteIdx, uint8_t landTerrain, int landY, 
                                  uint8_t blendTerrain, int blendY, int blendDir) -> bool {
        if (spriteIdx < 0 || !_physSprites || spriteIdx >= static_cast<int>(_physSprites->getSpriteCount())) return false;
        if (!_terrainSprites) return false;

        int landTileIdx = getTileIndex(landTerrain, landY, mapHeight);
        if (landTileIdx < 0 || landTileIdx >= static_cast<int>(_terrainSprites->getSpriteCount())) return false;

        const auto& coveSprite = _physSprites->getSprite(static_cast<size_t>(spriteIdx));
        const auto& covePixels = coveSprite.getPixels();
        int spriteW = coveSprite.getWidth();
        int spriteH = coveSprite.getHeight();
        const auto& physPalette = _physSprites->getPalette();

        const auto& landSprite = _terrainSprites->getSprite(static_cast<size_t>(landTileIdx));
        const auto& landPixels = landSprite.getPixels();
        int landW = landSprite.getWidth();
        int landH = landSprite.getHeight();

        int landType = getBaseTerrainType(landTerrain);
        int blendType = getBaseTerrainType(blendTerrain);
        bool needsBlend = (landType >= 0 && blendType >= 0 && landType != blendType);

        const std::vector<uint8_t>* blendTerrainPixels = nullptr;
        const std::vector<uint8_t>* blendMaskPixels = nullptr;
        if (needsBlend) {
            int blendTileIdx = getTileIndex(blendTerrain, blendY, mapHeight);
            if (blendTileIdx >= 0 && blendTileIdx < static_cast<int>(_terrainSprites->getSpriteCount())) {
                blendTerrainPixels = &_terrainSprites->getSprite(static_cast<size_t>(blendTileIdx)).getPixels();
            }
            int maskSpriteIdx = Colonize::PhysSpecial::BlendNorth + blendDir;
            if (maskSpriteIdx < static_cast<int>(_physSprites->getSpriteCount())) {
                blendMaskPixels = &_physSprites->getSprite(static_cast<size_t>(maskSpriteIdx)).getPixels();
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
                uint8_t palIdx = covePixels[static_cast<size_t>(py * spriteW + px)];

                if (palIdx == 255) {
                    int sampleX = px < landW ? px : landW - 1;
                    int sampleY = py < landH ? py : landH - 1;
                    size_t sampleIdx = static_cast<size_t>(sampleY * landW + sampleX);

                    uint8_t landPalIdx = landPixels[sampleIdx];
                    auto [r, g, b] = palette.getColor(landPalIdx);

                    if (needsBlend && sampleIdx < blendMaskPixels->size() && sampleIdx < blendTerrainPixels->size()) {
                        uint8_t maskIdx = (*blendMaskPixels)[sampleIdx];
                        if (maskIdx == 0) {
                            uint8_t blendPalIdx = (*blendTerrainPixels)[sampleIdx];
                            auto blendColor = palette.getColor(blendPalIdx);
                            r = blendColor.r;
                            g = blendColor.g;
                            b = blendColor.b;
                        }
                    }

                    row[px] = r | (g << 8) | (b << 16) | (0xFF << 24);
                } else {
                    auto [r, g, b] = physPalette.getColor(palIdx);
                    row[px] = r | (g << 8) | (b << 16) | (0xFF << 24);
                }
            }
        }

        SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer, surface);
        SDL_FreeSurface(surface);

        if (tex) {
            SDL_Rect dstRect = { screenX, screenY, scaledTileSize, scaledTileSize };
            SDL_RenderCopy(renderer, tex, nullptr, &dstRect);
            SDL_DestroyTexture(tex);
        }
        return true;
    };

    bool renderedCove = false;
    if (landN && landNW && landW && !landS && !landE) {
        renderCoveWithMask(Colonize::PhysMisc::CoveSE, terrainW, y, terrainN, y - 1, 0);
        renderedCove = true;
    } else if (landN && landNE && landE && !landS && !landW) {
        renderCoveWithMask(Colonize::PhysMisc::CoveSW, terrainE, y, terrainN, y - 1, 0);
        renderedCove = true;
    } else if (landS && landSW && landW && !landN && !landE) {
        renderCoveWithMask(Colonize::PhysMisc::CoveNE, terrainW, y, terrainS, y + 1, 2);
        renderedCove = true;
    } else if (landS && landSE && landE && !landN && !landW) {
        renderCoveWithMask(Colonize::PhysMisc::CoveNW, terrainE, y, terrainS, y + 1, 2);
        renderedCove = true;
    }

    if (renderedCove) {
        if (riverMouthSprite >= 0 && riverMouthSprite < static_cast<int>(_physTextures.size()) && 
            _physTextures[riverMouthSprite]) {
            SDL_Rect dstRect = { screenX, screenY, scaledTileSize, scaledTileSize };
            SDL_RenderCopy(renderer, _physTextures[riverMouthSprite], nullptr, &dstRect);
        }
        return;
    }

    auto renderCornerWithMask = [&](int spriteIdx, int cornerX, int cornerY, uint8_t landTerrain, int landY) {
        if (spriteIdx < 0 || !_physSprites || spriteIdx >= static_cast<int>(_physSprites->getSpriteCount())) return;
        if (!_terrainSprites) return;

        int landTileIdx = getTileIndex(landTerrain, landY, mapHeight);
        if (landTileIdx < 0 || landTileIdx >= static_cast<int>(_terrainSprites->getSpriteCount())) {
            if (spriteIdx < static_cast<int>(_physTextures.size()) && _physTextures[spriteIdx]) {
                SDL_Rect dstRect = { screenX + cornerX, screenY + cornerY, halfSize, halfSize };
                SDL_RenderCopy(renderer, _physTextures[spriteIdx], nullptr, &dstRect);
            }
            return;
        }

        const auto& shoreSprite = _physSprites->getSprite(static_cast<size_t>(spriteIdx));
        const auto& shorePixels = shoreSprite.getPixels();
        int spriteW = shoreSprite.getWidth();
        int spriteH = shoreSprite.getHeight();
        const auto& physPalette = _physSprites->getPalette();

        const auto& landSprite = _terrainSprites->getSprite(static_cast<size_t>(landTileIdx));
        const auto& landPixels = landSprite.getPixels();
        int landW = landSprite.getWidth();
        int landH = landSprite.getHeight();

        SDL_Surface* surface = SDL_CreateRGBSurface(0, spriteW, spriteH, 32,
            0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000);
        if (!surface) return;

        uint8_t* surfaceBytes = static_cast<uint8_t*>(surface->pixels);
        int pitch = surface->pitch;

        int landOffsetX = 0;
        int landOffsetY = 0;
        if (cornerX == 0 && cornerY == 0) {
            landOffsetX = 8;
            landOffsetY = 8;
        } else if (cornerX == halfSize && cornerY == 0) {
            landOffsetX = 0;
            landOffsetY = 8;
        } else if (cornerX == 0 && cornerY == halfSize) {
            landOffsetX = 8;
            landOffsetY = 0;
        } else {
            landOffsetX = 0;
            landOffsetY = 0;
        }

        for (int py = 0; py < spriteH; ++py) {
            uint32_t* row = reinterpret_cast<uint32_t*>(surfaceBytes + py * pitch);
            for (int px = 0; px < spriteW; ++px) {
                uint8_t palIdx = shorePixels[static_cast<size_t>(py * spriteW + px)];

                if (palIdx == 0) {
                    row[px] = 0;
                } else if (palIdx == 255) {
                    int sampleX = landOffsetX + px;
                    int sampleY = landOffsetY + py;
                    if (sampleX >= landW) sampleX = landW - 1;
                    if (sampleY >= landH) sampleY = landH - 1;

                    uint8_t landPalIdx = landPixels[static_cast<size_t>(sampleY * landW + sampleX)];
                    auto [r, g, b] = palette.getColor(landPalIdx);
                    row[px] = r | (g << 8) | (b << 16) | (0xFF << 24);
                } else {
                    auto [r, g, b] = physPalette.getColor(palIdx);
                    row[px] = r | (g << 8) | (b << 16) | (0xFF << 24);
                }
            }
        }

        SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer, surface);
        SDL_FreeSurface(surface);

        if (tex) {
            SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
            SDL_Rect dstRect = { screenX + cornerX, screenY + cornerY, halfSize, halfSize };
            SDL_RenderCopy(renderer, tex, nullptr, &dstRect);
            SDL_DestroyTexture(tex);
        }
    };

    // NW corner
    {
        int sprite = -1;
        uint8_t landTerrain = 0;
        int landY = y;
        if (landN && landW) {
            sprite = Colonize::PhysShoreline::InnerSE;
            landTerrain = terrainN;
            landY = y - 1;
        } else if (landN) {
            sprite = Colonize::PhysShoreline::ExtendSouth;
            landTerrain = terrainN;
            landY = y - 1;
        } else if (landW) {
            sprite = Colonize::PhysShoreline::ExtendEast;
            landTerrain = terrainW;
            landY = y;
        } else if (landNW) {
            sprite = Colonize::PhysShoreline::CornerSE;
            landTerrain = terrainNW;
            landY = y - 1;
        }
        if (sprite >= 0) renderCornerWithMask(sprite, 0, 0, landTerrain, landY);
    }

    // NE corner
    {
        int sprite = -1;
        uint8_t landTerrain = 0;
        int landY = y;
        if (landN && landE) {
            sprite = Colonize::PhysShoreline::InnerSW;
            landTerrain = terrainN;
            landY = y - 1;
        } else if (landN) {
            sprite = Colonize::PhysShoreline::ExtendSouth;
            landTerrain = terrainN;
            landY = y - 1;
        } else if (landE) {
            sprite = Colonize::PhysShoreline::ExtendWest;
            landTerrain = terrainE;
            landY = y;
        } else if (landNE) {
            sprite = Colonize::PhysShoreline::CornerSW;
            landTerrain = terrainNE;
            landY = y - 1;
        }
        if (sprite >= 0) renderCornerWithMask(sprite, halfSize, 0, landTerrain, landY);
    }

    // SW corner
    {
        int sprite = -1;
        uint8_t landTerrain = 0;
        int landY = y;
        if (landS && landW) {
            sprite = Colonize::PhysShoreline::InnerNE;
            landTerrain = terrainS;
            landY = y + 1;
        } else if (landS) {
            sprite = Colonize::PhysShoreline::ExtendNorth;
            landTerrain = terrainS;
            landY = y + 1;
        } else if (landW) {
            sprite = Colonize::PhysShoreline::ExtendEast;
            landTerrain = terrainW;
            landY = y;
        } else if (landSW) {
            sprite = Colonize::PhysShoreline::CornerNE;
            landTerrain = terrainSW;
            landY = y + 1;
        }
        if (sprite >= 0) renderCornerWithMask(sprite, 0, halfSize, landTerrain, landY);
    }

    // SE corner
    {
        int sprite = -1;
        uint8_t landTerrain = 0;
        int landY = y;
        if (landS && landE) {
            sprite = Colonize::PhysShoreline::InnerNW;
            landTerrain = terrainS;
            landY = y + 1;
        } else if (landS) {
            sprite = Colonize::PhysShoreline::ExtendNorth;
            landTerrain = terrainS;
            landY = y + 1;
        } else if (landE) {
            sprite = Colonize::PhysShoreline::ExtendWest;
            landTerrain = terrainE;
            landY = y;
        } else if (landSE) {
            sprite = Colonize::PhysShoreline::CornerNW;
            landTerrain = terrainSE;
            landY = y + 1;
        }
        if (sprite >= 0) renderCornerWithMask(sprite, halfSize, halfSize, landTerrain, landY);
    }

    if (riverMouthSprite >= 0 && riverMouthSprite < static_cast<int>(_physTextures.size()) && 
        _physTextures[riverMouthSprite]) {
        SDL_Rect dstRect = { screenX, screenY, scaledTileSize, scaledTileSize };
        SDL_RenderCopy(renderer, _physTextures[riverMouthSprite], nullptr, &dstRect);
    }
}

void MapViewer::exportMapToBMP(const std::string& filename, ViewerContext& ctx) {
    if (!_map && !_saveGame) return;

    int mapWidth = _saveGame ? Colonize::MAP_WIDTH : _map->getWidth();
    int mapHeight = _saveGame ? Colonize::MAP_HEIGHT : _map->getHeight();
    int tileSize = 16;

    int imageWidth = mapWidth * tileSize;
    int imageHeight = mapHeight * tileSize;

    SDL_Renderer* renderer = ctx.getRenderer();
    SDL_Texture* renderTarget = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888,
                                                   SDL_TEXTUREACCESS_TARGET,
                                                   imageWidth, imageHeight);
    if (!renderTarget) {
        std::cerr << "Failed to create render target: " << SDL_GetError() << std::endl;
        return;
    }

    int savedScrollX = _scrollX;
    int savedScrollY = _scrollY;
    int savedZoom = _zoomLevel;

    _scrollX = 0;
    _scrollY = 0;
    _zoomLevel = 1;

    SDL_SetRenderTarget(renderer, renderTarget);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);

    int scaledTileSize = tileSize * _zoomLevel;
    int xOffset = _saveGame ? 0 : -1;

    for (int y = 0; y < mapHeight; ++y) {
        for (int x = 0; x < mapWidth; ++x) {
            uint8_t tile = 0;
            if (_saveGame) {
                auto t = _saveGame->getTile(0, x, y);
                tile = t.full;
            } else if (_map->isValidCoord(x + 1, y)) {
                tile = _map->getTile(x + 1, y);
            }

            int tileIdx = getTileIndex(tile, y, mapHeight);
            if (tileIdx >= 0 && tileIdx < static_cast<int>(_terrainTextures.size()) && _terrainTextures[tileIdx]) {
                SDL_Rect dstRect = { (x - xOffset) * scaledTileSize, y * scaledTileSize, scaledTileSize, scaledTileSize };
                SDL_RenderCopy(renderer, _terrainTextures[tileIdx], nullptr, &dstRect);
            }

            renderTerrainBlending(x - xOffset, y, scaledTileSize, ctx);
            renderShorelines(x - xOffset, y, scaledTileSize, ctx);

            auto indices = getPhysSpriteIndices(x - xOffset, y);
            for (int idx : indices) {
                if (idx >= 0 && idx < static_cast<int>(_physTextures.size()) && _physTextures[idx]) {
                    SDL_Rect dstRect = { (x - xOffset) * scaledTileSize, y * scaledTileSize, scaledTileSize, scaledTileSize };
                    SDL_RenderCopy(renderer, _physTextures[idx], nullptr, &dstRect);
                }
            }

            int resourceIdx = getResourceSpriteIndex(x - xOffset, y);
            if (resourceIdx >= 0 && resourceIdx < static_cast<int>(_physTextures.size()) && _physTextures[resourceIdx]) {
                SDL_Rect dstRect = { (x - xOffset) * scaledTileSize, y * scaledTileSize, scaledTileSize, scaledTileSize };
                SDL_RenderCopy(renderer, _physTextures[resourceIdx], nullptr, &dstRect);
            }
        }
    }

    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, imageWidth, imageHeight, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!surface) {
        std::cerr << "Failed to create surface: " << SDL_GetError() << std::endl;
        SDL_SetRenderTarget(renderer, nullptr);
        SDL_DestroyTexture(renderTarget);
        _scrollX = savedScrollX;
        _scrollY = savedScrollY;
        _zoomLevel = savedZoom;
        return;
    }

    if (SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888,
                             surface->pixels, surface->pitch) != 0) {
        std::cerr << "Failed to read pixels: " << SDL_GetError() << std::endl;
        SDL_FreeSurface(surface);
        SDL_SetRenderTarget(renderer, nullptr);
        SDL_DestroyTexture(renderTarget);
        _scrollX = savedScrollX;
        _scrollY = savedScrollY;
        _zoomLevel = savedZoom;
        return;
    }

    SDL_SetRenderTarget(renderer, nullptr);

    uint32_t* pixels = static_cast<uint32_t*>(surface->pixels);
    std::vector<uint8_t> rgbaPixels(imageWidth * imageHeight * 4);
    for (int i = 0; i < imageWidth * imageHeight; ++i) {
        uint32_t p = pixels[i];
        rgbaPixels[i * 4 + 0] = (p >> 16) & 0xFF;
        rgbaPixels[i * 4 + 1] = (p >> 8) & 0xFF;
        rgbaPixels[i * 4 + 2] = (p >> 0) & 0xFF;
        rgbaPixels[i * 4 + 3] = 255;
    }

    if (stbi_write_png(filename.c_str(), imageWidth, imageHeight, 4, rgbaPixels.data(), imageWidth * 4) == 0) {
        std::cerr << "Failed to save PNG" << std::endl;
    } else {
        std::cout << "Exported map to " << filename << " (" << imageWidth << "x" << imageHeight << ")" << std::endl;
    }

    SDL_FreeSurface(surface);
    SDL_DestroyTexture(renderTarget);

    _scrollX = savedScrollX;
    _scrollY = savedScrollY;
    _zoomLevel = savedZoom;
}

void MapViewer::handleMapEvent(const SDL_Event& event, bool& running, ViewerContext& ctx) {
    const int scrollSpeed = 16;

    switch (event.type) {
        case SDL_QUIT:
            running = false;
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
                    running = false;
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
                case SDLK_e:
                    exportMapToBMP("/tmp/map_export.bmp", ctx);
                    break;
                default:
                    break;
            }
            break;
        default:
            break;
    }

    int mapWidth = 0, mapHeight = 0;
    if (_saveGame) {
        mapWidth = Colonize::MAP_WIDTH;
        mapHeight = Colonize::MAP_HEIGHT;
    } else if (_map && _map->isValid()) {
        mapWidth = _map->getWidth() - 2;
        mapHeight = _map->getHeight();
    }

    if (mapWidth > 0 && mapHeight > 0) {
        int windowWidth, windowHeight;
        SDL_GetWindowSize(ctx.getWindow(), &windowWidth, &windowHeight);

        int scaledTileSize = TILE_SIZE * _zoomLevel;
        int mapPixelWidth = mapWidth * scaledTileSize;
        int mapPixelHeight = mapHeight * scaledTileSize;

        int maxScrollX = std::max(0, mapPixelWidth - windowWidth);
        int maxScrollY = std::max(0, mapPixelHeight - windowHeight);

        _scrollX = std::max(0, std::min(_scrollX, maxScrollX));
        _scrollY = std::max(0, std::min(_scrollY, maxScrollY));
    }
}

void MapViewer::renderMap(ViewerContext& ctx) {
    int mapWidth = 0, mapHeight = 0;
    if (_saveGame) {
        mapWidth = Colonize::MAP_WIDTH;
        mapHeight = Colonize::MAP_HEIGHT;
    } else if (_map && _map->isValid()) {
        mapWidth = _map->getWidth() - 2;
        mapHeight = _map->getHeight();
    }

    if (mapWidth == 0 || mapHeight == 0) return;

    SDL_Window* window = ctx.getWindow();
    SDL_Renderer* renderer = ctx.getRenderer();

    int windowWidth, windowHeight;
    SDL_GetWindowSize(window, &windowWidth, &windowHeight);

    int scaledTileSize = TILE_SIZE * _zoomLevel;

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);

    int startTileX = _scrollX / scaledTileSize;
    int startTileY = _scrollY / scaledTileSize;
    int endTileX = std::min(startTileX + (windowWidth / scaledTileSize) + 2, mapWidth);
    int endTileY = std::min(startTileY + (windowHeight / scaledTileSize) + 2, mapHeight);

    for (int y = startTileY; y < endTileY; ++y) {
        for (int x = startTileX; x < endTileX; ++x) {
            uint8_t terrainByte = 0;
            int actualMapHeight = mapHeight;

            if (_saveGame) {
                auto tile = _saveGame->getTile(0, x, y);
                terrainByte = tile.full;
            } else if (_map && _map->isValid()) {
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

                SDL_RenderCopy(renderer, _terrainTextures[tileIndex], nullptr, &dstRect);
            }
        }
    }

    for (int y = startTileY; y < endTileY; ++y) {
        for (int x = startTileX; x < endTileX; ++x) {
            renderTerrainBlending(x, y, scaledTileSize, ctx);
        }
    }

    if (_showFeatures && !_physTextures.empty()) {
        for (int y = startTileY; y < endTileY; ++y) {
            for (int x = startTileX; x < endTileX; ++x) {
                renderShorelines(x, y, scaledTileSize, ctx);
            }
        }
    }

    if (_showFeatures && !_physTextures.empty()) {
        for (int y = startTileY; y < endTileY; ++y) {
            for (int x = startTileX; x < endTileX; ++x) {
                int lookupX = _saveGame ? x : (x + 1);
                std::vector<int> physIndices = getPhysSpriteIndices(lookupX, y);

                for (int physIdx : physIndices) {
                    if (physIdx >= 0 && physIdx < static_cast<int>(_physTextures.size()) && _physTextures[physIdx]) {
                        SDL_Rect dstRect;
                        dstRect.x = x * scaledTileSize - _scrollX;
                        dstRect.y = y * scaledTileSize - _scrollY;
                        dstRect.w = scaledTileSize;
                        dstRect.h = scaledTileSize;

                        SDL_RenderCopy(renderer, _physTextures[physIdx], nullptr, &dstRect);
                    }
                }
            }
        }
    }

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

                    SDL_RenderCopy(renderer, _physTextures[resourceIdx], nullptr, &dstRect);
                }
            }
        }
    }

    if (_showOverlay) {
        int centerTileX = (_scrollX + windowWidth / 2) / scaledTileSize;
        int centerTileY = (_scrollY + windowHeight / 2) / scaledTileSize;

        std::string info = std::to_string(centerTileX) + "," + std::to_string(centerTileY);
        ctx.renderText(info, windowWidth - 10, 10, true);
    }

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
    SDL_SetWindowTitle(window, info.c_str());

    SDL_RenderPresent(renderer);
}

void MapViewer::view(const std::string& mapFilePath, ViewerContext& ctx) {
    bool running = true;
    _scrollX = 0;
    _scrollY = 0;
    _zoomLevel = 2;
    _showOverlay = true;
    _showFeatures = true;
    _showResources = true;

    loadTerrainSprites(ctx);
    loadPhysSprites(ctx);

    std::string ext = std::filesystem::path(mapFilePath).extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });

    if (ext == ".SAV") {
        _saveGame = std::make_unique<Colonize::SaveGame>();
        if (!_saveGame->load(mapFilePath)) {
            throw std::runtime_error("Failed to load save game: " + mapFilePath);
        }
        _map = std::make_unique<Colonize::Map>();
        std::cout << "Loaded save game: " << Colonize::MAP_WIDTH << "x" << Colonize::MAP_HEIGHT << "\n";
        std::cout << "  Press 'R' to toggle resource display\n";
    } else {
        _map = std::make_unique<Colonize::Map>();
        if (!_map->load(mapFilePath)) {
            throw std::runtime_error("Failed to load map: " + mapFilePath);
        }
        std::cout << "Loaded map: " << _map->getWidth() << "x" << _map->getHeight() << "\n";
    }

    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            handleMapEvent(event, running, ctx);
        }

        renderMap(ctx);
        SDL_Delay(16);
    }

    cleanupTextures();
    _map.reset();
    _saveGame.reset();
    _terrainSprites.reset();
    _physSprites.reset();
}

void MapViewer::exportMap(const std::string& mapFilePath, const std::string& outputPath, ViewerContext& ctx) {
    _scrollX = 0;
    _scrollY = 0;
    _zoomLevel = 1;
    _showFeatures = true;
    _showResources = true;

    loadTerrainSprites(ctx);
    loadPhysSprites(ctx);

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

    int mapWidth = _saveGame ? Colonize::MAP_WIDTH : _map->getWidth();
    int mapHeight = _saveGame ? Colonize::MAP_HEIGHT : _map->getHeight();
    int tileSize = 16;
    int scaledTileSize = tileSize * _zoomLevel;

    int imageWidth = mapWidth * scaledTileSize;
    int imageHeight = mapHeight * scaledTileSize;

    std::cout << "Exporting " << imageWidth << "x" << imageHeight << " image to " << outputPath << "...\n";

    SDL_Renderer* renderer = ctx.getRenderer();
    SDL_Texture* renderTarget = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888,
                                                   SDL_TEXTUREACCESS_TARGET,
                                                   imageWidth, imageHeight);
    if (!renderTarget) {
        throw std::runtime_error("Failed to create render target: " + std::string(SDL_GetError()));
    }

    SDL_SetRenderTarget(renderer, renderTarget);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);

    for (int y = 0; y < mapHeight; ++y) {
        for (int x = 0; x < mapWidth; ++x) {
            int dataX = _saveGame ? x : (x + 1);
            int screenX = x;

            uint8_t tile = 0;
            if (_saveGame) {
                auto t = _saveGame->getTile(0, dataX, y);
                tile = t.full;
            } else if (_map->isValidCoord(dataX, y)) {
                tile = _map->getTile(dataX, y);
            }

            int tileIdx = getTileIndex(tile, y, mapHeight);
            if (tileIdx >= 0 && tileIdx < static_cast<int>(_terrainTextures.size()) && _terrainTextures[tileIdx]) {
                SDL_Rect dstRect = { screenX * scaledTileSize, y * scaledTileSize, scaledTileSize, scaledTileSize };
                SDL_RenderCopy(renderer, _terrainTextures[tileIdx], nullptr, &dstRect);
            }

            renderTerrainBlending(screenX, y, scaledTileSize, ctx);
            renderShorelines(screenX, y, scaledTileSize, ctx);

            auto indices = getPhysSpriteIndices(screenX, y);
            for (int idx : indices) {
                if (idx >= 0 && idx < static_cast<int>(_physTextures.size()) && _physTextures[idx]) {
                    SDL_Rect dstRect = { screenX * scaledTileSize, y * scaledTileSize, scaledTileSize, scaledTileSize };
                    SDL_RenderCopy(renderer, _physTextures[idx], nullptr, &dstRect);
                }
            }

            int resourceIdx = getResourceSpriteIndex(screenX, y);
            if (resourceIdx >= 0 && resourceIdx < static_cast<int>(_physTextures.size()) && _physTextures[resourceIdx]) {
                SDL_Rect dstRect = { screenX * scaledTileSize, y * scaledTileSize, scaledTileSize, scaledTileSize };
                SDL_RenderCopy(renderer, _physTextures[resourceIdx], nullptr, &dstRect);
            }
        }
    }

    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, imageWidth, imageHeight, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!surface) {
        SDL_DestroyTexture(renderTarget);
        throw std::runtime_error("Failed to create surface: " + std::string(SDL_GetError()));
    }

    if (SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888,
                             surface->pixels, surface->pitch) != 0) {
        SDL_FreeSurface(surface);
        SDL_DestroyTexture(renderTarget);
        throw std::runtime_error("Failed to read pixels: " + std::string(SDL_GetError()));
    }

    SDL_SetRenderTarget(renderer, nullptr);

    uint32_t* pixels = static_cast<uint32_t*>(surface->pixels);
    std::vector<uint8_t> rgbaPixels(imageWidth * imageHeight * 4);
    for (int i = 0; i < imageWidth * imageHeight; ++i) {
        uint32_t p = pixels[i];
        rgbaPixels[i * 4 + 0] = (p >> 16) & 0xFF;
        rgbaPixels[i * 4 + 1] = (p >> 8) & 0xFF;
        rgbaPixels[i * 4 + 2] = (p >> 0) & 0xFF;
        rgbaPixels[i * 4 + 3] = 255;
    }

    if (stbi_write_png(outputPath.c_str(), imageWidth, imageHeight, 4, rgbaPixels.data(), imageWidth * 4) == 0) {
        SDL_FreeSurface(surface);
        SDL_DestroyTexture(renderTarget);
        throw std::runtime_error("Failed to save PNG");
    }

    std::cout << "Exported to " << outputPath << "\n";

    SDL_FreeSurface(surface);
    SDL_DestroyTexture(renderTarget);

    cleanupTextures();
    _map.reset();
    _saveGame.reset();
    _terrainSprites.reset();
    _physSprites.reset();
}

