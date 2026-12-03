![ffemu on Windows](release-ffemu-screenshot.png)

---------------------------------------------------------------------------------------------------
## FlashFloppy with a multi firmware for Apple2 and Shugart hosts

**This is not the stock FlashFloppy.** It is based on the upstream's `master` of 2026-11-26, commit `469781f` (FlashFloppy 3.44 and later upstream changes), and also contains changes from this fork, some of which are still in pull requests. Please report problems with them here, not to the upstream.

---------------------------------------------------------------------------------------------------
## What's new

New features since 3.44m1 (the previous release):

Items marked with `@` are already in the upstream (official) FlashFloppy, and will eventually be available in an official release after 3.44.

- @ **Windows ffemu package:** a complete package that needs no Cygwin, MSYS2 or Git Bash.

- **Apple2 support:**
  - Improve phase indication: a spinner on OLED and 7-segment LED displays, a hexadecimal digit on LCD and OSD, and a hexadecimal digit on OLED in the minimal UI.
  - Show the real track number instead of the half-track number.
  - Add `interface = auto` (the new default) and `interface = apple2` (which disables auto-detection).
  - @ Extend the separate `apple2` firmware with `.nib`, `.nic`, `.dsk`, `.do` and `.po` images, and hide images whose sizes are incompatible with an Apple2 disk.

- **Display improvements:**
  - **Note:** The new recommended display options are now the defaults, but almost all original behavior remains available through settings.
  - Show the Write mark (`W`) when the host writes to a floppy rather than when Gotek writes to the USB drive.
  - To fit debug/logfile builds for MCU 415/105 into their small flash memory, omit extra fonts, scrolling and non-ASCII encodings from those builds (`minimal_ui`).
  - Improve fonts: extend 6x13 to 6x16 for better accented letters, add 7x8 (Apple2/Agat) and 8x8 (bold OSD), and store the fonts as `.png` images.
  - Add **Font Test** to the menu.
  - Support Western/Central/Eastern European (except for MCU 415/105 which has not enough flash) and Cyrillic filenames on OLED and LCD (CP437, CP850, CP852, CP866 and MIK).
  - Large fonts: use double-height menu rows where they fit, and add large 2x2 rendering for error messages (`display-error-wide`) and any display row marked with `w` in `display-order`.
  - Show the slot count after `/` instead of the maximum zero-based slot index (`show-slot-count`).
  - Show folders prefixed with `/` instead of in brackets (`show-dir-slash`).
  - Introduce smooth scrolling of file and folder names (`display-scroll-by-pixel`).
  - Make the track indicator more compact, like `0T00` (`show-tracks-short`).
  - Improve display-row customization: add `selector-display-order` for the image-selection screen; allow mnemonic row letters instead of numbers in the `*display-order` settings; and add row types combining the file/folder name with the track indicator (`C` and `Z`).
  - @ Show three-digit tracks properly.
  - @ Show the meanings of display and firmware-update error codes.
  - @ Improve firmware-version display on 7-segment displays.

---------------------------------------------------------------------------------------------------
## Installing

Connect the pins marked by the same labels on the diagrams below with Dupont wires or jumpers. The connections are valid for all of the Apple2, TR-DOS, BK, and IBM PC modes. For other platforms, jumpers may need to be set differently, and this may be incompatible with the Apple2 jumpering.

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

Controller side, view to the pins at the Controller:
```
-----------------------------------------
|PH0 PH1 PH2 PH3 WRQ  .  DE  RD  WR  WRP|
|GND GND GND GND  .  +5   .   .   .   . |
--------^----------___--------------^----
```

Gotek side, view to the pins at Gotek:
```
-----------------       ---------------------------------------------------------------------
| .   .   .  +5 |       | .  PH0  .   .   .  DE   .  PH1 PH2 PH3 WR  WRQ  .  WRP RD   .   . |
=======---=======       | .   .   .  GND GND GND GND  .   .   .   .   .   .   .   .   .   . |
                        --------^------------------------___----------------------------^----
```

### Cable for Agat

A simple cable for one drive can be made from a 12 to 34 wire ribbon cable with SNP34-30V (male) on the controller side (it can be soldered to, or non-loose Dupont wires can be put on its tail pins), and IDC-34 on the Gotek side.

Alternative - if you have an original Agat FDD cable, you can match it with an FDC-30 (ribbon cable connector for PCB soldering) by pushing FDC's tail pins into the female connector on the cable, and crimping both sides of the ribbon cable. The edge pairs of FDC's tail pins can be soldered short to prevent misalignment when mating.

Controller side, view to the tail pins of the connector on the cable:
```
 _-------------------------------------_
|GND  .   .  PH0 PH1 PH2 PH3 +5   .   . |
| .   .   .   .   .   .   .   .   .   . |
|RD  WPR  .  WRQ  .   .   .  DE  WR  GND|
-----------------------------------------
```

Gotek side, view to the pins at Gotek:
```
-----------------       ---------------------------------------------------------------------
| .   .   .  +5 |       | .  PH0  .   .   .  DE   .  PH1 PH2 PH3 WR  WRQ  .  WRP RD   .   . |
=======---=======       | .   .   .  GND GND  .   .   .   .   .   .   .   .   .   .   .   . |
                        --------^------------------------___----------------------------^----
```

