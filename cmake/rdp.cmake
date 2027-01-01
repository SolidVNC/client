# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Give the RDP library of the core to the programs.
#
# On macOS and Linux, FreeRDP has a library (WinPR) with the names of Win32
# functions, for example CloseHandle. The Win32 layer of MFC has the same
# names. If they are in one program, each part calls the functions of the
# other part. Thus RDP and FreeRDP are in a shared library of their own.
#
# Targets:
#   solidvnc_client_rdp  Has the class solidvnc::rdp::ClientSession.

if(WIN32 OR NOT SOLIDVNC_GUI)
  # Windows itself has these functions, and there is only one of each. A build
  # without windows has no MFC.
  add_library(solidvnc_client_rdp ALIAS solidvnc_rdp)
  return()
endif()

file(WRITE "${CMAKE_BINARY_DIR}/rdp_module.cpp" "// All of the code comes from the library of the core.\n")
add_library(solidvnc_client_rdp SHARED "${CMAKE_BINARY_DIR}/rdp_module.cpp")
set_target_properties(solidvnc_client_rdp PROPERTIES OUTPUT_NAME solidvnc-rdp)
target_link_libraries(solidvnc_client_rdp PRIVATE "$<LINK_LIBRARY:WHOLE_ARCHIVE,solidvnc::rdp>")
target_include_directories(solidvnc_client_rdp INTERFACE "${solidvnc_core_SOURCE_DIR}/include")

# Hide the names of the static libraries in a program from FreeRDP. macOS
# does not need this, because each library there knows the origin of a name.
if(NOT APPLE)
  target_link_options(solidvnc_client_rdp INTERFACE "LINKER:--exclude-libs,libwinport.a:libmfcu.a")
endif()
