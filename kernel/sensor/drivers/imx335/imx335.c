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

#include "sensor_dev.h"
#include "io.h"
#include "drv_gpio.h"

#include <stdio.h>
#include <math.h>

#define pr_info(...) //rt_kprintf(__VA_ARGS__)
#define pr_debug(...) //rt_kprintf(__VA_ARGS__)
#define pr_warn(...)    //rt_kprintf(__VA_ARGS__)
#define pr_err(...)    rt_kprintf(__VA_ARGS__)

/* Sensor private ************************************************************/
/* Streaming Mode */
#define IMX335_REG_MODE_SELECT 0x3000
#define IMX335_MODE_STANDBY 0x01
#define IMX335_MODE_STREAMING 0x00

/* Lines per frame */
#define IMX335_REG_LPFR 0x3030

/* Chip ID */
#define IMX335_REG_CHIP_ID 0x3912

/* Exposure control */
#define IMX335_REG_SHR0_L 0x3058
#define IMX335_REG_SHR0_M 0x3059
#define IMX335_REG_SHR1_L 0x305c
#define IMX335_REG_SHR1_M 0x305d
#define IMX335_REG_SHR2_L 0x3060
#define IMX335_REG_SHR2_M 0x3061
#define IMX335_REG_RHS1_L 0x3068
#define IMX335_REG_RHS1_M 0x3069
#define IMX335_REG_RHS2_L 0x306c
#define IMX335_REG_RHS2_M 0x306d
#define IMX335_VMAX_LINEAR 4500
#define IMX335_VMAX_DOL2 3980
#define IMX335_VMAX_DOL3 4500

/* Analog gain control */
#define IMX335_REG_AGAIN_L 0x30e8
#define IMX335_REG_AGAIN_H 0x30e9
#define IMX335_AGAIN_STEP (1.0f/256.0f)

/* Group hold register */
#define IMX335_REG_HOLD 0x3001

/* Mirror / flip: HREVERSE @304Eh bit0, VREVERSE @304Fh bit0 (IMX335 datasheet) */
#define IMX335_REG_HREVERSE 0x304e
#define IMX335_REG_VREVERSE 0x304f

/* Input clock rate */
#define IMX335_INCLK_RATE 24000000
#define IMX335_POWER_DELAY_MS CANMV_SENSOR_POWER_RESET_DELAY_MS
#define IMX335_POWER_STABLE_DELAY_MS CANMV_SENSOR_POWER_STABLE_DELAY_MS

/* CSI2 HW configuration */
#define IMX335_LINK_FREQ 594000000
#define IMX335_NUM_DATA_LANES 4

#define IMX335_REG_MIN 0x00
#define IMX335_REG_MAX 0xfffff

#define DOL2_RHS1 482
#define DOL3_RHS1 986
#define DOL3_RHS2 2608//1072

#define DOL2_ratio 16.0
#define DOL3_LS_ratio 16.0
#define DOL3_VS_ratio 16.0

/* include sensor register configure */
#include "sensor_reg_table.c"

/* 2DOL: FSC = VMAX*2, line time 5.025 us. Short is long/16. */
static k_sensor_ae_info sensor_ae_info_dol2 = {
    .frame_length = IMX335_VMAX_DOL2 << 1,
    .cur_frame_length = IMX335_VMAX_DOL2 << 1,
    .one_line_exp_time = 0.000005025,
    .gain_accuracy = 1024,

    .min_gain = 1.0,
    .max_gain = 50.0,

    .int_time_delay_frame = 1,
    .gain_delay_frame = 1,
    .color_type = SENSOR_COLOR,

    .integration_time_increment = 0.000005025 * 4,
    .gain_increment = IMX335_AGAIN_STEP,

    .max_long_integraion_line = 7460,
    .min_long_integraion_line = 64,

    .max_integraion_line = 464,
    .min_integraion_line = 4,

    .max_vs_integraion_line = 464,
    .min_vs_integraion_line = 4,

    .max_long_integraion_time = 0.000005025 * 7460,
    .min_long_integraion_time = 0.000005025 * 64,

    .max_integraion_time = 0.000005025 * 464,
    .min_integraion_time = 0.000005025 * 4,

    .max_vs_integraion_time = 0.000005025 * 464,
    .min_vs_integraion_time = 0.000005025 * 4,

    .cur_long_integration_time = 0.0,
    .cur_integration_time = 0.0,
    .cur_vs_integration_time = 0.0,

    .cur_long_again = 1.0,
    .cur_long_dgain = 1.0,
    .cur_again = 1.0,
    .cur_dgain = 1.0,
    .cur_vs_again = 1.0,
    .cur_vs_dgain = 1.0,

    .a_long_gain.min = 1.0,
    .a_long_gain.max = 100.0,
    .a_long_gain.step = (1.0f / 256.0f),

    .a_gain.min = 1.0,
    .a_gain.max = 100.0,
    .a_gain.step = (1.0f / 256.0f),

    .a_vs_gain.min = 1.0,
    .a_vs_gain.max = 100.0,
    .a_vs_gain.step = (1.0f / 256.0f),

    .d_long_gain.max = 1.0,
    .d_long_gain.min = 1.0,
    .d_long_gain.step = (1.0f / 1024.0f),

    .d_gain.max = 1.0,
    .d_gain.min = 1.0,
    .d_gain.step = (1.0f / 1024.0f),

    .d_vs_gain.max = 1.0,
    .d_vs_gain.min = 1.0,
    .d_vs_gain.step = (1.0f / 1024.0f),

    .cur_fps = 25,
};

