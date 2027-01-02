#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Operate the viewer window as a user does, with a TigerVNC server.
# docs/testing.md gives the necessary packages.
#
# Parameters:
#   $1     The program, for example build/src/gui/solidvnc. A name that ends
#          with .exe starts with Wine. The connection manager must be in the
#          same directory.
#   $2     The directory for the screenshots.
#   $3...  Optional. The parts of the test: launcher link viewer sizes
#          certificate manager wake.
#          The default is all of these. Three more parts are not for all
#          programs: rdp needs the FreeRDP shadow server, and no-manager needs the
#          program for Linux. The parts chat,
#          files, sound, printing, recording, questions and gateway need the
#          program TEST_SERVER. The parts files, sound and printing also need the
#          program for Linux.
#
# Environment:
#   TEST_SERVER   The path of build/tests/test_server, for the parts that need it.
#   WINDOWED=yes  Use a small window and not full screen. Wine holds the mouse
#                 in a window with full screen, and stops in an endless loop
#                 when the program is for Windows 95.
set -u
program=$(realpath "$1")
mkdir -p "$2"
shots=$(realpath "$2")
[ -z "${TEST_SERVER:-}" ] || export TEST_SERVER=$(realpath "$TEST_SERVER")
shift 2
size=1024x768
local_size=$size
run=("$program")
manager=("$program-manager")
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
  manager=(wine "${program%.exe}-manager.exe")
  wait_scale=2
fi

