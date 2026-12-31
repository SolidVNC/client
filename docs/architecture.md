# How the client works

## Parts

| Directory | Contents | Uses |
| --- | --- | --- |
| `src/viewer` | All behavior that needs no window | [SolidVNC core](https://github.com/solidvnc/core) |
| `src/cli` | `solidvnc-cli`, the command-line viewer | `src/viewer` |
| `src/gui` | `solidvnc`, the quick launcher and the viewer window | `src/viewer`, MFC |

The two programs share the options, the settings, the connection files and
the connection. The connection manager will use the same parts.

MFC comes from [clang-retro/mfc](https://github.com/clang-retro/mfc). On
Windows it uses the Windows functions. On Linux and macOS it uses a small
layer that gives the Windows functions with X11 or Cocoa.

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

## Options

`optionTable()` has one line for each option. The command line, the
connection files and the settings file read this table. To add an option, add
a member to `ViewerOptions` and a line to the table. The options dialog also
needs a control for it.

## Server certificates

`ServerTrust` keeps the certificates that the user accepted. The program
asks the user in these conditions:

- The server is new.
- The certificate is not the same as before.
- The server had a certificate before, but it shows none now.

The core makes a catchphrase from the certificate. Two persons can compare
the catchphrase by telephone.

## Pictures

`Scaler` calculates each local pixel as the average of the remote pixels
below it, with a weight for each. Small text stays legible. Refer to
[Benchmarks](benchmarks.md). The window scales only the areas that changed.

## Keyboard

The core sends X11 key symbols. `keyboard.cpp` changes the Windows key codes
and characters to these symbols. It remembers the symbol for each key that is
down, and sends the same symbol when the key goes up. When the window is not
active, the viewer releases all keys.

## Known limits

- The search for the name of a computer cannot stop. The window closes
  immediately, but the search continues in the background until the system
  gives a result.
- On Linux with Wayland and without X11, the window does not know when it is
  not active.
- The program does not save passwords.
