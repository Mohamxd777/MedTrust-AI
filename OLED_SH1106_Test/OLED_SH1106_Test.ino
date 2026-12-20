#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>

Adafruit_SH1106G display(128, 64, &Wire, -1, 100000UL, 100000UL);

void setup() {
  Serial.begin(115200);
  delay(500);
  Wire.begin(21, 22);
  Wire.setClock(100000);
  Serial.println("SH1106 OLED driver test at 0x3C");
  if (!display.begin(0x3C, false)) {
    Serial.println("ERROR: SH1106 initialization failed");
    return;
  }
  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  display.setTextSize(1);
  display.setCursor(25, 12);
  display.println("MediTrust AI");
  display.setCursor(7, 30);
  display.println("Your safety matters");
  display.setCursor(28, 48);
  display.println("SH1106 TEST");
  display.drawRect(0, 0, 128, 64, SH110X_WHITE);
  display.display();
  Serial.println("SH1106 static message sent");
}

void loop() {
  delay(1000);
}
