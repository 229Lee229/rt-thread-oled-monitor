#include "drv_ssd1306.h"

#include <stddef.h>
#include <string.h>

#define SSD1306_CONTROL_COMMAND 0x00U
#define SSD1306_CONTROL_DATA    0x40U
#define SSD1306_DISPLAY_ON      0xAFU

/* Five columns per glyph, bit 0 at the top. Render a blank sixth column
 * and eighth row so characters overwrite their entire cell.
 */
static const uint8_t s_ascii_font[95][5] =
{
    {0x00, 0x00, 0x00, 0x00, 0x00}, /* space */
    {0x00, 0x00, 0x5F, 0x00, 0x00}, /* ! */
    {0x00, 0x07, 0x00, 0x07, 0x00}, /* " */
    {0x14, 0x7F, 0x14, 0x7F, 0x14}, /* # */
    {0x24, 0x2A, 0x7F, 0x2A, 0x12}, /* $ */
    {0x23, 0x13, 0x08, 0x64, 0x62}, /* % */
    {0x36, 0x49, 0x56, 0x20, 0x50}, /* & */
    {0x00, 0x00, 0x03, 0x00, 0x00}, /* ' */
    {0x00, 0x1C, 0x22, 0x41, 0x00}, /* ( */
    {0x00, 0x41, 0x22, 0x1C, 0x00}, /* ) */
    {0x14, 0x08, 0x3E, 0x08, 0x14}, /* * */
    {0x08, 0x08, 0x3E, 0x08, 0x08}, /* + */
    {0x00, 0x40, 0x60, 0x00, 0x00}, /* , */
    {0x08, 0x08, 0x08, 0x08, 0x08}, /* - */
    {0x00, 0x00, 0x60, 0x00, 0x00}, /* . */
    {0x20, 0x10, 0x08, 0x04, 0x02}, /* / */
    {0x3E, 0x41, 0x49, 0x41, 0x3E}, /* 0 */
    {0x00, 0x42, 0x7F, 0x40, 0x00}, /* 1 */
    {0x62, 0x51, 0x49, 0x49, 0x46}, /* 2 */
    {0x22, 0x41, 0x49, 0x49, 0x36}, /* 3 */
    {0x18, 0x14, 0x12, 0x7F, 0x10}, /* 4 */
    {0x2F, 0x49, 0x49, 0x49, 0x31}, /* 5 */
    {0x3E, 0x49, 0x49, 0x49, 0x30}, /* 6 */
    {0x01, 0x61, 0x11, 0x09, 0x07}, /* 7 */
    {0x36, 0x49, 0x49, 0x49, 0x36}, /* 8 */
    {0x06, 0x49, 0x49, 0x49, 0x3E}, /* 9 */
    {0x00, 0x00, 0x36, 0x00, 0x00}, /* : */
    {0x00, 0x40, 0x36, 0x00, 0x00}, /* ; */
    {0x08, 0x14, 0x22, 0x41, 0x00}, /* < */
    {0x14, 0x14, 0x14, 0x14, 0x14}, /* = */
    {0x00, 0x41, 0x22, 0x14, 0x08}, /* > */
    {0x02, 0x01, 0x59, 0x09, 0x06}, /* ? */
    {0x3E, 0x41, 0x5D, 0x55, 0x1E}, /* @ */
    {0x7E, 0x09, 0x09, 0x09, 0x7E}, /* A */
    {0x7F, 0x49, 0x49, 0x49, 0x36}, /* B */
    {0x3E, 0x41, 0x41, 0x41, 0x22}, /* C */
    {0x7F, 0x41, 0x41, 0x22, 0x1C}, /* D */
    {0x7F, 0x49, 0x49, 0x49, 0x41}, /* E */
    {0x7F, 0x09, 0x09, 0x09, 0x01}, /* F */
    {0x3E, 0x41, 0x49, 0x49, 0x7A}, /* G */
    {0x7F, 0x08, 0x08, 0x08, 0x7F}, /* H */
    {0x00, 0x41, 0x7F, 0x41, 0x00}, /* I */
    {0x20, 0x40, 0x41, 0x3F, 0x01}, /* J */
    {0x7F, 0x08, 0x14, 0x22, 0x41}, /* K */
    {0x7F, 0x40, 0x40, 0x40, 0x40}, /* L */
    {0x7F, 0x02, 0x0C, 0x02, 0x7F}, /* M */
    {0x7F, 0x04, 0x08, 0x10, 0x7F}, /* N */
    {0x3E, 0x41, 0x41, 0x41, 0x3E}, /* O */
    {0x7F, 0x09, 0x09, 0x09, 0x06}, /* P */
    {0x3E, 0x41, 0x51, 0x21, 0x5E}, /* Q */
    {0x7F, 0x09, 0x19, 0x29, 0x46}, /* R */
    {0x26, 0x49, 0x49, 0x49, 0x32}, /* S */
    {0x01, 0x01, 0x7F, 0x01, 0x01}, /* T */
    {0x3F, 0x40, 0x40, 0x40, 0x3F}, /* U */
    {0x1F, 0x20, 0x40, 0x20, 0x1F}, /* V */
    {0x3F, 0x40, 0x38, 0x40, 0x3F}, /* W */
    {0x63, 0x14, 0x08, 0x14, 0x63}, /* X */
    {0x03, 0x04, 0x78, 0x04, 0x03}, /* Y */
    {0x61, 0x51, 0x49, 0x45, 0x43}, /* Z */
    {0x00, 0x7F, 0x41, 0x41, 0x00}, /* [ */
    {0x02, 0x04, 0x08, 0x10, 0x20}, /* backslash */
    {0x00, 0x41, 0x41, 0x7F, 0x00}, /* ] */
    {0x04, 0x02, 0x01, 0x02, 0x04}, /* ^ */
    {0x40, 0x40, 0x40, 0x40, 0x40}, /* _ */
    {0x00, 0x01, 0x02, 0x00, 0x00}, /* ` */
    {0x20, 0x54, 0x54, 0x54, 0x78}, /* a */
    {0x7F, 0x48, 0x44, 0x44, 0x38}, /* b */
    {0x38, 0x44, 0x44, 0x44, 0x28}, /* c */
    {0x38, 0x44, 0x44, 0x48, 0x7F}, /* d */
    {0x38, 0x54, 0x54, 0x54, 0x18}, /* e */
    {0x08, 0x7E, 0x09, 0x01, 0x02}, /* f */
    {0x18, 0x24, 0x24, 0x24, 0x7C}, /* g */
    {0x7F, 0x08, 0x04, 0x04, 0x78}, /* h */
    {0x00, 0x44, 0x7D, 0x40, 0x00}, /* i */
    {0x20, 0x40, 0x44, 0x3D, 0x00}, /* j */
    {0x7F, 0x10, 0x28, 0x44, 0x00}, /* k */
    {0x00, 0x41, 0x7F, 0x40, 0x00}, /* l */
    {0x7C, 0x04, 0x38, 0x04, 0x78}, /* m */
    {0x7C, 0x08, 0x04, 0x04, 0x78}, /* n */
    {0x38, 0x44, 0x44, 0x44, 0x38}, /* o */
    {0x7C, 0x14, 0x14, 0x14, 0x08}, /* p */
    {0x08, 0x14, 0x14, 0x14, 0x7C}, /* q */
    {0x7C, 0x08, 0x04, 0x04, 0x08}, /* r */
    {0x48, 0x54, 0x54, 0x54, 0x24}, /* s */
    {0x04, 0x3F, 0x44, 0x40, 0x20}, /* t */
    {0x3C, 0x40, 0x40, 0x20, 0x7C}, /* u */
    {0x1C, 0x20, 0x40, 0x20, 0x1C}, /* v */
    {0x3C, 0x40, 0x30, 0x40, 0x3C}, /* w */
    {0x44, 0x28, 0x10, 0x28, 0x44}, /* x */
    {0x0C, 0x50, 0x50, 0x50, 0x3C}, /* y */
    {0x44, 0x64, 0x54, 0x4C, 0x44}, /* z */
    {0x00, 0x08, 0x36, 0x41, 0x00}, /* { */
    {0x00, 0x00, 0x7F, 0x00, 0x00}, /* | */
    {0x00, 0x41, 0x36, 0x08, 0x00}, /* } */
    {0x08, 0x04, 0x08, 0x10, 0x08}, /* ~ */
};

