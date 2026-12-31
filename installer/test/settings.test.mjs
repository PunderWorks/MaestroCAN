import { test } from 'node:test';
import assert from 'node:assert/strict';

import { configProblem, crc32, decodeSettings, defaultConfig, encodeSettings, SETTINGS_SIZE } from '../js/settings.js';

// The first is test/test_core/test_core.cpp's golden record. Both were made
// with Python's struct and zlib: firmware and installer must agree on every byte.
const VECTORS = [
  { config: { nodeId: 107, label: 'dome-panels' },
    hex: '4d434e53016b0000646f6d652d70616e656c73000000000000000000000000000000000000000000000000006ef3b48a' },
  { config: { nodeId: 0, label: '' },
    hex: '4d434e53010000000000000000000000000000000000000000000000000000000000000000000000000000008ac0829e' },
];

const fromHex = (hex) => Uint8Array.from(hex.match(/../g), (h) => parseInt(h, 16));
const golden = () => fromHex(VECTORS[0].hex);
function reseal(rec) {
  new DataView(rec.buffer).setUint32(44, crc32(rec.subarray(0, 44)), true);
  return rec;
}

test('crc32 matches zlib', () => {
  assert.equal(crc32(new TextEncoder().encode('123456789')), 0xcbf43926);
  assert.equal(crc32(new Uint8Array(0)), 0);
});

test('encode and decode match the golden bytes', () => {
  for (const v of VECTORS) {
    assert.deepEqual(encodeSettings(v.config), fromHex(v.hex));
    assert.deepEqual(decodeSettings(fromHex(v.hex)), { status: 'ok', config: v.config });
  }
});

test('an erased page means defaults', () => {
  assert.equal(decodeSettings(new Uint8Array(48).fill(0xff)).status, 'default');
});

test('foreign, newer, short and damaged records are refused', () => {
  let rec = golden();
  rec[0] ^= 1;
  assert.equal(decodeSettings(rec).status, 'unrecognized');
  rec = golden();
  rec[4] = 2;
  assert.equal(decodeSettings(reseal(rec)).status, 'newer layout');
  assert.equal(decodeSettings(golden().subarray(0, 47)).status, 'unrecognized');
  for (let i = 5; i < SETTINGS_SIZE; i++) {
    rec = golden();
    rec[i] ^= 0x10;
    assert.equal(decodeSettings(rec).status, 'damaged', `byte ${i}`);
  }
});

test('out-of-range values are refused, as the firmware does', () => {
  for (const [at, value] of [[5, 99], [5, 120], [8, 0x07], [8, 0x80], [25, 0x78], [40, 0x78]]) {
    const rec = golden();
    rec[at] = value;
    assert.equal(decodeSettings(reseal(rec)).status, 'out of range', `byte ${at} = ${value}`);
  }
});

test('encode refuses what the firmware would not accept', () => {
  assert.equal(configProblem(defaultConfig()), null);
  for (const bad of [
    { nodeId: 99 }, { nodeId: 120 }, { nodeId: 100.5 }, { nodeId: NaN },
    { label: 'x'.repeat(33) }, { label: 'tab\there' }, { label: 'café' },
  ]) {
    assert.throws(() => encodeSettings({ ...defaultConfig(), ...bad }), Error, JSON.stringify(bad));
  }
  assert.doesNotThrow(() => encodeSettings({ nodeId: 100, label: 'x'.repeat(32) }));
});
