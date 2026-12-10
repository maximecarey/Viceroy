add_executable(colonize_tests
    test_parsers.cpp
    test_save_game_loader.cpp
)

target_link_libraries(colonize_tests
    PRIVATE
        viceroy_lib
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

add_executable(movement_tests
    test_movement_system.cpp
)

target_link_libraries(movement_tests
    PRIVATE
        viceroy_lib
)

target_include_directories(movement_tests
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

add_test(NAME movement_system_test COMMAND movement_tests)
set_tests_properties(movement_system_test PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")

add_executable(turn_tests
    test_turn_system.cpp
)

target_link_libraries(turn_tests
    PRIVATE
        viceroy_lib
)

target_include_directories(turn_tests
    PRIVATE
        ${PROJECT_SOURCE_DIR}/src/colonize/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/screens
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/widgets
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/rendering
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/managers
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/game
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/models
        ${PROJECT_SOURCE_DIR}/src/sdlutil/include
)

add_test(NAME turn_system_test COMMAND turn_tests)
set_tests_properties(turn_system_test PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")

add_executable(colony_founding_tests
    test_colony_founding.cpp
)

target_link_libraries(colony_founding_tests
    PRIVATE
        viceroy_lib
)

target_include_directories(colony_founding_tests
    PRIVATE
        ${PROJECT_SOURCE_DIR}/src/colonize/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/screens
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/widgets
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/rendering
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/managers
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/game
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/models
        ${PROJECT_SOURCE_DIR}/src/sdlutil/include
)

add_test(NAME colony_founding_test COMMAND colony_founding_tests)
set_tests_properties(colony_founding_test PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")

add_executable(congress_tests
    test_congress_system.cpp
)

target_link_libraries(congress_tests
    PRIVATE
        viceroy_lib
)

target_include_directories(congress_tests
    PRIVATE
        ${PROJECT_SOURCE_DIR}/src/colonize/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/screens
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/widgets
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/rendering
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/managers
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/game
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/models
        ${PROJECT_SOURCE_DIR}/src/sdlutil/include
)

add_test(NAME congress_system_test COMMAND congress_tests)
set_tests_properties(congress_system_test PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")

add_executable(labor_adviser_tests
    test_labor_adviser.cpp
)

target_link_libraries(labor_adviser_tests
    PRIVATE
        viceroy_lib
)

target_include_directories(labor_adviser_tests
    PRIVATE
        ${PROJECT_SOURCE_DIR}/src/colonize/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/screens
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/widgets
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/rendering
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/managers
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/game
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/models
        ${PROJECT_SOURCE_DIR}/src/sdlutil/include
)

add_test(NAME labor_adviser_test COMMAND labor_adviser_tests)
set_tests_properties(labor_adviser_test PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")

add_executable(native_tests
    test_native_system.cpp
)

target_link_libraries(native_tests
    PRIVATE
        viceroy_lib
)

target_include_directories(native_tests
    PRIVATE
        ${PROJECT_SOURCE_DIR}/src/colonize/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/screens
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/widgets
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/rendering
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/managers
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/game
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/models
        ${PROJECT_SOURCE_DIR}/src/sdlutil/include
)

add_test(NAME native_system_test COMMAND native_tests)
set_tests_properties(native_system_test PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")

add_executable(combat_tests
    test_combat_system.cpp
)

target_link_libraries(combat_tests
    PRIVATE
        viceroy_lib
)

target_include_directories(combat_tests
    PRIVATE
        ${PROJECT_SOURCE_DIR}/src/colonize/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/screens
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/widgets
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/rendering
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/managers
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/game
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/models
        ${PROJECT_SOURCE_DIR}/src/sdlutil/include
)

add_test(NAME combat_system_test COMMAND combat_tests)
set_tests_properties(combat_system_test PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")

add_executable(revolution_tests
    test_revolution_system.cpp
)

target_link_libraries(revolution_tests
    PRIVATE
        viceroy_lib
)

target_include_directories(revolution_tests
    PRIVATE
        ${PROJECT_SOURCE_DIR}/src/colonize/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/screens
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/widgets
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/rendering
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/managers
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/game
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/models
        ${PROJECT_SOURCE_DIR}/src/sdlutil/include
)

add_test(NAME revolution_system_test COMMAND revolution_tests)
set_tests_properties(revolution_system_test PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")

add_executable(reports_tests
    test_reports_system.cpp
)

target_link_libraries(reports_tests
    PRIVATE
        viceroy_lib
)

target_include_directories(reports_tests
    PRIVATE
        ${PROJECT_SOURCE_DIR}/src/colonize/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/screens
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/widgets
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/rendering
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/managers
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/game
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/models
        ${PROJECT_SOURCE_DIR}/src/sdlutil/include
)

add_test(NAME reports_system_test COMMAND reports_tests)
set_tests_properties(reports_system_test PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")

add_executable(trade_route_tests
    test_trade_route_system.cpp
)

target_link_libraries(trade_route_tests
    PRIVATE
        viceroy_lib
)

target_include_directories(trade_route_tests
    PRIVATE
        ${PROJECT_SOURCE_DIR}/src/colonize/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/screens
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/widgets
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/rendering
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/managers
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/game
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/models
        ${PROJECT_SOURCE_DIR}/src/sdlutil/include
)

add_test(NAME trade_route_system_test COMMAND trade_route_tests)
set_tests_properties(trade_route_system_test PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")

add_executable(ai_tests
    test_ai_system.cpp
)

target_link_libraries(ai_tests
    PRIVATE
        viceroy_lib
)

target_include_directories(ai_tests
    PRIVATE
        ${PROJECT_SOURCE_DIR}/src/colonize/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/screens
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/widgets
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/rendering
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/managers
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/game
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/game/ai
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/models
        ${PROJECT_SOURCE_DIR}/src/sdlutil/include
)

add_test(NAME ai_system_test COMMAND ai_tests)
set_tests_properties(ai_system_test PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")

add_executable(new_game_setup_tests
    test_new_game_setup.cpp
)

target_link_libraries(new_game_setup_tests
    PRIVATE
        viceroy_lib
)

target_include_directories(new_game_setup_tests
    PRIVATE
        ${PROJECT_SOURCE_DIR}/src/colonize/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/screens
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/widgets
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/rendering
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/managers
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/game
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/models
        ${PROJECT_SOURCE_DIR}/src/sdlutil/include
)

add_test(NAME new_game_setup_test COMMAND new_game_setup_tests)
set_tests_properties(new_game_setup_test PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")

add_executable(map_generator_tests
    test_map_generator.cpp
)

target_link_libraries(map_generator_tests
    PRIVATE
        viceroy_lib
)

target_include_directories(map_generator_tests
    PRIVATE
        ${PROJECT_SOURCE_DIR}/src/colonize/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/screens
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/widgets
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/rendering
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/managers
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/game
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/game/mapgen
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/models
        ${PROJECT_SOURCE_DIR}/src/sdlutil/include
)

add_test(NAME map_generator_test COMMAND map_generator_tests)
set_tests_properties(map_generator_test PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")

add_executable(epic12_tests
    test_epic12.cpp
)

target_link_libraries(epic12_tests
    PRIVATE
        viceroy_lib
)

target_include_directories(epic12_tests
    PRIVATE
        ${PROJECT_SOURCE_DIR}/src/colonize/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/screens
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/widgets
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/rendering
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/managers
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/game
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/models
        ${PROJECT_SOURCE_DIR}/src/sdlutil/include
)

add_test(NAME epic12_test COMMAND epic12_tests)
set_tests_properties(epic12_test PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")

add_executable(extension_tests
    test_extension_framework.cpp
)

target_link_libraries(extension_tests
    PRIVATE
        viceroy_lib
)

target_include_directories(extension_tests
    PRIVATE
        ${PROJECT_SOURCE_DIR}/src/colonize/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/screens
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/widgets
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/rendering
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/managers
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/game
        ${PROJECT_SOURCE_DIR}/src/viceroy/include/models
        ${PROJECT_SOURCE_DIR}/src/sdlutil/include
)

add_test(NAME extension_framework_test COMMAND extension_tests)
set_tests_properties(extension_framework_test PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")




