/* Private interface of the GMSL2 bridge: the shared core (gmsl2.c), the
 * MAX96717 serializer (max96717.c) and one file per receiver. */
#ifndef GMSL2_H
#define GMSL2_H

#include "sensor_bridge.h"
#include "k_autoconf_comm.h"
#include "tick.h"

#define MAX96716A_ADDR  CONFIG_MPP_SENSOR_BRIDGE_GMSL2_MAX96716A_ADDR
#define MAX96716A_ID    0xbe
#define MAX9296A_ADDR   CONFIG_MPP_SENSOR_BRIDGE_GMSL2_MAX9296A_ADDR
#define MAX9296A_ID     0x94
#define MAX96717_ADDR   CONFIG_MPP_SENSOR_BRIDGE_GMSL2_SER_ADDR
#define MAX96717_ID     0xbf
#define MAX96717F_ID    0xc8
/* Pixel mode: two translator slots per serializer, so the sensor and its
 * focus motor each keep an alias. Link L, slot S uses ALIAS + 2L + S. */
#define CAMERA_ALIAS    CONFIG_MPP_SENSOR_BRIDGE_GMSL2_ALIAS_ADDR
#define CAMERA_ALIASES  4
#define TX_RATE         CONFIG_MPP_SENSOR_BRIDGE_GMSL2_TX_RATE
#define SOURCE_VC       CONFIG_MPP_SENSOR_BRIDGE_GMSL2_SOURCE_VC
#define LOCK_MS         CONFIG_MPP_SENSOR_BRIDGE_GMSL2_LOCK_MS
#define WRITE_DELAY_MS  CONFIG_MPP_SENSOR_BRIDGE_GMSL2_I2C_WRITE_DELAY_MS
#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_CAMERA_RESET_MFP
#define CAMERA_RESET_MFP CONFIG_MPP_SENSOR_BRIDGE_GMSL2_CAMERA_RESET_MFP
#else
#define CAMERA_RESET_MFP -1
#endif

#define DEV_ID          0x000d
#define DEV_REV         0x000e
#define LINK_LOCK       0x08    /* CTRL3 / CTRL9 LOCKED: bidirectional lock. */
#define CSI_OUT_EN      0x0313
#define RX_RATE_MASK    0x03
#define RX_RATE_3G      0x01
#define RX_RATE_6G      0x02
/* Wait after the ACK of an I2C configuration change before the next
 * transaction (MAX96717 user guide, I2C address translation). */
#define I2C_CFG_SETTLE_US 10

#if defined(CONFIG_MPP_SENSOR_BRIDGE_GMSL2_FORWARD_UART) || defined(CONFIG_MPP_SENSOR_BRIDGE_GMSL2_FORWARD_SPI)
#define GMSL2_FORWARDING
#endif

#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_RATE_6G
#define INITIAL_RATE RX_RATE_6G
#else
#define INITIAL_RATE RX_RATE_3G
#endif

/* SPI forwarding takes serializer MFP0, the Rev C camera reset. */
#if defined(CONFIG_MPP_SENSOR_BRIDGE_GMSL2_FORWARD_SPI) && CAMERA_RESET_MFP >= 0
#error "SPI forwarding does not support serializer camera reset"
#endif
#if CAMERA_RESET_MFP == 9 || CAMERA_RESET_MFP == 10
#error "Serializer MFP9/10 are the main I2C bus, not a camera reset pin"
#endif
#if CAMERA_RESET_MFP >= 0
#define GMSL2_REMOTE_RESET
#endif
#if defined(CONFIG_MPP_SENSOR_BRIDGE_GMSL2_FORWARD_UART) && \
    (CAMERA_RESET_MFP == 7 || CAMERA_RESET_MFP == 8)
#error "UART forwarding uses serializer MFP7/8, the camera reset pin"
#endif
#if CAMERA_RESET_MFP == 4 && !defined(CONFIG_MPP_SENSOR_BRIDGE_GMSL2_CLK_OFF)
#error "The camera clock output uses serializer MFP4, the camera reset pin"
#endif

/* A serializer GPIO's three registers: GPIO_A (mode), GPIO_B (TX ID and
 * output type), GPIO_C (RX ID). The receivers use the same layout. */
