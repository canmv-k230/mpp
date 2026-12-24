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

#ifndef _SENSOR_DEV_H_
#define _SENSOR_DEV_H_

#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <rtthread.h>
#include <ioremap.h>
#include <rthw.h>
#include <drivers/i2c.h>
#include "lwp_user_mm.h"
#include "k_type.h"
#include "k_sensor_comm.h"
#include "k_vicap_comm.h"

#ifndef CANMV_SENSOR_POWER_RESET_DELAY_MS
#define CANMV_SENSOR_POWER_RESET_DELAY_MS       (5)
#endif

#ifndef CANMV_SENSOR_POWER_STABLE_DELAY_MS
#define CANMV_SENSOR_POWER_STABLE_DELAY_MS      (20)
#endif

typedef struct {
    k_s32 (*sensor_power) (void *ctx, k_s32 on);
    k_s32 (*sensor_init) (void *ctx, k_sensor_mode mode);
    k_s32 (*sensor_get_chip_id)(void *ctx, k_u32 *chip_id);
    k_s32 (*sensor_get_mode)(void *ctx, k_sensor_mode *mode);
    k_s32 (*sensor_set_mode)(void *ctx, k_sensor_mode mode);
    k_s32 (*sensor_enum_mode)(void *ctx, k_sensor_enum_mode *enum_mode);
    k_s32 (*sensor_get_caps)(void *ctx, k_sensor_caps *caps);
    k_s32 (*sensor_conn_check)(void *ctx, k_s32 *conn);
    k_s32 (*sensor_set_stream)(void *ctx, k_s32 enable);
    k_s32 (*sensor_get_again)(void *ctx, k_sensor_gain *gain);
    k_s32 (*sensor_set_again)(void *ctx, k_sensor_gain gain);
    k_s32 (*sensor_get_dgain)(void *ctx, k_sensor_gain *gain);
    k_s32 (*sensor_set_dgain)(void *ctx, k_sensor_gain gain);
    k_s32 (*sensor_get_intg_time)(void *ctx, k_sensor_intg_time *time);
    k_s32 (*sensor_set_intg_time)(void *ctx, k_sensor_intg_time time);
    k_s32 (*sensor_get_exp_parm)(void *ctx, k_sensor_exposure_param *exp_parm);
    k_s32 (*sensor_set_exp_parm)(void *ctx, k_sensor_exposure_param exp_parm);
    k_s32 (*sensor_get_fps)(void *ctx, k_u32 *fps);
    k_s32 (*sensor_set_fps)(void *ctx, k_u32 fps);
    k_s32 (*sensor_get_isp_status)(void *ctx, k_sensor_isp_status *staus);
    k_s32 (*sensor_set_blc)(void *ctx, k_sensor_blc blc);
    k_s32 (*sensor_set_wb)(void *ctx, k_sensor_white_balance wb);
    k_s32 (*sensor_get_tpg)(void *ctx, k_sensor_test_pattern *tpg);
    k_s32 (*sensor_set_tpg)(void *ctx, k_sensor_test_pattern tpg);
    k_s32 (*sensor_get_expand_curve)(void *ctx, k_sensor_compand_curve *curve);
    k_s32 (*sensor_get_otp_data)(void *ctx, void *data);
    k_s32 (*sensor_set_otp_data)(void *ctx, void *data);
    k_s32 (*sensor_mirror_set)(void *ctx, k_vicap_mirror_mode mirror);

    k_s32 (*sensor_set_focus_pos)(void *ctx, k_sensor_focus_pos *data);
    k_s32 (*sensor_get_focus_pos)(void *ctx, k_sensor_focus_pos *data);
    k_s32 (*sensor_get_foucs_cap)(void *ctx, k_sensor_autofocus_caps *caps);
    k_s32 (*sensor_set_focus_power)(void *ctx, int on_off);
    k_s32 (*sensor_get_exposure_time_range)(void *ctx, k_sensor_exposure_time_range *range);
    k_s32 (*sensor_get_gain_range)(void *ctx, k_sensor_gain_info *range);
    k_s32 (*sensor_ircut_set)(void *ctx, k_ircut_mode mode);
    k_s32 (*sensor_ircut_get)(void *ctx, k_ircut_mode *mode);
} k_sensor_function;

