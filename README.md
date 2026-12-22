# Womier SK75 (ISO-DE & ANSI) & Rainy 75 Pro — Open ZMK Firmware (2.4 GHz + BLE + USB + OpenThread + WebFlasher)

Open-source **[ZMK](https://zmk.dev) firmware** for Telink TLSR9511 (B91, RISC-V) keyboards —
extended from **[`scholzri/rainy75-zmk`](https://github.com/scholzri/rainy75-zmk)** with:
- **Womier SK75** board target (`--sk75 --iso` / `--sk75 --ansi`, 82/81 keys & LEDs; `--sk75-iso` alias; ANSI: [docs/sk75-ansi.md](docs/sk75-ansi.md))
- **Clean-room 2.4 GHz Evision USB dongle** support (`--rf24g`, 1000 Hz, zero proprietary blobs, live `Fn+F4` pairing — available for both Rainy 75 Pro and Womier SK75, ISO & ANSI)
- **OpenThread 1.3 + Home Assistant Smart-Home Integration (`--openthread`, Testing):** Turn your mechanical keyboard into a native **12-button Thread smart-home multi-switch** inside Home Assistant — **no MQTT, no cloud**, alongside USB, all 3 BLE profiles, 2.4 GHz dongle, ZMK Studio & all 12 RGB effects!
- **ZMK Studio UX** enhancements (`RGB & Battery`, `Profile 1..3`, `2.4GHz Output`, `Matter/Thread Switch`, 4 configurable layers)
- **Browser Web Tools** ([Hub](https://jfiedelak.github.io/rainy75-sk75-zmk/)): **WebFlasher** ([launch](https://jfiedelak.github.io/rainy75-sk75-zmk/flasher/)) · **Live Keyboard Settings** ([launch](https://jfiedelak.github.io/rainy75-sk75-zmk/config/)) · **ZMK Serial Monitor** ([launch](https://jfiedelak.github.io/rainy75-sk75-zmk/console/)) · **Latency Benchmark** ([launch](https://jfiedelak.github.io/rainy75-sk75-zmk/bench/)) · **Thread Provisioning** ([launch](https://jfiedelak.github.io/rainy75-sk75-zmk/thread/))
- **Automated GitHub Actions Releases** with prebuilt firmware images & SHA-256 `manifest.json` ([Releases](https://github.com/jfiedelak/rainy75-sk75-zmk/releases))

[![License](https://img.shields.io/badge/license-Apache--2.0-blue)](LICENSE)
[![Firmware](https://img.shields.io/badge/firmware-ZMK-brightgreen)](https://zmk.dev)
[![MCU](https://img.shields.io/badge/MCU-Telink%20TLSR9511%20(B91)-orange)](docs/architecture.md)
[![Hardware](https://img.shields.io/badge/tested-Womier%20SK75%20ISO--DE%20%2B%202.4GHz-success)](#hardware-test-status)

![Womier SK75 ISO-DE running ZMK firmware (wireless ON/OFF switch visible under CapsLock)](docs/images/sk75-hero.jpg)

---

> ### ⚠️ Warning — Flash at Your Own Risk & Hardware Test Status
>
> - **Flashing firmware can brick your keyboard.** This is unofficial, community open-source firmware provided **AS-IS with NO WARRANTY** (see [LICENSE](LICENSE)). Always download and keep a **backup of your stock firmware** before flashing. A failed or wrong flash can render the keyboard unresponsive, requiring hardware recovery via the **SWS** pads with a Telink burning board ([recovery guide](docs/recovery.md)). **Proceed strictly at your own risk.**
> - **Hardware test status:** In this fork:
>   - **Womier SK75 ISO-DE (`--sk75 --iso`, with and without `--rf24g`, plus `--openthread` Testing)** is fully hardware-verified end-to-end.
>   - **Womier SK75 ANSI (`--sk75 --ansi`, with and without `--rf24g`)** has been **community-tested** over USB, BLE and the 2.4 GHz dongle ([PR #1](https://github.com/jfiedelak/rainy75-sk75-zmk/pull/1)).
>   - **Rainy 75 Pro ANSI + 2.4 GHz (`--rainy75 --ansi --rf24g`)** has been **community-tested** with the stock `320F:5088` dongle, full WebFlasher first-time install, Deep Sleep & `.exe` stock restore ([PR #64 reports](https://github.com/scholzri/rainy75-zmk/pull/64#issuecomment-7894653267)).
>   - Rainy 75 Pro ISO/ANSI USB+BLE targets are inherited from upstream (`scholzri/rainy75-zmk`).
>   - **Rainy 75 Pro ISO + 2.4 GHz** is compiled by CI but not yet hardware-tested.
> - **Not affiliated** with or endorsed by **Womier**, **Wobkey**, **Telink**, or **Evision**.

---

## Web Tools & Screenshots

Use **Chrome or Edge** on desktop (Web Serial / WebHID / Web Bluetooth):

- **WebFlasher:** [https://jfiedelak.github.io/rainy75-sk75-zmk/flasher/](https://jfiedelak.github.io/rainy75-sk75-zmk/flasher/) — First-time Stock → `ZMK OTA Bridge` → ZMK install, safe MCUboot Slot 1 updates (USB & BLE, with multi-release picker & `--test-image` confirm flow), NVS/Combined backups, local vendor `.exe` `TLNK` extractor & SK75 V0104 ISO-DE 82-LED delta patcher.
- **Live Keyboard Settings:** [https://jfiedelak.github.io/rainy75-sk75-zmk/config/](https://jfiedelak.github.io/rainy75-sk75-zmk/config/) — Live RGB effects, idle/deep-sleep timers, Win/Mac OS key, 2.4 GHz mode / RSSI / TX power & live battery voltage / BLE link status.
- **ZMK Serial Monitor:** [https://jfiedelak.github.io/rainy75-sk75-zmk/console/](https://jfiedelak.github.io/rainy75-sk75-zmk/console/) — Live Web Serial debug console (115 200 baud) with timestamps, log-level colors, search/filter, SMP-frame filtering & `.log` export.
- **Latency Benchmark:** [https://jfiedelak.github.io/rainy75-sk75-zmk/bench/](https://jfiedelak.github.io/rainy75-sk75-zmk/bench/) — Automated USB vs. 2.4 GHz vs. BLE HID latency comparison using synthetic `F24` triggers (`Group 67 cmd 5`) & calibrated `RTT_serial / 2` (plus `reverse/tools/bench_latency.py` for Windows `WM_INPUT` sub-ms precision).
- **Thread Provisioning (Testing):** [https://jfiedelak.github.io/rainy75-sk75-zmk/thread/](https://jfiedelak.github.io/rainy75-sk75-zmk/thread/) — Provision your Home Assistant Thread Active Dataset TLV over USB (`mcumgr Group 68`), monitor live `child` attach status, and send test smart-home button events.
- **Keymap Editor & Key Tester:** [https://jfiedelak.github.io/zmk-studio/](https://jfiedelak.github.io/zmk-studio/) — Custom ZMK Studio fork ([`jfiedelak/zmk-studio`](https://github.com/jfiedelak/zmk-studio)) with VIA-style keycap layout overlays (`US`, `US macOS`, `DE`, `DE macOS`, `UK`, `FR`, `ES`, `Nordic`), realistic L-shaped ISO Enter, offline icons (`2.4G`, `BLE`, `RGB & Battery`, `Matter/Thread`, Contact/Media), and built-in live Key Tester (unlock with `Fn+ESC`).

### WebFlasher (Multi-Release Picker & MCUboot Slot 1 Safe Flow)

![TLSR9511 WebFlasher](docs/images/webflasher.png)

#### Flash Partition Map — Stock vs. OTA Bridge vs. ZMK (1 MB SPI Flash)

This diagram shows how the WebFlasher transitions the 1 MB Telink TLSR9511 flash from the factory dual-bank layout (`0x00000` / `0x40000`) via the temporary `ZMK OTA Bridge` into the safe MCUboot dual-slot layout (Slot 0 active fallback + Slot 1 update/test slot + NVS settings at `0xF0000`) — while keeping factory RF/ADC/XTAL calibration (`0xFE000`) and BLE MAC (`0xFF000`) untouched at all times.

![TLSR9511 1 MB SPI Flash Layout & WebFlasher Map](docs/images/flash-layout.png)

### Latency Benchmark — USB vs. 2.4 GHz Dongle vs. BLE (Womier SK75 ISO-DE)

**How it works:** First, 15 USB-Serial pings (`mcumgr Group 67`) calibrate the median one-way trigger delay (`RTT_serial / 2`). Then the tool sends `N` synthetic `F24` keypress triggers (`Group 67 cmd 5`, with random 25–55 ms jitter) over USB-Serial at `t0`; the keyboard emits `F24` over whichever HID transport is active (**USB**, **2.4 GHz dongle**, or **BLE**) and the PC timestamps the incoming `keydown` event (`t_key`):

```text
Latency = (t_key - t0) - RTT_serial / 2
Delta   = Median(wireless) - Median(USB)   # cancels constant host/OS overhead
```

Live-measured on Womier SK75 ISO-DE (`v0.5.0-testing`, 100 samples each): **USB** 3.25 ms median · **2.4 GHz Dongle** 4.75 ms median (`+1.50 ms` vs. USB) · **BLE** 16.60 ms median (`+13.35 ms` vs. USB). For sub-ms accuracy without browser event-loop jitter, run `reverse/tools/bench_latency.py` (Windows `WM_INPUT`).

![ZMK Latency Benchmark](docs/images/latency-benchmark.png)

### ZMK Serial Monitor (Web Serial Debug Console)

![ZMK Serial Monitor](docs/images/serial-monitor.png)

### Live Keyboard Settings (RGB, Sleep, 2.4 GHz & Battery)

![Live Keyboard Settings (16:9 scrolling walkthrough)](docs/images/config-page.webp)

### ZMK Studio (Custom Fork — Womier SK75 & Rainy 75 Pro)

> Use the custom **[ZMK Studio](https://jfiedelak.github.io/zmk-studio/)** fork ([`jfiedelak/zmk-studio`](https://github.com/jfiedelak/zmk-studio)) for **VIA-style keycap layout overlays** (`US`, `US macOS`, `DE`, `DE macOS`, `UK`, `FR`, `ES`, `Nordic`), **realistic L-shaped ISO Enter**, **offline icons** (`2.4G`, `BLE`, `RGB & Battery`, `Matter/Thread`, Contact/App/Media), **Grid | List pickers for all behaviors**, **JSON Export/Import**, **Zoom/Pan**, **remembered USB ports** (`ZMK Studio` vs. `Debug / No RPC` + forget button), and a **built-in live Key Tester** (no RPC connection required).

| ISO-DE Overlay & ISO Enter | Grid Picker & Custom Icons | Built-in Key Tester |
|---|---|---|
| ![Custom ZMK Studio ISO-DE Overlay](docs/images/zmk-studio-iso-de.png) | ![Custom ZMK Studio Grid Picker](docs/images/zmk-studio-grid-picker.png) | ![Custom ZMK Studio Key Tester](docs/images/zmk-studio-key-tester.png) |

| Base Layer (82-Key ISO-DE) | Fn Layer — 3-Way Output Selection (`2.4GHz Output`) | Fn Layer — `RGB & Battery` |
|---|---|---|
| ![ZMK Studio Base Layer](docs/images/zmk-studio-base.png) | ![ZMK Studio Output Selection](docs/images/zmk-studio-output-24g.png) | ![ZMK Studio RGB and Battery](docs/images/zmk-studio-rgb-battery.png) |

---

## Smart-Home Integration: OpenThread 1.3 Multi-Switch for Home Assistant (Testing)

> **Who wouldn't want their mechanical keyboard integrated as a multi-multi-multi-switch in their Home Assistant Thread smart home?**

With the optional **`--openthread`** All-in-One firmware (`USB + 3× BLE + 2.4 GHz Dongle + OpenThread 1.3 + ZMK Studio + all 12 RGB effects`), your keyboard joins your existing **Home Assistant Thread network** directly over the B91's built-in IEEE 802.15.4 radio — **no MQTT broker, no cloud, and no extra USB dongle required**:

- **Native Home Assistant Device (`ZMK OpenThread Keyboard`):** Model-agnostic custom integration ([`ha-integration/custom_components/zmk_thread/`](ha-integration/)) exposing **1 to 12 configurable button `event` entities** (`short_release`, `long_release`, `initial_press`), diagnostic sensors (`last_action`, `thread_ipv6`), and clickable **Device Triggers** right inside the Home Assistant Automation UI.
- **12 Smart-Home Buttons out of the box (fully remappable in ZMK Studio):**
  - **`Fn + ^`** (key left of `1`): Toggle Thread radio ON/OFF (key LED blinks **cyan** while joining, glows steady **cyan** when attached as `child`).
  - **`Fn + 1` … `Fn + =`** (`1..12`): Trigger Thread Switch Buttons 1–12 (`< 600 ms` = short press, `≥ 600 ms` = long press → up to **24 distinct smart-home actions** on a single row!).
  - **`Fn + Home`** cycles `USB → 2.4 GHz → BLE → USB` (typing over USB works concurrently while Thread stays attached!); **`Fn + F1..F3`** select BLE profiles 1–3; **`Fn + F4`** switches to 2.4 GHz dongle.
- **Safety-First (`--test-image` + Strict Slot/RAM Size Rule):** Every `--openthread` release build is strictly verified against the MCUboot `swap-using-move` ceiling (`≤ 440 KB` signed / `≤ 504 KB` combined) and `128 KB` DLM RAM limit (only variants that fit are offered), and is always built with `--test-image` so you must click **"Confirm Running Image"** in the WebFlasher after testing (otherwise any reset rolls back safely to Slot 0).

### Quick Setup (Home Assistant)

1. **Flash `--openthread` Testing Firmware:** Open the **[WebFlasher](https://jfiedelak.github.io/rainy75-sk75-zmk/flasher/)**, select **`USB + BLE + 2.4G + Thread (Testing)`** under *Connectivity*, upload to Slot 1, reboot, and confirm after testing.
2. **Install the Custom Integration:** Copy [`ha-integration/custom_components/zmk_thread/`](ha-integration/custom_components/zmk_thread/) to `/config/custom_components/zmk_thread/` on your Home Assistant host, restart Home Assistant, and add **`ZMK OpenThread Keyboard`** under **`Settings → Devices & Services → + Add Integration`** (choose *Direct Thread UDP* — no add-on needed!).
3. **Provision Your Thread Dataset over USB:** Copy the **Active dataset TLVs** hex string from Home Assistant (`Settings → Devices & Services → Thread → Configure → (i)`), paste it into the **[Thread Provisioning Web Tool](https://jfiedelak.github.io/rainy75-sk75-zmk/thread/)**, and click **Save Dataset to Keyboard & Join Thread**.
4. **Automate Anything:** Create a Home Assistant automation with **Device Trigger → `ZMK OpenThread Keyboard` → Button 1 short/long press** (lights, scenes, blinds, media, …).

Full setup guide & troubleshooting: **[`ha-integration/README.md`](ha-integration/README.md)** *(screenshots & demo video coming soon)*.

---

## Highlights

- **Tri-Mode Connectivity (100 % Open Source, Zero Blobs):**
  - **USB-C** (HID + CDC-ACM Console/mcumgr + ZMK Studio USB port)
  - **Bluetooth LE** (open-source B91 link layer by `scholzri`, 3 profiles on `Fn+F1..F3`, passkey entry + number-row LED guide)
  - **2.4 GHz Evision USB Dongle (`--rf24g`):** Clean-room Telink Private 2M driver compatible with the stock Evision dongle (`320F:5088`), 1000 Hz polling, zero-config live pairing (hold `Fn+F4` ≥ 2 s), 3-way `Fn+Home` output toggle (`USB → 2.4 GHz → BLE → USB`), deep-sleep integration, and single-key USB-orange LED indicator on `F1–F4`.
- **Womier SK75 ISO-DE Support (`--sk75-iso`):** Hardware-verified 82-key matrix, 82-LED WS2812 per-key RGB map, stock battery ADC voltage thresholds, and ZMK Studio physical layout.
- **`rainy_rgb` Lighting Engine:** 12 effects (solid, rainbow, plasma, twinkle, comet, aurora, reactive, ripple, wave, rain, heatmap, speedcolour) + functional overlays (CapsLock, Fn highlight, battery gauge, BLE/2.4G status).
- **Safe MCUboot Dual-Slot Updates:** New firmware uploads to Slot 1 as an unconfirmed test image first — if anything goes wrong, a reset or power cycle automatically rolls back to the confirmed Slot 0 fallback.
- **No Hardware Debugger Needed:** First-time install via WebHID OTA Bridge (`bridge_ota.bin`) + Web Serial `flash_mgmt` (Group 64) with one-click Stock backup (`0x00000..0xFE000`) and full Stock restore.

---

## Hardware Test Status

| Target | Build Flags | CI Build | Hardware Tested in This Fork |
|---|---|---|---|
| **Womier SK75 ISO-DE + 2.4 GHz + OpenThread (Testing)** | `--sk75 --iso --rf24g --openthread --test-image` | ✅ | ✅ **Verified** (USB, 3× BLE, 2.4 GHz, Thread 1.3 SED child attach, 12 HA buttons, ZMK Studio, all 12 RGB effects) |
| **Womier SK75 ISO-DE + 2.4 GHz** | `--sk75 --iso --rf24g` | ✅ | ✅ **Verified** (USB, BLE, 2.4 GHz dongle, RGB, Deep Sleep, ZMK Studio, Web Config, WebFlasher) |
| **Womier SK75 ISO-DE (USB + BLE)** | `--sk75 --iso` | ✅ | ✅ **Verified** (USB, BLE, RGB, Deep Sleep, ZMK Studio — tested on hardware prior to adding `--rf24g`) |
| **Womier SK75 ANSI + 2.4 GHz** | `--sk75 --ansi --rf24g` | ✅ | ✅ **Community-tested** (typing over the stock `320F:5088` dongle, USB and BLE, base + Fn layer keymap; [PR #1](https://github.com/jfiedelak/rainy75-sk75-zmk/pull/1)) |
| **Womier SK75 ANSI (USB + BLE)** | `--sk75 --ansi` | ✅ | ✅ **Community-tested** (USB and BLE typing, base + Fn layer keymap; installed via the WebFlasher in Chrome on macOS; [PR #1](https://github.com/jfiedelak/rainy75-sk75-zmk/pull/1)) |
| **Rainy 75 Pro ISO-DE (USB + BLE)** | `--rainy75 --iso` | ✅ | ℹ️ Upstream-verified in `scholzri/rainy75-zmk` |
| **Rainy 75 Pro ISO-DE + 2.4 GHz** | `--rainy75 --iso --rf24g` | ✅ | ❌ **Not hardware-tested yet** |
| **Rainy 75 Pro ANSI (USB + BLE)** | `--rainy75 --ansi` | ✅ | ℹ️ Upstream-verified in `scholzri/rainy75-zmk` |
| **Rainy 75 Pro ANSI + 2.4 GHz** | `--rainy75 --ansi --rf24g` | ✅ | ✅ **Community-tested** (WebFlasher first-time install, stock `320F:5088` dongle pairing, Deep Sleep, ZMK Studio & `.exe` restore — [PR #64](https://github.com/scholzri/rainy75-zmk/pull/64#issuecomment-7894653267)) |

---

## Quick Facts (Womier SK75 ISO-DE vs. Rainy 75 Pro)

| Property | Womier SK75 ISO-DE (`--sk75-iso`) | Rainy 75 Pro ISO / ANSI (`--iso` / `--ansi`) |
|---|---|---|
| MCU | Telink **TLSR9511** (B91, RISC-V, 1 MB Flash / 256 KB SRAM) | Telink **TLSR9511** (B91, RISC-V, 1 MB Flash / 256 KB SRAM) |
| Keys / WS2812 LEDs | **82 keys / 82 LEDs** (2 right-of-Space mods: `AltGr`, `Fn`; SK75 ANSI: 81 keys, `Fn`, `RCtrl`, see [docs/sk75-ansi.md](docs/sk75-ansi.md)) | **83 keys / 83 LEDs** (ISO) · **81 LEDs** (ANSI) |
| Wireless Switch | Under **CapsLock** keycap (ON/OFF) | Under **CapsLock** keycap (ON/OFF) |
| Connectivity | USB-C · BLE (3 profiles) · **2.4 GHz Evision dongle (`320F:5088`)** | USB-C · BLE (3 profiles) · optional `--rf24g` |
| Stock USB VID:PID | `320F:5055` (wired) · `320F:5088` (2.4 GHz dongle) | `320F:5055` |

---

## Getting Started

| Goal | How |
|---|---|
| **Flash in Browser (Recommended)** | Open the **[WebFlasher](https://jfiedelak.github.io/rainy75-sk75-zmk/flasher/)** in Chrome/Edge (select prebuilt Release or local `.bin`). |
| **Download Prebuilt Releases** | See **[GitHub Releases](https://github.com/jfiedelak/rainy75-sk75-zmk/releases)** (`*-zmk.signed.bin`, `*-combined.bin`, `bridge_ota.bin`, `manifest.json`). |
| **Change RGB / Sleep / 2.4 GHz Settings** | Open the **[Settings Configurator](https://jfiedelak.github.io/rainy75-sk75-zmk/config/)** (USB or Bluetooth). |
| **Edit Keymap Live / Key Tester** | Open **[Custom ZMK Studio](https://jfiedelak.github.io/zmk-studio/)** (layout overlays, custom icons, ISO Enter, Key Tester) and press **`Fn+ESC`** to unlock. |
| **Controls & Shortcuts** | See [docs/usage.md](docs/usage.md) and [docs/sk75-iso-rf24g.md](docs/sk75-iso-rf24g.md). |
| **Build from Source** | `./build.sh -pa --sk75 --iso --rf24g` (optional `--openthread`, `--debug` for verbose serial logs, `--test-image`; requires Zephyr SDK 0.17.0 + `west`, see [INSTALL.md](INSTALL.md)). |
| **Recover a Bricked Board** | Hardware SWS recovery with a Telink burning board — [docs/recovery.md](docs/recovery.md). |

---

## Hardware & Reverse-Engineering Gallery (Upstream Rainy 75)

| | |
|---|---|
| ![Main PCB](docs/images/pcb-overview.jpg)<br>*Motherboard — TLSR9511 (B91)* | ![SWS test pads](docs/images/sws-pads.jpg)<br>*SWS / GND / VCC recovery pads* |
| ![Burning-board wiring](docs/images/burning-board-wiring.jpg)<br>*Telink EVK recovery wiring* | ![RGB effects](docs/images/rgb-effects.jpg)<br>*`rainy_rgb` per-key effects* |

---

## Documentation & Reverse Engineering

All upstream reverse-engineering writeups and firmware docs live under [`docs/`](docs/):
- [Womier SK75 ISO-DE & 2.4 GHz Guide](docs/sk75-iso-rf24g.md)
- [Usage & Shortcuts](docs/usage.md) · [Runtime Settings](docs/config.md) · [Config Protocol (Group 67)](docs/config-protocol.md)
- [ZMK Firmware Architecture](docs/zmk-firmware.md) · [Open BLE Controller](docs/open-ble-controller.md) · [`rainy_rgb` Engine](docs/rainy-rgb.md)
- [Teardown](docs/teardown.md) · [Hardware Recovery (SWS)](docs/recovery.md) · [GPIO Matrix](docs/gpio-matrix.md) · [Protocols](docs/protocols.md)

---

## Repository Layout

```
zmk/                  # Zephyr module: board def, B91 drivers, rainy_rgb, rf_24g, config, sleep
  boards/rainy75/     # Shared TLSR9511 board DTS, keymap (ISO/ANSI/SK75), defconfig
  drivers/            # Open BLE controller, USB, WS2812 SPI LED strip, battery ADC, watchdog
  src/rf_24g/         # Clean-room Evision 2.4 GHz 1000 Hz dongle driver (--rf24g)
  src/openthread/     # Experimental OpenThread 1.3 SED + Matter Switch events (--openthread)
  src/rainy_rgb/      # Custom per-key WS2812 lighting engine & overlays
  src/config/         # Runtime settings over mcumgr group 67
conf/                 # Build overlays (app, sk75, rf24g, openthread, debug, openll, mcuboot, ota-bridge, test-image)
patches/              # Small Zephyr / ZMK / MCUboot patches applied by build.sh
ha-integration/       # Native, model-agnostic Home Assistant custom integration (custom_components/zmk_thread)
ha-bridge/            # Optional standalone/add-on IPv6 UDP -> HA event bridge (for remote border routers)
web/                  # Self-contained GitHub Pages tools:
  flasher/            #   TLSR9511 WebFlasher (WebHID OTA + Group 64 + MCUboot DFU + .exe extractor/patcher)
  config/             #   Live Keyboard Settings (Web Serial + Web Bluetooth)
  console/            #   ZMK Serial Monitor (Web Serial debug console)
  bench/              #   Latency Benchmark (USB vs. 2.4 GHz vs. BLE)
  thread/             #   OpenThread Dataset Provisioning & Switch Test Tool (Group 68)
.github/workflows/    # Automated CI firmware matrix, Releases & GitHub Pages deployment
docs/                 # Reverse-engineering writeups, hardware docs & images
reverse/tools/        # Python CLI tools (rainy75_dfu.py, rainy75_cfg.py, ota_flasher.py, ...)
build.sh              # Build MCUboot + app + combined + OTA + bridge
```

---

## Credits & Licenses

- **Upstream Foundation:** Forked from **[`scholzri/rainy75-zmk`](https://github.com/scholzri/rainy75-zmk)** (Copyright 2025–2026 `scholzri`, **Apache-2.0**). All core TLSR9511 reverse engineering, open BLE link layer, USB/LED/ADC/WDT drivers, `rainy_rgb` engine, and `web/config/` architecture originate from `scholzri/rainy75-zmk`.
- **This Repository's Code & Documentation:** Licensed under the **Apache License, Version 2.0** — see [LICENSE](LICENSE) and [NOTICE](NOTICE).
- **Third-Party Open-Source Components** (fetched at build time via `west`, not redistributed in source):
  - **[ZMK Firmware](https://github.com/zmkfirmware/zmk)** — **MIT License**
  - **[Zephyr RTOS](https://github.com/zephyrproject-rtos/zephyr)** — **Apache-2.0 License**
  - **[MCUboot](https://github.com/mcu-tools/mcuboot)** — **Apache-2.0 License**
  - **[`hal_telink`](https://github.com/telink-semi/hal_telink)** — **Apache-2.0 License**
  - **[OpenThread](https://github.com/openthread/openthread)** — **BSD-3-Clause License** (fetched via `west`, only linked in `--openthread` builds)
- **No Proprietary Blobs Included:** The default & CI-released firmware images use the open-source BLE controller and clean-room 2.4 GHz driver — **zero proprietary binaries** are included or redistributed. The optional proprietary Telink BLE blob (`--blob`) is never shipped in releases (see [NOTICE](NOTICE)).

*Independent, unofficial community project — not affiliated with, endorsed by, or supported by Womier, Wobkey, Telink Semiconductor, or Evision. All trademarks belong to their respective owners.*
