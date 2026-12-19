# =============================================================================
# cmake/ICU.cmake - ICU4C built from the official source release, as native
#                   CMake targets (no autotools, no MSBuild projects)
# =============================================================================
#
# TARGETS
#   ICU::uc      common library   (strings, properties, break iteration, ...)
#   ICU::i18n    i18n library     (formatting, collation, calendars, regex ...)
#   ICU::io      ustdio / ustream
#   ICU::data    the ICU data (locale data, converters, break rules ...)
#   ICU::genrb   host tool: compiles resource bundle .txt -> .res
#   ICU::genccode host tool: turns a binary file into an object / assembly
#   icu_add_resource_bundle()   helper around genrb, see the end of this file
#
#   Linking ICU::i18n pulls in ICU::uc and ICU::data; ICU::io pulls in
#   ICU::i18n. Consumers only ever write  #include <unicode/...>.
#
# VARIABLES (set after include)
#   ICU_VERSION, ICU_VERSION_MAJOR, ICU_SOURCE_DIR (the "source" directory of
#   the release; cmake/ICULayoutEx.cmake needs it), ICU_INCLUDE_DIR.
#
# OPTIONS
#   ICU_BUILD_SHARED   OFF: static libraries (default, follows
#                      BUILD_SHARED_LIBS).  ON: shared libraries / DLLs.
#   ICU_HOST_CMAKE_ARGS  extra arguments for the nested host-tools configure
#                      (cross builds only, see "CROSS COMPILING").
#
# -----------------------------------------------------------------------------
# WHY NATIVE CMAKE TARGETS
# -----------------------------------------------------------------------------
# ICU ships two build systems: autotools (configure + GNU make, needs a POSIX
# shell; on Windows that means MSYS2 or Cygwin) and Visual Studio projects
# (MSVC only, fixed configurations). Wrapping either with ExternalProject ties
# the build to one generator and one compiler, and clang-cl, Ninja or a cross
# build each need special handling.
#
# ICU does not actually need a configure step: unicode/platform.h and
# putilimp.h detect the platform from compiler macros (ICU's own Bazel build
# and Chromium's GN build rely on this), and every library directory contains
# a sources.txt listing its translation units. So this file reads those lists
# and compiles them with ordinary add_library() calls. It works with any
# generator and any compiler CMake supports, and the targets take part in the
# normal dependency graph.
#
# -----------------------------------------------------------------------------
# THE DATA LIBRARY - three ways to give ICU its data, and which one is used
# -----------------------------------------------------------------------------
# Almost everything in ICU needs data at run time (about 32 MB: locales,
# collation, converters, time zones, break dictionaries, ...). ICU looks for a
# symbol named icudt<major>_dat first; that symbol lives in "the data library".
#
#   (1) EMBED THE PREBUILT .dat  <- used here
#       The source release contains source/data/in/icudt<major>l.dat, the
#       complete data, already built ("l" = little-endian, ASCII). ICU's
#       genccode tool converts it into an object file (Windows: COFF, written
#       directly) or an assembly file (Linux/macOS), which becomes ICU::data.
#       + nothing to deploy or initialize: the data is part of the binary,
#         exactly like the official ICU binaries
#       + no data build (see 3)
#       - genccode has to run on the build host, so a cross build needs host
#         tools (handled below)
#       - the binary grows by the full 32 MB; no data filtering
#       - little-endian ASCII targets only (every platform in the presets).
#         A big-endian target would have to convert the file with icupkg.
#
#   (2) LOAD THE .dat AT RUN TIME
#       Link ICU's stub data library instead (an empty table of contents) and
#       ship icudt<major>l.dat next to the program: call
#       u_setDataDirectory() or udata_setCommonData() before any other ICU
#       function, or set the ICU_DATA environment variable.
#       + no host tool, smaller binaries, data can be swapped without
#         relinking
#       - a file to deploy and an initialization order to get right; a
#         forgotten call shows up as U_MISSING_RESOURCE_ERROR at run time
#
#   (3) BUILD THE DATA FROM SOURCE
#       Download icu4c-<ver>-data.zip and run ICU's Python data build with
#       about ten more host tools (genrb, gencnval, makeconv, genbrk, ...).
#       + data filtering (drop locales, converters, ...) to shrink the data
#       - a long, complicated build; pointless for an unmodified data set
#         because the result is byte-for-byte the prebuilt file of (1)
#
#   This file implements (1). To switch to (2), make icuuc link icustubdata
#   instead of icudata (the target_link_libraries(icuuc ... icudata) call in
#   the "ICU::data" section) and ship the .dat file.
#
# -----------------------------------------------------------------------------
# TOOLS, AND WHY THE TARGETS ARE SPLIT THE WAY THEY ARE
# -----------------------------------------------------------------------------
# genccode itself is an ICU program: it links the common and i18n libraries.
# Those libraries reference the data symbol, and the data is produced by
# genccode. ICU's own build breaks this cycle with "stubdata", a tiny data
# library with an empty table of contents that the tools link instead. This
# file does the same:
#
#   icuuc_objects, icui18n_objects, icuio_objects
#                              OBJECT libraries: every ICU source file is
#                              compiled exactly once
#   icuuc, icui18n, icuio      the product libraries, made from those
#                              objects. icuuc declares icudata as a link
#                              dependency, so consumers always get the data,
#                              and in the right order for static linking
#   icuuc_tool, icui18n_tool   static libraries made from THE SAME objects
#                              but without the link to icudata; only the
#                              tools use them
#   icustubdata                the empty data, linked by tools only
#   icu_genccode, icu_genrb    tools = icutu + icui18n_tool + icuuc_tool
#                                      + icustubdata
#   icudata                    generated by icu_genccode from the .dat
#
# Why two sets of libraries instead of one: if the tools linked icuuc, they
# would depend on icudata (through icuuc), icudata depends on genccode, and
# genccode is one of the tools - a cycle in the build graph. The "_tool"
# libraries cost nothing in a static build because they reuse the product's
# object files. In a shared build (ICU_BUILD_SHARED) the product objects are
# compiled for a DLL, so the tool libraries get their own static objects
# (common and i18n are then compiled a second time).
#
# -----------------------------------------------------------------------------
# CROSS COMPILING
# -----------------------------------------------------------------------------
# When the target cannot run on the build machine (for example the
# windows-vs2026-clangcl-arm64 preset on an x64 PC), genccode and genrb
# compiled for the target are useless. In that case this file configures and
# builds ITSELF once more for the host inside the build tree, in "tools only"
# mode (ICU_TOOLS_ONLY), at configure time, and imports the resulting
# executables. The already downloaded sources are reused. This is the CMake
# equivalent of ICU's --with-cross-build option.
#
# -----------------------------------------------------------------------------
# OTHER NOTES
# -----------------------------------------------------------------------------
# - Symbol renaming is left on (every exported C symbol ends in _<major>, the
#   C++ namespace is icu_<major>), so these libraries cannot collide with a
#   system libicu that some other library in the process might load.
# - U_STATIC_IMPLEMENTATION is a PUBLIC definition of the static libraries:
#   ICU's headers need it on Windows to drop __declspec(dllimport).
# - Consumers get a staged include directory containing only unicode/*.h.
#   ICU keeps private headers (cmemory.h, util.h, mutex.h ...) next to the
#   public ones in the source tree; exposing the source directories would let
#   a consumer's  #include "util.h"  silently pick up ICU's.
# - Dependency policy: nothing here looks for an installed ICU. Threads and
#   the C/C++ runtime are the only things taken from the system.
# =============================================================================

