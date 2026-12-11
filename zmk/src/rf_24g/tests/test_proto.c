/*
 * Host unit tests for the Evision / SK75 / Rainy 75 2.4 GHz protocol core.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../proto.h"

static int fails = 0;

#define CHECK(cond) do { \
	if (!(cond)) { \
		fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
		fails++; \
	} \
} while (0)

static void test_crc16_modbus(void)
{
	/* Standard CRC-16/MODBUS check vector: "123456789" -> 0x4B37 */
	const uint8_t vec[] = "123456789";
	CHECK(rf24g_crc16(vec, 9u) == 0x4B37u);

	/* Empty buffer stays 0xFFFF */
	CHECK(rf24g_crc16(vec, 0u) == 0xFFFFu);
}

static void test_channels_and_hopping(void)
{
	static const uint8_t expected[16] = {
		5, 9, 13, 17, 22, 26, 30, 35,
		40, 45, 50, 55, 60, 65, 70, 76
	};
	for (uint8_t i = 0; i < 16; i++) {
		CHECK(rf24g_channel_freq_offset(i) == expected[i]);
	}

	/* +4 mod 16 visits 0 -> 4 -> 8 -> 12 -> 0 */
	uint8_t ch = 0;
	ch = rf24g_hop_channel(ch); CHECK(ch == 4);
	ch = rf24g_hop_channel(ch); CHECK(ch == 8);
	ch = rf24g_hop_channel(ch); CHECK(ch == 12);
	ch = rf24g_hop_channel(ch); CHECK(ch == 0);

	/* Offset 3 visits 3 -> 7 -> 11 -> 15 -> 3 */
	CHECK(rf24g_hop_channel(15) == 3);
}

static void test_access_codes(void)
{
	uint32_t lo4 = 0;
	uint8_t b4 = 0;

	/* XIP 0x20009998: (pair_id & 0xFFFFFF00) | 0x77, and pair_id & 0xFF */
	rf24g_access_code_normal(0x123456ABu, &lo4, &b4);
	CHECK(lo4 == 0x12345677u);
	CHECK(b4 == 0xABu);
}

static void test_pair_req_matches_stock_ram(void)
{
	uint8_t buf[RF24G_TX_BUF_SIZE];
	size_t n = rf24g_build_pair_req(buf, 0x00000000u, false);

	/* Compare byte-for-byte with SK75_V0104_ORIGINAL.bin RAM 0x807D8..0x807E8 */
	static const uint8_t stock_pair[17] = {
		0x07, 0x00, 0x40, 0x00, /* DMA header 0x00400007 */
		0x18, 0x02,             /* RF len=24, hdr=0x02 */
		0x57, 0x80, 0x02,       /* Magic 0x57, subcmd 0x80, type 0x02 */
		0x00, 0x00, 0x00, 0x00, /* device_id */
		0x0C, 0x0C, 0x0C, 0x0C  /* Pairing signature */
	};
	CHECK(n == RF24G_PAIR_FRAME_LEN);
	CHECK(memcmp(buf, stock_pair, sizeof(stock_pair)) == 0);

	/* Active pair request (Fn+F4 long press) sets buf[7] = 0x10 and embeds dev_id */
	n = rf24g_build_pair_req(buf, 0x02AABBCCu, true);
	CHECK(n == RF24G_PAIR_FRAME_LEN);
	CHECK(buf[7] == 0x10u);
	CHECK(buf[9] == 0xCCu && buf[10] == 0xBBu && buf[11] == 0xAAu && buf[12] == 0x02u);
	CHECK(buf[13] == 0x0Cu && buf[16] == 0x0Cu);
}

