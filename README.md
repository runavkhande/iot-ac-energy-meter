# IoT Based AC Energy Meter

A collaborative four-person Mechatronics Engineering group project that measures AC voltage, current, power, power factor and energy, estimates cost, and sends readings to a Blynk dashboard. The report describes an ESP32-based build with an LCD/HMI display and a relay.

## Contents

- `src/iot_ac_energy_meter_extracted.ino` — corrected and organized ESP32 source based on the code in the supplied project report.
- `assets/` — selected report images and two additional project photos: the dashboard with the prototype, and a close-up of the meter hardware. The Terna logo duplicates and the serial-monitor text screenshot were removed.

## Hardware and software mentioned

ESP32, EmonLib, EEPROM, Wi-Fi, Blynk, a DWIN serial HMI, and a relay. The report also discusses current and voltage sensing.

This project was completed collaboratively by a group of four. Individual contributor names were not provided, so they are not listed here.

## Blynk dashboard pins

The source follows the supplied dashboard photo: V0 = voltage, V1 = current, V2 = power, V3 = energy consumption, and V4 = estimated cost.

## Source status

The report's code had missing voltage-display variables and incomplete DWIN relay-frame handling. The source now defines the display packet, parses complete DWIN serial frames, fixes the relay function, and initializes energy timing after sensor warm-up. These repairs are based on the report and common DWIN UART framing; they have not been verified against the physical HMI, relay wiring, or a hardware build. Check the HMI variable addresses, sensor calibration, and board connections for your prototype before use.

The DWIN relay control variable is set to VP `0x0037`, matching the address in the report's code. The voltage value is sent to VP `0x0031`, matching the report's address list. The cost rate is set to `10.0` per kWh; adjust it and the currency label for your location.

## Credentials

No Wi-Fi password or Blynk auth token is included. Replace the `YOUR_...` placeholders locally before running. Never commit real credentials to this public repository.

## Safety

The prototype measures mains AC. Work with mains voltage only with appropriate isolation, enclosures, and qualified supervision.


