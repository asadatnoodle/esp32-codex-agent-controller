#include <Arduino.h>
#include <TFT_eSPI.h>
#include <Wire.h>

namespace {
constexpr int backlight = 2;
constexpr int sda = 6, scl = 7, touchReset = 13;
TFT_eSPI display;

bool responds(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}
}  // namespace

void setup() {
  Serial.begin(115200);
  pinMode(backlight, OUTPUT);
  digitalWrite(backlight, LOW);
  display.init();
  display.fillScreen(TFT_BLACK);
  display.setTextDatum(MC_DATUM);
  display.drawCircle(120, 120, 112, TFT_CYAN);
  display.setTextColor(TFT_WHITE, TFT_BLACK);
  display.drawString("ESP32-S3", 120, 65, 4);
  digitalWrite(backlight, HIGH);

  Wire.begin(sda, scl);
  pinMode(touchReset, OUTPUT);
  digitalWrite(touchReset, LOW);
  delay(20);
  digitalWrite(touchReset, HIGH);
  delay(200);

  const bool touch = responds(0x15);
  const bool imu = responds(0x6A) || responds(0x6B);
  const auto flash = ESP.getFlashChipSize() / (1024 * 1024);
  const auto psram = ESP.getPsramSize() / (1024 * 1024);
  char memory[48];
  snprintf(memory, sizeof(memory), "%u MB flash   %u MB PSRAM", unsigned(flash), unsigned(psram));
  display.drawString(memory, 120, 108, 2);
  display.drawString(touch ? "Touch detected" : "Check touch", 120, 140, 2);
  display.drawString(imu ? "IMU detected" : "Check IMU", 120, 162, 2);
  Serial.printf("%s, touch ACK=%d, IMU ACK=%d\n", memory, touch, imu);
}

void loop() {
  delay(1000);
}
