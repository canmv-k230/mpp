#ifndef SENSOR_BRIDGE_H
#define SENSOR_BRIDGE_H

#include "sensor_dev.h"

/* One instance per physical bridge. detect() runs once with all the
 * requested ports, indexed by CSI number. Only -ENODEV permits fallback.
 * After identification any failure reserves the ports, including links
 * without a camera: probing the physical bus can broadcast to both links. */
struct sensor_bridge_driver {
    const char *name;
    unsigned int csi_mask; /* Ports supported by the hardware. */
    /* K230 PHY band (k_vicap_mipi_phy_freq) of the bridge's CSI-2 output.
     * VICAP receives bridged ports at this band, not the sensor's. */
    k_u8 phy_freq;
    int (*detect)(const struct k_sensor_probe_cfg *const ports[], unsigned int mask);
    int (*init)(unsigned int mask); /* Optional shared setup. */
    int (*attach)(struct k_sensor_probe_cfg *port);
    bool (*supports)(sensor_probe_impl sensor); /* Optional backend restriction. */
    int (*set_mode)(struct rt_i2c_bus_device *bus, const k_sensor_mode *mode);
    /* Optional. Called before the sensor starts streaming and after it stops. */
    int (*set_stream)(struct rt_i2c_bus_device *bus, bool enable);
};

struct sensor_bridge_route {
    const struct sensor_bridge_driver *driver; /* NULL for a direct sensor. */
    int status;
};

void sensor_bridge_prepare(struct k_sensor_probe_cfg *ports, size_t count,
                           const sensor_probe_impl *sensors,
                           struct sensor_bridge_route *routes);
bool sensor_bridge_allows(const struct sensor_bridge_driver *driver,
                          sensor_probe_impl probe);
int sensor_bridge_set_mode(struct sensor_driver_dev *dev, k_vicap_sensor_type type);
int sensor_bridge_set_stream(struct sensor_driver_dev *dev, bool enable);

#endif