typedef struct {
    const char *drv_name;

    int (*probe)(void *ctx);
    int (*set_position)(void *ctx, k_sensor_focus_pos *pos);
    int (*get_position)(void *ctx, k_sensor_focus_pos *pos);
    int (*get_capability)(void *ctx, k_sensor_autofocus_caps *caps);
    int (*power)(void *ctx, int on_off);
} k_sensor_af_dev;     /* driver ops only, always const; per-device state lives in sensor_driver_dev::af_state */

typedef struct {
    struct rt_i2c_bus_device *i2c_bus;
    char i2c_name[16];
    k_u16 slave_addr;
    k_sensor_reg_bits reg_addr_size;
    k_sensor_reg_bits reg_val_size;
} k_sensor_i2c_info;

struct k_sensor_probe_cfg {
    int csi_num;
    bool use_bridge;
    const char *i2c_name;
    k_s32 pwd_gpio;
    k_s32 reset_gpio;
    k_ircut_ctrl_type ircut_type;
    k_s32 ircut_gpio;
    k_u32 ircut_color_level;
    k_s32 ircut_open_gpio;
    k_s32 ircut_close_gpio;
    k_u32 ircut_pulse_ms;
    k_u32 ircut_idle_level;
};

struct sensor_driver_dev {
    struct rt_device  parent;
    struct rt_mutex   sensor_mutex;

    /* hardware related */
    k_s32 pwd_gpio;                 /**< set by probe function, if value is < 0, indicate not use power pin */
    k_s32 reset_gpio;               /**< set by probe function, if value is < 0, indicate not use reset pin */
    k_sensor_i2c_info i2c_info;     /**< set by probe function */
    float again_hw_max;             /**< set by probe function, gain limit of the sensor register for manual
                                         gain above the AE limit; 0: ae_info.a_gain.max is the limit */

    /* generated when probe */
    k_char sensor_name[SENSOR_NAME_MAX_LEN];         /**< generated by probe function */
    k_sensor_function sensor_func;  /** copied from driver template by probe function */

    k_u32 mode_count;                               /**< generated from driver template by probe function */
    const k_sensor_mode *sensor_mode_list;          /**< generated from driver template by probe function */

    /* runtime related */
    k_bool init_flag;                   /**< if set, indicated the driver have init the device */
    k_bool power_flag;                  /**< if set, indicated the sensor has been powered on */
    k_bool mode_init_flag;              /**< if set, indicated current_sensor_mode was applied to hardware */
    k_vicap_mirror_mode mirror_setting; /**< sensor mirrot setting, should apply when init sensor */

    k_sensor_mode current_sensor_mode;

    const k_sensor_af_dev *af_dev;
    struct {
        k_u16 pos;                  /* last lens position written to the AF motor */
        k_bool valid;               /* AF motor powered on and pos is meaningful */
    } af_state;                     /* reset by sensor_autofocus_dev_probe() */

    k_sensor_ircut_caps ircut;      /* filled from CSI board config after probe */
    k_ircut_mode ircut_mode;        /* last mode applied by sensor_ircut_set */
    const struct sensor_bridge_driver *bridge;
};

#define SENSOR_CSI_COUNT 3
extern struct sensor_driver_dev g_sensor_drv[SENSOR_CSI_COUNT];

k_s32 sensor_set_mclk(const k_sensor_mclk_setting *setting);
k_s32 sensor_put_mclk(const k_sensor_mclk_setting *setting);
k_s32 sensor_probe_power_off(struct sensor_driver_dev *dev,
    const k_sensor_mclk_setting *setting);

