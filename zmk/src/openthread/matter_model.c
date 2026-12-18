/*
 * Copyright (c) 2026 Womier SK75 / Rainy 75 ZMK contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include "matter_model.h"
#include "ot_app.h"

#include <zephyr/logging/log.h>

LOG_MODULE_DECLARE(zmk_ot, CONFIG_ZMK_LOG_LEVEL);

static const uint16_t ep0_clusters[] = {
	MATTER_CLUSTER_BASIC_INFORMATION,
	MATTER_CLUSTER_POWER_SOURCE,
};

static const uint16_t ep1_clusters[] = {
	MATTER_CLUSTER_SWITCH,
};

static const uint16_t ep2_clusters[] = {
	MATTER_CLUSTER_ON_OFF,
	MATTER_CLUSTER_LEVEL_CONTROL,
	MATTER_CLUSTER_COLOR_CONTROL,
};

static const struct matter_endpoint_desc g_endpoints[] = {
	{
		.endpoint_id = 0u,
		.device_type = MATTER_DEVTYPE_ROOT_NODE,
		.clusters = ep0_clusters,
		.cluster_count = ARRAY_SIZE(ep0_clusters),
	},
	{
		.endpoint_id = 1u,
		.device_type = MATTER_DEVTYPE_GENERIC_SWITCH,
		.clusters = ep1_clusters,
		.cluster_count = ARRAY_SIZE(ep1_clusters),
	},
	{
		.endpoint_id = 2u,
		.device_type = MATTER_DEVTYPE_EXTENDED_COLOR_LIGHT,
		.clusters = ep2_clusters,
		.cluster_count = ARRAY_SIZE(ep2_clusters),
	},
};

void zmk_matter_model_init(void)
{
	LOG_INF("Matter 1.3 model: %u endpoints (Root 0x%04x, Switch 0x%04x, RGB Light 0x%04x)",
		(unsigned)ARRAY_SIZE(g_endpoints),
		MATTER_DEVTYPE_ROOT_NODE,
		MATTER_DEVTYPE_GENERIC_SWITCH,
		MATTER_DEVTYPE_EXTENDED_COLOR_LIGHT);
}

uint8_t zmk_matter_endpoint_count(void)
{
	return (uint8_t)ARRAY_SIZE(g_endpoints);
}

const struct matter_endpoint_desc *zmk_matter_endpoint_get(uint8_t idx)
{
	return idx < ARRAY_SIZE(g_endpoints) ? &g_endpoints[idx] : NULL;
}

size_t zmk_matter_encode_event(uint8_t *buf, size_t max_len, uint16_t endpoint,
			       uint16_t cluster, uint8_t event_id,
			       uint8_t arg0, uint8_t arg1)
{
	if (!buf || max_len < 8u) {
		return 0u;
	}
	buf[0] = 0x4Du; /* 'M' Matter-model frame magic */
	buf[1] = (uint8_t)(endpoint & 0xFFu);
	buf[2] = (uint8_t)((endpoint >> 8) & 0xFFu);
	buf[3] = (uint8_t)(cluster & 0xFFu);
	buf[4] = (uint8_t)((cluster >> 8) & 0xFFu);
	buf[5] = event_id;
	buf[6] = arg0;
	buf[7] = arg1;
	return 8u;
}

int zmk_matter_emit_switch_event(uint8_t position, enum matter_switch_event evt, uint8_t count)
{
	uint8_t frame[8];
	size_t n = zmk_matter_encode_event(frame, sizeof(frame), 1u,
					   MATTER_CLUSTER_SWITCH, (uint8_t)evt,
					   position, count);
	if (n == 0u) {
		return -EINVAL;
	}
	return zmk_ot_send_multicast(frame, n);
}
