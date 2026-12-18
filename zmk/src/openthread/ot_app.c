/*
 * Copyright (c) 2026 Womier SK75 / Rainy 75 ZMK contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include "ot_app.h"
#include "matter_model.h"

#include <errno.h>
#include <string.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/net/openthread.h>
#include <openthread/dataset.h>
#include <openthread/instance.h>
#include <openthread/ip6.h>
#include <openthread/link.h>
#include <openthread/thread.h>
#include <openthread/udp.h>

LOG_MODULE_REGISTER(zmk_ot, LOG_LEVEL_INF);

#if IS_ENABLED(CONFIG_BT)
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#endif
#if IS_ENABLED(CONFIG_RAINY75_RF_24G)
#include "../rf_24g/zmk_24g.h"
#endif
#if IS_ENABLED(CONFIG_RAINY_RGB)
#include "../rainy_rgb/overlay.h"
#endif

#if IS_ENABLED(CONFIG_BT_HCI_B91_CTLR_OPEN) && IS_ENABLED(CONFIG_IEEE802154_TELINK_B91)
#include "../../drivers/bluetooth/openll/ll_radio.h"
#include "../../drivers/bluetooth/openll/ll_conn.h"
extern void ieee802154_b91_radio_acquire(void);
extern void ieee802154_b91_radio_release(void);
extern bool ieee802154_b91_radio_is_active(void);
extern void ieee802154_b91_get_diag(uint32_t out[10], uint8_t slots[4][4]);

static struct k_work_delayable g_ot_diag_work;

static void ot_disconnect_ble_cb(struct bt_conn *conn, void *data)
{
	bool *had_conn = (bool *)data;

	if (had_conn) {
		*had_conn = true;
	}
	(void)bt_conn_disconnect(conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
}

static void ot_quiesce_ble_host(void)
{
#if IS_ENABLED(CONFIG_BT)
	bool had_conn = false;

	bt_conn_foreach(BT_CONN_TYPE_LE, ot_disconnect_ble_cb, &had_conn);
	if (had_conn) {
		for (int i = 0; i < 10 && ll_conn_count() > 0u; i++) {
			k_msleep(10);
		}
	}
#endif
}

static void ot_diag_work_fn(struct k_work *work)
{
	ARG_UNUSED(work);
	if (!ieee802154_b91_radio_is_active()) {
		return;
	}
	uint32_t d[10];
	uint8_t s[4][4];
	ieee802154_b91_get_diag(d, s);
	LOG_DBG("OT radio: isr=%u rx=%u tx=%u ok=%u crc=%u wptr=%u",
		d[0], d[1], d[2], d[3], d[4], d[9]);
	k_work_reschedule(&g_ot_diag_work, K_SECONDS(10));
}

static void ot_radio_acquire(void)
{
	if (!ieee802154_b91_radio_is_active()) {
#if IS_ENABLED(CONFIG_RAINY75_RF_24G)
		if (rf24g_is_enabled()) {
			(void)rf24g_set_enabled(false);
		}
#endif
		ot_quiesce_ble_host();
		ll_radio_pause();
		ieee802154_b91_radio_acquire();
		k_work_reschedule(&g_ot_diag_work, K_SECONDS(10));
	}
}

static void ot_radio_release(void)
{
	if (ieee802154_b91_radio_is_active()) {
		k_work_cancel_delayable(&g_ot_diag_work);
		ieee802154_b91_radio_release();
		ll_radio_resume();
	}
}
#else
static inline void ot_radio_acquire(void) {}
static inline void ot_radio_release(void) {}
#endif

#define ZMK_OT_EVENT_PORT 45541u

static struct zmk_ot_status g_status;
static char g_dst_ip[46] = "ff03::1";
static bool g_ot_enabled;
static struct k_work g_ot_toggle_work;

static void ot_toggle_work_fn(struct k_work *work)
{
	ARG_UNUSED(work);
	bool next = !g_ot_enabled;

	LOG_INF("Key shortcut: %s Thread radio", next ? "starting" : "stopping");
	(void)zmk_ot_set_enabled(next);
}

bool zmk_ot_is_enabled(void)
{
	return g_ot_enabled;
}

void zmk_ot_toggle_async(void)
{
	k_work_submit(&g_ot_toggle_work);
}

int zmk_ot_set_dst_ip(const char *ip6_str)
{
	otIp6Address tmp;

	if (!ip6_str || !ip6_str[0] || strlen(ip6_str) >= sizeof(g_dst_ip)) {
		return -EINVAL;
	}
	if (otIp6AddressFromString(ip6_str, &tmp) != OT_ERROR_NONE) {
		return -EINVAL;
	}
	strncpy(g_dst_ip, ip6_str, sizeof(g_dst_ip) - 1u);
	g_dst_ip[sizeof(g_dst_ip) - 1u] = '\0';
	LOG_INF("Thread UDP target set to [%s]:%u", g_dst_ip, (unsigned)ZMK_OT_EVENT_PORT);
	return 0;
}

const char *zmk_ot_get_dst_ip(void)
{
	return g_dst_ip;
}

static void update_ot_led(void)
{
#if IS_ENABLED(CONFIG_RAINY_RGB)
	if (!g_ot_enabled) {
		rrgb_overlay_set_ot(RRGB_OT_OFF);
	} else if (g_status.attached) {
		rrgb_overlay_set_ot(RRGB_OT_ATTACHED);
	} else {
		rrgb_overlay_set_ot(RRGB_OT_JOINING);
	}
#endif
}

static void refresh_status_locked(otInstance *inst)
{
	otDeviceRole role = otThreadGetDeviceRole(inst);

	g_status.role = (uint8_t)role;
	g_status.attached = (role >= OT_DEVICE_ROLE_CHILD);
	g_status.has_dataset = otDatasetIsCommissioned(inst);
	g_status.rloc16 = otThreadGetRloc16(inst);
	g_status.pan_id = otLinkGetPanId(inst);
	g_status.channel = otLinkGetChannel(inst);
	update_ot_led();
}

static void ot_state_changed_cb(otChangedFlags flags, struct openthread_context *ctx, void *user_data)
{
	ARG_UNUSED(user_data);
	if (!ctx || !ctx->instance) {
		return;
	}
	if (flags & (OT_CHANGED_THREAD_ROLE | OT_CHANGED_THREAD_RLOC_ADDED |
		     OT_CHANGED_THREAD_CHANNEL | OT_CHANGED_THREAD_PANID |
		     OT_CHANGED_ACTIVE_DATASET)) {
		refresh_status_locked(ctx->instance);
		LOG_INF("Thread state: role=%u attached=%d ds=%d rloc16=0x%04x pan=0x%04x ch=%u",
			(unsigned)g_status.role, (int)g_status.attached, (int)g_status.has_dataset,
			(unsigned)g_status.rloc16, (unsigned)g_status.pan_id,
			(unsigned)g_status.channel);
	}
}

static struct openthread_state_changed_cb g_ot_cb = {
	.state_changed_cb = ot_state_changed_cb,
};

void zmk_ot_get_status(struct zmk_ot_status *out)
{
	struct openthread_context *ctx = openthread_get_default_context();

	if (ctx && ctx->instance) {
		openthread_api_mutex_lock(ctx);
		refresh_status_locked(ctx->instance);
		openthread_api_mutex_unlock(ctx);
	}
	if (out) {
		*out = g_status;
	}
}

int zmk_ot_set_dataset(const uint8_t *tlvs, size_t len)
{
	if (!tlvs || len == 0u || len > ZMK_OT_MAX_DATASET_TLV_LEN) {
		return -EINVAL;
	}
	struct openthread_context *ctx = openthread_get_default_context();
	if (!ctx || !ctx->instance) {
		return -ENODEV;
	}

	otOperationalDatasetTlvs ds;
	memset(&ds, 0, sizeof(ds));
	memcpy(ds.mTlvs, tlvs, len);
	ds.mLength = (uint8_t)len;

	openthread_api_mutex_lock(ctx);
	otInstance *inst = ctx->instance;
	(void)otThreadSetEnabled(inst, false);
	otError err = otDatasetSetActiveTlvs(inst, &ds);
	if (err == OT_ERROR_NONE) {
		ot_radio_acquire();
		err = otIp6SetEnabled(inst, true);
	}
	if (err == OT_ERROR_NONE) {
		err = otThreadSetEnabled(inst, true);
	}
	if (err == OT_ERROR_NONE) {
		g_ot_enabled = true;
	} else {
		g_ot_enabled = false;
		ot_radio_release();
	}
	refresh_status_locked(inst);
	openthread_api_mutex_unlock(ctx);

	if (err != OT_ERROR_NONE) {
		LOG_ERR("otDatasetSetActiveTlvs/start failed: %d", (int)err);
		return -EINVAL;
	}
	LOG_INF("Provisioned Thread Active Dataset (%u B, ch=%u, pan=0x%04x)",
		(unsigned)len, (unsigned)g_status.channel, (unsigned)g_status.pan_id);
	return 0;
}

int zmk_ot_set_enabled(bool enable)
{
	struct openthread_context *ctx = openthread_get_default_context();
	if (!ctx || !ctx->instance) {
		return -ENODEV;
	}
	openthread_api_mutex_lock(ctx);
	otInstance *inst = ctx->instance;
	otError err;
	if (enable) {
		ot_radio_acquire();
		err = otIp6SetEnabled(inst, true);
		if (err == OT_ERROR_NONE) {
			err = otThreadSetEnabled(inst, true);
		}
		if (err == OT_ERROR_NONE) {
			g_ot_enabled = true;
		} else {
			g_ot_enabled = false;
			ot_radio_release();
		}
	} else {
		err = otThreadSetEnabled(inst, false);
		if (err == OT_ERROR_NONE) {
			err = otIp6SetEnabled(inst, false);
		}
		g_ot_enabled = false;
		ot_radio_release();
	}
	refresh_status_locked(inst);
	openthread_api_mutex_unlock(ctx);
	return err == OT_ERROR_NONE ? 0 : -EIO;
}

int zmk_ot_clear_dataset(void)
{
	struct openthread_context *ctx = openthread_get_default_context();
	if (!ctx || !ctx->instance) {
		return -ENODEV;
	}
	openthread_api_mutex_lock(ctx);
	otInstance *inst = ctx->instance;
	(void)otThreadSetEnabled(inst, false);
	(void)otIp6SetEnabled(inst, false);
	otInstanceErasePersistentInfo(inst);
	g_ot_enabled = false;
	ot_radio_release();
	refresh_status_locked(inst);
	openthread_api_mutex_unlock(ctx);
	LOG_INF("Cleared Thread persistent dataset");
	return 0;
}

int zmk_ot_send_multicast(const uint8_t *payload, size_t len)
{
	if (!payload || len == 0u) {
		return -EINVAL;
	}
	struct openthread_context *ctx = openthread_get_default_context();
	if (!ctx || !ctx->instance) {
		g_status.tx_err++;
		return -ENODEV;
	}
	openthread_api_mutex_lock(ctx);
	otInstance *inst = ctx->instance;
	refresh_status_locked(inst);
	if (!g_status.attached) {
		g_status.tx_err++;
		openthread_api_mutex_unlock(ctx);
		return -ENOTCONN;
	}
	otMessage *msg = otUdpNewMessage(inst, NULL);
	if (!msg) {
		g_status.tx_err++;
		openthread_api_mutex_unlock(ctx);
		return -ENOMEM;
	}
	otError err = otMessageAppend(msg, payload, (uint16_t)len);
	if (err == OT_ERROR_NONE) {
		otMessageInfo info;
		memset(&info, 0, sizeof(info));
		(void)otIp6AddressFromString(g_dst_ip, &info.mPeerAddr);
		info.mPeerPort = ZMK_OT_EVENT_PORT;
		otUdpSocket sock;
		memset(&sock, 0, sizeof(sock));
		if (otUdpOpen(inst, &sock, NULL, NULL) == OT_ERROR_NONE) {
			err = otUdpSend(inst, &sock, msg, &info);
			(void)otUdpClose(inst, &sock);
		} else {
			err = OT_ERROR_FAILED;
		}
	}
	if (err == OT_ERROR_NONE) {
		g_status.tx_cnt++;
	} else {
		g_status.tx_err++;
		otMessageFree(msg);
	}
	openthread_api_mutex_unlock(ctx);
	return err == OT_ERROR_NONE ? 0 : -EIO;
}

static int zmk_ot_app_init(void)
{
	struct openthread_context *ctx = openthread_get_default_context();

	k_work_init(&g_ot_toggle_work, ot_toggle_work_fn);
#if IS_ENABLED(CONFIG_BT_HCI_B91_CTLR_OPEN) && IS_ENABLED(CONFIG_IEEE802154_TELINK_B91)
	k_work_init_delayable(&g_ot_diag_work, ot_diag_work_fn);
#endif
	openthread_state_changed_cb_register(ctx, &g_ot_cb);
#if IS_ENABLED(CONFIG_ZMK_MATTER_MODEL)
	zmk_matter_model_init();
#endif
	if (ctx && ctx->instance) {
		openthread_api_mutex_lock(ctx);
		/* Keep boot in BLE mode until user explicitly starts Thread via Group 68
		 * (prevents boot-time radio takeover while testing). */
		refresh_status_locked(ctx->instance);
		openthread_api_mutex_unlock(ctx);
	}
	LOG_INF("ZMK OpenThread ready (ds=%d attached=%d)",
		(int)g_status.has_dataset, (int)g_status.attached);
	return 0;
}

SYS_INIT(zmk_ot_app_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
