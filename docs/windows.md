# Use the windows

There are two programs with windows. Both use the same list of saved
computers, thus a change in one program is also in the other.

| Program | Use it to |
| --- | --- |
| `solidvnc-manager`, the connection manager | See, find and change your saved computers |
| `solidvnc`, the quick launcher | Type a name and connect |

## Connection manager

![The connection manager with a picture of each computer](images/manager.png)

The groups are at the left side. The pictures show how each screen was at
the end of its last connection.

- To connect, double-click a computer, or select it and push Enter.
- To add a computer, push **New**.
- To change or delete a computer, use the right mouse button.
- To see the addresses in a table, select **View**, then **Details**.

Each connection opens in its own window. You can close the connection
manager, and the connections continue.

### Find a computer

![A search for the word home](images/manager-search.png)

Type a part of the name, the address or the group in the box at the top.
Then push Enter to connect to the first computer. To connect to a computer
that is not in the list, type its full address.

| Key | Function |
| --- | --- |
| Ctrl+F | Go to the search box |
| Escape | Delete the search text |
| Ctrl+N | Add a computer |
| F2 | Change the selected computer |
| Delete | Delete the selected computer |

### The settings of one computer

![The settings of one computer](images/computer.png)

Each computer has its own options on the pages **Display** and
**Connection**. They have priority over the default options.

The pictures can show private data. To keep no picture of a computer, clear
**Keep a small picture of the screen** on the page **Connection**.

## Start window

![The start window](images/launcher.png)

