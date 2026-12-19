cmake_minimum_required(VERSION 4.2)

project(icu4c-showcase
    VERSION 0.1.0
    DESCRIPTION "Self-study demo of ICU4C with an ImGui front end"
    LANGUAGES C CXX)

# -----------------------------------------------------------------------------
# Options
# -----------------------------------------------------------------------------
option(ICU_SHOWCASE_WITH_LAYOUT
    "Build the text layout chain: zlib, libpng, FreeType + HarfBuzz, icu-le-hb, ICU layoutex" ON)
option(ICU_SHOWCASE_BUILD_APP   "Build the ImGui application" ON)
option(ICU_SHOWCASE_BUILD_TESTS "Build the unit tests (ctest)" ON)

# Executables and DLLs of every target go to <build>/bin (plus /<Config> with
# multi-config generators). With ICU_BUILD_SHARED on Windows the programs
# then find the ICU DLLs next to themselves.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# No C++ modules here, so skip CMake's module dependency scan of every
# source file. Besides saving time, clang-scan-deps 18 cannot parse a digit
# separator in a preprocessor condition of ICU's utfiterator.h (the compiler
# itself can).
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# -----------------------------------------------------------------------------
# Dependency policy: every third-party library is built from source
# -----------------------------------------------------------------------------
# 1. FetchContent must never be satisfied by an installed package.
set(FETCHCONTENT_TRY_FIND_PACKAGE_MODE NEVER)
# 2. Safety net: if any script (ours or upstream) calls find_package() for one
#    of these, it is treated as "not found" without searching, and a REQUIRED
#    lookup becomes a hard error instead of quietly using a system copy.
#    This check runs BEFORE FetchContent's OVERRIDE_FIND_PACKAGE redirection,
#    which is why no file in cmake/ uses that mechanism (see cmake/PNG.cmake).
foreach(_package IN ITEMS ICU ZLIB PNG Freetype HarfBuzz glfw3)
    set(CMAKE_DISABLE_FIND_PACKAGE_${_package} ON)
endforeach()
# The only find_package() calls in this repository are for things the OS / SDK
# provides (Threads, OpenGL, X11/Wayland for GLFW) and for build tools (Git,
# used to apply patch files). Each is commented where it happens.

# -----------------------------------------------------------------------------
# Dependencies: one file per dependency, in dependency order
# -----------------------------------------------------------------------------
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

include(Python)                 # private build-time interpreter; must be first
include(ICU)                    # ICU::uc ICU::i18n ICU::io ICU::data
if(ICU_SHOWCASE_WITH_LAYOUT)
    include(ZLIB)               # ZLIB::ZLIB
    include(PNG)                # PNG::PNG
    include(FreeTypeHarfBuzz)   # Freetype::Freetype harfbuzz::harfbuzz harfbuzz::icu
    include(IcuLeHb)            # icu-le-hb::icu-le-hb
endif()
if(ICU_SHOWCASE_BUILD_APP)
    include(GLFW)               # glfw
    include(Glad)               # glad::gl
    include(ImGui)              # imgui::imgui
endif()
include(Fonts)                  # ICU_SHOWCASE_FONT_DIR (app and layout tests)
if(ICU_SHOWCASE_WITH_LAYOUT)
    include(ICULayoutEx)        # ICU::lx (needs icu-le-hb; included last)
endif()

# No upstream script may have found a different Python.
icu_showcase_assert_private_python()

# -----------------------------------------------------------------------------
# This project
# -----------------------------------------------------------------------------
add_subdirectory(src)

if(ICU_SHOWCASE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
