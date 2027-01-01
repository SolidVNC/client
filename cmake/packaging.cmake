# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Install the programs on Linux, and make the packages with "cpack". The
# directory packaging has the installers for Windows and macOS.
include(GNUInstallDirs)

# The name of the package, and not the name of the project.
set(doc "${CMAKE_INSTALL_DATADIR}/doc/solidvnc")
set(packaging "${PROJECT_SOURCE_DIR}/packaging")
install(TARGETS solidvnc solidvnc-manager solidvnc-cli RUNTIME)
if(SOLIDVNC_RDP)
  # Only these programs use the library, thus it has a directory of its own.
  set(private "${CMAKE_INSTALL_LIBDIR}/solidvnc")
  install(TARGETS solidvnc_client_rdp LIBRARY DESTINATION "${private}")
  file(RELATIVE_PATH path "/${CMAKE_INSTALL_BINDIR}" "/${private}")
  set_target_properties(solidvnc solidvnc-manager solidvnc-cli PROPERTIES INSTALL_RPATH "$ORIGIN/${path}")
endif()
# The system starts the program in this file for a link. The menu does not show it.
set(link_types "x-scheme-handler/vnc;x-scheme-handler/ica;")
if(SOLIDVNC_RDP)
  string(APPEND link_types "x-scheme-handler/rdp;")
endif()
configure_file("${packaging}/linux/solidvnc-link.desktop.in" "${CMAKE_BINARY_DIR}/solidvnc-link.desktop" @ONLY)
install(FILES "${CMAKE_BINARY_DIR}/solidvnc-link.desktop" "${packaging}/linux/solidvnc.desktop" "${packaging}/linux/solidvnc-manager.desktop"
  DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
install(FILES "${packaging}/linux/solidvnc.xml" DESTINATION "${CMAKE_INSTALL_DATADIR}/mime/packages")
install(DIRECTORY "${packaging}/linux/hicolor" DESTINATION "${CMAKE_INSTALL_DATADIR}/icons")
# Debian and its relatives look for the name "copyright".
install(FILES COPYRIGHT.md DESTINATION "${doc}" RENAME copyright)
install(FILES LICENSE "${SOLIDVNC_NOTICES}" DESTINATION "${doc}")

set(CPACK_PACKAGE_NAME solidvnc)
set(CPACK_PACKAGE_VENDOR SolidVNC)
set(CPACK_PACKAGE_CONTACT "SolidVNC <https://github.com/SolidVNC/client>")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://solidvnc.github.io")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "See and control a different computer")
set(CPACK_PACKAGE_DESCRIPTION
  "SolidVNC connects to VNC and Citrix servers. It has a connection manager for your saved computers, and a quick launcher.")
set(CPACK_RESOURCE_FILE_LICENSE "${PROJECT_SOURCE_DIR}/LICENSE")
set(CPACK_PACKAGING_INSTALL_PREFIX /usr)
set(CPACK_PACKAGE_FILE_NAME "solidvnc-${PROJECT_VERSION}-linux-${CMAKE_SYSTEM_PROCESSOR}")
set(CPACK_STRIP_FILES ON)
set(CPACK_GENERATOR DEB RPM TGZ)

# The programs load the X11 libraries while they run, thus the packaging
# tools do not see them. The first two are necessary.
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_SECTION net)
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS_PRIVATE_DIRS "${CMAKE_BINARY_DIR}")  # The library for RDP.
set(CPACK_DEBIAN_PACKAGE_DEPENDS "libx11-6, libxext6")
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "libxcursor1, libxfixes3, libxinerama1, libxrandr2")

# The names of the packages are not the same in Fedora and openSUSE, thus
# give the names of the libraries.
set(CPACK_RPM_FILE_NAME RPM-DEFAULT)
set(CPACK_RPM_PACKAGE_LICENSE "AGPL-3.0-only")
set(CPACK_RPM_PACKAGE_REQUIRES "libX11.so.6()(64bit), libXext.so.6()(64bit)")
set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION
  /usr/share/applications /usr/share/mime /usr/share/mime/packages /usr/share/icons /usr/share/icons/hicolor
  /usr/share/icons/hicolor/scalable /usr/share/icons/hicolor/scalable/apps)
foreach(size 16 32 48 128 256)
  list(APPEND CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION
    /usr/share/icons/hicolor/${size}x${size} /usr/share/icons/hicolor/${size}x${size}/apps)
endforeach()
include(CPack)
