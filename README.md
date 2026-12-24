# CNC Remote (doodaa)

Wi-Fi phone pendant for Kew-1325 CNC router / NC Studio.

An **ESP32-S3 USB HID keyboard bridge** — the [LILYGO T-Dongle S3](https://www.aliexpress.com/item/1005013558462509.html) plugs into the CNC PC and presents itself as a standard USB keyboard. A phone web app, served by the ESP32 over Wi-Fi, lets the operator jog the machine and trigger NC Studio keyboard shortcuts while standing at the machine.

## Hardware

- **MCU:** ESP32-S3 (LILYGO T-Dongle S3)
- **USB:** Native USB OTG — enumerates as HID keyboard, no driver needed (Windows 7+)
- **Wi-Fi:** 2.4 GHz station mode (connects to workshop AP, never creates SoftAP)

## Project Structure

```
firmware/
├── platformio.ini          # PlatformIO config (T-Dongle S3)
├── src/main.cpp            # ESP32 firmware
├── include/
│   ├── secrets.h           # Wi-Fi credentials (gitignored)
│   ├── Profile.h           # NC Studio key profile
│   └── StateMachine.h      # Safety state machine
└── data/                   # Web UI (served from LittleFS)
    ├── index.html
    ├── style.css
    ├── app.js
    └── runbook.html
dev/
└── mock_server.py          # Local dev server (HTTP + WebSocket mock)
docs/
├── HIL_CHECKLIST.md        # Hardware validation checklist
└── OPERATOR_RUNBOOK.md     # Operator guide
```

## Quick Start (Web App Dev)

```bash
pip install websockets
python dev/mock_server.py
# Open http://localhost:8000
# Pairing PIN: 1234
```

## Build & Flash

```bash
cd firmware
cp ../secrets.example.h include/secrets.h
# Edit include/secrets.h with your Wi-Fi credentials
pio run -t upload
pio run -t uploadfs   # Upload web UI to LittleFS
```

## Safety

This device sends **keyboard shortcuts only**. It cannot read NC Studio state, cannot stop the machine independently, and must never be described as an emergency stop. The physical E-stop is always the primary safety device.

## License

MIT