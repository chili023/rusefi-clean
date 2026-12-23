# PyST ECU Rev 1

rusEFI board configuration for the PyST ECU (own design, STM32F407VGT6, derived from the uaEFI concept; the pinout is **not**
the Hellen MM100 pinout). Hardware repo: https://github.com/chili023/code_pst-ECU
(`Firmware/KONZEPT_FIRMWARE.md`, `Firmware/doku/stecker.md`).

## Pins

`pyst_pins.h`, `connectors/A.yaml` and `connectors/B.yaml` are generated from the PCB netlist, do not edit them by hand:

    python3 Firmware/tools/pins_export.py <this folder>              # in the hardware repo
    python3 Firmware/tools/pins_export.py <this folder> --pruefen    # compare only

`board_configuration.cpp`, `pyst_variants.cpp` and `knock_config.h` use the constants only. `board.mk` needs one literal pin (red LED),
a wrong one there fails the build. Duplicate pins fail the build as well.

* two Molex CMC 32 headers: A (black) = base harness, B (brown) = extension
* 6 injectors (INJ6 on a test point), 6 logic level coil outputs (IGN5/6 on test points), 4 low side with flyback, 2 weak low side
* crank hall 1, cam hall 2, wheel speed hall 3 and wheel 2, VR1 (MAX9924) on B12/B16
* TPS 2 (B15) and pedal (B11) are free analog inputs, see `PYST_VOLL_ASSIGNS_TPS2_AND_PEDAL` in `pyst_variants.h`
* wheel 2 (PA0) and the discrete VR input (PE0) share EXTI line 0, `validateBoardConfig()` refuses to use both;
  VR1 (PE1) has line 1 for itself
* battery voltage goes through two dividers (33k/6.8k and 4.7k/4.7k = 11.7), the ignition key only through the first one (5.85)
* no monitoring of the 5 V sensor supply: the TLS115B0 has no power good output, see `board.mk`. A short
  circuit pulls TPS and MAP to 0 V; rusEFI reports that as TPS fault if the closed throttle voltage is above a tenth of the open one
* outputs are driven low as early as possible, already in the bootloader; unused outputs stay low, unused SPI chip selects high
* the discrete VR input (VR2: test points TP9/TP10, PE0, threshold PWM PD14) is not populated in any variant and TunerStudio does not
  offer it. PE0 gets an internal pull-down while it is not used and turns out to be open, there is no PWM on PD14

## Population variants

One firmware for all boards. TunerStudio: Controller -> PyST ECU. The buttons reset all pin assignments to the defaults of the variant,
only while the engine is stopped. Channels without parts are `NONE`.

| | Eins | Voll (default) |
|---|---|---|
| injectors | 1/2 | 1-6 |
| coils | 1 | 1-6 |
| fuel pump / fan / main relay | LS1 / LS2 / none | LS4 / LS_HOT2 / LS_HOT1 |
| GPPWM | none | LS1-LS3 |
| hall / wheel | hall 1 | hall 1-3, wheel 2 |
| VR1 | not on the board | selectable, not assigned |
| TPS 2, pedal | none | not assigned, free analog inputs |
| knock | off | on |
| lambda | 1 | 1/2 |
| EGT | 1 | 1/2 |
| cylinders | 1 | not changed |

EGT3/4 and the accelerometer are not populated in any variant. Firing order is set together with the cylinder count because rusEFI
needs both to match, nothing else about the engine is touched.

## VR1 (B12 = VR+, B16 = VR-)

TunerStudio shows it as `B12/B16 VR1 (MAX9924)` for crank, cam and speed inputs. The output of the MAX9924 is inverted: it goes low when
the sensor voltage (B12 against B16) rises above the adaptive threshold, a third of the last peak, and goes high when the voltage falls
through zero. Only the zero crossing does not move with the amplitude, so use

* `Primary Edge`, `Secondary Edge` and the cam edge: **Rising** (that is the default)
* the sensor wired so that B12 gets positive when a tooth comes closer: the falling zero crossing is then the middle of the tooth. If the
  timing drifts with rpm, swap B12 and B16, do not switch the edge to Falling
* trigger types which look at one edge only; the low phase has no fixed length

Speed inputs always count the falling edge of the pin, that is the threshold. This is fine for a frequency.

## Adding VR2 (TP9 = VR+, TP10 = VR-)

Populate the parts of the discrete circuit, then select PE0. It shares EXTI line 0 with wheel 2, so this one has to be `NONE`.

* crank: console command `set_trigger_input_pin 0 PE0`, then `writeconfig` and a power cycle. TunerStudio shows `INVALID` for it
* to get it into all lists of TunerStudio, add PE0 as `event_inputs` to `connectors/B.yaml` (`pins_export.py`) and build
* the threshold PWM starts by itself as soon as PE0 is selected as an input. For the curve set `ts_show_vr_threshold_all` in
  `prepend.txt` to true and build, TunerStudio calls it `VR 1 Threshold`

## Switching off

'Eins' has no main relay: the buffer capacitors last one to two milliseconds (calculated, not measured), saving the settings needs about
two seconds. 'Voll' keeps its relay on for a few seconds after the ignition is gone, but does not wait for a settings write. So for both
variants:

* Engine hours are safe: written to the battery backed registers every second. The copy for an empty battery is a small record which is
  appended to flash without erasing anything (0.1 ms). It is written two seconds after the engine has stopped and right after ignition
  on, but never while the engine is started or runs. 'Voll' keeps its relay on until that is done (six seconds at most), 'Eins' writes
  it at the next ignition on. So with an empty battery the last ride is missing at most. A record which was cut off by a voltage drop
  is not valid, the one before is used then
* There is room for about 2700 records, a burn makes room again. If it is full, then the settings are written once to make room
* The settings are never written during the first 10 seconds after ignition on, within 5 seconds after the last trigger event, while
  the starter relay is on or within 10 seconds after ignition off: a write freezes the CPU for two to three seconds
* A burn while the engine is running is postponed until five seconds after it has stopped. Stop the engine with the ignition on and wait
  until TunerStudio shows `Settings saved` instead of `Unsaved changes`, otherwise the change is lost
* Settings are stored twice in separate flash sectors, a power cut during a write leaves the other copy valid
* The last lines of the SD log can be missing

## Other features

* 2 on-board LSU 4.9 wideband controllers (rusEFI wideband, hardware index 1 and 5), MAX31855 for EGT1/2 on header A
* LPS22HB or LPS22HH baro on I2C2, SD card on SPI1, CR2032 on VBAT (engine hour counters in RTC backup registers)
* no electronic throttle on the ECU: a stacked CAN module drives the throttle (J1201)
* ESP32-C3 "PyST-Dash-Bridge" on UART2 (460800 baud TunerStudio protocol), reset by a board command
* from the `uaefi-moto` branch: five persistent engine hour counters, Alpha-N barometric compensation

Firmware ID `pyst-ecu`. Build: `.github/workflows/build-pyst-ecu.yaml`.
Unit tests with the real board files: `unit_tests/tests/boards/test_pyst_ecu.cpp`.
