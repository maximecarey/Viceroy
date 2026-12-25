#include "Screen.h"
#include "AssetManager.h"
#include "NativeFileDialog.h"
#include "RenderedTextTexture.h"
#include "game/ClientConfig.h"
#include "game/GameState.h"
#include "rendering/EntityRenderer.h"
#include "colonize/GameData.h"
#include "colonize/Font.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <vector>

namespace Viceroy {

namespace {
class DefaultNullScreen : public Screen {
public:
    ScreenResult handleEvent(const SDL_Event&) override { return ScreenResult::Continue; }
};

bool isModifierKey(SDL_Keycode sym) {
    switch (sym) {
        case SDLK_LSHIFT:
        case SDLK_RSHIFT:
        case SDLK_LCTRL:
        case SDLK_RCTRL:
        case SDLK_LALT:
        case SDLK_RALT:
        case SDLK_LGUI:
        case SDLK_RGUI:
        case SDLK_CAPSLOCK:
        case SDLK_NUMLOCKCLEAR:
        case SDLK_SCROLLLOCK:
        case SDLK_MODE:
            return true;
        default:
            return false;
    }
}
} // namespace

Screen& Screen::getDefaultScreen() {
    static DefaultNullScreen sDefault;
    return sDefault;
}

// ============================================================================
// Screen implementation
// ============================================================================

void Screen::setBackgroundPicture(const std::string& filename) {
    _backgroundType = BackgroundType::Picture;
    _backgroundFilename = filename;
    _backgroundTexture = nullptr;
    _backgroundSpriteSheet = nullptr;
    
    // Pre-load the texture if asset manager is available
    if (_assetManager && !filename.empty()) {
        _backgroundTexture = _assetManager->loadPicture(filename);
    }
}

void Screen::setBackgroundTiledSprite(const std::string& filename, size_t spriteIndex) {
    _backgroundType = BackgroundType::TiledSprite;
    _backgroundFilename = filename;
    _backgroundSpriteIndex = spriteIndex;
    _backgroundTexture = nullptr;
    _backgroundSpriteSheet = nullptr;
    
    // Pre-load the sprite sheet if asset manager is available
    if (_assetManager && !filename.empty()) {
        _backgroundSpriteSheet = _assetManager->loadSpriteSheet(filename);
    }
}

void Screen::clearBackground() {
    _backgroundType = BackgroundType::None;
    _backgroundFilename.clear();
    _backgroundTexture = nullptr;
    _backgroundSpriteSheet = nullptr;
}

void Screen::renderBackground(SDL_Renderer* renderer) {
    assert(renderer != nullptr && "Screen::renderBackground called with null renderer");
    int screenW = 320, screenH = 200;
    getScreenSize(renderer, screenW, screenH);
    const SDL_Rect fullViewport{0, 0, screenW, screenH};

    // Always fill active viewport to black first
    const SDL_Color black = getColor(PaletteIndex::Black);
    SDL_SetRenderDrawColor(renderer, black.r, black.g, black.b, black.a);
    SDL_RenderFillRect(renderer, &fullViewport);
    
    switch (_backgroundType) {
        case BackgroundType::Picture:
            // Lazy-load if not yet loaded
            if (!_backgroundTexture && _assetManager && !_backgroundFilename.empty()) {
                _backgroundTexture = _assetManager->loadPicture(_backgroundFilename);
            }
            if (_backgroundTexture && _backgroundTexture->texture) {
                SDL_RenderCopy(renderer, _backgroundTexture->texture, nullptr, &fullViewport);
            }
            break;
            
        case BackgroundType::TiledSprite:
            // Lazy-load if not yet loaded
            if (!_backgroundSpriteSheet && _assetManager && !_backgroundFilename.empty()) {
                _backgroundSpriteSheet = _assetManager->loadSpriteSheet(_backgroundFilename);
            }
            if (_backgroundSpriteSheet) {
                SDL_Texture* tile = _backgroundSpriteSheet->getSprite(_backgroundSpriteIndex);
                if (tile) {
                    Viceroy::fillTiledTexture(renderer, tile, fullViewport, nullptr, getScaleX(), getScaleY());
                }
            }
            break;
            
        case BackgroundType::None:
        default:
            // Already cleared to black
            break;
    }
}

void Screen::render(SDL_Renderer* renderer) {
    assert(renderer != nullptr && "Screen::render called with null renderer");
    _renderer = renderer;
    renderBackground(renderer);
}

void Screen::pushScreen(std::unique_ptr<Screen> screen) {
    if (_screenManager) {
        _screenManager->pushScreen(std::move(screen));
    }
}

void Screen::replaceScreen(std::unique_ptr<Screen> screen) {
    if (_screenManager) {
        _screenManager->replaceScreen(std::move(screen));
    }
}

void Screen::setRootScreen(std::unique_ptr<Screen> screen) {
    if (_screenManager) {
        _screenManager->setRootScreen(std::move(screen));
    }
}


const Colonize::TextFile* Screen::getMenuText() const {
    if (!_gameData) {
        return nullptr;
    }

    return &_gameData->getMenu();
}

bool Screen::handleModalDialog(const SDL_Event& event, Dialog& dialog,
                               std::function<void()> onDismiss,
                               std::function<void(int optionIndex)> onActivated) {
    if (&dialog != _lastModalDialog) {
        _lastModalDialog = &dialog;
        _modalMouseDownReceived = false;
        _suppressNextTextInput = false;
    }

    auto triggerBrowseForOption = [&](int idx) -> bool {
        auto& options = dialog.getOptions();
        if (idx < 0 || idx >= static_cast<int>(options.size())) {
            return false;
        }
        auto& opt = options[static_cast<size_t>(idx)];
        if (!opt.enabled || !opt.isBrowseableInput()) {
            return false;
        }

        std::string cleanLabel;
        cleanLabel.reserve(opt.text.size());
        for (char ch : opt.text) {
            if (ch != '~') {
                cleanLabel.push_back(ch);
            }
        }
        while (!cleanLabel.empty() &&
               (cleanLabel.back() == ':' || cleanLabel.back() == ' ' || cleanLabel.back() == '\t')) {
            cleanLabel.pop_back();
        }
        const std::string prompt = cleanLabel.empty()
            ? (opt.isDirectoryInput() ? "Select Folder" : "Select File")
            : ("Select " + cleanLabel);

        const std::optional<std::string> picked = opt.isDirectoryInput()
            ? browseForDirectory(prompt, opt.inputText)
            : browseForFile(prompt, opt.inputText, opt.fileFilters);
        if (picked.has_value() && !picked->empty()) {
            opt.inputText = *picked;
            dialog.setSelectedIndex(idx);
            dialog.activateOption(idx);
            if (onActivated) {
                onActivated(idx);
            }
        }
        return true;
    };

    if (!_dialogRenderer) {
        if (event.type == SDL_MOUSEWHEEL) {
            if (!dialog.isDropdownOpen() &&
                dialog.getLastVisibleOptionCount() > 0 &&
                dialog.getLastVisibleOptionCount() < static_cast<int>(dialog.getOptions().size())) {
                dialog.scrollOptions(-event.wheel.y);
            }
            return true;
        }
        if (event.type == SDL_TEXTINPUT) {
            if (_suppressNextTextInput) {
                _suppressNextTextInput = false;
                return true;
            }
            if (dialog.hasFocusedTextInput()) {
                for (const char* c = event.text.text; *c; ++c) {
                    dialog.appendInputChar(*c);
                }
                return true;
            }
            return false;
        }
        if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
            _modalMouseDownReceived = true;
            _suppressNextTextInput = false;
            return true;
        }
        if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
            if (!_modalMouseDownReceived) {
                return true;
            }
            _modalMouseDownReceived = false;
            if (dialog.isDropdownOpen()) {
                dialog.closeDropdown();
                return true;
            }
            if (dialog.getOptions().empty() && onDismiss) {
                onDismiss();
            }
            return true;
        }
        if (event.type == SDL_KEYDOWN) {
            if (!isModifierKey(event.key.keysym.sym)) {
                _suppressNextTextInput = false;
            }
            if (dialog.hasFocusedTextInput()) {
                if (event.key.keysym.sym == SDLK_BACKSPACE) {
                    dialog.backspaceInput();
                    return true;
                }
                if (event.key.keysym.sym == SDLK_v &&
                    (event.key.keysym.mod & (KMOD_GUI | KMOD_CTRL)) != 0) {
                    if (char* clip = SDL_GetClipboardText()) {
                        for (const char* c = clip; *c; ++c) {
                            dialog.appendInputChar(*c);
                        }
                        SDL_free(clip);
                    }
                    return true;
                }
                if (event.key.keysym.sym == SDLK_o &&
                    (event.key.keysym.mod & (KMOD_GUI | KMOD_CTRL)) != 0 &&
                    triggerBrowseForOption(dialog.getSelectedIndex())) {
                    return true;
                }
            }
            if (dialog.isDropdownOpen()) {
                switch (event.key.keysym.sym) {
                    case SDLK_ESCAPE:
                        dialog.closeDropdown();
                        return true;
                    case SDLK_UP:
                    case SDLK_KP_8:
                        dialog.selectPreviousDropdownChoice();
                        return true;
                    case SDLK_DOWN:
                    case SDLK_KP_2:
                        dialog.selectNextDropdownChoice();
                        return true;
                    case SDLK_HOME:
                    case SDLK_KP_7:
                        dialog.setDropdownHighlightIndex(0);
                        return true;
                    case SDLK_END:
                    case SDLK_KP_1: {
                        const int openIdx = dialog.getOpenDropdownIndex();
                        if (openIdx >= 0 && openIdx < static_cast<int>(dialog.getOptions().size()) &&
                            !dialog.getOptions()[openIdx].choices.empty()) {
                            dialog.setDropdownHighlightIndex(
                                static_cast<int>(dialog.getOptions()[openIdx].choices.size()) - 1);
                        }
                        return true;
                    }
                    case SDLK_RETURN:
                    case SDLK_KP_ENTER:
                    case SDLK_SPACE: {
                        const int openIdx = dialog.getOpenDropdownIndex();
                        const int hi = dialog.getDropdownHighlightIndex();
                        if (dialog.commitDropdownChoice(hi) && onActivated) {
                            onActivated(openIdx);
                        }
                        return true;
                    }
                    default:
                        return true;
                }
            }
            if (event.key.keysym.sym == SDLK_ESCAPE) {
                if (onDismiss) {
                    onDismiss();
                }
                return true;
            }
            if (dialog.getOptions().empty() && !dialog.hasInputField()) {
                if (!isModifierKey(event.key.keysym.sym) && onDismiss) {
                    onDismiss();
                }
                return true;
            }
            const SDL_Keycode sym = event.key.keysym.sym;
            const bool allowNumpadNav = !dialog.hasFocusedTextInput();
            if (!allowNumpadNav &&
                (sym == SDLK_KP_8 || sym == SDLK_KP_2 || sym == SDLK_KP_4 ||
                 sym == SDLK_KP_6 || sym == SDLK_KP_7 || sym == SDLK_KP_1 ||
                 sym == SDLK_KP_9 || sym == SDLK_KP_3 || sym == SDLK_HOME ||
                 sym == SDLK_END)) {
                return true;
            }
            if (sym == SDLK_UP || (allowNumpadNav && sym == SDLK_KP_8)) {
                dialog.selectPrevious();
                return true;
            }
            if (sym == SDLK_DOWN || (allowNumpadNav && sym == SDLK_KP_2)) {
                dialog.selectNext();
                return true;
            }
            if ((allowNumpadNav && (sym == SDLK_HOME || sym == SDLK_KP_7))) {
                dialog.selectFirst();
                return true;
            }
            if ((allowNumpadNav && (sym == SDLK_END || sym == SDLK_KP_1))) {
                dialog.selectLast();
                return true;
            }
            if (sym == SDLK_PAGEUP || (allowNumpadNav && sym == SDLK_KP_9)) {
                dialog.pageSelect(-1);
                return true;
            }
            if (sym == SDLK_PAGEDOWN || (allowNumpadNav && sym == SDLK_KP_3)) {
                dialog.pageSelect(1);
                return true;
            }
            if (sym == SDLK_LEFT || sym == SDLK_RIGHT ||
                (allowNumpadNav && (sym == SDLK_KP_4 || sym == SDLK_KP_6))) {
                const int sel = dialog.getSelectedIndex();
                if (sel >= 0 && sel < static_cast<int>(dialog.getOptions().size()) &&
                    dialog.getOptions()[sel].isDropdown()) {
                    const int delta = (sym == SDLK_LEFT || sym == SDLK_KP_4) ? -1 : 1;
                    if (dialog.cycleDropdownChoice(sel, delta) && onActivated) {
                        onActivated(sel);
                    }
                    return true;
                }
            }
            if (event.key.keysym.sym == SDLK_RETURN ||
                event.key.keysym.sym == SDLK_KP_ENTER ||
                event.key.keysym.sym == SDLK_SPACE) {
                if (dialog.hasFocusedTextInput() && event.key.keysym.sym == SDLK_SPACE) {
                    return true;
                }
                if (dialog.hasInputField() && dialog.getOptions().empty()) {
                    dialog.activateOption(0);
                    if (onActivated) {
                        onActivated(0);
                    }
                    return true;
                }
                if (!dialog.getOptions().empty()) {
                    int sel = dialog.getSelectedIndex();
                    if (sel >= 0 && sel < static_cast<int>(dialog.getOptions().size()) &&
                        dialog.getOptions()[sel].isDropdown()) {
                        dialog.openDropdown(sel);
                        return true;
                    }
                    if (dialog.activateSelectedOption()) {
                        if (onActivated) {
                            onActivated(sel);
                        }
                        return true;
                    }
                }
                if (onDismiss) {
                    onDismiss();
                }
                return true;
            }
            if (!dialog.hasFocusedTextInput() &&
                event.key.keysym.sym >= SDLK_a && event.key.keysym.sym <= SDLK_z) {
                char key = static_cast<char>('a' + (event.key.keysym.sym - SDLK_a));
                if (dialog.handleHotkey(key)) {
                    const int sel = dialog.getSelectedIndex();
                    if (sel >= 0 && sel < static_cast<int>(dialog.getOptions().size()) &&
                        dialog.getOptions()[sel].isDropdown()) {
                        dialog.openDropdown(sel);
                    } else if (sel >= 0 && sel < static_cast<int>(dialog.getOptions().size()) &&
                               dialog.getOptions()[sel].isTypedInputControl()) {
                        _suppressNextTextInput = true;
                        dialog.setSelectedIndex(sel);
                    } else {
                        dialog.activateSelectedOption();
                        if (onActivated) {
                            onActivated(sel);
                        }
                    }
                    return true;
                }
            }
        }
        return false;
    }

    if (dialog.isDropdownOpen()) {
        if (event.type == SDL_MOUSEMOTION) {
            if (auto choiceIdx = _dialogRenderer->getDropdownChoiceAtPoint(
                    dialog, event.motion.x, event.motion.y)) {
                dialog.setDropdownHighlightIndex(*choiceIdx);
            }
            return true;
        }
        if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
            _modalMouseDownReceived = true;
            if (auto choiceIdx = _dialogRenderer->getDropdownChoiceAtPoint(
                    dialog, event.button.x, event.button.y)) {
                dialog.setDropdownHighlightIndex(*choiceIdx);
            }
            return true;
        }
        if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
            if (!_modalMouseDownReceived) {
                return true;
            }
            _modalMouseDownReceived = false;
            if (auto choiceIdx = _dialogRenderer->getDropdownChoiceAtPoint(
                    dialog, event.button.x, event.button.y)) {
                const int openIdx = dialog.getOpenDropdownIndex();
                if (dialog.commitDropdownChoice(*choiceIdx) && onActivated) {
                    onActivated(openIdx);
                }
            } else {
                dialog.closeDropdown();
            }
            return true;
        }
        if (event.type == SDL_KEYDOWN) {
            switch (event.key.keysym.sym) {
                case SDLK_ESCAPE:
                    dialog.closeDropdown();
                    return true;
                case SDLK_UP:
                case SDLK_KP_8:
                    dialog.selectPreviousDropdownChoice();
                    return true;
                case SDLK_DOWN:
                case SDLK_KP_2:
                    dialog.selectNextDropdownChoice();
                    return true;
                case SDLK_HOME:
                case SDLK_KP_7:
                    dialog.setDropdownHighlightIndex(0);
                    return true;
                case SDLK_END:
                case SDLK_KP_1: {
                    const int openIdx = dialog.getOpenDropdownIndex();
                    if (openIdx >= 0 && openIdx < static_cast<int>(dialog.getOptions().size()) &&
                        !dialog.getOptions()[openIdx].choices.empty()) {
                        dialog.setDropdownHighlightIndex(
                            static_cast<int>(dialog.getOptions()[openIdx].choices.size()) - 1);
                    }
                    return true;
                }
                case SDLK_RETURN:
                case SDLK_KP_ENTER:
                case SDLK_SPACE: {
                    const int openIdx = dialog.getOpenDropdownIndex();
                    const int hi = dialog.getDropdownHighlightIndex();
                    if (dialog.commitDropdownChoice(hi) && onActivated) {
                        onActivated(openIdx);
                    }
                    return true;
                }
                default:
                    return true;
            }
        }
        return true;
    }

    if (event.type == SDL_MOUSEWHEEL) {
        if (!dialog.isDropdownOpen() &&
            dialog.getLastVisibleOptionCount() > 0 &&
            dialog.getLastVisibleOptionCount() < static_cast<int>(dialog.getOptions().size())) {
            dialog.scrollOptions(-event.wheel.y);
        }
        return true;
    }

    if (event.type == SDL_TEXTINPUT) {
        if (_suppressNextTextInput) {
            _suppressNextTextInput = false;
            return true;
        }
        if (dialog.hasFocusedTextInput()) {
            for (const char* c = event.text.text; *c; ++c) {
                dialog.appendInputChar(*c);
            }
            return true;
        }
    }

    if (dialog.hasFocusedTextInput()) {
        if (event.type == SDL_KEYDOWN) {
            _suppressNextTextInput = false;
            if (event.key.keysym.sym == SDLK_BACKSPACE) {
                dialog.backspaceInput();
                return true;
            }
            if (event.key.keysym.sym == SDLK_v &&
                (event.key.keysym.mod & (KMOD_GUI | KMOD_CTRL)) != 0) {
                if (char* clip = SDL_GetClipboardText()) {
                    for (const char* c = clip; *c; ++c) {
                        dialog.appendInputChar(*c);
                    }
                    SDL_free(clip);
                }
                return true;
            }
            if (event.key.keysym.sym == SDLK_o &&
                (event.key.keysym.mod & (KMOD_GUI | KMOD_CTRL)) != 0 &&
                triggerBrowseForOption(dialog.getSelectedIndex())) {
                return true;
            }
        }
    }

    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        _modalMouseDownReceived = true;
        _suppressNextTextInput = false;
        auto optionIndex = _dialogRenderer->getOptionIndexAtPoint(dialog, event.button.x, event.button.y);
        if (optionIndex.has_value() && *optionIndex >= 0 && *optionIndex < static_cast<int>(dialog.getOptions().size()) &&
            dialog.getOptions()[*optionIndex].enabled) {
            dialog.setSelectedIndex(*optionIndex);
        }
        return true;
    }

    if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
        if (!_modalMouseDownReceived) {
            // Ignore stray mouse up from the click that originally triggered opening this dialog
            return true;
        }
        _modalMouseDownReceived = false;

        if (dialog.getOptions().empty()) {
            if (onDismiss) {
                onDismiss();
            }
            return true;
        }

        if (auto browseOptIdx = _dialogRenderer->getInputBrowseButtonOptionAtPoint(
                dialog, event.button.x, event.button.y)) {
            if (*browseOptIdx >= 0 && *browseOptIdx < static_cast<int>(dialog.getOptions().size()) &&
                dialog.getOptions()[*browseOptIdx].enabled) {
                triggerBrowseForOption(*browseOptIdx);
            }
            return true;
        }

        auto optionIndex = _dialogRenderer->getOptionIndexAtPoint(dialog, event.button.x, event.button.y);
        if (optionIndex.has_value()) {
            if (*optionIndex >= 0 && *optionIndex < static_cast<int>(dialog.getOptions().size()) &&
                dialog.getOptions()[*optionIndex].enabled) {
                const auto& clickedOpt = dialog.getOptions()[*optionIndex];
                if (clickedOpt.isTypedInputControl()) {
                    dialog.setSelectedIndex(*optionIndex);
                } else {
                    const bool wasDropdown = clickedOpt.isDropdown();
                    dialog.activateOption(*optionIndex);
                    if (!wasDropdown && onActivated) {
                        onActivated(*optionIndex);
                    }
                }
            }
        } else if (!_dialogRenderer->isPointInDialog(dialog, event.button.x, event.button.y)) {
            if (onDismiss) {
                onDismiss();
            }
        }
        return true;
    }

    if (event.type == SDL_KEYDOWN) {
        if (!isModifierKey(event.key.keysym.sym)) {
            _suppressNextTextInput = false;
        }
        if (dialog.getOptions().empty() && !dialog.hasInputField()) {
            if (!isModifierKey(event.key.keysym.sym) && onDismiss) {
                onDismiss();
            }
            return true;
        }
        switch (event.key.keysym.sym) {
            case SDLK_ESCAPE:
                if (onDismiss) {
                    onDismiss();
                }
                return true;
            case SDLK_RETURN:
            case SDLK_KP_ENTER:
            case SDLK_SPACE: {
                if (dialog.hasFocusedTextInput() && event.key.keysym.sym == SDLK_SPACE) {
                    return true;
                }
                const int sel = dialog.getSelectedIndex();
                if (sel >= 0 && sel < static_cast<int>(dialog.getOptions().size()) &&
                    dialog.getOptions()[sel].isDropdown()) {
                    dialog.openDropdown(sel);
                    return true;
                }
                if (sel >= 0 && sel < static_cast<int>(dialog.getOptions().size()) &&
                    dialog.getOptions()[sel].isTypedInputControl()) {
                    dialog.activateSelectedOption();
                    if (onActivated) {
                        onActivated(sel);
                    }
                    return true;
                }
                if (dialog.isCheckbox()) {
                    dialog.activateSelectedOption();
                    if (onActivated) {
                        onActivated(sel);
                    }
                    return true;
                }
                if (dialog.hasInputField() && dialog.getOptions().empty()) {
                    dialog.activateOption(0);
                    if (onActivated) {
                        onActivated(0);
                    }
                    return true;
                }
                if (!dialog.getOptions().empty()) {
                    if (dialog.activateSelectedOption()) {
                        if (onActivated) {
                            onActivated(sel);
                        }
                        return true;
                    }
                }
                if (onDismiss) {
                    onDismiss();
                }
                return true;
            }
            case SDLK_UP:
                dialog.selectPrevious();
                return true;
            case SDLK_KP_8:
                if (!dialog.hasFocusedTextInput()) {
                    dialog.selectPrevious();
                }
                return true;
            case SDLK_DOWN:
                dialog.selectNext();
                return true;
            case SDLK_KP_2:
                if (!dialog.hasFocusedTextInput()) {
                    dialog.selectNext();
                }
                return true;
            case SDLK_HOME:
            case SDLK_KP_7:
                if (!dialog.hasFocusedTextInput()) {
                    dialog.selectFirst();
                }
                return true;
            case SDLK_END:
            case SDLK_KP_1:
                if (!dialog.hasFocusedTextInput()) {
                    dialog.selectLast();
                }
                return true;
            case SDLK_PAGEUP:
                dialog.pageSelect(-1);
                return true;
            case SDLK_KP_9:
                if (!dialog.hasFocusedTextInput()) {
                    dialog.pageSelect(-1);
                }
                return true;
            case SDLK_PAGEDOWN:
                dialog.pageSelect(1);
                return true;
            case SDLK_KP_3:
                if (!dialog.hasFocusedTextInput()) {
                    dialog.pageSelect(1);
                }
                return true;
            case SDLK_LEFT:
            case SDLK_RIGHT:
            case SDLK_KP_4:
            case SDLK_KP_6: {
                const SDL_Keycode sym = event.key.keysym.sym;
                if ((sym == SDLK_KP_4 || sym == SDLK_KP_6) && dialog.hasFocusedTextInput()) {
                    return true;
                }
                const int sel = dialog.getSelectedIndex();
                if (sel >= 0 && sel < static_cast<int>(dialog.getOptions().size()) &&
                    dialog.getOptions()[sel].isDropdown()) {
                    const int delta = (sym == SDLK_LEFT || sym == SDLK_KP_4) ? -1 : 1;
                    if (dialog.cycleDropdownChoice(sel, delta) && onActivated) {
                        onActivated(sel);
                    }
                }
                return true;
            }
            default:
                if (!dialog.hasFocusedTextInput() &&
                    event.key.keysym.sym >= SDLK_a && event.key.keysym.sym <= SDLK_z) {
                    char key = static_cast<char>('a' + (event.key.keysym.sym - SDLK_a));
                    if (dialog.handleHotkey(key)) {
                        const int sel = dialog.getSelectedIndex();
                        if (sel >= 0 && sel < static_cast<int>(dialog.getOptions().size()) &&
                            dialog.getOptions()[sel].isDropdown()) {
                            dialog.openDropdown(sel);
                        } else if (sel >= 0 && sel < static_cast<int>(dialog.getOptions().size()) &&
                                   dialog.getOptions()[sel].isTypedInputControl()) {
                            _suppressNextTextInput = true;
                            dialog.setSelectedIndex(sel);
                        } else {
                            dialog.activateSelectedOption();
                            if (onActivated) {
                                onActivated(sel);
                            }
                        }
                        return true;
                    }
                }
                break;
        }
        return true;
    }

    return true;
}

