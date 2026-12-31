// The installer page in a real browser, against a simulated board: Web
// Serial is a fake port (fake_serial.mjs) leading to the simulated STM32
// bootloader, and the firmware release is a test image served in place of
// firmware/. Covers what the Node tests can't: app.js and webserial.js.
import { createHash } from 'node:crypto';

import { expect, test } from '@playwright/test';

import { decodeSettings, SETTINGS_ADDRESS } from '../js/settings.js';

const FLASH_BASE = 0x08000000;
const APP = 0x08008000;

const hex = (bytes) => Buffer.from(bytes).toString('hex');

// A release image: bootloader vector table, then the application at 0x8000
// with its descriptor right after its vector table.
function releaseImage(version = [0, 3, 0], model = 'mini12') {
  const img = Buffer.alloc(0x8000 + 0x400, 0xff);
  for (let i = 8; i < 0x200; i++) img[i] = (i * 7) & 0xff;  // "bootloader code"
  img.writeUInt32LE(0x20007700, 0);
  img.writeUInt32LE(FLASH_BASE + 0xc1, 4);
  img.writeUInt32LE(0x20007700, 0x8000);
  img.writeUInt32LE(APP + 0xc1, 0x8004);
  img.set(descriptor(version, model), 0x80c0);
  for (let i = 0x8110; i < img.length; i++) img[i] = (i * 13) & 0xff;  // "application code"
  return img;
}

function descriptor(version, model) {
  const d = Buffer.alloc(80);
  d.write('PWAppDsc', 0, 'latin1');
  d[8] = 1;
  d[9] = 1;
  Buffer.from(version).copy(d, 12);
  d.writeUInt32LE(0x46ce9092, 16);
  d.writeUInt32LE(0x53544d50, 28);
  d.write(`com.punderworks.maestrocan.${model}`, 32, 'latin1');
  return d;
}

const IMAGES = Object.fromEntries(['micro6', 'mini12', 'mini18', 'mini24'].map((m) => [m, releaseImage([0, 3, 0], m)]));
const IMAGE = IMAGES.mini12;
const sha256 = (b) => createHash('sha256').update(b).digest('hex');
const entry = (m, image) => ({ file: `0.3.0/maestrocan-${m}-0.3.0-full.bin`, size: image.length, sha256: sha256(image) });

// Serves a release (or none) where the page looks for firmware/. `images`
// replaces what is served for some sizes.
async function serveRelease(page, { manifest, images = {} } = {}) {
  const served = { ...IMAGES, ...images };
  const m = manifest || {
    version: '0.3.0', tag: 'v0.3.0', release_url: '',
    images: Object.fromEntries(Object.entries(served).map(([k, image]) => [k, entry(k, image)])),
  };
  await page.route('**/firmware/manifest.json', (r) => r.fulfill({ json: m }));
  for (const [k, image] of Object.entries(served)) {
    await page.route(`**/firmware/${entry(k, image).file}`, (r) => r.fulfill({ body: image, contentType: 'application/octet-stream' }));
  }
}

// Gives the page a Web Serial whose one port is the simulated board.
async function withBoard(page, options = {}) {
  await page.addInitScript((opts) => {
    Object.defineProperty(navigator, 'serial', {
      value: {
        async requestPort(options) {
          window.__portOptions = options;
          const { FakePort } = await import('/e2e/fake_serial.mjs');
          window.__port = new FakePort(opts);
          return window.__port;
        },
      },
    });
  }, options);
}

const chip = (page, fn, arg) => page.evaluate(([f, a]) => new Function('port', 'arg', `return (${f})(port, arg)`)(window.__port, a), [fn.toString(), arg]);
const flashBytes = (page, address, length) => chip(page, (port, [a, n]) => Array.from(port.chip.flash.subarray(a - 0x08000000, a - 0x08000000 + n)), [address, length]);

async function connect(page) {
  await page.getByRole('button', { name: 'Connect', exact: true }).click();
  await expect(page.locator('#status')).toHaveText('Connected.');
}

