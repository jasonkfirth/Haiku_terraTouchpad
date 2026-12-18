/* Project: Haiku Terra Touchpad Port; File: SupportDefs.h
 * Purpose: host-only types for exercising the production code.
 * Responsibilities: model scalar names; no assertion of kernel ABI compatibility.
 * Beta 6 ABI checks use real upstream headers in check_haiku_beta6.sh.
 */
#ifndef TEST_SUPPORT_DEFS_H
#define TEST_SUPPORT_DEFS_H
#include <stddef.h>
#include <stdint.h>
#include <inttypes.h>
using int8 = int8_t;
using uint8 = uint8_t;
using int16 = int16_t;
using uint16 = uint16_t;
using int32 = int32_t;
using uint32 = uint32_t;
using int64 = int64_t;
using uint64 = uint64_t;
using status_t = int32;
using bigtime_t = int64;
#define B_OK 0
#define B_ERROR (-1)
#define B_NO_INIT (-2)
#define B_BAD_VALUE (-3)
#define B_BAD_DATA (-4)
#define B_DEV_NOT_READY (-5)
#define B_BUSY (-6)
#define B_BAD_ADDRESS (-7)
#define B_BUFFER_OVERFLOW (-8)
#define B_TIMED_OUT (-9)
#define B_DEV_INVALID_IOCTL (-10)
#define B_INTERRUPTED (-11)
#define B_INFINITE_TIMEOUT INT64_MAX
#define B_PRId32 PRId32
#define B_PRIu32 PRIu32
#define B_PRIu8 PRIu8
#define B_PRIx8 PRIx8
#define B_PRId8 PRId8
#endif
/* end of SupportDefs.h */
