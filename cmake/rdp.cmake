# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Give the RDP library of the core to the programs.
#
# On macOS and Linux, FreeRDP has a library (WinPR) with the names of Win32
# functions, for example CloseHandle. The Win32 layer of MFC has the same
# names. If they are in one program, each part calls the functions of the
# other part. Thus RDP and FreeRDP are in a shared library of their own.
#
# The library for macOS comes from a Mac, because only a Mac can build FreeRDP
# for it. To build only the library, set SOLIDVNC_GUI to OFF and
# SOLIDVNC_RDP_SHARED to ON. Give the result to the build of the programs in
# SOLIDVNC_RDP_LIBRARY.
#
# Targets:
#   solidvnc_client_rdp  Has the class solidvnc::rdp::ClientSession.

if(SOLIDVNC_RDP_LIBRARY)
  add_library(solidvnc_client_rdp SHARED IMPORTED)
  set_target_properties(solidvnc_client_rdp PROPERTIES
    IMPORTED_LOCATION "${SOLIDVNC_RDP_LIBRARY}"
    INTERFACE_LINK_LIBRARIES solidvnc::base)
  # The first path is for an application, and the second one for a directory with all files.
  add_link_options("LINKER:-rpath,@executable_path/../Frameworks" "LINKER:-rpath,@executable_path")
  return()
endif()

if(NOT SOLIDVNC_RDP_SHARED)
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

# The library can contain FreeRDP. Show only the names of SolidVNC to the
# programs. Also hide the names of the static libraries in a program from
# FreeRDP. macOS does not need this, because each library there knows the
# origin of a name.
if(APPLE)
  target_link_options(solidvnc_client_rdp PRIVATE "LINKER:-exported_symbol,*8solidvnc*")
else()
  file(WRITE "${CMAKE_BINARY_DIR}/rdp_module.map" "{ global: _Z*8solidvnc*; local: *; };\n")
  target_link_options(solidvnc_client_rdp PRIVATE "LINKER:--version-script=${CMAKE_BINARY_DIR}/rdp_module.map"
    INTERFACE "LINKER:--exclude-libs,libwinport.a:libmfcu.a")
endif()
