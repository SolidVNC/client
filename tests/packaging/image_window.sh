#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Examine the window of a disk image. Finder shows it, with its picture. The
# script writes screenshot-image.png.
#
# Usage: image_window.sh IMAGE.dmg
set -euo pipefail
image=/Volumes/SolidVNC
hdiutil attach -quiet -readonly "$1"
[ "$(readlink "$image/Applications")" = /Applications ]
[ -s "$image/.DS_Store" ] && [ -s "$image/.background.tiff" ]
open "$image"
sleep 8
screencapture -x screenshot-image.png
sips -Z 1400 screenshot-image.png >/dev/null
echo "::group::screenshot-image.png"
base64 -i screenshot-image.png
echo "::endgroup::"
hdiutil detach -quiet -force "$image"
