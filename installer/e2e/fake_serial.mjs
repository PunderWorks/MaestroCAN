// fake_serial.mjs: a Web Serial SerialPort for the browser tests, whose
// streams lead to test/fake_bootloader.mjs's simulated STM32. Loaded by the
// page through the navigator.serial the tests install.
import { FakeBootloader } from '../test/fake_bootloader.mjs';
import { encodeSettings, SETTINGS_ADDRESS } from '../js/settings.js';

const fromHex = (hex) => Uint8Array.from(hex.match(/../g) || [], (h) => parseInt(h, 16));

export class FakePort {
  // options: { chip: FakeBootloader options, flash: [[address, hex]],
  //            settings: config, silent: never answer }
  constructor(options = {}) {
    this.chip = new FakeBootloader(options.chip || {});
    this.neverAnswers = !!options.silent;
    this.inReset = false;
    this.chip.silent = true;
    for (const [address, hex] of options.flash || []) this.chip.flash.set(fromHex(hex), address - 0x08000000);
    if (options.settings) this.chip.flash.set(encodeSettings(options.settings), SETTINGS_ADDRESS - 0x08000000);
    this.signals = [];
    this.boot0 = false;
    this.boot0AtStart = null;
    const chip = this.chip;
    let started = null;
    Object.defineProperty(chip, 'started', {
      get: () => started,
      set: (address) => { started = address; this.boot0AtStart = this.boot0; },
    });
    this.opened = null;
    this.closed = false;
    this.readable = null;
    this.writable = null;
  }

  async open(options) {
    this.opened = options;
    const chip = this.chip;
    this.readable = new ReadableStream({
      async pull(controller) {
        try {
          controller.enqueue(await chip.out.read(Math.max(1, chip.out.length), Infinity));
        } catch (_) {
          controller.close();
        }
      },
    });
    this.writable = new WritableStream({ write(chunk) { chip.transport.write(chunk); } });
  }

  // As on the board: RTS alone holds the chip in reset, DTR alone drives
  // BOOT0 high, and the chip reads BOOT0 as it leaves reset. Until a reset
  // leaves it in the ROM bootloader, nothing answers.
  async setSignals(signals) {
    this.signals.push(signals);
    const reset = signals.requestToSend && !signals.dataTerminalReady;
    this.boot0 = signals.dataTerminalReady && !signals.requestToSend;
    if (this.inReset && !reset) this.chip.silent = this.neverAnswers || !this.boot0;
    this.inReset = reset;
  }

  async close() {
    this.closed = true;
    this.readable = null;
    this.writable = null;
  }
}
