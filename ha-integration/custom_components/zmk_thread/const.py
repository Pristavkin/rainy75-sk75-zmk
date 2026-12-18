"""Constants for the ZMK Thread Keyboard integration."""

from __future__ import annotations

DOMAIN = "zmk_thread"

CONF_DEVICE_NAME = "device_name"
CONF_MODE = "mode"
CONF_PORT = "port"
CONF_MCAST = "mcast_group"
CONF_EVENT_NAME = "event_name"
CONF_BUTTON_COUNT = "button_count"

MODE_UDP = "udp"
MODE_EVENT = "ha_event"

DEFAULT_DEVICE_NAME = "ZMK OpenThread Keyboard"
DEFAULT_PORT = 45541
DEFAULT_MCAST = "ff03::1"
DEFAULT_EVENT_NAME = "zmk_thread_button"
DEFAULT_BUTTON_COUNT = 4

MATTER_MAGIC = 0x4D  # 'M'
CLUSTER_SWITCH = 0x003B

SWITCH_EVENTS: dict[int, str] = {
    0x00: "switch_latched",
    0x01: "initial_press",
    0x02: "long_press",
    0x03: "short_release",
    0x04: "long_release",
    0x05: "multi_press_ongoing",
    0x06: "multi_press_complete",
}

EVENT_TYPES: list[str] = [
    "initial_press",
    "short_release",
    "long_release",
    "long_press",
    "multi_press_ongoing",
    "multi_press_complete",
]

TRIGGER_ACTIONS: tuple[str, ...] = (
    "short_release",
    "long_release",
    "initial_press",
)

SIGNAL_BUTTON_EVENT = f"{DOMAIN}_button_event"
