# How the client works

## Parts

| Directory | Contents | Uses |
| --- | --- | --- |
| `src/viewer` | All behavior that needs no window | [SolidVNC core](https://github.com/solidvnc/core) |
| `src/cli` | `solidvnc-cli`, the command-line viewer | `src/viewer` |
| `src/gui` | `solidvnc`, the quick launcher, `solidvnc-manager`, the connection manager, and the viewer window | `src/viewer`, MFC |

All programs share the options, the settings, the saved computers, the
connection files and the connection.

`ViewerApp` is the base class of the two programs with windows. It reads the
command line and opens the viewer window. `LauncherApp` and `ManagerApp` add
only their first window.

MFC comes from [clang-retro/mfc](https://github.com/clang-retro/mfc). On
Windows it uses the Windows functions. On Linux and macOS it uses a small
layer that gives the Windows functions with X11 or Cocoa.

## Protocols

`parseServerAddress()` finds the protocol from the start of the address.
`makeSession()` makes the session for it. After that, all code uses the base
class `Session` of the core, and the protocol makes no difference.

The RDP client is `rdp::ClientSession` of the core. Its
[documentation](https://github.com/solidvnc/core/blob/main/docs/rdp.md) gives
its functions. It asks for 32-bit color, and then a server can use the graphics
pipeline with RemoteFX and ClearCodec. With `SOLIDVNC_SLOW_COMPUTER`, which is for
DOS, Windows 95 to 2000 and old Macs, it asks for 16-bit color. The server then
sends less data.

The session makes its own connections, because a server can send the user to a
different computer.

## Codes

`parseServerAddress()` also knows the codes of a gateway. The result has
`Protocol::Code`, and the code is the host. Thus the saved computers, the
pictures and the list of certificates use a code as they use an address.

`ViewerConnection` gives the code to the `GatewayClient` of the core. The result
is a stream, and the VNC session uses it in place of TCP. The gateway does not
wait while a user reads its catchphrase. Thus the client closes the connection
to a new gateway, asks the user, and connects again.

`waitFor()` does a function that needs much time, and `stop()` can end it. The
gateway and the sign-in in the web browser use it.

## Settings of an administrator

`LockedSettings` has the settings of `solidvnc::policy` that the user cannot
change. `SettingsStore` uses them for the saved settings. `ViewerApp::connect()`
and the command-line program apply them again immediately before a connection,
thus no connection file, saved computer or option can go around them.

## Sound

`SoundOutput` plays the sound of the server. Each system has a class for its
sound device: `waveOut` on Windows, an audio queue on macOS and iOS, an audio
unit on Mac OS X 10.4, ALSA on Linux, and AAudio on Android. DOS and the
classic Mac OS have none. If there is no device, `ViewerConnection` tells the
server to keep its sound.

The network thread gives the samples to the device, and never waits for it.
The sound starts after 80 ms of silence, thus a small delay of the network
makes no gap. If the device has more than 400 ms, `SoundOutput` ignores new
samples, thus the sound does not stay behind the picture.

## Video

`makeVncSession()` gives the H.264 functions of the system to the core if the
option is on. The first call can load GStreamer, which needs 0.7 seconds on a
new computer and 0.01 seconds later. Thus the network thread does it. The
[core](https://github.com/solidvnc/core/blob/main/docs/video.md) decodes the
video into the usual picture.

## Chat

`ViewerConnection` asks the core for the chat if the option is on.
`ChatChanged` tells if the server permits it. `ChatWindow` shows the messages,
and `ChatLog` contains their text. The interface gets a maximum of 100 waiting
messages, and `ChatLog` has a maximum of 30,000 bytes. Thus a server cannot
fill the memory.

## Printing

| Part | Work |
| --- | --- |
| `PrinterOutput` | Operates the printers of a system. Windows uses GDI. Linux and macOS use CUPS, which the program loads while it runs |
| `PrintQueue` | Has the thread for the printer, and the directory for the files |
| `convertToPdf()` | Changes page images to PDF, because all CUPS systems can print it |

`ViewerConnection` starts a `PrintQueue` when the connection permits printing.
The queue finds the usual printer, and the connection tells the server about it.
After that, the `FileExchange` of the core receives the jobs.

A server deletes its copy after the client has the file. Thus the queue prints
all of its jobs before the program stops.

On Windows, a page goes to the printer in parts of up to 256 rows, because old
drivers cannot use a full page. Parts that are fully white do not go to the
printer. Windows gets no PDF files, because it has no function that prints them
on all versions.

## Files

The `FileExchange` of the core does the transfers. `ViewerConnection` starts
it when the connection permits files, and sends `TransfersChanged` after each
change of the list.

`filesToSend()` can need a long time for a large folder. Thus it has its own
thread.

`FilesWindow` compares the new list with the lines on the screen, and draws
only the lines that changed. It shows a maximum of 100 waiting files, because
a folder can have many thousands.

`SideWindow` is the base class of `ChatWindow` and `FilesWindow`. It opens a
window with or without the keyboard.

## Recordings

The core writes and reads the files. `SessionRecording` keeps a copy of the
remote screen, and gives it to the `Recorder` of the core. The sender thread
starts and stops a recording, because this can need time for the disk.

Before the start, `ViewerConnection` tells the server. The server permits the
recording or refuses it. If it cannot tell the persons, the event
`RecordingChanged` has the step `TellPeople`, and the window asks the user.

The `Player` of the core is also a `Session`. Thus the window shows a
recording as it shows a connection, and only adds `PlayerBar`. `WindowBar` is
the base class of this bar and of `NoticeBar`, the sign for a recording.

## Threads

`ViewerConnection` has two threads. One thread reads from the server. The
other thread sends the input. Thus the interface never waits for the network.

1. The network thread puts an event in a queue, or puts a changed area in
   `SharedPicture`.
2. It calls the wake function. The window sends itself one message.
3. The interface thread gets all events and all changed areas, and draws
   them one time.

If the network is faster than the window, more than one change comes together.
If the network is slow, the sender keeps only the last mouse position. It
never drops a key or a mouse button.

An event such as `TrustNeeded` or `CredentialsNeeded` stops the network
thread until the user answers.

## Sign-in

The network thread selects the method. If the server and the options permit
it, `SingleSignOn` gets a Kerberos ticket, and the user sees no question. If
the server refuses the ticket, the thread connects again without it.

If not, `CredentialsNeeded` has the methods that this computer can use. For an
account service, the core makes the address of a web page, and `BrowserNeeded`
gives it to the window. The thread waits for the web browser. `stop()` can end
this wait.

`RowDialog` is the base class of the dialogs that add or remove rows at the
start: one button for each account service, and one field for each question.

The tests have a different `SingleSignOn` class, with an account service in
memory.

## Options

`optionTable()` has one line for each option. The command line, the
connection files and the settings file read this table. To add an option, add
a member to `ViewerOptions` and a line to the table. The options dialog also
needs a control for it.

## Saved computers

`ComputerList` reads and writes `computers.txt`. More than one program can
use the file at the same time:

- Before each change, the list reads the file again.
- When the connection manager becomes active, it reads the file again if the
  file changed.

The connection manager starts itself again for each connection, with the
name of the computer as the argument. Thus a problem in one connection has
no effect on the others.

At the end of a connection, `ViewerFrame` gives the last picture to
`ThumbnailStore`. The store makes it smaller and writes a BMP file. The
address gives the name of the file, thus a new name for the computer keeps
the picture. The manager reads a picture only when it must show it.

## Start a computer

`WakeList` keeps the network cards of each computer in `wake-list.txt`. The key
is the address with the port, as for the certificates. Two computers behind one
router thus do not mix their cards.

`ViewerConnection` does the work for all programs:

- It saves the cards when `onNetworkCards()` gives them.
- After a failed attempt to connect, `event::Ended::canWake` tells if there are
  cards for the computer. The program can then ask the user.
- If `SavedConnection::wake` is set, it sends the packets and posts
  `event::Waking`. Then it tries to connect every two seconds. It sends the
  packets again before each attempt, because a network can lose them.

The two minutes are in `LocalParts::wakeTime`. A computer can refuse the
connection while it starts, thus a refusal does not stop the attempts.

## Server certificates

`ServerTrust` keeps the certificates that the user accepted. The program
asks the user in these conditions:

- The server is new.
- The certificate is not the same as before.
- The server had a certificate before, but it shows none now.

It also has the certificates of the gateways. Their usual port makes their names
different from those of the computers.

The core makes a catchphrase from the certificate. Two persons can compare
the catchphrase by telephone.

## Pictures

`Scaler` calculates each local pixel as the average of the remote pixels
below it, with a weight for each. Small text stays legible. Refer to
[Benchmarks](benchmarks.md). The window scales only the areas that changed.

## Appearance

`src/gui/style.h` has the appearance that all windows share:

| Part | Function |
| --- | --- |
| `Styled<Base>` | Gives a window a white body and the band with the logo |
| `StyledDialog` | The base class of the dialogs. It uses the message font of the system. |
| `IconView`, `Divider` | Show a line icon, or a thin line |
| `LinkButton`, `IconButton` | Buttons that look like a link or an icon. Their base class is `FlatButton`. |
| `palette()` | The colors. With high contrast, they are the colors of the user. |

`src/gui/artwork.cpp` has the logo and the icons as SVG path data.
`VectorShape` draws them with smooth edges. It uses no function of the
system, thus the result is the same on Windows 95 and on macOS.

To use the appearance in a new window that is not a dialog:

1. Use `Styled<CFrameWnd>` as the base class, and set `WS_CLIPCHILDREN`.
2. In `OnCreate`, call `fonts_.create(messageFont())`.
3. Set `band_`. Put your own controls after `bandLogoWidth()`.

## Links and files

Windows and Linux put a link in the command line, after `--link`.
`parseLink()` reads it. The path of a file is an argument without an option.
macOS sends an event for a link or a file. `receiveArguments()` waits for it at
the start of the program, and makes the same arguments. For each subsequent
link or file, the program starts itself again.

## Keyboard

The core sends X11 key symbols. `keyboard.cpp` changes the Windows key codes
and characters to these symbols. It remembers the symbol for each key that is
down, and sends the same symbol when the key goes up. When the window is not
active, the viewer releases all keys.

## DOS

MFC draws the windows itself on DOS, with a VESA or VGA video mode. The
differences from the other systems are:

- DOS runs one program. The connection manager hides its window and opens the
  viewer in the same program.
- The network starts in the background when the program starts, because DHCP
  can need some seconds.
- `RandomDialog` collects random numbers one time. The core tells
  [the reason](https://github.com/solidvnc/core/blob/main/docs/encryption.md#random-numbers-on-dos).
- The core replaces the memory functions of the C library. Refer to its
  [benchmarks](https://github.com/solidvnc/core/blob/main/docs/benchmarks.md#memory-on-old-systems).

## Old Macs

On the classic Mac OS, MFC draws the windows itself and copies them to the
screen. The differences from the other systems are:

- The connection manager opens the viewer in the same program, as on DOS. Thus
  the package has only this program.
- The threads are cooperative. A thread operates until it waits.
- `RandomDialog` collects random numbers one time, as on DOS.

`BitmapFormat` describes pixels to Windows functions. The processors 68k and
PowerPC have the highest byte of a number first, but a Windows bitmap has the
lowest byte first. `BitmapFormat` gives the position of each color, thus the
program does not change the pixels.

On Mac OS X 10.4 to 10.14, the programs are the same as on macOS.

## Known limits

- The search for the name of a computer cannot stop. The window closes
  immediately, but the search continues in the background until the system
  gives a result.
- On Linux with Wayland and without X11, the window does not know when it is
  not active.
- The program does not save passwords.
