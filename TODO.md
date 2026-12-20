# ToDo & Release Backlog

Sammel-Liste für kleine Fixes, UX-Verbesserungen und Ideen, damit wir nicht für jede Kleinigkeit ein neues Release bauen müssen, sondern Änderungen sauber für das nächste Release bündeln.

---

## OpenThread 1.3 & Home Assistant Integration (`--openthread`, Testing)

### Bereits stabil umgesetzt & auf Hardware verifiziert (`v15` All-in-One)
- [x] **All-in-One-Firmware auf TLSR9511 (1 MB Flash / 128 KB RAM):** USB HID + **alle 3 BLE-Profile (`openll`, `BT_MAX_CONN=4`, `BT_MAX_PAIRED=5`)** + **1000-Hz 2,4-GHz-Dongle (`--rf24g`)** + **OpenThread 1.3 (`--openthread`)** + ZMK Studio (COM 7) + Live Settings + Serial Monitor + alle 12 RGB-Effekte inkl. Heatmap (`ROM 95,75 %`, `RAM 99,71 %`).
- [x] **Harte Slot- & RAM-Größenregel (`build.sh` + CI):** Jedes App-Image wird hart gegen das MCUboot-`swap-using-move`-Limit (`<= 450 560 B` / `440 KB`, Combined `<= 504 KB`) und das Linker-RAM-Limit (`<= 128 KB`) geprüft — nur nachweislich passende Varianten werden als Build angeboten.
- [x] **3-Wege-Radio-Handover ohne Laufzeit-DMA-Rekonfiguration:** `BLE` (`Fn+F1..F3`) ↔ `2,4-GHz-Dongle` (`Fn+F4`) ↔ `OpenThread` (`Fn+^`), gemeinsamer RF-IRQ-15-Dispatcher & boot-time `openll`-RX-DMA-Ring, inkl. `Fn+Home`-USB-Wechsel auch aus `USB_DC_SUSPEND`.
- [x] **Thread-Status-LED auf `^` (Pos 15):** Blinkend Cyan beim Verbinden, dauerhaft Cyan als `child`, unterdrückt falsches BLE-Blinken & Effect-Blanking.
- [x] **Tasten-Events & ZMK Studio:** `Fn + 1..12` = Matter/Thread-Buttons 1..12 (`short_release` / `long_release` / `initial_press`), volle Studio-Metadaten + Fix für ZMK-Studio-UART-TX-Deadlock (`0010-zmk-studio-break-out-of-UART-TX-loop-when-FIFO-is-fu.patch`).
- [x] **Native, modell-agnostische Home-Assistant-Integration (`ha-integration/custom_components/zmk_thread/`):** Echtes HA-Gerät (`ZMK OpenThread Keyboard`) ohne MQTT (Direct IPv6 UDP `45541` inkl. `wpan0` oder via Add-on), native `EventEntity`-Buttons, Sensoren & klickbare Geräte-Auslöser.

### Offenes Optimierungspotenzial & nächste Ausbaustufen (Thread / Matter)
- [ ] **Schnellerer Thread-Reconnect / Join (statt mehrere Sekunden Wartezeit beim Umschalten):**
  - **Motivation:** Beim Wechsel in den Thread-Modus (`Fn+^`) dauert der MLE-Attach an den Parent-Router aktuell mehrere Sekunden (~4–5 s), bis die ersten Tastendrücke durchkommen.
  - **Ziel:** Eine speicherfreundliche Möglichkeit untersuchen (innerhalb des 128-KB-RAM- & 448-KB-Flash-Budgets), den Rejoin deutlich zu beschleunigen — z. B. Child-Update / schnellen Parent-Restore statt Cold-Attach, verkürzte MLE-Attach-Backoffs, leichtgewichtiges Radio-Time-Slicing (`BLE` + SED-Data-Poll) oder sofortiges Zwischenpuffern eines gedrückten Thread-Buttons bis `attached=1`.
