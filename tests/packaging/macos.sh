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
  for program in "$application/Contents/"{MacOS,Frameworks}/*; do lipo "$program" -verify_arch arm64 x86_64; done
done
"/Applications/SolidVNC.app/Contents/MacOS/solidvnc-cli" --version
python tests/gui/smoke.py "/Applications/SolidVNC Quick Launcher.app/Contents/MacOS/solidvnc" screenshot.png
python tests/gui/smoke.py "/Applications/SolidVNC.app/Contents/MacOS/solidvnc-manager" screenshot-manager.png
python tests/gui/link.py screenshot-link.png "/Applications/SolidVNC Quick Launcher.app"

# Connect to the sample server of FreeRDP, with the code for each processor.
# It accepts all users, and shows a gray screen.
HOMEBREW_NO_AUTO_UPDATE=1 brew install --quiet freerdp
openssl req -x509 -newkey rsa:2048 -nodes -subj /CN=test -days 2 \
  -keyout "$work/server.key" -out "$work/server.crt" 2>/dev/null
"$(brew --prefix freerdp)/bin/sfreerdp-server" --port=3390 "--cert=$work/server.crt" "--key=$work/server.key" \
  >"$work/server.txt" 2>&1 &
server=$!
trap 'kill $server' EXIT
sleep 3
for processor in arm64 x86_64; do
  VNC_USERNAME=test VNC_PASSWORD=test arch "-$processor" /Applications/SolidVNC.app/Contents/MacOS/solidvnc-cli \
    --accept-new --timeout 30 --wait 3000 --screenshot "screenshot-rdp-$processor.png" rdp://127.0.0.1::3390 ||
    { cat "$work/server.txt"; exit 1; }
  python -c "import sys; from PIL import Image; sys.exit((160, 160, 160) not in Image.open(sys.argv[1]).convert('RGB').getdata())" \
    "screenshot-rdp-$processor.png" || { echo "FAIL: the RDP picture is not correct"; exit 1; }
  echo "pass: the RDP connection ($processor)"
done

# Finder shows the window of the image, with its picture. This is the last
# test, thus the window is not behind the windows of the other tests.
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
