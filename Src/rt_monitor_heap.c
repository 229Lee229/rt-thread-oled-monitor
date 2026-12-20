#include "rt_monitor_heap.h"

void rt_monitor_heap_snapshot(rt_monitor_heap_usage_t *usage)
{
    if (usage == RT_NULL)
    {
        return;
    }

    /* The allocator protects this snapshot internally. Small-memory block
     * headers can contribute to used memory, so saturate at reported total.
     */
    rt_memory_info(&usage->total, &usage->used, RT_NULL);
    if (usage->used > usage->total)
    {
        usage->used = usage->total;
    }

    usage->remaining = usage->total - usage->used;
    usage->usage_tenths = (usage->total == 0U) ? UINT16_MAX :
        (uint16_t)(((uint64_t)usage->used * 1000U + usage->total / 2U) /
                   usage->total);
}
