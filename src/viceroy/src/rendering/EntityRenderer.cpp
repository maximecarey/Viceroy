#include "EntityRenderer.h"
#include "FontManager.h"
#include "colonize/GameData.h"
#include "game/MovementSystem.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace Viceroy {

// ============================================================================
// Color & Palette Helpers
// ============================================================================

SDL_Color EntityRenderer::getPaletteColor(const Colonize::Palette* palette, uint8_t index, SDL_Color fallback) {
    if (palette) {
        Colonize::Color c = palette->getColor(index);
        return SDL_Color{c.r, c.g, c.b, 255};
    }
    switch (index) {
        case PaletteIndex::Black: return SDL_Color{0, 0, 0, 255};
        case PaletteIndex::White: return SDL_Color{255, 255, 255, 255};
        case PaletteIndex::TextGreen: return SDL_Color{85, 149, 52, 255};
        case PaletteIndex::TextDisabled: return SDL_Color{93, 101, 52, 255};
        case PaletteIndex::GoldEmphasis: return SDL_Color{206, 149, 52, 255};
        case PaletteIndex::GoldHighlight: return SDL_Color{255, 255, 141, 255};
        case PaletteIndex::BrownHighlight: return SDL_Color{121, 72, 52, 255};
        case PaletteIndex::BrownBorder: return SDL_Color{80, 44, 32, 255};
        case PaletteIndex::BrownSelection: return SDL_Color{60, 32, 24, 255};
        case PaletteIndex::SelectionGreen: return SDL_Color{85, 255, 85, 255};
        case PaletteIndex::SelectionGreenDark: return SDL_Color{0, 170, 0, 255};
        case PaletteIndex::ExclamCyanDark: return SDL_Color{0, 170, 170, 255};
        case PaletteIndex::ExclamCyanBright: return SDL_Color{85, 255, 255, 255};
        case PaletteIndex::LightBlue: return SDL_Color{76, 101, 174, 255};
        case PaletteIndex::StockBlue: return SDL_Color{24, 28, 125, 255};
        case PaletteIndex::StockYellow: return SDL_Color{255, 226, 44, 255};
        case PaletteIndex::DarkRed: return SDL_Color{161, 0, 0, 255};
        case PaletteIndex::InactiveBorder: return SDL_Color{64, 88, 164, 255};
        case PaletteIndex::CoinGold: return SDL_Color{226, 194, 40, 255};
        case PaletteIndex::CoinShadow: return SDL_Color{165, 125, 28, 255};
        case PaletteIndex::NationEngland: return SDL_Color{255, 0, 0, 255};
        case PaletteIndex::NationFrance: return SDL_Color{85, 85, 255, 255};
        case PaletteIndex::NationSpain: return SDL_Color{255, 255, 85, 255};
        case PaletteIndex::NationNetherlands: return SDL_Color{255, 113, 0, 255};
        case PaletteIndex::NationFranceDark: return SDL_Color{0, 0, 168, 255};
        case PaletteIndex::NationEnglandDark: return SDL_Color{168, 0, 0, 255};
        case PaletteIndex::NationNetherlandsDark: return SDL_Color{168, 72, 0, 255};
        case PaletteIndex::NationSpainDark: return SDL_Color{168, 84, 0, 255};
        case PaletteIndex::TribeInca: return SDL_Color{246, 242, 198, 255};
        case PaletteIndex::TribeAztec: return SDL_Color{198, 161, 32, 255};
        case PaletteIndex::TribeArawak: return SDL_Color{105, 137, 194, 255};
        case PaletteIndex::TribeIroquois: return SDL_Color{109, 60, 24, 255};
        case PaletteIndex::TribeCherokee: return SDL_Color{117, 165, 76, 255};
        case PaletteIndex::TribeApache: return SDL_Color{194, 174, 133, 255};
        case PaletteIndex::TribeSioux: return SDL_Color{145, 0, 0, 255};
        case PaletteIndex::TribeTupi: return SDL_Color{4, 93, 4, 255};
        default: return fallback;
    }
}

SDL_Color EntityRenderer::getPaletteColor(const AssetManager* assetManager, const FontManager* fontManager,
                                        uint8_t index, SDL_Color fallback) {
    const Colonize::Palette* pal = nullptr;
    if (fontManager && fontManager->getPalette()) {
        pal = fontManager->getPalette().get();
    } else if (assetManager && assetManager->getDefaultPalette()) {
        pal = assetManager->getDefaultPalette().get();
    }
    return getPaletteColor(pal, index, fallback);
}

// ============================================================================
// Unit Rendering & Metadata
// ============================================================================

int EntityRenderer::getCitizenSpriteIndex(uint8_t prof) {
    if (prof == 27) return 66; // Indian Convert
    if (prof == 26) return 107; // Petty Criminal
    if (prof == 25) return 106; // Indentured Servant
    if (prof == 22) return 60; // Seasoned Scout on foot
    if (prof == 23) return 102; // Veteran Dragoon on foot (Veteran Soldier)
    if (prof <= 24) return 81 + prof; // Standard professions
    return 100; // Free Colonist fallback (includes profession 19 and 28)
}

