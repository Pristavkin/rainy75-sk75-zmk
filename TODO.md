# ToDo & Release Backlog

Sammel-Liste für kleine Fixes, UX-Verbesserungen und Ideen, damit wir nicht für jede Kleinigkeit ein neues Release bauen müssen, sondern Änderungen sauber für das nächste Release bündeln.

---

## Next Release (`v0.5.0-testing` → `v0.5.0`)

### Bereits auf `sk75-iso-de` umgesetzt (wartet auf nächstes Release-Tag)
- [x] **Automatische MCUboot-Image-Version (`FW_VERSION`):** `build.sh` und `release.yml` leiten `CONFIG_MCUBOOT_IMGTOOL_SIGN_VERSION` automatisch aus dem Git-Tag ab (statt fest `0.4.0` aus `conf/app.conf`), damit WebFlasher & Live Keyboard Settings die echte installierte Version anzeigen. (`cd8da9a`)
- [x] **Board-agnostische Web-Tools:** Config-Seite als **„Live Keyboard Settings“**, klare Connectivity-Labels `(USB + BLE + 2.4G Dongle)` und 4-Dropdown Multi-Release-Picker (Keyboard / Layout / Connectivity / Release inkl. Vorversionen) im WebFlasher. (`1c16c11`, `f7cfdc9`, `cd8da9a`)

### Noch umsetzen vor `v0.5.0-testing`
- [ ] **Automatische `-testing`-Pre-Releases (`--test-image` + manuelles Confirm im WebFlasher):**
  - `.github/workflows/release.yml`: Erkennt Tags mit Suffix `-testing` / `-rc` / `-beta` / `-alpha` (z. B. `v0.5.0-testing`) automatisch → baut alle Varianten mit **`--test-image`** (kein Auto-Confirm!), markiert `manifest.json` mit `"test_image": true` und veröffentlicht als GitHub **Pre-release** (`--prerelease`). Erst das finale Tag (`v0.5.0`) baut wieder normale Auto-Confirm-Release-Images.
  - `web/flasher/index.html`: Zeigt bei `test_image: true` ein klares gelbes Info-Banner an, dass das Image nach dem ~12 s MCUboot-Swap im WebFlasher per **„Confirm Running Image“** bestätigt werden muss (sonst automatischer Rollback zu Slot 0 bei Reset).
- [ ] **OTA Bridge board-agnostisch benennen (`ZMK OTA Bridge`):**
  - `conf/ota-bridge.conf`: `CONFIG_ZMK_KEYBOARD_NAME="ZMK OTA Bridge"` (statt `"Rainy 75 Bridge"`).
  - `web/flasher/index.html` & `docs/protocols.md`: Texte/Logs auf `ZMK OTA Bridge` aktualisieren (Hinweis: erst kurz vor dem `v0.5.0-testing`-Release auf GitHub Pages deployen, damit der Hinweis zu `bridge_ota.bin` passt).
- [ ] **WebFlasher Tab 3 — praxisnahe Backups statt reinem 1016-KB-Full-Dump:**
  - **ZMK Settings Backup & Restore (32 KB NVS, `0xF0000..0xF7FFF`):** Sichert & stellt ZMK-Studio-Keymaps, BLE-Pairings, 2,4-GHz-Pairing und Live-Keyboard-Settings in ~1–2 s direkt über `flash_mgmt` (Group 64) wieder her (mit anschließendem Reboot, ohne Bootloader/Firmware/Kalibrierung anzufassen).
  - **ZMK Combined Backup & Restore (MCUboot + aktives Slot 0, ~400 KB ≤ 504 KB):** Statt eines 1016-KB-Gesamtdumps direkt ein sofort wieder einspielbares `combined.bin` dumpen (funktioniert sowohl im WebFlasher Schritt 3 / Tab 3 als auch für SWS-Recovery).
  - **Frühzeitige Größenprüfung bei lokaler Dateiauswahl (`file-combined-fw`):** Sofort beim Auswählen einer zu großen Datei (> 504 KB, z. B. 1016-KB-Dump) klar warnen, nicht erst beim Klick auf *Flash*.
  - **Klarer Hinweis zur Herkunft der Stock-`.bin` in Tab 3:** Kurz erklären, dass eine `stock.bin` entweder aus Schritt 2 (*Download Stock Backup* nach dem Bridge-Flash) stammt oder aus einer Hersteller-USB-OTA-`.exe` extrahiert werden muss (Rainy 75: Wobkey-Wiki; Womier SK75: offizieller Womier-Discord).
  - **Lokaler `TLNK`-Extractor für Hersteller-USB-OTA-`.exe` in Tab 3 (100 % lizenzsauber):** Nutzer wählt eine selbst beim Hersteller geladene Updater-`.exe` lokal im Browser aus; der WebFlasher scannt die Datei lokal im RAM nach einem gültigen `KNLT`-Header + `ota_size` + verifizierter CRC-32 und extrahiert die `stock.bin` direkt für den Restore (null proprietäre Binaries im Repo).
