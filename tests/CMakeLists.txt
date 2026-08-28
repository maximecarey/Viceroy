add_executable(colonize_tests
    test_parsers.cpp
    test_save_game_loader.cpp
)

target_link_libraries(colonize_tests
    PRIVATE
        colonize
        viceroy_lib
)

target_include_directories(colonize_tests
    PRIVATE
        ${PROJECT_SOURCE_DIR}/src/colonize/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include
)

add_test(NAME colonize_parsers_test COMMAND colonize_tests)


