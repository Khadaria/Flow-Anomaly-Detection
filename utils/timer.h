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
 * get_cpu_cycles()
 *
 * Retrieves the current CPU cycle count using the RDTSC instruction.
 *
 * Parameters: None
 * Return: Absolute number of CPU cycles elapsed.
 */
uint64_t get_cpu_cycles(void);

#endif /* TIMER_H */
