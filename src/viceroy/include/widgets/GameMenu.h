#pragma once

#include <SDL2/SDL.h>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "GameAction.h"
#include "colonize/TextParser.h"

namespace Colonize {
class TextFile;
}

namespace Viceroy {

class Screen;

struct MenuItem {
    std::string id;
    std::string label;
    Colonize::FormattedText formattedLabel;
    std::vector<char> hotkeys;
    ActionId action = ActionId::None;
    std::string customAction;
    std::string dialogName;
    bool enabled = true;
};

struct MenuSection {
    std::string name;
    std::string label;
    Colonize::FormattedText formattedLabel;
    std::vector<char> hotkeys;
    std::vector<MenuItem> items;
};

struct MenuEventResult {
    bool consumed = false;
    std::optional<ActionId> action;
    std::string customAction;
    std::string dialogName;
    std::string itemId;
};

class GameMenu {
public:
    explicit GameMenu(Screen& screen);

    void initialize(const Colonize::TextFile& menuText);
    Screen& getScreen() const { return _screen; }
    const std::vector<MenuSection>& getSections() const { return _sections; }
    bool setItemEnabled(std::string_view itemId, bool enabled);

    bool isOpen() const { return _openSectionIndex >= 0; }
    void close();

    void render(SDL_Renderer* renderer = nullptr) const;
    MenuEventResult handleEvent(const SDL_Event& event);

private:
    struct SectionLayout {
        SDL_Rect rect{};
        SDL_Rect dropdownRect{};
        int labelX = 0;
        int labelY = 0;
        std::vector<SDL_Rect> itemRects;
    };

    void openSection(int index);
    int findSectionAtPoint(int x, int y) const;
    int findItemAtPoint(int x, int y) const;
    MenuEventResult handleHotkey(char key);
    std::vector<SectionLayout> calculateLayouts() const;
    void drawMenuLabel(SDL_Renderer* renderer,
                       const Colonize::FormattedText& formatted,
                       int x,
                       int y,
                       SDL_Color textColor,
                       SDL_Color hotkeyColor) const;

    Screen& _screen;
    std::vector<MenuSection> _sections;
    int _openSectionIndex = -1;
    int _selectedItemIndex = -1;
    int _pressedSectionIndex = -1;
    int _pressedItemIndex = -1;
};

} // namespace Viceroy