/* ─────────────────────────────────────────────
   CNC Doodaa — App Logic
   ───────────────────────────────────────────── */

/* ─── Configuration ─── */
const CONFIG = {
  heartbeatIntervalMs: 300,
  heartbeatTimeoutMs: 750,
  jogKeepaliveMs: 200,
  maxJogHoldMs: 8000,
  originHoldMs: 1500,
  cooldownMs: 2000,
  reconnectDelayMs: 2000,
  wsReconnectDelayMs: 3000,
};

/* ─── Haptic Feedback ─── */

function haptic(pattern) {
  try {
    if (navigator.vibrate) navigator.vibrate(pattern);
  } catch (_) { /* silently ignore */ }
}

/* ─── Machine Profile ─── */
const PROFILE = {
  name: 'ncstudio-classic',
  validated: false,
  requiresNumLock: true,
  actions: {
    xMinus:      [{ keys: ['KP4'] }],
    xPlus:       [{ keys: ['KP6'] }],
    yMinus:      [{ keys: ['KP2'] }],
    yPlus:       [{ keys: ['KP8'] }],
    zMinus:      [{ keys: ['KP1'] }],
    zPlus:       [{ keys: ['KP9'] }],
    tapZ:        [{ keys: ['KP5'] }],
    setOrigin:   [{ keys: ['F6'] }],
    setBasePoint:[{ keys: ['SHIFT', 'F6'] }],
    zCalibrate:  [{ keys: ['F6'] }],  // TODO: validate Z-only zeroing key sequence
    goToOrigin:  [{ keys: ['F7'] }],  // TODO: validate go-to-zero key
    start:       [{ keys: ['F10'] }], // TODO: validate Cycle Start key
    stop:        [{ keys: ['F11'] }], // TODO: validate Feed Hold/Stop key
  },
};

/* ─── State Machine ─── */
const State = Object.freeze({
  DISCONNECTED: 'disconnected',
  READY:        'ready',
  ARMED:        'armed',
  JOGGING:      'jogging',
  MACRO:        'macro',
});

/* ─── WebSocket Commands & Events ─── */
const Cmd = Object.freeze({
  ARM:          'arm',
  DISARM:       'disarm',
  JOG_START:    'jog_start',
  JOG_KEEPALIVE:'jog_keepalive',
  JOG_STOP:     'jog_stop',
  ACTION:       'action',
});

const Evt = Object.freeze({
  STATE:            'state',
  PAIRING_REQUIRED: 'pairing_required',
  PAIRING_OK:       'pairing_ok',
  PAIRING_DENIED:   'pairing_denied',
  NUM_LOCK:         'num_lock',
  ERROR:            'error',
});

/* ─── DOM References ─── */
const $ = (id) => document.getElementById(id);
const DOM = {
  stateBadge:      $('state-badge'),
  connInfo:        $('connection-info'),
  btnStop:         $('btn-stop'),
  pairingOverlay:  $('pairing-overlay'),
  pairingInput:    $('pairing-pin-input'),
  btnPair:         $('btn-pair'),
  pairingError:    $('pairing-error'),
  mainContent:     $('main-content'),
  viewDisconnected:$('view-disconnected'),
  viewDisarmed:    $('view-disarmed'),
  viewArmed:       $('view-armed'),
  viewMacro:       $('view-macro'),
  macroStatusText: $('macro-status-text'),
  preflightChecks: {
    ncstudio: $('preflight-ncstudio'),
    numlock:  $('preflight-numlock'),
    dialogs:  $('preflight-dialogs'),
    sleep:    $('preflight-sleep'),
    estop:    $('preflight-estop'),
  },
  numlockIndicator: $('numlock-indicator'),
  numlockDetected:  $('numlock-detected'),
  btnArm:          $('btn-arm'),
  profileWarning:  $('profile-warning'),
  jogTimer:        $('jog-timer'),
  timerBar:        $('timer-bar'),
  macroResult:     $('macro-result'),
  cooldownOverlay: $('cooldown-overlay'),
  footerConn:      $('footer-connection'),
};