# Start this script again for each part, and join the results. The parts can
# operate at the same time, because each part has its own screens. But Wine
# can use only one screen at a time.
if [ $# -ne 1 ]; then
  [ $# -gt 0 ] || set -- launcher link viewer sizes certificate manager wake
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
[ "$part" != no-manager ] || local_size=1920x1080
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

# Tell that a command, which the parameters give, has no success.
not() { ! "$@"; }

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
#
# Parameters:
#   $1  Optional. The permitted difference of a color. The default is 0.
same_picture() {
  DISPLAY=$local_display import -window root local.png
  DISPLAY=$remote_display import -window root remote.png
  [ "$(compare -fuzz "${1:-0}" -metric AE local.png remote.png null: 2>&1)" = 0 ]
}

# Tell if the remote program got a text.
#
# Parameters:
#   $1  The file with the input of the remote program.
#   $2  The regular expression.
received() { grep -qE -- "$2" "$1"; }

# Tell that a file does not have a text. The parameters are those of received().
not_received() { ! received "$@"; }

# Tell if there is a file.
#
# Parameters:
#   $1  The pattern of the path.
has_file() { compgen -G "$1" >/dev/null; }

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

# Examine the text of the local clipboard. The line ends become spaces.
#
# Parameters:
#   $1  The regular expression.
clipboard_has() { clipboard "$local_display" | tr '\r\n' '  ' | grep -qE "$1"; }

# Start the program.
#
# Parameters:
#   $1...  The parameters of the program.
start() {
  DISPLAY=$local_display "${run[@]}" "$@" >>program.txt 2>&1 &
  viewer=$!
}

# Start the connection manager.
start_manager() {
  DISPLAY=$local_display "${manager[@]}" >>program.txt 2>&1 &
  viewer=$!
  eventually window '^SolidVNC connection manager$'
  settle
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

# Tell if the viewer has the keyboard, and not its chat window.
viewer_has_focus() { [[ $(user getactivewindow getwindowname) == *"F8 opens the menu"* ]]; }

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

  # Tab goes to Connect, Save, the link to open a file, and the first computer.
  start
  eventually window '^SolidVNC$'
  settle
  shot recent
  # The other address shows that the link connects, and not the Connect button.
  user type "127.0.0.1::1"
  user key --delay 100 Tab Tab Tab Tab Return
  check "a link to a last computer connects" eventually window '^Sign in$'
  user key Escape
  user key Return
}

# Operate a link as the system does.
test_link() {
  start --link "vnc://localhost:$port/"
  check "a link gives a question" eventually window '^SolidVNC$|^solidvnc$'
  shot link
  user key Return
  check "the usual answer is No" eventually ended
  start --link "vnc://localhost:$port/" --view-only
  eventually window '^SolidVNC$|^solidvnc$'
  settle
  user key Return
  check "a link with more arguments does not connect" eventually ended
  start --link "vnc://localhost:$port/"
  eventually window '^SolidVNC$|^solidvnc$'
  settle
  user key alt+y
  check "the answer Yes connects" eventually window '^Sign in$'
  user key Escape
  eventually window '^SolidVNC$'
  user key Escape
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

  menu v
  check "the title shows the view-only mode" eventually window 'view only'
  settle
  user key --delay 60 F2
  user click 3
  # The next key comes to the server after the others, thus no wait is necessary.
  menu v
  check "the view-only mode stops" eventually no_window 'view only'
  settle
  user key --delay 60 F3
  check "the server gets keys again" eventually received xev.txt 'keysym 0x[0-9a-f]+, F3\)'
  check "view-only sends no keys" not received xev.txt 'keysym 0x[0-9a-f]+, F2\)'
  check "view-only sends no clicks" not received xev.txt 'button 3'
}

# Tell if the viewer window has the size of the local screen.
fills_screen() {
  user search --onlyvisible --name 'F8 opens the menu' getwindowgeometry | grep -q "Geometry: $local_size"
}

# Use full screen without a window manager. The remote screen is smaller than
# the local one, thus the window first gets the size of the remote screen and
# immediately after that the full size. A late report about the first size
# must not undo the second one.
test_no-manager() {
  connect
  check "full screen needs no window manager" eventually fills_screen
  shot no-manager
  menu c
  check "the menu closes the connection" eventually ended
}

test_sizes() {
  DISPLAY=$remote_display vncconfig -nowin >/dev/null 2>&1 &
  printf 'an old secret' | DISPLAY=$local_display xclip -selection clipboard
  connect
  settle
  check "text from before the connection stays here" not clipboard_is "$remote_display" 'an old secret'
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

test_manager() {
  local list=config/computers.txt
  start_manager
  check "the manager opens" window '^SolidVNC connection manager$'
  shot manager-empty
  user key ctrl+n
  check "the window for a new computer opens" eventually window '^New computer$'
  settle
  user type 'Test "PC" 1'
  user key Tab
  user type "localhost::$port"
  user key Tab
  user type Work
  shot new-computer
  user key Return
  check "the list has the computer" eventually received $list '^\[Test "PC" 1\]'
  check "the list has the address" received $list "^address = localhost::$port"
  check "the list has the group" received $list '^group = Work'
  settle
  user key ctrl+n
  eventually window '^New computer$'
  settle
  user type 'test "pc" 1'
  user key Tab
  user type other
  user key Return
  check "two computers cannot have the same name" eventually window '^solidvnc-manager'
  user key Return
  eventually window '^New computer$'
  settle
  user type Other
  user key Return
  check "the user can correct the name" eventually received $list '^\[Other\]'
  settle

  user key ctrl+f
  user type 'work tes'
  shot search
  user key Return
  sign_in secret
  check "a search and the Return key connect" eventually window '^Test "PC" 1 - SolidVNC \(F8'
  check "the manager stays open" window '^SolidVNC connection manager$'
  menu c
  check "the viewer closes" eventually no_window 'F8 opens the menu'
  check "the program keeps a small picture" eventually has_file 'config/thumbnails/*.bmp'
  shot manager

  user key ctrl+a
  user type Other
  user key Tab Tab Tab
  user key Delete
  check "the program asks before it deletes" eventually window '^solidvnc-manager'
  user key alt+y
  check "the list does not have the computer" eventually not_received $list '^\[Other\]'
  settle
  user key alt+v
  user key d
  check "the program remembers the view" eventually received config/manager.txt '^view = details'
  shot details
  user key alt+f
  user key x
  check "the manager ends" eventually ended

  start 'test "PC" 1'
  check "the launcher knows the saved computer" eventually window '^Sign in$'
  settle
  user key Escape
  eventually ended

  start
  eventually window '^SolidVNC$'
  settle
  user key ctrl+a
  user type saved-pc
  user key alt+s
  check "the launcher can save a computer" eventually window '^New computer$'
  settle
  user type 'From the launcher'
  user key Return
  check "the list has the computer of the launcher" eventually received $list '^\[From the launcher\]'
  check "the list has its address" received $list '^address = saved-pc'
  settle
  shot launcher-saved
  user key Escape
}

# A computer that is off is a server that does not operate yet. The packets do
# not leave this computer, because their address is for local use only.
test_wake() {
  kill $server
  wait $server 2>/dev/null
  start "localhost::$port"
  check "an unknown computer gives a message" eventually window '^solidvnc'
  settle
  user key Return
  check "the program does not offer to start it" eventually window '^SolidVNC$'
  settle
  user key Escape
  eventually ended

  echo "localhost::$port = 02-00-00-00-00-01 127.255.255.255" >config/wake-list.txt
  start "localhost::$port"
  check "a known computer gives a question" eventually window '^solidvnc'
  shot wake-question
  user key Return
  eventually window '^localhost'
  shot waking
  check "the program waits for the computer" not ended
  start_server -SecurityTypes VncAuth
  check "the program connects when the computer is on" eventually window '^Sign in$'
  settle
  user key Escape
  eventually window '^SolidVNC$'
  settle
  user key Escape
  eventually ended

  printf '[Office]\naddress = localhost::%s\n' "$port" >config/computers.txt
  start_manager
  user key alt+f
  shot manager-wake
  user key s
  check "the manager can start a computer" eventually window '^Sign in$'
  settle
  user key Escape
}

test_rdp() {
  # The server compares the password with this NT hash of "test1234".
  echo "sam:::3b1b47e42e0463276e3ded6cef349f93:::" >sam
  DISPLAY=$remote_display xev -geometry 400x200+300+250 >xev.txt 2>&1 &
  DISPLAY=$remote_display HOME=$work freerdp-shadow-cli3 "/port:$((port + 1))" /bind-address:127.0.0.1 \
    /sec:nla /sam-file:sam >shadow.txt 2>&1 &
  settle
  start
  eventually window '^SolidVNC$'
  settle
  shot launcher-rdp
  user key Escape
  eventually ended

  start --full-screen=$full_screen "rdp://localhost::$((port + 1))"
  check "a new RDP server gives a question" eventually window '^Is this the correct computer'
  shot new-server-rdp
  user key alt+o
  eventually window '^Sign in$'
  settle
  user type sam
  user key Tab
  user type test1234
  shot sign-in-rdp
  user key Return
  check "the viewer opens" eventually window 'F8 opens the menu'
  settle
  # RDP has no exact encoding for all pictures.
  [ $full_screen = no ] || check "the picture is almost the same" eventually same_picture 25%
  user mousemove 500 400
  user click 1
  check "the RDP server gets a click" eventually received xev.txt '^ButtonPress'
  # Text goes as characters, and the shadow server of Ubuntu 24.04 ignores them.
  # The core tests these with xrdp. The keys here go as positions.
  user key --delay 60 ctrl+c Left F5
  check "the RDP server gets Ctrl+C" eventually received xev.txt 'state 0x4, .*, c\)'
  for symbol in Left F5; do
    check "the RDP server gets the key $symbol" eventually received xev.txt "keysym 0x[0-9a-f]+, $symbol\)"
  done
  menu i
  check "the information window opens" eventually window '^Connection information$'
  shot information-rdp
  user key Return
  settle
  menu c
  check "the menu closes the RDP connection" eventually ended
}

# Connect to the SolidVNC server, and accept it.
#
# Parameters:
#   $1...  The parameters of the server.
connect_solidvnc() {
  reach_solidvnc "$@"
  eventually window '^test computer - SolidVNC \(F8'
}

# Start the SolidVNC server, and accept its certificate.
#
# Parameters:
#   $1...  The parameters of the server.
reach_solidvnc() {
  rm -f address.txt  # Do not read the address of the server before this one.
  "$TEST_SERVER" "$@" >address.txt &
  eventually received address.txt ::
  start "$(cat address.txt)"
  eventually window '^Is this the correct computer'
  settle
  user key alt+o
}

# Tell if a window of the sign-in has the picture of the questions. Both
# windows have the same title, and only the second one is for the code.
questions_open() { [ "$(user search --onlyvisible --name '^Sign in$' getwindowgeometry | grep Geometry)" != "$1" ]; }

test_questions() {
  reach_solidvnc sign-in
  eventually window '^Sign in$'
  settle
  local first
  first=$(user search --onlyvisible --name '^Sign in$' getwindowgeometry | grep Geometry)
  user type sam
  user key Tab
  user type secret
  user key Return
  check "the program shows the question of the server" eventually questions_open "$first"
  settle
  user type 123456
  shot questions
  user key Return
  check "a correct code connects" eventually window '^test computer - SolidVNC \(F8'
  settle
  menu c
  check "the menu closes the connection" eventually ended
}

# Tell if the program has the window for a page of the options.
gateway_wanted() { window '^This code needs a gateway'; }

test_gateway() {
  "$TEST_SERVER" gateway >address.txt &
  eventually received address.txt '^[0-9]{3}-'
  start "$(tail -n 1 address.txt)"
  check "a code without a gateway gives a question" eventually gateway_wanted
  settle
  user type "$(head -n 1 address.txt)"
  user key Tab
  user type key
  shot gateway-options
  user key Return
  check "a new gateway gives a question" eventually window '^Is this the correct gateway'
  shot new-gateway
  user key alt+o
  check "a new computer gives a question" eventually window '^Is this the correct computer'
  settle
  user key alt+o
  check "the code connects" eventually window '^test computer - SolidVNC \(F8'
  settle
  menu i
  check "the information window opens" eventually window '^Connection information$'
  shot information-gateway
  user key Return
  settle
  menu c
  check "the menu closes the connection" eventually ended
  check "the program keeps the gateway" received config/gateway.txt '^access-key = key'
  check "the program does not keep a one-time code" not test -s config/recent.txt

  start "$(tail -n 1 address.txt)"
  check "a used code gives a message" eventually window '^solidvnc|^SolidVNC$'
  shot used-code
  user key Return
}

test_chat() {
  connect_solidvnc chat
  check "a message opens the chat window" eventually window '^Chat - test computer$'
  settle
  check "the viewer keeps the keyboard" viewer_has_focus
  menu h
  settle
  user type 'Hello'
  user key Return
  settle
  shot chat
  user key Tab Tab
  user key ctrl+a ctrl+c
  check "the message and the answer are in the window" eventually \
    clipboard_has 'test computer: Welcome.*You: Hello.*test computer: Answer: Hello'
  user key Escape
  check "the chat window closes" eventually no_window '^Chat - '
  check "the connection continues" window '^test computer - SolidVNC'
  settle
  menu h
  check "the chat window opens again" eventually window '^Chat - test computer$'
  settle
  user key Escape
  settle
  menu c
  check "the menu closes the connection" eventually ended
}

test_files() {
  mkdir server holiday
  echo 'a photo' >holiday/photo.jpg
  echo 'a letter' >holiday/letter.txt
  echo 'from here' >report.txt
  # The program saves the files in the directory Downloads.
  export HOME=$work
  connect_solidvnc files server holiday
  check "an offered file opens the files window" eventually window '^Files - test computer$'
  settle
  check "the viewer keeps the keyboard" viewer_has_focus
  check "the program saves no file without an answer" not has_file 'Downloads/holiday*'
  menu l
  settle
  user key alt+l
  check "the program saves the files" eventually cmp -s holiday/photo.jpg Downloads/holiday/photo.jpg
  check "the program saves all files" eventually cmp -s holiday/letter.txt Downloads/holiday/letter.txt
  user key alt+f
  eventually window '^Open$'
  settle
  user key alt+n
  user type "$work/report.txt"
  user key Return
  check "the server gets the file" eventually cmp -s report.txt server/report.txt
  shot files
  # A large file stays active for some time.
  truncate -s 20G film.mkv
  user key alt+f
  eventually window '^Open$'
  settle
  user key alt+n
  user type "$work/film.mkv"
  user key Return
  settle
  shot files-active
  user key Escape
  check "the files window closes" eventually no_window '^Files - '
  settle
  menu c
  check "the viewer asks before it stops a file" eventually window '^SolidVNC$'
  shot files-question
  user key Return
  settle
  check "the connection continues" window '^test computer - SolidVNC'
  menu c
  settle
  user key alt+y
  check "the answer Yes closes the connection" eventually ended
}

# Tell if a file has a tone of 1000 Hz. The codec changes the samples, thus
# count the waves. The file does not have the last ones before the program ends.
#
# Parameters:
#   $1  The file with 16-bit stereo samples.
has_tone() {
  python3 - "$1" <<'EOF'
import array, sys
samples = array.array("h", open(sys.argv[1], "rb").read())[::2]
starts = [i for i in range(1, len(samples)) if samples[i - 1] < 0 <= samples[i]]
waves = sum(1 for a, b in zip(starts, starts[1:]) if abs(b - a - 48) <= 1)
sys.exit(not (waves > 500 and max(samples) > 8000))
EOF
}

# The sound device of this part is a file.
test_sound() {
  cat >asound.conf <<EOF
pcm.!default { type file format raw file "$work/sound.raw" slave.pcm { type null } }
ctl.!default { type null }
EOF
  export ALSA_CONFIG_PATH=$work/asound.conf
  connect_solidvnc sound
  check "the sound of the server comes to the device" eventually has_tone sound.raw
  menu c
  check "the menu closes the connection" eventually ended
}

# Start a print server that only this part uses. It keeps the documents of its
# printer "office" in print/spool.
start_print_server() {
  # The print server of a system can use only its usual directories, but a copy of the program can use all.
  cp /usr/sbin/cupsd print-server
  mkdir -p print/{etc,spool,tmp,cache,state}
  local account
  account=$(id -un)
  # CUPS does not accept root as the user for its jobs.
  if [ "$account" = root ]; then
    account=lp
    chmod a+rx "$work"
    chown -R lp print
  fi
  cat >print/etc/cups-files.conf <<EOF
User $account
Group $(id -gn "$account")
SystemGroup $(id -gn)
ServerRoot $work/print/etc
RequestRoot $work/print/spool
TempDir $work/print/tmp
CacheDir $work/print/cache
StateDir $work/print/state
AccessLog $work/print/access.txt
ErrorLog $work/print/errors.txt
PageLog $work/print/pages.txt
EOF
  cat >print/etc/cupsd.conf <<EOF
Listen $work/print/socket
Browsing Off
DefaultAuthType None
<Location />
  Order allow,deny
  Allow all
</Location>
<Policy default>
  <Limit All>
    Order deny,allow
  </Limit>
</Policy>
EOF
  ./print-server -f -c "$work/print/etc/cupsd.conf" -s "$work/print/etc/cups-files.conf" >print/output.txt 2>&1 &
  export CUPS_SERVER=$work/print/socket
  eventually lpadmin -p office -E -v file:///dev/null -m raw 2>/dev/null
  lpadmin -d office
}

# Tell if the printer has a document with a page that has the size A4.
has_page() { cat print/spool/d* | grep -aq 'MediaBox \[0 0 595.44 841.68\]'; }

test_printing() {
  start_print_server
  connect_solidvnc print
  check "the document of the server comes to the printer" eventually has_page
  menu c
  check "the menu closes the connection" eventually ended
  check "the files of the print jobs go away" not test -e "$work/config/print"
  cupsreject office
  connect_solidvnc print
  check "a message tells about a failure of the printer" eventually window '^SolidVNC$'
  shot print-failure
  user key Return
  settle
  check "the connection continues" window '^test computer - SolidVNC'
  menu c
  check "the menu closes the connection" eventually ended
}

# Tell that the screen has the red color of the notice about a recording.
has_notice() {
  DISPLAY=$local_display import -window root notice.png
  convert notice.png -format %c histogram:info: | grep -q '#B00020'
}

test_recording() {
  # The configuration directory already has the form of the system.
  local path=${SOLIDVNC_CONFIG_DIR%config}office.svr
  connect_solidvnc recording
  settle
  check "there is no notice before a recording" not has_notice
  menu e
  check "the program asks for the file" eventually window '^Save( As)?$'
  settle
  shot record-file
  user key alt+n ctrl+a
  user type "$path"
  user key Return
  check "a notice shows the recording" eventually has_notice
  settle
  shot recording
  check "the file is not empty" test -s office.svr
  menu e
  check "the notice goes away at the end" eventually not has_notice
  menu c
  check "the menu closes the connection" eventually ended

  start "$path"
  check "the program plays the recording" eventually window '^test computer - SolidVNC \(F8'
  settle
  check "a recording is not a connection" not window '^Is this the correct computer'
  user key space
  settle
  shot player
  DISPLAY=$local_display import -window root first.png
  settle
  DISPLAY=$local_display import -window root second.png
  check "the space key makes a pause" cmp <(convert first.png rgb:-) <(convert second.png rgb:-)
  user key Left
  settle
  DISPLAY=$local_display import -window root second.png
  check "the left arrow key goes back" not cmp -s <(convert first.png rgb:-) <(convert second.png rgb:-)
  # A button gets the keyboard after a click. F8 must open the menu also then.
  eval "$(user getactivewindow getwindowgeometry --shell)"
  user mousemove $((X + 25)) $((Y + HEIGHT - 15)) click 1
  settle
  shot player-click
  menu c
  check "the menu closes the recording" eventually ended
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
Xvfb "$local_display" -screen 0 "${local_size}x24" >/dev/null 2>&1 &
start_server -SecurityTypes VncAuth
eventually env DISPLAY="$local_display" xdpyinfo >/dev/null
[ "$part" = no-manager ] || DISPLAY=$local_display openbox >/dev/null 2>&1 &
DISPLAY=$remote_display hsetroot -add '#204080' -add '#d0a040' -gradient 45 >/dev/null
settle

echo "The part $part"
"test_$part"
[ "$failed" = 0 ] || cat program.txt
echo "The part has $failed failures."
[ "$failed" -eq 0 ]
