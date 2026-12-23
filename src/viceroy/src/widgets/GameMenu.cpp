#include "GameMenu.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <unordered_map>

#include "AssetManager.h"
#include "RenderUtils.h"
#include "Screen.h"

namespace Viceroy {

namespace {

constexpr int kBarTextY = 1;
constexpr int kLeftIndent = 13;
constexpr int kSectionGap = 16;
constexpr int kPediaX = 255;
constexpr int kDropEntryPadY = 1;
constexpr int kDropEntryPadX = 3;
constexpr int kDropContentPadX = 1;
constexpr int kDropContentPadY = 1;
constexpr int kDropOuterPadY = 1;

constexpr FontType kMenuFont = FontType::Tiny;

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

ActionId actionForEntry(const std::string& section, size_t itemIndex) {
    static const std::unordered_map<std::string, std::vector<ActionId>> actionsBySection = {
        {"GAME", {
            ActionId::OpenGameOptionsDialog,
            ActionId::OpenColonyReportOptionsDialog,
            ActionId::OpenSoundOptionsDialog,
            ActionId::OpenPickMusicDialog,
            ActionId::OpenSaveGameDialog,
            ActionId::OpenLoadGameDialog,
            ActionId::DeclareIndependence,
            ActionId::OpenRetireDialog,
            ActionId::OpenExitToDosDialog,
        }},
        {"VIEW", {
            ActionId::FocusNextMovableUnit,
            ActionId::ViewPieces,
            ActionId::OpenEuropeScreen,
            ActionId::OpenFindColonyDialog,
            ActionId::ZoomIn,
            ActionId::ZoomOut,
            ActionId::SetZoom120x96,
            ActionId::SetZoom60x48,
            ActionId::SetZoom30x24,
            ActionId::SetZoom15x12,
            ActionId::ToggleHiddenTerrain,
            ActionId::CenterView,
        }},
        {"ORDERS", {
            ActionId::ActivateUnitAtSelection,
            ActionId::WaitForNextUnit,
            ActionId::FortifyActiveUnit,
            ActionId::FortifyActiveUnit,
            ActionId::SentryActiveUnit,
            ActionId::OpenBuildColonyDialog,
            ActionId::JoinColony,
            ActionId::ClearForest,
            ActionId::PlowFields,
            ActionId::BuildRoad,
            ActionId::LoadCargo,
            ActionId::UnloadCargo,
            ActionId::Pillage,
            ActionId::OpenSailToPortDialog,
            ActionId::OpenTravelPlaceDialog,
            ActionId::BeginTradeRoute,
            ActionId::ReturnToEurope,
            ActionId::NoOrders,
            ActionId::DumpCargoOverboard,
            ActionId::OpenSureDisbandDialog,
        }},
        {"REPORTS", {
            ActionId::OpenTerrainInfoScreen,
            ActionId::OpenReligiousAdviserScreen,
            ActionId::OpenCongressScreen,
            ActionId::OpenLaborAdviserScreen,
            ActionId::OpenEconomicAdviserScreen,
            ActionId::OpenColonyAdviserScreen,
            ActionId::OpenNavalAdviserScreen,
            ActionId::OpenForeignAffairsScreen,
            ActionId::OpenIndianAdviserScreen,
            ActionId::OpenScoreScreen,
        }},
        {"TRADE", {
            ActionId::OpenTradeSelectDialog,
            ActionId::OpenTradeStartDialog,
            ActionId::OpenTradeDeleteDialog,
        }},
        {"CUP", {
            ActionId::CheatCreateUnit,
            ActionId::CheatDebugInfoFlags,
            ActionId::CheatRevealMap,
            ActionId::CheatSetHumanPlayer,
            ActionId::CheatKillIndians,
            ActionId::CheatAdvanceRevolutionStatus,
            ActionId::CheatSoundTest,
            ActionId::CheatMemoryCheck,
            ActionId::CheatShowStrategy,
            ActionId::CheatShowColonySites,
            ActionId::CheatTestRoutine,
        }},
        {"PEDIA", {
            ActionId::OpenCargoPediaScreen,
            ActionId::OpenUnitPediaScreen,
            ActionId::OpenTerrainPediaScreen,
            ActionId::OpenSkillPediaScreen,
            ActionId::OpenBuildingPediaScreen,
            ActionId::OpenFatherPediaScreen,
            ActionId::OpenMiscPediaScreen,
            ActionId::OpenCompletePediaScreen,
        }},
    };

    auto it = actionsBySection.find(section);
    if (it == actionsBySection.end() || itemIndex >= it->second.size()) {
        return ActionId::None;
    }
    return it->second[itemIndex];
}

} // namespace

GameMenu::GameMenu(Screen& screen)
    : _screen(screen) {
}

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

