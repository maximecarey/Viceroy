cmake_minimum_required(VERSION 3.20)
if(DEFINED CMAKE_PROJECT_VERSION AND NOT CMAKE_PROJECT_VERSION STREQUAL "")
    project(colonize VERSION ${CMAKE_PROJECT_VERSION} LANGUAGES C CXX)
else()
    project(colonize VERSION 0.1.0 LANGUAGES C CXX)
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(colonize STATIC
    src/FabDecompressor.cpp
    src/MadsPack.cpp
    src/Palette.cpp
    src/ColorCycle.cpp
    src/RleDecoder.cpp
    src/SpriteSheet.cpp
    src/Picture.cpp
    src/Font.cpp
    src/Animation.cpp
    src/TextParser.cpp
    src/GameData.cpp
    src/SaveGame.cpp
    src/Map.cpp
    src/Coldig.cpp
    src/Gsound.cpp
)

# Make sure we're using the correct include path
target_include_directories(colonize 
    PUBLIC 
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Add namespaced alias
add_library(colonize::colonize ALIAS colonize)