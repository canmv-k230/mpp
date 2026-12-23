/* Register-level tests of kernel/sensor/bridge (sensor_bridge.c and the
 * gmsl2 driver) against a mocked receiver, two serializers and an
 * RT-Thread I2C bus. Run through unit_test/sensor/test_gmsl2_bridge.py. */
#include <assert.h>
#include <string.h>

#define RT_USING_FINSH
#define MSH_CMD_EXPORT(fn, desc)
#include "sensor_bridge.c"
#include "gmsl2.c"
#include "max96717.c"
#include "max9296a.c"

static struct rt_i2c_bus_device host;
static uint8_t rx[65536], tx[2][65536];
static k_u16 tx_addr[2];
static int lock_depth;
static bool rx_present = true;
static bool pll_timeout, fail_transfer, fail_a_relock, fail_b_relock, sync_only, splitter_zero_lock;
static bool drop_kills_other;
static bool require_6g[2], dead_link[2];
static int fail_reg = -1, expected_alias;
static int delay_ms, settles;
static int b_lock_failures, b_setup_failures, splitter_failures;
static int b_probes, a_resets, a_selected_at, oneshots, oneshots_b;
static int mipi_rx_resets[2];
/* Run gmsl2_status, as from the shell, while the second serializer is
 * being set up. Serializer setup sleeps, so it cannot hold the bus lock. */
static bool status_during_setup;
static uint8_t rx_before_status[65536];

void rt_thread_mdelay(int ms)
{
    assert(!lock_depth);
    delay_ms += ms;
}

void cpu_ticks_delay_us(unsigned us)
{
    assert(us >= I2C_CFG_SETTLE_US);
    ++settles;
}

struct rt_i2c_bus_device *rt_i2c_bus_device_find(const char *name)
{
    assert(!strcmp(name, "i2c4"));
    return &host;
}

int rt_i2c_bus_device_register(struct rt_i2c_bus_device *bus, const char *name)
{
    assert(bus->ops && !strncmp(name, "gmsl", 4));
    return 0;
}

/* RT-Thread's rt_mutex_take is recursive (ipc.c). */
int rt_i2c_bus_lock(struct rt_i2c_bus_device *bus, int timeout)
{
    assert(bus == &host && timeout == RT_WAITING_FOREVER);
    ++lock_depth;
    return 0;
}

void rt_i2c_bus_unlock(struct rt_i2c_bus_device *bus)
{
    assert(bus == &host && lock_depth > 0);
    --lock_depth;
}

rt_size_t rt_i2c_transfer(struct rt_i2c_bus_device *bus, struct rt_i2c_msg *msgs,
                          rt_uint32_t count)
{
    assert(bus == &host && lock_depth > 0);
    rt_i2c_bus_lock(bus, RT_WAITING_FOREVER);
    for (unsigned i = 0; i < count; ++i)
        assert(msgs[i].addr == expected_alias);
    rt_i2c_bus_unlock(bus);
    return fail_transfer ? 0 : count;
}

static bool link_cc_open(int link)
{
    if (!(rx[0x0f00] & (1u << link)))
        return false;
    if (rx[DEV_ID] == MAX96716A_ID) {
        if (!(rx[lock_reg[link]] & LINK_LOCK))
            return false;
        return link ? !(rx[MAX9296A_REG3] & MAX9296A_REG3_DIS_REM_CC_B) :
                      !(rx[MAX9296A_REG1] & MAX9296A_REG1_DIS_REM_CC_A);
    }
    return true;
}

/* Resolve an I2C target to its mock register bank, enforcing receiver
 * presence, LINK_EN / DIS_REM_CC_A/B gating and serializer addresses. */
static int resolve_dev(k_sensor_i2c_info *dev, uint8_t **regs, int *ser_link)
{
    assert(dev->i2c_bus == &host);
    if (ser_link)
        *ser_link = -1;
    if (dev->slave_addr == MAX96716A_ADDR || dev->slave_addr == MAX9296A_ADDR) {
        if (!rx_present)
            return -EIO;
        *regs = rx;
        return 0;
    }
    int matched = -1;
    for (int link = 0; link < 2; ++link) {
        if (link_cc_open(link) && tx_addr[link] == dev->slave_addr) {
            /* Two serializers must never answer at the same address at once. */
            assert(matched < 0);
            matched = link;
        }
    }
    if (matched < 0)
        return -EIO;
    *regs = tx[matched];
    if (ser_link)
        *ser_link = matched;
    return 0;
}

int sensor_reg_read(k_sensor_i2c_info *dev, k_u16 reg, k_u16 *value)
{
    uint8_t *regs;
    int ret = 0;

    rt_i2c_bus_lock(dev->i2c_bus, RT_WAITING_FOREVER);
    if (reg == fail_reg || resolve_dev(dev, &regs, NULL)) {
        ret = -EIO;
    } else {
        *value = regs[reg];
        if (regs != rx && reg == 0x03f0 && !pll_timeout)
            *value |= 0x80;
    }
    rt_i2c_bus_unlock(dev->i2c_bus);
    return ret;
}

static void check_receiver_gpio(k_u16 reg, k_u16 value)
{
    /* The host drives MFP5/6 on Rev C, and GPIO5 powers up driving high:
     * both must be inputs before UART1 leaves them. */
    if (reg == MAX9296A_REG3 && (rx[reg] & 0x10) && (value & 0x50) != 0x50)
        assert((rx[GPIO_A(5)] & 1) && (rx[GPIO_A(6)] & 1));
#ifdef GMSL2_REMOTE_RESET
    /* A CAM_IO0 transmitter starts only after its serializer receives. */
    for (unsigned mfp = 0; mfp <= 10; ++mfp) {
        for (int link = 0; link < 2; ++link) {
            if (reg == GPIO_A(mfp) + 0x5000 * link && (value & 0x02))
                assert(tx[link][SER_GPIO_A(CAMERA_RESET_MFP)] & 0x04);
        }
    }
#endif
}

