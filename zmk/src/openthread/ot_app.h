/*
 * Copyright (c) 2026 Womier SK75 / Rainy 75 ZMK contributors
 * SPDX-License-Identifier: Apache-2.0
 *
 * OpenThread (Thread 1.3 MTD/SED) lifecycle, USB dataset provisioning & UDP transport.
 */

#ifndef ZMK_OT_APP_H_
#define ZMK_OT_APP_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ZMK_OT_MAX_DATASET_TLV_LEN 254u

struct zmk_ot_status {
	bool attached;
	bool has_dataset;
	uint8_t role;     /* otDeviceRole: 0=disabled, 1=detached, 2=child, 3=router, 4=leader */
	uint16_t rloc16;
	uint16_t pan_id;
	uint8_t channel;
	uint32_t tx_cnt;
	uint32_t tx_err;
};

void zmk_ot_get_status(struct zmk_ot_status *out);

/* Provision an Active Operational Dataset TLV blob (from Home Assistant Thread settings),
 * persist it in OpenThread NVS settings, and start IPv6 + Thread immediately. */
int zmk_ot_set_dataset(const uint8_t *tlvs, size_t len);

/* Enable or disable Thread interface at runtime */
int zmk_ot_set_enabled(bool enable);

/* Toggle Thread <-> BLE radio mode asynchronously (safe from key behavior) */
bool zmk_ot_is_enabled(void);
void zmk_ot_toggle_async(void);

/* Erase stored Thread dataset and stop Thread */
int zmk_ot_clear_dataset(void);

/* Send a compact binary event payload to the configured IPv6 destination
 * (default Thread mesh-local multicast ff03::1) on UDP port 45541. */
int zmk_ot_send_multicast(const uint8_t *payload, size_t len);

/* Set destination IPv6 address (multicast like "ff03::1" or HA host unicast IPv6). */
int zmk_ot_set_dst_ip(const char *ip6_str);
const char *zmk_ot_get_dst_ip(void);

#endif /* ZMK_OT_APP_H_ */
