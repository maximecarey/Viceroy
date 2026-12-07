#include <iostream>
#include <string>
#include <SDL2/SDL.h>
#include "Screen.h"
#include "screens/MainMenuScreen.h"
#include "screens/OpeningCinematicScreen.h"
#include "Dialog.h"
#include "DialogRenderer.h"
#include "FontManager.h"
#include "LabelManager.h"
#include "TextCache.h"
#include "AssetManager.h"
#include "SoundManager.h"
#include "colonize/GameData.h"
#include "Version.h"

// Screen dimensions (2x original 320x200)
constexpr int SCREEN_WIDTH = 640;
constexpr int SCREEN_HEIGHT = 400;

// Assets path (relative to working directory)
const std::string ASSETS_PATH = "assets/";

int main(int argc, char** argv) {
    // Parse arguments for assets path and window resolution
    std::string assetsPath = ASSETS_PATH;
    int windowWidth = SCREEN_WIDTH;
    int windowHeight = SCREEN_HEIGHT;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--native" || arg == "--1x" || arg == "--320x200") {
            windowWidth = 320;
            windowHeight = 200;
        } else if (arg == "--2x") {
            windowWidth = 640;
            windowHeight = 400;
        } else if (arg == "--3x") {
            windowWidth = 960;
            windowHeight = 600;
        } else if (arg.rfind("--assets=", 0) == 0) {
            assetsPath = arg.substr(9);
            if (!assetsPath.empty() && assetsPath.back() != '/') assetsPath += '/';
        } else if (arg[0] != '-') {
            assetsPath = arg;
            if (!assetsPath.empty() && assetsPath.back() != '/') assetsPath += '/';
        }
    }

    std::cout << "Viceroy " << Viceroy::VERSION_FULL << " (" << Viceroy::BUILD_DATE << ")" << std::endl;
    std::cout << "Starting with resolution " << windowWidth << "x" << windowHeight << std::endl;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_AUDIO) < 0) {
        std::cerr << "Error during SDL2 Initialization: " << SDL_GetError() << std::endl;
        return 1;
    }

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");

    SDL_Window* window = SDL_CreateWindow(
        "Colonization - Viceroy", 
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 
        windowWidth, windowHeight, 
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE
    );
    if (window == nullptr) {
        std::cerr << "Error during window creation: " << SDL_GetError() << std::endl;
        SDL_Quit();
        return 1;
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (renderer == nullptr) {
        // Fallback without VSYNC if driver fails
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    }
    if (renderer == nullptr) {
        std::cerr << "Error during renderer creation: " << SDL_GetError() << std::endl;
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    auto failStartup = [&](const std::string& message) {
        std::cerr << "Error: " << message << std::endl;
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    };

    // Create font manager (shared across components)
    auto fontManager = std::make_shared<Viceroy::FontManager>();
    fontManager->setAssetsPath(assetsPath);
    if (!fontManager->loadStandardFonts()) {
        return failStartup("Could not load standard fonts from " + assetsPath);
    }
    if (!fontManager->loadDefaultPalette()) {
        return failStartup("Could not load default palette from " + assetsPath);
    }

    // Load structured game data once and share it with all screens.
    // Dialogs and labels are now sourced from this parsed data.
    auto gameData = std::make_shared<Colonize::GameData>();
    if (!gameData->load(assetsPath)) {
        return failStartup("Could not load required game data from " + assetsPath);
    }

    Viceroy::DialogManager dialogManager;
    dialogManager.loadFromTextFile(gameData->getGameText());
    if (dialogManager.getDialogNames().empty()) {
        return failStartup("Could not initialize dialogs from parsed GAME.TXT data");
    }
    std::cout << "Loaded " << dialogManager.getDialogNames().size() << " dialogs from GAME.TXT" << std::endl;

    Viceroy::LabelManager labelManager;
    labelManager.loadFromTextFile(gameData->getLabels());
    if (labelManager.getSectionNames().empty()) {
        return failStartup("Could not initialize labels from parsed LABELS.TXT data");
    }
    std::cout << "Loaded " << labelManager.getSectionNames().size() << " label sections from LABELS.TXT" << std::endl;

    {
    // Create dialog renderer
    Viceroy::DialogRenderer dialogRenderer(renderer, windowWidth, windowHeight);
    dialogRenderer.setPalette(fontManager->getPalette());
    dialogRenderer.setFontManager(fontManager);

    // Create asset manager (textures are converted to true RGB at load time)
    Viceroy::AssetManager assetManager;
    assetManager.initialize(renderer, assetsPath);
    assetManager.setDefaultPalette(fontManager->getPalette());
    
    // Connect dialog renderer to asset manager for wood tile backgrounds
    dialogRenderer.setAssetManager(&assetManager);

    // Create shared text cache for rendered text textures
    auto textCache = std::make_shared<Viceroy::TextCache>();

    // Create and initialize sound manager (COLDIG.BIN sound effects and music)
    Viceroy::SoundManager soundManager;
    if (!soundManager.initialize(assetsPath)) {
        std::cerr << "Warning: Could not initialize sound manager from " << assetsPath << std::endl;
    }

    // Create screen manager and configure shared resources
    Viceroy::ScreenManager screenManager;
    screenManager.setRenderer(renderer);
    screenManager.setDialogManager(&dialogManager);
    screenManager.setDialogRenderer(&dialogRenderer);
    screenManager.setLabelManager(&labelManager);
    screenManager.setAssetManager(&assetManager);
    screenManager.setSoundManager(&soundManager);
    screenManager.setGameData(gameData);
    screenManager.setFontManager(fontManager);
    screenManager.setPalette(fontManager->getPalette());
    screenManager.setTextCache(textCache);
    screenManager.setAssetsPath(assetsPath);

    // Push MainMenuScreen as the root screen underneath, and OpeningCinematicScreen on top
    screenManager.pushScreen(std::make_unique<Viceroy::MainMenuScreen>());
    screenManager.pushScreen(std::make_unique<Viceroy::OpeningCinematicScreen>());
    screenManager.applyPendingTransitions();

    // Main loop
    bool running = true;
    Uint32 lastTime = SDL_GetTicks();
    
    constexpr Uint32 TARGET_FRAME_MS = 16; // ~60 FPS cap fallback
    while (running && screenManager.hasScreens()) {
        Uint32 frameStart = SDL_GetTicks();
        float deltaTime = (frameStart - lastTime) / 1000.0f;
        lastTime = frameStart;
        
        // Process events
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                running = false;
                break;
            }
            
            if (event.type == SDL_WINDOWEVENT && 
                event.window.event == SDL_WINDOWEVENT_RESIZED) {
                dialogRenderer.setScreenSize(event.window.data1, event.window.data2);
                textCache->clear();
            }
            
            Viceroy::ScreenResult result = screenManager.handleEvent(event);
            if (result == Viceroy::ScreenResult::Exit) {
                running = false;
            }
        }

        // Update
        if (running) {
            Viceroy::ScreenResult result = screenManager.update(deltaTime);
            if (result == Viceroy::ScreenResult::Exit) {
                running = false;
            }
        }

        // Render
        if (running) {
            screenManager.render(renderer);
            SDL_RenderPresent(renderer);
        }
        
        Uint32 frameElapsed = SDL_GetTicks() - frameStart;
        if (frameElapsed < TARGET_FRAME_MS) {
            SDL_Delay(TARGET_FRAME_MS - frameElapsed);
        }
    }
    }

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    
    return 0;
}