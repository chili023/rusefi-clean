/**
 * @file boards/hellen/pyst-ecu/pyst_variants.cpp
 *
 * Population variants of the PyST ECU, see pyst_variants.h
 *
 * No engine tuning in here. The only non-pin settings are the cylinder count with the matching firing order (rusEFI raises a critical
 * error if those two do not fit together) and the switches for the knock sampling and the second lambda controller.
 */

#include "pch.h"

#include "pyst_pins.h"
#include "pyst_variants.h"

const char* getPystVariantName(PystVariant variant) {
	switch (variant) {
	case PystVariant::Basis:
		return "Basis";
	case PystVariant::Zwei:
		return "Zwei";
	case PystVariant::Voll:
		return "Voll";
	}
	return "unknown";
}

const char* getPystVariantSummary(PystVariant variant) {
	switch (variant) {
	case PystVariant::Basis:
		return "INJ1/2, IGN1, fuel pump LS1, fan LS2, no main relay, hall 1, TPS1, MAP, CLT, IAT, lambda 1, EGT1";
	case PystVariant::Zwei:
		return "INJ1/2, IGN1/2, GPPWM1-3, fuel pump LS4, main relay, fan, hall 1-3, wheel 2, knock, lambda 1, EGT1/2";
	case PystVariant::Voll:
		return "INJ1-6, IGN1-6, GPPWM1-3, fuel pump LS4, main relay, fan, hall 1-3, wheel 2, knock, lambda 1/2, EGT1/2";
	}
	return "";
}

template <typename TPin, size_t TSize>
static void clearPins(TPin (&pins)[TSize], size_t first = 0) {
	for (size_t i = first; i < TSize; i++) {
		pins[i] = Gpio::Unassigned;
	}
}

/**
 * The preset owns all output pins: without this a relay or PWM function which was put on a channel by hand would collide with the
 * defaults of the new variant or stay on a channel without a driver.
 */
static void releaseAllOutputs() {
	clearPins(engineConfiguration->injectionPins);
	clearPins(engineConfiguration->injectionPinsStage2);
	clearPins(engineConfiguration->ignitionPins);
	clearPins(engineConfiguration->trailingCoilPins);
	clearPins(engineConfiguration->vvtPins);
	clearPins(engineConfiguration->luaOutputPins);
	clearPins(engineConfiguration->auxValves);
	clearPins(engineConfiguration->tcu_solenoid);
	clearPins(engineConfiguration->stepper_raw_output);

	for (auto& channel : engineConfiguration->gppwm) {
		channel.pin = Gpio::Unassigned;
	}

	engineConfiguration->mainRelayPin = Gpio::Unassigned;
	engineConfiguration->fuelPumpPin = Gpio::Unassigned;
	engineConfiguration->fanPin = Gpio::Unassigned;
	engineConfiguration->fan2Pin = Gpio::Unassigned;
	engineConfiguration->acRelayPin = Gpio::Unassigned;
	engineConfiguration->starterControlPin = Gpio::Unassigned;
	engineConfiguration->starterRelayDisablePin = Gpio::Unassigned;
	engineConfiguration->malfunctionIndicatorPin = Gpio::Unassigned;
	engineConfiguration->tachOutputPin = Gpio::Unassigned;
	engineConfiguration->speedometerOutputPin = Gpio::Unassigned;
	engineConfiguration->alternatorControlPin = Gpio::Unassigned;
	engineConfiguration->boostControlPin = Gpio::Unassigned;
	engineConfiguration->idle.solenoidPin = Gpio::Unassigned;
	engineConfiguration->secondSolenoidPin = Gpio::Unassigned;
	engineConfiguration->o2heaterPin = Gpio::Unassigned;
	engineConfiguration->hpfpValvePin = Gpio::Unassigned;
	engineConfiguration->nitrousRelayPin = Gpio::Unassigned;
	engineConfiguration->acrPin = Gpio::Unassigned;
	engineConfiguration->acrPin2 = Gpio::Unassigned;
	engineConfiguration->tcu_tcc_onoff_solenoid = Gpio::Unassigned;
	engineConfiguration->tcu_tcc_pwm_solenoid = Gpio::Unassigned;
	engineConfiguration->tcu_pc_solenoid_pin = Gpio::Unassigned;
	engineConfiguration->tcu_32_solenoid_pin = Gpio::Unassigned;
}

static void releaseAllEventInputs() {
	clearPins(engineConfiguration->triggerInputPins);
	clearPins(engineConfiguration->camInputs);
	clearPins(engineConfiguration->auxSpeedSensorInputPin);
	engineConfiguration->vehicleSpeedSensorInputPin = Gpio::Unassigned;
	engineConfiguration->flexSensorPin = Gpio::Unassigned;
	engineConfiguration->turboSpeedSensorInputPin = Gpio::Unassigned;
	engineConfiguration->tcuInputSpeedSensorPin = Gpio::Unassigned;
}

