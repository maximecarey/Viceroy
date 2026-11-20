cmake_minimum_required(VERSION 3.10.0)
project(viceroy VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Generate build date in original game format: day-MonthAbbrev-year (e.g., 8-Feb-2026)
string(TIMESTAMP BUILD_DATE "%d-%b-%Y")

# Try to get git commit hash
execute_process(
    COMMAND git rev-parse --short HEAD
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    OUTPUT_VARIABLE GIT_COMMIT
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)
if(NOT GIT_COMMIT)
    set(GIT_COMMIT "unknown")
endif()

# Generate Version.h from template
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/include/Version.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/include/Version.h
    @ONLY
)

# Find dependencies
find_package(SDL2 REQUIRED)

find_package(SDL2_mixer QUIET)
if(NOT SDL2_mixer_FOUND)
    find_package(PkgConfig QUIET)
    if(PKG_CONFIG_FOUND)
        pkg_check_modules(SDL2_MIXER QUIET IMPORTED_TARGET SDL2_mixer)
    endif()
endif()

add_library(viceroy_lib STATIC
    src/widgets/Dialog.cpp
    src/rendering/DialogRenderer.cpp
    src/managers/FontManager.cpp
    src/widgets/GameMenu.cpp
    src/widgets/MapViewportWidget.cpp
    src/widgets/MapCameraController.cpp
    src/widgets/RoadRenderer.cpp
    src/widgets/TerrainBlender.cpp
    src/widgets/MiniMapWidget.cpp
    src/widgets/SidePanelWidget.cpp
    src/widgets/colony/ColonyTopBarWidget.cpp
    src/widgets/colony/ColonyWarehouseWidget.cpp
    src/widgets/colony/ColonyLotWidget.cpp
    src/widgets/colony/ColonySurroundingsWidget.cpp
    src/widgets/colony/ColonyMiddleSectionWidget.cpp
    src/managers/AssetManager.cpp
    src/managers/SoundManager.cpp
    src/rendering/LabelManager.cpp
    src/rendering/RenderUtils.cpp
    src/rendering/EntityRenderer.cpp
    src/rendering/UnitRenderer.cpp
    src/rendering/ResourceRenderer.cpp
    src/rendering/SettlementRenderer.cpp
    src/rendering/WindowFrameRenderer.cpp
    src/rendering/TileRenderer.cpp
    src/rendering/TextCache.cpp
    src/Screen.cpp
    src/screens/MainMenuScreen.cpp
    src/screens/LoadGameScreen.cpp
    src/game/SaveGameLoader.cpp
    src/game/SaveSlotEnumerator.cpp
    src/game/GameState.cpp
    src/screens/NewGameScreen.cpp
    src/screens/GameScreen.cpp
    src/screens/GameScreenDialogs.cpp
    src/screens/EuropeScreen.cpp
    src/screens/CongressScreen.cpp
    src/screens/LaborAdviserScreen.cpp
    src/screens/TerrainInfoScreen.cpp
    src/screens/ReligiousAdviserScreen.cpp
    src/screens/EconomicAdviserScreen.cpp
    src/screens/ColonyAdviserScreen.cpp
    src/screens/NavalAdviserScreen.cpp
    src/screens/ForeignAffairsScreen.cpp
    src/screens/IndianAdviserScreen.cpp
    src/screens/ScoreScreen.cpp
    src/screens/ColonizopediaScreen.cpp
    src/screens/StaticBackgroundScreen.cpp
    src/screens/StubScreen.cpp
    src/rendering/AnimationCompositor.cpp
    src/screens/WoodcutScreen.cpp
    src/screens/OpeningCinematicScreen.cpp
    src/screens/ClosingCelebrationScreen.cpp
    src/screens/DeclarationSignatureScreen.cpp
    src/screens/KingAudienceScreen.cpp
    src/screens/ColonyScreen.cpp
    src/models/Colony.cpp
    src/game/MovementSystem.cpp
    src/game/FogOfWarSystem.cpp
    src/game/UnitActionSystem.cpp
    src/game/ExplorationSystem.cpp
    src/game/UnitSelectionDialog.cpp
    src/game/TurnSystem.cpp
    src/game/CongressSystem.cpp
    src/game/NativeSystem.cpp
    src/game/CombatSystem.cpp
)

target_include_directories(viceroy_lib PUBLIC
    ${SDL2_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/include/widgets
    ${CMAKE_CURRENT_SOURCE_DIR}/include/rendering
    ${CMAKE_CURRENT_SOURCE_DIR}/include/managers
    ${CMAKE_CURRENT_SOURCE_DIR}/include/game
    ${CMAKE_CURRENT_SOURCE_DIR}/include/models
    ${CMAKE_CURRENT_BINARY_DIR}/include  # For generated Version.h
)

target_link_libraries(viceroy_lib PUBLIC
    SDL2::SDL2
    sdlutil::sdlutil
    colonize
)

if(TARGET SDL2_mixer::SDL2_mixer)
    target_link_libraries(viceroy_lib PUBLIC SDL2_mixer::SDL2_mixer)
elseif(TARGET PkgConfig::SDL2_MIXER)
    target_link_libraries(viceroy_lib PUBLIC PkgConfig::SDL2_MIXER)
else()
    find_library(SDL2_MIXER_LIBRARY NAMES SDL2_mixer)
    find_path(SDL2_MIXER_INCLUDE_DIR NAMES SDL_mixer.h PATH_SUFFIXES SDL2)
    if(SDL2_MIXER_LIBRARY AND SDL2_MIXER_INCLUDE_DIR)
        target_include_directories(viceroy_lib PUBLIC ${SDL2_MIXER_INCLUDE_DIR})
        target_link_libraries(viceroy_lib PUBLIC ${SDL2_MIXER_LIBRARY})
    endif()
endif()

if(APPLE)
    target_link_libraries(viceroy_lib PUBLIC
        "-framework AudioToolbox"
        "-framework CoreFoundation"
    )
endif()

add_executable(viceroy 
    src/main.cpp
)

target_link_libraries(viceroy PRIVATE
    viceroy_lib
)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)