/* 3DOL: FSC = VMAX*4, line time 7.407 us. Middle is long/16, very-short is middle/16. */
static k_sensor_ae_info sensor_ae_info_dol3 = {
    .frame_length = IMX335_VMAX_DOL3 << 2,
    .cur_frame_length = IMX335_VMAX_DOL3 << 2,
    .one_line_exp_time = 0.000007407,
    .gain_accuracy = 1024,

    .min_gain = 1.0,
    .max_gain = 50.0,

    .int_time_delay_frame = 1,
    .gain_delay_frame = 1,
    .color_type = SENSOR_COLOR,

    .integration_time_increment = 0.000007407 * 6,
    .gain_increment = IMX335_AGAIN_STEP,

    .max_long_integraion_line = 15360,
    .min_long_integraion_line = 1536,

    .max_integraion_line = 960,
    .min_integraion_line = 96,

    .max_vs_integraion_line = 60,
    .min_vs_integraion_line = 6,

    .max_long_integraion_time = 0.000007407 * 15360,
    .min_long_integraion_time = 0.000007407 * 1536,

    .max_integraion_time = 0.000007407 * 960,
    .min_integraion_time = 0.000007407 * 96,

    .max_vs_integraion_time = 0.000007407 * 60,
    .min_vs_integraion_time = 0.000007407 * 6,

    .cur_long_integration_time = 0.0,
    .cur_integration_time = 0.0,
    .cur_vs_integration_time = 0.0,

    .cur_long_again = 1.0,
    .cur_long_dgain = 1.0,
    .cur_again = 1.0,
    .cur_dgain = 1.0,
    .cur_vs_again = 1.0,
    .cur_vs_dgain = 1.0,

    .a_long_gain.min = 1.0,
    .a_long_gain.max = 100.0,
    .a_long_gain.step = (1.0f / 256.0f),

    .a_gain.min = 1.0,
    .a_gain.max = 100.0,
    .a_gain.step = (1.0f / 256.0f),

    .a_vs_gain.min = 1.0,
    .a_vs_gain.max = 100.0,
    .a_vs_gain.step = (1.0f / 256.0f),

    .d_long_gain.max = 1.0,
    .d_long_gain.min = 1.0,
    .d_long_gain.step = (1.0f / 1024.0f),

    .d_gain.max = 1.0,
    .d_gain.min = 1.0,
    .d_gain.step = (1.0f / 1024.0f),

    .d_vs_gain.max = 1.0,
    .d_vs_gain.min = 1.0,
    .d_vs_gain.step = (1.0f / 1024.0f),

    .cur_fps = 7,
};

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    #include "sensor_csi0_mode_list.c"
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    #include "sensor_csi1_mode_list.c"
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    #include "sensor_csi2_mode_list.c"
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2

static k_s32 _sensor_read_chip_id_r(struct sensor_driver_dev *dev, k_u32 *chip_id)
{
    k_s32 ret = 0;
    k_u16 id = 0;

    const k_s32 pwd_gpio = dev->pwd_gpio;
    const k_s32 reset_gpio = dev->reset_gpio;

    pr_info("%s enter, %s\n", __func__, dev->sensor_name);

    if(NULL == dev->i2c_info.i2c_bus) {
        pr_err("%s no i2c bus\n", dev->i2c_info.i2c_bus);
        return -1;
    }

    if(0 <= reset_gpio) {
        kd_pin_mode(reset_gpio, GPIO_DM_OUTPUT);
        kd_pin_write(reset_gpio, GPIO_PV_HIGH);
    }
    rt_thread_mdelay(1); // wait reset stable.

    ret = sensor_reg_read(&dev->i2c_info, IMX335_REG_CHIP_ID, &id);

    if(chip_id) {
        *chip_id = id;
        pr_info("%s chip id 0x%x\n", __func__, *chip_id);
    }

    return ret;
}

/* Sensor functions **********************************************************/
static int _sensor_power_state_set(struct sensor_driver_dev *dev, k_s32 on, k_u32 delay)
{
    const k_s32 pwd_gpio = dev->pwd_gpio;
    const k_s32 reset_gpio = dev->reset_gpio;

    pr_info("%s enter, %s\n", __func__, dev->sensor_name);

    if(0x00 > reset_gpio) {
        return 0;
    }

    if(-1 != pwd_gpio) {
        kd_pin_mode(pwd_gpio, GPIO_DM_OUTPUT);
        kd_pin_write(pwd_gpio, GPIO_PV_LOW);
    }

    kd_pin_mode(reset_gpio, GPIO_DM_OUTPUT);

    if (on) {
        kd_pin_write(reset_gpio, GPIO_PV_HIGH);
        rt_thread_mdelay(delay);
        kd_pin_write(reset_gpio, GPIO_PV_LOW);
        rt_thread_mdelay(delay);
        kd_pin_write(reset_gpio, GPIO_PV_HIGH);
        rt_thread_mdelay(IMX335_POWER_STABLE_DELAY_MS);
    } else {
        kd_pin_write(reset_gpio, GPIO_PV_LOW);
    }

    return 0;
}

static k_s32 sensor_power_impl(void *ctx, k_s32 on)
{
    k_s32 ret = 0;
    struct sensor_driver_dev *dev = ctx;

    pr_info("%s enter, %s\n", __func__, dev->sensor_name);

    if (on) {
        if (dev->power_flag) {
            dev->init_flag = K_TRUE;
            return 0;
        }

        ret = _sensor_power_state_set(dev, K_TRUE, IMX335_POWER_DELAY_MS);
        if (!ret) {
            dev->power_flag = K_TRUE;
            dev->init_flag = K_TRUE;
        }
        return ret;
    }

    if (dev->power_flag) {
        ret |= _sensor_power_state_set(dev, K_FALSE, IMX335_POWER_DELAY_MS);
    }

    dev->power_flag = K_FALSE;
    dev->init_flag = K_FALSE;
    dev->mode_init_flag = K_FALSE;

    return ret;
}