int sensor_reg_write(k_sensor_i2c_info *dev, k_u16 reg, k_u16 value)
{
    uint8_t *regs;
    int ser_link;

    rt_i2c_bus_lock(dev->i2c_bus, RT_WAITING_FOREVER);
    if (reg == fail_reg || resolve_dev(dev, &regs, &ser_link)) {
        rt_i2c_bus_unlock(dev->i2c_bus);
        return -EIO;
    }
    if (status_during_setup && gmsl2.active_links && ser_link >= 0 && reg == 0x0302) {
        int selected = selected_link;
        /* Simulate a concurrent shell call outside this I2C transaction. */
        rt_i2c_bus_unlock(dev->i2c_bus);
        status_during_setup = false;
        memcpy(rx_before_status, rx, sizeof(rx));
        gmsl2_status();
        /* It must not reselect the first link's control channel. */
        assert(!lock_depth && selected_link == selected &&
               !memcmp(rx_before_status, rx, sizeof(rx)));
        rt_i2c_bus_lock(dev->i2c_bus, RT_WAITING_FOREVER);
    }
    if (regs == rx && rx[DEV_ID] == MAX96716A_ID && (reg == 0x0010 || reg == 0x0012) &&
        (value & 0x20)) {
        int link = reg == 0x0012 ? 1 : 0;
        if (link)
            ++oneshots_b;
        else
            ++oneshots;
        bool ok = !dead_link[link] && (rx[0x0f00] & (1u << link)) &&
                  (!require_6g[link] || (rx[rate_reg[link]] & RX_RATE_MASK) == RX_RATE_6G);
        if (drop_kills_other && oneshots > 1 && (rx[0x0f00] & 3) != 3)
            ok = false;
        rx[lock_reg[link]] = ok ? LINK_LOCK : 0;
        /* RESET_ONESHOT / RESET_ONESHOT_B self-clear in hardware. */
        value &= ~0x20u;
    }
    if (regs == rx && rx[DEV_ID] == MAX9296A_ID && reg == 0x0010) {
        unsigned links = value & 3;
        assert((value & 0x20) && (rx[0x0f00] & 3) == links);
        ++oneshots;
        links &= ~((dead_link[0] ? 1u : 0) | (dead_link[1] ? 2u : 0));
        bool zero_ctrl3 = false;
        if ((require_6g[0] || require_6g[1]) && (rx[rate_reg[0]] & RX_RATE_MASK) != RX_RATE_6G) {
            links = 0;
        } else {
            if (links == 1) {
                a_selected_at = delay_ms;
                if (fail_a_relock && !splitter_failures)
                    links = 0;
            }
            if (links == 2) {
                ++b_probes;
                if (b_probes > 1 && gmsl2.link_csi[0] >= 0) {
                    assert((rx[0x0010] & 3) == 1);
                    if (b_probes == MAX9296A_PROBE_ATTEMPTS)
                        assert(delay_ms - a_selected_at >= MAX9296A_LATE_RETRY_MS);
                }
                if (fail_b_relock && b_probes > MAX9296A_PROBE_ATTEMPTS)
                    links = 0;
                if (b_probes <= b_lock_failures)
                    links = 1; /* Stale A lock must not count as B lock. */
            }
            if (links == 3 && splitter_failures) {
                --splitter_failures;
                links = 1;
                if (splitter_zero_lock)
                    zero_ctrl3 = true;
            }
        }
        /* SYNC_LOCKED without LOCKED: no reverse channel yet. */
        rx[0x0013] = links && !sync_only && !zero_ctrl3 ? LINK_LOCK : 0;
        rx[0x002f] = (links & 1 ? 0x06 : 0) | (links & 2 ? 0x60 : 0);
        value &= ~0x20u; /* RESET_ONESHOT self-clears. */
    }
    if (ser_link == 0 && reg == 0x02be && value == 0x80)
        ++a_resets;
    if (ser_link >= 0 && reg == 0x0330 && (value & MAX96717_MIPI_RX0_RESET))
        ++mipi_rx_resets[ser_link];
    if (regs == rx)
        check_receiver_gpio(reg, value);
    /* Output PHY mode and lane rate change only with both DPLLs in reset. */
    if (regs == rx && (reg == 0x0330 || reg == 0x0320 || reg == 0x0323))
        assert(!(rx[0x1d00] & 1) && !(rx[0x1e00] & 1));
    if (ser_link == 1 && reg == 0x0042 && b_setup_failures) {
        --b_setup_failures;
        rt_i2c_bus_unlock(dev->i2c_bus);
        return -EIO;
    }
    regs[reg] = value;
    if (ser_link >= 0 && reg == MAX96717_REG0)
        tx_addr[ser_link] = value >> 1;
    rt_i2c_bus_unlock(dev->i2c_bus);
    return 0;
}

int sensor_reg_list_write(k_sensor_i2c_info *dev, const k_sensor_reg *list)
{
    for (; list->addr != REG_NULL; ++list) {
        if (sensor_reg_write(dev, list->addr, list->val))
            return -EIO;
    }
    return 0;
}

static int probe(void) { return 0; }

/* Camera reset pulses per serializer setup in pixel mode. */
#ifdef GMSL2_REMOTE_RESET
#define RESET_PULSES 1
#else
#define RESET_PULSES 0
#endif

/* MIPI_TX10 bits besides the lane count: reserved bit 4 (reset 1),
 * VC extension and wake-up time. */
#define LANE_KEEP 0x1b

#define MODE(type, w, h, lanes, dt, bits) {                         \
        .sensor_type = (type), .size = { (w), (h) },                \
        .mipi_info = { (lanes), (dt) }, .bit_width = (bits),        \
        .fps = 30000 }

/* Seed mock registers with datasheet power-on reset values (including
 * reserved bits and Rev C CFG1=0% STP strap on MAX96716A). */