int EntityRenderer::getUnitSpriteIndex(const Colonize::UnitData& unit) {
    const uint8_t type = unit.type;
    const uint8_t prof = unit.profession;
    switch (static_cast<Colonize::UnitType>(type)) {
        case Colonize::UnitType::Colonist:
            return getCitizenSpriteIndex(prof);
        case Colonize::UnitType::Soldier:
            return (prof == 21) ? 102 : 74; // Veteran (21) vs normal (74)
        case Colonize::UnitType::Pioneer:
            return (prof == 20) ? 101 : 73; // Hardy (20) vs normal (73)
        case Colonize::UnitType::Missionary:
            return (prof == static_cast<uint8_t>(Colonize::Profession::JesuitMissionary)) ? 105 : 77;
        case Colonize::UnitType::Dragoon:
            return (prof == static_cast<uint8_t>(Colonize::Profession::VeteranSoldier) ||
                    prof == static_cast<uint8_t>(Colonize::Profession::VeteranDragoon)) ? 104 : 76;
        case Colonize::UnitType::Scout:
            return (prof == static_cast<uint8_t>(Colonize::Profession::SeasonedScout)) ? 103 : 75;
        case Colonize::UnitType::ToryRegular:
            return 125;
        case Colonize::UnitType::ContinentalCavalry:
            return 129;
        case Colonize::UnitType::ToryCavalry:
            return 126;
        case Colonize::UnitType::ContinentalArmy:
            return 128;
        case Colonize::UnitType::Treasure:
            return 16;
        case Colonize::UnitType::Artillery:
            return unit.isDamaged() ? 65 : 9; // Damaged artillery (65) vs normal (9)
        case Colonize::UnitType::WagonTrain:
            return 8;
        case Colonize::UnitType::Caravel:
            return 5;
        case Colonize::UnitType::Merchantman:
            return 6;
        case Colonize::UnitType::Galleon:
            return 7;
        case Colonize::UnitType::Privateer:
            return 14;
        case Colonize::UnitType::Frigate:
            return 15;
        case Colonize::UnitType::ManOWar:
            return 127;
        case Colonize::UnitType::Brave:
            return 109;
        case Colonize::UnitType::ArmedBrave:
            return 110;
        case Colonize::UnitType::MountedBrave:
            return 111;
        case Colonize::UnitType::MountedWarrior:
            return 112;
        default:
            return 100; // Colonist fallback
    }
}

SDL_Color EntityRenderer::getUnitNationColor(const Colonize::UnitData& unit,
                                            const Colonize::Palette* palette,
                                            const Colonize::GameData* gameData,
                                            int humanNation) {
    const bool isForeignPrivateer =
        (unit.type == static_cast<uint8_t>(Colonize::UnitType::Privateer)) &&
        (humanNation < 0 || unit.owner != static_cast<uint8_t>(humanNation));
    if (isForeignPrivateer) {
        return getPaletteColor(palette, PaletteIndex::PrivateerDark, SDL_Color{36, 36, 36, 255});
    }

    if (unit.owner < 4) {
        static const uint8_t defaultEuroIndices[4] = {
            PaletteIndex::NationEngland,
            PaletteIndex::NationFrance,
            PaletteIndex::NationSpain,
            PaletteIndex::NationNetherlands
        };
        uint8_t colorIdx = defaultEuroIndices[unit.owner];
        if (gameData && unit.owner < gameData->getCountries().size()) {
            colorIdx = static_cast<uint8_t>(gameData->getCountries()[unit.owner].colorIndex);
        }
        static const SDL_Color defaultEuroColors[4] = {
            {255, 0, 0, 255}, {85, 85, 255, 255}, {255, 255, 85, 255}, {255, 113, 0, 255}
        };
        return getPaletteColor(palette, colorIdx, defaultEuroColors[unit.owner]);
    }

    const int tribeIdx = (unit.owner >= 4 && unit.owner < 12) ? (unit.owner - 4) : 0;
    static const uint8_t defaultTribeIndices[8] = {
        PaletteIndex::TribeInca,
        PaletteIndex::TribeAztec,
        PaletteIndex::TribeArawak,
        PaletteIndex::TribeIroquois,
        PaletteIndex::TribeCherokee,
        PaletteIndex::TribeApache,
        PaletteIndex::TribeSioux,
        PaletteIndex::TribeTupi
    };
    uint8_t colorIdx = defaultTribeIndices[tribeIdx];
    if (gameData && tribeIdx < static_cast<int>(gameData->getTribes().size())) {
        colorIdx = static_cast<uint8_t>(gameData->getTribes()[tribeIdx].colorIndex);
    }
    static const SDL_Color defaultTribeColors[8] = {
        {246, 242, 198, 255}, {198, 161, 32, 255}, {105, 137, 194, 255}, {109, 60, 24, 255},
        {117, 165, 76, 255}, {194, 174, 133, 255}, {145, 0, 0, 255}, {4, 93, 4, 255}
    };
    return getPaletteColor(palette, colorIdx, defaultTribeColors[tribeIdx]);
}

