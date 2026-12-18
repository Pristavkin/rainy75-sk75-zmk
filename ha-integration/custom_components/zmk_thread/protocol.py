"""Compact Matter 1.3 Switch Cluster (0x003B) UDP frame decoder for ZMK OpenThread."""

from __future__ import annotations

import socket
import struct
from typing import Any

from .const import CLUSTER_SWITCH, MATTER_MAGIC, SWITCH_EVENTS


def decode_matter_frame(data: bytes) -> dict[str, Any] | None:
    """Decode an 8-byte frame emitted by zmk/src/openthread/matter_model.c."""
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


def create_udp6_socket(port: int, mcast_group: str) -> tuple[socket.socket, list[str]]:
    """Create a non-blocking IPv6-only UDP socket joined to mcast_group on all interfaces."""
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
    sock.setblocking(False)

    joined: list[str] = []
    if mcast_group:
        candidates: list[tuple[int, str]]
        if hasattr(socket, "if_nameindex"):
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
                joined.append(f"{name}({idx})")
            except OSError:
                pass
    return sock, joined
