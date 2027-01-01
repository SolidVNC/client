#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Copy the applications from the disk image, and operate the copies.
#
# Usage: macos.sh IMAGE.dmg
set -euo pipefail
work=$(mktemp -d)
hdiutil attach -quiet -nobrowse -readonly -mountpoint "$work/image" "$1"
trap 'hdiutil detach -quiet "$work/image" || true; rm -rf "$work/copy"' EXIT
mkdir "$work/copy"
cp -R "$work/image/"*.app "$work/copy/"

for application in "$work/copy/"*.app; do
  codesign --verify --deep --strict --verbose=2 "$application"
  plutil -lint "$application/Contents/Info.plist"
  for program in "$application/Contents/MacOS/"*; do lipo "$program" -verify_arch arm64 x86_64; done
done
"$work/copy/SolidVNC.app/Contents/MacOS/solidvnc-cli" --version
python tests/gui/smoke.py "$work/copy/SolidVNC Quick Launcher.app/Contents/MacOS/solidvnc" screenshot.png
python tests/gui/smoke.py "$work/copy/SolidVNC.app/Contents/MacOS/solidvnc-manager" screenshot-manager.png
python tests/gui/link.py screenshot-link.png "$work/copy/SolidVNC Quick Launcher.app"
