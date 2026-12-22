/**
 * @file boards/hellen/pyst-ecu/pyst_variants.h
 *
 * One firmware for both population variants of the PyST ECU. A variant is only a preset for the pin assignment: outputs and inputs
 * whose parts are not on the board become 'Unassigned', so that a wrong configuration is noticed instead of driving nothing.
 */

#pragma once

// Values are the low nibble of the TS_BOARD_ACTION index 0x11 and 0x13, see board_commands.ini.
// 2 was a two cylinder variant which does not exist any more, do not reuse it: an old INI could still send that command.
enum class PystVariant : uint8_t {
	// 'Eins': one cylinder, connector A only
	Eins = 1,
	// 'Voll': connectors A and B, everything except EGT3/4 and the accelerometer
	Voll = 3,
};

/**
 * Shall 'Voll' assign the second throttle track (B15) and the pedal (B11, J1201)?
 * With 'true' both sensors have to be connected: rusEFI declares the whole throttle position invalid as soon as the second track is
 * assigned but does not fit to the first one, and Alpha-N gets no load then. With 'false' both pins are free analog inputs.
 * This is the only place to change.
 */
constexpr bool PYST_VOLL_ASSIGNS_TPS2_AND_PEDAL = false;

const char* getPystVariantName(PystVariant variant);
// human readable list of what the variant assigns, for the console (one line, keep it below 110 characters)
const char* getPystVariantSummary(PystVariant variant);

// configuration only, no hardware access: resets the pin assignment to the defaults of the given variant
void setPystVariantConfiguration(PystVariant variant);

// board_configuration.cpp: assigns every channel which exists on the PCB, no matter if populated
void setPystAllChannels();
