/*
 * Copyright (c) 2026 Womier SK75 / Rainy 75 ZMK contributors
 * SPDX-License-Identifier: Apache-2.0
 *
 * Telink B91 (TLSR9511) Private 2M (2 Mbps GFSK) hardware radio driver
 * for the Evision / SK75 / Rainy 75 2.4 GHz USB dongle.
 */

#ifndef RAINY75_RF24G_RADIO_B91_H_
#define RAINY75_RF24G_RADIO_B91_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef void (*rf24g_rx_cb_t)(const uint8_t *rx_pkt, size_t len);
typedef void (*rf24g_timeout_cb_t)(void);

/* True while the 2.4 GHz driver owns B91 RF IRQ 15 (checked by openll rf_isr) */
bool rf24g_radio_is_active(void);

/* RAM-resident RF IRQ 15 handler when 2.4 GHz mode is active */
void rf24g_radio_isr(void);

/* Configure B91 RF baseband/modem/DMA into Telink Private 2M mode and take RF IRQ */
void rf24g_radio_enter(rf24g_rx_cb_t rx_cb, rf24g_timeout_cb_t timeout_cb);

/* Stop Private 2M radio and release RF IRQ back to BLE (openll) */
void rf24g_radio_exit(void);

/* Program 5-byte Pipe 0 Access Code */
void rf24g_radio_set_access_code(uint32_t ac_lo4, uint8_t ac_b4);

/* Trigger immediate STX2RX on channel offset (2400 + chn_offset MHz) */
void rf24g_radio_start_stx2rx(const uint8_t *tx_frame, size_t len, uint8_t chn_offset);

#endif /* RAINY75_RF24G_RADIO_B91_H_ */
