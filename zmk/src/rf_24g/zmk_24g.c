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
#if IS_ENABLED(CONFIG_RAINY_RGB)
#include "rainy_rgb/engine.h"
#include "rainy_rgb/overlay.h"
#endif

LOG_MODULE_REGISTER(rf_24g, CONFIG_ZMK_LOG_LEVEL);

static struct rf24g_state g_state;
static bool g_enabled;
static uint32_t g_poll_ticks;
static enum zmk_transport g_saved_transport = ZMK_TRANSPORT_USB;

static uint8_t g_last_kbd_boot[8];
static uint16_t g_last_cons_usage;

static uint8_t g_last_rx_buf[64];
static size_t g_last_rx_len;
static atomic_t g_rx_pending = ATOMIC_INIT(0);
static atomic_t g_timeout_pending = ATOMIC_INIT(0);

static struct k_work_delayable rf24g_tick_work;
static struct k_work rf24g_rx_work;
static struct k_work rf24g_report_work;

/* Notify rainy_rgb overlay of 2.4 GHz mode / pairing / CapsLock LED state */
static void update_rgb_status(void)
{
#if IS_ENABLED(CONFIG_RAINY_RGB)
	uint8_t st = RRGB_RF24G_OFF;
	if (g_enabled) {
		st = (g_state.mode == RF24G_MODE_PAIRING) ?
		     RRGB_RF24G_PAIRING : RRGB_RF24G_ACTIVE;
	}
	rrgb_overlay_set_rf24g(st, rrgb_now());
#endif
}

static void update_rgb_caps(uint8_t hid_leds)
{
#if IS_ENABLED(CONFIG_RAINY_RGB)
	/* HID LED bitmask: bit 0 = NumLock, bit 1 = CapsLock, bit 2 = ScrollLock */
	rrgb_overlay_set_caps((hid_leds & 0x02u) != 0u);
#else
	ARG_UNUSED(hid_leds);
#endif
}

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

static void kick_tx_if_idle(bool allow_poll)
{
	if (!g_enabled || g_state.tx_in_flight) {
		return;
	}
	if (rf24g_prepare_tx(&g_state, allow_poll)) {
		apply_access_code();
		uint8_t chn = rf24g_channel_freq_offset(g_state.ch_idx);
		rf24g_radio_start_stx2rx(g_state.tx_buf, g_state.tx_len, chn);
	}
}

/* Sync current ZMK keyboard & consumer HID reports into the 2.4 GHz TX queue.
 * Runs from system workqueue (after hid_listener.c has updated ZMK's reports),
 * avoiding any link-order dependency with upstream ZMK. */
static void rf24g_sync_hid_reports(void)
{
	if (!g_enabled || g_state.mode != RF24G_MODE_NORMAL) {
		return;
	}

	bool queued = false;
	struct zmk_hid_keyboard_report *rpt = zmk_hid_get_keyboard_report();
	if (rpt) {
		uint8_t boot[8] = {0};
		boot[0] = rpt->body.modifiers;
		size_t n = sizeof(rpt->body.keys);
		if (n > 6u) {
			n = 6u;
		}
		memcpy(&boot[2], rpt->body.keys, n);
		if (memcmp(boot, g_last_kbd_boot, sizeof(boot)) != 0) {
			if (rf24g_enqueue(&g_state, RF24G_RPT_KEYBOARD, boot, 8u)) {
				memcpy(g_last_kbd_boot, boot, sizeof(boot));
				queued = true;
			}
		}
	}

	struct zmk_hid_consumer_report *crpt = zmk_hid_get_consumer_report();
	if (crpt) {
		uint16_t code = crpt->body.keys[0];
		if (code != g_last_cons_usage) {
			uint8_t cbuf[2] = {
				(uint8_t)(code & 0xFFu),
				(uint8_t)((code >> 8) & 0xFFu),
			};
			if (rf24g_enqueue(&g_state, RF24G_RPT_CONSUMER, cbuf, 2u)) {
				g_last_cons_usage = code;
				queued = true;
			}
		}
	}

	if (queued) {
		kick_tx_if_idle(false);
	}
}

static void rf24g_report_work_handler(struct k_work *work)
{
	ARG_UNUSED(work);
	rf24g_sync_hid_reports();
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
			update_rgb_status();
		} else if (changed && res.kind == RF24G_RX_SHORT_ACK) {
			LOG_DBG("2.4G HID LEDs=0x%02x", res.hid_leds);
			update_rgb_caps(res.hid_leds);
		}
		/* Immediately drain next queued report at 1000 Hz */
		kick_tx_if_idle(false);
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
	rf24g_sync_hid_reports();
	/* Keep-alive / LED poll every 100 ms when idle */
	bool allow_poll = (g_poll_ticks % 100u) == 0u;
	kick_tx_if_idle(allow_poll);

	k_work_reschedule(&rf24g_tick_work, K_MSEC(1));
}

int rf24g_set_enabled(bool enable)
{
	if (enable == g_enabled) {
		return 0;
	}

	if (enable) {
		LOG_INF("Switching radio to 2.4 GHz dongle mode (1000 Hz)");
		/* Save preferred transport and point ZMK away from USB while 2.4 GHz owns input */
		g_saved_transport = zmk_endpoint_get_preferred_transport();
		zmk_endpoint_set_preferred_transport(ZMK_TRANSPORT_BLE);
#if IS_ENABLED(CONFIG_BT_HCI_B91_CTLR_OPEN)
		ll_radio_flash_abort();
#endif
		/* If unpaired, automatically enter pairing mode */
		if (g_state.mode == RF24G_MODE_IDLE) {
			rf24g_start_pairing(&g_state, true);
		}
		memset(g_last_kbd_boot, 0, sizeof(g_last_kbd_boot));
		g_last_cons_usage = 0;
		g_enabled = true;
		g_poll_ticks = 0;
		rf24g_radio_enter(on_radio_rx_isr, on_radio_timeout_isr);
		apply_access_code();
		update_rgb_status();
		k_work_reschedule(&rf24g_tick_work, K_MSEC(1));
	} else {
		LOG_INF("Leaving 2.4 GHz mode, restoring BLE/USB");
		g_enabled = false;
		k_work_cancel_delayable(&rf24g_tick_work);
		rf24g_radio_exit();
#if IS_ENABLED(CONFIG_BT_HCI_B91_CTLR_OPEN)
		ll_radio_restore_after_24g();
#endif
		zmk_endpoint_set_preferred_transport(g_saved_transport);
		update_rgb_status();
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
		update_rgb_status();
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
			update_rgb_status();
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

/* Schedule immediate post-dispatch report sync on every keycode event */
static int rf24g_keycode_listener(const zmk_event_t *eh)
{
	ARG_UNUSED(eh);

	if (g_enabled && g_state.mode == RF24G_MODE_NORMAL) {
		k_work_submit(&rf24g_report_work);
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
	k_work_init(&rf24g_report_work, rf24g_report_work_handler);
	k_work_init_delayable(&rf24g_tick_work, rf24g_tick_handler);

	LOG_INF("2.4G RF module ready (dev_id=0x%08x)", g_state.device_id);
	return 0;
}

SYS_INIT(rf24g_sys_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
