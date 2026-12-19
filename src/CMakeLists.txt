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
)
add_library(showcase_demos STATIC ${SHOWCASE_DEMO_SOURCES})
target_link_libraries(showcase_demos PUBLIC showcase_common)

# --- application ---------------------------------------------------------------
if(ICU_SHOWCASE_BUILD_APP)
    set(SHOWCASE_PANEL_SOURCES
        demos/strings/strings_panel.cpp
    )
    add_executable(icu4c-showcase
        app/main.cpp
        app/fonts.cpp
        app/tabs.cpp
        app/ui.cpp
        ${SHOWCASE_PANEL_SOURCES})
    target_link_libraries(icu4c-showcase PRIVATE showcase_demos imgui::imgui glad::gl glfw)
    target_compile_definitions(icu4c-showcase PRIVATE "ICU_SHOWCASE_FONT_DIR=\"${ICU_SHOWCASE_FONT_DIR}\"")
    if(ICU_SHOWCASE_WITH_LAYOUT)
        # libpng is only used to save --screenshot files as PNG.
        target_link_libraries(icu4c-showcase PRIVATE PNG::PNG)
        target_compile_definitions(icu4c-showcase PRIVATE ICU_SHOWCASE_HAS_PNG ICU_SHOWCASE_WITH_LAYOUT)
    endif()
    set_property(DIRECTORY "${CMAKE_SOURCE_DIR}" PROPERTY VS_STARTUP_PROJECT icu4c-showcase)
endif()
