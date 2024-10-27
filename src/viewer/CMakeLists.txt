cmake_minimum_required(VERSION 3.5.0)
project(viewer VERSION 0.1.0 LANGUAGES C CXX)

find_package(SDL2 REQUIRED)
include_directories(${SDL2_INCLUDE_DIRS})

add_executable(viewer)
target_include_directories(viewer PRIVATE ../libcolonize)
target_sources(viewer PRIVATE main.cpp)
target_link_libraries(viewer ${SDL2_LIBRARIES} libColonize)
add_dependencies(viewer copy_assets)