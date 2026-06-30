/* ===========================================================================
 *  OpenBabyMonitor ESP32 - single-page web application.
 *  Talks to the firmware REST API, streams audio over a WebSocket, receives
 *  real-time detection/notifications over SSE, and renders the four modes plus
 *  the settings, network, system and event-history pages.
 * ========================================================================= */
'use strict';

const App = {
  cfg: null,
  lang: 'en',
  strings: {},
  fallback: {},
  mode: 'standby',
  sse: null,
  ws: null,
  audio: { ctx: null, analyser: null, gain: null, next: 0, rate: 8000, play: true },
  viz: { raf: null, mode: 'wave' },
  statusTimer: null,
};

/* ----- tiny helpers ----- */
const $ = (sel) => document.querySelector(sel);
const $$ = (sel) => Array.from(document.querySelectorAll(sel));
const el = (tag, attrs = {}, ...kids) => {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(attrs)) {
    if (k === 'class') e.className = v;
    else if (k === 'html') e.innerHTML = v;
    else if (k.startsWith('on')) e.addEventListener(k.slice(2), v);
    else e.setAttribute(k, v);
  }
  for (const kid of kids) e.append(kid && kid.nodeType ? kid : document.createTextNode(kid ?? ''));
  return e;
};
const t = (key) => App.strings[key] ?? App.fallback[key] ?? key;

async function api(path, opts = {}) {
  const res = await fetch(path, {
    headers: { 'Content-Type': 'application/json' },
    ...opts,
  });
  if (res.status === 401) { showSignin(); throw new Error('unauthorized'); }
  return res;
}
const apiGet = (p) => api(p).then((r) => r.json());
const apiPost = (p, body) => api(p, { method: 'POST', body: body ? JSON.stringify(body) : undefined });

function toast(msg) {
  const t = $('#toast');
  t.textContent = msg;
  t.classList.add('show');
  clearTimeout(toast._h);
  toast._h = setTimeout(() => t.classList.remove('show'), 2600);
}

/* ----- i18n ----- */
async function loadLang(lang) {
  App.lang = lang;
  if (!Object.keys(App.fallback).length) {
    App.fallback = await fetch('/lang/en/ui.json').then((r) => r.json()).catch(() => ({}));
  }
  App.strings = lang === 'en'
    ? App.fallback
    : await fetch(`/lang/${lang}/ui.json`).then((r) => r.json()).catch(() => App.fallback);
  document.documentElement.lang = lang;
  applyI18n();
}
function applyI18n(root = document) {
  root.querySelectorAll('[data-i18n]').forEach((e) => { e.textContent = t(e.dataset.i18n); });
  root.querySelectorAll('[data-i18n-ph]').forEach((e) => { e.placeholder = t(e.dataset.i18nPh); });
}

/* ----- session / boot ----- */
async function boot() {
  const s = await fetch('/api/session').then((r) => r.json());
  await loadLang(s.language || 'en');
  if (!s.signed_in) { showSignin(); return; }
  await startApp();
}

function showSignin() {
  stopRealtime();
  $('#appView').classList.add('hidden');
  $('#signinView').classList.remove('hidden');
}

$('#signinForm').addEventListener('submit', async (e) => {
  e.preventDefault();
  $('#signinErr').textContent = '';
  const res = await fetch('/api/signin', {
    method: 'POST', headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ password: $('#password').value }),
  });
  if (res.ok) { $('#password').value = ''; await startApp(); }
  else $('#signinErr').textContent = t('wrong_password');
});

async function startApp() {
  $('#signinView').classList.add('hidden');
  $('#appView').classList.remove('hidden');
  App.cfg = await apiGet('/api/config');
  refreshAudioRate();
  // Hide Observe when the board has no camera.
  if (!App.cfg.has_camera) $('.mode-btn[data-mode="observe"]').setAttribute('disabled', '');
  $('#notifyAutoplay').checked = App.cfg.detect.autoplay_on_notify;
  // Sync the device clock to the browser so event timestamps are correct.
  apiPost('/api/time', { epoch: Math.floor(Date.now() / 1000) }).catch(() => {});
  connectSse();
  await refreshStatus();
  scheduleStatus();
  bindModeButtons();
  setMode(App.mode);
  maybeAskNotificationPermission();
}

