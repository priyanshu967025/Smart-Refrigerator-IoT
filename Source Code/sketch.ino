/*
 * ═══════════════════════════════════════════════════════════════
 *  SMART REFRIGERATOR MONITORING SYSTEM
 *  IoT Project — Cloud Integrated
 *  ESP32 + DHT22 + LDR + Gas Sensor + LCD + Buzzer + LEDs
 *  Cloud: ThingSpeak (HTTP GET)
 * ═══════════════════════════════════════════════════════════════
 *  Pins:
 *    DHT22  → GPIO 15   | LDR    → GPIO 34
 *    Gas    → GPIO 35   | Buzzer → GPIO 27
 *    Green  → GPIO 26   | Yellow → GPIO 25  | Red → GPIO 23
 *    LCD I2C: SDA=21, SCL=22
 * ═══════════════════════════════════════════════════════════════
 */

#include <WiFi.h>
#include <HTTPClient.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include "DHTesp.h"

// ── WiFi ──
const char* ssid     = "Wokwi-GUEST";
const char* password = "";

// ── ThingSpeak ──
const char* TS_HOST    = "http://api.thingspeak.com/update";
const char* TS_API_KEY = "EAYTZ3HAN6RU10VG";

// ── Pins ──
#define DHT_PIN     15
#define LDR_PIN     34
#define GAS_PIN     35
#define BUZZER_PIN  27
#define LED_GREEN   26
#define LED_YELLOW  25
#define LED_RED     23

// ── Thresholds ──
#define TEMP_WARNING   8.0
#define TEMP_CRITICAL  12.0
#define HUM_HIGH       85.0
#define DOOR_THRESH    2000
#define DOOR_TIMEOUT   30000
#define GAS_WARNING    2000
#define GAS_CRITICAL   3200

// ── ThingSpeak interval: 15s minimum on free plan ──
#define TS_INTERVAL  15000

// ── Simulation Mode: auto-cycles values so ThingSpeak shows dynamic charts ──
#define SIMULATION_MODE true

// ── Objects ──
LiquidCrystal_I2C lcd(0x27, 16, 2);
DHTesp dht;

// ── Sensor Values ──
float temperature  = 0.0;
float humidity     = 0.0;
int   ldrValue     = 0;
int   gasValue     = 0;
bool  doorOpen     = false;
unsigned long doorOpenTime    = 0;
bool  doorAlertActive = false;

// ── System State ──
String systemStatus = "NORMAL";
int alertLevel = 0;   // 0=normal 1=warning 2=critical
String prevStatus = "";

// ── Timers ──
unsigned long lastSensorRead  = 0;
unsigned long lastLCDUpdate   = 0;
unsigned long lastBuzzerToggle = 0;
unsigned long lastTSUpdate    = 0;
bool buzzerState = false;
int  lcdPage     = 0;
int  uploadCount = 0;
bool wifiConnected = false;

// ── LCD Custom Chars ──
byte thermChar[] = { 0x04,0x0A,0x0A,0x0A,0x0E,0x1F,0x1F,0x0E };
byte dropChar[]  = { 0x04,0x04,0x0A,0x0A,0x11,0x11,0x11,0x0E };
byte doorChar[]  = { 0x1F,0x11,0x11,0x11,0x11,0x11,0x11,0x1F };
byte warnChar[]  = { 0x04,0x04,0x0E,0x0E,0x1F,0x1F,0x04,0x04 };

// ── Forward Declarations ──
void readSensors();
void simulateSensors();
void evaluateStatus();
void updateLEDs();
void handleBuzzer(unsigned long now);
void updateLCD();
void printSerial();
void sendToThingSpeak();

