#include "user_stack_usage.h"

#include <limits.h>
#include <string.h>

static uint32_t count_untouched_stack(rt_thread_t thread)
{
    const uint8_t *stack = (const uint8_t *)thread->stack_addr;
    const uint32_t size = thread->stack_size;
    uint32_t remaining = 0;

    /* RT-Thread fills the stack with '#' during thread initialization.
     * Scan from the end furthest from the initial stack pointer.
     */
#ifdef ARCH_CPU_STACK_GROWS_UPWARD
    while (remaining < size && stack[size - 1U - remaining] == (uint8_t)'#')
    {
        ++remaining;
    }
#else
    /* Align the scan and skip whole words of fill bytes. memcpy permits a
     * word load without aliasing the arbitrary data already on a stack.
     */
    while (remaining < size && ((uintptr_t)(stack + remaining) & 3U) != 0U)
    {
        if (stack[remaining] != (uint8_t)'#')
        {
            return remaining;
        }
        ++remaining;
    }

    while (size - remaining >= sizeof(uint32_t))
    {
        uint32_t word;

        memcpy(&word, stack + remaining, sizeof(word));
        if (word != 0x23232323U)
        {
            break;
        }
        remaining += sizeof(word);
    }

    while (remaining < size && stack[remaining] == (uint8_t)'#')
    {
        ++remaining;
    }
#endif

    return remaining;
}

int user_stack_usage_snapshot(size_t first, user_stack_usage_info_t *entries,
                              size_t capacity, size_t *total)
{
    struct rt_object_information *information;
    rt_list_t *node;
    size_t live_count = 0;
    size_t copied = 0;
    size_t i;
    rt_base_t level;

    if (total == NULL || (entries == NULL && capacity != 0U) ||
        capacity > INT_MAX || rt_thread_self() == RT_NULL ||
        rt_interrupt_get_nest() != 0U)
    {
        return -1;
    }

    information = rt_object_get_information(RT_Object_Class_Thread);
    if (information == RT_NULL)
    {
        return -1;
    }

    /* On this single-core board, locking the scheduler keeps thread objects
     * and stacks alive while copying the page. Interrupts remain enabled.
     * Thread creation and defunct cleanup take place in thread context.
     */
    level = rt_enter_critical();
    rt_list_for_each(node, &information->object_list)
    {
        rt_object_t object = rt_list_entry(node, struct rt_object, list);
        rt_thread_t thread = (rt_thread_t)object;
        rt_uint8_t state = RT_SCHED_CTX(thread).stat & RT_THREAD_STAT_MASK;

        /* An INIT object may still be under construction. A CLOSE object
         * may remain registered after its stack was already released.
         */
        if (state == RT_THREAD_INIT || state == RT_THREAD_CLOSE ||
            thread->stack_addr == RT_NULL || thread->stack_size == 0U)
        {
            continue;
        }

        if (live_count >= first && copied < capacity)
        {
            user_stack_usage_info_t *entry = &entries[copied];

            (void)rt_thread_get_name(thread, entry->name, sizeof(entry->name));
            entry->stack_size = thread->stack_size;
            entry->remaining = count_untouched_stack(thread);
            entry->peak_used = entry->stack_size - entry->remaining;
            ++copied;
        }
        ++live_count;
    }
    rt_exit_critical_safe(level);

    /* The snapshots contain only values, so division can run after unlocking. */
    for (i = 0; i < copied; ++i)
    {
        user_stack_usage_info_t *entry = &entries[i];

        entry->peak_percent = (uint8_t)(((uint64_t)entry->peak_used * 100U +
                                         entry->stack_size / 2U) /
                                        entry->stack_size);
    }

    *total = live_count;
    return (int)copied;
}
