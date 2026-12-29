"""Floppy data streams, their external events, and programmable USB latency."""

# Written with the help of Kimi.

import re
import unittest

import ffemu_run as fr

DSK = {"TEST.DSK": bytes(35 * 4096)}
SETTINGS = ["display = hd44780-16x2"]


class FloppyData(unittest.TestCase):
    PROGRAM = "ffemu-apple2"

    def test_read_events(self):
        r = fr.run(
            self.PROGRAM,
            ["wait 10000 log Name:", "events on", "run-to 230000000",
             "events off", "floppy-data"],
            settings=SETTINGS, files=DSK, timeout=60)
        events = [line for line in r.lines if line.startswith("event ")]
        parsed = [line.split() for line in events]
        self.assertGreater(len(parsed), 100, r.report())
        self.assertEqual(parsed[0][1:], ["rdata", "210000000", "1"], r.report())
        self.assertEqual(parsed[1][1:], ["wpr", "210000000", "0"], r.report())
        rdata = [p for p in parsed if p[1] == "rdata"]
        self.assertGreater(sum(p[3] == "0" for p in rdata), 10, r.report())
        self.assertGreater(sum(p[3] == "1" for p in rdata), 10, r.report())
        times = [int(p[2]) for p in parsed]
        self.assertEqual(times, sorted(times), r.report())
        self.assertTrue(all(p[3] in ("0", "1") for p in parsed), r.report())

    def test_write_edges(self):
        commands = [
            "wait 10000 log Name:", "run-to 1000000000", "fdd-set 111 1",
            "run-to 1000100000",
        ]
        now = 1000100000
        level = 1
        for _ in range(75):
            start = now
            for bit in range(8):
                level ^= 1
                now = start + (bit + 1) * 4000
                commands.append("fdd-event %d 111 %d" % (now, level))
            commands += ["run-to %d" % (start + 4000),
                         "run-to %d" % (start + 31000)]
            now = start + 32000
        commands += ["run-to %d" % (now + 4000), "floppy-data",
                     "fdd-set 011 1", "run-to %d" % (now + 20000000)]
        r = fr.run(
            self.PROGRAM, commands, settings=SETTINGS, files=DSK, timeout=60)
        line = next(x for x in r.lines if x.startswith("floppy-data:"))
        match = re.search(
            r"inputs (\d+) starts (\d+) polarity (\d+) edges (\d+) missed (\d+) "
            r"late (\d+)", line)
        self.assertIsNotNone(match, r.report())
        self.assertEqual(
            tuple(map(int, match.groups())), (600, 1, 0, 600, 0, 0), r.report())

    def test_usb_write_latency(self):
        def mount_time(delay_us):
            r = fr.run(
                self.PROGRAM,
                ["usb-latency 0 %d" % delay_us, "wait 10000 log Name:"],
                settings=SETTINGS, files=DSK, timeout=30)
            waits = r.waits()
            self.assertEqual(len(waits), 1, r.report())
            self.assertTrue(waits[0][2], r.report())
            return waits[0][3]

        self.assertEqual(mount_time(100000) - mount_time(0), 100)


class FloppyDataAT435(FloppyData):
    PROGRAM = "ffemu-multi-at435"


if __name__ == "__main__":
    unittest.main()
