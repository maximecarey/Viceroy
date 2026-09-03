cmake_minimum_required(VERSION 3.10.0)
project(viewer VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find dependencies
find_package(SDL2 REQUIRED COMPONENTS SDL2)

add_executable(viewer 
    src/main.cpp
    src/SDLViewer.cpp
    src/AssetViewer.cpp
)

target_include_directories(viewer 
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_SOURCE_DIR}/src/viceroy/include
        ${SDL2_INCLUDE_DIRS}
)

target_link_libraries(viewer 
    PRIVATE
        sdlutil::sdlutil
        SDL2::SDL2
        viceroy_lib
)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)