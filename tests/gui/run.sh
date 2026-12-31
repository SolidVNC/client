#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Operate the viewer window as a user does, with a TigerVNC server.
# docs/testing.md gives the necessary packages.
#
# Parameters:
#   $1     The program, for example build/src/gui/solidvnc. A name that ends
#          with .exe starts with Wine.
#   $2     The directory for the screenshots.
#   $3...  Optional. The parts of the test: launcher viewer sizes certificate.
#          The default is all of them.
#
# Environment:
#   WINDOWED=yes  Use a small window and not full screen. Wine holds the mouse
#                 in a window with full screen, and stops in an endless loop
#                 when the program is for Windows 95.
set -u
program=$(realpath "$1")
mkdir -p "$2"
shots=$(realpath "$2")
shift 2
size=1024x768
run=("$program")
wait_scale=1
full_screen=yes
if [ -n "${WINDOWED:-}" ]; then
  # A window that fills the local screen is the same as full screen for Wine.
  full_screen=no
  size=800x600
fi
if [[ $program == *.exe ]]; then
  export WINEDEBUG=-all WINEDLLOVERRIDES=mscoree,mshtml=
  run=(wine "$program")
  wait_scale=2
fi

# Start this script again for each part, and join the results. The parts can
# operate at the same time, because each part has its own screens. But Wine
# can use only one screen at a time.
if [ $# -ne 1 ]; then
  [ $# -gt 0 ] || set -- launcher viewer sizes certificate
  logs=$(mktemp -d)
  for part in "$@"; do
    "$0" "$program" "$shots" "$part" >"$logs/$part" 2>&1 &
    [ $wait_scale = 1 ] || wait
  done
  wait
  for part in "$@"; do cat "$logs/$part"; done
  passed=$(cat "$logs"/* | grep -c '^pass: ')
  finished=$(cat "$logs"/* | grep -c '^The part has 0 failures.$')
  rm -rf "$logs"
  echo "$passed checks passed, $(($# - finished)) of $# parts failed. The screenshots are in $shots."
  [ "$finished" -eq $# ]
  exit
fi

part=$1
work=$(mktemp -d)
cd "$work" || exit 1
failed=0
local_display=:$((RANDOM % 10000 + 20000))
remote_display=:$((RANDOM % 10000 + 30000))
port=$((RANDOM % 10000 + 40000))
export SOLIDVNC_CONFIG_DIR=$work/config
mkdir -p "$SOLIDVNC_CONFIG_DIR"
if [ $wait_scale != 1 ]; then
  SOLIDVNC_CONFIG_DIR=$(winepath -w "$SOLIDVNC_CONFIG_DIR" 2>/dev/null)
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
  else
    echo "FAIL: $name"
    failed=$((failed + 1))
    DISPLAY=$local_display import -window root "$shots/failed-$part-$failed.png"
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

# Wait until the window has its final picture, and has the keyboard.
settle() { sleep $wait_scale; }

# Make a screenshot.
#
# Parameters:
#   $1  The file name without the extension.
shot() {
  settle
  DISPLAY=$local_display import -window root "$shots/$1.png"
}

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

# Tell if the program ended.
ended() { ! kill -0 "$viewer" 2>/dev/null; }

# Get the text of the clipboard of a display.
clipboard() { DISPLAY=$1 timeout 2 xclip -selection clipboard -o; }

# Compare the text of a clipboard.
clipboard_is() { [ "$(clipboard "$1")" = "$2" ]; }

# Start the program.
#
# Parameters:
#   $1...  The parameters of the program.
start() {
  DISPLAY=$local_display "${run[@]}" "$@" >>program.txt 2>&1 &
  viewer=$!
}

# Type the password when the program asks for it.
#
# Parameters:
#   $1  The password.
sign_in() {
  eventually window '^Sign in$'
  settle
  user type "$1"
  user key Return
}

# Tell if the sign-in window has the keyboard.
sign_in_has_focus() { [ "$(user getwindowfocus getwindowname)" = "Sign in" ]; }

# Select an entry in the menu of the viewer.
#
# Parameters:
#   $1  The letter of the entry.
menu() {
  user key F8
  settle
  user key "$1"
}

# Start a VNC server, and wait for it.
#
# Parameters:
#   $1...  More parameters for Xvnc.
start_server() {
  Xvnc "$remote_display" -geometry $size -depth 24 -rfbport "$port" -PasswordFile password \
    -AlwaysShared "$@" >/dev/null 2>&1 &
  server=$!
  eventually env DISPLAY="$remote_display" xdpyinfo >/dev/null
}

# Connect with full screen, if that is possible.
connect() {
  cat >test.solidvnc <<EOF
address = localhost::$port
full-screen = $full_screen
EOF
  start test.solidvnc
  sign_in secret
  eventually window 'F8 opens the menu'
  settle
}

test_launcher() {
  start
  check "the launcher opens" eventually window '^SolidVNC$'
  shot launcher
  user type "localhost::$port"
  user key Return
  check "the sign-in window opens" eventually window '^Sign in$'
  shot sign-in
  sign_in wrong
  check "a wrong password gives a message" eventually window '^solidvnc'
  user key Return
  check "the launcher opens again" eventually window '^SolidVNC$'
  settle
  user key Return
  sign_in secret
  check "the viewer window opens" eventually window 'F8 opens the menu'
  shot viewer
  user key F8
  shot menu
  user key c
  check "the menu closes the connection" eventually no_window 'F8 opens the menu'
  check "the program ends" eventually ended
  check "the program keeps the address" received config/recent.txt "localhost::$port"

  # Tab goes to the Connect button, the link to open a file, and the first computer.
  start
  eventually window '^SolidVNC$'
  settle
  shot recent
  # The other address shows that the link connects, and not the Connect button.
  user type "127.0.0.1::1"
  user key --delay 100 Tab Tab Tab Return
  check "a link to a last computer connects" eventually window '^Sign in$'
  user key Escape
  user key Return
}

test_viewer() {
  DISPLAY=$remote_display xev -geometry 400x200+300+250 >xev.txt 2>&1 &
  connect
  # The two screens have the same size, thus the pictures must be the same.
  [ $full_screen = no ] || check "the picture is the same in full screen" eventually same_picture
  user mousemove 500 400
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
}

test_sizes() {
  DISPLAY=$remote_display vncconfig -nowin >/dev/null 2>&1 &
  connect
  printf 'from the server' | DISPLAY=$remote_display xclip -selection clipboard
  check "text comes from the server" eventually clipboard_is "$local_display" 'from the server'
  # The viewer examines the clipboard when its window becomes active.
  DISPLAY=$local_display xterm -geometry 20x5+0+0 &
  other=$!
  settle
  printf 'from the viewer' | DISPLAY=$local_display xclip -selection clipboard
  settle
  kill $other
  check "text goes to the server" eventually clipboard_is "$remote_display" 'from the viewer'

  if [ $full_screen = yes ]; then
    menu f
    settle
  fi
  shot fit
  user getactivewindow windowsize 700 500
  settle
  menu r
  check "the remote screen changes its size" eventually remote_changed
  shot resized
  kill $server
  check "the viewer tells that the server stopped" eventually window '^solidvnc'
}

# Make a certificate, and start a server that uses it.
start_encrypted_server() {
  openssl req -x509 -newkey rsa:2048 -nodes -days 30 -subj /CN=test -keyout key.pem -out cert.pem 2>/dev/null
  start_server -SecurityTypes X509Vnc -X509Cert cert.pem -X509Key key.pem
}

test_certificate() {
  kill $server
  wait $server 2>/dev/null
  start_encrypted_server
  start --require-256-bit "localhost::$port"
  check "a new server gives a question" eventually window '^Is this the correct computer'
  shot new-server
  user key alt+o
  sign_in secret
  check "the viewer opens after the user accepts" eventually window 'F8 opens the menu'
  menu i
  check "the information window opens" eventually window '^Connection information$'
  shot information
  user key Return
  settle
  menu c
  eventually ended

  start "localhost::$port"
  check "a known server gives no question" eventually window '^Sign in$'
  settle
  if [ $wait_scale = 1 ]; then
    # A window manager can give the keyboard to the window below a dialog. Wine
    # does not correct this, but the program for Linux must.
    user windowfocus --sync "$(user search --onlyvisible --name ' - SolidVNC$')"
    settle
    check "the dialog gets the keyboard back" sign_in_has_focus
  fi
  user key Escape
  eventually ended

  kill $server
  wait $server 2>/dev/null
  start_encrypted_server
  start "localhost::$port"
  check "a changed certificate gives a warning" eventually window '^Is this the correct computer'
  shot changed-server
  # Cancel is the default answer.
  user key Return
  check "the program does not connect" eventually ended
}

printf 'secret\nsecret\nn\n' | vncpasswd password >/dev/null 2>&1
Xvfb "$local_display" -screen 0 1024x768x24 >/dev/null 2>&1 &
start_server -SecurityTypes VncAuth
eventually env DISPLAY="$local_display" xdpyinfo >/dev/null
DISPLAY=$local_display openbox >/dev/null 2>&1 &
DISPLAY=$remote_display hsetroot -add '#204080' -add '#d0a040' -gradient 45 >/dev/null
settle

echo "The part $part"
"test_$part"
[ "$failed" = 0 ] || cat program.txt
echo "The part has $failed failures."
[ "$failed" -eq 0 ]