        size_t fallbackOrdinal = 0;
        for (const auto& option : entry.options) {
            if (option.indentLevel > 1) {
                continue;
            }

            MenuItem item;
            item.id = option.id;
            item.formattedLabel = sanitizeFormattedText(option.text);
            item.label = item.formattedLabel.getPlainText();
            item.hotkeys = extractHotkeys(item.formattedLabel);

            const size_t effectiveOrdinal = option.baseOrdinal.value_or(fallbackOrdinal);
            if (!option.baseOrdinal.has_value()) {
                ++fallbackOrdinal;
            }

            if (!option.dialog.empty()) {
                item.dialogName = option.dialog;
                item.enabled = true;
            }
            if (!option.action.empty()) {
                if (auto resolved = actionIdFromName(option.action)) {
                    item.action = *resolved;
                    item.enabled = (item.action != ActionId::None);
                } else {
                    item.customAction = option.action;
                    item.enabled = true;
                }
            } else if (option.dialog.empty()) {
                item.action = actionForEntry(entry.name, effectiveOrdinal);
                item.enabled = item.action != ActionId::None;
            }

            section.items.push_back(std::move(item));
        }

        _sections.push_back(std::move(section));
    }
}

bool GameMenu::setItemEnabled(std::string_view itemId, bool enabled) {
    if (itemId.empty()) {
        return false;
    }
    bool updated = false;
    for (auto& section : _sections) {
        for (auto& item : section.items) {
            if (item.id == itemId) {
                item.enabled = enabled;
                updated = true;
            }
        }
    }
    return updated;
}

void GameMenu::close() {
    _openSectionIndex = -1;
    _selectedItemIndex = -1;
    _pressedSectionIndex = -1;
    _pressedItemIndex = -1;
}

std::vector<GameMenu::SectionLayout> GameMenu::calculateLayouts() const {
    std::vector<SectionLayout> layouts;
    layouts.reserve(_sections.size());

    int screenW = 0;
    int screenH = 0;
    _screen.getScreenSize(nullptr, screenW, screenH);
    const float scaleX = _screen.getScaleX();
    const float scaleY = _screen.getScaleY();

    const int textY = static_cast<int>(kBarTextY * scaleY);
    const int leftIndent = static_cast<int>(kLeftIndent * scaleX);
    const int sectionGap = static_cast<int>(kSectionGap * scaleX);
    const int sidePanelW = static_cast<int>(std::lround(80.0f * scaleX));
    const int sidePanelX = std::max(0, screenW - sidePanelW);
    const int pediaOffsetInPanel = kPediaX - 240;
    const int lineHeight = static_cast<int>(_screen.getLineHeight(kMenuFont) * scaleY);
    const int barBottom = textY + lineHeight;
    const int lineThickness = std::max(1, static_cast<int>(std::lround(scaleY)));
    const int underlineY = barBottom;
    const int dropdownY = underlineY + lineThickness + static_cast<int>(1 * scaleY);
    const int entryPadX = static_cast<int>(kDropEntryPadX * scaleX);
    const int entryPadY = static_cast<int>(kDropEntryPadY * scaleY);
    const int contentPadX = static_cast<int>(kDropContentPadX * scaleX);
    const int contentPadY = static_cast<int>(kDropContentPadY * scaleY);
    const int outerPadY = static_cast<int>(kDropOuterPadY * scaleY);

    int currentX = leftIndent;
    for (size_t i = 0; i < _sections.size(); ++i) {
        const auto& section = _sections[i];
        const int labelWidth = static_cast<int>(_screen.measureText(section.label, kMenuFont) * scaleX);

        SectionLayout layout;
        if (section.name == "PEDIA") {
            const int anchoredX = sidePanelX + static_cast<int>(std::lround(pediaOffsetInPanel * scaleX));
            layout.labelX = std::min(std::max(currentX, anchoredX), std::max(currentX, screenW - labelWidth));
        } else {
            layout.labelX = currentX;
        }
        layout.labelY = textY;
        layout.rect = {
            layout.labelX,
            textY,
            labelWidth,
            lineHeight
        };

        if (static_cast<int>(i) == _openSectionIndex) {
            int maxItemWidth = 0;
            for (const auto& item : section.items) {
                maxItemWidth = std::max(maxItemWidth, static_cast<int>(_screen.measureText(item.label, kMenuFont) * scaleX));
            }

            const int itemWidth = maxItemWidth + entryPadX * 2;
            const int dropdownInnerWidth = itemWidth + contentPadX * 2;
            const int dropdownWidth = dropdownInnerWidth + 2;
            int dropdownX = layout.labelX;
            if (screenW > 0 && dropdownX + dropdownWidth > screenW) {
                dropdownX = std::max(0, screenW - dropdownWidth);
            }

            int itemY = dropdownY + 1 + contentPadY + outerPadY;
            for (size_t itemIndex = 0; itemIndex < section.items.size(); ++itemIndex) {
                layout.itemRects.push_back(SDL_Rect{
                    dropdownX + 1 + contentPadX,
                    itemY,
                    itemWidth,
                    lineHeight + entryPadY * 2
                });
                itemY += lineHeight + entryPadY * 2;
            }

            layout.dropdownRect = {
                dropdownX,
                dropdownY,
                dropdownWidth,
                static_cast<int>(section.items.size()) * (lineHeight + entryPadY * 2) + 2 + contentPadY * 2 + outerPadY * 2
            };
        }

        if (section.name != "PEDIA") {
            currentX = layout.labelX + labelWidth + sectionGap;
        }
        layouts.push_back(layout);
    }

    return layouts;
}

