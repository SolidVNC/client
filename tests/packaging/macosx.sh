#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Examine the disk image for the systems before macOS 11, and operate the
# 64-bit programs in it. macOS 11 and later cannot start the other parts.
#
# Usage: macosx.sh IMAGE.dmg
set -euo pipefail
work=$(mktemp -d)
hdiutil attach -quiet -nobrowse -readonly -mountpoint "$work/image" "$1"
cp -R "$work/image/"*.app "$work"
# The Finder of Mac OS X 10.4 finds the picture with these records.
for record in ICVObool BKGDblob pictblob fwi0blob icvoblob; do
  LC_ALL=C tr -d '\0' <"$work/image/.DS_Store" | LC_ALL=C grep -q "$record"
done
# A PNG picture in the icon of the disk stops the Finder of Mac OS X 10.4.
if LC_ALL=C grep -q PNG "$work/image/.VolumeIcon.icns"; then
  echo "The icon of the disk has a PNG picture" >&2
  exit 1
fi
hdiutil detach -quiet "$work/image"

for application in "$work/"*.app; do
  plutil -lint "$application/Contents/Info.plist"
  for program in "$application/Contents/MacOS/"*; do
    lipo "$program" -verify_arch ppc i386 x86_64
    # Each part must start on the oldest system for its processor.
    vtool -arch x86_64 -show-build "$program" | grep -E '(minos|version) 10\.13'
  done
done
python -m pip install -q pillow
"$work/SolidVNC.app/Contents/MacOS/solidvnc-cli" --version
python tests/gui/smoke.py "$work/SolidVNC Quick Launcher.app/Contents/MacOS/solidvnc" screenshot.png
python tests/gui/smoke.py "$work/SolidVNC.app/Contents/MacOS/solidvnc-manager" screenshot-manager.png
tests/packaging/image_window.sh "$1"