/* ─── State ─── */
let currentState = State.DISCONNECTED;
let ws = null;
let wsReconnectTimer = null;
let heartbeatTimer = null;
let jogStartTime = 0;
let jogTimerFrame = null;
let activeJogAction = null;
let activeMacroAction = null;
let cooldownTimer = null;
let isPairing = false;
let isMachineRunning = false;

/* ─── State Machine ─── */

function setState(newState) {
  if (currentState === newState) return;
  const prev = currentState;
  currentState = newState;
  onStateChanged(prev, newState);
}

function onStateChanged(prev, cur) {
  console.log(`State: ${prev} → ${cur}`);
  updateUI();
  sendServerState();
}

function setActiveView(viewId) {
  const views = ['view-disconnected', 'view-disarmed', 'view-armed', 'view-macro'];
  views.forEach((id) => {
    const el = document.getElementById(id);
    if (!el) return;
    const isActive = id === viewId;
    el.classList.toggle('active', isActive);
    el.classList.toggle('hidden', !isActive);
  });
}

function updateUI() {
  // Badge
  DOM.stateBadge.className = `state-${currentState}`;
  DOM.stateBadge.textContent = currentState.toUpperCase();

  // Views
  if (currentState === State.DISCONNECTED) setActiveView('view-disconnected');
  else if (currentState === State.READY) setActiveView('view-disarmed');
  else if (currentState === State.ARMED || currentState === State.JOGGING) setActiveView('view-armed');
  else if (currentState === State.MACRO) setActiveView('view-macro');

  // STOP button
  DOM.btnStop.disabled = (currentState === State.DISCONNECTED || currentState === State.READY);

  // Controls enabled/disabled visual
  DOM.mainContent.classList.toggle('controls-disabled', currentState !== State.ARMED && currentState !== State.JOGGING);

  // Footer connection
  DOM.footerConn.textContent = currentState === State.DISCONNECTED ? 'Not connected' : 'Connected to doodaa';

  // Start/Stop visibility
  syncStartStopButtons();

  // Preflight arm button
  updateArmButton();

  // Profile warning
  DOM.profileWarning.classList.toggle('hidden', PROFILE.validated);
}

/* ─── Preflight ─── */

function updateArmButton() {
  const allChecked = Object.values(DOM.preflightChecks).every((cb) => cb.checked);
  DOM.btnArm.disabled = !allChecked || currentState !== State.READY;
}

function onPreflightChange() {
  updateArmButton();
}

/* ─── WebSocket ─── */

function connectWebSocket() {
  const protocol = location.protocol === 'https:' ? 'wss:' : 'ws:';
  const host = location.host;
  const url = `${protocol}//${host}/ws`;
  console.log(`WS connect: ${url}`);

  ws = new WebSocket(url);

  ws.onopen = () => {
    console.log('WS connected');
    clearTimeout(wsReconnectTimer);
    setState(State.READY);
    startHeartbeat();
  };

  ws.onmessage = (event) => {
    handleServerMessage(JSON.parse(event.data));
  };

  ws.onclose = () => {
    console.log('WS disconnected');
    stopHeartbeat();
    disarmEverything('Connection lost');
    ws = null;
    setState(State.DISCONNECTED);
    scheduleReconnect();
  };

  ws.onerror = (err) => {
    console.error('WS error', err);
    ws.close();
  };
}

function scheduleReconnect() {
  clearTimeout(wsReconnectTimer);
  wsReconnectTimer = setTimeout(connectWebSocket, CONFIG.wsReconnectDelayMs);
}

function sendCmd(command, payload = {}) {
  if (!ws || ws.readyState !== WebSocket.OPEN) return;
  const msg = JSON.stringify({ command, ...payload, timestamp: Date.now() });
  ws.send(msg);
}