SDL_Color EntityRenderer::getUnitNationDarkColor(const Colonize::UnitData& unit,
                                                const Colonize::Palette* palette,
                                                const Colonize::GameData* gameData,
                                                int humanNation) {
    const bool isForeignPrivateer =
        (unit.type == static_cast<uint8_t>(Colonize::UnitType::Privateer)) &&
        (humanNation < 0 || unit.owner != static_cast<uint8_t>(humanNation));
    if (isForeignPrivateer) {
        return getPaletteColor(palette, PaletteIndex::Black, SDL_Color{0, 0, 0, 255});
    }

    if (unit.owner < 4) {
        static const uint8_t defaultEuroDarkIndices[4] = {
            PaletteIndex::NationEnglandDark,     // 4 (Dark Red)
            PaletteIndex::NationFranceDark,      // 1 (Dark Blue)
            PaletteIndex::NationSpainDark,       // 6 (Dark Yellow / Brown)
            PaletteIndex::NationNetherlandsDark  // 5 (Dark Orange / Brown)
        };
        uint8_t colorIdx = defaultEuroDarkIndices[unit.owner];
        if (gameData && unit.owner < gameData->getCountries().size()) {
            uint8_t lightIdx = static_cast<uint8_t>(gameData->getCountries()[unit.owner].colorIndex);
            colorIdx = (lightIdx >= 8) ? (lightIdx - 8) : defaultEuroDarkIndices[unit.owner];
        }
        static const SDL_Color defaultEuroDarkColors[4] = {
            {168, 0, 0, 255}, {0, 0, 168, 255}, {168, 84, 0, 255}, {168, 72, 0, 255}
        };
        return getPaletteColor(palette, colorIdx, defaultEuroDarkColors[unit.owner]);
    }

    return getPaletteColor(palette, PaletteIndex::Black, SDL_Color{0, 0, 0, 255});
}

SDL_Color EntityRenderer::getUnitOrderTextColor(const Colonize::UnitData& unit,
                                               const Colonize::Palette* palette,
                                               const Colonize::GameData* gameData,
                                               int humanNation) {
    if (unit.order == 1 /* UnitActionSystem::kOrderSentry */ ||
        unit.order == 6 /* UnitActionSystem::kOrderFortified */) {
        return getUnitNationDarkColor(unit, palette, gameData, humanNation);
    }
    return getPaletteColor(palette, PaletteIndex::Black, SDL_Color{0, 0, 0, 255});
}

char EntityRenderer::getUnitOrderShortcut(uint8_t order, const Colonize::GameData* gameData) {
    if (gameData && order < gameData->getOrders().size()) {
        return gameData->getOrders()[order].shortcut;
    }
    switch (order) {
        case 1: return 'S'; // Sentry
        case 2: return 'T'; // Trade Route
        case 3: return 'G'; // Go To
        case 4: return 'L'; // Live In Village
        case 5: return 'F'; // Fortify
        case 6: return 'F'; // Fortified
        case 7: return 'B'; // Build Colony
        case 8: return 'P'; // Clear/Plow
        case 9: return 'R'; // Build Road
        default: return '-'; // No orders assigned
    }
}

std::string EntityRenderer::getUnitOrderName(uint8_t order, const Colonize::GameData* gameData) {
    if (gameData && order < gameData->getOrders().size()) {
        return gameData->getOrders()[order].name;
    }
    switch (order) {
        case 0: return "No Orders";
        case 1: return "Sentry";
        case 2: return "Trade Route";
        case 3: return "Go To";
        case 4: return "Live In Village";
        case 5: return "Fortify";
        case 6: return "Fortified";
        case 7: return "Build Colony";
        case 8: return "Clear/Plow";
        case 9: return "Build Road";
        default: return "No Orders";
    }
}

int EntityRenderer::getUnitShadowOffsetX(float zoomFactor, float scaleX) {
    return std::max(1, static_cast<int>(std::lround(2.0f * zoomFactor * scaleX)));
}

SDL_Point EntityRenderer::getUnitBadgeNativeOffset(const Colonize::UnitData& unit, int spriteW) {
    const auto uType = static_cast<Colonize::UnitType>(unit.type);
    const bool isDamagedArtillery = (uType == Colonize::UnitType::Artillery && unit.isDamaged());

    if (isDamagedArtillery) {
        return {10, 3};
    }
    if (uType == Colonize::UnitType::Artillery ||
        uType == Colonize::UnitType::Treasure ||
        uType == Colonize::UnitType::WagonTrain) {
        return {6, 0};
    }
    if (uType == Colonize::UnitType::Frigate ||
        uType == Colonize::UnitType::Galleon ||
        uType == Colonize::UnitType::Privateer ||
        uType == Colonize::UnitType::ManOWar) {
        return {10, 0};
    }
    if (uType == Colonize::UnitType::Dragoon ||
        uType == Colonize::UnitType::Scout ||
        uType == Colonize::UnitType::ContinentalCavalry ||
        uType == Colonize::UnitType::ToryCavalry ||
        uType == Colonize::UnitType::MountedBrave ||
        uType == Colonize::UnitType::MountedWarrior ||
        uType == Colonize::UnitType::Caravel ||
        uType == Colonize::UnitType::Merchantman) {
        return {0, 0};
    }

    const bool isWide = (spriteW >= 12);
    return {isWide ? 0 : 10, isWide ? 0 : 8};
}

