"""The host's write signal, WGATE or the Apple2 write request: the firmware's
write mark on each kind of display while the signal is active, gone again once
it is off. ffemu's host sends no data with it, so such a write brings nothing
to the image."""

import unittest

import ffemu_run as fr

PC = {"PC.IMG": bytes(737280)}
DSK = {"TEST.DSK": bytes(35 * 4096)}


class WriteMarks(fr.Case, unittest.TestCase):

    def check(self, name, display, files, marked, unmarked):
        kind = "segments" if display.startswith("tm1651") else "display"
        # The firmware takes the signal's edge only once the image is in: the
        # drive shown first.
        r = fr.run(name, [
            "wait 10000 %s %s" % (kind, unmarked),
            "key write",
            "wait 3000 %s %s" % (kind, marked),
            "key write",
            "wait 3000 %s %s" % (kind, unmarked)],
            settings=["display = " + display],
            flash=["show-tracks-short = no",
                   "show-slot-count = no"], files=files)
        self.assertWaits(r, 3)

    def test_shugart_lcd(self):
        """W before the track."""
        self.check(
            "ffemu", "hd44780-16x2", PC, "000/000W T:", "000/000  T:")

    def test_shugart_led(self):
        """The side's letter after the track, k for side 0, becomes v."""
        self.check("ffemu", "tm1651-3digit", PC, fr.led_segments(" 0v"), fr.led_segments(" 0k"))

    def test_apple2_lcd(self):
        """`W` before the track in long."""
        self.check(
            "ffemu-apple2", "hd44780-16x2", DSK, "W T:00.0", "  T:00.0")

    def test_apple2_led(self):
        """The top segment of the phase digit lights."""
        self.check(
            "ffemu-apple2", "tm1651-3digit", DSK,
            fr.segments([fr.SEG_T] + fr.led_cells("00")),
            fr.segments([0] + fr.led_cells("00")))

    def test_apple2_lcd_write_and_steps(self):
        """W stays lit as the phases advance under WRQ."""
        r = fr.run("ffemu-apple2", [
            "wait 10000 log Name:",
            "key write",
            "wait 3000 display W",
            "key phase-in", "key phase-in", "sleep 500",
            "wait 3000 display W",
            "key phase-in", "key phase-in", "sleep 500",
            "wait 3000 display W",
            "key write",
            "wait 3000 display  T"],
            settings=["display = hd44780-16x2"], files=DSK)
        self.assertWaits(r, 5)

    def test_apple2_led_write_and_steps(self):
        """The top segment stays lit as the phases advance under WRQ."""
        r = fr.run("ffemu-apple2", [
            "wait 10000 segments 00 3f 3f",
            "key write",
            "wait 3000 segments 01 3f 3f",
            "key phase-in", "key phase-in",
            "wait 3000 segments 11 3f 3f",
            "key phase-in", "key phase-in",
            "wait 3000 segments 41 3f 06",
            "key write",
            "wait 3000 segments 40 3f 06"],
            settings=["display = tm1651-3digit"], files=DSK)
        self.assertWaits(r, 5)


if __name__ == "__main__":
    unittest.main()