include_guard(GLOBAL)
include(FetchContent)

# -----------------------------------------------------------------------------
# Pinned version
# -----------------------------------------------------------------------------
# Releases: https://github.com/unicode-org/icu/releases
# The SHA-256 is the digest GitHub lists for the release asset.
set(ICU_VERSION       "79.1")
set(ICU_VERSION_MAJOR "79")
set(ICU_URL    "https://github.com/unicode-org/icu/releases/download/release-${ICU_VERSION}/icu4c-${ICU_VERSION}-sources.tgz")
set(ICU_SHA256 "06fa63ecb521048f8082f12ad988f6b678d90cbd88aafce24cbc94902b191d99")

option(ICU_BUILD_SHARED "Build ICU as shared libraries (OFF: static)" "${BUILD_SHARED_LIBS}")
set(ICU_HOST_CMAKE_ARGS "" CACHE STRING
    "Extra arguments for the nested configure that builds ICU's host tools when cross compiling")
# Internal: set by the nested host build (see CROSS COMPILING above).
if(NOT DEFINED ICU_TOOLS_ONLY)
    set(ICU_TOOLS_ONLY OFF)
endif()

# -----------------------------------------------------------------------------
# Download
# -----------------------------------------------------------------------------
# SOURCE_SUBDIR points at a directory that does not exist: FetchContent then
# only downloads, verifies and extracts (the release has no CMakeLists.txt
# anyway). The nested host build passes FETCHCONTENT_SOURCE_DIR_ICU so that
# it reuses this copy.
FetchContent_Declare(icu
    URL      "${ICU_URL}"
    URL_HASH "SHA256=${ICU_SHA256}"
    SOURCE_SUBDIR "this-directory-does-not-exist"
)
FetchContent_MakeAvailable(icu)