void Screen::renderModalDialog(SDL_Renderer* /*renderer*/, const Dialog* dialog, bool showFrame) const {
    if (dialog && _dialogRenderer) {
        _dialogRenderer->renderDialog(*dialog, showFrame);
    }
}


float Screen::getScaleX() const {
    if (_screenManager) {
        return _screenManager->getScaleXForScreen(*this);
    }
    if (_renderer) {
        int screenW = 320, screenH = 200;
        SDL_GetRendererOutputSize(_renderer, &screenW, &screenH);
        return static_cast<float>(screenW) / 320.0f;
    }
    return 1.0f;
}

float Screen::getScaleY() const {
    if (_screenManager) {
        return _screenManager->getScaleYForScreen(*this);
    }
    if (_renderer) {
        int screenW = 320, screenH = 200;
        SDL_GetRendererOutputSize(_renderer, &screenW, &screenH);
        return static_cast<float>(screenH) / 200.0f;
    }
    return 1.0f;
}

SDL_Rect Screen::scaleRect(const SDL_Rect& rect) const {
    return Viceroy::scaleRect(rect, getScaleX(), getScaleY());
}

SDL_Point Screen::scalePoint(int x, int y) const {
    return Viceroy::scalePoint(x, y, getScaleX(), getScaleY());
}

