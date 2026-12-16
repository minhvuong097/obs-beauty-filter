cmake_minimum_required(VERSION 3.28...3.30)

# The plugin can be built in two ways:
#   1. In-tree: copy this directory to obs-studio/plugins/ and add
#      add_core_module(obs-beauty-filter) to plugins/CMakeLists.txt.
#   2. Standalone: point CMAKE_PREFIX_PATH at an OBS build/install tree that
#      provides libobsConfig.cmake.
set(BEAUTY_FILTER_VERSION "1.17.4")

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(obs-beauty-filter VERSION ${BEAUTY_FILTER_VERSION} LANGUAGES C CXX)
  set(BEAUTY_FILTER_STANDALONE ON)
  find_package(libobs REQUIRED)
else()
  set(BEAUTY_FILTER_STANDALONE OFF)
  if(NOT TARGET OBS::libobs)
    message(FATAL_ERROR "obs-beauty-filter must be built inside OBS or with find_package(libobs).")
  endif()
endif()

# OBS Studio 33 changed the third-party plugin layout on Windows.  The new
# layout is:
#   <plugins-root>/obs-beauty-filter/obs-beauty-filter.dll
#   <plugins-root>/obs-beauty-filter/data/*
# where <plugins-root> is %ProgramData%\obs-studio\plugins for a normal install
# and <OBS-portable-root>\plugins for portable mode.  The old layout remains
# loadable until OBS Studio 34 but is flagged as Legacy.  This option is ON by
# default on Windows because 33.x still accepts both layouts; set it to OFF
# only when packaging for OBS 32 or older.
if(WIN32)
  set(_beauty_obs33_layout_default ON)
else()
  set(_beauty_obs33_layout_default OFF)
endif()
option(BEAUTY_OBS33_PLUGIN_LAYOUT
       "Install plugins using the OBS Studio 33+ Windows plugin layout"
       ${_beauty_obs33_layout_default})
unset(_beauty_obs33_layout_default)

