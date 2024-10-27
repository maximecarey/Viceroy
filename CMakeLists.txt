cmake_minimum_required(VERSION 3.5.0)
project(CColonize VERSION 0.1.0 LANGUAGES C CXX)

add_custom_target(copy_assets
    COMMAND ${CMAKE_COMMAND} -E copy ${PROJECT_SOURCE_DIR}/assets/* ${PROJECT_BINARY_DIR}
    COMMENT "Copied assets files"
)

set(CPACK_PROJECT_NAME ${PROJECT_NAME})
set(CPACK_PROJECT_VERSION ${PROJECT_VERSION})
include(CPack)

add_subdirectory(src/libcolonize)
add_subdirectory(src/viceroy)
add_subdirectory(src/viewer)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/build)