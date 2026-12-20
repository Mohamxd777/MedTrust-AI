#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include "MAX30105.h"
#include "heartRate.h"
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

// ==================== تعريف الأرجل لبوردة ESP-32S ====================
#define I2C_SDA         21
#define I2C_SCL         22
#define SOS_BUTTON_PIN  4
#define VIB_MOTOR_PIN   5

// ==================== إعدادات الشاشة OLED ====================
#define SCREEN_WIDTH    128
#define SCREEN_HEIGHT   64
#define OLED_RESET      -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// ==================== الحساسات ====================
MAX30105 particleSensor;
Adafruit_MPU6050 mpu;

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
const byte RATE_SIZE = 4;
byte rates[RATE_SIZE];
byte rateSpot = 0;
long lastBeat = 0;
float beatsPerMinute = 0;
int beatAvg = 75;
int spo2Value = 98;
bool isOnWrist = false;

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
  Serial.println("[EMERGENCY] SOS_ACTIVE DISPATCHED! Reason: " + sosTriggerReason);
  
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

  // بدء ناقل I2C الموحد على أرجل ESP-32S
  Wire.begin(I2C_SDA, I2C_SCL);

  // 1. تهيئة الشاشة OLED
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("SSD1306 allocation failed"));
  }
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(10, 20);
  display.println("MediTrust AI");
  display.setCursor(10, 35);
  display.println("Smart Band Booting...");
  display.display();

  // 2. تهيئة حساس الحركة MPU-6050
  if (!mpu.begin()) {
    Serial.println("MPU6050 not found!");
  } else {
    mpu.setAccelerometerRange(MPU6050_RANGE_8_G);
    mpu.setGyroRange(MPU6050_RANGE_500_DEG);
    mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);
  }

  // 3. تهيئة حساس النبض MAX30102
  if (!particleSensor.begin(Wire, I2C_SPEED_FAST)) {
    Serial.println("MAX30102 not found!");
  } else {
    particleSensor.setup();
    particleSensor.setPulseAmplitudeRed(0x1F);
    particleSensor.setPulseAmplitudeGreen(0);
  }

  // 4. تهيئة البلوتوث BLE
  BLEDevice::init("MediTrust-Band-01");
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
  Serial.println("MediTrust Smart Band Ready!");
}

