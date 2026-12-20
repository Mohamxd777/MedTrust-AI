#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include "MAX30105.h"
#include "OpticalSampler.h"
#include "VibrationTiming.h"
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

// ==================== تعريف الأرجل لبوردة ESP-32S ====================
#define OLED_SDA        25
#define OLED_SCL        26
#define SENSOR_SDA      21
#define SENSOR_SCL      22
#define I2C_BUS_HZ      100000UL

TwoWire sensorWire(1);
#define SOS_BUTTON_PIN  4
#define VIB_MOTOR_PIN   5

// ==================== إعدادات الشاشة OLED ====================
#define SCREEN_WIDTH    128
#define SCREEN_HEIGHT   64
#define OLED_RESET      -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET, I2C_BUS_HZ, I2C_BUS_HZ);

// ==================== الحساسات ====================
MAX30105 particleSensor;
Adafruit_MPU6050 mpu;
OpticalSampler optical(particleSensor);
bool motionReady = false;

// ==================== إعدادات البلوتوث BLE 5.0 ====================
#define SERVICE_UUID        "4fafc201-1fb5-459e-8fcc-c5c9c331914b"
#define VITALS_CHAR_UUID    "beb5483e-36e1-4688-b7f5-ea07361b26a8"
#define SOS_CHAR_UUID       "1c95d5e3-d8f7-413a-bf3d-7a2e5d7be87e"

BLEServer* pServer = NULL;
BLECharacteristic* pVitalsChar = NULL;
BLECharacteristic* pSosChar = NULL;
bool deviceConnected = false;

// ==================== آلة الحالات (SOS State Machine) ====================
enum BandState {
  STATE_IDLE,
  STATE_SOS_PENDING,
  STATE_SOS_ACTIVE
};

BandState currentState = STATE_IDLE;
String sosTriggerReason = "";
unsigned long sosPendingStartTime = 0;
const unsigned long CANCEL_WINDOW_MS = 20000; // 20 ثانية للإلغاء

// ==================== متغيرات الزر اليدوي (Rule A1 & C1) ====================
unsigned long buttonPressStart = 0;
bool buttonPressed = false;
const unsigned long MANUAL_SOS_HOLD_MS = 3000; // 3 ثوانٍ ضغط مستمر

// ==================== متغيرات السقوط متعدد المراحل (Rule A2) ====================
enum FallStage {
  FALL_NORMAL,
  FALL_FREEFALL_DETECTED,
  FALL_IMPACT_DETECTED
};
FallStage fallStage = FALL_NORMAL;
unsigned long fallStageTime = 0;
float preFallZ = 0;

// ==================== متغيرات النبض والأكسجين (Rule A3 & A4) ====================
bool isOnWrist = false;
bool vibrationTestActive = false;
uint32_t vibrationTestStarted = 0;
uint32_t lastOpticalLog = 0;
uint32_t previousSampleCount = 0;
uint32_t lastMotionRead = 0;

unsigned long abnormalVitalsStart = 0;
const unsigned long VITALS_BREACH_MS = 30000; // 30 ثانية هبوط مستمر

// ==================== توقيت تحديث الشاشة والبلوتوث ====================
unsigned long lastDisplayUpdate = 0;
unsigned long lastBleNotify = 0;

// ==================== كلاس استقبال حالة اتصال البلوتوث ====================
class MyServerCallbacks: public BLEServerCallbacks {
  void onConnect(BLEServer* pServer) {
    deviceConnected = true;
  }
  void onDisconnect(BLEServer* pServer) {
    deviceConnected = false;
    BLEDevice::startAdvertising(); // إعادة البث تلقائياً عند الانفصال
  }
};

// ==================== استقبال إلغاء SOS عن بُعد من تطبيق الهاتف ====================
void cancelSOS();