// every analog function which could point to one of the inputs on connector B
static void releaseConnectorBAnalogInputs() {
	engineConfiguration->tps1_2AdcChannel = EFI_ADC_NONE;
	engineConfiguration->tps2_1AdcChannel = EFI_ADC_NONE;
	engineConfiguration->tps2_2AdcChannel = EFI_ADC_NONE;
	engineConfiguration->throttlePedalPositionAdcChannel = EFI_ADC_NONE;
	engineConfiguration->throttlePedalPositionSecondAdcChannel = EFI_ADC_NONE;
	engineConfiguration->mafAdcChannel = EFI_ADC_NONE;
	engineConfiguration->maf2AdcChannel = EFI_ADC_NONE;
	engineConfiguration->fuelLevelSensor = EFI_ADC_NONE;
	engineConfiguration->idlePositionChannel = EFI_ADC_NONE;
	engineConfiguration->wastegatePositionSensor = EFI_ADC_NONE;
	engineConfiguration->throttleInletPressureChannel = EFI_ADC_NONE;
	engineConfiguration->compressorDischargePressureChannel = EFI_ADC_NONE;
	engineConfiguration->auxFastSensor1_adcChannel = EFI_ADC_NONE;
	engineConfiguration->baroSensor.hwChannel = EFI_ADC_NONE;
	engineConfiguration->oilPressure.hwChannel = EFI_ADC_NONE;
	engineConfiguration->lowPressureFuel.hwChannel = EFI_ADC_NONE;
	engineConfiguration->highPressureFuel.hwChannel = EFI_ADC_NONE;
	engineConfiguration->acPressure.hwChannel = EFI_ADC_NONE;
	engineConfiguration->auxLinear1.hwChannel = EFI_ADC_NONE;
	engineConfiguration->auxLinear2.hwChannel = EFI_ADC_NONE;
	engineConfiguration->auxLinear3.hwChannel = EFI_ADC_NONE;
	engineConfiguration->auxLinear4.hwChannel = EFI_ADC_NONE;
	engineConfiguration->auxTempSensor1.adcChannel = EFI_ADC_NONE;
	engineConfiguration->auxTempSensor2.adcChannel = EFI_ADC_NONE;
	engineConfiguration->oilTempSensor.adcChannel = EFI_ADC_NONE;
	engineConfiguration->fuelTempSensor.adcChannel = EFI_ADC_NONE;
	engineConfiguration->ambientTempSensor.adcChannel = EFI_ADC_NONE;
	engineConfiguration->compressorDischargeTemperature.adcChannel = EFI_ADC_NONE;
	engineConfiguration->afr.hwChannel = EFI_ADC_NONE;
	engineConfiguration->afr.hwChannel2 = EFI_ADC_NONE;
	for (auto& channel : engineConfiguration->auxAnalogInputs) {
		channel = EFI_ADC_NONE;
	}
}

void setPystVariantConfiguration(PystVariant variant) {
	releaseAllOutputs();
	releaseAllEventInputs();

	// start with everything which has a net on the PCB, then take away what is not populated
	setPystAllChannels();

	// EGT3/EGT4 are not populated in any variant (test points only)
	clearPins(engineConfiguration->max31855_cs, 2);
	engineConfiguration->enableSoftwareKnock = true;
	engineConfiguration->canWbo[0].type = RUSEFI;
	engineConfiguration->canWbo[1].type = RUSEFI;

	if (variant == PystVariant::Voll) {
		// cylinder count and firing order stay as they are
		return;
	}

	// both small variants: injectors 3-6 and coils 3-6 have no driver, second lambda controller missing
	clearPins(engineConfiguration->injectionPins, 2);
	clearPins(engineConfiguration->ignitionPins, 2);
	engineConfiguration->canWbo[1].type = DISABLED;

	// single track throttle sensor: a second track without a sensor would make rusEFI declare the whole TPS invalid (redundancy check),
	// and there is no pedal without the throttle module
	engineConfiguration->tps1_2AdcChannel = EFI_ADC_NONE;
	engineConfiguration->throttlePedalPositionAdcChannel = EFI_ADC_NONE;
	engineConfiguration->throttlePedalPositionSecondAdcChannel = EFI_ADC_NONE;

	if (variant == PystVariant::Zwei) {
		engineConfiguration->cylindersCount = 2;
		engineConfiguration->firingOrder = FO_1_2;
		return;
	}

	// Basis: connector B does not exist
	engineConfiguration->cylindersCount = 1;
	engineConfiguration->firingOrder = FO_1;

	engineConfiguration->ignitionPins[1] = Gpio::Unassigned;

	// LS3/LS4 and the relay drivers are missing, so the two low sides of connector A get the pump and the fan
	for (auto& channel : engineConfiguration->gppwm) {
		channel.pin = Gpio::Unassigned;
	}
	engineConfiguration->mainRelayPin = Gpio::Unassigned;
	engineConfiguration->fuelPumpPin = PYST_PIN_LS1;
	engineConfiguration->fanPin = PYST_PIN_LS2;

	engineConfiguration->camInputs[0] = Gpio::Unassigned;
	engineConfiguration->vehicleSpeedSensorInputPin = Gpio::Unassigned;
	engineConfiguration->auxSpeedSensorInputPin[0] = Gpio::Unassigned;

	clearPins(engineConfiguration->max31855_cs, 1);
	engineConfiguration->enableSoftwareKnock = false;

	releaseConnectorBAnalogInputs();
}
