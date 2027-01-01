# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
cmake_minimum_required(VERSION 3.24)
project(solidvnc-client VERSION 0.1.0 LANGUAGES C CXX)

option(SOLIDVNC_TESTS "Build the tests" ON)
option(SOLIDVNC_GUI "Build the program with windows" ON)
option(SOLIDVNC_RDP "Use FreeRDP 3 for RDP servers" OFF)
option(SOLIDVNC_BENCH "Build the benchmarks" OFF)
option(SOLIDVNC_WERROR "Stop the build on a compiler warning" OFF)
set(SOLIDVNC_SANITIZE "" CACHE STRING "Sanitizers for all targets, for example address,undefined")

if(SOLIDVNC_SANITIZE)
  add_compile_options(-fsanitize=${SOLIDVNC_SANITIZE} -fno-sanitize-recover=all -g)
  add_link_options(-fsanitize=${SOLIDVNC_SANITIZE})
endif()
# Windows 95 has no Unicode functions. All other systems use them.
if(WIN32 AND NOT CLANG_RETRO_TARGET STREQUAL "win95")
  add_compile_definitions(UNICODE _UNICODE)
endif()

# Refer to cmake/rdp.cmake for these two.
include(CMakeDependentOption)
cmake_dependent_option(SOLIDVNC_RDP_SHARED "Put RDP in a library of its own" "${SOLIDVNC_GUI}"
  "SOLIDVNC_RDP;NOT WIN32" OFF)
set(SOLIDVNC_RDP_LIBRARY "" CACHE FILEPATH "The RDP library for macOS, from a Mac")
if(SOLIDVNC_RDP_SHARED)
  set(CMAKE_POSITION_INDEPENDENT_CODE ON)
endif()

string(REGEX MATCH "-msdos" solidvnc_dos "${CLANG_RETRO_TRIPLE}")
# These are the targets of cmake/old-mac.cmake.
string(REGEX MATCH "^(m68k|powerpc)-apple-macos9?$" solidvnc_classic_mac "${CLANG_RETRO_TRIPLE}")
string(REGEX MATCH "^(m68k|powerpc)-apple-macos9?$|-apple-macosx" solidvnc_old_mac "${CLANG_RETRO_TRIPLE}")
if((solidvnc_dos OR solidvnc_old_mac) AND SOLIDVNC_RDP)
  message(FATAL_ERROR "FreeRDP is not available for this system. Set SOLIDVNC_RDP to OFF.")
endif()

include(cmake/dependencies.cmake)

add_library(solidvnc_viewer STATIC
  src/viewer/chat_log.cpp
  src/viewer/command_line.cpp
  src/viewer/computer_list.cpp
  src/viewer/computer_name.cpp
  src/viewer/connection_file.cpp
  src/viewer/gateway.cpp
  src/viewer/keyboard.cpp
  src/viewer/locked_settings.cpp
  src/viewer/options.cpp
  src/viewer/page_pdf.cpp
  src/viewer/print_queue.cpp
  src/viewer/scaler.cpp
  src/viewer/server_address.cpp
  src/viewer/server_link.cpp
  src/viewer/server_trust.cpp
  src/viewer/session_factory.cpp
  src/viewer/session_recording.cpp
  src/viewer/single_sign_on.cpp
  src/viewer/sound_output.cpp
  src/viewer/thumbnail.cpp
  src/viewer/text_lines.cpp
  src/viewer/transfer_list.cpp
  src/viewer/unicode.cpp
  src/viewer/vector_shape.cpp
  src/viewer/view_layout.cpp
  src/viewer/viewer_connection.cpp)
target_include_directories(solidvnc_viewer PUBLIC src)
target_link_libraries(solidvnc_viewer PUBLIC solidvnc::rfb solidvnc::files solidvnc::p2p solidvnc::policy solidvnc::print solidvnc::record solidvnc::sso
  PRIVATE solidvnc::ica solidvnc::video solidvnc_zlib)
target_compile_definitions(solidvnc_viewer PUBLIC SOLIDVNC_VERSION="${PROJECT_VERSION}")
if(SOLIDVNC_RDP)
  include(cmake/rdp.cmake)
  target_link_libraries(solidvnc_viewer PRIVATE solidvnc_client_rdp)
  target_compile_definitions(solidvnc_viewer PRIVATE SOLIDVNC_RDP)
else()
  # The RDP client of the core, for the systems that do not have FreeRDP.
  target_link_libraries(solidvnc_viewer PRIVATE solidvnc::rdp_native)
endif()
# Each system has its own sound device and its own printers.
if(WIN32)
  target_sources(solidvnc_viewer PRIVATE src/viewer/printer_output_windows.cpp src/viewer/sound_output_windows.cpp)
  target_link_libraries(solidvnc_viewer PUBLIC gdi32 winmm winspool)
elseif(APPLE AND solidvnc_old_mac)
  target_sources(solidvnc_viewer PRIVATE src/viewer/printer_output_cups.cpp src/viewer/sound_output_mac_old.cpp)
  target_link_libraries(solidvnc_viewer PUBLIC "-framework AudioUnit" "-framework CoreServices")
elseif(APPLE)
  # CUPS is a part of macOS, but not of iOS.
  target_sources(solidvnc_viewer PRIVATE src/viewer/sound_output_mac.cpp
    $<IF:$<BOOL:${IOS}>,src/viewer/printer_output_none.cpp,src/viewer/printer_output_cups.cpp>)
  target_link_libraries(solidvnc_viewer PUBLIC "-framework AudioToolbox")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_sources(solidvnc_viewer PRIVATE src/viewer/printer_output_cups.cpp src/viewer/sound_output_linux.cpp)
  target_link_libraries(solidvnc_viewer PUBLIC ${CMAKE_DL_LIBS})
elseif(ANDROID)
  target_sources(solidvnc_viewer PRIVATE src/viewer/printer_output_none.cpp src/viewer/sound_output_android.cpp)
  target_link_libraries(solidvnc_viewer PUBLIC aaudio)
else()
  target_sources(solidvnc_viewer PRIVATE src/viewer/printer_output_none.cpp src/viewer/sound_output_none.cpp)
endif()
solidvnc_options(solidvnc_viewer)

add_library(solidvnc_console STATIC
  src/cli/actions.cpp
  src/cli/console.cpp
  src/cli/console_viewer.cpp
  src/cli/png.cpp)
target_link_libraries(solidvnc_console PUBLIC solidvnc_viewer PRIVATE solidvnc_zlib)
if(WIN32)
  target_link_libraries(solidvnc_console PRIVATE shell32)
endif()
solidvnc_options(solidvnc_console)

if(NOT solidvnc_classic_mac)  # This system has no command line.
  add_executable(solidvnc-cli src/cli/main.cpp)
  target_link_libraries(solidvnc-cli PRIVATE solidvnc_console)
  solidvnc_options(solidvnc-cli)
endif()
if(solidvnc_dos)
  set_target_properties(solidvnc-cli PROPERTIES OUTPUT_NAME svnccli)
endif()

if(SOLIDVNC_GUI)
  include(cmake/mfc.cmake)
  add_subdirectory(src/gui)
endif()
include(cmake/notices.cmake)
if(SOLIDVNC_GUI AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
  include(cmake/packaging.cmake)
endif()
if(SOLIDVNC_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
if(SOLIDVNC_BENCH)
  add_subdirectory(bench)
endif()
