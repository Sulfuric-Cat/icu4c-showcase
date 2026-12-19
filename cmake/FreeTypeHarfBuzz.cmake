# =============================================================================
# cmake/FreeTypeHarfBuzz.cmake - FreeType AND HarfBuzz, built from source,
#                                each with the other enabled
# =============================================================================
#
# TARGETS
#   Freetype::Freetype   FreeType  (static; zlib, libpng and HarfBuzz enabled)
#   harfbuzz::harfbuzz   HarfBuzz  (static; hb-ft enabled)
#   harfbuzz::icu        hb-icu    (static; links harfbuzz::harfbuzz + ICU::uc)
# VARIABLES
#   FREETYPE_VERSION, HARFBUZZ_VERSION, HARFBUZZ_UNICODE_VERSION
# NEEDS
#   ZLIB::ZLIB, PNG::PNG, ICU::uc  (cmake/ZLIB.cmake, PNG.cmake, ICU.cmake)
#
# -----------------------------------------------------------------------------
# WHY THIS ONE FILE DEFINES TWO DEPENDENCIES
# -----------------------------------------------------------------------------
# Every other file in cmake/ defines exactly one dependency. FreeType and
# HarfBuzz are the exception because they depend on each other:
#
#   FreeType -> HarfBuzz   FreeType's auto-hinter uses HarfBuzz to find out
#                          which glyphs belong to which script in OpenType
#                          fonts (complex-script coverage), so that glyphs
#                          reached only through GSUB get hinted consistently.
#   HarfBuzz -> FreeType   HarfBuzz's hb-ft integration (hb_ft_font_create
#                          and friends) reads glyph metrics through FreeType.
#
# Neither can be described without naming the other, so they are one unit.
#
# HOW LINUX DISTRIBUTIONS SOLVE THE CYCLE (shared libraries)
#   A shared library must be linked, and linking needs the other library to
#   exist already. Distributions therefore bootstrap in three steps:
#     1. build FreeType WITHOUT HarfBuzz
#     2. build HarfBuzz against that FreeType
#     3. build FreeType AGAIN, now with HarfBuzz
#   and install the result of 2 and 3. (FreeType 2.14 added a fourth way:
#   dlopen() libharfbuzz at run time. That is deliberately NOT used here,
#   see FT_CONFIG_OPTION_USE_HARFBUZZ_DYNAMIC below.)
#
# HOW THIS FILE SOLVES IT
#   Static libraries are not linked; an archive is just a bag of object
#   files, and the cycle only has to be resolved when the final executable is
#   linked. CMake explicitly supports cyclic dependencies between STATIC
#   libraries: it repeats the libraries on the link line as needed. So both
#   libraries are built as STATIC, each with the other enabled, in one pass:
#
#     freetype  --(link interface)-->  harfbuzz
#     harfbuzz  --(link interface)-->  freetype
#
#   No bootstrap FreeType exists at any point, so there is nothing that
#   could accidentally end up in the final executable.
#
# WHY SOURCE LISTS INSTEAD OF add_subdirectory()
#   Both upstream build scripts look for the other library at configure time
#   (FreeType: find_package(HarfBuzz); HarfBuzz: find_package(Freetype) /
#   pkg-config). A configure-time lookup cannot work for a cycle - whichever
#   project is configured first cannot find a target that does not exist yet -
#   and the dependency policy of this repository forbids find_package for
#   third-party libraries anyway. Both projects make a source-list build
#   easy:
#     FreeType   documents it (docs/INSTALL.ANY): one .c file per module, all
#                options are plain preprocessor macros.
#     HarfBuzz   ships src/harfbuzz.cc, an "amalgamated" file that includes
#                the whole library; features are HAVE_* macros.
#
# WHY ALWAYS STATIC, EVEN WHEN BUILD_SHARED_LIBS IS ON
#   A shared FreeType would have to be linked against HarfBuzz and a shared
#   HarfBuzz against FreeType: exactly the cycle above, which for shared
#   libraries needs the three-step bootstrap. Keeping the pair static is the
#   only way to do it in one pass. Both are compiled as position-independent
#   code, so they can still be linked INTO a shared library or plugin.
#
# FREETYPE FEATURES
#   zlib      on   gzip-compressed fonts (system zlib = our ZLIB::ZLIB instead
#                  of FreeType's bundled copy)
#   libpng    on   needed for color bitmap emoji: Noto Color Emoji stores its
#                  glyphs as PNG images in the CBDT table
#   HarfBuzz  on   see above
#   bzip2     off  only needed for bzip2-compressed PCF bitmap fonts
#   brotli    off  only needed for WOFF2 web fonts
#   Neither kind of font is used here, and each would be one more dependency.
# =============================================================================

