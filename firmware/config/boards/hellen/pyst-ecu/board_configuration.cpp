/**
 * @file boards/hellen/pyst-ecu/board_configuration.cpp
 *
 * PyST ECU Rev 1 - own motorcycle/dyno ECU design (https://github.com/chili023/code_pst-ECU), STM32F407VGT6.
 * Derived from the uaEFI / uaefi-moto configuration, but the MCU pinout was re-sorted for the PCB, so the Hellen MM100 pin names do
 * NOT apply any more. All pins come from pyst_pins.h, which is generated from the PCB netlist (Firmware/tools/pins_export.py in the
 * hardware repo): never write a pin number in this file. board.mk needs two literal pins, those are checked below at compile time.
 */

#include "pch.h"
#include "defaults.h"
#include "hellen_meta.h"
#include "board_overrides.h"

#include "pyst_pins.h"

// no MCU pin twice
static constexpr bool isEveryPinUnique() {
	for (size_t i = 0; i < efi::size(PYST_ALL_PINS); i++) {
		for (size_t j = i + 1; j < efi::size(PYST_ALL_PINS); j++) {
			if (PYST_ALL_PINS[i] == PYST_ALL_PINS[j]) {
				return false;
			}
		}
	}
	return true;
}
static_assert(isEveryPinUnique(), "pyst_pins.h assigns one MCU pin to two functions");

// these two have to be literals in board.mk because generic code uses them without knowing this board
#ifdef LED_CRITICAL_ERROR_BRAIN_PIN
static_assert(LED_CRITICAL_ERROR_BRAIN_PIN == PYST_PIN_LED1, "board.mk: LED_CRITICAL_ERROR_BRAIN_PIN does not match the PCB");
#endif
#ifdef DIAG_5VP_PIN
static_assert(DIAG_5VP_PIN == PYST_PIN_PG_5VP, "board.mk: DIAG_5VP_PIN does not match the PCB");
#endif

// LED1 red is the critical error LED, see board.mk
Gpio getCommsLedPin() {
	return PYST_PIN_LED3;
}

Gpio getRunningLedPin() {
	return PYST_PIN_LED2;
}

Gpio getWarningLedPin() {
	return PYST_PIN_LED4;
}

static Gpio OUTPUTS[] = {
	PYST_PIN_INJ1,
	PYST_PIN_INJ2,
	PYST_PIN_INJ3,
	PYST_PIN_INJ4,
	PYST_PIN_INJ5,
	PYST_PIN_INJ6, // test point
	PYST_PIN_LS1,  // low side with flyback
	PYST_PIN_LS2,
	PYST_PIN_LS3,
	PYST_PIN_LS4,
	PYST_PIN_LS_HOT1, // weak low side (relay, no flyback)
	PYST_PIN_LS_HOT2,
	// logic level coil outputs
	PYST_PIN_IGN1,
	PYST_PIN_IGN2,
	PYST_PIN_IGN3,
	PYST_PIN_IGN4,
	PYST_PIN_IGN5, // test point
	PYST_PIN_IGN6, // test point
};

int getBoardMetaOutputsCount() {
	return efi::size(OUTPUTS);
}

int getBoardMetaLowSideOutputsCount() {
	return getBoardMetaOutputsCount() - 6;
}

Gpio* getBoardMetaOutputs() {
	return OUTPUTS;
}

int getBoardMetaDcOutputsCount() {
	return 0;
}

#if EFI_PROD_CODE
static void drivePad(Gpio pin, int level) {
	ioportid_t port = getHwPort("pyst", pin);
	int index = getHwPin("pyst", pin);
	// level first: the pad must not glitch when it becomes an output
	palWritePad(port, index, level);
	palSetPadMode(port, index, PAL_MODE_OUTPUT_PUSHPULL);
}

/**
 * All loads off. The external pull-downs do the job while the MCU is in reset, but the level shifter of the coil outputs has bus-hold
 * inputs which can keep a coil on against the 10k pull-down if the MCU resets during dwell. So do not wait for the engine controller.
 */
static void driveAllOutputsLow() {
	for (Gpio pin : OUTPUTS) {
		drivePad(pin, 0);
	}
}
#endif // EFI_PROD_CODE

#ifdef EFI_BOOTLOADER
// the bootloader waits 500 ms for a connection before it starts the firmware
void boardBootloaderInit() {
	driveAllOutputsLow();
}
#elif EFI_PROD_CODE
static bool isPadFree(Gpio pin) {
	return getPinFunction(pin) == nullptr;
}

/**
 * Pads which exist on the PCB but are not used by the current configuration: outputs are held low, chip selects are held high.
 * SD_CS has only a 33k pull-up which loses against the ~40k pull-down which is the default for all pads after reset.
 */
static void parkUnusedPads() {
	static constexpr Gpio chipSelects[] = {
		PYST_PIN_EGT1_CS,
		PYST_PIN_EGT2_CS,
		PYST_PIN_EGT3_CS,
		PYST_PIN_EGT4_CS,
		PYST_PIN_SD_CS,
		PYST_PIN_ACC_CS,
		PYST_PIN_EXT_CS,
	};

	for (Gpio pin : OUTPUTS) {
		if (isPadFree(pin)) {
			drivePad(pin, 0);
		}
	}

	for (Gpio pin : chipSelects) {
		if (isPadFree(pin)) {
			drivePad(pin, 1);
		}
	}
}

