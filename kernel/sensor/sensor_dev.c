/* Copyright (c) 2023, Canaan Bright Sight Co., Ltd
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 * 1. Redistributions of source code must retain the above copyright
 * notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 * notice, this list of conditions and the following disclaimer in the
 * documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND
 * CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
 * BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
 * NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "rtthread.h"
#include <string.h>
#ifdef RT_USING_POSIX
#include <dfs_posix.h>
#include <dfs_poll.h>
#include <posix_termios.h>
#endif

#include "sensor_dev.h"
#include "k_sensor_comm.h"

#include "k_autoconf_comm.h"
#ifdef CONFIG_MPP_ENABLE_SENSOR_BRIDGE
#include "sensor_bridge.h"
#endif

struct sensor_driver_dev g_sensor_drv[SENSOR_CSI_COUNT];

static sensor_probe_impl sensor_probes[] = {
#ifdef CONFIG_MPP_ENABLE_SENSOR_GC2093
    sensor_gc2093_probe,
#endif // CONFIG_MPP_ENABLE_SENSOR_GC2093
#ifdef CONFIG_MPP_ENABLE_SENSOR_OV5647
    sensor_ov5647_probe,
#endif // CONFIG_MPP_ENABLE_SENSOR_OV5647
#if defined (CONFIG_MPP_ENABLE_SENSOR_SC132GS)
    sensor_sc132gs_probe,
#endif // CONFIG_MPP_ENABLE_SENSOR_SC132GS
#if defined (CONFIG_MPP_ENABLE_SENSOR_OV9732)
    sensor_ov9732_probe,
#endif // CONFIG_MPP_ENABLE_SENSOR_OV9732
#if defined (CONFIG_MPP_ENABLE_SENSOR_OV9286)
    sensor_ov9286_probe,
#endif // CONFIG_MPP_ENABLE_SENSOR_OV9286
#if defined (CONFIG_MPP_ENABLE_SENSOR_SC130GS)
    sensor_sc130gs_probe,
#endif // CONFIG_MPP_ENABLE_SENSOR_SC130GS
#if defined (CONFIG_MPP_ENABLE_SENSOR_XS9950)
    sensor_xs9950_probe,
#endif // CONFIG_MPP_ENABLE_SENSOR_XS9950
#if defined (CONFIG_MPP_ENABLE_SENSOR_BF3238)
    sensor_bf3238_probe,
#endif // CONFIG_MPP_ENABLE_SENSOR_BF3238
#if defined (CONFIG_MPP_ENABLE_SENSOR_OV13850)
    sensor_ov13850_probe,
#endif // CONFIG_MPP_ENABLE_SENSOR_OV13850
#if defined (CONFIG_MPP_ENABLE_SENSOR_IMX675)
    sensor_imx675_probe,
#endif // CONFIG_MPP_ENABLE_SENSOR_IMX675
#if defined (CONFIG_MPP_ENABLE_SENSOR_IMX290)
    sensor_imx290_probe,
#endif // CONFIG_MPP_ENABLE_SENSOR_IMX290
#if defined (CONFIG_MPP_ENABLE_SENSOR_IMX415)
    sensor_imx415_probe, /* CSI0-only; I2C 0x37 (Waveshare), before IMX335(0x1A) */
#endif // CONFIG_MPP_ENABLE_SENSOR_IMX415
#if defined (CONFIG_MPP_ENABLE_SENSOR_IMX335)
    sensor_imx335_probe,
#endif // CONFIG_MPP_ENABLE_SENSOR_IMX335
    0, // end
};

static k_s32 sensor_dev_open(struct dfs_fd *file)
{
    struct rt_device *device;
	struct sensor_driver_dev *pdriver_dev;
	k_s32 ret = 0;

    //rt_kprintf("%s enter, device(%p)\n", __func__, file->fnode->data);

    device = file->fnode->data;
	if (device == NULL) {
		rt_kprintf("%s: device is null\n", __func__);
		return -ENOMEM;
	}
    pdriver_dev = (struct sensor_driver_dev *)device;

	//rt_kprintf("%s exit\n", __func__);

	return 0;
}

