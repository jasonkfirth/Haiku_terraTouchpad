/* Project: Haiku Terra Touchpad Port; File: lock.h
 * Purpose: model kernel serialization using a host mutex for tests.
 * Contains no Haiku mutex layout or target definitions.
 */
#ifndef TEST_LOCK_H
#define TEST_LOCK_H
#include <mutex>
using mutex = std::mutex;
inline void mutex_init(mutex*, const char*) {}
inline void mutex_destroy(mutex*) {}
#endif
/* end of lock.h */