// ═══════════════════════════════════════════════════
// SETUP
// ═══════════════════════════════════════════════════
void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("[BOOT] Smart Refrigerator Monitor starting...");

  // Pins
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_GREEN,  OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);
  pinMode(LED_RED,    OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);
  digitalWrite(LED_GREEN,  LOW);
  digitalWrite(LED_YELLOW, LOW);
  digitalWrite(LED_RED,    LOW);

  // DHT22
  dht.setup(DHT_PIN, DHTesp::DHT22);
  Serial.println("[INIT] DHT22 ready on GPIO 15");

  // I2C + LCD
  Wire.begin(21, 22);
  lcd.init();
  lcd.backlight();
  lcd.createChar(0, thermChar);
  lcd.createChar(1, dropChar);
  lcd.createChar(2, doorChar);
  lcd.createChar(3, warnChar);
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("Smart Fridge IoT");
  lcd.setCursor(0, 1); lcd.print("  Booting...    ");
  Serial.println("[INIT] LCD ready");

  // WiFi
  Serial.print("[WiFi] Connecting to Wokwi-GUEST");
  WiFi.begin(ssid, password);
  int tries = 0;
  while (WiFi.status() != WL_CONNECTED && tries < 20) {
    delay(500); Serial.print("."); tries++;
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    wifiConnected = true;
    Serial.print("[WiFi] Connected! IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("[WiFi] FAILED — offline mode");
  }

  // LED startup test
  digitalWrite(LED_GREEN,  HIGH); delay(300);
  digitalWrite(LED_YELLOW, HIGH); delay(300);
  digitalWrite(LED_RED,    HIGH); delay(300);
  digitalWrite(LED_GREEN,  LOW);
  digitalWrite(LED_YELLOW, LOW);
  digitalWrite(LED_RED,    LOW);

  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("System Ready!");
  lcd.setCursor(0, 1);
  lcd.print(wifiConnected ? "WiFi: Connected " : "WiFi: OFFLINE   ");
  delay(1500);

  Serial.println("[INIT] System running. Monitoring active.");
  Serial.println("--------------------------------------------");
}

// ═══════════════════════════════════════════════════
// MAIN LOOP
// ═══════════════════════════════════════════════════
void loop() {
  unsigned long now = millis();

  // Sensors every 2s
  if (now - lastSensorRead >= 2000) {
    lastSensorRead = now;
    readSensors();
    evaluateStatus();
    updateLEDs();
    printSerial();
  }

  // LCD every 3s
  if (now - lastLCDUpdate >= 3000) {
    lastLCDUpdate = now;
    updateLCD();
    lcdPage = (lcdPage + 1) % 3;
  }

  // Buzzer
  handleBuzzer(now);

  // ThingSpeak every 15s (free plan minimum)
  if (wifiConnected && (now - lastTSUpdate >= TS_INTERVAL)) {
    lastTSUpdate = now;
    sendToThingSpeak();
  }
}

// ═══════════════════════════════════════════════════
// SIMULATION — auto-cycles all fields through
// Normal → Warning → Critical → Door Alert (30s each)
// ═══════════════════════════════════════════════════
void simulateSensors() {
  unsigned long t   = millis() / 1000;
  int   phase       = (t / 30) % 4;
  float p           = (t % 30) / 30.0;   // 0.0 → 1.0 within phase

  switch (phase) {
    case 0:  // NORMAL — fridge cold & stable
      temperature = 2.0  + p * 2.0;
      humidity    = 55.0 + p * 5.0;
      gasValue    = 200  + (int)(p * 300);
      ldrValue    = 100;
      doorOpen    = false;
      doorAlertActive = false;
      break;

    case 1:  // WARNING — temp rising, humidity high
      temperature = 6.0  + p * 4.0;
      humidity    = 75.0 + p * 12.0;
      gasValue    = 1500 + (int)(p * 700);
      ldrValue    = 100;
      doorOpen    = false;
      doorAlertActive = false;
      break;

    case 2:  // CRITICAL — high temp + gas leak
      temperature = 12.5 + p * 3.0;
      humidity    = 88.0 + p * 5.0;
      gasValue    = 3300 + (int)(p * 700);
      ldrValue    = 100;
      doorOpen    = false;
      doorAlertActive = false;
      break;

    case 3:  // DOOR OPEN ALERT
      temperature = 8.0  + p * 2.0;
      humidity    = 65.0 + p * 8.0;
      gasValue    = 400  + (int)(p * 200);
      ldrValue    = 3000;
      doorOpen    = true;
      if (!doorAlertActive) {
        doorOpenTime    = millis() - 31000;
        doorAlertActive = true;
      }
      break;
  }
}