void EntityRenderer::clearOrderGlyphCache(std::unordered_map<uint32_t, SDL_Texture*>& glyphCache) {
    for (auto& [key, texture] : glyphCache) {
        if (texture) {
            SDL_DestroyTexture(texture);
        }
    }
    glyphCache.clear();
}

void EntityRenderer::renderUnitComposite(SDL_Renderer* renderer,
                                        const CachedSpriteSheet& icons,
                                        const Colonize::Font* tinyFont,
                                        std::unordered_map<uint32_t, SDL_Texture*>& glyphCache,
                                        const Colonize::UnitData& unit,
                                        int screenCellX, int screenCellY,
                                        float zoomFactor, float scaleX, float scaleY,
                                        bool isStacked,
                                        const Colonize::Palette* palette,
                                        const Colonize::GameData* gameData,
                                        int humanNation) {
    const int spriteIdx = getUnitSpriteIndex(unit);
    if (spriteIdx < 0) return;

    SDL_Texture* unitTex = icons.getSprite(static_cast<size_t>(spriteIdx));
    if (!unitTex) return;

    int spriteW = 16;
    int spriteH = 16;
    if (icons.data && static_cast<size_t>(spriteIdx) < icons.data->getSpriteCount()) {
        spriteW = icons.data->getSprite(static_cast<size_t>(spriteIdx)).getWidth();
        spriteH = icons.data->getSprite(static_cast<size_t>(spriteIdx)).getHeight();
    } else {
        SDL_QueryTexture(unitTex, nullptr, nullptr, &spriteW, &spriteH);
    }

    const bool isWide = (spriteW >= 12);
    const int nativeUnitOffsetX = isWide ? (16 - spriteW) : ((16 - spriteW) / 2);
    const int nativeUnitOffsetY = (16 - spriteH);

    const int unitDstX = screenCellX + static_cast<int>(std::lround(nativeUnitOffsetX * zoomFactor * scaleX));
    const int unitDstY = screenCellY + static_cast<int>(std::lround(nativeUnitOffsetY * zoomFactor * scaleY));
    const int unitDstW = static_cast<int>(std::lround(spriteW * zoomFactor * scaleX));
    const int unitDstH = static_cast<int>(std::lround(spriteH * zoomFactor * scaleY));
    SDL_Rect unitDstRect{unitDstX, unitDstY, unitDstW, unitDstH};

    // 1. Render drop-shadow (2 DOS px left) using black silhouette mask
    const int shadowOffsetX = getUnitShadowOffsetX(zoomFactor, scaleX);
    SDL_Rect shadowDstRect{unitDstX - shadowOffsetX, unitDstY, unitDstW, unitDstH};
    SDL_SetTextureColorMod(unitTex, 0, 0, 0);
    SDL_RenderCopy(renderer, unitTex, nullptr, &shadowDstRect);
    SDL_SetTextureColorMod(unitTex, 255, 255, 255);

    // 2. Render nation order badge (6x8 DOS px) with scaled pixels
    const SDL_Point badgeOffset = getUnitBadgeNativeOffset(unit, spriteW);
    const int badgeNativeX = badgeOffset.x;
    const int badgeNativeY = badgeOffset.y;
    const int badgeNativeW = 6;
    const int badgeNativeH = 8;

    const int badgeScreenX = screenCellX + static_cast<int>(std::lround(badgeNativeX * zoomFactor * scaleX));
    const int badgeScreenY = screenCellY + static_cast<int>(std::lround(badgeNativeY * zoomFactor * scaleY));
    const int badgeScreenW = std::max(1, static_cast<int>(std::lround(badgeNativeW * zoomFactor * scaleX)));
    const int badgeScreenH = std::max(1, static_cast<int>(std::lround(badgeNativeH * zoomFactor * scaleY)));

    const int borderW = std::max(1, static_cast<int>(std::lround(1.0f * zoomFactor * scaleX)));
    const int borderH = std::max(1, static_cast<int>(std::lround(1.0f * zoomFactor * scaleY)));

    const SDL_Color blackCol = getPaletteColor(palette, PaletteIndex::Black, SDL_Color{0, 0, 0, 255});
    const SDL_Color nationColor = getUnitNationColor(unit, palette, gameData, humanNation);

    // If stacked, draw stacked card frame behind badge with scaled stroke
    if (isStacked) {
        const int stackOffX = std::max(1, static_cast<int>(std::lround(1.0f * zoomFactor * scaleX)));
        const int stackOffY = std::max(1, static_cast<int>(std::lround(1.0f * zoomFactor * scaleY)));
        const int stackX = (badgeNativeX >= 10) ? (badgeScreenX - stackOffX) : (badgeScreenX + stackOffX);
        const int stackY = (badgeNativeY >= 8) ? (badgeScreenY - stackOffY) : (badgeScreenY + stackOffY);

        SDL_SetRenderDrawColor(renderer, blackCol.r, blackCol.g, blackCol.b, 255);
        SDL_Rect stackTop{stackX, stackY, badgeScreenW, borderH};
        SDL_Rect stackBottom{stackX, stackY + badgeScreenH - borderH, badgeScreenW, borderH};
        SDL_Rect stackLeft{stackX, stackY + borderH, borderW, std::max(0, badgeScreenH - 2 * borderH)};
        SDL_Rect stackRight{stackX + badgeScreenW - borderW, stackY + borderH, borderW, std::max(0, badgeScreenH - 2 * borderH)};
        SDL_RenderFillRect(renderer, &stackTop);
        SDL_RenderFillRect(renderer, &stackBottom);
        if (stackLeft.h > 0) {
            SDL_RenderFillRect(renderer, &stackLeft);
            SDL_RenderFillRect(renderer, &stackRight);
        }
    }

    // Outer black rectangle (scaled border)
    SDL_Rect outerRect{badgeScreenX, badgeScreenY, badgeScreenW, badgeScreenH};
    SDL_SetRenderDrawColor(renderer, blackCol.r, blackCol.g, blackCol.b, 255);
    SDL_RenderFillRect(renderer, &outerRect);

    // Inset nation color fill
    const int innerW = badgeScreenW - 2 * borderW;
    const int innerH = badgeScreenH - 2 * borderH;
    if (innerW > 0 && innerH > 0) {
        SDL_Rect innerRect{badgeScreenX + borderW, badgeScreenY + borderH, innerW, innerH};
        SDL_SetRenderDrawColor(renderer, nationColor.r, nationColor.g, nationColor.b, 255);
        SDL_RenderFillRect(renderer, &innerRect);
    }

    // 3. Render order letter inside badge ('X' for foreign privateers; loaded cargo holds 0-6 for foreign ships; nation dark tone for fortified units)
    const bool isForeignPrivateer =
        (unit.type == static_cast<uint8_t>(Colonize::UnitType::Privateer)) &&
        (humanNation < 0 || unit.owner != static_cast<uint8_t>(humanNation));
    char orderChar = isForeignPrivateer ? 'X' : getUnitOrderShortcut(unit.order, gameData);
    if (!isForeignPrivateer && gameData && MovementSystem::isNavalUnit(*gameData, unit.type) &&
        (humanNation < 0 || unit.owner != static_cast<uint8_t>(humanNation))) {
        int loadedHolds = 0;
        const int activeHolds = unit.getActiveCommodityHoldCount();
        for (int h = 0; h < activeHolds; ++h) {
            if (unit.cargoHold[h] > 0) {
                loadedHolds++;
            }
        }
        orderChar = static_cast<char>('0' + std::clamp(loadedHolds, 0, 6));
    }
    const SDL_Color orderTextColor = getUnitOrderTextColor(unit, palette, gameData, humanNation);
    if (tinyFont && innerW >= 2 && innerH >= 3) {
        const uint32_t glyphKey = (static_cast<uint8_t>(orderChar) << 24) |
                                  (static_cast<uint32_t>(orderTextColor.r) << 16) |
                                  (static_cast<uint32_t>(orderTextColor.g) << 8) |
                                  static_cast<uint32_t>(orderTextColor.b);
        SDL_Texture* glyphTex = nullptr;
        auto it = glyphCache.find(glyphKey);
        if (it != glyphCache.end()) {
            glyphTex = it->second;
        } else {
            Colonize::TextRenderOptions opts;
            opts.textColor = Colonize::RGBA{orderTextColor.r, orderTextColor.g, orderTextColor.b, 255};
            opts.highlightColor = Colonize::RGBA{0, 0, 0, 0};
            opts.shadowColor = Colonize::RGBA{0, 0, 0, 0};
            Colonize::RenderedText rt = tinyFont->renderText(std::string(1, orderChar), opts);
            if (rt.width > 0 && rt.height > 0 && !rt.pixels.empty()) {
                int minX = rt.width, maxX = -1, minY = rt.height, maxY = -1;
                for (int y = 0; y < rt.height; ++y) {
                    for (int x = 0; x < rt.width; ++x) {
                        if (rt.pixels[y * rt.width + x].a > 0) {
                            minX = std::min(minX, x);
                            maxX = std::max(maxX, x);
                            minY = std::min(minY, y);
                            maxY = std::max(maxY, y);
                        }
                    }
                }
                if (maxX >= minX && maxY >= minY) {
                    const int cropW = maxX - minX + 1;
                    const int cropH = maxY - minY + 1;
                    std::vector<Colonize::RGBA> croppedPixels(static_cast<size_t>(cropW) * cropH);
                    for (int y = 0; y < cropH; ++y) {
                        for (int x = 0; x < cropW; ++x) {
                            croppedPixels[y * cropW + x] = rt.pixels[(minY + y) * rt.width + (minX + x)];
                        }
                    }
                    SDL_Surface* glyphSurf = SDL_CreateRGBSurfaceWithFormat(0, cropW, cropH, 32, SDL_PIXELFORMAT_RGBA32);
                    if (glyphSurf) {
                        std::memcpy(glyphSurf->pixels, croppedPixels.data(), croppedPixels.size() * sizeof(Colonize::RGBA));
                        glyphTex = SDL_CreateTextureFromSurface(renderer, glyphSurf);
                        SDL_FreeSurface(glyphSurf);
                        if (glyphTex) {
                            SDL_SetTextureBlendMode(glyphTex, SDL_BLENDMODE_BLEND);
                            glyphCache[glyphKey] = glyphTex;
                        }
                    }
                }
            }
        }

        if (glyphTex) {
            int gw = 0, gh = 0;
            SDL_QueryTexture(glyphTex, nullptr, nullptr, &gw, &gh);
            const int drawGW = std::max(1, static_cast<int>(std::lround(gw * zoomFactor * scaleX)));
            const int drawGH = std::max(1, static_cast<int>(std::lround(gh * zoomFactor * scaleY)));
            const int glyphDstX = badgeScreenX + (badgeScreenW - drawGW) / 2;
            const int glyphDstY = badgeScreenY + (badgeScreenH - drawGH) / 2;
            SDL_Rect glyphDstRect{glyphDstX, glyphDstY, drawGW, drawGH};
            SDL_RenderCopy(renderer, glyphTex, nullptr, &glyphDstRect);
        }
    }

    // 4. Unit sprite on top
    SDL_RenderCopy(renderer, unitTex, nullptr, &unitDstRect);
}

