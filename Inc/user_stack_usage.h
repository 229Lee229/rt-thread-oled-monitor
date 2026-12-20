#ifndef USER_STACK_USAGE_H
#define USER_STACK_USAGE_H

#include <stddef.h>
#include <stdint.h>
#include <rtthread.h>

typedef struct
{
    char name[RT_NAME_MAX];
    uint32_t stack_size;
    uint32_t peak_used;
    uint32_t remaining;
    uint8_t peak_percent;
} user_stack_usage_info_t;

/* Copy a page of started, live RT-Thread objects and their stack high-water
 * estimates. Returns the number copied, or -1 on invalid input. On success,
 * total receives the number of live threads, regardless of page capacity.
 * A capacity of zero counts threads without scanning their stacks.
 * Call from a normal thread on the single-core board.
 */
int user_stack_usage_snapshot(size_t first, user_stack_usage_info_t *entries,
                              size_t capacity, size_t *total);

#endif /* USER_STACK_USAGE_H */