SDL_Color Screen::getColor(uint8_t index) const {
    if (_screenManager) {
        return _screenManager->getColor(index);
    }
    const Colonize::Palette* pal = nullptr;
    if (_palette) {
        pal = _palette.get();
    } else if (_fontManager && _fontManager->getPalette()) {
        pal = _fontManager->getPalette().get();
    } else if (_assetManager && _assetManager->getDefaultPalette()) {
        pal = _assetManager->getDefaultPalette().get();
    }
    return EntityRenderer::getPaletteColor(pal, index);
}

// ============================================================================
// Text & Geometry Rendering Utilities (Delegated to RenderUtils)
// ============================================================================

int Screen::drawText(SDL_Renderer* renderer, const std::string& text, int x, int y,
                     SDL_Color color, FontType fontType, TextAlign align) {
    SDL_Renderer* r = renderer ? renderer : _renderer;
    assert(r != nullptr && "Screen::drawText called with null renderer");
    return Viceroy::drawText(r, _fontManager.get(), _textCache.get(), text, x, y,
                             color, fontType, align, getScaleX(), getScaleY(),
                             getColor(PaletteIndex::BrownHighlight), getColor(PaletteIndex::Black));
}

int Screen::drawText(const std::string& text, int x, int y,
                     SDL_Color color, FontType fontType, TextAlign align) {
    assert(_renderer != nullptr && "Screen::drawText called without an active renderer");
    return drawText(_renderer, text, x, y, color, fontType, align);
}