static void ssd1306_lock(drv_ssd1306_t *device)
{
    if (device->i2c.lock != NULL)
    {
        device->i2c.lock(device->i2c.context);
    }
}

static void ssd1306_unlock(drv_ssd1306_t *device)
{
    if (device->i2c.unlock != NULL)
    {
        device->i2c.unlock(device->i2c.context);
    }
}

static drv_status_t ssd1306_write_commands(drv_ssd1306_t *device,
                                           const uint8_t *commands, uint16_t length)
{
    return device->i2c.write(device->i2c.context, device->addr7, SSD1306_CONTROL_COMMAND,
                             commands, length);
}

static drv_status_t ssd1306_write_page(drv_ssd1306_t *device, uint8_t page)
{
    const uint8_t address_commands[] = {(uint8_t)(0xB0U | page), 0x00U, 0x10U};
    drv_status_t status;

    /* Keep the page/column address and its data together on a shared I2C bus. */
    ssd1306_lock(device);
    status = ssd1306_write_commands(device, address_commands, sizeof(address_commands));
    if (status == DRV_OK)
    {
        /* One page takes about 12 ms at the board's default 100 kHz. */
        status = device->i2c.write(device->i2c.context, device->addr7, SSD1306_CONTROL_DATA,
                                   &device->framebuffer[page * DRV_SSD1306_WIDTH],
                                   DRV_SSD1306_WIDTH);
    }
    ssd1306_unlock(device);
    return status;
}

