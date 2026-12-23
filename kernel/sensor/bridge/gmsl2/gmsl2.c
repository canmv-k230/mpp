/* GMSL2 bridge core: receiver detection, link-to-CSI assignment, the
 * per-camera virtual I2C buses, sensor modes and status. The receivers
 * are described in max9296a.c, the serializer in max96717.c. */
#include "gmsl2.h"

#define GMSL_PAYLOAD_MBPS(rate) ((rate) == RX_RATE_6G ? 5200u : 2600u)

/* The K230 PHY band that receives TX_RATE. Kconfig offers only these.
 * 800 Mbit/s uses the 891M band: it is the databook's 795-905 Mbps bin on
 * both lane counts, while 2-lane VICAP_MIPI_PHY_800M keeps a legacy code. */
#if TX_RATE == 8
#define TX_PHY_FREQ VICAP_MIPI_PHY_891M
#elif TX_RATE == 12
#define TX_PHY_FREQ VICAP_MIPI_PHY_1200M
#elif TX_RATE == 15
#define TX_PHY_FREQ VICAP_MIPI_PHY_1500M
#else
#error "CONFIG_MPP_SENSOR_BRIDGE_GMSL2_TX_RATE has no K230 PHY band"
#endif

#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_CROSSED_FFC
#define CROSSED 1
#else
#define CROSSED 0
#endif

/* Rev C: both FFCs share SDA/SCL. Use one controller for the whole bridge. */
struct gmsl2_bridge gmsl2 = {
    .rx = {
        .reg_addr_size = SENSOR_REG_VALUE_16BIT,
        .reg_val_size = SENSOR_REG_VALUE_8BIT,
    },
    .link_csi = { -1, -1 },
};

static const struct gmsl2_receiver *const receivers[] = {
    &gmsl2_max96716a, &gmsl2_max9296a,
};

static const k_u16 rate_reg[] = { 0x0001, 0x0004 };

/* Change only the given bits. Several registers have undefined bits that
 * must keep their values. */
int gmsl2_update_bits(k_sensor_i2c_info *dev, k_u16 reg, k_u16 mask, k_u16 value)
{
    k_u16 old;
    if (sensor_reg_read(dev, reg, &old))
        return -EIO;
    return sensor_reg_write(dev, reg, (old & ~mask) | (value & mask)) ? -EIO : 0;
}

/* Update a control-channel I2C/UART configuration register and wait the
 * SerDes settle time before the next transaction. */
int gmsl2_update_cfg_bits(k_sensor_i2c_info *dev, k_u16 reg, k_u16 mask, k_u16 value)
{
    if (gmsl2_update_bits(dev, reg, mask, value))
        return -EIO;
    cpu_ticks_delay_us(I2C_CFG_SETTLE_US);
    return 0;
}

int gmsl2_set_rate(int link, k_u16 rate)
{
    return gmsl2_update_bits(&gmsl2.rx, rate_reg[gmsl2.chip->shared_rate ? 0 : link],
                             RX_RATE_MASK, rate);
}

int gmsl2_read_rate(int link, k_u16 *rate)
{
    if (sensor_reg_read(&gmsl2.rx, rate_reg[gmsl2.chip->shared_rate ? 0 : link], rate))
        return -EIO;
    *rate &= RX_RATE_MASK;
    return 0;
}

/* MIPI_TX10: lane count in bits 7:6. The other bits are reserved
 * (MAX96716A) or undefined (MAX9296A). */
static int set_output_lanes(int output, unsigned lanes)
{
    return gmsl2_update_bits(&gmsl2.rx, output ? 0x048a : 0x044a, 0xc0, (lanes - 1) << 6);
}

