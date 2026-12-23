#include "screens/KingAudienceScreen.h"
#include "AssetManager.h"
#include "rendering/DialogRenderer.h"
#include "widgets/Dialog.h"
#include <cassert>

namespace Viceroy {

KingAudienceScreen::KingAudienceScreen(
    KingAudienceType type,
    std::string dialogName,
    std::unordered_map<std::string, std::string> placeholders,
    std::vector<std::string> extraOptions,
    std::function<void(int optionIndex)> onDecision)
    : _type(type)
    , _dialogName(std::move(dialogName))
    , _placeholders(std::move(placeholders))
    , _extraOptions(std::move(extraOptions))
    , _onDecision(std::move(onDecision)) {}

void KingAudienceScreen::initKingAnimation() {
    if (!_assetManager) return;

    _compositor.setBackgroundPicture("KINGLSS1.PIK");
    _compositor.clearTracks();

    std::string kingSheet = "KING.SS";
    if (_type == KingAudienceType::TeaPartyBoycott || _type == KingAudienceType::WarDeclaration) {
        kingSheet = "KINGLOSE.SS";
    } else if (_type == KingAudienceType::RoyalPraise) {
        kingSheet = "KINGWIN.SS";
    }

    auto sheet = _assetManager->loadSpriteSheet(kingSheet);
    if (sheet && sheet->getSpriteCount() > 0) {
        SpriteTrack kingTrack;
        kingTrack.assetPath = kingSheet;
        kingTrack.seriesId = 0;
        kingTrack.posX = 110;
        kingTrack.posY = 20;
        kingTrack.startFrame = 0;
        kingTrack.endFrame = sheet->getSpriteCount() - 1;
        kingTrack.repeatCount = -1;
        kingTrack.frameDuration = 1.0f / 8.0f;
        kingTrack.reset();
        _compositor.addTrack(kingTrack);
    }
}

void KingAudienceScreen::initDialog() {
    _dialog.reset();
    if (!getDialogManager()) return;

    if (!_dialogName.empty()) {
        _dialog = getDialogManager()->createDialog(_dialogName);
    }
    if (!_dialog) return;

    for (const auto& [k, v] : _placeholders) {
        _dialog->setPlaceholder(k, v);
    }

    if (!_extraOptions.empty()) {
        std::vector<DialogOption> opts;
        for (const auto& optText : _extraOptions) {
            DialogOption opt;
            opt.text = optText;
            opts.push_back(std::move(opt));
        }
        _dialog->setOptions(std::move(opts));
    } else if (_dialog->getOptions().empty()) {
        std::string okLabel = "OK";
        if (getLabelManager()) {
            const std::string lbl = getLabelManager()->getLabel("MISC", 46);
            if (!lbl.empty()) okLabel = lbl;
        }
        DialogOption okOpt;
        okOpt.text = "~" + okLabel;
        _dialog->setOptions({okOpt});
    }

    if (!_dialog->getY().has_value()) {
        _dialog->setY(105);
    }
}

void KingAudienceScreen::finishDecision(int optionIndex) {
    if (_isDismissed) return;
    _isDismissed = true;
    if (_type == KingAudienceType::TaxDemand && optionIndex != 0) {
        playSound(Colonize::SoundId::GoodsBoycottTeaParty);
    }
    if (getScreenManager()) {
        getScreenManager()->popScreen();
    }
    if (_onDecision) {
        _onDecision(optionIndex);
    }
}

void KingAudienceScreen::onEnter() {
    _isDismissed = false;
    initKingAnimation();
    initDialog();

    playEventMusic(MusicTrack::KingAudience);
    if (_type == KingAudienceType::TeaPartyBoycott) {
        playSound(Colonize::SoundId::GoodsBoycottTeaParty);
    }
}

void KingAudienceScreen::onExit() {
    stopMusic();
}

ScreenResult KingAudienceScreen::handleEvent(const SDL_Event& event) {
    if (_isDismissed) {
        return ScreenResult::Continue;
    }

    if (event.type == SDL_KEYDOWN) {
        const SDL_Keycode sym = event.key.keysym.sym;
        if (_dialog) {
            if (sym == SDLK_UP || sym == SDLK_KP_8 || sym == SDLK_w) {
                _dialog->selectPrevious();
                return ScreenResult::Continue;
            }
            if (sym == SDLK_DOWN || sym == SDLK_KP_2 || sym == SDLK_s) {
                _dialog->selectNext();
                return ScreenResult::Continue;
            }
            if (sym == SDLK_HOME || sym == SDLK_KP_7) {
                _dialog->selectFirst();
                return ScreenResult::Continue;
            }
            if (sym == SDLK_END || sym == SDLK_KP_1) {
                _dialog->selectLast();
                return ScreenResult::Continue;
            }
            if (sym == SDLK_PAGEUP || sym == SDLK_KP_9) {
                _dialog->pageSelect(-1);
                return ScreenResult::Continue;
            }
            if (sym == SDLK_PAGEDOWN || sym == SDLK_KP_3) {
                _dialog->pageSelect(1);
                return ScreenResult::Continue;
            }
            if (sym == SDLK_RETURN || sym == SDLK_KP_ENTER || sym == SDLK_SPACE) {
                finishDecision(_dialog->getSelectedIndex());
                return ScreenResult::Continue;
            }
            if (sym == SDLK_ESCAPE) {
                const int optCount = static_cast<int>(_dialog->getOptions().size());
                finishDecision(optCount > 1 ? optCount - 1 : 0);
                return ScreenResult::Continue;
            }
            if (sym >= SDLK_a && sym <= SDLK_z) {
                const char c = static_cast<char>(sym);
                if (_dialog->handleHotkey(c)) {
                    finishDecision(_dialog->getSelectedIndex());
                    return ScreenResult::Continue;
                }
            }
        } else if (sym == SDLK_RETURN || sym == SDLK_KP_ENTER ||
                   sym == SDLK_SPACE || sym == SDLK_ESCAPE) {
            finishDecision(0);
            return ScreenResult::Continue;
        }
    } else if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        if (_dialog) {
            if (_dialogRenderer) {
                auto opt = _dialogRenderer->getOptionIndexAtPoint(*_dialog, event.button.x, event.button.y);
                if (opt.has_value()) {
                    finishDecision(*opt);
                    return ScreenResult::Continue;
                }
            } else {
                finishDecision(_dialog->getSelectedIndex());
                return ScreenResult::Continue;
            }
        } else {
            finishDecision(0);
            return ScreenResult::Continue;
        }
    }

    return ScreenResult::Continue;
}

ScreenResult KingAudienceScreen::update(float deltaTime) {
    if (_isDismissed) {
        return ScreenResult::Continue;
    }
    _compositor.update(deltaTime);
    return ScreenResult::Continue;
}

void KingAudienceScreen::render(SDL_Renderer* renderer) {
    assert(renderer != nullptr && "KingAudienceScreen::render called with null renderer");
    setRenderer(renderer);
    if (!_assetManager) return;

    int screenW = 0, screenH = 0;
    getScreenSize(renderer, screenW, screenH);

    _compositor.render(renderer, *_assetManager, screenW, screenH);

    if (_dialog && _dialogRenderer) {
        _dialogRenderer->renderDialog(*_dialog);
    }
}

} // namespace Viceroy