static void init_mock_hw(int rx_id, int ser_id, bool cold_b)
{
    memset(rx, 0, sizeof(rx));
    memset(tx, 0, sizeof(tx));
    rx_present = true;
    oneshots = oneshots_b = 0;
    b_probes = a_resets = a_selected_at = 0;
    b_lock_failures = b_setup_failures = splitter_failures = 0;
    fail_a_relock = fail_b_relock = sync_only = splitter_zero_lock = drop_kills_other = false;
    dead_link[0] = dead_link[1] = false;
    require_6g[0] = require_6g[1] = false;
    memset(mipi_rx_resets, 0, sizeof(mipi_rx_resets));
    rx[DEV_ID] = rx_id;
    rx[0x0002] = 0xf5; /* Reserved bits */
    rx[0x0003] = 0x53; /* POR: PT_SWAP=1, UART_1_EN=1, RSVD=0b11 */
    rx[0x0005] = 0xc0; /* POR: LOCK_EN=1, ERRB_EN=1 */
    rx[0x0010] = 0x11; /* POR: AUTO_LINK=1, LINK_CFG=1 */
    rx[0x0011] = 0x0a; /* POR with Rev C CFG1=0%: CXTP_A/B=0, RSVD=0b1010 */
    rx[0x0012] = 0x04; /* Reserved bit kept */
    rx[0x0013] = rx[0x5009] = LINK_LOCK;
    rx[0x02b0] = 0x83; /* POR: GPIO0 Link A TX_EN=1, TX_ID=0 */
    rx[0x52b0] = 0x02; /* POR: GPIO0 Link B TX_EN_B=1, TX_ID_B=0 */
    /* POR of the other pins that can carry CAM_IO0: GPIO1/5 drive high,
     * GPIO6 transmits on both links. */
    rx[GPIO_A(1)] = rx[GPIO_A(5)] = 0x84;
    rx[GPIO_A(4)] = rx[GPIO_A(7)] = 0x81;
    rx[GPIO_A(6)] = 0x83;
    rx[0x5000 + GPIO_A(6)] = 0x02;
    for (unsigned mfp = 0; mfp <= 7; ++mfp)
        rx[GPIO_B(mfp)] = 0xa0 | mfp;
    rx[0x0302] = 0xf5;
    rx[0x0330] = 0x84; /* MAX9296A bit 7, kept. */
    rx[0x0335] = 0xc0; /* t_clk_prep bits 7:6 must be preserved */
    rx[0x0336] = 0xc0; /* phy_cp1/0 bits 7:6 must be preserved */
    rx[0x0443] = rx[0x0483] = (rx_id == MAX96716A_ID ? 0x01 : 0x00) | 0x48;
    rx[0x044a] = rx[0x048a] = 0xc0 | LANE_KEEP;
    rx[0x0f00] = 0x03;
    rx[0x1d00] = rx[0x1e00] = 0xf5;
    tx_addr[0] = MAX96717_ADDR;
    tx_addr[1] = cold_b ? MAX96717_ADDR : MAX96717_ADDR + 1;
    tx[0][DEV_ID] = tx[1][DEV_ID] = ser_id;
    tx[0][0x0319] = tx[1][0x0319] = 0x52; /* Embedded data enabled before setup. */
    tx[0][0x0302] = tx[1][0x0302] = 0xf5;
    tx[0][0x0570] = tx[1][0x0570] = 0x3f;
    tx[0][0x0338] = tx[1][0x0338] = 0x55;
    tx[0][0x0112] = tx[1][0x0112] = 0x0a; /* Reset value: drift detection on. */
}

#ifndef TEST_ADDR_OVERLAP
#ifdef SETUP_CAM_IO
static const unsigned cam_mfp[] = {
    CONFIG_MPP_SENSOR_BRIDGE_GMSL2_CAM_IO_MFP_A,
    CONFIG_MPP_SENSOR_BRIDGE_GMSL2_CAM_IO_MFP_B,
};

/* MAX96716A: every receiver pin that carries CAM_IO0 is an input. Each
 * attached link transmits only its own pin with ID 0; nothing else sends,
 * and nothing at all without a remote camera reset. */
static void check_cam_io(unsigned links)
{
#ifndef GMSL2_REMOTE_RESET
    links = 0;
#endif
    for (unsigned mfp = 0; mfp <= 7; ++mfp) {
        bool a = (links & 1) && mfp == cam_mfp[LINK_PHY(0) - 1];
        bool b = (links & 2) && mfp == cam_mfp[LINK_PHY(1) - 1];
        assert(!(rx[GPIO_A(mfp)] & 0x02) == !a);
        assert(!(rx[0x5000 + GPIO_A(mfp)] & 0x02) == !b);
        if (mfp == cam_mfp[0] || mfp == cam_mfp[1])
            assert(rx[GPIO_A(mfp)] == (a ? 0x83 : 0x81));
        if (a)
            assert(rx[GPIO_B(mfp)] == 0x20);
        if (b)
            assert(rx[0x5000 + GPIO_A(mfp)] == 0x02 && !rx[0x5000 + GPIO_B(mfp)]);
    }
}
#endif