k_s32 sensor_reg_read(k_sensor_i2c_info *i2c_info, k_u16 reg_addr, k_u16 *buf);
k_s32 sensor_reg_write(k_sensor_i2c_info *i2c_info, k_u16 reg_addr, k_u16 reg_val);
k_s32 sensor_reg_list_read(k_sensor_i2c_info *i2c_info, const k_sensor_reg *reg_list);
k_s32 sensor_reg_list_write(k_sensor_i2c_info *i2c_info, const k_sensor_reg *reg_list);
k_s32 sensor_priv_ioctl(struct sensor_driver_dev *dev, k_u32 cmd, void *args);

// sensor probe functions
typedef k_s32 (*sensor_probe_impl)(struct k_sensor_probe_cfg *, struct sensor_driver_dev *);

extern k_s32 sensor_gc2093_probe(struct k_sensor_probe_cfg *cfg, struct sensor_driver_dev *dev);
extern k_s32 sensor_ov5647_probe(struct k_sensor_probe_cfg *cfg, struct sensor_driver_dev *dev);
extern k_s32 sensor_imx335_probe(struct k_sensor_probe_cfg *cfg, struct sensor_driver_dev *dev);
extern k_s32 sensor_imx415_probe(struct k_sensor_probe_cfg *cfg, struct sensor_driver_dev *dev);
extern k_s32 sensor_imx290_probe(struct k_sensor_probe_cfg *cfg, struct sensor_driver_dev *dev);
extern k_s32 sensor_sc132gs_probe(struct k_sensor_probe_cfg *cfg, struct sensor_driver_dev *dev);
extern k_s32 sensor_ov9732_probe(struct k_sensor_probe_cfg *cfg, struct sensor_driver_dev *dev);
extern k_s32 sensor_ov9286_probe(struct k_sensor_probe_cfg *cfg, struct sensor_driver_dev *dev);
extern k_s32 sensor_sc130gs_probe(struct k_sensor_probe_cfg *cfg, struct sensor_driver_dev *dev);
extern k_s32 sensor_xs9950_probe(struct k_sensor_probe_cfg *cfg, struct sensor_driver_dev *dev);
extern k_s32 sensor_bf3238_probe(struct k_sensor_probe_cfg *cfg, struct sensor_driver_dev *dev);
extern k_s32 sensor_ov13850_probe(struct k_sensor_probe_cfg *cfg, struct sensor_driver_dev *dev);
extern k_s32 sensor_imx675_probe(struct k_sensor_probe_cfg *cfg, struct sensor_driver_dev *dev);

extern const k_sensor_af_dev af_dev_dw9714p;
extern k_s32 sensor_get_exposure_time_range_common(void *ctx, k_sensor_exposure_time_range *range);
extern k_s32 sensor_get_gain_range_common(void *ctx, k_sensor_gain_info *range);
extern k_s32 sensor_ircut_set_common(void *ctx, k_ircut_mode mode);
extern k_s32 sensor_ircut_get_common(void *ctx, k_ircut_mode *mode);
extern k_s32 ircut_ctrl_set(const char *name, const k_sensor_ircut_caps *caps, k_ircut_mode mode);
extern k_s32 ircut_ctrl_get(const k_sensor_ircut_caps *caps, k_ircut_mode stored, k_ircut_mode *mode);

k_s32 sensor_autofocus_dev_probe(struct sensor_driver_dev *dev);
k_s32 sensor_autofocus_dev_set_position(void *ctx, k_sensor_focus_pos* pos);
k_s32 sensor_autofocus_dev_get_position(void *ctx, k_sensor_focus_pos* pos);
k_s32 sensor_autofocus_dev_get_capability(void *ctx, k_sensor_autofocus_caps* caps);
k_s32 sensor_autofocus_dev_power(void *ctx, int on_off);

#endif /* _SENSOR_DEV_H_ */
