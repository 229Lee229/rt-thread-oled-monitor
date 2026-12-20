#ifndef DRV_BUS_H
#define DRV_BUS_H

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    DRV_OK = 0,
    DRV_ERROR,
    DRV_TIMEOUT,
    DRV_BUSY,
    DRV_INVALID,
    DRV_NOT_FOUND
} drv_status_t;

/* The device driver controls CS. An RX-only transfer still clocks dummy bytes. */
typedef struct
{
    void *context;
    drv_status_t (*transfer)(void *context, const uint8_t *tx, uint8_t *rx, uint16_t len);
    void (*select)(void *context, bool active);
    void (*lock)(void *context);
    void (*unlock)(void *context);
} drv_spi_t;

/* Addresses are unshifted and reg is an eight-bit register or memory address. */
typedef struct
{
    void *context;
    drv_status_t (*read)(void *context, uint8_t addr7, uint8_t reg, uint8_t *data, uint16_t len);
    drv_status_t (*write)(void *context, uint8_t addr7, uint8_t reg, const uint8_t *data, uint16_t len);
    drv_status_t (*probe)(void *context, uint8_t addr7);
    void (*lock)(void *context);
    void (*unlock)(void *context);
} drv_i2c_t;

/* lock/unlock are either both provided or both NULL. Callbacks do not lock again. */
typedef struct
{
    uint32_t (*now_ms)(void);
    void (*delay_ms)(uint32_t milliseconds);
} drv_time_t;

#endif