class SosWriteCallbacks: public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *pCharacteristic) {
    String rxValue = pCharacteristic->getValue().c_str();
    if (rxValue == "CANCEL" && currentState == STATE_SOS_PENDING) {
      cancelSOS();
    }
  }
};

// ==================== دوال التحكم في الطوارئ ====================
void triggerSOSPENDING(String reason) {
  if (currentState == STATE_IDLE) {
    vibrationTestActive = false;
    currentState = STATE_SOS_PENDING;
    sosTriggerReason = reason;
    sosPendingStartTime = millis();
    Serial.println("[ALERT] Entering SOS_PENDING: " + reason);
    
    if (deviceConnected) {
      String msg = "SOS_PENDING:" + reason;
      pSosChar->setValue(msg.c_str());
      pSosChar->notify();
    }
  }
}

void cancelSOS() {
  vibrationTestActive = false;
  currentState = STATE_IDLE;
  fallStage = FALL_NORMAL;
  abnormalVitalsStart = 0;
  digitalWrite(VIB_MOTOR_PIN, LOW);
  Serial.println("[SAFE] SOS Cancelled by user.");
  
  if (deviceConnected) {
    pSosChar->setValue("SOS_CANCELLED");
    pSosChar->notify();
  }
}

void dispatchSOSActive() {
  currentState = STATE_SOS_ACTIVE;
  digitalWrite(VIB_MOTOR_PIN, LOW);
  Serial.println("[EMERGENCY] SOS_ACTIVE. Reason: " + sosTriggerReason);
  
  if (deviceConnected) {
    String msg = "SOS_ACTIVE:" + sosTriggerReason;
    pSosChar->setValue(msg.c_str());
    pSosChar->notify();
  }
}

// ==================== الإعداد الأولي (Setup) ====================
void setup() {
  Serial.begin(115200);
  pinMode(SOS_BUTTON_PIN, INPUT_PULLUP);
  pinMode(VIB_MOTOR_PIN, OUTPUT);
  digitalWrite(VIB_MOTOR_PIN, LOW);

  // Separate hardware I2C controllers for the display and sensors.
  Wire.begin(OLED_SDA, OLED_SCL, I2C_BUS_HZ);
  sensorWire.begin(SENSOR_SDA, SENSOR_SCL, I2C_BUS_HZ);
  Serial.println("OLED bus: SDA=25 SCL=26, 100 kHz");
  Serial.println("Sensor bus: SDA=21 SCL=22, 100 kHz");
  Wire.beginTransmission(0x3C);
  Serial.println(Wire.endTransmission() == 0 ? "OLED detected at 0x3C" : "OLED not responding at 0x3C");

  // 1. تهيئة الشاشة OLED
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C, true, false)) {
    Serial.println(F("SSD1306 allocation failed"));
  }
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(10, 20);
  display.println("MediTrust AI");
  display.setCursor(10, 35);
  display.println("Your safety matters");
  display.display();
  delay(5000);

  // 2. تهيئة حساس الحركة MPU-6050
  motionReady = mpu.begin(0x68, &sensorWire);
  if (!motionReady) {
    Serial.println("MPU6050 not found!");
  } else {
    Serial.println("MPU6050 ready on sensor bus");
    mpu.setAccelerometerRange(MPU6050_RANGE_8_G);
    mpu.setGyroRange(MPU6050_RANGE_500_DEG);
    mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);
  }

  // 3. تهيئة حساس النبض MAX30102
  if (!optical.begin(sensorWire)) {
    Serial.println("MAX30102 not found! Optical readings disabled.");
  } else {
    Serial.println("MAX30102 ready: RED+IR, 25 paired FIFO samples/second, 4-second windows");
  }

  // 4. تهيئة البلوتوث BLE
  BLEDevice::init("MediTrust-Band-01");
  BLEDevice::setMTU(185); // The phone must also negotiate a sufficient MTU for JSON notifications.
  pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());
  BLEService *pService = pServer->createService(SERVICE_UUID);

  pVitalsChar = pService->createCharacteristic(
    VITALS_CHAR_UUID,
    BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY
  );
  pVitalsChar->addDescriptor(new BLE2902());

  pSosChar = pService->createCharacteristic(
    SOS_CHAR_UUID,
    BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_NOTIFY
  );
  pSosChar->setCallbacks(new SosWriteCallbacks());
  pSosChar->addDescriptor(new BLE2902());

  pService->start();
  BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  pAdvertising->setScanResponse(true);
  BLEDevice::startAdvertising();

  delay(1000);
  optical.restart(); // Discard samples accumulated during Bluetooth startup.
  Serial.println("HR and SpO2: Measuring until a full valid 4-second window; stale timeout 5 seconds");
  Serial.println("Vibration: GPIO5 -> 1k resistor -> 2N2222 base; send VIBTEST for a 1-second test");
  Serial.println("MediTrust Smart Band Ready!");
}

