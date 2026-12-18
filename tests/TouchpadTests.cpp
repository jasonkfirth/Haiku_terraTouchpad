/*
 * Project: Haiku Terra Touchpad Port
 * File: TouchpadTests.cpp
 * Purpose: exercise production parsing and transport without a physical pad.
 * Responsibilities: malformed input, gesture sequences, ioctl copies and faults.
 * This file does not emulate the Haiku kernel ABI or certify real hardware.
 * Distributed under the terms of the MIT license.
 */
#include "ELANDevice.h"
#include "ELANReport.h"
#include "movement_maker.h"
#include <elan_touchpad.h>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <thread>

static unsigned sChecks = 0;
#define CHECK(expression) do { sChecks++; if (!(expression)) { \
	std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expression); \
	std::exit(1); } } while (0)

static bigtime_t sNow = 1000000;
static bool sCopyFails = false;
static unsigned sCopies = 0;
static bool sInterruptSleep = false;
bool gValidUserAddress = true;
void test_dprintf(const char*, ...) {}

bigtime_t system_time() { return sNow; }
status_t snooze(bigtime_t delay)
{
	CHECK(delay > 0 && delay <= 100000);
	if (sInterruptSleep)
		return B_INTERRUPTED;
	sNow += delay;
	return B_OK;
}
status_t user_memcpy(void* target, const void* source, size_t size)
{
	sCopies++;
	if (sCopyFails)
		return B_BAD_ADDRESS;
	std::memcpy(target, source, size);
	return B_OK;
}

using Packet = std::array<uint8_t, ELANReport::kPrecisionSize>;

static Packet
packet(uint8_t fingers, uint8_t buttons = 0, bool precision = false)
{
	Packet data = {};
	data[0] = static_cast<uint8_t>(precision ? ELANReport::kPrecisionSize : ELANReport::kStandardSize);
	data[2] = precision ? 0x60 : 0x5d;
	data[3] = static_cast<uint8_t>((fingers << 3) | buttons);
	return data;
}

static void
contact(Packet& data, unsigned index, uint16_t x, uint16_t y, uint8_t pressure = 30)
{
	CHECK(index < 5);
	uint8_t* finger = data.data() + 4 + index * 5;
	if (data[2] == 0x60) {
		finger[0] = static_cast<uint8_t>(x >> 8);
		finger[1] = static_cast<uint8_t>(x);
		finger[2] = static_cast<uint8_t>(y >> 8);
		finger[3] = static_cast<uint8_t>(y);
	} else {
		finger[0] = static_cast<uint8_t>(((x >> 8) << 4) | (y >> 8));
		finger[1] = static_cast<uint8_t>(x);
		finger[2] = static_cast<uint8_t>(y);
		finger[3] = 0x44;
	}
	finger[4] = pressure;
}