function handleServerMessage(data) {
  switch (data.event) {
    case Evt.PAIRING_REQUIRED:
      isPairing = true;
      DOM.pairingOverlay.classList.remove('hidden');
      break;

    case Evt.PAIRING_OK:
      isPairing = false;
      DOM.pairingOverlay.classList.add('hidden');
      DOM.pairingError.classList.add('hidden');
      break;

    case Evt.PAIRING_DENIED:
      DOM.pairingError.classList.remove('hidden');
      break;

    case Evt.NUM_LOCK:
      updateNumLockUI(data.on);
      break;

    case Evt.STATE:
      // Server confirmed our state — nothing extra needed
      break;

    case Evt.ERROR:
      console.error('Server error:', data.message);
      break;
  }
}

/* ─── Heartbeat ─── */

function startHeartbeat() {
  stopHeartbeat();
  heartbeatTimer = setInterval(() => {
    if (ws && ws.readyState === WebSocket.OPEN) {
      ws.send(JSON.stringify({ command: 'heartbeat', timestamp: Date.now() }));
    }
  }, CONFIG.heartbeatIntervalMs);
}

function stopHeartbeat() {
  clearInterval(heartbeatTimer);
  heartbeatTimer = null;
}

/* ─── Arming ─── */

function arm() {
  if (currentState !== State.READY) return;
  sendCmd(Cmd.ARM);
  setState(State.ARMED);
}

function disarm() {
  sendCmd(Cmd.DISARM);
  releaseJog();
  clearMacro();
  setState(State.READY);
}

function disarmEverything(reason) {
  console.log(`Disarm: ${reason}`);
  sendCmd(Cmd.DISARM);
  releaseJog();
  clearMacro();
  clearCooldown();
  isMachineRunning = false;
  if (currentState !== State.DISCONNECTED && currentState !== State.READY) {
    setState(State.READY);
  }
}

/* ─── Jogging ─── */

function startJog(action) {
  if (currentState !== State.ARMED) return;
  if (activeJogAction) return; // already jogging

  activeJogAction = action;
  jogStartTime = Date.now();
  setState(State.JOGGING);
  haptic(10);

  sendCmd(Cmd.JOG_START, { action });

  // Show timer
  DOM.jogTimer.classList.remove('hidden');
  startJogTimer();

  // Periodic keepalive while held
  DOM._jogKeepalive = setInterval(() => {
    if (activeJogAction) {
      sendCmd(Cmd.JOG_KEEPALIVE, { action: activeJogAction });
    }
  }, CONFIG.jogKeepaliveMs);
}

function stopJog() {
  if (!activeJogAction) return;
  const action = activeJogAction;
  releaseJog();
  haptic(6);
  sendCmd(Cmd.JOG_STOP, { action });
  setState(State.ARMED);
}

function releaseJog() {
  activeJogAction = null;
  clearInterval(DOM._jogKeepalive);
  DOM._jogKeepalive = null;
  cancelAnimationFrame(jogTimerFrame);
  jogTimerFrame = null;
  DOM.jogTimer.classList.add('hidden');
  DOM.timerBar.style.width = '0%';
}

function startJogTimer() {
  const tick = () => {
    if (!activeJogAction) return;
    const elapsed = Date.now() - jogStartTime;
    const pct = Math.min(100, (elapsed / CONFIG.maxJogHoldMs) * 100);
    DOM.timerBar.style.width = `${pct}%`;

    if (elapsed >= CONFIG.maxJogHoldMs) {
      stopJog();
      return;
    }
    jogTimerFrame = requestAnimationFrame(tick);
  };
  jogTimerFrame = requestAnimationFrame(tick);
}

/* ─── Tap ─── */
function tap(action) {
  if (currentState !== State.ARMED) return;
  sendCmd(Cmd.JOG_START, { action, tap: true });
  // Single shot: the server sends keydown + keyup
}

/* ─── Macros (origin actions) ─── */

