#include "user_cpu_usage.h"
#include "rt_monitor_port.h"

#include <stdbool.h>
#include <stddef.h>
#include <rthw.h>
#include <rtthread.h>

static rt_thread_t s_idle_thread;
static uint32_t s_previous_cycle;
static uint64_t s_total_cycles;
static uint64_t s_idle_cycles;
static uint32_t s_interrupt_depth;
static bool s_running_idle;
static bool s_initialized;

/* All accumulator access happens with interrupts masked. Unsigned subtraction
 * handles counter wrap, and the regular RT-Thread tick bounds the gap between
 * updates. Use 64-bit sums to allow sample windows longer than one wrap.
 */
static void account_cycles(void)
{
    uint32_t now = rt_monitor_port_cycle_now();
    uint32_t elapsed = now - s_previous_cycle;

    s_previous_cycle = now;
    s_total_cycles += elapsed;
    if (s_running_idle && s_interrupt_depth == 0U)
    {
        s_idle_cycles += elapsed;
    }
}

/* These hooks only account for time and update state; they never block.
 * RT-Thread's hooks bracket the logical scheduling and interrupt boundaries,
 * so the small assembly entry/exit overhead is attributed at those boundaries.
 */
static void on_thread_switch(rt_thread_t from, rt_thread_t to)
{
    rt_base_t level = rt_hw_interrupt_disable();

    RT_UNUSED(from);
    account_cycles();
    s_running_idle = (to == s_idle_thread);
    rt_hw_interrupt_enable(level);
}

static void on_interrupt_enter(void)
{
    rt_base_t level = rt_hw_interrupt_disable();

    account_cycles();
    ++s_interrupt_depth;
    rt_hw_interrupt_enable(level);
}

static void on_interrupt_leave(void)
{
    rt_base_t level = rt_hw_interrupt_disable();

    account_cycles();
    if (s_interrupt_depth != 0U)
    {
        --s_interrupt_depth;
    }
    rt_hw_interrupt_enable(level);
}

int user_cpu_usage_init(void)
{
    rt_base_t level;
    rt_thread_t current = rt_thread_self();

    if (current == RT_NULL || rt_interrupt_get_nest() != 0U)
    {
        return -1;
    }

    level = rt_hw_interrupt_disable();
    if (s_initialized)
    {
        rt_hw_interrupt_enable(level);
        return 0;
    }

    if (rt_monitor_port_cycle_start() != 0)
    {
        rt_hw_interrupt_enable(level);
        return -1;
    }

    s_idle_thread = rt_thread_idle_gethandler();
    s_running_idle = (current == s_idle_thread);
    s_interrupt_depth = 0U;
    s_total_cycles = 0U;
    s_idle_cycles = 0U;
    s_previous_cycle = rt_monitor_port_cycle_now();
    rt_scheduler_sethook(on_thread_switch);
    rt_interrupt_enter_sethook(on_interrupt_enter);
    rt_interrupt_leave_sethook(on_interrupt_leave);
    s_initialized = true;
    rt_hw_interrupt_enable(level);
    return 0;
}

int user_cpu_usage_sample(uint16_t *usage_tenths)
{
    rt_base_t level;
    uint64_t total;
    uint64_t busy;

    if (usage_tenths == NULL || !s_initialized || rt_interrupt_get_nest() != 0U)
    {
        return -1;
    }

    level = rt_hw_interrupt_disable();
    account_cycles();
    total = s_total_cycles;
    busy = total - s_idle_cycles;
    s_total_cycles = 0U;
    s_idle_cycles = 0U;
    rt_hw_interrupt_enable(level);

    if (total == 0U)
    {
        return -1;
    }

    /* Round the measured fraction to one decimal place without floating point. */
    *usage_tenths = (uint16_t)((busy * 1000U + total / 2U) / total);
    return 0;
}
