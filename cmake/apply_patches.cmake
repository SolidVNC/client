# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Apply our changes to clang-retro MFC. The current directory is its source.
#
# Parameters:
#   GIT      The Git program.
#   PATCHES  The directory with the .patch files.
file(GLOB patches "${PATCHES}/*.patch")
list(SORT patches)
# Start from the original files, because CMake can do this step again.
execute_process(COMMAND ${GIT} checkout -q -- . COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND ${GIT} clean -fdq COMMAND_ERROR_IS_FATAL ANY)
foreach(patch IN LISTS patches)
  execute_process(COMMAND ${GIT} apply "${patch}" COMMAND_ERROR_IS_FATAL ANY)
endforeach()
