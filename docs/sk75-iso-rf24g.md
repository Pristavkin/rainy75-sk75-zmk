# Womier SK75 ISO-DE & Clean-Room 2.4 GHz Dongle (`--sk75-iso`, `--rf24g`)

Hardware-verified bring-up documentation and status for the **Womier SK75 ISO-DE** (Telink TLSR9511 / B91, 82 keys, 82 per-key WS2812 RGB LEDs) and the experimental clean-room **Evision 2.4 GHz USB dongle** (`VID 320F:5088`) transport.

> **Privacy note:** Never commit personal factory pairing IDs, Bluetooth MACs, or flash dumps (`0xFB000` / `0xFE000` / `0xFF000`) into this repository. Optional local reuse of a factory dongle pairing ID is passed solely via the build-time environment variable `RF24G_PAIR_ID`.

---

## 1. Hardware Compatibility & Verification Status

Verified directly on real **Womier SK75 ISO-DE** hardware (stock `SK75_V0104_ORIGINAL.bin`) via live OTA bridge inspection and MCUboot DFU testing:

| Subsystem | Status | Notes |
|-----------|--------|-------|
| MCU & SPI Flash | **Verified** | Telink TLSR9511 (B91, RISC-V), ≥1 MB SPI flash confirmed (`0x0 != 0x80000` via live bridge read); calibration (`0xFE000`) & MAC (`0xFF000`) read-only protected |
| Two-stage USB install | **Verified** | Stock Evision OTA (`320F:5055`) → Bridge → MCUboot + ZMK (`1D50:615E`), zero hardware programmer required |
| Keymap & Matrix (82 keys) | **Verified** | ISO-DE (`ISO Enter`, `#`, `<>`, `AltGr` @ `RC(5,10)`, `Fn` @ `RC(5,11)`, `RC(5,9)` omitted) |
| Per-key RGB & Fn overlay | **Verified** | 82 LEDs on PB7 / PC2 power, Fn indicator layer, F1–F3 BLE blue, F4 2.4 GHz green / blink |
| USB HID, CDC-ACM & ZMK Studio | **Verified** | `Fn+Esc` unlocks ZMK Studio; `mcumgr` CDC-ACM & Power-Cycle recovery verified |
| Bluetooth LE (OpenLL) | **Verified** | PIN pairing, bond clearing (`Fn+Del`), and live `BLE ↔ 2.4 GHz ↔ USB` switching verified on Windows 11 (both with and without `--rf24g`) |
| MCUboot `--test-image` rollback | **Verified** | Verified across multiple iterative Stage 2 builds: Power-Cycle automatically reverts unconfirmed Slot 0 back to confirmed Stage 1 |
| 2.4 GHz Evision dongle (`--rf24g`) | **Working (with extracted `pair_id`)** | Live wireless typing and smooth held-key repeat (e.g. Backspace) verified on real Evision `320F:5088` dongle using the factory `pair_id` read from `0xFB020`. **Note: live re-pairing (`Fn+F4` hold ≥ 2 s) is implemented from stock disassembly, but NOT yet hardware-tested!** |

---

## 2. Building & Flashing (Two-Stage Safe Workflow)

### Stage 1 — Stable Base Firmware (USB + BLE + RGB, without 2.4 GHz)

```bash
./build.sh -a --sk75-iso
./install_zmk.sh
```

Stage 1 uses `rainy75.dts` / `rainy75.keymap` with `-DSK75_ISO` and `conf/sk75.conf` (`4070 / 3020 mV` battery curve) and leaves `CONFIG_RAINY75_RF_24G=n`. Once verified, Stage 1 confirms itself in MCUboot Slot 0 and serves as the permanent fallback image.

### Extracting Your Factory Dongle `pair_id` (Recommended Before First ZMK Boot)

> **Important:** Live pairing (`Fn+F4` hold ≥ 2 s) has **not been hardware-tested yet**. All working 2.4 GHz tests so far reused the keyboard's existing factory dongle `pair_id` so the stock dongle works immediately without re-pairing.
>
> **Timing matters:** The stock firmware stores its 2.4 GHz pairing record in flash sector `0xFB000` (`0xFB000..0xFBFFF`). Because ZMK's NVS `storage` partition occupies `0xF0000..0xFE000`, booting ZMK for the first time can overwrite `0xFB000`. Extract `0xFB020` **during the OTA bridge stage** (after flashing `bridge_ota.bin`, **before** committing `combined.bin` and booting ZMK!).

