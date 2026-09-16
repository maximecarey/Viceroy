#pragma once

#include <SDL2/SDL.h>

#include <optional>
#include <string>
#include <vector>

#include "GameAction.h"
#include "colonize/TextParser.h"

namespace Colonize {
class TextFile;
}

namespace Viceroy {

class Screen;

struct MenuItem {
    std::string label;
    Colonize::FormattedText formattedLabel;
    std::vector<char> hotkeys;
    ActionId action = ActionId::None;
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
};

class GameMenu {
public:
    void initialize(const Colonize::TextFile& menuText);
    bool isOpen() const { return _openSectionIndex >= 0; }
    void close();

    void render(Screen& screen, SDL_Renderer* renderer) const;
    MenuEventResult handleEvent(Screen& screen, const SDL_Event& event);

private:
    struct SectionLayout {
        SDL_Rect rect{};
        SDL_Rect dropdownRect{};
        int labelX = 0;
        int labelY = 0;
        std::vector<SDL_Rect> itemRects;
    };

    void openSection(int index);
    int findSectionAtPoint(Screen& screen, int x, int y) const;
    int findItemAtPoint(Screen& screen, int x, int y) const;
    std::optional<ActionId> handleHotkey(char key);
    std::vector<SectionLayout> calculateLayouts(Screen& screen) const;

    std::vector<MenuSection> _sections;
    int _openSectionIndex = -1;
    int _selectedItemIndex = -1;
    int _pressedSectionIndex = -1;
    int _pressedItemIndex = -1;
};

} // namespace Viceroy