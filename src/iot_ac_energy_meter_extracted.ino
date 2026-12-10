// IoT AC energy meter: ESP32, EmonLib, Blynk, and a DWIN UART HMI.
// Replace the three credential placeholders before building or running.

#define BLYNK_TEMPLATE_ID "YOUR_BLYNK_TEMPLATE_ID"
#define BLYNK_TEMPLATE_NAME "IoT Energy Meter"
#define BLYNK_PRINT Serial

#include <Arduino.h>
#include "EmonLib.h"
#include <EEPROM.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#include <math.h>

constexpr uint8_t DWIN_RX_PIN = 16;
constexpr uint8_t DWIN_TX_PIN = 17;
constexpr uint8_t RELAY_PIN = 23;
constexpr uint16_t RELAY_CONTROL_VP = 0x0037;
constexpr uint16_t VOLTAGE_VP = 0x0031;
constexpr int EEPROM_KWH_ADDRESS = 0;

// These values are copied from the report and may need calibration for the
// actual sensors and wiring.
constexpr float VOLTAGE_CALIBRATION = 45.5f;
constexpr float CURRENT_CALIBRATION = 0.15f;
constexpr float COST_PER_KWH = 10.0f; // Currency/rate should match your locale.

// Keep real credentials out of this public repository. Add them locally.
char auth[] = "YOUR_BLYNK_AUTH_TOKEN";
char ssid[] = "YOUR_WIFI_SSID";
char pass[] = "YOUR_WIFI_PASSWORD";

HardwareSerial dwin(1);
EnergyMonitor emon;
BlynkTimer timer;

float kWh = 0.0f;
float estimatedCost = 0.0f;
float lastSavedKWh = 0.0f;
unsigned long lastEepromSaveMillis = 0;
constexpr float EEPROM_SAVE_DELTA_KWH = 0.01f;
constexpr unsigned long EEPROM_SAVE_INTERVAL_MS = 60000UL;
unsigned long lastMillis = 0;

// DWIN reply parser; it handles fragmented serial reads and rejects oversized
// frames. A read-variable reply is 5A A5 len 83 VP_H VP_L words data_H data_L.
uint8_t dwinFrame[40];
size_t dwinFrameSize = 0;
size_t dwinExpectedSize = 0;

void handleDwinFrame(const uint8_t *frame, size_t size);
void readDwinSerial();
void setRelay(bool enabled);
void sendEnergyDataToBlynk();
void sendVoltageToDwin(float voltage);
void readKWhFromEEPROM();
void saveKWhToEEPROM();

void setup() {
  Serial.begin(115200);
  pinMode(RELAY_PIN, OUTPUT);
  setRelay(false);

  dwin.begin(115200, SERIAL_8N1, DWIN_RX_PIN, DWIN_TX_PIN);
  EEPROM.begin(sizeof(kWh));
  readKWhFromEEPROM();
  lastSavedKWh = kWh;
  lastEepromSaveMillis = millis();

  emon.voltage(35, VOLTAGE_CALIBRATION, 1.7);
  emon.current(34, CURRENT_CALIBRATION);

  // Allow the measurement library to settle before starting elapsed-time
  // energy integration.
  for (int i = 0; i < 10; ++i) {
    emon.calcVI(20, 2000);
    delay(500);
  }
  lastMillis = millis();

  Blynk.begin(auth, ssid, pass);
  timer.setInterval(5000L, sendEnergyDataToBlynk);
}

void loop() {
  Blynk.run();
  timer.run();
  readDwinSerial();
}

void readDwinSerial() {
  while (dwin.available() > 0) {
    const uint8_t value = static_cast<uint8_t>(dwin.read());

    if (dwinFrameSize == 0) {
      if (value == 0x5A) dwinFrame[dwinFrameSize++] = value;
      continue;
    }
    if (dwinFrameSize == 1 && value != 0xA5) {
      dwinFrameSize = (value == 0x5A) ? 1 : 0;
      if (dwinFrameSize == 1) dwinFrame[0] = 0x5A;
      continue;
    }

    dwinFrame[dwinFrameSize++] = value;
    if (dwinFrameSize == 3) {
      const uint8_t payloadLength = dwinFrame[2];
      if (payloadLength < 1 || payloadLength > sizeof(dwinFrame) - 3) {
        dwinFrameSize = 0;
        dwinExpectedSize = 0;
        continue;
      }
      dwinExpectedSize = static_cast<size_t>(payloadLength) + 3;
    }

    if (dwinExpectedSize != 0 && dwinFrameSize == dwinExpectedSize) {
      handleDwinFrame(dwinFrame, dwinFrameSize);
      dwinFrameSize = 0;
      dwinExpectedSize = 0;
    }
  }
}

