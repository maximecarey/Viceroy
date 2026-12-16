# Configures a clean Release build with runtime shared-library & license
# bundling, compiles viceroy + viewer, and generates the CPack release archive.
#
# Usage (via CMake custom target):
#   cmake --build build --target package_release
#
# Expected inputs:
#   SOURCE_DIR
#   PACKAGE_STAGING_DIR
#   PACKAGE_OUTPUT_DIR

if(NOT DEFINED SOURCE_DIR OR NOT DEFINED PACKAGE_STAGING_DIR OR NOT DEFINED PACKAGE_OUTPUT_DIR)
    message(FATAL_ERROR "PackageRelease.cmake requires SOURCE_DIR, PACKAGE_STAGING_DIR, and PACKAGE_OUTPUT_DIR")
endif()

set(_configure_cmd
    "${CMAKE_COMMAND}"
    -S "${SOURCE_DIR}"
    -B "${PACKAGE_STAGING_DIR}"
    -DCMAKE_BUILD_TYPE=Release
    -DBUILD_TESTS=OFF
    -DBUILD_TOOLS=OFF
    -DVICEROY_BUNDLE_RUNTIME_DEPS=ON
)

if(DEFINED GENERATOR AND NOT GENERATOR STREQUAL "")
    list(APPEND _configure_cmd -G "${GENERATOR}")
endif()
if(DEFINED MACOS_BUNDLE AND NOT MACOS_BUNDLE STREQUAL "")
    list(APPEND _configure_cmd "-DVICEROY_MACOS_BUNDLE=${MACOS_BUNDLE}")
endif()

execute_process(COMMAND ${_configure_cmd} RESULT_VARIABLE _rc)
if(NOT _rc EQUAL 0)
    message(FATAL_ERROR "Release configure failed with exit code ${_rc}")
endif()

set(_build_cmd
    "${CMAKE_COMMAND}"
    --build "${PACKAGE_STAGING_DIR}"
    --target viceroy viewer
    --parallel
)
if(WIN32)
    list(APPEND _build_cmd --config Release)
endif()

execute_process(COMMAND ${_build_cmd} RESULT_VARIABLE _rc)
if(NOT _rc EQUAL 0)
    message(FATAL_ERROR "Release build failed with exit code ${_rc}")
endif()

set(_cpack_cmd cpack --config "${PACKAGE_STAGING_DIR}/CPackConfig.cmake")
if(WIN32)
    list(APPEND _cpack_cmd -C Release)
endif()

execute_process(
    COMMAND ${_cpack_cmd}
    WORKING_DIRECTORY "${PACKAGE_STAGING_DIR}"
    RESULT_VARIABLE _rc
)
if(NOT _rc EQUAL 0)
    message(FATAL_ERROR "CPack packaging failed with exit code ${_rc}")
endif()

# Copy generated archive(s) to PACKAGE_OUTPUT_DIR for easy discovery
file(GLOB _archives
    LIST_DIRECTORIES false
    "${PACKAGE_STAGING_DIR}/Viceroy-*.tar.gz"
    "${PACKAGE_STAGING_DIR}/Viceroy-*.zip"
)
foreach(_archive IN LISTS _archives)
    file(COPY "${_archive}" DESTINATION "${PACKAGE_OUTPUT_DIR}")
    get_filename_component(_aname "${_archive}" NAME)
    message(STATUS "Release package written to: ${PACKAGE_OUTPUT_DIR}/${_aname}")
endforeach()
