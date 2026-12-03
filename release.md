![ffemu on Windows](release-ffemu-screenshot.png)

---------------------------------------------------------------------------------------------------
## FlashFloppy with a multi firmware for Apple2 and Shugart hosts

**This is not the stock FlashFloppy.** It is based on the upstream's `master`, and contains new features, some of which are accepted to the upstream master but not released yet in a stable FlashFloppy release, and some are still in pull requests. Please report problems with them here, not to the upstream.

For the general description of the features of this fork, and recommended connection of Gotek to Apple2, see the main [project page](https://github.com/mike-shevchenko/flashfloppy)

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
## Most noticeable firmware changes since v3.44m1 (`cbc2ee9`)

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