- [ ] **Echtes Sleepy End Device (`mRxOnWhenIdle = false`) aktivieren:**
  - **Motivation:** Aktuell bleibt der 802.15.4-Empfänger im Leerlauf dauerhaft aktiv (~25–30 RX-IRQs/s auf Kanal 25), was die USB-Latenz im Benchmark um ca. `+1,30 ms` im Median erhöht (`3,65 ms` mit Thread vs. `2,35 ms` ohne Thread; P95/SD bleiben stabil) und unnötig Akku zieht.
  - **Ziel:** `otLinkModeConfig.mRxOnWhenIdle = false` sauber setzen, damit `ieee802154_b91` das Radio zwischen den 2-s-Data-Polls abschaltet → **0 Leerlauf-RX-IRQs**, USB-Latenz wieder bei **~2,35 ms** und deutlich längere Akkulaufzeit (ausgehende Tastendrücke bleiben `< 5 ms`, nur eingehende Pakete warten bis zu 1 Poll-Periode).
- [ ] **Persistenter Ziel-IPv6-Host (`dst`) & Auto-Start-Option:** Optionales Speichern von `g_dst_ip` und einer `thread.auto_start`-Einstellung im NVS (für externe Border Router bzw. automatischen Thread-Start nach Boot/Deep-Sleep).
- [ ] **Batteriestand (%) per Thread an Home Assistant melden:** Periodisches Senden des SK75-Akkustands als Matter Power Source (`0x002F`) Frame → eigene `sensor.*_battery`-Entität am HA-Gerät.
- [ ] **2-Wege-RGB-Steuerung über Thread (`light.*_rgb` in HA):** Eingehende UDP-Frames auf der Tastatur empfangen (Ein/Aus, Helligkeit, Farbe/Effekt für Benachrichtigungen aus Home Assistant).
- [ ] **Alltagstauglicher Release-Build (ohne `--test-image`, mit Deep Sleep):** Prüfen, wie sich Deep-Sleep-Wakeup + Thread-Reconnect verhalten (10-s-`OT radio:`-Log bereits auf `LOG_DBG` herabgestuft).
- [ ] **Langfristig — Natives Matter 1.3 Commissioning (QR-Code / PASE / CASE / IM):** Evaluieren, wie sich ein minimaler Matter-1.3-Stack über Thread ggf. als eigene Build-Variante realisieren lässt.

---

## Generelle Optimierungen analysieren in ZMK-Firmware (Open BLE + Open 2.4 GHz Dongle, Womier SK75)

### 1. Flash-Optimierung
- [ ] Speicherverbrauch mit `west build -t rom_report` und `riscv64-zephyr-elf-nm --size-sort` (analog `arm-none-eabi-nm --size-sort`) analysieren
- [ ] Logging, Konsole & Debug komplett deaktivieren (`CONFIG_LOG=n`, `CONFIG_ZMK_USB_LOGGING=n`, `CONFIG_PRINTK=n`, `CONFIG_CONSOLE=n`, `CONFIG_ASSERT=n`, `CONFIG_BOOT_BANNER=n`)
- [ ] Größen- und Linker-Optimierungen aktivieren (`CONFIG_SIZE_OPTIMIZATIONS=y`, `CONFIG_LTO=y`)
- [ ] Ungenutzte Subsysteme/Features entfernen (`CONFIG_ZMK_STUDIO=n`, `CONFIG_ZMK_MOUSE=n`, `CONFIG_ZMK_POINTING=n`, `CONFIG_ZMK_DISPLAY=n`, `CONFIG_ZMK_RGB_UNDERGLOW=n`, `CONFIG_USB_CDC_ACM=n`, nicht benötigte BLE-GATT-Services)
- [ ] Schlanke C-Library (`CONFIG_MINIMAL_LIBC=y` bzw. minimales Picolibc ohne Float-`printf`) testen

### 2. RAM-Optimierung
- [ ] RAM-Belegung mit `west build -t ram_report` analysieren
- [ ] BLE-Limits auf realen Bedarf reduzieren (`CONFIG_BT_MAX_CONN`, `CONFIG_BT_MAX_PAIRED`, RX/TX-Buffer und MTU-Größen)
- [ ] Thread-Stacks, Workqueues und Heap (`CONFIG_MAIN_STACK_SIZE`, `CONFIG_SYSTEM_WORKQUEUE_STACK_SIZE`, `CONFIG_HEAP_MEM_POOL_SIZE`) nach Messung auf sichere Minimalwerte kürzen *(Hinweis: B91-`CONFIG_STACK_SENTINEL` beachten)*
- [ ] Ungenutzte Event-Queues, Treiber-Instanzen und Puffer im 2.4-GHz-/Matrix-Treiber reduzieren

