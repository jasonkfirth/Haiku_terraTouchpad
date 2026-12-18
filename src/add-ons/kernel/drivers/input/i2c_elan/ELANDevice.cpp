/*
 * Project: Haiku Terra Touchpad Port
 * File: ELANDevice.cpp
 * Purpose: drive an ELAN clickpad through Haiku's synchronous I2C interface.
 * Responsibilities: checked initialization, power, ioctl copies and polling.
 * This file contains no device publication or gesture packet decoding.
 *
 * Copyright 2020, Jerome Duval, jerome.duval@gmail.com.
 * Copyright 2008-2011, Michael Lotz <mmlr@mlotz.ch>
 * Copyright 2020, 2022 Vladimir Kondratyev <wulf@FreeBSD.org>
 * Copyright 2023 Vladimir Serbinenko <phcoder@gmail.com>
 * Distributed under the terms of the MIT license.
 */
#include "Driver.h"
#include "ELANDevice.h"

#include <kernel.h>
#include <elan_touchpad.h>
#include <util/AutoLock.h>
#include <string.h>

/* ------------------------------------------------------------------------- */
/* Transport constants and user ABI conversion                               */
/* ------------------------------------------------------------------------- */

static const uint16 kMaxXRegister = 0x0106;
static const uint16 kMaxYRegister = 0x0107;
static const uint16 kControlRegister = 0x0300;
static const uint16 kAbsoluteMode = 0x0001;
static const bigtime_t kPollInterval = 10000; // 100 Hz, matching the Terra port.
static const bigtime_t kReadBudget = 100000; // Polling budget, excluding bus stalls.
static const size_t kTransferSize = 48;

static uint16
read_le16(const uint8* data)
{
	return static_cast<uint16>(data[0] | (uint16(data[1]) << 8));
}

static void
convert_movement(const elan_movement& source, touchpad_movement& target)
{
	// Zero the whole ABI record, including padding and all unused wheel fields.
	memset(&target, 0, sizeof(target));
	target.buttons = source.buttons;
	target.xPosition = source.x;
	target.yPosition = source.y;
	target.zPressure = source.pressure;
	target.fingers = source.fingers;
	target.fingerWidth = source.width;
	target.wheel_zdelta = source.pinch;
	target.wheel_wdelta = source.clickpad ? ELAN_CLICKPAD_EVENT_MARKER
		: ELAN_PINCH_EVENT_MARKER;
	if (source.clickpad)
		target.wheel_xdelta = source.pointer;
}

/* ------------------------------------------------------------------------- */
/* Device lifetime and power                                                 */
/* ------------------------------------------------------------------------- */

ELANDevice::ELANDevice(i2c_device_interface* i2c, i2c_device cookie, bool terra)
	:	fStatus(B_NO_INIT),
		fI2C(i2c),
		fI2CCookie(cookie),
		fRemoved(0),
		fOpened(false),
		fClosed(true),
		fSuspended(false),
		fCommandRegister(0),
		fDataRegister(0),
		fReadLength(0),
		fReportID(0x5d),
		fNextPoll(0),
		fNextErrorLog(0),
		fHardwareSpecs()
{
	mutex_init(&fLock, "elan device");
	if (i2c == NULL || cookie == NULL || i2c->acquire_bus == NULL
		|| i2c->exec_command == NULL || i2c->release_bus == NULL) {
		fStatus = B_BAD_VALUE;
		return;
	}

	// I2C-HID descriptor: 30 bytes, all multi-byte fields little-endian.
	uint8 descriptor[30] = {};
	const uint8 address[] = {1, 0};
	fStatus = _ExecCommand(I2C_OP_READ_STOP, address, sizeof(address),
		descriptor, sizeof(descriptor));
	if (fStatus != B_OK)
		return;
	fCommandRegister = read_le16(descriptor + 16);
	fDataRegister = read_le16(descriptor + 18);
	fReadLength = read_le16(descriptor + 10);
	if (read_le16(descriptor) != sizeof(descriptor)
		|| read_le16(descriptor + 2) != 0x0100
		|| read_le16(descriptor + 20) != 0x04f3
		|| fCommandRegister == 0 || fDataRegister == 0
		|| fReadLength < ELANReport::kStandardSize || fReadLength > kTransferSize) {
		fStatus = B_BAD_DATA;
		return;
	}
	if (fReadLength >= ELANReport::kPrecisionSize)
		fReportID = 0x60;
	fStatus = _Reset();
	if (fStatus == B_OK)
		fStatus = _ReadRegister(kMaxXRegister, fHardwareSpecs.areaEndX);
	if (fStatus == B_OK)
		fStatus = _ReadRegister(kMaxYRegister, fHardwareSpecs.areaEndY);
	if (fStatus == B_OK && !fReport.Configure(fHardwareSpecs.areaEndX,
		fHardwareSpecs.areaEndY, terra)) {
		fStatus = B_BAD_DATA;
	}
	fHardwareSpecs.edgeMotionWidth = 55;
	fHardwareSpecs.minPressure = 0;
	fHardwareSpecs.realMaxPressure = 50;
	fHardwareSpecs.maxPressure = 255;
	const status_t powerStatus = _SetPower(1);
	if (fStatus == B_OK)
		fStatus = powerStatus;
}