// ═══════════════════════════════════════════════════
// SENSOR READING
// ═══════════════════════════════════════════════════
void readSensors() {
#if SIMULATION_MODE
  simulateSensors();
  return;
#endif

  // Real hardware reads
  TempAndHumidity data = dht.getTempAndHumidity();
  if (!isnan(data.temperature) && !isnan(data.humidity)) {
    temperature = data.temperature;
    humidity    = data.humidity;
  }
  ldrValue = analogRead(LDR_PIN);
  bool wasDoorOpen = doorOpen;
  doorOpen = (ldrValue > DOOR_THRESH);
  if (doorOpen && !wasDoorOpen) {
    doorOpenTime    = millis();
    doorAlertActive = false;
  } else if (!doorOpen && wasDoorOpen) {
    doorAlertActive = false;
  }
  if (doorOpen && !doorAlertActive && (millis() - doorOpenTime > DOOR_TIMEOUT)) {
    doorAlertActive = true;
  }
  gasValue = analogRead(GAS_PIN);
}

// ═══════════════════════════════════════════════════
// STATUS EVALUATION
// ═══════════════════════════════════════════════════
void evaluateStatus() {
  prevStatus = systemStatus;
  alertLevel = 0;

  if (temperature > TEMP_CRITICAL)      { systemStatus = "CRITICAL:HI-TEMP"; alertLevel = 2; }
  else if (temperature > TEMP_WARNING)  { systemStatus = "WARN: HIGH TEMP";  alertLevel = max(alertLevel, 1); }

  if (humidity > HUM_HIGH && alertLevel < 2) {
    systemStatus = "WARN: HUMIDITY";
    alertLevel   = max(alertLevel, 1);
  }

  if (doorAlertActive && alertLevel < 2) {
    systemStatus = "WARN: DOOR OPEN";
    alertLevel   = max(alertLevel, 1);
  }

  if (gasValue > GAS_CRITICAL)          { systemStatus = "CRITICAL:GAS LK"; alertLevel = 2; }
  else if (gasValue > GAS_WARNING && alertLevel < 1) {
    systemStatus = "WARN: GAS LEVEL";
    alertLevel   = 1;
  }

  if (alertLevel == 0) systemStatus = "NORMAL";

  if (systemStatus != prevStatus) {
    Serial.print("[STATUS] "); Serial.print(prevStatus);
    Serial.print(" -> "); Serial.println(systemStatus);
  }
}

// ═══════════════════════════════════════════════════
// LED INDICATORS
// ═══════════════════════════════════════════════════
void updateLEDs() {
  digitalWrite(LED_GREEN,  alertLevel == 0 ? HIGH : LOW);
  digitalWrite(LED_YELLOW, alertLevel == 1 ? HIGH : LOW);
  digitalWrite(LED_RED,    alertLevel == 2 ? HIGH : LOW);
}

// ═══════════════════════════════════════════════════
// BUZZER (passive — needs tone())
// ═══════════════════════════════════════════════════
void handleBuzzer(unsigned long now) {
  if (alertLevel == 2) {
    if (now - lastBuzzerToggle >= 200) {
      lastBuzzerToggle = now;
      buzzerState = !buzzerState;
      if (buzzerState) tone(BUZZER_PIN, 1000);
      else             noTone(BUZZER_PIN);
    }
  } else if (alertLevel == 1) {
    if (now - lastBuzzerToggle >= 800) {
      lastBuzzerToggle = now;
      buzzerState = !buzzerState;
      if (buzzerState) tone(BUZZER_PIN, 600);
      else             noTone(BUZZER_PIN);
    }
  } else {
    if (buzzerState) { buzzerState = false; noTone(BUZZER_PIN); }
  }
}