/* Output A is PHY0/1 with its DPLL clocked from PHY1, output B is PHY2/3. */
int gmsl2_setup_outputs(void)
{
    static const k_sensor_reg lane_maps[] = {
        { 0x0333, CONFIG_MPP_SENSOR_BRIDGE_GMSL2_RX_LANE_MAP_A },
        { 0x0334, CONFIG_MPP_SENSOR_BRIDGE_GMSL2_RX_LANE_MAP_B },
        { REG_NULL, 0 },
    };
    k_sensor_i2c_info *rx = &gmsl2.rx;

    /* DPLL soft reset (bit 0) must be held while the PHY mode or lane
     * rate changes. 0x0330 bit 2 selects two independent 4-lane ports.
     * Mask polarity writes to bits 5:0 to preserve t_clk_prep and phy_cp. */
    if (gmsl2_update_bits(rx, 0x1d00, 0x01, 0) ||
        gmsl2_update_bits(rx, 0x1e00, 0x01, 0) ||
        gmsl2_update_bits(rx, 0x0330, 0x1d, 0x04) ||
        sensor_reg_list_write(rx, lane_maps) ||
        gmsl2_update_bits(rx, 0x0335, 0x3f, CONFIG_MPP_SENSOR_BRIDGE_GMSL2_RX_POLARITY_A) ||
        gmsl2_update_bits(rx, 0x0336, 0x3f, CONFIG_MPP_SENSOR_BRIDGE_GMSL2_RX_POLARITY_B) ||
        gmsl2_update_bits(rx, 0x0320, 0x3f, 0x20 | TX_RATE) ||
        gmsl2_update_bits(rx, 0x0323, 0x3f, 0x20 | TX_RATE) ||
        gmsl2_update_bits(rx, 0x1d00, 0x01, 0x01) ||
        gmsl2_update_bits(rx, 0x1e00, 0x01, 0x01) ||
        set_output_lanes(0, 2) || set_output_lanes(1, 2))
        return -EIO;
#if TX_RATE >= 15
    /* D-PHY >= 1.5 Gbit/s: enable auto-initial deskew (2 * 32k UI) on both
     * outputs to match K230 VICAP_MIPI_PHY_1500M deskew calibration. */
    if (gmsl2_update_bits(rx, 0x0443, 0x87, 0x81) ||
        gmsl2_update_bits(rx, 0x0483, 0x87, 0x81))
        return -EIO;
#else
    /* The receiver keeps its registers across a host reboot, so an earlier
     * 1500 Mbit/s image can have left the deskew on. */
    if (gmsl2_update_bits(rx, 0x0443, 0x80, 0) ||
        gmsl2_update_bits(rx, 0x0483, 0x80, 0))
        return -EIO;
#endif
    /* BACKTOP W_FRAME: start CSI output at a frame start, so the first
     * frame VICAP sees is whole. */
    return gmsl2_update_bits(rx, 0x0325, 0x80, 0x80);
}

static int bus_link(const struct rt_i2c_bus_device *bus)
{
    if (bus == &gmsl2.bus[0])
        return 0;
    if (bus == &gmsl2.bus[1])
        return 1;
    return -1;
}

static bool overlaps(unsigned a, unsigned a_count, unsigned b, unsigned b_count)
{
    return a < b + b_count && b < a + a_count;
}

static rt_size_t camera_xfer(struct rt_i2c_bus_device *bus,
                             struct rt_i2c_msg msgs[], rt_uint32_t count)
{
    int link = bus_link(bus);

    if (!msgs || !count || link < 0 || !(gmsl2.active_links & (1u << link)))
        return 0;
    /* Pixel mode broadcasts the aliases to both remote buses, so a camera
     * device at an alias address would answer the other link too. */
    for (rt_uint32_t i = 0; i < count; ++i) {
        k_u16 addr = msgs[i].addr;
        if (addr < 0x08 || addr > 0x7f || addr == gmsl2.rx.slave_addr ||
            overlaps(addr, 1, MAX96717_ADDR, 2) ||
            (gmsl2.chip->pixel_mode && overlaps(addr, 1, CAMERA_ALIAS, CAMERA_ALIASES)))
            return 0;
    }

    rt_size_t ret = gmsl2.chip->xfer(link, msgs, count);
#if WRITE_DELAY_MS > 0
    /* The virtual bus is still locked for this link. A register read
     * ends in RD even when it starts with an address write. */
    if (ret == count && !(msgs[count - 1].flags & RT_I2C_RD))
        rt_thread_mdelay(WRITE_DELAY_MS);
#endif
    return ret;
}

static const struct rt_i2c_bus_device_ops camera_ops = {
    .master_xfer = camera_xfer,
};

