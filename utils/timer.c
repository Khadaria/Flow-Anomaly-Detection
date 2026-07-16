/******************************************************************************
 * File: timer.c
 *
 * Purpose:
 * Implements the cross-platform timing utilities defined in timer.h.
 ******************************************************************************/
#include "timer.h"
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#include <intrin.h>
#elif defined(__x86_64__) || defined(__i386__)
#include <x86intrin.h>
#endif

#ifndef TIME_UTC
#define TIME_UTC 1
#endif

/*
 * get_time_ms()
 *
 * Retrieves the current UTC system time with millisecond precision
 * using the standard C11 timespec_get() function.
 *
 * Return:
 *   Elapsed system time in milliseconds.
 */
double get_time_ms(void) {
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1000000.0;
}

/*
 * get_cpu_cycles()
 *
 * Retrieves the platform's native high-resolution hardware performance
 * counter for benchmarking.
 *
 * Platform implementation:
 *   - x86/x64: Uses the processor Time Stamp Counter (RDTSC).
 *   - ARM: Uses the Generic Timer virtual counter (CNTVCT_EL0).
 *
 * Return:
 *   Current value of the platform-specific hardware performance counter.
 */
uint64_t get_cpu_cycles(void)
{
#ifdef _WIN32
    return __rdtsc();

#elif defined(__x86_64__) || defined(__i386__)
    return __rdtsc();

#elif defined(__aarch64__) || defined(__arm__)

    uint64_t cnt;

    asm volatile("mrs %0, cntvct_el0" : "=r"(cnt));

    return cnt;

#else

    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);

    return (uint64_t)ts.tv_sec * 1000000000ULL + ts.tv_nsec;

#endif
}
/*
 * get_counter_name()
 *
 * Returns a descriptive name for the platform-specific hardware
 * performance counter used by the benchmarking framework.
 *
 * This function allows benchmark output to display architecture-
 * appropriate labels while using a common benchmarking interface.
 *
 * Return:
 *   Constant string identifying the performance counter.
 */
const char *get_counter_name(void)
{
#if defined(__x86_64__) || defined(_M_X64) || \
    defined(__i386__)  || defined(_M_IX86)

    return "CPU cycles";

#elif defined(__aarch64__) || defined(__arm__)

    return "Generic Timer Ticks";

#else

    return "Performance Counter";

#endif
}
