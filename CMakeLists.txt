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

include(GNUInstallDirs)
if(NOT DEFINED CMAKE_INSTALL_RPATH_USE_LINK_PATH)
    set(CMAKE_INSTALL_RPATH_USE_LINK_PATH TRUE)
endif()

# Compiler warnings
if(MSVC)
    add_compile_options(/W4)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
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
option(VICEROY_BUNDLE_RUNTIME_DEPS "Bundle non-system runtime shared libraries and their licenses on install" OFF)
option(VICEROY_MACOS_BUNDLE "Build and install Viceroy as a macOS .app bundle" OFF)
set(VICEROY_RUNTIME_SEARCH_DIRS "" CACHE STRING
    "Extra directories searched for runtime shared libraries when VICEROY_BUNDLE_RUNTIME_DEPS is ON (e.g. vcpkg installed bin/)")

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

# Installation rules (executables are installed by src/viceroy and src/viewer)
if(APPLE AND VICEROY_MACOS_BUNDLE AND BUILD_VICEROY)
    install(DIRECTORY extensions/
        DESTINATION Viceroy.app/Contents/Resources/extensions
        FILES_MATCHING PATTERN "*.EXT"
    )
else()
    install(DIRECTORY extensions/
        DESTINATION ${CMAKE_INSTALL_DATADIR}/${PROJECT_NAME}/extensions
        FILES_MATCHING PATTERN "*.EXT"
    )
endif()
if(APPLE AND VICEROY_MACOS_BUNDLE AND BUILD_VICEROY)
    set(VICEROY_INSTALL_DOC_DIR "Viceroy.app/Contents/Resources")
else()
    set(VICEROY_INSTALL_DOC_DIR "${CMAKE_INSTALL_DOCDIR}")
endif()
install(FILES LICENSE README.md
    DESTINATION ${VICEROY_INSTALL_DOC_DIR}
)

# Linux desktop entry, AppStream metadata, and Freedesktop hicolor icons
if(UNIX AND NOT APPLE)
    string(TIMESTAMP VICEROY_ISO_DATE "%Y-%m-%d")
    configure_file(
        ${CMAKE_CURRENT_SOURCE_DIR}/packaging/linux/io.github.maximecarey.Viceroy.desktop.in
        ${CMAKE_CURRENT_BINARY_DIR}/packaging/io.github.maximecarey.Viceroy.desktop
        @ONLY
    )
    configure_file(
        ${CMAKE_CURRENT_SOURCE_DIR}/packaging/linux/io.github.maximecarey.Viceroy.metainfo.xml.in
        ${CMAKE_CURRENT_BINARY_DIR}/packaging/io.github.maximecarey.Viceroy.metainfo.xml
        @ONLY
    )
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/packaging/io.github.maximecarey.Viceroy.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
    )
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/packaging/io.github.maximecarey.Viceroy.metainfo.xml
        DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo
    )
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/packaging/icons/viceroy.png
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
        RENAME io.github.maximecarey.Viceroy.png
    )
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/packaging/icons/viceroy.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
        RENAME io.github.maximecarey.Viceroy.svg
    )
endif()

# Bundle runtime shared dependencies and third-party license texts when requested
if(VICEROY_BUNDLE_RUNTIME_DEPS)
    # On Windows, bundle the DLLs of the imported shared libraries viceroy links against.
    set(_viceroy_win_dlls_code "")
    if(WIN32 AND BUILD_VICEROY)
        set(_viceroy_win_dlls_code "set(VICEROY_WIN_RUNTIME_DLLS \"$<TARGET_RUNTIME_DLLS:viceroy>\")")
    endif()
    install(CODE "
        set(VICEROY_BIN_DIR \"${CMAKE_INSTALL_BINDIR}\")
        set(VICEROY_LIB_DIR \"${CMAKE_INSTALL_LIBDIR}\")
        set(VICEROY_DOC_DIR \"${VICEROY_INSTALL_DOC_DIR}\")
        set(VICEROY_MACOS_BUNDLE \"${VICEROY_MACOS_BUNDLE}\")
        set(VICEROY_RUNTIME_SEARCH_DIRS \"${VICEROY_RUNTIME_SEARCH_DIRS}\")
        ${_viceroy_win_dlls_code}
        include(\"${CMAKE_CURRENT_SOURCE_DIR}/cmake/BundleRuntimeDeps.cmake\")
    ")
endif()

# Custom target: configure Release, bundle runtime libs + licenses, build, and pack archive
add_custom_target(package_release
    COMMAND ${CMAKE_COMMAND}
        -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}
        -DPACKAGE_STAGING_DIR=${CMAKE_BINARY_DIR}/package-release
        -DPACKAGE_OUTPUT_DIR=${CMAKE_BINARY_DIR}
        -DGENERATOR=${CMAKE_GENERATOR}
        -DMACOS_BUNDLE=${VICEROY_MACOS_BUNDLE}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/PackageRelease.cmake
    COMMENT "Building self-contained Release package (binaries, extensions, licenses, and runtime libraries)"
    USES_TERMINAL
)

# Packaging configuration
set(CPACK_PACKAGE_NAME ${PROJECT_NAME})
set(CPACK_PROJECT_NAME ${PROJECT_NAME})
set(CPACK_PROJECT_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY ${PROJECT_DESCRIPTION})
set(CPACK_PACKAGE_VENDOR "Viceroy Contributors")
set(CPACK_RESOURCE_FILE_LICENSE ${CMAKE_CURRENT_SOURCE_DIR}/LICENSE)
set(CPACK_RESOURCE_FILE_README ${CMAKE_CURRENT_SOURCE_DIR}/README.md)
set(CPACK_STRIP_FILES TRUE)
if(NOT DEFINED CPACK_GENERATOR)
    if(WIN32)
        set(CPACK_GENERATOR "ZIP")
    else()
        set(CPACK_GENERATOR "TGZ")
    endif()
endif()
if(NOT DEFINED CPACK_SOURCE_GENERATOR)
    set(CPACK_SOURCE_GENERATOR "TGZ")
endif()
set(CPACK_SOURCE_IGNORE_FILES
    "/\\\\.git/"
    "/\\\\.github/"
    "/\\\\.vscode/"
    "/\\\\.agents/"
    "/\\\\.cache/"
    "/\\\\.DS_Store$"
    "/build/"
    "/build-[^/]+/"
    "/scratch/"
    "/profiles/"
    "/docs/"
    "/tests/fixtures/.*\\\\.SAV$"
    "/tests/fixtures/.*\\\\.sav$"
    "/CODE\\\\.TXT$"
    "/LOGCPU\\\\.TXT$"
    "/STACK\\\\.TXT$"
    "/VICEROY\\\\.EXE\\\\.txt$"
    "/MEMDUMP\\\\.BIN$"
    "/A000"
    "/FONTTINY-font-grid\\\\.svg$"
    "\\\\.swp$"
    "~$"
)
include(CPack)