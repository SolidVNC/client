# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial

# The two programs use the same windows.
add_library(solidvnc_gui STATIC
  artwork.cpp
  bitmap.cpp
  chat_window.cpp
  clipboard.cpp
  computer_dialog.cpp
  cursor.cpp
  dialogs.cpp
  files_window.cpp
  process.cpp
  remote_view.cpp
  side_window.cpp
  sign_in_dialogs.cpp
  style.cpp
  viewer_app.cpp
  viewer_frame.cpp
  window_bars.cpp)
target_link_libraries(solidvnc_gui PUBLIC solidvnc_viewer solidvnc_mfc)
if(APPLE)
  target_sources(solidvnc_gui PRIVATE system_links_mac.cpp)
  target_link_libraries(solidvnc_gui PUBLIC "-framework CoreServices")
else()
  target_sources(solidvnc_gui PRIVATE system_links_other.cpp)
endif()
solidvnc_options(solidvnc_gui)

set(resources solidvnc.rc res/solidvnc.ico res/solidvnc.manifest resource.h)

add_executable(solidvnc WIN32 launcher_main.cpp)
target_link_libraries(solidvnc PRIVATE solidvnc_gui)
solidvnc_options(solidvnc)
solidvnc_add_resources(solidvnc ${resources})

add_executable(solidvnc-manager WIN32 manager_main.cpp manager_dialog.cpp)
target_link_libraries(solidvnc-manager PRIVATE solidvnc_gui)
solidvnc_options(solidvnc-manager)
solidvnc_add_resources(solidvnc-manager manager.rc ${resources})
if(solidvnc_dos)
  # A DOS name has a maximum of 8 characters.
  set_target_properties(solidvnc-manager PROPERTIES OUTPUT_NAME svncmgr)
endif()
