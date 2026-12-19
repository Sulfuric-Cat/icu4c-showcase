# =============================================================================
# cmake/IcuLeHb.cmake - icu-le-hb built from source
# =============================================================================
#
# TARGET   icu-le-hb::icu-le-hb
# NEEDS    ICU::uc (cmake/ICU.cmake), harfbuzz::harfbuzz (FreeTypeHarfBuzz.cmake)
#
# WHAT IT IS
#   ICU used to contain its own OpenType shaping engine, the "LayoutEngine"
#   (library icule). It was deprecated in ICU 54 and removed in ICU 58 in
#   favour of HarfBuzz. icu-le-hb (https://github.com/harfbuzz/icu-le-hb) is
#   a drop-in replacement that keeps the old LayoutEngine C++ API but
#   implements it with HarfBuzz. ICU's Paragraph Layout library (layoutex,
#   cmake/ICULayoutEx.cmake) is still built on that API, so it needs this.
#
# MECHANISM: compiled from a source list (upstream is autotools only).
#
# PATCHES (cmake/patches/icu-le-hb/, applied with "git apply")
#   0001-fix-static-icu-build.patch
#       Release 2.0.0 includes ICU's private header cmemory.h whenever
#       U_STATIC_IMPLEMENTATION is defined, i.e. always with a static ICU.
#       That header is not part of an ICU installation. Fixed upstream after
#       the release (commit 01b8e255, "Fix problem with static ICU
#       libraries"); the patch file is that commit, unmodified.
#
# NOT PATCHED, BUT GOOD TO KNOW
#   - Upstream's configure asks for C++11; ICU 75+ headers need C++17. That
#     is a compiler flag here, not a source change.
#   - Its script table (LEScripts.h) ends at script code 174; ICU 79 knows
#     215 scripts. Text in a script added since about Unicode 11 is shaped
#     without an explicit script tag.
#
# LIBRARY TYPE
#   Follows ICU: static with a static ICU, shared with a shared ICU. Its
#   classes are declared with ICU's U_LAYOUT_API export macro, which only
#   resolves consistently when both are the same kind.
#
# LICENSE: ICU License (the old MIT/X11-style license of ICU 1.8.1 - 57).
# =============================================================================

include_guard(GLOBAL)
include(FetchContent)

foreach(_required IN ITEMS ICU::uc harfbuzz::harfbuzz)
    if(NOT TARGET ${_required})
        message(FATAL_ERROR "cmake/IcuLeHb.cmake needs ${_required}; include its .cmake file first")
    endif()
endforeach()

# Releases: https://github.com/harfbuzz/icu-le-hb/releases
# No checksum is published for this asset; the SHA-256 was computed from it.
set(ICU_LE_HB_VERSION "2.0.0")
set(ICU_LE_HB_URL     "https://github.com/harfbuzz/icu-le-hb/releases/download/${ICU_LE_HB_VERSION}/icu-le-hb-${ICU_LE_HB_VERSION}.tar.gz")
set(ICU_LE_HB_SHA256  "baf1ce8654d6205cb939c3c70ac96f22c2b50ef6e98a9d08607b7957414f791a")
set(ICU_LE_HB_PATCHES
    "${CMAKE_CURRENT_LIST_DIR}/patches/icu-le-hb/0001-fix-static-icu-build.patch")

# Git is used as a build tool, only to apply patch files ("git apply" works
# on any directory, it does not need a repository). One of the allowed
# exceptions to the "no find_package" rule: a tool, not a library.
find_package(Git REQUIRED)

