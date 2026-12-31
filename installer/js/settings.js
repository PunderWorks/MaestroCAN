// settings.js: the board's settings record, as src/core/settings.{h,cpp}
// define it. The two are held together by the same golden record
// (test/test_core/test_core.cpp and installer/test/settings.test.mjs).
//
// Layout v1, little-endian, 48 bytes:
//   0 u32 magic "MCNS" | 4 u8 layout 1 | 5 u8 fixed node ID, 0: automatic
//   6 u8 reserved[2] | 8 char label[33] | 41 u8 reserved[3]
//   44 u32 CRC-32 of bytes 0-43

export const SETTINGS_ADDRESS = 0x0801f800;
export const SETTINGS_SIZE = 48;
const MAGIC = 0x534e434d;
const LAYOUT = 1;
const LABEL_OFFSET = 8;
const LABEL_FIELD = 33;
const CRC_OFFSET = 44;

export const NODE_ID_MIN = 100;  // PunderCAN node_ids: MaestroCAN's block
export const NODE_ID_MAX = 119;
export const NODE_ID_AUTO = 0;   // the board picks its own
export const LABEL_MAX = 32;

export function defaultConfig() {
  return { nodeId: NODE_ID_AUTO, label: '' };
}

const CRC_TABLE = (() => {
  const t = new Uint32Array(256);
  for (let n = 0; n < 256; n++) {
    let c = n;
    for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
    t[n] = c >>> 0;
  }
  return t;
})();

// CRC-32 (IEEE, as zlib's crc32 and PunderCAN's punder_can::crc32).
export function crc32(bytes) {
  let c = 0xffffffff;
  for (const b of bytes) c = CRC_TABLE[(c ^ b) & 0xff] ^ (c >>> 8);
  return (c ^ 0xffffffff) >>> 0;
}

const printable = (code) => code >= 0x20 && code <= 0x7e;

// Why `config` can't be stored, or null if it can. The same rules as the
// firmware's, with messages for the form.
export function configProblem(c) {
  if (c.nodeId !== NODE_ID_AUTO &&
      (!Number.isInteger(c.nodeId) || c.nodeId < NODE_ID_MIN || c.nodeId > NODE_ID_MAX)) {
    return `The node ID must be ${NODE_ID_MIN}-${NODE_ID_MAX}, or empty to let the board pick.`;
  }
  if (typeof c.label !== 'string' || c.label.length > LABEL_MAX) {
    return `The label can be at most ${LABEL_MAX} characters.`;
  }
  for (let i = 0; i < c.label.length; i++) {
    if (!printable(c.label.charCodeAt(i))) return 'The label can only use plain letters, digits, spaces and punctuation.';
  }
  return null;
}

// The record for `config`. Throws if it can't be stored.
export function encodeSettings(c) {
  const problem = configProblem(c);
  if (problem) throw new Error(problem);
  const out = new Uint8Array(SETTINGS_SIZE);
  const v = new DataView(out.buffer);
  v.setUint32(0, MAGIC, true);
  out[4] = LAYOUT;
  out[5] = c.nodeId;
  for (let i = 0; i < c.label.length; i++) out[LABEL_OFFSET + i] = c.label.charCodeAt(i);
  v.setUint32(CRC_OFFSET, crc32(out.subarray(0, CRC_OFFSET)), true);
  return out;
}

// { status, config }: status as the firmware's settingsStatusName(); config
// only when status is 'ok'.
export function decodeSettings(bytes) {
  if (bytes.length < SETTINGS_SIZE) return { status: 'unrecognized', config: null };
  const v = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  const magic = v.getUint32(0, true);
  if (magic === 0xffffffff) return { status: 'default', config: null };
  if (magic !== MAGIC) return { status: 'unrecognized', config: null };
  if (bytes[4] !== LAYOUT) return { status: 'newer layout', config: null };
  if (v.getUint32(CRC_OFFSET, true) !== crc32(bytes.subarray(0, CRC_OFFSET))) {
    return { status: 'damaged', config: null };
  }
  const field = bytes.subarray(LABEL_OFFSET, LABEL_OFFSET + LABEL_FIELD);
  const end = field.indexOf(0);
  const labelOk = end >= 0 && field.subarray(0, end).every(printable) && field.subarray(end).every((b) => b === 0);
  if (!labelOk) return { status: 'out of range', config: null };
  const config = { nodeId: bytes[5], label: String.fromCharCode(...field.subarray(0, end)) };
  if (configProblem(config)) return { status: 'out of range', config: null };
  return { status: 'ok', config };
}
