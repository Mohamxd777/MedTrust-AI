#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

constexpr uint8_t MOTOR_PIN = 5;
constexpr uint8_t STOP_BUTTON_PIN = 4;
constexpr uint32_t PHASE_MS = 30000;
Adafruit_SSD1306 display(128, 64, &Wire, -1, 100000UL, 100000UL);

bool displayReady = false;
bool motorOn = false;
bool stopped = false;
uint32_t phaseStarted = 0;
uint32_t lastDisplay = 0;

void setMotor(bool on) {
  motorOn = on;
  digitalWrite(MOTOR_PIN, on ? HIGH : LOW);
  Serial.printf("MOTOR %s: continuous GPIO5=%s; digital readback=%d\n",
                on ? "ON" : "OFF", on ? "HIGH" : "LOW", digitalRead(MOTOR_PIN));
}

void drawStatus(uint32_t now) {
  if (!displayReady) return;
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("Motor voltage test");
  display.setTextSize(2);
  display.setCursor(0, 15);
  display.print(stopped ? "STOPPED" : motorOn ? "MOTOR ON" : "MOTOR OFF");
  display.setTextSize(1);
  display.setCursor(0, 37);
  if (stopped) display.print("Reset ESP to restart");
  else {
    const uint32_t elapsed = now - phaseStarted;
    const uint32_t left = elapsed < PHASE_MS ? (PHASE_MS - elapsed + 999) / 1000 : 0;
    display.print(left);
    display.print("s until change");
  }
  display.setCursor(0, 53);
  display.print(stopped ? "GPIO5 LOW" : "Button: stop test");
  display.display();
}

void setup() {
  digitalWrite(MOTOR_PIN, LOW);
  pinMode(MOTOR_PIN, OUTPUT);
  pinMode(STOP_BUTTON_PIN, INPUT_PULLUP);
  Serial.begin(115200);
  Wire.begin(25, 26, 100000);
  Wire.beginTransmission(0x3C);
  if (Wire.endTransmission() == 0)
    displayReady = display.begin(SSD1306_SWITCHCAPVCC, 0x3C, true, false);
  Serial.println("Motor-only diagnostic: GPIO5 through 1k resistor to 2N2222 base.");
  Serial.println("30 seconds continuously ON, then 30 seconds OFF, repeating. No PWM.");
  Serial.println("GPIO4 button stops and latches the output OFF until reset. No BLE or SOS.");
  phaseStarted = millis();
  if (digitalRead(STOP_BUTTON_PIN) == LOW) {
    stopped = true;
    setMotor(false);
  } else setMotor(true);
  drawStatus(millis());
}

void loop() {
  const uint32_t now = millis();
  if (!stopped && digitalRead(STOP_BUTTON_PIN) == LOW) {
    stopped = true;
    setMotor(false);
    Serial.println("Test stopped. Reset the ESP32 to restart.");
    drawStatus(millis());
  }
  if (!stopped && now - phaseStarted >= PHASE_MS) {
    phaseStarted = now;
    setMotor(!motorOn);
    drawStatus(millis());
  }
  if (now - lastDisplay >= 1000) {
    lastDisplay = now;
    drawStatus(millis());
  }
  delay(5);
}
