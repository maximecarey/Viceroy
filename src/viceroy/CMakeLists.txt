cmake_minimum_required(VERSION 3.5.0)
project(ViceRoy VERSION 0.1.0 LANGUAGES C CXX)

find_package(SDL2 REQUIRED)
include_directories(${SDL2_INCLUDE_DIRS})

add_executable(ViceRoy)
target_include_directories(ViceRoy PRIVATE ../libcolonize)
target_sources(ViceRoy PRIVATE main.cpp)
target_link_libraries(ViceRoy ${SDL2_LIBRARIES} libColonize)
add_dependencies(ViceRoy copy_assets)