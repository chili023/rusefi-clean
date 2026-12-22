/**
 * @file boards/hellen/pyst-ecu/pyst_variants.h
 *
 * One firmware for all population variants of the PyST ECU. A variant is only a preset for the pin assignment: outputs and inputs
 * whose parts are not on the board become 'Unassigned', so that a wrong configuration is noticed instead of driving nothing.
 */

#pragma once

// values are the low nibble of the TS_BOARD_ACTION index 0x11..0x13, see board_commands.ini
enum class PystVariant : uint8_t {
	// 'Basis': one cylinder, connector A only
	Basis = 1,
	// 'Zwei': two cylinders, connectors A and B, one lambda controller
	Zwei = 2,
	// 'Voll': everything except EGT3/4, VR2 (MAX9924) and the accelerometer
	Voll = 3,
};

const char* getPystVariantName(PystVariant variant);
// human readable list of what the variant assigns, for the console (one line, keep it below 110 characters)
const char* getPystVariantSummary(PystVariant variant);

// configuration only, no hardware access: resets the pin assignment to the defaults of the given variant
void setPystVariantConfiguration(PystVariant variant);

// board_configuration.cpp: assigns every channel which exists on the PCB, no matter if populated
void setPystAllChannels();
