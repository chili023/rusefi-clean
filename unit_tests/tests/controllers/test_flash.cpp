/*
 * @file test_flash.cpp
 *
 * @date: jul 15, 2025
 * @author FDSoftware
 */


#include "pch.h"
#include "storage.h"
#include "engine_test_helper.h"

bool canFlashWhileRunning = true;

bool mcuCanFlashWhileRunning() { return canFlashWhileRunning; }

TEST(Storage, AllowWriteID) {
    EngineTestHelper eth(engine_type_e::TEST_ENGINE);
    // see NoWriteAroundEngineStart for the first seconds after power up
    advanceTimeUs(11'000'000);
    engine->rpmCalculator.setStopSpinning();

    // Settings record with MCU that can flash while running
    engine->triggerCentral.directSelfStimulation = false;
    // Mock that MCU can flash while running
    canFlashWhileRunning = true;
    EXPECT_TRUE(storageAllowWriteID(EFI_SETTINGS_RECORD_ID));

    // Settings record with MCU that cannot flash while running,
    // but engine is in self-stimulation mode
    canFlashWhileRunning = false;
    engine->triggerCentral.directSelfStimulation = true;
    EXPECT_TRUE(storageAllowWriteID(EFI_SETTINGS_RECORD_ID));

    // Settings record with MCU that cannot flash while running,
    // engine not in self-stimulation but stopped
    engine->triggerCentral.directSelfStimulation = false;
    engine->rpmCalculator.setStopSpinning();
    EXPECT_TRUE(storageAllowWriteID(EFI_SETTINGS_RECORD_ID));

    // Settings record with MCU that cannot flash while running,
    // engine running (should not allow write)
    engine->rpmCalculator.setRpmValue(1000);
    EXPECT_FALSE(storageAllowWriteID(EFI_SETTINGS_RECORD_ID));

    // Non-settings record (should always allow write)
    EXPECT_TRUE(storageAllowWriteID(EFI_LTFT_RECORD_ID));
    EXPECT_TRUE(storageAllowWriteID((StorageItemId)123)); // Some random ID
}

// Writing the settings freezes the MCU for seconds: not while somebody is about to start the engine
TEST(Storage, NoWriteAroundEngineStart) {
    EngineTestHelper eth(engine_type_e::TEST_ENGINE);
    canFlashWhileRunning = false;
    auto& ignition = engine->module<IgnitionController>().unmock();

    // power up, voltage not known yet
    Sensor::setMockValue(SensorType::BatteryVoltage, 0);
    ignition.onSlowCallback();
    engine->rpmCalculator.setStopSpinning();
    EXPECT_FALSE(storageAllowWriteID(EFI_SETTINGS_RECORD_ID));

    // USB power only
    advanceTimeUs(11'000'000);
    ignition.onSlowCallback();
    EXPECT_TRUE(storageAllowWriteID(EFI_SETTINGS_RECORD_ID));

    // first seconds after ignition on
    Sensor::setMockValue(SensorType::BatteryVoltage, 12);
    ignition.onSlowCallback();
    EXPECT_FALSE(storageAllowWriteID(EFI_SETTINGS_RECORD_ID));
    advanceTimeUs(9'000'000);
    EXPECT_FALSE(storageAllowWriteID(EFI_SETTINGS_RECORD_ID));
    advanceTimeUs(2'000'000);
    EXPECT_TRUE(storageAllowWriteID(EFI_SETTINGS_RECORD_ID));
    // and it stays like this until something happens
    advanceTimeUs(1'000'000'000);
    ignition.onSlowCallback();
    EXPECT_TRUE(storageAllowWriteID(EFI_SETTINGS_RECORD_ID));

    // first tooth of a start: not running yet
    eth.fireRise(0);
    engine->rpmCalculator.setStopSpinning();
    EXPECT_TRUE(engine->rpmCalculator.isStopped());
    EXPECT_FALSE(storageAllowWriteID(EFI_SETTINGS_RECORD_ID));

    // engine has stalled, the next attempt usually comes right away
    advanceTimeUs(4'000'000);
    EXPECT_FALSE(storageAllowWriteID(EFI_SETTINGS_RECORD_ID));
    advanceTimeUs(2'000'000);
    EXPECT_TRUE(storageAllowWriteID(EFI_SETTINGS_RECORD_ID));

    // starter is on, but the crank does not turn yet
    enginePins.starterControl.setValue(true);
    EXPECT_FALSE(storageAllowWriteID(EFI_SETTINGS_RECORD_ID));
    enginePins.starterControl.setValue(false);
    ignition.onSlowCallback();
    EXPECT_TRUE(storageAllowWriteID(EFI_SETTINGS_RECORD_ID));

    // ignition off: main relay drops soon, or the ignition is switched on again
    Sensor::setMockValue(SensorType::BatteryVoltage, 0);
    EXPECT_FALSE(storageAllowWriteID(EFI_SETTINGS_RECORD_ID));
    advanceTimeUs(9'000'000);
    ignition.onSlowCallback();
    EXPECT_FALSE(storageAllowWriteID(EFI_SETTINGS_RECORD_ID));
    // still alive: USB power
    advanceTimeUs(2'000'000);
    ignition.onSlowCallback();
    EXPECT_TRUE(storageAllowWriteID(EFI_SETTINGS_RECORD_ID));
}