### 3. Reaktionszeit nach Deep Sleep verbessern
- [ ] `CONFIG_ZMK_IDLE_SLEEP_TIMEOUT` stark erhöhen (z. B. `7200000` ms) oder `CONFIG_ZMK_SLEEP=n` testen, damit die Tastatur im schnellen Idle-Sleep (RAM-Retention) bleibt; dabei Ruhestrom prüfen
- [ ] `CONFIG_ZMK_IDLE_TIMEOUT` sinnvoll konfigurieren (z. B. `30000` ms)
- [ ] Kaltstart-Verzögerungen eliminieren (USB-CDC/Logging aus, Bootloader-Wartezeit prüfen, unnötige Peripherie-Initialisierung beim Boot vermeiden)
- [ ] Wakeup-Pufferung und schnellen Reconnect im 2.4-GHz-Treiber sowie Fast-Advertising im BLE-Stack prüfen, damit der erste Tastendruck nicht verloren geht

### 4. Generelle Code- & Treiber-Optimierungen
- [ ] Devicetree und Kconfig von ungenutzten Peripherie-Treibern (UART, I2C, SPI, ADC, ungenutzte GPIOs) bereinigen und Pins stromsparend konfigurieren
- [ ] Open-2.4-GHz- und Open-BLE-Treiber auf blockierende Delays, unnötige Polling-Loops und redundante Codepfade prüfen
- [ ] `kscan`-Matrix-Scan (Interrupt-basiert im Idle) und Debounce-Zeiten (`CONFIG_ZMK_KSCAN_DEBOUNCE_*`) auf minimale Latenz abstimmen
- [ ] Flash-Schreibzugriffe über `CONFIG_ZMK_SETTINGS_SAVE_DEBOUNCE` bündeln, um NVS/LittleFS klein und Bootzeiten kurz zu halten

---

## Released in `v0.5.0`

### Umgesetzt auf `sk75-iso-de` (`v0.5.0`)
- [x] **Automatische MCUboot-Image-Version (`FW_VERSION`):** `build.sh` und `release.yml` leiten `CONFIG_MCUBOOT_IMGTOOL_SIGN_VERSION` automatisch aus dem Git-Tag ab (statt fest `0.4.0` aus `conf/app.conf`), damit WebFlasher & Live Keyboard Settings die echte installierte Version anzeigen. (`cd8da9a`)
- [x] **Board-agnostische Web-Tools:** Config-Seite als **„Live Keyboard Settings“**, klare Connectivity-Labels `(USB + BLE + 2.4G Dongle)` und 4-Dropdown Multi-Release-Picker (Keyboard / Layout / Connectivity / Release inkl. Vorversionen) im WebFlasher. (`1c16c11`, `f7cfdc9`, `cd8da9a`)
- [x] **Automatische `-testing`-Pre-Releases (`--test-image` + manuelles Confirm im WebFlasher):** `.github/workflows/release.yml` erkennt `-testing`/`-rc`/`-beta`/`-alpha`-Tags, baut alle 8 Varianten mit `--test-image`, setzt `"test_image": true` im `manifest.json` und veröffentlicht als GitHub `--prerelease`. `web/flasher/index.html` zeigt das gelbe Confirm-Banner. (`0e8f127`)
- [x] **OTA Bridge board-agnostisch benannt (`ZMK OTA Bridge`):** `conf/ota-bridge.conf`, `web/flasher/index.html` & `docs/protocols.md` umgestellt. (`c92154c`)
- [x] **2,4-GHz-RF-Treiber (`zmk/src/rf_24g/radio_b91.c`, `zmk_24g.c`, Group 67, `web/config/index.html`):** Nutzt `rf_start_stx2rx()` aus `hal_telink/rf.c` direkt, exponiert `rf24g.rssi` (RO, dBm) & `rf24g.tx_power` (RW: `0 / +3 / +5.7 / +9.1 dBm`) hinter `#ifdef CONFIG_RAINY75_RF_24G`. (`838ee1b`)
- [x] **WebFlasher Tab 3 Upgrades (`web/flasher/index.html` + `test-node.mjs`):** ZMK Settings Backup & Restore (32 KB NVS `0xF0000..0xF7FFF`), ZMK Combined Backup & Restore (~400 KB ≤ 504 KB), frühzeitige `> 504 KB`-Warnung bei `file-combined-fw`, Quellenhinweis zur Stock-`.bin`, lokaler Browser-`TLNK`-Extractor für Hersteller-`.exe` und lokaler Womier SK75 V0104 ANSI → ISO-DE 82-LED Delta-Patcher (`.bin` & In-Place-`.exe` inkl. PE-Checksumme bei `0xD8`). (`e5fcd90`)
- [x] **Neues Web-Tool: ZMK Serial Monitor (`web/console/index.html` + Kachel auf `web/index.html`):** Web Serial (`1d50:615e`, 115 200 Baud), Timestamps, Log-Level-Farben, Filter/Suche, Pause/Auto-Scroll, Copy & `.log`-Download, Studio-Port-Warnung & SMP-Frame-Filterung. (`c60cec0`)
- [x] **Neues Web-Tool: Latency Benchmark — USB vs. 2,4 GHz vs. BLE (`web/bench/index.html` + Kachel auf `web/index.html` + Group 67 `cmd 5` `F24`-Trigger + `reverse/tools/bench_latency.py`):** Automatisierter Benchmark mit Jitter, `RTT_serial / 2`-Kalibrierung, Min/Median/P95/P99/SD & Transport-Differenzen sowie Windows-`WM_INPUT`-Skript. (`d1dd011`)