#ifdef GMSL2_FORWARDING
int gmsl2_setup_forwarding(k_sensor_i2c_info *ser, int link)
{
#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_FORWARD_UART
    /* UART1 moves from MFP5/6 to MFP0/1: leave the old pair as inputs. */
    static const unsigned pins[] = { 0, 1, 5, 6 };
#else
    static const unsigned pins[] = { 0, 2, 5, 6, 7 };
#endif
    k_sensor_i2c_info *rx = &gmsl2.rx;
    bool per_link = gmsl2.chip->per_link_gpio;

    /* Release the GPIO mux on both receiver banks. The output-enable
     * control is shared, but each MAX96716A link has its own TX/RX bits. */
    for (size_t i = 0; i < sizeof(pins) / sizeof(pins[0]); ++i) {
        k_u16 reg = GPIO_A(pins[i]);
        if (gmsl2_update_bits(rx, reg, 0x07, 0x01) ||
            (per_link && gmsl2_update_bits(rx, reg + 0x5000, 0x06, 0)))
            return -EIO;
    }

    /* Disable competing pass-through functions, not the main I2C channel.
     * Preserve the receiver's reverse-channel gates and serializer RCLK. */
    if (gmsl2_update_cfg_bits(rx, 0x0001, 0xc0, 0) ||
        gmsl2_update_cfg_bits(rx, 0x0003, 0x30, 0) ||
        max96717_update_bits(ser, 0x0001, 0x40, 0) ||
        max96717_update_bits(ser, 0x0003, 0x10, 0) ||
        max96717_update_bits(ser, SER_GPIO_A(7), 0x07, 0x01) ||
        max96717_update_bits(ser, SER_GPIO_A(8), 0x07, 0x01))
        return -EIO;

#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_FORWARD_UART
    /* PT_SWAP=0 puts UART1 on MFP0/1. MFP1 defaults to LOCK. */
    if (gmsl2_update_bits(rx, 0x0005, 0x80, 0) ||
        (per_link && gmsl2_update_bits(rx, 0x0162, 0x02, link << 1)) ||
        max96717_update_bits(ser, 0x0003, 0x10, 0x10) ||
        gmsl2_update_cfg_bits(rx, 0x0003, 0x50, 0x10))
        return -EIO;
#else
    /* SPI mode 0, active-low SS1. The remote clock uses 30 cycles
     * of the 300 MHz reference per half-period. RO/BNE are host pins. */
    static const k_sensor_reg remote[] = {
        { 0x0170, 0x08 }, { 0x0171, 0x1d }, { 0x0172, 0 },
        { 0x0173, 30 }, { 0x0174, 30 }, { 0x0175, 30 },
        { 0x0176, 0x04 }, { 0x0178, 0 }, { REG_NULL, 0 },
    };
    static const k_sensor_reg local[] = {
        { 0x0170, 0x08 }, { 0x0171, 0x1d }, { 0x0172, 0 },
        { 0x0176, 0x03 }, { 0x0178, 0 }, { REG_NULL, 0 },
    };
    if (max96717_update_bits(ser, SER_GPIO_A(0), 0x07, 0x01) || /* SCLK */
        max96717_update_bits(ser, SER_GPIO_A(1), 0x07, 0x01) || /* SS1 */
        (per_link && gmsl2_update_bits(rx, 0x0162, 0x08, link << 3)) ||
        sensor_reg_list_write(rx, local) ||
        max96717_write_list(ser, remote) ||
        max96717_write(ser, 0x0170, 0x0b) ||
        sensor_reg_write(rx, 0x0170, 0x09))
        return -EIO;
#endif
    return 0;
}
#endif

static int gmsl2_detect(const struct k_sensor_probe_cfg *const ports[], unsigned mask)
{
    /* The core passes a nonempty mask. Use the lowest selected CSI's bus. */
    const char *name = ports[__builtin_ctz(mask)]->i2c_name;
    const struct gmsl2_receiver *chip = NULL;
    k_u16 id, rev;

    gmsl2.link_csi[0] = gmsl2.link_csi[1] = -1;
    gmsl2.active_links = gmsl2.pending_links = 0;
    gmsl2.chip = NULL;
    gmsl2.rx.i2c_bus = name ? rt_i2c_bus_device_find(name) : NULL;
    if (!gmsl2.rx.i2c_bus)
        return -ENXIO;
    for (size_t i = 0; i < sizeof(receivers) / sizeof(receivers[0]) && !chip; ++i) {
        gmsl2.rx.slave_addr = receivers[i]->addr;
        if (!sensor_reg_read(&gmsl2.rx, DEV_ID, &id) && id == receivers[i]->id)
            chip = receivers[i];
    }
    if (!chip) {
        gmsl2.rx.i2c_bus = NULL;
        return -ENODEV;
    }
    if (overlaps(chip->addr, 1, MAX96717_ADDR, 2) ||
        (chip->pixel_mode && (overlaps(chip->addr, 1, CAMERA_ALIAS, CAMERA_ALIASES) ||
                              overlaps(MAX96717_ADDR, 2, CAMERA_ALIAS, CAMERA_ALIASES)))) {
        rt_kprintf("%s: conflicting I2C addresses\n", chip->name);
        gmsl2.rx.i2c_bus = NULL;
        return -EINVAL;
    }
    if (sensor_reg_read(&gmsl2.rx, DEV_REV, &rev)) {
        gmsl2.rx.i2c_bus = NULL;
        return -EIO;
    }
    gmsl2.chip = chip;
    rt_kprintf("%s rev %u on %s:0x%02x\n", chip->name, rev & 0x0f, name, chip->addr);
    return 0;
}

