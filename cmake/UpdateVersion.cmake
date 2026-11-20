# CMake script invoked at build time to refresh Version.h from Git tags.

if(NOT DEFINED SOURCE_DIR OR SOURCE_DIR STREQUAL "")
    message(FATAL_ERROR "UpdateVersion.cmake requires -DSOURCE_DIR=<path>")
endif()
if(NOT DEFINED INPUT_FILE OR INPUT_FILE STREQUAL "")
    message(FATAL_ERROR "UpdateVersion.cmake requires -DINPUT_FILE=<path>")
endif()
if(NOT DEFINED OUTPUT_FILE OR OUTPUT_FILE STREQUAL "")
    message(FATAL_ERROR "UpdateVersion.cmake requires -DOUTPUT_FILE=<path>")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/GitVersion.cmake")
viceroy_resolve_git_version("${SOURCE_DIR}")

# Only rewrites OUTPUT_FILE when contents actually change, avoiding unnecessary rebuilds.
configure_file("${INPUT_FILE}" "${OUTPUT_FILE}" @ONLY)
