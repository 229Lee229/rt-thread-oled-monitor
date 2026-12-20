#include "rt_monitor_port.h"

#include "stm32f1xx.h"

int rt_monitor_port_cycle_start(void)
{
    uint32_t first_cycle;

    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    if ((DWT->CTRL & DWT_CTRL_NOCYCCNT_Msk) != 0U)
    {
        return -1;
    }

    /* Preserve CYCCNT because a debugger or another module may use it. */
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    __DSB();
    __ISB();
    first_cycle = DWT->CYCCNT;
    __NOP();
    if (DWT->CYCCNT == first_cycle)
    {
        return -1;
    }

    return 0;
}

uint32_t rt_monitor_port_cycle_now(void)
{
    return DWT->CYCCNT;
}
