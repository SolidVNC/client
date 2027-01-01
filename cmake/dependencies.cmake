# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Each dependency has a fixed commit, thus all builds use the same source.
# docs/dependencies.md gives the licenses.
if(DEFINED ENV{FETCHCONTENT_BASE_DIR})
  # CI keeps this directory for the next run.
  set(FETCHCONTENT_BASE_DIR "$ENV{FETCHCONTENT_BASE_DIR}" CACHE PATH "The dependencies")
endif()
include(FetchContent)

# To use a local copy, set FETCHCONTENT_SOURCE_DIR_SOLIDVNC_CORE.
FetchContent_Declare(solidvnc_core
  GIT_REPOSITORY https://github.com/SolidVNC/core.git
  GIT_TAG 6ea370042fcab2b859190b56da047d88f1d9f5b1
  EXCLUDE_FROM_ALL)

# Get the core without its own tests and programs. They have the same options
# as this project. The variables of a function do not change those.
function(solidvnc_get_core)
  foreach(option TESTS TOOLS BENCH FUZZ)
    set(SOLIDVNC_${option} OFF)
  endforeach()
  if(SOLIDVNC_RDP_LIBRARY)
    set(SOLIDVNC_RDP OFF)  # The library has this part of the core.
  endif()
  FetchContent_MakeAvailable(solidvnc_core)
endfunction()
solidvnc_get_core()
FetchContent_GetProperties(solidvnc_core)

if(SOLIDVNC_TESTS)
  FetchContent_Declare(doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG 2d0a9359a60c51affe2a9bebb1be1dca47868151 # v2.5.3
    SOURCE_SUBDIR solidvnc-not-used
    EXCLUDE_FROM_ALL)
  FetchContent_MakeAvailable(doctest)
  add_library(solidvnc_doctest INTERFACE)
  target_include_directories(solidvnc_doctest SYSTEM INTERFACE ${doctest_SOURCE_DIR})
  if(solidvnc_classic_mac)
    target_compile_definitions(solidvnc_doctest INTERFACE DOCTEST_CONFIG_NO_POSIX_SIGNALS)
  endif()
endif()