// ==================== الحلقة الرئيسية (Loop) ====================
void loop() {
  unsigned long now = millis();

  // 1. فحص الزر المادي (طلب طوارئ 3 ثوانٍ أو إلغاء فوري)
  int btnState = digitalRead(SOS_BUTTON_PIN);
  if (btnState == LOW) { // الزر مضغوط
    if (!buttonPressed) {
      buttonPressed = true;
      buttonPressStart = now;
      
      // إذا كنا في عداد الـ 20 ثانية، ضغطة واحدة تلغي الطوارئ فوراً (Rule C1)
      if (currentState == STATE_SOS_PENDING) {
        cancelSOS();
        delay(500); // منع الارتداد
        return;
      }
      // إذا تم إرسال الطوارئ، ضغطة تعيد السوار للوضع الطبيعي للعرض التجريبي
      if (currentState == STATE_SOS_ACTIVE) {
        currentState = STATE_IDLE;
        delay(500);
        return;
      }
    } else if (currentState == STATE_IDLE && (now - buttonPressStart >= MANUAL_SOS_HOLD_MS)) {
      triggerSOSPENDING("MANUAL_BUTTON");
    }
  } else {
    buttonPressed = false;
  }

  // 2. قراءة حساس الحركة MPU-6050 واكتشاف السقوط (Rule A2)
  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);
  
  // حساب محصلة التسارع بوحدة g (1g = 9.81 m/s^2)
  float totalAccelG = sqrt(a.acceleration.x * a.acceleration.x +
                           a.acceleration.y * a.acceleration.y +
                           a.acceleration.z * a.acceleration.z) / 9.81;

  if (currentState == STATE_IDLE) {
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
  long irValue = particleSensor.getIR();
  if (irValue > 50000) {
    isOnWrist = true;
    if (checkForBeat(irValue)) {
      long delta = now - lastBeat;
      lastBeat = now;
      beatsPerMinute = 60 / (delta / 1000.0);
      if (beatsPerMinute < 220 && beatsPerMinute > 30) {
        rates[rateSpot++] = (byte)beatsPerMinute;
        rateSpot %= RATE_SIZE;
        beatAvg = 0;
        for (byte x = 0; x < RATE_SIZE; x++) beatAvg += rates[x];
        beatAvg /= RATE_SIZE;
      }
    }
    // تقدير SpO2 مبسط للعرض الحي
    long redValue = particleSensor.getRed();
    if (redValue > 0 && irValue > 0) {
      float ratio = (float)redValue / (float)irValue;
      spo2Value = constrain((int)(110 - 15 * ratio), 80, 100);
    }

    // فحص استمرار الهبوط الحاد لمدة 30 ثانية (مع استبعاد الحركة العنيفة)
    bool isMovingHard = (totalAccelG > 1.4 || totalAccelG < 0.7);
    if (!isMovingHard && (beatAvg < 40 || spo2Value < 85)) {
      if (abnormalVitalsStart == 0) abnormalVitalsStart = now;
      if (now - abnormalVitalsStart >= VITALS_BREACH_MS) {
        triggerSOSPENDING(beatAvg < 40 ? "LOW_HR_ALERT" : "LOW_SPO2_ALERT");
      }
    } else {
      abnormalVitalsStart = 0;
    }
  } else {
    // السوار غير ملبوس على الجلد (IR Off-Wrist Suppression)
    isOnWrist = false;
    abnormalVitalsStart = 0;
  }

  // 4. إدارة عداد الـ 20 ثانية والاهتزاز في حالة SOS_PENDING
  if (currentState == STATE_SOS_PENDING) {
    unsigned long elapsed = now - sosPendingStartTime;
    if (elapsed >= CANCEL_WINDOW_MS) {
      dispatchSOSActive();
    } else {
      // اهتزاز متقطع (نصف ثانية يعمل ونصف ثانية يتوقف)
      digitalWrite(VIB_MOTOR_PIN, ((elapsed / 500) % 2 == 0) ? HIGH : LOW);
    }
  }

  // 5. تحديث شاشة OLED كل 250 مللي ثانية
  if (now - lastDisplayUpdate >= 250) {
    lastDisplayUpdate = now;
    updateOLED(now);
  }

  // 6. إرسال القراءات عبر البلوتوث BLE كل ثانية
  if (deviceConnected && (now - lastBleNotify >= 1000)) {
    lastBleNotify = now;
    String payload = "{\"hr\":" + String(isOnWrist ? beatAvg : 0) +
                     ",\"spo2\":" + String(isOnWrist ? spo2Value : 0) +
                     ",\"worn\":" + String(isOnWrist ? "true" : "false") +
                     ",\"state\":\"" + String(currentState) + "\"}";
    pVitalsChar->setValue(payload.c_str());
    pVitalsChar->notify();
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
      display.setTextSize(2);
      display.setCursor(0, 18);
      display.print("HR: "); display.print(beatAvg);
      display.setTextSize(1); display.print(" bpm");

      display.setTextSize(2);
      display.setCursor(0, 42);
      display.print("O2: "); display.print(spo2Value);
      display.setTextSize(1); display.print(" %");
    }
  } 
  else if (currentState == STATE_SOS_PENDING) {
    int secLeft = max(0, (int)((CANCEL_WINDOW_MS - (now - sosPendingStartTime)) / 1000));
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
    display.println("SOS SENT + GPS!");
    
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(5, 24);
    display.println("Contacts Alerted.");
    display.setCursor(5, 38);
    display.println("Trigger: " + sosTriggerReason);
    display.setCursor(5, 54);
    display.println("Press BTN to Reset");
  }
  
  display.display();
}
