/*
 * Copyright (c) 2026 Womier SK75 / Rainy 75 ZMK contributors
 * SPDX-License-Identifier: Apache-2.0
 *
 * ZMK integration for the Evision / SK75 / Rainy 75 2.4 GHz USB dongle
 * (1000 Hz polling, zero proprietary blobs, zero patches to upstream zmk-src).
 */

#include "zmk_24g.h"
#include "proto.h"
#include "radio_b91.h"

#include <string.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/settings/settings.h>

#include <zmk/event_manager.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/hid.h>
#include <zmk/endpoints.h>

#include "b91_mac.h"
#if IS_ENABLED(CONFIG_BT_HCI_B91_CTLR_OPEN)
#include "ll_radio.h"
#endif

LOG_MODULE_REGISTER(rf_24g, CONFIG_ZMK_LOG_LEVEL);

static struct rf24g_state g_state;
static bool g_enabled;
static uint32_t g_poll_ticks;
static uint8_t g_last_rx_buf[64];
static size_t g_last_rx_len;
static atomic_t g_rx_pending = ATOMIC_INIT(0);
static atomic_t g_timeout_pending = ATOMIC_INIT(0);

static struct k_work_delayable rf24g_tick_work;
static struct k_work rf24g_rx_work;

/* Persist 32-bit pair_id in Zephyr NVS settings ("rf24g/pair_id") */
static int rf24g_settings_set(const char *name, size_t len,
			      settings_read_cb read_cb, void *cb_arg)
{
	if (strcmp(name, "pair_id") == 0 && len == sizeof(uint32_t)) {
		uint32_t id = 0;
		int rc = read_cb(cb_arg, &id, sizeof(id));
		if (rc == sizeof(id)) {
			g_state.pair_id = id;
			if (id != 0u && id != 0xFFFFFFFFu && g_state.mode == RF24G_MODE_IDLE) {
				g_state.mode = RF24G_MODE_NORMAL;
			}
			LOG_INF("Loaded 2.4G pair_id=0x%08x", id);
			return 0;
		}
		return rc < 0 ? rc : -EIO;
	}
	return -ENOENT;
}

SETTINGS_STATIC_HANDLER_DEFINE(rf24g, "rf24g", NULL, rf24g_settings_set, NULL, NULL);

static void apply_access_code(void)
{
	if (g_state.mode == RF24G_MODE_PAIRING) {
		rf24g_radio_set_access_code(RF24G_PAIR_AC_LO4, RF24G_PAIR_AC_B4);
	} else {
		uint32_t lo4 = 0;
		uint8_t b4 = 0;
		rf24g_access_code_normal(g_state.pair_id, &lo4, &b4);
		rf24g_radio_set_access_code(lo4, b4);
	}
}

/* ISR callbacks from radio_b91.c — copy and defer heavy work to system workq */
static void on_radio_rx_isr(const uint8_t *rx_pkt, size_t len)
{
	size_t n = len > sizeof(g_last_rx_buf) ? sizeof(g_last_rx_buf) : len;
	memcpy(g_last_rx_buf, rx_pkt, n);
	g_last_rx_len = n;
	atomic_set(&g_rx_pending, 1);
	k_work_submit(&rf24g_rx_work);
}

static void on_radio_timeout_isr(void)
{
	atomic_set(&g_timeout_pending, 1);
	k_work_submit(&rf24g_rx_work);
}

static void rf24g_rx_work_handler(struct k_work *work)
{
	ARG_UNUSED(work);

	if (atomic_cas(&g_rx_pending, 1, 0)) {
		struct rf24g_rx_result res;
		bool changed = rf24g_on_rx(&g_state, g_last_rx_buf, g_last_rx_len, &res);
		if (changed && res.kind == RF24G_RX_PAIR_ACK) {
			LOG_INF("2.4G paired! pair_id=0x%08x", res.pair_id);
			settings_save_one("rf24g/pair_id", &res.pair_id, sizeof(res.pair_id));
			apply_access_code();
		} else if (changed && res.kind == RF24G_RX_SHORT_ACK) {
			LOG_DBG("2.4G HID LEDs=0x%02x", res.hid_leds);
		}
	}

	if (atomic_cas(&g_timeout_pending, 1, 0)) {
		rf24g_on_timeout(&g_state);
	}
}

/* 1 ms (1000 Hz) pacing loop while 2.4 GHz transport is active */
static void rf24g_tick_handler(struct k_work *work)
{
	ARG_UNUSED(work);

	if (!g_enabled) {
		return;
	}

	g_poll_ticks++;
	/* Keep-alive / LED poll every 100 ms when idle */
	bool allow_poll = (g_poll_ticks % 100u) == 0u;

	if (!g_state.tx_in_flight && rf24g_prepare_tx(&g_state, allow_poll)) {
		apply_access_code();
		uint8_t chn = rf24g_channel_freq_offset(g_state.ch_idx);
		rf24g_radio_start_stx2rx(g_state.tx_buf, g_state.tx_len, chn);
	}

	k_work_reschedule(&rf24g_tick_work, K_MSEC(1));
}

