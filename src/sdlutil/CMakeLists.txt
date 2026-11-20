cmake_minimum_required(VERSION 3.10.0)
if(DEFINED CMAKE_PROJECT_VERSION AND NOT CMAKE_PROJECT_VERSION STREQUAL "")
    project(sdlutil VERSION ${CMAKE_PROJECT_VERSION} LANGUAGES C CXX)
else()
    project(sdlutil VERSION 0.1.0 LANGUAGES C CXX)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(SDL2 REQUIRED)

add_library(sdlutil STATIC
    src/RenderedTextTexture.cpp
    src/TextureUtils.cpp
)

add_library(sdlutil::sdlutil ALIAS sdlutil)

target_include_directories(sdlutil
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${SDL2_INCLUDE_DIRS}
)

target_link_libraries(sdlutil
    PUBLIC
        colonize::colonize
        SDL2::SDL2
)
