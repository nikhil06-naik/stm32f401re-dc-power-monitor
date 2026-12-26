# Intelligent DC Power Supply Monitoring System (STM32F401RE)

**Name:** Nikhil  
**USN:** 1GA25EC095  
**Target MCU:** STM32F401RE (LQFP64, Internal HSI 16 MHz)  
**Tools:** STM32CubeIDE 1.19.0, Proteus 8.17 Professional  

## Overview

This project monitors a regulated 12 V DC supply in real time using an STM32F401RE microcontroller. Supply voltage is scaled down with a 5:1 resistive divider (`40 kOhm / 10 kOhm`) into `PA0` (`ADC1_IN0`), and load current is sensed in series with an `ACS712ELCTR-05B-T` (5 A Hall-effect sensor, `VCC = 5 V`, `2.50 V` zero-current offset, `185 mV/A`) into `PA1` (`ADC1_IN1`).

Every 500 ms the firmware averages 8 software-triggered 12-bit ADC samples per channel, calculates electrical power (`P = V * I`), updates a 16x2 LCD (`LM016L` in 4-bit mode), and drives a red LED (`PA8`) and active buzzer (`PA9`) whenever overvoltage (`V > 13.0 V`) or overcurrent (`I > 1.0 A`) occurs.

![Proteus simulation running in normal 12 V, 0.50 A state](screenshots/test1_normal_12V_0.5A.png)

## Components (BOM)

| Ref | Proteus Part / Component | Value / Setting | Role |
|---|---|---|---|
| `U1` | `STM32F401RE` | LQFP64, internal HSI 16 MHz | ADC sampling, fault detection, LCD control |
| `U2` | `ACS712ELCTR-05B-T` | 5 A Hall-effect sensor, `VCC = 5 V` | In-series load current sensing |
| `LCD1` | `LM016L` | 16x2 alphanumeric LCD (4-bit mode) | Live V, I, P, and fault status display |
| `RV1` | `POT-HG` | `1 kOhm` (set to 50%) | LCD contrast voltage on `VEE` |
| `R4`, `R5` | `RES` | `40 kOhm`, `10 kOhm` | 5:1 voltage divider (`0-16.5 V` -> `0-3.3 V`) |
| `R2` | `RES` | `24 Ohm` nominal (`8-50 Ohm` in tests) | Variable test load (`R = V / I`) |
| `R1` | `RES` | `220 Ohm` | Current-limiting resistor for fault LED |
| `D1` | `LED-RED` | Standard red LED | Visual fault indicator |
| `BUZ1` | `BUZZER` | Active buzzer, `Operating Voltage = 2 V` | Audible fault indicator |
| `V2` | `VSOURCE` | `12 V` DC (`10-15 V` in tests) | DC power supply under test |
| `V1` | `VSOURCE` | `5 V` DC | Power supply for `ACS712` |
| `V3` | `VSOURCE` | `3.3 V` DC | Reference & reset rail for `STM32F401RE` |

## Circuit Wiring & Pinout

### STM32F401RE Base Supply Pins (`U1`)

| MCU Pin | Pin # | Connection |
|---|---|---|
| `VBAT`, `NRST`, `VREF+` | 1, 7, 13 | `V3 (+3.3 V)` |
| `VSSA/VREF-`, `BOOT0` | 12, 60 | `GND` (`V3 -`) |
| `PH0`, `PH1`, `VCAP_1` | 5, 6, 30 | Unconnected (internal HSI clock used) |

### Sensor, LCD & Alert Connections

| Subsystem | STM32F401RE Pin (LQFP64) | External Connection |
|---|---|---|
| Voltage Divider | `PA0` (Pin 14, `ADC1_IN0`) | Junction of `R4` (`40 kOhm` to `V2+`) and `R5` (`10 kOhm` to `GND`) |
| Current Sensor (`U2`) | `PA1` (Pin 15, `ADC1_IN1`) | `U2 VIOUT` (Pin 7); `IP+` (1,2) -> `V2+`; `IP-` (3,4) -> `R2` -> `GND`; `VCC` (8) -> `V1 (+5 V)`; `GND` (5) -> `GND`; `FILTER` (6) NC |
| Fault LED | `PA8` (Pin 41, `GPIO_Output`) | `R1` (`220 Ohm`) -> `D1` (`LED-RED`) -> `GND` |
| Active Buzzer | `PA9` (Pin 42, `GPIO_Output`) | `BUZ1 (+)` -> `GND` (`Operating Voltage = 2 V`) |
| LCD Data `D4-D7` | `PB0-PB3` (Pins 26, 27, 28, 55) | `LCD1` Pins 11-14 (`D0-D3` NC) |
| LCD Control `RS`, `E` | `PB4` (Pin 56), `PB5` (Pin 57) | `LCD1 RS` (Pin 4), `E` (Pin 6); `RW` (Pin 5) -> `GND` |
| LCD Power & Contrast | — | `VSS` (1) -> `GND`; `VDD` (2) -> `+5 V`; `VEE` (3) -> `RV1` wiper |

| STM32CubeIDE Pinout | Full Proteus 8 Schematic |
|---|---|
| ![STM32CubeIDE Pinout](screenshots/cubeide_pinout.png) | ![Proteus Full Circuit](screenshots/proteus_full_circuit.png) |

## Repository Structure

