#include "esp32c3usbgpu.h"
#include <math.h>
#include <stdlib.h>

static const uint8_t WORLD_MAP[16][16] = {
  { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 },
  { 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 },
  { 1, 0, 0, 2, 2, 0, 0, 0, 0, 3, 0, 3, 0, 0, 0, 1 },
  { 1, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 },
  { 1, 0, 0, 0, 0, 0, 4, 4, 0, 0, 0, 0, 2, 2, 0, 1 },
  { 1, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 2, 0, 1 },
  { 1, 0, 3, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0, 0, 0, 1 },
  { 1, 0, 3, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0, 0, 0, 1 },
  { 1, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 4, 0, 0, 1 },
  { 1, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 4, 4, 0, 1 },
  { 1, 0, 4, 0, 0, 0, 0, 0, 3, 3, 0, 0, 0, 0, 0, 1 },
  { 1, 0, 4, 4, 0, 0, 0, 0, 0, 3, 0, 0, 0, 0, 0, 1 },
  { 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 1 },
  { 1, 0, 0, 3, 0, 3, 0, 0, 0, 0, 0, 2, 0, 0, 0, 1 },
  { 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 },
  { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 }
};

// Allocate ~75 KB of VRAM. If this fails, we're not a GPU - we're a pumpkin.
void esp32c3usbgpu::begin() {
  frame_ = (uint16_t *)malloc(WIDTH * HEIGHT * sizeof(uint16_t));
  zbuf_ = (uint16_t *)malloc(WIDTH * HEIGHT * sizeof(uint16_t));
  if (!frame_ || !zbuf_) {
    Serial.println("esp32c3usbgpu: framebuffer allocation failed");
    return;
  }
  initRaycaster();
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
  p[0] = v & 255;
  p[1] = v >> 8;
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
    if (e2 >= dy) {
      err += dy;
      x0 += sx;
    }
    if (e2 <= dx) {
      err += dx;
      y0 += sy;
    }
  }
}

void esp32c3usbgpu::rect(int x, int y, int w, int h, uint16_t c, bool filled) {
  if (w <= 0 || h <= 0) return;
  if (filled) {
    for (int yy = y; yy < y + h; yy++) line(x, yy, x + w - 1, yy, c);
  } else {
    line(x, y, x + w - 1, y, c);
    line(x, y + h - 1, x + w - 1, y + h - 1, c);
    line(x, y, x, y + h - 1, c);
    line(x + w - 1, y, x + w - 1, y + h - 1, c);
  }
}

void esp32c3usbgpu::circle(int cx, int cy, int r, uint16_t c) {
  if (r < 0 || r > 512) return;
  int x = r, y = 0, err = 1 - r;
  while (x >= y) {
    pixel(cx + x, cy + y, c);
    pixel(cx + y, cy + x, c);
    pixel(cx - y, cy + x, c);
    pixel(cx - x, cy + y, c);
    pixel(cx - x, cy - y, c);
    pixel(cx - y, cy - x, c);
    pixel(cx + y, cy - x, c);
    pixel(cx + x, cy - y, c);
    y++;
    if (err < 0) err += 2 * y + 1;
    else {
      x--;
      err += 2 * (y - x) + 1;
    }
  }
}

