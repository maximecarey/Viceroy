cmake_minimum_required(VERSION 3.5.0)
project(libColonize VERSION 0.1.0 LANGUAGES C CXX)

add_library(libColonize STATIC libcolonize.cpp MadsPack.cpp FabDecompressor.cpp)
target_include_directories(libColonize PUBLIC ${PROJET_SOURCE_DIR}/libcolonize)
add_library(libColonize::libColinize ALIAS libColonize)