import unittest

from bench_latency import compute_stats, crc16_xmodem, smp_frame, smp_serial_encode


class TestBenchLatency(unittest.TestCase):
    def test_crc16_xmodem(self):
        self.assertEqual(crc16_xmodem(b"123456789"), 0x31C3)

    def test_smp_serial_encode_framing(self):
        pkt = smp_frame(2, 67, 5, 1, b"\xa0")
        lines = smp_serial_encode(pkt)
        self.assertEqual(len(lines), 1)
        self.assertTrue(lines[0].startswith(b"\x06\x09"))
        self.assertTrue(lines[0].endswith(b"\n"))

    def test_compute_stats(self):
        st = compute_stats([1.0, 2.0, 3.0, 4.0, 5.0])
        self.assertEqual(st["n"], 5.0)
        self.assertAlmostEqual(st["min"], 1.0)
        self.assertAlmostEqual(st["median"], 3.0)
        self.assertAlmostEqual(st["max"], 5.0)
        self.assertGreater(st["sd"], 1.0)
        self.assertEqual(compute_stats([]), {})


if __name__ == "__main__":
    unittest.main()
