#include "GameMenu.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <unordered_map>

#include "AssetManager.h"
#include "Screen.h"

namespace Viceroy {

namespace {

constexpr int kBarTextY = 2;
constexpr int kLeftIndent = 13;
constexpr int kSectionGap = 16;
constexpr int kPediaX = 255;
constexpr int kDropEntryPadY = 1;
constexpr int kDropEntryPadX = 3;
constexpr int kDropContentPadX = 1;
constexpr int kDropContentPadY = 1;
constexpr int kDropOuterPadY = 1;

constexpr FontType kMenuFont = FontType::Tiny;

void fillScaledRect(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    SDL_Rect rect{x, y, w, h};
    SDL_RenderFillRect(renderer, &rect);
}

void drawScaledFrame(SDL_Renderer* renderer, const SDL_Rect& rect, int thickness, SDL_Color color) {
    fillScaledRect(renderer, rect.x, rect.y, rect.w, thickness, color);
    fillScaledRect(renderer, rect.x, rect.y + rect.h - thickness, rect.w, thickness, color);
    fillScaledRect(renderer, rect.x, rect.y, thickness, rect.h, color);
    fillScaledRect(renderer, rect.x + rect.w - thickness, rect.y, thickness, rect.h, color);
}

Colonize::FormattedText sanitizeFormattedText(const Colonize::FormattedText& input) {
    Colonize::FormattedText output = input;
    for (auto& span : output.spans) {
        span.text.erase(std::remove(span.text.begin(), span.text.end(), '#'), span.text.end());
    }
    return output;
}

std::vector<char> extractHotkeys(const Colonize::FormattedText& text) {
    std::vector<char> hotkeys;
    const std::string rawText = text.getFormattedText();
    for (size_t index = 0; index + 1 < rawText.size(); ++index) {
        if (rawText[index] != '~') {
            continue;
        }
        hotkeys.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(rawText[index + 1]))));
    }
    return hotkeys;
}

void drawMenuLabel(Screen& screen,
                   SDL_Renderer* renderer,
                   const Colonize::FormattedText& formatted,
                   int x,
                   int y,
                   SDL_Color textColor,
                   SDL_Color hotkeyColor) {
    float scaleX = 2.0f;
    if (auto* dialogRenderer = screen.getDialogRenderer()) {
        scaleX = dialogRenderer->getScaleX();
    }

    int cursorX = x;
    for (const auto& span : formatted.spans) {
        if (span.text.empty()) {
            continue;
        }

        bool highlightNext = false;
        for (size_t index = 0; index < span.text.size(); ++index) {
            char c = span.text[index];
            if (c == '~' && index + 1 < span.text.size()) {
                highlightNext = true;
                continue;
            }

            const std::string glyph(1, c);
            const SDL_Color color = highlightNext ? hotkeyColor : textColor;
            screen.drawText(renderer, glyph, cursorX, y, color, kMenuFont);
            cursorX += static_cast<int>(screen.measureText(glyph, kMenuFont) * scaleX);
            highlightNext = false;
        }
    }
}

void fillTiledRect(Screen& screen, SDL_Renderer* renderer, const SDL_Rect& rect) {
    if (!screen.getAssetManager()) {
        return;
    }

    const CachedSpriteSheet* woodTile = screen.getAssetManager()->loadSpriteSheet("WOODTILE.SS");
    if (!woodTile) {
        return;
    }

    SDL_Texture* tile = woodTile->getSprite(0);
    if (!tile) {
        return;
    }

    int tileW = 0;
    int tileH = 0;
    SDL_QueryTexture(tile, nullptr, nullptr, &tileW, &tileH);
    if (tileW <= 0 || tileH <= 0) {
        return;
    }

    float scaleX = 2.0f;
    float scaleY = 2.0f;
    if (auto* dialogRenderer = screen.getDialogRenderer()) {
        scaleX = dialogRenderer->getScaleX();
        scaleY = dialogRenderer->getScaleY();
    }

    const int scaledTileW = std::max(1, static_cast<int>(tileW * scaleX));
    const int scaledTileH = std::max(1, static_cast<int>(tileH * scaleY));

    for (int y = rect.y; y < rect.y + rect.h; y += scaledTileH) {
        for (int x = rect.x; x < rect.x + rect.w; x += scaledTileW) {
            SDL_Rect dst{x, y, std::min(scaledTileW, rect.x + rect.w - x), std::min(scaledTileH, rect.y + rect.h - y)};
            SDL_Rect src{
                0,
                0,
                std::max(1, static_cast<int>(tileW * (static_cast<float>(dst.w) / scaledTileW))),
                std::max(1, static_cast<int>(tileH * (static_cast<float>(dst.h) / scaledTileH)))
            };
            SDL_RenderCopy(renderer, tile, &src, &dst);
        }
    }
}