test('without Web Serial the page says to use Chrome or Edge', async ({ page }) => {
  await serveRelease(page);
  await page.addInitScript(() => { delete Navigator.prototype.serial; });  // as in Safari or Firefox
  await page.goto('/index.html');
  await expect(page.locator('#unsupported')).toBeVisible();
  await expect(page.getByRole('button', { name: 'Connect', exact: true })).toBeDisabled();
});

const maestro = (page) => page.getByLabel('Which Maestro is it on?');
const RESET = { dataTerminalReady: false, requestToSend: true };
const BOOT0 = { dataTerminalReady: true, requestToSend: false };
const IDLE = { dataTerminalReady: false, requestToSend: false };

test('a new board connects and installs firmware with its settings', async ({ page }) => {
  await serveRelease(page);
  await withBoard(page);
  await page.goto('/index.html');
  await expect(page.locator('#unsupported')).toBeHidden();
  await expect(page.locator('#firmware-info')).toContainText('Firmware 0.3.0');
  await connect(page);

  // Only the board's own USB chip is offered, opened as the bootloader wants it.
  expect(await page.evaluate(() => window.__portOptions)).toEqual({ filters: [{ usbVendorId: 0x1a86 }] });
  const port = await chip(page, (p) => ({ opened: p.opened, signals: p.signals }));
  expect(port.opened).toMatchObject({ baudRate: 57600, parity: 'even', dataBits: 8, stopBits: 1 });
  expect(port.signals).toEqual([RESET, BOOT0]);
  await expect(page.locator('#board-chip')).toHaveText('STM32C092, bootloader 3.1');
  await expect(page.locator('#board-firmware')).toHaveText('none');
  await expect(page.locator('#board-boot')).toContainText('new chip');
  await expect(page.locator('#board-settings')).toHaveText('none');

  // Nothing says which Maestro it is, so the builder has to.
  await expect(page.locator('#install')).toBeDisabled();
  await maestro(page).selectOption({ label: 'Mini Maestro 24' });
  await page.getByLabel('Fixed node ID').fill('107');
  await page.getByLabel('Label', { exact: true }).fill('dome-panels');
  await page.getByRole('button', { name: 'Install firmware 0.3.0' }).click();
  await expect(page.locator('#status')).toHaveText('Done. The board is starting: "dome-panels", node ID 107.', { timeout: 20000 });

  expect(sha256(Buffer.from(await flashBytes(page, FLASH_BASE, IMAGE.length)))).toBe(sha256(IMAGES.mini24));
  const saved = decodeSettings(Uint8Array.from(await flashBytes(page, SETTINGS_ADDRESS, 48)));
  expect(saved).toEqual({ status: 'ok', config: { nodeId: 107, label: 'dome-panels' } });
  // Started with BOOT0 released, and not reset afterwards: a new chip's first
  // start resets itself, and a reset from here could cut that short.
  const end = await chip(page, (p) => ({ started: p.chip.started, boot0: p.boot0AtStart, signals: p.signals, closed: p.closed }));
  expect(end).toEqual({ started: FLASH_BASE, boot0: false, signals: [RESET, BOOT0, IDLE], closed: true });
  await expect(page.getByRole('button', { name: 'Connect', exact: true })).toBeVisible();
});

test('each size gets its own firmware', async ({ page }) => {
  await serveRelease(page);
  await withBoard(page);
  await page.goto('/index.html');
  for (const [key, title] of [['micro6', 'Micro Maestro 6'], ['mini18', 'Mini Maestro 18']]) {
    await maestro(page).selectOption({ label: title });
    await connect(page);
    await page.locator('#install').click();
    await expect(page.locator('#status')).toHaveText('Done. The board is starting: default label, automatic node ID.', { timeout: 20000 });
    expect(sha256(Buffer.from(await flashBytes(page, FLASH_BASE, IMAGE.length)))).toBe(sha256(IMAGES[key]));
  }
});

