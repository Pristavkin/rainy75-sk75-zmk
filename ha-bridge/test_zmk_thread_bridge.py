import struct
import unittest

from zmk_thread_bridge import CLUSTER_SWITCH, MATTER_MAGIC, build_ha_event_payload, decode_matter_frame


class TestZmkThreadBridge(unittest.TestCase):
    def test_decode_switch_short_release(self):
        frame = struct.pack("<BHHBBB", MATTER_MAGIC, 1, CLUSTER_SWITCH, 0x03, 4, 1)
        dec = decode_matter_frame(frame)
        self.assertIsNotNone(dec)
        self.assertEqual(dec["kind"], "switch")
        self.assertEqual(dec["button"], 4)
        self.assertEqual(dec["action"], "short_release")
        payload = build_ha_event_payload(dec, "fd11:22::1")
        self.assertEqual(payload["button"], 4)
        self.assertEqual(payload["action"], "short_release")
        self.assertEqual(payload["cluster"], "0x003b")

    def test_decode_switch_long_release(self):
        frame = struct.pack("<BHHBBB", MATTER_MAGIC, 1, CLUSTER_SWITCH, 0x04, 12, 1)
        dec = decode_matter_frame(frame)
        self.assertEqual(dec["action"], "long_release")
        self.assertEqual(dec["button"], 12)

    def test_reject_invalid_frames(self):
        self.assertIsNone(decode_matter_frame(b""))
        self.assertIsNone(decode_matter_frame(b"\x00" * 8))
        self.assertIsNone(decode_matter_frame(b"M\x01\x00"))


if __name__ == "__main__":
    unittest.main()
