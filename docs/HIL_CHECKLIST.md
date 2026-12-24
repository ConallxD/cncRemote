# HIL (Hardware-in-the-Loop) Validation Checklist

**Target:** Kew-1325 CNC / NC Studio  
**Date:** ________________  
**Tester:** ________________  
**NC Studio version/build:** ________________  
**ESP32-S3 board:** LILYGO T-Dongle S3  

---

## 1. Prerequisites

- [ ] CNC machine is safe (power off, tool clear, no workpiece)
- [ ] CNC PC is on, logged into Windows 7, no other apps running
- [ ] NC Studio is installed and can open
- [ ] Workshop 2.4 GHz Wi-Fi is available (SSID: ________________)
- [ ] Phone with iOS Safari or Android Chrome is on the same Wi-Fi
- [ ] ESP32-S3 is flashed with the pendant firmware
- [ ] ESP32-S3 is plugged into CNC PC via USB

---

## 2. USB HID Validation (in Notepad)

- [ ] ESP32 enumerates as keyboard with no driver prompt
- [ ] Each keycode in the profile produces the correct character in Notepad
- [ ] Modifier keys (Shift, Ctrl, etc.) work correctly
- [ ] Keydown held produces keyboard repeat
- [ ] Keyup stops the repeat

### Keycode test log

| Profile Action | HID Keys | Notepad Result | Pass/Fail |
|---------------|----------|----------------|-----------|
| zMinus        | KP1      |               |           |
| zPlus         | KP9      |               |           |
| tapZ          | KP5      |               |           |
| setOrigin     | F6       |               |           |
| setBasePoint  | Shift+F6 |               |           |

---

## 3. NC Studio Manual Window Key Validation

- [ ] `ScrollLock` (or `8` on newer versions) activates the Manual window
- [ ] `NumLock` is ON
- [ ] Keypad `1` jogs Z− (slow)
- [ ] Keypad `9` jogs Z+ (slow)
- [ ] Keypad `5` triggers step mode (or whichever step key applies)
- [ ] Release stops motion within 1 second
- [ ] `F6` behaviour observed: ________________________________________
- [ ] `Shift+F6` behaviour observed: __________________________________
- [ ] `F6` opens a dialog? Yes / No
- [ ] `F6` acts on all axes or just Z? All axes / Z only / N/A
- [ ] Z-only zeroing available? Yes / No (if yes, what key sequence?)

---

## 4. Wi-Fi Connection

- [ ] ESP32 connects to the workshop SSID at boot
- [ ] ESP32 does NOT create a SoftAP
- [ ] Phone can load the UI by navigating to the ESP32's IP
- [ ] UI loads with no internet and makes no external requests
- [ ] ESP32 reconnects after AP restart
- [ ] Controls are disabled while disconnected
- [ ] Controls re-enable after reconnection (disarmed)

---

## 5. Arming and Preflight

- [ ] Page loads in DISARMED state
- [ ] Preflight checklist is shown before arming
- [ ] Cannot arm without confirming preflight
- [ ] NumLock check works (if implemented) or operator confirms
- [ ] Arming succeeds and state changes to ARMED
- [ ] Reloading the page returns to DISARMED

---

## 6. Z Jogging (Hold-to-Jog)

- [ ] Z− keydown only while button is held
- [ ] Z+ keydown only while button is held
- [ ] Release sends keyup immediately
- [ ] Sliding finger off button sends keyup
- [ ] Touch cancel sends keyup
- [ ] Browser background tab sends keyup
- [ ] Phone screen locks → keyup
- [ ] Wi-Fi drops → keyup within 1 second
- [ ] Heartbeat timeout → keyup within 1 second
- [ ] Max hold (8s) → keyup, requires fresh press
- [ ] Tap once sends exactly one keydown+keyup
- [ ] Z− uses slow jog (no rapid)
- [ ] No diagonal movement possible

---

## 7. Origin Macros

- [ ] `Set workpiece origin (F6)` button shows exact keys: F6
- [ ] `Set base point (Shift+F6)` button shows exact keys: Shift+F6
- [ ] Both require 1.5-second press-and-hold
- [ ] Each sends exactly once
- [ ] App auto-disarms after sending
- [ ] 2-second cooldown applies
- [ ] Display shows "F6 sent — verify on NC Studio"
- [ ] Actual behaviour on NC Studio matches expectations

---

## 8. STOP / DISARM

- [ ] STOP/DISARM button releases all keys immediately
- [ ] STOP/DISARM disarms the controller
- [ ] No keys are sent on boot, connect, or page load

---

## 9. Single Controller

- [ ] First phone can arm and control
- [ ] Second phone cannot arm or jog (rejected or read-only)
- [ ] First phone disconnects → second phone can take over

---

## 10. Final Sign-off

- [ ] All critical and high-priority items pass
- [ ] Runbook is accurate for this installation
- [ ] Profile is marked `validated: true`
- [ ] Test notes are saved alongside the profile

**Signed:** ________________ **Date:** ________________