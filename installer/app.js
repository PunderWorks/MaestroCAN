// app.js: the installer page. Wiring only: the protocol, the settings record
// and the install order live in js/, where the tests cover them.

import { configProblem, defaultConfig, NODE_ID_AUTO } from './js/settings.js';
import { Stm32Boot } from './js/stm32boot.js';
import {
  hasFirmware, identify, installedSummary, modelByKey, MODELS, readBootState, readInstalled, readSettings, sha256Hex, startFirmware, writeFirmware, writeSettings,
} from './js/installer.js';
import { USB_FILTERS, WebSerialTransport } from './js/webserial.js';

const $ = (id) => document.getElementById(id);
const ui = {
  connect: $('connect'), disconnect: $('disconnect'), install: $('install'), save: $('save'),
  board: $('board'), chip: $('board-chip'), firmware: $('board-firmware'), boot: $('board-boot'), saved: $('board-settings'),
  model: $('model'), nodeId: $('node-id'), label: $('label'), formError: $('form-error'),
  firmwareInfo: $('firmware-info'), progress: $('progress'), status: $('status'), log: $('log'),
};

let transport = null;
let boot = null;
let manifest = null;
let busy = false;
let unfinished = false;  // a run failed, so the form still belongs to that board
let installed = null;  // readInstalled() of the connected board

function log(msg) {
  ui.log.textContent += `${new Date().toLocaleTimeString()}  ${msg}\n`;
  ui.log.scrollTop = ui.log.scrollHeight;
}

function status(msg, cls = '') {
  ui.status.textContent = msg;
  ui.status.className = cls;
  if (msg) log(msg);
}

const sentence = (e) => (/[.!?]$/.test(e.message) ? e.message : `${e.message}.`);

// ---- Form -----------------------------------------------------------------------

for (const m of MODELS) ui.model.add(new Option(m.title, m.key));

const chosenModel = () => modelByKey(ui.model.value);

function readForm() {
  // valueAsNumber is NaN for anything that isn't a number, which includes "12e".
  const automatic = ui.nodeId.value === '' && !ui.nodeId.validity.badInput;
  return { nodeId: automatic ? NODE_ID_AUTO : ui.nodeId.valueAsNumber, label: ui.label.value.trim() };
}

function fillForm(c) {
  ui.nodeId.value = c.nodeId === NODE_ID_AUTO ? '' : c.nodeId;
  ui.label.value = c.label;
}

// For the next board. Keeping one board's fixed ID or label would give two
// boards the same one.
function clearForm() {
  fillForm(defaultConfig());
  ui.model.value = '';
  formProblem();
}

// As in: "dome-panels", node ID 107
function describe(c) {
  const id = c.nodeId === NODE_ID_AUTO ? 'automatic node ID' : `node ID ${c.nodeId}`;
  return `${c.label ? `"${c.label}"` : 'default label'}, ${id}`;
}

function formProblem() {
  const problem = configProblem(readForm());
  ui.formError.textContent = problem || '';
  return problem;
}

// The install button says what it will do for the connected board.
function installLabel() {
  const available = manifest && manifest.version ? manifest.version : null;
  if (installed) return installedSummary(installed, available, chosenModel()).action || 'Install firmware and save settings';
  return available ? `Install firmware ${available}` : 'Install firmware and save settings';
}

function refreshButtons() {
  ui.install.textContent = installLabel();
  const ready = !!boot && !busy;
  ui.connect.disabled = busy || !navigator.serial;
  ui.connect.hidden = !!boot;
  ui.disconnect.hidden = !boot;
  ui.disconnect.disabled = busy;
  ui.install.disabled = !ready || !manifest || !manifest.version || !chosenModel();
  ui.save.disabled = !ready;
}

ui.model.addEventListener('change', refreshButtons);
for (const el of [ui.nodeId, ui.label]) el.addEventListener('input', formProblem);

// ---- Firmware -------------------------------------------------------------------

async function loadManifest() {
  try {
    const res = await fetch('firmware/manifest.json', { cache: 'no-cache' });
    if (!res.ok) throw new Error(`HTTP ${res.status}`);
    manifest = await res.json();
  } catch (e) {
    manifest = null;
    ui.firmwareInfo.textContent = `Couldn't load the firmware details (${e.message}). Saving settings still works.`;
    return;
  }
  if (!manifest.version) {
    ui.firmwareInfo.textContent = 'No firmware release has been published yet. Saving settings still works.';
  } else {
    ui.firmwareInfo.innerHTML = '';
    ui.firmwareInfo.append(`Firmware ${manifest.version}. `);
    if (manifest.release_url) {
      const a = document.createElement('a');
      a.href = manifest.release_url;
      a.textContent = 'Release notes';
      ui.firmwareInfo.append(a);
    }
  }
}