# The archive's single top-level directory "icu/" is stripped by CMake.
set(ICU_SOURCE_DIR "${icu_SOURCE_DIR}/source")
if(NOT EXISTS "${ICU_SOURCE_DIR}/common/sources.txt")
    message(FATAL_ERROR "cmake/ICU.cmake: unexpected source layout in ${icu_SOURCE_DIR}")
endif()

# The prebuilt data is little-endian (the "l" in the file name).
if(CMAKE_C_BYTE_ORDER STREQUAL "BIG_ENDIAN")
    message(FATAL_ERROR
        "cmake/ICU.cmake embeds the little-endian icudt${ICU_VERSION_MAJOR}l.dat. For a big-endian "
        "target convert it first:  icupkg -tb icudt${ICU_VERSION_MAJOR}l.dat icudt${ICU_VERSION_MAJOR}b.dat")
endif()

# Platform libraries (allowed by the dependency policy: provided by the OS).
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

# -----------------------------------------------------------------------------
# Staged public headers: <build>/icu/include/unicode/*.h
# -----------------------------------------------------------------------------
# Same result as "make install" for the headers. file(COPY) only rewrites
# files whose content changed, so this is cheap on re-configure.
set(ICU_INCLUDE_DIR "${CMAKE_BINARY_DIR}/icu/include")
foreach(_icu_component IN ITEMS common i18n io)
    file(COPY "${ICU_SOURCE_DIR}/${_icu_component}/unicode"
         DESTINATION "${ICU_INCLUDE_DIR}"
         FILES_MATCHING PATTERN "*.h")
endforeach()

# -----------------------------------------------------------------------------
# CLANG-CL 22 AND delete[]
# -----------------------------------------------------------------------------
# Clang 22 started to emit MSVC-style "vector deleting destructors". In
# 22.1.3 (the version shipped with Visual Studio 18.12) this miscompiles
#
#     delete[] array_of_T;
#
# when T has a virtual destructor defined in another translation unit and a
# class-level operator delete[] - which describes every ICU class, because
# they derive from UMemory. The generated code calls operator delete with a
# pointer to the first ELEMENT instead of operator delete[] with the start of
# the allocation. ICU does this internally (for example LocalArray<MeasureUnit>
# in usage-based number formatting), and so does any user code that writes
# "delete[] unicodeStrings". A debug CRT stops with "_CrtIsValidHeapPointer";
# a release build silently corrupts the heap.
#
# -fclang-abi-compat=21 selects Clang 21's code generation for this (the
# compiler loops over the destructors and calls operator delete[] itself),
# which is correct. Caller and callee must use the same scheme, so the option
# is a PUBLIC requirement of the ICU targets: it reaches ICU's own sources and
# every target that links ICU.
#
# MSVC and Clang with the Itanium ABI (Linux, macOS) are not affected. A
# regression check is in tests/icu_build_test.cpp; remove this block when a
# fixed Clang makes that test pass without it.
set(_icu_clang_abi_compat_option "")
if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CMAKE_CXX_SIMULATE_ID STREQUAL "MSVC"
   AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 22)
    if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
        set(_icu_clang_abi_compat_option "/clang:-fclang-abi-compat=21")    # clang-cl spelling
    else()
        set(_icu_clang_abi_compat_option "-fclang-abi-compat=21")           # clang++ targeting MSVC
    endif()
    message(STATUS "ICU: Clang ${CMAKE_CXX_COMPILER_VERSION} with the MSVC ABI: adding ${_icu_clang_abi_compat_option} (delete[] workaround)")
endif()

# -----------------------------------------------------------------------------
# Helpers
# -----------------------------------------------------------------------------

# _icu_read_sources(<out-var> <directory>)
# Reads <directory>/sources.txt (one file name per line, maintained by the ICU
# project and used by its own makefiles) into a list of absolute paths.
function(_icu_read_sources out_var directory)
    file(STRINGS "${directory}/sources.txt" names)
    set(sources "")
    foreach(name IN LISTS names)
        string(STRIP "${name}" name)
        if(name STREQUAL "" OR name MATCHES "^#")
            continue()
        endif()
        list(APPEND sources "${directory}/${name}")
    endforeach()
    set(${out_var} "${sources}" PARENT_SCOPE)
endfunction()

