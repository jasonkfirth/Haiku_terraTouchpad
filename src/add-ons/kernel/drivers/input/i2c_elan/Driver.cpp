/*
 * Project: Haiku Terra Touchpad Port
 * File: Driver.cpp
 * Purpose: bind ELAN devices to Haiku Beta 6's device manager.
 * Responsibilities: matching, publication, ownership and file hooks.
 * This file contains no report parsing or bus transactions.
 *
 * Copyright 2020, Jérôme Duval, jerome.duval@gmail.com.
 * Copyright 2008-2011 Michael Lotz <mmlr@mlotz.ch>
 * Copyright 2020, 2022 Vladimir Kondratyev <wulf@FreeBSD.org>
 * Copyright 2023 Vladimir Serbinenko <phcoder@gmail.com>
 * Distributed under the terms of the MIT license.
 */
#include <ACPI.h>
#include <device_manager.h>
#include <i2c.h>
#include <util/kernel_cpp.h>

#include "Driver.h"
#include "ELANDevice.h"

#include <new>
#include <stdio.h>
#include <string.h>

/* ------------------------------------------------------------------------- */
/* Matching and device-manager ownership                                     */
/* ------------------------------------------------------------------------- */

static const char* elan_iic_devs[] = {
	"ELAN0000",
	"ELAN0100",
	"ELAN0600",
	"ELAN0601",
	"ELAN0602",
	"ELAN0603",
	"ELAN0604",
	"ELAN0605",
	"ELAN0606",
	"ELAN0607",
	"ELAN0608",
	"ELAN0609",
	"ELAN060B",
	"ELAN060C",
	"ELAN060F",
	"ELAN0610",
	"ELAN0611",
	"ELAN0612",
	"ELAN0615",
	"ELAN0616",
	"ELAN0617",
	"ELAN0618",
	"ELAN0619",
	"ELAN061A",
	"ELAN061B",
	"ELAN061C",
	"ELAN061D",
	"ELAN061E",
	"ELAN061F",
	"ELAN0620",
	"ELAN0621",
	"ELAN0622",
	"ELAN0623",
	"ELAN0624",
	"ELAN0625",
	"ELAN0626",
	"ELAN0627",
	"ELAN0628",
	"ELAN0629",
	"ELAN062A",
	"ELAN062B",
	"ELAN062C",
	"ELAN062D",
	"ELAN062E",	/* Lenovo V340 Whiskey Lake U */
	"ELAN062F",	/* Lenovo V340 Comet Lake U */
	"ELAN0631",
	"ELAN0632",
	"ELAN0633",	/* Lenovo S145 */
	"ELAN0634",	/* Lenovo V340 Ice lake */
	"ELAN0635",	/* Lenovo V1415-IIL */
	"ELAN0636",	/* Lenovo V1415-Dali */
	"ELAN0637",	/* Lenovo V1415-IGLR */
	"ELAN1000"
};


static device_manager_info* sDeviceManager;
static const char* kPathGenerator = "i2c_elan/path";

struct elan_driver_cookie {
	ELANDevice* device;
	device_node* node;
	int32 pathID;
};

/*
 * The device manager supplies this cookie directly to init_device/open and
 * holds the driver and its parent bus until all open files have been freed.
 * A second global path-to-device registry would duplicate that ownership.
 * B_KEEP_DRIVER_LOADED keeps the published path ID alive between opens.
 */
static bool
is_elan_name(const char* name)
{
	if (name == NULL)
		return false;
	for (size_t i = 0; i < B_COUNT_OF(elan_iic_devs); i++) {
		if (strcmp(name, elan_iic_devs[i]) == 0)
			return true;
	}
	return false;
}

static float
i2c_elan_support(device_node* parent)
{
	const char* bus = NULL;
	if (sDeviceManager->get_attr_string(parent, B_DEVICE_BUS, &bus, false) != B_OK
		|| bus == NULL || strcmp(bus, "i2c") != 0) {
		return 0.0f;
	}
	const char* name = NULL;
	if ((sDeviceManager->get_attr_string(parent, ACPI_DEVICE_HID_ITEM, &name, false)
			== B_OK && is_elan_name(name))
		|| (sDeviceManager->get_attr_string(parent, ACPI_DEVICE_CID_ITEM, &name, false)
			== B_OK && is_elan_name(name))) {
		return 0.6f;
	}
	return 0.0f;
}

static status_t
i2c_elan_register_device(device_node* node)
{
	device_attr attrs[3] = {};
	attrs[0].name = B_DEVICE_PRETTY_NAME;
	attrs[0].type = B_STRING_TYPE;
	attrs[0].value.string = "I2C ELAN Device";
	attrs[1].name = B_DEVICE_FLAGS;
	attrs[1].type = B_UINT32_TYPE;
	attrs[1].value.ui32 = B_KEEP_DRIVER_LOADED;
	return sDeviceManager->register_node(node, I2C_ELAN_DRIVER_NAME, attrs, NULL, NULL);
}

