/* Project: Haiku Terra Touchpad Port; File: AutoLock.h
 * Purpose: host RAII equivalent for production lock-scope regression tests.
 */
#ifndef TEST_AUTO_LOCK_H
#define TEST_AUTO_LOCK_H
#include <lock.h>
using MutexLocker = std::lock_guard<mutex>;
#endif
/* end of AutoLock.h */
