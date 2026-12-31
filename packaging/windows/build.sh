#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Make the Windows installer, on Linux with NSIS.
#
# Usage: build.sh PROGRAMS OUTPUT.exe
#   PROGRAMS    A directory with the directories win95, winxp and win7-x64,
#               and with the file third-party.txt.
#   OUTPUT.exe  The path for the installer.
#
# Environment:
#   SIGN_COMMAND  A command that signs the file at the end of its command
#                 line. Without it, the files have no signature.
set -euo pipefail
source=$(cd "$(dirname "$0")/../.." && pwd)
programs=$(cd "$1" && pwd)
mkdir -p "$(dirname "$2")"
output=$(cd "$(dirname "$2")" && pwd)/$(basename "$2")

options=()
if [ -n "${SIGN_COMMAND:-}" ]; then
  for build in win95 winxp win7-x64; do
    for name in solidvnc solidvnc-manager solidvnc-cli; do
      $SIGN_COMMAND "$programs/$build/$name.exe"
    done
  done
  options+=("-DSIGN=$SIGN_COMMAND")
fi
makensis -V2 -WX "-DVERSION=$("$source/packaging/version.sh")" "-DSOURCE=$source" \
  "-DPROGRAMS=$programs" "-DOUTPUT=$output" "${options[@]}" "$source/packaging/windows/solidvnc.nsi"
[ -z "${SIGN_COMMAND:-}" ] || $SIGN_COMMAND "$output"
ls -l "$output"