static k_s32 sensor_dev_close(struct dfs_fd *file)
{
    struct rt_device *device;
	struct sensor_driver_dev *pdriver_dev;
	k_s32 ret = 0;

    //rt_kprintf("%s enter, device(%p)\n", __func__, file->fnode->data);

    device = file->fnode->data;
	if (device == NULL) {
		rt_kprintf("%s: device is null\n", __func__);
		return -ENOMEM;
	}
    pdriver_dev = (struct sensor_driver_dev *)device;

	//rt_kprintf("%s exit\n", __func__);

	return 0;
}

static k_s32 sensor_dev_ioctl(struct dfs_fd *file, k_s32 cmd, void *args)
{
    struct rt_device *device;
	struct sensor_driver_dev *pdriver_dev;
	k_s32 ret = 0;

    device = file->fnode->data;
	if (device == NULL) {
		rt_kprintf("%s: device is null\n", __func__);
		return -ENOMEM;
	}

    pdriver_dev = (struct sensor_driver_dev *)device;

	rt_mutex_take(&pdriver_dev->sensor_mutex, RT_WAITING_FOREVER);
	ret = sensor_priv_ioctl(pdriver_dev, cmd, args);
    rt_mutex_release(&pdriver_dev->sensor_mutex);

    return ret;
}

static const struct dfs_file_ops sensor_dev_fops = {
    .open = sensor_dev_open,
    .close = sensor_dev_close,
    .ioctl = sensor_dev_ioctl,
};

k_s32 sensor_drv_dev_init(struct sensor_driver_dev *pdriver_dev)
{
    struct rt_device *device;
    char dev_name[32];
    k_s32 ret = 0;

    RT_ASSERT(pdriver_dev != NULL)

    device = &pdriver_dev->parent;
    rt_snprintf(dev_name, sizeof(dev_name), "sensor_%s", pdriver_dev->sensor_name);

    rt_mutex_init(&pdriver_dev->sensor_mutex, "sensor_mutex", RT_IPC_FLAG_PRIO);

    ret = rt_device_register(device, dev_name, RT_DEVICE_FLAG_RDWR);
    if (ret) {
        rt_kprintf("sensor device register fail\n");
        return ret;
    }

    device->fops = &sensor_dev_fops;
    device->user_data = pdriver_dev;

    // Set common function implementations
    pdriver_dev->sensor_func.sensor_get_exposure_time_range = sensor_get_exposure_time_range_common;
    pdriver_dev->sensor_func.sensor_get_gain_range = sensor_get_gain_range_common;

    return 0;
}

static void sensor_apply_ircut(struct sensor_driver_dev *dev,
    const struct k_sensor_probe_cfg *cfg)
{
    k_bool supported = K_FALSE;

    memset(&dev->ircut, 0, sizeof(dev->ircut));
    dev->ircut.type = cfg->ircut_type;
    dev->ircut_mode = K_IRCUT_MODE_COLOR;
    dev->sensor_func.sensor_ircut_set = NULL;
    dev->sensor_func.sensor_ircut_get = NULL;

    if (cfg->ircut_type == K_IRCUT_CTRL_LEVEL && cfg->ircut_gpio >= 0) {
        dev->ircut.level.gpio = cfg->ircut_gpio;
        dev->ircut.level.color_level = cfg->ircut_color_level;
        supported = K_TRUE;
    } else if (cfg->ircut_type == K_IRCUT_CTRL_PULSE &&
               cfg->ircut_open_gpio >= 0 && cfg->ircut_close_gpio >= 0) {
        dev->ircut.pulse.open_gpio = cfg->ircut_open_gpio;
        dev->ircut.pulse.close_gpio = cfg->ircut_close_gpio;
        dev->ircut.pulse.pulse_ms = cfg->ircut_pulse_ms;
        dev->ircut.pulse.idle_level = cfg->ircut_idle_level;
        supported = K_TRUE;
    }

    if (!supported)
        return;

    dev->ircut.isSupport = 1;
    dev->sensor_func.sensor_ircut_set = sensor_ircut_set_common;
    dev->sensor_func.sensor_ircut_get = sensor_ircut_get_common;
}