ActionId actionForPath(const std::string& section, const std::string& item) {
    static const std::unordered_map<std::string, ActionId> actions = {
        {"GAME/Game Options", ActionId::OpenGameOptionsDialog},
        {"GAME/Colony Report Options", ActionId::OpenColonyReportOptionsDialog},
        {"GAME/Sound Options", ActionId::OpenSoundOptionsDialog},
        {"GAME/Pick Music", ActionId::OpenPickMusicDialog},
        {"GAME/Save Game", ActionId::OpenSaveGameDialog},
        {"GAME/Load Game", ActionId::OpenLoadGameDialog},
        {"GAME/DECLARE INDEPENDENCE", ActionId::DeclareIndependence},
        {"GAME/Retire", ActionId::OpenRetireDialog},
        {"GAME/Exit to DOS", ActionId::OpenExitToDosDialog},
        {"VIEW/Move Pieces", ActionId::FocusNextMovableUnit},
        {"VIEW/View Pieces", ActionId::ViewPieces},
        {"VIEW/European Status", ActionId::OpenEuropeScreen},
        {"VIEW/Find Colony", ActionId::OpenFindColonyDialog},
        {"VIEW/Zoom In   Z", ActionId::ZoomIn},
        {"VIEW/Zoom Out   X", ActionId::ZoomOut},
        {"VIEW/Zoom Level 120 x 96", ActionId::SetZoom120x96},
        {"VIEW/Zoom Level 60 x 48", ActionId::SetZoom60x48},
        {"VIEW/Zoom Level 30 x 24", ActionId::SetZoom30x24},
        {"VIEW/Zoom Level 15 x 12", ActionId::SetZoom15x12},
        {"VIEW/Show Hidden Terrain", ActionId::ToggleHiddenTerrain},
        {"VIEW/Center View", ActionId::CenterView},
        {"ORDERS/Activate unit", ActionId::ActivateUnitAtSelection},
        {"ORDERS/Wait for next unit", ActionId::WaitForNextUnit},
        {"ORDERS/Fortify", ActionId::FortifyActiveUnit},
        {"ORDERS/Sentry", ActionId::SentryActiveUnit},
        {"ORDERS/Build Colony", ActionId::OpenBuildColonyDialog},
        {"ORDERS/Join Colony (B)", ActionId::JoinColony},
        {"ORDERS/Clear Forest (P)", ActionId::ClearForest},
        {"ORDERS/Plow Fields  (P)", ActionId::PlowFields},
        {"ORDERS/Build Road", ActionId::BuildRoad},
        {"ORDERS/Load Cargo", ActionId::LoadCargo},
        {"ORDERS/Unload Cargo", ActionId::UnloadCargo},
        {"ORDERS/Pillage", ActionId::Pillage},
        {"ORDERS/Go to Port", ActionId::OpenSailToPortDialog},
        {"ORDERS/Go to Place", ActionId::OpenTravelPlaceDialog},
        {"ORDERS/Begin Trade Route", ActionId::OpenTradeStartDialog},
        {"ORDERS/Return to Europe", ActionId::ReturnToEurope},
        {"ORDERS/No Orders (space bar)", ActionId::NoOrders},
        {"ORDERS/Dump Cargo Overboard", ActionId::DumpCargoOverboard},
        {"ORDERS/Disband Unit (shift-D)", ActionId::OpenSureDisbandDialog},
        {"REPORTS/F1 Terrain Information", ActionId::OpenTerrainInfoScreen},
        {"REPORTS/F2 Religious Adviser", ActionId::OpenReligiousAdviserScreen},
        {"REPORTS/F3 Continental Congress", ActionId::OpenCongressScreen},
        {"REPORTS/F4 Labor Adviser", ActionId::OpenLaborAdviserScreen},
        {"REPORTS/F5 Economic Adviser", ActionId::OpenEconomicAdviserScreen},
        {"REPORTS/F6 Colony Adviser", ActionId::OpenColonyAdviserScreen},
        {"REPORTS/F7 Naval Adviser", ActionId::OpenNavalAdviserScreen},
        {"REPORTS/F8 Foreign Affairs Advisor", ActionId::OpenForeignAffairsScreen},
        {"REPORTS/F9 Indian Adviser", ActionId::OpenIndianAdviserScreen},
        {"REPORTS/F10 Colonization Score", ActionId::OpenScoreScreen},
        {"TRADE/Edit Trade Route", ActionId::OpenTradeSelectDialog},
        {"TRADE/Create Trade Route", ActionId::OpenTradeStartDialog},
        {"TRADE/Delete Trade Route", ActionId::OpenTradeDeleteDialog},
        {"CUP/F01 Create Unit", ActionId::CheatCreateUnit},
        {"CUP/F02 Debug Info Flags", ActionId::CheatDebugInfoFlags},
        {"CUP/F04 Reveal Map", ActionId::CheatRevealMap},
        {"CUP/F05 Set Human Player", ActionId::CheatSetHumanPlayer},
        {"CUP/F06 Kill Indians", ActionId::CheatKillIndians},
        {"CUP/F07 Advance Revolution Status", ActionId::CheatAdvanceRevolutionStatus},
        {"CUP/Sound Test", ActionId::CheatSoundTest},
        {"CUP/Memory Check", ActionId::CheatMemoryCheck},
        {"CUP/F08 Show Strategy", ActionId::CheatShowStrategy},
        {"CUP/F09 Show Colony Sites", ActionId::CheatShowColonySites},
        {"CUP/F010 Test Routine", ActionId::CheatTestRoutine},
        {"PEDIA/Cargo Types", ActionId::OpenCargoPediaScreen},
        {"PEDIA/Unit Types", ActionId::OpenUnitPediaScreen},
        {"PEDIA/Terrain Types", ActionId::OpenTerrainPediaScreen},
        {"PEDIA/Colonist Skills", ActionId::OpenSkillPediaScreen},
        {"PEDIA/Colony Buildings", ActionId::OpenBuildingPediaScreen},
        {"PEDIA/Founding Fathers", ActionId::OpenFatherPediaScreen},
        {"PEDIA/Miscellaneous", ActionId::OpenMiscPediaScreen},
        {"PEDIA/Complete", ActionId::OpenCompletePediaScreen},
    };

    auto it = actions.find(section + "/" + item);
    return it == actions.end() ? ActionId::None : it->second;
}

} // namespace

