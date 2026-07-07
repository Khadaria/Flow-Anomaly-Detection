#include "timer.h"
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <x86intrin.h>
#endif

#ifndef TIME_UTC
#define TIME_UTC 1
#endif

double get_time_ms(void) {
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1000000.0;
}

uint64_t get_cpu_cycles(void) {
#ifdef _WIN32
    return __rdtsc();
#else
    return __rdtsc();
#endif
}
