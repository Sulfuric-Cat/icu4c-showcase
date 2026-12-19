# One small executable per area, registered with ctest. The tests only use the
# pure functions of the demos (no window, no OpenGL), so they run headless.

# showcase_add_test(<name> <source> [LIBRARIES <targets>...])
function(showcase_add_test name source)
    cmake_parse_arguments(PARSE_ARGV 2 ARG "" "" "LIBRARIES")
    add_executable(${name} ${source} check.hpp)
    target_link_libraries(${name} PRIVATE showcase_demos ${ARG_LIBRARIES})
    target_compile_definitions(${name} PRIVATE "ICU_SHOWCASE_BUNDLE_DIR=\"${ICU_SHOWCASE_BUNDLE_DIR}\"")
    set_target_properties(${name} PROPERTIES FOLDER "tests")
    add_test(NAME ${name} COMMAND ${name})
endfunction()

showcase_add_test(icu_build_test icu_build_test.cpp)
showcase_add_test(text_test text_test.cpp)
showcase_add_test(conversion_locale_test conversion_locale_test.cpp)
showcase_add_test(format_test format_test.cpp)
showcase_add_test(transform_test transform_test.cpp)

if(ICU_SHOWCASE_WITH_LAYOUT)
    showcase_add_test(layout_build_test layout_build_test.cpp
        LIBRARIES ICU::lx harfbuzz::icu harfbuzz::harfbuzz Freetype::Freetype PNG::PNG ZLIB::ZLIB)
    # The layout pipeline's run and glyph output, the glyph atlas and
    # ParagraphLayout, using the downloaded Noto fonts. No window needed.
    showcase_add_test(layout_test layout_test.cpp LIBRARIES showcase_layout_demos)
    target_compile_definitions(layout_test PRIVATE "ICU_SHOWCASE_FONT_DIR=\"${ICU_SHOWCASE_FONT_DIR}\"")
endif()
