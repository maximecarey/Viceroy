#include "screens/MainMenuScreen.h"
#include "game/ClientConfig.h"
#include "game/OptionRegistry.h"
#include "managers/AssetManager.h"
#include "managers/FontManager.h"
#include "managers/SoundManager.h"
#include "screens/HallOfFameScreen.h"
#include "screens/LoadGameScreen.h"
#include "screens/NewGameScreen.h"
#include "PaletteConstants.h"
#include "Version.h"
#include <algorithm>
#include <cmath>
#include <iostream>

namespace Viceroy {

void MainMenuScreen::ensureMenuMusicPlaying() {
    if (!_soundManager || !_soundManager->isBackgroundMusicEnabled()) {
        return;
    }
    if (!_soundManager->isMusicPlaying() ||
        _soundManager->getCurrentMusicTrack() != MusicTrack::Tenochtitlan) {
        playMusic(MusicTrack::Tenochtitlan, true);
    }
}

void MainMenuScreen::onEnter() {
    _isPaused = false;
    _mainDialogMouseDownReceived = false;
    setBackgroundPicture("OPENMENU.PIK");
    createMainDialog();
    if (!_deferInitialMusic) {
        ensureMenuMusicPlaying();
    }
}

void MainMenuScreen::onExit() {
    _mainDialogMouseDownReceived = false;
    stopMusic();
}

void MainMenuScreen::onPause() {
    _isPaused = true;
    _mainDialogMouseDownReceived = false;
}

void MainMenuScreen::onResume() {
    // Returning from a sub-screen - recreate main dialog
    _isPaused = false;
    _deferInitialMusic = false;
    _mainDialogMouseDownReceived = false;
    _activeOptionsDialog.reset();
    _optionsDialogStack.clear();
    createMainDialog();
    ensureMenuMusicPlaying();
}

void MainMenuScreen::createMainDialog() {
    if (!_dialogManager) return;
    
    _mainDialog = _dialogManager->createDialog("BEGINMENU");
    if (!_mainDialog) {
        DialogSpec spec;
        spec.name = "BEGINMENU";
        spec.label = "Main Menu";
        spec.x = 106;
        spec.y = 28;
        spec.width = 110;
        spec.smallFont = false;
        auto makeOpt = [](const char* text) {
            DialogSpec::Option opt;
            opt.text = text;
            return opt;
        };
        spec.options = {
            makeOpt("~N New World"),
            makeOpt("~A America"),
            makeOpt("~C Customize"),
            makeOpt("~L Load Game"),
            makeOpt("~H Hall of Fame"),
        };
        _mainDialog = _dialogManager->createDialog(spec);
    }

    if (_mainDialog) {
        _baseMainDialogY = _mainDialog->getY();
        _mainDialog->setOptionActivatedCallback([this](Dialog&, int option) {
            queueMainMenuSelection(option);
        });

        // Set version placeholders
        _mainDialog->setPlaceholder("%STRING0", VERSION);
        _mainDialog->setPlaceholder("%STRING1", BUILD_DATE);
    }
}

SDL_Rect MainMenuScreen::computeCoverBackgroundRect(
    int screenW, int screenH, int imageW, int imageH, float aspectY) {
    const float effW = static_cast<float>(std::max(1, imageW));
    const float effH = static_cast<float>(std::max(1, imageH)) * std::max(0.1f, aspectY);
    const float coverScale = std::max(
        static_cast<float>(std::max(1, screenW)) / effW,
        static_cast<float>(std::max(1, screenH)) / effH);
    const int dstW = std::max(1, static_cast<int>(std::lround(effW * coverScale)));
    const int dstH = std::max(1, static_cast<int>(std::lround(effH * coverScale)));
    return SDL_Rect{
        (screenW - dstW) / 2,
        (screenH - dstH) / 2,
        dstW,
        dstH
    };
}

void MainMenuScreen::syncMainDialogPosition(int screenW, int screenH) {
    if (!_mainDialog || !_baseMainDialogY.has_value() || screenW <= 0 || screenH <= 0) {
        return;
    }

    const float scaleX = std::max(0.5f, getScaleX());
    const float scaleY = std::max(0.5f, getScaleY());
    const float aspectY = scaleY / scaleX;

    int imgW = 320;
    int imgH = 200;
    if (_backgroundTexture && _backgroundTexture->width > 0 && _backgroundTexture->height > 0) {
        imgW = _backgroundTexture->width;
        imgH = _backgroundTexture->height;
    }

    const SDL_Rect bgRect = computeCoverBackgroundRect(screenW, screenH, imgW, imgH, aspectY);
    int desiredPxY = bgRect.y + static_cast<int>(std::lround(
        static_cast<float>(*_baseMainDialogY) * static_cast<float>(bgRect.h) /
        static_cast<float>(imgH)));

    if (_dialogRenderer && _fontManager) {
        const Colonize::Font* normalFont = _fontManager->getNormalFont();
        const Colonize::Font* tinyFont = _fontManager->getTinyFont();
        const Colonize::Font* smallFont = _fontManager->getSmallFont();
        const Colonize::Font* compactFont = tinyFont ? tinyFont : (smallFont ? smallFont : normalFont);
        const Colonize::Font* font =
            (_mainDialog->useSmallFont() && compactFont) ? compactFont : (normalFont ? normalFont : compactFont);
        if (font) {
            const DialogRenderer::DialogLayout layout =
                _dialogRenderer->calculateDialogLayout(*_mainDialog, *font);
            const int margin = std::max(2, static_cast<int>(std::lround(2.0f * scaleY)));
            desiredPxY = std::clamp(
                desiredPxY, margin, std::max(margin, screenH - layout.dialogHeight - margin));
        }
    }

    _mainDialog->setY(std::max(0, static_cast<int>(std::lround(static_cast<float>(desiredPxY) / scaleY))));
}

void MainMenuScreen::queueMainMenuSelection(int option) {
    _pendingSelection = option;
}

ScreenResult MainMenuScreen::consumePendingMainMenuAction() {
    if (_pendingSelection < 0) {
        return ScreenResult::Continue;
    }

    int option = _pendingSelection;
    _pendingSelection = -1;
    return handleMainMenuSelection(option);
}

ScreenResult MainMenuScreen::handleEvent(const SDL_Event& event) {
    if (_activeOptionsDialog) {
        if (event.type == SDL_WINDOWEVENT &&
            (event.window.event == SDL_WINDOWEVENT_RESIZED ||
             event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)) {
            if (auto* reg = getOptionRegistry();
                reg && reg->hasRegisteredOptions(*_activeOptionsDialog)) {
                OptionContext ctx = makeOptionsContext();
                reg->refreshDialogOption(*_activeOptionsDialog, "window_resolution", ctx);
            }
            return ScreenResult::Continue;
        }

        Dialog* currentDialogPtr = _activeOptionsDialog.get();
        auto onDismiss = [this]() {
            if (_activeOptionsDialog) {
                saveOptionsDialogState(*_activeOptionsDialog);
            }
            _activeOptionsDialog.reset();
            std::string parentName;
            if (!_optionsDialogStack.empty()) {
                parentName = std::move(_optionsDialogStack.back());
                _optionsDialogStack.pop_back();
            }
            if (!parentName.empty()) {
                openOptionsDialog(parentName);
            }
        };
        auto onActivated = [this, currentDialogPtr](int optionIndex) {
            if (!_activeOptionsDialog || _activeOptionsDialog.get() != currentDialogPtr) {
                return;
            }
            const auto& options = _activeOptionsDialog->getOptions();
            if (optionIndex >= 0 && optionIndex < static_cast<int>(options.size())) {
                const auto& opt = options[static_cast<size_t>(optionIndex)];
                if (opt.enabled && !opt.dialog.empty()) {
                    const std::string nextDialog = opt.dialog;
                    const std::string parentName = _activeOptionsDialog->getName();
                    saveOptionsDialogState(*_activeOptionsDialog);
                    openOptionsDialog(nextDialog, parentName);
                    return;
                }
            }
            if ((_activeOptionsDialog->isCheckbox() ||
                 _activeOptionsDialog->hasDropdownOptions() ||
                 _activeOptionsDialog->hasTypedInputOptions()) &&
                getOptionRegistry() &&
                getOptionRegistry()->hasRegisteredOptions(*_activeOptionsDialog)) {
                saveOptionsDialogState(*_activeOptionsDialog);
            }
        };

        handleModalDialog(event, *_activeOptionsDialog, onDismiss, onActivated);
        return ScreenResult::Continue;
    }

    if (!_mainDialog) {
        return ScreenResult::Continue;
    }

    if (!_dialogRenderer) {
        if (event.type == SDL_KEYDOWN) {
            SDL_Keycode key = event.key.keysym.sym;
            if (key == SDLK_UP || key == SDLK_KP_8) {
                _mainDialog->selectPrevious();
            } else if (key == SDLK_DOWN || key == SDLK_KP_2) {
                _mainDialog->selectNext();
            } else if (key == SDLK_HOME || key == SDLK_KP_7) {
                _mainDialog->selectFirst();
            } else if (key == SDLK_END || key == SDLK_KP_1) {
                _mainDialog->selectLast();
            } else if (key == SDLK_PAGEUP || key == SDLK_KP_9) {
                _mainDialog->pageSelect(-1);
            } else if (key == SDLK_PAGEDOWN || key == SDLK_KP_3) {
                _mainDialog->pageSelect(1);
            } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
                if (_mainDialog->activateSelectedOption()) {
                    return consumePendingMainMenuAction();
                }
            } else if (key == SDLK_ESCAPE) {
                return ScreenResult::Exit;
            } else if (key >= SDLK_a && key <= SDLK_z) {
                char c = static_cast<char>(key);
                if (_mainDialog->handleHotkey(c) && _mainDialog->activateSelectedOption()) {
                    return consumePendingMainMenuAction();
                }
            }
        }
        return ScreenResult::Continue;
    }

    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        int screenW = 320, screenH = 200;
        getScreenSize(screenW, screenH);
        syncMainDialogPosition(screenW, screenH);
        auto optionIndex = _dialogRenderer->getOptionIndexAtPoint(
            *_mainDialog, event.button.x, event.button.y);
        if (optionIndex.has_value()) {
            _mainDialogMouseDownReceived = true;
            _mainDialog->setSelectedIndex(*optionIndex);
        } else {
            _mainDialogMouseDownReceived = false;
            _mainDialog->setSelectedIndex(-1); // Deselect if clicking outside options
        }

