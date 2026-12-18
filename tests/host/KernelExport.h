/* Project: Haiku Terra Touchpad Port; File: KernelExport.h
 * Purpose: inject the clock and user-copy operations used by production code.
 * Contains no real kernel calls or bus implementation.
 */
#ifndef TEST_KERNEL_EXPORT_H
#define TEST_KERNEL_EXPORT_H
#include <SupportDefs.h>
bigtime_t system_time();
status_t snooze(bigtime_t delay);
status_t user_memcpy(void* target, const void* source, size_t size);
void test_dprintf(const char* format, ...);
#define dprintf test_dprintf
inline int32 atomic_get(int32* value) { return __atomic_load_n(value, __ATOMIC_SEQ_CST); }
inline void atomic_set(int32* value, int32 next) { __atomic_store_n(value, next, __ATOMIC_SEQ_CST); }
#endif
/* end of KernelExport.h */