void esp32c3usbgpu::demo2D() {
  static const uint8_t FONT5X7[10][5] = {
    { 0x7F, 0x08, 0x08, 0x08, 0x7F },  // H
    { 0x38, 0x54, 0x54, 0x54, 0x18 },  // e
    { 0x00, 0x41, 0x7F, 0x40, 0x00 },  // l
    { 0x38, 0x44, 0x44, 0x44, 0x38 },  // o
    { 0x00, 0x50, 0x30, 0x00, 0x00 },  // ,
    { 0x00, 0x00, 0x00, 0x00, 0x00 },  // space
    { 0x3C, 0x40, 0x30, 0x40, 0x3C },  // w
    { 0x7C, 0x08, 0x04, 0x04, 0x08 },  // r
    { 0x38, 0x44, 0x44, 0x48, 0x7F },  // d
    { 0x00, 0x00, 0x5F, 0x00, 0x00 }   // !
  };

  auto drawText = [&](int x, int y, const char *s, uint16_t color, int scale) {
    int cx = x;
    while (*s) {
      char c = *s++;
      int idx = 5;  // space by default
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
  const char *msg = "Hello, world!";
  int scale = 1;
  int tx = WIDTH - (13 * 6 * scale) - 2;
  int ty = HEIGHT - (7 * scale) - 2;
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
      w0 += dx0;
      w1 += dx1;
      w2 += dx2;
      idx++;
    }
    w0_row += dy0;
    w1_row += dy1;
    w2_row += dy2;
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
    { -1, -1, -1 }, { 1, -1, -1 }, { 1, 1, -1 }, { -1, 1, -1 }, { -1, -1, 1 }, { 1, -1, 1 }, { 1, 1, 1 }, { -1, 1, 1 }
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
    sx[i] = (int32_t)(WIDTH * 0.5f + x1 * f);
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
  int32_t availW = WIDTH - 2 * PAD;
  int32_t availH = HEIGHT - 2 * PAD;

  float scale = 1.0f;
  if (bw > availW) scale = min(scale, (float)availW / (float)bw);
  if (bh > availH) scale = min(scale, (float)availH / (float)bh);

  float cx = (minX + maxX) * 0.5f;
  float cy = (minY + maxY) * 0.5f;
  for (int i = 0; i < 8; i++) {
    sx[i] = (int32_t)(WIDTH * 0.5f + (sx[i] - cx) * scale);
    sy[i] = (int32_t)(HEIGHT * 0.5f + (sy[i] - cy) * scale);
  }

  const uint8_t faces[6][4] = {
    { 0, 1, 2, 3 }, { 4, 7, 6, 5 }, { 0, 4, 5, 1 }, { 3, 2, 6, 7 }, { 0, 3, 7, 4 }, { 1, 5, 6, 2 }
  };
  const uint16_t colors[6] = { 0xF800, 0x07E0, 0x001F, 0xFFE0, 0xF81F, 0x07FF };

  for (int f = 0; f < 6; f++) {
    uint8_t i0 = faces[f][0], i1 = faces[f][1];
    uint8_t i2 = faces[f][2], i3 = faces[f][3];
    triangle(sx[i0], sy[i0], sz[i0], sx[i1], sy[i1], sz[i1], sx[i2], sy[i2], sz[i2], colors[f]);
    triangle(sx[i0], sy[i0], sz[i0], sx[i2], sy[i2], sz[i2], sx[i3], sy[i3], sz[i3], colors[f]);
  }
  frameNo_++;
}

void esp32c3usbgpu::initRaycaster() {
  posX_ = 2.5f;
  posY_ = 2.5f;
  dirX_ = 1.0f;
  dirY_ = 0.0f;
  planeX_ = 0.0f;
  planeY_ = 0.66f;
  hp_ = 100;
  fireCooldown_ = 0;
  muzzleFlash_ = 0;
  hurtFlash_ = 0;
  kills_ = 0;

  const float spawnPts[5][2] = { { 8.5f, 3.5f }, { 13.5f, 6.5f }, { 8.5f, 12.5f }, { 4.5f, 13.5f }, { 12.5f, 11.5f } };
  const uint16_t cols[5] = {
    rgb565(235, 50, 70),
    rgb565(60, 220, 90),
    rgb565(240, 160, 30),
    rgb565(200, 60, 240),
    rgb565(255, 80, 50)
  };
  for (int i = 0; i < 5; i++) {
    sprites_[i].x = spawnPts[i][0];
    sprites_[i].y = spawnPts[i][1];
    sprites_[i].color = cols[i];
    sprites_[i].hp = 3;
    sprites_[i].hitTimer = 0;
    sprites_[i].respawnTimer = 0;
  }
}

uint16_t esp32c3usbgpu::shadeColor(uint16_t c, float dist, bool side) {
  float shade = 1.0f / (1.0f + dist * dist * 0.045f);
  if (side) shade *= 0.72f;
  uint8_t r = (uint8_t)(((c >> 11) & 0x1F) * shade);
  uint8_t g = (uint8_t)(((c >> 5) & 0x3F) * shade);
  uint8_t b = (uint8_t)((c & 0x1F) * shade);
  return (r << 11) | (g << 5) | b;
}

void esp32c3usbgpu::renderRaycaster(uint8_t keys, int8_t mouseDx) {
  if (keys & KEY_RESET) {
    initRaycaster();
  }

  bool alive = (hp_ > 0);

  // 1. Player movement, strafing & mouse/keyboard turning
  if (alive) {
    const float moveSpeed = 0.095f;
    const float strafeSpeed = 0.080f;
    const float pad = 0.25f;
    float moveX = 0.0f, moveY = 0.0f;
    if (keys & KEY_UP) {
      moveX += dirX_ * moveSpeed;
      moveY += dirY_ * moveSpeed;
    }
    if (keys & KEY_DOWN) {
      moveX -= dirX_ * moveSpeed;
      moveY -= dirY_ * moveSpeed;
    }
    if (keys & KEY_STRAFE_R) {
      moveX += planeX_ * strafeSpeed;
      moveY += planeY_ * strafeSpeed;
    }
    if (keys & KEY_STRAFE_L) {
      moveX -= planeX_ * strafeSpeed;
      moveY -= planeY_ * strafeSpeed;
    }
    if (moveX != 0.0f) {
      float nx = posX_ + moveX;
      if (WORLD_MAP[(int)posY_][(int)(nx + (moveX > 0 ? pad : -pad))] == 0) posX_ = nx;
    }
    if (moveY != 0.0f) {
      float ny = posY_ + moveY;
      if (WORLD_MAP[(int)(ny + (moveY > 0 ? pad : -pad))][(int)posX_] == 0) posY_ = ny;
    }
    // Combine keyboard turn + mouse horizontal look
    float rot = 0.0f;
    if (keys & KEY_RIGHT) rot -= 0.060f;
    if (keys & KEY_LEFT) rot += 0.060f;
    if (mouseDx != 0) rot -= (float)mouseDx * 0.0045f;
    if (rot != 0.0f) {
      float c = cosf(rot), s = sinf(rot);
      float oldDirX = dirX_;
      dirX_ = dirX_ * c - dirY_ * s;
      dirY_ = oldDirX * s + dirY_ * c;
      float oldPlaneX = planeX_;
      planeX_ = planeX_ * c - planeY_ * s;
      planeY_ = oldPlaneX * s + planeY_ * c;
    }
  }
  // 2. Ceiling & Floor fill
  uint16_t ceilCol = (!alive || hurtFlash_ > 0) ? rgb565(95, 14, 18) : rgb565(18, 22, 36);
  uint16_t floorCol = !alive ? rgb565(50, 12, 16) : rgb565(34, 32, 38);
  if (hurtFlash_ > 0) hurtFlash_--;
  uint32_t halfPixels = (WIDTH * HEIGHT) / 2;
  for (uint32_t i = 0; i < halfPixels; i++) frame_[i] = ceilCol;
  for (uint32_t i = halfPixels; i < WIDTH * HEIGHT; i++) frame_[i] = floorCol;
  // 3. DDA Wall Raycasting loop
  for (int x = 0; x < WIDTH; x++) {
    float cameraX = 2.0f * x / (float)WIDTH - 1.0f;
    float rayDirX = dirX_ + planeX_ * cameraX;
    float rayDirY = dirY_ + planeY_ * cameraX;
    int mapX = (int)posX_;
    int mapY = (int)posY_;
    float deltaDistX = (rayDirX == 0.0f) ? 1e30f : fabsf(1.0f / rayDirX);
    float deltaDistY = (rayDirY == 0.0f) ? 1e30f : fabsf(1.0f / rayDirY);
    float sideDistX, sideDistY;
    int stepX, stepY;
    if (rayDirX < 0) {
      stepX = -1;
      sideDistX = (posX_ - mapX) * deltaDistX;
    } else {
      stepX = 1;
      sideDistX = (mapX + 1.0f - posX_) * deltaDistX;
    }
    if (rayDirY < 0) {
      stepY = -1;
      sideDistY = (posY_ - mapY) * deltaDistY;
    } else {
      stepY = 1;
      sideDistY = (mapY + 1.0f - posY_) * deltaDistY;
    }
    int hit = 0;
    int side = 0;
    while (hit == 0) {
      if (sideDistX < sideDistY) {
        sideDistX += deltaDistX;
        mapX += stepX;
        side = 0;
      } else {
        sideDistY += deltaDistY;
        mapY += stepY;
        side = 1;
      }
      if (mapX < 0 || mapX >= MAP_W || mapY < 0 || mapY >= MAP_H) {
        hit = 1;
      } else if (WORLD_MAP[mapY][mapX] > 0) {
        hit = WORLD_MAP[mapY][mapX];
      }
    }
    float perpWallDist = (side == 0) ? (sideDistX - deltaDistX) : (sideDistY - deltaDistY);
    if (perpWallDist < 0.05f) perpWallDist = 0.05f;
    wallZ_[x] = perpWallDist;
    int lineHeight = (int)(HEIGHT / perpWallDist);
    int drawStart = max(0, -lineHeight / 2 + HEIGHT / 2);
    int drawEnd = min((int)HEIGHT - 1, lineHeight / 2 + HEIGHT / 2);
    uint16_t baseCol = rgb565(150, 155, 175);           // Stone gray
    if (hit == 2) baseCol = rgb565(190, 55, 55);        // Red tech brick
    else if (hit == 3) baseCol = rgb565(55, 130, 210);  // and etc.
    else if (hit == 4) baseCol = rgb565(185, 150, 45);
    uint16_t wallCol = shadeColor(baseCol, perpWallDist, side == 1);
    for (int y = drawStart; y <= drawEnd; y++) {
      frame_[y * WIDTH + x] = wallCol;
    }
  }
  // 4. Weapon firing hitscan check
  if (fireCooldown_ > 0) fireCooldown_--;
  if (muzzleFlash_ > 0) muzzleFlash_--;
  bool firedThisFrame = false;
  if (alive && (keys & KEY_FIRE) && fireCooldown_ == 0) {
    fireCooldown_ = 10;
    muzzleFlash_ = 3;
    firedThisFrame = true;
  }
  // 5. Update enemy AI, respawns & sort sprites back-to-front
  int order[5] = { 0, 1, 2, 3, 4 };
  float distSq[5];
  for (int i = 0; i < 5; i++) {
    if (sprites_[i].respawnTimer > 0) {
      sprites_[i].respawnTimer--;
      distSq[i] = -1.0f;
      if (sprites_[i].respawnTimer == 0) {
        sprites_[i].hp = 3;
        for (int tries = 0; tries < 25; tries++) {
          int rx = 1 + (esp_random() % (MAP_W - 2));
          int ry = 1 + (esp_random() % (MAP_H - 2));
          if (WORLD_MAP[ry][rx] == 0 && (fabsf(rx - posX_) + fabsf(ry - posY_)) > 5.5f) {
            sprites_[i].x = rx + 0.5f;
            sprites_[i].y = ry + 0.5f;
            break;
          }
        }
      }
      continue;
    }
    float dx = posX_ - sprites_[i].x;
    float dy = posY_ - sprites_[i].y;
    distSq[i] = dx * dx + dy * dy;
    if (sprites_[i].hitTimer > 0) sprites_[i].hitTimer--;
    if (alive) {
      float d = sqrtf(distSq[i]);
      if (d > 0.65f && d < 7.5f) {
        float vx = (dx / d) * 0.013f;
        float vy = (dy / d) * 0.013f;
        if (WORLD_MAP[(int)sprites_[i].y][(int)(sprites_[i].x + vx * 4.0f)] == 0) sprites_[i].x += vx;
        if (WORLD_MAP[(int)(sprites_[i].y + vy * 4.0f)][(int)sprites_[i].x] == 0) sprites_[i].y += vy;
      } else if (d <= 0.65f && (frameNo_ % 35 == 0)) {
        hurtFlash_ = 5;
        hp_ = max(0, hp_ - 10);
      }
    }
  }
  for (int i = 0; i < 4; i++) {
    for (int j = i + 1; j < 5; j++) {
      if (distSq[order[i]] < distSq[order[j]]) {
        int tmp = order[i];
        order[i] = order[j];
        order[j] = tmp;
      }
    }
  }
  // 6. Project and draw active 3D enemy sprites
  float invDet = 1.0f / (planeX_ * dirY_ - dirX_ * planeY_);
  for (int s = 0; s < 5; s++) {
    int idx = order[s];
    if (sprites_[idx].respawnTimer > 0) continue;
    float spriteX = sprites_[idx].x - posX_;
    float spriteY = sprites_[idx].y - posY_;
    float transformX = invDet * (dirY_ * spriteX - dirX_ * spriteY);
    float transformY = invDet * (-planeY_ * spriteX + planeX_ * spriteY);
    if (transformY <= 0.15f) continue;
    int spriteScreenX = (int)((WIDTH / 2.0f) * (1.0f + transformX / transformY));
    int spriteHeight = abs((int)(HEIGHT / transformY));
    int spriteWidth = max(2, (spriteHeight * 3) / 5);
    int drawStartY = max(0, -spriteHeight / 2 + HEIGHT / 2);
    int drawEndY = min((int)HEIGHT - 1, spriteHeight / 2 + HEIGHT / 2);
    int drawStartX = max(0, -spriteWidth / 2 + spriteScreenX);
    int drawEndX = min((int)WIDTH - 1, spriteWidth / 2 + spriteScreenX);
    if (firedThisFrame && drawStartX <= WIDTH / 2 && drawEndX >= WIDTH / 2 && transformY < wallZ_[WIDTH / 2]) {
      firedThisFrame = false;
      sprites_[idx].hitTimer = 4;
      if (sprites_[idx].hp > 1) {
        sprites_[idx].hp--;
      } else {
        kills_++;
        sprites_[idx].respawnTimer = 180;
        continue;
      }
    }
    uint16_t bodyCol = (sprites_[idx].hitTimer > 0)
                         ? rgb565(255, 255, 255)
                         : shadeColor(sprites_[idx].color, transformY, false);
    uint16_t eyeCol = rgb565(255, 240, 60);
    int eyeY1 = drawStartY + (drawEndY - drawStartY) / 4;
    int eyeY2 = eyeY1 + max(1, spriteHeight / 10);
    for (int stripe = drawStartX; stripe <= drawEndX; stripe++) {
      if (transformY >= wallZ_[stripe]) continue;
      int relX = stripe - (spriteScreenX - spriteWidth / 2);
      bool isEye = (relX > spriteWidth / 5 && relX < (spriteWidth * 2) / 5) || (relX > (spriteWidth * 3) / 5 && relX < (spriteWidth * 4) / 5);
      for (int y = drawStartY; y <= drawEndY; y++) {
        if (isEye && y >= eyeY1 && y <= eyeY2) {
          frame_[y * WIDTH + stripe] = eyeCol;
        } else {
          frame_[y * WIDTH + stripe] = bodyCol;
        }
      }
    }
  }
  // 7. First-person Doom Plasma Pistol
  if (alive) {
    bool moving = (keys & (KEY_UP | KEY_DOWN | KEY_STRAFE_L | KEY_STRAFE_R)) != 0;
    int bobX = moving ? (int)(sinf(frameNo_ * 0.35f) * 3.0f) : 0;
    int bobY = moving ? abs((int)(cosf(frameNo_ * 0.35f) * 2.0f)) : 0;
    int recoil = muzzleFlash_ * 2;
    int gx = WIDTH / 2 - 8 + bobX;
    int gy = HEIGHT - 20 + bobY + recoil;
    if (muzzleFlash_ > 0) {
      circle(WIDTH / 2 + bobX, gy - 4, 5 + muzzleFlash_, rgb565(255, 230, 90));
    }
    rect(gx, gy, 16, 20, rgb565(75, 80, 95), true);
    rect(gx + 5, gy - 5, 6, 7, rgb565(110, 120, 140), true);
    rect(gx + 6, gy + 2, 4, 8, rgb565(40, 210, 255), true);
    pixel(WIDTH / 2, HEIGHT / 2, rgb565(90, 255, 120));
    pixel(WIDTH / 2 - 2, HEIGHT / 2, rgb565(90, 255, 120));
    pixel(WIDTH / 2 + 2, HEIGHT / 2, rgb565(90, 255, 120));
    pixel(WIDTH / 2, HEIGHT / 2 - 2, rgb565(90, 255, 120));
    pixel(WIDTH / 2, HEIGHT / 2 + 2, rgb565(90, 255, 120));
  } else {
    rect(WIDTH / 2 - 38, HEIGHT / 2 - 8, 76, 16, rgb565(20, 5, 8), true);
    rect(WIDTH / 2 - 38, HEIGHT / 2 - 8, 76, 16, rgb565(255, 60, 60), false);
    int rx = WIDTH / 2 - 3, ry = HEIGHT / 2 - 4;
    line(rx, ry, rx, ry + 8, rgb565(255, 255, 255));
    line(rx, ry, rx + 5, ry, rgb565(255, 255, 255));
    line(rx + 5, ry, rx + 5, ry + 4, rgb565(255, 255, 255));
    line(rx, ry + 4, rx + 5, ry + 4, rgb565(255, 255, 255));
    line(rx + 2, ry + 4, rx + 6, ry + 8, rgb565(255, 255, 255));
  }
  // 16x16 Minimap, Health Bar, Kill Bar
  for (int my = 0; my < MAP_H; my++) {
    for (int mx = 0; mx < MAP_W; mx++) {
      uint16_t mc = WORLD_MAP[my][mx] ? rgb565(120, 130, 150) : rgb565(10, 12, 18);
      pixel(3 + mx, 3 + my, mc);
    }
  }
  for (int i = 0; i < 5; i++) {
    if (sprites_[i].respawnTimer == 0) {
      pixel(3 + (int)sprites_[i].x, 3 + (int)sprites_[i].y, rgb565(255, 50, 50));
    }
  }
  pixel(3 + (int)posX_, 3 + (int)posY_, rgb565(80, 255, 120));
  rect(22, 3, 52, 5, rgb565(15, 18, 25), true);
  rect(22, 3, 52, 5, rgb565(160, 170, 185), false);
  int hpW = (hp_ * 50) / 100;
  if (hpW > 0) {
    uint16_t hpCol = rgb565(60, 235, 100);
    if (hp_ <= 25) hpCol = rgb565(245, 50, 60);
    else if (hp_ <= 50) hpCol = rgb565(245, 200, 45);
    rect(23, 4, hpW, 3, hpCol, true);
  }
  int barW = min(52, (int)kills_ * 4);
  if (barW > 0) rect(22, 10, barW, 3, rgb565(255, 210, 50), true);
  frameNo_++;
}
static void serialWriteAll(const uint8_t *buf, size_t len) {
  size_t sent = 0;
  while (sent < len) {
    size_t w = Serial.write(buf + sent, len - sent);
    if (w == 0) {
      delayMicroseconds(50);
    } else {
      sent += w;
    }
  }
}
void esp32c3usbgpu::sendReply(uint8_t cmd, const uint8_t *p, uint16_t n) {
  uint8_t h[7] = { 'P', 'G', 'M', '1', cmd, (uint8_t)n, (uint8_t)(n >> 8) };
  serialWriteAll(h, sizeof(h));
  if (n && p) serialWriteAll(p, n);
}
void esp32c3usbgpu::sendFrameRLE() {
  if (!frame_) {
    sendReply(RESP_ERROR, nullptr, 0);
    return;
  }
  const uint32_t totalPixels = WIDTH * HEIGHT;
  const uint16_t *src = frame_;
  uint8_t *dst = tx_ + 7;
  uint32_t outPos = 0;
  uint32_t i = 0;
  while (i < totalPixels) {
    uint16_t color = src[i];
    uint8_t run = 1;
    while (run < 255 && (i + run) < totalPixels && src[i + run] == color) {
      run++;
    }
    dst[outPos++] = run;
    dst[outPos++] = (uint8_t)(color & 0xFF);
    dst[outPos++] = (uint8_t)(color >> 8);
    i += run;
  }
  tx_[0] = 'P';
  tx_[1] = 'G';
  tx_[2] = 'M';
  tx_[3] = '1';
  tx_[4] = RESP_FRAME_RLE;
  tx_[5] = (uint8_t)(outPos & 0xFF);
  tx_[6] = (uint8_t)(outPos >> 8);
  serialWriteAll(tx_, outPos + 7);
}
void esp32c3usbgpu::handlePacket(uint8_t cmd, const uint8_t *p, uint16_t n) {
  if (!frame_ || !zbuf_) {
    sendReply(RESP_ERROR, nullptr, 0);
    return;
  }
  switch (cmd) {
    case CMD_PING: sendReply(RESP_OK, nullptr, 0); break;
    case CMD_CLEAR:
      if (n != 2) {
        sendReply(RESP_ERROR, nullptr, 0);
        break;
      }
      clear(getU16(p));
      sendReply(RESP_OK, nullptr, 0);
      break;
    case CMD_PIXEL:
      if (n != 6) {
        sendReply(RESP_ERROR, nullptr, 0);
        break;
      }
      pixel(getI16(p), getI16(p + 2), getU16(p + 4));
      sendReply(RESP_OK, nullptr, 0);
      break;
    case CMD_LINE:
      if (n != 10) {
        sendReply(RESP_ERROR, nullptr, 0);
        break;
      }
      line(getI16(p), getI16(p + 2), getI16(p + 4), getI16(p + 6), getU16(p + 8));
      sendReply(RESP_OK, nullptr, 0);
      break;
    case CMD_RECT:
      if (n != 11) {
        sendReply(RESP_ERROR, nullptr, 0);
        break;
      }
      rect(getI16(p), getI16(p + 2), getI16(p + 4), getI16(p + 6), getU16(p + 8), p[10] != 0);
      sendReply(RESP_OK, nullptr, 0);
      break;
    case CMD_CIRCLE:
      if (n != 8) {
        sendReply(RESP_ERROR, nullptr, 0);
        break;
      }
      circle(getI16(p), getI16(p + 2), getI16(p + 4), getU16(p + 6));
      sendReply(RESP_OK, nullptr, 0);
      break;
    case CMD_DEMO_2D:
      demo2D();
      sendReply(RESP_OK, nullptr, 0);
      break;
    case CMD_CUBE:
      renderCube();
      sendReply(RESP_OK, nullptr, 0);
      break;
    case CMD_GAME:
      renderRaycaster(n >= 1 ? p[0] : 0, n >= 2 ? (int8_t)p[1] : 0);
      sendReply(RESP_OK, nullptr, 0);
      break;
    case CMD_GET_FRAME: sendFrameRLE(); break;
    case CMD_STEP_FRAME:
      {
        if (n < 1) {
          sendReply(RESP_ERROR, nullptr, 0);
          break;
        }
        uint8_t keys = (n >= 2) ? p[1] : 0;
        int8_t mouseDx = (n >= 3) ? (int8_t)p[2] : 0;
        if (p[0] == CMD_CUBE) renderCube();
        else if (p[0] == CMD_GAME) renderRaycaster(keys, mouseDx);
        else demo2D();
        sendFrameRLE();
        break;
      }
    default: sendReply(RESP_ERROR, nullptr, 0); break;
  }
}
void esp32c3usbgpu::poll() {
  while (Serial.available() && rxLen_ < sizeof(rx_)) rx_[rxLen_++] = (uint8_t)Serial.read();
  while (rxLen_ >= 7) {
    size_t pos = 0;
    while (pos + 4 <= rxLen_ && !(rx_[pos] == 'P' && rx_[pos + 1] == 'G' && rx_[pos + 2] == 'M' && rx_[pos + 3] == '1')) pos++;
    if (pos) {
      memmove(rx_, rx_ + pos, rxLen_ - pos);
      rxLen_ -= pos;
    }
    if (rxLen_ < 7) return;
    uint16_t len = (uint16_t)rx_[5] | ((uint16_t)rx_[6] << 8);
    if (len > 1100) {
      memmove(rx_, rx_ + 1, --rxLen_);
      continue;
    }
    if (rxLen_ < 7 + len) return;
    handlePacket(rx_[4], rx_ + 7, len);
    size_t used = 7 + len;
    memmove(rx_, rx_ + used, rxLen_ - used);
    rxLen_ -= used;
  }
}