int Screen::drawTextVirtual(SDL_Renderer* renderer, const std::string& text, int vx, int vy,
                            SDL_Color color, FontType fontType, TextAlign align) {
    SDL_Renderer* r = renderer ? renderer : _renderer;
    assert(r != nullptr && "Screen::drawTextVirtual called with null renderer");
    return Viceroy::drawTextVirtual(r, _fontManager.get(), _textCache.get(), text, vx, vy,
                                    color, fontType, align, getScaleX(), getScaleY(),
                                    getColor(PaletteIndex::BrownHighlight), getColor(PaletteIndex::Black));
}

int Screen::drawTextVirtual(const std::string& text, int vx, int vy,
                            SDL_Color color, FontType fontType, TextAlign align) {
    assert(_renderer != nullptr && "Screen::drawTextVirtual called without an active renderer");
    return drawTextVirtual(_renderer, text, vx, vy, color, fontType, align);
}

int Screen::drawOption(SDL_Renderer* renderer, const std::string& text, int x, int y, int width,
                       bool selected, SDL_Color textColor, SDL_Color highlightColor, FontType fontType) {
    SDL_Renderer* r = renderer ? renderer : _renderer;
    assert(r != nullptr && "Screen::drawOption called with null renderer");
    return Viceroy::drawOption(r, _fontManager.get(), _textCache.get(), text, x, y, width,
                               selected, textColor, highlightColor, fontType, getScaleX(), getScaleY(),
                               getColor(PaletteIndex::BrownHighlight), getColor(PaletteIndex::Black));
}

int Screen::drawOption(const std::string& text, int x, int y, int width,
                       bool selected, SDL_Color textColor, SDL_Color highlightColor, FontType fontType) {
    assert(_renderer != nullptr && "Screen::drawOption called without an active renderer");
    return drawOption(_renderer, text, x, y, width, selected, textColor, highlightColor, fontType);
}

void Screen::drawFilledRect(const SDL_Rect& rect, SDL_Color color, bool scaled) {
    assert(_renderer != nullptr && "Screen::drawFilledRect called without an active renderer");
    if (!_renderer) return;
    const float sx = scaled ? getScaleX() : 1.0f;
    const float sy = scaled ? getScaleY() : 1.0f;
    Viceroy::drawFilledRect(_renderer, color, rect, sx, sy);
}

void Screen::drawStrokedRect(const SDL_Rect& rect, SDL_Color color, int thickness, bool scaled) {
    assert(_renderer != nullptr && "Screen::drawStrokedRect called without an active renderer");
    if (!_renderer || thickness <= 0) return;
    const float sx = scaled ? getScaleX() : 1.0f;
    const float sy = scaled ? getScaleY() : 1.0f;
    Viceroy::drawStrokedRect(_renderer, color, thickness, rect, sx, sy);
}

void Screen::drawLineVirtual(int x1, int y1, int x2, int y2, SDL_Color color) {
    assert(_renderer != nullptr && "Screen::drawLineVirtual called without an active renderer");
    if (!_renderer) return;
    if (x1 == x2) {
        int minY = std::min(y1, y2);
        int h = std::abs(y2 - y1);
        drawFilledRect(SDL_Rect{ x1, minY, 1, std::max(1, h) }, color, true);
    } else if (y1 == y2) {
        int minX = std::min(x1, x2);
        int w = std::abs(x2 - x1);
        drawFilledRect(SDL_Rect{ minX, y1, std::max(1, w), 1 }, color, true);
    } else {
        const float sx = getScaleX();
        const float sy = getScaleY();
        SDL_SetRenderDrawColor(_renderer, color.r, color.g, color.b, color.a);
        SDL_RenderDrawLine(_renderer,
                           static_cast<int>(std::lround(x1 * sx)),
                           static_cast<int>(std::lround(y1 * sy)),
                           static_cast<int>(std::lround(x2 * sx)),
                           static_cast<int>(std::lround(y2 * sy)));
    }
}

