#include "rt_monitor.h"

#include <rtthread.h>
#include <string.h>

#include "drv_ssd1306.h"
#include "rt_monitor_heap.h"
#include "user_cpu_usage.h"
#include "user_stack_usage.h"

#define USER_OLED_TEXT_COLUMNS      (DRV_SSD1306_WIDTH / DRV_SSD1306_CHAR_WIDTH)
#define USER_OLED_RESOURCE_ROW      0U
#define USER_OLED_HEAP_BYTES_ROW    1U
#define USER_OLED_STACK_HEADER_ROW  2U
#define USER_OLED_STACK_FIRST_ROW   3U
#define USER_OLED_STACK_ROWS        (DRV_SSD1306_PAGE_COUNT - USER_OLED_STACK_FIRST_ROW)
static rt_monitor_config_t s_config;
static rt_tick_t s_refresh_ticks;
static uint32_t s_page_hold;

static rt_thread_t s_oled_thread = RT_NULL;
static drv_ssd1306_t s_oled;
static volatile drv_status_t s_oled_status = DRV_NOT_FOUND;
static volatile uint16_t s_cpu_usage_tenths = UINT16_MAX;
static rt_monitor_heap_usage_t s_heap_usage;
static user_stack_usage_info_t s_stack_rows[USER_OLED_STACK_ROWS];
static char s_displayed_rows[DRV_SSD1306_PAGE_COUNT][USER_OLED_TEXT_COLUMNS + 1U];
static uint8_t s_synced_pages;

static void oled_reset_rows(void)
{
    uint8_t page;

    /* A successful driver init clears the physical screen and framebuffer. */
    for (page = 0U; page < DRV_SSD1306_PAGE_COUNT; ++page)
    {
        memset(s_displayed_rows[page], ' ', USER_OLED_TEXT_COLUMNS);
        s_displayed_rows[page][USER_OLED_TEXT_COLUMNS] = '\0';
    }
    s_synced_pages = (uint8_t)((1U << DRV_SSD1306_PAGE_COUNT) - 1U);
}

static drv_status_t oled_init(void)
{
    const drv_i2c_t *bus = RT_NULL;
    drv_status_t status = s_config.open_i2c(&bus);

    if (status != DRV_OK)
    {
        return status;
    }

    rt_thread_mdelay(100);
    status = drv_ssd1306_init(&s_oled, bus, DRV_SSD1306_ADDR7);
    if (status == DRV_NOT_FOUND)
    {
        status = drv_ssd1306_init(&s_oled, bus, 0x3DU);
    }
    if (status == DRV_OK)
    {
        oled_reset_rows();
    }
    return status;
}

/* Update the resource row every interval to detect a disconnected display.
 * Only transmit other changed rows; padding clears disappeared threads.
 */
static drv_status_t oled_write_row(uint8_t page, const char *text)
{
    char padded[USER_OLED_TEXT_COLUMNS + 1U];
    uint8_t page_bit = (uint8_t)(1U << page);
    size_t length = strlen(text);
    drv_status_t status;

    if (length > USER_OLED_TEXT_COLUMNS)
    {
        length = USER_OLED_TEXT_COLUMNS;
    }
    memset(padded, ' ', USER_OLED_TEXT_COLUMNS);
    memcpy(padded, text, length);
    padded[USER_OLED_TEXT_COLUMNS] = '\0';

    if (page != USER_OLED_RESOURCE_ROW && (s_synced_pages & page_bit) != 0U &&
        memcmp(s_displayed_rows[page], padded, sizeof(padded)) == 0)
    {
        return DRV_OK;
    }

    status = drv_ssd1306_draw_text(&s_oled, 0U, page * 8U, padded);
    if (status == DRV_OK)
    {
        status = drv_ssd1306_refresh_pages(&s_oled, page, 1U);
    }
    if (status == DRV_OK)
    {
        memcpy(s_displayed_rows[page], padded, sizeof(padded));
        s_synced_pages |= page_bit;
    }
    else
    {
        s_synced_pages &= (uint8_t)~page_bit;
    }
    return status;
}