```text
.
├── .gitignore
├── README.md
├── cubeide/                       # Importable STM32CubeIDE project (dc_power_monitor)
│   ├── .project / .cproject       # Eclipse CDT config (-O ihex enabled in Debug)
│   ├── dc_power_monitor.ioc       # CubeMX config (STM32F401RET6, HSI 16 MHz, SWD, ADC1)
│   ├── Core/                      # main.c (ADC, 4-bit LCD, fault logic), headers, startup
│   └── Debug/dc_power_monitor.hex # Pre-compiled Intel HEX ready for Proteus
├── proteus/
│   └── dc_power_monitor.pdsprj    # Proteus 8.17 schematic
└── screenshots/                   # CubeIDE pinout and all 5 Proteus simulation captures
```

## How to Run

### Option A: Quick Simulation in Proteus 8 (Prebuilt `.hex`)

Use this if you want to run the simulation right away without compiling firmware.

1. Open `proteus/dc_power_monitor.pdsprj` in Proteus 8 Professional (saved in v8.17; if using an older version, rebuild from the wiring table above).
2. Double-click `U1` (`STM32F401RE`), click the folder icon next to **Program File**, and select `cubeide/Debug/dc_power_monitor.hex` from your cloned folder.
   - *Note:* The `.pdsprj` stores the original local workspace path, so repointing `Program File` is required on a new PC. Leave `External Crystal Frequency` at default (`8M`) and `Forced HCLK` at `0` — firmware selects the internal 16 MHz HSI in `SystemClock_Config()`.
3. Press **Play** and vary `V2` (supply voltage) and `R2` (load resistance) to test each case below.

### Option B: Rebuild Firmware from Source in STM32CubeIDE

Only needed if you want to modify thresholds, calibration constants, or LCD formatting in `cubeide/Core/Src/main.c`.

1. In STM32CubeIDE (1.19.0+), click **File -> Open Projects from File System...** and choose the `cubeide/` folder (imports as `dc_power_monitor`).
2. Double-click `dc_power_monitor.ioc` and press **Ctrl+S** (or **Project -> Generate Code** / `Alt+K`) to regenerate the omitted `Drivers/` folder (`STM32Cube FW_F4 V1.28.3` HAL + CMSIS). All custom firmware is inside `USER CODE` blocks and is preserved automatically.
3. Make sure the active build configuration is **Debug** (Intel Hex `-O ihex` output is already enabled in Debug; if switching to Release, enable it under **Project -> Properties -> C/C++ Build -> Settings -> MCU/MPU Post build outputs -> Convert to Intel Hex file**).
4. Press **Ctrl+B** to compile and update `cubeide/Debug/dc_power_monitor.hex`.

## Verification Results

Fault rules: **Overvoltage** when `V > 13.0 V`, **Overcurrent** when `I > 1.0 A`.

| Case | Supply (`V2`) | Load (`R2`) | Target `I` | Expected State | Observed LCD Output | LED (`PA8`) / Buzzer (`PA9`) |
|---|---|---|---|---|---|---|
| 1 | 12.0 V | 24 Ohm | 0.50 A | Normal | `V:12.0V I:0.54A` / `P:6.47W NORMAL` | OFF / OFF |
| 2 | 14.0 V | 28 Ohm | 0.50 A | Overvoltage | `V:14.0V I:0.54A` / `P:7.54W OVERVOLT` | ON / ON |
| 3 | 12.0 V | 8 Ohm | 1.50 A | Overcurrent | `V:12.0V I:1.62A` / `P:19.4W OVERCURR` | ON / ON |
| 4 | 15.0 V | 10 Ohm | 1.50 A | Both Faults | `V:15.0V I:1.62A` / `P:24.3W BOTH FLT` | ON / ON |
| 5 | 10.0 V | 50 Ohm | 0.20 A | Normal | `V:10.0V I:0.22A` / `P:2.17W NORMAL` | OFF / OFF |

| Test 2: Overvoltage (`14 V, 28 Ohm`) | Test 3: Overcurrent (`12 V, 8 Ohm`) |
|---|---|
| ![Test 2 Overvoltage](screenshots/test2_overvoltage_14V_0.5A.png) | ![Test 3 Overcurrent](screenshots/test3_overcurrent_12V_1.5A.png) |

| Test 4: Both Faults (`15 V, 10 Ohm`) | Test 5: Low-Load Normal (`10 V, 50 Ohm`) |
|---|---|
| ![Test 4 Both Faults](screenshots/test4_both_faults_15V_1.5A.png) | ![Test 5 Normal](screenshots/test5_normal_10V_0.2A.png) |

## Troubleshooting

- **"Program File not found" when pressing Play in Proteus:** Double-click `U1` and browse **Program File** to `cubeide/Debug/dc_power_monitor.hex` inside your cloned directory.
- **`fatal error: stm32f4xx_hal.h: No such file or directory` in CubeIDE:** `Drivers/` is excluded by `.gitignore` to keep the repo small. Open `dc_power_monitor.ioc` and run **Generate Code** (`Alt+K`) before building.
- **Current reads ~8% higher than `V / R` (e.g. `0.54 A` at `0.50 A`):** Proteus's `ACS712ELCTR-05B-T` SPICE model simulates roughly `200 mV/A` sensitivity, while `main.c` uses the Allegro datasheet value `0.185f` (`185 mV/A`). Change `MONITOR_CURRENT_SENS_V_PER_A` to `0.200f` if you want exact SPICE-model matching in simulation.
- **Buzzer does not sound or LCD stays blank when wiring from scratch:** Set `BUZ1` **Operating Voltage** to `2 V` (default `12 V` will not trigger from a 3.3 V GPIO), tie `LCD1 RW` to `GND`, and verify `VBAT`/`NRST`/`VREF+` are at `3.3 V` with `BOOT0` tied to `GND`.
