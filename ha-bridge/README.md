# ZMK Thread Bridge for Home Assistant

Empfängt die kompakten Matter-1.3-Switch-Events (`0x003B`) deiner ZMK-OpenThread-Tastatur über IPv6-UDP (`[::]:45541`, Multicast `ff03::1` oder Unicast) und feuert sie direkt als natives Home-Assistant-Event **`zmk_thread_button`**.

## 1. Thread-Netzwerk per USB auf die Tastatur übertragen
1. In Home Assistant: **Einstellungen → Geräte & Dienste → Thread → Konfigurieren → Bevorzugtes Netzwerk (`i`)** → **Active dataset TLVs** (Hex-String) kopieren.
2. Im Browser **`web/thread/index.html`** öffnen (Chrome/Edge) → **Connect USB (Console)** → Dataset einfügen → **Save Dataset to Keyboard & Join Thread**.
3. Sobald **Attached = YES** erscheint, kannst du direkt mit **Test Button 1 (Short)** ein echtes Paket über Thread testen.

## 2. Bridge starten

### Option A: Als lokales Home Assistant Add-on (empfohlen)
1. Den Ordner `ha-bridge/` nach `/addons/zmk_thread_bridge/` auf dein Home-Assistant-System kopieren.
2. In Home Assistant: **Einstellungen → Add-ons → Add-on Store → (⋮) Auf Updates prüfen** → **ZMK Thread Bridge** installieren & starten (`SUPERVISOR_TOKEN` wird automatisch genutzt).

### Option B: Standalone (Linux / Windows / Raspberry Pi)
```bash
python3 ha-bridge/zmk_thread_bridge.py \
  --ha-url http://homeassistant.local:8123 \
  --ha-token DEIN_LONG_LIVED_ACCESS_TOKEN
```
Zum reinen Testen ohne HA-Token:
```bash
python3 ha-bridge/zmk_thread_bridge.py --dry-run
```

## 3. Beispiel-Automation in Home Assistant
```yaml
alias: "ZMK OpenThread Button 1 -> Desk Lamp"
trigger:
  - platform: event
    event_type: zmk_thread_button
    event_data:
      button: 1
      action: short_release
action:
  - service: light.toggle
    target:
      entity_id: light.schreibtisch
```
Verfügbare `action`-Werte: `initial_press`, `short_release` (< 600 ms), `long_release` (>= 600 ms).