static void check_receiver(int id)
{
    struct k_sensor_probe_cfg ports[] = {
        { 2, true, "i2c2", 2, -1 }, { 0, true, "i2c4", 0, -1 },
        { 1, false, "i2c1", 1, -1 },
    };
    struct sensor_bridge_route routes[3];
    const sensor_probe_impl probes[] = { probe, NULL };
    /* Bandwidth check modes valid across TX_RATE 8, 12 and 15. */
    const k_sensor_mode modes[] = {
        MODE(10, 1280, 720, 1, 0x2b, 10),  /* 276 Mbit/s */
        MODE(20, 1920, 1080, 2, 0x2c, 12), /* 746 */
        MODE(30, 1920, 1080, 4, 0x1e, 8),  /* 995: YUV422 is 16 bit */
        MODE(40, 1920, 1080, 0, 0x2b, 10),
        MODE(50, 4096, 2160, 2, 0x2c, 12), /* 3185 > 2 * 1500 output */
        MODE(60, 3840, 2160, 4, 0x2c, 12), /* 2986: 6G only (2600 < 2986 < 3200) */
        /* Two exposures on two VCs; pixel mode forwards only one. */
        { .sensor_type = 70, .size = { 1920, 1080 }, .mipi_info = { 2, 0x2b },
          .bit_width = 10, .fps = 30000, .hdr_mode = SENSOR_MODE_HDR_STITCH },
    };
    init_mock_hw(id, MAX96717_ID, true);
    /* The receiver keeps its registers across a host reboot: an earlier
     * 1500 Mbit/s image left the deskew on. */
    rx[0x0443] |= 0x80;
    rx[0x0483] |= 0x80;
#ifdef GMSL2_FORWARDING
    sensor_bridge_prepare(ports, 3, probes, routes);
    assert(routes[0].status == -EINVAL && routes[1].status == -EINVAL);
    assert(!rx[0x170] && !rx[0x313] && rx[0x0f00] == 0x03);
    ports[0].use_bridge = false;
#endif
#ifndef GMSL2_FORWARDING
    status_during_setup = true;
#endif
    settles = 0;
    sensor_bridge_prepare(ports, 3, probes, routes);
    assert(!lock_depth && !status_during_setup);
    assert(!routes[2].driver && !routes[2].status);
    assert(gmsl2.chip == (id == MAX9296A_ID ? &gmsl2_max9296a : &gmsl2_max96716a));
    assert(!routes[0].status && !routes[1].status);
#ifdef GMSL2_FORWARDING
    assert(!routes[0].driver && routes[1].driver);
    assert(!strcmp(ports[0].i2c_name, "i2c2"));
    assert((rx[0x2b0] & 7) == 1);
    assert(settles >= 2); /* Receiver 0x0001 / 0x0003 settle delays (F6) */
    if (id == MAX9296A_ID)
        assert(oneshots == 1);
#elif defined(CONFIG_MPP_SENSOR_BRIDGE_GMSL2_LINK_B_FIRST)
    assert(!strcmp(ports[0].i2c_name, "gmsl0"));
    assert(!strcmp(ports[1].i2c_name, "gmsl1"));
    assert(tx_addr[1] == MAX96717_ADDR + 1); /* Link B reassigned from 0x40 */
#else
    assert(!strcmp(ports[0].i2c_name, "gmsl1"));
    assert(!strcmp(ports[1].i2c_name, "gmsl0"));
    assert(tx_addr[1] == MAX96717_ADDR + 1); /* Link B reassigned from 0x40 */
#endif
    assert(rx[0x0011] == (0x0a | CABLE_CXTP)); /* F3: coax/STP programmed, RSVD kept */
    assert(rx[0x320] == (0x20 | TX_RATE) && rx[0x323] == (0x20 | TX_RATE) &&
           (rx[1] & 3) == INITIAL_RATE);
    assert(gmsl2_bridge.phy_freq == (TX_RATE == 8 ? VICAP_MIPI_PHY_891M :
                                     TX_RATE == 12 ? VICAP_MIPI_PHY_1200M :
                                                     VICAP_MIPI_PHY_1500M));
#if TX_RATE >= 15
    /* F4: auto-initial deskew enabled, reserved bits 6 & 3 preserved. */
    assert(rx[0x0443] == (0x81 | 0x48) && rx[0x0483] == (0x81 | 0x48));
#else
    assert(!(rx[0x0443] & 0x80) && !(rx[0x0483] & 0x80));
#endif
    assert(rx[0x0330] == 0x84 && rx[0x1d00] == 0xf5 && rx[0x1e00] == 0xf5);
    assert(rx[0x0333] == CONFIG_MPP_SENSOR_BRIDGE_GMSL2_RX_LANE_MAP_A &&
           rx[0x0334] == CONFIG_MPP_SENSOR_BRIDGE_GMSL2_RX_LANE_MAP_B &&
           /* F8: bits 7:6 (t_clk_prep / phy_cp) preserved. */
           rx[0x0335] == (0xc0 | CONFIG_MPP_SENSOR_BRIDGE_GMSL2_RX_POLARITY_A) &&
           rx[0x0336] == (0xc0 | CONFIG_MPP_SENSOR_BRIDGE_GMSL2_RX_POLARITY_B));
    assert(rx[0x0325] & 0x80); /* W_FRAME */
    if (id == MAX96716A_ID) {
        assert(rx[0x0302] == 0x95);
        unsigned links = (gmsl2.link_csi[0] >= 0) | (gmsl2.link_csi[1] >= 0) << 1;
        assert(oneshots >= 1 && oneshots_b >= 1);
        assert(!(rx[0x0010] & 0x20) && !(rx[0x0012] & 0x20));
        assert((rx[0x0010] & 0x13) == links && (rx[0x0f00] & 3) == links);
        assert(rx[0x0161] == 0x32 &&
               rx[0x0474] == (CROSSED ? 0x0f : 0x09) &&
               rx[0x04b4] == (CROSSED ? 0x09 : 0x0f));
#ifdef SETUP_CAM_IO
        /* F1 & F2: POR UART1 on MFP6 disabled, POR MFP0 GPIO TX disabled. */
        assert((rx[0x0003] & 0x03) == 0x03);
#ifndef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_FORWARD_UART
        assert(!(rx[0x0003] & 0x30) && !(rx[0x0001] & 0xc0));
#endif
        assert(rx[GPIO_A(5)] & 1);
        assert(!(rx[0x0005] & 0x20));
        for (int link = 0; link < 2; ++link) {
            /* LOCK (MFP1) and ERRB (MFP4) let go of a CAM_IO0 pin. */
            assert(cam_mfp[link] != 1 || !(rx[0x0005] & 0x80));
            assert(cam_mfp[link] != 4 || !(rx[0x0005] & 0x40));
        }
        assert(rx[0x0005] & 0x40 || cam_mfp[0] == 4 || cam_mfp[1] == 4);
        check_cam_io(links);
#endif
    } else {
        assert(rx[0x0002] == 0x05); /* Pipes stay off until a stream starts. */
        assert(rx[0x0051] == 2 && rx[0x0052] == 3 && rx[0x0053] == 1);
        assert(rx[0x046d] == ALL_MAPS_TO(LINK_PHY(0)) &&
               rx[0x04ad] == ALL_MAPS_TO(LINK_PHY(1)));
    }
    assert(rx[0x044a] == (0x40 | LANE_KEEP) && rx[0x048a] == (0x40 | LANE_KEEP));

    for (int link = 0; link < 2; ++link) {
#ifdef GMSL2_FORWARDING
        if (!(gmsl2.active_links & (1u << link)))
            continue;
        assert(!strcmp(ports[1].i2c_name, link ? "gmsl1" : "gmsl0"));
#ifndef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_CLK_OFF
        assert((tx[link][3] & 7) == (CONFIG_MPP_SENSOR_BRIDGE_GMSL2_REFGEN ? 3 : 0));
#endif
#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_FORWARD_UART
        assert((rx[3] & 0x70) == 0x10 && !(rx[5] & 0x80));
        assert(tx[link][3] & 0x10);
        assert(rx[0x162] == (id == MAX96716A_ID ? link << 1 : 0));
        assert(!rx[0x170] && !tx[link][0x170]);
#else
        assert(ports[1].reset_gpio == -1 && ports[1].pwd_gpio == -1);
        assert((tx[link][0x2be] & 7) == 1 && !(rx[3] & 0x30));
        assert(rx[0x170] == 0x09 && rx[0x176] == 3);
        assert(tx[link][0x170] == 0x0b && tx[link][0x176] == 4);
        assert(rx[0x162] == (id == MAX96716A_ID ? link << 3 : 0));
#endif
#endif
        struct sensor_driver_dev dev = {
            .bridge = routes[1].driver, .sensor_mode_list = modes,
            .mode_count = sizeof(modes) / sizeof(modes[0]),
            .i2c_info.i2c_bus = &gmsl2.bus[link],
        };
        const int lane_reg = (link ^ CROSSED) ? 0x48a : 0x44a;
        const int other_lane_reg = (link ^ CROSSED) ? 0x44a : 0x48a;
#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_CLK_OFF
        assert(!(tx[link][6] & 0x20));
#elif CONFIG_MPP_SENSOR_BRIDGE_GMSL2_REFGEN == 0
        assert((tx[link][6] & 0x20) && (tx[link][3] & 7) == 0 &&
               tx[link][0x3f0] == 0 && tx[link][0x570] == 0x0f);
#else
        assert(tx[link][6] & 0x20);
        assert(tx[link][0x3f0] == CONFIG_MPP_SENSOR_BRIDGE_GMSL2_REFGEN);
        assert(tx[link][0x570] == 0x0f);     /* Fastest MFP4 slew for RCLK */
#endif
        assert(tx[link][0x302] == 0x95);     /* CMU2 PFDDIV, mandatory */
        /* Rev C camera lane map and polarity. */
        assert(tx[link][0x332] == 0x40 && tx[link][0x333] == 0x0e);
        assert(tx[link][0x334] == 0x30 && tx[link][0x335] == 0x07);
        assert(tx[link][0x338] == 0x65);     /* HS settle 153 ns, rest kept */
        assert(tx[link][0x383] == (id == MAX96716A_ID ? 0x80 : 0));
        assert(mipi_rx_resets[link] == 1 && !(tx[link][0x330] & MAX96717_MIPI_RX0_RESET));
        if (id == MAX9296A_ID) {
            assert(tx[link][0x42] == (CAMERA_ALIAS + 2 * link) << 1);
            assert(tx[link][0x44] == (CAMERA_ALIAS + 2 * link + 1) << 1);
            assert(tx[link][0x5b] == 2 + link && tx[link][0xab] == 2 + link);
            assert(tx[link][0x112] == 0x08);
        } else {
            assert(tx[link][0x5b] == 2 && !tx[link][0xab]);
        }
        assert(sensor_bridge_set_mode(&dev, 40) == -EINVAL);
        assert(sensor_bridge_set_mode(&dev, 99) == -EINVAL);
        {
            int lanes = tx[link][0x331], out = rx[lane_reg];
            assert(sensor_bridge_set_mode(&dev, 70) == (id == MAX9296A_ID ? -ENOTSUP : 0));
            assert(!lock_depth);
            if (id == MAX9296A_ID)
                assert(tx[link][0x331] == lanes && rx[lane_reg] == out);
        }
        for (int i = 0; i < 3; ++i) {
            int other = tx[!link][0x331], other_lanes = rx[other_lane_reg];
            int lanes = modes[i].mipi_info.mipi_lanes;
            delay_ms = settles = 0;
            assert(!sensor_bridge_set_mode(&dev, modes[i].sensor_type));
            assert(!lock_depth && tx[!link][0x331] == other);
            assert(settles >= (id == MAX9296A_ID ? 2 : 1));
            assert(delay_ms == WRITE_DELAY_MS);
            assert(rx[other_lane_reg] == other_lanes);
            assert(tx[link][0x331] == (lanes - 1) * 16);
            assert(rx[lane_reg] == LANE_KEEP + (lanes - 1) * 64);
            if (id == MAX9296A_ID) {
                int dt = modes[i].mipi_info.data_type;
                assert(tx[link][0x318] == 0x40 + dt);
                assert(tx[link][0x319] == 0x12); /* MEM_DT_EN off */
                assert(tx[link][0x330] == (noncontinuous_clock[link] ? 0x40 : 0x00));
                assert(rx[link ? 0x48d : 0x44d] == ((SOURCE_VC << 6) | dt));
            }
        }
        fail_reg = 0x331;
        assert(sensor_bridge_set_mode(&dev, 10) == -EIO && !lock_depth);
        fail_reg = -1;

        /* Modes that cannot stream are refused before anything changes. */
        int rate_at = rate_reg[id == MAX9296A_ID ? 0 : link];
        uint8_t rate = rx[rate_at];
        assert(sensor_bridge_set_mode(&dev, 20) == 0);
        assert(sensor_bridge_set_mode(&dev, 50) == -ENOTSUP && !lock_depth);
        rx[rate_at] = (rate & ~RX_RATE_MASK) | RX_RATE_3G;
        assert(sensor_bridge_set_mode(&dev, 60) == -ENOTSUP);
        assert(tx[link][0x331] == 0x10 && rx[lane_reg] == (0x40 | LANE_KEEP));
        rx[rate_at] = (rate & ~RX_RATE_MASK) | RX_RATE_6G;
        assert(sensor_bridge_set_mode(&dev, 60) == 0);
        assert(tx[link][0x331] == 0x30 && rx[lane_reg] == (0xc0 | LANE_KEEP));
        rx[rate_at] = rate;

        /* A serializer that reset is reported, not programmed. */
        tx[link][DEV_ID] = 0;
        assert(sensor_bridge_set_mode(&dev, 10) == -EIO && !lock_depth);
        assert(tx[link][0x331] == 0x30);
        tx[link][DEV_ID] = MAX96717_ID;
        /* So is one that lost power and still answers (link A): PFDDIV
         * is back at its reset value. */
        assert(tx[link][0x302] == 0x95);
        tx[link][0x302] = 0x00;
        assert(sensor_bridge_set_mode(&dev, 10) == -EIO && !lock_depth);
        tx[link][0x302] = 0x95;
        assert(!sensor_bridge_set_mode(&dev, 10));

        /* MAX9296A: a link's pipe is on only while its sensor streams, and
         * the other link's pipe is left alone. */
        const uint8_t idle = rx[0x0002], own = 0x20 << link, both = 0x60;
        if (id == MAX9296A_ID) {
            assert(!(idle & 0xf0));
            assert(!sensor_bridge_set_stream(&dev, true) && rx[0x0002] == (idle | own));
            rx[0x0002] = idle | both;
            assert(!sensor_bridge_set_stream(&dev, false) &&
                   rx[0x0002] == (idle | (both & ~own)));
            assert(!sensor_bridge_set_stream(&dev, true) && rx[0x0002] == (idle | both));
            fail_reg = 0x0002;
            assert(sensor_bridge_set_stream(&dev, false) == -EIO);
            fail_reg = -1;
            rx[0x0002] = idle;
        } else {
            assert(!sensor_bridge_set_stream(&dev, true) && rx[0x0002] == idle);
            assert(!sensor_bridge_set_stream(&dev, false) && rx[0x0002] == idle);
        }
        assert(!lock_depth);
        unsigned active = gmsl2.active_links;
        gmsl2.active_links &= ~(1u << link);
        assert(sensor_bridge_set_stream(&dev, true) == -ENOLINK && rx[0x0002] == idle);
        gmsl2.active_links = active;
        const struct sensor_bridge_driver *bridge = dev.bridge;
        dev.bridge = NULL; /* A direct sensor. */
        assert(!sensor_bridge_set_stream(&dev, true));
        dev.bridge = bridge;
        gmsl2_status();
        assert(!lock_depth);
        struct rt_i2c_msg msg[] = { { 0x1a, 0 }, { 0x1a, RT_I2C_RD } };
        const int slot0 = CAMERA_ALIAS + 2 * link;
        expected_alias = id == MAX9296A_ID ? slot0 : 0x1a;
        delay_ms = settles = 0;
        selected_link = -1;
        assert(camera_xfer(&gmsl2.bus[link], msg, 2) == 2);
        assert(msg[0].addr == 0x1a && msg[1].addr == 0x1a);
        /* Settle after the link gate (MAX96716A) or the DST rewrite. */
        assert(delay_ms == (id == MAX9296A_ID ? WRITE_DELAY_MS : 0));
        assert(settles == (id == MAX9296A_ID && WRITE_DELAY_MS ? 0 : 1));
        delay_ms = 0;
        assert(camera_xfer(&gmsl2.bus[link], &msg[1], 1) == 1);
        fail_transfer = true;
        assert(!camera_xfer(&gmsl2.bus[link], msg, 1) && !lock_depth);
        fail_transfer = false;
        assert(delay_ms == 0);
        assert(camera_xfer(&gmsl2.bus[link], msg, 1) == 1);
        assert(delay_ms == WRITE_DELAY_MS);
        /* Aliases reach both cameras in pixel mode: no device may use one. */
        msg[0].addr = expected_alias = CAMERA_ALIAS + 3;
        assert(!camera_xfer(&gmsl2.bus[link], msg, 1) == (id == MAX9296A_ID));
        if (id == MAX9296A_ID) {
            assert(tx[link][0x43] == 0x34);
            msg[0].addr = 0x0c;
            assert(!camera_xfer(&gmsl2.bus[link], msg, 2));
            /* A focus motor takes the second slot; the sensor keeps its own. */
            fail_reg = 0x45;
            assert(!camera_xfer(&gmsl2.bus[link], msg, 1) && !lock_depth);
            fail_reg = -1;
            expected_alias = slot0 + 1;
            assert(camera_xfer(&gmsl2.bus[link], msg, 1) == 1);
            assert(tx[link][0x45] == 0x18 && msg[0].addr == 0x0c);
            assert(tx[link][0x43] == 0x34);
            delay_ms = settles = 0;
            msg[0].addr = 0x1a;
            expected_alias = slot0;
            assert(camera_xfer(&gmsl2.bus[link], msg, 1) == 1);
            assert(camera_xfer(&gmsl2.bus[link], msg, 1) == 1);
            assert(delay_ms == WRITE_DELAY_MS * 2 && !settles);
            /* A third device replaces the least recently used one. */
            msg[0].addr = 0x50;
            expected_alias = slot0 + 1;
            assert(camera_xfer(&gmsl2.bus[link], msg, 1) == 1);
            assert(tx[link][0x45] == 0xa0 && tx[link][0x43] == 0x34);
        }
    }
}

