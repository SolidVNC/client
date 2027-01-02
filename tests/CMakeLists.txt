# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial

# The synthetic screens and the server data of the core are useful here also.
set(core_support ${solidvnc_core_SOURCE_DIR}/tests/support)
add_library(solidvnc_client_test_support STATIC
  ${core_support}/encoders.cpp ${core_support}/fake_server.cpp ${core_support}/screens.cpp
  support/local_server.cpp support/solidvnc_server.cpp)
target_include_directories(solidvnc_client_test_support PUBLIC support ${core_support}
  ${solidvnc_core_SOURCE_DIR}/src/p2p
  PRIVATE ${solidvnc_core_SOURCE_DIR}/src/rfb)
target_link_libraries(solidvnc_client_test_support PUBLIC solidvnc_viewer PRIVATE solidvnc_zlib solidvnc_zstd)
if(WIN32)
  target_link_libraries(solidvnc_client_test_support PRIVATE wsock32)
endif()
solidvnc_options(solidvnc_client_test_support)

# Add one test program for one library.
#
# Parameters:
#   name  The name of the library.
#   ARGN  The source files.
function(solidvnc_test name)
  add_executable(test_${name} ${solidvnc_core_SOURCE_DIR}/tests/main.cpp ${ARGN})
  target_link_libraries(test_${name} PRIVATE
    solidvnc_${name} solidvnc_client_test_support solidvnc_doctest)
  solidvnc_options(test_${name})
  add_test(NAME ${name} COMMAND test_${name})
endfunction()

# A SolidVNC server for tests/gui/run.sh.
add_executable(test_server support/test_server.cpp)
target_link_libraries(test_server PRIVATE solidvnc_client_test_support)
solidvnc_options(test_server)

solidvnc_test(viewer
  viewer/test_chat.cpp
  viewer/test_sign_in.cpp
  viewer/test_computer_list.cpp
  viewer/test_connection.cpp
  viewer/test_files.cpp
  viewer/test_gateway.cpp
  viewer/test_keyboard.cpp
  viewer/test_link.cpp
  viewer/test_locked_settings.cpp
  viewer/test_picture.cpp
  viewer/test_printing.cpp
  viewer/test_recording.cpp
  viewer/test_settings.cpp
  viewer/test_shape.cpp
  viewer/test_sound.cpp
  viewer/test_thumbnail.cpp
  viewer/test_video.cpp
  viewer/test_wake.cpp)
target_link_libraries(test_viewer PRIVATE solidvnc::ica solidvnc_zlib)
solidvnc_test(console cli/test_console.cpp)
target_link_libraries(test_console PRIVATE solidvnc_zlib)