void Screen::drawSprite(SDL_Renderer* renderer, const std::string& sheetName, size_t spriteIdx,
                        int vx, int vy, float scaleX, float scaleY) {
    SDL_Renderer* targetRenderer = renderer ? renderer : _renderer;
    Viceroy::drawSprite(targetRenderer, _assetManager, sheetName, spriteIdx, vx, vy, scaleX, scaleY);
}

void Screen::drawSprite(const std::string& sheetName, size_t spriteIdx, int vx, int vy) {
    drawSprite(_renderer, sheetName, spriteIdx, vx, vy, getScaleX(), getScaleY());
}

void Screen::drawSpriteScaled(SDL_Renderer* renderer, const std::string& sheetName, size_t spriteIdx,
                              int vx, int vy, int vw, int vh, float scaleX, float scaleY) {
    SDL_Renderer* targetRenderer = renderer ? renderer : _renderer;
    Viceroy::drawSpriteScaled(targetRenderer, _assetManager, sheetName, spriteIdx, vx, vy, vw, vh, scaleX, scaleY);
}

void Screen::drawSpriteScaled(const std::string& sheetName, size_t spriteIdx, int vx, int vy, int vw, int vh) {
    drawSpriteScaled(_renderer, sheetName, spriteIdx, vx, vy, vw, vh, getScaleX(), getScaleY());
}

void Screen::drawSpriteShadow(SDL_Renderer* renderer, const std::string& sheetName, size_t spriteIdx,
                              int vx, int vy, int shadowOffsetX, float scaleX, float scaleY) {
    SDL_Renderer* targetRenderer = renderer ? renderer : _renderer;
    Viceroy::drawSpriteShadow(targetRenderer, _assetManager, sheetName, spriteIdx, vx, vy, shadowOffsetX, scaleX, scaleY);
}

void Screen::drawSpriteShadow(const std::string& sheetName, size_t spriteIdx, int vx, int vy, int shadowOffsetX) {
    drawSpriteShadow(_renderer, sheetName, spriteIdx, vx, vy, shadowOffsetX, getScaleX(), getScaleY());
}

int Screen::drawResourceIcons(SDL_Renderer* renderer,
                              const std::string& sheetName,
                              size_t spriteIdx,
                              int count,
                              int startX, int startY,
                              int availableWidth,
                              bool drawNumber,
                              float scaleX,
                              float scaleY,
                              int overlaySpriteIdx,
                              bool center,
                              int defaultStep,
                              int minStep) {
    SDL_Renderer* targetRenderer = renderer ? renderer : _renderer;
    return Viceroy::drawResourceIcons(targetRenderer, _assetManager, _fontManager.get(), _textCache.get(),
                                      sheetName, spriteIdx, count, startX, startY, availableWidth,
                                      drawNumber, scaleX, scaleY, overlaySpriteIdx, center, defaultStep, minStep);
}

int Screen::drawResourceIcons(const std::string& sheetName,
                              size_t spriteIdx,
                              int count,
                              int startX, int startY,
                              int availableWidth,
                              bool drawNumber,
                              int overlaySpriteIdx,
                              bool center,
                              int defaultStep,
                              int minStep) {
    return drawResourceIcons(_renderer, sheetName, spriteIdx, count, startX, startY, availableWidth,
                             drawNumber, getScaleX(), getScaleY(), overlaySpriteIdx, center, defaultStep, minStep);
}

int Screen::drawResourceIconSequence(SDL_Renderer* renderer,
                                     const std::string& sheetName,
                                     const std::vector<size_t>& spriteIndices,
                                     int startX, int startY,
                                     int availableWidth,
                                     bool drawNumber,
                                     float scaleX,
                                     float scaleY,
                                     int overlaySpriteIdx,
                                     bool center,
                                     int defaultStep,
                                     int minStep) {
    SDL_Renderer* targetRenderer = renderer ? renderer : _renderer;
    return Viceroy::drawResourceIconSequence(targetRenderer, _assetManager, _fontManager.get(), _textCache.get(),
                                             sheetName, spriteIndices, startX, startY, availableWidth,
                                             drawNumber, scaleX, scaleY, overlaySpriteIdx, center, defaultStep, minStep);
}

int Screen::drawResourceIcons(SDL_Renderer* renderer,
                              const std::string& sheetName,
                              size_t spriteIdx,
                              int count,
                              int startX, int startY,
                              const ResourceRenderOptions& options) {
    SDL_Renderer* targetRenderer = renderer ? renderer : _renderer;
    ResourceRenderer rr(_assetManager, _fontManager.get(), _textCache.get());
    return rr.renderIcons(targetRenderer, sheetName, spriteIdx, count, startX, startY, options);
}

int Screen::drawResourceIcons(const std::string& sheetName,
                              size_t spriteIdx,
                              int count,
                              int startX, int startY,
                              const ResourceRenderOptions& options) {
    ResourceRenderOptions opt = options;
    opt.scaleX = getScaleX();
    opt.scaleY = getScaleY();
    return drawResourceIcons(_renderer, sheetName, spriteIdx, count, startX, startY, opt);
}

int Screen::drawResourceIconSequence(SDL_Renderer* renderer,
                                     const std::string& sheetName,
                                     const std::vector<size_t>& spriteIndices,
                                     int startX, int startY,
                                     const ResourceRenderOptions& options) {
    SDL_Renderer* targetRenderer = renderer ? renderer : _renderer;
    ResourceRenderer rr(_assetManager, _fontManager.get(), _textCache.get());
    return rr.renderSequence(targetRenderer, sheetName, spriteIndices, startX, startY, options);
}

int Screen::drawResourceIconSequence(const std::string& sheetName,
                                     const std::vector<size_t>& spriteIndices,
                                     int startX, int startY,
                                     const ResourceRenderOptions& options) {
    ResourceRenderOptions opt = options;
    opt.scaleX = getScaleX();
    opt.scaleY = getScaleY();
    return drawResourceIconSequence(_renderer, sheetName, spriteIndices, startX, startY, opt);
}

int Screen::drawDosResourceIcons(SDL_Renderer* renderer,
                                 const std::string& sheetName,
                                 size_t spriteIdx,
                                 int count,
                                 int startX, int startY,
                                 int availableWidth,
                                 int centerWidth,
                                 bool alwaysShowNumbers,
                                 float scaleX,
                                 float scaleY) {
    SDL_Renderer* targetRenderer = renderer ? renderer : _renderer;
    return Viceroy::drawDosResourceIcons(targetRenderer, _assetManager, _fontManager.get(), _textCache.get(),
                                         sheetName, spriteIdx, count, startX, startY,
                                         availableWidth, centerWidth, alwaysShowNumbers,
                                         scaleX, scaleY);
}

void Screen::fillTiledTexture(SDL_Texture* texture, const SDL_Rect& rect, const SDL_Rect* srcTile) {
    assert(_renderer != nullptr && "Screen::fillTiledTexture called without an active renderer");
    Viceroy::fillTiledTexture(_renderer, texture, rect, srcTile, getScaleX(), getScaleY());
}

void Screen::fillTiledRect(const SDL_Rect& rect, const std::string& spriteSheetFile, size_t spriteIndex) {
    assert(_renderer != nullptr && "Screen::fillTiledRect called without an active renderer");
    Viceroy::fillTiledRect(_renderer, _assetManager, rect, spriteSheetFile, spriteIndex, getScaleX(), getScaleY());
}

int Screen::measureText(const std::string& text, FontType fontType) const {
    return Viceroy::measureText(_fontManager.get(), text, fontType);
}

int Screen::getLineHeight(FontType fontType) const {
    return Viceroy::getLineHeight(_fontManager.get(), fontType);
}

