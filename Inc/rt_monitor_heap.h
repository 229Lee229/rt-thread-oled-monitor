#ifndef RT_MONITOR_HEAP_H
#define RT_MONITOR_HEAP_H

#include <stdint.h>
#include <rtthread.h>

typedef struct
{
    rt_size_t total;
    rt_size_t used;
    rt_size_t remaining;
    uint16_t usage_tenths;
} rt_monitor_heap_usage_t;

/* Read the system heap via rt_memory_info(). Call from normal thread
 * context because the allocator may take a lock. Sizes are bytes; the
 * usage is in tenths of a percent (0..1000), or UINT16_MAX if total is zero.
 * No operation is performed for a NULL result pointer.
 */
void rt_monitor_heap_snapshot(rt_monitor_heap_usage_t *usage);

#endif /* RT_MONITOR_HEAP_H */