1. Flash **only** the Stage-1a bridge image (`build-bridge/bridge_ota.bin`) via `reverse/tools/ota_flasher.py` (or pause before Stage-2 commit in `./install_zmk.sh`).
2. While the bridge is running on `/dev/ttyACM0`, read the first 64 bytes of `0xFB000` (read-only):
   ```bash
   python3 reverse/tools/restore_original.py --read 0xFB000 64 --port /dev/ttyACM0
   ```
3. Read the 4-byte **little-endian** `pair_id` at address **`0x0FB020`**:
   ```text
   0FB020: 78 56 34 12 00 00 00 00 ...   ->   RF24G_PAIR_ID=0x12345678
   ```
   *(If `0FB020` is `00 00 00 00` or `ff ff ff ff`, the keyboard was never paired to a dongle under stock firmware.)*
4. Keep your `pair_id` **private and local** (never commit it to git — every dongle has its own pairing ID). Pass it only at build time via the environment variable `RF24G_PAIR_ID=0x12345678`.
   *(If you already flashed ZMK without reading `0xFB000`, you can either test live pairing with `Fn+F4` hold ≥ 2 s, or temporarily run `./restore_stock.sh`, verify 2.4 GHz under stock, and read `0xFB000` during the bridge step.)*

### Stage 2 — Safe OTA Testing of 2.4 GHz (`--rf24g --test-image`)

Always test experimental 2.4 GHz builds with `--test-image` (`CONFIG_RAINY75_MCUBOOT_MANUAL_CONFIRM=y`) so MCUboot **never** auto-confirms the test slot — any Power-Cycle or reset reverts automatically to the confirmed Stage 1 image in the other slot:

```bash
# Default build (pairs with any Evision dongle via Fn+F4 hold >= 2 s):
BUILD_DIR=build-rf24g ./build.sh -p -c --sk75-iso --rf24g --test-image

# Optional: reuse an existing factory dongle pairing ID locally (NOT stored in git):
RF24G_PAIR_ID=0xXXXXXXXX BUILD_DIR=build-rf24g ./build.sh -p -c --sk75-iso --rf24g --test-image
```

Upload to Slot 1 and mark for a single test boot (verify Stage 1 is `active confirmed` in `slot=0` first!):

```bash
MCUMGR="mcumgr --conntype serial --connstring dev=/dev/ttyACM0,baud=115200"
$MCUMGR image list                                             # confirm Stage 1 is active confirmed in slot=0
$MCUMGR image upload -e build-rf24g/zephyr/zmk.signed.bin
$MCUMGR image test <slot1-sha256-hash>                         # test only — do NOT confirm yet
$MCUMGR reset                                                  # wait ~20 s for MCUboot SWAP_USING_MOVE
```

### Controls (`--rf24g` build)

- **`Fn+F4` (short press):** Toggle 2.4 GHz dongle mode ON / OFF (F4 lights green when active)
- **`Fn+F4` (hold ≥ 2 s):** Enter 2.4 GHz dongle pairing mode (F4 blinks green)
- **`Fn+F1` / `Fn+F2` / `Fn+F3`:** Switch to BLE profile 1 / 2 / 3 (cleanly exits 2.4 GHz mode)
- **`Fn+Home`:** `&out OUT_TOG` (USB / BLE toggle)
- **`Fn+Esc`:** ZMK Studio unlock

---

## 3. Clean-Room 2.4 GHz Architecture & Key Fixes

The 2.4 GHz transport lives under `zmk/src/rf_24g/` (`proto.{h,c}`, `radio_b91.{h,c}`, `zmk_24g.{h,c}`) and `zmk/src/behaviors/behavior_rf_24g.c`, with zero proprietary blobs and zero patches to `zmk-src` (HID suppression and explicit transport-switch exit use `-Wl,--wrap=zmk_endpoint_send_report` and `-Wl,--wrap=zmk_endpoint_set_preferred_transport`).

Key hardware findings and fixes verified during bring-up:

1. **Boot-Time DMA Ring Reuse (`ll_radio.{h,c}`, `radio_b91.c`):**
   2.4 GHz reuses OpenLL's boot-time DMA0/DMA1 rings (`4 × 272 B`) and tracks `rf_get_rx_wptr()`, avoiding runtime `rf_set_rx_dma()`/`rf_set_tx_dma()` calls (which freeze B91 silicon) and saving 488 B of RAM.
