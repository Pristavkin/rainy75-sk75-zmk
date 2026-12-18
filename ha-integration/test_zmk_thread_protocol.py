import importlib.util
import json
import pathlib
import struct
import sys
import types
import unittest

BASE = pathlib.Path(__file__).parent / "custom_components" / "zmk_thread"


def _load_pkg_module(name: str):
    pkg_name = "zmk_thread_testpkg"
    if pkg_name not in sys.modules:
        pkg = types.ModuleType(pkg_name)
        pkg.__path__ = [str(BASE)]
        sys.modules[pkg_name] = pkg
    full = f"{pkg_name}.{name}"
    spec = importlib.util.spec_from_file_location(full, BASE / f"{name}.py")
    mod = importlib.util.module_from_spec(spec)
    sys.modules[full] = mod
    spec.loader.exec_module(mod)
    return mod


class TestZmkThreadIntegration(unittest.TestCase):
    def test_decode_switch_frame(self):
        _load_pkg_module("const")
        proto = _load_pkg_module("protocol")
        frame = struct.pack("<BHHBBB", 0x4D, 1, 0x003B, 0x03, 2, 1)
        d = proto.decode_matter_frame(frame)
        self.assertEqual(d["kind"], "switch")
        self.assertEqual(d["button"], 2)
        self.assertEqual(d["action"], "short_release")
        self.assertEqual(d["count"], 1)

    def test_decode_rejects_bad_magic_or_short(self):
        _load_pkg_module("const")
        proto = _load_pkg_module("protocol")
        self.assertIsNone(proto.decode_matter_frame(b""))
        self.assertIsNone(proto.decode_matter_frame(b"X" * 8))
        self.assertIsNone(proto.decode_matter_frame(b"M123"))

    def test_json_manifests_valid(self):
        for rel in ("manifest.json", "strings.json", "translations/en.json", "translations/de.json"):
            data = json.loads((BASE / rel).read_text(encoding="utf-8"))
            self.assertIsInstance(data, dict)
        m = json.loads((BASE / "manifest.json").read_text(encoding="utf-8"))
        self.assertEqual(m["domain"], "zmk_thread")
        self.assertTrue(m["config_flow"])


if __name__ == "__main__":
    unittest.main()
