/**
 * @file test_pyst_ecu.cpp
 *
 * The real board files of the PyST ECU: pin assignment of the population variants, no pin used twice, EXTI line check.
 *
 * Unit tests are not built for a specific board, so the board files are included here. The namespace keeps their implementations of
 * weak functions like validateBoardConfig() away from all other tests.
 */

#include "pch.h"
#include "defaults.h"
#include "hellen_meta.h"
#include "board_overrides.h"
#include "tunerstudio.h"

#include <algorithm>
#include <array>
#include <vector>

namespace pyst_ecu {
#include "pyst-ecu/pyst_variants.cpp"
#include "pyst-ecu/board_configuration.cpp"
} // namespace pyst_ecu

// hellen_common.cpp is not part of the unit tests build
void setHellenEnPin(Gpio, bool) { }

void setHellenAnalogDividers() {
	engineConfiguration->analogInputDividerCoefficient = 2.0f;
	engineConfiguration->vbattDividerCoeff = (33 + 6.8) / 6.8;
}

void hellenWbo() {
	engineConfiguration->enableAemXSeries = true;
}

using namespace pyst_ecu;

static void applyDefaults() {
	pyst_boardDefaultConfiguration();
	pyst_boardConfigOverrides();
}

static Gpio adcToGpio(adc_channel_e channel) {
	int index = channel - EFI_ADC_0;
	if (index < 8) {
		return Gpio::A0 + index;
	}
	if (index < 10) {
		return Gpio::B0 + (index - 8);
	}
	return Gpio::C0 + (index - 10);
}

// every pin which the board configuration assigns, without the unassigned ones
static std::vector<Gpio> getUsedPins() {
	auto& e = *engineConfiguration;
	std::vector<Gpio> all;
	auto add = [&](Gpio pin) {
		if (isBrainPinValid(pin)) {
			all.push_back(pin);
		}
	};
	auto addAdc = [&](adc_channel_e channel) {
		if (isAdcChannelValid(channel)) {
			all.push_back(adcToGpio(channel));
		}
	};

	for (auto pin : e.injectionPins) add(pin);
	for (auto pin : e.ignitionPins) add(pin);
	for (auto& channel : e.gppwm) add(channel.pin);
	add(e.mainRelayPin);
	add(e.fuelPumpPin);
	add(e.fanPin);
	for (auto pin : e.triggerInputPins) add(pin);
	for (auto pin : e.camInputs) add(pin);
	add(e.vehicleSpeedSensorInputPin);
	for (auto pin : e.auxSpeedSensorInputPin) add(pin);
	for (auto pin : e.max31855_cs) add(pin);
	add(e.spi3misoPin);
	add(e.spi3sckPin);
	add(e.spi1mosiPin);
	add(e.spi1misoPin);
	add(e.spi1sckPin);
	add(e.sdCardCsPin);
	add(e.accelerometerCsPin);
	add(e.canTxPin);
	add(e.canRxPin);
	add(e.vrThreshold[0].pin);
	add(e.lps25BaroSensorScl);
	add(e.lps25BaroSensorSda);

	addAdc(e.tps1_1AdcChannel);
	addAdc(e.tps1_2AdcChannel);
	addAdc(e.throttlePedalPositionAdcChannel);
	addAdc(e.throttlePedalPositionSecondAdcChannel);
	addAdc(e.clt.adcChannel);
	addAdc(e.iat.adcChannel);
	addAdc(e.map.sensor.hwChannel);
	addAdc(e.vbattAdcChannel);
	addAdc(e.ignKeyAdcChannel);

	// not part of the configuration
	for (Gpio pin : { pyst_ecu::getCommsLedPin(), pyst_ecu::getRunningLedPin(), pyst_ecu::getWarningLedPin(), PYST_PIN_LED1,
			PYST_PIN_PWR_EN, PYST_PIN_PG_5VP, PYST_PIN_ESP_RESET, PYST_PIN_EXT_CS, PYST_PIN_KNOCK, PYST_PIN_UART2_TX, PYST_PIN_UART2_RX }) {
		add(pin);
	}
	return all;
}

static void expectNoDuplicatePins() {
	auto pins = getUsedPins();
	std::sort(pins.begin(), pins.end());
	auto duplicate = std::adjacent_find(pins.begin(), pins.end());
	if (duplicate != pins.end()) {
		int index = brainPin_to_index(*duplicate);
		ADD_FAILURE() << "P" << static_cast<char>('A' + index / 16) << index % 16 << " is assigned twice";
	}
}

