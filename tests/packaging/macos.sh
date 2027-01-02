#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Copy the applications from the disk image to Applications, and operate the
# copies. The script changes the system, thus use it only on a computer that
# you do not need.
#
# Usage: macos.sh IMAGE.dmg
set -euo pipefail
work=$(mktemp -d)
hdiutil attach -quiet -nobrowse -readonly -mountpoint "$work/image" "$1"
cp -R "$work/image/"*.app /Applications/
# macOS can open a link with each copy that it knows, thus remove the image.
hdiutil detach -quiet "$work/image"

for application in /Applications/SolidVNC*.app; do
  codesign --verify --deep --strict --verbose=2 "$application"
  plutil -lint "$application/Contents/Info.plist"
  for program in "$application/Contents/MacOS/"*; do lipo "$program" -verify_arch arm64 x86_64; done
done
"/Applications/SolidVNC.app/Contents/MacOS/solidvnc-cli" --version
python tests/gui/smoke.py "/Applications/SolidVNC Quick Launcher.app/Contents/MacOS/solidvnc" screenshot.png
python tests/gui/smoke.py "/Applications/SolidVNC.app/Contents/MacOS/solidvnc-manager" screenshot-manager.png
python tests/gui/link.py screenshot-link.png "/Applications/SolidVNC Quick Launcher.app"

# This is the last test, because macOS then also knows the applications on the image.
tests/packaging/image_window.sh "$1"