static k_s32 sensor_init_impl(void *ctx, k_sensor_mode mode)
{
    k_s32 i = 0;
    k_s32 ret = 0;

    struct sensor_driver_dev *dev = ctx;
    k_sensor_mode *current_mode = &dev->current_sensor_mode;

    k_vicap_sensor_type type = mode.sensor_type;

    pr_info("%s enter, sensor_type:%d %s\n", __func__, type, dev->sensor_name);

    memset(current_mode, 0, sizeof(k_sensor_mode));

    for(k_u32 i = 0; i < dev->mode_count; i++) {
        if(dev->sensor_mode_list[i].sensor_type == type) {
            memcpy(current_mode, &dev->sensor_mode_list[i], sizeof(k_sensor_mode));
            memcpy(&current_mode->ae_info, current_mode->sensor_ae_info, sizeof(k_sensor_ae_info));
            break;
        }
    }

    if (NULL == current_mode->reg_list) {
        pr_err("%s, can not init for sensor type %d\n", __func__, type);
        return -1;
    }

    /* Mirror / flip (same flow as gc2093): init table leaves 304e/304f=0, override here */
    k_sensor_reg sensor_mirror_reg_list[] = {
        { IMX335_REG_HREVERSE, 0x00 },
        { IMX335_REG_VREVERSE, 0x00 },
        { REG_NULL, 0x00 },
    };
    switch (dev->mirror_setting.mirror) {
    case VICAP_MIRROR_NONE:
        sensor_mirror_reg_list[0].val = 0x00;
        sensor_mirror_reg_list[1].val = 0x00;
        current_mode->bayer_pattern = BAYER_PAT_RGGB;
        break;
    case VICAP_MIRROR_HOR:
        sensor_mirror_reg_list[0].val = 0x01;
        sensor_mirror_reg_list[1].val = 0x00;
        current_mode->bayer_pattern = BAYER_PAT_RGGB;
        break;
    case VICAP_MIRROR_VER:
        sensor_mirror_reg_list[0].val = 0x00;
        sensor_mirror_reg_list[1].val = 0x01;
        current_mode->bayer_pattern = BAYER_PAT_RGGB;
        break;
    case VICAP_MIRROR_BOTH:
        sensor_mirror_reg_list[0].val = 0x01;
        sensor_mirror_reg_list[1].val = 0x01;
        current_mode->bayer_pattern = BAYER_PAT_RGGB;
        break;
    default:
        pr_err("%s, not support mirror setting %d\n", __func__, dev->mirror_setting.mirror);
        break;
    }

    ret = sensor_reg_list_write(&dev->i2c_info, current_mode->reg_list);
    ret |= sensor_reg_list_write(&dev->i2c_info, sensor_mirror_reg_list);

    current_mode->sensor_again = 0;
    current_mode->et_line = 0;

    k_u16 again_h, again_l;
    float again = 0, dgain = 0;

    ret = sensor_reg_read(&dev->i2c_info,  IMX335_REG_AGAIN_L, &again_l);
    ret = sensor_reg_read(&dev->i2c_info,  IMX335_REG_AGAIN_H, &again_h);

    //again = (float)((again_h & 0x07)<<8 | again_l) * 0.015f;
    //again = powf(10, again);
    uint16_t reg_val = ((again_h & 0x07) << 8) | again_l;
    float dB = reg_val * 0.3f;
    again = powf(10, dB / 20.0f);

    dgain = 1.0;
    current_mode->ae_info.cur_again      = again;
    current_mode->ae_info.cur_long_again = again;
    current_mode->ae_info.cur_vs_again   = again;
    current_mode->ae_info.cur_dgain      = dgain;
    current_mode->ae_info.cur_long_dgain = dgain;
    current_mode->ae_info.cur_vs_dgain   = dgain;
    current_mode->ae_info.cur_gain = again * dgain;
    current_mode->ae_info.cur_long_gain = current_mode->ae_info.cur_gain;
    current_mode->ae_info.cur_vs_gain = current_mode->ae_info.cur_gain;

    if(current_mode->hdr_mode == SENSOR_MODE_LINEAR) {
        k_u16 SHR0_m, SHR0_l;
        k_u32 exp_time;
        ret = sensor_reg_read(&dev->i2c_info, IMX335_REG_SHR0_L, &SHR0_l);
        ret |= sensor_reg_read(&dev->i2c_info, IMX335_REG_SHR0_M, &SHR0_m);
        exp_time = IMX335_VMAX_LINEAR - ((SHR0_m <<8) | SHR0_l);

        current_mode->ae_info.cur_integration_time =  current_mode->ae_info.one_line_exp_time * exp_time;
    } else if (current_mode->hdr_mode == SENSOR_MODE_HDR_STITCH &&
               current_mode->stitching_mode == SENSOR_STITCHING_L_AND_S) {
        k_u16 SHR0_m, SHR0_l;
        k_u16 SHR1_m, SHR1_l;
        k_u16 RHS1_m, RHS1_l;
        k_u32 exp_time, exp_shorttime;

        ret = sensor_reg_read(&dev->i2c_info, IMX335_REG_SHR0_L, &SHR0_l);
        ret |= sensor_reg_read(&dev->i2c_info, IMX335_REG_SHR0_M, &SHR0_m);
        exp_time = current_mode->ae_info.frame_length - ((SHR0_m << 8) | SHR0_l);
        current_mode->ae_info.cur_long_integration_time = current_mode->ae_info.one_line_exp_time * exp_time;

        ret = sensor_reg_read(&dev->i2c_info, IMX335_REG_SHR1_L, &SHR1_l);
        ret |= sensor_reg_read(&dev->i2c_info, IMX335_REG_SHR1_M, &SHR1_m);
        ret = sensor_reg_read(&dev->i2c_info, IMX335_REG_RHS1_L, &RHS1_l);
        ret |= sensor_reg_read(&dev->i2c_info, IMX335_REG_RHS1_M, &RHS1_m);
        exp_shorttime = ((RHS1_m << 8) | RHS1_l) - ((SHR1_m << 8) | SHR1_l);
        current_mode->ae_info.cur_integration_time = current_mode->ae_info.one_line_exp_time * exp_shorttime;
    } else if (current_mode->hdr_mode == SENSOR_MODE_HDR_STITCH &&
               current_mode->stitching_mode == SENSOR_STITCHING_3DOL) {
        k_u16 SHR0_m, SHR0_l;
        k_u16 SHR1_m, SHR1_l;
        k_u16 SHR2_m, SHR2_l;
        k_u16 RHS1_m, RHS1_l;
        k_u16 RHS2_m, RHS2_l;
        k_u32 exp_time, exp_shorttime, exp_vstime;

        ret = sensor_reg_read(&dev->i2c_info, IMX335_REG_SHR0_L, &SHR0_l);
        ret |= sensor_reg_read(&dev->i2c_info, IMX335_REG_SHR0_M, &SHR0_m);
        exp_time = current_mode->ae_info.frame_length - ((SHR0_m << 8) | SHR0_l);
        current_mode->ae_info.cur_long_integration_time = current_mode->ae_info.one_line_exp_time * exp_time;

        ret = sensor_reg_read(&dev->i2c_info, IMX335_REG_SHR1_L, &SHR1_l);
        ret |= sensor_reg_read(&dev->i2c_info, IMX335_REG_SHR1_M, &SHR1_m);
        ret = sensor_reg_read(&dev->i2c_info, IMX335_REG_RHS1_L, &RHS1_l);
        ret |= sensor_reg_read(&dev->i2c_info, IMX335_REG_RHS1_M, &RHS1_m);
        exp_shorttime = ((RHS1_m << 8) | RHS1_l) - ((SHR1_m << 8) | SHR1_l);
        current_mode->ae_info.cur_integration_time = current_mode->ae_info.one_line_exp_time * exp_shorttime;

        ret = sensor_reg_read(&dev->i2c_info, IMX335_REG_SHR2_L, &SHR2_l);
        ret |= sensor_reg_read(&dev->i2c_info, IMX335_REG_SHR2_M, &SHR2_m);
        ret = sensor_reg_read(&dev->i2c_info, IMX335_REG_RHS2_L, &RHS2_l);
        ret |= sensor_reg_read(&dev->i2c_info, IMX335_REG_RHS2_M, &RHS2_m);
        exp_vstime = ((RHS2_m << 8) | RHS2_l) - ((SHR2_m << 8) | SHR2_l);
        current_mode->ae_info.cur_vs_integration_time = current_mode->ae_info.one_line_exp_time * exp_vstime;
    } else {
        pr_err("%s, unsupport hdr_mode.\n", __func__);
    }
/* #endregion */
dev->init_flag = K_TRUE;

    return ret;
}

