# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial

# The windows are a library, because the connection manager will use them too.
add_library(solidvnc_gui STATIC
  artwork.cpp
  clipboard.cpp
  cursor.cpp
  dialogs.cpp
  remote_view.cpp
  style.cpp
  viewer_frame.cpp)
target_link_libraries(solidvnc_gui PUBLIC solidvnc_viewer solidvnc_mfc)
solidvnc_options(solidvnc_gui)

add_executable(solidvnc WIN32 launcher_main.cpp)
target_link_libraries(solidvnc PRIVATE solidvnc_gui)
solidvnc_options(solidvnc)
solidvnc_add_resources(solidvnc solidvnc.rc
  res/solidvnc.ico res/solidvnc.manifest resource.h)
