# =============================================================================
# cmake/Python.cmake - a private, pinned CPython for build-time scripts
# =============================================================================
#
# WHAT THIS FILE DOES
#   Downloads a portable CPython ("python-build-standalone", published by
#   Astral) into the build tree at configure time and makes it the ONLY Python
#   this build ever runs. The system Python (python.org installer, Microsoft
#   Store stub, Homebrew, distro package, an activated venv or conda env ...)
#   is never looked for and never used.
#
# WHY
#   Some dependencies need Python as a build tool (here: glad2 generates the
#   OpenGL loader with a Python script). "Whatever python is on PATH" makes
#   the build depend on the machine: a different version, missing modules, or
#   modules of a different version in the user's site-packages. A pinned
#   interpreter with pinned, hash-checked modules gives the same result
#   everywhere, the same way FetchContent + URL_HASH does for C/C++ sources.
#
# HOW TO REUSE IT IN ANOTHER PROJECT
#   1. Copy this file and python-requirements.txt (list your own modules).
#   2. include() it BEFORE any dependency that might look for Python.
#   3. Run scripts with   ${ICU_SHOWCASE_PYTHON} -I your_script.py   or use
#      the imported target  icu_showcase::python  in add_custom_command().
#   4. After including third-party CMake code that may call
#      find_package(Python...), call icu_showcase_assert_private_python().
#   Rename the ICU_SHOWCASE_ / icu_showcase_ prefix if you like; nothing else
#   in this file is specific to this project.
#
# WHAT IT PROVIDES
#   ICU_SHOWCASE_PYTHON              cache variable: absolute path of the
#                                    downloaded interpreter
#   ICU_SHOWCASE_PYTHON_ROOT         its installation prefix (build tree)
#   icu_showcase::python             imported executable target
#   Python_EXECUTABLE, Python3_EXECUTABLE, PYTHON_EXECUTABLE
#                                    cache variables forced to that
#                                    interpreter (see "PRE-SEEDING" below)
#   icu_showcase_python_add_path()   make a directory importable (see below)
#   icu_showcase_assert_private_python()
#                                    FATAL_ERROR if anything resolved another
#                                    Python
#
# IMPORTANT: ALWAYS PASS -I
#   -I is CPython's "isolated mode". It ignores PYTHONPATH, PYTHONHOME and
#   every other PYTHON* environment variable, does not add the script's or the
#   current directory to sys.path, and does not load the per-user
#   site-packages directory. Without it, modules from the developer's own
#   environment can leak into the build even though the interpreter is ours.
#   CMake cannot bake a flag into an executable path, so every command line
#   in this repository spells it out:  ${ICU_SHOWCASE_PYTHON} -I ...
#
# HOST, NOT TARGET
#   The interpreter runs on the machine that does the build, so the archive is
#   chosen from CMAKE_HOST_SYSTEM_NAME / CMAKE_HOST_SYSTEM_PROCESSOR. Using
#   CMAKE_SYSTEM_PROCESSOR would download an ARM64 Python when cross-building
#   for ARM64 on an x64 machine (the windows-vs2026-clangcl-arm64 preset),
#   and that could not run.
#
# NO VENV
#   A virtual environment exists to keep packages out of a shared interpreter.
#   This interpreter is private to one build tree, so modules are installed
#   straight into it.
# =============================================================================

include_guard(GLOBAL)
include(FetchContent)

# -----------------------------------------------------------------------------
# Pinned version and hashes
# -----------------------------------------------------------------------------
# Releases: https://github.com/astral-sh/python-build-standalone/releases
# File name: cpython-<version>+<release>-<triple>-install_only_stripped.tar.gz
#   install_only          = a normal relocatable install (bin/, lib/, pip);
#                           no build artifacts, no test suite
#   _stripped             = debug symbols removed (smaller download)
# The SHA-256 values are the "digest" GitHub shows next to each release asset
# (also listed in the release's SHA256SUMS file).
set(ICU_SHOWCASE_PYTHON_VERSION "3.14.11")
set(ICU_SHOWCASE_PYTHON_RELEASE "20261215")