For connecting multiple drives, see the details in the specialized adapter board project `agat-disk-hub`: https://github.com/mike-shevchenko/agat-disk-hub

### Install the firmware

**The multi firmware:** `alt/multi/flashfloppy-multi-3.44m2.upd` from the zip, as any FlashFloppy update ([Firmware Update](https://github.com/keirf/flashfloppy/wiki/Firmware-Update)): put the only `.upd` file on the USB drive and hold both buttons or press and hold the encoder at power-on. This will install the firmware.

After updating the firmware, perform **Factory Reset** to enjoy the new capabilities of host auto-detection and UI improvements. Note that most features of the old behavior are still available via the settings in `FF.CFG`, just the new defaults define new improved behavior.

---------------------------------------------------------------------------------------------------
## ffemu

- **Linux** (x86-64, Ubuntu 22.04+): `ffemu-multi-3.44m2-linux-x86_64.tar.gz` (recommended; other flavors available: `ffemu-shugart-3.44m2-linux-x86_64.tar.gz`, `ffemu-apple2-3.44m2-linux-x86_64.tar.gz`).

- **Windows** (no additional software required): unpack `ffemu-win-3.44m2.zip` and double-click `ffemu-multi.cmd` (recommended), or drop a folder with floppy images or a USB-drive image onto it. The package also includes `ffemu-shugart.cmd` and `ffemu-apple2.cmd`, and bundles the mintty terminal and MSYS2 runtime.

Usage on Linux, or for an executable run directly from the Windows package:

    ffemu-multi [ <directory> | <usb-drive-image> | /dev/sd<usb-drive-dev>1 ]

**Without an argument, the physical USB drive** attached is taken. `ffemu-shugart` runs the main (Shugart/PC) firmware, `ffemu-apple2` the separate Apple2 one, and `ffemu-multi` the multi one. See [ffemu/README.md](https://github.com/mike-shevchenko/flashfloppy/blob/v3.44m2/ffemu/README.md) for the details.

---------------------------------------------------------------------------------------------------
## Most important firmware changes since v3.44m1 (`cbc2ee9`)

- display: Clear write mark when host stops writing
- display: Fix: keep Apple2 write mark lit while WRQ is asserted
- charset: Limit small-MCU decoding to Cyrillic
- charset: Support CP437, CP850, CP852 and CP866 filenames on OLED and LCD
- display: Make recommended display settings the default
- display: Make both menu rows double height where they fit
- display: Refine 6x16 font glyphs
- Store fonts as .png instead of .bdf, change 8x13 to 8x16
- display: Add Font Test to main menu, showing every glyph
- display: Right-align mode marks and MCU RAM on banner
- display: Add show-slot-count setting
- display: Show errors in dedicated layout honoring introduced display-error-wide setting
- display: Add show-dir-slash, showing folders as /NAME rather than [NAME]
- display: Add display-scroll-by-pixel setting, scrolling texts on OLED smoothly
- display: Scroll folder name when it does not fit
- display: Add selector-display-order setting for independent selector layout
- display: Add `w` to display-order - double height and double width
- display: Add display-order rows C and Z combining name or directory with track
- display: Allow letters in display-order, such as `D,Nd,S`
- display: Apple2: Show phases with track: spinner on OLED, hex digit on LCD and OSD
- display: Apple2: Show real track instead of half-track
- display: Add show-tracks-short option - display like `0T00`, `T` stands for mode
- display: mimimal_ui: Suppress displaying error code meanings
- display: Introduce minimal_ui build option to save flash on MCU 105/415
- floppy: Combine Apple2 phase wiring on the fly
- floppy: Add interface=auto and forced Apple2 to multi
- floppy: Default multi firmware to IBM PC interface
- display: Show all three digits of track over 99 on 16 columns
- update: Show what update error code means beside it
- display: Show what error code means beside it
- display: Fix: send no more than 3 rows of text to FF OSD
- main: Fix: when session starts ejected, `fres` variable is read before set
- floppy: Decode rotary encoder at button timer's priority only
- display: Don't race a button press in led_7seg_update_track()
- display: Fix stray button-press mark beside error of first mount
- floppy: Set Direct Access cylinder and its TRK0 with IRQs disabled
- autoselect: Stop going in and out of folder that holds nothing to mount
- image: Fix inability to mount v9t9 image (TI-99/4A)
- display: Fix: add `volatile` for variables used in interrupts
- shugart, hfe: Refuse HFE whose header names Apple II GCR
- apple2, hfe: Refuse HFE whose header names non-GCR encoding
- apple2: Hide Apple2 images of sizes no Apple2 disk has
- display: Return 7-segment display to normal however run_floppy() ends
- cortex: Add a cpu_relax() to the delay_ticks() busy-wait loop.
- intrinsics: Make SVC and special register writes compiler barriers
- display: Improve printing of FF version number on 7-seg displays
- display: Fill blank FF OSD row with spaces, not garbage
- gotek/floppy: Fix branch opcode generation for negative offsets
- floppy: Take Apple2 host at boot by STEP low too, as on half track
- display: Mark phase spinner by control code, not by bit 7
- display: Show stepper phases in apple2 build too
- display: Mark Apple2 writes by phase digit's top segment, not by point
- image: Serve Apple2 formats from upstream's apple2.c, in apple2 target too