async function fetchImage(model) {
  const entry = manifest.images[model.key];
  if (!entry) throw new Error(`This release has no firmware for the ${model.title}.`);
  const res = await fetch(`firmware/${entry.file}`, { cache: 'no-cache' });
  if (!res.ok) throw new Error(`Couldn't download the firmware (HTTP ${res.status}).`);
  const image = new Uint8Array(await res.arrayBuffer());
  if (image.length !== entry.size || (await sha256Hex(image)) !== entry.sha256) {
    throw new Error('The downloaded firmware doesn\'t match its checksum. Reload the page and try again.');
  }
  return image;
}

// ---- Connection -----------------------------------------------------------------

async function connect() {
  let port;
  try {
    port = await navigator.serial.requestPort({ filters: USB_FILTERS });
  } catch (_) {
    return;  // picker cancelled
  }
  busy = true;
  refreshButtons();
  try {
    transport = new WebSerialTransport(port);
    await transport.open();
    status('Restarting the board into its bootloader…');
    await transport.enterBootloader();
    const b = new Stm32Boot(transport);
    const info = await identify(b);
    boot = b;
    ui.chip.textContent = `STM32C092, bootloader ${info.version}`;
    installed = await readInstalled(b);
    if (installed.layout === 'other') {
      throw new Error(`This isn't a MaestroCAN: its firmware is for ${installed.board}. Nothing was changed.`);
    }
    if (installed.model && !chosenModel()) ui.model.value = installed.model.key;
    ui.firmware.textContent = installedSummary(installed, manifest && manifest.version ? manifest.version : null, null).text;
    const state = await readBootState(b);
    if (!state) {
      ui.boot.textContent = 'unknown (option bytes unreadable)';
      ui.boot.className = 'warn';
    } else if (state.protected) {
      ui.boot.textContent = 'read protection is on: this installer can\'t update this chip';
      ui.boot.className = 'bad';
    } else if (state.bootFromPin) {
      ui.boot.textContent = 'ready';
      ui.boot.className = 'ok';
    } else {
      ui.boot.textContent = 'new chip: the firmware finishes setting it up when it first starts';
      ui.boot.className = 'warn';
    }
    const saved = await readSettings(b);
    if (saved.config) {
      fillForm(saved.config);
      ui.saved.textContent = `${describe(saved.config)} (loaded into the form)`;
      ui.saved.className = 'ok';
    } else {
      ui.saved.textContent = saved.status === 'default' ? 'none' : `${saved.status}: saving replaces them`;
      ui.saved.className = saved.status === 'default' ? '' : 'warn';
    }
    ui.board.hidden = false;
    status('Connected.', 'ok');
  } catch (e) {
    status(sentence(e), 'bad');
    await disconnect();
  } finally {
    busy = false;
    refreshButtons();
  }
}

// Closes the port. Unless the firmware was just started, restarts the board
// first, so it doesn't stay in its bootloader.
async function disconnect({ started = false } = {}) {
  boot = null;
  installed = null;
  ui.board.hidden = true;
  if (transport) {
    const t = transport;
    transport = null;
    try { if (!started) await t.restart(); } catch (_) { /* unplugged */ }
    try { await t.close(); } catch (_) { /* gone */ }
  }
  refreshButtons();
}

// ---- Install --------------------------------------------------------------------

async function run(withFirmware) {
  if (formProblem()) return;
  const config = readForm();
  const model = chosenModel();
  busy = true;
  unfinished = false;
  refreshButtons();
  ui.progress.hidden = !withFirmware;
  ui.progress.value = 0;
  try {
    if (withFirmware) {
      status(`Downloading firmware ${manifest.version} for the ${model.title}…`);
      const image = await fetchImage(model);
      status('Writing firmware…');
      await writeFirmware(boot, image, model, (done, total) => { ui.progress.value = done / total; });
      log(`Firmware ${manifest.version} written and verified.`);
    }
    status('Saving settings…');
    await writeSettings(boot, config);
    log(`Settings saved: ${describe(config)}.`);
    if (!(await hasFirmware(boot))) {
      status('Settings saved. This board has no firmware yet: choose its Maestro and install it.', 'warn');
      return;
    }
    await transport.releaseBoot();
    await startFirmware(boot);
    status(`Done. The board is starting: ${describe(config)}.`, 'ok');
    await disconnect({ started: true });
    clearForm();
  } catch (e) {
    unfinished = true;
    status(`${sentence(e)} The board can still be reached over USB: disconnect, connect and run it again.`, 'bad');
  } finally {
    busy = false;
    refreshButtons();
  }
}

ui.connect.addEventListener('click', connect);
ui.disconnect.addEventListener('click', async () => {
  busy = true;  // restarting the board takes a moment
  refreshButtons();
  await disconnect();
  if (!unfinished) clearForm();
  busy = false;
  refreshButtons();
});
ui.install.addEventListener('click', () => run(true));
ui.save.addEventListener('click', () => run(false));

if (!navigator.serial) $('unsupported').hidden = false;
fillForm(defaultConfig());
refreshButtons();
loadManifest().then(refreshButtons);
