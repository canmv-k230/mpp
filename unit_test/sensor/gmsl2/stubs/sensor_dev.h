/* Minimal MPP and RT-Thread surface for the standalone register tests. */
#ifndef TEST_SENSOR_DEV_H
#define TEST_SENSOR_DEV_H

#include <stdbool.h>
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define SENSOR_CSI_COUNT 3
#define REG_NULL 0xffff
#define SENSOR_REG_VALUE_16BIT 2
#define SENSOR_REG_VALUE_8BIT 1
#define RT_WAITING_FOREVER -1
#define rt_kprintf printf
#define RT_I2C_RD 1
void rt_thread_mdelay(int ms);

typedef uint8_t k_u8;
typedef uint16_t k_u16;
typedef uint32_t k_u32;
typedef uint64_t k_u64;
typedef uint32_t rt_uint32_t;
typedef size_t rt_size_t;
typedef int k_vicap_sensor_type;
enum { VICAP_MIPI_PHY_891M = 2, VICAP_MIPI_PHY_1200M = 3, VICAP_MIPI_PHY_1500M = 4 };

struct rt_i2c_bus_device;
struct rt_i2c_msg { k_u16 addr, flags; };
struct rt_i2c_bus_device_ops {
    rt_size_t (*master_xfer)(struct rt_i2c_bus_device *, struct rt_i2c_msg *, rt_uint32_t);
};
struct rt_i2c_bus_device { const struct rt_i2c_bus_device_ops *ops; };
typedef struct {
    struct rt_i2c_bus_device *i2c_bus;
    int slave_addr, reg_addr_size, reg_val_size;
} k_sensor_i2c_info;
typedef struct { k_u16 addr, val; } k_sensor_reg;
typedef enum {
    SENSOR_MODE_LINEAR,
    SENSOR_MODE_HDR_STITCH,
    SENSOR_MODE_HDR_NATIVE,
} k_sensor_hdr_mode;
typedef struct {
    k_vicap_sensor_type sensor_type;
    struct { k_u32 width, height; } size;
    k_sensor_hdr_mode hdr_mode;
    struct { unsigned mipi_lanes, data_type; } mipi_info;
    k_u32 bit_width;
    k_u32 fps; /* frames per 1000 s */
} k_sensor_mode;
struct k_sensor_probe_cfg {
    int csi_num;
    bool use_bridge;
    const char *i2c_name;
    int reset_gpio, pwd_gpio;
};
struct sensor_driver_dev {
    const struct sensor_bridge_driver *bridge;
    k_u32 mode_count;
    const k_sensor_mode *sensor_mode_list;
    k_sensor_i2c_info i2c_info;
};
typedef int (*sensor_probe_impl)(void);

struct rt_i2c_bus_device *rt_i2c_bus_device_find(const char *);
int rt_i2c_bus_device_register(struct rt_i2c_bus_device *, const char *);
int rt_i2c_bus_lock(struct rt_i2c_bus_device *, int);
void rt_i2c_bus_unlock(struct rt_i2c_bus_device *);
rt_size_t rt_i2c_transfer(struct rt_i2c_bus_device *, struct rt_i2c_msg *, rt_uint32_t);
int sensor_reg_read(k_sensor_i2c_info *, k_u16, k_u16 *);
int sensor_reg_write(k_sensor_i2c_info *, k_u16, k_u16);
int sensor_reg_list_write(k_sensor_i2c_info *, const k_sensor_reg *);
#endif