void GameMenu::initialize(const Colonize::TextFile& menuText) {
    _sections.clear();
    close();

    for (const auto& entry : menuText.getEntries()) {
        if (entry.name == "END" || entry.lines.empty()) {
            continue;
        }

        MenuSection section;
        section.name = entry.name;
        section.formattedLabel = sanitizeFormattedText(entry.lines.front());
        section.label = section.formattedLabel.getPlainText();
        section.hotkeys = extractHotkeys(section.formattedLabel);

        for (const auto& option : entry.options) {
            if (option.indentLevel != 1) {
                continue;
            }

            MenuItem item;
            item.formattedLabel = sanitizeFormattedText(option.text);
            item.label = item.formattedLabel.getPlainText();
            item.hotkeys = extractHotkeys(item.formattedLabel);
            item.action = actionForPath(entry.name, item.label);
            item.enabled = item.action != ActionId::None;
            section.items.push_back(std::move(item));
        }

        _sections.push_back(std::move(section));
    }
}

void GameMenu::close() {
    _openSectionIndex = -1;
    _selectedItemIndex = -1;
    _pressedSectionIndex = -1;
    _pressedItemIndex = -1;
}

std::vector<GameMenu::SectionLayout> GameMenu::calculateLayouts(Screen& screen) const {
    std::vector<SectionLayout> layouts;
    layouts.reserve(_sections.size());

    float scaleX = 2.0f;
    float scaleY = 2.0f;
    if (auto* dialogRenderer = screen.getDialogRenderer()) {
        scaleX = dialogRenderer->getScaleX();
        scaleY = dialogRenderer->getScaleY();
    }

    const int textY = static_cast<int>(kBarTextY * scaleY);
    const int leftIndent = static_cast<int>(kLeftIndent * scaleX);
    const int sectionGap = static_cast<int>(kSectionGap * scaleX);
    const int pediaX = static_cast<int>(kPediaX * scaleX);
    const int lineHeight = static_cast<int>(screen.getLineHeight(kMenuFont) * scaleY);
    const int barBottom = textY + lineHeight;
    const int lineThickness = std::max(1, static_cast<int>(std::lround(scaleY)));
    const int underlineY = barBottom + static_cast<int>(1 * scaleY);
    const int dropdownY = underlineY + lineThickness + static_cast<int>(1 * scaleY);
    const int entryPadX = static_cast<int>(kDropEntryPadX * scaleX);
    const int entryPadY = static_cast<int>(kDropEntryPadY * scaleY);
    const int contentPadX = static_cast<int>(kDropContentPadX * scaleX);
    const int contentPadY = static_cast<int>(kDropContentPadY * scaleY);
    const int outerPadY = static_cast<int>(kDropOuterPadY * scaleY);

    int currentX = leftIndent;
    for (size_t i = 0; i < _sections.size(); ++i) {
        const auto& section = _sections[i];
        const int labelWidth = static_cast<int>(screen.measureText(section.label, kMenuFont) * scaleX);

        SectionLayout layout;
        layout.labelX = (section.name == "PEDIA") ? pediaX : currentX;
        layout.labelY = textY;
        layout.rect = {
            layout.labelX,
            textY - static_cast<int>(1 * scaleY),
            labelWidth,
            lineHeight + static_cast<int>(2 * scaleY)
        };

        if (static_cast<int>(i) == _openSectionIndex) {
            int maxItemWidth = 0;
            for (const auto& item : section.items) {
                maxItemWidth = std::max(maxItemWidth, static_cast<int>(screen.measureText(item.label, kMenuFont) * scaleX));
            }

            const int itemWidth = maxItemWidth + entryPadX * 2;
            const int dropdownInnerWidth = itemWidth + contentPadX * 2;
            int itemY = dropdownY + 1 + contentPadY + outerPadY;
            for (size_t itemIndex = 0; itemIndex < section.items.size(); ++itemIndex) {
                layout.itemRects.push_back(SDL_Rect{
                    layout.labelX + 1 + contentPadX,
                    itemY,
                    itemWidth,
                    lineHeight + entryPadY * 2
                });
                itemY += lineHeight + entryPadY * 2;
            }

            layout.dropdownRect = {
                layout.labelX,
                dropdownY,
                dropdownInnerWidth + 2,
                static_cast<int>(section.items.size()) * (lineHeight + entryPadY * 2) + 2 + contentPadY * 2 + outerPadY * 2
            };
        }

        currentX = layout.labelX + labelWidth + sectionGap;
        layouts.push_back(layout);
    }

    return layouts;
}