include_guard(GLOBAL)
include(FetchContent)

foreach(_required IN ITEMS ZLIB::ZLIB PNG::PNG ICU::uc)
    if(NOT TARGET ${_required})
        message(FATAL_ERROR "cmake/FreeTypeHarfBuzz.cmake needs ${_required}; include its .cmake file first")
    endif()
endforeach()

# -----------------------------------------------------------------------------
# Pinned versions
# -----------------------------------------------------------------------------
# FreeType: https://download.savannah.gnu.org/releases/freetype/ (mirrored on
# SourceForge). Upstream publishes GPG signatures, not SHA-256 sums; the value
# below was computed from the release file (both mirrors are identical).
set(FREETYPE_VERSION "2.15.0")
set(FREETYPE_URLS
    "https://download.savannah.gnu.org/releases/freetype/freetype-${FREETYPE_VERSION}.tar.xz"
    "https://downloads.sourceforge.net/project/freetype/freetype2/${FREETYPE_VERSION}/freetype-${FREETYPE_VERSION}.tar.xz")
set(FREETYPE_SHA256 "93cd47eb719c325107f2d3cf087d06299e944c3b48a40b55537302304dea1dd5")

# HarfBuzz: https://github.com/harfbuzz/harfbuzz/releases (SHA-256 = asset digest)
set(HARFBUZZ_VERSION "15.2.0")
set(HARFBUZZ_URL     "https://github.com/harfbuzz/harfbuzz/releases/download/${HARFBUZZ_VERSION}/harfbuzz-${HARFBUZZ_VERSION}.tar.xz")
set(HARFBUZZ_SHA256  "e2ec49090744383cdbe7df808c1cedaafba06a97be8dc4211fe546ba585f12cb")

option(HARFBUZZ_UNITY_BUILD
    "Compile HarfBuzz as one translation unit (src/harfbuzz.cc). OFF compiles the files it includes one by one: slower, but needs far less memory per compiler process."
    ON)

FetchContent_Declare(freetype
    URL      ${FREETYPE_URLS}
    URL_HASH "SHA256=${FREETYPE_SHA256}"
    SOURCE_SUBDIR "this-directory-does-not-exist"   # download only
)
FetchContent_Declare(harfbuzz
    URL      "${HARFBUZZ_URL}"
    URL_HASH "SHA256=${HARFBUZZ_SHA256}"
    SOURCE_SUBDIR "this-directory-does-not-exist"   # download only
)
FetchContent_MakeAvailable(freetype harfbuzz)

# =============================================================================
# FreeType
# =============================================================================
# The module list is the one FreeType's own CMakeLists.txt uses (BASE_SRCS),
# which follows docs/INSTALL.ANY: src/base/ftbase.c and friends are the core,
# then one "wrapper" .c file per module (truetype.c includes all of
# src/truetype/*.c, and so on). The set of modules must match
# include/freetype/config/ftmodule.h, which is used unmodified.
set(_freetype_sources
    src/autofit/autofit.c
    src/base/ftbase.c
    src/base/ftbbox.c
    src/base/ftbdf.c
    src/base/ftbitmap.c
    src/base/ftcid.c
    src/base/ftfstype.c
    src/base/ftgasp.c
    src/base/ftglyph.c
    src/base/ftgxval.c
    src/base/ftinit.c
    src/base/ftmm.c
    src/base/ftotval.c
    src/base/ftpatent.c
    src/base/ftpfr.c
    src/base/ftstroke.c
    src/base/ftsynth.c
    src/base/fttype1.c
    src/base/ftwinfnt.c
    src/bdf/bdf.c
    src/bzip2/ftbzip2.c         # compiles to nothing without FT_CONFIG_OPTION_USE_BZIP2
    src/cache/ftcache.c
    src/cff/cff.c
    src/cid/type1cid.c
    src/gzip/ftgzip.c
    src/hvf/hvf.c               # Apple HVF driver; a stub without FT_CONFIG_OPTION_HVF
    src/lzw/ftlzw.c
    src/pcf/pcf.c
    src/pfr/pfr.c
    src/psaux/psaux.c
    src/pshinter/pshinter.c
    src/psnames/psnames.c
    src/raster/raster.c
    src/sdf/sdf.c
    src/sfnt/sfnt.c
    src/smooth/smooth.c
    src/svg/svg.c
    src/truetype/truetype.c
    src/type1/type1.c
    src/type42/type42.c
    src/winfonts/winfnt.c
)
# Platform-specific file access and debug output, as upstream selects them.
if(WIN32)
    list(APPEND _freetype_sources builds/windows/ftsystem.c builds/windows/ftdebug.c)