static k_s32 sensor_get_chip_id_impl(void *ctx, k_u32 *chip_id)
{
    k_s32 ret = 0;
    struct sensor_driver_dev *dev = ctx;

    pr_info("%s enter, %s\n", __func__, dev->sensor_name);

    ret = _sensor_read_chip_id_r(dev, chip_id);

    if(ret) {
        pr_err("%s, iic read chip id err \n", __func__);
    }

    return ret;
}

static k_s32 sensor_get_mode_impl(void *ctx, k_sensor_mode *mode)
{
    struct sensor_driver_dev *dev = ctx;
    const k_vicap_sensor_type type = mode->sensor_type;
    k_sensor_mode *current_mode = &dev->current_sensor_mode;

    pr_info("%s enter, sensor_type(%d) %s\n", __func__, mode->sensor_type, dev->sensor_name);

    if(type == current_mode->sensor_type) {
        memcpy(mode, current_mode, sizeof(k_sensor_mode));
        return 0;
    }

    for(k_u32 i = 0; i < dev->mode_count; i++) {
        if(type == dev->sensor_mode_list[i].sensor_type) {
            memcpy(current_mode, &dev->sensor_mode_list[i], sizeof(k_sensor_mode));
            memcpy(&current_mode->ae_info, current_mode->sensor_ae_info, sizeof(k_sensor_ae_info));

            memcpy(mode, current_mode, sizeof(k_sensor_mode));
            return 0;
        }
    }

    pr_info("%s, the mode not exist.\n", __func__);

    return -1;
}

static k_s32 sensor_set_mode_impl(void *ctx, k_sensor_mode mode)
{
    k_s32 ret = 0;
    struct sensor_driver_dev *dev = ctx;
    (void)dev;

    pr_info("%s enter, %s\n", __func__, dev->sensor_name);

    return ret;
}

static k_s32 sensor_enum_mode_impl(void *ctx, k_sensor_enum_mode *enum_mode)
{
    k_s32 ret = 0;
    struct sensor_driver_dev *dev = ctx;
    (void)dev;

    pr_info("%s enter, %s\n", __func__, dev->sensor_name);
    memset(enum_mode, 0, sizeof(k_sensor_enum_mode));

    return ret;
}

static k_s32 sensor_get_caps_impl(void *ctx, k_sensor_caps *caps)
{
    k_s32 ret = 0;
    struct sensor_driver_dev *dev = ctx;
    k_sensor_mode *current_mode = &dev->current_sensor_mode;

    pr_info("%s enter, %s\n", __func__, dev->sensor_name);
    memset(caps, 0, sizeof(k_sensor_caps));

    caps->bit_width = current_mode->bit_width;
    caps->bayer_pattern = current_mode->bayer_pattern;
    caps->resolution.width = current_mode->size.width;
    caps->resolution.height = current_mode->size.height;

    return ret;
}

static k_s32 sensor_conn_check_impl(void *ctx, k_s32 *conn)
{
    k_s32 ret = 0;
    struct sensor_driver_dev *dev = ctx;
    (void)dev;

    pr_info("%s enter, %s\n", __func__, dev->sensor_name);
    *conn = 1;

    return ret;
}

static k_s32 sensor_set_stream_impl(void *ctx, k_s32 enable)
{
    k_s32 ret = 0;
    struct sensor_driver_dev *dev = ctx;

    pr_info("%s enter, enable(%d) %s\n", __func__, enable, dev->sensor_name);

    if (enable) {
        ret = sensor_reg_write(&dev->i2c_info, IMX335_REG_MODE_SELECT, IMX335_MODE_STREAMING);
    } else {
        ret = sensor_reg_write(&dev->i2c_info, IMX335_REG_MODE_SELECT, IMX335_MODE_STANDBY);
    }
    pr_info("%s exit, ret(%d)\n", __func__, ret);

    return ret;
}

static k_s32 sensor_get_again_impl(void *ctx, k_sensor_gain *gain)
{
    k_s32 ret = 0;

    struct sensor_driver_dev *dev = ctx;
    k_sensor_mode *current_mode = &dev->current_sensor_mode;

    pr_info("%s enter, %s\n", __func__, dev->sensor_name);

    if (current_mode->hdr_mode == SENSOR_MODE_LINEAR) {
        gain->gain[SENSOR_LINEAR_PARAS] = current_mode->ae_info.cur_again;
    } else if (current_mode->hdr_mode == SENSOR_MODE_HDR_STITCH &&
               current_mode->stitching_mode == SENSOR_STITCHING_L_AND_S) {
        gain->gain[SENSOR_DUAL_EXP_L_PARAS] = current_mode->ae_info.cur_long_again;
        gain->gain[SENSOR_DUAL_EXP_S_PARAS] = current_mode->ae_info.cur_again;
    } else if (current_mode->hdr_mode == SENSOR_MODE_HDR_STITCH &&
               current_mode->stitching_mode == SENSOR_STITCHING_3DOL) {
        gain->gain[SENSOR_TRI_EXP_L_PARAS] = current_mode->ae_info.cur_long_again;
        gain->gain[SENSOR_TRI_EXP_S_PARAS] = current_mode->ae_info.cur_again;
        gain->gain[SENSOR_TRI_EXP_VS_PARAS] = current_mode->ae_info.cur_vs_again;
    } else {
        pr_err("%s, unsupport exposure frame.\n", __func__);
        return -1;
    }

    return ret;
}

