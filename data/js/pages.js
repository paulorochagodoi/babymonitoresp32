/* ===========================================================================
 *  OpenBabyMonitor ESP32 - secondary pages: drawer menu, schema-driven
 *  settings, network configuration, system info and event-history timeline.
 *  Depends on helpers/state defined in app.js.
 * ========================================================================= */
'use strict';

/* Settings schema mirrors the original config.json ranges/options. */
const SCHEMA = {
  detect: { titleKey: 'nav_notification', fields: [
    { k: 'interval', type: 'range', min: 0, max: 60, step: 1, label: 's_interval' },
    { k: 'model', type: 'select', label: 's_model', options: [
      ['sound_level_threshold', 'model_sound_level_threshold'],
      ['small_network', 'model_small_network'],
      ['large_network', 'model_large_network']] },
    { k: 'min_sound_contrast', type: 'range', min: 0, max: 40, step: 0.1, label: 's_min_sound_contrast' },
    { k: 'background_loudness_level_offset', type: 'range', min: -25, max: 25, step: 0.1, label: 's_background_loudness_level_offset' },
    { k: 'amplification', type: 'range', min: 1, max: 40, step: 0.5, label: 's_amplification' },
    { k: 'fraction_threshold', type: 'range', min: 0, max: 100, step: 1, label: 's_fraction_threshold' },
    { k: 'consecutive_recordings', type: 'range', min: 1, max: 20, step: 1, label: 's_consecutive_recordings' },
    { k: 'probability_threshold', type: 'range', min: 0, max: 100, step: 1, label: 's_probability_threshold' },
    { k: 'min_notification_interval', type: 'range', min: 0, max: 1800, step: 1, label: 's_min_notification_interval' },
    { k: 'autoplay_on_notify', type: 'bool', label: 's_autoplay_on_notify' },
    { k: 'notify_on_crying', type: 'bool', label: 's_notify_on_crying' },
    { k: 'notify_on_babbling', type: 'bool', label: 's_notify_on_babbling' },
    { k: 'notify_and_or', type: 'select', label: 's_notify_and_or', options: [['or', 'opt_or'], ['and', 'opt_and']] },
  ]},
  audio: { titleKey: 'nav_audio', fields: [
    { k: 'gain', type: 'range', min: 0, max: 100, step: 1, label: 's_gain' },
    { k: 'volume', type: 'range', min: 0.1, max: 10, step: 0.1, label: 's_volume' },
    { k: 'sampling_rate', type: 'range', min: 8000, max: 48000, step: 1000, label: 's_sampling_rate' },
    { k: 'min_frequency', type: 'range', min: 0, max: 2000, step: 20, label: 's_min_frequency' },
    { k: 'max_frequency', type: 'range', min: 2000, max: 22000, step: 200, label: 's_max_frequency' },
  ]},
  video: { titleKey: 'nav_video', camera: true, fields: [
    { k: 'vertical_resolution', type: 'select', label: 's_vertical_resolution', options: [
      ['240', 'res_240'], ['480', 'res_480'], ['600', 'res_600'], ['720', 'res_720'], ['768', 'res_768']] },
    { k: 'framerate', type: 'range', min: 1, max: 30, step: 1, label: 's_framerate' },
    { k: 'quality', type: 'range', min: 10, max: 40, step: 1, label: 's_quality' },
    { k: 'rotation', type: 'select', label: 's_rotation', options: [['0', 'rot_0'], ['90', 'rot_90'], ['180', 'rot_180'], ['270', 'rot_270']] },
    { k: 'flip_horizontally', type: 'bool', label: 's_flip_horizontally' },
    { k: 'flip_vertically', type: 'bool', label: 's_flip_vertically' },
    { k: 'capture_audio', type: 'bool', label: 's_capture_audio' },
    { k: 'show_time', type: 'bool', label: 's_show_time' },
  ]},
  system: { titleKey: 'nav_system', fields: [
    { k: 'query_interval', type: 'range', min: 1, max: 300, step: 1, label: 's_query_interval' },
    { k: 'measure_temperature', type: 'bool', label: 's_measure_temperature' },
    { k: 'warn_overheat', type: 'bool', label: 's_warn_overheat' },
  ]},
};

/* ----- drawer menu ----- */
$('#menuBtn').addEventListener('click', openDrawer);

