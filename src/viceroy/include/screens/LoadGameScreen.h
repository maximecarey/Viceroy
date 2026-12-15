#pragma once

#include "Screen.h"
#include "Dialog.h"
#include "SaveGameLoader.h"
#include <SDL2/SDL.h>
#include <memory>
#include <string>
#include <vector>

namespace Viceroy {

class LoadGameScreen : public Screen {
public:
    LoadGameScreen() = default;
    ~LoadGameScreen() override = default;

    void onEnter() override;
    void onResume() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    ScreenResult update(float deltaTime) override;
    void render(SDL_Renderer* renderer) override;

    bool supportsWindowedSubScreen() const override { return true; }

private:
    void refreshSaveSlots();
    void createLoadDialog();
    void queueSelection(int option);
    ScreenResult consumePendingSelection();
    ScreenResult loadSelectedSlot(int option);
    void promptDeleteSelectedVsv();

    std::unique_ptr<Dialog> _dialog;
    std::unique_ptr<Dialog> _deleteConfirmDialog;
    SaveSlotInfo _pendingDeleteSlot;
    std::vector<SaveSlotInfo> _saveSlots;
    int _pendingSelection = -1;
};

} // namespace Viceroy