#include "pch.h"

#include "engine_hours.h"
#include "engine_hours_log.h"
#include "storage.h"

#include <vector>

// see test_flash.cpp
extern bool canFlashWhileRunning;

static void runFor(EngineHours* dut, int seconds) {
	// slow callback is approx 20Hz, 0.5s steps are enough here
	for (int i = 0; i < seconds * 2; i++) {
		advanceTimeUs(500'000);
		dut->onSlowCallback();
	}
}

static EngineHours* setupEngineHours() {
	engineHoursLoseBackupForTest();
	engineHoursEraseFlashForTest();
	engineHoursSetLogSizeForTest(100);
	engineHoursSetPowerLossForTest(SIZE_MAX);

	auto& dut = engine->module<EngineHours>().unmock();
	dut.resetForTest();
	dut.flashSaveCounter = 0;
	dut.settingsWriteCounter = 0;
	dut.onSlowCallback();
	return &dut;
}

static void setIgnition(bool isOn) {
	Sensor::setMockValue(SensorType::BatteryVoltage, isOn ? 12 : 0);
	engine->module<IgnitionController>().unmock().onSlowCallback();
}

// supply is gone while the engine is still turning: the firmware never sees a stopped engine. Then ignition on again
static void powerCycle(EngineHours* dut) {
	setIgnition(false);
	advanceTimeUs(1'000'000);
	setIgnition(false);
	engine->rpmCalculator.setRpmValue(0);
	dut->resetForTest();
	setIgnition(true);
	dut->onSlowCallback();
}

TEST(EngineHours, CountsOnlyWhileEngineTurns) {
	EngineTestHelper eth(engine_type_e::TEST_ENGINE);
	auto dut = setupEngineHours();

	engine->rpmCalculator.setRpmValue(0);
	runFor(dut, 100);
	EXPECT_EQ(0u, dut->getSeconds(0));

	engine->rpmCalculator.setRpmValue(3000);
	runFor(dut, 100);
	for (size_t i = 0; i < ENGINE_HOURS_COUNT; i++) {
		EXPECT_NEAR(100, dut->getSeconds(i), 1);
	}
	EXPECT_NEAR(100 / 3600.0f, dut->getHours(4), 0.001f);

	engine->rpmCalculator.setRpmValue(0);
	runFor(dut, 100);
	EXPECT_NEAR(100, dut->getSeconds(4), 1);
}

TEST(EngineHours, SurvivesPowerCycleViaBackupRegisters) {
	EngineTestHelper eth(engine_type_e::TEST_ENGINE);
	auto dut = setupEngineHours();

	engine->rpmCalculator.setRpmValue(3000);
	runFor(dut, 600);
	uint32_t before = dut->getSeconds(4);
	EXPECT_NEAR(600, before, 1);

	// power cycle, flash copy is zero but backup registers are valid
	dut->resetForTest();
	engine->rpmCalculator.setRpmValue(0);
	dut->onSlowCallback();
	EXPECT_EQ(before, dut->getSeconds(4));
}

TEST(EngineHours, FlashCopyWhenBackupLost) {
	EngineTestHelper eth(engine_type_e::TEST_ENGINE);
	auto dut = setupEngineHours();

	engine->rpmCalculator.setRpmValue(3000);
	runFor(dut, 2000);
	// no flash write while running
	EXPECT_EQ(0u, dut->flashSaveCounter);

	engine->rpmCalculator.setRpmValue(0);
	dut->onSlowCallback();
	EXPECT_EQ(1u, dut->flashSaveCounter);
	uint32_t saved = dut->getSeconds(4);

	// not again without more running
	runFor(dut, 10);
	EXPECT_EQ(1u, dut->flashSaveCounter);

	// a few seconds are enough for the next record
	engine->rpmCalculator.setRpmValue(3000);
	runFor(dut, 10);
	engine->rpmCalculator.setRpmValue(0);
	runFor(dut, 1);
	EXPECT_EQ(2u, dut->flashSaveCounter);

	// backup battery lost + power cycle: latest record
	engineHoursLoseBackupForTest();
	powerCycle(dut);
	EXPECT_NEAR(saved + 10, dut->getSeconds(4), 1);

	// none of this has frozen the CPU for the settings
	EXPECT_EQ(0u, dut->settingsWriteCounter);
}

// ignition key stops the engine and takes the supply away at the same time, every time
TEST(EngineHours, FlashCopyWithoutMainRelay) {
	EngineTestHelper eth(engine_type_e::TEST_ENGINE);
	auto dut = setupEngineHours();
	powerCycle(dut);
	EXPECT_EQ(0u, dut->flashSaveCounter);

	for (unsigned ride = 1; ride <= 3; ride++) {
		engine->rpmCalculator.setRpmValue(3000);
		runFor(dut, 500);
		// nothing saved during the ride
		EXPECT_EQ(ride - 1, dut->flashSaveCounter);

		// first callback after ignition on, the rider might start right away
		powerCycle(dut);
		EXPECT_NEAR(500 * ride, dut->getSeconds(4), ride);
		EXPECT_EQ(ride, dut->flashSaveCounter);
	}

	// battery empty after another ride: only this one is missing
	engine->rpmCalculator.setRpmValue(3000);
	runFor(dut, 500);
	engineHoursLoseBackupForTest();
	powerCycle(dut);
	EXPECT_NEAR(1500, dut->getSeconds(4), 3);

	EXPECT_EQ(0u, dut->settingsWriteCounter);
}

// the starter motor pulls the supply down while the record after ignition on is written
TEST(EngineHours, PowerLossDuringFlashCopy) {
	for (size_t bytes : { 0u, 1u, 4u, 10u, 20u, 23u }) {
		EngineTestHelper eth(engine_type_e::TEST_ENGINE);
		auto dut = setupEngineHours();

		engine->rpmCalculator.setRpmValue(3000);
		runFor(dut, 300);
		powerCycle(dut);

		engine->rpmCalculator.setRpmValue(3000);
		runFor(dut, 200);
		engineHoursSetPowerLossForTest(bytes);
		powerCycle(dut);
		engineHoursSetPowerLossForTest(SIZE_MAX);
		// whatever was requested after the power loss never happened
		dut->settingsWriteCounter = 0;

		// battery empty as well: the record before is still good
		auto backup = engineHoursFlashCopy();
		engineHoursLoseBackupForTest();
		powerCycle(dut);
		EXPECT_NEAR(300, dut->getSeconds(4), 1) << bytes;
		EXPECT_NEAR(500, backup.seconds[4], 2);

		// and the log still accepts the next one
		engine->rpmCalculator.setRpmValue(3000);
		runFor(dut, 100);
		powerCycle(dut);
		engineHoursLoseBackupForTest();
		powerCycle(dut);
		EXPECT_NEAR(400, dut->getSeconds(4), 2) << bytes;
		EXPECT_EQ(0u, dut->settingsWriteCounter);
	}
}

// Making room in a full log means writing all settings. This must not get in the way of a start
TEST(EngineHours, FullLogDoesNotFreezeTheStart) {
	EngineTestHelper eth(engine_type_e::TEST_ENGINE);
	canFlashWhileRunning = false;
	auto dut = setupEngineHours();
	engineHoursSetLogSizeForTest(0);
	auto isFreezePossible = [dut]() {
		engine->module<IgnitionController>()->onSlowCallback();
		dut->onSlowCallback();
		return storageAllowWriteID(EFI_SETTINGS_RECORD_ID);
	};
	auto isFreezePossibleWithin = [&](int seconds) {
		bool result = false;
		for (int i = 0; i < seconds * 2; i++) {
			advanceTimeUs(500'000);
			result |= isFreezePossible();
		}
		return result;
	};

	for (unsigned ride = 1; ride <= 3; ride++) {
		// ignition on, a few seconds, start, ride, ignition off
		powerCycle(dut);
		EXPECT_EQ(ride - 1, dut->settingsWriteCounter);
		EXPECT_FALSE(isFreezePossibleWithin(5));
		eth.fireRise(0);
		engine->rpmCalculator.setRpmValue(0);
		EXPECT_FALSE(isFreezePossible());
		engine->rpmCalculator.setRpmValue(3000);
		EXPECT_FALSE(isFreezePossibleWithin(60));
	}

	// Main relay keeps the supply. Not now: the relay will drop soon, or somebody switches the ignition on again
	setIgnition(false);
	engine->rpmCalculator.setRpmValue(0);
	EXPECT_FALSE(isFreezePossibleWithin(7));
	setIgnition(true);
	EXPECT_FALSE(isFreezePossibleWithin(9));

	// ignition is on for a while and nobody wants to start
	EXPECT_TRUE(isFreezePossibleWithin(2));
	canFlashWhileRunning = true;
}

TEST(EngineHours, MainRelayWaitsForFlashCopy) {
	EngineTestHelper eth(engine_type_e::TEST_ENGINE);
	auto dut = setupEngineHours();
	powerCycle(dut);

	// nothing to save
	setIgnition(false);
	EXPECT_FALSE(dut->needsDelayedShutoff());

	setIgnition(true);
	engine->rpmCalculator.setRpmValue(3000);
	runFor(dut, 100);

	// key is off, engine still turns
	setIgnition(false);
	runFor(dut, 1);
	EXPECT_TRUE(dut->needsDelayedShutoff());
	EXPECT_EQ(0u, dut->flashSaveCounter);

	engine->rpmCalculator.setRpmValue(0);
	runFor(dut, 1);
	EXPECT_EQ(1u, dut->flashSaveCounter);
	EXPECT_FALSE(dut->needsDelayedShutoff());

	// does not drain the battery if the engine never stops for whatever reason
	setIgnition(true);
	engine->rpmCalculator.setRpmValue(3000);
	runFor(dut, 100);
	setIgnition(false);
	runFor(dut, 5);
	EXPECT_TRUE(dut->needsDelayedShutoff());
	runFor(dut, 2);
	EXPECT_FALSE(dut->needsDelayedShutoff());
}

TEST(EngineHours, NoFlashAccessWhileCranking) {
	EngineTestHelper eth(engine_type_e::TEST_ENGINE);
	auto dut = setupEngineHours();

	engine->rpmCalculator.setRpmValue(3000);
	runFor(dut, 100);

	// RPM is gone, but there are still trigger events
	engine->rpmCalculator.setRpmValue(0);
	eth.fireRise(0);
	runFor(dut, 1);
	EXPECT_EQ(0u, dut->flashSaveCounter);

	// starter is on, but the crank does not turn yet
	enginePins.starterControl.setValue(true);
	runFor(dut, 5);
	EXPECT_EQ(0u, dut->flashSaveCounter);
	enginePins.starterControl.setValue(false);

	dut->onSlowCallback();
	EXPECT_EQ(1u, dut->flashSaveCounter);
}

// also counts for the commands
TEST(EngineHours, NoResetInFlashWhileCranking) {
	EngineTestHelper eth(engine_type_e::TEST_ENGINE);
	auto dut = setupEngineHours();

	engine->rpmCalculator.setRpmValue(3000);
	runFor(dut, 100);
	engine->rpmCalculator.setRpmValue(0);
	eth.fireRise(0);

	handleEngineHoursCommand(1);
	EXPECT_EQ(0u, dut->getSeconds(1));
	EXPECT_EQ(0u, dut->flashSaveCounter);

	// not forgotten
	runFor(dut, 3);
	EXPECT_EQ(1u, dut->flashSaveCounter);
}

TEST(EngineHours, BurnErasesTheLog) {
	EngineTestHelper eth(engine_type_e::TEST_ENGINE);
	auto dut = setupEngineHours();

	engine->rpmCalculator.setRpmValue(3000);
	runFor(dut, 500);
	engine->rpmCalculator.setRpmValue(0);
	runFor(dut, 2);

	// the settings contain the counters, there is nothing else in flash now
	engineHoursBurnForTest();
	engineHoursLoseBackupForTest();
	powerCycle(dut);
	EXPECT_NEAR(500, dut->getSeconds(4), 1);

	// a record after the burn is newer than the settings
	engine->rpmCalculator.setRpmValue(3000);
	runFor(dut, 100);
	engine->rpmCalculator.setRpmValue(0);
	runFor(dut, 2);
	engineHoursLoseBackupForTest();
	powerCycle(dut);
	EXPECT_NEAR(600, dut->getSeconds(4), 2);
}

TEST(EngineHours, FullLogNeedsSettingsWrite) {
	EngineTestHelper eth(engine_type_e::TEST_ENGINE);
	auto dut = setupEngineHours();
	engineHoursSetLogSizeForTest(3);

	for (int i = 1; i <= 4; i++) {
		EXPECT_EQ(0u, dut->settingsWriteCounter);
		engine->rpmCalculator.setRpmValue(3000);
		runFor(dut, 10);
		engine->rpmCalculator.setRpmValue(0);
		runFor(dut, 2);
	}
	EXPECT_EQ(1u, dut->settingsWriteCounter);

	// chip without room for the log: same, and the copy inside the settings is used
	engineHoursEraseFlashForTest();
	engineHoursSetLogSizeForTest(0);
	dut->requestFlashSave();
	EXPECT_EQ(2u, dut->settingsWriteCounter);
	engineHoursBurnForTest();
	uint32_t seconds = dut->getSeconds(4);
	engineHoursLoseBackupForTest();
	powerCycle(dut);
	EXPECT_EQ(seconds, dut->getSeconds(4));
}

namespace {
// flash: programming clears bits, only erasing sets them
struct TestLogMemory : public EngineHoursLogMemory {
	std::vector<uint8_t> flash = std::vector<uint8_t>(4 * sizeof(engine_hours_s), 0xFF);
	// supply is gone after this number of bits
	size_t budget = SIZE_MAX;

	size_t getSize() const override {
		return flash.size();
	}

	void read(size_t offset, engine_hours_s& record) const override {
		ASSERT_LE(offset + sizeof(record), flash.size());
		memcpy(&record, &flash[offset], sizeof(record));
	}

	bool write(size_t offset, const engine_hours_s& record) override {
		EXPECT_LE(offset + sizeof(record), flash.size());
		for (size_t i = 0; i < 8 * sizeof(record) && budget > 0; i++, budget--) {
			if ((reinterpret_cast<const uint8_t*>(&record)[i / 8] & (1 << (i % 8))) == 0) {
				flash[offset + i / 8] &= ~(1 << (i % 8));
			}
		}
		return true;
	}
};
}

static engine_hours_s makeRecord(uint32_t seconds) {
	engine_hours_s record{};
	for (auto& s : record.seconds) {
		s = seconds;
	}
	record.updateCrc();
	return record;
}

TEST(EngineHours, FlashLog) {
	TestLogMemory memory;
	EngineHoursLog dut(memory);
	engine_hours_s result;

	EXPECT_FALSE(dut.findLast(result));

	ASSERT_TRUE(dut.append(makeRecord(100)));
	ASSERT_TRUE(dut.findLast(result));
	EXPECT_EQ(100u, result.seconds[0]);

	// newest one counts, not the highest one: a counter was reset
	ASSERT_TRUE(dut.append(makeRecord(0)));
	ASSERT_TRUE(dut.findLast(result));
	EXPECT_EQ(0u, result.seconds[0]);

	// power loss in the middle of a record: previous one is still there
	memory.budget = 80;
	dut.append(makeRecord(200));
	EngineHoursLog afterPowerUp(memory);
	ASSERT_TRUE(afterPowerUp.findLast(result));
	EXPECT_EQ(0u, result.seconds[0]);

	// the damaged slot is not used again
	memory.budget = SIZE_MAX;
	ASSERT_TRUE(afterPowerUp.append(makeRecord(300)));
	ASSERT_TRUE(afterPowerUp.findLast(result));
	EXPECT_EQ(300u, result.seconds[0]);

	// full
	EXPECT_FALSE(afterPowerUp.append(makeRecord(400)));
	ASSERT_TRUE(afterPowerUp.findLast(result));
	EXPECT_EQ(300u, result.seconds[0]);
}

// power loss after every single bit of a record
TEST(EngineHours, FlashLogPowerLoss) {
	auto interrupted = makeRecord(200);

	for (size_t bits = 0; bits < 8 * sizeof(engine_hours_s); bits++) {
		TestLogMemory memory;
		engine_hours_s result;
		ASSERT_TRUE(EngineHoursLog(memory).append(makeRecord(100)));

		memory.budget = bits;
		EngineHoursLog(memory).append(interrupted);
		memory.budget = SIZE_MAX;

		// after power up: either the previous record or, if only ones were missing, a complete new one
		bool isComplete = memcmp(&memory.flash[sizeof(engine_hours_s)], &interrupted, sizeof(interrupted)) == 0;
		EngineHoursLog dut(memory);
		ASSERT_TRUE(dut.findLast(result));
		EXPECT_EQ(isComplete ? 200u : 100u, result.seconds[0]) << bits;
		// nothing but the last byte of the CRC can be complete too early
		EXPECT_TRUE(!isComplete || bits > 8 * (sizeof(engine_hours_s) - 1)) << bits;

		ASSERT_TRUE(dut.append(makeRecord(300)));
		ASSERT_TRUE(dut.findLast(result));
		EXPECT_EQ(300u, result.seconds[0]) << bits;
	}
}

TEST(EngineHours, ResetSingleCounter) {
	EngineTestHelper eth(engine_type_e::TEST_ENGINE);
	auto dut = setupEngineHours();

	engine->rpmCalculator.setRpmValue(3000);
	runFor(dut, 300);

	// refused while running
	handleEngineHoursCommand(1);
	EXPECT_NEAR(300, dut->getSeconds(1), 1);

	engine->rpmCalculator.setRpmValue(0);
	handleEngineHoursCommand(1);
	EXPECT_EQ(0u, dut->getSeconds(1));
	EXPECT_NEAR(300, dut->getSeconds(0), 1);
	EXPECT_NEAR(300, dut->getSeconds(4), 1);
	// reset is persisted to flash immediately
	EXPECT_EQ(1u, dut->flashSaveCounter);
	engineHoursLoseBackupForTest();

	// reset survives power cycle
	dut->resetForTest();
	dut->onSlowCallback();
	EXPECT_EQ(0u, dut->getSeconds(1));

	// invalid index is ignored
	handleEngineHoursCommand(7);
	EXPECT_NEAR(300, dut->getSeconds(0), 1);

	// explicit save
	handleEngineHoursCommand(ENGINE_HOURS_CMD_SAVE);
	EXPECT_EQ(2u, dut->flashSaveCounter);
}
