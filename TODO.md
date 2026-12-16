# ToDo & Release Backlog

Sammel-Liste für kleine Fixes, UX-Verbesserungen und Ideen, damit wir nicht für jede Kleinigkeit ein neues Release bauen müssen, sondern Änderungen sauber für das nächste Release bündeln.

---

## Next Release (`v0.5.0-testing` → `v0.5.0`)

### Bereits auf `sk75-iso-de` umgesetzt (wartet auf Tag `v0.5.0-testing`)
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
  - [x] Rainy 75 Pro ANSI + 2,4 GHz Dongle (`--rainy75 --ansi --rf24g`): Community-getestet (`Fn+F4`-Pairing + alle Tasten über Original-Dongle `320F:5088` bestätigt von `@cynagenautes` in [PR #64](https://github.com/scholzri/rainy75-zmk/pull/64#issuecomment-7760236121))
  - [ ] Rainy 75 Pro ISO-DE + 2,4 GHz Dongle (`--rainy75 --iso --rf24g`)
  - [ ] Womier SK75 ANSI (`--sk75 --ansi` / `--rf24g`)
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
