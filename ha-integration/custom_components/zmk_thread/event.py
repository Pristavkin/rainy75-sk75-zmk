"""Native Home Assistant Event entities for ZMK Thread Keyboard buttons."""

from __future__ import annotations

from typing import Any

from homeassistant.components.event import EventDeviceClass, EventEntity
from homeassistant.config_entries import ConfigEntry
from homeassistant.core import HomeAssistant, callback
from homeassistant.helpers.dispatcher import async_dispatcher_connect
from homeassistant.helpers.entity_platform import AddEntitiesCallback

from . import ZmkThreadRuntime
from .const import DOMAIN, EVENT_TYPES, SIGNAL_BUTTON_EVENT


async def async_setup_entry(
    hass: HomeAssistant,
    entry: ConfigEntry,
    async_add_entities: AddEntitiesCallback,
) -> None:
    """Set up ZMK Thread button Event entities."""
    runtime: ZmkThreadRuntime = hass.data[DOMAIN][entry.entry_id]
    entities = [
        ZmkThreadButtonEventEntity(runtime, btn_num)
        for btn_num in range(1, runtime.button_count + 1)
    ]
    async_add_entities(entities)


class ZmkThreadButtonEventEntity(EventEntity):
    """Represents one Matter Generic Switch button (1..12) on the ZMK keyboard."""

    _attr_has_entity_name = True
    _attr_device_class = EventDeviceClass.BUTTON
    _attr_event_types = EVENT_TYPES

    def __init__(self, runtime: ZmkThreadRuntime, button_number: int) -> None:
        self._runtime = runtime
        self._button_number = button_number
        self._attr_unique_id = f"{runtime.entry.entry_id}_button_{button_number}"
        self._attr_name = f"Button {button_number}"
        self._attr_device_info = runtime.device_info
        self._attr_icon = "mdi:gesture-tap-button"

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
        if payload.get("button") != self._button_number:
            return
        action = str(payload.get("action", ""))
        if action not in self._attr_event_types:
            return
        self._trigger_event(
            action,
            {
                "button": self._button_number,
                "count": payload.get("count", 1),
                "source_ip": payload.get("source_ip", ""),
            },
        )
        self.async_write_ha_state()
