#pragma once

#include "Screen.h"
#include "Dialog.h"
#include "Version.h"
#include <SDL2/SDL.h>
#include <memory>
#include <optional>

namespace Viceroy {

struct OptionContext;

/**
 * Main menu options (matching BEGINMENU @options order).
 */
enum class MainMenuOption {
    NewWorldGame = 0,
    AmericaGame = 1,
    CustomizeWorld = 2,
    LoadGame = 3,
    HallOfFame = 4
};

/**
 * The main menu screen - first screen shown when game starts.
 * Displays the BEGINMENU dialog over the main menu background.
 */
class MainMenuScreen : public Screen {
public:
    MainMenuScreen() = default;
    explicit MainMenuScreen(bool deferInitialMusic)
        : _deferInitialMusic(deferInitialMusic) {}
    ~MainMenuScreen() override = default;
    
    void onEnter() override;
    void onExit() override;
    void onPause() override;
    void onResume() override;
    
    ScreenResult handleEvent(const SDL_Event& event) override;
    ScreenResult update(float deltaTime) override;
    void render(SDL_Renderer* renderer) override;

    bool isResponsiveFullWindow() const override { return true; }
    bool wantsTextInput() const override { return _activeOptionsDialog && _activeOptionsDialog->hasFocusedTextInput(); }

    static SDL_Rect computeCoverBackgroundRect(
        int screenW,
        int screenH,
        int imageW = 320,
        int imageH = 200,
        float aspectY = 1.0f);

    const Dialog* getActiveOptionsDialog() const { return _activeOptionsDialog.get(); }

private:
    void ensureMenuMusicPlaying();

    // Create the main menu dialog with version placeholders
    void createMainDialog();

    // Queue and consume menu actions triggered by dialog activation callbacks
    void queueMainMenuSelection(int option);
    ScreenResult consumePendingMainMenuAction();
    
    // Handle main menu option selection
    ScreenResult handleMainMenuSelection(int option);

    // Extension-driven Viceroy Options dialog flow
    void openOptionsDialog(const std::string& dialogName, const std::string& parentDialogName = "");
    void loadOptionsDialogState(Dialog& dialog);
    void saveOptionsDialogState(Dialog& dialog);
    OptionContext makeOptionsContext();
    void syncMainDialogPosition(int screenW, int screenH);

    // Dialogs
    std::unique_ptr<Dialog> _mainDialog;
    std::unique_ptr<Dialog> _activeOptionsDialog;
    std::vector<std::string> _optionsDialogStack;
    std::optional<int> _baseMainDialogY;
    int _pendingSelection = -1;
    bool _isPaused = false;
    bool _deferInitialMusic = false;
    bool _mainDialogMouseDownReceived = false;
};

} // namespace Viceroy