void handleDwinFrame(const uint8_t *frame, size_t size) {
  // 5A A5 06 83 VP_H VP_L 02 DATA_H DATA_L
  if (size < 9 || frame[3] != 0x83 || frame[6] < 1) return;

  const uint16_t vp = (static_cast<uint16_t>(frame[4]) << 8) | frame[5];
  if (vp != RELAY_CONTROL_VP) return;

  const uint16_t value = (static_cast<uint16_t>(frame[7]) << 8) | frame[8];
  setRelay(value != 0);
}

void setRelay(bool enabled) {
  digitalWrite(RELAY_PIN, enabled ? HIGH : LOW);
  Serial.println(enabled ? "Relay ON" : "Relay OFF");
}

BLYNK_WRITE(V6) {
  setRelay(param.asInt() != 0);
}

void sendVoltageToDwin(float voltage) {
  // DWIN write-variable packet for one 16-bit value at VP 0x0031.
  const float safeVoltage = (isfinite(voltage) && voltage > 0.0f) ? voltage : 0.0f;
  const uint16_t voltageValue = static_cast<uint16_t>(lroundf(safeVoltage));
  const uint8_t packet[] = {
      0x5A, 0xA5, 0x05, 0x82,
      static_cast<uint8_t>(VOLTAGE_VP >> 8),
      static_cast<uint8_t>(VOLTAGE_VP & 0xFF),
      static_cast<uint8_t>(voltageValue >> 8),
      static_cast<uint8_t>(voltageValue & 0xFF)};
  dwin.write(packet, sizeof(packet));
}

void sendEnergyDataToBlynk() {
  emon.calcVI(20, 2000);
  const unsigned long currentMillis = millis();
  const unsigned long elapsedMillis = currentMillis - lastMillis;
  lastMillis = currentMillis;

  // realPower is watts; divide by 3,600,000 to convert watt-milliseconds to Wh,
  // then by 1,000 to convert Wh to kWh.
  if (isfinite(emon.realPower) && emon.realPower > 0.0f) {
    kWh += emon.realPower * (elapsedMillis / 3600000000.0f);
  }
  estimatedCost = kWh * COST_PER_KWH;

  Serial.printf(
      "Vrms: %.2f V\tIrms: %.4f A\tPower: %.2f W\tPF: %.2f\tkWh: %.5f\tEstimated cost: %.2f\n",
      emon.Vrms, emon.Irms, emon.realPower, emon.powerFactor, kWh, estimatedCost);

  saveKWhIfNeeded();
  sendVoltageToDwin(emon.Vrms);

  Blynk.virtualWrite(V0, emon.Vrms);
  Blynk.virtualWrite(V1, emon.Irms);
  Blynk.virtualWrite(V2, emon.realPower);
  // Match the supplied dashboard screenshot: V3 is energy and V4 is cost.
  Blynk.virtualWrite(V3, kWh);
  Blynk.virtualWrite(V4, estimatedCost);
}

void readKWhFromEEPROM() {
  EEPROM.get(EEPROM_KWH_ADDRESS, kWh);
  if (!isfinite(kWh) || kWh < 0.0f) {
    kWh = 0.0f;
    saveKWhToEEPROM();
  }
}

void saveKWhToEEPROM() {
  EEPROM.put(EEPROM_KWH_ADDRESS, kWh);
  EEPROM.commit();
  lastSavedKWh = kWh;
  lastEepromSaveMillis = millis();
}

// Avoid committing to flash on every cloud update. Save only after a useful
// energy change and at most once per minute to reduce storage wear.
void saveKWhIfNeeded() {
  const unsigned long now = millis();
  const bool intervalElapsed = now - lastEepromSaveMillis >= EEPROM_SAVE_INTERVAL_MS;
  const bool energyDeltaReached = fabsf(kWh - lastSavedKWh) >= EEPROM_SAVE_DELTA_KWH;
  if (intervalElapsed && energyDeltaReached) saveKWhToEEPROM();
}

