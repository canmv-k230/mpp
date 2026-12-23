/* MAX9296A and MAX96716A dual GMSL2 deserializers. As in the Linux
 * maxim-serdes max9296a driver, both share one register map and differ in
 * their chip description. The MAX9296A runs in pixel mode: it has one
 * link rate and no per-link control-channel gate, so it discovers each
 * serializer alone and routes camera I2C through serializer translators.
 * The MAX96716A tunnels CSI-2 and gates the reverse channel per link. */
#include "gmsl2.h"

#define MAX9296A_REG1                   0x0001
#define MAX9296A_REG1_DIS_REM_CC_A      0x10    /* MAX96716A */
#define MAX9296A_REG2                   0x0002
#define MAX9296A_REG2_VID_EN_MASK       0xf0    /* Pipes X/Y/Z/U. */
#define MAX9296A_REG2_VID_EN(p)         (0x10u << (p))
#define MAX9296A_REG3                   0x0003
#define MAX9296A_REG3_DIS_REM_CC_B      0x04    /* MAX96716A */
#define MAX9296A_REG5                   0x0005
#define MAX9296A_CTRL0                  0x0010
#define MAX9296A_CTRL0_LINK_CFG         0x03
#define MAX9296A_CTRL0_AUTO_LINK        0x10
#define MAX9296A_CTRL0_RESET_ONESHOT    0x20
#define MAX9296A_CTRL1                  0x0011
#define MAX9296A_CTRL1_CXTP_MASK        0x05    /* CXTP_A (bit 0), CXTP_B (bit 2). */
#define MAX9296A_CTRL2                  0x0012
#define MAX9296A_CTRL2_RESET_ONESHOT_B  0x20
#define MAX9296A_CTRL3                  0x0013
#define MAX9296A_RX3                    0x002f
#define MAX9296A_RX3_SYNC_LOCKED(link)  (0x04u << (4 * (link)))
#define MAX9296A_I2C_6                  0x0046
#define MAX9296A_I2C_6_AUTO_CFG         0x08
#define MAX9296A_RX50(p)                (0x0050 + (p))
#define MAX9296A_RX50_STR_SEL           0x03
#define MAX9296A_TR3_CC                 0x0073  /* Main I2C channel. */
#define MAX9296A_TR3_TX_SPLT_MASK       0x30
#define MAX9296A_VIDEO_PIPE_EN          0x0160
#define MAX9296A_VIDEO_PIPE_SEL         0x0161
#define MAX9296A_CMU2                   0x0302
#define MAX9296A_CMU2_PFDDIV_RSHORT     0x70
#define MAX9296A_CMU2_PFDDIV_1_1V       0x10
#define MAX9296A_MIPI_TX11(p)           (0x040b + 0x40 * (p))   /* Map enable */
#define MAX9296A_MIPI_TX13(p, x)        (0x040d + 0x40 * (p) + 2 * (x))
#define MAX9296A_MIPI_TX14(p, x)        (0x040e + 0x40 * (p) + 2 * (x))
#define MAX9296A_MIPI_TX45(p)           (0x042d + 0x40 * (p))   /* Map 0-3 PHY */
#define MAX9296A_MIPI_TX52(p)           (0x0434 + 0x40 * (p))   /* Tunnel */
#define MAX9296A_GMSL1_EN               0x0f00
#define MAX9296A_GMSL1_EN_LINK_EN       0x03
#define MAX9296A_CTRL9                  0x5009  /* MAX96716A link B lock. */

#define MAX9296A_PROBE_ATTEMPTS 3
#define MAX9296A_LATE_RETRY_MS  1000

/* Link L uses pipe Y (1) or Z (2), output PHY 1 (A) or 2 (B). */
#define LINK_PIPE(link) (1 + (link))
#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_CROSSED_FFC
#define LINK_PHY(link)  (2 - (link))
#else
#define LINK_PHY(link)  (1 + (link))
#endif
/* MIPI_TX45 value sending all four maps of a pipe to one PHY. */
#define ALL_MAPS_TO(phy) ((phy) * 0x55)

#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_STP
#define CABLE_CXTP      0
#else
#define CABLE_CXTP      MAX9296A_CTRL1_CXTP_MASK
#endif

