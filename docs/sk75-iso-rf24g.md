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
| 2.4 GHz Evision dongle (`--rf24g`) | **Verified** | Live dongle pairing (`Fn+F4` hold ≥ 2 s → F4 blinks green → replug Evision `320F:5088` dongle → F4 solid green on Fn layer → immediate typing without compile-time `RF24G_PAIR_ID`), smooth held-key repeat (e.g. Backspace), deep-sleep wake-up (`CONFIG_RAINY75_SLEEP=y` + automatic 2.4 GHz restore), and ~4 m error-free range verified on hardware |

---

## 2. Building & Flashing (Two-Stage Safe Workflow)

### Stage 1 — Stable Base Firmware (USB + BLE + RGB, without 2.4 GHz)

```bash
./build.sh -a --sk75-iso
./install_zmk.sh
```

Stage 1 uses `rainy75.dts` / `rainy75.keymap` with `-DSK75_ISO` and `conf/sk75.conf` (`4070 / 3020 mV` battery curve) and leaves `CONFIG_RAINY75_RF_24G=n`. Once verified, Stage 1 confirms itself in MCUboot Slot 0 and serves as the permanent fallback image.

### Pairing with Your Evision 2.4 GHz Dongle (Zero-Config, Hardware-Verified)

No flash dump or compile-time `RF24G_PAIR_ID` is required — live pairing works out of the box with the unmodified stock Evision dongle (`VID 320F:5088`):

1. Unplug the 2.4 GHz USB dongle from your PC.
2. Hold **`Fn+F4` for ≥ 2 s** to enter pairing mode — the **F4** LED blinks **green**.
3. Plug the 2.4 GHz USB dongle back into the PC — pairing completes within ~1–4 s (`2.4G paired!`), the dongle's `pair_id` is saved in Zephyr NVS (`rf24g/pair_id`), **F4** switches to **solid green** (on the Fn layer), and wireless typing works immediately.

### Optional: Reusing a Factory `pair_id` via `RF24G_PAIR_ID`

If you want a fresh build to recognize an already-paired dongle without running `Fn+F4` hold ≥ 2 s, you can optionally read the 4-byte little-endian `pair_id` at `0x0FB020` **during the Stage-1 OTA bridge step** (before first ZMK boot, because ZMK's NVS `storage` partition occupies `0xF0000..0xFE000`):

```bash
python3 reverse/tools/restore_original.py --read 0xFB000 64 --port /dev/ttyACM0
# 0FB020: 78 56 34 12 ... -> RF24G_PAIR_ID=0x12345678
```

Keep any extracted `pair_id` **private and local** (never commit it to git); pass it only via the build-time environment variable `RF24G_PAIR_ID=0x...`.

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

- **`Fn+Home` (`&out OUT_TOG` — Triple Toggle):** Deterministic 3-way output cycle **`USB → 2.4 GHz → BLE → USB`** (automatically skips only unpaired/unconnected transports; no unexpected timeout jumps).
- **`Fn+F4` (short press):** Direct toggle for 2.4 GHz dongle mode ON / OFF (`F4` lights solid green for 1.5 s and while `Fn` is held).
- **`Fn+F4` (hold ≥ 2 s):** Enter 2.4 GHz dongle pairing mode (`F4` blinks green).
- **`Fn+F1` / `Fn+F2` / `Fn+F3`:** Switch directly to BLE profile 1 / 2 / 3 (cleanly exits 2.4 GHz mode).
- **`Fn+Esc`:** ZMK Studio unlock (in ZMK Studio, **Output Selection** exposes `Toggle Outputs`, `USB Output`, `BLE Output`, and **`2.4GHz Output`**).

### Transport Status LEDs (`F1–F4`, while `Fn` is held + 1.5 s switch confirmation)

- **Bluetooth active:** Active slot (`F1–F3`) = **bright blue**; background connected BLE slots = dim blue; `F4` neutral.
- **2.4 GHz active:** `F4` = **bright green** (blinks green during pairing); `F1–F3` neutral.
- **USB active:** Exactly **one** key — the paused active wireless slot (`F1–F3` when coming from BLE, or `F4` when coming from 2.4 GHz) — lights **bright orange** (background BLE slots remain dim blue).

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
6. **USB-Safe-Boot, Deep-Sleep Integration & Passive USB Unplug Resilience (`zmk_24g.c`, `poweroff.c`, `sleep_adapter.c`):**
   - **USB-Safe-Boot:** Defers persisted 2.4 GHz auto-restore by `1500 ms` at boot and skips it if a USB host is active/configured, guaranteeing USB HID + CDC-ACM recovery on every USB Power-Cycle while keeping deep-sleep wake-up responsive.
   - **Deep sleep (`CONFIG_RAINY75_SLEEP=y`):** `poweroff.c` explicitly calls `rf24g_radio_abort_tx()` before `b91_bt_controller_poweroff()`, and `sleep_adapter.c` treats active 2.4 GHz output as wireless (matching BLE's suspended-USB grace policy).
   - **Passive fallback resilience:** Wraps `zmk_endpoint_set_preferred_transport()` (`-Wl,--wrap`) instead of listening to `zmk_endpoint_changed`, so passive BLE-disconnect fallbacks (`BLE → USB`) and USB unplug/replug events keep 2.4 GHz active, while explicit `&out` / `&bt_sel_ble` / `Fn+F4` switches always exit cleanly.
   - **BLE coexistence & LED isolation:** Leaves ZMK/Zephyr advertising state synchronized across `ll_radio_pause()` / `ll_radio_resume()` (no direct `bt_le_adv_stop()` behind ZMK's back) and suppresses BLE F1–F3 LED overlays while 2.4 GHz owns the radio.
7. **Stock-Exact Pairing `device_id` Layout (`proto.{h,c}`):**
   - `rf24g_build_pair_req()` places `device_id` (`(mac_lo24 & 0x00FFFFFF) | 0x02000000`) at `out[13..16]` (matching Stock `ILM 0x4554`, where runtime `device_id` overwrites the static `0x0C0C0C0C` `.data` placeholder) and `rf24g_parse_rx()` validates that `PAIR_ACK` echoes `device_id` back at `rx[21..24]` (matching Stock `ILM 0x19E0..0x19E8`).
8. **Pre-Flash Safety Hardening:**
   - `zmk/src/flash_mgmt.c`: Replaced `analog_write_reg8()` in `trampoline_marker()` with pure ILM inline MMIO (0 XIP fetches during flash writes) and fixed `flash_unlock(0)`.
   - `zmk/drivers/sensor/battery_b91_adc.c`: Fixed `REG_RST3` address (`0x801401E3`) under `irq_lock()`.
   - `conf/ota-bridge.conf`: Raised `CONFIG_USB_WORKQUEUE_STACK_SIZE=2048` and `CONFIG_UART_MCUMGR_TX_WAIT_MS=500`.
   - `zmk/drivers/bluetooth/openll/ll_adv.{h,c}`: Added radio-pause guards so async BLE disconnect callbacks never touch hardware while 2.4 GHz owns the radio.

---

## 4. Open Items

- Long-term wireless battery life comparison against stock firmware.
- Optional fine-tuning if any residual packet loss appears under heavy 2.4 GHz Wi-Fi congestion (inspect `COM5` diagnostics: `tx/rx_ok/rx_crc/rx_to`, `xtal`, `ch_mask`).