static void
test_parser()
{
	ELANReport parser;
	elan_movement movement = {};
	Packet data = packet(1);
	contact(data, 0, 100, 200);
	CHECK(parser.Decode(data.data(), data.size(), 0, movement) == ELANReport::INVALID);
	CHECK(!parser.Configure(0, 3000, true));
	CHECK(parser.Configure(4000, 3000, true));
	CHECK(parser.Decode(nullptr, 0, 0, movement) == ELANReport::INVALID);
	for (size_t size = 0; size < ELANReport::kStandardSize; size++) {
		CHECK(parser.Decode(data.data(), size, 0, movement) == ELANReport::INVALID);
	}
	CHECK(parser.Decode(data.data(), data.size(), 0, movement) == ELANReport::VALID);
	CHECK(movement.x == 100 && movement.y == 200 && movement.width == 4);
	data = packet(0x12);
	contact(data, 0, 500, 1000);
	contact(data, 1, 1500, 2000);
	CHECK(parser.Decode(data.data(), data.size(), 0, movement) == ELANReport::VALID);
	CHECK(movement.x == 1000 && movement.y == 1500 && movement.fingers == 0x12);
	CHECK(movement.width == 0 && movement.pinch == 0);
	contact(data, 1, 1600, 2000);
	CHECK(parser.Decode(data.data(), data.size(), 10000, movement) == ELANReport::VALID);
	CHECK(movement.pinch > 0);
	data[3] = 0x0c << 3; // Different logical pair, same packed coordinates.
	CHECK(parser.Decode(data.data(), data.size(), 20000, movement) == ELANReport::VALID);
	CHECK(movement.pinch == 0);
	data[0] = 0xff;
	CHECK(parser.Decode(data.data(), data.size(), 20000, movement) == ELANReport::INVALID);
	data = packet(1);
	contact(data, 0, 4001, 2000);
	CHECK(parser.Decode(data.data(), data.size(), 20000, movement) == ELANReport::INVALID);
	data = packet(0);
	CHECK(parser.Decode(data.data(), data.size(), 20000, movement) == ELANReport::VALID);
	CHECK(movement.fingers == 0 && movement.buttons == 0);
	data[0] = 0;
	CHECK(parser.Decode(data.data(), data.size(), 20000, movement) == ELANReport::EMPTY);
	data.fill(0xff);
	CHECK(parser.Decode(data.data(), data.size(), 20000, movement) == ELANReport::INVALID);

	CHECK(parser.Configure(65535, 65535, false));
	data = packet(0x10, 0, true);
	contact(data, 0, 60000, 50000);
	data[33] = 0x22;
	data[37] = 0x99; // Width belongs to logical finger 4, not packed record 0.
	CHECK(parser.Decode(data.data(), data.size(), 0, movement) == ELANReport::VALID);
	CHECK(movement.x == 60000 && movement.y == 50000 && movement.width == 9);
	for (size_t size = 0; size < data.size(); size++) {
		CHECK(parser.Decode(data.data(), size, 0, movement) == ELANReport::INVALID);
	}
	data = packet(3, 0, true);
	contact(data, 0, 0, 0);
	contact(data, 1, 0, 0);
	CHECK(parser.Decode(data.data(), data.size(), 0, movement) == ELANReport::VALID);
	contact(data, 1, 65535, 65535);
	CHECK(parser.Decode(data.data(), data.size(), 10000, movement) == ELANReport::VALID);
	CHECK(movement.pinch == 92680);
	data[30] = 0x40;
	CHECK(parser.Decode(data.data(), data.size(), 20000, movement) == ELANReport::VALID);
	CHECK(movement.fingers == 0 && movement.pressure == 0);
}

static void
test_clicks()
{
	ELANReport parser;
	CHECK(parser.Configure(4000, 3000, true));
	elan_movement movement = {};
	Packet data = packet(1, 1);
	contact(data, 0, 1000, 1500);
	CHECK(parser.Decode(data.data(), data.size(), 0, movement) == ELANReport::VALID);
	CHECK(movement.buttons == 0); // Central noise must not initiate a click.
	contact(data, 0, 1000, 2900);
	CHECK(parser.Decode(data.data(), data.size(), 10000, movement) == ELANReport::VALID);
	CHECK(movement.buttons == 1);
	contact(data, 0, 3000, 2900);
	CHECK(parser.Decode(data.data(), data.size(), 20000, movement) == ELANReport::VALID);
	CHECK(movement.buttons == 1); // Crossing the split during drag stays left.
	data[3] = 8;
	CHECK(parser.Decode(data.data(), data.size(), 30000, movement) == ELANReport::VALID);
	CHECK(movement.buttons == 1);
	CHECK(parser.Decode(data.data(), data.size(), 60000, movement) == ELANReport::VALID);
	CHECK(movement.buttons == 0); // Physical release with finger still touching.
	contact(data, 0, 3000, 100); // Only the bottom-right region selects right.
	data[3] = 9;
	CHECK(parser.Decode(data.data(), data.size(), 70000, movement) == ELANReport::VALID);
	CHECK(movement.buttons == 2);
	data = packet(0);
	CHECK(parser.Decode(data.data(), data.size(), 80000, movement) == ELANReport::VALID);
	CHECK(movement.buttons == 2);
	CHECK(parser.ReleaseIfExpired(150000, movement));
	CHECK(movement.buttons == 0);
	CHECK(!parser.ReleaseIfExpired(160000, movement));
	CHECK(parser.Configure(4000, 3000, false));
	data = packet(0, 4);
	CHECK(parser.Decode(data.data(), data.size(), 0, movement) == ELANReport::VALID);
	CHECK(movement.buttons == 4); // Non-Terra pads retain hardware buttons.
	data[3] = 0;
	CHECK(parser.Decode(data.data(), data.size(), 1, movement) == ELANReport::VALID);
	CHECK(movement.buttons == 0);
}

