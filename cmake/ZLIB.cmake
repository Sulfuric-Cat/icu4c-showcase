# =============================================================================
# cmake/ZLIB.cmake - zlib built from source
# =============================================================================
#
# TARGET   ZLIB::ZLIB   (static)
#
# MECHANISM: upstream CMake through FetchContent.
#   zlib's own CMakeLists.txt does not look up any third-party package, so it
#   can simply be added with add_subdirectory() (which is what
#   FetchContent_MakeAvailable does). Nothing from the system can be picked
#   up. Compare cmake/PNG.cmake, where upstream calls find_package(ZLIB) and
#   the library is therefore compiled from a source list instead.
#
# STATIC ONLY
#   zlib is only used by libpng and FreeType here, and FreeType is always
#   static (see cmake/FreeTypeHarfBuzz.cmake), so its private dependencies
#   are static as well: nothing extra to deploy.
#
#   Upstream names the targets by library type: "zlib" + ZLIB::ZLIB for the
#   shared library and "zlibstatic" + ZLIB::ZLIBSTATIC for the static one.
#   With the shared library turned off, ZLIB::ZLIB does not exist, so this
#   file defines it as an alias of the static target. That matches the name
#   CMake's FindZLIB module uses, which is what consumers expect.
# =============================================================================

include_guard(GLOBAL)
include(FetchContent)

# Releases: https://github.com/madler/zlib/releases (SHA-256 = asset digest)
set(ZLIB_VERSION "1.4")
set(ZLIB_URL     "https://github.com/madler/zlib/releases/download/v${ZLIB_VERSION}/zlib-${ZLIB_VERSION}.tar.gz")
set(ZLIB_SHA256  "02dd159783677a749c04adbdd02b55b8a2bcc7e054f51b76b549199a916ad584")

# Upstream options (cache variables, so they must be set before the
# subdirectory is added).
set(ZLIB_BUILD_SHARED  OFF CACHE BOOL "zlib: shared library (off: see cmake/ZLIB.cmake)" FORCE)
set(ZLIB_BUILD_STATIC  ON  CACHE BOOL "zlib: static library" FORCE)
set(ZLIB_BUILD_TESTING OFF CACHE BOOL "zlib: examples/tests" FORCE)
set(ZLIB_INSTALL       OFF CACHE BOOL "zlib: install rules" FORCE)

# EXCLUDE_FROM_ALL: build only what something links.  SYSTEM: treat its
# headers as system headers (no warnings from them in our code).
FetchContent_Declare(zlib
    URL      "${ZLIB_URL}"
    URL_HASH "SHA256=${ZLIB_SHA256}"
    EXCLUDE_FROM_ALL
    SYSTEM
)
FetchContent_MakeAvailable(zlib)

if(NOT TARGET zlibstatic)
    message(FATAL_ERROR "cmake/ZLIB.cmake: upstream zlib did not define the 'zlibstatic' target")
endif()
set_target_properties(zlibstatic PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    FOLDER "third_party")
if(NOT TARGET ZLIB::ZLIB)
    add_library(ZLIB::ZLIB ALIAS zlibstatic)
endif()

message(STATUS "zlib: ${ZLIB_VERSION} from source (static)")
