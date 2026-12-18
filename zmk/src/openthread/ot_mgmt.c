/*
 * Copyright (c) 2026 Womier SK75 / Rainy 75 ZMK contributors
 * SPDX-License-Identifier: Apache-2.0
 *
 * mcumgr Group 68 (MGMT_GROUP_ID_PERUSER + 4): OpenThread USB provisioning & diagnostics
 *   0 read  status      {}                      -> {rc, attached, role, rloc16, pan_id, channel, has_dataset, tx_cnt, tx_err}
 *   1 write set_dataset {tlvs: <bytes>}         -> {rc, len}
 *   2 write control     {en?: bool, clear?: bool} -> {rc}
 *   3 write test_btn    {btn?: 1..12, evt?: 1..6} -> {rc}
 */

#include "ot_app.h"
#include "matter_model.h"

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/mgmt/mcumgr/mgmt/handlers.h>
#include <zephyr/mgmt/mcumgr/mgmt/mgmt.h>
#include <zephyr/mgmt/mcumgr/smp/smp.h>
#include <zcbor_decode.h>
#include <zcbor_encode.h>
#include <mgmt/mcumgr/util/zcbor_bulk.h>

LOG_MODULE_REGISTER(ot_mgmt, LOG_LEVEL_INF);

#define OT_MGMT_GROUP_ID    (MGMT_GROUP_ID_PERUSER + 4) /* 68 */
#define OT_MGMT_ID_STATUS   0
#define OT_MGMT_ID_SET_DS   1
#define OT_MGMT_ID_CONTROL  2
#define OT_MGMT_ID_TEST_BTN 3

static int ot_mgmt_status(struct smp_streamer *ctxt)
{
	zcbor_state_t *zse = ctxt->writer->zs;
	struct zmk_ot_status st;

	zmk_ot_get_status(&st);

	bool ok = zcbor_tstr_put_lit(zse, "rc") && zcbor_int32_put(zse, 0) &&
		  zcbor_tstr_put_lit(zse, "attached") && zcbor_bool_put(zse, st.attached) &&
		  zcbor_tstr_put_lit(zse, "has_dataset") && zcbor_bool_put(zse, st.has_dataset) &&
		  zcbor_tstr_put_lit(zse, "role") && zcbor_uint32_put(zse, st.role) &&
		  zcbor_tstr_put_lit(zse, "rloc16") && zcbor_uint32_put(zse, st.rloc16) &&
		  zcbor_tstr_put_lit(zse, "pan_id") && zcbor_uint32_put(zse, st.pan_id) &&
		  zcbor_tstr_put_lit(zse, "channel") && zcbor_uint32_put(zse, st.channel) &&
		  zcbor_tstr_put_lit(zse, "tx_cnt") && zcbor_uint32_put(zse, st.tx_cnt) &&
		  zcbor_tstr_put_lit(zse, "tx_err") && zcbor_uint32_put(zse, st.tx_err) &&
		  zcbor_tstr_put_lit(zse, "dst") && zcbor_tstr_put_term(zse, zmk_ot_get_dst_ip(), 46);
	return ok ? MGMT_ERR_EOK : MGMT_ERR_EMSGSIZE;
}

static int ot_mgmt_set_dataset(struct smp_streamer *ctxt)
{
	zcbor_state_t *zse = ctxt->writer->zs;
	zcbor_state_t *zsd = ctxt->reader->zs;
	struct zcbor_string tlvs = {0};
	size_t decoded;
	struct zcbor_map_decode_key_val map[] = {
		ZCBOR_MAP_DECODE_KEY_DECODER("tlvs", zcbor_bstr_decode, &tlvs),
	};

	if (zcbor_map_decode_bulk(zsd, map, ARRAY_SIZE(map), &decoded) != 0 ||
	    !zcbor_map_decode_bulk_key_found(map, ARRAY_SIZE(map), "tlvs")) {
		return MGMT_ERR_EINVAL;
	}
	int rc = zmk_ot_set_dataset(tlvs.value, tlvs.len);
	if (rc != 0) {
		return MGMT_ERR_EINVAL;
	}
	bool ok = zcbor_tstr_put_lit(zse, "rc") && zcbor_int32_put(zse, 0) &&
		  zcbor_tstr_put_lit(zse, "len") && zcbor_uint32_put(zse, (uint32_t)tlvs.len);
	return ok ? MGMT_ERR_EOK : MGMT_ERR_EMSGSIZE;
}

