#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Operate the windows of the DOS program as a user does. The program runs in
# the emulator DOSBox-X with a network card, and connects to a TigerVNC server.
# docs/testing.md gives the necessary packages.
#
# Parameters:
#   $1  The directory with solidvnc.exe and svncmgr.exe.
#   $2  The directory for the screenshots.
set -u
programs=$(realpath "$1")
source=$(dirname "$(realpath "$0")")
mkdir -p "$2"
shots=$(realpath "$2")
work=$(mktemp -d)
cd "$work" || exit 1
local_display=:$((RANDOM % 10000 + 20000))
remote_display=:$((RANDOM % 10000 + 30000))
port=$((RANDOM % 10000 + 40000))
# The emulator gives this address to the computer that it runs on.
address=10.0.2.2::$port
remote_color='#2060A0'

# Stop all of the programs that this script started.
cleanup() {
  jobs -p | xargs -r kill 2>/dev/null
  wait 2>/dev/null
  rm -rf "$work"
}
trap cleanup EXIT

# Report one check, and stop the test if it fails.
#
# Parameters:
#   $1     The description.
#   $2...  The command. Its exit code is the result.
check() {
  local name=$1
  shift
  if "$@"; then
    echo "pass: $name"
  else
    echo "FAIL: $name"
    screen "$shots/failed.png"
    tail -n 20 emulator.txt c/OUTPUT.TXT
    # The next checks need this one.
    exit 1
  fi
}

# Do a command again and again until it is successful, for 40 seconds at most.
#
# Parameters:
#   $1...  The command.
eventually() {
  local end=$((SECONDS + 40))
  until "$@" 2>/dev/null; do
    [ $SECONDS -lt $end ] || return 1
    sleep 0.2
  done
}

# Write the screen of the emulator to a file.
#
# Parameters:
#   $1  The file.
screen() { DISPLAY=$local_display import -window root "$1"; }

# Keep a screenshot. changed compares the screen with the last one.
#
# Parameters:
#   $1  The file name without the extension.
shot() {
  sleep 1
  screen "$shots/$1.png"
  cp "$shots/$1.png" last.png
}

# Tell if a large part of the screen is different from the last screenshot.
changed() {
  screen now.png
  [ "$(compare -metric AE last.png now.png null: 2>&1 | cut -d' ' -f1)" -gt 5000 ]
}

# Get the part of the last picture of the screen that has a color, in 1/1000.
#
# Parameters:
#   $1  The color.
part_of() {
  convert now.png -fuzz 1% -fill black +opaque "$1" -fill white -opaque "$1" \
    -format '%[fx:int(mean*1000)]' info:
}

# Tell if there is a dialog that is not in the last screenshot. The dialogs are
# white, and the window below them is dark.
new_dialog() { changed && [ "$(part_of white)" -gt 80 ]; }

# Wait for a new dialog, and make a screenshot of it.
#
# Parameters:
#   $1  The file name without the extension.
dialog() { eventually new_dialog && shot "$1"; }

# Tell if the color of the remote screen fills a large part of the screen.
remote_visible() {
  screen now.png
  [ "$(part_of "$remote_color")" -gt 100 ]
}
remote_hidden() { ! remote_visible; }

# Operate the keyboard and the mouse. The parameters are those of xdotool.
user() { DISPLAY=$local_display xdotool "$@"; }

# Type a text. DOS needs some time for each key.
#
# Parameters:
#   $1  The text.
type_text() { user type --delay 60 "$1"; }

# Press the left mouse button. DOS does not see a click that is too short.
press_mouse() { user mousedown 1 sleep 0.2 mouseup 1 sleep 0.5; }

# Find a file of the program. The emulator can write its name in capital letters.
#
# Parameters:
#   $1  The name.
settings_file() { find c/SETTINGS -iname "$1" | grep .; }

# Tell if there is a file of the program. The parameter is that of settings_file.
has_settings_file() { settings_file "$1" >/dev/null; }

# Tell that DOS/32A gave no warning when the program ended.
no_warning() { ! grep -qi warning c/OUTPUT.TXT; }

# Move the mouse and push keys at different times, as a user does.
make_noise() {
  local i
  for ((i = 0; i < 400; i++)); do
    ! has_settings_file random.dat || return 0
    user mousemove $((200 + RANDOM % 400)) $((150 + RANDOM % 300))
    user keydown a sleep "0.0$((RANDOM % 9 + 1))" keyup a
    sleep "0.0$((RANDOM % 9 + 1))"
  done
}

