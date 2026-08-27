add_executable(colonize_tests
    test_parsers.cpp
)

target_link_libraries(colonize_tests
    PRIVATE
        colonize
)

target_include_directories(colonize_tests
    PRIVATE
        ${PROJECT_SOURCE_DIR}/src/colonize/include
)

add_test(NAME colonize_parsers_test COMMAND colonize_tests)