static k_s32 sensor_set_again_impl(void* ctx, k_sensor_gain gain)
{
    k_s32 ret = 0;
    k_u32 again, dgain, total;
    k_u8  i;
    float SensorGain;

    struct sensor_driver_dev* dev          = ctx;
    k_sensor_mode*            current_mode = &dev->current_sensor_mode;

    pr_info("%s enter, %s\n", __func__, dev->sensor_name);

    /* AE keeps the gain at or below a_gain.max (4.0) to limit noise; manual gain may go higher */

    if (current_mode->hdr_mode == SENSOR_MODE_LINEAR) {
        float target_gain = gain.gain[SENSOR_LINEAR_PARAS];
        if (target_gain < 1.0f)
            target_gain = 1.0f;
        again = (k_u16)((20.0f * log10f(target_gain)) / 0.3f);
        if (current_mode->sensor_again != again) {
            ret = sensor_reg_write(&dev->i2c_info, IMX335_REG_AGAIN_L, (again & 0xff));
            ret |= sensor_reg_write(&dev->i2c_info, IMX335_REG_AGAIN_H, (again & 0x0700) >> 8);
            current_mode->sensor_again = again;
            // rt_kprintf("%s target_gain %d again: %u\n", __func__, (k_u32)(target_gain*1000), again);
            current_mode->ae_info.cur_again      = powf(10.0f, ((float)again * 0.3f) / 20.0f);
            current_mode->ae_info.cur_long_again = current_mode->ae_info.cur_again;
            current_mode->ae_info.cur_vs_again   = current_mode->ae_info.cur_again;
            current_mode->ae_info.cur_gain       = current_mode->ae_info.cur_again * current_mode->ae_info.cur_dgain;
            current_mode->ae_info.cur_long_gain  = current_mode->ae_info.cur_gain;
            current_mode->ae_info.cur_vs_gain    = current_mode->ae_info.cur_gain;
        }
    } else if (current_mode->hdr_mode == SENSOR_MODE_HDR_STITCH) {
        again = (k_u16)(log10f(gain.gain[SENSOR_DUAL_EXP_L_PARAS]) * 200.0f / 3.0f + 0.5f); // 20*log(gain)*10/3
        ret   = sensor_reg_write(&dev->i2c_info, IMX335_REG_AGAIN_L, (again & 0xff));
        ret |= sensor_reg_write(&dev->i2c_info, IMX335_REG_AGAIN_H, (again & 0x0700) >> 8);

        SensorGain                           = (float)(again) * 0.015f; // db value/20,(RegVal * 3/10)/20
        current_mode->ae_info.cur_long_again = powf(10, SensorGain);

        // again = (k_u32)(gain.gain[SENSOR_DUAL_EXP_S_PARAS] * 16);
        //  TODO
        // current_mode->ae_info.cur_vs_again = again / 16.0f;
        current_mode->ae_info.cur_again    = current_mode->ae_info.cur_long_again;
        current_mode->ae_info.cur_vs_again = current_mode->ae_info.cur_long_again;
    } else {
        pr_err("%s, unsupport hdr_mode.\n", __func__);
        return -1;
    }
    // pr_debug("%s, hdr_mode(%d), cur_again(%u)\n", __func__, current_mode->hdr_mode, (k_u32)(current_mode->ae_info.cur_again *
    // 1000));

    return ret;
}

static k_s32 sensor_get_dgain_impl(void *ctx, k_sensor_gain *gain)
{
    k_s32 ret = 0;
    struct sensor_driver_dev *dev = ctx;
    k_sensor_mode *current_mode = &dev->current_sensor_mode;

    pr_info("%s enter, %s\n", __func__, dev->sensor_name);

    if (current_mode->hdr_mode == SENSOR_MODE_LINEAR) {
        gain->gain[SENSOR_LINEAR_PARAS] = current_mode->ae_info.cur_dgain;
    } else if (current_mode->hdr_mode == SENSOR_MODE_HDR_STITCH) {
        gain->gain[SENSOR_DUAL_EXP_L_PARAS] = current_mode->ae_info.cur_dgain;
        gain->gain[SENSOR_DUAL_EXP_S_PARAS] = current_mode->ae_info.cur_vs_dgain;
    } else {
        pr_err("%s, unsupport exposure frame.\n", __func__);
        return -1;
    }

    return ret;
}

static k_s32 sensor_set_dgain_impl(void *ctx, k_sensor_gain gain)
{
    k_s32 ret = 0;
    k_u32 dgain;
    struct sensor_driver_dev *dev = ctx;
    k_sensor_mode *current_mode = &dev->current_sensor_mode;

    pr_info("%s enter, hdr_mode(%d) %s\n", __func__, current_mode->hdr_mode, dev->sensor_name);

    if (current_mode->hdr_mode == SENSOR_MODE_LINEAR) {
        dgain = (k_u32)(gain.gain[SENSOR_LINEAR_PARAS] * 1024);
        current_mode->ae_info.cur_dgain = dgain / 1024.0f;
    } else if (current_mode->hdr_mode == SENSOR_MODE_HDR_STITCH) {
        dgain = (k_u32)(gain.gain[SENSOR_DUAL_EXP_L_PARAS] * 1024);
        current_mode->ae_info.cur_long_dgain = dgain / 1024.0f;

        //dgain = (k_u32)(gain.gain[SENSOR_DUAL_EXP_S_PARAS] * 1024);
        // TODO wirte vs gain register
        current_mode->ae_info.cur_dgain = current_mode->ae_info.cur_long_dgain;
        current_mode->ae_info.cur_vs_dgain = current_mode->ae_info.cur_long_dgain;
    } else {
        pr_err("%s, unsupport hdr_mode.\n", __func__);
        return -1;
    }
    current_mode->ae_info.cur_gain = current_mode->ae_info.cur_again * current_mode->ae_info.cur_dgain;
    current_mode->ae_info.cur_long_gain = current_mode->ae_info.cur_gain;
    current_mode->ae_info.cur_vs_gain = current_mode->ae_info.cur_gain;

    pr_debug("%s,cur_gain(%d)\n", __func__, (k_u32)(current_mode->ae_info.cur_gain * 10000));

    return ret;
}

