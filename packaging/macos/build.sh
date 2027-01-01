#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Make the disk image for macOS, on macOS. The programs in it are for Apple
# and Intel processors.
#
# Each application also contains the library for RDP.
#
# The Python package dmgbuild makes the window of the image, with its picture.
#
# Usage: build.sh PROGRAMS OUTPUT.dmg
#   PROGRAMS    A directory with the directories macos11-arm64 and
#               macos11-x86_64, and with the file third-party.txt.
#   OUTPUT.dmg  The path for the disk image.
#
# Environment:
#   SIGN_IDENTITY   The name of the Developer ID certificate. Without it, the
#                   programs have only the signature that each program needs
#                   on an Apple processor.
#   NOTARY_PROFILE  The notarytool profile. With it, Apple examines the image.
set -euo pipefail
source=$(cd "$(dirname "$0")/../.." && pwd)
programs=$1 output=$2
version=$("$source/packaging/version.sh")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
image=$work/image
mkdir -p "$image" "$(dirname "$output")"

# Sign a file or a bundle.
# $1  The path.
sign() {
  if [ -n "${SIGN_IDENTITY:-}" ]; then
    codesign --force --options runtime --timestamp --sign "$SIGN_IDENTITY" "$1"
  else
    codesign --force --sign - "$1"
  fi
}

# Join the files for the two processors.
# $1  The name of the file.
# $2  The directory for the result.
join() {
  lipo -create "$programs/macos11-arm64/$1" "$programs/macos11-x86_64/$1" -output "$2/$1"
  chmod 755 "$2/$1"
}

# Describe a type of file in the JSON format, for the file Info.plist.
# $1  The identifier.
# $2  The name that the user sees.
# $3  The end of the file names, without the dot.
file_type() {
  printf '{"UTTypeIdentifier": "%s", "UTTypeDescription": "%s", "UTTypeConformsTo": ["public.data"],
    "UTTypeTagSpecification": {"public.filename-extension": ["%s"]}}' "$1" "$2" "$3"
}

# Make one application.
# $1  The name that the user sees.
# $2  The identifier.
# $3  The program that the application starts.
# $@  More programs for the same directory.
make_application() {
  local name=$1 identifier=$2 program=$3 contents="$image/$1.app/Contents" file
  shift 2
  mkdir -p "$contents/MacOS" "$contents/Frameworks" "$contents/Resources"
  join libsolidvnc-rdp.dylib "$contents/Frameworks"
  sign "$contents/Frameworks/libsolidvnc-rdp.dylib"
  for file in "$@"; do
    join "$file" "$contents/MacOS"
    [ "$file" = "$program" ] || sign "$contents/MacOS/$file"
  done
  sed -e "s/@NAME@/$name/; s/@IDENTIFIER@/$identifier/; s/@PROGRAM@/$program/; s/@VERSION@/$version/" \
    "$source/packaging/macos/Info.plist.in" >"$contents/Info.plist"
  # Only the quick launcher opens links and files.
  if [ "$program" = solidvnc ]; then
    plutil -insert CFBundleURLTypes -json \
      '[{"CFBundleURLName": "SolidVNC link", "CFBundleTypeRole": "Viewer", "CFBundleURLSchemes": ["vnc"]}]' \
      "$contents/Info.plist"
    plutil -insert UTExportedTypeDeclarations -json "[
      $(file_type io.github.solidvnc.connection 'SolidVNC connection' solidvnc),
      $(file_type io.github.solidvnc.recording 'SolidVNC recording' svr)]" "$contents/Info.plist"
    plutil -insert CFBundleDocumentTypes -json \
      '[{"CFBundleTypeName": "SolidVNC file", "CFBundleTypeRole": "Viewer", "LSHandlerRank": "Owner",
         "LSItemContentTypes": ["io.github.solidvnc.connection", "io.github.solidvnc.recording"]}]' \
      "$contents/Info.plist"
  fi
  cp "$source/packaging/macos/solidvnc.icns" "$source/LICENSE" "$source/COPYRIGHT.md" \
    "$programs/third-party.txt" "$contents/Resources/"
  sign "$image/$name.app"
}

make_application "SolidVNC" io.github.solidvnc.manager solidvnc-manager solidvnc-cli
make_application "SolidVNC Quick Launcher" io.github.solidvnc.launcher solidvnc

python3 -m dmgbuild -s "$source/packaging/macos/disk_image.py" \
  -D "image=$image" -D "source=$source/packaging/macos" SolidVNC "$output"
if [ -n "${SIGN_IDENTITY:-}" ]; then sign "$output"; fi
if [ -n "${NOTARY_PROFILE:-}" ]; then
  xcrun notarytool submit "$output" --keychain-profile "$NOTARY_PROFILE" --wait
  xcrun stapler staple "$output"
fi
ls -l "$output"