static drv_status_t ssd1306_write_pages(drv_ssd1306_t *device, uint8_t first_page,
                                       uint8_t page_count)
{
    uint8_t page;
    drv_status_t status = DRV_OK;

    for (page = first_page; page < first_page + page_count && status == DRV_OK; ++page)
    {
        status = ssd1306_write_page(device, page);
    }
    return status;
}

drv_status_t drv_ssd1306_init(drv_ssd1306_t *device, const drv_i2c_t *i2c,
                             uint8_t addr7)
{
    static const uint8_t init_commands[] =
    {
        0xAEU,          /* Display off while configuring and clearing RAM. */
        0xD5U, 0x80U,   /* Display clock divide ratio / oscillator. */
        0xA8U, 0x3FU,   /* Multiplex ratio: 64 rows. */
        0xD3U, 0x00U,   /* Display offset: 0. */
        0x40U,          /* Display start line: 0. */
        0x8DU, 0x14U,   /* Enable internal charge pump. */
        0x20U, 0x02U,   /* Page addressing mode. */
        0xA1U, 0xC8U,   /* Segment remap and COM scan orientation. */
        0xDAU, 0x12U,   /* COM pin configuration for 128x64. */
        0x81U, 0x7FU,   /* Contrast. */
        0xD9U, 0xF1U,   /* Pre-charge period for internal charge pump. */
        0xDBU, 0x30U,   /* VCOMH deselect level. */
        0x2EU,          /* Stop hardware scrolling. */
        0xA4U, 0xA6U,   /* Follow display RAM with normal polarity. */
    };
    static const uint8_t display_on = SSD1306_DISPLAY_ON;
    drv_status_t status = DRV_OK;

    if (device == NULL || i2c == NULL || i2c->write == NULL ||
        (addr7 != 0x3CU && addr7 != 0x3DU) ||
        ((i2c->lock == NULL) != (i2c->unlock == NULL)))
    {
        return DRV_INVALID;
    }

    device->i2c = *i2c;
    device->addr7 = addr7;
    device->initialized = false;
    memset(device->framebuffer, 0, sizeof(device->framebuffer));

    ssd1306_lock(device);
    if (device->i2c.probe != NULL)
    {
        status = device->i2c.probe(device->i2c.context, device->addr7);
    }
    if (status == DRV_OK)
    {
        status = ssd1306_write_commands(device, init_commands, sizeof(init_commands));
    }
    ssd1306_unlock(device);

    if (status == DRV_OK)
    {
        status = ssd1306_write_pages(device, 0U, DRV_SSD1306_PAGE_COUNT);
    }
    if (status == DRV_OK)
    {
        ssd1306_lock(device);
        status = ssd1306_write_commands(device, &display_on, 1U);
        ssd1306_unlock(device);
    }
    device->initialized = (status == DRV_OK);
    return status;
}