# _icu_setup_target(<target>)
# Compiler settings shared by every ICU translation unit (libraries and tools).
# Taken from ICU's own build: icudefs.mk.in / mh-* (Unix) and
# allinone/Build.Windows.ProjectConfiguration.props (Windows).
function(_icu_setup_target target)
    set_target_properties(${target} PROPERTIES
        CXX_STANDARD 17              # ICU 75+ requires C++17
        CXX_STANDARD_REQUIRED ON
        C_STANDARD 11
        POSITION_INDEPENDENT_CODE ON # so the static libraries can go into a shared library
        C_VISIBILITY_PRESET hidden   # ICU marks its API with U_EXPORT; ICU's
        CXX_VISIBILITY_PRESET hidden # own build uses -fvisibility=hidden too
        VISIBILITY_INLINES_HIDDEN ON
        FOLDER "third_party/icu"
    )
    target_compile_definitions(${target} PRIVATE
        U_ATTRIBUTE_DEPRECATED=                 # ICU may call its own deprecated API
        UNISTR_FROM_CHAR_EXPLICIT=explicit      # as in ICU's makefiles: no implicit
        UNISTR_FROM_STRING_EXPLICIT=explicit    # char* -> UnicodeString inside ICU
    )
    if(WIN32)
        target_compile_definitions(${target} PRIVATE
            U_PLATFORM_USES_ONLY_WIN32_API=1
            _CRT_SECURE_NO_WARNINGS
            _CRT_NONSTDC_NO_WARNINGS
        )
    else()
        target_compile_definitions(${target} PRIVATE _REENTRANT)
    endif()
    if(MSVC)
        # /utf-8: ICU's sources contain UTF-8 string literals.
        # /W0:    third-party code; its warnings are not ours to fix.
        target_compile_options(${target} PRIVATE /utf-8 /W0)
    else()
        target_compile_options(${target} PRIVATE -w)
    endif()
    if(_icu_clang_abi_compat_option)
        target_compile_options(${target} PRIVATE "${_icu_clang_abi_compat_option}")     # see CLANG-CL 22 above
    endif()
endfunction()

# _icu_add_objects(<name> <common|i18n|io> <STATIC|SHARED>)
# Compiles one ICU component into an OBJECT library, so that every source
# file is compiled exactly once no matter how many libraries use the result.
# <STATIC|SHARED> is the kind of library the objects are meant for; it
# decides what ICU's export macros expand to.
function(_icu_add_objects name component type)
    _icu_read_sources(sources "${ICU_SOURCE_DIR}/${component}")
    add_library(${name} OBJECT ${sources})
    _icu_setup_target(${name})
    # U_<COMPONENT>_IMPLEMENTATION tells the headers "this file is part of
    # that library": its API is exported, the other libraries' API imported.
    if(component STREQUAL "common")
        target_compile_definitions(${name} PRIVATE U_COMMON_IMPLEMENTATION)
        target_include_directories(${name} PRIVATE "${ICU_SOURCE_DIR}/common")
    elseif(component STREQUAL "i18n")
        target_compile_definitions(${name} PRIVATE U_I18N_IMPLEMENTATION)
        target_include_directories(${name} PRIVATE "${ICU_SOURCE_DIR}/i18n" "${ICU_SOURCE_DIR}/common")
    else()
        target_compile_definitions(${name} PRIVATE U_IO_IMPLEMENTATION)
        target_include_directories(${name} PRIVATE
            "${ICU_SOURCE_DIR}/io" "${ICU_SOURCE_DIR}/i18n" "${ICU_SOURCE_DIR}/common")
    endif()
    if(type STREQUAL "STATIC")
        target_compile_definitions(${name} PRIVATE U_STATIC_IMPLEMENTATION)
    endif()
endfunction()

# _icu_add_library(<name> <STATIC|SHARED> <object-library> [<link dependency>...])
# Makes a library out of an OBJECT library and gives it what consumers need.
function(_icu_add_library name type objects)
    add_library(${name} ${type} $<TARGET_OBJECTS:${objects}>)
    set_target_properties(${name} PROPERTIES
        LINKER_LANGUAGE CXX
        POSITION_INDEPENDENT_CODE ON
        FOLDER "third_party/icu")
    target_include_directories(${name} PUBLIC "$<BUILD_INTERFACE:${ICU_INCLUDE_DIR}>")
    if(type STREQUAL "STATIC")
        # Tells ICU's headers that the API is not imported from a DLL. Every
        # consumer needs it too, hence PUBLIC.
        target_compile_definitions(${name} PUBLIC U_STATIC_IMPLEMENTATION)
    endif()
    if(_icu_clang_abi_compat_option)
        # PUBLIC: see "CLANG-CL 22 AND delete[]" above. Everything that links
        # ICU, including the consumer's own code, must agree on this.
        target_compile_options(${name} PUBLIC "${_icu_clang_abi_compat_option}")
    endif()
    if(ARGN)
        target_link_libraries(${name} PUBLIC ${ARGN})
    endif()
endfunction()

# -----------------------------------------------------------------------------
# Is the target runnable on this machine? (decides native tools vs host build)
# -----------------------------------------------------------------------------
function(_icu_normalize_processor out_var processor)
    string(TOLOWER "${processor}" processor)
    if(processor MATCHES "^(amd64|x86_64|x64)$")
        set(processor "x64")
    elseif(processor MATCHES "^(arm64|aarch64)$")
        set(processor "arm64")
    endif()
    set(${out_var} "${processor}" PARENT_SCOPE)