void EntityRenderer::renderUnitCompositeVirtual(SDL_Renderer* renderer,
                                               const CachedSpriteSheet& icons,
                                               const Colonize::Font* tinyFont,
                                               std::unordered_map<uint32_t, SDL_Texture*>& glyphCache,
                                               const Colonize::UnitData& unit,
                                               int virtualX, int virtualY,
                                               float scaleX, float scaleY,
                                               bool isStacked,
                                               const Colonize::Palette* palette,
                                               const Colonize::GameData* gameData,
                                               int humanNation) {
    const int screenCellX = static_cast<int>(std::lround(virtualX * scaleX));
    const int screenCellY = static_cast<int>(std::lround(virtualY * scaleY));
    renderUnitComposite(renderer, icons, tinyFont, glyphCache, unit,
                        screenCellX, screenCellY, 1.0f, scaleX, scaleY,
                        isStacked, palette, gameData, humanNation);
}

// ============================================================================
// Colony Rendering & Metadata
// ============================================================================

int EntityRenderer::getColonySpriteIndex(uint8_t stockadeLevel) {
    if (stockadeLevel >= 4 || stockadeLevel == 7) {
        return 2; // Fortress
    } else if (stockadeLevel == 2 || stockadeLevel == 3) {
        return 1; // Fort
    } else if (stockadeLevel == 1) {
        return 0; // Stockade
    }
    return 3; // Basic colony
}