// Nonblocking button debounce: servicing the optical FIFO must not pause for 500 ms.
void handleButton(uint32_t now) {
  static int lastRaw = HIGH;
  static int stable = HIGH;
  static uint32_t rawChanged = 0;
  static bool holdHandled = false;
  const int raw = digitalRead(SOS_BUTTON_PIN);
  if (raw != lastRaw) {
    lastRaw = raw;
    rawChanged = now;
  }
  if (raw != stable && now - rawChanged >= 30) {
    stable = raw;
    if (stable == LOW) {
      buttonPressed = true;
      buttonPressStart = now;
      holdHandled = currentState != STATE_IDLE;
      if (currentState == STATE_SOS_PENDING || currentState == STATE_SOS_ACTIVE) cancelSOS();
    } else {
      buttonPressed = false;
      holdHandled = false;
    }
  }
  if (buttonPressed && !holdHandled && currentState == STATE_IDLE &&
      now - buttonPressStart >= MANUAL_SOS_HOLD_MS) {
    holdHandled = true;
    triggerSOSPENDING("MANUAL_BUTTON");
  }
}

void handleSerialCommands() {
  static char command[20];
  static uint8_t length = 0;
  while (Serial.available()) {
    const char ch = Serial.read();
    if (ch == '\r' || ch == '\n') {
      if (!length) continue;
      command[length] = '\0';
      if (strcmp(command, "VIBTEST") == 0 && currentState == STATE_IDLE) {
        vibrationTestActive = true;
        vibrationTestStarted = millis();
        Serial.println("[VIB] GPIO5 HIGH for 1 second; no SOS will be sent");
      } else {
        Serial.println("Command: VIBTEST (only while idle)");
      }
      length = 0;
    } else if (length < sizeof(command) - 1) {
      command[length++] = ch;
    }
  }
}

void updateVibration(uint32_t now) {
  bool motorOn = false;
  if (currentState == STATE_SOS_PENDING) {
    motorOn = vibrationPulseOn(now, sosPendingStartTime);
  } else if (vibrationTestActive) {
    if (now - vibrationTestStarted < 1000) motorOn = true;
    else {
      vibrationTestActive = false;
      Serial.println("[VIB] test complete; GPIO5 LOW");
    }
  }
  digitalWrite(VIB_MOTOR_PIN, motorOn ? HIGH : LOW);
}

