/**
 * @file engine_hours_log.cpp
 *
 * See engine_hours_log.h
 */

#include "pch.h"

#include "engine_hours_log.h"

// a slot which did not take its data is lost, use the next one
#define APPEND_ATTEMPTS 3

static bool isBlank(const engine_hours_s& record) {
	for (size_t i = 0; i < ENGINE_HOURS_COUNT; i++) {
		if (record.seconds[i] != 0xFFFFFFFF) {
			return false;
		}
	}
	return record.crc == 0xFFFFFFFF;
}

size_t EngineHoursLog::getUsedSlotCount() const {
	size_t count = getSlotCount();
	engine_hours_s record;

	for (size_t i = 0; i < count; i++) {
		m_memory.read(i * sizeof(record), record);
		if (isBlank(record)) {
			return i;
		}
	}
	return count;
}

bool EngineHoursLog::findLast(engine_hours_s& result) const {
	// newest first, records which were cut off by a power loss are not valid and do not count
	for (size_t i = getUsedSlotCount(); i > 0; i--) {
		engine_hours_s record;
		m_memory.read((i - 1) * sizeof(record), record);
		if (record.isValid()) {
			result = record;
			return true;
		}
	}
	return false;
}

bool EngineHoursLog::append(const engine_hours_s& record) {
	size_t slot = getUsedSlotCount();

	for (int attempt = 0; attempt < APPEND_ATTEMPTS && slot < getSlotCount(); attempt++, slot++) {
		engine_hours_s check;
		bool isWritten = m_memory.write(slot * sizeof(record), record);
		m_memory.read(slot * sizeof(record), check);

		if (isWritten && memcmp(&check, &record, sizeof(record)) == 0) {
			return true;
		}
	}
	return false;
}