---

## Backlog / Ideen (spätere Releases)

- [ ] **Liste potenziell kompatibler TLSR9511-/Evision-Tastaturen (Discoverability / Google-Suche):** Online recherchieren, welche weiteren Tastaturen auf derselben Telink-TLSR9511-/B91- + Evision-(`320F:5055` / `320F:5088`)-Basis aufbauen, und diese als eigene Übersicht (mit klarem Status „verifiziert“ vs. „potenziell kompatibel / ungetestet“) in `README.md` / `docs/` auflisten, damit Besitzer dieser Boards das Repository über die Suche finden.
- [ ] **Weitere TLSR9511-Boards & Layouts:** Dank orthogonaler Build-Flags (`--rainy75`/`--sk75` + `--iso`/`--ansi` + `--rf24g`) bei Bedarf neue Boards ergänzen.
- [ ] **Hardware-Verifikation offener Targets:**
  - [x] Rainy 75 Pro ANSI + 2,4 GHz Dongle (`--rainy75 --ansi --rf24g`): Community-getestet (`Fn+F4`-Pairing + alle Tasten über Original-Dongle `320F:5088` von `@cynagenautes` & voller WebFlasher-First-Time-Install + Deep Sleep + `.exe`-Restore von `@amcnutt1996` in [PR #64](https://github.com/scholzri/rainy75-zmk/pull/64#issuecomment-7894653267))
  - [ ] Rainy 75 Pro ISO-DE + 2,4 GHz Dongle (`--rainy75 --iso --rf24g`)
  - [x] Womier SK75 ANSI (`--sk75 --ansi` / `--rf24g`): Community-getestet & `Fn`/`RCtrl`-Fix von `@Pristavkin` ([PR #1](https://github.com/jfiedelak/rainy75-sk75-zmk/pull/1))
- [ ] **Optionales NKRO unter Windows (Upstream [PR #61](https://github.com/scholzri/rainy75-zmk/pull/61)):** Falls Compact NKRO (`>6` Tasten gleichzeitig) angeboten werden soll, Patch `0010-zmk-b91-usb-nkro-short-packet.patch` übernehmen (verhindert Windows Code 10 bei 96-Byte-Deskriptor).
- [ ] **Live Keyboard Settings (mcumgr Group 67):** Ggf. weitere optionale 2,4-GHz-Aktionen (z. B. Pairing-Trigger / Pair-Reset).
- [ ] **BLE-Maus-Host / KVM-Passthrough (z. B. Logitech M720 über ZMK-Profile umschalten):**
  - **Ziel:** Eine externe BLE-Maus (Zielgerät: Logitech M720 Triathlon) direkt per Bluetooth mit der Womier SK75 koppeln (ZMK agiert als BLE HID Host / HOGP-Client). Eingehende Maus-HID-Reports werden über das ZMK-Pointing-Subsystem an das aktuell gewählte USB- oder BLE-Profil (`&bt BT_SEL`) weitergeleitet, sodass Tastatur und Maus gemeinsam zwischen PCs umgeschaltet werden.
  - **Technischer Ansatz:** Community-Modul `tadakado/zmk-ble-mouse-host` evaluieren und integrieren (alternativ prüfen, ob offizieller ZMK-Support aus [ZMK Issue #2395](https://github.com/zmkfirmware/zmk/issues/2395) inzwischen verfügbar ist).
  - **Kompatibilitätshinweise (Repo-Stand TLSR9511 / B91, ZMK `27afcb11` / Zephyr `4.1.0`):**
    - **Haupt-Blocker (`openll` BLE-Controller):** Der Standard-BLE-Link-Layer (`zmk/drivers/bluetooth/openll/`) unterstützt aktuell **nur die Peripheral-Rolle** (bis zu 3–5 Peripheral-Links, kein Scanner / Initiator / `CONFIG_BT_CENTRAL`). Für `zmk-ble-mouse-host` müsste entweder `openll` um BLE-Central-Multi-Role erweitert werden oder der optionale proprietäre Telink-Blob (`--blob`, derzeit nur 1 Peripheral-Link, nicht mit `--rf24g` kombinierbar) auf Multi-Role geprüft werden.
    - **Speicher-Reserven:** Flash im 448-KB-MCUboot-Slot 0 bietet noch ca. ~108 KB Reserve (`~340 KB` belegt mit `--rf24g`). DLM-SRAM ist mit `openll` (3× 251-Octet-Queues) bereits zu ~104 KB von 128 KB belegt — bei `+1` BLE-Link und `CONFIG_ZMK_POINTING` wird voraussichtlich Buffer-/Queue-Tuning nötig.
    - **Build-Flag & Koexistenz mit `--rf24g`:** Als eigenes, opt-in Build-Flag **`--ble-mouse`** (bewusst **exklusiv zu `--rf24g`** in `build.sh`, da der B91 nur ein gemeinsames 2,4-GHz-Radio besitzt und `--rf24g` ohnehin exklusiv für den Dongle-Modus gedacht ist). Vorteil: Ohne `--rf24g` sind ~11 KB Flash zusätzlich frei und **`Fn+F4`** steht exakt wie beim 2,4-GHz-Dongle für die Maus zur Verfügung!
  - **Offene Arbeitspakete:**
    - [ ] Prüfen, ob der MCU/Zephyr-BLE-Stack im SK75-Port simultanen BLE-Central- und Peripheral-Betrieb (Multi-Role) unterstützt (insbesondere Erweiterbarkeit von `openll` vs. `--blob`) und ausreichend Flash/RAM bietet.
    - [ ] Modul `tadakado/zmk-ble-mouse-host` in `west.yml` einbinden und Kompatibilität mit dem gepinnten ZMK-Stand (`27afcb11` / Zephyr `4.1.0`) testen.
    - [ ] Optionales Build-Flag `--ble-mouse` in `build.sh` (gegenseitig exklusiv zu `--rf24g`), Kconfig anpassen: `CONFIG_ZMK_POINTING=y` aktivieren sowie `CONFIG_BT_MAX_CONN` und `CONFIG_BT_MAX_PAIRED` jeweils um `+1` erhöhen.
    - [ ] Keymap-Bindings & LED-Feedback auf **`Fn+F4`**: z. B. halten ≥ 2 s startet BLE-Scan/Pairing-Modus zur Maus (LED auf `F4` blinkt z. B. cyan/violett während der Suche, dauerhaft bei verbundener Maus), Clearing/Toggle-Option ergänzen.
    - [ ] Funktionstest mit Logitech M720 (Bewegung, Klicks, Scrollrad, Profilwechsel zwischen Hosts, Wake-up aus Sleep).
  - **Bekannte Einschränkungen / Risiken (zur späteren Abwägung):**
    - Erhöhter Akkuverbrauch durch zusätzliche aktive BLE-Central-Verbindung und ~90–125 Hz Maus-Polling.
    - Double-Hop-Latenz (`Maus -> Tastatur -> PC`).
    - Logi Options+ und proprietäre HID++-Funktionen (z. B. Daumen-Gestentaste, ggf. horizontales Kippen des Mausrads) funktionieren voraussichtlich nicht, da der Host nur den kombinierten ZMK-HID-Deskriptor sieht.
    - Einmaliges Neu-Pairing der Tastatur an allen Hosts erforderlich, sobald sich der HID-Deskriptor durch `CONFIG_ZMK_POINTING` ändert.

---

## Upstream PRs (`scholzri/rainy75-zmk`)

- [ ] PR-Branches (`fix/safety-hardening`, `feat/zmk-studio-ux`, `feat/rf24g-dongle`, `feat/sk75-iso`) bei Gelegenheit mit den letzten Verbesserungen abgleichen.
