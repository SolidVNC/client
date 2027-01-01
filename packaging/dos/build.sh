#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Make the archive for DOS, on Linux.
#
# Usage: build.sh BUILD CLANG_RETRO OUTPUT.zip
#   BUILD        The build directory, with the programs for DOS.
#   CLANG_RETRO  The directory of clang-retro. Its license texts go into the
#                archive.
#   OUTPUT.zip   The path for the archive.
set -euo pipefail
source=$(cd "$(dirname "$0")/../.." && pwd)
build=$1 toolchain=$2
mkdir -p "$(dirname "$3")"
output=$(cd "$(dirname "$3")" && pwd)/$(basename "$3")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/SOLIDVNC"

# DOS can show only names with 8 and 3 characters, and needs CR LF.
# $1  The name for DOS.
add_text() { sed 's/\r*$/\r/' >"$work/SOLIDVNC/$1"; }

cp "$build/svnccli.exe" "$build/src/gui/solidvnc.exe" "$build/src/gui/svncmgr.exe" "$work/SOLIDVNC"
add_text LICENSE.TXT <"$source/LICENSE"
add_text COPYRIGH.TXT <"$source/COPYRIGHT.md"
# The archive does not have the picture and the other pages.
sed -E '/<img /d; s,\]\(([a-z-]+\.md),](https://github.com/SolidVNC/client/blob/main/docs/\1,g' \
  "$source/docs/dos.md" | add_text README.TXT

# The programs also contain these parts of clang-retro. It has more license
# texts, for the parts of other systems.
licenses=()
for name in lwIP-license.txt COPYING.picolibc DOS32A-license.txt LLVM-LICENSE.TXT dos-sdk-LICENSE; do
  file=$(find "$toolchain" -path "*/share/licenses/$name" -type f -print -quit)
  [ -n "$file" ] || { echo "clang-retro has no license text $name." >&2; exit 1; }
  licenses+=("$file")
done
line=$(printf '=%.0s' {1..72})
{
  cat "$build/third-party.txt"
  for file in "${licenses[@]}"; do
    printf '\n%s\n%s\n%s\n\n' "$line" "${file##*/share/licenses/}" "$line"
    cat "$file"
  done
  printf '\nThis product uses DOS/32 Advanced DOS Extender technology.\n'
} | add_text NOTICES.TXT

rm -f "$output"
(cd "$work" && zip -qr "$output" SOLIDVNC)
ls -l "$output"