static int countAssigned(const output_pin_e (&pins)[MAX_CYLINDER_COUNT]) {
	return std::count_if(std::begin(pins), std::end(pins), [](auto pin) { return isBrainPinValid(pin); });
}

TEST(PystEcu, DefaultIsVoll) {
	EngineTestHelper eth(engine_type_e::TEST_ENGINE);
	applyDefaults();

	EXPECT_EQ(6, countAssigned(engineConfiguration->injectionPins));
	EXPECT_EQ(6, countAssigned(engineConfiguration->ignitionPins));
	EXPECT_EQ(PYST_PIN_LS4, engineConfiguration->fuelPumpPin);
	EXPECT_EQ(PYST_PIN_LS_HOT1, engineConfiguration->mainRelayPin);
	EXPECT_EQ(PYST_PIN_LS_HOT2, engineConfiguration->fanPin);
	EXPECT_EQ(PYST_PIN_LS3, engineConfiguration->gppwm[2].pin);
	EXPECT_EQ(Gpio::Unassigned, engineConfiguration->gppwm[3].pin);
	EXPECT_EQ(PYST_PIN_HALL1, engineConfiguration->triggerInputPins[0]);
	EXPECT_EQ(PYST_PIN_WHEEL2, engineConfiguration->auxSpeedSensorInputPin[0]);
	EXPECT_EQ(PYST_PIN_EGT2_CS, engineConfiguration->max31855_cs[1]);
	// chips are not populated
	EXPECT_EQ(Gpio::Unassigned, engineConfiguration->max31855_cs[2]);
	EXPECT_EQ(Gpio::Unassigned, engineConfiguration->max31855_cs[3]);
	EXPECT_TRUE(engineConfiguration->enableSoftwareKnock);
	EXPECT_EQ(RUSEFI, engineConfiguration->canWbo[1].type);
	// free analog inputs unless the variant is switched over
	EXPECT_EQ(PYST_VOLL_ASSIGNS_TPS2_AND_PEDAL ? PYST_ADC_TPS2 : EFI_ADC_NONE, engineConfiguration->tps1_2AdcChannel);
	EXPECT_EQ(PYST_VOLL_ASSIGNS_TPS2_AND_PEDAL ? PYST_ADC_PPS1 : EFI_ADC_NONE, engineConfiguration->throttlePedalPositionAdcChannel);
	// VR1 can be selected, but is nobody's default. VR2 is not populated: no PWM for its threshold
	auto pins = getUsedPins();
	EXPECT_EQ(0, std::count(pins.begin(), pins.end(), PYST_PIN_VR1));
	EXPECT_EQ(0, std::count(pins.begin(), pins.end(), PYST_PIN_VR2));
	EXPECT_EQ(0, std::count(pins.begin(), pins.end(), PYST_PIN_VR2_THRESHOLD));

	EXPECT_TRUE(pyst_ecu::validateBoardConfig());
	expectNoDuplicatePins();
}

TEST(PystEcu, Dividers) {
	EngineTestHelper eth(engine_type_e::TEST_ENGINE);
	applyDefaults();

	// 13.8 V on the supply pin: 33k/6.8k, then 1:1 buffer, then 4.7k/4.7k in front of the ADC
	float adcVolts = 13.8f * 6.8f / (33 + 6.8f) / 2;
	EXPECT_NEAR(13.8f, adcVolts * engineConfiguration->vbattDividerCoeff, 0.01f);
	// the ignition key input has no second divider
	EXPECT_NEAR(2.0f, engineConfiguration->vbattDividerCoeff / engineConfiguration->ignKeyAdcDivider, 0.001f);
}

