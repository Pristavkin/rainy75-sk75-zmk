/*
 * Copyright (c) 2026 Womier SK75 / Rainy 75 ZMK contributors
 * SPDX-License-Identifier: Apache-2.0
 *
 * Matter 1.3 Data Model Foundation for ZMK Keyboards:
 *   - Endpoint 0 (Root Node 0x0016): Basic Info (0x0028), Power Source (0x002F)
 *   - Endpoint 1 (Generic Switch 0x000F): Switch Cluster (0x003B)
 *   - Endpoint 2 (Extended Color Light 0x010D): On/Off (0x0006), Level (0x0008), Color (0x0300)
 */

#ifndef ZMK_MATTER_MODEL_H_
#define ZMK_MATTER_MODEL_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Matter 1.3 Device Types */
#define MATTER_DEVTYPE_ROOT_NODE            0x0016u
#define MATTER_DEVTYPE_GENERIC_SWITCH       0x000Fu
#define MATTER_DEVTYPE_EXTENDED_COLOR_LIGHT 0x010Du

/* Matter 1.3 Standard Cluster IDs */
#define MATTER_CLUSTER_ON_OFF               0x0006u
#define MATTER_CLUSTER_LEVEL_CONTROL        0x0008u
#define MATTER_CLUSTER_BASIC_INFORMATION    0x0028u
#define MATTER_CLUSTER_POWER_SOURCE         0x002Fu
#define MATTER_CLUSTER_SWITCH               0x003Bu
#define MATTER_CLUSTER_COLOR_CONTROL        0x0300u

/* Matter Switch Cluster (0x003B) Event IDs */
enum matter_switch_event {
	MATTER_SW_EVT_SWITCH_LATCHED       = 0x00u,
	MATTER_SW_EVT_INITIAL_PRESS        = 0x01u,
	MATTER_SW_EVT_LONG_PRESS           = 0x02u,
	MATTER_SW_EVT_SHORT_RELEASE        = 0x03u,
	MATTER_SW_EVT_LONG_RELEASE         = 0x04u,
	MATTER_SW_EVT_MULTI_PRESS_ONGOING  = 0x05u,
	MATTER_SW_EVT_MULTI_PRESS_COMPLETE = 0x06u,
};

struct matter_endpoint_desc {
	uint16_t endpoint_id;
	uint16_t device_type;
	const uint16_t *clusters;
	uint8_t cluster_count;
};

void zmk_matter_model_init(void);
uint8_t zmk_matter_endpoint_count(void);
const struct matter_endpoint_desc *zmk_matter_endpoint_get(uint8_t idx);

/* Emit a Matter Switch Cluster (0x003B) event over OpenThread UDP transport */
int zmk_matter_emit_switch_event(uint8_t position, enum matter_switch_event evt, uint8_t count);

/* Encode a compact Matter-style event frame (endpoint, cluster, event, payload) */
size_t zmk_matter_encode_event(uint8_t *buf, size_t max_len, uint16_t endpoint,
			       uint16_t cluster, uint8_t event_id,
			       uint8_t arg0, uint8_t arg1);

#endif /* ZMK_MATTER_MODEL_H_ */
