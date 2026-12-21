cmake_minimum_required(VERSION 3.20)

get_filename_component(VICEROY_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT DEFINED VICEROY_VERSION)
    include(${VICEROY_REPO_ROOT}/cmake/GitVersion.cmake)
    viceroy_resolve_git_version("${VICEROY_REPO_ROOT}")
endif()
project(viceroy VERSION ${VICEROY_VERSION} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Generate Version.h from template at configure time for IDE availability
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/include/Version.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/include/Version.h
    @ONLY
)

# Also refresh Version.h at build time so new Git tags/commits update it automatically
add_custom_target(viceroy_version ALL
    COMMAND ${CMAKE_COMMAND}
        -DSOURCE_DIR=${VICEROY_REPO_ROOT}
        -DINPUT_FILE=${CMAKE_CURRENT_SOURCE_DIR}/include/Version.h.in
        -DOUTPUT_FILE=${CMAKE_CURRENT_BINARY_DIR}/include/Version.h
        -P ${VICEROY_REPO_ROOT}/cmake/UpdateVersion.cmake
    COMMENT "Checking Git version for Version.h"
    VERBATIM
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
    src/managers/MusicScheduler.cpp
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
    src/NativeFileDialog.cpp
    src/screens/MainMenuScreen.cpp
    src/screens/HallOfFameScreen.cpp
    src/screens/LoadGameScreen.cpp
    src/game/HallOfFame.cpp
    src/game/SaveGameLoader.cpp
    src/game/SaveSlotEnumerator.cpp
    src/game/GameState.cpp
    src/game/GameAction.cpp
    src/game/ClientConfig.cpp
    src/game/AssetSetup.cpp
    src/game/OptionRegistry.cpp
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
    src/screens/RankScreen.cpp
    src/screens/ColonizopediaScreen.cpp
    src/rendering/AnimationCompositor.cpp
    src/screens/WoodcutScreen.cpp
    src/screens/OpeningCinematicScreen.cpp
    src/screens/ClosingCelebrationScreen.cpp
    src/screens/DeclarationSignatureScreen.cpp
    src/screens/KingAudienceScreen.cpp
    src/screens/ColonyScreen.cpp
    src/screens/EditTradeRouteScreen.cpp
    src/models/Colony.cpp
    src/game/MovementSystem.cpp
    src/game/FogOfWarSystem.cpp
    src/game/mapgen/MapPostProcessor.cpp
    src/game/mapgen/ClassicDosMapGenerator.cpp
    src/game/mapgen/MapGeneratorRegistry.cpp
    src/game/mapgen/TribePlacementSystem.cpp
    src/game/NewGameSetupSystem.cpp
    src/game/UnitActionSystem.cpp
    src/game/ExplorationSystem.cpp
    src/game/UnitSelectionDialog.cpp
    src/game/TurnSystem.cpp
    src/game/CongressSystem.cpp
    src/game/NativeSystem.cpp
    src/game/CombatSystem.cpp
    src/game/TradeRouteSystem.cpp
    src/game/ai/AIPersonality.cpp
    src/game/ai/AIBlackboard.cpp
    src/game/ai/ClassicSiteEvaluator.cpp
    src/game/ai/ClassicColonyGovernor.cpp
    src/game/ai/ClassicEuropeLogistics.cpp
    src/game/ai/ClassicUnitTactics.cpp
    src/game/ai/ClassicNativeController.cpp
    src/game/ai/ClassicDiplomacyStrategy.cpp
    src/game/ai/ClassicEuropeanController.cpp
    src/game/ai/AITurnManager.cpp
)

add_dependencies(viceroy_lib viceroy_version)

