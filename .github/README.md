![ffemu on Ubuntu](https://github.com/mike-shevchenko/flashfloppy/releases/download/v3.44m2/ffemu-windows-screenshot.png?v=1)

Прошивка для эмуляторов дисковода Gotek - **мульти-режим** для компьютеров Apple2 / TR-DOS / IBM PC. Включает **ffemu** - приложение для ПK, эмулирующее Готек: можно изучать настройки Gotek, и видеть, как ваша USB-флешка будет работать в реальном Готеке.

Автор прошивки - Михаил Шевченко, [Кибер-музей, Муром](https://museum.computer)

Firmware for Gotek floppy emulators - **multi-mode for Apple2 / TR-DOS / IBM PC** hosts. Includes **ffemu** - a PC app emulating a Gotek: explore firmware settings, and see how your USB drive will work on a real Gotek.

Firmware author - Mike Shevchenko, [Cyber-museum, Murom](https://museum.computer)

---------------------------------------------------------------------------------------------------
## Origin

This is a fork of the original [FlashFloppy repo on GitHub](https://github.com/keirf/flashfloppy)

The features of this fork are often accepted into the FlashFloppy upstream, but can appear in stable releases with a delay, so enjoy the [releases of this fork](https://github.com/mike-shevchenko/flashfloppy/releases)

These releases can be easily identified by the letter `m` after the firmware version, both in the file names and on the Gotek display.

Here is [the original FlashFloppy readme on GitHub](https://github.com/keirf/flashfloppy/blob/master/README)

---------------------------------------------------------------------------------------------------
## Features of this fork

Here are the most noticeable features of this fork, which are not yet part of the official stable FlashFloppy release `3.44`.

See the **detailed feature list** in the readme of the latest [Release](https://github.com/mike-shevchenko/flashfloppy/releases)

- **The "multi" firmware**, in `alt/multi/`:
  - **Auto-detects** between the Apple2 and Shugart/PC modes on power-on, if the settings specify `interface = auto` (the new default). So, one firmware serves a Shugart host, such as a ZX Spectrum with a Beta Disk interface (TR-DOS), an IBM PC, and an Apple2 host, such as an Agat or a Pravetz with a Disk II controller, with zero configuration either in the settings or with jumpers.
  - The Shugart/PC firmware and the separate Apple2 firmware in `alt/apple2/` are still there, with all new features.

- Apple2:
  - **Images:** HFE as before, and now also `.nib`, `.nic`, `.dsk`, `.do` and `.po`, all for read and **write.** A `.dsk` is taken in ProDOS order when a ProDOS volume directory starts in its block 2, in DOS 3.3 order otherwise; renaming it to `.do` or `.po` overrides the guess.
  - Images that look **non-suitable** for the current Apple2 or Shugart/PC mode are **filtered out** in the selector.
  - **Both wirings** of the phases are accepted: the standard FlashFloppy/HxC one, and that of Oleg Odintsov's Gotek **firmware 307** for Agat, with phase 1 on pin 32 of the floppy connector (the `gotek-sa390` project of https://svn.code.sf.net/p/agat-hardware/code).
  - **The display shows the stepper phases** beside the track.
  - **Shows the correct track number**, not a half-track as before.
  - **The Apple2 bootloader for MCU 415/105 as an update file** - for Gotek models like SFRKC30.AT2.

- Gotek user interface:
  - **Note:** The new recommended display options are now the defaults, but almost all original behavior remains available through settings. So, `Factory Reset` is recommended when installing this firmware after an official one.
  - Proper **firmware version on a 7-segment display**, shown on the right button press with no USB drive.
  - Show the **Write mark (`W`)** when the **host writes** to a floppy rather than when Gotek writes to the USB drive.
  - Supports Western/Central/Eastern **European and Cyrillics,** new fonts **6x16** (instead of 6x13), **7x8** (Apple2/Agat), and **8x8** (bold OSD); new **Font Test** to the menu.
  - **Large fonts:** double-height menu rows, double-height-double-width error messages and display rows.
  - Customizable **display rows** for the image selector, new display row types **combining** the file/folder name with the **track indicator.**
  - **Folders with `/`** prefix instead of in brackets.
  - **Smooth scrolling** of file and folder names.
  - **Compact track indicator** like `0T00`/`1W00`.
  - Show **three-digit track** numbers.
  - Show the **error code meanings.**

- **ffemu**, the emulator of the Gotek user interface for a PC, for both Windows and Linux.

- **Unit tests** covering most of the UI, floppy image handlers and the floppy code, built and run on a PC by the plain `make`, in `tests/`, running on both Windows and Linux.

---------------------------------------------------------------------------------------------------
## Installing

Connect the pins marked by the same labels on the diagrams below with Dupont wires or jumpers. The connections are valid for all of the Apple2, TR-DOS, BK, and IBM PC hosts. For other platforms, jumpers may need to be set differently, and this may be incompatible with the Apple2 jumpering.

NOTE: The difference from the original FlashFloppy Apple2 wiring is that we recommend connecting DE to IDC-34.12 (routed to the MCU via the S1 jumper) instead of IDC-34.10 (S0) - this allows to fit S1 instead of S0, which is more useful when connecting Gotek to IBM PC or Beta Disk (TR-DOS).

### Prepare Gotek model SFRKC30.AT2 (MCU 415)

Move the encoder button from the KC30 header to jumper JA (which is Select too).

```
             J4          J5  JA  JC      S0  S1         Encoder (view to the terminals):
---------------------   -----------------------------     . . .
| .   .   C   D   . |   | .  E1   .   .   .   S   . |    |^-^-^|
-----               |   |                           |   [|     |]
    | .   .   .   . |   | D  E2   .   .   .   S   C |    |v-v-v|
    -----------------   -----------------------------    E1 . E2
```

**An AT32F415 in QFN32, such as the SFRKC30.AT2, with an Apple2 host** needs the Apple2 bootloader, with the multi firmware as with the Apple2 one. Pin PA10, the KC30 header's Select pin, carries stepper phase 0 there, and the standard bootloader takes it for a held Select button, so at every power-on it stops in its update mode, showing "UPD" or "FF Update Flash".

To install the bootloader, unplug the host, put `alt/apple2/at2-bootloader/FF_Gotek-apple2-at2-bootloader-3.44m2.upd` on the USB drive as its only `.upd` file and hold both buttons at power-on. This is needed only once.

NOTE: A power cut while the bootloader is being replaced leaves the board to be programmed over USB or a serial cable ([Firmware Programming](https://github.com/keirf/flashfloppy/wiki/Firmware-Programming)), from the `.dfu` or `.hex` in the same folder. The Apple2 bootloader serves a Shugart host as well; it only stops reading the KC30 header's Select pin.

### Prepare Gotek model SFRKC30.AT4.35 (MCU 435)

No special bootloader is needed. No encoder moving is needed. The JC jumper can be installed for all the mentioned modes.

```
             J4          J5  JA  JC      S0  S1
---------------------   -----------------------------
| .   .   C   D   . |   | .   .   J   .   .   S   C |  Note the differences from 415:
-----               |   |                           |  - different position of C
    | .   .   .   . |   | D   .   J   .   .   S   . |  - added JC (J-J)
    -----------------   -----------------------------  - no encoder reconnection
```

### Cable for Apple2

A simple cable for one drive can be made from a 20- or 34-wire ribbon cable (only 14 wires used) with IDC-20 connector on the controller's side, and IDC-34 on the Gotek side.

For connecting multiple drives, see the details on the upstream wiki page [Apple II](https://github.com/keirf/flashfloppy/wiki/Apple-II).

```
Socket in the Apple2 computer:
-------------------------------------------
\ WRP  .   .   .  +5   .   .  GND GND GND /
 \  WR  RD  DE   .  WRQ PH3 PH2 PH1 PH0  /
  ---------------------------------------

Pins on the controller:
-----------------------------------------
|PH0 PH1 PH2 PH3 WRQ  .  DE  RD  WR  WRP|
|GND GND GND GND  .  +5   .   .   .   . |
--------^----------___--------------^----

Pins on Gotek:
-----------------       ---------------------------------------------------------------------
| .   .   .  +5 |       | .  PH0  .   .   .  DE   .  PH1 PH2 PH3 WR  WRQ  .  WRP RD   .   . |
=======---=======       | .   .   .  GND GND GND GND  .   .   .   .   .   .   .   .   .   . |
                        --------^------------------------___----------------------------^----
```

### Cable for Agat

A simple cable for one drive can be made from a 12 to 34 wire ribbon cable with SNP34-30V (male) on the controller side (it can be soldered to, or non-loose Dupont wires can be put on its tail pins), and IDC-34 on the Gotek side.

Alternative - if you have an original Agat FDD cable, you can match it with an FDC-30 (ribbon cable connector for PCB soldering) by pushing FDC's tail pins into the female connector on the cable, and crimping both sides of the ribbon cable. The edge pairs of FDC's tail pins can be soldered short to prevent misalignment when mating.

```
Controller side, view to the controller socket, the same as to the tail pins of the cable connector:
 _-------------------------------------_
|GND  .   .  PH0 PH1 PH2 PH3 +5   .   . |
| .   .   .   .   .   .   .   .   .   . |
|RD  WPR  .  WRQ  .   .   .  DE  WR  GND|
-----------------------------------------

Gotek side, view to the pins at Gotek:
-----------------       ---------------------------------------------------------------------
| .   .   .  +5 |       | .  PH0  .   .   .  DE   .  PH1 PH2 PH3 WR  WRQ  .  WRP RD   .   . |
=======---=======       | .   .   .  GND GND  .   .   .   .   .   .   .   .   .   .   .   . |
                        --------^------------------------___----------------------------^----
```

For connecting multiple drives, see the specialized adapter board [agat-disk-hub](https://github.com/mike-shevchenko/agat-disk-hub)

### Install the firmware

**The multi firmware:** `alt/multi/flashfloppy-multi-3.44m2.upd` from the zip, as any FlashFloppy update ([Firmware Update](https://github.com/keirf/flashfloppy/wiki/Firmware-Update)): put the only `.upd` file on the USB drive and hold both buttons or press and hold the encoder at power-on. This will install the firmware.

If the currently installed firmware supports one-shot update requests, an empty `FF_UPD.FLG` beside the `.upd` starts the update after a power cycle instead. The firmware deletes the flag before entering the bootloader, so the request happens only once.

For a machine-readable result, also place a preallocated `FF_UPD.TXT` of at least 512 bytes beside the update. Its first sector reports `PENDING`, then `OK` or the error code and explanation, without changing the file allocation or the FAT.

After updating the firmware, perform Factory Reset to enjoy the new capabilities of host auto-detection and UI improvements. Note that most features of the old behavior are still available via the settings in `FF.CFG`, just the new defaults define new improved behavior.

---------------------------------------------------------------------------------------------------
## Details on Apple2 support

When `interface = auto`, the FDD type is detected at boot: Apple II 140K (Apple, Agat, Pravetz) when at least three of the four phase inputs are low for at least 50 ms of the first 200 ms, Shugart-like (TR-DOS, IBM PC) otherwise.

The alternative wiring of Oleg Odintsov's old Gotek firmware for Agat (firmware 307)  with phase 1 on pin 32 of the floppy connector is supported directly during the run.

The sector order of a .dsk: ProDOS order if a ProDOS volume directory starts in block 2 where ProDOS order puts it, DOS 3.3 order otherwise. A .do is always in DOS 3.3 order and a .po in ProDOS order, so renaming the file overrides a wrong guess.

Images that cannot be Apple2 disks, by their size alone: an HFE over 1.25 MB and a sector image of other than 35 to 40 tracks are left out of the list, so 840K Agat disks do not show in Apple II mode. An HFE whose header names an encoding that does not suit the mode, GCR in Shugart mode or any other in Apple II mode, is refused.

An HFE whose header leaves the encoding unknown, as Greaseweazle writes Apple II images, is not filtered out in any mode; the "logfile" and "debug" builds note when its first track looks like the other encoding. Telling the encoding from the data would misjudge damaged disks.

A 160K PC image named .dsk is listed in Apple2 mode and served as noise.

A sector image keeps no volume number: its sectors carry 254, the one set by DOS 3.3 formatting, and software that wants another one will fail.

A sector image holds standard 16-sector tracks only. Half tracks, nonstandard sectors and other copy protection need .nib, .nic or HFE; a write to a sector image that is not a standard data field is dropped, with a "Bad CRC" line in the log.

DOS 3.2's 13-sector disks are not supported.

The .woz format is not supported yet.

---------------------------------------------------------------------------------------------------
## ffemu

Runs the FlashFloppy user interface in a terminal, with no Gotek hardware. Can be useful to explore FlashFloppy features, to prepare Gotek settings, to populate a USB drive for Gotek.

- **Linux** (x86-64, Ubuntu 22.04+): unpack `ffemu-linux-3.44m2.tar.gz` and run `ffemu-multi` (recommended; other flavors available: `ffemu-shugart`, `ffemu-apple2`).

- **Windows**: unpack `ffemu-win-3.44m2.zip` and double-click `ffemu-multi.cmd` (recommended; other flavors available: `ffemu-shugart.cmd` and `ffemu-apple2.cmd` ), or drop a folder with floppy images or a USB-drive image onto it. The package bundles the mintty terminal and MSYS2 runtime.

Usage:

    ffemu-multi [ <directory> | <usb-drive-image> | /dev/sd<usb-drive-dev>1 ]

**Without an argument, the physical USB drive** attached is taken. `ffemu-shugart` runs the main (Shugart/PC) firmware, `ffemu-apple2` the separate Apple2 one, and `ffemu-multi` the multi one.

See [ffemu/README.md](https://github.com/mike-shevchenko/flashfloppy/blob/v3.44m2/ffemu/README.md) for the details.
