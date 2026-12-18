#!/usr/bin/env python3
"""Home Assistant Thread Bridge for ZMK OpenThread Keyboards.

Listens on IPv6 UDP port 45541 for compact 8-byte Matter 1.3 Switch Cluster
(0x003B) event frames sent by a ZMK keyboard over OpenThread and forwards
them directly to Home Assistant as native `zmk_thread_button` events.

Zero external dependencies (Python 3 stdlib only). Works both:
  1. As a Home Assistant Add-on (uses SUPERVISOR_TOKEN automatically)
  2. Standalone on any Linux/Windows host with IPv6 access to your Thread Border Router:
       python3 zmk_thread_bridge.py --ha-url http://homeassistant.local:8123 --ha-token <LLAT>
"""

from __future__ import annotations

import argparse
import json
import os
import socket
import struct
import sys
import time
import urllib.error
import urllib.request
from typing import Any

MATTER_MAGIC = 0x4D  # 'M'
CLUSTER_SWITCH = 0x003B
DEFAULT_PORT = 45541
DEFAULT_MCAST = "ff03::1"
ADDON_OPTIONS_PATH = "/data/options.json"

SWITCH_EVENTS = {
    0x00: "switch_latched",
    0x01: "initial_press",
    0x02: "long_press",
    0x03: "short_release",
    0x04: "long_release",
    0x05: "multi_press_ongoing",
    0x06: "multi_press_complete",
}


def decode_matter_frame(data: bytes) -> dict[str, Any] | None:
    """Decode an 8-byte Matter-model UDP frame from zmk/src/openthread/matter_model.c."""
    if not data or len(data) < 8 or data[0] != MATTER_MAGIC:
        return None
    endpoint, cluster, event_id, arg0, arg1 = struct.unpack_from("<HHBBB", data, 1)
    if cluster == CLUSTER_SWITCH:
        return {
            "kind": "switch",
            "endpoint": endpoint,
            "cluster": cluster,
            "event_id": event_id,
            "action": SWITCH_EVENTS.get(event_id, f"unknown_0x{event_id:02x}"),
            "button": arg0,
            "count": arg1,
        }
    return {
        "kind": "generic",
        "endpoint": endpoint,
        "cluster": cluster,
        "event_id": event_id,
        "arg0": arg0,
        "arg1": arg1,
    }


def build_ha_event_payload(decoded: dict[str, Any], source_ip: str) -> dict[str, Any]:
    return {
        "button": decoded.get("button", 0),
        "action": decoded.get("action", "unknown"),
        "count": decoded.get("count", 1),
        "endpoint": decoded.get("endpoint", 1),
        "cluster": f"0x{decoded.get('cluster', 0):04x}",
        "source_ip": source_ip,
    }


def post_ha_event(base_url: str, token: str, event_type: str, payload: dict[str, Any]) -> bool:
    url = base_url.rstrip("/") + f"/api/events/{event_type}"
    body = json.dumps(payload).encode("utf-8")
    req = urllib.request.Request(
        url,
        data=body,
        method="POST",
        headers={
            "Authorization": f"Bearer {token}",
            "Content-Type": "application/json",
        },
    )
    try:
        with urllib.request.urlopen(req, timeout=5) as resp:
            return 200 <= resp.status < 300
    except urllib.error.URLError as exc:
        print(f"[HA ERR] POST {url} failed: {exc}", file=sys.stderr, flush=True)
        return False


def load_addon_options(path: str = ADDON_OPTIONS_PATH) -> dict[str, Any]:
    try:
        with open(path, "r", encoding="utf-8") as fh:
            data = json.load(fh)
            return data if isinstance(data, dict) else {}
    except OSError:
        return {}
    except ValueError as exc:
        print(f"[WARN] Invalid {path}: {exc}", file=sys.stderr, flush=True)
        return {}


