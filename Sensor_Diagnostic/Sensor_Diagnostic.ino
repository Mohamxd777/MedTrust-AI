#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "MAX30105.h"
#include "spo2_algorithm.h"
#include "heartRate.h"

TwoWire sensorBus(1);
MAX30105 sensor;
Adafruit_SSD1306 display(128, 64, &Wire, -1, 100000UL, 100000UL);
uint32_t redWindow[100], irWindow[100];
uint16_t windowCount = 0;
uint32_t sampleIndex = 0;
bool ready = false;
uint32_t redSum = 0, irSum = 0, lastBeatIndex = 0;
uint8_t decimationCount = 0;
uint32_t lastStatus = 0;

void clearWindow() {
  windowCount = 0;
  redSum = irSum = 0;
  decimationCount = 0;
  lastBeatIndex = 0;
  sensor.shutDown();
  sensor.clearFIFO();
  sensor.wakeUp();
}

void calculateWindow() {
  int32_t hr = 0, oxygen = 0;
  int8_t hrValid = 0, oxygenValid = 0;
  maxim_heart_rate_and_oxygen_saturation(irWindow, 100, redWindow,
      &oxygen, &oxygenValid, &hr, &hrValid);
  Serial.printf("RESULT,%lu,%ld,%d,%ld,%d\n", (unsigned long)sampleIndex,
      (long)hr, hrValid, (long)oxygen, oxygenValid);
  memmove(redWindow, redWindow + 25, 75 * sizeof(uint32_t));
  memmove(irWindow, irWindow + 25, 75 * sizeof(uint32_t));
  windowCount = 75;
}

void setup() {
  pinMode(5, OUTPUT);
  digitalWrite(5, LOW); // Motor always OFF during optical diagnosis.
  Serial.begin(115200);
  Wire.begin(25, 26, 100000);
  if (display.begin(SSD1306_SWITCHCAPVCC, 0x3C, true, false)) {
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 8);
    display.println("MAX30102 sensor test");
    display.setCursor(0, 28);
    display.println("Hold finger gently");
    display.setCursor(0, 45);
    display.println("Capturing raw signal");
    display.display();
  }
  sensorBus.begin(21, 22, 100000);
  sensorBus.setTimeOut(50);
  ready = sensor.begin(sensorBus, I2C_SPEED_STANDARD);
  if (!ready) {
    Serial.println("ERROR,MAX30102 not found on SDA21/SCL22");
    return;
  }
  sensor.setup(60, 4, 2, 400, 411, 8192);
  Serial.println("CONFIG,RED+IR,LED=60,ADC=8192,100 paired samples/sec; average four pairs for 25 Hz SpO2");
  for (uint8_t reg : {uint8_t(0xFF), uint8_t(0xFE), uint8_t(0x08), uint8_t(0x09),
                      uint8_t(0x0A), uint8_t(0x0C), uint8_t(0x0D)}) {
    Serial.printf("REGISTER,0x%02X,0x%02X\n", reg, sensor.readRegister8(0x57, reg));
  }
  Serial.println("Commands: LED30, LED60, ADC4096, ADC8192");
  Serial.println("CSV: SAMPLE,index,millis,red,ir; RESULT,index,hr,hr_valid,spo2,spo2_valid");
  clearWindow();
}

void handleCommands() {
  static char command[20];
  static uint8_t length = 0;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n' || ch == '\r') {
      if (!length) continue;
      command[length] = 0;
      bool known = true;
      if (!strcmp(command, "LED30")) {
        sensor.setPulseAmplitudeRed(30);
        sensor.setPulseAmplitudeIR(30);
      } else if (!strcmp(command, "LED60")) {
        sensor.setPulseAmplitudeRed(60);
        sensor.setPulseAmplitudeIR(60);
      } else if (!strcmp(command, "ADC4096")) sensor.setADCRange(4096);
      else if (!strcmp(command, "ADC8192")) sensor.setADCRange(8192);
      else known = false;
      if (known) {
        clearWindow();
        Serial.printf("CONFIG,%s\n", command);
      }
      length = 0;
    } else if (length < sizeof(command) - 1) command[length++] = ch;
  }
}

void loop() {
  if (!ready) { delay(100); return; }
  handleCommands();
  const uint8_t overflow = sensor.readRegister8(0x57, 0x05) & 0x1F;
  const uint8_t readPointer = sensor.getReadPointer();
  const uint8_t writePointer = sensor.getWritePointer();
  uint8_t pending = (writePointer - readPointer) & 0x1F;
  if (!pending && overflow) pending = 32; // Equal pointers can also indicate a full FIFO.
  if (millis() - lastStatus >= 1000) {
    lastStatus = millis();
    Serial.printf("STATUS,%lu,wr=%u,rd=%u,ov=%u,pending=%u\n",
        (unsigned long)millis(), writePointer, readPointer, overflow, pending);
  }
  for (uint8_t i = 0; i < pending; ++i) {
    // Read one synchronized six-byte RED+IR pair directly from hardware FIFO.
    // This avoids the library's four-entry software ring during diagnosis.
    sensorBus.beginTransmission(0x57);
    sensorBus.write(0x07);
    if (sensorBus.endTransmission() != 0 || sensorBus.requestFrom(uint8_t(0x57), uint8_t(6)) != 6) {
      Serial.println("ERROR,FIFO I2C transfer failed");
      clearWindow();
      return;
    }
    uint32_t red = uint32_t(sensorBus.read()) << 16;
    red |= uint32_t(sensorBus.read()) << 8;
    red |= sensorBus.read();
    uint32_t ir = uint32_t(sensorBus.read()) << 16;
    ir |= uint32_t(sensorBus.read()) << 8;
    ir |= sensorBus.read();
    red &= 0x3FFFF;
    ir &= 0x3FFFF;
    ++sampleIndex;
    Serial.printf("SAMPLE,%lu,%lu,%lu,%lu\n", (unsigned long)sampleIndex,
        (unsigned long)millis(), (unsigned long)red, (unsigned long)ir);
    const bool beat = checkForBeat(ir);
    if (ir <= 50000 || !red || ir >= 262143 || red >= 262143) {
      windowCount = 0;
      lastBeatIndex = 0;
      redSum = irSum = 0;
      decimationCount = 0;
      continue;
    }
    if (beat) {
      const uint32_t interval = sampleIndex - lastBeatIndex;
      const float bpm = interval ? 6000.0f / interval : 0;
      if (lastBeatIndex && bpm > 30 && bpm < 220)
        Serial.printf("BEAT,%lu,%.2f\n", (unsigned long)sampleIndex, bpm);
      lastBeatIndex = sampleIndex;
    }
    redSum += red;
    irSum += ir;
    if (++decimationCount == 4) {
      redWindow[windowCount] = redSum / 4;
      irWindow[windowCount++] = irSum / 4;
      redSum = irSum = 0;
      decimationCount = 0;
      if (windowCount == 100) calculateWindow();
    }
  }
  delay(1);
}
