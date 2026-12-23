/* MAX96717 / MAX96717F serializer. Register names and field handling
 * follow the Linux maxim-serdes max96717 driver. */
#include "gmsl2.h"

#define MAX96717_REG0                   0x0000  /* DEV_ADDR in bits 7:1. */
#define MAX96717_REG3                   0x0003
#define MAX96717_REG3_RCLKSEL           0x03
#define MAX96717_REG3_RCLK_ALT          0x04    /* 0: RCLK on MFP4. */
#define MAX96717_REG6                   0x0006
#define MAX96717_REG6_RCLKEN            0x20
#define MAX96717_I2C_2(x)               (0x0042 + 2 * (x))      /* SRC, 7:1 */
#define MAX96717_I2C_3(x)               (0x0043 + 2 * (x))      /* DST, 7:1 */
#define MAX96717_TX3_Z                  0x005b  /* TX3(2) */
#define MAX96717_TX3_TX_STR_SEL         0x03
#define MAX96717_TR3_TX_SRC_ID          0x07
#define MAX96717_VIDEO_TX2_Z            0x0112  /* VIDEO_TX2(2) */
#define MAX96717_VIDEO_TX2_DRIFT_DET_EN 0x02
#define MAX96717_CMU2                   0x0302
#define MAX96717_CMU2_PFDDIV_RSHORT     0x70
#define MAX96717_CMU2_PFDDIV_1_1V       0x10
#define MAX96717_FRONTTOP_1_Z           0x030d  /* VC 0-7 select, pipe Z */
#define MAX96717_FRONTTOP_2_Z           0x030e  /* VC 8-15 select, pipe Z */
#define MAX96717_FRONTTOP_12_Z(x)       (0x0318 + (x))
#define MAX96717_MEM_DT_EN              0x40
#define MAX96717_MEM_DT_SEL             0x3f
#define MAX96717_INDEPENDENT_VS         0x0315  /* Bit 7, user guide. */
#define MAX96717_MIPI_RX0               0x0330
#define MAX96717_MIPI_RX0_NONCONTCLK_EN 0x40
#define MAX96717_MIPI_RX0_RESET         0x08    /* mipi_rx_reset, user guide. */
#define MAX96717_MIPI_RX1               0x0331
#define MAX96717_MIPI_RX1_NUM_LANES     0x30
#define MAX96717_MIPI_RX2               0x0332  /* PHY1 lane map, 7:4 */
#define MAX96717_MIPI_RX3               0x0333  /* PHY2 lane map, 3:0 */
#define MAX96717_MIPI_RX4               0x0334  /* PHY1 polarity, 5:4 */
#define MAX96717_MIPI_RX5               0x0335  /* PHY2 polarity 1:0, clock 2 */
#define MAX96717_MIPI_RX8               0x0338
#define MAX96717_MIPI_RX8_T_HS_SETTLE   0x30    /* 132, 139, 153, 166 ns */
#define MAX96717_MIPI_RX8_T_HS_SETTLE_153NS     0x20
#define MAX96717_EXT11                  0x0383
#define MAX96717_EXT11_TUN_MODE         0x80
#define MAX96717_REF_VTG0               0x03f0
#define MAX96717_REF_VTG0_REFGEN_RST    0x02
#define MAX96717_REF_VTG0_LOCKED        0x80
#define MAX96717_PIO_SLEW_1             0x0570
#define MAX96717_PIO_SLEW_1_PIO06       0x30    /* MFP4; 0 is fastest. */
#define MAX96717_GPIO_A_GPIO_OUT_DIS    0x01
#define MAX96717_GPIO_A_GPIO_RX_EN      0x04
#define MAX96717_GPIO_A_GPIO_OUT        0x10
#define MAX96717_GPIO_A_RES_CFG         0x80
#define MAX96717_GPIO_B_OUT_TYPE        0x20    /* Push-pull. */

/* Channel TR3 registers. Splitter mode needs each serializer's packets,
 * video and control, tagged with its own source ID. */
static const k_u16 tr3[] = { 0x007b, 0x0083, 0x008b, 0x0093, 0x00a3, 0x00ab };

void max96717_init_info(k_sensor_i2c_info *ser, int link)
{
    *ser = gmsl2.rx;
    ser->slave_addr = MAX96717_ADDR + link;
}