struct FakeBus {
	Packet report = packet(1);
	unsigned acquired = 0;
	unsigned released = 0;
	unsigned reads = 0;
	unsigned writes = 0;
	unsigned absoluteWrites = 0;
	bool failAcquire = false;
	bool failReset = false;
	bool failReport = false;
	bool badDescriptor = false;
	bool zeroDimensions = false;
	bool precision = false;
};

static status_t
acquire(i2c_device cookie)
{
	auto& bus = *static_cast<FakeBus*>(cookie);
	if (bus.failAcquire)
		return B_ERROR;
	bus.acquired++;
	return B_OK;
}
static void release(i2c_device cookie) { static_cast<FakeBus*>(cookie)->released++; }

static status_t
execute(i2c_device cookie, i2c_op op, const void* command, size_t cmdLength,
	void* output, size_t length)
{
	auto& bus = *static_cast<FakeBus*>(cookie);
	const auto* cmd = static_cast<const uint8_t*>(command);
	CHECK(cmdLength >= 2);
	if (op == I2C_OP_WRITE_STOP) {
		CHECK(length == 0 && output == nullptr && cmdLength == 4);
		bus.writes++;
		if (cmd[0] == 0 && cmd[1] == 3 && cmd[2] == 1)
			bus.absoluteWrites++;
		if (bus.failReset && cmd[0] == 5 && cmd[3] == 1)
			return B_ERROR;
		return B_OK;
	}
	CHECK(op == I2C_OP_READ_STOP && output != nullptr);
	auto* bytes = static_cast<uint8_t*>(output);
	std::memset(bytes, 0, length);
	if (cmdLength == 2 && cmd[0] == 1 && cmd[1] == 0) {
		CHECK(length == 30);
		bytes[0] = bus.badDescriptor ? 0 : 30;
		bytes[3] = 1;
		bytes[10] = bus.precision ? 39 : 34;
		bytes[16] = 5;
		bytes[18] = 6;
		bytes[20] = 0xf3;
		bytes[21] = 4;
	} else if (cmdLength == 2 && cmd[1] == 1) {
		CHECK(length == 2);
		const uint16_t max = bus.zeroDimensions ? 0 : cmd[0] == 6 ? 4000 : 3000;
		bytes[0] = static_cast<uint8_t>(max);
		bytes[1] = static_cast<uint8_t>(max >> 8);
	} else {
		CHECK(cmdLength == 7 && cmd[0] == 5 && cmd[2] == 0x1f && cmd[3] == 2);
		CHECK(cmd[4] == (bus.precision ? 0x60 : 0x5d));
		CHECK(length == (bus.precision ? 39U : 34U));
		bus.reads++;
		if (bus.failReport)
			return B_ERROR;
		std::memcpy(bytes, bus.report.data(), length);
	}
	return B_OK;
}

