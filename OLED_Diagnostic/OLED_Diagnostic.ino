#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

Adafruit_SSD1306 display(128, 64, &Wire, -1, 100000UL, 100000UL);

void setup() {
  Serial.begin(115200);
  delay(500);
  Wire.begin(25, 26);
  Wire.setClock(100000);
  Serial.println("OLED diagnostic: SDA=25 SCL=26, 100 kHz");
  uint8_t oledAddress = 0;
  for (uint8_t address = 1; address < 127; address++) {
    Wire.beginTransmission(address);
    if (Wire.endTransmission() == 0) {
      Serial.printf("I2C device at 0x%02X\n", address);
      if (address == 0x3C || address == 0x3D) oledAddress = address;
    }
  }
  if (!oledAddress) {
    Serial.println("ERROR: No OLED found at 0x3C or 0x3D");
    return;
  }
  if (!display.begin(SSD1306_SWITCHCAPVCC, oledAddress)) {
    Serial.println("ERROR: OLED initialization failed");
    return;
  }
  display.stopscroll();
  display.invertDisplay(false);
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(25, 12);
  display.println("MediTrust AI");
  display.setCursor(7, 30);
  display.println("Your safety matters");
  display.drawRect(0, 0, 128, 64, SSD1306_WHITE);
  display.display();
  Serial.printf("Static message sent to OLED at 0x%02X\n", oledAddress);
}

void loop() {
  delay(1000);
}
