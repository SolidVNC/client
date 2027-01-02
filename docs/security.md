# Security

This page tells what the client protects, and how. To report a problem,
use **Report a vulnerability** on the
[security page](https://github.com/SolidVNC/client/security) of GitHub.

## What the client does not trust

| Source | Protection |
| --- | --- |
| The server and the network | The core examines each length and position. A screen has a maximum of 64 million pixels, and a clipboard text a maximum of 1 MB. The core has a fuzz test for this data. |
| An RDP server | The core examines its data as it does for VNC, and has a fuzz test for it. |
| A Citrix server | The core examines its data as it does for VNC, and has a fuzz test for it. |
| Text from the server | The command-line program replaces control characters, because they can operate the terminal. |
| A chat message | The window replaces control characters. It moves all lines after the first one to the right, thus a message cannot imitate a different person. The window does not take the keyboard, thus a password for the remote screen does not go into the chat. |
| A file from the server | The program saves no file before the user accepts it. The core refuses a name that leaves the download directory, and never replaces a file. A connection file cannot select the directory. |
| A print job from the server | The server can print without a question, but only while the option `printing` is on. The core refuses a job with a format for printer commands. CUPS reads PDF files with a different account than that of the user. The client examines that a PDF job is a PDF file. On Windows, it accepts only pictures of the pages. |
| A video from the server | The H.264 functions of the system read the data. The core examines the size and the length first. To stop this, set the option `video` to `no`. |
| A question during the sign-in | The window tells that the text comes from the server, and warns about passwords of other services. It replaces control characters. |
| The address of an account service | It must start with `https://`, and its name must have only usual characters. If not, the program does not offer the service. The window shows the name before the web browser opens. |
| A recording | The core examines its data as it does for a server, and has a fuzz test for it. |
| The gateway | It does not see the screen or a password, because the connection to the other computer has its own encryption. The program refuses a computer with a code if it shows no identity. Thus an incorrect gateway cannot connect you to a different computer without a question or a warning. |
| Connection files | A file can give only a computer and options. It cannot open a recording, start a program, contain a password or switch off `require-256-bit`. |
| Settings of an administrator | Only an administrator can write them. If the program cannot read or understand them, it does not start. They limit the programs of SolidVNC, and not a different program that the user installs. |
| The network cards of a server | The client uses them only to send small packets that start a computer, and only after the user asks for this. Each server has a maximum of 8 cards. A connection file, a saved computer or a link cannot give cards or start a computer. |
| Links | Any web page can have a link. The program asks the user before it connects, and the usual answer is No. It uses only the computer and the port. It refuses a link that adds arguments to the command line. |
| The directory of a connection file | On Windows XP and later, the programs do not load libraries from the current directory. |

## Identity

- On the first connection to a computer with a certificate, the user must
  accept its catchphrase.
- The client examines the identity of a gateway in the same way. The gateway
  gets no access key and no code before the user accepts it.
- The client asks each time about a computer with a one-time code, and does
  not keep its fingerprint.
- The client keeps the SHA-256 fingerprint. It warns when the certificate
  changes, and when a computer shows no certificate anymore.
- The client does not examine the certificate against a list of companies.
  VNC servers usually make their own certificates.

## Private data

- The clipboard goes to the server when the user copies text after the start
  of the connection. Text from before the connection goes only to a computer
  with an accepted certificate.
- A SolidVNC server gets the name of the usual printer while `printing` is on.
- The file of a print job is in the settings directory until the printer has it.
- The client never saves a password, a ticket or a token.
- The access key of the gateway is in the settings directory and is not
  encrypted. The client sends it only to the gateway of the settings.
- The gateway, and the person at the other computer, learn the network address
  of the user.
- The settings directory permits access only to its user on macOS and Linux.
  On Windows, the user profile has the same function. Windows 95 has no
  protection of files.
- The program records a session only after the user selects it. It tells the
  server, or asks the user if the persons at the other computer know. A notice
  shows each recording during all of its time.
- A recording is not encrypted. It contains all that was on the remote screen.
- The pictures of saved computers can show private data. Each computer has an
  option that stops them.

## Limits

- The client examines an RDP certificate in the same way as a VNC certificate.
  The first connection depends on the user.
- Many VNC servers have no encryption. The password window tells the user.
  A person on the network can then read and change all data. Set
  `require-256-bit` to refuse these servers.
- A Citrix connection has no safe encryption and shows no identity. A person
  on the network can read the password. `require-256-bit` refuses it.
- A VNC password has a maximum of 8 characters, and its method is weak. Use
  it only in an encrypted connection.
- The program deletes its copy of a password after the sign-in. The system
  can still have a different copy in its memory, for example from the
  password field.
- A person who can write the files of the user can also change the list of
  accepted certificates.