void GameMenu::drawMenuLabel(SDL_Renderer* renderer,
                             const Colonize::FormattedText& formatted,
                             int x,
                             int y,
                             SDL_Color textColor,
                             SDL_Color hotkeyColor) const {
    const float scaleX = _screen.getScaleX();
    int cursorX = x;
    for (const auto& span : formatted.spans) {
        if (span.text.empty()) {
            continue;
        }

        std::string currentSegment;
        auto flushSegment = [&](SDL_Color color) {
            if (!currentSegment.empty()) {
                _screen.drawText(renderer, currentSegment, cursorX, y, color, kMenuFont, TextAlign::Left);
                cursorX += static_cast<int>(_screen.measureText(currentSegment, kMenuFont) * scaleX);
                currentSegment.clear();
            }
        };

        for (size_t index = 0; index < span.text.size(); ++index) {
            char c = span.text[index];
            if (c == '~' && index + 1 < span.text.size()) {
                flushSegment(textColor);
                index++;
                currentSegment.push_back(span.text[index]);
                flushSegment(hotkeyColor);
            } else {
                currentSegment.push_back(c);
            }
        }
        flushSegment(textColor);
    }
}

void GameMenu::render(SDL_Renderer* renderer) const {
    if (!renderer) {
        renderer = _screen.getRenderer();
    }
    if (!renderer) {
        return;
    }

    int screenW = 0;
    int screenH = 0;
    _screen.getScreenSize(renderer, screenW, screenH);
    auto layouts = calculateLayouts();

    const float scaleX = _screen.getScaleX();
    const float scaleY = _screen.getScaleY();

    const int entryPadX = static_cast<int>(kDropEntryPadX * scaleX);
    const int entryPadY = static_cast<int>(kDropEntryPadY * scaleY);
    const int underlineY = static_cast<int>((kBarTextY + _screen.getLineHeight(kMenuFont)) * scaleY);
    const int lineThickness = std::max(1, static_cast<int>(std::lround(scaleY)));

    const SDL_Color menuBorder = _screen.getColor(PaletteIndex::Black);
    const SDL_Color menuText = _screen.getColor(PaletteIndex::TextGreen);
    const SDL_Color menuHotkey = _screen.getColor(PaletteIndex::GoldEmphasis);
    const SDL_Color menuSelected = _screen.getColor(PaletteIndex::BrownSelection);
    const SDL_Color menuDisabled = _screen.getColor(PaletteIndex::TextDisabled);

    SDL_Rect underlineRect{0, underlineY, screenW, lineThickness};
    drawFilledRect(renderer, menuBorder, underlineRect);

    for (size_t i = 0; i < _sections.size(); ++i) {
        const auto& section = _sections[i];
        const auto& layout = layouts[i];

        if (static_cast<int>(i) == _openSectionIndex) {
            drawFilledRect(renderer, menuSelected, layout.rect);
        }

        drawMenuLabel(renderer, section.formattedLabel, layout.labelX, layout.labelY, menuText, menuHotkey);

        if (static_cast<int>(i) != _openSectionIndex) {
            continue;
        }

        fillTiledRect(renderer, _screen.getAssetManager(), layout.dropdownRect, "WOODTILE.SS", 0, scaleX, scaleY, false);
        drawStrokedRect(renderer, menuBorder, std::max(1, static_cast<int>(std::min(scaleX, scaleY))), layout.dropdownRect);

        for (size_t itemIndex = 0; itemIndex < section.items.size(); ++itemIndex) {
            const auto& item = section.items[itemIndex];
            const auto& itemRect = layout.itemRects[itemIndex];

            if (static_cast<int>(itemIndex) == _selectedItemIndex || static_cast<int>(itemIndex) == _pressedItemIndex) {
                drawFilledRect(renderer, menuSelected, itemRect);
            }

            drawMenuLabel(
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

int GameMenu::findSectionAtPoint(int x, int y) const {
    const auto layouts = calculateLayouts();
    SDL_Point point{x, y};
    for (size_t i = 0; i < layouts.size(); ++i) {
        if (SDL_PointInRect(&point, &layouts[i].rect)) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int GameMenu::findItemAtPoint(int x, int y) const {
    if (_openSectionIndex < 0) {
        return -1;
    }

    const auto layouts = calculateLayouts();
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

namespace {

void populateResultFromItem(MenuEventResult& result, const MenuItem& item) {
    result.itemId = item.id;
    if (!item.enabled) {
        return;
    }
    if (item.action != ActionId::None) {
        result.action = item.action;
    }
    result.customAction = item.customAction;
    result.dialogName = item.dialogName;
}

bool itemHasTrigger(const MenuEventResult& result) {
    return result.action.has_value() ||
           !result.customAction.empty() ||
           !result.dialogName.empty();
}

} // namespace

MenuEventResult GameMenu::handleHotkey(char key) {
    MenuEventResult result;
    const char lowerKey = static_cast<char>(std::tolower(static_cast<unsigned char>(key)));

    if (_openSectionIndex >= 0) {
        for (size_t i = 0; i < _sections[_openSectionIndex].items.size(); ++i) {
            const auto& item = _sections[_openSectionIndex].items[i];
            if (std::find(item.hotkeys.begin(), item.hotkeys.end(), lowerKey) != item.hotkeys.end()) {
                _selectedItemIndex = static_cast<int>(i);
                result.consumed = true;
                populateResultFromItem(result, item);
                return result;
            }
        }
    }

    for (size_t i = 0; i < _sections.size(); ++i) {
        if (std::find(_sections[i].hotkeys.begin(), _sections[i].hotkeys.end(), lowerKey) != _sections[i].hotkeys.end()) {
            openSection(static_cast<int>(i));
            result.consumed = true;
            return result;
        }
    }

    return result;
}

MenuEventResult GameMenu::handleEvent(const SDL_Event& event) {
    MenuEventResult result;

    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        const int sectionIndex = findSectionAtPoint(event.button.x, event.button.y);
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

        const int itemIndex = findItemAtPoint(event.button.x, event.button.y);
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
        const int itemIndex = findItemAtPoint(event.button.x, event.button.y);
        if (_openSectionIndex >= 0 && itemIndex >= 0 && itemIndex == _pressedItemIndex) {
            const auto& item = _sections[_openSectionIndex].items[itemIndex];
            result.consumed = true;
            populateResultFromItem(result, item);
            close();
            return result;
        }

        _pressedSectionIndex = -1;
        _pressedItemIndex = -1;
    }

    if (event.type == SDL_MOUSEMOTION && isOpen()) {
        const int sectionIndex = findSectionAtPoint(event.motion.x, event.motion.y);
        if (sectionIndex >= 0) {
            if (sectionIndex != _openSectionIndex) {
                openSection(sectionIndex);
            }
            result.consumed = true;
            return result;
        }

        const int itemIndex = findItemAtPoint(event.motion.x, event.motion.y);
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
        const bool hasAlt = (event.key.keysym.mod & KMOD_ALT) != 0;
        if (!isOpen() && !hasAlt) {
            return result;
        }
        auto hotkeyResult = handleHotkey(static_cast<char>(key));
        result = std::move(hotkeyResult);
        result.consumed = result.consumed || isOpen();
        if (itemHasTrigger(result)) {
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
        case SDLK_KP_4:
            openSection((_openSectionIndex - 1 + static_cast<int>(_sections.size())) % static_cast<int>(_sections.size()));
            break;
        case SDLK_RIGHT:
        case SDLK_KP_6:
            openSection((_openSectionIndex + 1) % static_cast<int>(_sections.size()));
            break;
        case SDLK_UP:
        case SDLK_KP_8:
            if (_selectedItemIndex > 0) {
                --_selectedItemIndex;
            }
            break;
        case SDLK_DOWN:
        case SDLK_KP_2:
            if (_selectedItemIndex + 1 < static_cast<int>(_sections[_openSectionIndex].items.size())) {
                ++_selectedItemIndex;
            }
            break;
        case SDLK_HOME:
        case SDLK_KP_7:
            if (!_sections[_openSectionIndex].items.empty()) {
                _selectedItemIndex = 0;
            }
            break;
        case SDLK_END:
        case SDLK_KP_1:
            if (!_sections[_openSectionIndex].items.empty()) {
                _selectedItemIndex = static_cast<int>(_sections[_openSectionIndex].items.size()) - 1;
            }
            break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            if (_selectedItemIndex >= 0) {
                const auto& item = _sections[_openSectionIndex].items[_selectedItemIndex];
                if (item.enabled) {
                    populateResultFromItem(result, item);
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