static void ssd1306_set_pixel(drv_ssd1306_t *device, uint8_t x, uint8_t y, bool on)
{
    uint8_t *data = &device->framebuffer[(y / 8U) * DRV_SSD1306_WIDTH + x];
    uint8_t mask = (uint8_t)(1U << (y % 8U));

    if (on)
    {
        *data |= mask;
    }
    else
    {
        *data &= (uint8_t)~mask;
    }
}

drv_status_t drv_ssd1306_clear(drv_ssd1306_t *device)
{
    if (device == NULL || !device->initialized)
    {
        return DRV_INVALID;
    }

    memset(device->framebuffer, 0, sizeof(device->framebuffer));
    return DRV_OK;
}

drv_status_t drv_ssd1306_draw_pixel(drv_ssd1306_t *device, uint8_t x, uint8_t y,
                                   bool on)
{
    if (device == NULL || !device->initialized ||
        x >= DRV_SSD1306_WIDTH || y >= DRV_SSD1306_HEIGHT)
    {
        return DRV_INVALID;
    }

    ssd1306_set_pixel(device, x, y, on);
    return DRV_OK;
}

static bool ssd1306_cell_fits(uint8_t x, uint8_t y)
{
    return x <= DRV_SSD1306_WIDTH - DRV_SSD1306_CHAR_WIDTH &&
           y <= DRV_SSD1306_HEIGHT - DRV_SSD1306_CHAR_HEIGHT;
}

static void ssd1306_draw_cell(drv_ssd1306_t *device, uint8_t x, uint8_t y, char ch)
{
    const uint8_t *glyph;
    uint8_t column;
    uint8_t row;

    if ((uint8_t)ch < 32U || (uint8_t)ch > 126U)
    {
        ch = '?';
    }
    glyph = s_ascii_font[(uint8_t)ch - 32U];
    for (column = 0U; column < DRV_SSD1306_CHAR_WIDTH; ++column)
    {
        uint8_t bits = (column < 5U) ? glyph[column] : 0U;

        for (row = 0U; row < DRV_SSD1306_CHAR_HEIGHT; ++row)
        {
            ssd1306_set_pixel(device, x + column, y + row, (bits & (1U << row)) != 0U);
        }
    }
}

drv_status_t drv_ssd1306_draw_char(drv_ssd1306_t *device, uint8_t x, uint8_t y,
                                  char ch)
{
    if (device == NULL || !device->initialized || !ssd1306_cell_fits(x, y))
    {
        return DRV_INVALID;
    }

    ssd1306_draw_cell(device, x, y, ch);
    return DRV_OK;
}

drv_status_t drv_ssd1306_draw_text(drv_ssd1306_t *device, uint8_t x, uint8_t y,
                                  const char *text)
{
    if (device == NULL || !device->initialized || text == NULL || !ssd1306_cell_fits(x, y))
    {
        return DRV_INVALID;
    }

    while (*text != '\0' && x <= DRV_SSD1306_WIDTH - DRV_SSD1306_CHAR_WIDTH)
    {
        ssd1306_draw_cell(device, x, y, *text);
        ++text;
        x += DRV_SSD1306_CHAR_WIDTH;
    }
    return DRV_OK;
}

drv_status_t drv_ssd1306_refresh(drv_ssd1306_t *device)
{
    return drv_ssd1306_refresh_pages(device, 0U, DRV_SSD1306_PAGE_COUNT);
}

drv_status_t drv_ssd1306_refresh_pages(drv_ssd1306_t *device, uint8_t first_page,
                                      uint8_t page_count)
{
    if (device == NULL || !device->initialized || first_page >= DRV_SSD1306_PAGE_COUNT ||
        page_count == 0U || page_count > DRV_SSD1306_PAGE_COUNT - first_page)
    {
        return DRV_INVALID;
    }

    return ssd1306_write_pages(device, first_page, page_count);
}
