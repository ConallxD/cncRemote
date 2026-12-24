# Architecture

## System Overview

```
┌──────────────┐     Wi-Fi STA     ┌──────────────┐     Native USB     ┌──────────┐
│  Phone       │ ◄──────────────► │  ESP32-S3    │ ◄──────────────► │  CNC PC  │
│  Browser     │    JSON/WS       │  (doodaa)    │    HID Keyboard   │ NC Studio│
│  Web App     │                  │              │                   │          │
└──────────────┘                  │   OLED       │                   │ Win 7    │
                                  │   Display    │                   └──────────┘
                                  └──────────────┘
```

The ESP32-S3 (LILYGO T-Dongle S3) acts as a **USB HID keyboard bridge**:
- Serves a mobile web UI over Wi-Fi (HTTP + WebSocket)
- Receives semantic commands (e.g. `zMinus`, `setOrigin`)
- Maps them to HID key sequences defined in the machine profile
- Sends keystrokes to the CNC PC via native USB

## Protocol

### Connection

1. Phone opens `http://<esp32-ip>` in browser
2. Page loads static assets from ESP32's LittleFS
3. JavaScript opens a WebSocket to `ws://<esp32-ip>:81`
4. ESP32 assigns the first client as the **controller**; others are read-only
5. If pairing is enabled, controller must send a PIN

### WebSocket Message Format

All messages are JSON with a `command` or `event` field:

**Client → Server (commands):**

| Command | Payload | Description |
|---------|---------|-------------|
| `pair` | `{ pin: "1234" }` | Pair with PIN |
| `arm` | `{}` | Arm controls |
| `disarm` | `{}` | Disarm and release all keys |
| `jog_start` | `{ action: "zMinus", tap: false }` | Start jogging an axis |
| `jog_keepalive` | `{ action: "zMinus" }` | Extend jog lease |
| `jog_stop` | `{ action: "zMinus" }` | Stop jogging |
| `action` | `{ action: "setOrigin" }` | Execute a macro action |
| `heartbeat` | `{}` | Keepalive ping |

**Server → Client (events):**

| Event | Payload | Description |
|-------|---------|-------------|
| `state` | `{ state: "armed", armed: true, jogging: false }` | State update |
| `pairing_required` | `{}` | Server requests pairing |
| `pairing_ok` | `{}` | Pairing accepted |
| `pairing_denied` | `{}` | Wrong PIN |
| `num_lock` | `{ on: true }` | Host NumLock state |
| `macro_complete` | `{ action: "setOrigin" }` | Macro finished |
| `error` | `{ message: "..." }` | Error condition |

## State Machine

```
                   ┌──────────┐
                   │DISCONNECT│◄──── Wi-Fi lost, no client
                   └────┬─────┘
                        │ WebSocket connected
                   ┌────▼─────┐
          ┌───────►│   READY  │◄───────┐
          │        │(DISARMED)│        │
          │        └────┬─────┘        │
          │             │ arm          │ disarm / complete
          │        ┌────▼─────┐        │
          │        │  ARMED   ├────────┘
          │        └────┬─────┘
          │         ┌───┴───┐
          │         │       │
     ┌────▼────┐ ┌──▼───┐ ┌▼──────┐
     │ JOGGING │ │MACRO │ │STOP/  │
     │(hold to │ │(1.5s │ │DISARM │
     │  jog)   │ │ hold)│ │button │
     └─────────┘ └──────┘ └───────┘
```

### State Transitions

| From | To | Trigger |
|------|----|---------|
| DISCONNECTED | READY | WebSocket connected |
| READY | ARMED | Preflight complete + arm command |
| ARMED | JOGGING | Jog start (hold-to-jog) |
| ARMED | MACRO | Action command (origin, calibrate, start/stop) |
| JOGGING | ARMED | Release, timeout, heartbeat loss, stop command |
| MACRO | READY | Auto-disarm after completion |
| Any | READY | Disarm command, browser blur, Wi-Fi loss |
| Any | DISCONNECTED | WebSocket disconnect |

## Safety Model

1. **No motion without hold** — Jog keys are only pressed while the phone button is physically held. Release, slide-off, touch-cancel, browser blur, and page close all send keyup immediately.

2. **Heartbeat lease** — The phone must send `jog_keepalive` every 200ms while jogging. If the server doesn't receive one for 750ms, it releases all keys and disarms.

3. **Max hold timeout** — Jogging auto-stops after 8 seconds (configurable). The operator must release and press again.

4. **Auto-disarm on macro** — Origin actions and Start/Stop disarm the pendant after sending.

5. **No keys on boot** — The HID report is empty at boot. No keys are ever sent as a side effect of connecting, arming, or page load.

6. **Single controller** — Only one phone can control at a time. Others are read-only.

7. **STOP/DISARM** — Instantly releases all keys. Not mapped to an NC Studio command unless explicitly validated and labelled.

## Machine Profile

The profile maps semantic action names to HID key sequences:

```json
{
  "name": "ncstudio-classic",
  "validated": false,
  "requiresNumLock": true,
  "actions": {
    "xMinus":       [{ "keys": ["KP4"] }],
    "xPlus":        [{ "keys": ["KP6"] }],
    "yMinus":       [{ "keys": ["KP2"] }],
    "yPlus":        [{ "keys": ["KP8"] }],
    "zMinus":       [{ "keys": ["KP1"] }],
    "zPlus":        [{ "keys": ["KP9"] }],
    "tapZ":         [{ "keys": ["KP5"] }],
    "setOrigin":    [{ "keys": ["F6"] }],
    "setBasePoint": [{ "keys": ["SHIFT", "F6"] }],
    "zCalibrate":   [{ "keys": ["F6"] }],
    "goToOrigin":   [{ "keys": ["F7"] }],
    "start":        [{ "keys": ["F10"] }],
    "stop":         [{ "keys": ["F11"] }]
  }
}
```

Multiple steps per action are supported (e.g. `F6` then `Enter` if NC Studio opens a dialog). Profiles are defined as data — the firmware applies them generically.

## OLED Display

The T-Dongle S3's built-in 128×64 OLED cycles through:

| Screen | When | Shows |
|--------|------|-------|
| Boot | Power-on | Firmware version, board name |
| Diagnostic | After Wi-Fi connects | IP address, pairing PIN, profile name |
| Status | Normal operation | State (ARMED/DISARMED), NumLock status, profile validation |
| Jogging | During jog | Active axis + direction, hold timer progress bar |

## Project Structure

```
cncRemote/
├── firmware/               # ESP32-S3 firmware (PlatformIO)
│   ├── platformio.ini      # Board config, dependencies
│   ├── src/                # C++ source
│   ├── include/            # Headers
│   └── data/               # Web UI (LittleFS)
├── dev/                    # Development tools
│   └── mock_server.py      # Local mock server for web dev
├── docs/                   # Documentation
│   ├── ARCHITECTURE.md     # This file
│   ├── HIL_CHECKLIST.md    # Hardware validation
│   └── OPERATOR_RUNBOOK.md # End-user guide
├── secrets.example.h       # Wi-Fi config template
├── README.md
└── LICENSE
```