# Keep the default Windows install target pointed at the right root.  The OBS
# 33+ layout installs relative to the plugin root (%ProgramData% for a normal
# install), while the legacy layout installs relative to the OBS install root.
# An explicit -DCMAKE_INSTALL_PREFIX or --prefix still wins.
if(WIN32 AND BEAUTY_FILTER_STANDALONE AND CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
  if(BEAUTY_OBS33_PLUGIN_LAYOUT)
    set(CMAKE_INSTALL_PREFIX "$ENV{ProgramData}/obs-studio/plugins"
        CACHE PATH "OBS third-party plugin root" FORCE)
  else()
    set(CMAKE_INSTALL_PREFIX "$ENV{ProgramFiles}/obs-studio"
        CACHE PATH "OBS install root" FORCE)
  endif()
endif()

# Sanitizers are opt-in because they slow rendering down and require a
# compiler runtime that is not installed everywhere.  Use:
#   -DBEAUTY_SANITIZE=address,undefined   full ASan + UBSan (CI default)
#   -DBEAUTY_SANITIZE=undefined           UBSan only (works on musl/Alpine)
set(BEAUTY_SANITIZE "OFF" CACHE STRING
    "Sanitizers to enable (OFF, address,undefined or undefined)")
set_property(CACHE BEAUTY_SANITIZE PROPERTY STRINGS
             OFF address,undefined undefined)
if(NOT BEAUTY_SANITIZE STREQUAL "OFF")
  if(MSVC)
    message(FATAL_ERROR
            "BEAUTY_SANITIZE is only supported with GCC or Clang")
  endif()

  include(CheckCSourceCompiles)
  set(_beauty_sanitize_flags "-fsanitize=${BEAUTY_SANITIZE} -fno-omit-frame-pointer")
  set(CMAKE_REQUIRED_FLAGS "${_beauty_sanitize_flags}")
  set(CMAKE_REQUIRED_LINK_OPTIONS "-fsanitize=${BEAUTY_SANITIZE}")
  # Re-check every configure so that installing a runtime package does not
  # leave a stale negative result cached.
  unset(BEAUTY_SANITIZE_SUPPORTED CACHE)
  check_c_source_compiles("int main(void) { return 0; }"
                          BEAUTY_SANITIZE_SUPPORTED)
  unset(CMAKE_REQUIRED_FLAGS)
  unset(CMAKE_REQUIRED_LINK_OPTIONS)
  unset(_beauty_sanitize_flags)

  if(NOT BEAUTY_SANITIZE_SUPPORTED)
    message(FATAL_ERROR
            "The current compiler (${CMAKE_C_COMPILER}) cannot link with "
            "-fsanitize=${BEAUTY_SANITIZE}. GCC on musl/Alpine does not ship "
            "libasan; configure a Clang build (CC=clang) or use "
            "-DBEAUTY_SANITIZE=undefined.")
  endif()

  add_compile_options(-fsanitize=${BEAUTY_SANITIZE} -fno-omit-frame-pointer)
  add_link_options(-fsanitize=${BEAUTY_SANITIZE})
endif()

option(BEAUTY_WERROR "Treat compiler warnings as errors" OFF)

# --- Vendored offline face detector ----------------------------------------
# libfacedetection embeds its weights in facedetectcnn-data.cpp, so this is a
# static library with no runtime files to ship or locate.  The wrapper runs the
# CNN on its own thread and checks AVX2 at runtime, so an old x86 CPU simply
# keeps the heuristic face box instead of crashing.
#
# Keep the SIMD kernels in their own sources.  The wrapper and the CPU check
# stay baseline so an old x86 CPU can call beauty_face_detector_supported()
# without executing an AVX2 instruction before the runtime check.
set(BEAUTY_FDT_SOURCES
  src/third_party/libfacedetection/facedetectcnn.cpp
  src/third_party/libfacedetection/facedetectcnn-data.cpp
  src/third_party/libfacedetection/facedetectcnn-model.cpp
)
add_library(
  beauty-facedetection STATIC
  src/face-detect.cpp
  src/face-detect.h
  ${BEAUTY_FDT_SOURCES}
  src/third_party/libfacedetection/facedetectcnn.h
  src/third_party/libfacedetection/facedetection_export.h
)
target_include_directories(beauty-facedetection
  PUBLIC src
  PRIVATE src/third_party/libfacedetection)
set_target_properties(beauty-facedetection PROPERTIES
  CXX_STANDARD 11
  CXX_STANDARD_REQUIRED ON
  POSITION_INDEPENDENT_CODE ON)

# Pick the SIMD kernel that matches the target architecture.  Universal macOS
# builds fall back to the portable C++ path because one translation unit cannot
# carry both NEON and AVX2.
set(BEAUTY_FDT_ARCH "${CMAKE_SYSTEM_PROCESSOR}")
if(APPLE AND CMAKE_OSX_ARCHITECTURES)
  list(LENGTH CMAKE_OSX_ARCHITECTURES BEAUTY_FDT_ARCH_COUNT)
  if(BEAUTY_FDT_ARCH_COUNT EQUAL 1)
    set(BEAUTY_FDT_ARCH "${CMAKE_OSX_ARCHITECTURES}")
  else()
    set(BEAUTY_FDT_ARCH "universal")
  endif()
endif()
string(TOLOWER "${BEAUTY_FDT_ARCH}" BEAUTY_FDT_ARCH)
if(BEAUTY_FDT_ARCH MATCHES "^(arm64|aarch64|armv8|arm)")
  if(NOT MSVC)
    target_compile_definitions(beauty-facedetection PRIVATE _ENABLE_NEON)
  endif()
elseif(BEAUTY_FDT_ARCH MATCHES "^(x86_64|amd64|x86|i[3-6]86)$")
  if(MSVC)
    target_compile_definitions(beauty-facedetection PRIVATE _ENABLE_AVX2)
    set_source_files_properties(${BEAUTY_FDT_SOURCES}
      PROPERTIES COMPILE_OPTIONS "/arch:AVX2;/EHsc;/O2")
  else()
    include(CheckCXXCompilerFlag)
    check_cxx_compiler_flag("-mavx2" BEAUTY_HAVE_AVX2_FLAG)
    if(BEAUTY_HAVE_AVX2_FLAG)
      target_compile_definitions(beauty-facedetection PRIVATE _ENABLE_AVX2)
      set_source_files_properties(${BEAUTY_FDT_SOURCES}
        PROPERTIES COMPILE_OPTIONS "-mavx2;-mfma;-O3")
    endif()
  endif()
endif()

set(TARGET_NAME obs-beauty-filter)

# One warning policy for the plugin, the demo renderer and every test binary.
# BEAUTY_WERROR is used by the Linux CI format/strict job so a new warning fails
# the build instead of silently shipping.
function(beauty_add_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W3 /utf-8)
    if(BEAUTY_WERROR)
      target_compile_options(${target} PRIVATE /WX)
    endif()
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wno-unused-parameter
                           -Wshadow -Wstrict-prototypes -Wmissing-prototypes
                           -Wpointer-arith -Wcast-qual)
    if(BEAUTY_WERROR)
      target_compile_options(${target} PRIVATE -Werror)
    endif()
  endif()