#ifndef GMSL2_FORWARDING
static void check_recovery(int lock_failures, int setup_failures, int join_failures)
{
    struct k_sensor_probe_cfg ports[] = {
        { 0, true, "i2c4", 0, -1 }, { 1, true, "i2c1", 1, -1 },
    };
    struct sensor_bridge_route routes[2];
    const sensor_probe_impl probes[] = { probe, NULL };
#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_LINK_B_FIRST
    const int a_port = 1, b_port = 0;
    const char *b_orig = "i2c4";
#else
    const int a_port = 0, b_port = 1;
    const char *b_orig = "i2c1";
#endif
    int attempts = 1 + lock_failures + setup_failures + join_failures;
    bool recovered = attempts <= MAX9296A_PROBE_ATTEMPTS;
    init_mock_hw(MAX9296A_ID, MAX96717F_ID, true);
    b_lock_failures = lock_failures;
    b_setup_failures = setup_failures;
    splitter_failures = join_failures;
    sensor_bridge_prepare(ports, 2, probes, routes);
    assert(b_probes == (recovered ? attempts : MAX9296A_PROBE_ATTEMPTS));
    assert(a_resets == RESET_PULSES && !routes[a_port].status);
    assert((rx[1] & RX_RATE_MASK) == INITIAL_RATE);
    assert(gmsl2.active_links == (recovered ? 3u : 1u));
    assert(rx[0x0f00] == gmsl2.active_links && rx[2] == 0x05);
    assert(routes[b_port].status == (recovered ? 0 : -ENOLINK));
    assert(!strcmp(ports[b_port].i2c_name, recovered ? "gmsl1" : b_orig));
}