int rf24g_set_enabled(bool enable)
{
	if (enable == g_enabled) {
		return 0;
	}

	if (enable) {
		LOG_INF("Switching radio to 2.4 GHz dongle mode (1000 Hz)");
#if IS_ENABLED(CONFIG_BT_HCI_B91_CTLR_OPEN)
		ll_radio_flash_abort();
#endif
		g_enabled = true;
		g_poll_ticks = 0;
		rf24g_radio_enter(on_radio_rx_isr, on_radio_timeout_isr);
		apply_access_code();
		k_work_reschedule(&rf24g_tick_work, K_MSEC(1));
	} else {
		LOG_INF("Leaving 2.4 GHz mode, restoring BLE radio");
		g_enabled = false;
		k_work_cancel_delayable(&rf24g_tick_work);
		rf24g_radio_exit();
#if IS_ENABLED(CONFIG_BT_HCI_B91_CTLR_OPEN)
		ll_radio_restore_after_24g();
#endif
	}
	return 0;
}

bool rf24g_is_enabled(void)
{
	return g_enabled;
}

int rf24g_begin_pairing(void)
{
	rf24g_start_pairing(&g_state, true);
	if (!g_enabled) {
		rf24g_set_enabled(true);
	} else {
		apply_access_code();
	}
	LOG_INF("2.4G pairing started (dev_id=0x%08x)", g_state.device_id);
	return 0;
}

int rf24g_set_pair_id(uint32_t pair_id)
{
	g_state.pair_id = pair_id;
	if (pair_id != 0u && pair_id != 0xFFFFFFFFu) {
		g_state.mode = RF24G_MODE_NORMAL;
		settings_save_one("rf24g/pair_id", &pair_id, sizeof(pair_id));
		if (g_enabled) {
			apply_access_code();
		}
	}
	return 0;
}

uint32_t rf24g_get_pair_id(void)
{
	return g_state.pair_id;
}

uint8_t rf24g_get_hid_leds(void)
{
	return g_state.hid_leds;
}

/* Capture live ZMK keyboard / consumer HID reports when 2.4 GHz is active */
static int rf24g_keycode_listener(const zmk_event_t *eh)
{
	if (!g_enabled || g_state.mode != RF24G_MODE_NORMAL) {
		return ZMK_EV_EVENT_BUBBLE;
	}

	const struct zmk_keycode_state_changed *ev = as_zmk_keycode_state_changed(eh);
	if (!ev) {
		return ZMK_EV_EVENT_BUBBLE;
	}

	if (ev->usage_page == HID_USAGE_KEY) {
		struct zmk_hid_keyboard_report *rpt = zmk_hid_get_keyboard_report();
		if (rpt) {
			uint8_t boot[8] = {0};
			boot[0] = rpt->body.modifiers;
			/* Copy up to 6 active keycodes for 6KRO boot report (0x24) */
			size_t n = sizeof(rpt->body.keys);
			if (n > 6u) {
				n = 6u;
			}
			memcpy(&boot[2], rpt->body.keys, n);
			rf24g_enqueue(&g_state, RF24G_RPT_KEYBOARD, boot, 8u);
		}
	} else if (ev->usage_page == HID_USAGE_CONSUMER) {
		struct zmk_hid_consumer_report *crpt = zmk_hid_get_consumer_report();
		if (crpt) {
			uint8_t cbuf[2];
			uint16_t code = crpt->body.keys[0];
			cbuf[0] = (uint8_t)(code & 0xFFu);
			cbuf[1] = (uint8_t)((code >> 8) & 0xFFu);
			rf24g_enqueue(&g_state, RF24G_RPT_CONSUMER, cbuf, 2u);
		}
	}

	return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(rf_24g, rf24g_keycode_listener);
ZMK_SUBSCRIPTION(rf_24g, zmk_keycode_state_changed);

static int rf24g_sys_init(void)
{
	/* Derive device_id from B91 hardware MAC flash sector 0xFF000 (XIP 0x20004500) */
	uint8_t mac_pub[6] = {0};
	uint8_t mac_rnd[6] = {0};
	b91_mac_init(B91_MAC_FLASH_ADDR, NULL, mac_pub, mac_rnd);
	uint32_t dev_id = ((uint32_t)mac_pub[0]) |
			  ((uint32_t)mac_pub[1] << 8) |
			  ((uint32_t)mac_pub[2] << 16) |
			  0x02000000u;

	rf24g_state_init(&g_state, dev_id, 0u);
	k_work_init(&rf24g_rx_work, rf24g_rx_work_handler);
	k_work_init_delayable(&rf24g_tick_work, rf24g_tick_handler);

	LOG_INF("2.4G RF module ready (dev_id=0x%08x)", g_state.device_id);
	return 0;
}

SYS_INIT(rf24g_sys_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