        return ScreenResult::Continue;
    }
    if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
        const bool hadMouseDown = _mainDialogMouseDownReceived;
        _mainDialogMouseDownReceived = false;
        if (!hadMouseDown) {
            return ScreenResult::Continue;
        }
        int screenW = 320, screenH = 200;
        getScreenSize(screenW, screenH);
        syncMainDialogPosition(screenW, screenH);
        auto optionIndex = _dialogRenderer->getOptionIndexAtPoint(
            *_mainDialog, event.button.x, event.button.y);
        if (optionIndex.has_value() && _mainDialog->activateOption(*optionIndex)) {
            return consumePendingMainMenuAction();
        }

        return ScreenResult::Continue;
    }

    if (event.type != SDL_KEYDOWN) {
        return ScreenResult::Continue;
    }
    
    SDL_Keycode key = event.key.keysym.sym;
    
    switch (key) {
        case SDLK_UP:
        case SDLK_KP_8:
            _mainDialog->selectPrevious();
            break;
        case SDLK_DOWN:
        case SDLK_KP_2:
            _mainDialog->selectNext();
            break;
        case SDLK_HOME:
        case SDLK_KP_7:
            _mainDialog->selectFirst();
            break;
        case SDLK_END:
        case SDLK_KP_1:
            _mainDialog->selectLast();
            break;
        case SDLK_PAGEUP:
        case SDLK_KP_9:
            _mainDialog->pageSelect(-1);
            break;
        case SDLK_PAGEDOWN:
        case SDLK_KP_3:
            _mainDialog->pageSelect(1);
            break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            if (_mainDialog->activateSelectedOption()) {
                return consumePendingMainMenuAction();
            }
            break;
        case SDLK_ESCAPE:
            return ScreenResult::Exit;
        default:
            if (key >= SDLK_a && key <= SDLK_z) {
                char c = static_cast<char>(key);
                if (_mainDialog->handleHotkey(c) && _mainDialog->activateSelectedOption()) {
                    return consumePendingMainMenuAction();
                }
            }
            break;
    }
    
    return ScreenResult::Continue;
}