/* ----- modes ----- */
function bindModeButtons() {
  $$('.mode-btn').forEach((b) => b.addEventListener('click', () => {
    if (!b.hasAttribute('disabled')) setMode(b.dataset.mode);
  }));
}

async function setMode(mode) {
  const res = await apiPost('/api/mode', { mode });
  const data = await res.json();
  if (!data.ok) { toast('Mode unavailable'); return; }
  App.mode = data.mode;
  $$('.mode-btn').forEach((b) => b.classList.toggle('active', b.dataset.mode === App.mode));
  $$('.mode-panel').forEach((p) => p.classList.add('hidden'));
  const panel = $('#panel-' + App.mode);
  if (panel) panel.classList.remove('hidden');
  clearPage();

  stopAudioStream();
  stopVideo();
  if (App.mode === 'listen') startAudioStream();
  if (App.mode === 'observe') { startVideo(); if (App.cfg.video.capture_audio) startAudioStream(); }
  keepAwake(App.mode !== 'standby');
}

/* ----- realtime: SSE ----- */
function connectSse() {
  if (App.sse) App.sse.close();
  App.sse = new EventSource('/sse');
  App.sse.addEventListener('mode', (e) => {
    const d = JSON.parse(e.data);
    if (d.mode && d.mode !== App.mode) { App.mode = d.mode; }
  });
  App.sse.addEventListener('detection', (e) => updateDetection(JSON.parse(e.data)));
  App.sse.addEventListener('notification', (e) => onNotification(JSON.parse(e.data)));
}
function stopRealtime() {
  if (App.sse) { App.sse.close(); App.sse = null; }
  stopAudioStream();
  stopVideo();
  if (App.statusTimer) { clearInterval(App.statusTimer); App.statusTimer = null; }
}

function updateDetection(d) {
  const pct = (v) => Math.round(parseFloat(v) * 100) + '%';
  const set = (id, v) => {
    $('#bar-' + id).style.width = pct(v);
    $('#val-' + id).textContent = pct(v);
  };
  set('ambient', d.ambient); set('crying', d.crying); set('babbling', d.babbling);
  $('#contrastVal').textContent = (+d.contrast).toFixed(1) + ' dB';
  $('#bgVal').textContent = (+d.bg).toFixed(1) + ' dB';
}

function onNotification(n) {
  const titles = {
    sound: 'sound_alert', crying: 'crying_alert', babbling: 'babbling_alert',
    crying_and_babbling: 'crying_and_babbling_alert', crying_or_babbling: 'crying_or_babbling_alert',
  };
  const bodies = {
    sound: 'significant_sound', crying: 'child_crying', babbling: 'child_babbling',
    crying_and_babbling: 'child_crying_and_babbling', crying_or_babbling: 'child_crying_or_babbling',
  };
  const title = t(titles[n.label] || 'sound_alert');
  const body = t(bodies[n.label] || 'significant_sound');
  if ('Notification' in window && Notification.permission === 'granted') {
    new Notification(title, { body });
  } else {
    toast(body);
  }
  if ($('#notifyAutoplay').checked) {
    $('#notifSound').play().catch(() => {});
  }
}

function maybeAskNotificationPermission() {
  if ('Notification' in window && Notification.permission === 'default') {
    Notification.requestPermission().catch(() => {});
  }
}

/* ----- audio streaming (Web Audio playback + visualizer) ----- */
function startAudioStream() {
  const A = App.audio;
  if (!A.ctx) {
    A.ctx = new (window.AudioContext || window.webkitAudioContext)();
    A.analyser = A.ctx.createAnalyser();
    A.analyser.fftSize = 1024;
    A.gain = A.ctx.createGain();
    A.analyser.connect(A.gain);
    A.gain.connect(A.ctx.destination);
  }
  A.ctx.resume();
  A.next = 0;
  A.play = $('#listenPlay') ? $('#listenPlay').checked : true;
  A.gain.gain.value = A.play ? 1 : 0;

  App.ws = new WebSocket(`ws://${location.host}/ws/audio`);
  App.ws.binaryType = 'arraybuffer';
  App.ws.onmessage = (ev) => {
    if (!(ev.data instanceof ArrayBuffer)) return;
    const pcm = new Int16Array(ev.data);
    const buf = A.ctx.createBuffer(1, pcm.length, A.rate);
    const ch = buf.getChannelData(0);
    for (let i = 0; i < pcm.length; i++) ch[i] = pcm[i] / 32768;
    const src = A.ctx.createBufferSource();
    src.buffer = buf;
    src.connect(A.analyser);
    const now = A.ctx.currentTime;
    if (A.next < now) A.next = now + 0.06;       // small jitter buffer
    src.start(A.next);
    A.next += buf.duration;
  };
  startViz();
}
function stopAudioStream() {
  if (App.ws) { App.ws.onmessage = null; App.ws.close(); App.ws = null; }
  stopViz();
}

