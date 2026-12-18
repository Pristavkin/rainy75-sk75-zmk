/*
 * Copyright (c) 2026 Womier SK75 / Rainy 75 ZMK contributors
 * SPDX-License-Identifier: Apache-2.0
 *
 * ZMK Behavior: &matter_btn <1..12>
 * Emits Matter 1.3 Generic Switch events (InitialPress, ShortRelease, LongRelease)
 * over OpenThread UDP to the Home Assistant Thread Bridge.
 */

#define DT_DRV_COMPAT zmk_behavior_matter_btn

#include "matter_model.h"
#include "ot_app.h"

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <drivers/behavior.h>
#include <zmk/behavior.h>

LOG_MODULE_DECLARE(zmk_ot, CONFIG_ZMK_LOG_LEVEL);

#define MATTER_BTN_LONG_MS 600
#define MATTER_BTN_MAX     12u

static int64_t g_press_ms[MATTER_BTN_MAX + 1u];

static int on_matter_btn_pressed(struct zmk_behavior_binding *binding,
				 struct zmk_behavior_binding_event event)
{
	ARG_UNUSED(event);
	uint32_t btn = binding->param1;

	if (btn == 0u) {
		zmk_ot_toggle_async();
		return ZMK_BEHAVIOR_OPAQUE;
	}
	if (btn > MATTER_BTN_MAX) {
		return ZMK_BEHAVIOR_OPAQUE;
	}
	g_press_ms[btn] = k_uptime_get();
	(void)zmk_matter_emit_switch_event((uint8_t)btn, MATTER_SW_EVT_INITIAL_PRESS, 1u);
	return ZMK_BEHAVIOR_OPAQUE;
}

static int on_matter_btn_released(struct zmk_behavior_binding *binding,
				  struct zmk_behavior_binding_event event)
{
	ARG_UNUSED(event);
	uint32_t btn = binding->param1;

	if (btn < 1u || btn > MATTER_BTN_MAX) {
		return ZMK_BEHAVIOR_OPAQUE;
	}
	int64_t held = k_uptime_get() - g_press_ms[btn];
	enum matter_switch_event evt = (held >= MATTER_BTN_LONG_MS) ?
		MATTER_SW_EVT_LONG_RELEASE : MATTER_SW_EVT_SHORT_RELEASE;
	(void)zmk_matter_emit_switch_event((uint8_t)btn, evt, 1u);
	return ZMK_BEHAVIOR_OPAQUE;
}

#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
static const struct behavior_parameter_value_metadata matter_btn_values[] = {
	{.display_name = "Thread Toggle", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 0},
	{.display_name = "Button 1", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 1},
	{.display_name = "Button 2", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 2},
	{.display_name = "Button 3", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 3},
	{.display_name = "Button 4", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 4},
	{.display_name = "Button 5", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 5},
	{.display_name = "Button 6", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 6},
	{.display_name = "Button 7", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 7},
	{.display_name = "Button 8", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 8},
	{.display_name = "Button 9", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 9},
	{.display_name = "Button 10", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 10},
	{.display_name = "Button 11", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 11},
	{.display_name = "Button 12", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 12},
};

static const struct behavior_parameter_metadata_set matter_btn_set = {
	.param1_values = matter_btn_values,
	.param1_values_len = ARRAY_SIZE(matter_btn_values),
};

static const struct behavior_parameter_metadata matter_btn_metadata = {
	.sets_len = 1,
	.sets = &matter_btn_set,
};
#endif

static const struct behavior_driver_api matter_btn_driver_api = {
	.binding_pressed = on_matter_btn_pressed,
	.binding_released = on_matter_btn_released,
#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
	.parameter_metadata = &matter_btn_metadata,
#endif
};

#define MATTER_BTN_INST(n) \
	BEHAVIOR_DT_INST_DEFINE(n, NULL, NULL, NULL, NULL, POST_KERNEL, \
				CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &matter_btn_driver_api);

DT_INST_FOREACH_STATUS_OKAY(MATTER_BTN_INST)
