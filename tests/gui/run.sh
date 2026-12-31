#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Operate the viewer window as a user does, with a TigerVNC server.
# docs/testing.md gives the necessary packages.
#
# Parameters:
#   $1  The program, for example build/src/gui/solidvnc. A name that ends
#       with .exe starts with Wine.
#   $2  Optional. A directory for the screenshots.
set -u
program=$(realpath "$1")
shots=${2:-$(mktemp -d)}
mkdir -p "$shots"
shots=$(realpath "$shots")
work=$(mktemp -d)
cd "$work" || exit 1
passed=0
failed=0
size=1024x768
local_display=:$((RANDOM % 1000 + 2000))
remote_display=:$((RANDOM % 1000 + 3000))
port=$((RANDOM % 1000 + 6500))
export XDG_CONFIG_HOME=$work/config SOLIDVNC_CONFIG_DIR=$work/config/solidvnc
mkdir -p "$SOLIDVNC_CONFIG_DIR"
wait_scale=1
run=("$program")
if [[ $program == *.exe ]]; then
  run=(wine "$program")
  SOLIDVNC_CONFIG_DIR=$(winepath -w "$SOLIDVNC_CONFIG_DIR" 2>/dev/null)
  wait_scale=3
fi

# Stop all of the programs that this script started.
cleanup() {
  jobs -p | xargs -r kill 2>/dev/null
  rm -rf "$work"
}
trap cleanup EXIT

# Report one check.
#
# Parameters:
#   $1     The description.
#   $2...  The command. Its exit code is the result.
check() {
  local name=$1
  shift
  if "$@"; then
    echo "pass: $name"
    passed=$((passed + 1))
  else
    echo "FAIL: $name"
    failed=$((failed + 1))
    DISPLAY=$local_display import -window root "$shots/failed-$failed.png"
  fi
}

# Do a command again and again until it is successful.
#
# Parameters:
#   $1...  The command.
eventually() {
  local i
  for ((i = 0; i < 50 * wait_scale; i++)); do
    "$@" 2>/dev/null && return 0
    sleep 0.1
  done
  return 1
}

# Operate the local mouse and keyboard. The parameters are those of xdotool.
user() { DISPLAY=$local_display xdotool "$@"; }

# Find a visible window by a part of its title.
window() { user search --onlyvisible --name "$1" >/dev/null; }

# Tell that there is no visible window with a title.
no_window() { ! window "$1"; }

# Compare the local screen with the remote screen. The mouse pointer is not a part of them.
same_picture() {
  DISPLAY=$local_display import -window root local.png
  DISPLAY=$remote_display import -window root remote.png
  [ "$(compare -metric AE local.png remote.png null: 2>&1)" = 0 ]
}

# Tell if the remote program got a text.
#
# Parameters:
#   $1  The file with the input of the remote program.
#   $2  The regular expression.
received() { grep -qE -- "$2" "$1"; }

# Get the size of the remote screen.
remote_size() { DISPLAY=$remote_display xdpyinfo | awk '/dimensions:/ { print $2 }'; }

# Tell if the remote screen has the initial size.
remote_changed() { [ "$(remote_size)" != "$size" ]; }

# Get the text of the clipboard of a display.
clipboard() { DISPLAY=$1 timeout 2 xclip -selection clipboard -o; }

# Compare the text of a clipboard.
clipboard_is() { [ "$(clipboard "$1")" = "$2" ]; }

# Start the servers. The remote screen has the same size as the local one.
# Thus the two pictures must be the same in full screen.
printf 'secret\nsecret\nn\n' | vncpasswd password >/dev/null 2>&1
Xvfb "$local_display" -screen 0 ${size}x24 >/dev/null 2>&1 &
Xvnc "$remote_display" -geometry $size -depth 24 -rfbport "$port" -SecurityTypes VncAuth \
  -PasswordFile password -AlwaysShared >/dev/null 2>&1 &
