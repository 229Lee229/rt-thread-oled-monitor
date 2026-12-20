#ifndef DRV_SSD1306_H
#define DRV_SSD1306_H

#include "drv_bus.h"

#define DRV_SSD1306_ADDR7       0x3CU
#define DRV_SSD1306_WIDTH       128U
#define DRV_SSD1306_HEIGHT      64U
#define DRV_SSD1306_PAGE_COUNT  (DRV_SSD1306_HEIGHT / 8U)
#define DRV_SSD1306_BUFFER_SIZE (DRV_SSD1306_WIDTH * DRV_SSD1306_PAGE_COUNT)
#define DRV_SSD1306_CHAR_WIDTH  6U
#define DRV_SSD1306_CHAR_HEIGHT 8U

typedef struct
{
    drv_i2c_t i2c;
    uint8_t addr7;
    bool initialized;
    uint8_t framebuffer[DRV_SSD1306_BUFFER_SIZE];
} drv_ssd1306_t;

/* 128x64 module with internal charge pump, unshifted address 0x3C or 0x3D.
 * Initialize after module power/reset has stabilized. A successful init
 * clears the framebuffer and screen. Use one caller thread for a device,
 * or serialize access to that device and its framebuffer in the application.
 */
drv_status_t drv_ssd1306_init(drv_ssd1306_t *device, const drv_i2c_t *i2c,
                             uint8_t addr7);

/* Update the framebuffer only. Coordinates are pixels with origin at top left. */
drv_status_t drv_ssd1306_clear(drv_ssd1306_t *device);
drv_status_t drv_ssd1306_draw_pixel(drv_ssd1306_t *device, uint8_t x, uint8_t y,
                                   bool on);

/* Opaque 5x7 ASCII glyphs in 6x8 cells. Non-printable bytes use '?'.
 * Text starts at a pixel coordinate and stops at the right edge without wrapping.
 * The first complete character cell must fit on the screen.
 */
drv_status_t drv_ssd1306_draw_char(drv_ssd1306_t *device, uint8_t x, uint8_t y,
                                  char ch);
drv_status_t drv_ssd1306_draw_text(drv_ssd1306_t *device, uint8_t x, uint8_t y,
                                  const char *text);

/* Transfer the framebuffer, or a range of its 8-pixel-high pages, to the display.
 * A failed update may have transferred some pages. The buffer remains available
 * and either function can be retried. Use thread context for I2C transfers.
 */
drv_status_t drv_ssd1306_refresh(drv_ssd1306_t *device);
drv_status_t drv_ssd1306_refresh_pages(drv_ssd1306_t *device, uint8_t first_page,
                                      uint8_t page_count);

#endif
