# esp32c3usbgpu

Tiny 2D/3D USB GPU on ESP32-C3. 160×120 RGB565 framebuffer, 16-bit z-buffer, serial protocol, text rendering, rotating cube.

<p align="center">
  <img src="assets/2d.png" alt="2D demo" width="48%">
  <img src="assets/3d.png" alt="3D cube" width="48%">
</p>

## What it is

A software graphics coprocessor running on an ESP32-C3 (RISC-V, 400 KB SRAM, no PSRAM). The host talks to it over USB Serial using a small binary protocol (`PGM1`), sends draw commands, and gets finished frames back. The Python viewer decodes RGB565 → RGB888, scales, centers, and shows FPS.

VRAM:
- framebuffer 160×120×2 = **38.4 KB**
- z-buffer 160×120×2 = **38.4 KB**
- total **~75 KB** inside SRAM

## Features

- 2D: pixel, line, rect, circle
- 3D: barycentric triangle fill, z-buffer, perspective projection, rotating cube
- Text: 5×7 font, `Hello, world!` in the corner
- Protocol: `PGM1` + cmd + little-endian length + payload
- Viewer: Python + pygame, RGB565→RGB888 LUT, aspect-preserving scaling, FPS counter

## Hardware

- ESP32-C3 SuperMini (or any ESP32-C3)
- USB to PC
- No PSRAM, no external RAM, no display

## Protocol (PGM1)

| Bytes | Field |
|---|---|
| 0..3 | `PGM1` |
| 4 | command |
| 5..6 | payload length (LE) |
| 7.. | payload |

Commands: `PING`, `CLEAR`, `PIXEL`, `LINE`, `RECT`, `CIRCLE`, `DEMO_2D`, `CUBE`, `GET_FRAME`.

Responses: `RESP_OK`, `RESP_ERROR`, `RESP_FRAME` (4-byte offset + up to 4096 bytes).

## Build & run

Arduino IDE:
- Board: **ESP32C3 Dev Module**
- USB CDC On Boot: **Enabled**
- CPU: **160 MHz**

Viewer:
```bash
pip install pyserial pygame-ce
python esp32c3usbgpu.py <PORT>
```
`<PORT>` = `COM*` on Windows, `/dev/ttyACM*` or `/dev/ttyUSB*` on Linux, `/dev/cu.usbmodem...` on macOS.

## Usage

Keys in the viewer window:
- `2` - 2D demo scene
- `3` - rotating 3D cube
- `Esc` - quit

The viewer requests the current frame and queues the next render in one USB write. If a packet is lost, it clears the serial buffer and re-syncs on `PGM1`.

## Performance

| | |
|---|---|
| Resolution | 160×120 RGB565 |
| VRAM | ~75 KB (framebuffer + z-buffer) |
| Baud rate | 115200 |
| FPS | ~6.4 |

6.4 FPS is **not** a GPU limit - it's a USB Serial round-trip limit at 115200. Raise the baud to 921600, drop `Serial.flush()`, and send 16 KB chunks instead of 4 KB to go much faster.

## Honest notes

**Good at:**
- proving a RISC-V MCU can do real 2D/3D rasterization with z-buffer and text;
- a clean, tiny binary protocol for "MCU as a display coprocessor";
- ~75 KB VRAM total, no external RAM, no PSRAM.

**Not:**
- not a real display driver - no HDMI, no SPI LCD, no DMA;
- not fast: 6.4 FPS at 115200 is a protocol/round-trip bottleneck;
- not a game engine - just primitives and one cube.
