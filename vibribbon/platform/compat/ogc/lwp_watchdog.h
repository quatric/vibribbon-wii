#ifndef VIB_COMPAT_LWP_WATCHDOG_H
#define VIB_COMPAT_LWP_WATCHDOG_H
#include <stdint.h>
uint64_t gettime(void); /* microseconds */
#define ticks_to_millisecs(t) ((t) / 1000u)
#endif