test("one board's settings don't carry over to the next", async ({ page }) => {
  await serveRelease(page);
  await withBoard(page);
  await page.goto('/index.html');
  await maestro(page).selectOption('mini24');
  await page.getByLabel('Fixed node ID').fill('107');
  await page.getByLabel('Label', { exact: true }).fill('dome-panels');
  await connect(page);  // filled in before connecting: kept
  await page.getByRole('button', { name: 'Install firmware 0.3.0' }).click();
  await expect(page.locator('#status')).toContainText('"dome-panels", node ID 107', { timeout: 20000 });
  await connect(page);  // another new board
  await expect(maestro(page)).toHaveValue('');
  await expect(page.getByLabel('Fixed node ID')).toHaveValue('');
  await expect(page.getByLabel('Label', { exact: true })).toHaveValue('');
});

test('a board in use shows its firmware and settings, and updates', async ({ page }) => {
  await serveRelease(page);
  await withBoard(page, {
    flash: [[FLASH_BASE, hex(releaseImage([0, 2, 5]))]],
    settings: { nodeId: 0, label: 'body-arms' },
    chip: { optr: 0x1effeeaa },  // nBOOT_SEL already cleared
  });
  await page.goto('/index.html');
  await connect(page);
  await expect(page.locator('#board-firmware')).toHaveText('0.2.5 (46ce9092) for the Mini Maestro 12. 0.3.0 is available');
  await expect(page.locator('#board-boot')).toHaveText('ready');
  await expect(page.locator('#board-settings')).toHaveText('"body-arms", automatic node ID (loaded into the form)');
  await expect(maestro(page)).toHaveValue('mini12');
  await expect(page.getByLabel('Fixed node ID')).toHaveValue('');
  await expect(page.getByLabel('Label', { exact: true })).toHaveValue('body-arms');
  await page.getByRole('button', { name: 'Update to 0.3.0' }).click();
  await expect(page.locator('#status')).toContainText('Done.', { timeout: 20000 });
  expect(sha256(Buffer.from(await flashBytes(page, FLASH_BASE, IMAGE.length)))).toBe(sha256(IMAGE));
});

test('changing the Maestro size is spelled out on the button', async ({ page }) => {
  await serveRelease(page);
  await withBoard(page, { flash: [[FLASH_BASE, hex(IMAGE)]] });
  await page.goto('/index.html');
  await connect(page);
  await expect(page.locator('#install')).toHaveText('Reinstall 0.3.0');
  await maestro(page).selectOption({ label: 'Mini Maestro 18' });
  await expect(page.locator('#install')).toHaveText('Change to Mini Maestro 18, 0.3.0');
});

test('disconnecting restarts the board into its firmware', async ({ page }) => {
  await serveRelease(page);
  await withBoard(page, { flash: [[FLASH_BASE, hex(IMAGE)]] });
  await page.goto('/index.html');
  await connect(page);
  await page.getByRole('button', { name: 'Disconnect' }).click();
  await expect(page.getByRole('button', { name: 'Connect', exact: true })).toBeVisible();
  expect(await chip(page, (p) => p.signals)).toEqual([RESET, BOOT0, RESET, IDLE]);
  expect(await chip(page, (p) => p.chip.log.length)).toBe(0);
});

test('settings alone are saved, with or without firmware', async ({ page }) => {
  await serveRelease(page);
  await withBoard(page);
  await page.goto('/index.html');
  await connect(page);
  await page.getByLabel('Label', { exact: true }).fill('left-arm');
  await page.getByRole('button', { name: 'Save settings only' }).click();
  await expect(page.locator('#status')).toContainText('This board has no firmware yet');
  const saved = decodeSettings(Uint8Array.from(await flashBytes(page, SETTINGS_ADDRESS, 48)));
  expect(saved.config).toEqual({ nodeId: 0, label: 'left-arm' });
  expect(await chip(page, (p) => p.chip.started)).toBe(null);  // never ran erased flash
});

