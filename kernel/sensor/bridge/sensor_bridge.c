#include "sensor_bridge.h"
#include "k_autoconf_comm.h"

#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2
extern const struct sensor_bridge_driver gmsl2_bridge;
#endif

static const struct sensor_bridge_driver *const drivers[] = {
#ifdef CONFIG_MPP_SENSOR_BRIDGE_GMSL2
    &gmsl2_bridge,
#endif
    NULL,
};

bool sensor_bridge_allows(const struct sensor_bridge_driver *driver,
                          sensor_probe_impl probe)
{
    return !driver || !driver->supports || driver->supports(probe);
}

static bool has_sensor(const struct sensor_bridge_driver *driver,
                       const sensor_probe_impl *sensors)
{
    for (; *sensors; ++sensors) {
        if (sensor_bridge_allows(driver, *sensors))
            return true;
    }
    return false;
}

int sensor_bridge_set_mode(struct sensor_driver_dev *dev, k_vicap_sensor_type type)
{
    if (!dev->bridge || !dev->bridge->set_mode)
        return 0;

    /* Only the sensor type comes from userspace. Use the driver's actual
     * lane count and packet type, not the caller's copy of the mode. */
    for (k_u32 i = 0; i < dev->mode_count; ++i) {
        const k_sensor_mode *mode = &dev->sensor_mode_list[i];
        if (mode->sensor_type == type)
            return dev->bridge->set_mode(dev->i2c_info.i2c_bus, mode);
    }
    return -EINVAL;
}

int sensor_bridge_set_stream(struct sensor_driver_dev *dev, bool enable)
{
    if (!dev->bridge || !dev->bridge->set_stream)
        return 0;
    return dev->bridge->set_stream(dev->i2c_info.i2c_bus, enable);
}

void sensor_bridge_prepare(struct k_sensor_probe_cfg *ports, size_t count,
                           const sensor_probe_impl *sensors,
                           struct sensor_bridge_route *routes)
{
    const struct k_sensor_probe_cfg *by_csi[SENSOR_CSI_COUNT] = { NULL };
    unsigned int available = 0;

    for (size_t i = 0; i < count; ++i) {
        unsigned int csi = ports[i].csi_num;
        routes[i] = (struct sensor_bridge_route){0};
        if (csi >= SENSOR_CSI_COUNT) {
            routes[i].status = -EINVAL;
            continue;
        }
        if (!ports[i].use_bridge)
            continue;
        by_csi[csi] = &ports[i];
        available |= 1u << csi;
    }

    for (size_t d = 0; drivers[d] && available; ++d) {
        const struct sensor_bridge_driver *driver = drivers[d];
        unsigned int mask = available & driver->csi_mask;
        if (!mask)
            continue;

        int ret = driver->detect(by_csi, mask);
        if (ret == -ENODEV)
            continue;

        /* A recognized bridge owns its ports even if setup fails. */
        available &= ~mask;
        if (!ret && !has_sensor(driver, sensors))
            ret = -ENOTSUP;
        if (!ret && driver->init)
            ret = driver->init(mask);

        for (size_t i = 0; i < count; ++i) {
            if (routes[i].status || !(mask & (1u << ports[i].csi_num)))
                continue;

            routes[i].driver = driver;
            routes[i].status = ret ? ret : driver->attach(&ports[i]);
            if (routes[i].status)
                rt_kprintf("%s: CSI%d unavailable (%d)\n", driver->name,
                           ports[i].csi_num, routes[i].status);
        }
    }
}