// ==================== الحلقة الرئيسية (Loop) ====================
void loop() {
  unsigned long now = millis();

  optical.poll();
  handleSerialCommands();
  handleButton(millis());

  // 2. قراءة حساس الحركة MPU-6050 واكتشاف السقوط (Rule A2)
  static sensors_event_t a{}, g{}, temp{};
  bool newMotion = false;
  if (motionReady && now - lastMotionRead >= 20) {
    lastMotionRead = now;
    newMotion = mpu.getEvent(&a, &g, &temp);
  }
  
  // حساب محصلة التسارع بوحدة g (1g = 9.81 m/s^2)
  float totalAccelG = sqrt(a.acceleration.x * a.acceleration.x +
                           a.acceleration.y * a.acceleration.y +
                           a.acceleration.z * a.acceleration.z) / 9.81;

  if (currentState == STATE_IDLE && newMotion) {
    if (fallStage == FALL_NORMAL) {
      // المرحلة 1: سقوط حر (أقل من 0.5g)
      if (totalAccelG < 0.5) {
        fallStage = FALL_FREEFALL_DETECTED;
        fallStageTime = now;
        preFallZ = a.acceleration.z;
      }
    } 
    else if (fallStage == FALL_FREEFALL_DETECTED) {
      // المرحلة 2: ارتطام بالأرض (أكبر من 2.5g) خلال ثانية واحدة
      if (totalAccelG > 2.5 && (now - fallStageTime < 1000)) {
        fallStage = FALL_IMPACT_DETECTED;
        fallStageTime = now;
      } else if (now - fallStageTime >= 1000) {
        fallStage = FALL_NORMAL; // لم يحدث ارتطام
      }
    } 
    else if (fallStage == FALL_IMPACT_DETECTED) {
      // المرحلة 3: فحص الثبات بعد السقوط لمدة 2.5 ثانية (لتمييز القفز والجري)
      if (now - fallStageTime >= 2500) {
        // إذا استقرت الحركة حول 1g (سكون بعد السقوط) وتغيرت زاوية الجسم
        if (totalAccelG > 0.85 && totalAccelG < 1.15 && abs(a.acceleration.z - preFallZ) > 4.0) {
          triggerSOSPENDING("FALL_DETECTED");
        }
        fallStage = FALL_NORMAL;
      } else if (totalAccelG > 1.8) {
        // الشخص يقفز أو يجري بعد الهبوط -> إلغاء السقوط فوراً
        fallStage = FALL_NORMAL;
      }
    }
  }

  // 3. قراءة حساس النبض MAX30102 وفحص ارتداء السوار (Rule A3 & A4)
  optical.poll();
  isOnWrist = optical.readings.contact();
  bool lowHeartRate = optical.readings.heartRateValid() && optical.readings.heartRate() < 40;
  bool lowOxygen = optical.readings.oxygenValid() && optical.readings.oxygen() < 85;
  bool isMovingHard = !motionReady || totalAccelG > 1.4 || totalAccelG < 0.7;
  now = millis();
  if (isOnWrist && !isMovingHard && (lowHeartRate || lowOxygen)) {
    if (abnormalVitalsStart == 0) abnormalVitalsStart = now;
    if (now - abnormalVitalsStart >= VITALS_BREACH_MS) {
      triggerSOSPENDING(lowHeartRate ? "LOW_HR_ALERT" : "LOW_SPO2_ALERT");
    }
  } else {
    abnormalVitalsStart = 0;
  }

  // 4. إدارة عداد الـ 20 ثانية والاهتزاز في حالة SOS_PENDING
  // Read the clock AFTER any trigger: an older loop timestamp can underflow
  // against sosPendingStartTime and incorrectly skip the cancellation window.
  now = millis();
  if (currentState == STATE_SOS_PENDING && now - sosPendingStartTime >= CANCEL_WINDOW_MS) {
    dispatchSOSActive();
  }
  updateVibration(millis());

  // 5. تحديث شاشة OLED كل 250 مللي ثانية
  if (now - lastDisplayUpdate >= 250) {
    lastDisplayUpdate = now;
    optical.poll();
    updateOLED(millis());
    optical.poll();
  }

  // 6. إرسال القراءات عبر البلوتوث BLE كل ثانية
  if (deviceConnected && (now - lastBleNotify >= 1000)) {
    lastBleNotify = now;
    String payload = "{\"hr\":" + (optical.readings.heartRateValid() ? String(optical.readings.heartRate()) : String("null")) +
                     ",\"spo2\":" + (optical.readings.oxygenValid() ? String(optical.readings.oxygen()) : String("null")) +
                     ",\"worn\":" + String(isOnWrist ? "true" : "false") +
                     ",\"state\":\"" + String(currentState) + "\"}";
    pVitalsChar->setValue(payload.c_str());
    pVitalsChar->notify();
  }

  now = millis();
  if (now - lastOpticalLog >= 2000) {
    optical.poll();
    const uint32_t rate = (optical.sampleCount - previousSampleCount) * 1000U / (now - lastOpticalLog);
    previousSampleCount = optical.sampleCount;
    lastOpticalLog = now;
    Serial.printf("[OPT] sps=%lu IR=%lu RED=%lu contact=%u samples=%u HR=%d valid=%u O2=%d valid=%u q=%.2f r=%.2f dropped=%lu\n",
      (unsigned long)rate, (unsigned long)optical.lastIR, (unsigned long)optical.lastRed,
      optical.readings.contact(), optical.readings.samples(), optical.readings.heartRate(),
      optical.readings.heartRateValid(), optical.readings.oxygen(), optical.readings.oxygenValid(),
      optical.readings.quality().periodicity, optical.readings.quality().channelCorrelation,
      (unsigned long)optical.droppedSamples);
    optical.poll();
  }
}

