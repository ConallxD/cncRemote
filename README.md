# CNC Remote (doodaa)

> Wi-Fi phone pendant for Kew-1325 CNC router / NC Studio.

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
![Phase](https://img.shields.io/badge/phase-1%20(dev%20web%20app)-blue)

An **ESP32-S3 USB HID keyboard bridge** that plugs into your CNC PC. A phone web app over Wi-Fi lets you jog the machine and trigger NC Studio keyboard shortcuts while standing at the workpiece.

**The primary workflow is Z touch-off and origin setting.** The interface is designed around this — not as a generic CNC control panel.

---

## Features

- ✅ **USB HID keyboard** — Plugs into CNC PC, no drivers needed (Windows 7+)
- ✅ **Station mode Wi-Fi** — Connects to workshop AP, never creates SoftAP
- ✅ **Mobile web app** — Served from the ESP32, no internet or cloud required
- ✅ **Hold-to-jog** — Motion only while finger is on the button
- ✅ **X/Y d-pad** — Intuitive directional controls with orientation graphic
- ✅ **Z touch-off** — Vertical jog, tap, and Z-only calibrate
- ✅ **Origin macros** — F6, Shift+F6, Go to origin — all with 1.5s hold protection
- ✅ **Start/Stop** — Toggle buttons with hold protection
- ✅ **Safety state machine** — Heartbeat timeout, max hold, auto-disarm
- ✅ **OLED display** — IP, PIN, state, jog progress on the dongle itself
- ✅ **Single controller** — One phone at a time, others read-only
- ✅ **Machine profiles** — Semantic actions mapped to HID key sequences
- ✅ **In-app runbook** — Operator guide always available

## Hardware

| Component | Detail |
|-----------|--------|
| **MCU** | [LILYGO T-Dongle S3](https://www.aliexpress.com/item/1005013558462509.html) (ESP32-S3) |
| **USB** | Native USB OTG — HID keyboard, no driver |
| **Wi-Fi** | 2.4 GHz station mode (WPA2-PSK) |
| **Display** | Built-in 128×64 OLED (I2C) |
| **Input** | BOOT button (GPIO 0) — available for panic |
| **LED** | NeoPixel (GPIO 21) — optional status |

### Bill of Materials

- 1× LILYGO T-Dongle S3 (~$12-15)
- 1× USB-C cable (to CNC PC)
- That's it. The T-Dongle plugs directly in.

## Safety

> ⚠ **This device sends keyboard shortcuts only.**
>
> - It **cannot** read NC Studio state or machine position
> - It **cannot** stop the machine independently
> - The physical **E-stop** is always the primary safety device
> - Never describe this as an emergency stop
> - Motion only occurs while a button is physically held
> - All keys release on: finger lift, browser blur, Wi-Fi loss, heartbeat timeout

See [Safety Model](docs/ARCHITECTURE.md#safety-model) for full details.

## Quick Start (Web App Development)

You can develop and test the entire web UI without any hardware:

```bash
# Install dependencies
pip install websockets

# Start the mock doodaa server
python dev/mock_server.py

# Open in your browser
open http://localhost:8000

# Pairing PIN: 1234
```

The mock server simulates the ESP32's WebSocket state machine — you can arm, jog, trigger macros, and test all safety behaviours right from your browser.

## Build & Flash (ESP32)

```bash
# 1. Clone and enter firmware directory
cd firmware

# 2. Copy and configure Wi-Fi credentials
cp ../secrets.example.h include/secrets.h
# Edit include/secrets.h with your workshop Wi-Fi

# 3. Build and upload firmware
pio run -t upload

# 4. Upload web UI to LittleFS
pio run -t uploadfs

# 5. Open serial monitor to find IP address
pio device monitor
```

> **Prerequisites:** [PlatformIO](https://platformio.org/) installed in VS Code or CLI.

## Validation

Before using on the real CNC machine, complete the [HIL Checklist](docs/HIL_CHECKLIST.md). This validates every keycode, safety behaviour, and workflow step with the machine in a safe state.

The shipped profile defaults to `validated: false` — the UI shows a warning until you complete validation and set `validated: true` in the profile.

## Documentation

| Document | Description |
|----------|-------------|
| [Architecture](docs/ARCHITECTURE.md) | System design, protocol, state machine, safety model |
| [Operator Runbook](docs/OPERATOR_RUNBOOK.md) | End-user guide for the Z touch-off workflow |
| [HIL Checklist](docs/HIL_CHECKLIST.md) | Hardware validation — run before real CNC use |
| [Development](docs/DEVELOPMENT.md) | Local dev with the mock server |
| [In-App Runbook](firmware/data/runbook.html) | Always-available guide served from the ESP32 |

## Project Structure

```
cncRemote/
├── firmware/
│   ├── platformio.ini          # Board: LILYGO T-Dongle S3
│   ├── src/main.cpp            # Firmware entry point
│   ├── include/                # C++ headers
│   │   ├── secrets.h           # Wi-Fi creds (gitignored)
│   │   ├── Profile.h           # Key mapping profile
│   │   ├── StateMachine.h      # Safety state machine
│   │   └── DisplayManager.h    # OLED display control
│   ├── src/DisplayManager.cpp  # OLED rendering
│   └── data/                   # Web UI (LittleFS)
│       ├── index.html, style.css, app.js
│       └── runbook.html
├── dev/
│   └── mock_server.py          # Local dev server
├── docs/
│   ├── ARCHITECTURE.md
│   ├── HIL_CHECKLIST.md
│   ├── OPERATOR_RUNBOOK.md
│   └── DEVELOPMENT.md
├── secrets.example.h
├── README.md
└── LICENSE
```

## License

MIT — see [LICENSE](LICENSE).