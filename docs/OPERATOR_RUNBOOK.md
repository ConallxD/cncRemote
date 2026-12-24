# Operator Runbook: Wi-Fi Phone Pendant

## Overview

This pendant lets you jog the CNC and set the workpiece origin from your phone over Wi-Fi. It sends **keyboard shortcuts** to the NC Studio PC via a USB-connected [LILYGO T-Dongle S3](https://www.aliexpress.com/item/1005013558462509.html) (ESP32-S3). The physical E-stop on the machine is your primary safety device — this app **cannot** stop the machine independently.

---

## Pre-Flight Checklist

Before using the pendant, confirm:

1. **NC Studio** is open, the **Manual window** is active and focused
2. **NumLock** is ON
3. No NC Studio dialogs or pop-ups are open
4. The CNC PC will not sleep, lock, or install updates
5. No other keyboard or input is interfering
6. The physical **E-stop** is within easy reach

---

## Z Touch-Off Workflow

### 1. Connect

1. Power the ESP32 pendant (plugs into CNC PC USB)
2. On your phone, connect to the workshop Wi-Fi
3. Open the pendant URL in your browser
4. Wait for the status to show `READY / DISARMED`

### 2. Arm

1. Read and confirm the preflight checklist
2. Tap **Arm**
3. Status changes to `ARMED`

### 3. Touch Off

1. Press and hold **Z− (DOWN)** to jog Z down towards the workpiece
2. Release when close, use **Tap once** for fine adjustment
3. When the cutter touches the workpiece, release all buttons

### 4. Set Origin

1. Press and hold **Set workpiece origin (F6)** for 1.5 seconds
2. The button fires once, the app disarms
3. **Verify on NC Studio** that the origin was set correctly
4. If using base point instead: press and hold **Set base point (Shift+F6)**

### 5. Repeat or Finish

- Re-arm for another tool or operation
- Close the browser tab when done

---

## Controls Reference

| Control | Action | How |
|---------|--------|-----|
| Z+ (UP) | Jog Z up | Press and hold |
| Z− (DOWN) | Jog Z down | Press and hold (slow jog only) |
| Tap once | Single step | Tap (uses current step mode) |
| Set workpiece origin (F6) | Set origin | Press and hold 1.5s |
| Set base point (Shift+F6) | Set base point | Press and hold 1.5s |
| STOP / DISARM | Emergency release | Tap immediately |

---

## Safety Rules

- **Position not available** — The pendant cannot read NC Studio coordinates. Watch the machine and verify on the PC screen.
- **Motion only while held** — Z jogging stops the moment you lift your finger.
- **Max hold time** — Jogging auto-stops after 8 seconds. Lift and press again.
- **Auto-disarm** — Origin macros disarm the pendant after sending.
- **Browser hidden = disarm** — Switching apps, locking the phone, or closing the tab disarms immediately.
- **Wi-Fi loss = disarm** — If the connection drops, all keys are released.
- **No job control** — Cycle Start, pause, homing, and MDI are not available from this pendant.

---

## Troubleshooting

| Problem | Likely cause | Fix |
|---------|-------------|-----|
| Can't connect to pendant | Phone on different Wi-Fi or mobile data | Join the workshop Wi-Fi; disable mobile data fallback |
| Page doesn't load | Wrong IP or mDNS not working | Check the IP from the ESP32 serial logs |
| Can't arm | Preflight not confirmed | Complete the checklist |
| Can't arm | NumLock off | Turn on NumLock |
| Controls disabled | No Wi-Fi or not connected | Check Wi-Fi status on the app |
| Z jog not moving | Manual window not active | Click the NC Studio Manual window |
| Z jog not moving | Wrong key profile | Run HID validation in Notepad |
| STOP/DISARM doesn't stop machine | E-stop is the primary safety | Use the physical E-stop immediately |

---

## Limitations

- No position feedback — you must verify on the PC
- No Cycle Start, pause, homing, MDI, or spindle control
- One phone at a time
- The CNC PC must be dedicated while armed
- This is not a replacement for the physical control panel or E-stop