set(_python_sha256_x86_64-pc-windows-msvc    "2f672c11688b2da2978d8cdad544ae6b8260e015a913f0890b57855da0d7a69d")
set(_python_sha256_aarch64-pc-windows-msvc   "4293429d2be4d04c44dfa43310d4e58a96a4c15e57209285837b92fdf5bc04a6")
set(_python_sha256_x86_64-unknown-linux-gnu  "af8720bd1e0d71d84f3da6cbf0d8ac93fc1bc381e868f173c880a3f134bd0b19")
set(_python_sha256_aarch64-unknown-linux-gnu "0d5e1d3b73331d78d11d2d8653f20fb6efb1ac2fac62845cd7fdd87dc2da2758")
set(_python_sha256_x86_64-apple-darwin       "9e108fdb39f20ebcd1e618c3ece8d34e9b98731429e5f81729c867e94604b191")
set(_python_sha256_aarch64-apple-darwin      "31560ea435133f1f81691492e56a84471e618ce242a835eb87e24c79c57c993c")

# Modules to install into the private interpreter (pinned with hashes).
set(ICU_SHOWCASE_PYTHON_REQUIREMENTS "${CMAKE_CURRENT_LIST_DIR}/python-requirements.txt"
    CACHE FILEPATH "pip requirements file (with --hash entries) for the private build-time Python")

# -----------------------------------------------------------------------------
# Pick the archive for the build HOST
# -----------------------------------------------------------------------------
# CMAKE_HOST_SYSTEM_PROCESSOR spellings: Windows reports AMD64 / ARM64, Linux
# x86_64 / aarch64, macOS x86_64 / arm64.
string(TOLOWER "${CMAKE_HOST_SYSTEM_PROCESSOR}" _python_host_cpu)
if(_python_host_cpu MATCHES "^(amd64|x86_64|x64)$")
    set(_python_arch "x86_64")
elseif(_python_host_cpu MATCHES "^(arm64|aarch64)$")
    set(_python_arch "aarch64")
else()
    message(FATAL_ERROR
        "cmake/Python.cmake: no portable CPython is pinned for host processor "
        "'${CMAKE_HOST_SYSTEM_PROCESSOR}'. Add its triple and SHA-256 at the top of this file.")
endif()

if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows")
    set(_python_triple "${_python_arch}-pc-windows-msvc")
