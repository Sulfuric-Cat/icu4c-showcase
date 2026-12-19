# =============================================================================
# cmake/ICULayoutEx.cmake - ICU's Paragraph Layout library (layoutex)
# =============================================================================
#
# TARGET   ICU::lx
# NEEDS    cmake/ICU.cmake and cmake/IcuLeHb.cmake included first
#
# WHAT IT IS
#   layoutex is part of the ICU source release (source/layoutex) but not of
#   a default ICU build: it is only built with --enable-layoutex, because it
#   needs the LayoutEngine API that now lives outside ICU in icu-le-hb.
#   It provides icu::ParagraphLayout: BiDi + script + font runs in, visual
#   lines of positioned glyph runs out.
#
# WHY A SEPARATE FILE, INCLUDED LAST
#   The dependency chain is
#       ICU (uc, i18n) -> HarfBuzz (hb-icu) -> icu-le-hb -> layoutex
#   so layoutex can only be defined after icu-le-hb, while cmake/ICU.cmake
#   must stay free of anything that comes after it. This file therefore
#   builds on what ICU.cmake left behind: ICU_SOURCE_DIR (the fetched
#   sources), ICU_INCLUDE_DIR (staged headers) and its two helper functions
#   _icu_read_sources() and _icu_setup_target().
#
# NOTE
#   ParagraphLayout.cpp includes two private headers from ICU's common
#   library (usc_impl.h for script runs, cstring.h), so source/common is a
#   PRIVATE include directory of this target only.
# =============================================================================

include_guard(GLOBAL)

if(NOT TARGET ICU::uc OR NOT DEFINED ICU_SOURCE_DIR)
    message(FATAL_ERROR "cmake/ICULayoutEx.cmake needs cmake/ICU.cmake included first")
endif()
if(NOT TARGET icu-le-hb::icu-le-hb)
    message(FATAL_ERROR "cmake/ICULayoutEx.cmake needs cmake/IcuLeHb.cmake included first")
endif()

# Public headers: layout/ParagraphLayout.h, RunArrays.h, playout.h, plruns.h,
# staged next to ICU's unicode/ directory.
file(COPY "${ICU_SOURCE_DIR}/layoutex/layout"
     DESTINATION "${ICU_INCLUDE_DIR}"
     FILES_MATCHING PATTERN "*.h")

_icu_read_sources(_icu_layoutex_sources "${ICU_SOURCE_DIR}/layoutex")

if(ICU_BUILD_SHARED)
    add_library(iculx SHARED ${_icu_layoutex_sources})
else()
    add_library(iculx STATIC ${_icu_layoutex_sources})
endif()
_icu_setup_target(iculx)
target_compile_definitions(iculx PRIVATE U_LAYOUTEX_IMPLEMENTATION)
target_include_directories(iculx
    PRIVATE "${ICU_SOURCE_DIR}/layoutex" "${ICU_SOURCE_DIR}/common"
    PUBLIC  "$<BUILD_INTERFACE:${ICU_INCLUDE_DIR}>")
target_link_libraries(iculx PUBLIC icu-le-hb::icu-le-hb ICU::uc)

add_library(ICU::lx ALIAS iculx)

message(STATUS "ICU layoutex: ${ICU_VERSION} from source (ParagraphLayout, on icu-le-hb)")
