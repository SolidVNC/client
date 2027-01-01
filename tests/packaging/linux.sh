#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Install a package, start the programs, and remove the package. The script
# changes the system, thus use it only in a container.
#
# Usage: linux.sh PACKAGE
set -eu
package=$(readlink -f "$1")

if command -v apt-get >/dev/null; then
  export DEBIAN_FRONTEND=noninteractive
  apt-get update -qq
  apt-get install -y -qq "$package"
  apt-get install -y -qq --no-install-recommends xvfb desktop-file-utils
  list='dpkg -L solidvnc'
  remove='apt-get remove -y -qq solidvnc'
elif command -v dnf >/dev/null; then
  dnf install -y -q "$package"
  dnf install -y -q xorg-x11-server-Xvfb desktop-file-utils
  list='rpm -ql solidvnc'
  remove='dnf remove -y -q solidvnc'
else
  zypper -q -n install -y --allow-unsigned-rpm "$package"
  zypper -q -n install -y xorg-x11-server-Xvfb desktop-file-utils
  list='rpm -ql solidvnc'
  remove='zypper -q -n remove solidvnc'
fi

solidvnc-cli --version
desktop-file-validate /usr/share/applications/solidvnc*.desktop
grep -q x-scheme-handler/vnc /usr/share/applications/solidvnc-link.desktop
# Containers do not install documents, thus look only at the list.
$list | grep -q /usr/share/doc/solidvnc/third-party.txt

Xvfb :9 -screen 0 1024x768x24 >/dev/null 2>&1 &
server=$!
trap 'kill $server' EXIT
sleep 2
for program in solidvnc solidvnc-manager; do
  DISPLAY=:9 "$program" &
  window=$!
  sleep 3
  # A program that has a problem shows it, and stops.
  kill -0 "$window" || { echo "FAIL: $program does not operate"; exit 1; }
  kill "$window"
  echo "pass: $program operates"
done

$remove
if command -v solidvnc; then echo "FAIL: the program is still there"; exit 1; fi
echo "pass: the package goes away"
