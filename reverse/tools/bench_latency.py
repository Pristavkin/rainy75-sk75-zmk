#!/usr/bin/env python3
"""Sub-millisecond ZMK HID Latency Benchmark (USB vs. 2.4 GHz vs. BLE).

Triggers synthetic F24 keypresses over ZMK's USB Console mcumgr Group 67
(cmd 5: bench_tap) and timestamps the resulting HID keydown arrival on the
same PC clock using Windows Raw Input (WM_INPUT) + time.perf_counter(),
subtracting calibrated USB-Serial RTT/2.

Usage (Windows):
    python reverse/tools/bench_latency.py --port COM5 --samples 150
"""

from __future__ import annotations

import argparse
import base64
import math
import random
import statistics
import struct
import sys
import threading
import time
from typing import Iterable

SMP_READ = 0
SMP_WRITE = 2
GROUP_CFG = 67
CMD_INFO = 0
CMD_BENCH_TAP = 5
VK_F24 = 0x87


def crc16_xmodem(data: bytes) -> int:
    crc = 0
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if (crc & 0x8000) else (crc << 1) & 0xFFFF
    return crc


def smp_frame(op: int, group: int, cmd: int, seq: int, cbor_body: bytes) -> bytes:
    return struct.pack(">BBHHBB", op, 0, len(cbor_body), group, seq & 0xFF, cmd & 0xFF) + cbor_body


def smp_serial_encode(frame: bytes) -> list[bytes]:
    total_len = len(frame) + 2
    inner = struct.pack(">H", total_len) + frame + struct.pack(">H", crc16_xmodem(frame))
    b64 = base64.b64encode(inner).decode("ascii")
    lines = []
    for i in range(0, len(b64), 124):
        prefix = b"\x06\x09" if i == 0 else b"\x04\x14"
        lines.append(prefix + b64[i : i + 124].encode("ascii") + b"\n")
    return lines


def compute_stats(samples_ms: Iterable[float]) -> dict[str, float]:
    s = sorted(float(x) for x in samples_ms)
    if not s:
        return {}
    n = len(s)

    def pct(p: float) -> float:
        idx = min(n - 1, max(0, math.ceil((p / 100.0) * n) - 1))
        return s[idx]

    mean = sum(s) / n
    sd = math.sqrt(sum((x - mean) ** 2 for x in s) / n)
    return {
        "n": float(n),
        "min": s[0],
        "median": statistics.median(s),
        "mean": mean,
        "p95": pct(95.0),
        "p99": pct(99.0),
        "max": s[-1],
        "sd": sd,
    }


def _read_smp_reply(ser, timeout_s: float = 2.0) -> bytes | None:
    deadline = time.perf_counter() + timeout_s
    b64_buf = bytearray()
    active = False
    while time.perf_counter() < deadline:
        line = ser.readline()
        if not line:
            continue
        line = line.rstrip(b"\r\n")
        if line.startswith(b"\x06\x09"):
            b64_buf = bytearray(line[2:])
            active = True
        elif line.startswith(b"\x04\x14") and active:
            b64_buf.extend(line[2:])
        else:
            continue
        try:
            raw = base64.b64decode(bytes(b64_buf))
            if len(raw) < 4:
                continue
            total_len = struct.unpack_from(">H", raw, 0)[0]
            if total_len < 2 or len(raw) < 2 + total_len:
                continue
            pkt = raw[2 : 2 + total_len - 2]
            want = struct.unpack_from(">H", raw, 2 + total_len - 2)[0]
            active = False
            b64_buf.clear()
            if crc16_xmodem(pkt) == want:
                return pkt
        except Exception:
            continue
    return None


