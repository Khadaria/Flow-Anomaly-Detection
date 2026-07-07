#ifndef TIMER_H
#define TIMER_H

#include <stdint.h>

/* Get current time in milliseconds */
double get_time_ms(void);

/* Get current CPU cycle count */
uint64_t get_cpu_cycles(void);

#endif /* TIMER_H */
