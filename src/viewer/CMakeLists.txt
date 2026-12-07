cmake_minimum_required(VERSION 3.20)
if(DEFINED CMAKE_PROJECT_VERSION AND NOT CMAKE_PROJECT_VERSION STREQUAL "")
    project(viewer VERSION ${CMAKE_PROJECT_VERSION} LANGUAGES C CXX)
else()
    project(viewer VERSION 0.1.0 LANGUAGES C CXX)
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find dependencies
find_package(SDL2 REQUIRED COMPONENTS SDL2)

add_executable(viewer 
    src/main.cpp
    src/SDLViewer.cpp
    src/AssetViewer.cpp
    src/strategies/PaletteViewer.cpp
    src/strategies/PictureViewer.cpp
    src/strategies/SpriteViewer.cpp
    src/strategies/FontViewer.cpp
    src/strategies/AnimationViewer.cpp
    src/strategies/MapViewer.cpp
    src/strategies/AudioViewer.cpp
    src/strategies/SoundtrackViewer.cpp
)

target_include_directories(viewer 
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_SOURCE_DIR}/src/viceroy/include
        ${SDL2_INCLUDE_DIRS}
)

target_link_libraries(viewer 
    PRIVATE
        viceroy_lib
)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)