TEST(PystEcu, VariantEins) {
	EngineTestHelper eth(engine_type_e::TEST_ENGINE);
	applyDefaults();
	// something on a channel which 'Eins' does not have, and something on the pin which becomes the fuel pump
	engineConfiguration->acRelayPin = PYST_PIN_LS3;
	engineConfiguration->idle.solenoidPin = PYST_PIN_LS1;
	engineConfiguration->auxLinear1.hwChannel = PYST_ADC_AUX1;
	engineConfiguration->triggerInputPins[1] = PYST_PIN_VR1;

	setPystVariantConfiguration(PystVariant::Eins);

	EXPECT_EQ(PYST_PIN_INJ1, engineConfiguration->injectionPins[0]);
	EXPECT_EQ(PYST_PIN_INJ2, engineConfiguration->injectionPins[1]);
	EXPECT_EQ(2, countAssigned(engineConfiguration->injectionPins));
	EXPECT_EQ(PYST_PIN_IGN1, engineConfiguration->ignitionPins[0]);
	EXPECT_EQ(1, countAssigned(engineConfiguration->ignitionPins));

	EXPECT_EQ(PYST_PIN_LS1, engineConfiguration->fuelPumpPin);
	EXPECT_EQ(PYST_PIN_LS2, engineConfiguration->fanPin);
	EXPECT_EQ(Gpio::Unassigned, engineConfiguration->mainRelayPin);
	EXPECT_EQ(Gpio::Unassigned, engineConfiguration->acRelayPin);
	EXPECT_EQ(Gpio::Unassigned, engineConfiguration->idle.solenoidPin);
	for (auto& channel : engineConfiguration->gppwm) {
		EXPECT_EQ(Gpio::Unassigned, channel.pin);
	}

	EXPECT_EQ(PYST_PIN_HALL1, engineConfiguration->triggerInputPins[0]);
	EXPECT_EQ(Gpio::Unassigned, engineConfiguration->triggerInputPins[1]);
	EXPECT_EQ(Gpio::Unassigned, engineConfiguration->camInputs[0]);
	EXPECT_EQ(Gpio::Unassigned, engineConfiguration->vehicleSpeedSensorInputPin);
	EXPECT_EQ(Gpio::Unassigned, engineConfiguration->auxSpeedSensorInputPin[0]);

	EXPECT_EQ(PYST_ADC_TPS1, engineConfiguration->tps1_1AdcChannel);
	EXPECT_EQ(PYST_ADC_MAP, engineConfiguration->map.sensor.hwChannel);
	EXPECT_EQ(PYST_ADC_CLT, engineConfiguration->clt.adcChannel);
	EXPECT_EQ(PYST_ADC_IAT, engineConfiguration->iat.adcChannel);
	EXPECT_EQ(EFI_ADC_NONE, engineConfiguration->tps1_2AdcChannel);
	EXPECT_EQ(EFI_ADC_NONE, engineConfiguration->throttlePedalPositionAdcChannel);
	EXPECT_EQ(EFI_ADC_NONE, engineConfiguration->auxLinear1.hwChannel);

	EXPECT_EQ(PYST_PIN_EGT1_CS, engineConfiguration->max31855_cs[0]);
	EXPECT_EQ(Gpio::Unassigned, engineConfiguration->max31855_cs[1]);
	EXPECT_FALSE(engineConfiguration->enableSoftwareKnock);
	EXPECT_EQ(RUSEFI, engineConfiguration->canWbo[0].type);
	EXPECT_EQ(DISABLED, engineConfiguration->canWbo[1].type);

	// cylinder count and firing order have to fit, otherwise getCylinderNumberAtIndex() raises a critical error
	EXPECT_EQ(1u, engineConfiguration->cylindersCount);
	EXPECT_EQ(0u, getCylinderNumberAtIndex(0));

	EXPECT_TRUE(pyst_ecu::validateBoardConfig());
	expectNoDuplicatePins();
}

TEST(PystEcu, BackToVoll) {
	EngineTestHelper eth(engine_type_e::TEST_ENGINE);
	applyDefaults();
	auto before = getUsedPins();

	setPystVariantConfiguration(PystVariant::Eins);
	setPystVariantConfiguration(PystVariant::Voll);

	EXPECT_EQ(before, getUsedPins());
	EXPECT_TRUE(engineConfiguration->enableSoftwareKnock);
	EXPECT_EQ(RUSEFI, engineConfiguration->canWbo[1].type);
	// the cylinder count is up to the user
	EXPECT_EQ(1u, engineConfiguration->cylindersCount);
}

TEST(PystEcu, ExtiLines) {
	EngineTestHelper eth(engine_type_e::TEST_ENGINE);
	applyDefaults();
	EXPECT_TRUE(pyst_ecu::validateBoardConfig());

	// discrete VR input (PE0) and wheel speed sensor 2 (PA0) share EXTI0
	engineConfiguration->triggerInputPins[0] = PYST_PIN_VR2;
	try {
		pyst_ecu::validateBoardConfig();
		ADD_FAILURE() << "EXTI collision not detected";
	} catch (const std::logic_error& error) {
		EXPECT_STREQ("PyST: trigger 1 on PE0 (VR2) and aux speed 1 on PA0 (wheel 2) share EXTI line 0, use only one", error.what());
		EXPECT_LT(strlen(error.what()), CRITICAL_BUFFER_SIZE);
	}

	// VR2 alone is fine
	engineConfiguration->auxSpeedSensorInputPin[0] = Gpio::Unassigned;
	EXPECT_TRUE(pyst_ecu::validateBoardConfig());

	// any other collision, here with hall 3 on PE14
	engineConfiguration->flexSensorPin = Gpio::B14;
	EXPECT_FATAL_ERROR(pyst_ecu::validateBoardConfig());
}