// ═══════════════════════════════════════════════════
// LCD DISPLAY (3 rotating pages)
// ═══════════════════════════════════════════════════
void updateLCD() {
  lcd.clear();
  switch (lcdPage) {
    case 0:
      lcd.setCursor(0, 0); lcd.write(0);
      lcd.print(" Temp: "); lcd.print(temperature, 1);
      lcd.print((char)223); lcd.print("C");
      lcd.setCursor(0, 1); lcd.write(1);
      lcd.print(" Hum:  "); lcd.print(humidity, 1); lcd.print("%");
      break;
    case 1:
      lcd.setCursor(0, 0); lcd.write(2);
      lcd.print(" Door: "); lcd.print(doorOpen ? "OPEN  " : "CLOSED");
      lcd.setCursor(0, 1);
      lcd.print("Gas: ");
      if      (gasValue > GAS_CRITICAL) lcd.print("DANGER! ");
      else if (gasValue > GAS_WARNING)  lcd.print("WARNING ");
      else                              lcd.print("SAFE    ");
      lcd.print(gasValue);
      break;
    case 2:
      lcd.setCursor(0, 0); lcd.print("Status:");
      lcd.setCursor(0, 1);
      if (alertLevel == 2) { lcd.write(3); lcd.print(" "); }
      lcd.print(systemStatus);
      break;
  }
}

// ═══════════════════════════════════════════════════
// SERIAL MONITOR
// ═══════════════════════════════════════════════════
void printSerial() {
  Serial.println("+---------- Sensor Readings ----------+");
  Serial.print("| Temp:    "); Serial.print(temperature, 1); Serial.print(" C");
  if      (temperature > TEMP_CRITICAL) Serial.print("   [CRITICAL]");
  else if (temperature > TEMP_WARNING)  Serial.print("   [WARNING]");
  else                                  Serial.print("   [Normal]");
  Serial.println();
  Serial.print("| Humidity:"); Serial.print(humidity, 1); Serial.print(" %");
  if (humidity > HUM_HIGH) Serial.print("   [HIGH]");
  Serial.println();
  Serial.print("| Door:    "); Serial.print(doorOpen ? "OPEN" : "CLOSED");
  if (doorAlertActive) Serial.print(" [ALERT]");
  Serial.println();
  Serial.print("| Gas:     "); Serial.print(gasValue);
  if      (gasValue > GAS_CRITICAL) Serial.print("   [GAS LEAK!]");
  else if (gasValue > GAS_WARNING)  Serial.print("   [WARNING]");
  else                              Serial.print("   [Safe]");
  Serial.println();
  Serial.print("| Status:  "); Serial.println(systemStatus);
  Serial.print("| Level:   "); Serial.println(alertLevel == 0 ? "NORMAL" : (alertLevel == 1 ? "WARNING" : "CRITICAL"));
  Serial.println("+-------------------------------------+");
}

// ═══════════════════════════════════════════════════
// THINGSPEAK UPLOAD
// Fields: 1=Temp  2=Humidity  3=Gas  4=Door  5=AlertLevel
// ═══════════════════════════════════════════════════
void sendToThingSpeak() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[TS] WiFi not connected — skipping.");
    return;
  }

  String url = String(TS_HOST);
  url += "?api_key="; url += TS_API_KEY;
  url += "&field1=";  url += String(temperature, 1);
  url += "&field2=";  url += String(humidity, 1);
  url += "&field3=";  url += String(gasValue);
  url += "&field4=";  url += String(doorOpen ? 1 : 0);
  url += "&field5=";  url += String(alertLevel);

  Serial.print("[TS] Uploading... T=");
  Serial.print(temperature, 1);
  Serial.print(" H="); Serial.print(humidity, 1);
  Serial.print(" G="); Serial.print(gasValue);
  Serial.print(" D="); Serial.print(doorOpen ? 1 : 0);
  Serial.print(" A="); Serial.println(alertLevel);

  WiFiClient client;
  HTTPClient http;
  bool ok = http.begin(client, url);
  if (!ok) {
    Serial.println("[TS] http.begin() failed.");
    return;
  }
  http.setTimeout(12000);
  int code = http.GET();

  if (code == 200) {
    String entryID = http.getString();
    uploadCount++;
    Serial.print("[TS] SUCCESS — Entry ID: ");
    Serial.print(entryID);
    Serial.print(" | Total uploads: ");
    Serial.println(uploadCount);
  } else {
    Serial.print("[TS] FAILED — HTTP ");
    Serial.print(code);
    Serial.print(" | ");
    Serial.println(http.errorToString(code));
  }
  http.end();
}