k_s32 sensor_device_init(void) {
  struct k_sensor_probe_cfg probe_cfg[] = {
#ifdef CONFIG_MPP_ENABLE_CSI_DEV_0
      {
          .csi_num = 0,
#ifdef CONFIG_MPP_CSI_DEV0_USE_BRIDGE
          .use_bridge = true,
#endif
          .i2c_name = CONFIG_MPP_CSI_DEV0_I2C_DEV,
          .pwd_gpio = CONFIG_MPP_CSI_DEV0_POWER,
          .reset_gpio = CONFIG_MPP_CSI_DEV0_RESET,
          .ircut_type = CONFIG_MPP_CSI_DEV0_IRCUT_TYPE,
          .ircut_gpio = CONFIG_MPP_CSI_DEV0_IRCUT_GPIO,
          .ircut_color_level = CONFIG_MPP_CSI_DEV0_IRCUT_COLOR_LEVEL,
          .ircut_open_gpio = CONFIG_MPP_CSI_DEV0_IRCUT_OPEN_GPIO,
          .ircut_close_gpio = CONFIG_MPP_CSI_DEV0_IRCUT_CLOSE_GPIO,
          .ircut_pulse_ms = CONFIG_MPP_CSI_DEV0_IRCUT_PULSE_MS,
          .ircut_idle_level = CONFIG_MPP_CSI_DEV0_IRCUT_IDLE_LEVEL,
      },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0
#ifdef CONFIG_MPP_ENABLE_CSI_DEV_1
      {
          .csi_num = 1,
#ifdef CONFIG_MPP_CSI_DEV1_USE_BRIDGE
          .use_bridge = true,
#endif
          .i2c_name = CONFIG_MPP_CSI_DEV1_I2C_DEV,
          .pwd_gpio = CONFIG_MPP_CSI_DEV1_POWER,
          .reset_gpio = CONFIG_MPP_CSI_DEV1_RESET,
          .ircut_type = CONFIG_MPP_CSI_DEV1_IRCUT_TYPE,
          .ircut_gpio = CONFIG_MPP_CSI_DEV1_IRCUT_GPIO,
          .ircut_color_level = CONFIG_MPP_CSI_DEV1_IRCUT_COLOR_LEVEL,
          .ircut_open_gpio = CONFIG_MPP_CSI_DEV1_IRCUT_OPEN_GPIO,
          .ircut_close_gpio = CONFIG_MPP_CSI_DEV1_IRCUT_CLOSE_GPIO,
          .ircut_pulse_ms = CONFIG_MPP_CSI_DEV1_IRCUT_PULSE_MS,
          .ircut_idle_level = CONFIG_MPP_CSI_DEV1_IRCUT_IDLE_LEVEL,
      },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1
#ifdef CONFIG_MPP_ENABLE_CSI_DEV_2
      {
          .csi_num = 2,
#ifdef CONFIG_MPP_CSI_DEV2_USE_BRIDGE
          .use_bridge = true,
#endif
          .i2c_name = CONFIG_MPP_CSI_DEV2_I2C_DEV,
          .pwd_gpio = CONFIG_MPP_CSI_DEV2_POWER,
          .reset_gpio = CONFIG_MPP_CSI_DEV2_RESET,
          .ircut_type = CONFIG_MPP_CSI_DEV2_IRCUT_TYPE,
          .ircut_gpio = CONFIG_MPP_CSI_DEV2_IRCUT_GPIO,
          .ircut_color_level = CONFIG_MPP_CSI_DEV2_IRCUT_COLOR_LEVEL,
          .ircut_open_gpio = CONFIG_MPP_CSI_DEV2_IRCUT_OPEN_GPIO,
          .ircut_close_gpio = CONFIG_MPP_CSI_DEV2_IRCUT_CLOSE_GPIO,
          .ircut_pulse_ms = CONFIG_MPP_CSI_DEV2_IRCUT_PULSE_MS,
          .ircut_idle_level = CONFIG_MPP_CSI_DEV2_IRCUT_IDLE_LEVEL,
      },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2

    // MAX 3 configure, because we just have 3 csi device
  };

  memset(&g_sensor_drv[0], 0, sizeof(g_sensor_drv));

  const size_t count = sizeof(probe_cfg) / sizeof(probe_cfg[0]);
  if (!count) {
    rt_kprintf("not enable any CSI device.\n");
    return 0;
  }

#ifdef CONFIG_MPP_ENABLE_SENSOR_BRIDGE
  struct sensor_bridge_route routes[SENSOR_CSI_COUNT];
  sensor_bridge_prepare(probe_cfg, count, sensor_probes, routes);
#endif

  for (size_t i = 0; i < count; i++) {
    struct k_sensor_probe_cfg *cfg = &probe_cfg[i];
#ifdef CONFIG_MPP_ENABLE_SENSOR_BRIDGE
    if (routes[i].status)
        continue;
#endif

    struct sensor_driver_dev *dev = &g_sensor_drv[cfg->csi_num];

    for (int j = 0; sensor_probes[j]; j++) {
#ifdef CONFIG_MPP_ENABLE_SENSOR_BRIDGE
        if (!sensor_bridge_allows(routes[i].driver, sensor_probes[j]))
            continue;
#endif
        dev->again_hw_max = 0;      /* do not keep it from a driver that failed to probe */
        if (sensor_probes[j](cfg, dev) == 0) {
#ifdef CONFIG_MPP_ENABLE_SENSOR_BRIDGE
            dev->bridge = routes[i].driver;
#endif
            sensor_drv_dev_init(dev);
            sensor_apply_ircut(dev, cfg);
            rt_kprintf("find sensor(%s) on csi%d\n", dev->sensor_name, cfg->csi_num);
            break;
        }
    }

    if(NULL == dev->sensor_func.sensor_init) {
        rt_kprintf("Can't find sensor on csi%d\n", cfg->csi_num);
    }
  }

  return 0;
}