# FetchContent runs PATCH_COMMAND once, right after extracting the archive,
# in the source directory. The fetched sources are therefore never edited by
# hand or by CMake code; every change is a reviewable .patch file.
#   GIT_CEILING_DIRECTORIES  stops git from discovering a repository above
#       the build tree (this project's own .git, when build/ is inside the
#       checkout). Inside a repository "git apply" silently skips files that
#       are outside its idea of the work tree or ignored.
#   --whitespace=nowarn      upstream files contain trailing whitespace.
set(_icu_le_hb_patch_command "")
foreach(_patch IN LISTS ICU_LE_HB_PATCHES)
    list(APPEND _icu_le_hb_patch_command
        COMMAND "${CMAKE_COMMAND}" -E env "GIT_CEILING_DIRECTORIES=${FETCHCONTENT_BASE_DIR}"
                "${GIT_EXECUTABLE}" apply --whitespace=nowarn "${_patch}")
endforeach()
list(POP_FRONT _icu_le_hb_patch_command)    # PATCH_COMMAND supplies the first "COMMAND"

FetchContent_Declare(icu_le_hb
    URL      "${ICU_LE_HB_URL}"
    URL_HASH "SHA256=${ICU_LE_HB_SHA256}"
    PATCH_COMMAND ${_icu_le_hb_patch_command}
    SOURCE_SUBDIR "this-directory-does-not-exist"   # download only
)
FetchContent_MakeAvailable(icu_le_hb)

# Headers. ICU's layoutex and client code include them as "layout/LETypes.h"
# (upstream installs them to <prefix>/include/icu-le-hb/layout/), but the
# archive keeps them in src/. Stage the installed layout in the build tree.
# The list is layoutinclude_HEADERS from upstream's src/Makefile.am.
set(ICU_LE_HB_INCLUDE_DIR "${CMAKE_BINARY_DIR}/icu-le-hb/include")
set(_icu_le_hb_headers
    LayoutEngine.h LEFontInstance.h LEGlyphFilter.h LEGlyphStorage.h LEInsertionList.h
    LELanguages.h LEScripts.h LESwaps.h LETypes.h loengine.h)
list(TRANSFORM _icu_le_hb_headers PREPEND "${icu_le_hb_SOURCE_DIR}/src/")
file(COPY ${_icu_le_hb_headers} DESTINATION "${ICU_LE_HB_INCLUDE_DIR}/layout")

# Sources: libicu_le_hb_la_SOURCES from upstream's src/Makefile.am.
set(_icu_le_hb_sources
    LayoutEngine.cpp LEFontInstance.cpp LEGlyphStorage.cpp LEInsertionList.cpp
    loengine.cpp ScriptAndLanguageTags.cpp)
list(TRANSFORM _icu_le_hb_sources PREPEND "${icu_le_hb_SOURCE_DIR}/src/")

if(ICU_BUILD_SHARED)
    add_library(icu-le-hb SHARED ${_icu_le_hb_sources})
    # Makes U_LAYOUT_API expand to "export" while compiling this library.
    target_compile_definitions(icu-le-hb PRIVATE U_LAYOUT_IMPLEMENTATION)
else()
    add_library(icu-le-hb STATIC ${_icu_le_hb_sources})
endif()
target_include_directories(icu-le-hb
    PUBLIC  "$<BUILD_INTERFACE:${ICU_LE_HB_INCLUDE_DIR}>"
    PRIVATE "${icu_le_hb_SOURCE_DIR}/src")
target_link_libraries(icu-le-hb PUBLIC ICU::uc harfbuzz::harfbuzz)
set_target_properties(icu-le-hb PROPERTIES
    CXX_STANDARD 17                 # required by the ICU headers
    CXX_STANDARD_REQUIRED ON
    POSITION_INDEPENDENT_CODE ON
    FOLDER "third_party")
if(MSVC)
    target_compile_options(icu-le-hb PRIVATE /utf-8 /W0)    # third-party code
else()
    target_compile_options(icu-le-hb PRIVATE -w)
endif()

add_library(icu-le-hb::icu-le-hb ALIAS icu-le-hb)

message(STATUS "icu-le-hb: ${ICU_LE_HB_VERSION} from source (source list, 1 patch)")