static int gmsl2_init(unsigned mask)
{
#ifdef GMSL2_FORWARDING
    if (mask & (mask - 1)) {
        rt_kprintf("%s: peripheral forwarding requires one CSI port\n", gmsl2.chip->name);
        return -EINVAL;
    }
#endif
    unsigned links = 0;
#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_LINK_B_FIRST
    int link = 1;
#else
    int link = 0;
#endif

    /* Before link_csi enables gmsl2_status; gmsl2_attach clears each bit. */
    gmsl2.pending_links = 3;
    /* CSI numbers index host ports, not the receiver's two register banks. */
    for (int csi = 0; csi < SENSOR_CSI_COUNT; ++csi) {
        if (!(mask & (1u << csi)))
            continue;
        if (gmsl2.link_csi[link] >= 0) {
            rt_kprintf("%s: select at most two CSI ports\n", gmsl2.chip->name);
            gmsl2.link_csi[0] = gmsl2.link_csi[1] = -1;
            gmsl2.pending_links = 0;
            return -EINVAL;
        }
        gmsl2.link_csi[link] = csi;
        links |= 1u << link;
        link ^= 1;
    }
    gmsl2.pending_links = links;
    if (gmsl2.chip->init(links)) {
        gmsl2.active_links = 0;
        gmsl2.pending_links = 0;
        return -EIO;
    }
    return 0;
}

static int attach_link(struct k_sensor_probe_cfg *cfg, int link)
{
    static const char *names[] = { "gmsl0", "gmsl1" };
    unsigned bit = 1u << link;

    if (gmsl2.chip->attach) {
        int ret = gmsl2.chip->attach(link);
        if (ret)
            return ret;
    }
    if (!(gmsl2.active_links & bit))
        return -ENOLINK;

    gmsl2.bus[link].ops = &camera_ops;
    int ret = rt_i2c_bus_device_register(&gmsl2.bus[link], names[link]);
    if (ret) {
        gmsl2.active_links &= ~bit;
        return ret;
    }
    cfg->i2c_name = names[link];
    /* Pixel mode resets the camera from the serializer. SPI forwarding
     * needs host CAM_IO0 disconnected. */
    bool remote_reset = gmsl2.chip->pixel_mode;
#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_FORWARD_SPI
    remote_reset = true;
#endif
    if (remote_reset) {
        cfg->reset_gpio = -1;
        cfg->pwd_gpio = -1;
    }
    return 0;
}

static int gmsl2_attach(struct k_sensor_probe_cfg *cfg)
{
    int link = gmsl2.link_csi[0] == cfg->csi_num ? 0 : 1;

    if (gmsl2.link_csi[link] != cfg->csi_num)
        return -EINVAL;
    int ret = attach_link(cfg, link);
    gmsl2.pending_links &= ~(1u << link);
    return ret;
}

/* Counts active pixels only, so it never rejects a mode that could work.
 * A mode above either limit cannot stream; say so instead of timing out. */
static int check_bandwidth(int link, unsigned lanes, const k_sensor_mode *mode)
{
    unsigned bpp = mode->mipi_info.data_type == 0x1e ? 16 : mode->bit_width;
    k_u64 mbps = (k_u64)mode->size.width * mode->size.height * mode->fps / 1000 *
                 bpp / 1000000;
    k_u16 rate;

    if (gmsl2_read_rate(link, &rate))
        return -EIO;
    unsigned out = lanes * TX_RATE * 100u;
    unsigned gmsl = GMSL_PAYLOAD_MBPS(rate);
    if (mbps <= out && mbps <= gmsl)
        return 0;
    rt_kprintf("GMSL2 link %c: %ux%u@%u needs %u Mbit/s; CSI-2 output %u, GMSL %u\n",
               'A' + link, mode->size.width, mode->size.height, mode->fps / 1000,
               (unsigned)mbps, out, gmsl);
    return -ENOTSUP;
}