/* Forwarding without a remote reset sets up the receiver pins itself. */
#if defined(GMSL2_REMOTE_RESET) || !defined(GMSL2_FORWARDING)
#define SETUP_CAM_IO
#if CONFIG_MPP_SENSOR_BRIDGE_GMSL2_CAM_IO_MFP_A == 2 || \
    CONFIG_MPP_SENSOR_BRIDGE_GMSL2_CAM_IO_MFP_A == 3 || \
    CONFIG_MPP_SENSOR_BRIDGE_GMSL2_CAM_IO_MFP_B == 2 || \
    CONFIG_MPP_SENSOR_BRIDGE_GMSL2_CAM_IO_MFP_B == 3
#error "Receiver MFP2/3 (CFG0/CFG1) are output-only and cannot carry CAM_IO0"
#endif
#if CONFIG_MPP_SENSOR_BRIDGE_GMSL2_CAM_IO_MFP_A == \
    CONFIG_MPP_SENSOR_BRIDGE_GMSL2_CAM_IO_MFP_B
#error "CAM_IO_MFP_A and CAM_IO_MFP_B must be distinct pins"
#endif
#endif

#if defined(CONFIG_MPP_SENSOR_BRIDGE_GMSL2_FORWARD_UART) && defined(GMSL2_REMOTE_RESET) && \
    (CONFIG_MPP_SENSOR_BRIDGE_GMSL2_CAM_IO_MFP_A <= 1 || \
     CONFIG_MPP_SENSOR_BRIDGE_GMSL2_CAM_IO_MFP_B <= 1)
#error "UART forwarding uses receiver MFP0/1, a CAM_IO0 tunnel pin"
#endif

static int select_links(unsigned links)
{
    k_sensor_i2c_info *rx = &gmsl2.rx;
    if (gmsl2_update_bits(rx, MAX9296A_GMSL1_EN, MAX9296A_GMSL1_EN_LINK_EN, links) ||
        /* LINK_CFG must be written together with RESET_ONESHOT. The
         * MAX96716A table calls LINK_CFG 1/2 reserved ("use LINK_EN_A/B");
         * like Linux, write both with AUTO_LINK off. Locks on the bench. */
        gmsl2_update_bits(rx, MAX9296A_CTRL0, MAX9296A_CTRL0_AUTO_LINK |
                          MAX9296A_CTRL0_LINK_CFG | MAX9296A_CTRL0_RESET_ONESHOT,
                          MAX9296A_CTRL0_RESET_ONESHOT | links))
        return -EIO;
    if (gmsl2.chip->id == MAX96716A_ID &&
        gmsl2_update_bits(rx, MAX9296A_CTRL2, MAX9296A_CTRL2_RESET_ONESHOT_B,
                          MAX9296A_CTRL2_RESET_ONESHOT_B))
        return -EIO;
    return 0;
}

/* ---------------------------------------------------------------- */
/* MAX9296A: pixel mode                                              */

/* MAX96717 MIPI_RX0 non-continuous clock reception, per link. */
static const bool noncontinuous_clock[] = {
#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_CONTINUOUS_CLOCK_A
    false,
#else
    true,
#endif
#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_CONTINUOUS_CLOCK_B
    false,
#else
    true,
#endif
};

static unsigned max9296a_selected;
/* Native address behind each translator slot, 0 if unknown. Two slots
 * keep the sensor and its focus motor routed without rewrites. */
static k_u16 translated[2][2];
static unsigned recent_slot[2];

static k_u16 alias(int link, unsigned slot)
{
    return CAMERA_ALIAS + 2 * link + slot;
}

/* The splitter broadcasts native addresses. Each serializer translates
 * only its own aliases; retarget the least recently used one on a miss. */