static void
test_device()
{
	i2c_device_interface interface = {execute, acquire, release};
	FakeBus bus;
	contact(bus.report, 0, 500, 1000);
	ELANDevice device(&interface, &bus, true);
	CHECK(device.InitCheck() == B_OK);
	CHECK(device.Open() == B_OK);
	CHECK(bus.absoluteWrites == 2); // Constructor and open both restore mode.
	CHECK(device.Open() == B_BUSY);
	touchpad_specs specs = {};
	CHECK(device.Control(MS_IS_TOUCHPAD, nullptr, 0) == B_OK);
	CHECK(device.Control(MS_IS_TOUCHPAD, &specs, sizeof(specs) - 1) == B_BUFFER_OVERFLOW);
	CHECK(device.Control(MS_IS_TOUCHPAD, &specs, sizeof(specs)) == B_OK);
	CHECK(specs.areaEndX == 4000 && specs.areaEndY == 3000 && specs.width == 0);
	touchpad_read read;
	std::memset(&read, 0xa5, sizeof(read));
	read.timeout = B_INFINITE_TIMEOUT;
	CHECK(device.Control(MS_READ_TOUCHPAD, &read, sizeof(read)) == B_OK);
	CHECK(read.event == MS_READ_TOUCHPAD && read.u.touchpad.xPosition == 500);
	CHECK(read.u.touchpad.wheel_xdelta == 0 && read.u.touchpad.wheel_ydelta == 0);
	CHECK(!read.u.touchpad.gesture);
	bus.failReport = true;
	std::memset(&read, 0xa5, sizeof(read));
	read.timeout = B_INFINITE_TIMEOUT;
	const touchpad_read original = read;
	const unsigned beforeCopies = sCopies;
	CHECK(device.Control(MS_READ_TOUCHPAD, &read, sizeof(read)) == B_BAD_DATA);
	CHECK(sCopies == beforeCopies + 1); // Timeout copied in, nothing copied out.
	CHECK(std::memcmp(&read, &original, sizeof(read)) == 0);
	CHECK(bus.acquired == bus.released);
	bus.failReport = false;
	sCopyFails = true;
	CHECK(device.Control(MS_READ_TOUCHPAD, &read, sizeof(read)) == B_BAD_ADDRESS);
	sCopyFails = false;
	gValidUserAddress = false;
	CHECK(device.Control(MS_READ_TOUCHPAD, &read, sizeof(read)) == B_BAD_ADDRESS);
	gValidUserAddress = true;
	read.timeout = -1;
	CHECK(device.Control(MS_READ_TOUCHPAD, &read, sizeof(read)) == B_BAD_VALUE);
	read.timeout = B_INFINITE_TIMEOUT;
	CHECK(device.Suspend() == B_OK);
	const unsigned suspendedTransactions = bus.acquired;
	CHECK(device.Control(MS_READ_TOUCHPAD, &read, sizeof(read)) == B_OK);
	CHECK(read.u.touchpad.buttons == 0 && read.u.touchpad.fingers == 0);
	CHECK(bus.acquired == suspendedTransactions);
	bus.failReset = true;
	CHECK(device.Resume() == B_ERROR);
	CHECK(device.Control(MS_READ_TOUCHPAD, &read, sizeof(read)) == B_OK);
	CHECK(read.u.touchpad.buttons == 0 && read.u.touchpad.fingers == 0);
	bus.failReset = false;
	CHECK(device.Resume() == B_OK);
	CHECK(bus.absoluteWrites == 3);
	bus.report = {};
	const bigtime_t start = sNow;
	CHECK(device.Control(MS_READ_TOUCHPAD, &read, sizeof(read)) == B_TIMED_OUT);
	CHECK(sNow - start <= 100000);
	sInterruptSleep = true;
	CHECK(device.Control(MS_READ_TOUCHPAD, &read, sizeof(read)) == B_INTERRUPTED);
	sInterruptSleep = false;
	CHECK(device.Close() == B_OK);
	CHECK(device.Close() == B_BAD_VALUE);
	CHECK(device.Open() == B_BUSY); // close/free gap must not admit a new stream.
	device.Free();
	bus.failReset = true;
	CHECK(device.Open() == B_ERROR);
	bus.failReset = false;
	CHECK(device.Open() == B_OK);
	device.Removed();
	const unsigned transactions = bus.acquired;
	CHECK(device.Control(MS_READ_TOUCHPAD, &read, sizeof(read)) == B_DEV_NOT_READY);
	CHECK(device.Close() == B_OK);
	device.Free();
	CHECK(bus.acquired == transactions && bus.acquired == bus.released);
	CHECK(device.Open() == B_DEV_NOT_READY);

	FakeBus failed;
	failed.badDescriptor = true;
	ELANDevice bad(&interface, &failed, true);
	CHECK(bad.InitCheck() == B_BAD_DATA && failed.writes == 0);
	failed.badDescriptor = false;
	failed.zeroDimensions = true;
	ELANDevice zero(&interface, &failed, true);
	CHECK(zero.InitCheck() == B_BAD_DATA);
	failed.failAcquire = true;
	ELANDevice unavailable(&interface, &failed, true);
	CHECK(unavailable.InitCheck() == B_ERROR);
	ELANDevice nullDevice(nullptr, nullptr, true);
	CHECK(nullDevice.InitCheck() == B_BAD_VALUE);

	FakeBus concurrent;
	ELANDevice shared(&interface, &concurrent, true);
	status_t first = B_ERROR, second = B_ERROR;
	std::thread a([&]() { first = shared.Open(); });
	std::thread b([&]() { second = shared.Open(); });
	a.join();
	b.join();
	CHECK((first == B_OK && second == B_BUSY) || (first == B_BUSY && second == B_OK));
	CHECK(shared.Close() == B_OK);
	shared.Free();

	FakeBus high;
	high.precision = true;
	high.report = packet(0x10, 0, true);
	contact(high.report, 0, 3000, 2000);
	high.report[37] = 0x55;
	ELANDevice highDevice(&interface, &high, false);
	CHECK(highDevice.InitCheck() == B_OK && highDevice.Open() == B_OK);
	read.timeout = B_INFINITE_TIMEOUT;
	CHECK(highDevice.Control(MS_READ_TOUCHPAD, &read, sizeof(read)) == B_OK);
	CHECK(read.u.touchpad.xPosition == 3000 && read.u.touchpad.fingerWidth == 5);
	CHECK(highDevice.Close() == B_OK);
	highDevice.Free();
}