function startMacro(action) {
  if (currentState !== State.ARMED) return;

  const profileAction = PROFILE.actions[action];
  if (!profileAction) return;

  activeMacroAction = action;
  setState(State.MACRO);

  const keyLabel = profileAction.map((step) => step.keys.join('+')).join(' then ');
  DOM.macroStatusText.textContent = `Sending ${keyLabel}...`;

  sendCmd(Cmd.ACTION, { action });

  // Server will send completion; we disarm after a safe delay
  setTimeout(() => {
    const keys = keyLabel;
    DOM.macroResult.textContent = `${keys} sent — verify on NC Studio`;
    DOM.macroResult.classList.remove('hidden');
    clearMacro();
    disarm();
    startCooldown();
  }, 500);
}

function clearMacro() {
  activeMacroAction = null;
}

/* ─── Cooldown ─── */

function startCooldown() {
  clearCooldown();
  DOM.cooldownOverlay.classList.remove('hidden');
  cooldownTimer = setTimeout(() => {
    DOM.cooldownOverlay.classList.add('hidden');
    DOM.macroResult.classList.add('hidden');
  }, CONFIG.cooldownMs);
}

function clearCooldown() {
  clearTimeout(cooldownTimer);
  cooldownTimer = null;
  DOM.cooldownOverlay.classList.add('hidden');
}

/* ─── Start / Stop Toggle ─── */

function toggleMachineRun(action) {
  if (currentState !== State.ARMED) return;
  sendCmd(Cmd.ACTION, { action });
  isMachineRunning = action === 'start';
  syncStartStopButtons();
}

function syncStartStopButtons() {
  const startBtn = document.querySelector('.btn-macro-start');
  const stopBtn = document.querySelector('.btn-toggle-stop');
  const showStart = currentState === State.ARMED && !isMachineRunning;
  const showStop = currentState === State.ARMED && isMachineRunning;
  if (startBtn) startBtn.classList.toggle('hidden', !showStart);
  if (stopBtn) stopBtn.classList.toggle('hidden', !showStop);
}

/* ─── NumLock ─── */

function updateNumLockUI(on) {
  const indicator = DOM.numlockIndicator;
  const detected = DOM.numlockDetected;
  if (on === true) {
    indicator.className = 'numlock-indicator numlock-on';
    indicator.textContent = '✓';
    detected.textContent = 'ON';
  } else if (on === false) {
    indicator.className = 'numlock-indicator numlock-off';
    indicator.textContent = '✗';
    detected.textContent = 'OFF';
  } else {
    indicator.className = 'numlock-indicator numlock-unknown';
    indicator.textContent = '?';
    detected.textContent = 'unknown';
  }
}

/* ─── Send state to server ─── */

function sendServerState() {
  sendCmd('client_state', { state: currentState });
}

/* ─── Touch / Pointer Handlers ─── */

function setupJogButton(btn) {
  const action = btn.dataset.action;
  let active = false;

  const onStart = (e) => {
    e.preventDefault();
    if (active) return;
    active = true;
    btn.classList.add('holding');
    startJog(action);
  };

  const onEnd = (e) => {
    if (!active) return;
    active = false;
    btn.classList.remove('holding');
    stopJog();
  };

  // Pointer events (modern browsers, iOS 13+)
  btn.addEventListener('pointerdown', onStart);
  btn.addEventListener('pointerup', onEnd);
  btn.addEventListener('pointercancel', onEnd);
  btn.addEventListener('pointerleave', (e) => {
    // Only cancel if the pointer left while pressed
    if (e.buttons === 0) return;
    onEnd(e);
  });

  // Touch events (fallback)
  btn.addEventListener('touchstart', (e) => {
    // Prevent default to avoid scrolling/zooming
    e.preventDefault();
  }, { passive: false });

  // Prevent context menu on long-press
  btn.addEventListener('contextmenu', (e) => e.preventDefault());
}