static rt_size_t max9296a_xfer(int link, struct rt_i2c_msg msgs[], rt_uint32_t count)
{
    struct rt_i2c_bus_device *parent = gmsl2.rx.i2c_bus;
    k_u16 addr = msgs[0].addr;
    unsigned slot;

    for (rt_uint32_t i = 1; i < count; ++i) {
        if (msgs[i].addr != addr)
            return 0;
    }
    if (translated[link][0] == addr) {
        slot = 0;
    } else if (translated[link][1] == addr) {
        slot = 1;
    } else {
        k_sensor_i2c_info ser;
        slot = !recent_slot[link];
        max96717_init_info(&ser, link);
        translated[link][slot] = 0;
        if (max96717_set_i2c_xlate(&ser, slot, 0, addr))
            return 0;
        translated[link][slot] = addr;
    }
    recent_slot[link] = slot;

    /* RT-Thread bus locks are recursive. Keep repeated-start transfers
     * atomic with respect to the other camera and mode changes. */
    if (rt_i2c_bus_lock(parent, RT_WAITING_FOREVER))
        return 0;
    for (rt_uint32_t i = 0; i < count; ++i)
        msgs[i].addr = alias(link, slot);
    rt_size_t ret = rt_i2c_transfer(parent, msgs, count);
    for (rt_uint32_t i = 0; i < count; ++i)
        msgs[i].addr = addr;
    rt_i2c_bus_unlock(parent);
    return ret;
}

static int max9296a_setup_serializer(k_sensor_i2c_info *ser, int link)
{
    /* Splitter mode requires distinct source IDs on both the video and
     * return channels. The first transfer to a device sets the DST. */
    translated[link][0] = translated[link][1] = 0;
    recent_slot[link] = 1;
    if (max96717_set_i2c_xlate(ser, 0, alias(link, 0), 0) ||
        max96717_set_i2c_xlate(ser, 1, alias(link, 1), 0) ||
        max96717_set_stream_id(ser, 2 + link, true) ||
        max96717_set_pixel_pipe(ser, SOURCE_VC, noncontinuous_clock[link]))
        return -1;
#ifdef GMSL2_REMOTE_RESET
    /* In splitter mode pulse each camera's RESETB locally. */
    if (max96717_set_reset(ser, false))
        return -1;
    rt_thread_mdelay(2);
    if (max96717_set_reset(ser, true))
        return -1;
    /* Allow the remote sensor to exit reset before I2C probing starts. */
    rt_thread_mdelay(10);
#endif
    return 0;
}

static int max9296a_select(unsigned links)
{
    max9296a_selected = 0;
    if (select_links(links))
        return -1;
    /* Do not sample the old link's lock bit during the one-shot reset. */
    rt_thread_mdelay(100);
    max9296a_selected = links;
    return 0;
}

/* Links that are synchronized and, per CTRL3 LOCKED, bidirectionally
 * locked, so remote I2C works. LOCKED is one bit for the selected link
 * configuration and can still show the old link right after a switch;
 * SYNC_LOCKED_A/B identifies which coax is ready. */
static int max9296a_locked_links(k_u16 *ctrl3, k_u16 *rx3)
{
    if (sensor_reg_read(&gmsl2.rx, MAX9296A_CTRL3, ctrl3) ||
        sensor_reg_read(&gmsl2.rx, MAX9296A_RX3, rx3))
        return -EIO;
    if (!(*ctrl3 & LINK_LOCK))
        return 0;
    return (*rx3 & MAX9296A_RX3_SYNC_LOCKED(0) ? 1 : 0) |
           (*rx3 & MAX9296A_RX3_SYNC_LOCKED(1) ? 2 : 0);
}

static int max9296a_locked(int link)
{
    k_u16 ctrl3, rx3;
    int locked = max9296a_locked_links(&ctrl3, &rx3);
    return locked < 0 ? locked : !!(locked & (1 << link));
}

/* Return the subset that actually locked, including after a splitter reset.
 * Optionally report RX3 SYNC_LOCKED_A/B bits when LOCKED is not set. */
static int max9296a_lock(unsigned links, int timeout_ms, unsigned *sync_out)
{
    if (sync_out)
        *sync_out = 0;
    if (max9296a_select(links))
        return -EIO;
    for (int elapsed = 0; ; elapsed += 5) {
        k_u16 ctrl3, rx3;
        int locked = max9296a_locked_links(&ctrl3, &rx3);
        if (locked < 0)
            return locked;
        if (((unsigned)locked & links) == links)
            return links;
        if (elapsed >= timeout_ms) {
            rt_kprintf("MAX9296A: requested links 0x%x, CTRL3=0x%02x RX3=0x%02x\n",
                       links, ctrl3, rx3);
            if (sync_out)
                *sync_out = (rx3 & MAX9296A_RX3_SYNC_LOCKED(0) ? 1u : 0u) |
                            (rx3 & MAX9296A_RX3_SYNC_LOCKED(1) ? 2u : 0u);
            return locked & links;
        }
        rt_thread_mdelay(5);
    }
}