void GameMenu::render(Screen& screen, SDL_Renderer* renderer) const {
    int screenW = 0;
    int screenH = 0;
    screen.getScreenSize(renderer, screenW, screenH);
    auto layouts = calculateLayouts(screen);

    float scaleX = 2.0f;
    float scaleY = 2.0f;
    if (auto* dialogRenderer = screen.getDialogRenderer()) {
        scaleX = dialogRenderer->getScaleX();
        scaleY = dialogRenderer->getScaleY();
    }

    const int entryPadX = static_cast<int>(kDropEntryPadX * scaleX);
    const int entryPadY = static_cast<int>(kDropEntryPadY * scaleY);
    const int underlineY = static_cast<int>((kBarTextY + screen.getLineHeight(kMenuFont)) * scaleY) + static_cast<int>(1 * scaleY);
    const int lineThickness = std::max(1, static_cast<int>(std::lround(scaleY)));

    const SDL_Color menuBorder = screen.getScreenManager()->getColor(0);
    const SDL_Color menuText = screen.getScreenManager()->getColor(68);
    const SDL_Color menuHotkey = screen.getScreenManager()->getColor(80);
    const SDL_Color menuSelected = SDL_Color{58, 33, 25, 255};
    const SDL_Color menuDisabled = SDL_Color{90, 120, 70, 255};

    fillScaledRect(renderer, 0, underlineY, screenW, lineThickness, menuBorder);

    for (size_t i = 0; i < _sections.size(); ++i) {
        const auto& section = _sections[i];
        const auto& layout = layouts[i];

        if (static_cast<int>(i) == _openSectionIndex) {
            fillScaledRect(renderer, layout.rect.x, layout.rect.y, layout.rect.w, layout.rect.h, menuSelected);
        }

        drawMenuLabel(screen, renderer, section.formattedLabel, layout.labelX, layout.labelY, menuText, menuHotkey);

        if (static_cast<int>(i) != _openSectionIndex) {
            continue;
        }

        fillTiledRect(screen, renderer, layout.dropdownRect);
        drawScaledFrame(renderer, layout.dropdownRect, std::max(1, static_cast<int>(std::min(scaleX, scaleY))), menuBorder);

        for (size_t itemIndex = 0; itemIndex < section.items.size(); ++itemIndex) {
            const auto& item = section.items[itemIndex];
            const auto& itemRect = layout.itemRects[itemIndex];

            if (static_cast<int>(itemIndex) == _selectedItemIndex || static_cast<int>(itemIndex) == _pressedItemIndex) {
                fillScaledRect(renderer, itemRect.x, itemRect.y, itemRect.w, itemRect.h, menuSelected);
            }

            drawMenuLabel(
                screen,
                renderer,
                item.formattedLabel,
                itemRect.x + entryPadX,
                itemRect.y + entryPadY,
                item.enabled ? menuText : menuDisabled,
                menuHotkey);
        }
    }
}