function openDrawer() {
  const items = [];
  const link = (key, fn) => el('a', { onclick: () => { closeDrawer(); fn(); } }, t(key));
  items.push(el('div', { class: 'group' }, t('nav_settings')));
  items.push(link('nav_notification', () => renderSettings('detect')));
  items.push(link('nav_audio', () => renderSettings('audio')));
  if (App.cfg.has_camera) items.push(link('nav_video', () => renderSettings('video')));
  items.push(link('nav_network', renderNetwork));
  items.push(link('nav_system', () => renderSettings('system')));
  items.push(el('div', { class: 'group' }, t('nav_title')));
  items.push(link('nav_timeline', renderTimeline));
  items.push(link('nav_server_status', renderStatusPage));
  items.push(el('div', { class: 'group' }, t('nav_language')));
  ['en', 'no', 'pt-br'].forEach((lng) => items.push(
    el('a', { onclick: async () => { closeDrawer(); await loadLang(lng); apiPost('/api/config', { device: { language: lng } }); App.cfg.device.language = lng; } },
      ({ en: 'English', no: 'Norsk', 'pt-br': 'Português (BR)' })[lng])));
  items.push(el('div', { class: 'group' }, t('nav_server')));
  items.push(link('nav_reboot', confirmReboot));
  items.push(link('nav_sign_out', signOut));

  const sheet = el('div', { class: 'sheet' }, ...items);
  const drawer = el('div', { class: 'drawer', onclick: (e) => { if (e.target === drawer) closeDrawer(); } }, sheet);
  $('#drawer').innerHTML = '';
  $('#drawer').append(drawer);
}
function closeDrawer() { $('#drawer').innerHTML = ''; }

function clearPage() { $('#pageHost').innerHTML = ''; }

/* ----- schema-driven settings page ----- */
function renderSettings(group) {
  const spec = SCHEMA[group];
  const data = App.cfg[group];
  const host = $('#pageHost');
  host.innerHTML = '';
  const panel = el('div', { class: 'panel' });
  panel.append(el('h2', {}, t(spec.titleKey)));
  const draft = { ...data };

  spec.fields.forEach((f) => {
    const field = el('div', { class: 'field' });
    const labelRow = el('div', { class: 'label' }, t(f.label));
    if (f.type === 'range') {
      const valSpan = el('span', { class: 'rangeval' }, String(data[f.k]));
      const head = el('div', { class: 'row' }, labelRow, valSpan); head.style.padding = '0';
      const input = el('input', { type: 'range', min: f.min, max: f.max, step: f.step, value: data[f.k] });
      input.addEventListener('input', () => { valSpan.textContent = input.value; draft[f.k] = f.step < 1 ? parseFloat(input.value) : parseInt(input.value); });
      field.append(head, input);
    } else if (f.type === 'select') {
      const sel = el('select');
      f.options.forEach(([v, lk]) => sel.append(el('option', { value: v }, t(lk))));
      sel.value = String(data[f.k]);
      sel.addEventListener('change', () => { draft[f.k] = isNaN(+sel.value) ? sel.value : +sel.value; if (f.k === 'vertical_resolution' || f.k === 'rotation') draft[f.k] = parseInt(sel.value); });
      field.append(labelRow, sel);
    } else if (f.type === 'bool') {
      const sw = el('label', { class: 'switch' });
      const input = el('input', { type: 'checkbox' });
      input.checked = !!data[f.k];
      input.addEventListener('change', () => { draft[f.k] = input.checked; });
      sw.append(input, el('span', { class: 'slider' }));
      const row = el('div', { class: 'row' }, labelRow, sw); row.style.padding = '0';
      field.append(row);
    }
    panel.append(field);
  });

  const actions = el('div', { class: 'row' },
    el('button', { class: 'btn secondary', onclick: () => confirmReset(group) }, t('reset')),
    el('button', { class: 'btn', onclick: async () => {
      await apiPost('/api/config', { [group]: draft });
      App.cfg[group] = draft;
      if (group === 'audio') refreshAudioRate();
      if (group === 'system') scheduleStatus();
      toast(t('saved'));
    } }, t('save')));
  panel.append(actions);
  host.append(panel);
}

async function confirmReset(group) {
  if (!confirm(t('sure_want_to_reset'))) return;
  await apiPost('/api/config/reset');
  App.cfg = await apiGet('/api/config');
  renderSettings(group);
  toast(t('saved'));
}