elseif(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
    set(_python_triple "${_python_arch}-unknown-linux-gnu")
elseif(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
    set(_python_triple "${_python_arch}-apple-darwin")
else()
    message(FATAL_ERROR
        "cmake/Python.cmake: no portable CPython is pinned for host system "
        "'${CMAKE_HOST_SYSTEM_NAME}'. Add its triple and SHA-256 at the top of this file.")
endif()

if(NOT DEFINED _python_sha256_${_python_triple})
    message(FATAL_ERROR "cmake/Python.cmake: no SHA-256 pinned for ${_python_triple}.")
endif()

set(_python_archive
    "cpython-${ICU_SHOWCASE_PYTHON_VERSION}+${ICU_SHOWCASE_PYTHON_RELEASE}-${_python_triple}-install_only_stripped.tar.gz")
# '+' must be percent-encoded in the URL path.
string(REPLACE "+" "%2B" _python_archive_url "${_python_archive}")

# -----------------------------------------------------------------------------
# Download + extract inside the build tree
# -----------------------------------------------------------------------------
# FetchContent verifies URL_HASH before extracting and caches the result, so
# this costs nothing on later configure runs.
#
# SOURCE_SUBDIR names a directory that does not exist. That is the documented
# way to tell FetchContent_MakeAvailable() "download and extract only, do not
# add_subdirectory()": it only calls add_subdirectory() if a CMakeLists.txt
# exists there.
FetchContent_Declare(icu_showcase_python
    URL "https://github.com/astral-sh/python-build-standalone/releases/download/${ICU_SHOWCASE_PYTHON_RELEASE}/${_python_archive_url}"
    URL_HASH "SHA256=${_python_sha256_${_python_triple}}"
    DOWNLOAD_NAME "${_python_archive}"
    SOURCE_SUBDIR "this-directory-does-not-exist"
)
FetchContent_MakeAvailable(icu_showcase_python)

# The archive has one top-level directory ("python/"), which CMake strips, so
# the install prefix is the FetchContent source directory itself.
set(_python_root "${icu_showcase_python_SOURCE_DIR}")
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows")
    set(_python_exe "${_python_root}/python.exe")
else()
    set(_python_exe "${_python_root}/bin/python3")
endif()
if(NOT EXISTS "${_python_exe}")
    message(FATAL_ERROR "cmake/Python.cmake: expected interpreter not found at ${_python_exe}")
endif()

set(ICU_SHOWCASE_PYTHON "${_python_exe}" CACHE FILEPATH
    "Private build-time Python interpreter (downloaded by cmake/Python.cmake). Always run it with -I." FORCE)
set(ICU_SHOWCASE_PYTHON_ROOT "${_python_root}" CACHE PATH
    "Install prefix of the private build-time Python" FORCE)

# -----------------------------------------------------------------------------
# PRE-SEEDING: make every find module resolve to our interpreter
# -----------------------------------------------------------------------------
# Upstream CMake scripts find Python in one of three ways:
#   find_package(Python  COMPONENTS Interpreter)  -> honours Python_EXECUTABLE
#   find_package(Python3 COMPONENTS Interpreter)  -> honours Python3_EXECUTABLE
#   find_package(PythonInterp)  (removed, CMP0148) -> honoured PYTHON_EXECUTABLE
# When the corresponding variable is already set, the module validates that
# exact interpreter and does not search PATH, the registry, pyenv, etc.
# FORCE matters: a stale cache entry from an earlier configure must not win.
set(Python_EXECUTABLE  "${ICU_SHOWCASE_PYTHON}" CACHE FILEPATH "Forced to the private interpreter (cmake/Python.cmake)" FORCE)
set(Python3_EXECUTABLE "${ICU_SHOWCASE_PYTHON}" CACHE FILEPATH "Forced to the private interpreter (cmake/Python.cmake)" FORCE)
set(PYTHON_EXECUTABLE  "${ICU_SHOWCASE_PYTHON}" CACHE FILEPATH "Forced to the private interpreter (cmake/Python.cmake)" FORCE)
# Belt and braces for the search these modules would do if a script cleared
# the variables above: never consult the Windows registry or virtual envs.
set(Python_FIND_REGISTRY   NEVER)
set(Python3_FIND_REGISTRY  NEVER)
set(Python_FIND_VIRTUALENV  STANDARD)
set(Python3_FIND_VIRTUALENV STANDARD)

# Imported executable, for use as a COMMAND in add_custom_command():
#   COMMAND icu_showcase::python -I ${CMAKE_CURRENT_SOURCE_DIR}/tool.py
if(NOT TARGET icu_showcase::python)
    add_executable(icu_showcase::python IMPORTED GLOBAL)
    set_target_properties(icu_showcase::python PROPERTIES IMPORTED_LOCATION "${ICU_SHOWCASE_PYTHON}")
endif()

# -----------------------------------------------------------------------------
# Smoke test: the interpreter runs, and it is the version we pinned
# -----------------------------------------------------------------------------
execute_process(
    COMMAND "${ICU_SHOWCASE_PYTHON}" -I -c "import sys; print('.'.join(map(str, sys.version_info[:3])))"
    OUTPUT_VARIABLE _python_reported_version
    OUTPUT_STRIP_TRAILING_WHITESPACE
    RESULT_VARIABLE _python_result
)
if(NOT _python_result EQUAL 0 OR NOT _python_reported_version STREQUAL ICU_SHOWCASE_PYTHON_VERSION)
    message(FATAL_ERROR
        "cmake/Python.cmake: ${ICU_SHOWCASE_PYTHON} did not run or reported version "
        "'${_python_reported_version}' (expected ${ICU_SHOWCASE_PYTHON_VERSION}, exit code ${_python_result}).")
endif()

# -----------------------------------------------------------------------------
# Install the pinned modules (once per requirements file content)
# -----------------------------------------------------------------------------
#   --require-hashes   every requirement, including transitive ones, must be
#                      listed with a matching --hash; anything else is refused
#   --only-binary :all:  wheels only: never run a package's setup code and
#                      never need a compiler for a build tool
#   --no-deps is NOT used: pip resolves normally, and --require-hashes makes
#                      the resolution fail if the file forgot a dependency
# A stamp file holding the requirements file's hash skips pip (and the network)
# when nothing changed.
if(EXISTS "${ICU_SHOWCASE_PYTHON_REQUIREMENTS}")
    file(SHA256 "${ICU_SHOWCASE_PYTHON_REQUIREMENTS}" _python_requirements_hash)
    set(_python_stamp "${_python_root}/.icu_showcase_requirements.stamp")
    set(_python_installed_hash "")
    if(EXISTS "${_python_stamp}")
        file(READ "${_python_stamp}" _python_installed_hash)
    endif()
    if(NOT _python_installed_hash STREQUAL _python_requirements_hash)
        message(STATUS "Python: installing pinned modules from ${ICU_SHOWCASE_PYTHON_REQUIREMENTS}")
        execute_process(
            COMMAND "${ICU_SHOWCASE_PYTHON}" -I -m pip install
                    --require-hashes
                    --only-binary :all:
                    --no-input
                    --disable-pip-version-check
                    --no-warn-script-location
                    -r "${ICU_SHOWCASE_PYTHON_REQUIREMENTS}"
            RESULT_VARIABLE _python_pip_result
            OUTPUT_VARIABLE _python_pip_output
            ERROR_VARIABLE  _python_pip_output
        )
        if(NOT _python_pip_result EQUAL 0)
            message(FATAL_ERROR "cmake/Python.cmake: pip install failed:\n${_python_pip_output}")
        endif()
        file(WRITE "${_python_stamp}" "${_python_requirements_hash}")
    endif()
endif()

message(STATUS "Python: ${ICU_SHOWCASE_PYTHON} (${_python_reported_version}, private, ${_python_triple})")

# -----------------------------------------------------------------------------
# icu_showcase_python_add_path(<name> <directory>)
# -----------------------------------------------------------------------------
# Makes <directory> importable by the private interpreter by writing
# <site-packages>/<name>.pth. CPython appends every line of a .pth file found
# in site-packages to sys.path at startup, and (unlike PYTHONPATH or the
# current directory) this still happens in isolated mode (-I).
#
# Use it for a tool that is run from its source tree with "python -m tool"
# (glad2 is one): no pip install, no setuptools, no PYTHONPATH.
function(icu_showcase_python_add_path name directory)
    execute_process(
        COMMAND "${ICU_SHOWCASE_PYTHON}" -I -c "import sysconfig; print(sysconfig.get_path('purelib'))"
        OUTPUT_VARIABLE site_packages
        OUTPUT_STRIP_TRAILING_WHITESPACE
        RESULT_VARIABLE result
    )
    if(NOT result EQUAL 0 OR NOT IS_DIRECTORY "${site_packages}")
        message(FATAL_ERROR "cmake/Python.cmake: cannot locate site-packages of ${ICU_SHOWCASE_PYTHON}")
    endif()
    file(TO_CMAKE_PATH "${directory}" directory)
    file(WRITE "${site_packages}/${name}.pth" "${directory}\n")
endfunction()

# -----------------------------------------------------------------------------
# icu_showcase_assert_private_python()
# -----------------------------------------------------------------------------
# Call this after including third-party CMake code. It checks every place a
# Python path can end up and stops the configure step if any of them is not
# the private interpreter:
#   - the three result variables (normal and cache),
#   - the private cache entries FindPython/FindPython3 keep (_Python_EXECUTABLE),
#   - the imported targets Python::Interpreter / Python3::Interpreter.
# Paths are compared after resolving symlinks and case (Windows drive letters).
function(icu_showcase_assert_private_python)
    file(REAL_PATH "${ICU_SHOWCASE_PYTHON}" ours)
    string(TOLOWER "${ours}" ours_lower)

    set(candidates "")
    foreach(variable IN ITEMS
            Python_EXECUTABLE Python3_EXECUTABLE PYTHON_EXECUTABLE
            _Python_EXECUTABLE _Python3_EXECUTABLE)
        if(DEFINED ${variable} AND NOT "${${variable}}" STREQUAL "")
            list(APPEND candidates "${variable}=${${variable}}")
        endif()
        if(DEFINED CACHE{${variable}} AND NOT "$CACHE{${variable}}" STREQUAL "")
            list(APPEND candidates "${variable} (cache)=$CACHE{${variable}}")
        endif()
    endforeach()
    foreach(target IN ITEMS Python::Interpreter Python3::Interpreter)
        if(TARGET ${target})
            get_target_property(location ${target} IMPORTED_LOCATION)
            if(location)
                list(APPEND candidates "${target}=${location}")
            endif()
        endif()
    endforeach()

    foreach(candidate IN LISTS candidates)
        string(REGEX REPLACE "^([^=]+)=(.*)$" "\\1" where "${candidate}")
        string(REGEX REPLACE "^([^=]+)=(.*)$" "\\2" path  "${candidate}")
        if(EXISTS "${path}")
            file(REAL_PATH "${path}" path)
        endif()
        string(TOLOWER "${path}" path_lower)
        if(NOT path_lower STREQUAL ours_lower)
            message(FATAL_ERROR
                "Dependency policy violation: ${where} resolved to\n  ${path}\n"
                "but only the private interpreter may be used:\n  ${ours}\n"
                "Some CMake script found another Python. Include cmake/Python.cmake first "
                "and do not clear Python_EXECUTABLE / Python3_EXECUTABLE / PYTHON_EXECUTABLE.")
        endif()
    endforeach()
endfunction()