static int max9296a_attempt_timeout(int attempt)
{
    int min_ms = attempt == MAX9296A_PROBE_ATTEMPTS ? MAX9296A_LATE_RETRY_MS :
                 attempt > 1 ? 300 : LOCK_MS;
    return LOCK_MS > min_ms ? LOCK_MS : min_ms;
}

/* Only probe isolated links, before exposing either camera bus. Both
 * serializers can power up at the same address and share one RX rate. */
static int max9296a_probe_link(int link, int attempt)
{
    unsigned bit = 1u << link;
    int timeout_ms = max9296a_attempt_timeout(attempt);
    int locked = max9296a_lock(bit, timeout_ms, NULL);
#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_RATE_AUTO
    if (!locked && !gmsl2.active_links) {
        if (gmsl2_set_rate(0, RX_RATE_6G))
            return -EIO;
        locked = max9296a_lock(bit, timeout_ms, NULL);
    }
#endif
    if (locked < 0)
        return locked;

    int ret = locked ? max96717_setup(link) : -ENOLINK;
    if (!ret) {
        gmsl2.active_links |= bit;
        return 0;
    }

    rt_kprintf("MAX9296A link %c: %s failed (%d), attempt %d/%d\n",
               'A' + link, locked ? "serializer setup" : "lock", ret,
               attempt, MAX9296A_PROBE_ATTEMPTS);
    if (!gmsl2.active_links && gmsl2_set_rate(0, INITIAL_RATE))
        return -EIO;
    return 0;
}

static int max9296a_discover(unsigned links)
{
    for (int attempt = 1; attempt <= MAX9296A_PROBE_ATTEMPTS; ++attempt) {
        if (attempt > 1) {
            /* Repeating a one-shot on the same input can leave it unlocked.
             * Park on the working coax, then reselect the failed one. */
            if (gmsl2.active_links && max9296a_selected != gmsl2.active_links &&
                max9296a_select(gmsl2.active_links))
                return -EIO;
            rt_thread_mdelay(attempt == MAX9296A_PROBE_ATTEMPTS ? MAX9296A_LATE_RETRY_MS : 50);
        }
        for (int link = 0; link < 2; ++link) {
            if ((links & ~gmsl2.active_links & (1u << link)) &&
                max9296a_probe_link(link, attempt))
                return -EIO;
        }
        if (gmsl2.active_links != links && attempt < MAX9296A_PROBE_ATTEMPTS)
            continue;
        if (!gmsl2.active_links)
            break;
        if (max9296a_selected == gmsl2.active_links)
            return 0;
        unsigned sync = 0;
        int locked = max9296a_lock(gmsl2.active_links, max9296a_attempt_timeout(attempt), &sync);
        if (locked < 0)
            return locked;
        if ((unsigned)locked == gmsl2.active_links)
            return 0;
        /* In splitter mode CTRL3.LOCKED can read 0 when only one coax fails;
         * keep one individually probed link for retry / single-link fallback. */
        if (!locked && gmsl2.active_links == 3)
            gmsl2.active_links = (sync & 1) ? 1 : (sync & 2) ? 2 : 1;
        else
            gmsl2.active_links = locked;
        if (!gmsl2.active_links && gmsl2_set_rate(0, INITIAL_RATE))
            return -EIO;
    }

    /* Here both cameras worked alone but not together. Keep one, and leave
     * the other off its control channel. If it is gone, use the other. */
    if (gmsl2.active_links) {
        int locked = max9296a_lock(gmsl2.active_links, LOCK_MS, NULL);
        if (!locked)
            locked = max9296a_lock(links & ~gmsl2.active_links, LOCK_MS, NULL);
        if (locked < 0)
            return locked;
        gmsl2.active_links = locked;
        return 0;
    }
    return max9296a_select(links);
}

