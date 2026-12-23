/**
 * @file pyst_pins.h
 *
 * MCU pins of the PyST ECU, connector pins in the comments.
 *
 * Generated 2026-12-23 by Firmware/tools/pins_export.py of the hardware repo (code_pst-ECU), do not edit by hand.
 * Source: pad nets of neuaufbau_h95_v2_route8c.kicad_pcb, sha256 4a05920bc6fd.
 */

#pragma once

// injectors: VNLD5090 low side, 4.7k pull-down at the MCU pin
constexpr Gpio PYST_PIN_INJ1 = Gpio::E3; // A6
constexpr Gpio PYST_PIN_INJ2 = Gpio::E2; // A5
constexpr Gpio PYST_PIN_INJ3 = Gpio::E10; // B5
constexpr Gpio PYST_PIN_INJ4 = Gpio::E9; // B6
constexpr Gpio PYST_PIN_INJ5 = Gpio::E8; // B4
constexpr Gpio PYST_PIN_INJ6 = Gpio::C7; // test point

// coils: 5 V logic level via the level shifter U401 (SN74LXC8T245, no bus-hold), 10k pull-down at the MCU pin
constexpr Gpio PYST_PIN_IGN1 = Gpio::C8; // A15
constexpr Gpio PYST_PIN_IGN2 = Gpio::D13; // B13
constexpr Gpio PYST_PIN_IGN3 = Gpio::C6; // B22
constexpr Gpio PYST_PIN_IGN4 = Gpio::D15; // B25
constexpr Gpio PYST_PIN_IGN5 = Gpio::D12; // test point
constexpr Gpio PYST_PIN_IGN6 = Gpio::D11; // test point

// low side outputs with flyback diode (GPPWM), 4.7k pull-down at the MCU pin
constexpr Gpio PYST_PIN_LS1 = Gpio::E5; // A3
constexpr Gpio PYST_PIN_LS2 = Gpio::E4; // A2
constexpr Gpio PYST_PIN_LS3 = Gpio::E13; // B7
constexpr Gpio PYST_PIN_LS4 = Gpio::E12; // B8

// weak low side outputs for relays, no flyback diode
constexpr Gpio PYST_PIN_LS_HOT1 = Gpio::B15; // B24
constexpr Gpio PYST_PIN_LS_HOT2 = Gpio::B14; // B28

// event inputs (EXTI line = pin number, one pin per line)
constexpr Gpio PYST_PIN_HALL1 = Gpio::B13; // A13, crank
constexpr Gpio PYST_PIN_HALL2 = Gpio::E15; // B14, cam
constexpr Gpio PYST_PIN_HALL3 = Gpio::E14; // B10, wheel speed 1
constexpr Gpio PYST_PIN_WHEEL2 = Gpio::A0; // B9, wheel speed 2, shares EXTI0 with VR2
constexpr Gpio PYST_PIN_VR2 = Gpio::E0; // test point, discrete VR input, not populated, no connector pin, shares EXTI0 with WHEEL2
constexpr Gpio PYST_PIN_VR1 = Gpio::E1; // B12/B16, MAX9924, inverted output, only in variant Voll
constexpr Gpio PYST_PIN_BUTTON3 = Gpio::D8; // test point
constexpr Gpio PYST_PIN_FLEX = Gpio::E11; // test point

// SPI3: thermocouples, chip selects with 10k pull-up to the switched 3.3 V
constexpr Gpio PYST_PIN_SPI3_SCK = Gpio::C10;
constexpr Gpio PYST_PIN_SPI3_MISO = Gpio::C11;
constexpr Gpio PYST_PIN_EGT1_CS = Gpio::C13; // A32/A31
constexpr Gpio PYST_PIN_EGT2_CS = Gpio::B9; // A30/A29
constexpr Gpio PYST_PIN_EGT3_CS = Gpio::D2; // test point, not populated
constexpr Gpio PYST_PIN_EGT4_CS = Gpio::A15; // test point, not populated

// SPI1: SD card, accelerometer, expansion header J703
constexpr Gpio PYST_PIN_SPI1_SCK = Gpio::B3;
constexpr Gpio PYST_PIN_SPI1_MISO = Gpio::B4;
constexpr Gpio PYST_PIN_SPI1_MOSI = Gpio::B5;
constexpr Gpio PYST_PIN_SD_CS = Gpio::D10;
constexpr Gpio PYST_PIN_ACC_CS = Gpio::C12; // LIS2DH12, not populated
constexpr Gpio PYST_PIN_EXT_CS = Gpio::A8; // J703 pin 6

// buses
constexpr Gpio PYST_PIN_CAN_TX = Gpio::D1; // A16/A20
constexpr Gpio PYST_PIN_CAN_RX = Gpio::D0; // A16/A20
constexpr Gpio PYST_PIN_I2C_SCL = Gpio::B10; // I2C2, baro LPS22HB or LPS22HH
constexpr Gpio PYST_PIN_I2C_SDA = Gpio::B11; // I2C2, baro LPS22HB or LPS22HH
constexpr Gpio PYST_PIN_UART2_TX = Gpio::D5; // to the ESP32-C3
constexpr Gpio PYST_PIN_UART2_RX = Gpio::D6; // from the ESP32-C3

