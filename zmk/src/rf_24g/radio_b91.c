/*
 * Copyright (c) 2026 Womier SK75 / Rainy 75 ZMK contributors
 * SPDX-License-Identifier: Apache-2.0
 *
 * Telink B91 (TLSR9511) Private 2M (2 Mbps GFSK) hardware radio driver.
 *
 * Register recipe verified directly from SK75_V0104_ORIGINAL.bin:
 *   - ILM 0x02DA0..0x03002 (rf_24g_init: Private 2M modem + baseband + DMA)
 *   - XIP 0x20017630       (rf_mode_init: analog/modem calibration registers)
 *   - ILM 0x06788..0x068D8 (rf_24g_send_stx2rx: channel, 400 us RX wait, STX2RX)
 *   - ILM 0x03010..0x030A8 (2.4 GHz IRQ 15 handler: RX, TX, RX_TIMEOUT)
 */

#include "radio_b91.h"
#include "proto.h"

#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>

#include "types.h"
#include "rf.h"
#include "dma.h"
#include "sys.h"
#include "stimer.h"
#include "analog.h"

#define REG_U8(addr)  (*(volatile uint8_t *)(addr))
#define REG_U16(addr) (*(volatile uint16_t *)(addr))
#define REG_U32(addr) (*(volatile uint32_t *)(addr))

/* B91 DMA remap for DLM addresses < 0xA0000 (verified from ILM 0x0689C) */
static inline uint32_t b91_dma_addr(const void *ptr)
{
	uint32_t a = (uint32_t)(uintptr_t)ptr;
	if (a < 0x000A0000u) {
		a += 0xC0180000u;
	}
	return a;
}

/* Aligned DMA TX/RX buffers in DLM */
#define RF24G_RX_ENTRY_SIZE 128u
#define RF24G_RX_RING_N     4u

static uint8_t tx_dma_buf[RF24G_TX_BUF_SIZE] __aligned(16);
static uint8_t rx_dma_ring[RF24G_RX_RING_N][RF24G_RX_ENTRY_SIZE] __aligned(16);

static atomic_t radio_active = ATOMIC_INIT(0);
static rf24g_rx_cb_t g_rx_cb;
static rf24g_timeout_cb_t g_timeout_cb;

bool rf24g_radio_is_active(void)
{
	return atomic_get(&radio_active) != 0;
}

/* Exact Private 2M modem & baseband initialization (SK75_V0104 ILM 0x02DA0) */
static void b91_hw_init_private_2m(void)
{
	/* Stop any running FSM */
	rf_set_tx_rx_off_auto_mode();
	reg_rf_irq_mask = 0;
	rf_clr_irq_status(FLD_RF_IRQ_ALL);

	/* Common RF/analog calibration (XIP 0x20017630) */
	rf_mode_init();
	REG_U8(0x80140ed2) = 0x9Bu;
	REG_U8(0x80140ed3) = 0x19u;
	REG_U8(0x80140c7b) = 0x0Eu;
	REG_U8(0x80140e4a) = 0x0Eu;
	REG_U8(0x80140e4b) = 0x09u;
	REG_U8(0x80140e4e) = 0x09u;
	REG_U8(0x80140e4f) = 0x0Fu;
	REG_U8(0x80140e54) = 0x0Eu;
	REG_U8(0x80140e55) = 0x09u;
	REG_U8(0x80140e56) = 0x0Cu;
	REG_U8(0x80140e57) = 0x08u;
	REG_U8(0x80140e58) = 0x09u;
	REG_U8(0x80140e59) = 0x0Fu;
	REG_U8(0x80140c76) = 0x50u;
	REG_U8(0x80140c77) = 0x73u;
	REG_U8(0x8014083a) = 0x86u;
	REG_U8(0x8014083b) = 0x65u;
	analog_write_reg8(0x8Bu, 0x04u);

	/* Telink Private 2M (2 Mbps GFSK) modem & baseband (ILM 0x02DAC..0x02F30) */
	REG_U8(0x80140e3d) = 0x41u;
	REG_U8(0x80140e20) = 0x06u;
	REG_U8(0x80140e21) = 0x2Au;
	REG_U8(0x80140e22) = 0x43u;
	REG_U8(0x80140e23) = 0x26u;
	REG_U8(0x80140e3f) = 0x00u;

	REG_U8(0x80140c3f) = 0x00u;
	REG_U8(0x80140c20) = 0x84u;
	REG_U8(0x80140c22) = 0x01u;
	REG_U8(0x80140c4e) = 0x1Eu;
	REG_U8(0x80140c4d) = 0x01u;
	REG_U8(0x80140c21) = 0x00u;
	REG_U8(0x80140c23) = 0x00u;
	REG_U8(0x80140c26) = 0x00u;
	REG_U8(0x80140c2a) = 0x10u;
	REG_U8(0x80140c3d) = 0x00u;
	REG_U8(0x80140c2c) = 0x38u;
	REG_U8(0x80140c36) = 0xB7u;
	REG_U8(0x80140c37) = 0x0Eu;
	REG_U8(0x80140c38) = 0xC4u;
	REG_U8(0x80140c39) = 0x71u;
	REG_U8(0x80140c73) = 0x01u;
	REG_U8(0x80140c79) = 0x30u;
	REG_U8(0x80140c9a) = 0x00u;

	/* Sync/RSSI table */
	REG_U8(0x80140cc2) = 54u;
	REG_U8(0x80140cc3) = 72u;
	REG_U8(0x80140cc4) = 84u;
	REG_U8(0x80140cc5) = 98u;
	REG_U8(0x80140cc6) = 110u;
	REG_U8(0x80140cc7) = 121u;

	/* Baseband Private 2M framing: 4-byte preamble, 5-byte access code, CRC-16 */
	REG_U8(0x80140800) = 0x1Fu;
	REG_U8(0x80140801) = 0x00u;
	REG_U8(0x80140802) = 0x43u;
	REG_U8(0x80140803) = 0x44u; /* 4-byte preamble */
	REG_U8(0x80140804) = 0xEAu;
	REG_U8(0x80140805) = 0x05u; /* 5-byte access code */
	REG_U8(0x80140818) = 0x03u;
	REG_U8(0x80140819) = 0x0Cu;
	REG_U8(0x80140821) = 0xA1u;
	REG_U8(0x80140822) = 0x00u;
	REG_U8(0x80140c4c) = 0x4Du; /* 5-byte access code match threshold */

	/* TX power (max / +9 dBm range matching stock rf_24g_init) */
	rf_set_power_level_index(RF_POWER_P3p25dBm);

	/* DMA RX (4 x 128 B) and DMA TX */
	rf_set_rx_dma((unsigned char *)rx_dma_ring, RF24G_RX_RING_N - 1u, RF24G_RX_ENTRY_SIZE);
	rf_set_tx_dma(2u, RF24G_TX_BUF_SIZE);
	REG_U8(0x801004f5) = 0x40u; /* Reset RX DMA ring pointer */

	/* TX settle 112 us, RX settle 84 us (ILM 0x02FBC..0x02FD4) */
	REG_U8(0x80140a04) = 112u;
	REG_U8(0x80140a0c) = 84u;

	/* Enable RF IRQs: RX (bit 0) | TX (bit 1) | RX_TIMEOUT (bit 2) */
	rf_clr_irq_status(FLD_RF_IRQ_ALL);
	reg_rf_irq_mask = (uint16_t)(FLD_RF_IRQ_RX | FLD_RF_IRQ_TX | FLD_RF_IRQ_RX_TIMEOUT);
}