1. Type the name or the address of the computer. The
   [settings page](files.md#the-computer) shows the possible forms.
2. Push **Connect**.

You can also type the name of a saved computer. To add the computer to your
list, push **Save**.

To connect to one of the last five computers, select its link under
**Recent**. The list in the **Computer** field has the last 10.

**Open a file** gets the computer and its options from a
[connection file](files.md#connection-files), or plays a
[recording](#recordings). The two icons at the top open
the options and the version information.

## Options

![The options window](images/options.png)

The options are the defaults for each new connection.
[Settings and files](files.md#options) tells what each option does. To delete
the list of the last computers, open the **Connection** page.

If a setting is gray, an [administrator](policy.md) locked it.

## Connect with a code

A SolidVNC server behind a router can have a code. You need no address of that
computer, and it is not necessary to change a router. But you need a gateway.
Your company or a person whom you trust operates it.

![The page for the gateway in the options](images/gateway.png)

1. Ask the person at the other computer for the code, for example
   `123-456-789`.
2. Type the code in the field **Computer**, and push **Connect**.
3. The first time, type the address and the access key of your gateway. The
   program keeps them on the page **Gateway** of the options.
4. The first time, compare the catchphrase of the gateway with the person who
   operates it.
5. Compare the catchphrase of the other computer with the person there.

A code with 9 digits is good for one connection. A code with 16 letters and
digits does not change, thus you can save the computer.

A code does not replace the password. The other computer asks for the usual
sign-in.

## New or changed computer

![The question about a new computer](images/new-server.png)

The program shows this window when you connect to a computer with a
certificate for the first time. It shows a warning when the certificate is
not the same as before.

1. If you can, call the person at the other computer.
2. Compare the catchphrase.
3. If it is the same, push **Continue**. If it is not the same, push
   **Cancel**.

The program does not ask again until the certificate changes.

## Start a computer that is off

![The question after a computer did not answer](images/wake.png)

A SolidVNC server tells the client how to start its computer. The client can
do this after one usual connection. If the computer does not answer later, the
program asks if you want to start it. Then it tries to connect until the
computer answers, for up to two minutes. To stop, close the window.

In the connection manager, you can also use the right mouse button and select
**Start and connect**. The entry is gray if the program does not know how to
start the computer.

- Wake-on-LAN must be on in the other computer. Refer to
  [Start a sleeping computer](https://github.com/SolidVNC/server/blob/main/docs/waking.md)
  of the server.
- The two computers must be in one network, or the network must send the
  packets to the other computer. Most routers do not do this.
- You cannot start a computer that you connect to with a code.

## Sign in

Most servers ask for a user name and a password, or only for a password. A
SolidVNC server can also have these methods:

- **The account of your computer.** If you signed in to your computer with an
  account of a Windows domain or of Kerberos, there is no question. If the
  server refuses the account, the program asks for a different method. To use
  no such account, clear **Sign in with the account of this computer** in the
  options.
- **An account service**, for example that of your company. Push **Sign in
  with**, and complete the sign-in in your web browser. Then go back to
  SolidVNC. This needs Windows 7 or later, macOS or Linux, because the
  services do not accept the encryption of older versions of Windows.

![The sign-in window with an account service](images/sign-in.png)

The server can ask more questions, for example for a code from your telephone.
The text in this window comes from the server. Do not type the password of a
different service there.

![A question of the server](images/questions.png)

## Chat

![The chat window](images/chat.png)

You can write to the person at the other computer. That computer must have a
SolidVNC server that permits it, and the connection must be encrypted.

1. Push **F8** and select **Chat**.
2. Type your message, and push the **Return** key.

The window opens without your action when a message comes. Your keys continue
to go to the remote screen until you select the chat window. You can also
chat in the view-only mode. The messages go away when the connection ends.

To refuse the chat, clear **Chat with the person at a SolidVNC server** in
the options.

## Files

![The files window](images/files.png)

You can send files and folders, and receive them. The other computer must
have a SolidVNC server that permits it, and the connection must be encrypted.

To send files, drop them on the remote screen. As an alternative:

1. Push **F8** and select **Files**.
2. Select **Send files** or **Send a folder**.

The files window opens without your action when the other computer offers a
file. Your keys continue to go to the remote screen. Select a file and then
**Accept** or **Refuse**. **Accept all** also accepts all later files of this
connection.

| System | Directory for the received files |
| --- | --- |
| Windows Vista and later, macOS | **Downloads** |
| Windows 95 to XP | **My Documents** |
| Linux | The download directory of the desktop, usually `Downloads` |
| Classic Mac OS | **SolidVNC Downloads**, on the desktop |
| DOS | `DOWNLOAD`, in the directory of the program |

A received file never replaces a file that you have. It gets a number in its
name if that is necessary.

If a transfer stops before its end, send the same file again. It continues
from the last position. The program asks you before it closes a connection
with active transfers.

To refuse all files, clear **Send and receive files with a SolidVNC server**
in the options.

## Video

When a part of the remote screen plays a video, a SolidVNC server can send it
as H.264. The video then needs much less data. When it stops, you see the exact
picture again.

The program uses the H.264 functions of your system:

| System | Video |
| --- | --- |
| Windows 7 and later, macOS 11 and later | Yes |
| Linux | With GStreamer and one of its H.264 decoders. On Debian and Ubuntu, install the package `gstreamer1.0-plugins-bad`. |
| All others | No. The video comes as usual pictures. |

To permit no H.264, clear **Receive moving pictures as H.264 video** in the
options.

## Printing

A SolidVNC server can print on your usual printer, if its user permits it.
Print the document in a program on the remote computer, and the paper comes out
of the printer at your computer.

- The server uses the usual printer that your computer has at the start of the
  connection. To use a different one, change it in the settings of your system
  and connect again.
- On Linux and macOS, the program prints with CUPS, which most systems have.
- If the printer does not accept a document, a message tells the cause.
- The [files window](#files) also shows the print jobs.
- If you close the window while a job goes to the printer, the program prints
  the full job before it stops.

To permit no printing, clear **Print the documents of a SolidVNC server here**
in the options. DOS and the classic Mac OS have no printing.

## Recordings

You can save a session in a file, and play it later. A recording has the
picture, the sound and the chat. It can show private data, for example
passwords that appear on the remote screen. Keep the file safe.

To record:

1. Push **F8** and select **Record the session**.
2. Select the name of the file.
3. To stop, push **F8** and select **End the recording**.

A red notice stays at the top of the window while you record. The same notice
tells you if the other computer records the session.

- A SolidVNC server can refuse a recording. If it permits the recording, it
  tells the persons at the other computer.
- Other servers cannot tell them. Thus the program asks if you told them, and
  records only after your answer **Yes**.

To play a recording, double-click the file. As an alternative, select the file
with **Open a file** in the quick launcher.

![A recording in the viewer window](images/player.png)

| Control or key | Function |
| --- | --- |
| **Pause** or the space key | Make or end a pause |
| Slider | Go to a different time |
| Left or right arrow key | Go 10 seconds back or forward |
| List at the right | Change the speed. Sound plays only at the usual speed, `1 x`. |

## Windows Remote Desktop

To connect to a Windows computer with its own remote desktop function (RDP),
type `rdp://` before the address, for example `rdp://office-pc`. Use the
user name and the password of your account on that computer. For an account
in a domain, type `DOMAIN\user`. On Windows and Linux, the program then uses
Kerberos if the domain has it.

If an administrator has a group of servers with one address, the program
connects to the server that the group selects.

On the Windows computer, **Remote Desktop** must be on. The Home editions of
Windows do not have this function.

All systems can do this, also DOS and Windows 95.

The remote screen gets the size that is the best for your screen when you
connect. Printers, disks and gateways are not available.
Old computers use fewer colors, because this is faster.

Your computer plays the sound of the Windows computer. To keep the sound on
the Windows computer, clear **Play the sound of a Windows Remote Desktop
server** in the options. On Linux, the program plays sound with ALSA, which
PipeWire and PulseAudio also supply.

## Citrix

To connect to a Citrix server, type `ica://` before the address, for example
`ica://office-pc`. All systems can do this, also DOS and Windows 95.

| Server | Tested |
| --- | --- |
| WinFrame 1.6 | Yes |
| MetaFrame XP | Yes |
| Citrix Virtual Apps and Desktops 7 2212, on Linux | Yes |
| Other versions | No, but they can operate |

- Use the user name and the password of your account on that computer. For an
  account in a domain, type `DOMAIN\user`.
- To sign in on the remote screen, leave the user name empty. WinFrame always
  has its own sign-in window.
- **The connection has no safe encryption.** Use it only on a network that
  you trust.
- The server must accept direct connections. SolidVNC cannot use StoreFront,
  Citrix Cloud or files of the type `.ica`.
- The remote screen gets its size when you connect. WinFrame has a maximum of
  1920 x 1024. The clipboard, sound, printers and disks are not available.

## Viewer window

![The viewer window with its menu](images/viewer.png)

All keys go to the remote computer, but F8 opens the menu:

| Entry | Function |
| --- | --- |
| Full screen | Start or stop full screen |
| Fit to window | Make the picture as large as the window |
| Actual size | Show each remote pixel as one local pixel |
| Resize the remote screen | Make the remote screen as large as the window, if the server permits it |
| View only | Send no keys and no mouse data |
| Send Ctrl+Alt+Del | Send this key combination |
| Send F8 | Send the F8 key |
| Chat | Open the [chat](#chat). The entry is gray if the other computer does not permit it. |
| Files | Open the [files](#files). The entry is gray if the other computer does not permit it. |
| Record the session | Start or end a [recording](#recordings) |
| Connection information | Show the next window |
| Close connection | Stop |

## Connection information

![The connection information window](images/information.png)

This window shows the address, the size of the remote screen, the encryption
and the catchphrase. If you used a code, it also shows the path of the data:

| Path | Meaning |
| --- | --- |
| In your network | The two computers are in one network |
| Direct, through the routers | The data goes directly to the other computer |
| Through a relay server | There is no direct path. The connection can be slower. The relay server cannot read the data |
