# IoT Based AC Energy Meter

A Mechatronics Engineering group project that measures AC voltage, current, power, power factor and energy, estimates cost, and sends readings to a Blynk dashboard. The report describes an ESP32-based build with an LCD/HMI display and a relay.

## Contents

- `src/iot_ac_energy_meter_extracted.ino` — code transcribed from the Code section of the supplied project report. Credentials in the report were masked.
- `assets/` — 30 selected images embedded in the supplied Word report. The Terna logo duplicates and the serial-monitor text screenshot were removed; project diagrams, prototype photos, and dashboard visuals remain.

## Hardware and software mentioned

ESP32, EmonLib, EEPROM, Wi-Fi, Blynk, a DWIN serial HMI, and a relay. The report also discusses current and voltage sensing.

## Source status

This is a source extract, not a verified build. The code refers to `HMI_voltage` and `Vrms_int`, which are not defined in the extracted section, and includes a comment indicating continuation from existing variables. The report does not provide enough source context to confirm that it compiles or matches the final prototype. Please supply the original project files or presentation if available.

## Credentials

No Wi-Fi password or Blynk auth token is included. Set credentials locally and do not commit them. The report itself masks these values.

## Safety

The prototype measures mains AC. Work with mains voltage only with appropriate isolation, enclosures, and qualified supervision.

