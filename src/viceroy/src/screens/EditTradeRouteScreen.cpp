#include "screens/EditTradeRouteScreen.h"
#include "PaletteConstants.h"
#include "game/TradeRouteSystem.h"
#include "managers/AssetManager.h"
#include "rendering/LabelManager.h"

#include <algorithm>
#include <cstring>

namespace Viceroy {

namespace {

constexpr int kMaxStops = 4;
constexpr int kMaxCargosPerStop = 6;
constexpr int kCargoSpriteBase = 22;
constexpr int kCargoSlotSpacing = 16;
constexpr size_t kPageSize = 10;

bool pointInRect(int vx, int vy, const SDL_Rect& r) {
    return vx >= r.x && vx < (r.x + r.w) && vy >= r.y && vy < (r.y + r.h);
}

} // namespace

EditTradeRouteScreen::EditTradeRouteScreen(
    GameState& state,
    const Colonize::GameData* gameData,
    int routeIndex
)
    : _state(state)
    , _gameData(gameData)
    , _routeIndex(routeIndex) {
}

void EditTradeRouteScreen::onEnter() {
    Screen::onEnter();
    if (_assetManager) {
        _assetManager->loadSpriteSheet("ICONS.SS");
    }
}

std::string EditTradeRouteScreen::getSectionLabel(
    const std::string& section,
    size_t index,
    const std::string& fallback
) const {
    if (getLabelManager()) {
        std::string s = getLabelManager()->getLabel(section, index);
        if (!s.empty()) {
            return s;
        }
    }
    if (_gameData) {
        const auto lines = _gameData->getLabelSectionLines(section);
        if (index < lines.size() && !lines[index].empty()) {
            return lines[index];
        }
    }
    return fallback;
}

std::string EditTradeRouteScreen::getCargoName(uint8_t cargoIdx) const {
    if (_gameData && cargoIdx < _gameData->getCargos().size()) {
        return _gameData->getCargos()[cargoIdx].name;
    }
    return {};
}

uint8_t EditTradeRouteScreen::getRouteNation() const {
    const int human = _state.getHumanPlayerIndex();
    return (human >= 0) ? static_cast<uint8_t>(human) : 0;
}

void EditTradeRouteScreen::openRenameDialog() {
    const auto* route = _state.getTradeRoute(_routeIndex);
    if (!route || !getDialogManager()) return;

    std::unique_ptr<Dialog> dlg = getDialogManager()->createDialog("TRADENAME");
    if (!dlg) return;

    dlg->setInputText(route->name);
    dlg->setOptionActivatedCallback([this](Dialog& d, int /*optionIndex*/) {
        auto* r = _state.getTradeRoute(_routeIndex);
        if (!r) return;
        std::string updated = d.getInputText();
        while (!updated.empty() && updated.back() == ' ') {
            updated.pop_back();
        }
        if (!updated.empty()) {
            std::strncpy(r->name, updated.c_str(), 31);
            r->name[31] = '\0';
        }
    });
    _ignoreDialogMouseUp = true;
    _activeDialog = std::move(dlg);
}

void EditTradeRouteScreen::openDestinationDialog(int stopIdx, bool isAddNew, size_t pageStart) {
    const auto* route = _state.getTradeRoute(_routeIndex);
    if (!route || !getDialogManager()) return;

    const int originDest = (stopIdx > 0 && route->entries > 0)
        ? static_cast<int>(route->entry[0].destination)
        : -1;
    std::vector<uint16_t> candidates = TradeRouteSystem::getValidDestinations(
        _state,
        getRouteNation(),
        route->type,
        originDest
    );

    DialogSpec spec;
    spec.name = "TRADESTART";
    spec.width = 190;
    spec.smallFont = true;
    spec.compactOptionSpacing = true;
    if (const auto* entry = getDialogManager()->getEntry("TRADESTART")) {
        for (const auto& line : entry->lines) {
            spec.lines.push_back(line.getFormattedText());
        }
        if (entry->ui.width.has_value()) {
            spec.width = entry->ui.width;
        }
    }

    struct OptionAction {
        enum class Kind { SelectDest, DeleteStop, NextPage } kind;
        uint16_t dest = 0;
        size_t nextPage = 0;
    };
    std::vector<OptionAction> actions;

    const size_t total = candidates.size();
    const size_t safeStart = (pageStart < total) ? pageStart : 0;
    const size_t endIdx = std::min(total, safeStart + kPageSize);
    const Colonize::GameData emptyGd;
    const Colonize::GameData& refGd = _gameData ? *_gameData : emptyGd;

    for (size_t i = safeStart; i < endIdx; ++i) {
        DialogSpec::Option opt;
        opt.text = TradeRouteSystem::formatDestinationName(_state, refGd, getRouteNation(), candidates[i]);
        opt.enabled = true;
        spec.options.push_back(std::move(opt));
        actions.push_back({OptionAction::Kind::SelectDest, candidates[i], 0});
    }

    if (total > kPageSize) {
        DialogSpec::Option moreOpt;
        moreOpt.text = getSectionLabel("MISC", 105, "+ More +");
        moreOpt.enabled = true;
        spec.options.push_back(std::move(moreOpt));
        const size_t nextStart = (endIdx < total) ? endIdx : 0;
        actions.push_back({OptionAction::Kind::NextPage, 0, nextStart});
    }

    if (!isAddNew && route->entries > 1) {
        DialogSpec::Option delOpt;
        delOpt.text = getSectionLabel("ROUTE", 8, "(Delete Destination)");
        delOpt.enabled = true;
        spec.options.push_back(std::move(delOpt));
        actions.push_back({OptionAction::Kind::DeleteStop, 0, 0});
    }

    auto dlg = getDialogManager()->createDialog(spec);
    if (!dlg) return;

    dlg->setPlaceholder("%NUMBER0", std::to_string(stopIdx + 1));
    dlg->setOptionActivatedCallback([this, stopIdx, isAddNew, actions](Dialog&, int optIdx) {
        if (optIdx < 0 || optIdx >= static_cast<int>(actions.size())) return;
        const auto& act = actions[static_cast<size_t>(optIdx)];
        if (act.kind == OptionAction::Kind::NextPage) {
            openDestinationDialog(stopIdx, isAddNew, act.nextPage);
        } else if (act.kind == OptionAction::Kind::DeleteStop) {
            const Colonize::GameData emptyData;
            const Colonize::GameData& gdRef = _gameData ? *_gameData : emptyData;
            TradeRouteSystem::deleteStop(_state, gdRef, _routeIndex, stopIdx);
        } else {
            if (isAddNew) {
                TradeRouteSystem::addStop(_state, _routeIndex, act.dest);
            } else {
                TradeRouteSystem::setStopDestination(_state, _routeIndex, stopIdx, act.dest);
            }
        }
    });

    if (_activeDialog) {
        _pendingDialog = std::move(dlg);
    } else {
        _ignoreDialogMouseUp = true;
        _activeDialog = std::move(dlg);
    }
}

void EditTradeRouteScreen::openCargoPickerDialog(int stopIdx, bool isLoad) {
    const auto* route = _state.getTradeRoute(_routeIndex);
    if (!route || stopIdx < 0 || stopIdx >= static_cast<int>(route->entries) || !getDialogManager()) {
        return;
    }

    const std::string entryTag = isLoad ? "CARGOLOAD" : "CARGOUNLOAD";
    DialogSpec spec;
    spec.name = entryTag;
    spec.width = 120;
    spec.smallFont = true;
    spec.compactOptionSpacing = true;
    if (const auto* entry = getDialogManager()->getEntry(entryTag)) {
        for (const auto& line : entry->lines) {
            spec.lines.push_back(line.getFormattedText());
        }
        if (entry->ui.width.has_value()) {
            spec.width = entry->ui.width;
        }
    }

    const uint16_t dest = route->entry[stopIdx].destination;
    const bool isEurope = (dest == Colonize::TRADE_ROUTE_DEST_EUROPE);
    std::vector<uint8_t> optionCargos;

    const int cargoCount = _gameData ? static_cast<int>(_gameData->getCargos().size()) : Colonize::NUM_CARGO_TYPES;
    for (int c = 0; c < std::min(16, cargoCount); ++c) {
        if (isEurope && isLoad && c == 0) {
            // Europe cannot buy/load Food
            continue;
        }
        DialogSpec::Option opt;
        opt.text = getCargoName(static_cast<uint8_t>(c));
        opt.enabled = true;
        spec.options.push_back(std::move(opt));
        optionCargos.push_back(static_cast<uint8_t>(c));
    }

    auto dlg = getDialogManager()->createDialog(spec);
    if (!dlg) return;

    const Colonize::GameData emptyGd;
    const Colonize::GameData& refGd = _gameData ? *_gameData : emptyGd;
    dlg->setPlaceholder("%STRING0", TradeRouteSystem::formatDestinationName(_state, refGd, getRouteNation(), dest));
    dlg->setOptionActivatedCallback([this, stopIdx, isLoad, optionCargos](Dialog&, int optIdx) {
        if (optIdx < 0 || optIdx >= static_cast<int>(optionCargos.size())) return;
        TradeRouteSystem::addStopCargo(_state, _routeIndex, stopIdx, isLoad, optionCargos[static_cast<size_t>(optIdx)]);
    });

    _ignoreDialogMouseUp = true;
    _activeDialog = std::move(dlg);
}

ScreenResult EditTradeRouteScreen::handleEvent(const SDL_Event& event) {
    if (_activeDialog) {
        if (event.type == SDL_MOUSEBUTTONUP && _ignoreDialogMouseUp) {
            _ignoreDialogMouseUp = false;
            return ScreenResult::Continue;
        }
        _ignoreDialogMouseUp = false;

        Dialog* currentDlg = _activeDialog.get();
        auto onDismiss = [this]() {
            _activeDialog.reset();
            _pendingDialog.reset();
        };
        auto onActivated = [this, currentDlg](int /*optionIndex*/) {
            if (_pendingDialog) {
                _activeDialog = std::move(_pendingDialog);
            } else if (_activeDialog && _activeDialog.get() == currentDlg && !_activeDialog->shouldKeepOpen()) {
                _activeDialog.reset();
            }
        };
        handleModalDialog(event, *_activeDialog, onDismiss, onActivated);
        return ScreenResult::Continue;
    }

    const auto* route = _state.getTradeRoute(_routeIndex);
    if (!route) {
        return ScreenResult::PopScreen;
    }

    if (event.type == SDL_KEYDOWN) {
        switch (event.key.keysym.sym) {
            case SDLK_ESCAPE:
            case SDLK_RETURN:
            case SDLK_KP_ENTER:
                return ScreenResult::PopScreen;
            case SDLK_r:
                openRenameDialog();
                return ScreenResult::Continue;
            default:
                break;
        }
    }

    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        const float sx = getScaleX();
        const float sy = getScaleY();
        const int vx = (sx > 0.0f) ? static_cast<int>(event.button.x / sx) : event.button.x;
        const int vy = (sy > 0.0f) ? static_cast<int>(event.button.y / sy) : event.button.y;

        if (pointInRect(vx, vy, getOkButtonRect())) {
            return ScreenResult::PopScreen;
        }
        if (pointInRect(vx, vy, getRouteNameRect())) {
            openRenameDialog();
            return ScreenResult::Continue;
        }

        for (int stop = 0; stop < kMaxStops; ++stop) {
            const SDL_Rect destRect = getStopDestRect(stop);
            if (stop < static_cast<int>(route->entries)) {
                const auto& entry = route->entry[stop];
                if (pointInRect(vx, vy, destRect)) {
                    openDestinationDialog(stop, false, 0);
                    return ScreenResult::Continue;
                }

                const SDL_Rect unloadRect = getStopUnloadRect(stop);
                if (pointInRect(vx, vy, unloadRect)) {
                    const int slot = (vx - (unloadRect.x + 2)) / kCargoSlotSpacing;
                    if (vx >= unloadRect.x + 2 && slot >= 0 && slot < static_cast<int>(entry.unloadingSize)) {
                        TradeRouteSystem::removeStopCargo(_state, _routeIndex, stop, false, slot);
                    } else if (entry.unloadingSize < kMaxCargosPerStop) {
                        openCargoPickerDialog(stop, false);
                    }
                    return ScreenResult::Continue;
                }

                const SDL_Rect loadRect = getStopLoadRect(stop);
                if (pointInRect(vx, vy, loadRect)) {
                    const int slot = (vx - (loadRect.x + 2)) / kCargoSlotSpacing;
                    if (vx >= loadRect.x + 2 && slot >= 0 && slot < static_cast<int>(entry.loadingSize)) {
                        TradeRouteSystem::removeStopCargo(_state, _routeIndex, stop, true, slot);
                    } else if (entry.loadingSize < kMaxCargosPerStop) {
                        openCargoPickerDialog(stop, true);
                    }
                    return ScreenResult::Continue;
                }
            } else if (stop == static_cast<int>(route->entries)) {
                if (pointInRect(vx, vy, destRect)) {
                    openDestinationDialog(stop, true, 0);
                    return ScreenResult::Continue;
                }
            }
        }
    }

