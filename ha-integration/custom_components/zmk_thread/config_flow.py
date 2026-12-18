"""Config flow for ZMK Thread Keyboard integration."""

from __future__ import annotations

from typing import Any

import voluptuous as vol

from homeassistant.config_entries import ConfigEntry, ConfigFlow, ConfigFlowResult, OptionsFlow
from homeassistant.core import callback
from homeassistant.helpers.selector import (
    NumberSelector,
    NumberSelectorConfig,
    NumberSelectorMode,
    SelectOptionDict,
    SelectSelector,
    SelectSelectorConfig,
    SelectSelectorMode,
)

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
)


def _build_schema(defaults: dict[str, Any]) -> vol.Schema:
    return vol.Schema(
        {
            vol.Required(
                CONF_DEVICE_NAME,
                default=defaults.get(CONF_DEVICE_NAME, DEFAULT_DEVICE_NAME),
            ): str,
            vol.Required(
                CONF_MODE,
                default=defaults.get(CONF_MODE, MODE_UDP),
            ): SelectSelector(
                SelectSelectorConfig(
                    options=[
                        SelectOptionDict(
                            value=MODE_UDP,
                            label="Direct Thread UDP (no add-on needed, port 45541)",
                        ),
                        SelectOptionDict(
                            value=MODE_EVENT,
                            label="Via ZMK Thread Bridge Add-on (HA event zmk_thread_button)",
                        ),
                    ],
                    mode=SelectSelectorMode.DROPDOWN,
                )
            ),
            vol.Required(
                CONF_PORT,
                default=int(defaults.get(CONF_PORT, DEFAULT_PORT)),
            ): vol.All(vol.Coerce(int), vol.Range(min=1024, max=65535)),
            vol.Required(
                CONF_MCAST,
                default=str(defaults.get(CONF_MCAST, DEFAULT_MCAST)),
            ): str,
            vol.Required(
                CONF_EVENT_NAME,
                default=str(defaults.get(CONF_EVENT_NAME, DEFAULT_EVENT_NAME)),
            ): str,
            vol.Required(
                CONF_BUTTON_COUNT,
                default=int(defaults.get(CONF_BUTTON_COUNT, DEFAULT_BUTTON_COUNT)),
            ): NumberSelector(
                NumberSelectorConfig(min=1, max=12, step=1, mode=NumberSelectorMode.BOX)
            ),
        }
    )


class ZmkThreadConfigFlow(ConfigFlow, domain=DOMAIN):
    """Handle a config flow for ZMK Thread Keyboard."""

    VERSION = 1

    async def async_step_user(
        self, user_input: dict[str, Any] | None = None
    ) -> ConfigFlowResult:
        if user_input is not None:
            user_input[CONF_BUTTON_COUNT] = int(user_input[CONF_BUTTON_COUNT])
            return self.async_create_entry(
                title=user_input[CONF_DEVICE_NAME],
                data=user_input,
            )

        return self.async_show_form(
            step_id="user",
            data_schema=_build_schema({}),
        )

    @staticmethod
    @callback
    def async_get_options_flow(config_entry: ConfigEntry) -> OptionsFlow:
        return ZmkThreadOptionsFlow(config_entry)


class ZmkThreadOptionsFlow(OptionsFlow):
    """Handle options flow for ZMK Thread Keyboard."""

    def __init__(self, config_entry: ConfigEntry) -> None:
        self._entry = config_entry

    async def async_step_init(
        self, user_input: dict[str, Any] | None = None
    ) -> ConfigFlowResult:
        if user_input is not None:
            user_input[CONF_BUTTON_COUNT] = int(user_input[CONF_BUTTON_COUNT])
            return self.async_create_entry(title="", data=user_input)

        current = {**self._entry.data, **self._entry.options}
        return self.async_show_form(
            step_id="init",
            data_schema=_build_schema(current),
        )
