#!/usr/bin/env python3
"""
Mock ESP32 Doodaa Server — for local web app development.

Serves the static UI files over HTTP and provides a WebSocket endpoint
that simulates the ESP32 doodaa's behaviour (state machine, HID, safety).

Usage:
    pip install websockets
    python dev/mock_server.py

Then open http://localhost:8000 in your browser.
Default pairing PIN: 1234
"""

import asyncio
import json
import logging
import os
import sys
import time

import websockets
from websockets.asyncio.server import serve
from websockets import Response
from websockets.http import Headers

HERE = os.path.dirname(os.path.abspath(__file__))
DATA_DIR = os.path.normpath(os.path.join(HERE, "..", "firmware", "data"))

logging.basicConfig(level=logging.INFO, format="[%(levelname)s] %(message)s")
log = logging.getLogger("mock-doodaa")

HOST = "0.0.0.0"
PORT = 8000
HEARTBEAT_TIMEOUT_MS = 750

PROFILE = {
    "name": "ncstudio-classic",
    "validated": False,
    "requiresNumLock": True,
    "actions": {
        "xMinus":       [{"keys": ["KP4"]}],
        "xPlus":        [{"keys": ["KP6"]}],
        "yMinus":       [{"keys": ["KP2"]}],
        "yPlus":        [{"keys": ["KP8"]}],
        "zMinus":       [{"keys": ["KP1"]}],
        "zPlus":        [{"keys": ["KP9"]}],
        "tapZ":         [{"keys": ["KP5"]}],
        "setOrigin":    [{"keys": ["F6"]}],
        "setBasePoint": [{"keys": ["SHIFT", "F6"]}],
        "zCalibrate":   [{"keys": ["F6"]}],
        "goToOrigin":    [{"keys": ["F7"]}],
        "start":         [{"keys": ["F10"]}],
        "stop":          [{"keys": ["F11"]}],
    },
}

MIME_TYPES = {
    ".html": "text/html; charset=utf-8",
    ".css":  "text/css",
    ".js":   "application/javascript",
    ".json": "application/json",
    ".png":  "image/png",
    ".svg":  "image/svg+xml",
    ".ico":  "image/x-icon",
}

STATE_DISCONNECTED = "disconnected"
STATE_READY = "ready"
STATE_ARMED = "armed"
STATE_JOGGING = "jogging"
STATE_MACRO = "macro"


class DoodaaState:
    def __init__(self):
        self.state = STATE_READY
        self.armed = False
        self.jogging = False
        self.jog_action = None
        self.jog_start_ms = 0
        self.last_heartbeat_ms = 0
        self.numlock_on = None
        self.controller = None

    def reset(self):
        self.state = STATE_READY
        self.armed = False
        self.jogging = False
        self.jog_action = None
        self.jog_start_ms = 0

    def disarm(self):
        was_jogging = self.jogging
        self.reset()
        return was_jogging


