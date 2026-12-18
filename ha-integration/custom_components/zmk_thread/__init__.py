"""ZMK Thread Keyboard integration for Home Assistant."""

from __future__ import annotations

import asyncio
import logging
from typing import Any

from homeassistant.config_entries import ConfigEntry
from homeassistant.const import Platform
from homeassistant.core import Event, HomeAssistant, callback
from homeassistant.exceptions import ConfigEntryNotReady
from homeassistant.helpers import device_registry as dr
from homeassistant.helpers.dispatcher import async_dispatcher_send

from .const import (
    CONF_BUTTON_COUNT,
    CONF_DEVICE_NAME,
    CONF_EVENT_NAME,
    CONF_MCAST,
    CONF_MODE,
    CONF_PORT,
    DEFAULT_BUTTON_COUNT,
    DEFAULT_DEVICE_NAME,
    DEFAULT_EVENT_NAME,
    DEFAULT_MCAST,
    DEFAULT_PORT,
    DOMAIN,
    MODE_EVENT,
    MODE_UDP,
    SIGNAL_BUTTON_EVENT,
)
from .protocol import create_udp6_socket, decode_matter_frame

_LOGGER = logging.getLogger(__name__)

PLATFORMS: list[Platform] = [Platform.EVENT, Platform.SENSOR]


class _ZmkUdpProtocol(asyncio.DatagramProtocol):
    def __init__(self, on_packet) -> None:
        self._on_packet = on_packet

    def datagram_received(self, data: bytes, addr: tuple[Any, ...]) -> None:
        src_ip = str(addr[0]) if addr else ""
        self._on_packet(data, src_ip)


class ZmkThreadRuntime:
    """Holds listener state and latest diagnostics for one ZMK Thread keyboard entry."""

    def __init__(self, hass: HomeAssistant, entry: ConfigEntry) -> None:
        self.hass = hass
        self.entry = entry
        cfg = {**entry.data, **entry.options}
        self.device_name: str = cfg.get(CONF_DEVICE_NAME, DEFAULT_DEVICE_NAME)
        self.mode: str = cfg.get(CONF_MODE, MODE_UDP)
        self.port: int = int(cfg.get(CONF_PORT, DEFAULT_PORT))
        self.mcast_group: str = str(cfg.get(CONF_MCAST, DEFAULT_MCAST))
        self.event_name: str = str(cfg.get(CONF_EVENT_NAME, DEFAULT_EVENT_NAME))
        self.button_count: int = int(cfg.get(CONF_BUTTON_COUNT, DEFAULT_BUTTON_COUNT))

        self.last_button: int | None = None
        self.last_action: str | None = None
        self.last_count: int | None = None
        self.last_source_ip: str | None = None

        self._transport: asyncio.DatagramTransport | None = None
        self._unsub_bus = None

    @property
    def device_info(self) -> dr.DeviceInfo:
        return dr.DeviceInfo(
            identifiers={(DOMAIN, self.entry.entry_id)},
            name=self.device_name,
            manufacturer="ZMK OpenThread",
            model="ZMK OpenThread Keyboard (Thread 1.3)",
            sw_version="OpenThread 1.3 + Matter 1.3 Switch",
        )

    async def async_start(self) -> None:
        if self.mode == MODE_EVENT:
            self._unsub_bus = self.hass.bus.async_listen(
                self.event_name, self._handle_bus_event
            )
            _LOGGER.info(
                "ZMK Thread '%s' listening for Home Assistant events '%s'",
                self.device_name,
                self.event_name,
            )
            return

        try:
            sock, joined = create_udp6_socket(self.port, self.mcast_group)
        except OSError as exc:
            raise ConfigEntryNotReady(
                f"Cannot bind IPv6 UDP [::]:{self.port}: {exc}"
            ) from exc

        transport, _ = await self.hass.loop.create_datagram_endpoint(
            lambda: _ZmkUdpProtocol(self._handle_udp_packet),
            sock=sock,
        )
        self._transport = transport
        _LOGGER.info(
            "ZMK Thread '%s' listening on [::]:%d (mcast=%s, joined=%s)",
            self.device_name,
            self.port,
            self.mcast_group,
            ", ".join(joined) if joined else "none",
        )

    async def async_stop(self) -> None:
        if self._transport is not None:
            self._transport.close()
            self._transport = None
        if self._unsub_bus is not None:
            self._unsub_bus()
            self._unsub_bus = None

    @callback
    def _handle_udp_packet(self, data: bytes, src_ip: str) -> None:
        decoded = decode_matter_frame(data)
        if not decoded or decoded.get("kind") != "switch":
            return
        payload = {
            "button": int(decoded["button"]),
            "action": str(decoded["action"]),
            "count": int(decoded.get("count", 1)),
            "endpoint": int(decoded.get("endpoint", 1)),
            "cluster": f"0x{int(decoded.get('cluster', 0)):04x}",
            "source_ip": src_ip,
        }
        self._dispatch(payload, fire_bus_event=True)

    @callback
    def _handle_bus_event(self, event: Event) -> None:
        d = event.data or {}
        if "button" not in d or "action" not in d:
            return
        payload = {
            "button": int(d["button"]),
            "action": str(d["action"]),
            "count": int(d.get("count", 1)),
            "endpoint": int(d.get("endpoint", 1)),
            "cluster": str(d.get("cluster", "0x003b")),
            "source_ip": str(d.get("source_ip", "")),
        }
        self._dispatch(payload, fire_bus_event=False)

    @callback
    def _dispatch(self, payload: dict[str, Any], fire_bus_event: bool) -> None:
        self.last_button = payload["button"]
        self.last_action = payload["action"]
        self.last_count = payload["count"]
        if payload["source_ip"]:
            self.last_source_ip = payload["source_ip"]

        async_dispatcher_send(
            self.hass,
            f"{SIGNAL_BUTTON_EVENT}_{self.entry.entry_id}",
            payload,
        )
        if fire_bus_event and self.event_name:
            self.hass.bus.async_fire(
                self.event_name,
                {**payload, "device_id": self.entry.entry_id},
            )


async def async_setup_entry(hass: HomeAssistant, entry: ConfigEntry) -> bool:
    """Set up ZMK Thread Keyboard from a config entry."""
    runtime = ZmkThreadRuntime(hass, entry)
    await runtime.async_start()

    hass.data.setdefault(DOMAIN, {})[entry.entry_id] = runtime

    dev_reg = dr.async_get(hass)
    dev_reg.async_get_or_create(
        config_entry_id=entry.entry_id,
        **runtime.device_info,
    )

    await hass.config_entries.async_forward_entry_setups(entry, PLATFORMS)
    entry.async_on_unload(entry.add_update_listener(_async_reload_entry))
    return True


async def _async_reload_entry(hass: HomeAssistant, entry: ConfigEntry) -> None:
    await hass.config_entries.async_reload(entry.entry_id)


async def async_unload_entry(hass: HomeAssistant, entry: ConfigEntry) -> bool:
    """Unload a config entry."""
    unload_ok = await hass.config_entries.async_unload_platforms(entry, PLATFORMS)
    runtime: ZmkThreadRuntime | None = hass.data.get(DOMAIN, {}).pop(entry.entry_id, None)
    if runtime is not None:
        await runtime.async_stop()
    return unload_ok
