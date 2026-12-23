/**
 * @file engine_hours_log.h
 * @brief Flash copy of the engine hour counters: records appended to flash which is already erased
 *
 * Saving the settings erases two flash sectors and freezes an F4 for about two seconds. Programming the six words of one record takes
 * about 0.1 ms (0.6 ms worst case according to the data sheet), so it can be done every time the engine has stopped.
 *
 * The records live behind the settings in the same sector: a burn erases them, but it also stores the counters.
 */

#pragma once

#include "engine_hours_storage.h"

#include <cstddef>

// the erased piece of flash, a plain array in unit tests
class EngineHoursLogMemory {
public:
	// zero if this chip has no room for the log
	virtual size_t getSize() const = 0;
	virtual void read(size_t offset, engine_hours_s& record) const = 0;
	// can only clear bits, like flash does
	virtual bool write(size_t offset, const engine_hours_s& record) = 0;
};

class EngineHoursLog {
public:
	explicit EngineHoursLog(EngineHoursLogMemory& memory) : m_memory(memory) { }

	// Returns false if there is no valid record
	bool findLast(engine_hours_s& result) const;

	// Returns false if the log is full or does not accept data, only a burn of the settings helps then
	bool append(const engine_hours_s& record);

private:
	size_t getSlotCount() const {
		return m_memory.getSize() / sizeof(engine_hours_s);
	}

	// number of slots up to the first blank one
	size_t getUsedSlotCount() const;

	EngineHoursLogMemory& m_memory;
};