endfunction()

_icu_normalize_processor(_icu_host_processor "${CMAKE_HOST_SYSTEM_PROCESSOR}")
# The target architecture. CMAKE_SYSTEM_PROCESSOR is NOT reliable for this:
# it only changes with a toolchain file, so "Visual Studio ... -A ARM64" on
# an x64 PC still reports AMD64. MSVC-style compilers (cl, clang-cl) say what
# they generate code for in CMAKE_<LANG>_COMPILER_ARCHITECTURE_ID (x64,
# ARM64, X86); other compilers leave it empty.
set(_icu_target_processor "${CMAKE_SYSTEM_PROCESSOR}")
if(CMAKE_CXX_COMPILER_ARCHITECTURE_ID)
    set(_icu_target_processor "${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}")
endif()
_icu_normalize_processor(_icu_target_processor "${_icu_target_processor}")
# CMAKE_CROSSCOMPILING is only set when a toolchain file sets
# CMAKE_SYSTEM_NAME, so the processors are compared as well.
set(_icu_need_host_tools OFF)
if(NOT ICU_TOOLS_ONLY AND NOT CMAKE_CROSSCOMPILING_EMULATOR)
    if(CMAKE_CROSSCOMPILING
       OR NOT CMAKE_SYSTEM_NAME STREQUAL CMAKE_HOST_SYSTEM_NAME
       OR NOT _icu_target_processor STREQUAL _icu_host_processor)
        set(_icu_need_host_tools ON)
    endif()
endif()

# -----------------------------------------------------------------------------
# Libraries
# -----------------------------------------------------------------------------
# Platform libraries ICU needs (OS-provided).
set(_icu_platform_libraries Threads::Threads ${CMAKE_DL_LIBS})
if(WIN32)
    list(APPEND _icu_platform_libraries advapi32)
elseif(NOT APPLE)
    list(APPEND _icu_platform_libraries m)
endif()

set(_icu_library_type STATIC)
if(ICU_BUILD_SHARED AND NOT ICU_TOOLS_ONLY)
    set(_icu_library_type SHARED)
endif()

# Product libraries (not in the nested tools-only build).
if(NOT ICU_TOOLS_ONLY)
    _icu_add_objects(icuuc_objects   common ${_icu_library_type})
    _icu_add_objects(icui18n_objects i18n   ${_icu_library_type})
    _icu_add_objects(icuio_objects   io     ${_icu_library_type})
    _icu_add_library(icuuc   ${_icu_library_type} icuuc_objects   ${_icu_platform_libraries})
    _icu_add_library(icui18n ${_icu_library_type} icui18n_objects icuuc)
    _icu_add_library(icuio   ${_icu_library_type} icuio_objects   icui18n)
endif()

# Tool libraries: icuuc_tool and icui18n_tool, static, WITHOUT the link to
# the data library (see the header comment). Not needed when the tools come
# from a nested host build.
if(NOT _icu_need_host_tools)
    if(_icu_library_type STREQUAL "STATIC" AND NOT ICU_TOOLS_ONLY)
        # Static build: the very same object files as the product libraries.
        set(_icu_tool_common_objects icuuc_objects)
        set(_icu_tool_i18n_objects   icui18n_objects)
    else()
        # Shared build (objects are compiled for a DLL) or tools-only build:
        # the tools get their own static objects.
        _icu_add_objects(icuuc_tool_objects   common STATIC)
        _icu_add_objects(icui18n_tool_objects i18n   STATIC)
        set_target_properties(icuuc_tool_objects icui18n_tool_objects PROPERTIES EXCLUDE_FROM_ALL ON)
        set(_icu_tool_common_objects icuuc_tool_objects)
        set(_icu_tool_i18n_objects   icui18n_tool_objects)
    endif()
    _icu_add_library(icuuc_tool   STATIC ${_icu_tool_common_objects} ${_icu_platform_libraries})
    _icu_add_library(icui18n_tool STATIC ${_icu_tool_i18n_objects}   icuuc_tool)
    set_target_properties(icuuc_tool icui18n_tool PROPERTIES EXCLUDE_FROM_ALL ON)
endif()