static int max9296a_init(unsigned links)
{
    k_sensor_i2c_info *rx = &gmsl2.rx;
    /* Link A uses stream 2 on pipe Y, link B stream 3 on pipe Z. Pipe U
     * is parked on the unused stream 1. Maps are set with the mode. */
    const k_sensor_reg routing[] = {
        { MAX9296A_MIPI_TX11(1), 0 }, { MAX9296A_MIPI_TX11(2), 0 },
        { MAX9296A_MIPI_TX45(1), ALL_MAPS_TO(LINK_PHY(0)) },
        { MAX9296A_MIPI_TX45(2), ALL_MAPS_TO(LINK_PHY(1)) },
        { REG_NULL, 0 },
    };

    max9296a_selected = 0;
    /* One link rate and no independent DIS_REM_CC_B: isolate each coax
     * before changing addresses, then leave it streaming. I2C goes to
     * both links in splitter mode and expects both replies (reset values). */
    if (sensor_reg_write(rx, CSI_OUT_EN, 0) ||
        gmsl2_update_bits(rx, MAX9296A_REG2, MAX9296A_REG2_VID_EN_MASK, 0) ||
        gmsl2_update_bits(rx, MAX9296A_CTRL1, MAX9296A_CTRL1_CXTP_MASK, CABLE_CXTP) ||
        gmsl2_set_rate(0, INITIAL_RATE) ||
        gmsl2_update_bits(rx, MAX9296A_I2C_6, MAX9296A_I2C_6_AUTO_CFG, MAX9296A_I2C_6_AUTO_CFG) ||
        gmsl2_update_bits(rx, MAX9296A_TR3_CC, MAX9296A_TR3_TX_SPLT_MASK, MAX9296A_TR3_TX_SPLT_MASK))
        return -1;

    if (max9296a_discover(links))
        return -EIO;
    if (!gmsl2.active_links)
        return 0;
    return gmsl2_setup_outputs() ||
           gmsl2_update_bits(rx, MAX9296A_RX50(1), MAX9296A_RX50_STR_SEL, 2) ||
           gmsl2_update_bits(rx, MAX9296A_RX50(2), MAX9296A_RX50_STR_SEL, 3) ||
           gmsl2_update_bits(rx, MAX9296A_RX50(3), MAX9296A_RX50_STR_SEL, 1) ||
           sensor_reg_list_write(rx, routing) ||
           sensor_reg_write(rx, CSI_OUT_EN, 0x02);
}

/* Keep a link's pipe off while its sensor is stopped. A stopped sensor can
 * leave its clock lane active (IMX290 does), and the serializer then keeps
 * sending video. The CSI-2 clocks of both outputs run while any pipe has
 * video, but the K230 PHYs must see them stopped when the next stream is
 * set up, or neither port gets frames. Pulsing the serializer's
 * mipi_rx_reset also stops the video, but the IMX290's next streams then
 * often had none. */
static int max9296a_set_stream(int link, bool enable)
{
    k_u16 pipe = MAX9296A_REG2_VID_EN(LINK_PIPE(link));
    return gmsl2_update_bits(&gmsl2.rx, MAX9296A_REG2, pipe, enable ? pipe : 0);
}

/* Map the source VC to VC0 on the pipe's output. Frame start and end
 * short packets must use the same mapping as the image data. */
static int max9296a_set_mode(k_sensor_i2c_info *ser, int link, unsigned dt)
{
    const unsigned p = LINK_PIPE(link), vc = SOURCE_VC << 6;
    const k_sensor_reg map[] = {
        { MAX9296A_MIPI_TX11(p), 0 },
        { MAX9296A_MIPI_TX13(p, 0), vc | dt }, { MAX9296A_MIPI_TX14(p, 0), dt },
        { MAX9296A_MIPI_TX13(p, 1), vc },      { MAX9296A_MIPI_TX14(p, 1), 0 },
        { MAX9296A_MIPI_TX13(p, 2), vc | 1 },  { MAX9296A_MIPI_TX14(p, 2), 1 },
        { MAX9296A_MIPI_TX11(p), 7 },
        { REG_NULL, 0 },
    };
    if (max96717_set_pipe_dt(ser, dt) || sensor_reg_list_write(&gmsl2.rx, map))
        return -EIO;
    return 0;
}

const struct gmsl2_receiver gmsl2_max9296a = {
    .name = "MAX9296A",
    .addr = MAX9296A_ADDR,
    .id = MAX9296A_ID,
    .shared_rate = true,
    .pixel_mode = true,
    .init = max9296a_init,
    .xfer = max9296a_xfer,
    .locked = max9296a_locked,
    .setup_serializer = max9296a_setup_serializer,
    .set_mode = max9296a_set_mode,
    .set_stream = max9296a_set_stream,
};

