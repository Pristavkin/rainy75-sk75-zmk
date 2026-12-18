"""Diagnostic & last-action Sensor entities for ZMK Thread Keyboard."""

from __future__ import annotations

from typing import Any

from homeassistant.components.sensor import SensorEntity
from homeassistant.config_entries import ConfigEntry
from homeassistant.const import EntityCategory
from homeassistant.core import HomeAssistant, callback
from homeassistant.helpers.dispatcher import async_dispatcher_connect
from homeassistant.helpers.entity_platform import AddEntitiesCallback

from . import ZmkThreadRuntime
from .const import DOMAIN, SIGNAL_BUTTON_EVENT


async def async_setup_entry(
    hass: HomeAssistant,
    entry: ConfigEntry,
    async_add_entities: AddEntitiesCallback,
) -> None:
    """Set up ZMK Thread Keyboard sensors."""
    runtime: ZmkThreadRuntime = hass.data[DOMAIN][entry.entry_id]
    async_add_entities(
        [
            ZmkThreadLastActionSensor(runtime),
            ZmkThreadIpSensor(runtime),
        ]
    )


class ZmkThreadLastActionSensor(SensorEntity):
    """Shows the most recent button event received over Thread."""

    _attr_has_entity_name = True
    _attr_name = "Last Action"
    _attr_icon = "mdi:keyboard-outline"

    def __init__(self, runtime: ZmkThreadRuntime) -> None:
        self._runtime = runtime
        self._attr_unique_id = f"{runtime.entry.entry_id}_last_action"
        self._attr_device_info = runtime.device_info

    @property
    def native_value(self) -> str | None:
        if self._runtime.last_button is None or self._runtime.last_action is None:
            return None
        return f"button_{self._runtime.last_button}_{self._runtime.last_action}"

    @property
    def extra_state_attributes(self) -> dict[str, Any]:
        return {
            "button": self._runtime.last_button,
            "action": self._runtime.last_action,
            "count": self._runtime.last_count,
            "source_ip": self._runtime.last_source_ip,
        }

    async def async_added_to_hass(self) -> None:
        self.async_on_remove(
            async_dispatcher_connect(
                self.hass,
                f"{SIGNAL_BUTTON_EVENT}_{self._runtime.entry.entry_id}",
                self._on_button_event,
            )
        )

    @callback
    def _on_button_event(self, payload: dict[str, Any]) -> None:
        self.async_write_ha_state()


class ZmkThreadIpSensor(SensorEntity):
    """Shows the keyboard's Thread Mesh-Local IPv6 address."""

    _attr_has_entity_name = True
    _attr_name = "Thread IPv6"
    _attr_icon = "mdi:ip-network-outline"
    _attr_entity_category = EntityCategory.DIAGNOSTIC

    def __init__(self, runtime: ZmkThreadRuntime) -> None:
        self._runtime = runtime
        self._attr_unique_id = f"{runtime.entry.entry_id}_thread_ipv6"
        self._attr_device_info = runtime.device_info

    @property
    def native_value(self) -> str | None:
        return self._runtime.last_source_ip

    async def async_added_to_hass(self) -> None:
        self.async_on_remove(
            async_dispatcher_connect(
                self.hass,
                f"{SIGNAL_BUTTON_EVENT}_{self._runtime.entry.entry_id}",
                self._on_button_event,
            )
        )

    @callback
    def _on_button_event(self, payload: dict[str, Any]) -> None:
        self.async_write_ha_state()
