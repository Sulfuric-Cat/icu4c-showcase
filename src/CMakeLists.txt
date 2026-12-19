# Warnings for our own code (third-party targets set their own flags).
add_library(showcase_options INTERFACE)
target_include_directories(showcase_options INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")
if(MSVC)
    # /utf-8: the sources contain UTF-8 string literals (sample text).
    target_compile_options(showcase_options INTERFACE /utf-8 /W4 /permissive-)
    target_compile_definitions(showcase_options INTERFACE _CRT_SECURE_NO_WARNINGS NOMINMAX)
else()
    target_compile_options(showcase_options INTERFACE -Wall -Wextra)
endif()

# --- shared helper -----------------------------------------------------------
add_library(showcase_common STATIC
    common/icu_text.cpp
    common/icu_text.hpp)
target_link_libraries(showcase_common PUBLIC showcase_options ICU::i18n ICU::io)

# --- demo logic: plain functions, no ImGui (this is what the tests link) ------
set(SHOWCASE_DEMO_SOURCES
    demos/strings/unicode_string.cpp
    demos/strings/utf_iteration.cpp
    demos/strings/char_properties.cpp
    demos/casemap/case_mapping.cpp
    demos/normalization/normalization.cpp
    demos/bidi/bidi.cpp
    demos/breaks/breaks.cpp
    demos/conversion/converters.cpp
    demos/conversion/charset_detection.cpp
    demos/locales/locale.cpp
    demos/locales/resource_bundle.cpp
    demos/collation/collator.cpp
    demos/numbers/number_formatter.cpp
    demos/numbers/legacy_number_formats.cpp
    demos/datetime/calendars.cpp
    demos/datetime/date_format.cpp
    demos/messages/message_format.cpp
    demos/translit/transliteration.cpp
    demos/regex/regex.cpp
    demos/security/security.cpp
    demos/io/ustdio_demo.cpp
    demos/internals/tries.cpp
)
add_library(showcase_demos STATIC ${SHOWCASE_DEMO_SOURCES})
target_link_libraries(showcase_demos PUBLIC showcase_common)

# --- custom resource bundle, compiled by genrb at build time --------------------
# data/showcase_bundle/<locale>.txt -> <build>/showcase_bundle/<locale>.res
# The directory is the bundle's "package name" for ures_open / ResourceBundle.
set(ICU_SHOWCASE_BUNDLE_DIR "${CMAKE_BINARY_DIR}/showcase_bundle" CACHE INTERNAL "compiled resource bundle directory")
icu_add_resource_bundle(showcase_bundle
    SOURCE_DIRECTORY "${CMAKE_SOURCE_DIR}/data/showcase_bundle"
    OUTPUT_DIRECTORY "${ICU_SHOWCASE_BUNDLE_DIR}"
    LOCALES root en ko ja ar)
add_dependencies(showcase_demos showcase_bundle)

# --- text layout: reusable renderer + the layout demos --------------------------
if(ICU_SHOWCASE_WITH_LAYOUT)
    # src/textrender without imgui_text.cpp has no ImGui / OpenGL dependency.
    add_library(showcase_textrender STATIC
        textrender/font.cpp
        textrender/text_layout.cpp
        textrender/glyph_atlas.cpp)
    target_link_libraries(showcase_textrender PUBLIC
        showcase_options ICU::uc harfbuzz::icu harfbuzz::harfbuzz Freetype::Freetype)

    add_library(showcase_layout_demos STATIC
        demos/layout/paragraph_layout.cpp
        demos/layout/text_pipeline.cpp
        demos/layout/hb_icu.cpp)
    target_link_libraries(showcase_layout_demos PUBLIC showcase_textrender showcase_common ICU::lx)
    target_compile_definitions(showcase_layout_demos PRIVATE
        "ICU_SHOWCASE_HARFBUZZ_UNICODE_VERSION=\"${HARFBUZZ_UNICODE_VERSION}\"")
endif()

# --- application ---------------------------------------------------------------
if(ICU_SHOWCASE_BUILD_APP)
    set(SHOWCASE_PANEL_SOURCES
        demos/strings/strings_panel.cpp
        demos/casemap/casemap_panel.cpp
        demos/bidi/bidi_panel.cpp
        demos/conversion/conversion_panel.cpp
        demos/locales/locales_panel.cpp
        demos/collation/collation_panel.cpp
        demos/numbers/numbers_panel.cpp
        demos/datetime/datetime_panel.cpp
        demos/messages/messages_panel.cpp
        demos/translit/translit_panel.cpp
        demos/security/security_panel.cpp
    )
    add_executable(icu4c-showcase
        app/main.cpp
        app/fonts.cpp
        app/tabs.cpp
        app/ui.cpp
        ${SHOWCASE_PANEL_SOURCES})
    target_link_libraries(icu4c-showcase PRIVATE showcase_demos imgui::imgui glad::gl glfw)
    target_compile_definitions(icu4c-showcase PRIVATE
        "ICU_SHOWCASE_FONT_DIR=\"${ICU_SHOWCASE_FONT_DIR}\""
        "ICU_SHOWCASE_BUNDLE_DIR=\"${ICU_SHOWCASE_BUNDLE_DIR}\"")
    if(ICU_SHOWCASE_WITH_LAYOUT)
        target_sources(icu4c-showcase PRIVATE
            textrender/imgui_text.cpp           # the only ImGui / OpenGL part of the renderer
            demos/layout/layout_panel.cpp)
        # libpng is used directly only to save --screenshot files as PNG.
        target_link_libraries(icu4c-showcase PRIVATE showcase_layout_demos PNG::PNG)
        target_compile_definitions(icu4c-showcase PRIVATE ICU_SHOWCASE_HAS_PNG ICU_SHOWCASE_WITH_LAYOUT)
    endif()
    set_property(DIRECTORY "${CMAKE_SOURCE_DIR}" PROPERTY VS_STARTUP_PROJECT icu4c-showcase)
endif()