ELANDevice::~ELANDevice()
{
	// The device manager has already drained open cookies and their operations.
	mutex_destroy(&fLock);
}

status_t
ELANDevice::Open()
{
	MutexLocker locker(fLock);
	if (atomic_get(&fRemoved) != 0)
		return B_DEV_NOT_READY;
	if (fStatus != B_OK)
		return fStatus;
	if (fOpened || fSuspended)
		return B_BUSY;
	status_t status = _Reset();
	if (status != B_OK) {
		_SetPower(1);
		return status;
	}
	fReport.Reset();
	fNextPoll = 0;
	fOpened = true;
	fClosed = false;
	return B_OK;
}

status_t
ELANDevice::Close()
{
	MutexLocker locker(fLock);
	if (!fOpened || fClosed)
		return B_BAD_VALUE;
	fClosed = true;
	fReport.Reset();
	return atomic_get(&fRemoved) != 0 || fSuspended ? B_OK : _SetPower(1);
}

void
ELANDevice::Free()
{
	MutexLocker locker(fLock);
	fOpened = false;
}

void
ELANDevice::Removed()
{
	atomic_set(&fRemoved, 1);
	MutexLocker locker(fLock);
	fReport.Reset();
}

status_t
ELANDevice::Suspend()
{
	MutexLocker locker(fLock);
	if (atomic_get(&fRemoved) != 0)
		return B_DEV_NOT_READY;
	if (fSuspended)
		return B_OK;
	fSuspended = true;
	fReport.Reset();
	return fOpened && !fClosed ? _SetPower(1) : B_OK;
}

status_t
ELANDevice::Resume()
{
	MutexLocker locker(fLock);
	if (atomic_get(&fRemoved) != 0)
		return B_DEV_NOT_READY;
	if (!fSuspended)
		return B_OK;
	const status_t status = fOpened && !fClosed ? _Reset() : B_OK;
	if (status == B_OK) {
		fSuspended = false;
		fNextPoll = 0;
		fReport.Reset();
	}
	return status;
}

/* ------------------------------------------------------------------------- */
/* User memory boundary                                                      */
/* ------------------------------------------------------------------------- */

status_t
ELANDevice::Control(uint32 op, void* buffer, size_t length)
{
	MutexLocker locker(fLock);
	if (atomic_get(&fRemoved) != 0 || !fOpened || fClosed)
		return B_DEV_NOT_READY;
	if (op == MS_IS_TOUCHPAD && buffer == NULL)
		return B_OK;
	if (buffer == NULL || length == 0 || !is_user_address_range(buffer, length))
		return B_BAD_ADDRESS;

	switch (op) {
		case B_GET_DEVICE_NAME:
		{
			const char name[] = "Elantech I2C touchpad";
			if (length < sizeof(name))
				return B_BUFFER_OVERFLOW;
			return user_memcpy(buffer, name, sizeof(name));
		}
		case MS_IS_TOUCHPAD:
			if (length < sizeof(fHardwareSpecs))
				return B_BUFFER_OVERFLOW;
			return user_memcpy(buffer, &fHardwareSpecs, sizeof(fHardwareSpecs));
		case MS_READ_TOUCHPAD:
		{
			if (length < sizeof(touchpad_read))
				return B_BUFFER_OVERFLOW;
			touchpad_read read;
			memset(&read, 0, sizeof(read));
			status_t status = user_memcpy(&read.timeout, buffer, sizeof(read.timeout));
			if (status != B_OK)
				return status;
			if (read.timeout < 0)
				return B_BAD_VALUE;
			if (fSuspended) {
				// Keep Beta 6's input reader alive across suspend and release any
				// stale contact. No transaction may reach the sleeping controller.
				const bigtime_t delay = read.timeout < kPollInterval
					? read.timeout : kPollInterval;
				status = delay > 0 ? snooze(delay) : B_OK;
			} else
				status = _ReadMovement(read.timeout, read.u.touchpad);
			if (status != B_OK)
				return status;
			read.event = MS_READ_TOUCHPAD;
			return user_memcpy(buffer, &read, sizeof(read));
		}
		default:
			return B_DEV_INVALID_IOCTL;
	}
}

/* ------------------------------------------------------------------------- */
/* Bounded synchronous polling                                               */
/* ------------------------------------------------------------------------- */