# -----------------------------------------------------------------------------
# Tools: built here (native) or in a nested host build (cross)
# -----------------------------------------------------------------------------
if(NOT _icu_need_host_tools)
    # stubdata: the empty data library that only tools link.
    add_library(icustubdata STATIC "${ICU_SOURCE_DIR}/stubdata/stubdata.cpp")
    _icu_setup_target(icustubdata)
    target_compile_definitions(icustubdata PRIVATE U_STATIC_IMPLEMENTATION)
    target_include_directories(icustubdata PRIVATE "${ICU_SOURCE_DIR}/common")

    # toolutil: code shared by ICU's command line tools.
    _icu_read_sources(_icu_toolutil_sources "${ICU_SOURCE_DIR}/tools/toolutil")
    add_library(icutu STATIC ${_icu_toolutil_sources})
    _icu_setup_target(icutu)
    target_compile_definitions(icutu
        PRIVATE U_TOOLUTIL_IMPLEMENTATION
        PUBLIC  U_STATIC_IMPLEMENTATION)
    target_include_directories(icutu PUBLIC
        "${ICU_SOURCE_DIR}/tools/toolutil" "${ICU_SOURCE_DIR}/i18n" "${ICU_SOURCE_DIR}/common")
    target_link_libraries(icutu PUBLIC icui18n_tool icuuc_tool icustubdata)

    # genccode: binary file -> object / assembly / C source.
    add_executable(icu_genccode "${ICU_SOURCE_DIR}/tools/genccode/genccode.c")
    # genrb: resource bundle compiler.
    _icu_read_sources(_icu_genrb_sources "${ICU_SOURCE_DIR}/tools/genrb")
    add_executable(icu_genrb ${_icu_genrb_sources})

    foreach(_icu_tool IN ITEMS genccode genrb)
        _icu_setup_target(icu_${_icu_tool})
        set_target_properties(icu_${_icu_tool} PROPERTIES
            OUTPUT_NAME "${_icu_tool}"
            LINKER_LANGUAGE CXX)        # genccode.c is C, the libraries are C++
        target_link_libraries(icu_${_icu_tool} PRIVATE icutu)
        if(ICU_TOOLS_ONLY)
            # Fixed location, independent of generator and configuration, so
            # the outer build knows where to find the executables.
            set_target_properties(icu_${_icu_tool} PROPERTIES
                RUNTIME_OUTPUT_DIRECTORY         "${CMAKE_BINARY_DIR}/bin"
                RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin"
                RUNTIME_OUTPUT_DIRECTORY_DEBUG   "${CMAKE_BINARY_DIR}/bin")
        endif()
    endforeach()
