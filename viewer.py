import argparse
import struct
import time
import serial
import pygame

MAGIC = b"PGM1"
W, H = 160, 120
TOTAL_PIXELS = W * H
CMD_PING, CMD_DEMO_2D, CMD_CUBE, CMD_GAME, CMD_STEP_FRAME = 1, 16, 17, 18, 33
RESP_OK, RESP_ERROR, RESP_FRAME_RLE = 0x80, 0x81, 0x84

KEY_LEFT     = 1 << 0
KEY_RIGHT    = 1 << 1
KEY_UP       = 1 << 2
KEY_DOWN     = 1 << 3
KEY_FIRE     = 1 << 4
KEY_RESET    = 1 << 5
KEY_STRAFE_L = 1 << 6
KEY_STRAFE_R = 1 << 7

rx_buf = bytearray()

RGB565_BYTES_LUT = {}
for v in range(65536):
    key = struct.pack("<H", v)
    RGB565_BYTES_LUT[key] = bytes((
        ((v >> 11) & 0x1F) * 255 // 31,
        ((v >> 5) & 0x3F) * 255 // 63,
        (v & 0x1F) * 255 // 31,
    ))

def decode_rle_to_rgb888(payload):
    lut = RGB565_BYTES_LUT
    mv = memoryview(payload)
    out = []
    append = out.append
    for i in range(0, len(mv), 3):
        run = mv[i]
        rgb = lut[bytes(mv[i+1:i+3])]
        append(rgb * run)
    return b"".join(out)

def packet(cmd, payload=b""):
    return MAGIC + bytes([cmd]) + struct.pack("<H", len(payload)) + payload

def read_packet(port, timeout=2.0):
    deadline = time.perf_counter() + timeout
    while time.perf_counter() < deadline:
        at = rx_buf.find(MAGIC)
        if at >= 0:
            if at > 0:
                del rx_buf[:at]
            if len(rx_buf) >= 7:
                n = struct.unpack_from("<H", rx_buf, 5)[0]
                if len(rx_buf) >= 7 + n:
                    cmd = rx_buf[4]
                    payload = bytes(rx_buf[7:7+n])
                    del rx_buf[:7+n]
                    return cmd, payload

        waiting = port.in_waiting
        if waiting > 0:
            rx_buf.extend(port.read(waiting))
        else:
            chunk = port.read(1)
            if chunk:
                rx_buf.extend(chunk)
    raise TimeoutError("No complete response from board")

def get_input_mask():
    pressed = pygame.key.get_pressed()
    mouse_buttons = pygame.mouse.get_pressed()
    mask = 0
    if pressed[pygame.K_LEFT]:
        mask |= KEY_LEFT
    if pressed[pygame.K_RIGHT]:
        mask |= KEY_RIGHT
    if pressed[pygame.K_a]:
        mask |= KEY_STRAFE_L
    if pressed[pygame.K_d]:
        mask |= KEY_STRAFE_R
    if pressed[pygame.K_UP] or pressed[pygame.K_w]:
        mask |= KEY_UP
    if pressed[pygame.K_DOWN] or pressed[pygame.K_s]:
        mask |= KEY_DOWN
    if pressed[pygame.K_SPACE] or mouse_buttons[0]:
        mask |= KEY_FIRE
    if pressed[pygame.K_r]:
        mask |= KEY_RESET
    return mask

def main():
    ap = argparse.ArgumentParser(description="esp32c3usbgpu viewer")
    ap.add_argument("port", help="COM port, e.g. COM3")
    ap.add_argument("--baud", type=int, default=921600)
    args = ap.parse_args()

    port = serial.Serial()
    port.port = args.port
    port.baudrate = args.baud
    port.timeout = 0.005
    port.dtr = True
    port.rts = False
    port.open()

    with port:
        time.sleep(0.5)
        port.reset_input_buffer()
        rx_buf.clear()
        port.write(packet(CMD_PING))
        cmd, _ = read_packet(port, timeout=2.0)
        if cmd != RESP_OK:
            raise RuntimeError("Unexpected PING response")

        pygame.init()
        screen = pygame.display.set_mode((W * 4, H * 4))
        pygame.display.set_caption("esp32c3usbgpu")
        clock = pygame.time.Clock()
        mode = CMD_GAME

        mouse_locked = True
        pygame.event.set_grab(True)
        pygame.mouse.set_visible(False)
        pygame.mouse.get_rel()

        running = True
        while running:
            for event in pygame.event.get():
                if event.type == pygame.QUIT:
                    running = False
                elif event.type == pygame.KEYDOWN:
                    if event.key == pygame.K_2:
                        mode = CMD_DEMO_2D
                    elif event.key == pygame.K_3:
                        mode = CMD_CUBE
                    elif event.key == pygame.K_4:
                        mode = CMD_GAME
                    elif event.key == pygame.K_TAB:
                        mouse_locked = not mouse_locked
                        pygame.event.set_grab(mouse_locked)
                        pygame.mouse.set_visible(not mouse_locked)
                        pygame.mouse.get_rel()
                    elif event.key == pygame.K_ESCAPE:
                        running = False
                elif event.type == pygame.MOUSEBUTTONDOWN and not mouse_locked:
                    mouse_locked = True
                    pygame.event.set_grab(True)
                    pygame.mouse.set_visible(False)
                    pygame.mouse.get_rel()

            keys = get_input_mask()
            dx, _ = pygame.mouse.get_rel() if mouse_locked else (0, 0)
            dx = max(-127, min(127, dx))

            try:
                payload_out = struct.pack("<BBb", mode, keys, dx)
                port.write(packet(CMD_STEP_FRAME, payload_out))
                cmd, payload = read_packet(port, timeout=2.0)
                if cmd != RESP_FRAME_RLE:
                    continue
            except TimeoutError:
                port.reset_input_buffer()
                rx_buf.clear()
                continue

            rgb = decode_rle_to_rgb888(payload)
            if len(rgb) != TOTAL_PIXELS * 3:
                continue

            surf = pygame.image.frombuffer(rgb, (W, H), "RGB")
            screen.blit(pygame.transform.scale(surf, screen.get_size()), (0, 0))
            pygame.display.set_caption(
                f"ESP32-C3 USB GPU | {clock.get_fps():.1f} FPS"
            )
            pygame.display.flip()
            clock.tick(60)

        pygame.event.set_grab(False)
        pygame.mouse.set_visible(True)
        pygame.quit()

if __name__ == "__main__":
    main()