/* ---------------------------------------------------------------- */
/* MAX96716A: tunnel mode                                            */

static const k_u16 lock_reg[] = { MAX9296A_CTRL3, MAX9296A_CTRL9 };
static int selected_link = -1;

/* Gate only the reverse control channel, never reset a streaming link.
 * Close the other channel first: both cameras can have identical addresses. */
static int max96716a_select(int link)
{
    k_u16 a, b;

    if (selected_link == link)
        return 0;

    selected_link = -1;
    if (sensor_reg_read(&gmsl2.rx, MAX9296A_REG1, &a) ||
        sensor_reg_read(&gmsl2.rx, MAX9296A_REG3, &b))
        return -1;

    if (link == 0) {
        if (sensor_reg_write(&gmsl2.rx, MAX9296A_REG3, b | MAX9296A_REG3_DIS_REM_CC_B) ||
            sensor_reg_write(&gmsl2.rx, MAX9296A_REG1, a & ~MAX9296A_REG1_DIS_REM_CC_A))
            return -1;
    } else {
        if (sensor_reg_write(&gmsl2.rx, MAX9296A_REG1, a | MAX9296A_REG1_DIS_REM_CC_A) ||
            sensor_reg_write(&gmsl2.rx, MAX9296A_REG3, b & ~MAX9296A_REG3_DIS_REM_CC_B))
            return -1;
    }
    cpu_ticks_delay_us(I2C_CFG_SETTLE_US);
    selected_link = link;
    return 0;
}

static rt_size_t max96716a_xfer(int link, struct rt_i2c_msg msgs[], rt_uint32_t count)
{
    struct rt_i2c_bus_device *parent = gmsl2.rx.i2c_bus;
    rt_size_t ret = 0;

    /* RT-Thread bus locks are recursive. Keep link selection and
     * repeated-start transfers atomic with respect to the other camera. */
    if (rt_i2c_bus_lock(parent, RT_WAITING_FOREVER))
        return 0;
    if (!max96716a_select(link))
        ret = rt_i2c_transfer(parent, msgs, count);
    rt_i2c_bus_unlock(parent);
    return ret;
}

static int max96716a_locked(int link)
{
    k_u16 status;
    if (sensor_reg_read(&gmsl2.rx, lock_reg[link], &status))
        return -EIO;
    return !!(status & LINK_LOCK);
}

static int wait_lock(int link)
{
    for (int elapsed = 0; ; elapsed += 5) {
        int locked = max96716a_locked(link);
        if (locked)
            return locked < 0 ? locked : 0;
        if (elapsed >= LOCK_MS)
            return -ENOLINK;
        rt_thread_mdelay(5);
    }
}

#ifdef SETUP_CAM_IO
/* Receiver pin wired to the CAM_IO0 of the FFC that carries this link. */
static unsigned cam_io_mfp(int link)
{
    return LINK_PHY(link) == 1 ? CONFIG_MPP_SENSOR_BRIDGE_GMSL2_CAM_IO_MFP_A :
                                 CONFIG_MPP_SENSOR_BRIDGE_GMSL2_CAM_IO_MFP_B;
}
#endif

/* Make both CAM_IO0 pins plain inputs that transmit on neither link. The
 * receiver can keep its setup across a host reboot, so clear old
 * transmitters too, also when no camera reset is used any more.
 * max96716a_enable_cam_io() turns on each link's.
 * MFP5/6 get the same: once UART1 is off, MFP5's power-up GPIO setup
 * drives the pin high against the host's CAM_IO buffer. */
