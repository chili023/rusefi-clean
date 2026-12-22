#pragma once

#include "pyst_pins.h"

// Knock is on ADC3
#define KNOCK_ADC ADCD3

// knock 1 - pin and ADC3 channel come from the PCB netlist
#define KNOCK_ADC_CH1 PYST_KNOCK_ADC_CHANNEL
#define KNOCK_PIN_CH1 PYST_PIN_KNOCK

// Sample rate & time - depends on the exact MCU
#define KNOCK_SAMPLE_TIME ADC_SAMPLE_84
#define KNOCK_SAMPLE_RATE (STM32_PCLK2 / (4 * (84 + 12)))