static void
test_movement()
{
	TouchpadMovement maker;
	touchpad_specs specs = {};
	maker.SetSpecs(specs); // Must not divide by zero even with a faulty driver.
	maker.SetSettings(kDefaultTouchpadSettings);
	touchpad_movement event = {};
	mouse_movement movement = {};
	bigtime_t timeout = 0;
	CHECK(maker.EventToMovement(nullptr, &movement, timeout) == B_ERROR);
	CHECK(maker.EventToMovement(&event, &movement, timeout) == B_OK);
	CHECK(movement.buttons == 0);
	specs.areaEndX = 65535;
	specs.areaEndY = 65535;
	specs.maxPressure = 255;
	maker.SetSpecs(specs);
	event.fingers = 1;
	event.fingerWidth = 4;
	event.zPressure = 30;
	event.xPosition = 32000;
	event.yPosition = 32000;
	CHECK(maker.EventToMovement(&event, &movement, timeout) == B_OK);
	CHECK(movement.xdelta == 0 && movement.ydelta == 0);

	// Only explicitly marked ELAN samples can start pinch-to-wheel translation.
	event.fingers = 3;
	event.fingerWidth = 0;
	event.wheel_zdelta = 24;
	CHECK(maker.EventToMovement(&event, &movement, timeout) == B_OK);
	CHECK(movement.wheel_ydelta == 0);
	event.wheel_wdelta = ELAN_PINCH_EVENT_MARKER;
	CHECK(maker.EventToMovement(&event, &movement, timeout) == B_OK);
	CHECK(movement.wheel_ydelta == 2);
	event.wheel_zdelta = 0;
	sNow += 10000;
	CHECK(maker.EventToMovement(&event, &movement, timeout) == B_OK);
	CHECK(movement.wheel_ydelta == 0);
	sNow += 90000;
	event.yPosition += 300;
	CHECK(maker.EventToMovement(&event, &movement, timeout) == B_OK);
	sNow += 10000;
	event.yPosition += 3000;
	CHECK(maker.EventToMovement(&event, &movement, timeout) == B_OK);
	CHECK(movement.wheel_ydelta != 0);
	event.xPosition = UINT32_MAX;
	event.yPosition = UINT32_MAX;
	CHECK(maker.EventToMovement(&event, &movement, timeout) == B_OK);
}

