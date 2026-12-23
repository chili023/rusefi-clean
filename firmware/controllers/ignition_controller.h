// file ignition_controller.h

#pragma once

#include "engine_module.h"

#include <rusefi/timer.h>

class IgnitionController : public EngineModule {
public:
	using interface_t = IgnitionController;

	void onSlowCallback() override;

	virtual bool getIgnState() const {
		return m_lastState;
	}

	float secondsSinceIgnVoltage() {
	   return m_timeSinceIgnVoltage.getElapsedSeconds();
	}

	// Since the most recent change from off to on. Power up counts as well: the voltage is not known yet at that time
	float secondsSinceIgnitionOn() const {
		return m_ignitionOnTimer.getElapsedSeconds();
	}

private:
	Timer m_timeSinceIgnVoltage;
	Timer m_ignitionOnTimer;
	bool m_lastState = false;
	bool m_isPoweredUp = false;
};

// USB power or vehicle power?
bool isIgnVoltage();
