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
grep -q "x-scheme-handler/vnc;x-scheme-handler/ica;" /usr/share/applications/solidvnc-link.desktop
# Containers do not install documents, thus look only at the list.
$list | grep -q /usr/share/doc/solidvnc/third-party.txt

# A policy with an error must stop the program.
mkdir -p /etc/solidvnc/policy
echo 'clip-board = off' >/etc/solidvnc/policy/client.conf
if solidvnc-cli --version 2>policy.log || ! grep clip-board policy.log; then
  echo "FAIL: the program ignores an incorrect policy"
  exit 1
fi
echo 'clipboard = off' >/etc/solidvnc/policy/client.conf
solidvnc-cli --version
rm -r /etc/solidvnc policy.log
echo "pass: the policy of the administrator"

# Without -noreset, the server starts again each time that its last program stops.
Xvfb :9 -screen 0 1024x768x24 -noreset >xvfb.log 2>&1 &
server=$!
trap 'kill $server || cat xvfb.log' EXIT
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

# Only some systems have the RDP server of FreeRDP. It shows the screen of Xvfb.
if command -v apt-get >/dev/null && apt-get install -y -qq --no-install-recommends freerdp3-shadow-x11; then
  home=$(mktemp -d)
  # The server compares the password with this NT hash of "test1234".
  echo "sam:::3b1b47e42e0463276e3ded6cef349f93:::" >"$home/sam"
  DISPLAY=:9 HOME=$home freerdp-shadow-cli3 /port:3390 /bind-address:127.0.0.1 /sec:nla "/sam-file:$home/sam" &
  rdp=$!
  trap 'kill $rdp || :; kill $server || cat xvfb.log' EXIT
  sleep 3
  # A wrong password must not open the connection.
  if VNC_USERNAME=sam VNC_PASSWORD=wrong solidvnc-cli --accept-new --timeout 20 --wait 100 rdp://127.0.0.1::3390; then
    echo "FAIL: the RDP server accepts an incorrect password"
    exit 1
  fi
  VNC_USERNAME=sam VNC_PASSWORD=test1234 solidvnc-cli --accept-new --timeout 20 --wait 1000 rdp://127.0.0.1::3390
  echo "pass: the RDP connection"
fi

$remove
if command -v solidvnc; then echo "FAIL: the program is still there"; exit 1; fi
echo "pass: the package goes away"
