# SolidVNC client

The SolidVNC client lets you see and control a different computer from your
own computer. For a telephone or a tablet, use the
[SolidVNC app](https://github.com/SolidVNC/app).

**It keeps your computers together.** The connection manager shows a picture
of each saved computer. Put the computers in groups, find one quickly, and
give each one its own settings.

<p align="center"><img src="docs/images/manager.png" alt="The connection manager, with groups at the left and pictures of six computers" width="585"></p>

**It starts quickly.** Type the name of a computer and connect. The program
remembers the last computers for you.

<p align="center"><img src="docs/images/launcher.png" alt="The start window, with a field for the computer and links to the last computers" width="490"></p>

**You can connect with a code.** The person at the other computer reads a short
code to you, and you type it. Nobody has to change a router. This needs a
SolidVNC server and a gateway, for example that of your company.

**It opens links.** Select a `vnc://` link on a web page, and SolidVNC asks you
and then connects.

**It can start a computer that is off.** When a computer with a SolidVNC server
does not answer, the program offers to start it, and then connects.

**You can write to the person at the other computer.** When that computer has
a SolidVNC server, open the chat from the menu.

**You can send files and folders.** Drop them on the remote screen of a
SolidVNC server. If a transfer stops, send the file again, and it continues.
Files from the other computer come only when you accept them.

<p align="center"><img src="docs/images/files.png" alt="The files window, with the files that went to and came from the other computer" width="500"></p>

**You can print on your own printer.** Print on the remote computer, and the
paper comes out at your side. This also needs a SolidVNC server.

**Videos play smoothly.** A SolidVNC server sends moving pictures as real
video, which needs much less of your network.

**You can record a session and play it later.** The viewer shows a clear
sign while somebody records.

<p align="center"><img src="docs/images/player.png" alt="A recording in the viewer window, with the controls of the player" width="500"></p>

**It works with the VNC servers that you have.** We test each change with a
TigerVNC server.

<p align="center"><img src="docs/images/viewer.png" alt="A remote desktop in the viewer window, with the menu open" width="645"></p>

**It also connects to Windows Remote Desktop.** Type `rdp://` before the name
of a Windows computer. You need no other program on that computer.
This works on all systems, also on DOS and Windows 95.

**It connects to old and new Citrix servers.** Type `ica://` before the name
of the server. Citrix connections are not encrypted, thus use them only on a
network that you trust.

**It protects your connection.** The program encrypts the connection when the
server can do it, and warns you when it cannot. If a computer is not the one
that you connected to before, the program asks you before it continues.

<p align="center"><img src="docs/images/new-server.png" alt="The question about a new computer, with its catchphrase" width="415"></p>

**You can sign in with your company account.** When a SolidVNC server
permits it, you type no password. The server can also ask for a code from
your telephone.

**A company can lock the settings.** An administrator makes the settings for
many computers, for example to permit no files. The users see them, but cannot
change them.

**It is for old and new computers.** One program source is for DOS,
Windows 95 to Windows 11, Macs from System 7 to macOS, and Linux.

## Status

This is early work, and there is no finished release. You can try the
[latest build](https://github.com/SolidVNC/client/releases/tag/latest), which
changes after each improvement. It has files for all systems of this page.
They have no signature yet, thus Windows and macOS show a warning.

Some VNC servers have no encryption. Use them only on a network that you
trust.

## More information

- [How to install it](docs/installing.md)
- [How to use the windows](docs/windows.md)
- [How to use the settings and the connection files](docs/files.md)
- [How to lock settings on many computers](docs/policy.md)
- [How to use it on DOS](docs/dos.md)
- [How to use it on the classic Mac OS](docs/classic-mac.md)
- [How to build it](docs/building.md)
- [How to make the packages](docs/packaging.md)
- [How it works](docs/architecture.md)
- [How it protects you](docs/security.md)
- [How we test it](docs/testing.md)
- [How fast it is](docs/benchmarks.md)
- [How to contribute](CONTRIBUTING.md)

## License

The SolidVNC client is free software under the [AGPL, version 3](LICENSE). A
[commercial license](COMMERCIAL.md) is planned for companies that cannot
use the AGPL. Refer to [COPYRIGHT.md](COPYRIGHT.md).