/* ----- network page ----- */
async function renderNetwork() {
  const host = $('#pageHost');
  host.innerHTML = '';
  const info = await apiGet('/api/network');

  const status = el('div', { class: 'panel' },
    el('h2', {}, t('nav_network')),
    el('div', { class: 'row' }, el('label', {}, t('net_current')),
      el('span', {}, info.role === 'client' ? info.ssid : t('nav_access_point'))),
    el('div', { class: 'row' }, el('label', {}, 'IP'), el('span', { class: 'muted' }, info.ip)));
  host.append(status);

  // Known networks
  const known = el('div', { class: 'panel' }, el('h2', {}, t('net_known')));
  if (info.known.length === 0) known.append(el('p', { class: 'muted' }, t('nav_client_no_network')));
  info.known.forEach((ssid) => known.append(el('div', { class: 'row' },
    el('span', {}, ssid),
    el('button', { class: 'btn secondary', onclick: async () => { await apiPost('/api/network/forget', { ssid }); renderNetwork(); } }, t('net_forget')))));
  if (info.known.length) known.append(el('div', { class: 'row' }, el('span', {}),
    el('button', { class: 'btn danger', onclick: async () => { await apiPost('/api/network/forget', { ssid: '*' }); renderNetwork(); } }, t('net_forget_all'))));
  host.append(known);

  // Scan + connect
  const scanPanel = el('div', { class: 'panel' }, el('h2', {}, t('net_scan')));
  const list = el('div', {});
  const scanBtn = el('button', { class: 'btn block', onclick: async () => {
    list.innerHTML = '…';
    const nets = await apiGet('/api/network/scan');
    list.innerHTML = '';
    nets.sort((a, b) => b.rssi - a.rssi).forEach((n) => {
      const row = el('div', { class: 'row' },
        el('span', {}, `${n.ssid} ${n.secure ? '🔒' : ''} ${n.rssi}dBm`),
        el('button', { class: 'btn secondary', onclick: () => connectTo(n.ssid, n.secure) }, t('net_connect')));
      list.append(row);
    });
  } }, t('net_scan'));
  scanPanel.append(scanBtn, list);
  host.append(scanPanel);

  if (info.role === 'client') {
    host.append(el('div', { class: 'panel' },
      el('button', { class: 'btn block', onclick: async () => { if (confirm(t('nav_want_to_create_ap'))) { await apiPost('/api/network/ap'); toast(t('nav_you_are_in_client_mode')); } } }, t('net_activate_ap'))));
  }

  // Device / credentials
  const dev = el('div', { class: 'panel' }, el('h2', {}, t('nav_system')));
  const draft = {};
  const textField = (key, label, val, ph) => {
    const input = el('input', { type: key.includes('password') ? 'password' : 'text', value: val ?? '', placeholder: ph || '' });
    input.addEventListener('input', () => { draft[key] = input.value; });
    return el('div', { class: 'field' }, el('div', { class: 'label' }, t(label)), input);
  };
  dev.append(textField('hostname', 's_hostname', App.cfg.device.hostname));
  dev.append(textField('ap_ssid', 's_ap_ssid', App.cfg.device.ap_ssid));
  const chan = el('input', { type: 'number', min: 1, max: 13, value: App.cfg.device.ap_channel });
  chan.addEventListener('input', () => { draft.ap_channel = parseInt(chan.value); });
  dev.append(el('div', { class: 'field' }, el('div', { class: 'label' }, t('s_ap_channel')), chan));
  dev.append(textField('ap_password', 's_ap_password', '', t('leave_blank_unchanged')));
  dev.append(textField('web_password', 's_web_password', '', t('leave_blank_unchanged')));
  dev.append(el('div', { class: 'row' }, el('span', {}),
    el('button', { class: 'btn', onclick: async () => {
      const res = await apiPost('/api/config', { device: draft });
      const r = await res.json();
      Object.assign(App.cfg.device, draft);
      toast(t('saved') + (r.restart_network ? ' — ' + t('must_reboot_for_changes') : ''));
    } }, t('save'))));
  host.append(dev);
}

function connectTo(ssid, secure) {
  const psk = secure ? prompt(`${t('net_connect')} ${ssid}\n${t('net_password_ph')}:`) : '';
  if (secure && psk === null) return;
  apiPost('/api/network/connect', { ssid, psk: psk || '' });
  toast(t('nav_you_are_in_ap_mode'));
}

