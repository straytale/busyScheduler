#ifndef COMMON_H
#define COMMON_H

#include <stdint.h>

/*
 * Fixed-width integer types.
 *
 * Previously these were macros over `unsigned long` etc.  `unsigned long`
 * is only 32 bits on Windows (LLP64), which silently broke the U64 timer
 * and made pointer casts to time_t undefined.  Use <stdint.h> typedefs
 * so the widths are guaranteed on every platform.
 */
typedef uint8_t U8;
typedef uint16_t U16;
typedef uint32_t U32;
typedef uint64_t U64;

#define TRUE (1)
#define FALSE (0)

/*
 * Sentinel returned when a task list is empty.
 *
 * Task IDs are U8 values in the range [0, NUM_OF_TASK).  The old value
 * 0xFFFF could never compare equal to a U8 variable, so the empty-queue
 * check in sche.c never fired.  NOTHING is now -1.  pop_list() returns
 * U32 (verified in list.h, 2026-12-13), so NOTHING materializes as
 * UINT32_MAX there; callers compare the U32 pop result against
 * NUM_OF_TASK: any value >= NUM_OF_TASK means "no task".  That check
 * stays correct whether the underlying list returns -1, 0xFF, or
 * 0xFFFF for empty, and avoids an implementation-defined U32->int
 * conversion.
 */
#define NOTHING (-1)

#endif
