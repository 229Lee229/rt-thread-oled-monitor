#ifndef RT_MONITOR_PORT_H
#define RT_MONITOR_PORT_H

#include <stdint.h>

/* Enable a free-running 32-bit cycle counter and check that it advances.
 * Return 0 on success or -1 when the counter is unavailable. Do not reset
 * a counter already in use. Called with interrupts masked.
 */
int rt_monitor_port_cycle_start(void);

/* Read elapsed cycles modulo 2^32. This function must be nonblocking and
 * callable from interrupt and scheduler hooks. The counter must advance at
 * a stable rate across active and idle execution for accurate CPU usage.
 */
uint32_t rt_monitor_port_cycle_now(void);

#endif /* RT_MONITOR_PORT_H */