static k_s32 sensor_get_intg_time_impl(void *ctx, k_sensor_intg_time *time)
{
    k_s32 ret = 0;
    struct sensor_driver_dev *dev = ctx;
    k_sensor_mode *current_mode = &dev->current_sensor_mode;

    pr_info("%s enter, %s\n", __func__, dev->sensor_name);

    if (current_mode->hdr_mode == SENSOR_MODE_LINEAR) {
        time->intg_time[SENSOR_LINEAR_PARAS] = current_mode->ae_info.cur_integration_time;
    } else if (current_mode->hdr_mode == SENSOR_MODE_HDR_STITCH &&
               current_mode->stitching_mode == SENSOR_STITCHING_L_AND_S) {
        time->intg_time[SENSOR_DUAL_EXP_L_PARAS] = current_mode->ae_info.cur_long_integration_time;
        time->intg_time[SENSOR_DUAL_EXP_S_PARAS] = current_mode->ae_info.cur_integration_time;
    } else if (current_mode->hdr_mode == SENSOR_MODE_HDR_STITCH &&
               current_mode->stitching_mode == SENSOR_STITCHING_3DOL) {
        time->intg_time[SENSOR_TRI_EXP_L_PARAS] = current_mode->ae_info.cur_long_integration_time;
        time->intg_time[SENSOR_TRI_EXP_S_PARAS] = current_mode->ae_info.cur_integration_time;
        time->intg_time[SENSOR_TRI_EXP_VS_PARAS] = current_mode->ae_info.cur_vs_integration_time;
    } else {
        pr_err("%s, unsupport hdr_mode.\n", __func__);
        return -1;
    }

    return ret;
}

/* exposure time -> lines, clamped to [0, 0xffff] before the float-to-int conversion;
 * the callers then clamp to the mode's line limits as before */
static k_u16 imx335_time_to_line(float t, float line_time)
{
    float lines;

    if (!(line_time > 0.0f))
        return 0;
    lines = t / line_time;
    if (!(lines >= 0.0f))           /* also catches NaN */
        return 0;
    if (lines > 65535.0f)
        return 0xffff;
    return (k_u16)lines;
}

static k_s32 sensor_set_intg_time_impl(void *ctx, k_sensor_intg_time time)
{
    k_s32 ret = 0;
    k_u16 exp_line = 0;
    float integraion_time = 0;
    struct sensor_driver_dev *dev = ctx;
    k_sensor_mode *current_mode = &dev->current_sensor_mode;

    k_u16 exp_reg = 0;
    k_u16 exp_reg_l = 0;

    pr_info("%s enter, %s\n", __func__, dev->sensor_name);

if (current_mode->hdr_mode == SENSOR_MODE_LINEAR) {
    integraion_time = time.intg_time[SENSOR_LINEAR_PARAS];
    exp_line = imx335_time_to_line(integraion_time, current_mode->ae_info.one_line_exp_time);
    exp_line = MIN(current_mode->ae_info.max_integraion_line, MAX(current_mode->ae_info.min_integraion_line, exp_line));
    if (current_mode->et_line != exp_line) {
        k_u16 SHR0 = IMX335_VMAX_LINEAR - exp_line;
        ret = sensor_reg_write(&dev->i2c_info, IMX335_REG_SHR0_L, SHR0 & 0xff);
        ret |= sensor_reg_write(&dev->i2c_info, IMX335_REG_SHR0_M, (SHR0 >> 8) & 0xff);
        current_mode->et_line = exp_line;
        current_mode->ae_info.cur_integration_time = (float)current_mode->et_line * current_mode->ae_info.one_line_exp_time;
        //rt_kprintf("cur_integration_time: %d et_line:%u\n", (k_u32)(current_mode->ae_info.cur_integration_time*1000000), exp_line);
    }
} else if (current_mode->hdr_mode == SENSOR_MODE_HDR_STITCH) {
        k_u16 exp_s_line = 0;
        k_u16 exp_vs_line = 0;

        integraion_time = time.intg_time[SENSOR_DUAL_EXP_L_PARAS];
        exp_line = imx335_time_to_line(integraion_time, current_mode->ae_info.one_line_exp_time);
        exp_line = MIN(current_mode->ae_info.max_long_integraion_line,
                       MAX(current_mode->ae_info.min_long_integraion_line, exp_line));

        if (current_mode->stitching_mode == SENSOR_STITCHING_L_AND_S) {
            float temp;
            exp_line = ((exp_line + 2) >> 2) << 2;
            temp = (float)exp_line / (4.0f * DOL2_ratio);
            exp_s_line = ((k_u16)(temp + 0.5f)) << 2;
            exp_s_line = MIN(current_mode->ae_info.max_integraion_line,
                             MAX(current_mode->ae_info.min_integraion_line, exp_s_line));
            if (current_mode->et_line != exp_line) {
                k_u16 SHR0 = current_mode->ae_info.frame_length - exp_line;
                k_u16 SHR1 = DOL2_RHS1 - exp_s_line;
                ret = sensor_reg_write(&dev->i2c_info, IMX335_REG_SHR0_L, SHR0 & 0xff);
                ret |= sensor_reg_write(&dev->i2c_info, IMX335_REG_SHR0_M, (SHR0 >> 8) & 0xff);
                ret |= sensor_reg_write(&dev->i2c_info, IMX335_REG_SHR1_L, SHR1 & 0xff);
                ret |= sensor_reg_write(&dev->i2c_info, IMX335_REG_SHR1_M, (SHR1 >> 8) & 0xff);
                current_mode->et_line = exp_line;
            }
        } else if (current_mode->stitching_mode == SENSOR_STITCHING_3DOL) {
            float temp = (float)exp_line / 6.0f;
            exp_line = (k_u16)(temp + 0.5f) * 6;
            temp = (float)exp_line / (6.0f * DOL3_LS_ratio);
            exp_s_line = (k_u16)(temp + 0.5f) * 6;
            exp_s_line = MIN(current_mode->ae_info.max_integraion_line,
                             MAX(current_mode->ae_info.min_integraion_line, exp_s_line));
            temp = (float)exp_line / (6.0f * DOL3_LS_ratio * DOL3_VS_ratio);
            exp_vs_line = (k_u16)(temp + 0.5f) * 6;
            exp_vs_line = MIN(current_mode->ae_info.max_vs_integraion_line,
                              MAX(current_mode->ae_info.min_vs_integraion_line, exp_vs_line));
            if (current_mode->et_line != exp_line) {
                k_u16 SHR0 = current_mode->ae_info.frame_length - exp_line;
                k_u16 SHR1 = DOL3_RHS1 - exp_s_line;
                k_u16 SHR2 = DOL3_RHS2 - exp_vs_line;
                ret = sensor_reg_write(&dev->i2c_info, IMX335_REG_SHR0_L, SHR0 & 0xff);
                ret |= sensor_reg_write(&dev->i2c_info, IMX335_REG_SHR0_M, (SHR0 >> 8) & 0xff);
                ret |= sensor_reg_write(&dev->i2c_info, IMX335_REG_SHR1_L, SHR1 & 0xff);
                ret |= sensor_reg_write(&dev->i2c_info, IMX335_REG_SHR1_M, (SHR1 >> 8) & 0xff);
                ret |= sensor_reg_write(&dev->i2c_info, IMX335_REG_SHR2_L, SHR2 & 0xff);
                ret |= sensor_reg_write(&dev->i2c_info, IMX335_REG_SHR2_M, (SHR2 >> 8) & 0xff);
                current_mode->et_line = exp_line;
            }
        } else {
            pr_err("%s, unsupport stitching_mode.\n", __func__);
            return -1;
        }
        current_mode->ae_info.cur_long_integration_time = current_mode->ae_info.one_line_exp_time * exp_line;
        current_mode->ae_info.cur_integration_time = current_mode->ae_info.one_line_exp_time * exp_s_line;
        current_mode->ae_info.cur_vs_integration_time = current_mode->ae_info.one_line_exp_time * exp_vs_line;
    } else {
        pr_err("%s, unsupport hdr_mode.\n", __func__);
        return -1;
    }
// pr_debug("%s hdr_mode(%d), exp_line(%d), integraion_time(%u)\n",\
//     __func__, current_mode->hdr_mode, exp_line, (k_u32)(integraion_time * 1000000000));

    return ret;
}