#define GPIO_A(mfp)     (0x02b0 + 3 * (mfp))
#define GPIO_B(mfp)     (GPIO_A(mfp) + 1)
#define GPIO_C(mfp)     (GPIO_A(mfp) + 2)
#define SER_GPIO_A(mfp) (0x02be + 3 * (mfp))
#define SER_GPIO_B(mfp) (SER_GPIO_A(mfp) + 1)
#define SER_GPIO_C(mfp) (SER_GPIO_A(mfp) + 2)

/* What differs between the receivers. Called with the host bus unlocked
 * unless noted. */
struct gmsl2_receiver {
    const char *name;
    k_u16 addr, id;
    bool shared_rate;   /* One RX rate for both links (register 0x0001). */
    bool pixel_mode;    /* Re-packs video: data type map, no embedded data. */
    bool per_link_gpio; /* Link B GPIO bank at +0x5000, link select 0x0162. */
    int (*init)(unsigned links);
    int (*attach)(int link);                /* Optional. */
    int (*select)(int link);                /* Optional, host bus locked. */
    rt_size_t (*xfer)(int link, struct rt_i2c_msg *msgs, rt_uint32_t count);
    int (*locked)(int link);                /* 1, 0 or -EIO. */
    int (*setup_serializer)(k_sensor_i2c_info *ser, int link);
    int (*set_mode)(k_sensor_i2c_info *ser, int link, unsigned dt); /* Optional. */
    int (*set_stream)(int link, bool enable); /* Optional, host bus locked. */
};

struct gmsl2_bridge {
    k_sensor_i2c_info rx;
    const struct gmsl2_receiver *chip;
    int link_csi[2];
    unsigned active_links;
    /* Links still being brought up. Serializer setup sleeps, so it cannot
     * hold the bus lock; gmsl2_status stays off the bus until it is 0. */
    unsigned pending_links;
    struct rt_i2c_bus_device bus[2];
};

extern struct gmsl2_bridge gmsl2;
extern const struct gmsl2_receiver gmsl2_max9296a;
extern const struct gmsl2_receiver gmsl2_max96716a;

int gmsl2_update_bits(k_sensor_i2c_info *dev, k_u16 reg, k_u16 mask, k_u16 value);
int gmsl2_update_cfg_bits(k_sensor_i2c_info *dev, k_u16 reg, k_u16 mask, k_u16 value);
int gmsl2_set_rate(int link, k_u16 rate);
int gmsl2_read_rate(int link, k_u16 *rate);
int gmsl2_setup_outputs(void);
int gmsl2_setup_forwarding(k_sensor_i2c_info *ser, int link);

/* Writes through max96717_write may sleep (I2C write delay); set_pipe_dt
 * and set_lanes use only the 10 us settle delay so they are safe under
 * the host bus lock (gmsl2_set_mode sleeps after unlocking). */
void max96717_init_info(k_sensor_i2c_info *ser, int link);
int max96717_write(k_sensor_i2c_info *ser, k_u16 reg, k_u16 val);
int max96717_update_bits(k_sensor_i2c_info *ser, k_u16 reg, k_u16 mask, k_u16 value);
int max96717_write_list(k_sensor_i2c_info *ser, const k_sensor_reg *list);
int max96717_set_tunnel(k_sensor_i2c_info *ser, bool enable);
int max96717_set_stream_id(k_sensor_i2c_info *ser, unsigned id, bool all_channels);
int max96717_set_i2c_xlate(k_sensor_i2c_info *ser, unsigned slot, k_u16 src, k_u16 dst);
int max96717_set_pixel_pipe(k_sensor_i2c_info *ser, unsigned vc, bool noncontinuous_clock);
int max96717_set_pipe_dt(k_sensor_i2c_info *ser, unsigned dt);
int max96717_set_lanes(k_sensor_i2c_info *ser, unsigned lanes);
#ifdef GMSL2_REMOTE_RESET
int max96717_set_reset(k_sensor_i2c_info *ser, bool released);
int max96717_receive_reset(k_sensor_i2c_info *ser, unsigned id);
#endif
int max96717_setup(int link);
bool max96717_configured(k_sensor_i2c_info *ser);

#endif