/* Serializer writes include I2C configuration such as the translator,
 * so always leave the settle time before the next transaction. */
int max96717_write(k_sensor_i2c_info *ser, k_u16 reg, k_u16 val)
{
    int ret = sensor_reg_write(ser, reg, val);
    if (ret)
        return ret;
#if WRITE_DELAY_MS > 0
    rt_thread_mdelay(WRITE_DELAY_MS);
#else
    cpu_ticks_delay_us(I2C_CFG_SETTLE_US);
#endif
    return 0;
}

int max96717_update_bits(k_sensor_i2c_info *ser, k_u16 reg, k_u16 mask, k_u16 value)
{
    k_u16 old;
    if (sensor_reg_read(ser, reg, &old))
        return -EIO;
    return max96717_write(ser, reg, (old & ~mask) | (value & mask)) ? -EIO : 0;
}

int max96717_write_list(k_sensor_i2c_info *ser, const k_sensor_reg *list)
{
    for (; list->addr != REG_NULL; ++list) {
        if (max96717_write(ser, list->addr, list->val))
            return -EIO;
    }
    return 0;
}

int max96717_set_tunnel(k_sensor_i2c_info *ser, bool enable)
{
    return max96717_update_bits(ser, MAX96717_EXT11, MAX96717_EXT11_TUN_MODE,
                                enable ? MAX96717_EXT11_TUN_MODE : 0);
}

int max96717_set_stream_id(k_sensor_i2c_info *ser, unsigned id, bool all_channels)
{
    if (max96717_update_bits(ser, MAX96717_TX3_Z, MAX96717_TX3_TX_STR_SEL, id))
        return -EIO;
    for (size_t i = 0; all_channels && i < sizeof(tr3) / sizeof(tr3[0]); ++i) {
        if (max96717_update_bits(ser, tr3[i], MAX96717_TR3_TX_SRC_ID, id))
            return -EIO;
    }
    return 0;
}

int max96717_set_i2c_xlate(k_sensor_i2c_info *ser, unsigned slot, k_u16 src, k_u16 dst)
{
    if (src && max96717_write(ser, MAX96717_I2C_2(slot), src << 1))
        return -EIO;
    return max96717_write(ser, MAX96717_I2C_3(slot), dst << 1);
}

/* Pixel mode, pipe Z: one source VC and one image data type. */
int max96717_set_pixel_pipe(k_sensor_i2c_info *ser, unsigned vc, bool noncontinuous_clock)
{
    k_u16 clk = noncontinuous_clock ? MAX96717_MIPI_RX0_NONCONTCLK_EN : 0;
    if (max96717_set_tunnel(ser, false) ||
        max96717_update_bits(ser, MAX96717_MIPI_RX0, MAX96717_MIPI_RX0_NONCONTCLK_EN, clk) ||
        max96717_write(ser, MAX96717_FRONTTOP_1_Z, 1u << vc) ||
        max96717_write(ser, MAX96717_FRONTTOP_2_Z, 0) ||
        /* Embedded data (DT 0x12) in this pipe causes MAX9296A block
         * length errors. The image DT is set with the sensor mode. */
        max96717_update_bits(ser, MAX96717_FRONTTOP_12_Z(1), MAX96717_MEM_DT_EN, 0) ||
        max96717_update_bits(ser, MAX96717_INDEPENDENT_VS, 0x80, 0) ||
        /* Drift detection off, as in the user guide's pixel-mode
         * examples (0x08). The datasheet requires it off only for zero
         * padding; Rev C streams this way and was not tested with it on. */
        max96717_update_bits(ser, MAX96717_VIDEO_TX2_Z, MAX96717_VIDEO_TX2_DRIFT_DET_EN, 0))
        return -EIO;
    return 0;
}

int max96717_set_pipe_dt(k_sensor_i2c_info *ser, unsigned dt)
{
    if (sensor_reg_write(ser, MAX96717_FRONTTOP_12_Z(0), MAX96717_MEM_DT_EN | dt))
        return -EIO;
    cpu_ticks_delay_us(I2C_CFG_SETTLE_US);
    return 0;
}

