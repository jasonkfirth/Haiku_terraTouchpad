/*
 * Project: Haiku Terra Touchpad Port
 * File: Driver.h
 * Purpose: centralize driver diagnostics and module names.
 * This file contains no device state, transport or input processing.
 * Copyright (C) 2008 Michael Lotz <mmlr@mlotz.ch>
 * Distributed under the terms of the MIT license.
 */
#ifndef I2C_ELAN_DRIVER_H
#define I2C_ELAN_DRIVER_H

#include <KernelExport.h>

#define I2C_ELAN_DRIVER_NAME "drivers/input/i2c_elan/driver_v1"
#define I2C_ELAN_DEVICE_NAME "drivers/input/i2c_elan/device_v1"

// Enable at compile time. Never redefine Haiku's global TRACE/ERROR macros.
#ifdef TRACE_I2C_ELAN
#	define ELAN_TRACE(...) dprintf("i2c_elan: " __VA_ARGS__)
#else
#	define ELAN_TRACE(...) do {} while (0)
#endif
#define ELAN_ERROR(...) dprintf("i2c_elan: " __VA_ARGS__)

#endif
/* end of Driver.h */
