# =============================================================================
# cmake/ImGui.cmake - Dear ImGui built from source
# =============================================================================
#
# TARGET   imgui::imgui   (static: core + GLFW and OpenGL 3 backends +
#                          std::string helpers [+ FreeType font loader])
# NEEDS    glfw (cmake/GLFW.cmake); optionally Freetype::Freetype
#
# MECHANISM: source list (Dear ImGui has no build system of its own; the
#   documented way to use it is to add its .cpp files to your build).
#
# CONFIGURATION (PUBLIC definitions: they change ImGui's types, so every file
# that includes imgui.h must see the same values)
#   IMGUI_USE_WCHAR32      ImWchar is 32 bits: code points above U+FFFF
#                          (emoji, rare CJK) can be rendered.
#   IMGUI_ENABLE_FREETYPE  use misc/freetype/imgui_freetype.cpp instead of
#                          stb_truetype to rasterize fonts: better hinting,
#                          and color glyphs (emoji) with
#                          ImGuiFreeTypeLoaderFlags_LoadColor. Defined only
#                          when Freetype::Freetype exists, i.e. when the
#                          layout chain is enabled; otherwise ImGui's default
#                          stb_truetype loader is used.
#   IMGUI_DISABLE_OBSOLETE_FUNCTIONS   keep demo code on the current API.
#
# OPENGL
#   backends/imgui_impl_opengl3.cpp contains its own minimal loader and opens
#   the system GL library at run time, so nothing is linked here except
#   libdl on Unix.
# =============================================================================

include_guard(GLOBAL)
include(FetchContent)

if(NOT TARGET glfw)
    message(FATAL_ERROR "cmake/ImGui.cmake needs the glfw target; include cmake/GLFW.cmake first")
endif()

# Releases: https://github.com/ocornut/imgui/releases
# No release assets; this is GitHub's archive of the tag, SHA-256 computed.
set(IMGUI_VERSION "1.93.1")
set(IMGUI_URL     "https://github.com/ocornut/imgui/archive/refs/tags/v${IMGUI_VERSION}.tar.gz")
set(IMGUI_SHA256  "ab054563b427b32d3096a1bd975813d355aaabecfeb537f13cfda9d1dedfe2af")

FetchContent_Declare(imgui
    URL      "${IMGUI_URL}"
    URL_HASH "SHA256=${IMGUI_SHA256}"
    DOWNLOAD_NAME "imgui-${IMGUI_VERSION}.tar.gz"
    SOURCE_SUBDIR "this-directory-does-not-exist"   # download only
)
FetchContent_MakeAvailable(imgui)

add_library(imgui STATIC
    "${imgui_SOURCE_DIR}/imgui.cpp"
    "${imgui_SOURCE_DIR}/imgui_draw.cpp"
    "${imgui_SOURCE_DIR}/imgui_tables.cpp"
    "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
    "${imgui_SOURCE_DIR}/imgui_demo.cpp"                    # ImGui::ShowDemoWindow(), handy as a reference
    "${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp"         # InputText() on std::string
    "${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp"
    "${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp"
)
# SYSTEM: no warnings from ImGui's headers in our own code.
target_include_directories(imgui SYSTEM PUBLIC
    "$<BUILD_INTERFACE:${imgui_SOURCE_DIR}>"
    "$<BUILD_INTERFACE:${imgui_SOURCE_DIR}/backends>"
    "$<BUILD_INTERFACE:${imgui_SOURCE_DIR}/misc/cpp>")
target_compile_definitions(imgui PUBLIC
    IMGUI_USE_WCHAR32
    IMGUI_DISABLE_OBSOLETE_FUNCTIONS)
target_link_libraries(imgui PUBLIC glfw ${CMAKE_DL_LIBS})

if(TARGET Freetype::Freetype)
    target_sources(imgui PRIVATE "${imgui_SOURCE_DIR}/misc/freetype/imgui_freetype.cpp")
    target_include_directories(imgui SYSTEM PUBLIC "$<BUILD_INTERFACE:${imgui_SOURCE_DIR}/misc/freetype>")
    target_compile_definitions(imgui PUBLIC IMGUI_ENABLE_FREETYPE)
    target_link_libraries(imgui PUBLIC Freetype::Freetype)
    set(_imgui_font_loader "FreeType")
else()
    set(_imgui_font_loader "stb_truetype")
endif()

set_target_properties(imgui PROPERTIES
    CXX_STANDARD 17
    POSITION_INDEPENDENT_CODE ON
    FOLDER "third_party")
if(MSVC)
    target_compile_options(imgui PRIVATE /utf-8 /W0)    # third-party code
else()
    target_compile_options(imgui PRIVATE -w)
endif()

add_library(imgui::imgui ALIAS imgui)

message(STATUS "Dear ImGui: ${IMGUI_VERSION} from source (GLFW + OpenGL3 backends, ${_imgui_font_loader} font loader)")
