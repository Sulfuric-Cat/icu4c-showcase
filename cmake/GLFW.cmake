# =============================================================================
# cmake/GLFW.cmake - GLFW built from source
# =============================================================================
#
# TARGET   glfw   (static; upstream's own target name)
#
# MECHANISM: upstream CMake through FetchContent.
#   GLFW's CMakeLists.txt only looks up things the operating system provides:
#     Threads                 all platforms
#     X11, Wayland (+ xkbcommon, wayland-scanner)   Linux
#     Cocoa / IOKit / CoreFoundation frameworks     macOS
#   These are the "platform libraries" exception of the dependency policy.
#   On Linux the development files have to be installed, for example
#     apt install xorg-dev libwayland-dev libxkbcommon-dev wayland-protocols
#   GLFW does not link OpenGL: it loads the system's GL library at run time.
# =============================================================================

include_guard(GLOBAL)
include(FetchContent)

# Releases: https://github.com/glfw/glfw/releases (SHA-256 = asset digest)
set(GLFW_VERSION "3.5.1")
set(GLFW_URL     "https://github.com/glfw/glfw/releases/download/${GLFW_VERSION}/glfw-${GLFW_VERSION}.zip")
set(GLFW_SHA256  "ea79bc5feffc254c87291980c2d0bce9acebb68c4983b79f961dcd2cb8a611a0")

set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "GLFW: examples" FORCE)
set(GLFW_BUILD_TESTS    OFF CACHE BOOL "GLFW: tests" FORCE)
set(GLFW_BUILD_DOCS     OFF CACHE BOOL "GLFW: documentation" FORCE)
set(GLFW_INSTALL        OFF CACHE BOOL "GLFW: install rules" FORCE)
set(GLFW_LIBRARY_TYPE   STATIC CACHE STRING "GLFW: library type" FORCE)

FetchContent_Declare(glfw
    URL      "${GLFW_URL}"
    URL_HASH "SHA256=${GLFW_SHA256}"
    EXCLUDE_FROM_ALL
    SYSTEM
)
FetchContent_MakeAvailable(glfw)

if(NOT TARGET glfw)
    message(FATAL_ERROR "cmake/GLFW.cmake: upstream GLFW did not define the 'glfw' target")
endif()
set_target_properties(glfw PROPERTIES FOLDER "third_party")

message(STATUS "GLFW: ${GLFW_VERSION} from source (static)")