void Screen::getScreenSize(int& outWidth, int& outHeight) const {
    if (_screenManager) {
        const SDL_Rect vp = _screenManager->getViewportForScreen(*this);
        outWidth = vp.w;
        outHeight = vp.h;
        return;
    }
    if (_renderer) {
        SDL_GetRendererOutputSize(_renderer, &outWidth, &outHeight);
    } else {
        outWidth = 320;
        outHeight = 200;
    }
}

void Screen::getScreenSize(SDL_Renderer* renderer, int& outWidth, int& outHeight) const {
    if (_screenManager) {
        const SDL_Rect vp = _screenManager->getViewportForScreen(*this);
        outWidth = vp.w;
        outHeight = vp.h;
        return;
    }
    if (renderer) {
        SDL_GetRendererOutputSize(renderer, &outWidth, &outHeight);
    } else {
        getScreenSize(outWidth, outHeight);
    }
}

void Screen::getScaleFactors(float& outScaleX, float& outScaleY) const {
    outScaleX = getScaleX();
    outScaleY = getScaleY();
}

void Screen::getScaleFactors(SDL_Renderer* renderer, float& outScaleX, float& outScaleY) const {
    if (_screenManager) {
        outScaleX = _screenManager->getScaleXForScreen(*this);
        outScaleY = _screenManager->getScaleYForScreen(*this);
        return;
    }
    if (renderer) {
        int w = 320, h = 200;
        SDL_GetRendererOutputSize(renderer, &w, &h);
        outScaleX = w / 320.0f;
        outScaleY = h / 200.0f;
    } else {
        outScaleX = getScaleX();
        outScaleY = getScaleY();
    }
}

// ============================================================================
// ScreenManager implementation
// ============================================================================

void ScreenManager::pushScreen(std::unique_ptr<Screen> screen) {
    if (_destroying || !screen) {
        return;
    }
    _pendingTransitions.push_back({PendingTransition::Push, std::move(screen)});
}

bool ScreenManager::popScreen() {
    if (_destroying || (_screens.empty() && _pendingTransitions.empty())) {
        return false;
    }
    _pendingTransitions.push_back({PendingTransition::Pop, nullptr});
    return true;
}

void ScreenManager::replaceScreen(std::unique_ptr<Screen> screen) {
    if (_destroying || !screen) {
        return;
    }
    _pendingTransitions.push_back({PendingTransition::Replace, std::move(screen)});
}

void ScreenManager::setRootScreen(std::unique_ptr<Screen> screen) {
    if (_destroying || !screen) {
        return;
    }
    _pendingTransitions.push_back({PendingTransition::SetRoot, std::move(screen)});
}

void ScreenManager::applyPendingTransitions() {
    while (!_pendingTransitions.empty()) {
        auto transitions = std::move(_pendingTransitions);
        _pendingTransitions.clear();

        for (auto& item : transitions) {
            switch (item.type) {
                case PendingTransition::Push:
                    if (item.screen) {
                        if (!_screens.empty()) {
                            _screens.back()->onPause();
                        }
                        configureScreen(item.screen.get());
                        item.screen->onEnter();
                        _screens.push_back(std::move(item.screen));
                    }
                    break;

                case PendingTransition::Pop:
                    if (!_screens.empty()) {
                        auto top = std::move(_screens.back());
                        _screens.pop_back();
                        top->onExit();
                        if (!_screens.empty()) {
                            _screens.back()->onResume();
                        }
                        top->onPopped();
                        top.reset();
                    }
                    break;

                case PendingTransition::Replace:
                    if (item.screen) {
                        if (!_screens.empty()) {
                            auto top = std::move(_screens.back());
                            _screens.pop_back();
                            top->onExit();
                            top.reset();
                        }
                        configureScreen(item.screen.get());
                        item.screen->onEnter();
                        _screens.push_back(std::move(item.screen));
                    }
                    break;

                case PendingTransition::SetRoot:
                    if (item.screen) {
                        while (!_screens.empty()) {
                            auto top = std::move(_screens.back());
                            _screens.pop_back();
                            top->onExit();
                            top.reset();
                        }
                        configureScreen(item.screen.get());
                        item.screen->onEnter();
                        _screens.push_back(std::move(item.screen));
                    }
                    break;

                case PendingTransition::None:
                    break;
            }
        }
    }
    syncTextInputState();
}

void ScreenManager::syncTextInputState() {
    if (!_window) {
        return;
    }
    const bool want = !_screens.empty() && _screens.back()->wantsTextInput();
    if (want != _textInputActive) {
        if (want) {
            SDL_StartTextInput();
        } else {
            SDL_StopTextInput();
        }
        _textInputActive = want;
    }
}


Screen* ScreenManager::getCurrentScreen() {
    return _screens.empty() ? nullptr : _screens.back().get();
}

DisplayMetrics ScreenManager::computeDisplayMetrics(int outputW,
                                                     int outputH,
                                                     int windowW,
                                                     int windowH,
                                                     int configuredUiScale,
                                                     bool crtAspect) {
    DisplayMetrics m;
    m.outputWidth = std::max(1, outputW);
    m.outputHeight = std::max(1, outputH);
    m.windowWidth = std::max(1, windowW);
    m.windowHeight = std::max(1, windowH);

    const float aspectY = crtAspect ? 1.2f : 1.0f;
    const float sx = static_cast<float>(m.outputWidth) / 320.0f;
    const float sy = static_cast<float>(m.outputHeight) / (200.0f * aspectY);
    m.fitScale = std::max(0.5f, std::min(sx, sy));
    m.fitScaleY = m.fitScale * aspectY;

    const int fixedW = std::clamp(static_cast<int>(std::lround(320.0f * m.fitScale)), 1, m.outputWidth);
    const int fixedH = std::clamp(static_cast<int>(std::lround(200.0f * m.fitScaleY)), 1, m.outputHeight);
    m.fixedViewport = SDL_Rect{
        (m.outputWidth - fixedW) / 2,
        (m.outputHeight - fixedH) / 2,
        fixedW,
        fixedH
    };

    if (configuredUiScale > 0) {
        m.uiScale = std::clamp(static_cast<float>(configuredUiScale),
                               1.0f,
                               std::max(1.0f, m.fitScale));
    } else {
        const bool isClassic16x10 = std::abs(sx - sy) < 0.02f;
        if (m.fitScale < 2.0f || (isClassic16x10 && m.fitScale <= 4.0f)) {
            m.uiScale = m.fitScale;
        } else {
            const float target = std::floor(static_cast<float>(m.outputHeight) / (320.0f * aspectY));
            const float maxIntScale = std::max(2.0f, std::min(4.0f, std::floor(m.fitScale)));
            m.uiScale = std::clamp(target, 2.0f, maxIntScale);
        }
    }
    m.uiScaleY = m.uiScale * aspectY;

    return m;
}

void ScreenManager::refreshDisplayMetrics() {
    int outW = _displayMetrics.outputWidth;
    int outH = _displayMetrics.outputHeight;
    if (_renderer) {
        SDL_GetRendererOutputSize(_renderer, &outW, &outH);
    } else if (_window) {
        SDL_GetWindowSize(_window, &outW, &outH);
    }

    int winW = outW;
    int winH = outH;
    if (_window) {
        SDL_GetWindowSize(_window, &winW, &winH);
    }

    const int configuredScale = _clientConfig ? _clientConfig->getUiScale() : 0;
    const bool crtAspect = _clientConfig &&
        _clientConfig->getPixelAspectMode() == PixelAspectMode::Crt4x3;
    const DisplayMetrics next =
        computeDisplayMetrics(outW, outH, winW, winH, configuredScale, crtAspect);
    const bool scaleChanged =
        (next.outputWidth != _displayMetrics.outputWidth) ||
        (next.outputHeight != _displayMetrics.outputHeight) ||
        (std::abs(next.uiScale - _displayMetrics.uiScale) > 0.001f) ||
        (std::abs(next.uiScaleY - _displayMetrics.uiScaleY) > 0.001f) ||
        (std::abs(next.fitScale - _displayMetrics.fitScale) > 0.001f) ||
        (std::abs(next.fitScaleY - _displayMetrics.fitScaleY) > 0.001f);

    _displayMetrics = next;
    if (scaleChanged && _textCache) {
        _textCache->clear();
    }
}