endfunction()

# Convenience targets for contributors: `format` rewrites the sources and
# `format-check` fails when a file would change (used by Linux CI).  Only
# defined for standalone builds so an in-tree OBS build is not polluted.
if(BEAUTY_FILTER_STANDALONE)
  find_program(BEAUTY_CLANG_FORMAT NAMES clang-format)
  if(BEAUTY_CLANG_FORMAT)
    file(GLOB BEAUTY_FORMAT_SOURCES CONFIGURE_DEPENDS
         "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c"
         "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
         "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h"
         "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.c"
         "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp"
         "${CMAKE_CURRENT_SOURCE_DIR}/tests/fuzz/*.c")
    add_custom_target(format
      COMMAND "${BEAUTY_CLANG_FORMAT}" -i ${BEAUTY_FORMAT_SOURCES}
      COMMENT "Formatting C and C++ sources with clang-format")
    add_custom_target(format-check
      COMMAND "${BEAUTY_CLANG_FORMAT}" --dry-run --Werror ${BEAUTY_FORMAT_SOURCES}
      COMMENT "Checking C and C++ formatting with clang-format")
  endif()
endif()

add_library(${TARGET_NAME} MODULE)
target_sources(
  ${TARGET_NAME}
  PRIVATE
    src/beauty-analysis.c
    src/beauty-custom-presets.c
    src/beauty-custom-presets.h
    src/beauty-diagnostics.c
    src/beauty-diagnostics.h
    src/beauty-filter.c
    src/beauty-filter-internal.h
    src/beauty-filter.h
    src/beauty-presets.c
    src/beauty-presets.h
    src/beauty-properties.c
    src/beauty-properties-internal.h
    src/beauty-properties-presets.c
    src/beauty-render.c
    src/beauty-settings.h
    src/beauty-timing.c
    src/beauty-timing.h
    src/face-detect.h
    src/face-region.c
    src/face-region.h
    src/plugin-main.c
)

target_link_libraries(${TARGET_NAME} PRIVATE OBS::libobs beauty-facedetection)
target_compile_features(${TARGET_NAME} PRIVATE c_std_99)

# The diagnostics button uses the Win32 clipboard on Windows.  MSVC already
# links user32 by default, but an in-tree or MinGW build must not rely on it.
if(WIN32)
  target_link_libraries(${TARGET_NAME} PRIVATE user32)
endif()

# The plugin reports this in the OBS log and in the property page, so a user
# filing a bug can tell which build they are running.  It is deliberately set
# here instead of using PROJECT_VERSION: in-tree builds inherit OBS' version.
target_compile_definitions(${TARGET_NAME} PRIVATE
  BEAUTY_VERSION="${BEAUTY_FILTER_VERSION}")