static void
test_clickpad_pipeline()
{
	// Exercise the real ioctl conversion as well as both state machines.
	i2c_device_interface interface = {execute, acquire, release};
	FakeBus bus;
	ELANDevice device(&interface, &bus, true);
	CHECK(device.InitCheck() == B_OK && device.Open() == B_OK);
	touchpad_specs specs = {};
	CHECK(device.Control(MS_IS_TOUCHPAD, &specs, sizeof(specs)) == B_OK);
	TouchpadMovement maker;
	maker.SetSpecs(specs);
	touchpad_settings settings = kDefaultTouchpadSettings;
	// Even with both options enabled, Terra's already-mapped click must not
	// acquire a second interpretation in the shared input-server add-on.
	settings.software_button_areas = true;
	maker.SetSettings(settings);
	touchpad_read read = {};
	auto next = [&]() {
		sNow += 10000;
		read.timeout = B_INFINITE_TIMEOUT;
		CHECK(device.Control(MS_READ_TOUCHPAD, &read, sizeof(read)) == B_OK);
		CHECK(read.u.touchpad.wheel_wdelta == ELAN_CLICKPAD_EVENT_MARKER);
		mouse_movement movement = {};
		bigtime_t timeout = B_INFINITE_TIMEOUT;
		CHECK(maker.EventToMovement(&read.u.touchpad, &movement, timeout) == B_OK);
		return movement;
	};
	auto lift = [&]() {
		bus.report = packet(0);
		sNow += 100000;
		CHECK(next().buttons == 0);
	};

	bus.report = packet(1, 1);
	contact(bus.report, 0, 1000, 100);
	CHECK(next().buttons == 1);
	bus.report = packet(0);
	CHECK(next().buttons == 1); // Empty contact is not a two-finger right click.
	CHECK(read.u.touchpad.fingers == 0 && read.u.touchpad.fingerWidth == 0);
	bus.report = packet(1, 1);
	contact(bus.report, 0, 1000, 100);
	CHECK(next().buttons == 1);

	bus.report = packet(3, 1);
	contact(bus.report, 0, 1000, 100);
	contact(bus.report, 1, 2500, 1500);
	mouse_movement movement = next();
	CHECK(movement.buttons == 1 && movement.xdelta == 0 && movement.ydelta == 0);
	CHECK(read.u.touchpad.xPosition == 2500 && read.u.touchpad.wheel_xdelta == 2);
	contact(bus.report, 1, 3000, 1500);
	movement = next();
	CHECK(movement.buttons == 1 && movement.xdelta > 0 && movement.wheel_ydelta == 0);
	contact(bus.report, 0, 1500, 100);
	movement = next();
	CHECK(movement.buttons == 1 && movement.xdelta == 0); // Thumb is not the pointer.
	contact(bus.report, 1, 3500, 1500);
	bus.report[4 + 5 + 3] = 0x88;
	movement = next();
	CHECK(movement.buttons == 1 && movement.xdelta > 0);
	CHECK(read.u.touchpad.fingerWidth == 7);
	contact(bus.report, 1, 3500, 50);
	CHECK(next().buttons == 1); // Moving across a button region cannot remap it.
	CHECK(read.u.touchpad.wheel_xdelta == 2);
	bus.report = packet(1, 1);
	contact(bus.report, 0, 1000, 100);
	movement = next();
	CHECK(movement.buttons == 1 && movement.xdelta == 0 && movement.ydelta == 0);
	bus.report = packet(0x11, 1);
	contact(bus.report, 0, 1000, 100);
	contact(bus.report, 1, 2500, 1500);
	movement = next();
	CHECK(movement.buttons == 1 && movement.xdelta == 0);
	CHECK(read.u.touchpad.wheel_xdelta == 5); // Logical slot, not packed index.
	lift();

	// Both fingers may already be down when the physical switch is pressed.
	bus.report = packet(3, 1);
	contact(bus.report, 0, 1000, 100);
	contact(bus.report, 1, 2500, 1500);
	CHECK(next().buttons == 1);
	bus.report[3] = 3 << 3;
	sNow += 50000;
	CHECK(next().buttons == 0); // Genuine click-up with contacts still resting.
	lift();
	bus.report = packet(3, 1);
	contact(bus.report, 0, 3000, 100);
	contact(bus.report, 1, 1000, 1500);
	CHECK(next().buttons == 2);
	contact(bus.report, 0, 1000, 100);
	CHECK(next().buttons == 2);
	lift();
	bus.report = packet(1, 1);
	contact(bus.report, 0, 3000, 2900);
	CHECK(next().buttons == 1); // Top-right is not a right-button region.
	lift();

	// Missing/corrupt reports still expire a held button instead of sticking it.
	bus.report = packet(1, 1);
	contact(bus.report, 0, 1000, 100);
	CHECK(next().buttons == 1);
	bus.report = {};
	sNow += 90000;
	CHECK(next().buttons == 0);
	CHECK(device.Close() == B_OK);
	device.Free();
	CHECK(bus.acquired == bus.released);

	// Recognize old tagged ELAN reports during a staged two-component update,
	// while leaving genuine Synaptics width-only finger encoding unchanged.
	TouchpadMovement legacyMaker;
	legacyMaker.SetSpecs(specs);
	legacyMaker.SetSettings(kDefaultTouchpadSettings);
	touchpad_movement event = {};
	event.buttons = 1;
	event.wheel_wdelta = ELAN_PINCH_EVENT_MARKER;
	bigtime_t timeout = B_INFINITE_TIMEOUT;
	CHECK(legacyMaker.EventToMovement(&event, &movement, timeout) == B_OK);
	CHECK(movement.buttons == 1);
	event.wheel_wdelta = 0;
	CHECK(legacyMaker.EventToMovement(&event, &movement, timeout) == B_OK);
	CHECK(movement.buttons == 2);

	ELANReport noContact;
	CHECK(noContact.Configure(4000, 3000, true));
	Packet held = packet(1, 1);
	contact(held, 0, 1000, 100);
	elan_movement decoded = {};
	CHECK(noContact.Decode(held.data(), held.size(), 0, decoded) == ELANReport::VALID);
	CHECK(decoded.buttons == 1);
	held = packet(0, 1);
	CHECK(noContact.Decode(held.data(), held.size(), 10000, decoded) == ELANReport::VALID);
	CHECK(decoded.buttons == 1);
	CHECK(noContact.Decode(held.data(), held.size(), 90000, decoded) == ELANReport::VALID);
	CHECK(decoded.buttons == 0); // A stray bit without contacts cannot stick forever.
}