    return ScreenResult::Continue;
}

void EditTradeRouteScreen::render(SDL_Renderer* renderer) {
    Screen::render(renderer);

    const SDL_Color bgCol = getColor(PaletteIndex::TradeRouteBg);
    const SDL_Color blackCol = getColor(PaletteIndex::Black);
    const SDL_Color borderCol = getColor(PaletteIndex::BrownBorder);
    const SDL_Color bevelCol = getColor(PaletteIndex::BrownBevelLight);
    const SDL_Color highlightCol = getColor(PaletteIndex::BrownHighlight);
    const SDL_Color cellFillCol = getColor(PaletteIndex::BrownSelection);
    const SDL_Color beigeCol = getColor(PaletteIndex::LightBeige);
    const SDL_Color yellowCol = getColor(PaletteIndex::BrightYellow);
    const SDL_Color whiteCol = getColor(PaletteIndex::White);
    const SDL_Color mutedCol = getColor(PaletteIndex::LightGray);

    drawFilledRect({0, 0, 320, 200}, bgCol);

    const auto* route = _state.getTradeRoute(_routeIndex);
    if (!route) {
        renderModalDialog(renderer, _activeDialog.get());
        return;
    }

    // Header title & Route metadata
    drawTextVirtual(getSectionLabel("ROUTE", 0, "EDIT TRADE ROUTE"), 160, 4, beigeCol, FontType::Normal, TextAlign::Center);

    const std::string nameLabel = getSectionLabel("ROUTE", 1, "Route Name:");
    drawTextVirtual(nameLabel + " ", 8, 17, beigeCol, FontType::Tiny, TextAlign::Left);
    const int namePrefixW = measureText(nameLabel + " ", FontType::Tiny);
    drawTextVirtual(route->name, 8 + namePrefixW, 17, yellowCol, FontType::Tiny, TextAlign::Left);

    const std::string typeLabel = getSectionLabel("ROUTE", 2, "Route Type:");
    const std::string typeVal = (route->type != 0)
        ? getSectionLabel("ROUTE", 3, "Sea")
        : getSectionLabel("ROUTE", 4, "Land");
    drawTextVirtual(typeLabel + " " + typeVal, 208, 17, whiteCol, FontType::Tiny, TextAlign::Left);

    // Column Headers
    drawTextVirtual(getSectionLabel("ROUTE", 5, "Destination"), 10, 32, whiteCol, FontType::Tiny, TextAlign::Left);
    drawTextVirtual(getSectionLabel("ROUTE", 6, "Unload Cargo"), 114, 32, whiteCol, FontType::Tiny, TextAlign::Left);
    drawTextVirtual(getSectionLabel("ROUTE", 7, "Load Cargo"), 216, 32, whiteCol, FontType::Tiny, TextAlign::Left);
    drawLineVirtual(6, 41, 314, 41, blackCol);
    drawLineVirtual(6, 42, 314, 42, highlightCol);

    const Colonize::GameData emptyGd;
    const Colonize::GameData& refGd = _gameData ? *_gameData : emptyGd;

    for (int stop = 0; stop < kMaxStops; ++stop) {
        const SDL_Rect destRect = getStopDestRect(stop);
        const SDL_Rect unloadRect = getStopUnloadRect(stop);
        const SDL_Rect loadRect = getStopLoadRect(stop);

        if (stop < static_cast<int>(route->entries)) {
            const auto& entry = route->entry[stop];

            drawFilledRect(destRect, cellFillCol);
            drawStrokedRect(destRect, borderCol, 1);
            const std::string destName = TradeRouteSystem::formatDestinationName(
                _state, refGd, getRouteNation(), entry.destination);
            drawTextVirtual(destName, destRect.x + 3, destRect.y + 11, yellowCol, FontType::Tiny, TextAlign::Left);

            drawFilledRect(unloadRect, cellFillCol);
            drawStrokedRect(unloadRect, borderCol, 1);
            for (int s = 0; s < std::min<int>(kMaxCargosPerStop, entry.unloadingSize); ++s) {
                const uint8_t cargoIdx = entry.getUnloadCargo(s);
                drawSprite("ICONS.SS", kCargoSpriteBase + cargoIdx, unloadRect.x + 2 + s * kCargoSlotSpacing, unloadRect.y + 6);
            }

            drawFilledRect(loadRect, cellFillCol);
            drawStrokedRect(loadRect, borderCol, 1);
            for (int s = 0; s < std::min<int>(kMaxCargosPerStop, entry.loadingSize); ++s) {
                const uint8_t cargoIdx = entry.getLoadCargo(s);
                drawSprite("ICONS.SS", kCargoSpriteBase + cargoIdx, loadRect.x + 2 + s * kCargoSlotSpacing, loadRect.y + 6);
            }
        } else if (stop == static_cast<int>(route->entries)) {
            drawFilledRect(destRect, cellFillCol);
            drawStrokedRect(destRect, bevelCol, 1);
            drawTextVirtual("+", destRect.x + destRect.w / 2, destRect.y + 11, mutedCol, FontType::Tiny, TextAlign::Center);
        }
    }

    // Bottom OK Button
    const SDL_Rect okRect = getOkButtonRect();
    drawFilledRect(okRect, cellFillCol);
    drawStrokedRect(okRect, bevelCol, 1);
    drawTextVirtual(getSectionLabel("MISC", 46, "OK"), okRect.x + okRect.w / 2, okRect.y + 4, yellowCol, FontType::Tiny, TextAlign::Center);

    renderModalDialog(renderer, _activeDialog.get());
}

} // namespace Viceroy