class WinRawF24Listener:
    """Background Win32 WM_INPUT listener that timestamps VK_F24 keydown via perf_counter()."""

    def __init__(self) -> None:
        self._ev = threading.Event()
        self._last_ts: float | None = None
        self._stop = False
        self._ready = threading.Event()
        self._thread = threading.Thread(target=self._run, daemon=True)

    def start(self) -> None:
        self._thread.start()
        self._ready.wait(timeout=3.0)

    def arm(self) -> None:
        self._last_ts = None
        self._ev.clear()

    def wait(self, timeout_s: float = 0.5) -> float | None:
        if self._ev.wait(timeout=timeout_s):
            return self._last_ts
        return None

    def stop(self) -> None:
        self._stop = True

    def _run(self) -> None:
        import ctypes
        from ctypes import wintypes

        user32 = ctypes.windll.user32
        kernel32 = ctypes.windll.kernel32

        WM_INPUT = 0x00FF
        RID_INPUT = 0x10000003
        RIDEV_INPUTSINK = 0x00000100
        RIM_TYPEKEYBOARD = 1
        RI_KEY_BREAK = 0x0001
        HWND_MESSAGE = wintypes.HWND(-3)

        class RAWINPUTDEVICE(ctypes.Structure):
            _fields_ = [
                ("usUsagePage", wintypes.USHORT),
                ("usUsage", wintypes.USHORT),
                ("dwFlags", wintypes.DWORD),
                ("hwndTarget", wintypes.HWND),
            ]

        class RAWINPUTHEADER(ctypes.Structure):
            _fields_ = [
                ("dwType", wintypes.DWORD),
                ("dwSize", wintypes.DWORD),
                ("hDevice", wintypes.HANDLE),
                ("wParam", wintypes.WPARAM),
            ]

        class RAWKEYBOARD(ctypes.Structure):
            _fields_ = [
                ("MakeCode", wintypes.USHORT),
                ("Flags", wintypes.USHORT),
                ("Reserved", wintypes.USHORT),
                ("VKey", wintypes.USHORT),
                ("Message", wintypes.UINT),
                ("ExtraInformation", wintypes.ULONG),
            ]

        class RAWINPUT_KBD(ctypes.Structure):
            _fields_ = [("header", RAWINPUTHEADER), ("keyboard", RAWKEYBOARD)]

        WNDPROC = ctypes.WINFUNCTYPE(
            ctypes.c_ssize_t, wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM
        )

        class WNDCLASSW(ctypes.Structure):
            _fields_ = [
                ("style", wintypes.UINT),
                ("lpfnWndProc", WNDPROC),
                ("cbClsExtra", ctypes.c_int),
                ("cbWndExtra", ctypes.c_int),
                ("hInstance", wintypes.HINSTANCE),
                ("hIcon", wintypes.HICON),
                ("hCursor", wintypes.HANDLE),
                ("hbrBackground", wintypes.HBRUSH),
                ("lpszMenuName", wintypes.LPCWSTR),
                ("lpszClassName", wintypes.LPCWSTR),
            ]

        @WNDPROC
        def wndproc(hwnd, msg, wparam, lparam):
            if msg == WM_INPUT:
                ts = time.perf_counter()
                sz = wintypes.UINT(ctypes.sizeof(RAWINPUT_KBD))
                raw = RAWINPUT_KBD()
                if user32.GetRawInputData(lparam, RID_INPUT, ctypes.byref(raw), ctypes.byref(sz), ctypes.sizeof(RAWINPUTHEADER)) != 0xFFFFFFFF:
                    if raw.header.dwType == RIM_TYPEKEYBOARD and raw.keyboard.VKey == VK_F24 and not (raw.keyboard.Flags & RI_KEY_BREAK):
                        self._last_ts = ts
                        self._ev.set()
            return user32.DefWindowProcW(hwnd, msg, wparam, lparam)

        hinst = kernel32.GetModuleHandleW(None)
        cls_name = f"ZmkBenchRaw_{id(self)}"
        wc = WNDCLASSW()
        wc.lpfnWndProc = wndproc
        wc.hInstance = hinst
        wc.lpszClassName = cls_name
        user32.RegisterClassW(ctypes.byref(wc))
        hwnd = user32.CreateWindowExW(0, cls_name, "", 0, 0, 0, 0, 0, HWND_MESSAGE, None, hinst, None)
        rid = RAWINPUTDEVICE(0x01, 0x06, RIDEV_INPUTSINK, hwnd)
        user32.RegisterRawInputDevices(ctypes.byref(rid), 1, ctypes.sizeof(RAWINPUTDEVICE))
        self._ready.set()

        msg = wintypes.MSG()
        while not self._stop:
            if user32.PeekMessageW(ctypes.byref(msg), hwnd, 0, 0, 1):
                user32.TranslateMessage(ctypes.byref(msg))
                user32.DispatchMessageW(ctypes.byref(msg))
            else:
                time.sleep(0.0005)


def main() -> int:
    ap = argparse.ArgumentParser(description="Sub-ms ZMK HID Latency Benchmark (WM_INPUT + mcumgr Group 67 cmd 5)")
    ap.add_argument("--port", required=True, help="ZMK Console COM port (e.g. COM5)")
    ap.add_argument("--samples", type=int, default=150, help="Number of synthetic F24 samples (default: 150)")
    ap.add_argument("--cal-pings", type=int, default=20, help="Serial RTT calibration pings (default: 20)")
    args = ap.parse_args()

    if sys.platform != "win32":
        print("Error: WM_INPUT raw capture requires Windows.", file=sys.stderr)
        return 2

    import serial  # type: ignore

    ser = serial.Serial(args.port, 115200, timeout=0.2)
    ser.dtr = True
    seq = 0

    def send_req(op: int, cmd: int, cbor_body: bytes) -> bytes | None:
        nonlocal seq
        pkt = smp_frame(op, GROUP_CFG, cmd, seq, cbor_body)
        seq = (seq + 1) & 0xFF
        for line in smp_serial_encode(pkt):
            ser.write(line)
        ser.flush()
        return _read_smp_reply(ser, 2.0)

    # 1. Calibrate USB-Serial RTT / 2 using Group 67 info ({} = 0xA0)
    rtts = []
    for _ in range(args.cal_pings):
        t0 = time.perf_counter()
        if send_req(SMP_READ, CMD_INFO, b"\xa0") is None:
            print("Error: No mcumgr Group 67 reply (did you pick the ZMK Studio port?)", file=sys.stderr)
            return 1
        rtts.append((time.perf_counter() - t0) * 1000.0)
    half_rtt_ms = statistics.median(rtts) / 2.0
    print(f"Calibrated USB-Serial RTT median={statistics.median(rtts):.3f} ms -> one-way={half_rtt_ms:.3f} ms")

    listener = WinRawF24Listener()
    listener.start()
    samples = []
    missed = 0
    try:
        for _ in range(args.samples):
            time.sleep(random.uniform(0.025, 0.055))
            listener.arm()
            t0 = time.perf_counter()
            if send_req(SMP_WRITE, CMD_BENCH_TAP, b"\xa0") is None:
                missed += 1
                continue
            tk = listener.wait(0.5)
            if tk is None:
                missed += 1
            else:
                samples.append(max(0.0, (tk - t0) * 1000.0 - half_rtt_ms))
    finally:
        listener.stop()
        ser.close()

    st = compute_stats(samples)
    if not st:
        print(f"No F24 events captured ({missed} missed).")
        return 1
    print(
        f"n={int(st['n'])} (missed={missed}) | "
        f"min={st['min']:.2f} ms  median={st['median']:.2f} ms  "
        f"p95={st['p95']:.2f} ms  p99={st['p99']:.2f} ms  sd={st['sd']:.2f} ms"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