static k_s32 sensor_get_exp_parm_impl(void *ctx, k_sensor_exposure_param *exp_parm)
{
    k_s32 ret = 0;
    struct sensor_driver_dev *dev = ctx;
    (void)dev;

    pr_info("%s enter, %s\n", __func__, dev->sensor_name);
    memset(exp_parm, 0, sizeof(k_sensor_exposure_param));

    return ret;
}

static k_s32 sensor_set_exp_parm_impl(void *ctx, k_sensor_exposure_param exp_parm)
{
    k_s32 ret = 0;
    struct sensor_driver_dev *dev = ctx;
    (void)dev;

    pr_info("%s enter, %s\n", __func__, dev->sensor_name);

    return ret;
}

static k_s32 sensor_get_fps_impl(void *ctx, k_u32 *fps)
{
    k_s32 ret = 0;
    struct sensor_driver_dev *dev = ctx;
    (void)dev;

    pr_info("%s enter, %s\n", __func__, dev->sensor_name);
    *fps = dev->current_sensor_mode.fps;

    return ret;
}

static k_s32 sensor_set_fps_impl(void *ctx, k_u32 fps)
{
    k_s32 ret = 0;
    struct sensor_driver_dev *dev = ctx;
    (void)dev;

    pr_info("%s enter, %s\n", __func__, dev->sensor_name);

    return ret;
}

static k_s32 sensor_get_isp_status_impl(void *ctx, k_sensor_isp_status *staus)
{
    k_s32 ret = 0;
    struct sensor_driver_dev *dev = ctx;
    (void)dev;

    pr_info("%s enter, %s\n", __func__, dev->sensor_name);
    memset(staus, 0, sizeof(k_sensor_isp_status));

    return ret;
}

static k_s32 sensor_set_blc_impl(void *ctx, k_sensor_blc blc)
{
    k_s32 ret = 0;
    struct sensor_driver_dev *dev = ctx;
    (void)dev;

    pr_info("%s enter, %s\n", __func__, dev->sensor_name);

    return ret;
}

static k_s32 sensor_set_wb_impl(void *ctx, k_sensor_white_balance wb)
{
    k_s32 ret = 0;
    struct sensor_driver_dev *dev = ctx;
    (void)dev;

    pr_info("%s enter, %s\n", __func__, dev->sensor_name);

    return ret;
}

static k_s32 sensor_get_tpg_impl(void *ctx, k_sensor_test_pattern *tpg)
{
    k_s32 ret = 0;
    struct sensor_driver_dev *dev = ctx;
    (void)dev;

    pr_info("%s enter, %s\n", __func__, dev->sensor_name);
    memset(tpg, 0, sizeof(k_sensor_test_pattern));

    return ret;
}

static k_s32 sensor_set_tpg_impl(void *ctx, k_sensor_test_pattern tpg)
{
    k_s32 ret = 0;
    struct sensor_driver_dev *dev = ctx;
    (void)dev;

    pr_info("%s enter, %s\n", __func__, dev->sensor_name);

    return ret;
}

static k_s32 sensor_get_expand_curve_impl(void *ctx, k_sensor_compand_curve *curve)
{
    k_s32 ret = 0;
    struct sensor_driver_dev *dev = ctx;
    (void)dev;

    pr_info("%s enter, %s\n", __func__, dev->sensor_name);
    memset(curve, 0, sizeof(k_sensor_compand_curve));

    return ret;
}

static k_s32 sensor_get_otp_data_impl(void *ctx, void *data)
{
    k_s32 ret = 0;
    struct sensor_driver_dev *dev = ctx;
    (void)dev;

    pr_info("%s enter, %s\n", __func__, dev->sensor_name);
    memset(data, 0, sizeof(void *));

    return ret;
}

static k_s32 sensor_mirror_set_impl(void *ctx, k_vicap_mirror_mode mirror)
{
    k_s32 ret = 0;
    struct sensor_driver_dev *dev = ctx;

    pr_info("mirror is %d , sensor tpye is %d, name is %s\n", mirror.mirror, mirror.sensor_type, dev->sensor_name);

    dev->mirror_setting = mirror;

    return ret;
}