void EntityRenderer::renderColony(SDL_Renderer* renderer,
                                 const CachedSpriteSheet& icons,
                                 uint8_t stockadeLevel, uint8_t nation,
                                 int targetX, int targetY,
                                 float zoomFactor, float scaleX, float scaleY,
                                 bool centerOverCell,
                                 int cellW, int cellH,
                                 bool targetInScreenPixels) {
    const int spriteIdx = getColonySpriteIndex(stockadeLevel);
    SDL_Texture* tex = icons.getSprite(static_cast<size_t>(spriteIdx));
    if (!tex) return;

    int spriteW = 21;
    int spriteH = 16;
    if (icons.data && static_cast<size_t>(spriteIdx) < icons.data->getSpriteCount()) {
        spriteW = icons.data->getSprite(static_cast<size_t>(spriteIdx)).getWidth();
        spriteH = icons.data->getSprite(static_cast<size_t>(spriteIdx)).getHeight();
    } else {
        SDL_QueryTexture(tex, nullptr, nullptr, &spriteW, &spriteH);
    }

    int dstX = 0, dstY = 0, dstW = 0, dstH = 0;
    int flagX = 0, flagY = 0, flagW = 0, flagH = 0;

    if (centerOverCell) {
        // Center horizontally over target cell (16x16 by default, or 24x24 for mini-map)
        const float scaledSpriteW = spriteW * zoomFactor;
        const float scaledSpriteH = spriteH * zoomFactor;
        const float nativeOffX = (static_cast<float>(cellW) - scaledSpriteW) / 2.0f;
        const float nativeOffY = (static_cast<float>(cellH) - scaledSpriteH);
        dstX = static_cast<int>(std::lround((targetX + nativeOffX) * scaleX));
        dstY = static_cast<int>(std::lround((targetY + nativeOffY) * scaleY));
        dstW = static_cast<int>(std::lround(scaledSpriteW * scaleX));
        dstH = static_cast<int>(std::lround(scaledSpriteH * scaleY));

        if (cellW == 24) {
            flagX = static_cast<int>(std::lround((targetX + 6.0f) * scaleX));
            flagY = static_cast<int>(std::lround(targetY * scaleY));
            flagW = static_cast<int>(std::lround(6.0f * scaleX));
            flagH = static_cast<int>(std::lround(5.0f * scaleY));
        } else {
            flagX = dstX + static_cast<int>(std::lround(5.0f * zoomFactor * scaleX));
            flagY = dstY;
            flagW = static_cast<int>(std::lround(6.0f * zoomFactor * scaleX));
            flagH = static_cast<int>(std::lround(5.0f * zoomFactor * scaleY));
        }
    } else {
        // Direct screen-pixel or virtual coordinates (e.g. sidebar)
        dstX = targetInScreenPixels ? targetX : static_cast<int>(std::lround(targetX * scaleX));
        dstY = targetInScreenPixels ? targetY : static_cast<int>(std::lround(targetY * scaleY));
        dstW = static_cast<int>(std::lround(spriteW * scaleX));
        dstH = static_cast<int>(std::lround(spriteH * scaleY));

        flagX = dstX + static_cast<int>(std::lround(5.0f * scaleX));
        flagY = dstY;
        flagW = static_cast<int>(std::lround(6.0f * scaleX));
        flagH = static_cast<int>(std::lround(5.0f * scaleY));
    }

    const SDL_Rect dstRect{dstX, dstY, dstW, dstH};
    SDL_RenderCopy(renderer, tex, nullptr, &dstRect);

    // Mini-flag on flagpole if European nation < 4
    if (nation < 4) {
        const int flagSpriteIdx = 118 + nation;
        SDL_Texture* flagTex = icons.getSprite(static_cast<size_t>(flagSpriteIdx));
        if (flagTex) {
            const SDL_Rect flagRect{flagX, flagY, flagW, flagH};
            SDL_RenderCopy(renderer, flagTex, nullptr, &flagRect);
        }
    }
}