// VR1 (MAX9924 on PE1) has EXTI1 for itself: it can replace any of the hall inputs while all others stay assigned
TEST(PystEcu, Vr1AsEventInput) {
	EngineTestHelper eth(engine_type_e::TEST_ENGINE);

	applyDefaults();
	engineConfiguration->triggerInputPins[0] = PYST_PIN_VR1;
	EXPECT_TRUE(pyst_ecu::validateBoardConfig());
	expectNoDuplicatePins();

	applyDefaults();
	engineConfiguration->camInputs[0] = PYST_PIN_VR1;
	EXPECT_TRUE(pyst_ecu::validateBoardConfig());

	applyDefaults();
	engineConfiguration->vehicleSpeedSensorInputPin = PYST_PIN_VR1;
	EXPECT_TRUE(pyst_ecu::validateBoardConfig());

	// two functions on VR1, or something else on EXTI1
	engineConfiguration->camInputs[0] = PYST_PIN_VR1;
	EXPECT_FATAL_ERROR(pyst_ecu::validateBoardConfig());
	engineConfiguration->camInputs[0] = Gpio::B1;
	EXPECT_FATAL_ERROR(pyst_ecu::validateBoardConfig());
}

// parts of the discrete VR input added by hand: threshold PWM only while the input is selected
TEST(PystEcu, Vr2Threshold) {
	EngineTestHelper eth(engine_type_e::TEST_ENGINE);
	applyDefaults();
	EXPECT_EQ(Gpio::Unassigned, engineConfiguration->vrThreshold[0].pin);

	for (brain_input_pin_e* input : { &engineConfiguration->triggerInputPins[0], &engineConfiguration->camInputs[0],
			&engineConfiguration->vehicleSpeedSensorInputPin, &engineConfiguration->auxSpeedSensorInputPin[0] }) {
		applyDefaults();
		engineConfiguration->auxSpeedSensorInputPin[0] = Gpio::Unassigned;
		*input = PYST_PIN_VR2;
		pyst_boardConfigOverrides();
		EXPECT_EQ(PYST_PIN_VR2_THRESHOLD, engineConfiguration->vrThreshold[0].pin);
		EXPECT_TRUE(pyst_ecu::validateBoardConfig());
		expectNoDuplicatePins();

		// configuration of an older firmware or input not used any more
		*input = Gpio::Unassigned;
		pyst_boardConfigOverrides();
		EXPECT_EQ(Gpio::Unassigned, engineConfiguration->vrThreshold[0].pin);
	}

	// MAX9924 does not need it
	engineConfiguration->triggerInputPins[0] = PYST_PIN_VR1;
	pyst_boardConfigOverrides();
	EXPECT_EQ(Gpio::Unassigned, engineConfiguration->vrThreshold[0].pin);
}

TEST(PystEcu, VariantOnlyWhileStopped) {
	EngineTestHelper eth(engine_type_e::TEST_ENGINE);
	applyDefaults();

	engine->rpmCalculator.setRpmValue(3000);
	pyst_ecu::boardTsAction(0x11);
	EXPECT_EQ(6, countAssigned(engineConfiguration->injectionPins));

	engine->rpmCalculator.setRpmValue(0);
	pyst_ecu::boardTsAction(0x11);
	EXPECT_EQ(2, countAssigned(engineConfiguration->injectionPins));
	EXPECT_EQ(PYST_PIN_LS1, engineConfiguration->fuelPumpPin);

	// command of the former two cylinder variant: ignored
	pyst_ecu::boardTsAction(0x12);
	EXPECT_EQ(PYST_PIN_LS1, engineConfiguration->fuelPumpPin);

	pyst_ecu::boardTsAction(0x13);
	EXPECT_EQ(6, countAssigned(engineConfiguration->injectionPins));
	EXPECT_EQ(PYST_PIN_LS4, engineConfiguration->fuelPumpPin);
}