static void check_max9296a_edge_cases(void)
{
    const sensor_probe_impl probes[] = { probe, NULL };

    /* Single link must not issue a redundant one-shot reset. */
    struct k_sensor_probe_cfg single[] = { { 0, true, "i2c4", 0, -1 } };
    struct sensor_bridge_route sroute[1];
    init_mock_hw(MAX9296A_ID, MAX96717F_ID, true);
    sensor_bridge_prepare(single, 1, probes, sroute);
    assert(!sroute[0].status && oneshots == 1);

    /* Video sync alone is not a lock: remote I2C would fail. */
    init_mock_hw(MAX9296A_ID, MAX96717F_ID, true);
    single[0] = (struct k_sensor_probe_cfg){ 0, true, "i2c4", 0, -1 };
    sync_only = true;
    sensor_bridge_prepare(single, 1, probes, sroute);
    assert(sroute[0].status == -ENOLINK && !gmsl2.active_links);

    /* F5: Splitter failure with CTRL3.LOCKED=0 must still fall back to
     * working link A without discarding it or pulsing camera A reset again. */
    struct k_sensor_probe_cfg dual[] = {
        { 0, true, "i2c4", 0, -1 }, { 1, true, "i2c1", 1, -1 },
    };
    struct sensor_bridge_route droutes[2];
#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_LINK_B_FIRST
    const int a_port = 1, b_port = 0;
#else
    const int a_port = 0, b_port = 1;
#endif
    init_mock_hw(MAX9296A_ID, MAX96717F_ID, true);
    splitter_failures = MAX9296A_PROBE_ATTEMPTS;
    splitter_zero_lock = true;
    sensor_bridge_prepare(dual, 2, probes, droutes);
    assert(a_resets == RESET_PULSES && gmsl2.active_links == 1u);
    assert(!droutes[a_port].status && droutes[b_port].status == -ENOLINK);

    /* Final fallback must verify lock so a lost link is not exposed. The
     * other camera also worked alone, so it is used if it still locks. */
    for (int b_ok = 0; b_ok < 2; ++b_ok) {
        dual[0] = (struct k_sensor_probe_cfg){ 0, true, "i2c4", 0, -1 };
        dual[1] = (struct k_sensor_probe_cfg){ 1, true, "i2c1", 1, -1 };
        init_mock_hw(MAX9296A_ID, MAX96717F_ID, true);
        splitter_failures = MAX9296A_PROBE_ATTEMPTS;
        fail_a_relock = true;
        fail_b_relock = !b_ok;
        sensor_bridge_prepare(dual, 2, probes, droutes);
        assert(gmsl2.active_links == (b_ok ? 2u : 0u));
        assert(droutes[a_port].status == -ENOLINK);
        assert(droutes[b_port].status == (b_ok ? 0 : -ENOLINK));
        if (b_ok) {
            assert(!strcmp(dual[b_port].i2c_name, "gmsl1"));
            assert(rx[0x0f00] == 2 && (rx[0x0010] & 3) == 2 && rx[2] == 0x05);
        }
    }

    /* F7: Late init failure must clear active_links so gmsl2_status does
     * not report unattached links as "serializer ok". */
    single[0] = (struct k_sensor_probe_cfg){ 0, true, "i2c4", 0, -1 };
    init_mock_hw(MAX9296A_ID, MAX96717F_ID, true);
    fail_reg = 0x046d; /* MIPI_TX45(1), after max9296a_discover succeeds */
    sensor_bridge_prepare(single, 1, probes, sroute);
    fail_reg = -1;
    assert(sroute[0].status == -EIO && !gmsl2.active_links && !gmsl2.pending_links);
    gmsl2_status();
    assert(!lock_depth);
}
#endif