void ScreenManager::applyDisplayConfig() {
    if (_window && _clientConfig) {
        const Uint32 targetFlags = _clientConfig->isFullscreen() ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0;
        const Uint32 curFlags = SDL_GetWindowFlags(_window);
        const bool curFullscreen = (curFlags & SDL_WINDOW_FULLSCREEN_DESKTOP) != 0 ||
                                   (curFlags & SDL_WINDOW_FULLSCREEN) != 0;
        if (curFullscreen != _clientConfig->isFullscreen()) {
            SDL_SetWindowFullscreen(_window, targetFlags);
            if (!_clientConfig->isFullscreen()) {
#ifdef __APPLE__
                // On macOS (Cocoa / sdl2-compat), exiting fullscreen can leave the NSWindow
                // without its titled style mask while SDL still reports the window as bordered
                // (making a single SDL_SetWindowBordered(SDL_TRUE) a no-op). Toggling
                // FALSE -> TRUE forces Cocoa to re-apply the decorated window style mask.
                SDL_SetWindowBordered(_window, SDL_FALSE);
                SDL_SetWindowBordered(_window, SDL_TRUE);
#else
                SDL_SetWindowBordered(_window, SDL_TRUE);
#endif
                SDL_SetWindowResizable(_window, SDL_TRUE);
            }
        }
        if (!_clientConfig->isFullscreen()) {
            int curW = 0;
            int curH = 0;
            SDL_GetWindowSize(_window, &curW, &curH);
            const int targetW = _clientConfig->getWindowWidth();
            const int targetH = _clientConfig->getWindowHeight();
            if (curW != targetW || curH != targetH) {
                SDL_SetWindowSize(_window, targetW, targetH);
                SDL_SetWindowPosition(_window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
            }
        }
    }

    if (_clientConfig) {
        const bool linearFilter =
            _clientConfig->getScalingFilterMode() == ScalingFilterMode::Linear;
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, linearFilter ? "linear" : "nearest");
        if (_assetManager) {
            _assetManager->setTextureScaleMode(linearFilter);
        }
#if SDL_VERSION_ATLEAST(2, 0, 18)
        if (_renderer) {
            SDL_RenderSetVSync(_renderer, _clientConfig->isVSyncEnabled() ? 1 : 0);
        }
#endif
    }

    if (_displayConfigCallback && _clientConfig) {
        _displayConfigCallback(*_clientConfig);
    }

    refreshDisplayMetrics();
    if (_textCache) {
        _textCache->clear();
    }
    if (_dialogRenderer && !_screens.empty()) {
        const Screen& top = *_screens.back();
        const SDL_Rect vp = getViewportForScreen(top);
        _dialogRenderer->setViewportSize(
            vp.w, vp.h, getScaleXForScreen(top), getScaleYForScreen(top));
    }
}

bool ScreenManager::isScreenWindowed(const Screen& screen) const {
    if (!_clientConfig || !_clientConfig->isWindowedSubScreensEnabled() ||
        !screen.supportsWindowedSubScreen()) {
        return false;
    }
    return _screens.size() >= 2 &&
           _screens.front().get() != &screen &&
           _screens.front()->isResponsiveFullWindow();
}

SDL_Rect ScreenManager::getViewportForScreen(const Screen& screen) const {
    if (screen.isResponsiveFullWindow()) {
        return SDL_Rect{0, 0, _displayMetrics.outputWidth, _displayMetrics.outputHeight};
    }
    if (isScreenWindowed(screen)) {
        const float baseScaleX = std::max(0.5f, _displayMetrics.uiScale);
        const float baseScaleY = std::max(0.5f, _displayMetrics.uiScaleY);
        const int menuBarH = static_cast<int>(std::lround(7.0f * baseScaleY));
        const int marginX = std::max(2, static_cast<int>(std::lround(2.0f * baseScaleX)));
        const int marginY = std::max(2, static_cast<int>(std::lround(2.0f * baseScaleY)));
        const int availW = std::max(1, _displayMetrics.outputWidth - marginX * 2);
        const int availH = std::max(1, _displayMetrics.outputHeight - menuBarH - marginY * 2);

        float scaleFactor = 1.0f;
        const float desiredW = 320.0f * baseScaleX;
        const float desiredH = 200.0f * baseScaleY;
        if (desiredW > static_cast<float>(availW) || desiredH > static_cast<float>(availH)) {
            scaleFactor = std::min(static_cast<float>(availW) / desiredW,
                                   static_cast<float>(availH) / desiredH);
        }

        const int w = std::max(1, static_cast<int>(std::lround(desiredW * scaleFactor)));
        const int h = std::max(1, static_cast<int>(std::lround(desiredH * scaleFactor)));
        const int x = std::max(0, (_displayMetrics.outputWidth - w) / 2);
        const int y = menuBarH + marginY + std::max(0, (availH - h) / 2);
        return SDL_Rect{x, y, w, h};
    }
    return _displayMetrics.fixedViewport;
}

float ScreenManager::getScaleForScreen(const Screen& screen) const {
    return getScaleXForScreen(screen);
}

float ScreenManager::getScaleXForScreen(const Screen& screen) const {
    if (screen.isResponsiveFullWindow()) {
        return _displayMetrics.uiScale;
    }
    if (isScreenWindowed(screen)) {
        return static_cast<float>(getViewportForScreen(screen).w) / 320.0f;
    }
    return _displayMetrics.fitScale;
}

float ScreenManager::getScaleYForScreen(const Screen& screen) const {
    if (screen.isResponsiveFullWindow()) {
        return _displayMetrics.uiScaleY;
    }
    if (isScreenWindowed(screen)) {
        return static_cast<float>(getViewportForScreen(screen).h) / 200.0f;
    }
    return _displayMetrics.fitScaleY;
}

ScreenResult ScreenManager::handleEvent(const SDL_Event& event) {
    if (_screens.empty()) {
        return ScreenResult::Exit;
    }

    refreshDisplayMetrics();
    Screen* topScreen = _screens.back().get();
    const SDL_Rect targetVp = getViewportForScreen(*topScreen);
    if (_dialogRenderer) {
        _dialogRenderer->setViewportSize(
            targetVp.w, targetVp.h,
            getScaleXForScreen(*topScreen),
            getScaleYForScreen(*topScreen));
    }

    SDL_Event translated = event;
    auto translatePoint = [&](int& x, int& y) {
        if (_displayMetrics.windowWidth > 0 && _displayMetrics.windowHeight > 0 &&
            (_displayMetrics.windowWidth != _displayMetrics.outputWidth ||
             _displayMetrics.windowHeight != _displayMetrics.outputHeight)) {
            const float sx = static_cast<float>(_displayMetrics.outputWidth) /
                             static_cast<float>(_displayMetrics.windowWidth);
            const float sy = static_cast<float>(_displayMetrics.outputHeight) /
                             static_cast<float>(_displayMetrics.windowHeight);
            x = static_cast<int>(std::lround(static_cast<float>(x) * sx));
            y = static_cast<int>(std::lround(static_cast<float>(y) * sy));
        }
        x -= targetVp.x;
        y -= targetVp.y;
    };

    if (translated.type == SDL_MOUSEBUTTONDOWN || translated.type == SDL_MOUSEBUTTONUP) {
        translatePoint(translated.button.x, translated.button.y);
    } else if (translated.type == SDL_MOUSEMOTION) {
        translatePoint(translated.motion.x, translated.motion.y);
    }

    const size_t prevCount = _pendingTransitions.size();
    ScreenResult result = topScreen->handleEvent(translated);
    
    if (result == ScreenResult::PopScreen) {
        bool hasExplicitPopOrReplace = false;
        for (size_t i = prevCount; i < _pendingTransitions.size(); ++i) {
            const auto t = _pendingTransitions[i].type;
            if (t == PendingTransition::Pop || t == PendingTransition::Replace || t == PendingTransition::SetRoot) {
                hasExplicitPopOrReplace = true;
                break;
            }
        }
        if (!hasExplicitPopOrReplace) {
            _pendingTransitions.insert(_pendingTransitions.begin() + static_cast<std::ptrdiff_t>(prevCount),
                                       TransitionAction{PendingTransition::Pop, nullptr});
        }
    } else if (result == ScreenResult::Exit) {
        return ScreenResult::Exit;
    }

    applyPendingTransitions();
    syncTextInputState();
    
    return _screens.empty() ? ScreenResult::Exit : ScreenResult::Continue;
}