static const k_sensor_function sensor_functions = {
    .sensor_power = sensor_power_impl,
    .sensor_init = sensor_init_impl,
    .sensor_get_chip_id = sensor_get_chip_id_impl,
    .sensor_get_mode = sensor_get_mode_impl,
    .sensor_set_mode = sensor_set_mode_impl,
    .sensor_enum_mode = sensor_enum_mode_impl,
    .sensor_get_caps = sensor_get_caps_impl,
    .sensor_conn_check = sensor_conn_check_impl,
    .sensor_set_stream = sensor_set_stream_impl,
    .sensor_get_again = sensor_get_again_impl,
    .sensor_set_again = sensor_set_again_impl,
    .sensor_get_dgain = sensor_get_dgain_impl,
    .sensor_set_dgain = sensor_set_dgain_impl,
    .sensor_get_intg_time = sensor_get_intg_time_impl,
    .sensor_set_intg_time = sensor_set_intg_time_impl,
    .sensor_get_exp_parm = sensor_get_exp_parm_impl,
    .sensor_set_exp_parm = sensor_set_exp_parm_impl,
    .sensor_get_fps = sensor_get_fps_impl,
    .sensor_set_fps = sensor_set_fps_impl,
    .sensor_get_isp_status = sensor_get_isp_status_impl,
    .sensor_set_blc = sensor_set_blc_impl,
    .sensor_set_wb = sensor_set_wb_impl,
    .sensor_get_tpg = sensor_get_tpg_impl,
    .sensor_set_tpg = sensor_set_tpg_impl,
    .sensor_get_expand_curve = sensor_get_expand_curve_impl,
    .sensor_get_otp_data = sensor_get_otp_data_impl,
    .sensor_mirror_set = sensor_mirror_set_impl,

    .sensor_set_focus_pos = sensor_autofocus_dev_set_position,
    .sensor_get_focus_pos = sensor_autofocus_dev_get_position,
    .sensor_get_foucs_cap = sensor_autofocus_dev_get_capability,
    .sensor_set_focus_power = sensor_autofocus_dev_power,
};
/*****************************************************************************/
k_s32 sensor_imx335_probe(struct k_sensor_probe_cfg *cfg, struct sensor_driver_dev *dev)
{
    k_s32 ret = 0;
    k_u32 chip_id = 0;
    const k_sensor_mode *sensor_mode = NULL;

#if defined (CONFIG_MPP_ENABLE_CSI_DEV_0)
    if(0x00 == cfg->csi_num) {
        dev->mode_count = sizeof(sensor_csi0_mode_list) / sizeof(sensor_csi0_mode_list[0]);
        dev->sensor_mode_list = &sensor_csi0_mode_list[0];
        sensor_mode = &dev->sensor_mode_list[0];
    } else
#endif // CONFIG_MPP_ENABLE_CSI_DEV_0
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_1)
    if(0x01 == cfg->csi_num) {
        dev->mode_count = sizeof(sensor_csi1_mode_list) / sizeof(sensor_csi1_mode_list[0]);
        dev->sensor_mode_list = &sensor_csi1_mode_list[0];
        sensor_mode = &dev->sensor_mode_list[0];
    } else
#endif // CONFIG_MPP_ENABLE_CSI_DEV_1
#if defined (CONFIG_MPP_ENABLE_CSI_DEV_2)
    if(0x02 == cfg->csi_num) {
        dev->mode_count = sizeof(sensor_csi2_mode_list) / sizeof(sensor_csi2_mode_list[0]);
        dev->sensor_mode_list = &sensor_csi2_mode_list[0];
        sensor_mode = &dev->sensor_mode_list[0];
    }
#endif // CONFIG_MPP_ENABLE_CSI_DEV_2

    if(0x00 == dev->mode_count) {
        goto _on_failed;
    }

    if(NULL == sensor_mode) {
        rt_kprintf("FATAL error, %s\n", __func__);
        goto _on_failed;
    }

    /* update dev */
    dev->pwd_gpio = cfg->pwd_gpio;
    dev->reset_gpio = cfg->reset_gpio;
    dev->again_hw_max = 3981.0f;   /* 72 dB, gain register 0xF0 */

    if(NULL == (dev->i2c_info.i2c_bus = rt_i2c_bus_device_find(cfg->i2c_name))) {
        rt_kprintf("Can't find %s\n", cfg->i2c_name);
        goto _on_failed;
    }
    strncpy(&dev->i2c_info.i2c_name[0], cfg->i2c_name, sizeof(dev->i2c_info.i2c_name));
    memcpy(&dev->sensor_func, &sensor_functions, sizeof(k_sensor_function));

    /* probe sensor */
    if (sensor_set_mclk(&sensor_mode->mclk_setting[0]) != K_SUCCESS)
        goto _on_failed;

    /** NEW SENSOR MODIFY START */
    snprintf(dev->sensor_name, sizeof(dev->sensor_name), "imx335_csi%d", cfg->csi_num);

    _sensor_power_state_set(dev, 1, 1);
    dev->power_flag = K_TRUE;
    dev->init_flag = K_TRUE;

    dev->i2c_info.reg_addr_size = SENSOR_REG_VALUE_16BIT;
    dev->i2c_info.reg_val_size = SENSOR_REG_VALUE_8BIT;
    dev->i2c_info.slave_addr = 0x1A; /* TYS-335-FPC-V1 */
    /* IMX675 shares the I2C address and must be probed before this fallback.
     * Some supported IMX335 modules do not return the documented ID value. */
    if(0x00 != _sensor_read_chip_id_r(dev, &chip_id)) {
           sensor_put_mclk(&sensor_mode->mclk_setting[0]);
        // rt_kprintf("imx335 read chip id failed, 0x%02x\n", chip_id);
        goto _on_failed;
    }

    sensor_autofocus_dev_probe(dev);

    if (sensor_probe_power_off(dev, &sensor_mode->mclk_setting[0]) != K_SUCCESS)
        goto _on_failed;
    /** NEW SENSOR MODIFY END */

    return 0;

_on_failed:
    memset(dev, 0, sizeof(*dev));

    return -1;
}