# Windows version metadata.  SignPath Foundation requires the signed binaries
# to carry an enforced product name and version, and Explorer shows these
# strings on the DLL's Properties page.  Parse BEAUTY_FILTER_VERSION instead of
# PROJECT_VERSION: in-tree builds inherit OBS' version, not ours.
if(WIN32)
  # .rc files need the RC language; enabling it explicitly keeps the build
  # working whether or not the parent project (in-tree OBS builds) did.
  enable_language(RC)
  string(REPLACE "." ";" _beauty_version_parts "${BEAUTY_FILTER_VERSION}")
  list(GET _beauty_version_parts 0 _beauty_version_major)
  list(GET _beauty_version_parts 1 _beauty_version_minor)
  list(GET _beauty_version_parts 2 _beauty_version_patch)
  configure_file(
    src/beauty-version.rc.in
    "${CMAKE_CURRENT_BINARY_DIR}/beauty-version.rc"
    @ONLY)
  target_sources(${TARGET_NAME} PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}/beauty-version.rc")
endif()

beauty_add_warnings(${TARGET_NAME})

set_target_properties(
  ${TARGET_NAME}
  PROPERTIES
    OUTPUT_NAME obs-beauty-filter
    PREFIX ""
    C_VISIBILITY_PRESET default
    LINKER_LANGUAGE CXX
)

# The macOS bundle is loaded by OBS.app, whose libobs.framework lives in
# Contents/Frameworks.  Set this only on the plugin: a global install rpath
# would also be applied to the test executables and break them in the build
# tree.
if(APPLE)
  set_target_properties(${TARGET_NAME} PROPERTIES
    INSTALL_RPATH "@executable_path/../Frameworks")
endif()

set(BEAUTY_OBS_HELPERS FALSE)
if(COMMAND set_target_properties_obs)
  # This helper already installs the binary and calls
  # target_install_resources() for in-tree builds.
  set_target_properties_obs(${TARGET_NAME} PROPERTIES FOLDER plugins PREFIX "")
  set(BEAUTY_OBS_HELPERS TRUE)
endif()

# Offline renderer used by tools/demo/build-assets.sh to regenerate the README
# before/after and slider GIF from the real plugin.  It is not needed to build
# or package the plugin, so it stays off by default.
option(BEAUTY_BUILD_DEMO_TOOLS "Build the offline demo renderer" OFF)
if(BEAUTY_BUILD_DEMO_TOOLS)
  add_executable(beauty-demo-render tools/demo/render-demo.c)
  target_link_libraries(beauty-demo-render PRIVATE OBS::libobs)
  target_compile_features(beauty-demo-render PRIVATE c_std_99)
  beauty_add_warnings(beauty-demo-render)
endif()

