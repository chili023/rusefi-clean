/**
 * @file engine_hours.cpp
 * @brief Resettable engine hour counters which survive power cycles
 *
 * See engine_hours.h
 */

#include "pch.h"

#include "engine_hours.h"
#include "rusefi/crc.h"

#if EFI_PROD_CODE && HAL_USE_RTC && (defined(STM32F4XX) || defined(STM32F7XX) || defined(STM32H7XX))
#include "backup_ram.h"
#define ENGINE_HOURS_BACKUP_REGISTERS TRUE
#else
#define ENGINE_HOURS_BACKUP_REGISTERS FALSE
#endif

#if EFI_CONFIGURATION_STORAGE
#include "flash_main.h"
#include "storage.h"
#endif

// STM32F4 with settings in internal flash: the second copy of the settings has a 128K sector for itself, there is a lot of room behind it
#if EFI_UNIT_TEST || (EFI_PROD_CODE && EFI_CONFIGURATION_STORAGE && (EFI_STORAGE_INT_FLASH == TRUE) && defined(STM32F4XX))
#define ENGINE_HOURS_FLASH_LOG TRUE
#include "engine_hours_log.h"
#else
#define ENGINE_HOURS_FLASH_LOG FALSE
#endif

#if ENGINE_HOURS_FLASH_LOG
// a record costs next to nothing
#define FLASH_SAVE_THRESHOLD_S 1
#else
// Only possible together with all settings: do not wear flash more often
#define FLASH_SAVE_THRESHOLD_S (30 * 60)
#endif

// do not touch the flash while somebody is cranking
#define NO_FLASH_COPY_AFTER_ENGINE_MOVED_S 2

// Main relay: spinning down, two seconds until the engine counts as stopped, some margin
#define MAX_DELAYED_SHUTOFF_S 6

// Protect against huge time steps, for example if slow callback was blocked
#define MAX_TIME_STEP_S 5.0f

#define ENGINE_HOURS_CRC_MAGIC 0x454E4748 // 'ENGH'

uint32_t engine_hours_s::getCrc() const {
	return crc32(seconds, sizeof(seconds)) ^ ENGINE_HOURS_CRC_MAGIC;
}

bool engine_hours_s::isValid() const {
	return crc == getCrc();
}

void engine_hours_s::updateCrc() {
	crc = getCrc();
}

#if EFI_UNIT_TEST
// unit tests have no persistentState container
static engine_hours_s flashCopySimulation{};
engine_hours_s& engineHoursFlashCopy() {
	return flashCopySimulation;
}
#else
engine_hours_s& engineHoursFlashCopy() {
	return persistentState.engineHours;
}
#endif

#if ENGINE_HOURS_BACKUP_REGISTERS

static bool loadFromBackup(engine_hours_s& out) {
	for (size_t i = 0; i < ENGINE_HOURS_COUNT; i++) {
		out.seconds[i] = backupRamLoad((backup_ram_e)((int)backup_ram_e::EngineHours0 + i));
	}
	out.crc = backupRamLoad(backup_ram_e::EngineHoursCrc);
	return out.isValid();
}

static void saveToBackup(const engine_hours_s& hours) {
	for (size_t i = 0; i < ENGINE_HOURS_COUNT; i++) {
		backupRamSave((backup_ram_e)((int)backup_ram_e::EngineHours0 + i), hours.seconds[i]);
	}
	backupRamSave(backup_ram_e::EngineHoursCrc, hours.crc);
}

#else // ENGINE_HOURS_BACKUP_REGISTERS

// Simulator/unit tests: static RAM survives our simulated power cycles
static engine_hours_s backupSimulation{};

static bool loadFromBackup(engine_hours_s& out) {
	out = backupSimulation;
	return out.isValid();
}

static void saveToBackup(const engine_hours_s& hours) {
	backupSimulation = hours;
}

#if EFI_UNIT_TEST
void engineHoursLoseBackupForTest() {
	backupSimulation = {};
}
#endif

#endif // ENGINE_HOURS_BACKUP_REGISTERS

#if ENGINE_HOURS_FLASH_LOG

#if EFI_UNIT_TEST
static class : public EngineHoursLogMemory {
public:
	size_t getSize() const override {
		return m_records * sizeof(engine_hours_s);
	}

	void read(size_t offset, engine_hours_s& record) const override {
		memcpy(&record, m_flash + offset, sizeof(record));
	}

	bool write(size_t offset, const engine_hours_s& record) override {
		for (size_t i = 0; i < sizeof(record) && m_bytesUntilPowerLoss > 0; i++, m_bytesUntilPowerLoss--) {
			m_flash[offset + i] &= reinterpret_cast<const uint8_t*>(&record)[i];
		}
		return true;
	}

	void erase() {
		memset(m_flash, 0xFF, sizeof(m_flash));
	}

	size_t m_records = 100;
	size_t m_bytesUntilPowerLoss = SIZE_MAX;

private:
	uint8_t m_flash[100 * sizeof(engine_hours_s)];
} flashLogMemory;

