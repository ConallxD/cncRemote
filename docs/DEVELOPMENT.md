# Web App Development

You can develop and test the entire phone UI locally without any ESP32 hardware. The mock server simulates the doodaa's WebSocket state machine, HID key events, and safety behaviours.

## Prerequisites

- Python 3.8+
- A modern browser (Chrome, Safari, Firefox)

## Quick Start

```bash
# Install the only dependency
pip install websockets

# Start the server
python dev/mock_server.py
```

```
── Mock Doodaa Ready ──
  URL: http://0.0.0.0:8000
  WS:  ws://0.0.0.0:8000
  Dir: .../firmware/data
  PIN: 1234
```

Open **http://localhost:8000** in your browser. Default pairing PIN: **1234**.

## Testing on Your Phone

```bash
# The server binds to 0.0.0.0 so it's reachable on your LAN.
# Find your machine's IP:
ipconfig getifaddr en0    # macOS
# or: hostname -I          # Linux
# or: ipconfig             # Windows
```

Then on your phone:
1. Connect to the **same Wi-Fi** as your dev machine
2. Open `http://<your-ip>:8000`
3. If it doesn't load, check your firewall isn't blocking port 8000

> **Tip:** Disable "auto-switch to mobile data" on your phone, otherwise it may route traffic over cellular and lose connection to the doodaa.

## What the Mock Server Does

The mock server (`dev/mock_server.py`) simulates the ESP32 pendant:

| Feature | Implementation |
|---------|---------------|
| **State machine** | READY → ARMED → JOGGING → MACRO → READY |
| **WebSocket** | Full JSON protocol (arm, disarm, jog_start, jog_stop, action) |
| **Pairing** | PIN-based controller assignment (default: `1234`) |
| **HID simulation** | Logs keydown/keyup to console |
| **Single controller** | First client is controller; others are read-only |
| **Heartbeat timeout** | Disarms after 750ms without heartbeat |
| **NumLock reporting** | Reports NumLock ON after successful pairing |
| **State broadcast** | Sends state to all connected clients |

## Project Structure (Web)

```
firmware/data/
├── index.html        # Main app shell with all views
├── style.css         # Mobile-first, high-contrast styles
├── app.js            # State machine, WebSocket, safety, UI bindings
└── runbook.html      # In-app operator runbook
```

## Working on the Web App

The static files are served directly from `firmware/data/`. Edit any file and reload the browser — no build step needed.

### Key Files

**`app.js`** — Main application logic:
- `CONFIG` — Timing constants (heartbeat, hold, cooldown)
- `PROFILE` — Machine profile with HID key mappings
- `State` — State machine enum
- `Cmd` / `Evt` — WebSocket protocol constants
- `connectWebSocket()` — WebSocket client with reconnection
- `arm()` / `disarm()` — Arming controls
- `startJog()` / `stopJog()` — Hold-to-jog with keepalive and max-hold timer
- `startMacro()` — Protected 1.5s hold actions
- `toggleMachineRun()` — Start/Stop toggle
- `setupJogButton()` / `setupMacroButton()` / `setupToggleButton()` — Touch handlers
- `onVisibilityChange()` / `onPageBlur()` — Browser safety events
- `haptic()` — Vibration API feedback

**`style.css`** — Mobile-first design:
- Dark theme, high contrast
- Large touch targets
- D-pad layout for X/Y
- Orientation SVG graphic
- Holding state visual feedback (`.holding` class)

**`index.html`** — App shell:
- Status bar with state badge and STOP/DISARM
- Pairing overlay
- Disconnected/Disarmed/Armed/Macro views
- Preflight checklist
- X/Y d-pad, Z stack, origin macros, Start/Stop sections

### Adding a New Action

1. Add the key mapping to `PROFILE.actions` in `app.js`
2. Add the action to `PROFILE["actions"]` in `dev/mock_server.py`
3. Add a button in the relevant section of `index.html`
4. If it needs different touch behaviour, add a new handler in `app.js`

## Safety Testing Checklist

When testing locally, verify each of these:

- [ ] Page loads in DISCONNECTED state, transitions to READY on WS connect
- [ ] Preflight must be fully checked before Arm enables
- [ ] Arm → ARMED state, Stop button enabled
- [ ] Jog: pointerdown → JOGGING, pointerup → ARMED
- [ ] Jog: slide off button, touch cancel, pointerleave → stop
- [ ] Jog: max hold timeout (8s) → auto-stop
- [ ] Jog: only one axis at a time
- [ ] Macro: 1.5s hold, fires once, disarms, shows result
- [ ] Start/Stop: toggle visibility, 1.5s hold
- [ ] Disarm: STOP/DISARM button, returns to READY
- [ ] Browser tab hidden → disarm
- [ ] Browser window blur → disarm
- [ ] WS disconnect → DISCONNECTED, reconnects
- [ ] Second client → read-only error
- [ ] Pairing: wrong PIN rejected, correct PIN accepted
- [ ] Profile warning shown when `validated: false`

## Mock Server Logs

The mock server logs all commands and HID events to its console:

```
[INFO] Cmd: jog_start
[INFO]   HID keydown: KP1
[INFO] Cmd: jog_stop
[INFO]   HID keyup: KP1
[INFO] → ARMED
[INFO] → JOGGING
```

This is useful for debugging — you can see exactly what the doodaa would send to the CNC PC.