ScreenResult MainMenuScreen::handleMainMenuSelection(int option) {
    int builtinIndex = option;
    if (_mainDialog) {
        const auto& options = _mainDialog->getOptions();
        if (option >= 0 && option < static_cast<int>(options.size())) {
            const auto& opt = options[static_cast<size_t>(option)];
            if (!opt.dialog.empty()) {
                openOptionsDialog(opt.dialog);
                return ScreenResult::Continue;
            }
            builtinIndex = 0;
            for (int i = 0; i < option; ++i) {
                if (options[static_cast<size_t>(i)].dialog.empty()) {
                    ++builtinIndex;
                }
            }
        }
    }

    auto menuOption = static_cast<MainMenuOption>(builtinIndex);
    
    switch (menuOption) {
        case MainMenuOption::NewWorldGame:
            pushScreen(std::make_unique<NewGameScreen>(NewGameType::NewWorld));
            break;
            
        case MainMenuOption::AmericaGame:
            pushScreen(std::make_unique<NewGameScreen>(NewGameType::America));
            break;
            
        case MainMenuOption::CustomizeWorld:
            pushScreen(std::make_unique<NewGameScreen>(NewGameType::CustomWorld));
            break;
            
        case MainMenuOption::LoadGame:
            pushScreen(std::make_unique<LoadGameScreen>());
            break;
            
        case MainMenuOption::HallOfFame:
            pushScreen(std::make_unique<HallOfFameScreen>());
            break;
    }
    
    return ScreenResult::Continue;
}

