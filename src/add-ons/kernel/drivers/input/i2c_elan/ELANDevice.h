/*
 * Project: Haiku Terra Touchpad Port
 * File: ELANDevice.h
 * Purpose: own a Haiku ELAN I2C device and its serialized input stream.
 * Responsibilities: power, ioctl boundaries and bounded report polling.
 * This file contains no publication registry or report-layout implementation.
 *
 * Copyright 2020, Jérôme Duval, jerome.duval@gmail.com.
 * Copyright 2008-2011, Michael Lotz <mmlr@mlotz.ch>
 * Copyright 2023 Vladimir Serbinenko <phcoder@gmail.com>
 * Distributed under the terms of the MIT license.
 */
#ifndef I2C_ELAN_DEVICE_H
#define I2C_ELAN_DEVICE_H

#include <i2c.h>
#include <keyboard_mouse_driver.h>
#include <lock.h>

#include "ELANReport.h"

class ELANDevice {
public:
							ELANDevice(i2c_device_interface* i2c,
								i2c_device cookie, bool terra);
							~ELANDevice();
	status_t			InitCheck() const { return fStatus; }
	status_t			Open();
	status_t			Close();
	void				Free();
	void				Removed();
	status_t			Suspend();
	status_t			Resume();
	status_t			Control(uint32 op, void* buffer, size_t length);

private:
							ELANDevice(const ELANDevice&) = delete;
	ELANDevice&			operator=(const ELANDevice&) = delete;
	status_t			_Reset();
	status_t			_SetPower(uint8 power);
	status_t			_ReadRegister(uint16 reg, uint16& value);
	status_t			_WriteRegister(uint16 reg, uint16 value);
	status_t			_ExecCommand(i2c_op op, const uint8* cmd,
								size_t cmdLength, void* buffer, size_t length);
	status_t			_ReadMovement(bigtime_t timeout, touchpad_movement& movement);
	status_t			_FetchReport(elan_movement& movement);

	/*
	 * The device manager owns this object until all file cookies are freed.
	 * One open stream is supported. fOpened remains set between close and free,
	 * preventing a delayed close/free from resetting a newly opened stream.
	 * fLock protects ALL I2C and parser state, including power transitions.
	 * Removal is atomic so a read can notice it before the remover gets fLock.
	 */
	mutex				fLock;
	status_t			fStatus;
	i2c_device_interface* fI2C;
	i2c_device			fI2CCookie;
	int32				fRemoved;
	bool				fOpened;
	bool				fClosed;
	bool				fSuspended;
	uint16				fCommandRegister;
	uint16				fDataRegister;
	size_t				fReadLength;
	uint8				fReportID;
	bigtime_t			fNextPoll;
	bigtime_t			fNextErrorLog;
	touchpad_specs		fHardwareSpecs;
	ELANReport			fReport;
};

#endif
/* end of ELANDevice.h */
