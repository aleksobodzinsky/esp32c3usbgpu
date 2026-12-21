#include "esp32c3usbgpu.h"

esp32c3usbgpu gpu;

void setup() {
  Serial.setTxBufferSize(32768);
  Serial.setRxBufferSize(4096);
  Serial.begin(921600);
  delay(500);
  gpu.begin();
}

void loop() {
  gpu.poll();
}