static int gmsl2_set_mode(struct rt_i2c_bus_device *bus, const k_sensor_mode *mode)
{
    const struct gmsl2_receiver *chip = gmsl2.chip;
    int link = bus_link(bus);
    unsigned lanes = mode->mipi_info.mipi_lanes;
    unsigned dt = mode->mipi_info.data_type;
    k_sensor_i2c_info ser;
    int ret = 0;

    if (link < 0 || !(gmsl2.active_links & (1u << link)))
        return -ENOLINK;
    if (lanes != 1 && lanes != 2 && lanes != 4)
        return -EINVAL;
    if (chip->pixel_mode && dt != 0x1e && dt != 0x2a &&
        dt != 0x2b && dt != 0x2c && dt != 0x2d && dt != 0x2e)
        return -ENOTSUP;
    /* Pixel mode forwards one VC. HDR exposures and decoder channels each
     * use their own. */
    if (chip->pixel_mode && mode->hdr_mode != SENSOR_MODE_LINEAR)
        return -ENOTSUP;

    max96717_init_info(&ser, link);
    if (rt_i2c_bus_lock(gmsl2.rx.i2c_bus, RT_WAITING_FOREVER))
        return -EIO;
    if (chip->select && chip->select(link)) {
        ret = -EIO;
    } else if (!max96717_configured(&ser)) {
        rt_kprintf("%s link %c: serializer at 0x%02x lost its setup (power or link)\n",
                   chip->name, 'A' + link, ser.slave_addr);
        ret = -EIO;
    } else if (!(ret = check_bandwidth(link, lanes, mode))) {
        if (max96717_set_lanes(&ser, lanes) ||
            set_output_lanes(link ^ CROSSED, lanes))
            ret = -EIO;
        else if (chip->set_mode)
            ret = chip->set_mode(&ser, link, dt);
    }
    rt_i2c_bus_unlock(gmsl2.rx.i2c_bus);
#if WRITE_DELAY_MS > 0
    if (!ret)
        rt_thread_mdelay(WRITE_DELAY_MS);
#endif
    return ret;
}

static int gmsl2_set_stream(struct rt_i2c_bus_device *bus, bool enable)
{
    int link = bus_link(bus);

    if (link < 0 || !(gmsl2.active_links & (1u << link)))
        return -ENOLINK;
    if (!gmsl2.chip->set_stream)
        return 0;
    if (rt_i2c_bus_lock(gmsl2.rx.i2c_bus, RT_WAITING_FOREVER))
        return -EIO;
    int ret = gmsl2.chip->set_stream(link, enable);
    rt_i2c_bus_unlock(gmsl2.rx.i2c_bus);
    return ret;
}

const struct sensor_bridge_driver gmsl2_bridge = {
    .name = "GMSL2",
    .csi_mask = (1u << SENSOR_CSI_COUNT) - 1u,
    .phy_freq = TX_PHY_FREQ,
    .detect = gmsl2_detect,
    .init = gmsl2_init,
    .attach = gmsl2_attach,
    .set_mode = gmsl2_set_mode,
    .set_stream = gmsl2_set_stream,
};

#ifdef RT_USING_FINSH
static void gmsl2_status(void)
{
    const struct gmsl2_receiver *chip = gmsl2.chip;
    if (!gmsl2.rx.i2c_bus || !chip) {
        rt_kprintf("GMSL2 receiver not detected\n");
        return;
    }
    if (gmsl2.link_csi[0] < 0 && gmsl2.link_csi[1] < 0) {
        rt_kprintf("%s: no active CSI links\n", chip->name);
        return;
    }
    if (gmsl2.pending_links) {
        rt_kprintf("%s: links are still being set up, try again\n", chip->name);
        return;
    }
    for (int link = 0; link < 2; ++link) {
        k_u16 rate, video;
        if (gmsl2.link_csi[link] < 0)
            continue;
        int locked = chip->locked(link);
        if (locked < 0 ||
            sensor_reg_read(&gmsl2.rx, link ? 0x012c : 0x011a, &video) ||
            gmsl2_read_rate(link, &rate)) {
            rt_kprintf("%s link %c: I2C error\n", chip->name, 'A' + link);
            continue;
        }
        const char *ser_state = "not attached";
        if (locked && (gmsl2.active_links & (1u << link)) &&
            !rt_i2c_bus_lock(gmsl2.rx.i2c_bus, RT_WAITING_FOREVER)) {
            k_sensor_i2c_info ser;
            max96717_init_info(&ser, link);
            ser_state = (chip->select && chip->select(link)) ? "I2C error" :
                        max96717_configured(&ser) ? "ok" : "lost its setup";
            rt_i2c_bus_unlock(gmsl2.rx.i2c_bus);
        }
        rt_kprintf("%s link %c -> CSI%d: %s (%u Gbit/s), video %s, TX %u Mbit/s/lane, "
                   "serializer %s\n",
                   chip->name, 'A' + link, gmsl2.link_csi[link],
                   locked ? "locked" : "unlocked", rate * 3,
                   (video & 0x40) ? "locked" : "unlocked", TX_RATE * 100u, ser_state);
    }
}
MSH_CMD_EXPORT(gmsl2_status, show GMSL2 bridge link status);
#endif