// before the configuration is loaded
static void pyst_boardInitHardwareEarly() {
	driveAllOutputsLow();
	efiSetPadMode("5VP_STATE", PYST_PIN_PG_5VP, PAL_MODE_INPUT);
}

// invoked on start before the drivers claim their pins and after every configuration change
void boardOnConfigurationChange(engine_configuration_s* /*previousConfiguration*/) {
	parkUnusedPads();
}
#endif // EFI_BOOTLOADER

static void setInjectorPins() {
	engineConfiguration->injectionPins[0] = PYST_PIN_INJ1;
	engineConfiguration->injectionPins[1] = PYST_PIN_INJ2;
	engineConfiguration->injectionPins[2] = PYST_PIN_INJ3;
	engineConfiguration->injectionPins[3] = PYST_PIN_INJ4;
	engineConfiguration->injectionPins[4] = PYST_PIN_INJ5;
	engineConfiguration->injectionPins[5] = PYST_PIN_INJ6;
}

static void setIgnitionPins() {
	engineConfiguration->ignitionPins[0] = PYST_PIN_IGN1;
	engineConfiguration->ignitionPins[1] = PYST_PIN_IGN2;
	engineConfiguration->ignitionPins[2] = PYST_PIN_IGN3;
	engineConfiguration->ignitionPins[3] = PYST_PIN_IGN4;
	engineConfiguration->ignitionPins[4] = PYST_PIN_IGN5;
	engineConfiguration->ignitionPins[5] = PYST_PIN_IGN6;
}

static void setLowSidePins() {
	// LS1-LS4 have a flyback diode
	engineConfiguration->gppwm[0].pin = PYST_PIN_LS1;
	engineConfiguration->gppwm[1].pin = PYST_PIN_LS2;
	engineConfiguration->gppwm[2].pin = PYST_PIN_LS3;
	engineConfiguration->fuelPumpPin = PYST_PIN_LS4;

	// weak low side outputs without flyback
	engineConfiguration->mainRelayPin = PYST_PIN_LS_HOT1;
	engineConfiguration->fanPin = PYST_PIN_LS_HOT2;
}

static void setEgtPins() {
	// MOSI not needed, one-way communication
	engineConfiguration->is_enabled_spi_3 = true;
	engineConfiguration->spi3misoPin = PYST_PIN_SPI3_MISO;
	engineConfiguration->spi3sckPin = PYST_PIN_SPI3_SCK;
	engineConfiguration->spi3mosiPin = Gpio::Unassigned;
	engineConfiguration->max31855spiDevice = SPI_DEVICE_3;

	engineConfiguration->max31855_cs[0] = PYST_PIN_EGT1_CS;
	engineConfiguration->max31855_cs[1] = PYST_PIN_EGT2_CS;
	engineConfiguration->max31855_cs[2] = PYST_PIN_EGT3_CS;
	engineConfiguration->max31855_cs[3] = PYST_PIN_EGT4_CS;
}

static void setSensorInputs() {
	engineConfiguration->tps1_1AdcChannel = PYST_ADC_TPS1;
	engineConfiguration->tps1_2AdcChannel = PYST_ADC_TPS2;
	engineConfiguration->clt.adcChannel = PYST_ADC_CLT; // 4.7k bias
	engineConfiguration->iat.adcChannel = PYST_ADC_IAT; // 4.7k bias
	engineConfiguration->map.sensor.hwChannel = PYST_ADC_MAP;
	setPPSInputs(PYST_ADC_PPS1, PYST_ADC_PPS2);

	engineConfiguration->triggerInputPins[0] = PYST_PIN_HALL1; // crank
	engineConfiguration->camInputs[0] = PYST_PIN_HALL2;

	// hall 3 as vehicle speed, wheel sensor 2 (4.7k pull-up) as aux speed 1 for the slip ratio
	engineConfiguration->vehicleSpeedSensorInputPin = PYST_PIN_HALL3;
	engineConfiguration->auxSpeedSensorInputPin[0] = PYST_PIN_WHEEL2;
}

static void setAllChannels() {
	setInjectorPins();
	setIgnitionPins();
	setLowSidePins();
	setEgtPins();
	setSensorInputs();
}

static void setSdAndAccelerometer() {
	// SD card, accelerometer (LIS2DH12, not populated) and the expansion header share SPI1
	engineConfiguration->is_enabled_spi_1 = true;
	engineConfiguration->spi1mosiPin = PYST_PIN_SPI1_MOSI;
	engineConfiguration->spi1misoPin = PYST_PIN_SPI1_MISO;
	engineConfiguration->spi1sckPin = PYST_PIN_SPI1_SCK;
	engineConfiguration->sdCardCsPin = PYST_PIN_SD_CS;
	engineConfiguration->sdCardSpiDevice = SPI_DEVICE_1;
	engineConfiguration->isSdCardEnabled = true;
	engineConfiguration->accelerometerCsPin = PYST_PIN_ACC_CS;
}