target_include_directories(viceroy_lib PUBLIC
    ${SDL2_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/include/widgets
    ${CMAKE_CURRENT_SOURCE_DIR}/include/rendering
    ${CMAKE_CURRENT_SOURCE_DIR}/include/managers
    ${CMAKE_CURRENT_SOURCE_DIR}/include/game
    ${CMAKE_CURRENT_SOURCE_DIR}/include/game/ai
    ${CMAKE_CURRENT_SOURCE_DIR}/include/game/mapgen
    ${CMAKE_CURRENT_SOURCE_DIR}/include/models
    ${CMAKE_CURRENT_BINARY_DIR}/include  # For generated Version.h
)

target_link_libraries(viceroy_lib PUBLIC
    sdlutil::sdlutil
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
elseif(WIN32)
    target_link_libraries(viceroy_lib PUBLIC ole32 shell32)
endif()

add_executable(viceroy 
    src/main.cpp
    src/AssetSetupPrompt.cpp
)

add_dependencies(viceroy viceroy_version copy_extensions)

target_link_libraries(viceroy PRIVATE
    viceroy_lib
)

# SDL.h redefines main() as SDL_main on Windows; SDL2main provides the real entry point.
if(WIN32 AND TARGET SDL2::SDL2main)
    target_link_libraries(viceroy PRIVATE SDL2::SDL2main)
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

include(GNUInstallDirs)

if(APPLE)
    if(VICEROY_MACOS_BUNDLE)
        set(VICEROY_BUNDLE_EXECUTABLE "Viceroy")
        configure_file(
            ${VICEROY_REPO_ROOT}/packaging/macos/Info.plist.in
            ${CMAKE_CURRENT_BINARY_DIR}/Info.plist
            @ONLY
        )
        set(VICEROY_MACOS_ICON "${VICEROY_REPO_ROOT}/packaging/icons/viceroy.icns")
        target_sources(viceroy PRIVATE "${VICEROY_MACOS_ICON}")
        set_source_files_properties("${VICEROY_MACOS_ICON}" PROPERTIES
            MACOSX_PACKAGE_LOCATION "Resources"
        )
        set_target_properties(viceroy PROPERTIES
            MACOSX_BUNDLE TRUE
            OUTPUT_NAME "Viceroy"
            MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_BINARY_DIR}/Info.plist"
        )
        install(TARGETS viceroy
            BUNDLE DESTINATION .
        )
    else()
        set(VICEROY_BUNDLE_EXECUTABLE "viceroy")
        configure_file(
            ${VICEROY_REPO_ROOT}/packaging/macos/Info.plist.in
            ${CMAKE_CURRENT_BINARY_DIR}/Info.plist
            @ONLY
        )
        target_link_options(viceroy PRIVATE
            "SHELL:-Wl,-sectcreate,__TEXT,__info_plist,${CMAKE_CURRENT_BINARY_DIR}/Info.plist"
        )
        install(TARGETS viceroy
            RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        )
    endif()
elseif(WIN32)
    set(VICEROY_WIN_ICON_PATH "${VICEROY_REPO_ROOT}/packaging/icons/viceroy.ico")
    set(VICEROY_WIN_MANIFEST_PATH "${VICEROY_REPO_ROOT}/packaging/windows/viceroy.manifest")
    if(MSVC)
        # MSVC merges .manifest files added to target_sources automatically;
        # embedding a second RT_MANIFEST in .rc causes CVTRES CVT1100.
        set(VICEROY_WIN_RC_MANIFEST_LINE "")
        target_sources(viceroy PRIVATE "${VICEROY_WIN_MANIFEST_PATH}")
    else()
        set(VICEROY_WIN_RC_MANIFEST_LINE "1 24 \"${VICEROY_WIN_MANIFEST_PATH}\"")
    endif()
    configure_file(
        ${VICEROY_REPO_ROOT}/packaging/windows/viceroy.rc.in
        ${CMAKE_CURRENT_BINARY_DIR}/viceroy.rc
        @ONLY
    )
    target_sources(viceroy PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/viceroy.rc")
    install(TARGETS viceroy
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    )
else()
    if(VICEROY_BUNDLE_RUNTIME_DEPS)
        set_target_properties(viceroy PROPERTIES
            INSTALL_RPATH "$ORIGIN/../lib"
            INSTALL_RPATH_USE_LINK_PATH FALSE
        )
    endif()
    install(TARGETS viceroy
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    )
endif()