OptionContext MainMenuScreen::makeOptionsContext() {
    const auto* sm = getScreenManager();
    return OptionContext{
        nullptr,
        getClientConfig(),
        [this]() {
            if (auto* mgr = getScreenManager()) {
                mgr->applyDisplayConfig();
            }
        },
        sm ? sm->getDisplayMetrics().windowWidth : 0,
        sm ? sm->getDisplayMetrics().windowHeight : 0,
        [this]() {
            if (auto* audio = getSoundManager(); audio && getClientConfig()) {
                audio->syncFromClientConfig(*getClientConfig());
                ensureMenuMusicPlaying();
            }
        },
        getAssetsPath(),
        getEffectiveVsvSavesPath(),
        [this](const std::string& path) {
            if (auto* mgr = getScreenManager()) {
                mgr->setVsvSavesPath(path);
            }
            setVsvSavesPath(path);
        }
    };
}

void MainMenuScreen::openOptionsDialog(const std::string& dialogName,
                                         const std::string& parentDialogName) {
    if (!_dialogManager || dialogName.empty()) {
        return;
    }
    auto dlg = _dialogManager->createDialog(dialogName);
    if (!dlg) {
        return;
    }
    if (dialogName == "VICEROYOPTIONS") {
        if (auto* gameplayOpt = dlg->findOptionById("menu_gameplay")) {
            gameplayOpt->enabled = false;
        }
        const int sel = dlg->getSelectedIndex();
        const auto& opts = dlg->getOptions();
        if (sel >= 0 && sel < static_cast<int>(opts.size()) &&
            !opts[static_cast<size_t>(sel)].enabled) {
            dlg->selectNext();
        }
    }
    loadOptionsDialogState(*dlg);
    _activeOptionsDialog = std::move(dlg);
    if (!parentDialogName.empty()) {
        _optionsDialogStack.push_back(parentDialogName);
    }
}

void MainMenuScreen::loadOptionsDialogState(Dialog& dialog) {
    if (auto* reg = getOptionRegistry(); reg && reg->hasRegisteredOptions(dialog)) {
        OptionContext ctx = makeOptionsContext();
        reg->loadDialogStates(dialog, ctx);
    }
}

void MainMenuScreen::saveOptionsDialogState(Dialog& dialog) {
    if (auto* reg = getOptionRegistry(); reg && reg->hasRegisteredOptions(dialog)) {
        OptionContext ctx = makeOptionsContext();
        bool globalConfigChanged = false;
        reg->saveDialogStates(dialog, ctx, &globalConfigChanged);
        reg->refreshDialogEnabledStates(dialog, ctx);
        if (globalConfigChanged && getClientConfig()) {
            getClientConfig()->save();
        }
    }
}

ScreenResult MainMenuScreen::update(float /*deltaTime*/) {
    return ScreenResult::Continue;
}

void MainMenuScreen::render(SDL_Renderer* renderer) {
    assert(renderer != nullptr && "MainMenuScreen::render called with null renderer");
    setRenderer(renderer);

    int screenW = 320, screenH = 200;
    getScreenSize(renderer, screenW, screenH);

    // Clear full window to black using the game palette
    const SDL_Rect fullViewport{0, 0, screenW, screenH};
    const SDL_Color black = getColor(PaletteIndex::Black);
    SDL_SetRenderDrawColor(renderer, black.r, black.g, black.b, black.a);
    SDL_RenderFillRect(renderer, &fullViewport);

    // Lazy-load and stretch OPENMENU.PIK to cover the entire window while preserving aspect ratio
    if (!_backgroundTexture && _assetManager && !_backgroundFilename.empty()) {
        _backgroundTexture = _assetManager->loadPicture(_backgroundFilename);
    }
    if (_backgroundTexture && _backgroundTexture->texture) {
        const float aspectY = (getScaleX() > 0.0f) ? (getScaleY() / getScaleX()) : 1.0f;
        const int imgW = (_backgroundTexture->width > 0) ? _backgroundTexture->width : 320;
        const int imgH = (_backgroundTexture->height > 0) ? _backgroundTexture->height : 200;
        const SDL_Rect bgRect = computeCoverBackgroundRect(screenW, screenH, imgW, imgH, aspectY);
        SDL_RenderCopy(renderer, _backgroundTexture->texture, nullptr, &bgRect);
    }

    // Render active options dialog or UI-scaled main menu dialog (hidden while paused behind a sub-screen)
    if (!_isPaused && _dialogRenderer) {
        if (_activeOptionsDialog) {
            _dialogRenderer->renderDialog(*_activeOptionsDialog);
        } else if (_mainDialog) {
            syncMainDialogPosition(screenW, screenH);
            _dialogRenderer->renderDialog(*_mainDialog);
        }
    }
}

} // namespace Viceroy