#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_RATE_AUTO
static void check_rate_auto(int id)
{
    struct k_sensor_probe_cfg ports[] = { { 0, true, "i2c4", 0, -1 } };
    struct sensor_bridge_route routes[1];
    const sensor_probe_impl probes[] = { probe, NULL };
#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_LINK_B_FIRST
    const int link = 1;
#else
    const int link = 0;
#endif
    init_mock_hw(id, MAX96717_ID, true);
    require_6g[link] = true;
    sensor_bridge_prepare(ports, 1, probes, routes);
    assert(!routes[0].status);
    assert((rx[rate_reg[id == MAX9296A_ID ? 0 : link]] & RX_RATE_MASK) == RX_RATE_6G);

    /* A link that locks at neither rate is left at the configured one. */
    init_mock_hw(id, MAX96717_ID, true);
    ports[0] = (struct k_sensor_probe_cfg){ 0, true, "i2c4", 0, -1 };
    dead_link[link] = true;
    sensor_bridge_prepare(ports, 1, probes, routes);
    assert(routes[0].status == -ENOLINK && !gmsl2.active_links);
    assert((rx[rate_reg[id == MAX9296A_ID ? 0 : link]] & RX_RATE_MASK) == INITIAL_RATE);
}
#endif

/* A single MAX96716A link is configured alone (LINK_CFG = link), as in
 * Linux; reserved CTRL bits keep their values. */
static void check_max96716a_single_link(void)
{
    struct k_sensor_probe_cfg one[] = { { 0, true, "i2c4", 0, -1 } };
    struct sensor_bridge_route route[1];
    const sensor_probe_impl probes[] = { probe, NULL };
#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_LINK_B_FIRST
    const unsigned bit = 2;
#else
    const unsigned bit = 1;
#endif
    init_mock_hw(MAX96716A_ID, MAX96717_ID, true);
    sensor_bridge_prepare(one, 1, probes, route);
    assert(!route[0].status && gmsl2.active_links == bit);
    assert(oneshots == 1 && oneshots_b == 1);
    assert(rx[0x0010] == bit && rx[0x0f00] == bit && rx[0x0012] == 0x04);
}

#ifndef GMSL2_FORWARDING
/* Both ports selected, one camera fitted. With LINK_CFG 3 the MAX96716A
 * sends no CSI-2 packets from the locked link either (bench: OV5647 on
 * link A, link B empty), so the empty link must leave LINK_EN and LINK_CFG,
 * whichever of the two is attached first. */
