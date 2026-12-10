#define BLYNK_TEMPLATE_ID "******"
#define BLYNK_TEMPLATE_NAME "IoT Energy Meter"
#define BLYNK_PRINT Serial
#include "EmonLib.h"
#include <EEPROM.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
const byte rxPin = 16; //rx2
const byte txPin = 17; //tx2
HardwareSerial dwin(1);
// Constants for calibration
const float vCalibration = 45.5;
const float currCalibration = 0.15;
// Cost per kWh (you can adjust this)
const float costPerKWh = 10; // Assuming 10 USD per kWh
// Blynk and WiFi credentials
const char auth[] = "******";
const char ssid[] = "******";
const char pass[] = "******";
// Define the relay pin
const int relayPin = 23;
// EnergyMonitor instance
EnergyMonitor emon;
// Timer for regular updates
BlynkTimer timer;
// Variables for energy calculation and cost estimation
float kWh = 0.0;
float estimatedCost = 0.0;
unsigned long lastMillis = millis();
// EEPROM address for kWh variable
const int addrKWh = 0;
/* Adresses of all sensors */
unsigned char Buffer[9];
#define voltage_add   0x31
#define current_add     0x32
#define power_add   0x33
#define powerfactor_add     0x34
#define kwh_add   0x35
#define cost_add     0x36
// Function prototypes
void sendEnergyDataToBlynk();
void readKWhFromEEPROM();
void saveKWhToEEPROM();
void setup() {
  Serial.begin(115200);
  Blynk.begin(auth, ssid, pass);
  //Begin serial communication DWIN
  dwin.begin(115200, SERIAL_8N1, rxPin, txPin);
  // Initialize the relay pin
  pinMode(relayPin, OUTPUT);
  digitalWrite(relayPin, LOW); // Set relay to off initially
  EEPROM.begin(sizeof(kWh)); // Allocate enough bytes for the kWh float value
  readKWhFromEEPROM();
  emon.voltage(35, vCalibration, 1.7); // Voltage: input pin, calibration, phase_shift
  emon.current(34, currCalibration);    // Current: input pin, calibration
  // Pre-calibration cycle
  for (int i = 0; i < 10; i++) { // Run calcVI 10 times to stabilize
    emon.calcVI(20, 2000);
    delay(500);
  }
  timer.setInterval(5000L, sendEnergyDataToBlynk);
}
void loop() {
  Blynk.run();
  timer.run();
  realy_control(); // Check and execute relay commands from HMI
}
// Continue from your existing variables and setup...
void realy_control() {
  if (dwin.available()) {
    for (int i = 0; i <= 8; i++) { // Store the whole frame in the buffer array.
      Buffer[i] = dwin.read();
    }
    if (Buffer[0] == 0X5A) {
      // Example command addresses might need to be adjusted
      switch (Buffer[4]) {
        case 0x37: // Example address for relay control
          if (Buffer[8] == 1) {
            digitalWrite(relayPin, HIGH);
            Serial.println("Relay ON");
          } else {
            digitalWrite(relayPin, LOW);
            Serial.println("Relay OFF");
          }
          break;
        // Add cases for other relays or controls if needed
        default:
          //Serial.println("No valid relay control data.");
          break;
      }
    }
  }
}
// Blynk function to control the relay
BLYNK_WRITE(V6) { // Assuming you use Virtual Pin V6 for the relay control
  int relayState = param.asInt();
  digitalWrite(relayPin, relayState); // Control the relay
}
void sendEnergyDataToBlynk() {
  emon.calcVI(20, 2000); // Calculate all. No.of half wavelengths (crossings), time-out
  // Calculate energy consumed in kWh
  unsigned long currentMillis = millis();
  kWh += emon.realPower * (currentMillis - lastMillis) / 3600000000.0;
  estimatedCost = kWh * costPerKWh;
  lastMillis = currentMillis;
  Serial.printf("Vrms: %.2fV\tIrms: %.4fA\tPower: %.4fW\tPower Factor: %.2f\tkWh: %.5fkWh\tEstimated Cost: $%.2f\n",
                emon.Vrms, emon.Irms, emon.realPower, emon.powerFactor, kWh, estimatedCost);
  saveKWhToEEPROM();
  HMI_voltage[6] = highByte(Vrms_int);
  HMI_voltage[7] = lowByte(Vrms_int);
  dwin.write(HMI_voltage, 8);
  // Update Blynk
  Blynk.virtualWrite(V0, emon.Vrms);
  Blynk.virtualWrite(V1, emon.Irms);
  Blynk.virtualWrite(V2, emon.realPower);
  Blynk.virtualWrite(V3, emon.powerFactor);
  Blynk.virtualWrite(V4, kWh);
  Blynk.virtualWrite(V5, estimatedCost);
}
void readKWhFromEEPROM() {
  EEPROM.get(addrKWh, kWh);
  if (isnan(kWh)) {
    kWh = 0.0;
    saveKWhToEEPROM();
  }
}
 void saveKWhToEEPROM() {
  EEPROM.put(addrKWh, kWh);
  EEPROM.commit();
}
