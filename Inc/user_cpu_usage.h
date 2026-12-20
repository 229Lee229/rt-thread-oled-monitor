#ifndef USER_CPU_USAGE_H
#define USER_CPU_USAGE_H

#include <stdint.h>

/* Initialize once from normal thread context. Uses the port cycle counter
 * and the RT-Thread single-core scheduler and interrupt hooks. The monitor
 * must own these hook slots throughout its lifetime.
 * Returns 0 on success or -1 if the counter or calling context is unavailable.
 */
int user_cpu_usage_init(void);

/* The measurement window starts at initialization or the last successful
 * sample. The result is in tenths of a percent (0..1000), including interrupt
 * time. Use a single sampling thread because each sample consumes its window.
 * On error the output is not modified.
 */
int user_cpu_usage_sample(uint16_t *usage_tenths);

#endif /* USER_CPU_USAGE_H */
