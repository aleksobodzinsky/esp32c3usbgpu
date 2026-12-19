import argparse
import struct
import time
import serial
import pygame

MAGIC = b"PGM1"
W, H = 160, 120
CMD_PING, CMD_DEMO_2D, CMD_CUBE, CMD_GET_FRAME = 1, 16, 17, 32
RESP_OK, RESP_ERROR, RESP_FRAME = 0x80, 0x81, 0x82

rx_buf = bytearray()

RGB565_LUT = [
    bytes((
        ((v >> 11) & 0x1F) * 255 // 31,
        ((v >> 5) & 0x3F) * 255 // 63,
        (v & 0x1F) * 255 // 31,
    ))
    for v in range(65536)
]

def rgb565_to_rgb888(raw):
    lut = RGB565_LUT
    pixels = struct.unpack(f"<{W * H}H", raw)
    return b"".join(lut[p] for p in pixels)

def packet(cmd, payload=b""):
    return MAGIC + bytes([cmd]) + struct.pack("<H", len(payload)) + payload

def read_packet(port, timeout=0.25):
    deadline = time.time() + timeout
    while time.time() < deadline:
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
        chunk = port.read(waiting if waiting > 0 else 1)
        if chunk:
            rx_buf.extend(chunk)
        else:
            time.sleep(0.0005)
    raise TimeoutError("No complete response from board")

def read_frame_packets(port, timeout=0.25):
    frame = bytearray(W * H * 2)
    received = 0
    deadline = time.time() + timeout
    while received < len(frame) and time.time() < deadline:
        cmd, payload = read_packet(port, max(0.01, deadline - time.time()))
        if cmd == RESP_ERROR:
            raise RuntimeError("Board returned ERROR")
        if cmd != RESP_FRAME or len(payload) < 4:
            continue
        offset = struct.unpack_from("<I", payload)[0]
        data = payload[4:]
        if offset + len(data) <= len(frame):
            frame[offset:offset+len(data)] = data
            received += len(data)
    if received < len(frame):
        raise TimeoutError(f"Incomplete frame: {received}/{len(frame)} bytes")
    return frame

def main():
    ap = argparse.ArgumentParser(description="esp32c3usbgpu viewer")
    ap.add_argument("port", help="COM port, e.g. COM5")
    ap.add_argument("--baud", type=int, default=115200)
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
        screen = pygame.display.set_mode((W*4, H*4))
        pygame.display.set_caption("esp32c3usbgpu")
        clock = pygame.time.Clock()
        mode = CMD_DEMO_2D

        # Prime the first frame
        port.write(packet(mode))
        read_packet(port, timeout=0.5)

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
                    elif event.key == pygame.K_ESCAPE:
                        running = False

            try:
                # Request current frame AND queue next frame render in one USB write
                port.write(packet(CMD_GET_FRAME) + packet(mode))
                raw = read_frame_packets(port, timeout=0.25)
                cmd, _ = read_packet(port, timeout=0.25)
                if cmd != RESP_OK:
                    continue
            except TimeoutError:
                port.reset_input_buffer()
                rx_buf.clear()
                port.write(packet(mode))
                try:
                    read_packet(port, timeout=0.25)
                except TimeoutError:
                    pass
                continue

            rgb = rgb565_to_rgb888(raw)
            surf = pygame.image.frombuffer(rgb, (W, H), "RGB")
            screen.blit(pygame.transform.scale(surf, screen.get_size()), (0, 0))
            pygame.display.set_caption(f"ESP32-C3 USB GPU | {clock.get_fps():.1f} FPS")
            pygame.display.flip()
            clock.tick(60)
        pygame.quit()

if __name__ == "__main__":
    main()
