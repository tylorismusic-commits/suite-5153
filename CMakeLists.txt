cmake_minimum_required(VERSION 3.16)
project(suite_5153 VERSION 0.1.0 LANGUAGES CXX)

if(APPLE)
  enable_language(OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
include(GNUInstallDirs)
enable_testing()

set(CLAP_DIR "${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/clap"
    CACHE PATH "Directory where the CLAP bundle is installed")
set(LV2_DIR "${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/lv2"
    CACHE PATH "Directory where the LV2 bundle is installed")

find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)
pkg_check_modules(CAIRO REQUIRED IMPORTED_TARGET cairo)
pkg_check_modules(FREETYPE REQUIRED IMPORTED_TARGET freetype2)
pkg_check_modules(FFTW3F REQUIRED IMPORTED_TARGET fftw3f)
pkg_check_modules(SAMPLERATE REQUIRED IMPORTED_TARGET samplerate)
if(NOT APPLE)
  pkg_check_modules(X11 REQUIRED IMPORTED_TARGET x11)
  pkg_check_modules(LV2 REQUIRED IMPORTED_TARGET lv2)
  pkg_check_modules(LILV QUIET IMPORTED_TARGET lilv-0)
endif()

set(AMP_DSP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/amp-dsp EXCLUDE_FROM_ALL)

set(S5153_DSP_INCLUDES
  "${CMAKE_SOURCE_DIR}/src"
  "${CMAKE_SOURCE_DIR}/third_party/amp-dsp/include"
  "${CMAKE_SOURCE_DIR}/third_party/pedal-dsp/include"
  "${CMAKE_SOURCE_DIR}/third_party/pedal-dsp/third_party/guitarix/plugins"
  "${CMAKE_SOURCE_DIR}/third_party/hearth-dsp/include")

# Header-only glue over amp-dsp + pedal-dsp; drive808.cpp provides the TS9
# nonlinear table bridge used by the pedal page.
add_library(s5153_dsp STATIC
  third_party/pedal-dsp/src/drive808.cpp)
target_include_directories(s5153_dsp PUBLIC ${S5153_DSP_INCLUDES})
target_link_libraries(s5153_dsp PUBLIC
  amp_dsp PkgConfig::FFTW3F PkgConfig::SAMPLERATE Threads::Threads)
