# esp32c3usbgpu

Tiny 2D/3D USB GPU on ESP32-C3. 160×120 RGB565 framebuffer, 16-bit z-buffer, serial protocol, text rendering, rotating cube, **and a Doom-style raycaster game**.

<p align="center">
  <img src="assets/2d.png" alt="2D demo" width="32%">
  <img src="assets/3d.png" alt="3D cube" width="32%">
  <img src="assets/game.png" alt="Raycaster game" width="32%">
</p>

## What it is

A software graphics coprocessor running on an ESP32-C3 (RISC-V, 400 KB SRAM, no PSRAM). The host talks to it over USB Serial using a small binary protocol (`PGM1`), sends draw commands and input, and gets finished frames back. The Python viewer decodes RGB565 → RGB888, scales, centers, and shows FPS.

VRAM:
- framebuffer 160×120×2 = **38.4 KB**
- z-buffer 160×120×2 = **38.4 KB**
- total **~75 KB** inside SRAM

## Features

- **2D**: pixel, line, rect, circle, 5×7 text
- **3D**: barycentric triangle fill, z-buffer, perspective projection, rotating cube
- **Game**: Doom-style DDA raycaster, 5 enemy sprites with AI, hitscan shooting, HP/ammo bars, minimap
- **Protocol**: `PGM1` + cmd + little-endian length + payload
- **Compression**: RLE (`RESP_FRAME_RLE`) for fast frame transfer
- **Viewer**: Python + pygame-ce, RGB565→RGB888 LUT, aspect-preserving scaling, FPS counter, keyboard/mouse input
- **Input**: 8-bit keymask + mouse dx sent every frame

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

**Commands:**
- `PING`, `CLEAR`, `PIXEL`, `LINE`, `RECT`, `CIRCLE`
- `DEMO_2D`, `CUBE`, `GAME` (raycaster with input)
- `GET_FRAME` (returns RLE frame)
- `STEP_FRAME` (render + return RLE frame in one packet)

**Responses:**
- `RESP_OK`, `RESP_ERROR`
- `RESP_FRAME_RLE` (RLE-compressed frame)

### Game input (in `CMD_STEP_FRAME` payload)

| Byte | Meaning |
|---|---|
| 0 | mode (`CMD_CUBE`, `CMD_GAME`, etc.) |
| 1 | keymask (see below) |
| 2 | mouse dx (signed 8-bit) |

Keymask bits: `LEFT`, `RIGHT`, `UP`, `DOWN`, `FIRE`, `RESET`, `STRAFE_L`, `STRAFE_R`.

## Build & run

Arduino IDE:
- Board: **ESP32C3 Dev Module**
- USB CDC On Boot: **Enabled**
- CPU: **160 MHz**

Viewer:
```bash
pip install pyserial pygame-ce
python viewer.py /dev/ttyACM0
```
`/dev/ttyACM0` on Linux, `COM5` on Windows, `/dev/cu.usbmodem...` on macOS.

## Usage

In the viewer:
- `2` - 2D demo
- `3` - 3D cube
- `4` - Doom-style game
- `W/A/S/D` - move/strafe
- `Mouse` - turn
- `Space` or `LMB` - fire
- `R` - reset game
- `Tab` - release mouse
- `Esc` - quit

The viewer locks the mouse while in game mode. Press `Tab` to release it, click the window to lock again.

## Performance

| | |
|---|---|
| Resolution | 160×120 RGB565 |
| VRAM | ~75 KB (framebuffer + z-buffer) |
| Baud rate | 921600 |
| Compression | RLE (`RESP_FRAME_RLE`) |
| FPS (2D/cube) | **~58-61** |
| FPS (game) | **~58-61** (RLE + 921600) |

After switching to 921600 baud and RLE-compressed frames, the renderer runs at **58-61 FPS** on ESP32-C3 - including the Doom-style raycaster with sprites, AI, HUD, and minimap.

Earlier versions ran at ~6.4 FPS at 115200 baud, but that was a USB Serial round-trip limit, not a GPU limit.

## Honest notes

**Good at:**
- proving a RISC-V MCU can do real 2D/3D rasterization, z-buffer, text, and a playable raycaster;
- a clean, tiny binary protocol for "MCU as a display coprocessor";
- ~75 KB VRAM total, no external RAM, no PSRAM;
- RLE compression + 921600 baud -> **58-61 FPS**;
- keyboard + mouse input over a single serial packet.

**Not:**
- not a real display driver - no HDMI, no SPI LCD, no DMA;
- not a "real" GPU - no shaders, no textures, just a software rasterizer and raycaster;
- not a full Doom engine - but it walks, shoots, and kills at 60 FPS.

