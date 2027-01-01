# SolidVNC on the classic Mac OS

One program is for all Macs from System 7 to Mac OS 9. It has the same windows
as the other systems.

<p align="center"><img src="images/classic-mac-manager.png" alt="The connection manager on the classic Mac OS" width="640"></p>

## What you must have

| | 68k processor | PowerPC processor |
| --- | --- | --- |
| Processor | 68020 or later. A 68040 is better. | All |
| System | System 7.5 to Mac OS 8.1 | System 7.5 to Mac OS 9.2 |
| Free memory | 10 MB. 20 MB is better. | 10 MB. 20 MB is better. |

Each Mac also needs a network connection with MacTCP or Open Transport. The
program is good for System 7.1 too, if you install the Thread Manager.

## Install

1. Get `SolidVNC-Classic-Mac.bin`. It is a MacBinary file.
2. Copy it to the Mac. Many programs of the time decode it during the copy,
   for example Fetch.
3. If the file on the Mac still ends with `.bin`, drop it on StuffIt
   Expander.
4. Move **SolidVNC** to your **Applications** folder, and open it.

At the first connection, move the mouse or push keys until the bar is full.
The program uses this for the encryption.

## Files

| Folder | Contents |
| --- | --- |
| **SolidVNC**, in the **Preferences** folder of the **System Folder** | The settings and the saved computers |
| **SolidVNC Downloads**, on the desktop | The files that you receive |

The folder of the settings has a secret value for the encryption in the file
`random.dat`. Do not copy this file to a second computer.

The program contains the license texts as resources of the type `TEXT`. Open
them with ResEdit.

## Memory

If the program tells that there is not sufficient memory:

1. Close SolidVNC, and select its icon in the Finder.
2. Select **Get Info** in the **File** menu.
3. Write a larger number in **Preferred size**.

The program also uses the free memory of the computer when its own memory is
full.

## Limits

- We tested the program with the real system in emulators: Mac OS 7.6.1 on a
  68040, and Mac OS 9.2.1 on a PowerPC. We did not test it on a real Mac. Tell us
  what you find.
- There is no sound and no printing.
- RDP computers use the RDP client of SolidVNC. It has fewer functions than
  the one on new computers.
- There is no command-line program.
- A 68k Mac is slow. Select a smaller remote screen, or the scaling `actual`.
