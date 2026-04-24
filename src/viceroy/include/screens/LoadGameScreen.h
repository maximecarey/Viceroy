#pragma once

#include "Screen.h"
#include "Dialog.h"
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

private:
    struct SaveSlotInfo {
        int slotNumber = 0;
        std::string displayName;
        std::string leaderName;
        std::string nationName;
        std::string difficultyName;
        std::string filePath;
        int year = 0;
        bool autumn = false;
    };

    void refreshSaveSlots();
    void createLoadDialog();
    void queueSelection(int option);
    ScreenResult consumePendingSelection();
    ScreenResult loadSelectedSlot(int option);

    std::unique_ptr<Dialog> _dialog;
    std::vector<SaveSlotInfo> _saveSlots;
    int _pendingSelection = -1;
};

} // namespace Viceroy