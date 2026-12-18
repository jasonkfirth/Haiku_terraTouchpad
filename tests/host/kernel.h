/* Project: Haiku Terra Touchpad Port; File: kernel.h
 * Purpose: fault-inject user-address validation without accessing a real kernel.
 */
#ifndef TEST_KERNEL_H
#define TEST_KERNEL_H
#include <KernelExport.h>
extern bool gValidUserAddress;
inline bool is_user_address_range(const void* pointer, size_t length)
{
	return gValidUserAddress && pointer != nullptr && length != 0;
}
#endif
/* end of kernel.h */