target_compile_features(s5153_dsp PUBLIC cxx_std_17)
set_target_properties(s5153_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(S5153_UI_SOURCES src/ui/panel.cpp)

function(s5153_plugin_settings target)
  target_compile_features(${target} PRIVATE cxx_std_17)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(${target} PRIVATE -Wall -Wextra -fvisibility=hidden)
  endif()
endfunction()

# Asset trees copied into the bundle's resources directory.  The panel expects
# fonts/, ui/ and irs/ directly under the resource dir.
set(S5153_RESOURCE_TREES fonts ui irs)

# ---------------------------------------------------------------------------
# CLAP
# ---------------------------------------------------------------------------
if(APPLE)
  add_library(suite_5153 MODULE
    src/clap/suite_5153_clap.cpp
    ${S5153_UI_SOURCES}
    src/ui/cocoa_view.mm)
  target_include_directories(suite_5153 PRIVATE
    "${CMAKE_SOURCE_DIR}/src"
    "${CMAKE_SOURCE_DIR}/third_party/clap/include")
  target_compile_definitions(suite_5153 PRIVATE SUITE_MACOS_COCOA=1)
  target_compile_options(suite_5153 PRIVATE -fobjc-arc)
  target_link_libraries(suite_5153 PRIVATE
    s5153_dsp PkgConfig::CAIRO PkgConfig::FREETYPE
    "-framework Cocoa" "-framework CoreGraphics" "-framework QuartzCore"
    Threads::Threads ${CMAKE_DL_LIBS})
  s5153_plugin_settings(suite_5153)
  set_target_properties(suite_5153 PROPERTIES
    PREFIX "" OUTPUT_NAME "Suite5153" SUFFIX ".dylib"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/macos")

  set(S5153_CLAP_BUNDLE "${CMAKE_BINARY_DIR}/clap/Suite5153.clap")
  find_program(DYLIBBUNDLER dylibbundler)
  add_custom_target(suite_5153_bundle ALL
    COMMAND ${CMAKE_COMMAND} -E remove_directory "${S5153_CLAP_BUNDLE}"
    COMMAND ${CMAKE_COMMAND} -E make_directory
            "${S5153_CLAP_BUNDLE}/Contents/MacOS"
    COMMAND ${CMAKE_COMMAND} -E copy
            "$<TARGET_FILE:suite_5153>"
            "${S5153_CLAP_BUNDLE}/Contents/MacOS/Suite5153"
    COMMAND ${CMAKE_COMMAND} -E copy
            "${CMAKE_SOURCE_DIR}/packaging/macos/Info.plist"
            "${S5153_CLAP_BUNDLE}/Contents/Info.plist"
    COMMAND ${CMAKE_COMMAND} -E make_directory
            "${S5153_CLAP_BUNDLE}/Contents/Resources/Suite5153.resources"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/assets/fonts"
            "${S5153_CLAP_BUNDLE}/Contents/Resources/Suite5153.resources/fonts"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/assets/ui"
            "${S5153_CLAP_BUNDLE}/Contents/Resources/Suite5153.resources/ui"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/assets/irs"
            "${S5153_CLAP_BUNDLE}/Contents/Resources/Suite5153.resources/irs"
    DEPENDS suite_5153 "${CMAKE_SOURCE_DIR}/packaging/macos/Info.plist")
  if(DYLIBBUNDLER)
    add_custom_command(TARGET suite_5153_bundle POST_BUILD
      COMMAND "${DYLIBBUNDLER}" -od -b
              -x "${S5153_CLAP_BUNDLE}/Contents/MacOS/Suite5153"
              -d "${S5153_CLAP_BUNDLE}/Contents/Frameworks"
              -p "@loader_path/../Frameworks")
  endif()
  install(DIRECTORY "${S5153_CLAP_BUNDLE}" DESTINATION "${CLAP_DIR}")
else()
  add_library(suite_5153 MODULE
    src/clap/suite_5153_clap.cpp
    ${S5153_UI_SOURCES})
  target_include_directories(suite_5153 PRIVATE
    "${CMAKE_SOURCE_DIR}/src"
    "${CMAKE_SOURCE_DIR}/third_party/clap/include")
  target_link_libraries(suite_5153 PRIVATE
    s5153_dsp PkgConfig::CAIRO PkgConfig::FREETYPE PkgConfig::X11
    Threads::Threads ${CMAKE_DL_LIBS})
  s5153_plugin_settings(suite_5153)
  set_target_properties(suite_5153 PROPERTIES
    PREFIX "" OUTPUT_NAME "Suite5153" SUFFIX ".clap"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/clap")

  set(S5153_CLAP_BUNDLE "${CMAKE_BINARY_DIR}/clap/Suite5153.clap")
  set(S5153_ASSET_DIR "${CMAKE_BINARY_DIR}/clap/Suite5153.clap.resources")
  add_custom_target(suite_5153_bundle ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory "${S5153_ASSET_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/assets/fonts" "${S5153_ASSET_DIR}/fonts"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/assets/ui" "${S5153_ASSET_DIR}/ui"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/assets/irs" "${S5153_ASSET_DIR}/irs"
    DEPENDS suite_5153)

  install(TARGETS suite_5153 LIBRARY DESTINATION "${CLAP_DIR}")
  install(DIRECTORY assets/fonts assets/ui assets/irs
          DESTINATION "${CLAP_DIR}/Suite5153.clap.resources")
endif()

# ---------------------------------------------------------------------------
# VST3 and (on macOS) AUv2 projections (clap-wrapper hosts the CLAP)
# ---------------------------------------------------------------------------
option(S5153_BUILD_WRAPPERS "Build the VST3/standalone (and macOS AUv2) wrappers" ON)
if(S5153_BUILD_WRAPPERS)
  set(CLAP_SDK_ROOT "${CMAKE_SOURCE_DIR}/third_party/clap" CACHE PATH "" FORCE)
  set(VST3_SDK_ROOT "${CMAKE_SOURCE_DIR}/third_party/vst3sdk" CACHE PATH "" FORCE)
  set(CLAP_WRAPPER_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  # clap-wrapper 0.18 uses an unqualified `iid` in its VST3 queryInterface
  # templates.  Newer compilers (GCC 16 and recent AppleClang) reject it as
  # ambiguous with the Steinberg interface iids; pass the `_iid` argument.
  set(_cw_vst3_header
    "${CMAKE_SOURCE_DIR}/third_party/clap-wrapper/src/wrapasvst3.h")
  if(EXISTS "${_cw_vst3_header}")
    file(READ "${_cw_vst3_header}" _cw_vst3_text)
    if(_cw_vst3_text MATCHES "iidEqual\\(iid,")
      string(REPLACE "iidEqual(iid," "iidEqual(_iid," _cw_vst3_text "${_cw_vst3_text}")
      file(WRITE "${_cw_vst3_header}" "${_cw_vst3_text}")
      message(STATUS "clap-wrapper: patched wrapasvst3.h for iid lookup")
    endif()
  endif()

  if(APPLE)
    # VST3/AU wrappers load their own embedded copy of the CLAP bundle.
    set(CLAP_WRAPPER_DOWNLOAD_DEPENDENCIES ON CACHE BOOL "" FORCE)
  else()
    set(CLAP_WRAPPER_STANDALONE_X11_HIDE_STRIP OFF CACHE BOOL "" FORCE)

    # Keep an explicit arrow cursor on the standalone X11 host window (and the
    # plugin container window it parents) so XWayland compositors cannot drop it.
    set(_cw_x11_gui
      "${CMAKE_SOURCE_DIR}/third_party/clap-wrapper/src/detail/standalone/linux/x11_gui.cpp")
    if(EXISTS "${_cw_x11_gui}")
      file(READ "${_cw_x11_gui}" _cw_x11_gui_text)
      if(NOT _cw_x11_gui_text MATCHES "S5153_DEFAULT_CURSOR")
        string(REPLACE "#include <X11/Xutil.h>"
          "#include <X11/Xutil.h>\n#include <X11/cursorfont.h>"
          _cw_x11_gui_text "${_cw_x11_gui_text}")
        string(REPLACE
          "  gc = XCreateGC(display, window, 0, nullptr);"
          "  gc = XCreateGC(display, window, 0, nullptr);\n  // S5153_DEFAULT_CURSOR: pin the standard arrow cursor on the host window.\n  XDefineCursor(display, window, XCreateFontCursor(display, XC_left_ptr));"
          _cw_x11_gui_text "${_cw_x11_gui_text}")
        file(WRITE "${_cw_x11_gui}" "${_cw_x11_gui_text}")
        message(STATUS "clap-wrapper: pinned default cursor on standalone X11 window")
      endif()
    endif()
  endif()

  add_subdirectory(third_party/clap-wrapper EXCLUDE_FROM_ALL)

  add_library(suite_5153_vst3 MODULE)
  if(APPLE)
    add_dependencies(suite_5153_vst3 suite_5153_bundle)
    target_add_vst3_wrapper(
      TARGET suite_5153_vst3
      OUTPUT_NAME "Suite5153"
      BUNDLE_IDENTIFIER "com.tylorismusic.suite5153"
      BUNDLE_VERSION "${PROJECT_VERSION}"
      ASSET_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/vst3"
      MACOS_EMBEDDED_CLAP_LOCATION "${S5153_CLAP_BUNDLE}")
  else()
    target_add_vst3_wrapper(
      TARGET suite_5153_vst3
      OUTPUT_NAME "Suite5153"
      BUNDLE_IDENTIFIER "com.tylorismusic.suite5153"
      BUNDLE_VERSION "${PROJECT_VERSION}"
      ASSET_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/vst3")
    add_dependencies(suite_5153_vst3 suite_5153)
  endif()
  if(TARGET base-sdk-vst3)
    set_target_properties(base-sdk-vst3 PROPERTIES POSITION_INDEPENDENT_CODE ON)
  endif()

  if(APPLE)
    set(S5153_VST3_BUNDLE "${CMAKE_BINARY_DIR}/vst3/Suite5153.vst3")
    set(S5153_AUV2_BUNDLE "${CMAKE_BINARY_DIR}/au/Suite5153.component")

    add_library(suite_5153_auv2 MODULE)
    add_dependencies(suite_5153_auv2 suite_5153_bundle)
    target_add_auv2_wrapper(TARGET suite_5153_auv2
      OUTPUT_NAME "Suite5153"
      BUNDLE_IDENTIFIER "com.tylorismusic.suite5153"
      BUNDLE_VERSION "${PROJECT_VERSION}"
      MANUFACTURER_NAME "tylorismusic"
      MANUFACTURER_CODE "Tylr"
      SUBTYPE_CODE "S5Su"
      INSTRUMENT_TYPE "aufx"
      MACOS_EMBEDDED_CLAP_LOCATION "${S5153_CLAP_BUNDLE}")
    # The AUv2 build helper loads the CLAP bundle to read its metadata, and
    # clap-wrapper only orders it after the CLAP library -- not after our bundle
    # target, whose POST_BUILD runs dylibbundler over the same bundle.  Without
    # this the helper can dlopen a bundle that is being rewritten (SIGSEGV).
    add_dependencies(suite_5153_auv2-build-helper suite_5153_bundle)
    set_target_properties(suite_5153_auv2 PROPERTIES
      LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/au")

    # The wrapper generates Contents/Info.plist with its AudioComponents entry
    # at build time and copies it PRE_BUILD, but CMake writes its own default
    # bundle plist when the wrapper links -- and only then.  An always-run
    # target installs the generated plist after every build; the signing target
    # depends on it, so the signature covers it.
    add_custom_target(suite_5153_auv2_plist ALL
      COMMAND ${CMAKE_COMMAND} -E copy
              "${CMAKE_BINARY_DIR}/suite_5153_auv2-build-helper-output/auv2_Info.plist"
              "$<TARGET_BUNDLE_DIR:suite_5153_auv2>/Contents/Info.plist"
      COMMENT "Installing the generated AUv2 Info.plist"
      DEPENDS suite_5153_auv2)

    # Embedding the CLAP happens PRE_BUILD, which invalidates any signature the
    # wrapper had, so re-sign the finished bundles.
    find_program(CODESIGN codesign)
    if(CODESIGN)
      add_custom_target(suite_5153_vst3_sign ALL
        COMMAND "${CODESIGN}" --force --deep --sign - "${S5153_VST3_BUNDLE}"
        COMMENT "Ad-hoc signing ${S5153_VST3_BUNDLE}"
        DEPENDS suite_5153_vst3
        VERBATIM)
      add_custom_target(suite_5153_auv2_sign ALL
        COMMAND "${CODESIGN}" --force --deep --sign - "${S5153_AUV2_BUNDLE}"
        COMMENT "Ad-hoc signing ${S5153_AUV2_BUNDLE}"
        DEPENDS suite_5153_auv2
        VERBATIM)
      add_dependencies(suite_5153_auv2_sign suite_5153_auv2_plist)
    endif()

    # clap-wrapper embeds the CLAP and reads its metadata in PRE_BUILD steps,
    # and add_dependencies only *orders* the build -- it does not re-link the
    # wrapper when the CLAP changes.  Touching a source that both wrappers
    # compile forces a re-link, which re-runs the embed and metadata helper.
    file(WRITE "${CMAKE_BINARY_DIR}/wrapper_stamp.cpp" "// wrapper build stamp\n")
    add_custom_target(suite_5153_wrapper_stamp ALL
      COMMAND ${CMAKE_COMMAND} -E touch "${CMAKE_BINARY_DIR}/wrapper_stamp.cpp"
      COMMENT "Stamping the wrapper rebuild")
    foreach(_wrapper suite_5153_vst3 suite_5153_auv2)
      target_sources(${_wrapper} PRIVATE "${CMAKE_BINARY_DIR}/wrapper_stamp.cpp")
      add_dependencies(${_wrapper} suite_5153_wrapper_stamp)
    endforeach()

    install(DIRECTORY "${S5153_AUV2_BUNDLE}"
            DESTINATION "${CMAKE_INSTALL_LIBDIR}/au/tylorismusic")
  else()
    add_executable(suite_5153_standalone)
    target_add_standalone_wrapper(
      TARGET suite_5153_standalone
      OUTPUT_NAME "Suite5153"
      BUNDLE_IDENTIFIER "com.tylorismusic.suite5153.standalone"
      BUNDLE_VERSION "${PROJECT_VERSION}"
      HOSTED_CLAP_NAME "Suite5153"
      PLUGIN_INDEX 0
      PLUGIN_ID "com.tylorismusic.suite5153"
      WINDOW_SIZE "1600x1000"
      BACKGROUND_COLOR "#0b0d10")
    add_dependencies(suite_5153_standalone suite_5153)
    install(TARGETS suite_5153_standalone
            RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
  endif()

  install(DIRECTORY "${CMAKE_BINARY_DIR}/vst3/Suite5153.vst3"
          DESTINATION "${CMAKE_INSTALL_LIBDIR}/vst3/tylorismusic")
endif()

# ---------------------------------------------------------------------------
# LV2 bundle (Linux/X11 only)
# ---------------------------------------------------------------------------
if(NOT APPLE)
  set(LV2_BUNDLE_DIR "${CMAKE_BINARY_DIR}/lv2/Suite5153.lv2")

  add_library(suite_5153_lv2 MODULE src/suite_5153_lv2.cpp)
  target_include_directories(suite_5153_lv2 PRIVATE
    "${CMAKE_SOURCE_DIR}/src"
    "${CMAKE_SOURCE_DIR}/third_party/clap/include")
  target_link_libraries(suite_5153_lv2 PRIVATE s5153_dsp PkgConfig::LV2 Threads::Threads)
  s5153_plugin_settings(suite_5153_lv2)
  set_target_properties(suite_5153_lv2 PROPERTIES
    PREFIX "" OUTPUT_NAME "suite_5153" SUFFIX ".so"
    LIBRARY_OUTPUT_DIRECTORY "${LV2_BUNDLE_DIR}")

  add_library(suite_5153_lv2_ui MODULE src/ui/lv2_ui.cpp ${S5153_UI_SOURCES})
  target_include_directories(suite_5153_lv2_ui PRIVATE
    "${CMAKE_SOURCE_DIR}/src"
    "${CMAKE_SOURCE_DIR}/third_party/clap/include")
  target_link_libraries(suite_5153_lv2_ui PRIVATE
    s5153_dsp PkgConfig::CAIRO PkgConfig::FREETYPE PkgConfig::X11
    PkgConfig::LV2 Threads::Threads)
  s5153_plugin_settings(suite_5153_lv2_ui)
  set_target_properties(suite_5153_lv2_ui PROPERTIES
    PREFIX "" OUTPUT_NAME "suite_5153_ui" SUFFIX ".so"
    LIBRARY_OUTPUT_DIRECTORY "${LV2_BUNDLE_DIR}")

  add_custom_target(suite_5153_lv2_bundle ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory "${LV2_BUNDLE_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/lv2/manifest.ttl"
            "${CMAKE_SOURCE_DIR}/lv2/suite_5153.ttl"
            "${LV2_BUNDLE_DIR}/"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/assets/fonts" "${LV2_BUNDLE_DIR}/fonts"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/assets/ui" "${LV2_BUNDLE_DIR}/ui"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/assets/irs" "${LV2_BUNDLE_DIR}/irs"
    DEPENDS suite_5153_lv2 suite_5153_lv2_ui)

  install(TARGETS suite_5153_lv2 suite_5153_lv2_ui
          LIBRARY DESTINATION "${LV2_DIR}/Suite5153.lv2")
  install(DIRECTORY assets/fonts assets/ui assets/irs
          DESTINATION "${LV2_DIR}/Suite5153.lv2")
  install(FILES lv2/manifest.ttl lv2/suite_5153.ttl
          DESTINATION "${LV2_DIR}/Suite5153.lv2")
endif()

# ---------------------------------------------------------------------------
# Tests and preview tools
# ---------------------------------------------------------------------------
add_executable(s5153_engine_test tests/test_engine.cpp)
target_link_libraries(s5153_engine_test PRIVATE s5153_dsp PkgConfig::CAIRO)
target_compile_features(s5153_engine_test PRIVATE cxx_std_17)
add_test(NAME s5153_engine COMMAND s5153_engine_test "${CMAKE_SOURCE_DIR}/assets")

add_executable(s5153_panel_test tests/test_panel.cpp ${S5153_UI_SOURCES})
target_include_directories(s5153_panel_test PRIVATE "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(s5153_panel_test PRIVATE s5153_dsp PkgConfig::CAIRO PkgConfig::FREETYPE)
target_compile_features(s5153_panel_test PRIVATE cxx_std_17)
add_test(NAME s5153_panel COMMAND s5153_panel_test "${CMAKE_SOURCE_DIR}/assets")

add_executable(s5153_ui_preview tests/ui_preview.cpp ${S5153_UI_SOURCES})
target_include_directories(s5153_ui_preview PRIVATE "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(s5153_ui_preview PRIVATE
  s5153_dsp PkgConfig::CAIRO PkgConfig::FREETYPE)
target_compile_features(s5153_ui_preview PRIVATE cxx_std_17)

add_executable(s5153_clap_host_test tests/clap_host_test.cpp)
target_include_directories(s5153_clap_host_test PRIVATE
  "${CMAKE_SOURCE_DIR}/src"
  "${CMAKE_SOURCE_DIR}/third_party/clap/include")
target_compile_features(s5153_clap_host_test PRIVATE cxx_std_17)
add_dependencies(s5153_clap_host_test suite_5153_bundle)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(s5153_clap_host_test PRIVATE -Wall -Wextra -UNDEBUG)
endif()
if(APPLE)
  add_test(NAME s5153_clap_host
    COMMAND s5153_clap_host_test
      "${S5153_CLAP_BUNDLE}/Contents/MacOS/Suite5153")
else()
  add_test(NAME s5153_clap_host
    COMMAND s5153_clap_host_test "${CMAKE_BINARY_DIR}/clap/Suite5153.clap")
endif()

if(NOT APPLE)
  add_executable(s5153_clap_gui_host_test tests/clap_gui_host_test.cpp)
  target_include_directories(s5153_clap_gui_host_test PRIVATE
    "${CMAKE_SOURCE_DIR}/src"
    "${CMAKE_SOURCE_DIR}/third_party/clap/include")
  target_link_libraries(s5153_clap_gui_host_test PRIVATE PkgConfig::X11 ${CMAKE_DL_LIBS})
  target_compile_features(s5153_clap_gui_host_test PRIVATE cxx_std_17)
  add_dependencies(s5153_clap_gui_host_test suite_5153_bundle)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(s5153_clap_gui_host_test PRIVATE -UNDEBUG)
  endif()
  add_test(NAME s5153_clap_gui_host
    COMMAND s5153_clap_gui_host_test "${CMAKE_BINARY_DIR}/clap/Suite5153.clap")
endif()

add_executable(s5153_voicing_render tools/voicing_render.cpp third_party/pedal-dsp/src/drive808.cpp)
target_include_directories(s5153_voicing_render PRIVATE ${S5153_DSP_INCLUDES})
target_link_libraries(s5153_voicing_render PRIVATE
  amp_dsp PkgConfig::FFTW3F PkgConfig::SAMPLERATE Threads::Threads)
target_compile_features(s5153_voicing_render PRIVATE cxx_std_17)

add_executable(s5153_render tools/render_wav.cpp third_party/pedal-dsp/src/drive808.cpp)
target_include_directories(s5153_render PRIVATE ${S5153_DSP_INCLUDES})
target_link_libraries(s5153_render PRIVATE
  amp_dsp PkgConfig::FFTW3F PkgConfig::SAMPLERATE Threads::Threads)
target_compile_features(s5153_render PRIVATE cxx_std_17)

if(NOT APPLE AND LILV_FOUND)
  add_executable(s5153_lv2_host_test tests/lv2_host_test.cpp)
  target_include_directories(s5153_lv2_host_test PRIVATE
    "${CMAKE_SOURCE_DIR}/src"
    "${CMAKE_SOURCE_DIR}/third_party/clap/include")
  target_link_libraries(s5153_lv2_host_test PRIVATE PkgConfig::LILV)
  target_compile_features(s5153_lv2_host_test PRIVATE cxx_std_17)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(s5153_lv2_host_test PRIVATE -UNDEBUG)
  endif()
  add_dependencies(s5153_lv2_host_test suite_5153_lv2_bundle)
  add_test(NAME s5153_lv2_host
    COMMAND s5153_lv2_host_test "${LV2_BUNDLE_DIR}")
endif()