// what the last burn has stored
static engine_hours_s burnedCopySimulation{};

void engineHoursEraseFlashForTest() {
	flashLogMemory.erase();
	burnedCopySimulation = {};
	flashCopySimulation = {};
}

void engineHoursBurnForTest() {
	burnedCopySimulation = flashCopySimulation;
	flashLogMemory.erase();
}

void engineHoursSetLogSizeForTest(size_t records) {
	flashLogMemory.m_records = records;
}

void engineHoursSetPowerLossForTest(size_t bytes) {
	flashLogMemory.m_bytesUntilPowerLoss = bytes;
}
#else // EFI_UNIT_TEST
#include "flash_int.h"

#define FLASH_LOG_OFFSET (64 * 1024)
#define FLASH_LOG_SIZE (64 * 1024)

static_assert(sizeof(persistent_config_container_s) <= FLASH_LOG_OFFSET, "no room for the engine hours behind the settings");

static class : public EngineHoursLogMemory {
public:
	size_t getSize() const override {
		// chips with 512K do not have a second copy of the settings
		return getFlashAddrSecondCopy() == 0 ? 0 : FLASH_LOG_SIZE;
	}

	void read(size_t offset, engine_hours_s& record) const override {
		intFlashRead(getFlashAddrSecondCopy() + FLASH_LOG_OFFSET + offset, reinterpret_cast<char*>(&record), sizeof(record));
	}

	bool write(size_t offset, const engine_hours_s& record) override {
		return intFlashWrite(getFlashAddrSecondCopy() + FLASH_LOG_OFFSET + offset,
			reinterpret_cast<const char*>(&record), sizeof(record)) == FLASH_RETURN_SUCCESS;
	}
} flashLogMemory;
#endif // EFI_UNIT_TEST

static EngineHoursLog flashLog(flashLogMemory);
#endif // ENGINE_HOURS_FLASH_LOG

// Latest copy in flash
static bool loadFromFlash(engine_hours_s& out) {
#if ENGINE_HOURS_FLASH_LOG
	// a burn erases the log, so whatever is in the log is newer than the copy inside the settings
	if (flashLog.findLast(out)) {
		return true;
	}
#endif // ENGINE_HOURS_FLASH_LOG
#if EFI_UNIT_TEST
	out = burnedCopySimulation;
#else
	out = engineHoursFlashCopy();
#endif
	return out.isValid();
}

static bool isFlashCopyAllowed() {
	if (!engine->rpmCalculator.isStopped() || enginePins.starterControl.getLogicValue()) {
		return false;
	}
#if EFI_SHAFT_POSITION_INPUT
	return engine->triggerCentral.getSecondsSinceTriggerEvent(getTimeNowNt()) >= NO_FLASH_COPY_AFTER_ENGINE_MOVED_S;
#else
	return true;
#endif // EFI_SHAFT_POSITION_INPUT
}

void EngineHours::init() {
	engine_hours_s fromBackup;
	engine_hours_s fromFlash;
	bool isFlashValid = loadFromFlash(fromFlash);

	if (loadFromBackup(fromBackup)) {
		m_hours = fromBackup;
	} else if (isFlashValid) {
		efiPrintf("Engine hours: backup registers lost, restoring from flash copy");
		m_hours = fromFlash;
	} else {
		efiPrintf("Engine hours: no valid data, starting from zero");
		m_hours = {};
	}
	m_hours.updateCrc();

	if (isFlashValid) {
		m_lastFlashSave = fromFlash;
	} else {
		m_lastFlashSave = {};
	}

	storeToBackup();
	m_timer.reset();
	m_fractionalSeconds = 0;
	m_isInitialized = true;
}

void EngineHours::storeToBackup() {
	saveToBackup(m_hours);
	// keep RAM copy current so any configuration burn also stores recent values
	engineHoursFlashCopy() = m_hours;
}

bool EngineHours::isFlashCopyOutdated() const {
	if (m_isSaveRequested) {
		return true;
	}

	for (size_t i = 0; i < ENGINE_HOURS_COUNT; i++) {
		uint32_t current = m_hours.seconds[i];
		uint32_t saved = m_lastFlashSave.seconds[i];
		// counter went down means it was reset, persist this as well
		if (current < saved || current - saved >= FLASH_SAVE_THRESHOLD_S) {
			return true;
		}
	}
	return false;
}

void EngineHours::updateFlashCopy() {
	if (!isFlashCopyOutdated() || !isFlashCopyAllowed()) {
		// next callback tries again
		return;
	}

	engineHoursFlashCopy() = m_hours;

#if ENGINE_HOURS_FLASH_LOG && EFI_UNIT_TEST
	writeFlashRecord();
#elif ENGINE_HOURS_FLASH_LOG
	if (!storageRequestWriteID(EFI_ENGINE_HOURS_RECORD_ID, /*forced*/true)) {
		// queue is full, next callback tries again
		return;
	}
#else
	requestSettingsWrite();
#endif // ENGINE_HOURS_FLASH_LOG

	m_lastFlashSave = m_hours;
	m_isSaveRequested = false;
	flashSaveCounter++;
}

