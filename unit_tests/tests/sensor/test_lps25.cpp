/**
 * @file test_lps25.cpp
 *
 * LPS22HB, LPS22HH and LPS25HB against a register model of the chip.
 *
 * The driver uses the bit-banged I2C class directly, so the driver source is included here with a fake bus of the same name in a
 * namespace. Upstream rusEFI has a file with this name for its newer i2cBus interface: take that one when merging.
 */

#include "pch.h"
#include "i2c_bb.h"

#include <vector>

namespace lps25_test {

// what is on the bus, shared by all instances of the fake
static struct {
	uint8_t registers[128];
	std::vector<std::pair<uint8_t, uint8_t>> writes;
} chip;

class BitbangI2c {
public:
	bool init(brain_pin_e, brain_pin_e) {
		return true;
	}

	void writeRead(uint8_t addr, const uint8_t* writeData, size_t writeSize, uint8_t* readData, size_t readSize) {
		EXPECT_EQ(0x5C, addr);
		EXPECT_EQ(1u, writeSize);
		// the top bit of the register address has no meaning on LPS22 and asks for auto increment on LPS25
		uint8_t reg = writeData[0] & 0x7F;
		for (size_t i = 0; i < readSize; i++) {
			readData[i] = chip.registers[reg + i];
		}
	}

	uint8_t readRegister(uint8_t addr, uint8_t reg) {
		uint8_t value;
		writeRead(addr, &reg, 1, &value, 1);
		return value;
	}

	void writeRegister(uint8_t addr, uint8_t reg, uint8_t value) {
		EXPECT_EQ(0x5C, addr);
		chip.writes.push_back({ reg, value });
		chip.registers[reg] = value;
	}
};

#include "../../../firmware/hw_layer/sensors/lps25.cpp"

} // namespace lps25_test

using lps25_test::chip;

static void setupChip(uint8_t whoAmI) {
	chip = {};
	chip.registers[0x0F] = whoAmI;
	// pressure and temperature data available
	chip.registers[0x27] = 0x03;
}

static void setPressure(float kPa) {
	// 4096 LSB/hPa on all three chips
	uint32_t counts = kPa * 10 * 4096;
	chip.registers[0x28] = counts;
	chip.registers[0x29] = counts >> 8;
	chip.registers[0x2A] = counts >> 16;
}

// LPS22HB and LPS22HH: control register 1 at 0x10
static void testLps22(uint8_t whoAmI) {
	setupChip(whoAmI);
	lps25_test::Lps25 dut;
	ASSERT_TRUE(dut.init(Gpio::B10, Gpio::B11));
	EXPECT_TRUE(dut.hasInit());

	// Only this one register is written. Everything else is chip specific, for example CTRL_REG2 0x11 where the bits for FIFO and
	// 'I2C disable' of the LPS22HB became interrupt polarity and 'must be zero' on the LPS22HH
	ASSERT_EQ(1u, chip.writes.size());
	EXPECT_EQ(0x10, chip.writes[0].first);
	uint8_t cr1 = chip.writes[0].second;
	EXPECT_EQ(0, cr1 & 0x80);				// has to stay zero
	EXPECT_EQ(4, (cr1 >> 4) & 7);			// 50 Hz on both, faster than the 20 Hz we read with
	EXPECT_EQ(0, cr1 & 0x08);				// low pass filter off
	EXPECT_EQ(0, cr1 & 0x01);				// SPI mode bit, not used

	for (float kPa : { 101.325f, 91.0f, 54.0f }) {
		setPressure(kPa);
		EXPECT_NEAR(kPa, dut.readPressureKpa().value_or(-1), 0.001f);
	}

	// nothing measured yet
	chip.registers[0x27] = 0;
	EXPECT_FALSE(dut.readPressureKpa());
	chip.registers[0x27] = 0x03;

	// not a place to run an engine
	setPressure(30);
	EXPECT_FALSE(dut.readPressureKpa());
}

TEST(Lps25, Lps22hb) {
	testLps22(0xB1);
}

TEST(Lps25, Lps22hh) {
	testLps22(0xB3);
}

TEST(Lps25, Lps25hb) {
	setupChip(0xBD);
	lps25_test::Lps25 dut;
	ASSERT_TRUE(dut.init(Gpio::B10, Gpio::B11));

	ASSERT_EQ(1u, chip.writes.size());
	EXPECT_EQ(0x20, chip.writes[0].first);
	EXPECT_EQ(0x80, chip.writes[0].second & 0x80);	// power up

	setPressure(100);
	EXPECT_NEAR(100, dut.readPressureKpa().value_or(-1), 0.001f);
}

TEST(Lps25, UnknownChip) {
	// 0xFF: nobody on the bus. 0xB4: next member of the family, register map unknown
	for (uint8_t whoAmI : { 0x00, 0xFF, 0xB4 }) {
		setupChip(whoAmI);
		lps25_test::Lps25 dut;
		EXPECT_FALSE(dut.init(Gpio::B10, Gpio::B11));
		EXPECT_FALSE(dut.hasInit());
		EXPECT_TRUE(chip.writes.empty());
		EXPECT_FALSE(dut.readPressureKpa());
	}
}