int max96717_set_lanes(k_sensor_i2c_info *ser, unsigned lanes)
{
    if (gmsl2_update_bits(ser, MAX96717_MIPI_RX1, MAX96717_MIPI_RX1_NUM_LANES,
                          (lanes - 1) << 4))
        return -EIO;
    cpu_ticks_delay_us(I2C_CFG_SETTLE_US);
    return 0;
}

#ifdef GMSL2_REMOTE_RESET
/* Drive the camera reset low, or high to release it. */
int max96717_set_reset(k_sensor_i2c_info *ser, bool released)
{
    if (max96717_write(ser, SER_GPIO_B(CAMERA_RESET_MFP), MAX96717_GPIO_B_OUT_TYPE))
        return -EIO;
    return max96717_write(ser, SER_GPIO_A(CAMERA_RESET_MFP), MAX96717_GPIO_A_RES_CFG |
                          (released ? MAX96717_GPIO_A_GPIO_OUT : 0));
}

/* Output the GPIO tunnelled from the receiver with the given ID. */
int max96717_receive_reset(k_sensor_i2c_info *ser, unsigned id)
{
    if (max96717_write(ser, SER_GPIO_C(CAMERA_RESET_MFP), id) ||
        max96717_write(ser, SER_GPIO_B(CAMERA_RESET_MFP), MAX96717_GPIO_B_OUT_TYPE))
        return -EIO;
    return max96717_write(ser, SER_GPIO_A(CAMERA_RESET_MFP),
                          MAX96717_GPIO_A_RES_CFG | MAX96717_GPIO_A_GPIO_RX_EN);
}
#endif

static int serializer_id(k_sensor_i2c_info *ser)
{
    k_u16 id;
    if (sensor_reg_read(ser, DEV_ID, &id))
        return -1;
    return id == MAX96717_ID || id == MAX96717F_ID ? id : 0;
}

/* A serializer that lost power restarts at its strap address with default
 * registers: link B no longer answers, and link A still does, so check a
 * value setup always writes. PFDDIV resets to 000 (read back 0x00 on the
 * bench) and setup sets 001; the tunnel-mode MAX96716A has no translator
 * to check instead. */
bool max96717_configured(k_sensor_i2c_info *ser)
{
    k_u16 cmu2;
    if (serializer_id(ser) <= 0 || sensor_reg_read(ser, MAX96717_CMU2, &cmu2))
        return false;
    return (cmu2 & MAX96717_CMU2_PFDDIV_RSHORT) == MAX96717_CMU2_PFDDIV_1_1V;
}

/* MAX96717 errata: pulse mipi_rx_reset before any video is received. */
static int reset_mipi_rx(k_sensor_i2c_info *ser)
{
    k_u16 val;
    if (sensor_reg_read(ser, MAX96717_MIPI_RX0, &val))
        return -EIO;
    return max96717_write(ser, MAX96717_MIPI_RX0, val | MAX96717_MIPI_RX0_RESET) ||
           max96717_write(ser, MAX96717_MIPI_RX0, val & ~MAX96717_MIPI_RX0_RESET) ? -EIO : 0;
}

/* Lane order and polarity of the camera board, as in the Linux driver's
 * init_phy: only the PHY1/PHY2 fields are written.
 *
 * The power-up HS settle of 139 ns is too short for GC2093 1080p30. It
 * causes sync errors on lane D1, mostly when a stream starts after a pause,
 * and the damaged packets overflow the K230's CSI FIFO. 166 ns is too long
 * for GC2093 1280x960@90. */
static int init_phy(k_sensor_i2c_info *ser)
{
    const unsigned map = CONFIG_MPP_SENSOR_BRIDGE_GMSL2_SER_LANE_MAP;
    const unsigned pol = CONFIG_MPP_SENSOR_BRIDGE_GMSL2_SER_LANE_POLARITY;
    const unsigned data_pol = pol >> 1;

    if (max96717_update_bits(ser, MAX96717_MIPI_RX1, MAX96717_MIPI_RX1_NUM_LANES, 1 << 4) ||
        max96717_update_bits(ser, MAX96717_MIPI_RX3, 0x0f, map) ||
        max96717_update_bits(ser, MAX96717_MIPI_RX2, 0xf0, map) ||
        max96717_update_bits(ser, MAX96717_MIPI_RX5, 0x07, (data_pol & 3) | (pol & 1) << 2) ||
        max96717_update_bits(ser, MAX96717_MIPI_RX4, 0x30, (data_pol >> 2) << 4) ||
        max96717_update_bits(ser, MAX96717_MIPI_RX8, MAX96717_MIPI_RX8_T_HS_SETTLE,
                             MAX96717_MIPI_RX8_T_HS_SETTLE_153NS))
        return -EIO;
    return 0;
}