static int ot_mgmt_control(struct smp_streamer *ctxt)
{
	zcbor_state_t *zse = ctxt->writer->zs;
	zcbor_state_t *zsd = ctxt->reader->zs;
	bool en = false;
	bool clear = false;
	struct zcbor_string dst = {0};
	size_t decoded;
	struct zcbor_map_decode_key_val map[] = {
		ZCBOR_MAP_DECODE_KEY_DECODER("en", zcbor_bool_decode, &en),
		ZCBOR_MAP_DECODE_KEY_DECODER("clear", zcbor_bool_decode, &clear),
		ZCBOR_MAP_DECODE_KEY_DECODER("dst", zcbor_tstr_decode, &dst),
	};

	if (zcbor_map_decode_bulk(zsd, map, ARRAY_SIZE(map), &decoded) != 0) {
		return MGMT_ERR_EINVAL;
	}
	bool acted = false;
	if (zcbor_map_decode_bulk_key_found(map, ARRAY_SIZE(map), "dst")) {
		char buf[46];
		if (dst.len == 0u || dst.len >= sizeof(buf)) {
			return MGMT_ERR_EINVAL;
		}
		memcpy(buf, dst.value, dst.len);
		buf[dst.len] = '\0';
		if (zmk_ot_set_dst_ip(buf) != 0) {
			return MGMT_ERR_EINVAL;
		}
		acted = true;
	}
	if (zcbor_map_decode_bulk_key_found(map, ARRAY_SIZE(map), "clear") && clear) {
		(void)zmk_ot_clear_dataset();
		acted = true;
	} else if (zcbor_map_decode_bulk_key_found(map, ARRAY_SIZE(map), "en")) {
		(void)zmk_ot_set_enabled(en);
		acted = true;
	}
	if (!acted) {
		return MGMT_ERR_EINVAL;
	}
	bool ok = zcbor_tstr_put_lit(zse, "rc") && zcbor_int32_put(zse, 0);
	return ok ? MGMT_ERR_EOK : MGMT_ERR_EMSGSIZE;
}

static int ot_mgmt_test_btn(struct smp_streamer *ctxt)
{
	zcbor_state_t *zse = ctxt->writer->zs;
	zcbor_state_t *zsd = ctxt->reader->zs;
	uint32_t btn = 1u;
	uint32_t evt = MATTER_SW_EVT_SHORT_RELEASE;
	size_t decoded;
	struct zcbor_map_decode_key_val map[] = {
		ZCBOR_MAP_DECODE_KEY_DECODER("btn", zcbor_uint32_decode, &btn),
		ZCBOR_MAP_DECODE_KEY_DECODER("evt", zcbor_uint32_decode, &evt),
	};

	if (zcbor_map_decode_bulk(zsd, map, ARRAY_SIZE(map), &decoded) != 0) {
		return MGMT_ERR_EINVAL;
	}
	if (btn < 1u || btn > 12u || evt > MATTER_SW_EVT_MULTI_PRESS_COMPLETE) {
		return MGMT_ERR_EINVAL;
	}
	int rc = zmk_matter_emit_switch_event((uint8_t)btn, (enum matter_switch_event)evt, 1u);
	bool ok = zcbor_tstr_put_lit(zse, "rc") && zcbor_int32_put(zse, rc == 0 ? 0 : rc);
	return ok ? MGMT_ERR_EOK : MGMT_ERR_EMSGSIZE;
}

static const struct mgmt_handler ot_mgmt_handlers[] = {
	[OT_MGMT_ID_STATUS] = {.mh_read = ot_mgmt_status, .mh_write = NULL},
	[OT_MGMT_ID_SET_DS] = {.mh_read = NULL, .mh_write = ot_mgmt_set_dataset},
	[OT_MGMT_ID_CONTROL] = {.mh_read = NULL, .mh_write = ot_mgmt_control},
	[OT_MGMT_ID_TEST_BTN] = {.mh_read = NULL, .mh_write = ot_mgmt_test_btn},
};

static struct mgmt_group ot_mgmt_group = {
	.mg_handlers = ot_mgmt_handlers,
	.mg_handlers_count = ARRAY_SIZE(ot_mgmt_handlers),
	.mg_group_id = OT_MGMT_GROUP_ID,
};

static void ot_mgmt_register(void)
{
	mgmt_register_group(&ot_mgmt_group);
	LOG_INF("ot_mgmt registered (group %d)", OT_MGMT_GROUP_ID);
}

MCUMGR_HANDLER_DEFINE(ot_mgmt, ot_mgmt_register);
