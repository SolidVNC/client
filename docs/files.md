# Settings and files

## The computer

You can write the computer in one of these forms:

| Form | Example | Connects to |
| --- | --- | --- |
| `HOST` | `office-pc` | Port 5900 |
| `HOST:DISPLAY` | `office-pc:1` | Port 5900 plus the display number |
| `HOST::PORT` | `office-pc::6000` | The port that you give |
| `rdp://HOST` | `rdp://office-pc` | Windows Remote Desktop, port 3389 |
| `rdp://HOST::PORT` | `rdp://office-pc::3390` | Windows Remote Desktop, the port that you give |
| `ica://HOST` | `ica://office-pc` | Citrix, port 1494 |
| `ica://HOST::PORT` | `ica://office-pc::1495` | Citrix, the port that you give |
| A one-time code | `123-456-789` | The SolidVNC server with this code, through your [gateway](#the-gateway) |
| A permanent code | `abcd-efgh-2345-67ab` | The SolidVNC server with this code, through your gateway |

`vnc://` before an address is also correct, but it is not necessary.

Write the hyphens of a permanent code, because a computer can have a name with
16 letters. You can write spaces in place of the hyphens. If a computer has a
name that looks like a code, write `vnc://` before the name.

[Windows Remote Desktop](windows.md#windows-remote-desktop) has more
information about `rdp://`, and [Citrix](windows.md#citrix) has more
information about `ica://`.

You can also give the name of a saved computer, or the path of a connection
file or a [recording](windows.md#recordings), for example `office.svr`. If a
name has spaces, put it between quotation marks.

## Links

The installer makes SolidVNC the program for links that start with `vnc://`,
`rdp://` and `ica://`, for example on a web page:

| Link | Connects to |
| --- | --- |
| `vnc://office-pc` | Port 5900 |
| `vnc://office-pc:5901` | Port 5901 |
| `rdp://office-pc` | Port 3389 |
| `rdp://full%20address=s:office-pc:3390` | Port 3390. Microsoft uses this form. |
| `ica://office-pc` | Port 1494 |

In a link, the number is always a port, and not a display. The program asks
you before it connects. It ignores all other data in the link, for example a
password.

| System | The program for the links |
| --- | --- |
| Windows | SolidVNC, if no other program had them. To change it, open **Default apps** in the Windows settings. |
| Linux | `xdg-mime default solidvnc-link.desktop x-scheme-handler/vnc` selects SolidVNC for `vnc://`. |
| macOS | macOS opens `vnc://` with its own Screen Sharing. To change it, put the two programs in **Applications**. Then open the options, and select **Open vnc:// links with SolidVNC** on the page **Connection**. Clear it to use Screen Sharing again. |

The system starts `solidvnc --link LINK`. No other arguments are permitted
with `--link`.

## The gateway

A gateway connects you to a computer that is behind a router. Type the address
and the access key of your gateway on the page **Gateway** of the options. The
usual port is 5990. For a different port, write `HOST::PORT`.

The program keeps these in `gateway.txt`:

```
address = gateway.example.com
access-key = the key from the person who operates the gateway
```

- All computers with a code use this gateway. A connection file or a saved
  computer cannot select a different one.
- A link cannot contain a code.
- The program does not keep a one-time code in the list of last computers,
  because the code is good for only one connection.

## Options

The command line, the connection files and the settings file use the same
names.

| Name | Values | Default | Function |
| --- | --- | --- | --- |
| `view-only` | `yes`, `no` | `no` | Show the screen, but send no keys and no mouse data |
| `shared` | `yes`, `no` | `yes` | Let other viewers stay connected |
| `full-screen` | `yes`, `no` | `no` | Start in full screen |
| `clipboard` | `yes`, `no` | `yes` | Share the clipboard text |
| `sound` | `yes`, `no` | `yes` | Play the sound of the other computer on your computer. VNC servers other than SolidVNC have no sound |
| `video` | `yes`, `no` | `yes` | Receive moving pictures as H.264 [video](windows.md#video) |
| `chat` | `yes`, `no` | `yes` | Permit messages to and from the person at a SolidVNC server |
| `files` | `yes`, `no` | `yes` | Send files to a SolidVNC server, and receive files that you accept |
| `printing` | `yes`, `no` | `yes` | Let a SolidVNC server [print](windows.md#printing) on the usual printer of your computer |
| `single-sign-on` | `yes`, `no` | `yes` | Use the [account of your computer](windows.md#sign-in) if a SolidVNC server accepts it |
| `require-256-bit` | `yes`, `no` | `no` | Refuse a server without a certificate and 256-bit encryption |
| `scaling` | `fit`, `actual`, `resize` | `fit` | Refer to the list below |
| `preview` | `yes`, `no` | `yes` | Keep a small picture of the screen of a saved computer |
| `encoding` | `auto`, `zstd`, `tight`, `zrle`, `trle`, `zlib`, `hextile`, `rre`, `raw` | `auto` | How the server sends the picture |

Only SolidVNC servers have the encoding `zstd`. With `auto`, they use it when
they can. Other servers use a different encoding.

- `fit` makes the picture as large as the window.
- `actual` shows each remote pixel as one local pixel.
- `resize` asks the server to change the size of the remote screen.

Only encrypted connections to SolidVNC servers have `chat` and `files`.

`shared` and `encoding` have no function for Windows Remote Desktop and
Citrix. `clipboard` and `resize` have no function for Citrix, and
`require-256-bit` refuses all Citrix servers.
With Windows Remote Desktop, `resize` needs Windows 8.1 or later on the
remote computer.

On the command line, write `--` before the name:

```sh
solidvnc --full-screen --scaling fit office-pc:1
```

An option on the command line has priority over a connection file. A
connection file or a saved computer has priority over the settings file.

There is one exception. A connection file cannot switch off
`require-256-bit`, because a stranger can send you such a file.

Settings that an [administrator](policy.md) locked have priority over all of these.

## Connection files

The name of a connection file ends with `.solidvnc`. The file is UTF-8 text:

```
# The computer in the office
address = office-pc:1
view-only = yes
```

- Each line has a name, the character `=`, and a value.
- A line that starts with `#` is a comment.
- The program ignores a name that it does not know.
- `name` and `group` are optional. The window title shows the name.
- A connection file never contains a password.

## Saved computers

`computers.txt` has all saved computers. Each one starts with its name
between brackets. The other lines are the same as in a connection file:

```
[Office PC]
group = Work
address = office-pc:1
view-only = yes
```

- The file contains only the options that are different from the defaults of
  the program. The settings file has no effect on a saved computer.
- Two computers cannot have the same name. Capital letters make no
  difference.
- The file never contains a password.
- If the file is damaged, the program shows the number of the incorrect line
  and does not change the file.

## The files of the program

| System | Directory |
| --- | --- |
| Windows | `%APPDATA%\SolidVNC` |
| Windows 95, if `APPDATA` is not set | `SolidVNC` in the Windows directory |
| macOS | `~/Library/Application Support/SolidVNC` |
| Linux | `$XDG_CONFIG_HOME/solidvnc`, or `~/.config/solidvnc` |
| Classic Mac OS | `SolidVNC` in the **Preferences** folder |
| DOS | `SETTINGS` in the directory of the program. Refer to [DOS](dos.md#files). |

Set the environment variable `SOLIDVNC_CONFIG_DIR` to use a different
directory.

| File | Contents |
| --- | --- |
| `settings.txt` | The default options |
| `recent.txt` | The last 10 computers |
| `gateway.txt` | The [gateway](#the-gateway) and its access key. Keep this file secret |
| `known-servers.txt` | The certificates that you accepted |
| `computers.txt` | The saved computers |
| `manager.txt` | The view that you selected in the connection manager |
| `wake-list.txt` | The network cards of the computers, to [start](windows.md#start-a-computer-that-is-off) them |
| `thumbnails` | The small pictures of the saved computers |

If you delete `known-servers.txt`, the program asks again about each server.
You can delete `thumbnails` and `wake-list.txt` at any time.

`wake-list.txt` has one line for each computer, with a comma between two
network cards:

```
office-pc::5900 = 00-1A-2B-3C-4D-5E 192.168.1.255
```

The second address is the broadcast address of the network. The program writes
the line when a SolidVNC server tells its cards, and removes it when the server
has none. A connection file, a saved computer and a link cannot have cards.

## The command-line viewer

`solidvnc-cli` connects, does the steps that you give, and stops. This
example types a command and writes the screen to a file:

```sh
solidvnc-cli --type ls --key enter --wait 500 --screenshot screen.png office-pc:1
```

The user name comes from the environment variable `VNC_USERNAME`, and the
password from `VNC_PASSWORD`. If a variable is missing, the program asks for
its value. `--help` shows all steps.

To start a computer that is off, use `--wake`. The program then tries to
connect for up to two minutes. `--timeout` starts when the computer answers.
`solidvnc` and `solidvnc-manager` also have this option.

To connect with a code, use the gateway of the settings, or give a different
one with `--gateway ADDRESS`. The environment variable `SOLIDVNC_GATEWAY_KEY`
has priority over the access key of the settings. The key of the settings goes
only to the gateway of the settings.

If a SolidVNC server accepts an account service, the program asks you if you
want to use it. Then it shows the address of a web page. Open the address on
the same computer. The program also shows the questions of the server.
