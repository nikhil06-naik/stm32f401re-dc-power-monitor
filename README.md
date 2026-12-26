# Intelligent DC Power Supply Monitoring System (STM32F401RE)

**Name:** Nikhil  
**USN:** 1GA25EC095  
**Microcontroller:** STM32F401RE (LQFP64, Internal HSI 16 MHz)  
**Tools:** STM32CubeIDE 1.19.0, Proteus 8 Professional  

## Overview

This project monitors a regulated 12 V DC power supply in real time using an STM32F401RE microcontroller. It measures supply voltage through a 40 kOhm / 10 kOhm (5:1) resistive divider on `PA0` (`ADC1_IN0`) and load current through an `ACS712ELCTR-05B-T` (5 A Hall-effect sensor, `VCC = 5 V`, `2.50 V` zero offset, `185 mV/A`) on `PA1` (`ADC1_IN1`).

The firmware averages 8 ADC samples per channel, calculates electrical power (`P = V * I`), refreshes a 16x2 LCD (`LM016L`, 4-bit mode on `PB0-PB5`) every 500 ms, and drives a red fault LED (`PA8`) and active buzzer (`PA9`) whenever overvoltage (`V > 13.0 V`) or overcurrent (`I > 1.0 A`) is detected.

## Pin Connections

| Signal / Peripheral | STM32F401RE Pin | Connection |
|---|---|---|
| Voltage Divider Output | `PA0` (`ADC1_IN0`) | Midpoint of `R4` (40 kOhm) & `R5` (10 kOhm) |
| Current Sensor Output | `PA1` (`ADC1_IN1`) | `ACS712-5A` `VIOUT` (Pin 7) |
| Fault LED | `PA8` (`GPIO_Output`) | `R1` (220 Ohm) -> `LED-RED` -> `GND` |
| Active Buzzer | `PA9` (`GPIO_Output`) | `BUZZER` (+) -> `GND` |
| 16x2 LCD (`LM016L`) | `PB0-PB3`, `PB4`, `PB5` | `D4-D7`, `RS`, `EN` (`RW` -> `GND`, `VEE` -> `POT-HG`) |

## Folder Structure

```text
.
├── cubeide/
│   ├── dc_power_monitor.ioc       # STM32CubeMX pin & clock setup (HSI 16 MHz, ADC1, GPIO)
│   ├── Core/                      # main.c (ADC + 4-bit LCD + fault logic), headers, startup
│   └── Debug/dc_power_monitor.hex # Compiled firmware image for Proteus
├── proteus/
│   └── dc_power_monitor.pdsprj    # Proteus 8 circuit schematic
└── screenshots/                   # CubeIDE pinout view and 5 Proteus test captures
```

## Observed Simulation Results

| Case | Supply (`V2`) | Load (`R2`) | Target `I` | Observed LCD Output | Fault LED / Buzzer |
|---|---|---|---|---|---|
| 1 | 12.0 V | 24 Ohm | 0.50 A | `V:12.0V I:0.54A` / `P:6.47W NORMAL` | OFF / OFF |
| 2 | 14.0 V | 28 Ohm | 0.50 A | `V:14.0V I:0.54A` / `P:7.54W OVERVOLT` | ON / ON |
| 3 | 12.0 V | 8 Ohm | 1.50 A | `V:12.0V I:1.62A` / `P:19.4W OVERCURR` | ON / ON |
| 4 | 15.0 V | 10 Ohm | 1.50 A | `V:15.0V I:1.62A` / `P:24.3W BOTH FLT` | ON / ON |
| 5 | 10.0 V | 50 Ohm | 0.20 A | `V:10.0V I:0.22A` / `P:2.17W NORMAL` | OFF / OFF |

## How to Run in Proteus 8

1. Open `proteus/dc_power_monitor.pdsprj` in Proteus 8 Professional.
2. Double-click `U1` (`STM32F401RE`), set Clock Frequency to `16MHz`, and load `cubeide/Debug/dc_power_monitor.hex`.
3. Press Play and vary `V2` and `R2` to verify Normal, Overvoltage, Overcurrent, and Both-Fault states.