status_t
ELANDevice::_ReadMovement(bigtime_t timeout, touchpad_movement& movement)
{
	const bigtime_t start = system_time();
	const bigtime_t budget = timeout < kReadBudget ? timeout : kReadBudget;
	status_t lastError = B_TIMED_OUT;
	unsigned failures = 0;
	for (;;) {
		if (atomic_get(&fRemoved) != 0)
			return B_DEV_NOT_READY;
		bigtime_t now = system_time();
		if (now < start || now - start > budget)
			return lastError;
		if (now < fNextPoll) {
			bigtime_t delay = fNextPoll - now;
			const bigtime_t remaining = budget - (now - start);
			if (remaining <= 0)
				return lastError;
			if (delay > remaining)
				delay = remaining;
			const status_t status = snooze(delay);
			if (status != B_OK)
				return status;
			continue;
		}
		elan_movement decoded = {};
		const status_t status = _FetchReport(decoded);
		now = system_time();
		fNextPoll = now + kPollInterval;
		if (status == B_OK) {
			convert_movement(decoded, movement);
			return B_OK;
		}
		// Empty or damaged frames must not prolong a held button indefinitely.
		if (fReport.ReleaseIfExpired(now, decoded)) {
			convert_movement(decoded, movement);
			return B_OK;
		}
		if (status != B_BUSY) {
			lastError = B_BAD_DATA;
			if (++failures == 3) {
				// Beta 6 retries B_BAD_DATA; returning a transient I/O error
				// would permanently stop its mouse reader until the next open.
				if (now >= fNextErrorLog) {
					ELAN_ERROR("report read failed: %" B_PRId32 "\n", status);
					fNextErrorLog = now + 5000000;
				}
				return B_BAD_DATA;
			}
		}
		if (now - start >= budget)
			return lastError;
	}
}

status_t
ELANDevice::_FetchReport(elan_movement& movement)
{
	/*
	 * Beta 6's I2C exec_command is synchronous. No completion callback or
	 * condition variable is needed. Keep the Terra port's GET_REPORT polling
	 * until interrupt delivery has been verified on this controller.
	 * Extended report IDs add a command byte, not a response byte.
	 */
	const uint8 cmd[] = {static_cast<uint8>(fCommandRegister),
		static_cast<uint8>(fCommandRegister >> 8), 0x1f, 0x02, fReportID,
		static_cast<uint8>(fDataRegister), static_cast<uint8>(fDataRegister >> 8)};
	uint8 report[kTransferSize] = {};
	const status_t status = _ExecCommand(I2C_OP_READ_STOP, cmd, sizeof(cmd),
		report, fReadLength);
	if (status != B_OK)
		return status;
	switch (fReport.Decode(report, fReadLength, system_time(), movement)) {
		case ELANReport::VALID: return B_OK;
		case ELANReport::EMPTY: return B_BUSY;
		case ELANReport::INVALID: return B_BAD_DATA;
	}
	return B_BAD_DATA;
}

status_t
ELANDevice::_Reset()
{
	status_t status = _SetPower(0);
	if (status != B_OK)
		return status;
	status = snooze(1000);
	if (status != B_OK)
		return status;
	const uint8 cmd[] = {static_cast<uint8>(fCommandRegister),
		static_cast<uint8>(fCommandRegister >> 8), 0, 1};
	status = _ExecCommand(I2C_OP_WRITE_STOP, cmd, sizeof(cmd), NULL, 0);
	if (status != B_OK)
		return status;
	// Allow reset to finish before restoring absolute mode, which reset clears.
	status = snooze(100000);
	return status == B_OK ? _WriteRegister(kControlRegister, kAbsoluteMode) : status;
}

status_t
ELANDevice::_SetPower(uint8 power)
{
	const uint8 cmd[] = {static_cast<uint8>(fCommandRegister),
		static_cast<uint8>(fCommandRegister >> 8), power, 8};
	return _ExecCommand(I2C_OP_WRITE_STOP, cmd, sizeof(cmd), NULL, 0);
}

status_t
ELANDevice::_ReadRegister(uint16 reg, uint16& value)
{
	const uint8 cmd[] = {static_cast<uint8>(reg), static_cast<uint8>(reg >> 8)};
	uint8 data[2] = {};
	const status_t status = _ExecCommand(I2C_OP_READ_STOP, cmd, sizeof(cmd),
		data, sizeof(data));
	if (status == B_OK)
		value = read_le16(data);
	return status;
}

status_t
ELANDevice::_WriteRegister(uint16 reg, uint16 value)
{
	const uint8 cmd[] = {static_cast<uint8>(reg), static_cast<uint8>(reg >> 8),
		static_cast<uint8>(value), static_cast<uint8>(value >> 8)};
	return _ExecCommand(I2C_OP_WRITE_STOP, cmd, sizeof(cmd), NULL, 0);
}

status_t
ELANDevice::_ExecCommand(i2c_op op, const uint8* cmd, size_t cmdLength,
	void* buffer, size_t length)
{
	if (fI2C == NULL || fI2CCookie == NULL || cmd == NULL || cmdLength == 0
		|| length > kTransferSize || (buffer == NULL && length != 0)) {
		return B_BAD_VALUE;
	}
	if (atomic_get(&fRemoved) != 0)
		return B_DEV_NOT_READY;
	status_t status = fI2C->acquire_bus(fI2CCookie);
	if (status != B_OK)
		return status;
	status = fI2C->exec_command(fI2CCookie, op, cmd, cmdLength, buffer, length);
	fI2C->release_bus(fI2CCookie);
	return status;
}

/* end of ELANDevice.cpp */