static int setup_camera_clock(k_sensor_i2c_info *ser)
{
    k_u16 ctrl;
    /* PoC can survive a host reboot. Stop a previously driven MFP4
     * before changing the source, including a return to local clocks. */
    if (sensor_reg_read(ser, MAX96717_REG6, &ctrl))
        return -EIO;
    if ((ctrl & MAX96717_REG6_RCLKEN) &&
        max96717_write(ser, MAX96717_REG6, ctrl & ~MAX96717_REG6_RCLKEN))
        return -EIO;
#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_CLK_OFF
    return 0;
#else
    const k_u16 pll = CONFIG_MPP_SENSOR_BRIDGE_GMSL2_REFGEN;
    if (max96717_update_bits(ser, MAX96717_REG3, MAX96717_REG3_RCLK_ALT | MAX96717_REG3_RCLKSEL,
                             pll ? 3 : 0))
        return -EIO;
    if (pll) {
        /* REFGEN: pulse reset, enable the preset and wait for PLL lock. */
        k_u16 status;
        if (max96717_write(ser, MAX96717_REF_VTG0, pll | MAX96717_REF_VTG0_REFGEN_RST) ||
            max96717_write(ser, MAX96717_REF_VTG0, pll))
            return -EIO;
        for (int i = 0; i < 50; ++i) {
            rt_thread_mdelay(1);
            if (sensor_reg_read(ser, MAX96717_REF_VTG0, &status))
                return -EIO;
            if (status & MAX96717_REF_VTG0_LOCKED)
                break;
        }
        if (!(status & MAX96717_REF_VTG0_LOCKED))
            return -ETIMEDOUT;
    }
    /* Fastest slew on MFP4 for a clock output (user guide, RCLKOUT). */
    if (max96717_update_bits(ser, MAX96717_PIO_SLEW_1, MAX96717_PIO_SLEW_1_PIO06, 0))
        return -EIO;
    return max96717_write(ser, MAX96717_REG6, ctrl | MAX96717_REG6_RCLKEN) ? -EIO : 0;
#endif
}

int max96717_setup(int link)
{
    k_sensor_i2c_info ser;
    int id;

    if (gmsl2.chip->select && gmsl2.chip->select(link))
        return -EIO;

    /* PoC may stay on across resets, so B may already be reassigned. */
    max96717_init_info(&ser, link);
    id = serializer_id(&ser);
    if (link && id < 0) {
        ser.slave_addr = MAX96717_ADDR;
        id = serializer_id(&ser);
        if (id <= 0)
            return id == 0 ? -ENODEV : -EIO;
        if (sensor_reg_write(&ser, MAX96717_REG0, (MAX96717_ADDR + link) << 1))
            return -EIO;
        rt_thread_mdelay(1);
        ser.slave_addr = MAX96717_ADDR + link;
        if (serializer_id(&ser) != id)
            return -EIO;
    }
    if (id <= 0)
        return id == 0 ? -ENODEV : -EIO;
    rt_kprintf("MAX96717%s on link %c:0x%02x\n",
               id == MAX96717F_ID ? "F" : "", 'A' + link, ser.slave_addr);

    /* Mandatory register programming (datasheet): PFDDIV for 1.1 V. */
    if (max96717_update_bits(&ser, MAX96717_CMU2, MAX96717_CMU2_PFDDIV_RSHORT,
                             MAX96717_CMU2_PFDDIV_1_1V))
        return -EIO;
    int ret = setup_camera_clock(&ser);
    if (ret) {
        rt_kprintf("MAX96717 link %c: clock setup failed (%d)\n", 'A' + link, ret);
        return ret;
    }
    if (gmsl2.chip->setup_serializer(&ser, link) || init_phy(&ser) || reset_mipi_rx(&ser))
        return -EIO;
#ifdef GMSL2_FORWARDING
    return gmsl2_setup_forwarding(&ser, link);
#else
    return 0;
#endif
}