static void test_short_hid_triple_fec(void)
{
	uint8_t buf[RF24G_TX_BUF_SIZE];
	uint8_t kbd[8] = {0x02, 0x00, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00}; /* Shift+A */

	size_t n = rf24g_build_short_hid(buf, 0x42u, 0xBEEFu, RF24G_RPT_KEYBOARD, kbd, 8u);
	CHECK(n == RF24G_DATA_FRAME_LEN);
	/* DMA header 0x0080000D + RF header 0x31 0x06 */
	CHECK(buf[0] == 0x0Du && buf[1] == 0x00u && buf[2] == 0x80u && buf[3] == 0x00u);
	CHECK(buf[4] == 0x31u && buf[5] == 0x06u);

	/* Sub-packet fields */
	CHECK(buf[6] == RF24G_FRAME_SHORT_HID);
	CHECK(buf[7] == 0x42u);
	CHECK(buf[8] == 0xEFu && buf[9] == 0xBEu);
	CHECK(buf[10] == RF24G_RPT_KEYBOARD);
	CHECK(buf[11] == 8u);
	CHECK(memcmp(&buf[12], kbd, 8u) == 0);

	/* CRC-16 check */
	uint16_t crc = rf24g_crc16(&buf[6], 14u);
	CHECK(buf[20] == (crc & 0xFFu) && buf[21] == ((crc >> 8) & 0xFFu));

	/* All 3 copies identical (offsets 6, 22, 38) */
	CHECK(memcmp(&buf[6], &buf[22], 16u) == 0);
	CHECK(memcmp(&buf[6], &buf[38], 16u) == 0);
}

static void test_nkro_double_fec(void)
{
	uint8_t buf[RF24G_TX_BUF_SIZE];
	uint8_t nkro[15];
	for (int i = 0; i < 15; i++) {
		nkro[i] = (uint8_t)(0x10 + i);
	}

	size_t n = rf24g_build_nkro_hid(buf, 0x07u, 0x1234u, nkro);
	CHECK(n == RF24G_DATA_FRAME_LEN);
	CHECK(buf[6] == RF24G_FRAME_NKRO_HID);
	CHECK(buf[7] == 0x07u);
	CHECK(buf[10] == RF24G_RPT_NKRO);
	CHECK(buf[11] == 15u);
	CHECK(memcmp(&buf[12], nkro, 15u) == 0);
	uint16_t crc = rf24g_crc16(&buf[6], 22u);
	CHECK(buf[28] == (crc & 0xFFu) && buf[29] == ((crc >> 8) & 0xFFu));

	/* Both 24-byte copies identical (offsets 6 and 30) */
	CHECK(memcmp(&buf[6], &buf[30], 24u) == 0);
}

static void test_rx_ack_and_fec_recovery(void)
{
	uint8_t rx[32];
	memset(rx, 0, sizeof(rx));

	/* Build valid 5-byte short ACK sub-packet: seq=0x19, magic=0x82, CapsLock+NumLock=0x03 */
	uint8_t sub[5] = {0x19u, RF24G_ACK_SHORT_MAGIC, 0x03u, 0, 0};
	uint16_t crc = rf24g_crc16(sub, 3u);
	sub[3] = (uint8_t)(crc & 0xFFu);
	sub[4] = (uint8_t)((crc >> 8) & 0xFFu);

	memcpy(&rx[6], sub, 5u);
	memcpy(&rx[11], sub, 5u);
	memcpy(&rx[16], sub, 5u);

	/* Corrupt copies 1 and 2 to prove copy 3 FEC recovery works */
	rx[6] ^= 0xFFu;
	rx[12] ^= 0xFFu;

	struct rf24g_rx_result res;
	CHECK(rf24g_parse_rx(rx, sizeof(rx), false, &res));
	CHECK(res.kind == RF24G_RX_SHORT_ACK);
	CHECK(res.seq == 0x19u);
	CHECK(res.hid_leds == 0x03u);

	/* Corrupt copy 3 as well -> must fail */
	rx[18] ^= 0x01u;
	CHECK(!rf24g_parse_rx(rx, sizeof(rx), false, &res));
}

static void test_rx_pairing_ack(void)
{
	uint8_t rx[32];
	memset(rx, 0, sizeof(rx));
	rx[8] = RF24G_ACK_PAIR_TYPE;
	rx[14] = 0xAAu;
	/* pair_id = 0xDEADBEEF at rx[17..20] */
	rx[17] = 0xEFu; rx[18] = 0xBEu; rx[19] = 0xADu; rx[20] = 0xDEu;
	/* magic 0x0C0C0C0C at rx[21..24] */
	rx[21] = 0x0Cu; rx[22] = 0x0Cu; rx[23] = 0x0Cu; rx[24] = 0x0Cu;

	struct rf24g_rx_result res;
	CHECK(rf24g_parse_rx(rx, sizeof(rx), true, &res));
	CHECK(res.kind == RF24G_RX_PAIR_ACK);
	CHECK(res.pair_id == 0xDEADBEEFu);
	CHECK(res.pair_extra == 0xAAu);

	/* Wrong magic rejected */
	rx[24] = 0x0Du;
	CHECK(!rf24g_parse_rx(rx, sizeof(rx), true, &res));
}