// ============================================================================
// Native Village Rendering & Metadata
// ============================================================================

namespace {

uint8_t resolveEuroColorIndex(int nationIdx, const Colonize::GameData* gameData) {
    static const uint8_t defaultEuroIndices[4] = {
        PaletteIndex::NationEngland,
        PaletteIndex::NationFrance,
        PaletteIndex::NationSpain,
        PaletteIndex::NationNetherlands
    };
    const int idx = nationIdx & 0x03;
    if (gameData && idx < static_cast<int>(gameData->getCountries().size())) {
        return static_cast<uint8_t>(gameData->getCountries()[idx].colorIndex);
    }
    return defaultEuroIndices[idx];
}

SDL_Color defaultEuroFallbackColor(int nationIdx) {
    static const SDL_Color defaultEuroColors[4] = {
        {255, 0, 0, 255}, {85, 85, 255, 255}, {255, 255, 85, 255}, {255, 113, 0, 255}
    };
    return defaultEuroColors[nationIdx & 0x03];
}

} // namespace

uint8_t EntityRenderer::resolveTribeColorIndex(int tribeIdx, const Colonize::GameData* gameData) {
    static const uint8_t defaultTribeIndices[8] = {
        PaletteIndex::TribeInca,
        PaletteIndex::TribeAztec,
        PaletteIndex::TribeArawak,
        PaletteIndex::TribeIroquois,
        PaletteIndex::TribeCherokee,
        PaletteIndex::TribeApache,
        PaletteIndex::TribeSioux,
        PaletteIndex::TribeTupi
    };
    const int idx = tribeIdx & 0x07;
    if (gameData && idx < static_cast<int>(gameData->getTribes().size())) {
        return static_cast<uint8_t>(gameData->getTribes()[idx].colorIndex);
    }
    return defaultTribeIndices[idx];
}

int EntityRenderer::getIndianVillageSpriteIndex(uint8_t nation) {
    const int normalized = (nation >= 4) ? (nation - 4) : nation;
    switch (normalized) {
        case 0: // Inca
            return 13; // Stone City
        case 1: // Aztec
            return 12; // Step Pyramid
        case 2: // Arawak
        case 3: // Iroquois
        case 4: // Cherokee
            return 11; // Longhouse / Village
        case 5: // Apache
        case 6: // Sioux
        case 7: // Tupi
        default:
            return 10; // Camp / Teepee
    }
}

