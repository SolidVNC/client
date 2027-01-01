# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Get clang-retro MFC and build it. The build makes only the static library
# that this project uses. docs/building.md tells how to keep it.
#
# Targets:
#   solidvnc_mfc  The MFC library, and the Win32 layer on macOS and Linux.
#
# Functions:
#   solidvnc_add_resources  Add a Windows resource script to a program.

find_program(SOLIDVNC_MAKE NAMES gmake make REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_package(Git REQUIRED)

set(mfc_commit fd1ba6fa024437c0a4e10728830d10aeb948a479)
FetchContent_Declare(mfc
  GIT_REPOSITORY https://github.com/clang-retro/mfc.git
  GIT_TAG ${mfc_commit}
  PATCH_COMMAND ${CMAKE_COMMAND} -DGIT=${GIT_EXECUTABLE} -DPATCHES=${PROJECT_SOURCE_DIR}/patches
    -P ${PROJECT_SOURCE_DIR}/cmake/apply_patches.cmake
  SOURCE_SUBDIR solidvnc-not-used
  EXCLUDE_FROM_ALL)
FetchContent_MakeAvailable(mfc)

set(SOLIDVNC_MFC_BUILD "${CMAKE_BINARY_DIR}/mfc" CACHE PATH "The directory for the MFC library")

# Select the compiler and the target for the makefile of MFC.
set(mfc_arguments "OUT=${SOLIDVNC_MFC_BUILD}")
if(CLANG_RETRO_TARGET)
  get_filename_component(mfc_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
  list(APPEND mfc_arguments "BIN=${mfc_bin}")
  if(NOT solidvnc_old_mac)
    list(APPEND mfc_arguments "CFG=${mfc_bin}/${CLANG_RETRO_TARGET}.cfg")
  endif()
endif()
if(WIN32)
  set(mfc_portable FALSE)
else()
  set(mfc_portable TRUE)
  if(solidvnc_classic_mac)
    list(APPEND mfc_arguments "TARGET=${CLANG_RETRO_TRIPLE}" "MACSDK=${CLANG_RETRO_SYSROOT}")
  elseif(solidvnc_old_mac)
    list(APPEND mfc_arguments "TARGET=${CLANG_RETRO_TRIPLE}" "LIBCXX=${CLANG_RETRO_SYSROOT}"
      "SDK=${CLANG_RETRO_SYSROOT}/MacOSX10.4.sdk" "CCTOOLS=${SOLIDVNC_CCTOOLS}/bin/powerpc-apple-darwin8-")
  elseif(APPLE)
    set(mfc_processor "${CMAKE_OSX_ARCHITECTURES}")
    if(NOT mfc_processor)
      set(mfc_processor "${CMAKE_SYSTEM_PROCESSOR}")
    endif()
    list(APPEND mfc_arguments "TARGET=${mfc_processor}-apple-macos11" STDLIB=)
  elseif(solidvnc_dos)
    list(APPEND mfc_arguments "TARGET=${CLANG_RETRO_TRIPLE}")
  else()
    list(APPEND mfc_arguments "TARGET=${CMAKE_SYSTEM_PROCESSOR}-linux-gnu" STDLIB=)
  endif()
endif()
list(JOIN CMAKE_C_COMPILER_LAUNCHER " " mfc_c_launcher)
list(JOIN CMAKE_CXX_COMPILER_LAUNCHER " " mfc_cxx_launcher)
list(APPEND mfc_arguments "CC=${mfc_c_launcher} ${CMAKE_C_COMPILER} ${CLANG_RETRO_FLAGS}"
  "CXX=${mfc_cxx_launcher} ${CMAKE_CXX_COMPILER} ${CLANG_RETRO_FLAGS}")

# Windows 95 has no Unicode functions, thus its library is the ANSI one.
if(CLANG_RETRO_TARGET STREQUAL "win95")
  set(mfc_files "${SOLIDVNC_MFC_BUILD}/libmfc.a")
else()
  set(mfc_files "${SOLIDVNC_MFC_BUILD}/libmfcu.a")
endif()
if(mfc_portable)
  list(APPEND mfc_files "${SOLIDVNC_MFC_BUILD}/libwinport.a")
endif()

# The key tells which source and compiler made the library. If the directory
# has a library with the same key, for example from the cache of CI, use it.
file(GLOB mfc_patches CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/patches/*.patch")
set(mfc_key "${mfc_commit} ${CLANG_RETRO_TARGET} ${mfc_processor} ${CLANG_RETRO_FLAGS} ${CMAKE_CXX_COMPILER_VERSION}")
foreach(patch IN LISTS mfc_patches)
  file(SHA256 "${patch}" mfc_hash)
  string(APPEND mfc_key " ${mfc_hash}")
endforeach()
set(mfc_old_key "")
if(EXISTS "${SOLIDVNC_MFC_BUILD}/key")
  file(READ "${SOLIDVNC_MFC_BUILD}/key" mfc_old_key)
endif()
if(mfc_old_key STREQUAL mfc_key)
  add_custom_target(solidvnc_mfc_build)
else()
  file(WRITE "${CMAKE_BINARY_DIR}/mfc_key" "${mfc_key}")
  cmake_host_system_information(RESULT mfc_jobs QUERY NUMBER_OF_LOGICAL_CORES)
  # Compile everything (-B), because make does not see a different compiler.
  add_custom_command(OUTPUT ${mfc_files}
    COMMAND ${SOLIDVNC_MAKE} -B -s -j${mfc_jobs} ${mfc_arguments} ${mfc_files}
    COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_BINARY_DIR}/mfc_key" "${SOLIDVNC_MFC_BUILD}/key"
    DEPENDS "${CMAKE_BINARY_DIR}/mfc_key"
    WORKING_DIRECTORY "${mfc_SOURCE_DIR}"
    COMMENT "Building the MFC library"
    VERBATIM)
  add_custom_target(solidvnc_mfc_build DEPENDS ${mfc_files})
endif()

add_library(solidvnc_mfc INTERFACE)
add_dependencies(solidvnc_mfc solidvnc_mfc_build)
target_link_libraries(solidvnc_mfc INTERFACE ${mfc_files})
if(mfc_portable)
  target_include_directories(solidvnc_mfc SYSTEM INTERFACE "${mfc_SOURCE_DIR}/port/include")
  target_compile_definitions(solidvnc_mfc INTERFACE UNICODE _UNICODE)
  if(solidvnc_dos)
    # These are the POSIX headers that the C library of DOS does not have.
    target_include_directories(solidvnc_mfc SYSTEM INTERFACE "${mfc_SOURCE_DIR}/port/compat/dos")
    target_compile_definitions(solidvnc_mfc INTERFACE _GNU_SOURCE)
  endif()
  if(solidvnc_classic_mac)
    target_include_directories(solidvnc_mfc SYSTEM INTERFACE "${mfc_SOURCE_DIR}/port/compat/macos")
  elseif(solidvnc_old_mac)
    target_include_directories(solidvnc_mfc SYSTEM INTERFACE "${mfc_SOURCE_DIR}/port/compat/macosx")
    target_compile_definitions(solidvnc_mfc INTERFACE WINPORT_MACOSX_COMPAT)
  endif()
  if(APPLE)
    target_link_libraries(solidvnc_mfc INTERFACE "-framework Cocoa" "-framework OpenGL" -lobjc)
  elseif(NOT solidvnc_dos AND NOT solidvnc_classic_mac)
    target_link_libraries(solidvnc_mfc INTERFACE ${CMAKE_DL_LIBS})
  endif()
else()
  # MFC needs the headers that this name removes from windows.h.
  target_compile_options(solidvnc_mfc INTERFACE -UWIN32_LEAN_AND_MEAN)
  # afx.h puts the names of the libraries in the object files.
  target_link_directories(solidvnc_mfc INTERFACE "${SOLIDVNC_MFC_BUILD}")
  # These are the system libraries that afx.h names.
  target_link_libraries(solidvnc_mfc INTERFACE user32 gdi32 comdlg32 comctl32 shell32 advapi32
    winspool ole32 oleaut32 uuid)
endif()
target_include_directories(solidvnc_mfc SYSTEM INTERFACE "${mfc_SOURCE_DIR}/include")
# MFC calls functions of a window object that can be null.
target_compile_options(solidvnc_mfc INTERFACE -fno-delete-null-pointer-checks)

if(mfc_portable)
  file(GLOB mfc_llvm_directories /usr/lib/llvm-*/bin /opt/homebrew/opt/llvm*/bin /usr/local/opt/llvm*/bin)
  get_filename_component(mfc_compiler_directory "${CMAKE_CXX_COMPILER}" DIRECTORY)
  find_program(SOLIDVNC_LLVM_RC llvm-rc HINTS "${mfc_compiler_directory}" ${mfc_llvm_directories}
    NO_CMAKE_FIND_ROOT_PATH REQUIRED)
else()
  enable_language(RC)
endif()

# Add a Windows resource script to a program.
#
# Parameters:
#   target  The name of the program.
#   script  The .rc file.
#   ARGN    The files that the script includes.
function(solidvnc_add_resources target script)
  get_filename_component(script "${script}" ABSOLUTE)
  list(TRANSFORM ARGN PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/" OUTPUT_VARIABLE files)
  set(include "${PROJECT_SOURCE_DIR}/src")
  if(mfc_portable)
    set(output "${CMAKE_CURRENT_BINARY_DIR}/${target}_resources.cpp")
    add_custom_command(OUTPUT "${output}"
      COMMAND ${CMAKE_COMMAND} -E env "RC=${SOLIDVNC_LLVM_RC}" "CXX=${CMAKE_CXX_COMPILER}"
        ${Python3_EXECUTABLE} "${mfc_SOURCE_DIR}/port/tools/res2cpp.py" -I "${include}" "${script}" -o "${output}"
      DEPENDS "${script}" ${files}
      COMMENT "Compiling the resources of ${target}"
      VERBATIM)
    target_sources(${target} PRIVATE "${output}")
  else()
    target_sources(${target} PRIVATE "${script}")
    set_source_files_properties("${script}" PROPERTIES
      INCLUDE_DIRECTORIES "${include};${mfc_SOURCE_DIR}/include;${CLANG_RETRO_SYSROOT}/include"
      OBJECT_DEPENDS "${files}")
  endif()
endfunction()
