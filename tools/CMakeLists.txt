add_executable(font_inspector
    font_inspector.cpp
)

target_link_libraries(font_inspector
    PRIVATE
        colonize
)

target_include_directories(font_inspector
    PRIVATE
        ${PROJECT_SOURCE_DIR}/src/colonize/include
)
