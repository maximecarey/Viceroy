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

if(WIN32 AND TARGET SDL2::SDL2main)
    target_link_libraries(viewer PRIVATE SDL2::SDL2main)
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

include(GNUInstallDirs)

if(WIN32)
    get_filename_component(VIEWER_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
    set(VICEROY_WIN_ICON_PATH "${VIEWER_REPO_ROOT}/packaging/icons/viceroy.ico")
    configure_file(
        ${VIEWER_REPO_ROOT}/packaging/windows/viewer.rc.in
        ${CMAKE_CURRENT_BINARY_DIR}/viewer.rc
        @ONLY
    )
    target_sources(viewer PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/viewer.rc")
elseif(UNIX AND NOT APPLE AND VICEROY_BUNDLE_RUNTIME_DEPS)
    set_target_properties(viewer PROPERTIES
        INSTALL_RPATH "$ORIGIN/../lib"
        INSTALL_RPATH_USE_LINK_PATH FALSE
    )
endif()

install(TARGETS viewer
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)