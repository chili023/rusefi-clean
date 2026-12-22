# PyST ECU Rev 1

rusEFI board configuration for the PyST ECU (own design, STM32F407VGT6, derived from the uaEFI concept; the pinout is **not**
the Hellen MM100 pinout). Hardware repo: https://github.com/chili023/code_pst-ECU
(`Firmware/KONZEPT_FIRMWARE.md`, `Firmware/doku/stecker.md`).

## Pins

`pyst_pins.h`, `connectors/A.yaml` and `connectors/B.yaml` are generated from the PCB netlist, do not edit them by hand:

    python3 Firmware/tools/pins_export.py <this folder>              # in the hardware repo
    python3 Firmware/tools/pins_export.py <this folder> --pruefen    # compare only

`board_configuration.cpp`, `pyst_variants.cpp` and `knock_config.h` use the constants only. `board.mk` needs two literal pins (red LED,
5 V power good), a wrong one there fails the build. Duplicate pins fail the build as well.

* two Molex CMC 32 headers: A (black) = base harness, B (brown) = extension
* 6 injectors (INJ6 on a test point), 6 logic level coil outputs (IGN5/6 on test points), 4 low side with flyback, 2 weak low side
* crank hall 1, cam hall 2, wheel speed hall 3 and wheel 2; discrete VR input on test points
* wheel 2 (PA0) and the discrete VR input (PE0) share EXTI line 0, `validateBoardConfig()` refuses to use both
* battery voltage goes through two dividers (33k/6.8k and 4.7k/4.7k = 11.7), the ignition key only through the first one (5.85)
* outputs are driven low as early as possible, already in the bootloader; unused outputs stay low, unused SPI chip selects high

## Population variants

One firmware for all boards. TunerStudio: Controller -> PyST ECU. The buttons reset all pin assignments to the defaults of the variant,
only while the engine is stopped. Channels without parts are `NONE`.

| | Basis | Zwei | Voll (default) |
|---|---|---|---|
| injectors | 1/2 | 1/2 | 1-6 |
| coils | 1 | 1/2 | 1-6 |
| fuel pump / fan / main relay | LS1 / LS2 / none | LS4 / LS_HOT2 / LS_HOT1 | LS4 / LS_HOT2 / LS_HOT1 |
| GPPWM | none | LS1-LS3 | LS1-LS3 |
| hall / wheel | hall 1 | hall 1-3, wheel 2 | hall 1-3, wheel 2 |
| TPS 2, pedal | none | none | assigned |
| knock | off | on | on |
| lambda | 1 | 1 | 1/2 |
| EGT | 1 | 1/2 | 1/2 |
| cylinders | 1 | 2 | not changed |

EGT3/4, VR2 (MAX9924) and the accelerometer are not populated in any variant. Firing order is set together with the cylinder count
because rusEFI needs both to match, nothing else about the engine is touched.

## Other features

* 2 on-board LSU 4.9 wideband controllers (rusEFI wideband, hardware index 1 and 5), MAX31855 for EGT1/2 on header A
* LPS22HB baro on I2C2, SD card on SPI1, CR2032 on VBAT (engine hour counters in RTC backup registers)
* no electronic throttle on the ECU: a stacked CAN module drives the throttle (J1201)
* ESP32-C3 "PyST-Dash-Bridge" on UART2 (460800 baud TunerStudio protocol), reset by a board command
* from the `uaefi-moto` branch: five persistent engine hour counters, Alpha-N barometric compensation

Firmware ID `pyst-ecu`. Build: `.github/workflows/build-pyst-ecu.yaml`.
Unit tests with the real board files: `unit_tests/tests/boards/test_pyst_ecu.cpp`.