# Start a program in the emulator, and wait for its first window.
#
# Parameters:
#   $1  The program.
#   $2  The name of the screenshot.
start() {
  rm -f c/DONE.TXT
  cat >dosbox.conf <<END
[sdl]
output=surface
autolock=true
mouse_emulation=locked
[dosbox]
memsize=32
machine=svga_s3
vmemsize=4
fastbioslogo=true
startbanner=false
[render]
aspect=false
scaler=none
[dos]
ver=7.1
lfn=false
[cpu]
cputype=pentium
core=dynamic
cycles=max
[mixer]
nosound=true
[ne2000]
ne2000=true
nicbase=300
nicirq=3
backend=slirp
[autoexec]
mount c "$work/c"
c:
NE2000.COM
$1 > OUTPUT.TXT
echo done > DONE.TXT
exit
END
  screen last.png
  DISPLAY=$local_display SDL_AUDIODRIVER=dummy SDL_MOUSE_RELATIVE_MODE_WARP=1 \
    dosbox-x -conf dosbox.conf -nomenu -fastlaunch -exit >emulator.txt 2>&1 &
  # The brand colors show that the window of the program is there.
  eventually band_visible && shot "$2"
}

# Tell if the band with the logo is on the screen.
band_visible() {
  screen now.png
  [ "$(part_of '#D1E3FF')" -gt 5 ]
}
band_hidden() { ! band_visible; }

# Tell if the remote program got a text.
#
# Parameters:
#   $1  The regular expression.
received() { grep -qE -- "$1" xev.txt; }

mkdir -p c/SETTINGS
nasm -f bin -o c/NE2000.COM "$source/ne2000.asm" || exit 1
cp "$programs/solidvnc.exe" "$programs/svncmgr.exe" c/
printf '[Design studio]\ngroup = Studio\naddress = %s\n' "$address" >c/SETTINGS/computer.txt

printf 'secret\nsecret\nn\n' | vncpasswd password >/dev/null 2>&1
openssl req -x509 -newkey rsa:2048 -nodes -days 30 -subj /CN=test -keyout key.pem -out cert.pem 2>/dev/null
Xvfb "$local_display" -screen 0 800x600x24 >/dev/null 2>&1 &
Xvnc "$remote_display" -geometry 800x600 -depth 24 -rfbport "$port" -PasswordFile password \
  -AlwaysShared -SecurityTypes X509Vnc -X509Cert cert.pem -X509Key key.pem >/dev/null 2>&1 &
for display in "$local_display" "$remote_display"; do
  eventually env DISPLAY="$display" xdpyinfo >/dev/null
done
DISPLAY=$remote_display hsetroot -solid "$remote_color"
DISPLAY=$remote_display xev -geometry 780x330+10+60 >xev.txt 2>&1 &

check "the quick launcher opens" start solidvnc.exe launcher
type_text "$address"
user key Return
check "the program asks for random numbers" dialog random-numbers
make_noise
check "a new server gives a question" dialog new-server
user key alt+o
check "the sign-in window opens" dialog sign-in
type_text secret
user key Return
check "the remote screen is visible" eventually remote_visible
shot viewer
# The first click gives the mouse to the emulator.
user mousemove 300 250
press_mouse
press_mouse
check "the server gets a click" eventually received '^ButtonPress'
user key --delay 100 a A 1 Left F5 ctrl+c
for symbol in a A 1 Left F5; do
  check "the server gets the key $symbol" eventually received "keysym 0x[0-9a-f]+, $symbol\)"
done
check "the server gets Ctrl+C" eventually received 'state 0x4, .*, c\)'
user key F8
sleep 1
user key c
check "the menu closes the connection" eventually test -e c/DONE.TXT
check "the program gives the system back" no_warning
check "the program keeps the address" grep -q "$address" "$(settings_file recent.txt)"

check "the connection manager opens" start svncmgr.exe manager
type_text studio
user key Return
# The manager is white too, thus wait until it is not on the screen.
eventually band_hidden
check "a search and the Return key connect" dialog manager-sign-in
type_text secret
user key Return
check "the remote screen is visible again" eventually remote_visible
user key F8
sleep 1
user key c
check "the manager returns" eventually remote_hidden
shot manager-picture
check "the program keeps a small picture" has_settings_file '*.bmp'

echo "All checks passed. The screenshots are in $shots."
