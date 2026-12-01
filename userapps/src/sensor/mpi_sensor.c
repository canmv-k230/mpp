#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>


#include "k_errno.h"
#include "k_sensor_comm.h"
#include "k_vicap_comm.h"
#include "k_sensor_ioctl.h"

#include "mpi_vicap_api.h"


#define pr_debug(...) //printf(__VA_ARGS__)
#define pr_info(...) //printf(__VA_ARGS__)
#define pr_warn(...) //printf(__VA_ARGS__)
#define pr_err(...)  printf(__VA_ARGS__)

static const k_vicap_sensor_info sensor_info_list[] = {
#if defined (CONFIG_MPP_ENABLE_SENSOR_IMX335)
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    {
        "imx335_csi0",
        "imx335-1920x1080",
        1920,
        1080,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW12,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX335_MIPI_CSI0_2LANE_1920X1080_30FPS_12BIT_LINEAR
    },
    {
        "imx335_csi0",
        "imx335-2592x1944",
        2592,
        1944,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW12,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX335_MIPI_CSI0_2LANE_2592X1944_30FPS_12BIT_LINEAR
    },
#if defined(CONFIG_MPP_SENSOR_IMX335_ENABLE_4LANE_CONFIGURE)
    {
        "imx335_csi0",
        "imx335-2592x1944",
        2592,
        1944,
        VICAP_CSI0,
        VICAP_MIPI_4LANE,
        VICAP_SOURCE_CSI0,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW12,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX335_MIPI_CSI0_4LANE_2592X1944_30FPS_12BIT_LINEAR,
    },
    {
        "imx335_csi0",
        "imx335-2592x1944",
        2592,
        1944,
        VICAP_CSI0,
        VICAP_MIPI_4LANE,
        VICAP_SOURCE_CSI0,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_VCID_HDR_2FRAME,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        25,
        IMX335_MIPI_CSI0_4LANE_2592X1944_25FPS_10BIT_2DOL,
    },
    {
        "imx335_csi0",
        "imx335-2592x1944",
        2592,
        1944,
        VICAP_CSI0,
        VICAP_MIPI_4LANE,
        VICAP_SOURCE_CSI0,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_VCID_HDR_3FRAME,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        7,
        IMX335_MIPI_CSI0_4LANE_2592X1944_7P5FPS_10BIT_3DOL,
    },
#endif // CONFIG_MPP_SENSOR_IMX335_ENABLE_4LANE_CONFIGURE
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    {
        "imx335_csi1",
        "imx335-1920x1080",
        1920,
        1080,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW12,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX335_MIPI_CSI1_2LANE_1920X1080_30FPS_12BIT_LINEAR
    },
    {
        "imx335_csi1",
        "imx335-2592x1944",
        2592,
        1944,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW12,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX335_MIPI_CSI1_2LANE_2592X1944_30FPS_12BIT_LINEAR
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    {
        "imx335_csi2",
        "imx335-1920x1080",
        1920,
        1080,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW12,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX335_MIPI_CSI2_2LANE_1920X1080_30FPS_12BIT_LINEAR
    },
    {
        "imx335_csi2",
        "imx335-2592x1944",
        2592,
        1944,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW12,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX335_MIPI_CSI2_2LANE_2592X1944_30FPS_12BIT_LINEAR
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2
#endif // CONFIG_MPP_ENABLE_SENSOR_IMX335

#if defined (CONFIG_MPP_ENABLE_SENSOR_OV5647)
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    {
        "ov5647_csi0",
        "ov5647-2592x1944",
        2592,
        1944,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_TRUE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        15,
        OV5647_MIPI_CSI0_2592x1944_15FPS_10BIT_LINEAR,
    },
    {
        "ov5647_csi0",
        "ov5647-1920x1080",
        1920,
        1080,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_TRUE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        OV5647_MIPI_CSI0_1920X1080_30FPS_10BIT_LINEAR,
    },
    {
        "ov5647_csi0",
        "ov5647-1280x960",
        1280,
        960,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_TRUE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        45,
        OV5647_MIPI_CSI0_1280X960_45FPS_10BIT_LINEAR,
    },
    {
        "ov5647_csi0",
        "ov5647-1280x720",
        1280,
        720,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_TRUE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        60,
        OV5647_MIPI_CSI0_1280X720_60FPS_10BIT_LINEAR,
    },
    {
        "ov5647_csi0",
        "ov5647-640x480",
        640,
        480,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_TRUE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        90,
        OV5647_MIPI_CSI0_640x480_90FPS_10BIT_LINEAR,
    },
    {
        "ov5647_csi0",
        "ov5647-640x480",
        640,
        480,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_TRUE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        60,
        OV5647_MIPI_CSI0_640x480_60FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    {
        "ov5647_csi1",
        "ov5647-2592x1944",
        2592,
        1944,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_TRUE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        15,
        OV5647_MIPI_CSI1_2592x1944_15FPS_10BIT_LINEAR,
    },
    {
        "ov5647_csi1",
        "ov5647-1920x1080",
        1920,
        1080,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_TRUE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        OV5647_MIPI_CSI1_1920X1080_30FPS_10BIT_LINEAR,
    },
    {
        "ov5647_csi1",
        "ov5647-1280x960",
        1280,
        960,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_TRUE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        45,
        OV5647_MIPI_CSI1_1280X960_45FPS_10BIT_LINEAR,
    },
    {
        "ov5647_csi1",
        "ov5647-1280x720",
        1280,
        720,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_TRUE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        60,
        OV5647_MIPI_CSI1_1280X720_60FPS_10BIT_LINEAR,
    },
    {
        "ov5647_csi1",
        "ov5647-640x480",
        640,
        480,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_TRUE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        90,
        OV5647_MIPI_CSI1_640x480_90FPS_10BIT_LINEAR,
    },
    {
        "ov5647_csi1",
        "ov5647-640x480",
        640,
        480,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_TRUE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        60,
        OV5647_MIPI_CSI1_640x480_60FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    {
        "ov5647_csi2",
        "ov5647-2592x1944",
        2592,
        1944,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_TRUE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        15,
        OV5647_MIPI_CSI2_2592x1944_15FPS_10BIT_LINEAR,
    },
    {
        "ov5647_csi2",
        "ov5647-1920x1080",
        1920,
        1080,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_TRUE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        OV5647_MIPI_CSI2_1920X1080_30FPS_10BIT_LINEAR,
    },
    {
        "ov5647_csi2",
        "ov5647-1280x960",
        1280,
        960,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_TRUE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        45,
        OV5647_MIPI_CSI2_1280X960_45FPS_10BIT_LINEAR,
    },
    {
        "ov5647_csi2",
        "ov5647-1280x720",
        1280,
        720,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_TRUE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        60,
        OV5647_MIPI_CSI2_1280X720_60FPS_10BIT_LINEAR,
    },
    {
        "ov5647_csi2",
        "ov5647-640x480",
        640,
        480,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_TRUE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        90,
        OV5647_MIPI_CSI2_640x480_90FPS_10BIT_LINEAR,
    },
    {
        "ov5647_csi2",
        "ov5647-640x480",
        640,
        480,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_TRUE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        60,
        OV5647_MIPI_CSI2_640x480_60FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2

#endif // CONFIG_MPP_ENABLE_SENSOR_OV5647

#if defined (CONFIG_MPP_ENABLE_SENSOR_GC2093)
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    {
        "gc2093_csi0",
        "gc2093-1920x1080",
        1920,
        1080,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        GC2093_MIPI_CSI0_1920X1080_30FPS_10BIT_LINEAR,
    },
    {
        "gc2093_csi0",
        "gc2093-1920x1080",
        1920,
        1080,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        60,
        GC2093_MIPI_CSI0_1920X1080_60FPS_10BIT_LINEAR,
    },
    {
        "gc2093_csi0",
        "gc2093-1280x960",
        1280,
        960,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        90,
        GC2093_MIPI_CSI0_1280X960_90FPS_10BIT_LINEAR,
    },
    {
        "gc2093_csi0",
        "gc2093-1280x720",
        1280,
        720,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        90,
        GC2093_MIPI_CSI0_1280X720_90FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    {
        "gc2093_csi1",
        "gc2093-1920x1080",
        1920,
        1080,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        GC2093_MIPI_CSI1_1920X1080_30FPS_10BIT_LINEAR,
    },
    {
        "gc2093_csi1",
        "gc2093-1920x1080",
        1920,
        1080,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        60,
        GC2093_MIPI_CSI1_1920X1080_60FPS_10BIT_LINEAR,
    },
    {
        "gc2093_csi1",
        "gc2093-1280x960",
        1280,
        960,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        90,
        GC2093_MIPI_CSI1_1280X960_90FPS_10BIT_LINEAR,
    },
    {
        "gc2093_csi1",
        "gc2093-1280x720",
        1280,
        720,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        90,
        GC2093_MIPI_CSI1_1280X720_90FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    {
        "gc2093_csi2",
        "gc2093-1920x1080",
        1920,
        1080,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        GC2093_MIPI_CSI2_1920X1080_30FPS_10BIT_LINEAR,
    },
    {
        "gc2093_csi2",
        "gc2093-1920x1080",
        1920,
        1080,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        60,
        GC2093_MIPI_CSI2_1920X1080_60FPS_10BIT_LINEAR,
    },
    {
        "gc2093_csi2",
        "gc2093-1280x960",
        1280,
        960,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        90,
        GC2093_MIPI_CSI2_1280X960_90FPS_10BIT_LINEAR,
    },
    {
        "gc2093_csi2",
        "gc2093-1280x720",
        1280,
        720,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        90,
        GC2093_MIPI_CSI2_1280X720_90FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2
#endif // CONFIG_MPP_ENABLE_SENSOR_GC2093

#if defined (CONFIG_MPP_ENABLE_SENSOR_SC132GS)
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    {
        "sc132gs_csi0",
        "sc132gs-1080x1280",
        1080,
        1280,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        120,
        SC132GS_MIPI_CSI0_1080X1280_120FPS_10BIT_LINEAR,
    },
    {
        "sc132gs_csi0",
        "sc132gs-640x480",
        640,
        480,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_FALSE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        240,
        SC132GS_MIPI_CSI0_640X480_240FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    {
        "sc132gs_csi1",
        "sc132gs-1080x1280",
        1080,
        1280,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        120,
        SC132GS_MIPI_CSI1_1080X1280_120FPS_10BIT_LINEAR,
    },
    {
        "sc132gs_csi1",
        "sc132gs-640x480",
        640,
        480,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_FALSE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        240,
        SC132GS_MIPI_CSI1_640X480_240FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    {
        "sc132gs_csi2",
        "sc132gs-1080x1280",
        1080,
        1280,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        120,
        SC132GS_MIPI_CSI2_1080X1280_120FPS_10BIT_LINEAR,
    },
    {
        "sc132gs_csi2",
        "sc132gs-640x480",
        640,
        480,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_FALSE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        240,
        SC132GS_MIPI_CSI2_640X480_240FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2
#endif // CONFIG_MPP_ENABLE_SENSOR_SC132GS

#if defined (CONFIG_MPP_ENABLE_SENSOR_OV9732)
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    {
        "ov9732_csi0",
        "ov9732-1280x720",
        1280,
        720,
        VICAP_CSI0,
        VICAP_MIPI_1LANE,
        VICAP_SOURCE_CSI0,
        K_FALSE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        OV9732_MIPI_CSI0_1LANE_1280X720_30FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    {
        "ov9732_csi1",
        "ov9732-1280x720",
        1280,
        720,
        VICAP_CSI1,
        VICAP_MIPI_1LANE,
        VICAP_SOURCE_CSI1,
        K_FALSE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        OV9732_MIPI_CSI1_1LANE_1280X720_30FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    {
        "ov9732_csi2",
        "ov9732-1280x720",
        1280,
        720,
        VICAP_CSI2,
        VICAP_MIPI_1LANE,
        VICAP_SOURCE_CSI2,
        K_FALSE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        OV9732_MIPI_CSI2_1LANE_1280X720_30FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2
#endif // CONFIG_MPP_ENABLE_SENSOR_OV9732

#if defined (CONFIG_MPP_ENABLE_SENSOR_OV9286)
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    {
        "ov9286_csi0",
        "ov9286-1280x720",
        1280,
        720,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_FALSE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        OV9286_MIPI_CSI0_2LANE_1280X720_30FPS_10BIT_LINEAR,
    },
    {
        "ov9286_csi0",
        "ov9286-1280x720",
        1280,
        720,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_FALSE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        60,
        OV9286_MIPI_CSI0_2LANE_1280X720_60FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    {
        "ov9286_csi1",
        "ov9286-1280x720",
        1280,
        720,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_FALSE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        OV9286_MIPI_CSI1_2LANE_1280X720_30FPS_10BIT_LINEAR,
    },
    {
        "ov9286_csi1",
        "ov9286-1280x720",
        1280,
        720,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_FALSE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        60,
        OV9286_MIPI_CSI1_2LANE_1280X720_60FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    {
        "ov9286_csi2",
        "ov9286-1280x720",
        1280,
        720,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_FALSE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        OV9286_MIPI_CSI2_2LANE_1280X720_30FPS_10BIT_LINEAR,
    },
    {
        "ov9286_csi2",
        "ov9286-1280x720",
        1280,
        720,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_FALSE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        60,
        OV9286_MIPI_CSI2_2LANE_1280X720_60FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2
#endif // CONFIG_MPP_ENABLE_SENSOR_OV9286

#if defined (CONFIG_MPP_ENABLE_SENSOR_SC130GS)
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    {
        "sc130gs_csi0",
        "sc130gs-1280x1024",
        1280,
        1024,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        90,
        SC130GS_MIPI_CSI0_2LANE_1280X1024_90FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    {
        "sc130gs_csi1",
        "sc130gs-1280x1024",
        1280,
        1024,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        90,
        SC130GS_MIPI_CSI1_2LANE_1280X1024_90FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    {
        "sc130gs_csi2",
        "sc130gs-1280x1024",
        1280,
        1024,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        90,
        SC130GS_MIPI_CSI2_2LANE_1280X1024_90FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2
#endif // CONFIG_MPP_ENABLE_SENSOR_SC130GS

#if defined (CONFIG_MPP_ENABLE_SENSOR_XS9950)
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    {
        "xs9950_csi0",
        "xs9950-1280x720",
        1280,
        720,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_YUV422_8,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        25,
        XS9950_MIPI_CSI0_1280X720_25FPS_YUV422,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    {
        "xs9950_csi1",
        "xs9950-1280x720",
        1280,
        720,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_YUV422_8,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        25,
        XS9950_MIPI_CSI1_1280X720_25FPS_YUV422,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    {
        "xs9950_csi2",
        "xs9950-1280x720",
        1280,
        720,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_YUV422_8,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        25,
        XS9950_MIPI_CSI2_1280X720_25FPS_YUV422,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2
#endif // CONFIG_MPP_ENABLE_SENSOR_XS9950

#if defined(CONFIG_MPP_ENABLE_SENSOR_BF3238)
#if defined(CONFIG_MPP_ENABLE_CSI_DEV_0)
    {
        "bf3238_csi0",
        "bf3238-1920x1080",
        1920,
        1080,
        VICAP_CSI0,
        VICAP_MIPI_1LANE,
        VICAP_SOURCE_CSI0,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        BF3238_MIPI_CSI0_1920X1080_30FPS_10BIT_LINEAR,
    },

    {
        "bf3238_csi0",
        "bf3238-1280x960",
        1280,
        960,
        VICAP_CSI0,
        VICAP_MIPI_1LANE,
        VICAP_SOURCE_CSI0,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        BF3238_MIPI_CSI0_1280X960_30FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0

#if defined(CONFIG_MPP_ENABLE_CSI_DEV_1)
    {
        "bf3238_csi1",
        "bf3238-1920x1080",
        1920,
        1080,
        VICAP_CSI1,
        VICAP_MIPI_1LANE,
        VICAP_SOURCE_CSI1,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        BF3238_MIPI_CSI1_1920X1080_30FPS_10BIT_LINEAR,
    },

    {
        "bf3238_csi1",
        "bf3238-1280x960",
        1280,
        960,
        VICAP_CSI1,
        VICAP_MIPI_1LANE,
        VICAP_SOURCE_CSI1,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        BF3238_MIPI_CSI1_1280X960_30FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1

#if defined(CONFIG_MPP_ENABLE_CSI_DEV_2)
    {
        "bf3238_csi2",
        "bf3238-1920x1080",
        1920,
        1080,
        VICAP_CSI2,
        VICAP_MIPI_1LANE,
        VICAP_SOURCE_CSI2,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        BF3238_MIPI_CSI2_1920X1080_30FPS_10BIT_LINEAR,
    },

    {
        "bf3238_csi2",
        "bf3238-1280x960",
        1280,
        960,
        VICAP_CSI2,
        VICAP_MIPI_1LANE,
        VICAP_SOURCE_CSI2,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        BF3238_MIPI_CSI2_1280X960_30FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2
#endif // CONFIG_MPP_ENABLE_SENSOR_BF3238

#if defined (CONFIG_MPP_ENABLE_SENSOR_OV13850)
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    {
        "ov13850_csi0",
        "ov13850-3840x2160",
        3840,
        2160,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_TRUE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        7,
        OV13850_MIPI_CSI0_3840x2160_7FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    {
        "ov13850_csi1",
        "ov13850-3840x2160",
        3840,
        2160,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_TRUE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        7,
        OV13850_MIPI_CSI1_3840x2160_7FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    {
        "ov13850_csi2",
        "ov13850-3840x2160",
        3840,
        2160,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_TRUE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        7,
        OV13850_MIPI_CSI2_3840x2160_7FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2

/* Appended after CSI1/CSI2 so list order matches enum (4LANE does not shift CSI1/CSI2) */
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
#if defined(CONFIG_MPP_SENSOR_OV13850_ENABLE_4LANE_CONFIGURE)
    {
        "ov13850_csi0",
        "ov13850-3840x2160",
        3840,
        2160,
        VICAP_CSI0,
        VICAP_MIPI_4LANE,
        VICAP_SOURCE_CSI0,
        K_TRUE,
        /* The 4-lane table sends about 612 Mbps/lane, below the lowest band the
         * PHY offers, so this takes the nearest one. 1200M was tried and does
         * not decode a single packet. */
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        27,
        OV13850_MIPI_CSI0_4LANE_3840X2160_27FPS_10BIT_LINEAR,
    },
    {
        "ov13850_csi0",
        "ov13850-1920x1080",
        1920,
        1080,
        VICAP_CSI0,
        VICAP_MIPI_4LANE,
        VICAP_SOURCE_CSI0,
        K_FALSE,
        /* 600 Mbps/lane; nearest supported receiver PHY band. */
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        OV13850_MIPI_CSI0_4LANE_1920X1080_30FPS_10BIT_LINEAR,
    },
    {
        "ov13850_csi0",
        "ov13850-1920x1080",
        1920,
        1080,
        VICAP_CSI0,
        VICAP_MIPI_4LANE,
        VICAP_SOURCE_CSI0,
        K_FALSE,
        /* 600 Mbps/lane; nearest supported receiver PHY band. */
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        60,
        OV13850_MIPI_CSI0_4LANE_1920X1080_60FPS_10BIT_LINEAR,
    },
    {
        "ov13850_csi0",
        "ov13850-2112x1568",
        2112,
        1568,
        VICAP_CSI0,
        VICAP_MIPI_4LANE,
        VICAP_SOURCE_CSI0,
        K_FALSE,
        /* 600 Mbps/lane; nearest supported receiver PHY band. */
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        OV13850_MIPI_CSI0_4LANE_2112X1568_30FPS_10BIT_LINEAR,
    },
    {
        "ov13850_csi0",
        "ov13850-2112x1568",
        2112,
        1568,
        VICAP_CSI0,
        VICAP_MIPI_4LANE,
        VICAP_SOURCE_CSI0,
        K_FALSE,
        /* 600 Mbps/lane; nearest supported receiver PHY band. */
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        60,
        OV13850_MIPI_CSI0_4LANE_2112X1568_60FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_SENSOR_OV13850_ENABLE_4LANE_CONFIGURE
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0
#endif // CONFIG_MPP_ENABLE_SENSOR_OV13850

#if defined (CONFIG_MPP_ENABLE_SENSOR_IMX415)
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    {
        "imx415_csi0",
        "imx415-3840x2160",
        3840,
        2160,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_TRUE,
        VICAP_MIPI_PHY_891M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        15,
        IMX415_MIPI_CSI0_2LANE_3840X2160_15FPS_10BIT_LINEAR,
    },
    {
        "imx415_csi0",
        "imx415-3840x2160",
        3840,
        2160,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_TRUE,
        VICAP_MIPI_PHY_1500M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        25,
        IMX415_MIPI_CSI0_2LANE_3840X2160_25FPS_10BIT_LINEAR,
    },
    {
        "imx415_csi0",
        "imx415-3840x2160",
        3840,
        2160,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_TRUE,
        VICAP_MIPI_PHY_1800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX415_MIPI_CSI0_2LANE_3840X2160_30FPS_10BIT_LINEAR,
    },
    {
        "imx415_csi0",
        "imx415-1920x1080",
        1920,
        1080,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_TRUE,
        VICAP_MIPI_PHY_891M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX415_MIPI_CSI0_2LANE_1920X1080_30FPS_10BIT_LINEAR,
    },
    {
        "imx415_csi0",
        "imx415-1280x720",
        1280,
        720,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_TRUE,
        VICAP_MIPI_PHY_891M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX415_MIPI_CSI0_2LANE_1280X720_30FPS_10BIT_LINEAR,
    },
    {
        "imx415_csi0",
        "imx415-1920x1080",
        1920,
        1080,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_TRUE,
        VICAP_MIPI_PHY_1800M,
        VICAP_CSI_DATA_TYPE_RAW12,
        VICAP_VCID_HDR_2FRAME,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX415_MIPI_CSI0_2LANE_1920X1080_30FPS_12BIT_HDR2,
    },
#if defined (CONFIG_MPP_SENSOR_IMX415_ENABLE_4LANE_CONFIGURE)
    {
        "imx415_csi0",
        "imx415-3840x2160",
        3840,
        2160,
        VICAP_CSI0,
        VICAP_MIPI_4LANE,
        VICAP_SOURCE_CSI0,
        K_TRUE,
        VICAP_MIPI_PHY_800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX415_MIPI_CSI0_4LANE_3840X2160_30FPS_10BIT_LINEAR,
    },
#endif // CONFIG_MPP_SENSOR_IMX415_ENABLE_4LANE_CONFIGURE
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    {
        "imx415_csi1",
        "imx415-3840x2160",
        3840,
        2160,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_TRUE,
        VICAP_MIPI_PHY_891M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        15,
        IMX415_MIPI_CSI1_2LANE_3840X2160_15FPS_10BIT_LINEAR,
    },
    {
        "imx415_csi1",
        "imx415-3840x2160",
        3840,
        2160,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_TRUE,
        VICAP_MIPI_PHY_1500M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        25,
        IMX415_MIPI_CSI1_2LANE_3840X2160_25FPS_10BIT_LINEAR,
    },
    {
        "imx415_csi1",
        "imx415-3840x2160",
        3840,
        2160,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_TRUE,
        VICAP_MIPI_PHY_1800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX415_MIPI_CSI1_2LANE_3840X2160_30FPS_10BIT_LINEAR,
    },
    {
        "imx415_csi1",
        "imx415-1920x1080",
        1920,
        1080,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_TRUE,
        VICAP_MIPI_PHY_891M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX415_MIPI_CSI1_2LANE_1920X1080_30FPS_10BIT_LINEAR,
    },
    {
        "imx415_csi1",
        "imx415-1280x720",
        1280,
        720,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_TRUE,
        VICAP_MIPI_PHY_891M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX415_MIPI_CSI1_2LANE_1280X720_30FPS_10BIT_LINEAR,
    },
    {
        "imx415_csi1",
        "imx415-1920x1080",
        1920,
        1080,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_TRUE,
        VICAP_MIPI_PHY_1800M,
        VICAP_CSI_DATA_TYPE_RAW12,
        VICAP_VCID_HDR_2FRAME,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX415_MIPI_CSI1_2LANE_1920X1080_30FPS_12BIT_HDR2,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    {
        "imx415_csi2",
        "imx415-3840x2160",
        3840,
        2160,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_TRUE,
        VICAP_MIPI_PHY_891M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        15,
        IMX415_MIPI_CSI2_2LANE_3840X2160_15FPS_10BIT_LINEAR,
    },
    {
        "imx415_csi2",
        "imx415-3840x2160",
        3840,
        2160,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_TRUE,
        VICAP_MIPI_PHY_1500M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        25,
        IMX415_MIPI_CSI2_2LANE_3840X2160_25FPS_10BIT_LINEAR,
    },
    {
        "imx415_csi2",
        "imx415-3840x2160",
        3840,
        2160,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_TRUE,
        VICAP_MIPI_PHY_1800M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX415_MIPI_CSI2_2LANE_3840X2160_30FPS_10BIT_LINEAR,
    },
    {
        "imx415_csi2",
        "imx415-1920x1080",
        1920,
        1080,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_TRUE,
        VICAP_MIPI_PHY_891M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX415_MIPI_CSI2_2LANE_1920X1080_30FPS_10BIT_LINEAR,
    },
    {
        "imx415_csi2",
        "imx415-1280x720",
        1280,
        720,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_TRUE,
        VICAP_MIPI_PHY_891M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX415_MIPI_CSI2_2LANE_1280X720_30FPS_10BIT_LINEAR,
    },
    {
        "imx415_csi2",
        "imx415-1920x1080",
        1920,
        1080,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_TRUE,
        VICAP_MIPI_PHY_1800M,
        VICAP_CSI_DATA_TYPE_RAW12,
        VICAP_VCID_HDR_2FRAME,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX415_MIPI_CSI2_2LANE_1920X1080_30FPS_12BIT_HDR2,
    },
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2
#endif // CONFIG_MPP_ENABLE_SENSOR_IMX415

#if defined (CONFIG_MPP_ENABLE_SENSOR_IMX675)
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    {
        "imx675_csi0",
        "imx675-2592x1944",
        2592,
        1944,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX675_MIPI_CSI0_2LANE_RAW10_2592X1944_30FPS_LINEAR,
    },
#endif
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    {
        "imx675_csi1",
        "imx675-2592x1944",
        2592,
        1944,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX675_MIPI_CSI1_2LANE_RAW10_2592X1944_30FPS_LINEAR,
    },
#endif
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    {
        "imx675_csi2",
        "imx675-2592x1944",
        2592,
        1944,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW10,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX675_MIPI_CSI2_2LANE_RAW10_2592X1944_30FPS_LINEAR,
    },
#endif
#endif // CONFIG_MPP_ENABLE_SENSOR_IMX675

#if defined(CONFIG_MPP_ENABLE_SENSOR_IMX290)
#if defined(CONFIG_MPP_ENABLE_CSI_DEV_0)
    {
        "imx290_csi0",
        "imx290-1920x1080",
        1920,
        1080,
        VICAP_CSI0,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI0,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW12,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX290_MIPI_CSI0_2LANE_1920X1080_30FPS_12BIT_LINEAR,
    },
#endif
#if defined(CONFIG_MPP_ENABLE_CSI_DEV_1)
    {
        "imx290_csi1",
        "imx290-1920x1080",
        1920,
        1080,
        VICAP_CSI1,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI1,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW12,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX290_MIPI_CSI1_2LANE_1920X1080_30FPS_12BIT_LINEAR,
    },
#endif
#if defined(CONFIG_MPP_ENABLE_CSI_DEV_2)
    {
        "imx290_csi2",
        "imx290-1920x1080",
        1920,
        1080,
        VICAP_CSI2,
        VICAP_MIPI_2LANE,
        VICAP_SOURCE_CSI2,
        K_FALSE,
        VICAP_MIPI_PHY_1200M,
        VICAP_CSI_DATA_TYPE_RAW12,
        VICAP_LINERA_MODE,
        VICAP_FLASH_DISABLE,
        VICAP_VI_FIRST_FRAME_FS_TR0,
        0,
        30,
        IMX290_MIPI_CSI2_2LANE_1920X1080_30FPS_12BIT_LINEAR,
    },
#endif
#endif /* CONFIG_MPP_ENABLE_SENSOR_IMX290 */

    /* the end of table */
    {
        .sensor_name = NULL,
    },
};

const char *kd_mpi_vicap_get_sensor_string(k_vicap_sensor_type sensor_type)
{
    if (sensor_type >= SENSOR_TYPE_MAX) {
        pr_err("%s, invalid sensor type.\n", __func__);
        return NULL;
    }

    for (k_s32 i = 0; sensor_info_list[i].sensor_name; i++) {
        if (sensor_info_list[i].sensor_type == sensor_type) {
            return sensor_info_list[i].sensor_name;
        }
    }

    return NULL;
}

k_s32 kd_mpi_vicap_get_sensor_type(k_vicap_sensor_type *sensor_type, const char *sensor_string)
{
    if (!sensor_type) {
        pr_err("%s, sensor_type is null\n", __func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    if (!sensor_string) {
        pr_err("%s, sensor_string is null\n", __func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    for (k_s32 i = 0; sensor_info_list[i].sensor_name; i++) {
        if (!strcmp(sensor_string, sensor_info_list[i].sensor_name) ||
            (sensor_info_list[i].database_name && !strcmp(sensor_string, sensor_info_list[i].database_name))) {
            *sensor_type = sensor_info_list[i].sensor_type;
            return 0;
        }
    }

    return K_ERR_UNEXIST;
}

k_s32 kd_mpi_vicap_get_sensor_info(k_vicap_sensor_type sensor_type, k_vicap_sensor_info *sensor_info)
{
    if(!sensor_info) {
        pr_err("%s, sensor_info is null\n",__func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    if (sensor_type >= SENSOR_TYPE_MAX) {
        pr_err("%s, invalid sensor type.\n", __func__);
        return K_ERR_VICAP_ILLEGAL_PARAM;
    }
    for (k_s32 i = 0; sensor_info_list[i].sensor_name; i++) {
        if (sensor_type == sensor_info_list[i].sensor_type) {
            memcpy(sensor_info, &sensor_info_list[i], sizeof(k_vicap_sensor_info));
            return 0;
        }
    }
    return K_ERR_UNEXIST;
}

k_s32 kd_mpi_sensor_open(const char *sensor_name)
{
    k_s32 fd = 0;
    char dev_name[32];

    if(!sensor_name) {
        pr_err("%s, sensor_name is null\n",__func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    snprintf(dev_name, sizeof(dev_name), "/dev/sensor_%s", sensor_name);
    fd = open(dev_name, O_RDWR);
    if (fd < 0) {
        // pr_err("%s, %s failed(%d).\n", __func__, sensor_name, fd);
        return K_ERR_VICAP_NOTREADY;
    }
    return fd;
}

k_s32 kd_mpi_sensor_close(k_s32 fd)
{
    if (fd < 0) {
        return K_ERR_VICAP_ILLEGAL_PARAM;
    }

    close(fd);

    return K_ERR_OK;
}

k_s32 kd_mpi_sensor_power_set(k_s32 fd, k_bool on)
{
    k_s32 ret;

    ret = ioctl(fd, KD_IOC_SENSOR_S_POWER, &on);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_id_get(k_s32 fd, k_u32 *sensor_id)
{
    k_s32 ret;

    if(!sensor_id) {
        pr_err("%s, sensor_id is null\n",__func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    ret = ioctl(fd, KD_IOC_SENSOR_G_ID, sensor_id);
    if (ret != 0) {
        // pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_init(k_s32 fd, k_sensor_mode mode)
{
    k_s32 ret;

    ret = ioctl(fd, KD_IOC_SENSOR_S_INIT, &mode);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_reg_read(k_s32 fd, k_u32 reg_addr, k_u32 *reg_val)
{
    k_s32 ret;

    if(!reg_val) {
        pr_err("%s, reg_val is null\n",__func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    k_sensor_reg reg;
    reg.addr = reg_addr;
    reg.val = 0;

    ret = ioctl(fd, KD_IOC_SENSOR_REG_READ, &reg);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }
    *reg_val = reg.val;

    return ret;
}

k_s32 kd_mpi_sensor_reg_write(k_s32 fd, k_u32 reg_addr, k_u32 reg_val)
{
    k_s32 ret;

    k_sensor_reg reg;
    reg.addr = reg_addr;
    reg.val = reg_val;

    ret = ioctl(fd, KD_IOC_SENSOR_REG_WRITE, &reg);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_mode_get(k_s32 fd, k_sensor_mode *mode)
{
    k_s32 ret;

    if(!mode) {
        pr_err("%s, mode is null\n",__func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    ret = ioctl(fd, KD_IOC_SENSOR_G_MODE, mode);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_mode_set(k_s32 fd, k_sensor_mode mode)
{
    k_s32 ret;

    ret = ioctl(fd, KD_IOC_SENSOR_S_MODE, &mode);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_mode_enum(k_s32 fd, k_sensor_enum_mode *enum_mode)
{
    k_s32 ret;

    if(!enum_mode) {
        pr_err("%s, enum_mode is null\n",__func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    ret = ioctl(fd, KD_IOC_SENSOR_ENUM_MODE, enum_mode);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_caps_get(k_s32 fd, k_sensor_caps *caps)
{
    k_s32 ret;

    if(!caps) {
        pr_err("%s, caps is null\n",__func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    ret = ioctl(fd, KD_IOC_SENSOR_G_CAPS, caps);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_connection_check(k_s32 fd, k_s32 *connection)
{
    k_s32 ret;

    if(!connection) {
        pr_err("%s, connection is null\n",__func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    ret = ioctl(fd, KD_IOC_SENSOR_CHECK_CONN, connection);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_stream_enable(k_s32 fd, k_s32 enable)
{
    k_s32 ret;

    ret = ioctl(fd, KD_IOC_SENSOR_S_STREAM, &enable);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_again_set(k_s32 fd, k_sensor_gain gain)
{
    k_s32 ret;

    ret = ioctl(fd, KD_IOC_SENSOR_S_AGAIN, &gain);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_again_get(k_s32 fd, k_sensor_gain *gain)
{
    k_s32 ret;

    if(!gain) {
        pr_err("%s, gain is null\n",__func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    ret = ioctl(fd, KD_IOC_SENSOR_G_AGAIN, gain);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_dgain_set(k_s32 fd, k_sensor_gain gain)
{
    k_s32 ret;

    ret = ioctl(fd, KD_IOC_SENSOR_S_DGAIN, &gain);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_dgain_get(k_s32 fd, k_sensor_gain *gain)
{
    k_s32 ret;

    if(!gain) {
        pr_err("%s, gain is null\n",__func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    ret = ioctl(fd, KD_IOC_SENSOR_G_DGAIN, gain);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_intg_time_set(k_s32 fd, k_sensor_intg_time time)//intigr
{
    k_s32 ret;

    ret = ioctl(fd, KD_IOC_SENSOR_S_INTG_TIME, &time);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_intg_time_get(k_s32 fd, k_sensor_intg_time *time)
{
    k_s32 ret;

    if(!time) {
        pr_err("%s, gain is null\n",__func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    ret = ioctl(fd, KD_IOC_SENSOR_G_INTG_TIME, time);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_get_exposure_time_range(k_s32 fd, k_sensor_exposure_time_range *range)
{
    k_s32 ret;

    if(!range) {
        pr_err("%s, range is null\n",__func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    ret = ioctl(fd, KD_IOC_SENSOR_G_EXPOSURE_TIME_RANGE, range);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}


k_s32 kd_mpi_sensor_get_gain_range(k_s32 fd, k_sensor_gain_info *range)
{
    k_s32 ret;

    if (!range) {
        pr_err("%s, range is null\n",__func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    ret = ioctl(fd, KD_IOC_SENSOR_G_GAIN_RANGE, range);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_ircut_set(k_s32 fd, k_ircut_mode mode)
{
    return ioctl(fd, KD_IOC_SENSOR_S_IRCUT, &mode);
}

k_s32 kd_mpi_sensor_ircut_get(k_s32 fd, k_ircut_mode *mode)
{
    if (!mode) {
        pr_err("%s, mode is null\n", __func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    return ioctl(fd, KD_IOC_SENSOR_G_IRCUT, mode);
}

k_s32 kd_mpi_sensor_get_ircut_caps(k_s32 fd, k_sensor_ircut_caps *caps)
{
    if (!caps) {
        pr_err("%s, caps is null\n", __func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    return ioctl(fd, KD_IOC_SENSOR_G_IRCUT_CAP, caps);
}

k_s32 kd_mpi_sensor_fps_get(k_s32 fd, k_u32 *fps)
{
    k_s32 ret;

    if(!fps) {
        pr_err("%s, fps is null\n",__func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    ret = ioctl(fd, KD_IOC_SENSOR_G_FPS, fps);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_fps_set(k_s32 fd, k_u32 fps)
{
    k_s32 ret;

    ret = ioctl(fd, KD_IOC_SENSOR_S_FPS, &fps);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_isp_status_get(k_s32 fd, k_sensor_isp_status *isp_status)
{
    k_s32 ret;

    if(!isp_status) {
        pr_err("%s, isp_status is null\n",__func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    ret = ioctl(fd, KD_IOC_SENSOR_G_ISP_STATUS, isp_status);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_blc_set(k_s32 fd, k_sensor_blc blc)
{
    k_s32 ret;

    ret = ioctl(fd, KD_IOC_SENSOR_S_BLC, &blc);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_wb_set(k_s32 fd, k_sensor_white_balance wb)
{
    k_s32 ret;

    ret = ioctl(fd, KD_IOC_SENSOR_S_WB, &wb);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}


k_s32 kd_mpi_sensor_tpg_get(k_s32 fd, k_sensor_test_pattern *tpg)
{
    k_s32 ret;

    if(!tpg) {
        pr_err("%s, tpg is null\n",__func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    ret = ioctl(fd, KD_IOC_SENSOR_G_TPG, tpg);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_tpg_set(k_s32 fd, k_sensor_test_pattern tpg)
{
    k_s32 ret;

    ret = ioctl(fd, KD_IOC_SENSOR_S_TPG, &tpg);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_expand_curve_get(k_s32 fd, k_sensor_compand_curve *curve)
{
    k_s32 ret;

    if(!curve) {
        pr_err("%s, curve is null\n",__func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    ret = ioctl(fd, KD_IOC_SENSOR_G_EXPAND_CURVE, curve);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_otpdata_get(k_s32 fd, void *ota_data)
{
    k_s32 ret;

    if(!ota_data) {
        pr_err("%s, ota_data is null\n",__func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    ret = ioctl(fd, KD_IOC_SENSOR_G_OTP_DATA, ota_data);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_otpdata_set(k_s32 fd, void *ota_data)
{
    k_s32 ret;

    if(!ota_data) {
        pr_err("%s, ota_data is null\n",__func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    ret = ioctl(fd, KD_IOC_SENSOR_S_OTP_DATA, ota_data);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return ret;
    }

    return ret;
}

k_s32 kd_mpi_sensor_mirror_set(k_s32 fd, k_vicap_mirror_mode mirror)
{
    k_s32 ret;

    ret = ioctl(fd, KD_IOC_SENSOR_S_MIRROR, &mirror);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return ret;
    }

    return ret;
}

k_s32 kd_mpi_sensor_set_focus_pos(k_s32 fd, k_sensor_focus_pos *focus_pos)
{
    k_s32 ret;

    if(!focus_pos) {
        pr_err("%s, focus_pos is null\n",__func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    ret = ioctl(fd, KD_IOC_SENSOR_S_FOCUS_POINT, focus_pos);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_get_focus_pos(k_s32 fd, k_sensor_focus_pos *focus_pos)
{
    k_s32 ret;

    if(!focus_pos) {
        pr_err("%s, focus_pos is null\n",__func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    ret = ioctl(fd, KD_IOC_SENSOR_G_FOCUS_POINT, focus_pos);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_get_focus_caps(k_s32 fd, k_sensor_autofocus_caps *caps)
{
    k_s32 ret;

    if(!caps) {
        pr_err("%s, caps is null\n",__func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    ret = ioctl(fd, KD_IOC_SENSOR_G_FOCUS_CAP, caps);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

k_s32 kd_mpi_sensor_set_focus_power(k_s32 fd, k_bool power)
{
    k_s32 ret;

    ret = ioctl(fd, KD_IOC_SENSOR_S_FOCUS_POWER, &power);
    if (ret != 0) {
        pr_err("%s, error(%d)\n", __func__, ret);
        return K_ERR_VICAP_NOT_SUPPORT;
    }

    return ret;
}

static k_s32 sensor_adapt_id_append(k_vicap_adapt_id *adapt_id, k_u32 sensor_type)
{
    if (adapt_id->adapt_len >= sizeof(adapt_id->adapt_id) / sizeof(adapt_id->adapt_id[0])) {
        return K_ERR_VICAP_ILLEGAL_PARAM;
    }

    adapt_id->adapt_id[adapt_id->adapt_len++] = sensor_type;
    return K_ERR_OK;
}

k_s32 kd_mpi_adapt_sensor_get(k_vicap_adapt_id *csi0_adapt_id, k_vicap_adapt_id *csi1_adapt_id, k_vicap_adapt_id *csi2_adapt_id)
{
    k_s32 i = 0;
    k_s32 ret = 0;
    k_s32 sensor_fd = -1;
    k_u32 chip_id;
    k_vicap_sensor_info sensor_info;
    k_sensor_mode mode;

    if (!csi0_adapt_id || !csi1_adapt_id || !csi2_adapt_id) {
        pr_err("%s, adapt_id is null\n", __func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    memset(csi0_adapt_id, 0, sizeof(*csi0_adapt_id));
    memset(csi1_adapt_id, 0, sizeof(*csi1_adapt_id));
    memset(csi2_adapt_id, 0, sizeof(*csi2_adapt_id));

    for (i = 0; i != SENSOR_TYPE_MAX; i++) 
    {
       memset(&sensor_info, 0, sizeof(k_vicap_sensor_info));
       memset(&mode, 0, sizeof(k_sensor_mode));

       ret = kd_mpi_vicap_get_sensor_info((k_vicap_sensor_type)i , &sensor_info);
       if (ret) {
            printf("kd_mpi_vicap_adapt_config, the sensor type not supported! i is %d \n", i);
            continue;
       }    
       // open sensor 
        sensor_fd = kd_mpi_sensor_open(sensor_info.sensor_name);
        if (sensor_fd < 0) {
            pr_debug("%s, sensor %s is not ready.\n", __func__, sensor_info.sensor_name);
            continue;
        }

        mode.sensor_type = sensor_info.sensor_type;
        ret = kd_mpi_sensor_mode_get(sensor_fd, &mode);
        if (ret) {
            pr_err("%s, sensor mode get failed. i is %d \n", __func__, i);
            kd_mpi_sensor_close(sensor_fd);
            continue;
        }

        // check sensor need mclk
        for(k_s32 idx = 0; idx < SENSOR_MCLK_MAX - 1; idx++)
        {
            if(mode.mclk_setting[idx].mclk_setting_en)
            {
                ret = kd_mpi_vicap_sensor_set_mclk(mode.mclk_setting[idx].setting);
            }
            else
            {
                ret = kd_mpi_vicap_sensor_disable_mclk(mode.mclk_setting[idx].setting);
            }
        }

        // ret = kd_mpi_sensor_power_set(sensor_fd, K_TRUE);
        ret = kd_mpi_sensor_id_get(sensor_fd, &chip_id);
        if(ret == 0)
        {
            // chip ok
            switch(sensor_info.csi_num)
            {
                case VICAP_CSI0 :
                    ret = sensor_adapt_id_append(csi0_adapt_id, i);
                    break;
                case VICAP_CSI1 :
                    ret = sensor_adapt_id_append(csi1_adapt_id, i);
                    break;
                case VICAP_CSI2 :
                    ret = sensor_adapt_id_append(csi2_adapt_id, i);
                    break;
                default : 
                    printf("csi num err \n");
                    break;
            }

            if (ret) {
                pr_err("%s, adapt list full for csi %d\n", __func__, sensor_info.csi_num);
                kd_mpi_sensor_close(sensor_fd);
                return ret;
            }
        }

        kd_mpi_sensor_close(sensor_fd);
    }

    return 0;
}


/*
Sensor Name: Sensor1, FPS: 60, Width: 1920, Height: 1080
Sensor Name: Sensor2, FPS: 60, Width: 1280, Height: 720
Sensor Name: Sensor3, FPS: 30, Width: 1920, Height: 1080
Sensor Name: Sensor4, FPS: 30, Width: 1280, Height: 720
*/
static int compare_sensor_info(const void *a, const void *b) {
    k_vicap_sensor_info *sensorA = (k_vicap_sensor_info *)a;
    k_vicap_sensor_info *sensorB = (k_vicap_sensor_info *)b;

    // Compare fps
    if (sensorA->fps != sensorB->fps) {
        return sensorB->fps - sensorA->fps;
    }
    // If fps is the same, compare width
    if (sensorA->width != sensorB->width) {
        return sensorB->width - sensorA->width;
    }
    // If width is the same, compare height
    if (sensorA->height != sensorB->height) {
        return sensorB->height - sensorA->height;
    }
    /* Same WxH@fps: prefer 2LANE so ties match zero-init lane_pref=ANY. */
    return (int)sensorA->mipi_lanes - (int)sensorB->mipi_lanes;
}

static int lane_pref_match(k_vicap_mipi_lane_pref pref, k_vicap_mipi_lanes lanes)
{
    if (pref == VICAP_MIPI_LANE_PREF_ANY)
        return 1;
    if (pref == VICAP_MIPI_LANE_PREF_4LANE)
        return lanes == VICAP_MIPI_4LANE;
    if (pref == VICAP_MIPI_LANE_PREF_2LANE)
        return lanes != VICAP_MIPI_4LANE; /* keep 1LANE/2LANE */
    /* Invalid / garbage: treat as ANY */
    return 1;
}

static const char *mipi_lanes_name(k_vicap_mipi_lanes lanes)
{
    switch (lanes) {
    case VICAP_MIPI_1LANE:
        return "1";
    case VICAP_MIPI_2LANE:
        return "2";
    case VICAP_MIPI_4LANE:
        return "4";
    default:
        return "?";
    }
}

extern k_u32 get_mirror_by_sensor_type(k_vicap_sensor_type type);

static k_s32 kd_mpi_sensor_adapt_get_impl(k_vicap_probe_config *config,
                                          k_vicap_sensor_info *info,
                                          k_vicap_mipi_lane_pref lane_pref)
{
#define MAX_SENSOR_COUNT (16)

    k_s32 ret = 0;
    k_s32 sensor_fd = -1;

    k_u32 config_csi_num = 0;
    k_u32 sensor_info_count = 0;

    int last_sensor_open_failed = 0;
    char last_failed_sensor_name[32] = {0};

    k_vicap_sensor_info info_list[MAX_SENSOR_COUNT];
    k_vicap_sensor_info *p_info_list = NULL;

    const k_vicap_sensor_info *p_sensor_info = NULL;
    if (((void *)0 == config) || ((void *)0 == info)) {
        return 2;
    }
    sensor_info_count = 0;
    memset(info, 0, sizeof(k_vicap_sensor_info));
    memset(&info_list[0], 0, sizeof(info_list));

    config_csi_num = config->csi_num + 1; // convert type
    if (lane_pref > VICAP_MIPI_LANE_PREF_4LANE)
        lane_pref = VICAP_MIPI_LANE_PREF_ANY;

    if ((lane_pref == VICAP_MIPI_LANE_PREF_4LANE) &&
        (config->csi_num != 0)) {
        printf("probe sensor failed: 4LANE is supported on CSI0 only\n");
        return 1;
    }

    for(int idx = 0; sensor_info_list[idx].sensor_name; idx++) {
        p_sensor_info = &sensor_info_list[idx];

        if(p_sensor_info->csi_num != config_csi_num) {
            continue;
        }

        if (!lane_pref_match(lane_pref, p_sensor_info->mipi_lanes)) {
            continue;
        }

        /* the probe config cannot ask for HDR; HDR modes are selected by type */
        if (p_sensor_info->hdr_mode != VICAP_LINERA_MODE) {
            continue;
        }

        if(last_sensor_open_failed && (0x00 == strcmp(last_failed_sensor_name, p_sensor_info->sensor_name))) {
            continue;
        }
        last_sensor_open_failed = 0;

        if (0 > (sensor_fd = kd_mpi_sensor_open(p_sensor_info->sensor_name))) {
            // printf("open failed %s\n", p_sensor_info->sensor_name);

            last_sensor_open_failed = 1;
            strncpy(last_failed_sensor_name, p_sensor_info->sensor_name, sizeof(last_failed_sensor_name) - 1);
            last_failed_sensor_name[sizeof(last_failed_sensor_name) - 1] = '\0';
            continue;
        }
        kd_mpi_sensor_close(sensor_fd);

        if (sensor_info_count >= MAX_SENSOR_COUNT) {
            pr_err("%s, sensor info list full (max %d)\n", __func__, MAX_SENSOR_COUNT);
            break;
        }

        memcpy(&info_list[sensor_info_count], p_sensor_info, sizeof(k_vicap_sensor_info));
        sensor_info_count++;
    }

    if (sensor_info_count)
    {
        qsort(&info_list[0], sensor_info_count, sizeof(k_vicap_sensor_info), compare_sensor_info);

        /* Exact fps. 1800M is only used when nothing else matches that
         * fps, so 3840x2160@30 keeps the 4-lane mode when it is built. */
        if(0x00 != config->fps)
        {
            for (k_u32 i = 0; i < sensor_info_count; i++)
            {
                p_info_list = &info_list[i];

                if (p_info_list->phy_freq == VICAP_MIPI_PHY_1800M)
                    continue;

                if ((config->width == p_info_list->width) && (config->height == p_info_list->height) && (config->fps == p_info_list->fps))
                {
                    memcpy(info, p_info_list, sizeof(k_vicap_sensor_info));
                    goto _on_success;
                }
            }
            for (k_u32 i = 0; i < sensor_info_count; i++)
            {
                p_info_list = &info_list[i];

                if (p_info_list->phy_freq != VICAP_MIPI_PHY_1800M)
                    continue;

                if ((config->width == p_info_list->width) && (config->height == p_info_list->height) && (config->fps == p_info_list->fps))
                {
                    memcpy(info, p_info_list, sizeof(k_vicap_sensor_info));
                    goto _on_success;
                }
            }
        }

        /* Same resolution without an fps match. 1500M and 1800M stay off
         * this path so a request that does not name their fps stays on 891M. */
        for (k_u32 i = 0; i < sensor_info_count; i++)
        {
            p_info_list = &info_list[i];

            if (p_info_list->phy_freq == VICAP_MIPI_PHY_1500M ||
                p_info_list->phy_freq == VICAP_MIPI_PHY_1800M)
                continue;

            if ((config->width == p_info_list->width) && (config->height == p_info_list->height) /* && (config->fps == p_info_list->fps) */)
            {
                memcpy(info, p_info_list, sizeof(k_vicap_sensor_info));
                goto _on_success;
            }
        }

        /* find a bigger resolution */
        for (k_u32 i = 0; i < sensor_info_count; i++)
        {
            p_info_list = &info_list[i];

            if (p_info_list->phy_freq == VICAP_MIPI_PHY_1500M ||
                p_info_list->phy_freq == VICAP_MIPI_PHY_1800M)
                continue;

            if ((config->width <= p_info_list->width) && (config->height <= p_info_list->height) /* && (config->fps == p_info_list->fps) */)
            {
                memcpy(info, p_info_list, sizeof(k_vicap_sensor_info));
                goto _on_success;
            }
        }

        /* Last resort when every non-1500M/1800M mode is smaller than the
         * request. IMX415 always has an 891M mode at the same resolution, so
         * this loop does not run for it; it covers a list that only has 1500M. */
        for (k_u32 i = 0; i < sensor_info_count; i++)
        {
            p_info_list = &info_list[i];

            if (p_info_list->phy_freq != VICAP_MIPI_PHY_1500M)
                continue;

            if ((config->width <= p_info_list->width) && (config->height <= p_info_list->height))
            {
                memcpy(info, p_info_list, sizeof(k_vicap_sensor_info));
                goto _on_success;
            }
        }
    }

    printf("probe sensor failed: CSI%u requested=%ux%u@%u lane_pref=%d\n",
           config->csi_num,
           config->width,
           config->height,
           config->fps,
           lane_pref);
    return 1;

_on_success:

    snprintf((char *)config->sensor_name, sizeof(config->sensor_name), "%s", info->sensor_name);
    config->mirror = get_mirror_by_sensor_type(info->sensor_type);

    printf("probe sensor: CSI%u type=%d name=%s selected=%ux%u@%u lanes=%s "
           "requested=%ux%u@%u lane_pref=%d mirror=%d phy_freq=%d hdr_mode=%d\n",
           config->csi_num,
           info->sensor_type,
           info->sensor_name,
           info->width,
           info->height,
           info->fps,
           mipi_lanes_name(info->mipi_lanes),
           config->width,
           config->height,
           config->fps,
           lane_pref,
           config->mirror,
           info->phy_freq,
           info->hdr_mode);

    return 0;

#undef MAX_SENSOR_COUNT
}

k_s32 kd_mpi_sensor_adapt_get(k_vicap_probe_config *config, k_vicap_sensor_info *info)
{
    /* Preserve the original API behavior: do not filter by lane count. */
    return kd_mpi_sensor_adapt_get_impl(config, info, VICAP_MIPI_LANE_PREF_ANY);
}

k_s32 kd_mpi_sensor_adapt_get_ex(k_vicap_probe_config *config,
                                 k_vicap_sensor_info *info,
                                 k_vicap_mipi_lane_pref lane_pref)
{
    return kd_mpi_sensor_adapt_get_impl(config, info, lane_pref);
}

/**
 * @brief Get sensor mode list
 * @param [in] sensor_type: sensor type
 * @param [in] csi_num: CSI number
 * @param [out] list: pointer to mode list structure
 * @return 0 on success, negative on failure
 */
k_s32 kd_mpi_sensor_list_mode(const char *sensor_name, 
                               k_sensor_mode_list *list)
{
    k_s32 i;
    
    if (!sensor_name) {
        pr_err("%s, sensor_name is null\n", __func__);
        return K_ERR_VICAP_NULL_PTR;
    }

    if (!list) {
        pr_err("%s, list is null\n", __func__);
        return K_ERR_VICAP_NULL_PTR;
    }
    
    memset(list, 0, sizeof(k_sensor_mode_list));
    for (i = 0; sensor_info_list[i].sensor_name; i++) {
        if (strcmp(sensor_info_list[i].sensor_name, sensor_name) == 0) {
            if (list->count < 6) {
                list->modes[list->count].width = sensor_info_list[i].width;
                list->modes[list->count].height = sensor_info_list[i].height;
                list->modes[list->count].fps = sensor_info_list[i].fps;
                list->count++;
            } else {
                pr_err("%s, mode list full (max 6)\n", __func__);
                break;
            }
        }
    }
    
    printf("%s, found %u modes (sensor_name=%s)\n", 
            __func__, list->count, sensor_name);
    return 0;
}