bool EngineHours::needsDelayedShutoff() {
#if ENGINE_HOURS_FLASH_LOG
	return m_isInitialized && isFlashCopyOutdated() && !m_ignitionTimer.hasElapsedSec(MAX_DELAYED_SHUTOFF_S);
#else
	// the main relay does not wait for a complete settings write
	return false;
#endif // ENGINE_HOURS_FLASH_LOG
}

void EngineHours::requestSettingsWrite() {
	settingsWriteCounter++;
#if EFI_CONFIGURATION_STORAGE
	// postponed by the storage manager until the engine is stopped and nobody is about to start it
	setNeedToWriteConfiguration();
#endif // EFI_CONFIGURATION_STORAGE
}

void EngineHours::writeFlashRecord() {
#if ENGINE_HOURS_FLASH_LOG
	engine_hours_s record;
	{
#if EFI_PROD_CODE
		chibios_rt::CriticalSectionLocker csl;
#endif // EFI_PROD_CODE
		record = engineHoursFlashCopy();
	}

	if (!flashLog.append(record)) {
		// log is full after more than two thousand records without any burn, or this chip has no room for it
		requestSettingsWrite();
	}
#endif // ENGINE_HOURS_FLASH_LOG
}

void EngineHours::onSlowCallback() {
	if (!m_isInitialized) {
		init();
	}

	if (isIgnVoltage()) {
		m_ignitionTimer.reset();
	}

	float dt = m_timer.getElapsedSecondsAndReset(getTimeNowNt());
	bool isStopped = engine->rpmCalculator.isStopped();

	if (!isStopped) {
		m_fractionalSeconds += std::min(dt, MAX_TIME_STEP_S);

		if (m_fractionalSeconds >= 1) {
			uint32_t wholeSeconds = (uint32_t)m_fractionalSeconds;
			m_fractionalSeconds -= wholeSeconds;

			for (size_t i = 0; i < ENGINE_HOURS_COUNT; i++) {
				m_hours.seconds[i] += wholeSeconds;
			}
			m_hours.updateCrc();
			storeToBackup();
		}
	} else {
		updateFlashCopy();
	}

#if EFI_TUNER_STUDIO
	engine->outputChannels.hours_1 = getHours((size_t)engine_hours_counter_e::Counter1);
	engine->outputChannels.hours_2 = getHours((size_t)engine_hours_counter_e::Counter2);
	engine->outputChannels.hours_3 = getHours((size_t)engine_hours_counter_e::Counter3);
	engine->outputChannels.hours_4 = getHours((size_t)engine_hours_counter_e::Counter4);
	engine->outputChannels.hours_5 = getHours((size_t)engine_hours_counter_e::Counter5);
#endif // EFI_TUNER_STUDIO
}

void EngineHours::reset(size_t index) {
	if (index >= ENGINE_HOURS_COUNT) {
		efiPrintf("Engine hours: invalid counter %d", (int)index);
		return;
	}
	if (!engine->rpmCalculator.isStopped()) {
		efiPrintf("Engine hours: reset refused while engine is running");
		return;
	}
	if (!m_isInitialized) {
		init();
	}

	efiPrintf("Engine hours: reset counter %d (was %lu s)", (int)index, (unsigned long)m_hours.seconds[index]);
	m_hours.seconds[index] = 0;
	m_hours.updateCrc();
	storeToBackup();
	m_isSaveRequested = true;
	updateFlashCopy();
}

void EngineHours::requestFlashSave() {
	if (!m_isInitialized) {
		init();
	}
	m_isSaveRequested = true;
	updateFlashCopy();
}

uint32_t EngineHours::getSeconds(size_t index) const {
	return index < ENGINE_HOURS_COUNT ? m_hours.seconds[index] : 0;
}

float EngineHours::getHours(size_t index) const {
	return getSeconds(index) / 3600.0f;
}

void handleEngineHoursCommand(uint16_t index) {
	if (index == ENGINE_HOURS_CMD_SAVE) {
		engine->module<EngineHours>()->requestFlashSave();
	} else {
		engine->module<EngineHours>()->reset(index);
	}
}

static void printEngineHours() {
	for (size_t i = 0; i < ENGINE_HOURS_COUNT; i++) {
		uint32_t s = engine->module<EngineHours>()->getSeconds(i);
		efiPrintf("Hour counter %d: %lu s = %.2f h", (int)i + 1, (unsigned long)s, s / 3600.0f);
	}
}

static void resetEngineHours(int index) {
	engine->module<EngineHours>()->reset(index);
}

void initEngineHours() {
	addConsoleAction("enginehours", printEngineHours);
	addConsoleActionI("enginehoursreset", resetEngineHours);
}
