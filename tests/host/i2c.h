/* Project: Haiku Terra Touchpad Port; File: i2c.h
 * Purpose: inject synchronous I2C responses and failures into ELANDevice.
 * This deliberately omits module metadata. Only the real-header target check
 * verifies layout and module signatures.
 */
#ifndef TEST_I2C_H
#define TEST_I2C_H
#include <KernelExport.h>
using i2c_device = void*;
enum i2c_op { I2C_OP_READ_STOP = 1, I2C_OP_WRITE_STOP = 3 };
struct i2c_device_interface {
	status_t (*exec_command)(i2c_device, i2c_op, const void*, size_t, void*, size_t);
	status_t (*acquire_bus)(i2c_device);
	void (*release_bus)(i2c_device);
};
#endif
/* end of i2c.h */