// housekeeping
constexpr Gpio PYST_PIN_PWR_EN = Gpio::E7; // high = 5 V sensor supply, +5VA, 3.3 V switched and ESP32 on
constexpr Gpio PYST_PIN_PG_5VP = Gpio::B12; // 5 V sensor supply power good, only with TLS115D0: the TLS115B0 has no such output, see board.mk
constexpr Gpio PYST_PIN_ESP_RESET = Gpio::B2; // high = ESP32-C3 held in reset
constexpr Gpio PYST_PIN_VR2_THRESHOLD = Gpio::D14; // PWM
constexpr Gpio PYST_PIN_KNOCK = Gpio::A2; // B21, analog, sampled by ADC3
constexpr Gpio PYST_PIN_LED1 = Gpio::D7; // red, active low, keep LED_CRITICAL_ERROR_BRAIN_PIN in board.mk in sync
constexpr Gpio PYST_PIN_LED2 = Gpio::B7; // green, active low
constexpr Gpio PYST_PIN_LED3 = Gpio::B6; // blue, active low
constexpr Gpio PYST_PIN_LED4 = Gpio::B8; // yellow, active low

// analog inputs, 4.7k/4.7k divider behind the buffer = 2.0 unless noted
constexpr adc_channel_e PYST_ADC_TPS1 = EFI_ADC_11; // A14, PC1
constexpr adc_channel_e PYST_ADC_TPS2 = EFI_ADC_7; // B15, PA7, free analog input or second TPS track
constexpr adc_channel_e PYST_ADC_PPS1 = EFI_ADC_6; // B11, PA6, free analog input or pedal
constexpr adc_channel_e PYST_ADC_PPS2 = EFI_ADC_13; // test point, PC3, analog 4 / pedal, also J1201 pin 10
constexpr adc_channel_e PYST_ADC_MAP = EFI_ADC_9; // A19, PB1, external MAP
constexpr adc_channel_e PYST_ADC_CLT = EFI_ADC_12; // A17, PC2, 4.7k bias
constexpr adc_channel_e PYST_ADC_IAT = EFI_ADC_10; // A28, PC0, 4.7k bias
constexpr adc_channel_e PYST_ADC_AUX1 = EFI_ADC_1; // B27, PA1, analog 1
constexpr adc_channel_e PYST_ADC_AUX2 = EFI_ADC_5; // B26, PA5, analog 2
constexpr adc_channel_e PYST_ADC_AUX3 = EFI_ADC_3; // B23, PA3, analog 5
constexpr adc_channel_e PYST_ADC_BUTTON1 = EFI_ADC_8; // test point, PB0, switch input 1, divider 1.52
constexpr adc_channel_e PYST_ADC_SPARE = EFI_ADC_15; // test point, PC5, spare
constexpr adc_channel_e PYST_ADC_VBATT = EFI_ADC_4; // PA4, +12V through 33k/6.8k, buffer and 4.7k/4.7k: divider 11.7
constexpr adc_channel_e PYST_ADC_IGN_KEY = EFI_ADC_14; // A9, PC4, ignition key through 33k/6.8k, no buffer: divider 5.85

// knock input channel of ADC3 (macro: only defined where the ADC driver headers are available)
#define PYST_KNOCK_ADC_CHANNEL ADC_CHANNEL_IN2

// every MCU pin in use on this board, checked for duplicates at compile time in board_configuration.cpp
constexpr Gpio PYST_ALL_PINS[] = {
	PYST_PIN_INJ1,
	PYST_PIN_INJ2,
	PYST_PIN_INJ3,
	PYST_PIN_INJ4,
	PYST_PIN_INJ5,
	PYST_PIN_INJ6,
	PYST_PIN_IGN1,
	PYST_PIN_IGN2,
	PYST_PIN_IGN3,
	PYST_PIN_IGN4,
	PYST_PIN_IGN5,
	PYST_PIN_IGN6,
	PYST_PIN_LS1,
	PYST_PIN_LS2,
	PYST_PIN_LS3,
	PYST_PIN_LS4,
	PYST_PIN_LS_HOT1,
	PYST_PIN_LS_HOT2,
	PYST_PIN_HALL1,
	PYST_PIN_HALL2,
	PYST_PIN_HALL3,
	PYST_PIN_WHEEL2,
	PYST_PIN_VR2,
	PYST_PIN_VR1,
	PYST_PIN_BUTTON3,
	PYST_PIN_FLEX,
	PYST_PIN_SPI3_SCK,
	PYST_PIN_SPI3_MISO,
	PYST_PIN_EGT1_CS,
	PYST_PIN_EGT2_CS,
	PYST_PIN_EGT3_CS,
	PYST_PIN_EGT4_CS,
	PYST_PIN_SPI1_SCK,
	PYST_PIN_SPI1_MISO,
	PYST_PIN_SPI1_MOSI,
	PYST_PIN_SD_CS,
	PYST_PIN_ACC_CS,
	PYST_PIN_EXT_CS,
	PYST_PIN_CAN_TX,
	PYST_PIN_CAN_RX,
	PYST_PIN_I2C_SCL,
	PYST_PIN_I2C_SDA,
	PYST_PIN_UART2_TX,
	PYST_PIN_UART2_RX,
	PYST_PIN_PWR_EN,
	PYST_PIN_PG_5VP,
	PYST_PIN_ESP_RESET,
	PYST_PIN_VR2_THRESHOLD,
	PYST_PIN_KNOCK,
	PYST_PIN_LED1,
	PYST_PIN_LED2,
	PYST_PIN_LED3,
	PYST_PIN_LED4,
	// analog inputs
	Gpio::C1,
	Gpio::A7,
	Gpio::A6,
	Gpio::C3,
	Gpio::B1,
	Gpio::C2,
	Gpio::C0,
	Gpio::A1,
	Gpio::A5,
	Gpio::A3,
	Gpio::B0,
	Gpio::C5,
	Gpio::A4,
	Gpio::C4,
	// USB, SWD
	Gpio::A11,
	Gpio::A12,
	Gpio::A13,
	Gpio::A14,
};