elseif(UNIX)
    list(APPEND _freetype_sources builds/unix/ftsystem.c src/base/ftdebug.c)   # mmap-based
else()
    list(APPEND _freetype_sources src/base/ftsystem.c src/base/ftdebug.c)      # stdio-based
endif()
list(TRANSFORM _freetype_sources PREPEND "${freetype_SOURCE_DIR}/")

add_library(freetype STATIC ${_freetype_sources})
target_include_directories(freetype PUBLIC "$<BUILD_INTERFACE:${freetype_SOURCE_DIR}/include>")
target_compile_definitions(freetype PRIVATE
    FT2_BUILD_LIBRARY                   # required when compiling FreeType itself
    # The options below are commented-out #defines in
    # include/freetype/config/ftoption.h. Upstream's CMake rewrites that
    # header; defining the macros on the command line has the same effect
    # without touching the fetched sources. They only affect FreeType's own
    # .c files, so they are PRIVATE.
    FT_CONFIG_OPTION_SYSTEM_ZLIB        # use ZLIB::ZLIB, not the bundled copy
    FT_CONFIG_OPTION_USE_PNG            # PNG-compressed color bitmaps (emoji)
    FT_CONFIG_OPTION_USE_HARFBUZZ       # auto-hinter uses HarfBuzz
    # FT_CONFIG_OPTION_USE_HARFBUZZ_DYNAMIC is NOT defined. It would make
    # FreeType dlopen()/LoadLibrary() "libharfbuzz" at run time, i.e. pick up
    # whatever HarfBuzz the system has. HarfBuzz is linked statically instead.
)
if(WIN32)
    target_compile_definitions(freetype PRIVATE _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS)
elseif(UNIX)
    # builds/unix/ftsystem.c expects these from a configure-generated
    # ftconfig.h; every Unix we build on has both headers.
    target_compile_definitions(freetype PRIVATE HAVE_UNISTD_H HAVE_FCNTL_H)
endif()
set_target_properties(freetype PROPERTIES
    C_STANDARD 99
    C_VISIBILITY_PRESET hidden
    POSITION_INDEPENDENT_CODE ON
    FOLDER "third_party")
if(MSVC)
    target_compile_options(freetype PRIVATE /W0)    # third-party code
else()
    target_compile_options(freetype PRIVATE -w)
endif()

# =============================================================================
# HarfBuzz
# =============================================================================
# Public headers are the *.h files in src/ (private ones are *.hh). They are
# staged so that consumers do not get HarfBuzz's whole source directory on
# their include path.
set(HARFBUZZ_INCLUDE_DIR "${CMAKE_BINARY_DIR}/harfbuzz/include")
file(GLOB _harfbuzz_public_headers "${harfbuzz_SOURCE_DIR}/src/hb*.h")
file(COPY ${_harfbuzz_public_headers} DESTINATION "${HARFBUZZ_INCLUDE_DIR}")

if(HARFBUZZ_UNITY_BUILD)
    # src/harfbuzz.cc #includes every source file of the library. Features
    # are selected by the HAVE_* macros below; files of disabled features
    # compile to nothing.
    set(_harfbuzz_sources "${harfbuzz_SOURCE_DIR}/src/harfbuzz.cc")
else()
    # Same set of files, taken from the #include lines of harfbuzz.cc so the
    # list can never go out of date.
    file(STRINGS "${harfbuzz_SOURCE_DIR}/src/harfbuzz.cc" _harfbuzz_includes REGEX "^#include \"[^\"]+\\.cc\"")
    set(_harfbuzz_sources "")
    foreach(_line IN LISTS _harfbuzz_includes)
        string(REGEX REPLACE "^#include \"([^\"]+)\".*$" "\\1" _file "${_line}")
        list(APPEND _harfbuzz_sources "${harfbuzz_SOURCE_DIR}/src/${_file}")
    endforeach()
endif()