option(BEAUTY_BUILD_TESTS "Build the standalone tests" OFF)
if(BEAUTY_BUILD_TESTS)
  add_executable(beauty-load-test tests/load-test.c src/beauty-timing.c)
  target_include_directories(beauty-load-test PRIVATE src)
  # The thread-lifecycle test queries beauty_face_detector_supported(), so the
  # harness links the same detector library as the plugin and uses the C++
  # driver for the C++ static library.
  target_link_libraries(beauty-load-test PRIVATE OBS::libobs beauty-facedetection)
  set_target_properties(beauty-load-test PROPERTIES LINKER_LANGUAGE CXX)
  target_compile_features(beauty-load-test PRIVATE c_std_99)

  add_executable(
    beauty-render-matrix-test
    tests/render-matrix-test.c
    src/beauty-presets.c
  )
  target_include_directories(beauty-render-matrix-test PRIVATE src)
  target_link_libraries(beauty-render-matrix-test PRIVATE OBS::libobs)
  target_compile_features(beauty-render-matrix-test PRIVATE c_std_99)
  beauty_add_warnings(beauty-render-matrix-test)

  add_executable(beauty-face-region-test tests/face-region-test.c src/face-region.c)
  target_include_directories(beauty-face-region-test PRIVATE src)
  target_compile_features(beauty-face-region-test PRIVATE c_std_99)
  beauty_add_warnings(beauty-face-region-test)

  add_executable(
    beauty-preset-test
    tests/preset-test.c
    src/beauty-custom-presets.c
    src/beauty-presets.c
  )
  target_include_directories(beauty-preset-test PRIVATE src)
  target_link_libraries(beauty-preset-test PRIVATE OBS::libobs)
  # The test uses OBS_BEAUTY_CUSTOM_PRESET_PATH instead of the module config
  # directory, so it does not need obs_current_module() from OBS_DECLARE_MODULE.
  target_compile_definitions(beauty-preset-test PRIVATE
    BEAUTY_CUSTOM_PRESETS_NO_MODULE_PATH
  )
  target_compile_features(beauty-preset-test PRIVATE c_std_99)
  beauty_add_warnings(beauty-preset-test)

  add_executable(
    beauty-diagnostics-test
    tests/diagnostics-test.c
    src/beauty-diagnostics.c
    src/beauty-presets.c
  )
  target_include_directories(beauty-diagnostics-test PRIVATE src)
  target_link_libraries(beauty-diagnostics-test PRIVATE OBS::libobs)
  target_compile_features(beauty-diagnostics-test PRIVATE c_std_99)
  beauty_add_warnings(beauty-diagnostics-test)

  # Runs several face-assist detectors at once, without libobs, so a data race
  # or an exception escaping a worker shows up.  Use tests/face-detect-tsan.sh
  # to run the same test under ThreadSanitizer.
  find_package(Threads REQUIRED)
  add_executable(beauty-face-detect-test tests/face-detect-test.cpp)
  target_include_directories(beauty-face-detect-test PRIVATE src)
  target_link_libraries(beauty-face-detect-test PRIVATE beauty-facedetection
                                                         Threads::Threads)
  target_compile_features(beauty-face-detect-test PRIVATE cxx_std_11)
  if(MSVC)
    target_compile_options(beauty-face-detect-test PRIVATE /W3 /utf-8)
  else()
    target_compile_options(beauty-face-detect-test PRIVATE -Wall -Wextra)
  endif()

  # The plugin module contains C++ (the face-assist wrapper and the vendored
  # detector).  UBSan instruments C++ object accesses with vptr checks, whose
  # runtime lives in Clang's C++ UBSan library.  A C-only sanitizer host links
  # just the C runtime, so dlopen would fail on
  # __ubsan_handle_dynamic_type_cache_miss.  Link the two harnesses that load
  # the module with the C++ driver so the symbol is available; the sources
  # themselves stay C.
  if(BEAUTY_SANITIZE MATCHES "undefined")
    set_target_properties(beauty-load-test beauty-render-matrix-test PROPERTIES
                          LINKER_LANGUAGE CXX)
  endif()

  # OBS 33 deprecates obs_add_data_path, but it has no public replacement for
  # pointing libobs at a build-tree data directory.  The plugin and the unit
  # tests use current APIs; only these two rendering harnesses need the old
  # call, so silence the warning just for them on the SDK that deprecates it.
  if(APPLE AND CMAKE_C_COMPILER_ID MATCHES "Clang")
    target_compile_options(beauty-load-test PRIVATE -Wno-deprecated-declarations)
    target_compile_options(beauty-render-matrix-test PRIVATE
                           -Wno-deprecated-declarations)
  endif()
endif()

# Coverage-guided fuzzing for the user-controlled preset name parser.  This is
# a separate, Clang-only build because libFuzzer supplies its own main().
option(BEAUTY_BUILD_FUZZERS "Build the libFuzzer harnesses" OFF)
if(BEAUTY_BUILD_FUZZERS)
  if(NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "BEAUTY_BUILD_FUZZERS requires Clang")
  endif()

  set(BEAUTY_FUZZ_SANITIZERS "fuzzer,address" CACHE STRING
      "Sanitizers for the fuzz targets (fuzzer,address or fuzzer)")

  add_executable(
    beauty-preset-name-fuzz
    tests/fuzz/preset-name-fuzz.c
    src/beauty-custom-presets.c
    src/beauty-presets.c
  )
  target_include_directories(beauty-preset-name-fuzz PRIVATE src)
  target_link_libraries(beauty-preset-name-fuzz PRIVATE OBS::libobs)
  target_compile_definitions(beauty-preset-name-fuzz PRIVATE
    BEAUTY_CUSTOM_PRESETS_NO_MODULE_PATH
  )
  target_compile_features(beauty-preset-name-fuzz PRIVATE c_std_99)
  target_compile_options(beauty-preset-name-fuzz PRIVATE
    -fsanitize=${BEAUTY_FUZZ_SANITIZERS} -fno-omit-frame-pointer
  )
  target_link_options(beauty-preset-name-fuzz PRIVATE
    -fsanitize=${BEAUTY_FUZZ_SANITIZERS}
  )
  beauty_add_warnings(beauty-preset-name-fuzz)