static status_t
i2c_elan_init_driver(device_node* node, void** driverCookie)
{
	*driverCookie = NULL;
	device_node* parent = sDeviceManager->get_parent_node(node);
	if (parent == NULL)
		return B_ENTRY_NOT_FOUND;
	driver_module_info* module = NULL;
	void* busCookie = NULL;
	status_t status = sDeviceManager->get_driver(parent, &module, &busCookie);
	const char* hid = NULL;
	const bool terra = sDeviceManager->get_attr_string(parent, ACPI_DEVICE_HID_ITEM,
		&hid, false) == B_OK && hid != NULL && strcmp(hid, "ELAN0000") == 0;
	sDeviceManager->put_node(parent);
	if (status != B_OK)
		return status;
	if (module == NULL || busCookie == NULL)
		return B_BAD_DATA;

	elan_driver_cookie* cookie = new(std::nothrow) elan_driver_cookie();
	if (cookie == NULL)
		return B_NO_MEMORY;
	cookie->node = node;
	cookie->pathID = -1;
	cookie->device = new(std::nothrow) ELANDevice(
		reinterpret_cast<i2c_device_interface*>(module), busCookie, terra);
	status = cookie->device != NULL ? cookie->device->InitCheck() : B_NO_MEMORY;
	if (status != B_OK) {
		ELAN_ERROR("initialization failed: %" B_PRId32 "\n", status);
		delete cookie->device;
		delete cookie;
		return status;
	}
	*driverCookie = cookie;
	return B_OK;
}

static void
i2c_elan_uninit_driver(void* driverCookie)
{
	elan_driver_cookie* cookie = static_cast<elan_driver_cookie*>(driverCookie);
	delete cookie->device;
	if (cookie->pathID >= 0)
		sDeviceManager->free_id(kPathGenerator, static_cast<uint32>(cookie->pathID));
	delete cookie;
}

static status_t
i2c_elan_register_child_devices(void* driverCookie)
{
	elan_driver_cookie* cookie = static_cast<elan_driver_cookie*>(driverCookie);
	if (cookie->pathID >= 0)
		return B_OK;
	const int32 id = sDeviceManager->create_id(kPathGenerator);
	if (id < 0)
		return id;
	char path[B_DEV_NAME_LENGTH];
	// Generic i2c_hid mice use their own counter under input/mouse/i2c.
	// A separate touchpad namespace avoids collisions and gives the input
	// server the right device type when naming it before the first open.
	const int count = snprintf(path, sizeof(path), "input/touchpad/i2c_elan/%" B_PRId32, id);
	status_t status = count < 0 || static_cast<size_t>(count) >= sizeof(path)
		? B_BUFFER_OVERFLOW
		: sDeviceManager->publish_device(cookie->node, path, I2C_ELAN_DEVICE_NAME);
	if (status != B_OK) {
		sDeviceManager->free_id(kPathGenerator, static_cast<uint32>(id));
		return status;
	}
	cookie->pathID = id;
	return B_OK;
}

static void
i2c_elan_removed(void* driverCookie)
{
	static_cast<elan_driver_cookie*>(driverCookie)->device->Removed();
}

static status_t
i2c_elan_suspend(void* driverCookie, int32 state)
{
	(void)state;
	return static_cast<elan_driver_cookie*>(driverCookie)->device->Suspend();
}

static status_t
i2c_elan_resume(void* driverCookie)
{
	return static_cast<elan_driver_cookie*>(driverCookie)->device->Resume();
}

/* ------------------------------------------------------------------------- */
/* File hooks                                                                */
/* ------------------------------------------------------------------------- */

static status_t
i2c_elan_init_device(void* driverCookie, void** cookie)
{
	*cookie = static_cast<elan_driver_cookie*>(driverCookie)->device;
	return B_OK;
}

static void
i2c_elan_device_removed(void* cookie)
{
	static_cast<ELANDevice*>(cookie)->Removed();
}

static status_t
i2c_elan_open(void* deviceCookie, const char* path, int flags, void** cookie)
{
	(void)path;
	(void)flags;
	*cookie = NULL;
	ELANDevice* device = static_cast<ELANDevice*>(deviceCookie);
	const status_t status = device->Open();
	if (status == B_OK)
		*cookie = device;
	return status;
}

static status_t
i2c_elan_close(void* cookie)
{
	return static_cast<ELANDevice*>(cookie)->Close();
}

static status_t
i2c_elan_free(void* cookie)
{
	static_cast<ELANDevice*>(cookie)->Free();
	return B_OK;
}

static status_t
i2c_elan_control(void* cookie, uint32 op, void* buffer, size_t length)
{
	return static_cast<ELANDevice*>(cookie)->Control(op, buffer, length);
}

/* ------------------------------------------------------------------------- */
/* Exported Haiku module interfaces                                          */
/* ------------------------------------------------------------------------- */

driver_module_info i2c_elan_driver_module = {
	{I2C_ELAN_DRIVER_NAME, 0, NULL},
	i2c_elan_support,
	i2c_elan_register_device,
	i2c_elan_init_driver,
	i2c_elan_uninit_driver,
	i2c_elan_register_child_devices,
	NULL,
	i2c_elan_removed,
	i2c_elan_suspend,
	i2c_elan_resume
};

device_module_info i2c_elan_device_module = {
	{I2C_ELAN_DEVICE_NAME, 0, NULL},
	i2c_elan_init_device,
	NULL,
	i2c_elan_device_removed,
	i2c_elan_open,
	i2c_elan_close,
	i2c_elan_free,
	NULL, // read: this device exposes the touchpad ioctl interface
	NULL, // write
	NULL, // io
	i2c_elan_control,
	NULL, // select
	NULL  // deselect
};

module_dependency module_dependencies[] = {
	{B_DEVICE_MANAGER_MODULE_NAME, reinterpret_cast<module_info**>(&sDeviceManager)},
	{}
};

module_info* modules[] = {
	reinterpret_cast<module_info*>(&i2c_elan_driver_module),
	reinterpret_cast<module_info*>(&i2c_elan_device_module),
	NULL
};

/* end of Driver.cpp */