static void
test_motion_without_clicks()
{
	// Replay ordinary motion through the production parser, ioctl conversion,
	// and gesture code. A wide/invalid contact is not evidence of finger lift.
	i2c_device_interface interface = {execute, acquire, release};
	for (unsigned rejected = 0; rejected < 3; rejected++) {
		FakeBus bus;
		ELANDevice device(&interface, &bus, true);
		CHECK(device.InitCheck() == B_OK && device.Open() == B_OK);
		touchpad_specs specs = {};
		CHECK(device.Control(MS_IS_TOUCHPAD, &specs, sizeof(specs)) == B_OK);
		TouchpadMovement maker;
		maker.SetSpecs(specs);
		maker.SetSettings(kDefaultTouchpadSettings);
		auto next = [&]() {
			sNow += 10000;
			touchpad_read read = {};
			read.timeout = B_INFINITE_TIMEOUT;
			CHECK(device.Control(MS_READ_TOUCHPAD, &read, sizeof(read)) == B_OK);
			CHECK(read.u.touchpad.buttons == 0);
			mouse_movement movement = {};
			bigtime_t timeout = B_INFINITE_TIMEOUT;
			CHECK(maker.EventToMovement(&read.u.touchpad, &movement, timeout) == B_OK);
			CHECK(movement.buttons == 0);
		};
		bus.report = packet(1);
		contact(bus.report, 0, 1000, 1500);
		next();
		contact(bus.report, 0, 1050, 1500);
		next();
		if (rejected == 0)
			bus.report[7] = 0x88;
		else if (rejected == 1)
			bus.report[8] = 255;
		else
			contact(bus.report, 0, 0, 0);
		next();
		contact(bus.report, 0, 1100, 1500);
		next();
		contact(bus.report, 0, 1150, 1500);
		next();
		bus.report = packet(0);
		next(); // Recovery must not re-arm a tap in the same contact sequence.
		CHECK(device.Close() == B_OK);
		device.Free();
	}
}