endif()

# In-tree builds use OBS' own layout and helpers (including the core-module
# layout in current OBS). Standalone builds use the conventional OBS
# installation layout. Do not call target_install_resources() separately when
# set_target_properties_obs() was used: that helper already calls it.
if(NOT BEAUTY_FILTER_STANDALONE AND BEAUTY_OBS_HELPERS)
  # Nothing to add; OBS' helpers own the install/staging rules.
elseif(NOT BEAUTY_FILTER_STANDALONE AND COMMAND target_install_resources)
  target_install_resources(${TARGET_NAME})
else()
  include(GNUInstallDirs)

  if(WIN32)
    if(BEAUTY_OBS33_PLUGIN_LAYOUT)
      # New OBS 33+ layout.  The install prefix is the plugin root:
      # %ProgramData%\obs-studio\plugins or <portable-root>\plugins.
      set(_beauty_plugin_dir "${TARGET_NAME}")
      set(_beauty_data_dir "${TARGET_NAME}/data")
      set(_beauty_stage_plugin_dir "plugins/${TARGET_NAME}")
      set(_beauty_stage_data_dir "plugins/${TARGET_NAME}/data")
    else()
      # Legacy layout for OBS 32 and older.  OBS 33 still loads it but flags it
      # as Legacy; OBS 34 will stop loading it.
      set(_beauty_plugin_dir "obs-plugins/64bit")
      set(_beauty_data_dir "data/obs-plugins/${TARGET_NAME}")
      set(_beauty_stage_plugin_dir "${_beauty_plugin_dir}")
      set(_beauty_stage_data_dir "${_beauty_data_dir}")
    endif()
  elseif(APPLE)
    # macOS plugin locations did not change in OBS 33.
    set(_beauty_plugin_dir "obs-plugins")
    set(_beauty_data_dir "data/obs-plugins/${TARGET_NAME}")
    set(_beauty_stage_plugin_dir "${_beauty_plugin_dir}")
    set(_beauty_stage_data_dir "${_beauty_data_dir}")
  else()
    # Linux plugin locations are unchanged for now (OBS 33 documentation says
    # the new Linux layout is still to be announced).
    set(_beauty_plugin_dir "${CMAKE_INSTALL_LIBDIR}/obs-plugins")
    set(_beauty_data_dir "${CMAKE_INSTALL_DATADIR}/obs/obs-plugins/${TARGET_NAME}")
    set(_beauty_stage_plugin_dir "${_beauty_plugin_dir}")
    set(_beauty_stage_data_dir "${_beauty_data_dir}")
  endif()

  install(
    TARGETS ${TARGET_NAME}
    RUNTIME DESTINATION "${_beauty_plugin_dir}"
    LIBRARY DESTINATION "${_beauty_plugin_dir}"
  )
  install(DIRECTORY data/ DESTINATION "${_beauty_data_dir}")

  # Local staging directory for quick runtime testing.  On Windows with the
  # OBS 33 layout this mirrors a portable OBS tree: rundir/plugins/<name>/...
  add_custom_command(
    TARGET ${TARGET_NAME}
    POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${CMAKE_BINARY_DIR}/rundir/${_beauty_stage_plugin_dir}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${CMAKE_BINARY_DIR}/rundir/${_beauty_stage_data_dir}"
    COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:${TARGET_NAME}>"
            "${CMAKE_BINARY_DIR}/rundir/${_beauty_stage_plugin_dir}/"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/data"
            "${CMAKE_BINARY_DIR}/rundir/${_beauty_stage_data_dir}"
    VERBATIM
  )
endif()
