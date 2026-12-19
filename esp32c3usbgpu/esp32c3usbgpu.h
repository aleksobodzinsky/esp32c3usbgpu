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
  static constexpr uint8_t CMD_PING     = 1;
  static constexpr uint8_t CMD_CLEAR    = 2;
  static constexpr uint8_t CMD_PIXEL    = 3;
  static constexpr uint8_t CMD_LINE     = 4;
  static constexpr uint8_t CMD_RECT     = 5;
  static constexpr uint8_t CMD_CIRCLE   = 6;
  static constexpr uint8_t CMD_DEMO_2D  = 16;
  static constexpr uint8_t CMD_CUBE     = 17;
  static constexpr uint8_t CMD_GET_FRAME = 32;

  static constexpr uint8_t RESP_OK    = 0x80;
  static constexpr uint8_t RESP_ERROR = 0x81;
  static constexpr uint8_t RESP_FRAME = 0x82;

  uint16_t *frame_ = nullptr;
  uint16_t *zbuf_  = nullptr;
  uint8_t  rx_[1107];
  size_t   rxLen_ = 0;
  uint32_t frameNo_ = 0;
  uint8_t  tx_[4107];

  void handlePacket(uint8_t cmd, const uint8_t *p, uint16_t n);
  void sendReply(uint8_t cmd, const uint8_t *p, uint16_t n);
  void sendFrame();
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