test('a bad label or node ID is caught before anything is written', async ({ page }) => {
  await serveRelease(page);
  await withBoard(page);
  await page.goto('/index.html');
  await maestro(page).selectOption('mini12');
  await connect(page);
  for (const [field, bad, message] of [['Label', 'café', 'plain letters'], ['Fixed node ID (optional)', '70', '100-119']]) {
    const input = page.getByLabel(field, { exact: true });
    await input.fill(bad);
    await expect(page.locator('#form-error')).toContainText(message);
    await page.getByRole('button', { name: 'Install firmware 0.3.0' }).click();
    await page.getByRole('button', { name: 'Save settings only' }).click();
    await input.fill('');
  }
  await expect(page.locator('#form-error')).toHaveText('');
  expect(await chip(page, (p) => p.chip.log.length)).toBe(0);
});

test('a download that fails its checksum is never written', async ({ page }) => {
  const manifest = { version: '0.3.0', tag: 'v0.3.0', release_url: '', images: { mini12: { ...entry('mini12', IMAGE), sha256: '0'.repeat(64) } } };
  await serveRelease(page, { manifest });
  await withBoard(page);
  await page.goto('/index.html');
  await maestro(page).selectOption('mini12');
  await connect(page);
  await page.getByRole('button', { name: 'Install firmware 0.3.0' }).click();
  await expect(page.locator('#status')).toContainText("doesn't match its checksum");
  expect(await chip(page, (p) => p.chip.log.length)).toBe(0);
});

test('firmware packaged under the wrong size is never written', async ({ page }) => {
  await serveRelease(page, { images: { mini24: IMAGES.mini12 } });
  await withBoard(page);
  await page.goto('/index.html');
  await maestro(page).selectOption('mini24');
  await connect(page);
  await page.getByRole('button', { name: 'Install firmware 0.3.0' }).click();
  await expect(page.locator('#status')).toContainText('not the Mini Maestro 24');
  expect(await chip(page, (p) => p.chip.log.length)).toBe(0);
});

test("another board's firmware is refused, and it is restarted untouched", async ({ page }) => {
  await serveRelease(page);
  const other = Buffer.from(IMAGE);
  other.fill(0, 0x80c0 + 32, 0x80c0 + 80);
  other.write('com.punderworks.droidcanbridge', 0x80c0 + 32, 'latin1');
  await withBoard(page, { flash: [[FLASH_BASE, hex(other)]] });
  await page.goto('/index.html');
  await page.getByRole('button', { name: 'Connect', exact: true }).click();
  await expect(page.locator('#status')).toContainText("This isn't a MaestroCAN: its firmware is for com.punderworks.droidcanbridge.");
  await expect(page.locator('#install')).toBeDisabled();
  expect(await chip(page, (p) => ({ signals: p.signals, log: p.chip.log.length, closed: p.closed })))
    .toEqual({ signals: [RESET, BOOT0, RESET, IDLE], log: 0, closed: true });
});

test('a board that never answers is reported, and the port closed', async ({ page }) => {
  await serveRelease(page);
  await withBoard(page, { silent: true });
  await page.goto('/index.html');
  await page.getByRole('button', { name: 'Connect', exact: true }).click();
  await expect(page.locator('#status')).toContainText('No answer from the bootloader', { timeout: 10000 });
  await expect.poll(() => chip(page, (p) => p.closed)).toBe(true);
  await expect(page.locator('#board')).toBeHidden();
});

test('with no release yet, settings can still be saved', async ({ page }) => {
  await serveRelease(page, { manifest: { version: null } });
  await withBoard(page);
  await page.goto('/index.html');
  await maestro(page).selectOption('mini12');
  await expect(page.locator('#firmware-info')).toContainText('No firmware release has been published yet');
  await connect(page);
  await expect(page.locator('#install')).toBeDisabled();
  await expect(page.getByRole('button', { name: 'Save settings only' })).toBeEnabled();
});
