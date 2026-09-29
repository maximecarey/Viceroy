add_executable(colonize_tests
    test_parsers.cpp
    test_save_game_loader.cpp
)

target_link_libraries(colonize_tests
    PRIVATE
        colonize
        viceroy_lib
        sdlutil
)

target_include_directories(colonize_tests
    PRIVATE
        ${PROJECT_SOURCE_DIR}/src/colonize/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/widgets
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/rendering
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/managers
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/game
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/models
        ${PROJECT_SOURCE_DIR}/src/sdlutil/include
)

add_test(NAME colonize_parsers_test COMMAND colonize_tests)
set_tests_properties(colonize_parsers_test PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
