# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Make the file third-party.txt. It has the license notices of the parts that
# other projects made. Each package contains this file.

set(SOLIDVNC_NOTICES "${CMAKE_BINARY_DIR}/third-party.txt")
file(WRITE "${SOLIDVNC_NOTICES}"
  "SolidVNC contains parts from these projects.\n")

# Add one part to the notices.
#
# Parameters:
#   name  The name of the part.
#   text  Its notice.
function(solidvnc_add_notice name text)
  string(REPEAT "=" 72 line)
  file(APPEND "${SOLIDVNC_NOTICES}" "\n${line}\n${name}\n${line}\n\n${text}\n")
endfunction()

# Get the license comment from the end of a source file.
#
# Parameters:
#   result  The variable for the text.
#   file    The source file.
function(solidvnc_read_end result file)
  file(READ "${file}" text)
  string(FIND "${text}" "This software is available under 2 licenses" start REVERSE)
  if(start EQUAL -1)
    message(FATAL_ERROR "There is no license notice in ${file}.")
  endif()
  string(SUBSTRING "${text}" ${start} -1 text)
  set(${result} "${text}" PARENT_SCOPE)
endfunction()

# The core gets these four, thus this directory does not have their variables.
FetchContent_GetProperties(zlib)
FetchContent_GetProperties(mbedtls)
FetchContent_GetProperties(zstd)
FetchContent_GetProperties(opus)

file(READ "${zlib_SOURCE_DIR}/LICENSE" text)
solidvnc_add_notice("zlib" "${text}")
file(READ "${mbedtls_SOURCE_DIR}/LICENSE" text)
solidvnc_add_notice("Mbed TLS (used with Apache-2.0, and changed by SolidVNC)" "${text}")
file(READ "${zstd_SOURCE_DIR}/LICENSE" text)
solidvnc_add_notice("zstd" "${text}")
file(READ "${opus_SOURCE_DIR}/COPYING" text)
solidvnc_add_notice("Opus" "${text}")
solidvnc_add_notice("EFF large word list"
  "Copyright the Electronic Frontier Foundation, https://www.eff.org/dice\n\
License: Creative Commons Attribution 4.0 International,\n\
https://creativecommons.org/licenses/by/4.0/\n\
SolidVNC changed only the format of the list.")
if(SOLIDVNC_RDP AND (SOLIDVNC_FREERDP_ROOT OR SOLIDVNC_RDP_LIBRARY))
  # The programs contain these. For other builds, the system supplies them.
  solidvnc_add_notice("FreeRDP (changed by SolidVNC)"
    "Copyright the FreeRDP contributors, https://www.freerdp.com\n\
License: Apache-2.0. The text is in the notice of Mbed TLS.")
  solidvnc_add_notice("OpenSSL"
    "Copyright 1998-2026 The OpenSSL Project Authors, https://www.openssl.org\n\
Copyright 1995-1998 Eric A. Young, Tim J. Hudson\n\
License: Apache-2.0. The text is in the notice of Mbed TLS.")
endif()
if(SOLIDVNC_GUI)
  file(READ "${mfc_SOURCE_DIR}/LICENSE" text)
  solidvnc_add_notice("clang-retro MFC (changed by SolidVNC)" "${text}")
  solidvnc_read_end(text "${mfc_SOURCE_DIR}/port/src/third_party/stb_truetype.h")
  solidvnc_add_notice("stb_truetype and stb_image, by Sean Barrett" "${text}")
endif()