function setupMacroButton(btn) {
  const action = btn.dataset.action;
  let holdTimer = null;
  let isHolding = false;

  const onStart = (e) => {
    e.preventDefault();
    if (isHolding) return;
    isHolding = true;
    btn.classList.add('holding');

    holdTimer = setTimeout(() => {
      holdTimer = null;
      if (isHolding) {
        haptic([12, 40, 20]);
        startMacro(action);
        isHolding = false;
      }
    }, CONFIG.originHoldMs);
  };

  const onEnd = (e) => {
    btn.classList.remove('holding');
    if (holdTimer) {
      clearTimeout(holdTimer);
      holdTimer = null;
    }
    isHolding = false;
  };

  btn.addEventListener('pointerdown', onStart);
  btn.addEventListener('pointerup', onEnd);
  btn.addEventListener('pointercancel', onEnd);
  btn.addEventListener('pointerleave', (e) => {
    if (e.buttons === 0) return;
    onEnd(e);
  });
  btn.addEventListener('touchstart', (e) => e.preventDefault(), { passive: false });
  btn.addEventListener('contextmenu', (e) => e.preventDefault());
}

function setupToggleButton(btn) {
  const action = btn.dataset.action;
  let holdTimer = null;
  let isHolding = false;

  const onStart = (e) => {
    e.preventDefault();
    if (isHolding) return;
    isHolding = true;
    btn.classList.add('holding');

    holdTimer = setTimeout(() => {
      holdTimer = null;
      if (isHolding) {
        haptic([12, 40, 20]);
        toggleMachineRun(action);
        isHolding = false;
      }
    }, CONFIG.originHoldMs);
  };

  const onEnd = (e) => {
    btn.classList.remove('holding');
    if (holdTimer) {
      clearTimeout(holdTimer);
      holdTimer = null;
    }
    isHolding = false;
  };

  btn.addEventListener('pointerdown', onStart);
  btn.addEventListener('pointerup', onEnd);
  btn.addEventListener('pointercancel', onEnd);
  btn.addEventListener('pointerleave', (e) => {
    if (e.buttons === 0) return;
    onEnd(e);
  });
  btn.addEventListener('touchstart', (e) => e.preventDefault(), { passive: false });
  btn.addEventListener('contextmenu', (e) => e.preventDefault());
}

/* ─── Browser Safety Events ─── */

function onVisibilityChange() {
  if (document.hidden || document.visibilityState === 'hidden') {
    disarmEverything('Browser hidden');
  }
}

function onPageBlur() {
  disarmEverything('Browser blur');
}

function onBeforeUnload() {
  sendCmd(Cmd.DISARM);
  stopHeartbeat();
}

/* ─── Pairing ─── */

function submitPin() {
  const pin = DOM.pairingInput.value.trim();
  if (!pin) return;
  sendCmd('pair', { pin });
}

/* ─── Initialisation ─── */

function init() {
  // Wire up preflight
  Object.values(DOM.preflightChecks).forEach((cb) => {
    cb.addEventListener('change', onPreflightChange);
  });

  // Arm / Disarm
  DOM.btnArm.addEventListener('click', arm);
  DOM.btnStop.addEventListener('click', disarm);

  // Jog buttons
  document.querySelectorAll('.btn-jog').forEach(setupJogButton);

  // Tap button
  document.querySelector('.btn-tap')?.addEventListener('click', (e) => {
    tap(e.currentTarget.dataset.action);
  });

  // Macro buttons
  document.querySelectorAll('.btn-macro').forEach(setupMacroButton);

  // Start/Stop toggle buttons (separate handler — no auto-disarm)
  document.querySelectorAll('.btn-toggle').forEach(setupToggleButton);

  // Initialise Start/Stop visibility
  syncStartStopButtons();

  // Pairing
  DOM.btnPair.addEventListener('click', submitPin);
  DOM.pairingInput.addEventListener('keydown', (e) => {
    if (e.key === 'Enter') submitPin();
  });

  // Browser safety
  document.addEventListener('visibilitychange', onVisibilityChange);
  window.addEventListener('blur', onPageBlur);
  window.addEventListener('beforeunload', onBeforeUnload);

  // Touch: prevent zoom on double-tap
  document.addEventListener('dblclick', (e) => e.preventDefault());

  // Init UI
  setState(State.DISCONNECTED);
  updateNumLockUI(null);

  // Connect
  connectWebSocket();
}

// Start when DOM is ready
if (document.readyState === 'loading') {
  document.addEventListener('DOMContentLoaded', init);
} else {
  init();
}