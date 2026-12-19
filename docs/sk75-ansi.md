# Womier SK75 ANSI (`--sk75 --ansi`)

![Womier SK75 ANSI: Fn and Ctrl right of Space](images/sk75-ansi.jpg)

Build:

    ./build.sh -a --sk75 --ansi            # USB + BLE + RGB
    ./build.sh -a --sk75 --ansi --rf24g    # + 2.4 GHz dongle

## Bottom row

The SK75 ANSI has two keys right of Space, at matrix `RC(5,10)` and `RC(5,11)`.
`RC(5,9)` is not populated. They differ from the SK75 ISO-DE:

| Matrix | SK75 ANSI | SK75 ISO-DE |
|---|---|---|
| `RC(5,10)` | **Fn** (`&mo 1`) | AltGr (`&kp RALT`) |
| `RC(5,11)` | **RCtrl** (`&kp RCTRL`) | Fn (`&mo 1`) |

Up to v0.5.0 the ANSI build used the ISO-DE row, so the Fn key sent Right Alt
and the RCtrl key acted as Fn.

The LED map does not change: LEDs follow key position, not function.
