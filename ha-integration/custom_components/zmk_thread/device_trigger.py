"""Device triggers for ZMK Thread Keyboard buttons (clickable in HA Automation UI)."""

from __future__ import annotations

import voluptuous as vol

from homeassistant.components.device_automation import DEVICE_TRIGGER_BASE_SCHEMA
from homeassistant.components.homeassistant.triggers import event as event_trigger
from homeassistant.const import CONF_DEVICE_ID, CONF_DOMAIN, CONF_PLATFORM, CONF_TYPE
from homeassistant.core import CALLBACK_TYPE, HomeAssistant
from homeassistant.helpers import device_registry as dr
from homeassistant.helpers.trigger import TriggerActionType, TriggerInfo
from homeassistant.helpers.typing import ConfigType

from . import ZmkThreadRuntime
from .const import DOMAIN, TRIGGER_ACTIONS

TRIGGER_SUBTYPES = tuple(f"button_{n}" for n in range(1, 13))

CONF_SUBTYPE = "subtype"

TRIGGER_SCHEMA = DEVICE_TRIGGER_BASE_SCHEMA.extend(
    {
        vol.Required(CONF_TYPE): vol.In(TRIGGER_ACTIONS),
        vol.Required(CONF_SUBTYPE): vol.In(TRIGGER_SUBTYPES),
    }
)


def _runtime_for_device(hass: HomeAssistant, device_id: str) -> ZmkThreadRuntime | None:
    dev_reg = dr.async_get(hass)
    device = dev_reg.async_get(device_id)
    if not device:
        return None
    for entry_id in device.config_entries:
        runtime = hass.data.get(DOMAIN, {}).get(entry_id)
        if runtime is not None:
            return runtime
    return None


async def async_get_triggers(
    hass: HomeAssistant, device_id: str
) -> list[dict[str, str]]:
    """Return available button triggers for this ZMK Thread keyboard device."""
    runtime = _runtime_for_device(hass, device_id)
    count = runtime.button_count if runtime else 4
    triggers: list[dict[str, str]] = []
    for btn in range(1, count + 1):
        subtype = f"button_{btn}"
        for action in TRIGGER_ACTIONS:
            triggers.append(
                {
                    CONF_PLATFORM: "device",
                    CONF_DOMAIN: DOMAIN,
                    CONF_DEVICE_ID: device_id,
                    CONF_TYPE: action,
                    CONF_SUBTYPE: subtype,
                }
            )
    return triggers


async def async_attach_trigger(
    hass: HomeAssistant,
    config: ConfigType,
    action: TriggerActionType,
    trigger_info: TriggerInfo,
) -> CALLBACK_TYPE:
    """Attach a device trigger backed by the zmk_thread_button HA event."""
    runtime = _runtime_for_device(hass, config[CONF_DEVICE_ID])
    event_name = runtime.event_name if runtime else "zmk_thread_button"
    button_num = int(str(config[CONF_SUBTYPE]).split("_", 1)[1])

    event_config = event_trigger.TRIGGER_SCHEMA(
        {
            event_trigger.CONF_PLATFORM: "event",
            event_trigger.CONF_EVENT_TYPE: event_name,
            event_trigger.CONF_EVENT_DATA: {
                "button": button_num,
                "action": config[CONF_TYPE],
            },
        }
    )
    return await event_trigger.async_attach_trigger(
        hass, event_config, action, trigger_info, platform_type="device"
    )