/* sensor type helper */
#if !defined (CONFIG_SDK_ENABLE_CANMV)

#define SENSOR_TYPE_NAME(x) { .type = x, .name = #x }

struct sensor_type_name {
    k_vicap_sensor_type type;
    const char *name;
};

static const struct sensor_type_name sth_table[] = {
#if defined (CONFIG_MPP_ENABLE_SENSOR_IMX335)
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    SENSOR_TYPE_NAME(IMX335_MIPI_CSI0_2LANE_1920X1080_30FPS_12BIT_LINEAR),
    SENSOR_TYPE_NAME(IMX335_MIPI_CSI0_2LANE_2592X1944_30FPS_12BIT_LINEAR),
#if defined (CONFIG_MPP_SENSOR_IMX335_ENABLE_4LANE_CONFIGURE)
    SENSOR_TYPE_NAME(IMX335_MIPI_CSI0_4LANE_2592X1944_30FPS_12BIT_LINEAR),
    SENSOR_TYPE_NAME(IMX335_MIPI_CSI0_4LANE_2592X1944_25FPS_10BIT_2DOL),
    SENSOR_TYPE_NAME(IMX335_MIPI_CSI0_4LANE_2592X1944_7P5FPS_10BIT_3DOL),
#endif // CONFIG_MPP_SENSOR_IMX335_ENABLE_4LANE_CONFIGURE
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    SENSOR_TYPE_NAME(IMX335_MIPI_CSI1_2LANE_1920X1080_30FPS_12BIT_LINEAR),
    SENSOR_TYPE_NAME(IMX335_MIPI_CSI1_2LANE_2592X1944_30FPS_12BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    SENSOR_TYPE_NAME(IMX335_MIPI_CSI2_2LANE_1920X1080_30FPS_12BIT_LINEAR),
    SENSOR_TYPE_NAME(IMX335_MIPI_CSI2_2LANE_2592X1944_30FPS_12BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2
#endif // CONFIG_MPP_ENABLE_SENSOR_IMX335

#if defined (CONFIG_MPP_ENABLE_SENSOR_OV5647)
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    SENSOR_TYPE_NAME(OV5647_MIPI_CSI0_2592x1944_15FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(OV5647_MIPI_CSI0_1920X1080_30FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(OV5647_MIPI_CSI0_1280X960_45FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(OV5647_MIPI_CSI0_1280X720_60FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(OV5647_MIPI_CSI0_640x480_90FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(OV5647_MIPI_CSI0_640x480_60FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    SENSOR_TYPE_NAME(OV5647_MIPI_CSI1_2592x1944_15FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(OV5647_MIPI_CSI1_1920X1080_30FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(OV5647_MIPI_CSI1_1280X960_45FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(OV5647_MIPI_CSI1_1280X720_60FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(OV5647_MIPI_CSI1_640x480_90FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(OV5647_MIPI_CSI1_640x480_60FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    SENSOR_TYPE_NAME(OV5647_MIPI_CSI2_2592x1944_15FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(OV5647_MIPI_CSI2_1920X1080_30FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(OV5647_MIPI_CSI2_1280X960_45FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(OV5647_MIPI_CSI2_1280X720_60FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(OV5647_MIPI_CSI2_640x480_90FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(OV5647_MIPI_CSI2_640x480_60FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2
#endif // CONFIG_MPP_ENABLE_SENSOR_OV5647

#if defined (CONFIG_MPP_ENABLE_SENSOR_GC2093)
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    SENSOR_TYPE_NAME(GC2093_MIPI_CSI0_1920X1080_30FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(GC2093_MIPI_CSI0_1920X1080_60FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(GC2093_MIPI_CSI0_1280X960_90FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(GC2093_MIPI_CSI0_1280X720_90FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    SENSOR_TYPE_NAME(GC2093_MIPI_CSI1_1920X1080_30FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(GC2093_MIPI_CSI1_1920X1080_60FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(GC2093_MIPI_CSI1_1280X960_90FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(GC2093_MIPI_CSI1_1280X720_90FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    SENSOR_TYPE_NAME(GC2093_MIPI_CSI2_1920X1080_30FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(GC2093_MIPI_CSI2_1920X1080_60FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(GC2093_MIPI_CSI2_1280X960_90FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(GC2093_MIPI_CSI2_1280X720_90FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2
#endif // CONFIG_MPP_ENABLE_SENSOR_GC2093

#if defined(CONFIG_MPP_ENABLE_SENSOR_SC132GS)
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    SENSOR_TYPE_NAME(SC132GS_MIPI_CSI0_1080X1280_120FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(SC132GS_MIPI_CSI0_640X480_240FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    SENSOR_TYPE_NAME(SC132GS_MIPI_CSI1_1080X1280_120FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(SC132GS_MIPI_CSI1_640X480_240FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    SENSOR_TYPE_NAME(SC132GS_MIPI_CSI2_1080X1280_120FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(SC132GS_MIPI_CSI2_640X480_240FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2
#endif // CONFIG_MPP_ENABLE_SENSOR_SC132GS

#if defined (CONFIG_MPP_ENABLE_SENSOR_OV9732)
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    SENSOR_TYPE_NAME(OV9732_MIPI_CSI0_1LANE_1280X720_30FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    SENSOR_TYPE_NAME(OV9732_MIPI_CSI1_1LANE_1280X720_30FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    SENSOR_TYPE_NAME(OV9732_MIPI_CSI2_1LANE_1280X720_30FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2
#endif // CONFIG_MPP_ENABLE_SENSOR_OV9732

#if defined (CONFIG_MPP_ENABLE_SENSOR_OV9286)
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    SENSOR_TYPE_NAME(OV9286_MIPI_CSI0_2LANE_1280X720_30FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(OV9286_MIPI_CSI0_2LANE_1280X720_60FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    SENSOR_TYPE_NAME(OV9286_MIPI_CSI1_2LANE_1280X720_30FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(OV9286_MIPI_CSI1_2LANE_1280X720_60FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    SENSOR_TYPE_NAME(OV9286_MIPI_CSI2_2LANE_1280X720_30FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(OV9286_MIPI_CSI2_2LANE_1280X720_60FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2
#endif // CONFIG_MPP_ENABLE_SENSOR_OV9286

#if defined(CONFIG_MPP_ENABLE_SENSOR_SC130GS)
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    SENSOR_TYPE_NAME(SC130GS_MIPI_CSI0_2LANE_1280X1024_90FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    SENSOR_TYPE_NAME(SC130GS_MIPI_CSI1_2LANE_1280X1024_90FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    SENSOR_TYPE_NAME(SC130GS_MIPI_CSI2_2LANE_1280X1024_90FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2
#endif // CONFIG_MPP_ENABLE_SENSOR_SC130GS

#if defined (CONFIG_MPP_ENABLE_SENSOR_XS9950)
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    SENSOR_TYPE_NAME(XS9950_MIPI_CSI0_1280X720_25FPS_YUV422),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    SENSOR_TYPE_NAME(XS9950_MIPI_CSI1_1280X720_25FPS_YUV422),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    SENSOR_TYPE_NAME(XS9950_MIPI_CSI2_1280X720_25FPS_YUV422),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2
#endif // CONFIG_MPP_ENABLE_SENSOR_XS9950

#if defined (CONFIG_MPP_ENABLE_SENSOR_IMX675)
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    SENSOR_TYPE_NAME(IMX675_MIPI_CSI0_2LANE_RAW10_2592X1944_30FPS_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    SENSOR_TYPE_NAME(IMX675_MIPI_CSI1_2LANE_RAW10_2592X1944_30FPS_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    SENSOR_TYPE_NAME(IMX675_MIPI_CSI2_2LANE_RAW10_2592X1944_30FPS_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2
#endif // CONFIG_MPP_ENABLE_SENSOR_IMX675

#if defined(CONFIG_MPP_ENABLE_SENSOR_IMX290)
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    SENSOR_TYPE_NAME(IMX290_MIPI_CSI0_2LANE_1920X1080_30FPS_12BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    SENSOR_TYPE_NAME(IMX290_MIPI_CSI1_2LANE_1920X1080_30FPS_12BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    SENSOR_TYPE_NAME(IMX290_MIPI_CSI2_2LANE_1920X1080_30FPS_12BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2
#endif // CONFIG_MPP_ENABLE_SENSOR_IMX290

#if defined (CONFIG_MPP_ENABLE_SENSOR_BF3238)
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    SENSOR_TYPE_NAME(BF3238_MIPI_CSI0_1920X1080_30FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(BF3238_MIPI_CSI0_1280X960_30FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    SENSOR_TYPE_NAME(BF3238_MIPI_CSI1_1920X1080_30FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(BF3238_MIPI_CSI1_1280X960_30FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    SENSOR_TYPE_NAME(BF3238_MIPI_CSI2_1920X1080_30FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(BF3238_MIPI_CSI2_1280X960_30FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2
#endif // CONFIG_MPP_ENABLE_SENSOR_BF3238

#if defined (CONFIG_MPP_ENABLE_SENSOR_OV13850)
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    SENSOR_TYPE_NAME(OV13850_MIPI_CSI0_3840x2160_7FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    SENSOR_TYPE_NAME(OV13850_MIPI_CSI1_3840x2160_7FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    SENSOR_TYPE_NAME(OV13850_MIPI_CSI2_3840x2160_7FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2

/* Appended at CSI0 block end so toggling 4LANE does not shift CSI1/CSI2 values */
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
#if defined (CONFIG_MPP_SENSOR_OV13850_ENABLE_4LANE_CONFIGURE)
    SENSOR_TYPE_NAME(OV13850_MIPI_CSI0_4LANE_3840X2160_27FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(OV13850_MIPI_CSI0_4LANE_1920X1080_30FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(OV13850_MIPI_CSI0_4LANE_1920X1080_60FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(OV13850_MIPI_CSI0_4LANE_2112X1568_30FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(OV13850_MIPI_CSI0_4LANE_2112X1568_60FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_SENSOR_OV13850_ENABLE_4LANE_CONFIGURE
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0
#endif // CONFIG_MPP_ENABLE_SENSOR_OV13850

#if defined (CONFIG_MPP_ENABLE_SENSOR_IMX415)
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    SENSOR_TYPE_NAME(IMX415_MIPI_CSI0_2LANE_3840X2160_15FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(IMX415_MIPI_CSI0_2LANE_3840X2160_25FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(IMX415_MIPI_CSI0_2LANE_3840X2160_30FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(IMX415_MIPI_CSI0_2LANE_1920X1080_30FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(IMX415_MIPI_CSI0_2LANE_1280X720_30FPS_10BIT_LINEAR),
#if defined (CONFIG_MPP_SENSOR_IMX415_ENABLE_4LANE_CONFIGURE)
    SENSOR_TYPE_NAME(IMX415_MIPI_CSI0_4LANE_3840X2160_30FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_SENSOR_IMX415_ENABLE_4LANE_CONFIGURE
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    SENSOR_TYPE_NAME(IMX415_MIPI_CSI1_2LANE_3840X2160_15FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(IMX415_MIPI_CSI1_2LANE_3840X2160_25FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(IMX415_MIPI_CSI1_2LANE_3840X2160_30FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(IMX415_MIPI_CSI1_2LANE_1920X1080_30FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(IMX415_MIPI_CSI1_2LANE_1280X720_30FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    SENSOR_TYPE_NAME(IMX415_MIPI_CSI2_2LANE_3840X2160_15FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(IMX415_MIPI_CSI2_2LANE_3840X2160_25FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(IMX415_MIPI_CSI2_2LANE_3840X2160_30FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(IMX415_MIPI_CSI2_2LANE_1920X1080_30FPS_10BIT_LINEAR),
    SENSOR_TYPE_NAME(IMX415_MIPI_CSI2_2LANE_1280X720_30FPS_10BIT_LINEAR),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    SENSOR_TYPE_NAME(IMX415_MIPI_CSI0_2LANE_1920X1080_30FPS_12BIT_HDR2),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    SENSOR_TYPE_NAME(IMX415_MIPI_CSI1_2LANE_1920X1080_30FPS_12BIT_HDR2),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    SENSOR_TYPE_NAME(IMX415_MIPI_CSI2_2LANE_1920X1080_30FPS_12BIT_HDR2),
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2
#endif // CONFIG_MPP_ENABLE_SENSOR_IMX415
    /* last type set to U32 MAX */
    {__UINT32_MAX__, "UNKNOWN"},
};

static const char *sensor_type_name(k_vicap_sensor_type type)
{
    for (size_t i = 0; i < sizeof(sth_table) / sizeof(sth_table[0]); i++) {
        if (sth_table[i].type == type) {
            return sth_table[i].name;
        }
    }

    return "UNKNOWN";
}

static void sensor_mode_fps_text(const k_sensor_mode *mode, char *buf, size_t len)
{
    /* Mode tables store milli-FPS. 7500 is 7.5, 30000 is 30. */
    k_u32 fps = mode->fps;

    if (fps >= 1000 && (fps % 1000) != 0)
        rt_snprintf(buf, len, "%u.%u", fps / 1000, (fps % 1000) / 100);
    else if (fps >= 1000)
        rt_snprintf(buf, len, "%u", fps / 1000);
    else
        rt_snprintf(buf, len, "%u", fps);
}

static int sensor_mode_type_seen(const struct sensor_driver_dev *dev,
                                 k_u32 mode_index,
                                 k_vicap_sensor_type type)
{
    for (k_u32 i = 0; i < mode_index; i++) {
        if (dev->sensor_mode_list[i].sensor_type == type) {
            return 1;
        }
    }

    return 0;
}

static const k_sensor_mode *find_detected_sensor_mode(k_vicap_sensor_type type,
                                                      k_u32 *csi_num)
{
    for (k_u32 csi = 0; csi < 3; csi++) {
        const struct sensor_driver_dev *dev = &g_sensor_drv[csi];

        if ((dev->sensor_func.sensor_init == NULL) ||
            (dev->sensor_mode_list == NULL)) {
            continue;
        }

        for (k_u32 i = 0; i < dev->mode_count; i++) {
            if (dev->sensor_mode_list[i].sensor_type == type) {
                if (csi_num != NULL) {
                    *csi_num = csi;
                }
                return &dev->sensor_mode_list[i];
            }
        }
    }

    return NULL;
}

static void list_sensor(k_s32 argc, char** argv)
{
    (void)argc;
    (void)argv;

    rt_kprintf("Detected Sensor Drivers:\n");

    for (k_u32 csi = 0; csi < 3; csi++) {
        const struct sensor_driver_dev *dev = &g_sensor_drv[csi];

        if (dev->sensor_func.sensor_init == NULL) {
            rt_kprintf("CSI%u: no sensor driver detected\n", csi);
            continue;
        }

        if ((dev->sensor_mode_list == NULL) || (dev->mode_count == 0)) {
            rt_kprintf("CSI%u: %s (driver detected, no mode list)\n",
                       csi, dev->sensor_name);
            continue;
        }

        rt_kprintf("CSI%u: %s (%u supported modes)\n",
                   csi, dev->sensor_name, dev->mode_count);
        rt_kprintf("  Sensor Type List:\n");

        for (k_u32 i = 0; i < dev->mode_count; i++) {
            const k_sensor_mode *mode = &dev->sensor_mode_list[i];

            if (sensor_mode_type_seen(dev, i, mode->sensor_type)) {
                continue;
            }

            char fps_text[8];

            sensor_mode_fps_text(mode, fps_text, sizeof(fps_text));
            rt_kprintf("    %17d -> %s (%ux%u@%s, %u lanes)\n",
                       mode->sensor_type,
                       sensor_type_name(mode->sensor_type),
                       mode->size.width,
                       mode->size.height,
                       fps_text,
                       mode->mipi_info.mipi_lanes);
        }
    }

    rt_kprintf("\nAll Configured Sensor Types:\n");
    rt_kprintf("  [SUPPORTED] means the mode is present in a detected driver;\n");
    rt_kprintf("  [NOT DETECTED] means it is configured but not detected on this board.\n");

    for (size_t i = 0; i < sizeof(sth_table) / sizeof(sth_table[0]); i++) {
        k_u32 csi;
        const k_sensor_mode *mode;

        if (sth_table[i].type == __UINT32_MAX__) {
            continue;
        }

        mode = find_detected_sensor_mode(sth_table[i].type, &csi);
        if (mode != NULL) {
            char fps_text[8];

            sensor_mode_fps_text(mode, fps_text, sizeof(fps_text));
            rt_kprintf("  [SUPPORTED]    CSI%u %17d -> %s (%ux%u@%s, %u lanes)\n",
                       csi,
                       sth_table[i].type,
                       sth_table[i].name,
                       mode->size.width,
                       mode->size.height,
                       fps_text,
                       mode->mipi_info.mipi_lanes);
        } else {
            rt_kprintf("  [NOT DETECTED] %17d -> %s\n",
                       sth_table[i].type,
                       sth_table[i].name);
        }
    }

    return;
}

MSH_CMD_EXPORT(list_sensor, list sensor type)

#endif
