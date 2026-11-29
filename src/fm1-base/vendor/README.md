# Vendored code and data

Third-party material is kept here, separate from the platform sources in `src/fm1-base/`.
Paths in the build tools, tests and docs were updated for this layout; the flashing
protocol and the vendored flashing tools themselves were not changed.

| Path | What it is |
| --- | --- |
| `bsp/` | felucca-bsp, with the local FM-1 fixes |
| `bt/` | Optimist's own Bluetooth stack (BLE and BR/EDR) |
| `ble/` | the JieLi-library shim, BLE-MIDI service, WiFi glue and lwIP configuration |
| `fonts/` | Barlow, Terminus and Press Start 2P font sources |
| `licenses/` | Apache-2.0 and BSD-2-Clause texts shipped with packages that use those parts |
| `m-bootloader/` | the FM-1 recovery bootloader package the web installer can offer |
| `wavetables/cycles/`, `wavetables/main/` | raw WAV sources for the generated built-in tables |

See the root `THIRD_PARTY.md` for licences and provenance.
