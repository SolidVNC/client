# Settings and files

## The computer

You can write the computer in one of these forms:

| Form | Example | Connects to |
| --- | --- | --- |
| `HOST` | `office-pc` | Port 5900 |
| `HOST:DISPLAY` | `office-pc:1` | Port 5900 plus the display number |
| `HOST::PORT` | `office-pc::6000` | The port that you give |

You can also give the path of a connection file.

## Options

The command line, the connection files and the settings file use the same
names.

| Name | Values | Default | Function |
| --- | --- | --- | --- |
| `view-only` | `yes`, `no` | `no` | Show the screen, but send no keys and no mouse data |
| `shared` | `yes`, `no` | `yes` | Let other viewers stay connected |
| `full-screen` | `yes`, `no` | `no` | Start in full screen |
| `clipboard` | `yes`, `no` | `yes` | Share the clipboard text |
| `require-256-bit` | `yes`, `no` | `no` | Refuse a server without a certificate and 256-bit encryption |
| `scaling` | `fit`, `actual`, `resize` | `fit` | Refer to the list below |
| `encoding` | `auto`, `tight`, `zrle`, `trle`, `zlib`, `hextile`, `rre`, `raw` | `auto` | How the server sends the picture |

- `fit` makes the picture as large as the window.
- `actual` shows each remote pixel as one local pixel.
- `resize` asks the server to change the size of the remote screen.

On the command line, write `--` before the name:

```sh
solidvnc --full-screen --scaling fit office-pc:1
```

An option on the command line has priority over a connection file. A
connection file has priority over the settings file.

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
- A connection file never contains a password.

## The files of the program

| System | Directory |
| --- | --- |
| Windows | `%APPDATA%\SolidVNC` |
| Windows 95, if `APPDATA` is not set | `SolidVNC` in the Windows directory |
| macOS | `~/Library/Application Support/SolidVNC` |
| Linux | `$XDG_CONFIG_HOME/solidvnc`, or `~/.config/solidvnc` |

Set the environment variable `SOLIDVNC_CONFIG_DIR` to use a different
directory.

| File | Contents |
| --- | --- |
| `settings.txt` | The default options |
| `recent.txt` | The last 10 computers |
| `known-servers.txt` | The certificates that you accepted |

If you delete `known-servers.txt`, the program asks again about each server.

## The command-line viewer

`solidvnc-cli` connects, does the steps that you give, and stops. This
example types a command and writes the screen to a file:

```sh
solidvnc-cli --type ls --key enter --wait 500 --screenshot screen.png office-pc:1
```

The password comes from the environment variable `VNC_PASSWORD`. If there is
no variable, the program asks for the password. `--help` shows all steps.