ScreenResult ScreenManager::update(float deltaTime) {
    if (_screens.empty()) {
        return ScreenResult::Exit;
    }
    
    const size_t prevCount = _pendingTransitions.size();
    ScreenResult result = _screens.back()->update(deltaTime);
    
    if (result == ScreenResult::PopScreen) {
        bool hasExplicitPopOrReplace = false;
        for (size_t i = prevCount; i < _pendingTransitions.size(); ++i) {
            const auto t = _pendingTransitions[i].type;
            if (t == PendingTransition::Pop || t == PendingTransition::Replace || t == PendingTransition::SetRoot) {
                hasExplicitPopOrReplace = true;
                break;
            }
        }
        if (!hasExplicitPopOrReplace) {
            _pendingTransitions.insert(_pendingTransitions.begin() + static_cast<std::ptrdiff_t>(prevCount),
                                       TransitionAction{PendingTransition::Pop, nullptr});
        }
    } else if (result == ScreenResult::Exit) {
        return ScreenResult::Exit;
    }

    applyPendingTransitions();
    syncTextInputState();
    
    return _screens.empty() ? ScreenResult::Exit : ScreenResult::Continue;
}

SDL_Color ScreenManager::getColor(uint8_t index) const {
    const Colonize::Palette* pal = nullptr;
    if (_palette) {
        pal = _palette.get();
    } else if (_fontManager && _fontManager->getPalette()) {
        pal = _fontManager->getPalette().get();
    } else if (_assetManager && _assetManager->getDefaultPalette()) {
        pal = _assetManager->getDefaultPalette().get();
    }
    return EntityRenderer::getPaletteColor(pal, index);
}

void ScreenManager::render(SDL_Renderer* renderer) {
    assert(renderer != nullptr && "ScreenManager::render called with null renderer");
    _renderer = renderer;
    refreshDisplayMetrics();
    if (_screens.empty()) {
        return;
    }

    // Reset full window to black before drawing centered 320x200 or full-window screens
    SDL_RenderSetViewport(renderer, nullptr);
    const SDL_Color black = getColor(PaletteIndex::Black);
    SDL_SetRenderDrawColor(renderer, black.r, black.g, black.b, black.a);
    SDL_RenderClear(renderer);

    // Find the first screen to render:
    // If the top screen is an overlay or floating windowed sub-screen, walk backwards
    // until we find a full-window / fixed opaque base screen.
    size_t firstToRender = _screens.size() - 1;
    while (firstToRender > 0 &&
           (_screens[firstToRender]->isOverlay() ||
            isScreenWindowed(*_screens[firstToRender]))) {
        firstToRender--;
    }

    // Render from base screen up through overlays/windowed screens, applying aspect-corrected viewport per screen
    for (size_t i = firstToRender; i < _screens.size(); ++i) {
        Screen& s = *_screens[i];
        const SDL_Rect vp = getViewportForScreen(s);
        const bool windowed = isScreenWindowed(s);
        if (windowed) {
            SDL_RenderSetViewport(renderer, nullptr);
            const int border = std::max(2, static_cast<int>(std::lround(2.0f * getScaleXForScreen(s))));
            const int shadow = std::max(2, static_cast<int>(std::lround(3.0f * getScaleXForScreen(s))));
            const SDL_Rect frameRect{
                vp.x - border,
                vp.y - border,
                vp.w + border * 2,
                vp.h + border * 2
            };
            const SDL_Color shadowCol = getColor(PaletteIndex::Black);
            SDL_SetRenderDrawColor(renderer, shadowCol.r, shadowCol.g, shadowCol.b, 255);
            const SDL_Rect dropRect{frameRect.x + shadow, frameRect.y + shadow, frameRect.w, frameRect.h};
            SDL_RenderFillRect(renderer, &dropRect);

            const SDL_Color woodOuter = getColor(PaletteIndex::BrownBorder);
            SDL_SetRenderDrawColor(renderer, woodOuter.r, woodOuter.g, woodOuter.b, 255);
            SDL_RenderFillRect(renderer, &frameRect);

            const SDL_Color hiCol = getColor(PaletteIndex::BrownHighlight);
            SDL_SetRenderDrawColor(renderer, hiCol.r, hiCol.g, hiCol.b, 255);
            const SDL_Rect topEdge{frameRect.x, frameRect.y, frameRect.w, std::max(1, border / 2)};
            const SDL_Rect leftEdge{frameRect.x, frameRect.y, std::max(1, border / 2), frameRect.h};
            SDL_RenderFillRect(renderer, &topEdge);
            SDL_RenderFillRect(renderer, &leftEdge);
        }
        if (s.isResponsiveFullWindow()) {
            SDL_RenderSetViewport(renderer, nullptr);
        } else {
            SDL_RenderSetViewport(renderer, &vp);
        }
        if (_dialogRenderer) {
            _dialogRenderer->setViewportSize(
                vp.w, vp.h, getScaleXForScreen(s), getScaleYForScreen(s));
        }
        s.setRenderer(renderer);
        s.render(renderer);
    }

    SDL_RenderSetViewport(renderer, nullptr);
}

void Screen::playSound(Colonize::SoundId id, float volume) {
    if (_soundManager) {
        _soundManager->playSound(id, volume);
    }
}

void Screen::playMusic(MusicTrack track, bool loop) {
    if (_soundManager) {
        _soundManager->playMusic(track, loop);
    }
}

void Screen::playEventMusic(MusicTrack track) {
    if (_soundManager) {
        _soundManager->playEventMusic(track);
    }
}

void Screen::stopMusic() {
    if (_soundManager) {
        _soundManager->stopMusic();
    }
}

std::unique_ptr<Dialog> Screen::createTutorialDialog(
    GameState& state,
    int tutorialId,
    const std::unordered_map<std::string, std::string>& placeholders) {
    if (!state.isTutorialHintsEnabled() || state.isTutorialShown(tutorialId) ||
        !_dialogManager) {
        return nullptr;
    }
    const std::string key = "TUTORIAL" + std::to_string(tutorialId);
    auto dlg = _dialogManager->createDialog(key);
    if (!dlg) {
        return nullptr;
    }
    state.setTutorialShown(tutorialId, true);

    std::vector<std::pair<std::string, std::string>> sorted(
        placeholders.begin(), placeholders.end());
    std::sort(sorted.begin(), sorted.end(),
              [](const auto& a, const auto& b) {
                  return a.first.size() > b.first.size();
              });
    for (const auto& [k, v] : sorted) {
        dlg->setPlaceholder(k, v);
    }
    return dlg;
}

void ScreenManager::configureScreen(Screen* screen) {
    screen->setScreenManager(this);
    screen->setRenderer(_renderer);
    screen->setDialogManager(_dialogManager);
    screen->setDialogRenderer(_dialogRenderer);
    screen->setLabelManager(_labelManager);
    screen->setTextCache(_textCache);
    screen->setAssetManager(_assetManager);
    screen->setSoundManager(_soundManager);
    screen->setClientConfig(_clientConfig);
    screen->setOptionRegistry(_optionRegistry);
    screen->setGameData(_gameData);
    screen->setFontManager(_fontManager);
    screen->setPalette(_palette);
    screen->setAssetsPath(_assetsPath);
    screen->setVsvSavesPath(_vsvSavesPath);
}

std::string Screen::getEffectiveVsvSavesPath() const {
    if (!_vsvSavesPath.empty()) {
        return _vsvSavesPath;
    }
    if (_clientConfig) {
        return _clientConfig->getEffectiveSavesDir();
    }
    return ClientConfig::defaultSavesDir();
}

} // namespace Viceroy