def open_udp6_socket(port: int, mcast_group: str, ifindex: int = 0) -> tuple[socket.socket, list[str]]:
    sock = socket.socket(socket.AF_INET6, socket.SOCK_DGRAM, socket.IPPROTO_UDP)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    if hasattr(socket, "IPV6_V6ONLY"):
        try:
            sock.setsockopt(socket.IPPROTO_IPV6, socket.IPV6_V6ONLY, 1)
        except OSError:
            pass
    if hasattr(socket, "SO_REUSEPORT"):
        try:
            sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEPORT, 1)
        except OSError:
            pass
    sock.bind(("::", port))
    joined_names: list[str] = []
    if mcast_group:
        if ifindex:
            candidates = [(ifindex, f"if{ifindex}")]
        elif hasattr(socket, "if_nameindex"):
            try:
                candidates = [(idx, name) for idx, name in socket.if_nameindex() if name != "lo"]
            except OSError:
                candidates = [(0, "default")]
        else:
            candidates = [(0, "default")]
        for idx, name in candidates:
            try:
                mreq = socket.inet_pton(socket.AF_INET6, mcast_group) + struct.pack("@I", idx)
                sock.setsockopt(socket.IPPROTO_IPV6, socket.IPV6_JOIN_GROUP, mreq)
                joined_names.append(f"{name}({idx})")
            except OSError:
                pass
        if not joined_names:
            print(f"[WARN] Could not join multicast {mcast_group} (unicast IPv6 still works)", file=sys.stderr, flush=True)
    return sock, joined_names


def main() -> int:
    opts = load_addon_options()
    ap = argparse.ArgumentParser(description="Home Assistant Thread Bridge for ZMK OpenThread keyboards")
    ap.add_argument("--port", type=int, default=int(os.environ.get("ZMK_OT_PORT", opts.get("port", DEFAULT_PORT))))
    ap.add_argument("--mcast", default=os.environ.get("ZMK_OT_MCAST", opts.get("mcast_group", DEFAULT_MCAST)))
    ap.add_argument("--ifindex", type=int, default=int(os.environ.get("ZMK_OT_IFINDEX", "0")))
    ap.add_argument("--ha-url", default=os.environ.get("HA_URL", "http://supervisor/core"))
    ap.add_argument("--ha-token", default=os.environ.get("HA_TOKEN") or os.environ.get("SUPERVISOR_TOKEN", ""))
    ap.add_argument("--event", default=os.environ.get("HA_EVENT", opts.get("event_name", "zmk_thread_button")))
    ap.add_argument("--dry-run", action="store_true", help="Print decoded Thread events without posting to Home Assistant")
    args = ap.parse_args()

    if not args.dry_run and not args.ha_token:
        print("Warning: no --ha-token / SUPERVISOR_TOKEN set; running in dry-run log mode.", file=sys.stderr, flush=True)
        args.dry_run = True

    while True:
        try:
            sock, joined_ifs = open_udp6_socket(args.port, args.mcast, args.ifindex)
            break
        except OSError as exc:
            print(
                f"[ERR] Cannot bind IPv6 UDP [::]:{args.port} ({exc}). "
                f"Change 'port' in add-on options or free port {args.port}; retrying in 5s...",
                file=sys.stderr,
                flush=True,
            )
            time.sleep(5)

    ifs_str = ", ".join(joined_ifs) if joined_ifs else "none (unicast only)"
    print(
        f"ZMK Thread Bridge listening on [::]:{args.port} "
        f"(mcast={args.mcast}, joined=[{ifs_str}], event={args.event})",
        flush=True,
    )

    while True:
        data, addr = sock.recvfrom(256)
        src_ip = addr[0]
        decoded = decode_matter_frame(data)
        if not decoded:
            print(f"[SKIP] {src_ip}: {data.hex()}", flush=True)
            continue
        payload = build_ha_event_payload(decoded, src_ip)
        print(f"[EVENT] {src_ip} -> button={payload['button']} action={payload['action']}", flush=True)
        if not args.dry_run:
            ok = post_ha_event(args.ha_url, args.ha_token, args.event, payload)
            if ok:
                print(f"  -> forwarded to Home Assistant ({args.event})", flush=True)


if __name__ == "__main__":
    raise SystemExit(main())
