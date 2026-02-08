#pragma once

#include "Screen.h"
#include "Dialog.h"
#include "Version.h"
#include <SDL2/SDL.h>
#include <memory>

namespace Viceroy {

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
    ~MainMenuScreen() override = default;
    
    void onEnter() override;
    void onExit() override;
    void onResume() override;
    
    ScreenResult handleEvent(const SDL_Event& event) override;
    ScreenResult update(float deltaTime) override;
    void render(SDL_Renderer* renderer) override;

private:
    // Create the main menu dialog with version placeholders
    void createMainDialog();
    
    // Create the DOS/quit confirmation dialog
    void showQuitDialog();
    
    // Handle main menu option selection
    ScreenResult handleMainMenuSelection(int option);
    
    // Handle quit dialog result
    ScreenResult handleQuitDialogResult(int option);

    // Dialogs
    std::unique_ptr<Dialog> _mainDialog;
    std::unique_ptr<Dialog> _modalDialog;
    
    // State
    bool _showingModal = false;
    bool _pendingQuit = false;
    
    // Background filename
    static constexpr const char* BACKGROUND_PICTURE = "OPENMENU.PIK";
};

} // namespace Viceroy
