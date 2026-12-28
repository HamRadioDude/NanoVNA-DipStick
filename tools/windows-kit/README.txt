DipStick Lite installer for Windows (2.8" NanoVNA-H)
=====================================================

For the 2.8" NanoVNA-H only. Not for the 4" H4.

DipStick is free software with no warranty. You install it at your own risk.

1. Unzip this whole folder somewhere, for example on your Desktop.
   (Don't run it from inside the zip.)
2. Double-click install.bat and follow the screen.
   It asks which version you want, then backs up your H and installs DipStick Lite.
3. To go back to what was on your H before, double-click restore.bat.

Windows may warn that the file is from the internet. Choose "More info", then
"Run anyway". The scripts are plain text: open them in Notepad to see exactly
what they do.


If the H is not found
---------------------
Check first: the screen is dark (update mode), and the USB cable carries data
(try another cable and another USB port).

If it is still not found, Windows needs a driver for the H's update mode:
1. Put the H in update mode and plug it in.
2. Download Zadig from https://zadig.akeo.ie/ and run it.
3. Choose Options > List All Devices.
4. Pick "STM32 BOOTLOADER" from the list.
5. Make sure the box to the right of the green arrow says WinUSB.
6. Click Install Driver (or Replace Driver) and wait for it to finish.
7. Run install.bat again.


If the install stops partway
----------------------------
On some computers the H is found, but the transfer then stops partway or
runs very slowly: the window shows no change for several minutes, or says
the backup or the install did not finish. That does not harm the H.

IMPORTANT: if the window says the INSTALL did not finish, do NOT switch the
H off. It is still in update mode. On the H, holding the jog only brings
update mode up while a complete firmware is on it, so switching off now can
leave no way back in without opening the case. (If only the BACKUP did not
finish, nothing was changed and switching off is safe.)

1. Leave the H switched on. Unplug the cable, plug it in through a plain
   USB 2 hub, and run install.bat again. Direct USB-C ports (and some USB-C cables) can
   stall or crawl with the loader built into the H's processor; a plain
   USB 2 hub between the computer and the H often turns a stalled or
   hours-long install into about a minute. A USB-A port with an A-to-C
   cable is worth trying too.
2. Or install from your browser at https://nanovna-dipstick.com, made by
   RaveOfTheWaves of the DipStick team and still in beta. It backs up the
   H first, then installs the same release files. It runs in Chrome or Edge
   and needs the same driver as this kit.
   VU22DX's web installer at https://ds.vu22dx.com works too. It is not part
   of DipStick, but it installs the same release files, and it has worked
   where this kit stopped.
   Either one also works if your antivirus removed dfu-util.exe from this
   folder.
3. Or run restore.bat to go back to what the H had before. Choose your
   oldest backup (number 1): running install.bat again after an install
   stopped backs up the unfinished H, so later backups are no good.
What dfu-util said is in %TEMP%\dipstick_backup.txt and
%TEMP%\dipstick_flash.txt: paste it into your issue if you need help.


If something goes wrong
-----------------------
Update mode is built into the chip and is not erased by this, so a failed
install can normally be flashed again: put the H back in update mode and run
install.bat (or restore.bat) again. There is still no warranty.

Step-by-step guide, with pictures of what to expect:
  https://github.com/HamRadioDude/NanoVNA-DipStick/blob/main/INSTALL-Lite.md
Help: open an issue at https://github.com/HamRadioDude/NanoVNA-DipStick/issues
with your hardware version and what the window said.


What is in this folder
----------------------
install.bat, restore.bat   The installer and the way back (plain text scripts).
NanoVNA-H_DipStick-Lite-*.bin
                           DipStick Lite, standard and with Smith chart.
dfu-util.exe, libusb-1.0.dll
                           dfu-util 0.11, the program that talks to the H's
                           update mode. Not part of DipStick: see below.
dfu-util-COPYING.txt       The license dfu-util comes under.
libusb-COPYING.txt         The license libusb comes under.

dfu-util is free software under the GNU General Public License, version 2 or
later, by the dfu-util developers (https://dfu-util.sourceforge.net/).
libusb 1.0.24 is free software under the GNU Lesser General Public License,
version 2.1 or later (https://libusb.info/).
The source code of both, in the exact versions included here, is on this
project's releases page:
  https://github.com/HamRadioDude/NanoVNA-DipStick/releases/tag/third-party-sources
They are included unchanged, from the official dfu-util 0.11 Windows binaries (64-bit).
The archive they came from, dfu-util-0.11-binaries.tar.xz, has SHA-256
6450de30a7dcd8d8c1273f43f0b153f054fd24d85f7f38296b1ad8edbd2ddb25
so you can compare it with your own download from the dfu-util site.
DipStick Lite is free software under the GNU General Public License, version 3
or later. Source: https://github.com/HamRadioDude/NanoVNA-DipStick
