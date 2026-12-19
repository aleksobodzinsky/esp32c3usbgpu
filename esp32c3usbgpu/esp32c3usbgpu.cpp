#include "esp32c3usbgpu.h"
#include <math.h>
#include <stdlib.h>

// Allocate ~75 KB of VRAM. If this fails, we're not a GPU - we're a pumpkin.
void esp32c3usbgpu::begin() {
  frame_ = (uint16_t*)malloc(WIDTH * HEIGHT * sizeof(uint16_t));
  zbuf_ = (uint16_t*)malloc(WIDTH * HEIGHT * sizeof(uint16_t));
  if (!frame_ || !zbuf_) {
    Serial.println("esp32c3usbgpu: framebuffer allocation failed");
    return;
  }
  clear(rgb565(12, 16, 28));
}

uint16_t esp32c3usbgpu::rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
int16_t esp32c3usbgpu::getI16(const uint8_t *p) {
  return (int16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}
uint16_t esp32c3usbgpu::getU16(const uint8_t *p) {
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}
void esp32c3usbgpu::putU16(uint8_t *p, uint16_t v) {
  p[0] = v & 255; p[1] = v >> 8;
}

void esp32c3usbgpu::clear(uint16_t color) {
  if (!frame_) return;
  for (uint32_t i = 0; i < WIDTH * HEIGHT; i++) frame_[i] = color;
  memset(zbuf_, 0xFF, WIDTH * HEIGHT * sizeof(uint16_t));
}

void esp32c3usbgpu::pixel(int x, int y, uint16_t color) {
  if (!frame_ || x < 0 || y < 0 || x >= WIDTH || y >= HEIGHT) return;
  frame_[y * WIDTH + x] = color;
}

void esp32c3usbgpu::line(int x0, int y0, int x1, int y1, uint16_t c) {
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy;
  while (true) {
    pixel(x0, y0, c);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

void esp32c3usbgpu::rect(int x, int y, int w, int h, uint16_t c, bool filled) {
  if (w <= 0 || h <= 0) return;
  if (filled) {
    for (int yy = y; yy < y + h; yy++) line(x, yy, x + w - 1, yy, c);
  } else {
    line(x, y, x + w - 1, y, c); line(x, y + h - 1, x + w - 1, y + h - 1, c);
    line(x, y, x, y + h - 1, c); line(x + w - 1, y, x + w - 1, y + h - 1, c);
  }
}

void esp32c3usbgpu::circle(int cx, int cy, int r, uint16_t c) {
  if (r < 0 || r > 512) return;
  int x = r, y = 0, err = 1 - r;
  while (x >= y) {
    pixel(cx + x, cy + y, c); pixel(cx + y, cy + x, c); pixel(cx - y, cy + x, c); pixel(cx - x, cy + y, c);
    pixel(cx - x, cy - y, c); pixel(cx - y, cy - x, c); pixel(cx + y, cy - x, c); pixel(cx + x, cy - y, c);
    y++;
    if (err < 0) err += 2 * y + 1;
    else { x--; err += 2 * (y - x) + 1; }
  }
}

void esp32c3usbgpu::demo2D() {
  // 5x7 font for "Hello, world!"
  static const uint8_t FONT5X7[10][5] = {
    {0x7F,0x08,0x08,0x08,0x7F}, // H
    {0x38,0x54,0x54,0x54,0x18}, // e
    {0x00,0x41,0x7F,0x40,0x00}, // l
    {0x38,0x44,0x44,0x44,0x38}, // o
    {0x00,0x50,0x30,0x00,0x00}, // ,
    {0x00,0x00,0x00,0x00,0x00}, // space
    {0x3C,0x40,0x30,0x40,0x3C}, // w
    {0x7C,0x08,0x04,0x04,0x08}, // r
    {0x38,0x44,0x44,0x48,0x7F}, // d
    {0x00,0x00,0x5F,0x00,0x00}  // !
  };

  auto drawText = [&](int x, int y, const char* s, uint16_t color, int scale) {
    int cx = x;
    while (*s) {
      char c = *s++;
      int idx = 5; // space by default
      switch (c) {
        case 'H': idx = 0; break;
        case 'e': idx = 1; break;
        case 'l': idx = 2; break;
        case 'o': idx = 3; break;
        case ',': idx = 4; break;
        case ' ': idx = 5; break;
        case 'w': idx = 6; break;
        case 'r': idx = 7; break;
        case 'd': idx = 8; break;
        case '!': idx = 9; break;
      }
      for (int col = 0; col < 5; col++) {
        uint8_t bits = FONT5X7[idx][col];
        for (int row = 0; row < 7; row++) {
          if (bits & (1 << row)) {
            for (int sy = 0; sy < scale; sy++)
              for (int sx = 0; sx < scale; sx++)
                pixel(cx + col * scale + sx, y + row * scale + sy, color);
          }
        }
      }
      cx += 6 * scale;
    }
  };

  clear(rgb565(10, 15, 29));
  for (int x = 0; x < WIDTH; x += 16) line(x, 0, x, HEIGHT - 1, rgb565(25, 38, 58));
  for (int y = 0; y < HEIGHT; y += 16) line(0, y, WIDTH - 1, y, rgb565(25, 38, 58));
  rect(12, 12, 136, 96, rgb565(40, 190, 255), false);
  rect(22, 22, 44, 28, rgb565(255, 120, 40), true);
  circle(105, 60, 27, rgb565(255, 220, 70));
  line(15, 100, 145, 25, rgb565(90, 255, 140));
  circle(45, 82, 12, rgb565(220, 100, 255));

  // print("Hello, world!")
  const char* msg = "Hello, world!";
  int scale = 1;
  int tx = WIDTH - (13 * 6 * scale) - 2; // 160 - 78 - 2 = 80
  int ty = HEIGHT - (7 * scale) - 2;     // 120 - 7 - 2 = 111
  drawText(tx, ty, msg, rgb565(255, 255, 255), scale);
}

void esp32c3usbgpu::triangle(int32_t ax, int32_t ay, int32_t az,
                             int32_t bx, int32_t by, int32_t bz,
                             int32_t cx, int32_t cy, int32_t cz, uint16_t color) {
  int32_t area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
  if (area == 0) return;

  int minX = max(0, (int)min(ax, min(bx, cx)));
  int maxX = min((int)WIDTH - 1, (int)max(ax, max(bx, cx)));
  int minY = max(0, (int)min(ay, min(by, cy)));
  int maxY = min((int)HEIGHT - 1, (int)max(ay, max(by, cy)));

  int32_t dx0 = by - cy, dy0 = cx - bx;
  int32_t dx1 = cy - ay, dy1 = ax - cx;
  int32_t dx2 = ay - by, dy2 = bx - ax;

  int32_t w0_row = (bx - minX) * (cy - minY) - (by - minY) * (cx - minX);
  int32_t w1_row = (cx - minX) * (ay - minY) - (cy - minY) * (ax - minX);
  int32_t w2_row = (ax - minX) * (by - minY) - (ay - minY) * (bx - minX);

  int32_t invArea = (int32_t)((1LL << 24) / area);
  bool neg = area < 0;

  for (int y = minY; y <= maxY; y++) {
    int32_t w0 = w0_row, w1 = w1_row, w2 = w2_row;
    int idx = y * WIDTH + minX;

    for (int x = minX; x <= maxX; x++) {
      bool inside = neg ? (w0 <= 0 && w1 <= 0 && w2 <= 0)
                        : (w0 >= 0 && w1 >= 0 && w2 >= 0);
      if (inside) {
        int32_t zNum = w0 * az + w1 * bz + w2 * cz;
        uint16_t depth = (uint16_t)(((int64_t)zNum * invArea) >> 24);
        if (depth < zbuf_[idx]) {
          zbuf_[idx] = depth;
          frame_[idx] = color;
        }
      }
      w0 += dx0; w1 += dx1; w2 += dx2;
      idx++;
    }
    w0_row += dy0; w1_row += dy1; w2_row += dy2;
  }
}

// The cube rotates. It doesn't know it's on a C3. Don't tell it.
void esp32c3usbgpu::renderCube() {
  clear(rgb565(8, 12, 24));

  const float a = 0.80f;
  const float angle = (frameNo_ + 1) * 0.045f;
  float ca = cosf(angle), sa = sinf(angle);
  float cb = cosf(angle * 0.73f), sb = sinf(angle * 0.73f);

  const float v[8][3] = {
    {-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},
    {-1,-1, 1},{1,-1, 1},{1,1, 1},{-1,1, 1}
  };
  int32_t sx[8], sy[8], sz[8];

  for (int i = 0; i < 8; i++) {
    float x = v[i][0] * a, y = v[i][1] * a, z = v[i][2] * a;
    float x1 = x * ca - z * sa;
    float z1 = x * sa + z * ca;
    float y2 = y * cb - z1 * sb;
    float z2 = y * sb + z1 * cb + 3.6f;

    sz[i] = constrain((int32_t)(z2 * 512.0f), 1, 4094);

    float f = 62.0f / z2;
    sx[i] = (int32_t)(WIDTH  * 0.5f + x1 * f);
    sy[i] = (int32_t)(HEIGHT * 0.5f - y2 * f);
  }

  int32_t minX = sx[0], maxX = sx[0], minY = sy[0], maxY = sy[0];
  for (int i = 1; i < 8; i++) {
    if (sx[i] < minX) minX = sx[i];
    if (sx[i] > maxX) maxX = sx[i];
    if (sy[i] < minY) minY = sy[i];
    if (sy[i] > maxY) maxY = sy[i];
  }

  const int32_t PAD = 6;
  int32_t bw = maxX - minX;
  int32_t bh = maxY - minY;
  int32_t availW = WIDTH  - 2 * PAD;
  int32_t availH = HEIGHT - 2 * PAD;

  float scale = 1.0f;
  if (bw > availW) scale = min(scale, (float)availW / (float)bw);
  if (bh > availH) scale = min(scale, (float)availH / (float)bh);

  float cx = (minX + maxX) * 0.5f;
  float cy = (minY + maxY) * 0.5f;
  for (int i = 0; i < 8; i++) {
    sx[i] = (int32_t)(WIDTH  * 0.5f + (sx[i] - cx) * scale);
    sy[i] = (int32_t)(HEIGHT * 0.5f + (sy[i] - cy) * scale);
  }

  const uint8_t faces[6][4] = {
    {0,1,2,3},{4,7,6,5},{0,4,5,1},
    {3,2,6,7},{0,3,7,4},{1,5,6,2}
  };
  const uint16_t colors[6] = {0xF800, 0x07E0, 0x001F, 0xFFE0, 0xF81F, 0x07FF};

  for (int f = 0; f < 6; f++) {
    uint8_t i0 = faces[f][0], i1 = faces[f][1];
    uint8_t i2 = faces[f][2], i3 = faces[f][3];
    triangle(sx[i0], sy[i0], sz[i0], sx[i1], sy[i1], sz[i1], sx[i2], sy[i2], sz[i2], colors[f]);
    triangle(sx[i0], sy[i0], sz[i0], sx[i2], sy[i2], sz[i2], sx[i3], sy[i3], sz[i3], colors[f]);
  }
  frameNo_++;
}

static void serialWriteAll(const uint8_t *buf, size_t len) {
  size_t sent = 0;
  while (sent < len) {
    size_t w = Serial.write(buf + sent, len - sent);
    if (w == 0) {
      delay(1);
    } else {
      sent += w;
    }
  }
}

void esp32c3usbgpu::sendReply(uint8_t cmd, const uint8_t *p, uint16_t n) {
  uint8_t h[7] = {'P', 'G', 'M', '1', cmd, (uint8_t)n, (uint8_t)(n >> 8)};
  serialWriteAll(h, sizeof(h));
  if (n && p) serialWriteAll(p, n);
  Serial.flush();
}

void esp32c3usbgpu::sendFrame() {
  if (!frame_) {
    sendReply(RESP_ERROR, nullptr, 0);
    return;
  }
  const uint8_t *bytes = (const uint8_t*)frame_;
  const uint32_t total = WIDTH * HEIGHT * 2;
  uint32_t off = 0;

  while (off < total) {
    uint16_t count = (uint16_t)min((uint32_t)4096, total - off);

    tx_[0] = 'P'; tx_[1] = 'G'; tx_[2] = 'M'; tx_[3] = '1';
    tx_[4] = RESP_FRAME;
    tx_[5] = (uint8_t)((count + 4) & 255);
    tx_[6] = (uint8_t)((count + 4) >> 8);
    tx_[7] = (uint8_t)off;
    tx_[8] = (uint8_t)(off >> 8);
    tx_[9] = (uint8_t)(off >> 16);
    tx_[10] = (uint8_t)(off >> 24);
    memcpy(tx_ + 11, bytes + off, count);

    serialWriteAll(tx_, count + 11);
    off += count;
  }
  Serial.flush();
}

void esp32c3usbgpu::handlePacket(uint8_t cmd, const uint8_t *p, uint16_t n) {
  if (!frame_ || !zbuf_) { sendReply(RESP_ERROR, nullptr, 0); return; }
  switch (cmd) {
    case CMD_PING: sendReply(RESP_OK, nullptr, 0); break;
    case CMD_CLEAR:
      if (n != 2) { sendReply(RESP_ERROR, nullptr, 0); break; }
      clear(getU16(p)); sendReply(RESP_OK, nullptr, 0); break;
    case CMD_PIXEL:
      if (n != 6) { sendReply(RESP_ERROR, nullptr, 0); break; }
      pixel(getI16(p), getI16(p + 2), getU16(p + 4)); sendReply(RESP_OK, nullptr, 0); break;
    case CMD_LINE:
      if (n != 10) { sendReply(RESP_ERROR, nullptr, 0); break; }
      line(getI16(p), getI16(p + 2), getI16(p + 4), getI16(p + 6), getU16(p + 8)); sendReply(RESP_OK, nullptr, 0); break;
    case CMD_RECT:
      if (n != 11) { sendReply(RESP_ERROR, nullptr, 0); break; }
      rect(getI16(p), getI16(p + 2), getI16(p + 4), getI16(p + 6), getU16(p + 8), p[10] != 0); sendReply(RESP_OK, nullptr, 0); break;
    case CMD_CIRCLE:
      if (n != 8) { sendReply(RESP_ERROR, nullptr, 0); break; }
      circle(getI16(p), getI16(p + 2), getI16(p + 4), getU16(p + 6)); sendReply(RESP_OK, nullptr, 0); break;
    case CMD_DEMO_2D: demo2D(); sendReply(RESP_OK, nullptr, 0); break;
    case CMD_CUBE: renderCube(); sendReply(RESP_OK, nullptr, 0); break;
    case CMD_GET_FRAME: sendFrame(); break;
    default: sendReply(RESP_ERROR, nullptr, 0); break;
  }
}

void esp32c3usbgpu::poll() {
  while (Serial.available() && rxLen_ < sizeof(rx_)) rx_[rxLen_++] = (uint8_t)Serial.read();
  while (rxLen_ >= 7) {
    size_t pos = 0;
    while (pos + 4 <= rxLen_ && !(rx_[pos] == 'P' && rx_[pos + 1] == 'G' && rx_[pos + 2] == 'M' && rx_[pos + 3] == '1')) pos++;
    if (pos) { memmove(rx_, rx_ + pos, rxLen_ - pos); rxLen_ -= pos; }
    if (rxLen_ < 7) return;
    uint16_t len = (uint16_t)rx_[5] | ((uint16_t)rx_[6] << 8);
    if (len > 1100) { memmove(rx_, rx_ + 1, --rxLen_); continue; }
    if (rxLen_ < 7 + len) return;
    handlePacket(rx_[4], rx_ + 7, len);
    size_t used = 7 + len;
    memmove(rx_, rx_ + used, rxLen_ - used);
    rxLen_ -= used;
  }
}
