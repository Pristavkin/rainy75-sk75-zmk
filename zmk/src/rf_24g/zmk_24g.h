/*
 * Copyright (c) 2026 Womier SK75 / Rainy 75 ZMK contributors
 * SPDX-License-Identifier: Apache-2.0
 *
 * ZMK 2.4 GHz wireless transport (1000 Hz / Evision dongle 320F:5088).
 */

#ifndef RAINY75_RF24G_ZMK_24G_H_
#define RAINY75_RF24G_ZMK_24G_H_

#include <stdbool.h>
#include <stdint.h>

/* Enable or disable 2.4 GHz dongle mode (pauses/restores BLE radio cleanly) */
int rf24g_set_enabled(bool enable);
bool rf24g_is_enabled(void);

/* Cycle active output across configured transports: USB -> 2.4 GHz -> BLE -> USB.
 * Used by &out OUT_TOG (Fn+Home). */
int rf24g_cycle_output(void);

/* Start pairing with an Evision 2.4 GHz dongle (access code 0x4A5B6C71:55) */
int rf24g_begin_pairing(void);

/* Calibrated Telink B91 TX power levels (mapped to hal_telink RF_POWER_INDEX_*) */
enum rf24g_tx_power {
	RF24G_TX_PWR_0DBM = 0, /* 0.0 dBm */
	RF24G_TX_PWR_3DBM = 1, /* +3.25 dBm */
	RF24G_TX_PWR_6DBM = 2, /* +5.68 dBm */
	RF24G_TX_PWR_9DBM = 3, /* +9.11 dBm (default) */
};

/* Manually set/override a known 32-bit pair_id (e.g. dumped from stock 0x0FB000) */
int rf24g_set_pair_id(uint32_t pair_id);
uint32_t rf24g_get_pair_id(void);
uint8_t rf24g_get_hid_leds(void);

/* Last valid dongle ACK RSSI in dBm (-127..-1, or 0 if inactive / no RX yet) */
int8_t rf24g_get_rssi_dbm(void);

/* Runtime TX power level (enum rf24g_tx_power, default RF24G_TX_PWR_9DBM) */
void rf24g_set_tx_power(uint8_t level);
uint8_t rf24g_get_tx_power(void);

#endif /* RAINY75_RF24G_ZMK_24G_H_ */