/* sample rate is taken from the active config */
function refreshAudioRate() { App.audio.rate = App.cfg ? App.cfg.audio.sampling_rate : 8000; }

/* ----- visualizer ----- */
function startViz() {
  const c = $('#viz'); if (!c) return;
  const ctx = c.getContext('2d');
  const A = App.audio;
  const draw = () => {
    App.viz.raf = requestAnimationFrame(draw);
    if (!A.analyser) return;
    const w = c.width, h = c.height;
    ctx.fillStyle = '#0c0f14'; ctx.fillRect(0, 0, w, h);
    const mode = $('#vizMode') ? $('#vizMode').value : 'wave';
    if (mode === 'none') return;
    if (mode === 'freq') {
      const n = A.analyser.frequencyBinCount;
      const data = new Uint8Array(n);
      A.analyser.getByteFrequencyData(data);
      const bw = w / n;
      ctx.fillStyle = '#4aa3ff';
      for (let i = 0; i < n; i++) {
        const bh = (data[i] / 255) * h;
        ctx.fillRect(i * bw, h - bh, bw + 0.5, bh);
      }
    } else {
      const n = A.analyser.fftSize;
      const data = new Uint8Array(n);
      A.analyser.getByteTimeDomainData(data);
      ctx.lineWidth = 2; ctx.strokeStyle = '#46c98b'; ctx.beginPath();
      for (let i = 0; i < n; i++) {
        const x = (i / n) * w, y = (data[i] / 255) * h;
        i ? ctx.lineTo(x, y) : ctx.moveTo(x, y);
      }
      ctx.stroke();
    }
  };
  draw();
}
function stopViz() { if (App.viz.raf) { cancelAnimationFrame(App.viz.raf); App.viz.raf = null; } }

document.addEventListener('change', (e) => {
  if (e.target.id === 'listenPlay' && App.audio.gain)
    App.audio.gain.gain.value = e.target.checked ? 1 : 0;
  if (e.target.id === 'notifyAutoplay')
    apiPost('/api/config', { detect: { autoplay_on_notify: e.target.checked } });
});

/* ----- video (MJPEG) ----- */
function startVideo() {
  refreshAudioRate();
  const wrap = $('#videoWrap');
  wrap.innerHTML = '';
  wrap.append(el('img', { src: '/stream?ts=' + Date.now(), alt: 'video' }));
}
function stopVideo() {
  const wrap = $('#videoWrap');
  if (wrap) wrap.innerHTML = '';     // closing the <img> stops the MJPEG stream
}

/* ----- status polling ----- */
async function refreshStatus() {
  try {
    const s = await apiGet('/api/status');
    const pill = $('#netPill');
    pill.className = 'pill ' + s.network.role;
    pill.textContent = (s.network.role === 'client' ? s.network.ssid : t('nav_access_point'));
    if (s.overheat) toast(t('overheat_warning'));
  } catch (_) {}
}
function scheduleStatus() {
  if (App.statusTimer) clearInterval(App.statusTimer);
  const sec = App.cfg && App.cfg.system ? App.cfg.system.query_interval : 20;
  App.statusTimer = setInterval(refreshStatus, Math.max(2, sec) * 1000);
}

/* ----- connection test (Standby) ----- */
$('#pingBtn').addEventListener('click', async () => {
  $('#pingResult').textContent = '…';
  const start = performance.now();
  await apiGet('/api/status').catch(() => {});
  $('#pingResult').textContent = Math.round(performance.now() - start) + ' ms';
});

/* ----- keep screen awake ----- */
let wakeLock = null;
async function keepAwake(on) {
  try {
    if (on && 'wakeLock' in navigator) wakeLock = await navigator.wakeLock.request('screen');
    else if (wakeLock) { wakeLock.release(); wakeLock = null; }
  } catch (_) {}
}

/* refresh audio rate whenever config changes */
const _origStart = startApp;

window.addEventListener('load', boot);
refreshAudioRate();