server=$!
eventually env DISPLAY="$local_display" xdpyinfo >/dev/null
eventually env DISPLAY="$remote_display" xdpyinfo >/dev/null
DISPLAY=$local_display openbox >/dev/null 2>&1 &
DISPLAY=$remote_display hsetroot -add '#204080' -add '#d0a040' -gradient 45 >/dev/null
DISPLAY=$remote_display vncconfig -nowin >/dev/null 2>&1 &
DISPLAY=$remote_display xev -geometry 400x200+300+250 >xev.txt 2>&1 &
sleep 1

echo "The launcher"
DISPLAY=$local_display "${run[@]}" >program.txt 2>&1 &
check "the launcher opens" eventually window '^SolidVNC$'
sleep $wait_scale
DISPLAY=$local_display import -window root "$shots/launcher.png"
user type "localhost::$port"
user key Return
check "the sign-in window opens" eventually window '^Sign in$'
sleep $wait_scale
DISPLAY=$local_display import -window root "$shots/sign-in.png"
user type wrong
user key Return
check "a wrong password gives a message" eventually window '^solidvnc'
user key Return
check "the launcher opens again" eventually window '^SolidVNC$'
sleep $wait_scale
user key Return
eventually window '^Sign in$'
sleep $wait_scale
user type secret
user key Return
check "the viewer window opens" eventually window 'F8 opens the menu'
sleep $wait_scale
DISPLAY=$local_display import -window root "$shots/viewer.png"
user key F8
sleep $wait_scale
DISPLAY=$local_display import -window root "$shots/menu.png"
user key c
check "the menu closes the connection" eventually no_window 'F8 opens the menu'
check "the program ends" eventually bash -c "! kill -0 $! 2>/dev/null"
check "the program keeps the address" received "$XDG_CONFIG_HOME/solidvnc/recent.txt" "localhost::$port"

echo "The viewer"
cat >test.solidvnc <<EOF
address = localhost::$port
scaling = actual
full-screen = yes
EOF
DISPLAY=$local_display "${run[@]}" test.solidvnc >>program.txt 2>&1 &
eventually window '^Sign in$'
sleep $wait_scale
user type secret
user key Return
eventually window 'F8 opens the menu'
user mousemove 500 350
check "the picture is the same in full screen" eventually same_picture
user click 1
check "the server gets a click" eventually received xev.txt '^ButtonPress'
user key --delay 60 a A 1 exclam Left Return F5 Tab Escape
for symbol in a A 1 exclam Left Return F5 Tab Escape; do
  check "the server gets the key $symbol" eventually received xev.txt "keysym 0x[0-9a-f]+, $symbol\)"
done
user key --delay 60 ctrl+c alt+x F10
check "the server gets Ctrl+C" eventually received xev.txt 'state 0x4, .*, c\)'
check "the server gets Alt+X" eventually received xev.txt 'state 0x8, .*, x\)'
check "the server gets F10" eventually received xev.txt 'keysym 0x[0-9a-f]+, F10\)'
user click 4
check "the server gets the mouse wheel" eventually received xev.txt 'button 4'

echo "The clipboard"
printf 'from the server' | DISPLAY=$remote_display xclip -selection clipboard
check "text comes from the server" eventually clipboard_is "$local_display" 'from the server'
# The viewer examines the clipboard when its window becomes active.
DISPLAY=$local_display xterm -geometry 20x5+0+0 &
other=$!
sleep $wait_scale
printf 'from the viewer' | DISPLAY=$local_display xclip -selection clipboard
kill $other
check "text goes to the server" eventually clipboard_is "$remote_display" 'from the viewer'

echo "The sizes"
user key F8
sleep $wait_scale
user key f
sleep $wait_scale
user key F8
sleep $wait_scale
user key w
sleep $wait_scale
DISPLAY=$local_display import -window root "$shots/fit.png"
user key F8
sleep $wait_scale
user key r
check "the remote screen changes its size" eventually remote_changed
sleep $wait_scale
DISPLAY=$local_display import -window root "$shots/resized.png"
kill $server
check "the viewer tells that the server stopped" eventually window '^solidvnc'

if [ "$failed" -gt 0 ]; then cat program.txt; fi
echo "$passed passed, $failed failed. The screenshots are in $shots."
[ "$failed" -eq 0 ]