void rf24g_radio_enter(rf24g_rx_cb_t rx_cb, rf24g_timeout_cb_t timeout_cb)
{
	unsigned int key = irq_lock();

	g_rx_cb = rx_cb;
	g_timeout_cb = timeout_cb;
	atomic_set(&radio_active, 1);
	b91_hw_init_private_2m();

	irq_unlock(key);
}

void rf24g_radio_exit(void)
{
	unsigned int key = irq_lock();

	rf_set_tx_rx_off_auto_mode();
	reg_rf_irq_mask = 0;
	rf_clr_irq_status(FLD_RF_IRQ_ALL);
	atomic_set(&radio_active, 0);
	g_rx_cb = NULL;
	g_timeout_cb = NULL;

	irq_unlock(key);
}

void rf24g_radio_set_access_code(uint32_t ac_lo4, uint8_t ac_b4)
{
	/* Verified from XIP 0x20009998 & 0x2001127C */
	REG_U32(0x80140808) = ac_lo4;
	REG_U8(0x8014080c) = ac_b4;
	REG_U8(0x80140c25) |= 0x01u; /* Enable Pipe 0 */
}

void rf24g_radio_start_stx2rx(const uint8_t *tx_frame, size_t len, uint8_t chn_offset)
{
	if (!tx_frame || len == 0u || len > RF24G_TX_BUF_SIZE) {
		return;
	}

	memcpy(tx_dma_buf, tx_frame, len);

	/* Verified from ILM 0x06788..0x068D8 */
	REG_U8(0x80140a16) = 0x29u;
	REG_U8(0x80140828) = 0x80u;
	REG_U8(0x80140a02) = 0x45u;

	/* RX wait timeout = 400 us (low 12 bits of 0x80140a0a) */
	uint16_t rx_wait = REG_U16(0x80140a0a);
	rx_wait = (uint16_t)((rx_wait & 0xF000u) | 400u);
	REG_U16(0x80140a0a) = rx_wait;

	/* Set ISM channel (2400 + chn_offset MHz) */
	rf_set_chn((signed char)chn_offset);

	/* Program DMA TX source pointer and trigger STX2RX immediately */
	REG_U32(0x80100448) = b91_dma_addr(tx_dma_buf);
	REG_U32(0x80140a18) = stimer_get_tick() + 16u; /* +1 us */
	REG_U8(0x80140a16) |= 0x04u;
	REG_U8(0x80140a00) = 0x87u; /* FLD_RF_CMD_STX2RX */
	rf_clr_irq_status(FLD_RF_IRQ_ALL);
}

_attribute_ram_code_sec_noinline_ void rf24g_radio_isr(void)
{
	uint16_t st = reg_rf_irq_status;

	rf_clr_irq_status(FLD_RF_IRQ_ALL);

	if (st & FLD_RF_IRQ_RX) {
		/* Read DMA RX slot index and reset ring pointer (ILM 0x01B66) */
		uint8_t wptr = REG_U8(0x801004f5) & (RF24G_RX_RING_N - 1u);
		const uint8_t *pkt = rx_dma_ring[wptr];
		REG_U8(0x801004f5) = 0x40u;

		/* Hardware CRC check: status byte at pkt[(pkt[4] & 0x3F) + 14] bit 0 */
		uint8_t rf_len = pkt[4] & 0x3Fu;
		size_t total = (size_t)rf_len + 15u;
		if (total <= RF24G_RX_ENTRY_SIZE && (pkt[rf_len + 14u] & 0x01u) == 0u) {
			if (g_rx_cb) {
				g_rx_cb(pkt, total);
			}
		}
		return;
	}

	if (st & FLD_RF_IRQ_RX_TIMEOUT) {
		if (g_timeout_cb) {
			g_timeout_cb();
		}
	}
}
