#pragma once
#include <Arduino.h>

class esp32c3usbgpu {
public:
  static constexpr uint16_t WIDTH = 160;
  static constexpr uint16_t HEIGHT = 120;

  void begin();
  void poll();

private:
  static constexpr uint32_t MAGIC = 0x314D4750UL; // "PGM1"
  static constexpr uint8_t CMD_PING       = 1;
  static constexpr uint8_t CMD_CLEAR      = 2;
  static constexpr uint8_t CMD_PIXEL      = 3;
  static constexpr uint8_t CMD_LINE       = 4;
  static constexpr uint8_t CMD_RECT       = 5;
  static constexpr uint8_t CMD_CIRCLE     = 6;
  static constexpr uint8_t CMD_DEMO_2D    = 16;
  static constexpr uint8_t CMD_CUBE       = 17;
  static constexpr uint8_t CMD_GAME       = 18;
  static constexpr uint8_t CMD_GET_FRAME  = 32;
  static constexpr uint8_t CMD_STEP_FRAME = 33;

  static constexpr uint8_t RESP_OK        = 0x80;
  static constexpr uint8_t RESP_ERROR     = 0x81;
  static constexpr uint8_t RESP_FRAME     = 0x82;
  static constexpr uint8_t RESP_FRAME_RLE = 0x84;

  // Input bitmask from Python viewer
  static constexpr uint8_t KEY_LEFT     = 1 << 0;
  static constexpr uint8_t KEY_RIGHT    = 1 << 1;
  static constexpr uint8_t KEY_UP       = 1 << 2;
  static constexpr uint8_t KEY_DOWN     = 1 << 3;
  static constexpr uint8_t KEY_FIRE     = 1 << 4;
  static constexpr uint8_t KEY_RESET    = 1 << 5;
  static constexpr uint8_t KEY_STRAFE_L = 1 << 6;
  static constexpr uint8_t KEY_STRAFE_R = 1 << 7;

  static constexpr int MAP_W = 16;
  static constexpr int MAP_H = 16;

  struct Sprite {
    float x, y;
    uint16_t color;
    uint8_t hp;
    uint8_t hitTimer;
    uint16_t respawnTimer;
  };

  uint16_t *frame_ = nullptr;
  uint16_t *zbuf_  = nullptr;
  uint8_t  rx_[1107];
  size_t   rxLen_ = 0;
  uint32_t frameNo_ = 0;
  uint8_t  tx_[38420];

  // Doom Raycaster State
  float posX_ = 2.5f;
  float posY_ = 2.5f;
  float dirX_ = 1.0f;
  float dirY_ = 0.0f;
  float planeX_ = 0.0f;
  float planeY_ = 0.66f;
  float wallZ_[WIDTH];
  Sprite sprites_[5];
  int16_t hp_ = 100;
  uint8_t fireCooldown_ = 0;
  uint8_t muzzleFlash_ = 0;
  uint8_t hurtFlash_ = 0;
  uint16_t kills_ = 0;

  void initRaycaster();
  void renderRaycaster(uint8_t keys, int8_t mouseDx);
  static uint16_t shadeColor(uint16_t c, float dist, bool side);

  void handlePacket(uint8_t cmd, const uint8_t *p, uint16_t n);
  void sendReply(uint8_t cmd, const uint8_t *p, uint16_t n);
  void sendFrameRLE();
  void clear(uint16_t color);
  void pixel(int x, int y, uint16_t color);
  void line(int x0, int y0, int x1, int y1, uint16_t color);
  void rect(int x, int y, int w, int h, uint16_t color, bool filled);
  void circle(int cx, int cy, int r, uint16_t color);
  void demo2D();
  void renderCube();
  void triangle(int32_t ax, int32_t ay, int32_t az,
                int32_t bx, int32_t by, int32_t bz,
                int32_t cx, int32_t cy, int32_t cz, uint16_t color);
  static uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b);
  static int16_t  getI16(const uint8_t *p);
  static uint16_t getU16(const uint8_t *p);
  static void     putU16(uint8_t *p, uint16_t v);
};
