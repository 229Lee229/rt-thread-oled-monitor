#ifndef RT_MONITOR_H
#define RT_MONITOR_H

#include "drv_bus.h"

typedef struct
{
    /* Open the I2C bus and return its adapter. Called by the monitor thread
     * at initialization and again when recovering from a disconnected display.
     */
    drv_status_t (*open_i2c)(const drv_i2c_t **bus);
    /* Optional display label for a kernel thread name. A NULL callback or
     * result keeps the original name. Returned text is consumed immediately.
     */
    const char *(*thread_label)(const char *name);
    const char *thread_name;
    uint32_t refresh_ms;
    uint32_t page_period_ms;
    uint32_t stack_size;
    uint8_t priority;
    uint32_t time_slice;
} rt_monitor_config_t;

/* Fill default settings. The application must also provide open_i2c. */
void rt_monitor_config_default(rt_monitor_config_t *config);

/* Start the singleton monitor from application initialization. Configuration
 * fields are copied. Call once from a single initialization thread. Further
 * calls after a successful start leave the running configuration in use.
 * Returns 0 on success or -1 on invalid configuration or thread start failure.
 */
int rt_monitor_start(const rt_monitor_config_t *config);

#endif /* RT_MONITOR_H */
