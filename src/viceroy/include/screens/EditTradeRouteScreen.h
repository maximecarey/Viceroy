#pragma once

#include "Screen.h"
#include "colonize/GameData.h"
#include "game/GameState.h"
#include "widgets/Dialog.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace Viceroy {

/**
 * Full-screen Trade Route Editor (320x200 virtual canvas).
 * Accessed after Create Trade Route finishes or via TRADE -> Edit Trade Route.
 */
class EditTradeRouteScreen : public Screen {
public:
    EditTradeRouteScreen(
        GameState& state,
        const Colonize::GameData* gameData,
        int routeIndex
    );
    ~EditTradeRouteScreen() override = default;

    void onEnter() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;
    bool supportsWindowedSubScreen() const override { return true; }
    bool wantsTextInput() const override { return _activeDialog && _activeDialog->hasFocusedTextInput(); }

    // Layout geometry accessors (320x200 virtual coordinates)
    static SDL_Rect getRouteNameRect() { return {8, 14, 194, 13}; }
    static SDL_Rect getOkButtonRect() { return {132, 180, 56, 15}; }
    static SDL_Rect getStopDestRect(int stop) { return {8, 45 + stop * 33, 100, 28}; }
    static SDL_Rect getStopUnloadRect(int stop) { return {112, 45 + stop * 33, 98, 28}; }
    static SDL_Rect getStopLoadRect(int stop) { return {214, 45 + stop * 33, 98, 28}; }

    const Dialog* getActiveDialog() const { return _activeDialog.get(); }
    Dialog* getActiveDialog() { return _activeDialog.get(); }

private:
    std::string getSectionLabel(const std::string& section, size_t index, const std::string& fallback = "") const;
    std::string getCargoName(uint8_t cargoIdx) const;
    uint8_t getRouteNation() const;

    void openRenameDialog();
    void openDestinationDialog(int stopIdx, bool isAddNew, size_t pageStart = 0);
    void openCargoPickerDialog(int stopIdx, bool isLoad);

    GameState& _state;
    const Colonize::GameData* _gameData;
    int _routeIndex = -1;
    std::unique_ptr<Dialog> _activeDialog;
    std::unique_ptr<Dialog> _pendingDialog;
    bool _ignoreDialogMouseUp = false;
};

} // namespace Viceroy