// ==================== رسم واجهة الشاشة OLED باحترافية ====================
void updateOLED(unsigned long now) {
  display.clearDisplay();
  
  if (currentState == STATE_IDLE) {
    // الشريط العلوي
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.print("MediTrust");
    display.setCursor(85, 0);
    display.print(deviceConnected ? "BLE:ON" : "BLE:--");
    display.drawLine(0, 10, 128, 10, SSD1306_WHITE);

    if (!isOnWrist) {
      display.setTextSize(1);
      display.setCursor(18, 28);
      display.println("Band Off-Wrist");
      display.setCursor(12, 42);
      display.println("Place finger/wrist");
    } else {
      display.setCursor(0, 18);
      if (optical.readings.heartRateValid()) {
        display.setTextSize(2);
        display.print("HR: "); display.print(optical.readings.heartRate());
        display.setTextSize(1); display.print(" bpm");
      } else {
        display.setTextSize(1);
        display.print("HR: Measuring...");
      }

      display.setCursor(0, 42);
      if (optical.readings.oxygenValid()) {
        display.setTextSize(2);
        display.print("O2: "); display.print(optical.readings.oxygen());
        display.setTextSize(1); display.print(" %");
      } else {
        display.setTextSize(1);
        display.print("O2: Measuring...");
      }
    }
  } 
  else if (currentState == STATE_SOS_PENDING) {
    uint32_t elapsed = now - sosPendingStartTime;
    int secLeft = elapsed < CANCEL_WINDOW_MS ? (CANCEL_WINDOW_MS - elapsed + 999) / 1000 : 0;
    display.setTextSize(1);
    display.setCursor(15, 0);
    display.println("!! SOS PENDING !!");
    display.setCursor(10, 12);
    display.println(sosTriggerReason);
    
    display.setTextSize(3);
    display.setCursor(45, 26);
    display.print(secLeft);
    display.setTextSize(1);
    display.print("s");
    
    display.setCursor(10, 54);
    display.println("Press BTN to Cancel");
  } 
  else if (currentState == STATE_SOS_ACTIVE) {
    display.fillRect(0, 0, 128, 14, SSD1306_WHITE);
    display.setTextColor(SSD1306_BLACK);
    display.setTextSize(1);
    display.setCursor(18, 3);
    display.println("SOS ACTIVE");
    
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(5, 24);
    display.println(deviceConnected ? "BLE link connected" : "No phone connected");
    display.setCursor(5, 38);
    display.println("Trigger: " + sosTriggerReason);
    display.setCursor(5, 54);
    display.println("Press BTN to Reset");
  }
  
  display.display();
}
