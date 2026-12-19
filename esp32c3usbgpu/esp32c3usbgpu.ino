#include "esp32c3usbgpu.h"

esp32c3usbgpu gpu;

void setup() {
  Serial.begin(115200);
  delay(500);
  gpu.begin();
}

void loop() {
  gpu.poll();
}