# _harfbuzz_setup_target(<target>): settings for HarfBuzz's own sources,
# following HarfBuzz's meson.build.
function(_harfbuzz_setup_target target)
    set_target_properties(${target} PROPERTIES
        CXX_STANDARD 17             # HarfBuzz needs C++11; hb-icu.cc includes ICU headers, which need C++17
        CXX_STANDARD_REQUIRED ON
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
        POSITION_INDEPENDENT_CODE ON
        FOLDER "third_party")
    target_include_directories(${target} PRIVATE "${harfbuzz_SOURCE_DIR}/src")
    if(MSVC)
        # /bigobj: harfbuzz.cc exceeds the default COFF section limit.
        target_compile_options(${target} PRIVATE /bigobj /utf-8 /W0)
        target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS)
    else()
        # HarfBuzz uses neither exceptions nor RTTI.
        target_compile_options(${target} PRIVATE -fno-exceptions -fno-rtti -fno-threadsafe-statics -w)
        target_compile_definitions(${target} PRIVATE
            HAVE_PTHREAD=1 HAVE_UNISTD_H=1 HAVE_SYS_MMAN_H=1
            HAVE_MMAP=1 HAVE_MPROTECT=1 HAVE_SYSCONF=1 HAVE_GETPAGESIZE=1 HAVE_ATEXIT=1 HAVE_ISATTY=1)
    endif()
endfunction()

add_library(harfbuzz STATIC ${_harfbuzz_sources})
_harfbuzz_setup_target(harfbuzz)
target_include_directories(harfbuzz PUBLIC "$<BUILD_INTERFACE:${HARFBUZZ_INCLUDE_DIR}>")
target_compile_definitions(harfbuzz PRIVATE
    HAVE_FREETYPE=1
    # What meson's function checks would find in FreeType 2.15:
    HAVE_FT_GET_VAR_BLEND_COORDINATES=1
    HAVE_FT_SET_VAR_BLEND_COORDINATES=1
    HAVE_FT_DONE_MM_VAR=1
    HAVE_FT_GET_TRANSFORM=1
    # Not defined on purpose: HAVE_GLIB, HAVE_GRAPHITE2, HAVE_CORETEXT,
    # HAVE_DIRECTWRITE, HAVE_UNISCRIBE, HAVE_GDI. HarfBuzz's own OpenType
    # shaper and built-in Unicode tables are all this project uses, and
    # platform shapers would give different results per platform.
)
if(NOT WIN32)
    find_package(Threads REQUIRED)      # platform library (pthread)
    target_link_libraries(harfbuzz PUBLIC Threads::Threads)
endif()

# hb-icu: Unicode callbacks backed by ICU (hb_icu_get_unicode_funcs) and the
# UScriptCode <-> hb_script_t conversions. Upstream builds it as a separate
# library (libharfbuzz-icu) so that plain HarfBuzz does not depend on ICU.
add_library(harfbuzz-icu STATIC "${harfbuzz_SOURCE_DIR}/src/hb-icu.cc")
_harfbuzz_setup_target(harfbuzz-icu)
target_compile_definitions(harfbuzz-icu PRIVATE HAVE_ICU=1)
target_link_libraries(harfbuzz-icu PUBLIC harfbuzz ICU::uc)

# =============================================================================
# The cycle
# =============================================================================
# FreeType uses HarfBuzz, zlib and libpng only inside its .c files -> PRIVATE.
# (For a static library PRIVATE dependencies still appear on the consumer's
# link line; only the include directories and definitions stay private.)
# HarfBuzz's public header hb-ft.h includes FreeType headers -> PUBLIC.
target_link_libraries(freetype PRIVATE harfbuzz ZLIB::ZLIB PNG::PNG)
target_link_libraries(harfbuzz PUBLIC  freetype)

add_library(Freetype::Freetype ALIAS freetype)
add_library(harfbuzz::harfbuzz ALIAS harfbuzz)
add_library(harfbuzz::icu      ALIAS harfbuzz-icu)

# HARFBUZZ_UNICODE_VERSION: the Unicode version of HarfBuzz's built-in
# character tables. HarfBuzz has no API for it; the generated table file says
# it in a comment ("... on file with this description: Unicode 18.0.0").
set(HARFBUZZ_UNICODE_VERSION "unknown")
file(STRINGS "${harfbuzz_SOURCE_DIR}/src/hb-ucd-table.hh" _harfbuzz_ucd_line REGEX "Unicode [0-9]+\\.[0-9]+" LIMIT_COUNT 1)
if(_harfbuzz_ucd_line MATCHES "Unicode ([0-9]+\\.[0-9]+(\\.[0-9]+)?)")
    set(HARFBUZZ_UNICODE_VERSION "${CMAKE_MATCH_1}")
endif()

message(STATUS "FreeType: ${FREETYPE_VERSION} from source (static; zlib, libpng, HarfBuzz)")
message(STATUS "HarfBuzz: ${HARFBUZZ_VERSION} from source (static; FreeType, ICU; built-in tables: Unicode ${HARFBUZZ_UNICODE_VERSION})")