static int max96716a_setup_cam_io(void)
{
#ifdef SETUP_CAM_IO
    k_sensor_i2c_info *rx = &gmsl2.rx;
    const unsigned inputs[] = { 5, 6, cam_io_mfp(0), cam_io_mfp(1) };
    k_u16 reg5_clear = 0;

    /* MFP0 powers up sending GPIO ID 0 on both links, which is the camera
     * reset ID here: stop it so FSYNC cannot reset the cameras. */
    if (gmsl2_update_bits(rx, GPIO_A(0), 0x02, 0) ||
        gmsl2_update_bits(rx, 0x5000 + GPIO_A(0), 0x02, 0))
        return -EIO;
    for (int i = 0; i < 4; ++i) {
        unsigned mfp = inputs[i];
        /* LOCK_EN, ERRB_EN, LOCK_ALT_EN. */
        reg5_clear |= mfp == 1 ? 0x80 : mfp == 4 ? 0x40 : mfp == 5 ? 0x20 : 0;
        if (sensor_reg_write(rx, GPIO_A(mfp), 0x81) ||
            sensor_reg_write(rx, 0x5000 + GPIO_A(mfp), 0x00))
            return -EIO;
    }
    /* Then release the functions that outrank GPIO on these pins:
     * pass-through I2C/UART (UART1 powers up on MFP5/6), LOCK and ERRB. */
    if (gmsl2_update_cfg_bits(rx, MAX9296A_REG1, 0xc0, 0) ||
        gmsl2_update_cfg_bits(rx, MAX9296A_REG3, 0x30, 0) ||
        (reg5_clear && gmsl2_update_bits(rx, MAX9296A_REG5, reg5_clear, 0)))
        return -EIO;
#endif
    return 0;
}

/* Each FFC's CAM_IO0 follows its camera's video back to the remote reset
 * pin, so only the matching link transmits that receiver GPIO with ID 0.
 * Call it once the serializer receives the ID (user guide: RX before TX).
 * Link B's bank is at +0x5000: there GPIO_A bit 1 is GPIO_TX_EN_B. */
static int max96716a_enable_cam_io(int link)
{
#ifdef GMSL2_REMOTE_RESET
    k_sensor_i2c_info *rx = &gmsl2.rx;
    unsigned mfp = cam_io_mfp(link);
    int ret = link ?
        sensor_reg_write(rx, 0x5000 + GPIO_B(mfp), 0x00) ||
        sensor_reg_write(rx, 0x5000 + GPIO_A(mfp), 0x02) :
        sensor_reg_write(rx, GPIO_B(mfp), 0x20) ||
        sensor_reg_write(rx, GPIO_A(mfp), 0x83);
    if (ret)
        return -EIO;
#else
    (void)link;
#endif
    return 0;
}

static int max96716a_init(unsigned links)
{
    k_sensor_i2c_info *rx = &gmsl2.rx;
    /* Link A stream 2 -> pipe Y, link B stream 2 -> pipe Z, each tunnelled
     * (MIPI_TX52 TUN_EN, TUN_DEST) to its output. */
    const k_sensor_reg tunnels[] = {
        { MAX9296A_VIDEO_PIPE_SEL, 0x32 },
#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_CROSSED_FFC
        { MAX9296A_MIPI_TX52(1), 0x0f }, { MAX9296A_MIPI_TX52(2), 0x09 },
#else
        { MAX9296A_MIPI_TX52(1), 0x09 }, { MAX9296A_MIPI_TX52(2), 0x0f },
#endif
        { REG_NULL, 0 },
    };

    selected_link = -1;
    /* Mandatory: PFDDIV_RSHORT (0x0302 bits 6:4) = 001. This board's 1.0 V
     * VDD needs none of the 1.2 V writes to CTRL0/CTRL2. Program CXTP_A/B
     * before RESET_ONESHOT (Rev C's low CFG1 strap latches STP on MAX96716A).
     * Auto starts at 3 Gbit/s to include the MAX96717F. */
    if (gmsl2_update_bits(rx, MAX9296A_CMU2, MAX9296A_CMU2_PFDDIV_RSHORT,
                          MAX9296A_CMU2_PFDDIV_1_1V) ||
        gmsl2_update_bits(rx, MAX9296A_CTRL1, MAX9296A_CTRL1_CXTP_MASK, CABLE_CXTP) ||
        gmsl2_set_rate(0, INITIAL_RATE) || gmsl2_set_rate(1, INITIAL_RATE) ||
        sensor_reg_write(rx, CSI_OUT_EN, 0) ||
        sensor_reg_write(rx, MAX9296A_VIDEO_PIPE_EN, 0) || /* Pipes off during setup. */
        select_links(links))
        return -1;
    rt_thread_mdelay(100);
    return gmsl2_setup_outputs() || sensor_reg_list_write(rx, tunnels) ||
           max96716a_setup_cam_io();
}