static void
test_tap_lifecycle()
{
	// Both generations of ELAN tagging need the same tap/contact distinction.
	for (int32 marker : {ELAN_PINCH_EVENT_MARKER, ELAN_CLICKPAD_EVENT_MARKER}) {
		TouchpadMovement maker;
		touchpad_specs specs = {};
		specs.areaEndX = 4000;
		specs.areaEndY = 3000;
		specs.realMaxPressure = 50;
		specs.maxPressure = 255;
		maker.SetSpecs(specs);
		maker.SetSettings(kDefaultTouchpadSettings);
		touchpad_movement event = {};
		event.wheel_wdelta = marker;
		event.fingers = 1;
		event.fingerWidth = 4;
		event.zPressure = 30;
		event.xPosition = 1000;
		event.yPosition = 1500;
		auto next = [&](uint32 buttons, bigtime_t delay = 10000) {
			sNow += delay;
			mouse_movement movement = {};
			bigtime_t timeout = B_INFINITE_TIMEOUT;
			CHECK(maker.EventToMovement(&event, &movement, timeout) == B_OK);
			CHECK(movement.buttons == buttons);
		};

		// Moving beyond the existing tap slop and back cannot become a tap.
		next(0);
		event.xPosition = 2000;
		next(0);
		event.xPosition = 1000;
		next(0);
		event.fingers = 0;
		event.fingerWidth = 0;
		next(0);
		next(0, 300000);

		// Legacy ELAN tapping remains available. Terra cannot distinguish the
		// same sequence from the zero-contact gaps captured during motion.
		const uint32 tapButton = marker == ELAN_CLICKPAD_EVENT_MARKER ? 0U : 1U;
		event.fingers = 1;
		event.fingerWidth = 4;
		next(0);
		event.fingers = 0;
		event.fingerWidth = 0;
		next(tapButton);
		event.fingers = 1;
		event.fingerWidth = 4;
		next(tapButton);
		event.xPosition += 500;
		next(tapButton);
		event.fingers = 0;
		event.fingerWidth = 0;
		next(0, 300000);

		// A filtered contact cancels even a previously held synthetic drag.
		event.fingers = 1;
		event.fingerWidth = 4;
		next(0);
		event.fingers = 0;
		event.fingerWidth = 0;
		next(tapButton);
		event.fingers = 1;
		event.fingerWidth = 8;
		next(0);
		event.fingerWidth = 4;
		next(0);
		event.fingers = 0;
		event.fingerWidth = 0;
		next(0);
		next(0, 300000);

		// Contact replacement without a zero-contact frame is not a tap-up.
		event.fingers = 1;
		event.fingerWidth = 4;
		next(0);
		event.fingers = 4;
		next(0);
		event.fingers = 0;
		event.fingerWidth = 0;
		next(0);

		// Disabling tapping still allows a physical click and its release.
		touchpad_settings settings = kDefaultTouchpadSettings;
		settings.tapgesture_sensibility = 0;
		maker.SetSettings(settings);
		event.fingers = 1;
		event.fingerWidth = 4;
		next(0);
		event.fingers = 0;
		event.fingerWidth = 0;
		next(0);
		event.fingers = 1;
		event.fingerWidth = 4;
		event.buttons = 1;
		next(1);
		event.buttons = 0;
		next(0);
		event.fingers = 0;
		event.fingerWidth = 0;
		next(0);
	}
}

static void
test_terra_contact_gaps()
{
	// Field evidence: zero-contact frames can occur during a continuous sweep.
	// Even with tap sensitivity enabled, that stream must never invent a press.
	TouchpadMovement maker;
	touchpad_specs specs = {};
	specs.areaEndX = 4000;
	specs.areaEndY = 3000;
	specs.realMaxPressure = 50;
	specs.maxPressure = 255;
	maker.SetSpecs(specs);
	maker.SetSettings(kDefaultTouchpadSettings);
	touchpad_movement event = {};
	event.wheel_wdelta = ELAN_CLICKPAD_EVENT_MARKER;
	for (unsigned sample = 0; sample < 1000; sample++) {
		const bool present = sample % 3 != 1;
		event.fingers = present ? 1 : 0;
		event.fingerWidth = present ? 4 : 0;
		event.zPressure = present ? 20 : 0;
		event.xPosition = present ? 1000 + sample % 1000 : 0;
		event.yPosition = present ? 1500 : 0;
		sNow += 8000;
		mouse_movement movement = {};
		bigtime_t timeout = B_INFINITE_TIMEOUT;
		CHECK(maker.EventToMovement(&event, &movement, timeout) == B_OK);
		CHECK(movement.buttons == 0);
	}
}

static void
test_random_packets()
{
	// Deterministic malformed corpus: sizes, IDs, bitmaps and coordinate limits.
	ELANReport parser;
	CHECK(parser.Configure(4000, 3000, true));
	uint32_t random = 0x12345678;
	for (unsigned i = 0; i < 100000; i++) {
		const size_t size = i % 49;
		std::vector<uint8_t> data(size);
		for (auto& byte : data) {
			random = random * 1664525U + 1013904223U;
			byte = static_cast<uint8_t>(random >> 24);
		}
		if (size >= 4 && (i & 1) == 0) {
			data[0] = static_cast<uint8_t>(size);
			data[1] = 0;
			data[2] = size == 39 ? 0x60 : 0x5d;
		}
		elan_movement movement = {};
		const auto result = parser.Decode(data.data(), size, i, movement);
		CHECK(result != ELANReport::VALID || (movement.x <= 4000 && movement.y <= 3000));
	}
}

int main()
{
	test_parser();
	test_clicks();
	test_device();
	test_movement();
	test_clickpad_pipeline();
	test_motion_without_clicks();
	test_tap_lifecycle();
	test_terra_contact_gaps();
	test_random_packets();
	std::printf("Touchpad regression tests passed: %u checks\n", sChecks);
	return 0;
}
/* end of TouchpadTests.cpp */