- [ ] **Neues Web-Tool: ZMK Serial Monitor (`web/console/index.html` + Karte auf `web/index.html`):**
  - Schlanker Browser-Serial-Monitor über Web Serial (Filter auf USB `1d50:615e`, 115 200 Baud) für Live-ZMK-Debug-Logs auf dem jeweils eigenen COM-Port.
  - Komfort-Features: Timestamps, Farbcodierung nach Log-Level (`<inf>`, `<wrn>`, `<err>`, `<dbg>`), Filter/Suche, Pause/Auto-Scroll, Copy & `.log`-Download, automatischer Hinweis falls der ZMK-Studio-Port statt des Console-Ports gewählt wurde (und Ausblenden/Markieren von binären SMP-Frames).
- [ ] **Optionales Web-Tool / Tab-3-Helfer: Womier SK75 V0104 Stock ANSI → ISO-DE 82-LED Patcher (100 % lizenzsauber):**
  - Lokaler Browser-Delta-Patcher (nur ~188 Bytes Delta + Telink-CRC-32-Recompute, verifiziert gegen SHA-256 der originalen `SK75_V0104_ORIGINAL.bin`, **ohne** Stock-Firmware zu hosten) für Nutzer, die auf der Stock-Firmware bleiben/zurückkehren möchten und die defekte ANSI-LED-Matrix auf einer ISO-DE SK75 korrigieren wollen.
  - **In-Place-`.exe`-Patching:** Unterstützt direkt die originale `SK75-CS7B96-V0104-….exe` (Firmware liegt unkomprimiert ab `0xCA0B`, keine Authenticode-Signatur, gleiche Länge `119 988 B`, nur 4-Byte-PE-Checksumme bei `0xD8` neu berechnen) → erzeugt eine direkt ausführbare gepatchte `.exe` ganz ohne `"telink"`-Passwort und manuelle `.bin`-Auswahl.
- [ ] **Neues Web-Tool: Latency Benchmark — USB vs. 2,4 GHz vs. BLE (`web/bench/index.html` + Karte auf `web/index.html`):**
  - **Automatisierter USB-Trigger → HID-Benchmark:** Web Serial triggert über einen kleinen mcumgr-/Console-Befehl N (z. B. 100–200) synthetische Tastendrücke (z. B. `F24`) mit zufälligem Jitter durch den aktiven Transport (USB / 2,4 GHz / BLE) und misst auf derselben PC-Uhr die Zeit bis zum echten `keydown`-Event abzüglich kalibriertem USB-Serial-Hinweg (`RTT_serial / 2`).
  - **Statistik & Vergleich:** Zeigt Min / Median / P95 / P99 / Jitter und direkte Differenzen (`2.4 GHz − USB`, `BLE − USB`) sowie optionalen Hardware-Roundtrip (Keypress → `ScrollLock`-HID-LED-Report zurück auf dem 16-MHz-B91-`stimer`) und interne Matrix-Scan-/Debounce-Zeit.
  - *(Optional begleitendes Python-`WM_INPUT`-Skript für maximale Sub-ms-Raw-Input-Präzision ohne Browser-Timer-Coarsening.)*
- [ ] **2,4-GHz-RF-Treiber (`zmk/src/rf_24g/radio_b91.c`) — Verbesserungen aus `hal_telink` / `ieee802154_b91.c`:**
  - **`rf_start_stx2rx()` aus `hal_telink/rf.c` direkt nutzen** statt 4 Roh-Register-Writes + eigener `b91_dma_addr()`-Funktion (sauberer & upstream-freundlicher).
  - **2,4-GHz-RSSI-Diagnose (dBm):** Empfangspegel aus dem RX-DMA-Trailer (`rf_pri_esb_dma_rx_offset_rssi`) auslesen und optional per mcumgr Group 67 (`rf24g.rssi`, RO) in *Live Keyboard Settings* anzeigen.
  - **Konfigurierbare 2,4-GHz-TX-Sendeleistung (`rf_set_power_level_index`):** Akku-sparende Leistungsstufen (`0 dBm`, `+3 dBm`, `+5.7 dBm`, `+9.1 dBm` Default) statt fest `+9.11 dBm`, optional als Runtime-Setting (`rf24g.tx_power`).

---

## Backlog / Ideen (spätere Releases)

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