static const char *oled_thread_label(const char *name)
{
    if (s_config.thread_label != RT_NULL)
    {
        const char *label = s_config.thread_label(name);
        if (label != RT_NULL)
        {
            return label;
        }
    }

    return name;
}

/* Each percentage occupies six characters including its percent sign. */
static void oled_format_percent(char *text, size_t size, uint16_t usage_tenths)
{
    if (usage_tenths <= 1000U)
    {
        rt_snprintf(text, size, "%3u.%u%%",
                    (unsigned int)(usage_tenths / 10U),
                    (unsigned int)(usage_tenths % 10U));
    }
    else
    {
        rt_snprintf(text, size, "---.-%%");
    }
}

static void oled_format_resources(char *line, size_t size, uint16_t cpu_usage)
{
    char cpu[7];
    char heap[7];

    oled_format_percent(cpu, sizeof(cpu), cpu_usage);
    oled_format_percent(heap, sizeof(heap), s_heap_usage.usage_tenths);
    rt_snprintf(line, size, "CPU%s HEAP%s", cpu, heap);
}

static void oled_format_heap_bytes(char *line, size_t size)
{
    int length;

    if (s_heap_usage.total == 0U)
    {
        rt_snprintf(line, size, "Heap data unavailable");
        return;
    }

    length = rt_snprintf(line, size, "Used:%lu Free:%luB",
                         (unsigned long)s_heap_usage.used,
                         (unsigned long)s_heap_usage.remaining);
    if (length >= (int)size)
    {
        rt_snprintf(line, size, "U:%luB F:%luB",
                    (unsigned long)s_heap_usage.used,
                    (unsigned long)s_heap_usage.remaining);
    }
}

static drv_status_t oled_show_monitor(uint16_t usage_tenths, size_t *first, uint32_t *held)
{
    char line[USER_OLED_TEXT_COLUMNS + 1U];
    size_t total = 0U;
    size_t pages;
    uint8_t row;
    int count;
    drv_status_t status;

    rt_monitor_heap_snapshot(&s_heap_usage);
    count = user_stack_usage_snapshot(*first, s_stack_rows, USER_OLED_STACK_ROWS, &total);
    if (count >= 0 && *first != 0U && *first >= total)
    {
        *first = 0U;
        *held = 0U;
        count = user_stack_usage_snapshot(*first, s_stack_rows, USER_OLED_STACK_ROWS, &total);
    }
    if (count < 0)
    {
        total = 0U;
        *first = 0U;
        *held = 0U;
    }

    pages = (total == 0U) ? 1U : (total + USER_OLED_STACK_ROWS - 1U) / USER_OLED_STACK_ROWS;
    oled_format_resources(line, sizeof(line), usage_tenths);
    status = oled_write_row(USER_OLED_RESOURCE_ROW, line);
    if (status == DRV_OK)
    {
        oled_format_heap_bytes(line, sizeof(line));
        status = oled_write_row(USER_OLED_HEAP_BYTES_ROW, line);
    }
    if (status == DRV_OK)
    {
        if (pages > 1U)
        {
            rt_snprintf(line, sizeof(line), "STK%lu/%lu MAX%% FREE(B)",
                        (unsigned long)(*first / USER_OLED_STACK_ROWS + 1U),
                        (unsigned long)pages);
        }
        else
        {
            rt_snprintf(line, sizeof(line), "THREAD   MAX%% FREE(B)");
        }
        status = oled_write_row(USER_OLED_STACK_HEADER_ROW, line);
    }

    for (row = 0U; row < USER_OLED_STACK_ROWS && status == DRV_OK; ++row)
    {
        if ((int)row < count)
        {
            const user_stack_usage_info_t *stack = &s_stack_rows[row];
            rt_snprintf(line, sizeof(line), "%-8.8s %3u%% %6lu", oled_thread_label(stack->name),
                        (unsigned int)stack->peak_percent, (unsigned long)stack->remaining);
        }
        else if (count < 0 && row == 0U)
        {
            rt_snprintf(line, sizeof(line), "Stack unavailable");
        }
        else
        {
            line[0] = '\0';
        }
        status = oled_write_row(USER_OLED_STACK_FIRST_ROW + row, line);
    }

    if (status == DRV_OK && pages > 1U)
    {
        ++(*held);
        if (*held >= s_page_hold)
        {
            *first += USER_OLED_STACK_ROWS;
            if (*first >= total)
            {
                *first = 0U;
            }
            *held = 0U;
        }
    }
    else if (pages == 1U)
    {
        *held = 0U;
    }

    return status;
}

