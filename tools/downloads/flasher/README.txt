LoRat flasher
=============
Puts the LoRat firmware on an ESP32-S3 N16R8 from a computer, over USB. The LoRat app can do the same from an Android phone.

You need:  Python 3.10 or newer (python.org), internet the first time, and a USB cable that carries data.

1. Plug the board in by its USB port, not the one marked UART or COM.
2. Windows: double-click flash.bat.   Mac or Linux: open a terminal here and type  sh flash.sh
3. Pick Update to keep the board's settings, or a fresh install to wipe it.

It checks the board is the right kind before it writes anything. If it can't connect: hold BOOT, tap RST, let go of BOOT, and try again.
On Linux you may need to be allowed to use USB serial ports:  sudo usermod -aG dialout $USER  then log out and in.

LoRat is experimental. Don't use it to control anything real. Source and licence (AGPL-3.0): https://github.com/ngentil/LoRat
The flasher downloads esptool (GPL-2.0, by Espressif) from PyPI. It isn't in this zip.
