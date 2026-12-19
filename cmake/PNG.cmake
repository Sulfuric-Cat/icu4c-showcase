# =============================================================================
# cmake/PNG.cmake - libpng built from source
# =============================================================================
#
# TARGET   PNG::PNG   (static, links ZLIB::ZLIB)
# NEEDS    cmake/ZLIB.cmake included first
#
# MECHANISM: compiled from a source list in this file, NOT upstream CMake.
#
#   libpng's CMakeLists.txt contains  find_package(ZLIB REQUIRED).  There are
#   two ways to keep such a lookup away from the system:
#
#   (a) Redirect it: FetchContent_Declare(zlib ... OVERRIDE_FIND_PACKAGE)
#       makes find_package(ZLIB) resolve to the FetchContent copy.
#   (b) Never run the upstream script: compile the library from its source
#       list (the approach also used for ICU and FreeType + HarfBuzz).
#
#   This project sets CMAKE_DISABLE_FIND_PACKAGE_ZLIB=ON as a safety net
#   (see the top-level CMakeLists.txt). CMake evaluates that variable at the
#   very start of find_package(), BEFORE dependency providers and before the
#   FetchContent redirect of (a) (cmFindPackageCommand.cxx, FindPackage()).
#   With the safety net on,  find_package(ZLIB REQUIRED)  is therefore a hard
#   error ("A REQUIRED package cannot be disabled") even when (a) is set up.
#   The two cannot be combined, and the safety net is the stronger guarantee,
#   so this file uses (b).
#
#   libpng makes (b) easy: 15 C files, and a ready-made configuration header
#   (scripts/pnglibconf.h.prebuilt) for builds without its awk-based
#   configuration step. Upstream's own CMake falls back to that same header
#   when awk is missing.
#
# HARDWARE OPTIMIZATIONS
#   Filter routines exist for several CPUs. They are enabled where the
#   instruction set is part of the baseline (SSE2 on x86-64, NEON on ARM64)
#   and switched off explicitly everywhere else, so that no optional source
#   file is ever needed.
# =============================================================================

include_guard(GLOBAL)
include(FetchContent)

if(NOT TARGET ZLIB::ZLIB)
    message(FATAL_ERROR "cmake/PNG.cmake needs ZLIB::ZLIB; include cmake/ZLIB.cmake first")
endif()

# Releases: http://www.libpng.org/pub/png/libpng.html (files on SourceForge).
# Upstream signs the files but publishes no SHA-256 next to them; this value
# was computed from the downloaded release file.
set(PNG_VERSION "1.6.59")
set(PNG_URL     "https://downloads.sourceforge.net/project/libpng/libpng16/${PNG_VERSION}/libpng-${PNG_VERSION}.tar.xz")
set(PNG_SHA256  "d80dd2a38a37f803cb9b6ac7b14bd6e74ddc3b654780a8380bdf93523fdb4389")

FetchContent_Declare(libpng
    URL      "${PNG_URL}"
    URL_HASH "SHA256=${PNG_SHA256}"
    SOURCE_SUBDIR "this-directory-does-not-exist"   # download only, see above
)
FetchContent_MakeAvailable(libpng)

# Public headers, staged like an install: png.h, pngconf.h and the
# configuration header (the prebuilt one, under its real name).
set(PNG_INCLUDE_DIR "${CMAKE_BINARY_DIR}/png/include")
file(COPY "${libpng_SOURCE_DIR}/png.h" "${libpng_SOURCE_DIR}/pngconf.h" DESTINATION "${PNG_INCLUDE_DIR}")
configure_file("${libpng_SOURCE_DIR}/scripts/pnglibconf.h.prebuilt" "${PNG_INCLUDE_DIR}/pnglibconf.h" COPYONLY)

# The list from libpng's CMakeLists.txt ("libpng_sources").
set(_png_sources
    png.c pngerror.c pngget.c pngmem.c pngpread.c pngread.c pngrio.c pngrtran.c
    pngrutil.c pngset.c pngtrans.c pngwio.c pngwrite.c pngwtran.c pngwutil.c)

set(_png_definitions
    PNG_ARM_NEON_OPT=0 PNG_INTEL_SSE_OPT=0 PNG_MIPS_MSA_OPT=0 PNG_MIPS_MMI_OPT=0
    PNG_POWERPC_VSX_OPT=0 PNG_LOONGARCH_LSX_OPT=0 PNG_RISCV_RVV_OPT=0)

# Target architecture: MSVC-style compilers report it in
# CMAKE_C_COMPILER_ARCHITECTURE_ID. CMAKE_SYSTEM_PROCESSOR alone would be
# wrong for "Visual Studio ... -A ARM64" on an x64 host (it stays AMD64).
set(_png_processor "${CMAKE_SYSTEM_PROCESSOR}")
if(CMAKE_C_COMPILER_ARCHITECTURE_ID)
    set(_png_processor "${CMAKE_C_COMPILER_ARCHITECTURE_ID}")
endif()
string(TOLOWER "${_png_processor}" _png_processor)
if(_png_processor MATCHES "^(amd64|x86_64|x64)$")
    list(APPEND _png_sources intel/intel_init.c intel/filter_sse2_intrinsics.c)
    list(REMOVE_ITEM _png_definitions PNG_INTEL_SSE_OPT=0)
    list(APPEND _png_definitions PNG_INTEL_SSE_OPT=1)
elseif(_png_processor MATCHES "^(arm64|aarch64)$")
    list(APPEND _png_sources arm/arm_init.c arm/filter_neon_intrinsics.c arm/palette_neon_intrinsics.c)
    list(REMOVE_ITEM _png_definitions PNG_ARM_NEON_OPT=0)
    list(APPEND _png_definitions PNG_ARM_NEON_OPT=2)    # 2 = always on, no run-time check
endif()
list(TRANSFORM _png_sources PREPEND "${libpng_SOURCE_DIR}/")

add_library(png STATIC ${_png_sources})
target_include_directories(png
    PUBLIC  "$<BUILD_INTERFACE:${PNG_INCLUDE_DIR}>"
    PRIVATE "${libpng_SOURCE_DIR}")
target_compile_definitions(png PRIVATE ${_png_definitions})
target_link_libraries(png PUBLIC ZLIB::ZLIB)
if(UNIX AND NOT APPLE)
    target_link_libraries(png PUBLIC m)
endif()
set_target_properties(png PROPERTIES
    C_STANDARD 99
    POSITION_INDEPENDENT_CODE ON
    FOLDER "third_party")
if(MSVC)
    target_compile_definitions(png PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_compile_options(png PRIVATE /W0)     # third-party code
else()
    target_compile_options(png PRIVATE -w)
endif()

add_library(PNG::PNG ALIAS png)

message(STATUS "libpng: ${PNG_VERSION} from source (static, source list)")