#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_RATE_AUTO
/* Change one link's rate; it applies after that link's one-shot reset. */
static int max96716a_set_link_rate(int link, k_u16 rate)
{
    if (gmsl2_set_rate(link, rate) ||
        (link ? gmsl2_update_bits(&gmsl2.rx, MAX9296A_CTRL2, MAX9296A_CTRL2_RESET_ONESHOT_B,
                                  MAX9296A_CTRL2_RESET_ONESHOT_B) :
                gmsl2_update_bits(&gmsl2.rx, MAX9296A_CTRL0, MAX9296A_CTRL0_RESET_ONESHOT,
                                  MAX9296A_CTRL0_RESET_ONESHOT)))
        return -EIO;
    return 0;
}
#endif

/* With LINK_CFG 3 and one coax empty, the MAX96716A sends no CSI-2
 * packets from the locked link either (bench: OV5647 on link A, link B
 * empty, video locked, MIPI_PHY packet counts 0). Enable only the links
 * that can still attach. The one-shot reset keeps serializer and camera
 * settings: reselecting link A alone while it streamed started the output. */
static int max96716a_drop_link(int link)
{
    k_u16 en;
    if (sensor_reg_read(&gmsl2.rx, MAX9296A_GMSL1_EN, &en))
        return -EIO;
    en &= MAX9296A_GMSL1_EN_LINK_EN;
    unsigned links = en & ~(1u << link);
    if (!links || links == en)
        return 0;
    if (select_links(links))
        return -EIO;
    /* As after init: LOCKED can still show the state before the reset. */
    rt_thread_mdelay(100);
    for (int other = 0; other < 2; ++other) {
        if (!(gmsl2.active_links & (1u << other)))
            continue;
        int ret = wait_lock(other);
        if (ret == -EIO)
            return ret;
        if (ret) {
            rt_kprintf("MAX96716A link %c: lost lock when link %c was disabled\n",
                       'A' + other, 'A' + link);
            gmsl2.active_links &= ~(1u << other);
        }
    }
    return 0;
}

static int max96716a_attach(int link)
{
    k_u16 pipes;
    int ret = wait_lock(link);

#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_RATE_AUTO
    if (ret == -ENOLINK) {
        /* Retry only this link at 6G for MAX96717 modules. */
        if (max96716a_set_link_rate(link, RX_RATE_6G))
            return -EIO;
        rt_thread_mdelay(100);
        ret = wait_lock(link);
        /* Leave an empty link at the configured rate, as the MAX9296A
         * does, so status reports it and a later 3G camera can lock. */
        if (ret == -ENOLINK && max96716a_set_link_rate(link, INITIAL_RATE))
            return -EIO;
    }
#endif
    if (ret == -ENOLINK && max96716a_drop_link(link))
        return -EIO;
    if (ret)
        return ret;
    ret = max96717_setup(link);
    if (ret)
        return ret;
    if (max96716a_enable_cam_io(link) ||
        sensor_reg_read(&gmsl2.rx, MAX9296A_VIDEO_PIPE_EN, &pipes) ||
        sensor_reg_write(&gmsl2.rx, MAX9296A_VIDEO_PIPE_EN, pipes | (1 << link)) ||
        sensor_reg_write(&gmsl2.rx, CSI_OUT_EN, 0x02))
        return -EIO;
    gmsl2.active_links |= 1u << link;
    return 0;
}

static int max96716a_setup_serializer(k_sensor_i2c_info *ser, int link)
{
    (void)link;
    if (max96717_set_tunnel(ser, true) || max96717_set_stream_id(ser, 2, false))
        return -EIO;
#ifdef GMSL2_REMOTE_RESET
    /* Receive the host CAM_IO0 tunnel (ID 0) on the camera reset pin. */
    if (max96717_receive_reset(ser, 0))
        return -EIO;
#endif
    return 0;
}

const struct gmsl2_receiver gmsl2_max96716a = {
    .name = "MAX96716A",
    .addr = MAX96716A_ADDR,
    .id = MAX96716A_ID,
    .per_link_gpio = true,
    .init = max96716a_init,
    .attach = max96716a_attach,
    .select = max96716a_select,
    .xfer = max96716a_xfer,
    .locked = max96716a_locked,
    .setup_serializer = max96716a_setup_serializer,
};