static void oled_entry(void *parameter)
{
    const rt_tick_t period = s_refresh_ticks;
    rt_tick_t wake_tick;
    size_t first = 0U;
    uint32_t held = 0U;
    bool display_ready;
    bool monitor_ready;

    RT_UNUSED(parameter);

    s_oled_status = oled_init();
    display_ready = (s_oled_status == DRV_OK);
    if (display_ready)
    {
        s_oled_status = oled_show_monitor(UINT16_MAX, &first, &held);
        display_ready = (s_oled_status != DRV_NOT_FOUND);
    }
    monitor_ready = (user_cpu_usage_init() == 0);
    wake_tick = rt_tick_get();

    while (1)
    {
        uint16_t usage = UINT16_MAX;

        (void)rt_thread_delay_until(&wake_tick, period);
        if (!monitor_ready || user_cpu_usage_sample(&usage) != 0)
        {
            usage = UINT16_MAX;
        }
        s_cpu_usage_tenths = usage;

        if (!display_ready)
        {
            s_oled_status = oled_init();
            display_ready = (s_oled_status == DRV_OK);
            if (!display_ready)
            {
                continue;
            }
            first = 0U;
            held = 0U;
        }

        s_oled_status = oled_show_monitor(usage, &first, &held);
        if (s_oled_status == DRV_NOT_FOUND)
        {
            display_ready = false;
        }
    }
}

void rt_monitor_config_default(rt_monitor_config_t *config)
{
    if (config == RT_NULL)
    {
        return;
    }

    config->open_i2c = RT_NULL;
    config->thread_label = RT_NULL;
    config->thread_name = "Thread_UserOLED";
    config->refresh_ms = 1000U;
    config->page_period_ms = 2000U;
    config->stack_size = 1024U;
    config->priority = 15U;
    config->time_slice = 10U;
}

int rt_monitor_start(const rt_monitor_config_t *config)
{
    rt_err_t result;
    uint64_t refresh_ticks;

    if (s_oled_thread != RT_NULL)
    {
        return 0;
    }

    if (config == RT_NULL || config->open_i2c == RT_NULL ||
        config->thread_name == RT_NULL || config->thread_name[0] == '\0' ||
        config->refresh_ms == 0U || config->page_period_ms == 0U ||
        config->stack_size == 0U || config->priority >= RT_THREAD_PRIORITY_MAX ||
        config->time_slice == 0U)
    {
        return -1;
    }

    /* The thread-delay timer accepts positive periods below half the tick range. */
    refresh_ticks = ((uint64_t)config->refresh_ms * RT_TICK_PER_SECOND + 999U) / 1000U;
    if (refresh_ticks == 0U || refresh_ticks >= RT_TICK_MAX / 2U)
    {
        return -1;
    }

    /* Copy the configuration before the worker can run. */
    s_config = *config;
    s_refresh_ticks = (rt_tick_t)refresh_ticks;
    s_page_hold = config->page_period_ms / config->refresh_ms;
    if (config->page_period_ms % config->refresh_ms != 0U)
    {
        ++s_page_hold;
    }

    s_oled_thread = rt_thread_create(config->thread_name, oled_entry, RT_NULL,
                                     config->stack_size, config->priority,
                                     config->time_slice);
    if (s_oled_thread == RT_NULL)
    {
        s_oled_status = DRV_ERROR;
        return -1;
    }

    result = rt_thread_startup(s_oled_thread);
    if (result != RT_EOK)
    {
        (void)rt_thread_delete(s_oled_thread);
        s_oled_thread = RT_NULL;
        s_oled_status = DRV_ERROR;
        return -1;
    }

    return 0;
}