void EntityRenderer::renderIndianVillage(SDL_Renderer* renderer,
                                        const CachedSpriteSheet& icons,
                                        uint8_t nation, int mission, bool isCapital,
                                        int targetX, int targetY,
                                        float zoomFactor, float scaleX, float scaleY,
                                        bool centerOverCell,
                                        const Colonize::Palette* palette,
                                        const Colonize::GameData* gameData,
                                        int exclamCount,
                                        uint8_t exclamColor,
                                        int rivalNationBg,
                                        int exclamThreatValue,
                                        bool targetInScreenPixels) {
    const int spriteIdx = getIndianVillageSpriteIndex(nation);
    SDL_Texture* tex = icons.getSprite(static_cast<size_t>(spriteIdx));
    if (!tex) return;

    int spriteW = 21;
    int spriteH = 16;
    if (icons.data && static_cast<size_t>(spriteIdx) < icons.data->getSpriteCount()) {
        spriteW = icons.data->getSprite(static_cast<size_t>(spriteIdx)).getWidth();
        spriteH = icons.data->getSprite(static_cast<size_t>(spriteIdx)).getHeight();
    } else {
        SDL_QueryTexture(tex, nullptr, nullptr, &spriteW, &spriteH);
    }

    const float effScaleX = centerOverCell ? (zoomFactor * scaleX) : scaleX;
    const float effScaleY = centerOverCell ? (zoomFactor * scaleY) : scaleY;

    int dstX = 0, dstY = 0, dstW = 0, dstH = 0;
    if (centerOverCell) {
        const int nativeOffX = (16 - spriteW) / 2;
        const int nativeOffY = (16 - spriteH);
        dstX = targetX + static_cast<int>(std::lround(nativeOffX * effScaleX));
        dstY = targetY + static_cast<int>(std::lround(nativeOffY * effScaleY));
    } else {
        dstX = targetInScreenPixels ? targetX : static_cast<int>(std::lround(targetX * scaleX));
        dstY = targetInScreenPixels ? targetY : static_cast<int>(std::lround(targetY * scaleY));
    }
    dstW = static_cast<int>(std::lround(spriteW * effScaleX));
    dstH = static_cast<int>(std::lround(spriteH * effScaleY));

    const int starX = dstX + static_cast<int>(std::lround(2.0f * effScaleX));
    const int starY = dstY;
    const int starW = static_cast<int>(std::lround(16.0f * effScaleX));
    const int starH = static_cast<int>(std::lround(16.0f * effScaleY));

    const SDL_Rect dstRect{dstX, dstY, dstW, dstH};
    SDL_RenderCopy(renderer, tex, nullptr, &dstRect);

    auto drawRelPixel = [&](int rx, int ry, int rw, int rh, SDL_Color col) {
        const SDL_Rect r{
            dstX + static_cast<int>(std::lround(rx * effScaleX)),
            dstY + static_cast<int>(std::lround(ry * effScaleY)),
            std::max(1, static_cast<int>(std::lround(rw * effScaleX))),
            std::max(1, static_cast<int>(std::lround(rh * effScaleY)))
        };
        SDL_SetRenderDrawColor(renderer, col.r, col.g, col.b, 255);
        SDL_RenderFillRect(renderer, &r);
    };

    // Tribal roof/wall color accents (VICEROY.EXE 0x03e6d..0x04037)
    const int normTribe = (nation >= 4) ? (nation - 4) : nation;
    const SDL_Color tribeColor = getPaletteColor(palette, resolveTribeColorIndex(normTribe, gameData), SDL_Color{109, 60, 24, 255});
    if (spriteIdx == 10) {
        drawRelPixel(5, 4, 1, 1, tribeColor);
        drawRelPixel(14, 4, 1, 1, tribeColor);
        drawRelPixel(11, 6, 1, 1, tribeColor);
    } else if (spriteIdx == 11) {
        drawRelPixel(6, 9, 2, 1, tribeColor);
        drawRelPixel(11, 11, 3, 1, tribeColor);
    }

    // Capital star overlay (16x16) drawn behind exclamation marks and mission cross
    if (isCapital) {
        SDL_Texture* starTex = icons.getSprite(17);
        if (starTex) {
            const SDL_Rect starRect{starX, starY, starW, starH};
            SDL_RenderCopy(renderer, starTex, nullptr, &starRect);
        }
    }

    const SDL_Color blackColor = getPaletteColor(palette, PaletteIndex::Black, SDL_Color{0, 0, 0, 255});
    int curX = 8; // VICEROY.EXE 0x04073

    // Exclamation indicators: 3x7 outlined marks centered over the village (VICEROY.EXE 0x0407d..0x0415c)
    if (exclamCount > 0) {
        const bool hasRivalBg = (rivalNationBg >= 0 && rivalNationBg < 4);
        const SDL_Color bgColor = hasRivalBg
            ? getPaletteColor(palette, resolveEuroColorIndex(rivalNationBg, gameData), defaultEuroFallbackColor(rivalNationBg))
            : blackColor;

        int rem = (exclamThreatValue >= 0) ? exclamThreatValue : (std::clamp(exclamCount, 1, 3) * 4 - 1);
        if (hasRivalBg && exclamThreatValue < 0) {
            rem = 0;
        }

        int drawn = 0;
        while (rem >= 0 && drawn < 3) {
            uint8_t curFgIdx = exclamColor;
            if (rem <= 2 && curFgIdx >= 8 && curFgIdx <= 15) {
                curFgIdx = static_cast<uint8_t>(curFgIdx - 8);
            }
            const SDL_Color markColor = getPaletteColor(palette, curFgIdx, SDL_Color{85, 255, 85, 255});
            drawRelPixel(curX, 4, 3, 7, bgColor);
            drawRelPixel(curX + 1, 5, 1, 5, markColor);
            drawRelPixel(curX + 1, 8, 1, 1, bgColor);
            curX += 2;
            rem -= 4;
            ++drawn;
        }
        curX += 2; // 1px gap after final 3px mark before inline mission cross
    }

    // Inline 5x6 mission cross immediately right of exclamation marks (VICEROY.EXE 0x041a8..0x04237)
    if (mission >= 0 && mission != -1 && static_cast<uint8_t>(mission) != 0xFF) {
        const int nationIdx = mission & 0x03;
        uint8_t colorIdx = resolveEuroColorIndex(nationIdx, gameData);
        if (gameData != nullptr && (mission & 0x10) == 0 && colorIdx >= 8) {
            colorIdx = static_cast<uint8_t>(colorIdx - 8);
        }
        const SDL_Color crossColor = getPaletteColor(palette, colorIdx, defaultEuroFallbackColor(nationIdx));

        drawRelPixel(curX, 5, 5, 6, blackColor);
        drawRelPixel(curX + 2, 6, 1, 4, crossColor); // Vertical stem
        drawRelPixel(curX + 1, 7, 3, 1, crossColor); // Horizontal arm
    }
}

} // namespace Viceroy
