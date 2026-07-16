/******************************************************************************
 * File: timer.h
 *
 * Purpose:
 * Provides cross-platform timing and CPU cycle counting utilities
 * required by the benchmarking suite to measure algorithm performance
 * accurately (latency, throughput, and CPU usage).
 ******************************************************************************/
#ifndef TIMER_H
#define TIMER_H

#include <stdint.h>

/*
 * get_time_ms()
 *
 * Retrieves the current system time in milliseconds.
 *
 * Parameters: None
 * Return: Time in milliseconds.
 */
double get_time_ms(void);

/*
 * Returns the native high-resolution hardware performance counter.
 *
 * Platform implementation:
 *
 *   x86/x64:
 *       Uses the processor Time Stamp Counter (RDTSC).
 *
 *   ARM:
 *       Uses the Generic Timer virtual counter (CNTVCT_EL0).
 *
 * Return:
 *       Platform-specific hardware counter value.
 */
uint64_t get_cpu_cycles(void);

/*
 * get_counter_name()
 *
 * Returns a human-readable description of the platform-specific hardware
 * performance counter used for benchmarking.
 *
 * Platform implementation:
 *   - x86/x64: Returns "CPU cycles".
 *   - ARM: Returns "Generic Timer Ticks".
 *   - Other platforms: Returns "Performance Counter".
 *
 * Return:
 *   A constant string identifying the hardware counter used by
 *   get_cpu_cycles().
 */
const char *get_counter_name(void);

#endif /* TIMER_H */