static void check_max96716a_one_camera(int empty)
{
    struct k_sensor_probe_cfg ports[] = {
        { 0, true, "i2c4", 0, -1 }, { 1, true, "i2c1", 1, -1 },
    };
    struct sensor_bridge_route routes[2];
    const sensor_probe_impl probes[] = { probe, NULL };
#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_LINK_B_FIRST
    const int b_first = 1;
#else
    const int b_first = 0;
#endif
    const int camera = !empty;
    const unsigned bit = 1u << camera;
    init_mock_hw(MAX96716A_ID, MAX96717_ID, true);
    dead_link[empty] = true;
#ifdef SETUP_CAM_IO
    /* The receiver keeps its registers across a host reboot: transmitters
     * left on for a camera or a reset that is now gone must be cleared. */
    rx[GPIO_A(cam_mfp[LINK_PHY(0) - 1])] = 0x83;
    rx[0x5000 + GPIO_A(cam_mfp[LINK_PHY(1) - 1])] = 0x02;
#endif
    sensor_bridge_prepare(ports, 2, probes, routes);
#ifdef SETUP_CAM_IO
    check_cam_io(bit);
#endif
    /* Port i is CSI i; CSI0 takes link A unless LINK_B_FIRST. */
    assert(routes[empty ^ b_first].status == -ENOLINK);
    assert(!routes[camera ^ b_first].status && gmsl2.active_links == bit);
    assert((rx[0x0f00] & 3) == bit && (rx[0x0010] & 0x13) == bit && !(rx[0x0010] & 0x20));
    assert((rx[lock_reg[camera]] & LINK_LOCK) && (rx[0x0160] & 3) == bit);

    /* If dropping the empty link loses lock on the active camera, clear it. */
    ports[0] = (struct k_sensor_probe_cfg){ 0, true, "i2c4", 0, -1 };
    ports[1] = (struct k_sensor_probe_cfg){ 1, true, "i2c1", 1, -1 };
    init_mock_hw(MAX96716A_ID, MAX96717_ID, true);
    dead_link[empty] = true;
    drop_kills_other = true;
    sensor_bridge_prepare(ports, 2, probes, routes);
    assert(gmsl2.active_links == 0);
}
#endif

static void check_framework_errors(void)
{
    const sensor_probe_impl probes[] = { probe, NULL };

    /* Absent receiver (-ENODEV) falls back to direct probing. */
    struct k_sensor_probe_cfg one[] = { { 0, true, "i2c4", 0, -1 } };
    struct sensor_bridge_route route[1];
    init_mock_hw(MAX96716A_ID, MAX96717_ID, true);
    rx_present = false;
    sensor_bridge_prepare(one, 1, probes, route);
    assert(!route[0].driver && !route[0].status && !strcmp(one[0].i2c_name, "i2c4"));

    /* Selecting more than two CSI ports fails with -EINVAL. */
    struct k_sensor_probe_cfg three[] = {
        { 0, true, "i2c4", 0, -1 }, { 1, true, "i2c1", 1, -1 }, { 2, true, "i2c2", 2, -1 },
    };
    struct sensor_bridge_route routes3[3];
    init_mock_hw(MAX96716A_ID, MAX96717_ID, true);
    sensor_bridge_prepare(three, 3, probes, routes3);
    assert(routes3[0].status == -EINVAL && routes3[1].status == -EINVAL &&
           routes3[2].status == -EINVAL);

    /* F10: Wrong serializer ID propagates -ENODEV (not -1 / -EPERM). */
    one[0] = (struct k_sensor_probe_cfg){ 0, true, "i2c4", 0, -1 };
    init_mock_hw(MAX96716A_ID, 0x55, true);
    sensor_bridge_prepare(one, 1, probes, route);
    assert(route[0].status == -ENODEV);

    /* Detect error must clear receiver.i2c_bus. */
    one[0] = (struct k_sensor_probe_cfg){ 0, true, "i2c4", 0, -1 };
    init_mock_hw(MAX96716A_ID, MAX96717_ID, true);
    fail_reg = DEV_REV;
    sensor_bridge_prepare(one, 1, probes, route);
    fail_reg = -1;
    assert(route[0].status == -EIO && !gmsl2.rx.i2c_bus && !gmsl2.chip);

#if !defined(CONFIG_MPP_SENSOR_BRIDGE_GMSL2_CLK_OFF) && \
    CONFIG_MPP_SENSOR_BRIDGE_GMSL2_REFGEN != 0
    /* PLL timeout must propagate and leave RCLKEN off. */
    one[0] = (struct k_sensor_probe_cfg){ 0, true, "i2c4", 0, -1 };
    init_mock_hw(MAX96716A_ID, MAX96717_ID, true);
    pll_timeout = true;
    sensor_bridge_prepare(one, 1, probes, route);
    pll_timeout = false;
    assert(route[0].status == -ETIMEDOUT && !(tx[gmsl2.link_csi[0] == 0 ? 0 : 1][6] & 0x20));
#endif
}
#endif /* !TEST_ADDR_OVERLAP */

int main(void)
{
#ifdef TEST_ADDR_OVERLAP
    struct k_sensor_probe_cfg one[] = { { 0, true, "i2c4", 0, -1 } };
    struct sensor_bridge_route route[1];
    const sensor_probe_impl probes[] = { probe, NULL };
    init_mock_hw(MAX9296A_ID, MAX96717_ID, true);
    sensor_bridge_prepare(one, 1, probes, route);
    assert(route[0].status == -EINVAL && !gmsl2.rx.i2c_bus && !gmsl2.chip);
    puts("GMSL2 address-overlap test passed");
    return 0;
#else
    check_receiver(MAX9296A_ID);
    check_receiver(MAX96716A_ID);
#ifndef GMSL2_FORWARDING
    check_recovery(0, 0, 0);
    check_recovery(1, 0, 0);
    check_recovery(2, 0, 0);
    check_recovery(1, 1, 0);
    check_recovery(0, 0, 1);
    check_recovery(MAX9296A_PROBE_ATTEMPTS, 0, 0);
    check_recovery(0, 0, MAX9296A_PROBE_ATTEMPTS);
    check_max9296a_edge_cases();
#endif
    check_max96716a_single_link();
#ifndef GMSL2_FORWARDING
    check_max96716a_one_camera(0);
    check_max96716a_one_camera(1);
#endif
#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2_RATE_AUTO
    check_rate_auto(MAX9296A_ID);
    check_rate_auto(MAX96716A_ID);
#endif
    check_framework_errors();
    puts("GMSL2 register tests passed");
    return 0;
#endif
}
