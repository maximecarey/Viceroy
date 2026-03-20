cmake_minimum_required(VERSION 3.10.0)
project(CColonize 
    VERSION 0.1.0 
    DESCRIPTION "A clean room reimplementation of Sid Meier's Colonization"
    LANGUAGES C CXX
)

# Set C++ standard for all subprojects
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Option to build specific components
option(BUILD_VICEROY "Build the game executable" ON)
option(BUILD_VIEWER "Build the asset viewer" ON)
option(BUILD_TOOLS "Build debugging tools" ON)

# Copy assets
add_custom_target(copy_assets
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${PROJECT_SOURCE_DIR}/assets
        ${PROJECT_BINARY_DIR}/assets
    COMMENT "Copying assets files"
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

# Packaging configuration
include(CPack)
set(CPACK_PROJECT_NAME ${PROJECT_NAME})
set(CPACK_PROJECT_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY ${PROJECT_DESCRIPTION})
set(CPACK_PACKAGE_VENDOR "Your Name")

# Optional: Add installation rules for assets
install(DIRECTORY assets/
    DESTINATION share/${PROJECT_NAME}/assets
    FILES_MATCHING PATTERN "*"
)