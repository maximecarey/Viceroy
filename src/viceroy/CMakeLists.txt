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

add_library(viceroy_lib STATIC
    src/Dialog.cpp
    src/DialogRenderer.cpp
    src/FontManager.cpp
    src/GameMenu.cpp
    src/MapViewportWidget.cpp
    src/AssetManager.cpp
    src/LabelManager.cpp
    src/RenderUtils.cpp
    src/TextCache.cpp
    src/Screen.cpp
    src/screens/MainMenuScreen.cpp
    src/screens/LoadGameScreen.cpp
    src/SaveGameLoader.cpp
    src/SaveSlotEnumerator.cpp
    src/GameState.cpp
    src/screens/NewGameScreen.cpp
    src/screens/GameScreen.cpp
    src/screens/GameScreenDialogs.cpp
    src/screens/EuropeScreen.cpp
    src/screens/StaticBackgroundScreen.cpp
    src/screens/StubScreen.cpp
    src/AnimationCompositor.cpp
    src/screens/WoodcutScreen.cpp
    src/screens/OpeningCinematicScreen.cpp
    src/screens/ClosingCelebrationScreen.cpp
    src/screens/DeclarationSignatureScreen.cpp
    src/screens/KingAudienceScreen.cpp
)

target_include_directories(viceroy_lib PUBLIC
    ${SDL2_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_BINARY_DIR}/include  # For generated Version.h
)

target_link_libraries(viceroy_lib PUBLIC
    SDL2::SDL2
    sdlutil::sdlutil
    colonize
)

add_executable(viceroy 
    src/main.cpp
)

target_link_libraries(viceroy PRIVATE
    viceroy_lib
)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)