void GameMenu::openSection(int index) {
    if (index < 0 || index >= static_cast<int>(_sections.size())) {
        close();
        return;
    }

    _openSectionIndex = index;
    _selectedItemIndex = _sections[index].items.empty() ? -1 : 0;
    _pressedItemIndex = -1;
}

int GameMenu::findSectionAtPoint(Screen& screen, int x, int y) const {
    const auto layouts = calculateLayouts(screen);
    SDL_Point point{x, y};
    for (size_t i = 0; i < layouts.size(); ++i) {
        if (SDL_PointInRect(&point, &layouts[i].rect)) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int GameMenu::findItemAtPoint(Screen& screen, int x, int y) const {
    if (_openSectionIndex < 0) {
        return -1;
    }

    const auto layouts = calculateLayouts(screen);
    if (_openSectionIndex >= static_cast<int>(layouts.size())) {
        return -1;
    }

    SDL_Point point{x, y};
    for (size_t i = 0; i < layouts[_openSectionIndex].itemRects.size(); ++i) {
        if (SDL_PointInRect(&point, &layouts[_openSectionIndex].itemRects[i])) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

std::optional<ActionId> GameMenu::handleHotkey(char key) {
    const char lowerKey = static_cast<char>(std::tolower(static_cast<unsigned char>(key)));

    if (_openSectionIndex >= 0) {
        for (size_t i = 0; i < _sections[_openSectionIndex].items.size(); ++i) {
            const auto& item = _sections[_openSectionIndex].items[i];
            if (std::find(item.hotkeys.begin(), item.hotkeys.end(), lowerKey) != item.hotkeys.end()) {
                _selectedItemIndex = static_cast<int>(i);
                return item.enabled ? std::optional<ActionId>(item.action) : std::nullopt;
            }
        }
    }

    for (size_t i = 0; i < _sections.size(); ++i) {
        if (std::find(_sections[i].hotkeys.begin(), _sections[i].hotkeys.end(), lowerKey) != _sections[i].hotkeys.end()) {
            openSection(static_cast<int>(i));
            return std::nullopt;
        }
    }

    return std::nullopt;
}

MenuEventResult GameMenu::handleEvent(Screen& screen, const SDL_Event& event) {
    MenuEventResult result;

    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        const int sectionIndex = findSectionAtPoint(screen, event.button.x, event.button.y);
        if (sectionIndex == 0 && isOpen()) {
            close();
            result.consumed = true;
            return result;
        } 

        if (sectionIndex >= 0) {
            _pressedSectionIndex = sectionIndex;
            openSection(sectionIndex);
            result.consumed = true;
            return result;
        }

        const int itemIndex = findItemAtPoint(screen, event.button.x, event.button.y);
        if (itemIndex >= 0) {
            _selectedItemIndex = itemIndex;
            _pressedItemIndex = itemIndex;
            result.consumed = true;
            return result;
        }

        if (isOpen()) {
            close();
            result.consumed = true;
            return result;
        }
    }

    if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
        const int itemIndex = findItemAtPoint(screen, event.button.x, event.button.y);
        if (_openSectionIndex >= 0 && itemIndex >= 0 && itemIndex == _pressedItemIndex) {
            const auto& item = _sections[_openSectionIndex].items[itemIndex];
            result.consumed = true;
            if (item.enabled) {
                result.action = item.action;
            }
            close();
            return result;
        }

        _pressedSectionIndex = -1;
        _pressedItemIndex = -1;
    }

    if (event.type == SDL_MOUSEMOTION && isOpen()) {
        const int sectionIndex = findSectionAtPoint(screen, event.motion.x, event.motion.y);
        if (sectionIndex >= 0) {
            openSection(sectionIndex);
            result.consumed = true;
            return result;
        }

        const int itemIndex = findItemAtPoint(screen, event.motion.x, event.motion.y);
        if (itemIndex >= 0) {
            _selectedItemIndex = itemIndex;
            result.consumed = true;
            return result;
        }

        _pressedItemIndex = -1;
    }

    if (event.type != SDL_KEYDOWN) {
        return result;
    }

    const SDL_Keycode key = event.key.keysym.sym;
    if (key >= SDLK_a && key <= SDLK_z) {
        auto action = handleHotkey(static_cast<char>(key));
        result.consumed = action.has_value() || isOpen();
        result.action = action;
        if (action.has_value()) {
            close();
        }
        return result;
    }

    if (!isOpen()) {
        return result;
    }

    result.consumed = true;
    switch (key) {
        case SDLK_ESCAPE:
            close();
            break;
        case SDLK_LEFT:
            openSection((_openSectionIndex - 1 + static_cast<int>(_sections.size())) % static_cast<int>(_sections.size()));
            break;
        case SDLK_RIGHT:
            openSection((_openSectionIndex + 1) % static_cast<int>(_sections.size()));
            break;
        case SDLK_UP:
            if (_selectedItemIndex > 0) {
                --_selectedItemIndex;
            }
            break;
        case SDLK_DOWN:
            if (_selectedItemIndex + 1 < static_cast<int>(_sections[_openSectionIndex].items.size())) {
                ++_selectedItemIndex;
            }
            break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            if (_selectedItemIndex >= 0) {
                const auto& item = _sections[_openSectionIndex].items[_selectedItemIndex];
                if (item.enabled) {
                    result.action = item.action;
                    close();
                }
            }
            break;
        default:
            result.consumed = false;
            break;
    }

    return result;
}

} // namespace Viceroy