static void pyst_boardConfigOverrides() {
	// switches the 5 V sensor supply, +5VA, 3.3 V for SD card and thermocouples and the ESP32 regulator
	setHellenEnPin(PYST_PIN_PWR_EN);

#if EFI_PROD_CODE && !defined(EFI_BOOTLOADER)
	// once, and not before the supply of the SPI devices is on: a high chip select would feed them through their input protection
	static bool isParked = false;
	if (!isParked) {
		isParked = true;
		parkUnusedPads();
	}
#endif

	setHellenAnalogDividers(); // 2.0 analog divider, adcVcc 3.29
	// +12V goes through 33k/6.8k and then through a buffered analog channel with its own 2.0 divider
	engineConfiguration->vbattAdcChannel = PYST_ADC_VBATT;
	engineConfiguration->vbattDividerCoeff = 2.0f * (33 + 6.8) / 6.8;
	// the ignition key input has the same 33k/6.8k divider, but is wired directly to the MCU
	engineConfiguration->ignKeyAdcChannel = PYST_ADC_IGN_KEY;
	engineConfiguration->ignKeyAdcDivider = (33 + 6.8) / 6.8;

	setSdAndAccelerometer();

	engineConfiguration->vrThreshold[0].pin = PYST_PIN_VR1_THRESHOLD; // discrete VR input threshold PWM

	engineConfiguration->canTxPin = PYST_PIN_CAN_TX;
	engineConfiguration->canRxPin = PYST_PIN_CAN_RX;

	// LPS22HB on I2C2 is the barometric sensor
	engineConfiguration->lps25BaroSensorScl = PYST_PIN_I2C_SCL;
	engineConfiguration->lps25BaroSensorSda = PYST_PIN_I2C_SDA;

	setDefaultHellenAtPullUps();
}

bool validateBoardConfig() {
	// no CAN2 transceiver on this board
	return true;
}

/**
 * @brief   Board-specific configuration defaults.
 *
 * See also setDefaultEngineConfiguration
 */
static void pyst_boardDefaultConfiguration() {
	setAllChannels();

	engineConfiguration->displayLogicLevelsInEngineSniffer = true;
	engineConfiguration->isSdCardEnabled = true;

	engineConfiguration->enableSoftwareKnock = true;

	// rusEFI CAN broadcast for the dash bridge (listen-only transceiver) and RaceChrono
	engineConfiguration->enableVerboseCanTx = true;

	// no ETB H-bridges on the ECU: the throttle lives on a stacked CAN module (J1201)
	engineConfiguration->etbFunctions[0] = DC_None;
	engineConfiguration->etbFunctions[1] = DC_None;

	// UART2 -> ESP32-C3 dash bridge, 460800 baud (0.16 % error on the 42 MHz APB1)
	engineConfiguration->tunerStudioSerialSpeed = 460800;

	setCrankOperationMode();

	setAlgorithm(LM_ALPHA_N);
	engineConfiguration->alphaNUseIat = true;
	engineConfiguration->alphaNUseBaro = true;

	engineConfiguration->injectorCompensationMode = ICM_FixedRailPressure;

#ifndef EFI_BOOTLOADER
	setCommonNTCSensor(&engineConfiguration->clt, HELLEN_DEFAULT_AT_PULLUP);
	setCommonNTCSensor(&engineConfiguration->iat, HELLEN_DEFAULT_AT_PULLUP);
#endif // EFI_BOOTLOADER

	setTPS1Calibration(100, 650);

	// on-board wideband controllers on CAN (hardware index 1 and 5)
	hellenWbo();
}

#if EFI_PROD_CODE
// BOOT1 pin (pull-down 10k) drives Q1301: high = ESP32-C3 held in reset
static OutputPin espResetPin;

static void pystEspReset() {
	if (!espResetPin.isInitialized()) {
		espResetPin.initPin("ESP_RST", PYST_PIN_ESP_RESET);
	}
	efiPrintf("PyST: resetting ESP32 dash bridge");
	espResetPin.setValue(1);
	chThdSleepMilliseconds(100);
	espResetPin.setValue(0);
}
#endif // EFI_PROD_CODE

// TS_BOARD_ACTION, see board_commands.ini (weak default in bench_test.cpp)
void boardTsAction(uint16_t index);
void boardTsAction(uint16_t index) {
	switch (index) {
	case 1:
#if EFI_PROD_CODE
		pystEspReset();
#endif // EFI_PROD_CODE
		break;
	default:
		efiPrintf("PyST: unknown board action %d", index);
		break;
	}
}

void setup_custom_board_overrides() {
	custom_board_DefaultConfiguration = pyst_boardDefaultConfiguration;
	custom_board_ConfigOverrides = pyst_boardConfigOverrides;
#if EFI_PROD_CODE && !defined(EFI_BOOTLOADER)
	custom_board_InitHardwareEarly = pyst_boardInitHardwareEarly;
#endif
}
