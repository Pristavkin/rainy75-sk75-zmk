# ZMK OpenThread Keyboard — Native Home Assistant Custom Integration

Connects any compatible **ZMK OpenThread 1.3 keyboard** (e.g. Womier SK75 or Wobkey Rainy 75 Pro running an `--openthread` firmware build) directly to **Home Assistant** as a native device — **zero MQTT, zero cloud, zero extra broker**:

- **Device:** `ZMK OpenThread Keyboard` (name freely customizable during setup, model-agnostic)
- **Event Entities:** `event.zmk_openthread_keyboard_button_1` … `button_12` (1–12 buttons configurable; `short_release`, `long_release`, `initial_press`)
- **Diagnostic Sensors:** `sensor.*_last_action` and `sensor.*_thread_ipv6`
- **Native Device Triggers:** selectable directly in the Home Assistant Automation UI (*"Button 1 short press"*, *"Button 1 long press"*, *"Button 1 pressed down"*, …)

---

## Prerequisites

1. A working **Thread network** in Home Assistant (e.g. Home Assistant OpenThread Border Router add-on / SkyConnect / ZBT-1 / Apple HomePod / Google Nest Hub).
2. Keyboard flashed with an **`--openthread`** firmware image (available as a `--test-image` option in the **[WebFlasher](https://jfiedelak.github.io/rainy75-sk75-zmk/flasher/)**).

---

## Step 1 — Install the Custom Integration in Home Assistant

1. Copy the entire folder `ha-integration/custom_components/zmk_thread/` from this repository into your Home Assistant config directory:
   ```
   /config/custom_components/zmk_thread/
   ```
   *(e.g. via Samba share, Studio Code Server, File Editor, or SSH/SCP)*.
2. **Restart Home Assistant** (`Settings → System → Restart`).
3. Go to **`Settings → Devices & Services → + Add Integration`** and search for **`ZMK OpenThread Keyboard`**.
4. Configure your keyboard:
   - **Device name:** defaults to `ZMK OpenThread Keyboard` (rename freely, e.g. `Desk Keyboard`)
   - **Receiver mode:**
     - **Direct Thread UDP (recommended):** Home Assistant Core listens directly on IPv6 UDP port `45541` (`ff03::1` across all interfaces including `wpan0`). No extra add-on required!
     - **Via ZMK Thread Bridge Add-on:** listens on the `zmk_thread_button` HA event bus instead of opening a UDP socket (useful if your Thread border router runs on a separate machine with [`ha-bridge/`](../ha-bridge/)).
   - **Number of Matter/Thread buttons:** `1`–`12` (defaults to `4`; set to `12` if you want all `Fn+1..12` keys exposed as entities).

---

## Step 2 — Provision Your Thread Network Dataset over USB

1. In Home Assistant: open **`Settings → Devices & Services → Thread → Configure`**, click **`(i)`** on your preferred Thread network, and copy the **Active dataset TLVs** hex string.
2. Open the **[Thread Provisioning Web Tool](https://jfiedelak.github.io/rainy75-sk75-zmk/thread/)** in Chrome or Edge.
3. Click **`Connect USB (Console)`** and pick your keyboard's **Console COM port** (not the ZMK Studio port).
4. Paste the **Active dataset TLVs** hex string and click **`Save Dataset to Keyboard & Join Thread`**.
   - *(Only needed if your Thread border router is on a separate host and multicast `ff03::1` does not cross subnets: enter your Home Assistant host's Thread/IPv6 address under **Target IPv6**.)*
5. Within a few seconds the status shows **`Role: child (SED)`** and **`Attached: YES`** (the `^` key LED turns steady **cyan**).
6. Click **`Test Button 1 (Short)`** — you should immediately see the event arrive on your **`ZMK OpenThread Keyboard`** device in Home Assistant!

---

## Keyboard Shortcuts (All-in-One `--rf24g --openthread` Build)

| Shortcut | Function |
|---|---|
| **`Fn + ^`** (key left of `1`) | Toggle **OpenThread** radio ON / OFF (LED blinks cyan while joining, steady cyan when attached as child) |
| **`Fn + 1` … `Fn + =`** (`1..12`) | Send **Thread Switch Button 1–12** (`short_release` < 600 ms, `long_release` ≥ 600 ms) to Home Assistant |
| **`Fn + F1 / F2 / F3`** | Select **BLE Profile 1–3** (automatically leaves Thread/2.4 GHz and resumes BLE) |
| **`Fn + F4`** | Switch to **2.4 GHz Dongle** mode (automatically leaves Thread/BLE) |
| **`Fn + Home`** | Cycle keyboard output **`USB → 2.4 GHz → BLE → USB`** (typing over USB works while Thread is active!) |
| **`Fn + ESC`** | Unlock **[ZMK Studio](https://zmk.studio)** to remap any `Matter/Thread Switch` button (`Toggle Thread`, `Button 1..12`) to any key or layer |

*(In `--openthread` builds without `--rf24g`, the Thread toggle is on `Fn + F4`.)*

---

## Creating Automations in Home Assistant

1. Go to **`Settings → Automations & Scenes → + Create Automation`**.
2. Click **`+ Add Trigger → Device`**, select **`ZMK OpenThread Keyboard`**, and pick e.g. **`Button 1 short press`** or **`Button 1 long press`**.
3. Add any Home Assistant action (toggle desk lamp, run scene, control blinds, adjust volume, start coffee machine, …).
