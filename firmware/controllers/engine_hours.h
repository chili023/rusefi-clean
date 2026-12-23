/**
 * @file engine_hours.h
 * @brief Resettable engine hour counters which survive power cycles
 *
 * Counters run while the engine is turning. Primary storage are the battery backed
 * RTC backup registers (written every second, no flash wear, no CPU freeze). The flash copy
 * is only used if the backup registers are lost (for example backup battery empty or replaced):
 * a small record is appended to flash after power up and whenever the engine has stopped, see
 * engine_hours_log.h. Never while the engine is started or runs. The main relay stays on until the record
 * is written; without main relay the next power up writes it. So the copy misses the last ride at most.
 * Every burn of the settings contains the counters as well.
 */

#pragma once

#include "engine_module.h"
#include "engine_hours_storage.h"
#include <rusefi/timer.h>

// Five general purpose counters. Their meaning (tires, cylinder, piston, engine...) is a user choice:
// names live in the dash bridge / phone app, TunerStudio shows them as "Hour counter 1..5".
enum class engine_hours_counter_e : uint8_t {
	Counter1 = 0,
	Counter2 = 1,
	Counter3 = 2,
	Counter4 = 3,
	Counter5 = 4,
};

// TS command index to request immediate save of the counters to flash
#define ENGINE_HOURS_CMD_SAVE 0xFF

class EngineHours : public EngineModule {
public:
	void onSlowCallback() override;
	// keep the main relay on until the counters are in flash
	bool needsDelayedShutoff() override;

	// Zero one counter. Only allowed while engine is stopped.
	void reset(size_t index);
	// Schedule a write of the flash copy (engine stopped only)
	void requestFlashSave();

	uint32_t getSeconds(size_t index) const;
	float getHours(size_t index) const;

	// Append the counters to flash. Only for the storage manager thread: it is the only one who writes to flash
	void writeFlashRecord();

	// number of times a flash save was requested, for diagnostics and tests
	uint32_t flashSaveCounter = 0;
	// number of times a complete settings write (long CPU freeze) was requested because there is no room for a record
	uint32_t settingsWriteCounter = 0;

#if EFI_UNIT_TEST
	// simulate a power cycle
	void resetForTest() {
		m_isInitialized = false;
	}
#endif

private:
	void init();
	void storeToBackup();
	bool isFlashCopyOutdated() const;
	void updateFlashCopy();
	void requestSettingsWrite();

	bool m_isInitialized = false;
	engine_hours_s m_hours{};
	// what was last sent to flash
	engine_hours_s m_lastFlashSave{};
	// save even if nothing has changed
	bool m_isSaveRequested = false;

	Timer m_timer;
	Timer m_ignitionTimer;
	float m_fractionalSeconds = 0;
};

void initEngineHours();
// copy stored together with the configuration in flash (persistentState)
engine_hours_s& engineHoursFlashCopy();
// TS_ENGINE_HOURS command: index 0..4 resets that counter, ENGINE_HOURS_CMD_SAVE forces flash save
void handleEngineHoursCommand(uint16_t index);
#if EFI_UNIT_TEST
void engineHoursLoseBackupForTest();
// erase both the log and the copy inside the settings
void engineHoursEraseFlashForTest();
// a burn stores the counters together with the settings and erases the log
void engineHoursBurnForTest();
void engineHoursSetLogSizeForTest(size_t records);
// supply is gone after this number of bytes was written to the log, SIZE_MAX: never
void engineHoursSetPowerLossForTest(size_t bytes);
#endif
