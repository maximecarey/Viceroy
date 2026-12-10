cmake_minimum_required(VERSION 3.20)

include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/GitVersion.cmake)
viceroy_resolve_git_version("${CMAKE_CURRENT_SOURCE_DIR}")

project(Viceroy
    VERSION ${VICEROY_VERSION}
    DESCRIPTION "A modern C++23/SDL2 reimplementation of Sid Meier's Colonization"
    LANGUAGES C CXX
)

message(STATUS "Viceroy version: ${VICEROY_VERSION_FULL} (CMake PROJECT_VERSION=${PROJECT_VERSION})")

# Set C++ standard for all subprojects
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Compiler warnings
if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Sanitizer options
option(ENABLE_SANITIZERS "Enable Address and Undefined Behavior sanitizers" OFF)
if(ENABLE_SANITIZERS)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address,undefined)
    endif()
endif()

# Option to build specific components
option(BUILD_VICEROY "Build the game executable" ON)
option(BUILD_VIEWER "Build the asset viewer" ON)
option(BUILD_TOOLS "Build debugging tools" ON)
option(BUILD_TESTS "Build test suite" ON)

# Copy assets
add_custom_target(copy_assets
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${PROJECT_SOURCE_DIR}/assets
        ${PROJECT_BINARY_DIR}/assets
    COMMENT "Copying assets files"
)

# Copy built-in *.EXT overlays alongside the build output
add_custom_target(copy_extensions ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${PROJECT_SOURCE_DIR}/extensions
        ${PROJECT_BINARY_DIR}/extensions
    COMMENT "Copying built-in extensions files"
)

# Define output directories for all targets
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/lib)

# Add the library first as it's needed by other components
add_subdirectory(src/colonize)

if(BUILD_VICEROY OR BUILD_VIEWER)
    add_subdirectory(src/sdlutil)
endif()

# Add other components based on options
if(BUILD_VICEROY)
    add_subdirectory(src/viceroy)
endif()

if(BUILD_VIEWER)
    add_subdirectory(src/viewer)
endif()

if(BUILD_TOOLS)
    add_subdirectory(tools)
endif()

if(BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# Packaging configuration
include(CPack)
set(CPACK_PROJECT_NAME ${PROJECT_NAME})
set(CPACK_PROJECT_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY ${PROJECT_DESCRIPTION})
set(CPACK_PACKAGE_VENDOR "Viceroy Contributors")

# Optional: Add installation rules for assets and extensions
install(DIRECTORY assets/
    DESTINATION share/${PROJECT_NAME}/assets
    FILES_MATCHING PATTERN "*"
)
install(DIRECTORY extensions/
    DESTINATION share/${PROJECT_NAME}/extensions
    FILES_MATCHING PATTERN "*"
)