/* ----- system / server status page ----- */
async function renderStatusPage() {
  const host = $('#pageHost');
  host.innerHTML = '';
  const s = await apiGet('/api/status');
  const fmtUptime = (sec) => {
    const d = Math.floor(sec / 86400), h = Math.floor(sec % 86400 / 3600), m = Math.floor(sec % 3600 / 60);
    return (d ? d + 'd ' : '') + h + 'h ' + m + 'm';
  };
  const panel = el('div', { class: 'panel' }, el('h2', {}, t('nav_server_status')),
    el('div', { class: 'row' }, el('label', {}, t('st_mode')), el('span', {}, t(s.mode))),
    el('div', { class: 'row' }, el('label', {}, t('st_uptime')), el('span', {}, fmtUptime(s.uptime_s))),
    el('div', { class: 'row' }, el('label', {}, t('st_temperature')),
      el('span', {}, s.temperature_c == null ? '—' : s.temperature_c.toFixed(1) + ' °C')),
    el('div', { class: 'row' }, el('label', {}, t('st_free_heap')), el('span', {}, Math.round(s.free_heap / 1024) + ' KB')),
    el('div', { class: 'row' }, el('label', {}, t('st_fw')), el('span', {}, s.fw_version)),
    el('div', { class: 'row' }, el('label', {}, t('nav_timeline')), el('span', {}, String(s.event_count))));
  host.append(panel);
}

/* ----- timeline page ----- */
let timelineFilter = 'all';
async function renderTimeline() {
  const host = $('#pageHost');
  host.innerHTML = '';
  const panel = el('div', { class: 'panel' });
  panel.append(el('h2', {}, t('timeline')));

  const filters = el('div', { class: 'filters' });
  [['all', 'filter_all'], ['sound', 'filter_sound'], ['crying', 'filter_crying'],
   ['babbling', 'filter_babbling'], ['mixed', 'filter_mixed']].forEach(([v, lk]) => {
    const c = el('button', { class: 'chip' + (timelineFilter === v ? ' active' : '') }, t(lk));
    c.addEventListener('click', () => { timelineFilter = v; renderTimeline(); });
    filters.append(c);
  });
  panel.append(filters);

  const data = await apiGet('/api/events?filter=' + timelineFilter);
  const listBox = el('div', {});
  if (!data.events.length) listBox.append(el('p', { class: 'muted' }, t('timeline_empty')));

  const typeColor = { sound: '#8a97a8', crying: '#ff6b6b', babbling: '#46c98b',
    crying_and_babbling: '#f2c14e', crying_or_babbling: '#f2c14e' };
  const typeLabel = { sound: 'event_sound', crying: 'event_crying', babbling: 'event_babbling',
    crying_and_babbling: 'event_crying_and_babbling', crying_or_babbling: 'event_crying_or_babbling' };

  let lastDay = '';
  data.events.forEach((ev) => {
    const dt = new Date(ev.t * 1000);
    const day = dayLabel(dt, data.now);
    if (day !== lastDay) { listBox.append(el('div', { class: 'daygroup' }, day)); lastDay = day; }
    listBox.append(el('div', { class: 'event' },
      el('span', { class: 'dot', style: `background:${typeColor[ev.type] || '#888'}` }),
      el('span', { class: 'etype' }, t(typeLabel[ev.type] || ev.type)),
      el('span', { class: 'etime' }, dt.toLocaleTimeString())));
  });
  panel.append(listBox);

  if (data.events.length) panel.append(el('div', { class: 'row' }, el('span', {}),
    el('button', { class: 'btn danger', onclick: async () => {
      if (confirm(t('sure_want_to_clear'))) { await apiPost('/api/events/clear'); renderTimeline(); }
    } }, t('timeline_clear'))));
  host.append(panel);
}

function dayLabel(dt, nowEpoch) {
  const now = new Date((nowEpoch || Math.floor(Date.now() / 1000)) * 1000);
  const sameDay = (a, b) => a.toDateString() === b.toDateString();
  const yest = new Date(now); yest.setDate(now.getDate() - 1);
  if (sameDay(dt, now)) return t('today');
  if (sameDay(dt, yest)) return t('yesterday');
  return dt.toLocaleDateString();
}

/* ----- misc actions ----- */
async function signOut() {
  if (!confirm(t('nav_want_to_sign_out'))) return;
  await apiPost('/api/signout');
  showSignin();
}
async function confirmReboot() {
  if (!confirm(t('nav_want_to_reboot'))) return;
  await apiPost('/api/reboot');
  toast(t('will_reboot'));
}