2. **Baseband Reset on BLE → 2.4 GHz Handover (`radio_b91.c`):**
   Calls `rf_baseband_reset()` and resets `tx_wptr` + `rf_set_rx_maxlen(128)` so BLE CRC-24 (`0x555555`), whitening, and framing state never leak into Private 2M (CRC-16) mode.
3. **PA Power Level Index (`radio_b91.c`):**
   Uses `rf_set_power_level_index(RF_POWER_INDEX_P9p11dBm)` (VBAT PA `+9.11 dBm`, matching Stock `ILM 0x2F7C..0x2FB0`), fixing an earlier bug where raw `rf_power_level_e` values (`>= 30`) muted the TX PA.
4. **Factory 24 MHz XTAL Load-Cap Trim (`zmk_24g.c`, `radio_b91.c`):**
   Reads the 1-byte factory XTAL calibration value from `0xFE000` (read-only) at init and programs `analog 0x8A[5:0]` (matching Stock `ILM 0x3820..0x3858`) for accurate 2 Mbps GFSK carrier frequency.
5. **10 ms Retried Keep-Alive Poll + Immediate Timeout Retransmit + Stock Lane Priority (`proto.c`, `zmk_24g.c`):**
   - Sends `RF24G_RPT_POLL` every `10 ms` when idle (matching Stock `XIP 0x200118AA`) as a retried frame so the dongle's anti-stuck-key timeout never drops held keys (fixed Backspace-hold stutter).
   - Preempts a retrying poll immediately whenever a real HID report is queued.
   - Immediately retransmits on `RX_TIMEOUT` (`kick_tx_if_idle(false)`).
   - Prioritizes Stock's 4-channel `+4` hopping lane (`{0, 4, 8, 12}` = `2405/2422/2440/2460 MHz`) for 3 full sweeps (12 hops) before scanning remaining lanes as fallback.
6. **USB-Safe-Boot & Passive USB Unplug Resilience (`zmk_24g.c`):**
   - **USB-Safe-Boot:** Defers persisted 2.4 GHz auto-restore by `3000 ms` at boot and skips it if a USB host is active/configured, guaranteeing USB HID + CDC-ACM recovery on every USB Power-Cycle.
   - **Passive fallback resilience:** Wraps `zmk_endpoint_set_preferred_transport()` (`-Wl,--wrap`) instead of listening to `zmk_endpoint_changed`, so passive BLE-disconnect fallbacks (`BLE → USB`) and USB unplug/replug events keep 2.4 GHz active, while explicit `&out` / `&bt_sel_ble` / `Fn+F4` switches always exit cleanly.
   - **BLE coexistence & LED isolation:** Leaves ZMK/Zephyr advertising state synchronized across `ll_radio_pause()` / `ll_radio_resume()` (no direct `bt_le_adv_stop()` behind ZMK's back) and suppresses BLE F1–F3 LED overlays while 2.4 GHz owns the radio.
7. **Pre-Flash Safety Hardening:**
   - `zmk/src/flash_mgmt.c`: Replaced `analog_write_reg8()` in `trampoline_marker()` with pure ILM inline MMIO (0 XIP fetches during flash writes) and fixed `flash_unlock(0)`.
   - `zmk/drivers/sensor/battery_b91_adc.c`: Fixed `REG_RST3` address (`0x801401E3`) under `irq_lock()`.
   - `conf/ota-bridge.conf`: Raised `CONFIG_USB_WORKQUEUE_STACK_SIZE=2048` and `CONFIG_UART_MCUMGR_TX_WAIT_MS=500`.
   - `zmk/drivers/bluetooth/openll/ll_adv.{h,c}`: Added radio-pause guards so async BLE disconnect callbacks never touch hardware while 2.4 GHz owns the radio.

---

## 4. Open Items Before Permanent Stage 2 Confirmation

- Live dongle re-pairing test (`Fn+F4` hold ≥ 2 s with a freshly plugged Evision dongle).
- Extended wireless soak test: unplugging USB in 2.4 GHz mode, BLE ↔ 2.4 GHz ↔ USB round-trip switching, deep-sleep wake-up in 2.4 GHz mode, and battery drain comparison.
- Optional fine-tuning if any residual packet loss appears under heavy 2.4 GHz Wi-Fi congestion (inspect `COM5` diagnostics: `tx/rx_ok/rx_crc/rx_to`, `xtal`, `ch_mask`).