class DoodaaServer:
    def __init__(self):
        self.state = DoodaaState()
        self.hid_keys_pressed = set()
        self.clients = set()

    # ── HTTP handler (via process_request) ──

    async def process_request(self, connection, request):
        try:
            path = request.path.split("?")[0]  # strip query params
            # Let WebSocket connections through
            if path == "/ws":
                return None
            if path == "/":
                path = "/index.html"
            file_path = os.path.normpath(os.path.join(DATA_DIR, path.lstrip("/")))
            if not file_path.startswith(os.path.normpath(DATA_DIR)):
                return self._http_response(403, b"Forbidden")
            if os.path.isfile(file_path):
                ext = os.path.splitext(file_path)[1]
                mime = MIME_TYPES.get(ext, "application/octet-stream")
                with open(file_path, "rb") as f:
                    body = f.read()
                headers = Headers({
                    "Content-Type": mime,
                    "Cache-Control": "no-cache",
                    "Access-Control-Allow-Origin": "*",
                })
                return self._http_response(200, body, headers)
            return self._http_response(404, b"Not Found")
        except Exception as e:
            log.error(f"HTTP error serving {path}: {e}")
            return self._http_response(500, str(e).encode())

    def _http_response(self, status, body, headers=None):
        if headers is None:
            headers = Headers({"Content-Type": "text/plain"})
        headers["Content-Length"] = str(len(body))
        reasons = {200: "OK", 403: "Forbidden", 404: "Not Found", 500: "Internal Server Error"}
        return Response(status, reasons.get(status, ""), headers, body)

    # ── WebSocket handler ──

    async def handler(self, websocket):
        self.clients.add(websocket)
        peer = websocket.remote_address
        log.info(f"WS connected: {peer}")

        try:
            if self.state.controller is None:
                self.state.controller = websocket
                await websocket.send(json.dumps({"event": "pairing_ok"}))
                log.info(f"Controller: {peer}")
            else:
                await websocket.send(json.dumps({
                    "event": "state",
                    "state": self.state.state,
                    "read_only": True,
                }))

            await websocket.send(json.dumps({"event": "state", "state": self.state.state}))
            if self.state.numlock_on is not None:
                await websocket.send(json.dumps({"event": "num_lock", "on": self.state.numlock_on}))

            async for message in websocket:
                await self._handle_message(websocket, message)

        except websockets.exceptions.ConnectionClosed:
            pass
        except Exception as e:
            log.warning(f"WS error: {e}")
        finally:
            self.clients.discard(websocket)
            self._remove_controller(websocket)
            log.info(f"WS disconnected: {peer}")

    def _remove_controller(self, websocket):
        if websocket is self.state.controller:
            log.info("Controller disconnected — disarming")
            self._disarm_all("Controller disconnected")
            self.state.controller = None
            for client in self.clients:
                self.state.controller = client
                asyncio.create_task(client.send(json.dumps({"event": "pairing_ok"})))
                log.info(f"New controller: {client.remote_address}")
                break

    async def _handle_message(self, websocket, raw):
        try:
            msg = json.loads(raw)
        except json.JSONDecodeError:
            return

        cmd = msg.get("command")
        now_ms = int(time.time() * 1000)

        if cmd == "heartbeat":
            if websocket is self.state.controller:
                self.state.last_heartbeat_ms = now_ms
            return

        if websocket is not self.state.controller:
            await websocket.send(json.dumps({"event": "error", "message": "Read-only"}))
            return

        log.info(f"Cmd: {cmd}")

        if cmd == "pair":
            pin = msg.get("pin", "")
            if pin == "1234":
                self.state.numlock_on = True
                await websocket.send(json.dumps({"event": "pairing_ok"}))
                await websocket.send(json.dumps({"event": "num_lock", "on": True}))
            else:
                await websocket.send(json.dumps({"event": "pairing_denied"}))

        elif cmd == "arm":
            if self.state.state == STATE_READY:
                self.state.armed = True
                self.state.state = STATE_ARMED
                log.info("→ ARMED")
                self._broadcast_state()

        elif cmd == "disarm":
            was_jogging = self.state.disarm()
            if was_jogging:
                self._release_hid_keys()
            log.info("→ DISARMED")
            self._broadcast_state()

        elif cmd == "jog_start":
            action = msg.get("action")
            tap = msg.get("tap", False)
            if self.state.state == STATE_ARMED:
                self.state.jogging = True
                self.state.jog_action = action
                self.state.jog_start_ms = now_ms
                self.state.state = STATE_JOGGING
                self._press_hid_keys(action)
                log.info(f"→ JOG {action}")
                if tap:
                    asyncio.create_task(self._tap_release())
                self._broadcast_state()

        elif cmd == "jog_keepalive":
            if self.state.jogging:
                self.state.jog_start_ms = now_ms

        elif cmd == "jog_stop":
            if self.state.jogging:
                self.state.jogging = False
                self.state.jog_action = None
                self._release_hid_keys()
                self.state.state = STATE_ARMED
                log.info("→ JOG STOP")
                self._broadcast_state()

        elif cmd == "action":
            action = msg.get("action")
            if action in PROFILE["actions"] and self.state.state == STATE_ARMED:
                self.state.state = STATE_MACRO
                self._broadcast_state()
                self._press_hid_keys(action)
                await asyncio.sleep(0.15)
                self._release_hid_keys()
                self.state.disarm()
                log.info(f"→ MACRO {action}")
                self._broadcast_state()
                await websocket.send(json.dumps({
                    "event": "macro_complete", "action": action,
                }))

    def _press_hid_keys(self, action):
        pa = PROFILE["actions"].get(action)
        if pa:
            for step in pa:
                for key in step.get("keys", []):
                    self.hid_keys_pressed.add(key)
                    log.info(f"  HID keydown: {key}")

    def _release_hid_keys(self):
        for key in list(self.hid_keys_pressed):
            log.info(f"  HID keyup: {key}")
        self.hid_keys_pressed.clear()

    async def _tap_release(self):
        await asyncio.sleep(0.05)
        self._release_hid_keys()
        self.state.jogging = False
        self.state.state = STATE_ARMED
        self._broadcast_state()

    def _disarm_all(self, reason):
        log.info(f"Force disarm: {reason}")
        was_jogging = self.state.disarm()
        if was_jogging:
            self._release_hid_keys()
        self._broadcast_state()

    def _broadcast_state(self):
        payload = json.dumps({
            "event": "state",
            "state": self.state.state,
            "armed": self.state.armed,
            "jogging": self.state.jogging,
            "numlock_on": self.state.numlock_on,
            "profile": PROFILE["name"],
        })
        for client in list(self.clients):
            asyncio.create_task(client.send(payload))

    async def heartbeat_checker(self):
        while True:
            await asyncio.sleep(0.2)
            if self.state.armed or self.state.jogging:
                now_ms = int(time.time() * 1000)
                if self.state.last_heartbeat_ms > 0:
                    elapsed = now_ms - self.state.last_heartbeat_ms
                    if elapsed > HEARTBEAT_TIMEOUT_MS:
                        log.warning("Heartbeat timeout — disarming")
                        self._disarm_all("Heartbeat timeout")


async def main():
    doodaa = DoodaaServer()
    asyncio.create_task(doodaa.heartbeat_checker())

    async with serve(
        doodaa.handler,
        HOST,
        PORT,
        process_request=doodaa.process_request,
    ) as server:
        log.info("── Mock Doodaa Ready ──")
        log.info(f"  URL: http://{HOST}:{PORT}")
        log.info(f"  WS:  ws://{HOST}:{PORT}")
        log.info(f"  Dir: {DATA_DIR}")
        log.info(f"  PIN: 1234")
        log.info("  Press Ctrl+C to stop")
        await server.serve_forever()


if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        log.info("Server stopped")
        sys.exit(0)