else()
    # ---- nested host build --------------------------------------------------
    set(_icu_host_dir "${CMAKE_BINARY_DIR}/icu-host-tools")
    set(_icu_host_exe_suffix "")
    if(CMAKE_HOST_WIN32)
        set(_icu_host_exe_suffix ".exe")
    endif()
    set(_icu_host_genccode "${_icu_host_dir}/build/bin/genccode${_icu_host_exe_suffix}")
    set(_icu_host_genrb    "${_icu_host_dir}/build/bin/genrb${_icu_host_exe_suffix}")

    if(NOT EXISTS "${_icu_host_genccode}" OR NOT EXISTS "${_icu_host_genrb}")
        message(STATUS "ICU: target (${CMAKE_SYSTEM_NAME}/${CMAKE_SYSTEM_PROCESSOR}) cannot run on this host "
                       "(${CMAKE_HOST_SYSTEM_NAME}/${CMAKE_HOST_SYSTEM_PROCESSOR}); building host tools in ${_icu_host_dir}")
        # A three-line project that includes this very file in tools-only mode.
        file(WRITE "${_icu_host_dir}/src/CMakeLists.txt"
"cmake_minimum_required(VERSION ${CMAKE_MINIMUM_REQUIRED_VERSION})
project(icu_host_tools LANGUAGES C CXX)
set(ICU_TOOLS_ONLY ON)
include(\"${CMAKE_CURRENT_LIST_FILE}\")
")
        set(_icu_host_args
            -S "${_icu_host_dir}/src" -B "${_icu_host_dir}/build"
            -G "${CMAKE_GENERATOR}"
            "-DFETCHCONTENT_SOURCE_DIR_ICU=${icu_SOURCE_DIR}"
            -DCMAKE_BUILD_TYPE=Release)
        if(CMAKE_GENERATOR MATCHES "Visual Studio")
            # Same Visual Studio and toolset, but the HOST architecture.
            if(_icu_host_processor STREQUAL "arm64")
                list(APPEND _icu_host_args -A ARM64)
            else()
                list(APPEND _icu_host_args -A x64)
            endif()
            if(CMAKE_GENERATOR_TOOLSET)
                list(APPEND _icu_host_args -T "${CMAKE_GENERATOR_TOOLSET}")
            endif()
            if(CMAKE_GENERATOR_INSTANCE)
                list(APPEND _icu_host_args "-DCMAKE_GENERATOR_INSTANCE=${CMAKE_GENERATOR_INSTANCE}")
            endif()
            if(CMAKE_VS_GLOBALS)
                # e.g. UseMultiToolTask=true, so the nested build also compiles in parallel
                list(APPEND _icu_host_args "-DCMAKE_VS_GLOBALS=${CMAKE_VS_GLOBALS}")
            endif()
        elseif(CMAKE_MAKE_PROGRAM)
            # Other generators: the nested configure picks the default host
            # compiler from the environment. Override with ICU_HOST_CMAKE_ARGS
            # (for example -DCMAKE_C_COMPILER=... -DCMAKE_CXX_COMPILER=...).
            list(APPEND _icu_host_args "-DCMAKE_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}")
        endif()
        separate_arguments(_icu_host_extra_args NATIVE_COMMAND "${ICU_HOST_CMAKE_ARGS}")
        execute_process(
            COMMAND "${CMAKE_COMMAND}" ${_icu_host_args} ${_icu_host_extra_args}
            RESULT_VARIABLE _icu_host_result)
        if(NOT _icu_host_result EQUAL 0)
            message(FATAL_ERROR "cmake/ICU.cmake: configuring the ICU host tools failed (see output above).")
        endif()
        # Parallel by default; if CMAKE_BUILD_PARALLEL_LEVEL is set in the
        # environment (for example to limit memory use), "cmake --build"
        # honours it only when --parallel is NOT given.
        set(_icu_host_parallel --parallel)
        if(DEFINED ENV{CMAKE_BUILD_PARALLEL_LEVEL})
            set(_icu_host_parallel "")
        endif()
        execute_process(
            COMMAND "${CMAKE_COMMAND}" --build "${_icu_host_dir}/build" --config Release
                    --target icu_genccode icu_genrb ${_icu_host_parallel}
            RESULT_VARIABLE _icu_host_result)
        if(NOT _icu_host_result EQUAL 0)
            message(FATAL_ERROR "cmake/ICU.cmake: building the ICU host tools failed (see output above).")
        endif()
    endif()

    add_executable(icu_genccode IMPORTED GLOBAL)
    set_target_properties(icu_genccode PROPERTIES IMPORTED_LOCATION "${_icu_host_genccode}")
    add_executable(icu_genrb IMPORTED GLOBAL)
    set_target_properties(icu_genrb PROPERTIES IMPORTED_LOCATION "${_icu_host_genrb}")
endif()

add_executable(ICU::genccode ALIAS icu_genccode)
add_executable(ICU::genrb    ALIAS icu_genrb)

if(ICU_TOOLS_ONLY)
    return()
endif()

# -----------------------------------------------------------------------------
# ICU::data - the prebuilt .dat embedded with genccode (option 1 above)
# -----------------------------------------------------------------------------
set(_icu_dat        "${ICU_SOURCE_DIR}/data/in/icudt${ICU_VERSION_MAJOR}l.dat")
set(_icu_data_dir   "${CMAKE_BINARY_DIR}/icu/data")
set(_icu_data_entry "icudt${ICU_VERSION_MAJOR}")       # symbol: icudt79_dat
set(_icu_data_base  "icudt${ICU_VERSION_MAJOR}_dat")   # output file base name
if(NOT EXISTS "${_icu_dat}")
    message(FATAL_ERROR "cmake/ICU.cmake: prebuilt data not found: ${_icu_dat}")
endif()
file(MAKE_DIRECTORY "${_icu_data_dir}")

if(ICU_BUILD_SHARED)
    set(_icu_data_type SHARED)
else()
    set(_icu_data_type STATIC)
endif()

if(WIN32)
    # genccode writes a COFF object directly: no assembler involved, and the
    # 32 MB take well under a second.
    #   --cpu-arch         machine type in the COFF header. lld-link (clang-cl)
    #                      rejects a machine-less object; link.exe does not
    #                      care. genccode honours the option when it was built
    #                      with clang and ignores it when built with MSVC, so
    #                      it is always passed.
    #   --skip-dll-export  the object normally carries "-export:icudt79_dat".
    #                      That is right for a data DLL, wrong for a static
    #                      library (the final .exe would export the symbol).
    set(_icu_coff_arch "${_icu_target_processor}")     # x64 / arm64 / x86, determined above
    set(_icu_data_object "${_icu_data_dir}/${_icu_data_base}.obj")
    set(_icu_genccode_args --object --cpu-arch "${_icu_coff_arch}")
    if(NOT ICU_BUILD_SHARED)
        list(APPEND _icu_genccode_args --skip-dll-export)
    endif()
else()
    # ELF / Mach-O: genccode writes an assembly file (.S) that the C compiler
    # driver assembles. "gcc" and "gcc-darwin" are genccode's names for the
    # GNU-style syntax on ELF and on macOS (leading underscore, different
    # section directives).
    enable_language(ASM)
    if(APPLE)
        set(_icu_genccode_args --assembly gcc-darwin)
    else()
        set(_icu_genccode_args --assembly gcc)
    endif()
    set(_icu_data_object "${_icu_data_dir}/${_icu_data_base}.S")
endif()

add_custom_command(
    OUTPUT  "${_icu_data_object}"
    COMMAND "$<TARGET_FILE:icu_genccode>" ${_icu_genccode_args}
            --destdir "${_icu_data_dir}"
            --entrypoint "${_icu_data_entry}"
            --filename "${_icu_data_base}"
            "${_icu_dat}"
    DEPENDS icu_genccode "${_icu_dat}"
    COMMENT "ICU: embedding icudt${ICU_VERSION_MAJOR}l.dat with genccode"
    VERBATIM)

add_library(icudata ${_icu_data_type} "${_icu_data_object}")
set_target_properties(icudata PROPERTIES
    LINKER_LANGUAGE C
    POSITION_INDEPENDENT_CODE ON
    FOLDER "third_party/icu")
if(WIN32)
    # A prebuilt object file: tell CMake not to compile it.
    set_source_files_properties("${_icu_data_object}" PROPERTIES EXTERNAL_OBJECT ON GENERATED ON)
    if(ICU_BUILD_SHARED)
        # A DLL that contains only data has no entry point.
        target_link_options(icudata PRIVATE /NOENTRY)
    endif()
endif()

if(ICU_BUILD_SHARED)
    # The shared common library resolves the data symbol at its own link time.
    target_link_libraries(icuuc PRIVATE icudata)
else()
    # Static: whoever links icuuc must also link icudata, and AFTER icuuc
    # (GNU ld resolves archives left to right). Declaring it as a link
    # dependency of icuuc is what makes CMake guarantee that order.
    target_link_libraries(icuuc INTERFACE icudata)
endif()

# -----------------------------------------------------------------------------
# Public targets
# -----------------------------------------------------------------------------
# Linking ICU::uc brings the data along (see above); ICU::i18n brings
# ICU::uc; ICU::io brings ICU::i18n.
add_library(ICU::data ALIAS icudata)
add_library(ICU::uc   ALIAS icuuc)
add_library(ICU::i18n ALIAS icui18n)
add_library(ICU::io   ALIAS icuio)

if(ICU_BUILD_SHARED)
    message(STATUS "ICU: ${ICU_VERSION} from source, shared libraries, data embedded in icudata")
else()
    message(STATUS "ICU: ${ICU_VERSION} from source, static libraries, data embedded in icudata")
endif()

# -----------------------------------------------------------------------------
# icu_add_resource_bundle(<target>
#     SOURCE_DIRECTORY <dir with root.txt, en.txt, ...>
#     OUTPUT_DIRECTORY <dir for the .res files>
#     LOCALES root en ko ...)
# -----------------------------------------------------------------------------
# Compiles ICU resource bundle sources with genrb at build time and creates a
# custom target <target> that is part of "all".
#
# The directory name is the bundle ("package") name: for
#   OUTPUT_DIRECTORY /some/where/myapp
# open the bundle with  ures_open("/some/where/myapp", "ko", &status)  or
# icu::ResourceBundle("/some/where/myapp", icu::Locale("ko"), status).
# ICU finds loose .res files in a directory named after the package and
# applies the usual fallback chain  ko_KR -> ko -> root.
#
# genrb options used:
#   -e UTF-8  the .txt sources are UTF-8
#   -s / -d   source / destination directory
#   -q        quiet
function(icu_add_resource_bundle target)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "" "SOURCE_DIRECTORY;OUTPUT_DIRECTORY" "LOCALES")
    if(NOT ARG_SOURCE_DIRECTORY OR NOT ARG_OUTPUT_DIRECTORY OR NOT ARG_LOCALES)
        message(FATAL_ERROR "icu_add_resource_bundle: SOURCE_DIRECTORY, OUTPUT_DIRECTORY and LOCALES are required")
    endif()
    file(MAKE_DIRECTORY "${ARG_OUTPUT_DIRECTORY}")
    set(outputs "")
    foreach(locale IN LISTS ARG_LOCALES)
        set(source "${ARG_SOURCE_DIRECTORY}/${locale}.txt")
        set(output "${ARG_OUTPUT_DIRECTORY}/${locale}.res")
        add_custom_command(
            OUTPUT  "${output}"
            COMMAND "$<TARGET_FILE:icu_genrb>" -q -e UTF-8
                    -s "${ARG_SOURCE_DIRECTORY}" -d "${ARG_OUTPUT_DIRECTORY}" "${locale}.txt"
            DEPENDS icu_genrb "${source}"
            COMMENT "ICU: genrb ${locale}.txt"
            VERBATIM)
        list(APPEND outputs "${output}")
    endforeach()
    add_custom_target(${target} ALL DEPENDS ${outputs})
    set_target_properties(${target} PROPERTIES FOLDER "data")
endfunction()