static void test_state_machine_flow(void)
{
	struct rf24g_state st;
	rf24g_state_init(&st, 0x00112233u, 0u);
	CHECK(st.device_id == 0x02112233u);
	CHECK(st.mode == RF24G_MODE_IDLE);

	/* Enter pairing */
	rf24g_start_pairing(&st, true);
	CHECK(st.mode == RF24G_MODE_PAIRING);
	CHECK(rf24g_prepare_tx(&st, false));
	CHECK(st.tx_len == RF24G_PAIR_FRAME_LEN);
	CHECK(st.tx_buf[7] == 0x10u);

	/* Timeout hops channel +4 */
	rf24g_on_timeout(&st);
	CHECK(st.ch_idx == 4);

	/* Pairing ACK transitions straight to NORMAL with new pair_id */
	uint8_t pair_rx[32] = {0};
	pair_rx[8] = RF24G_ACK_PAIR_TYPE;
	pair_rx[17] = 0x78u; pair_rx[18] = 0x56u; pair_rx[19] = 0x34u; pair_rx[20] = 0x12u;
	pair_rx[21] = 0x0Cu; pair_rx[22] = 0x0Cu; pair_rx[23] = 0x0Cu; pair_rx[24] = 0x0Cu;
	struct rf24g_rx_result res;
	CHECK(rf24g_on_rx(&st, pair_rx, sizeof(pair_rx), &res));
	CHECK(st.mode == RF24G_MODE_NORMAL);
	CHECK(st.pair_id == 0x12345678u);

	/* Enqueue 6KRO keypress, send, timeout (retransmit same seq), then ACK with CapsLock */
	uint8_t kbd[8] = {0, 0, 0x04, 0, 0, 0, 0, 0};
	CHECK(rf24g_enqueue(&st, RF24G_RPT_KEYBOARD, kbd, 8u));
	CHECK(rf24g_queue_count(&st) == 1);
	CHECK(rf24g_prepare_tx(&st, false));
	uint8_t sent_seq = st.seq;
	CHECK(st.has_pending_frame);

	rf24g_on_timeout(&st);
	CHECK(st.ch_idx == 8);
	CHECK(rf24g_prepare_tx(&st, false));
	CHECK(st.seq == sent_seq); /* Must retransmit without incrementing seq! */

	uint8_t ack_rx[32] = {0};
	ack_rx[6] = sent_seq;
	ack_rx[7] = RF24G_ACK_SHORT_MAGIC;
	ack_rx[8] = 0x02u; /* CapsLock ON */
	uint16_t crc = rf24g_crc16(&ack_rx[6], 3u);
	ack_rx[9] = (uint8_t)(crc & 0xFFu);
	ack_rx[10] = (uint8_t)((crc >> 8) & 0xFFu);

	CHECK(rf24g_on_rx(&st, ack_rx, sizeof(ack_rx), &res));
	CHECK(!st.has_pending_frame);
	CHECK(st.hid_leds == 0x02u);

	/* Queue empty, allow_poll=false -> nothing to send; allow_poll=true -> poll frame */
	CHECK(!rf24g_prepare_tx(&st, false));
	CHECK(rf24g_prepare_tx(&st, true));
	CHECK(st.tx_buf[10] == RF24G_RPT_POLL);
}

int main(void)
{
	test_crc16_modbus();
	test_channels_and_hopping();
	test_access_codes();
	test_pair_req_matches_stock_ram();
	test_short_hid_triple_fec();
	test_nkro_double_fec();
	test_rx_ack_and_fec_recovery();
	test_rx_pairing_ack();
	test_state_machine_flow();

	if (fails) {
		fprintf(stderr, "FAILED (%d assertions)\n", fails);
		return 1;
	}
	printf("OK\n");
	return 0;
}
