// webserial.js: the board's USB port as a stm32boot.js transport, over Web
// Serial (Chrome and Edge). Kept thin: the logic it carries is ByteQueue's,
// which the tests cover.

import { ByteQueue } from './byte_queue.js';

// AN2606: the bootloader's USART is 8E1 and measures the baud rate from the
// 0x7F sync byte. Its tolerance is tight below the nominal rate, so stay at
// a common rate.
export const BOOTLOADER_SERIAL = { baudRate: 57600, dataBits: 8, parity: 'even', stopBits: 1, flowControl: 'none' };

// The CH340X on the board (WCH's vendor ID). Filtering on it keeps the
// Maestro's own USB ports out of the list, if that is plugged in too.
export const USB_FILTERS = [{ usbVendorId: 0x1a86 }];

// The port's two control lines work the reset and boot pins (PCB/README.md,
// "USB programming port"): RTS alone holds the chip in reset, DTR alone
// drives BOOT0 high, and both or neither do nothing.
const RESET = { dataTerminalReady: false, requestToSend: true };
const BOOT0 = { dataTerminalReady: true, requestToSend: false };
const IDLE = { dataTerminalReady: false, requestToSend: false };
const RESET_MS = 100;  // at least 40
const START_MS = 300;  // at least 250: the reset line's capacitor, then the bootloader's start

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

export class WebSerialTransport {
  constructor(port) {
    this.port = port;
    this.queue = new ByteQueue();
    this._reader = null;
    this._pump = null;
  }

  async open() {
    await this.port.open(BOOTLOADER_SERIAL);
    this._pump = this._readLoop();
  }

  async _readLoop() {
    while (this.port.readable) {
      this._reader = this.port.readable.getReader();
      try {
        for (;;) {
          const { value, done } = await this._reader.read();
          if (done) return;
          if (value) this.queue.push(value);
        }
      } catch (e) {
        // A framing or parity error ends this reader; the port carries on.
        if (!this.port.readable) {
          this.queue.close(e);
          return;
        }
      } finally {
        this._reader.releaseLock();
        this._reader = null;
      }
    }
    this.queue.close();
  }

  // Restarts the chip into its ROM bootloader. BOOT0 stays high until
  // releaseBoot() or restart().
  async enterBootloader() {
    await this.port.setSignals(RESET);
    await sleep(RESET_MS);
    await this.port.setSignals(BOOT0);
    await sleep(START_MS);
    this.queue.clear();
  }

  // Lets BOOT0 go without a reset. Before starting the firmware: on its first
  // run it resets the chip itself (src/hw/boot_select.h), and with BOOT0 still
  // high that would lead back to the ROM bootloader.
  async releaseBoot() {
    await this.port.setSignals(IDLE);
    await sleep(20);
  }

  // Restarts the chip into its firmware.
  async restart() {
    await this.port.setSignals(RESET);
    await sleep(RESET_MS);
    await this.port.setSignals(IDLE);
  }

  async write(bytes) {
    const writer = this.port.writable.getWriter();
    try {
      await writer.write(bytes);
    } finally {
      writer.releaseLock();
    }
  }

  read(n, timeoutMs) { return this.queue.read(n, timeoutMs); }

  clear() { this.queue.clear(); }

  async close() {
    try {
      if (this._reader) await this._reader.cancel();
      await this._pump;
    } catch (_) { /* already gone */ }
    await this.port.close();
  }
}
