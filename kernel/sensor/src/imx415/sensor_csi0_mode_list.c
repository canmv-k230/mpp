static k_sensor_ae_info sensor_csi0_ae_info[] = {
    {
        /* 37.125MHz@891: VMAX=0x08CA=2250, HMAX=0x044C=1100 → ~30fps */
        .frame_length = IMX415_VMAX_LINEAR,
        .cur_frame_length = IMX415_VMAX_LINEAR,
        /* Line period = HMAX / 74.25MHz (INCK*2); 1100/74.25e6 ≈ 14.815µs */
        .one_line_exp_time = 0.000014815,
        .gain_accuracy = 1024,

        .min_gain = 1.0,
        /*
         * AE software ceiling 100x (~40 dB ≈ again reg 133).
         * Sensor HW allows up to 0xf0 (~72 dB); keep AE lower for noise.
         */
        .max_gain = 100.0,

        .int_time_delay_frame = 2,
        .gain_delay_frame = 2,
        .color_type = SENSOR_COLOR,

        .integration_time_increment = 0.000014815,
        .gain_increment = IMX415_AGAIN_STEP,

        .max_long_integraion_line = IMX415_VMAX_LINEAR - IMX415_SHR0_MIN,
        .min_long_integraion_line = 1,

        .max_integraion_line = IMX415_VMAX_LINEAR - IMX415_SHR0_MIN,
        .min_integraion_line = 1,

        .max_vs_integraion_line = IMX415_VMAX_LINEAR - IMX415_SHR0_MIN,
        .min_vs_integraion_line = 1,

        .max_long_integraion_time = 0.000014815 * (IMX415_VMAX_LINEAR - IMX415_SHR0_MIN),
        .min_long_integraion_time = 0.000014815 * 1,

        .max_integraion_time = 0.000014815 * (IMX415_VMAX_LINEAR - IMX415_SHR0_MIN),
        .min_integraion_time = 0.000014815 * 1,

        .max_vs_integraion_time = 0.000014815 * (IMX415_VMAX_LINEAR - IMX415_SHR0_MIN),
        .min_vs_integraion_time = 0.000014815 * 1,

        .cur_long_integration_time = 0.0,
        .cur_integration_time = 0.0,
        .cur_vs_integration_time = 0.0,

        .cur_long_again = 0.0,
        .cur_long_dgain = 0.0,

        .cur_again = 0.0,
        .cur_dgain = 0.0,

        .cur_vs_again = 0.0,
        .cur_vs_dgain = 0.0,

        .a_long_gain.min = 1.0,
        .a_long_gain.max = 100.0,
        .a_long_gain.step = IMX415_AGAIN_STEP,

        .a_gain.min = 1.0,
        .a_gain.max = 100.0,
        .a_gain.step = IMX415_AGAIN_STEP,

        .a_vs_gain.min = 1.0,
        .a_vs_gain.max = 100.0,
        .a_vs_gain.step = IMX415_AGAIN_STEP,

        .d_long_gain.max = 1.0,
        .d_long_gain.min = 1.0,
        .d_long_gain.step = 1.0f,

        .d_gain.max = 1.0,
        .d_gain.min = 1.0,
        .d_gain.step = 1.0f,

        .d_vs_gain.max = 1.0,
        .d_vs_gain.min = 1.0,
        .d_vs_gain.step = 1.0f,

        .cur_fps = 30,
    },
    {
        /* 37.125MHz@891, 2-lane: VMAX=2250, HMAX=2200 → 15fps */
        .frame_length = IMX415_VMAX_LINEAR,
        .cur_frame_length = IMX415_VMAX_LINEAR,
        /* 2200/74.25e6 ≈ 29.630µs */
        .one_line_exp_time = 0.000029630,
        .gain_accuracy = 1024,
        .min_gain = 1.0,
        .max_gain = 100.0,
        .int_time_delay_frame = 2,
        .gain_delay_frame = 2,
        .color_type = SENSOR_COLOR,
        .integration_time_increment = 0.000029630,
        .gain_increment = IMX415_AGAIN_STEP,
        .max_long_integraion_line = IMX415_VMAX_LINEAR - IMX415_SHR0_MIN,
        .min_long_integraion_line = 1,
        .max_integraion_line = IMX415_VMAX_LINEAR - IMX415_SHR0_MIN,
        .min_integraion_line = 1,
        .max_vs_integraion_line = IMX415_VMAX_LINEAR - IMX415_SHR0_MIN,
        .min_vs_integraion_line = 1,
        .max_long_integraion_time = 0.000029630 * (IMX415_VMAX_LINEAR - IMX415_SHR0_MIN),
        .min_long_integraion_time = 0.000029630 * 1,
        .max_integraion_time = 0.000029630 * (IMX415_VMAX_LINEAR - IMX415_SHR0_MIN),
        .min_integraion_time = 0.000029630 * 1,
        .max_vs_integraion_time = 0.000029630 * (IMX415_VMAX_LINEAR - IMX415_SHR0_MIN),
        .min_vs_integraion_time = 0.000029630 * 1,
        .a_long_gain.min = 1.0,
        .a_long_gain.max = 100.0,
        .a_long_gain.step = IMX415_AGAIN_STEP,
        .a_gain.min = 1.0,
        .a_gain.max = 100.0,
        .a_gain.step = IMX415_AGAIN_STEP,
        .a_vs_gain.min = 1.0,
        .a_vs_gain.max = 100.0,
        .a_vs_gain.step = IMX415_AGAIN_STEP,
        .d_long_gain.max = 1.0,
        .d_long_gain.min = 1.0,
        .d_long_gain.step = 1.0f,
        .d_gain.max = 1.0,
        .d_gain.min = 1.0,
        .d_gain.step = 1.0f,
        .d_vs_gain.max = 1.0,
        .d_vs_gain.min = 1.0,
        .d_vs_gain.step = 1.0f,
        .cur_fps = 15,
    },
    {
        /* 37.125MHz@1485, 2-lane: VMAX=2250, HMAX=1320 → 25fps */
        .frame_length = IMX415_VMAX_LINEAR,
        .cur_frame_length = IMX415_VMAX_LINEAR,
        /* 1320/74.25e6 ≈ 17.778µs */
        .one_line_exp_time = 0.000017778,
        .gain_accuracy = 1024,
        .min_gain = 1.0,
        .max_gain = 100.0,
        .int_time_delay_frame = 2,
        .gain_delay_frame = 2,
        .color_type = SENSOR_COLOR,
        .integration_time_increment = 0.000017778,
        .gain_increment = IMX415_AGAIN_STEP,
        .max_long_integraion_line = IMX415_VMAX_LINEAR - IMX415_SHR0_MIN,
        .min_long_integraion_line = 1,
        .max_integraion_line = IMX415_VMAX_LINEAR - IMX415_SHR0_MIN,
        .min_integraion_line = 1,
        .max_vs_integraion_line = IMX415_VMAX_LINEAR - IMX415_SHR0_MIN,
        .min_vs_integraion_line = 1,
        .max_long_integraion_time = 0.000017778 * (IMX415_VMAX_LINEAR - IMX415_SHR0_MIN),
        .min_long_integraion_time = 0.000017778 * 1,
        .max_integraion_time = 0.000017778 * (IMX415_VMAX_LINEAR - IMX415_SHR0_MIN),
        .min_integraion_time = 0.000017778 * 1,
        .max_vs_integraion_time = 0.000017778 * (IMX415_VMAX_LINEAR - IMX415_SHR0_MIN),
        .min_vs_integraion_time = 0.000017778 * 1,
        .a_long_gain.min = 1.0,
        .a_long_gain.max = 100.0,
        .a_long_gain.step = IMX415_AGAIN_STEP,
        .a_gain.min = 1.0,
        .a_gain.max = 100.0,
        .a_gain.step = IMX415_AGAIN_STEP,
        .a_vs_gain.min = 1.0,
        .a_vs_gain.max = 100.0,
        .a_vs_gain.step = IMX415_AGAIN_STEP,
        .d_long_gain.max = 1.0,
        .d_long_gain.min = 1.0,
        .d_long_gain.step = 1.0f,
        .d_gain.max = 1.0,
        .d_gain.min = 1.0,
        .d_gain.step = 1.0f,
        .d_vs_gain.max = 1.0,
        .d_vs_gain.min = 1.0,
        .d_vs_gain.step = 1.0f,
        .cur_fps = 25,
    },
    {
        /* 37.125MHz@1782, 2-lane: VMAX=2250, HMAX=1100 → 30fps */
        .frame_length = IMX415_VMAX_LINEAR,
        .cur_frame_length = IMX415_VMAX_LINEAR,
        /* 1100/74.25e6 ≈ 14.815µs */
        .one_line_exp_time = 0.000014815,
        .gain_accuracy = 1024,
        .min_gain = 1.0,
        .max_gain = 100.0,
        .int_time_delay_frame = 2,
        .gain_delay_frame = 2,
        .color_type = SENSOR_COLOR,
        .integration_time_increment = 0.000014815,
        .gain_increment = IMX415_AGAIN_STEP,
        .max_long_integraion_line = IMX415_VMAX_LINEAR - IMX415_SHR0_MIN,
        .min_long_integraion_line = 1,
        .max_integraion_line = IMX415_VMAX_LINEAR - IMX415_SHR0_MIN,
        .min_integraion_line = 1,
        .max_vs_integraion_line = IMX415_VMAX_LINEAR - IMX415_SHR0_MIN,
        .min_vs_integraion_line = 1,
        .max_long_integraion_time = 0.000014815 * (IMX415_VMAX_LINEAR - IMX415_SHR0_MIN),
        .min_long_integraion_time = 0.000014815 * 1,
        .max_integraion_time = 0.000014815 * (IMX415_VMAX_LINEAR - IMX415_SHR0_MIN),
        .min_integraion_time = 0.000014815 * 1,
        .max_vs_integraion_time = 0.000014815 * (IMX415_VMAX_LINEAR - IMX415_SHR0_MIN),
        .min_vs_integraion_time = 0.000014815 * 1,
        .a_long_gain.min = 1.0,
        .a_long_gain.max = 100.0,
        .a_long_gain.step = IMX415_AGAIN_STEP,
        .a_gain.min = 1.0,
        .a_gain.max = 100.0,
        .a_gain.step = IMX415_AGAIN_STEP,
        .a_vs_gain.min = 1.0,
        .a_vs_gain.max = 100.0,
        .a_vs_gain.step = IMX415_AGAIN_STEP,
        .d_long_gain.max = 1.0,
        .d_long_gain.min = 1.0,
        .d_long_gain.step = 1.0f,
        .d_gain.max = 1.0,
        .d_gain.min = 1.0,
        .d_gain.step = 1.0f,
        .d_vs_gain.max = 1.0,
        .d_vs_gain.min = 1.0,
        .d_vs_gain.step = 1.0f,
        .cur_fps = 30,
    },
};

static const k_sensor_mode sensor_csi0_mode_list[] = {
#if defined (CONFIG_MPP_SENSOR_IMX415_ENABLE_4LANE_CONFIGURE)
    {
        .index = 0,
        /* VICAP max is 3840x2160; sensor WINMODE crops from 3864x2192 */
        .sensor_type = IMX415_MIPI_CSI0_4LANE_3840X2160_30FPS_10BIT_LINEAR,
        .size = {
            .bounds_width = 3840,
            .bounds_height = 2160,
            .top = 0,
            .left = 0,
            .width = 3840,
            .height = 2160,
        },
        .fps = 30000,
        .hdr_mode = SENSOR_MODE_LINEAR,
        .bit_width = 10,
        .bayer_pattern = BAYER_PAT_GBRG, /* MEDIA_BUS_FMT_SGBRG10 */
        .mipi_info = {
            .csi_id = 0,
            .mipi_lanes = 4,
            .data_type = 0x2B, /* RAW10 */
        },
#if defined (CONFIG_MPP_SENSOR_IMX415_ON_CSI0_USE_CHIP_CLK)
        .mclk_setting = {
            {
                .mclk_setting_en = K_TRUE,
                .setting.id = CONFIG_MPP_CSI_DEV0_MCLK_NUM,
                .setting.mclk_sel = SENSOR_PLL1_CLK_DIV4,
                .setting.mclk_div = 16, /* 594/16 = 37.125 MHz */
            },
            {K_FALSE},
            {K_FALSE},
        },
#else
        .mclk_setting = {
            {K_FALSE},
            {K_FALSE},
            {K_FALSE},
        },
#endif
        .reg_list = imx415_mipi4lane_raw10_3840x2160_30fps_mclk_37m125,
        .sensor_ae_info = &sensor_csi0_ae_info[0],
    },
#endif // CONFIG_MPP_SENSOR_IMX415_ENABLE_4LANE_CONFIGURE
    {
        .index = 1,
        .sensor_type = IMX415_MIPI_CSI0_2LANE_3840X2160_15FPS_10BIT_LINEAR,
        .size = {
            .bounds_width = 3840,
            .bounds_height = 2160,
            .top = 0,
            .left = 0,
            .width = 3840,
            .height = 2160,
        },
        .fps = 15000,
        .hdr_mode = SENSOR_MODE_LINEAR,
        .bit_width = 10,
        .bayer_pattern = BAYER_PAT_GBRG,
        .mipi_info = {
            .csi_id = 0,
            .mipi_lanes = 2,
            .data_type = 0x2B,
        },
#if defined (CONFIG_MPP_SENSOR_IMX415_ON_CSI0_USE_CHIP_CLK)
        .mclk_setting = {
            {
                .mclk_setting_en = K_TRUE,
                .setting.id = CONFIG_MPP_CSI_DEV0_MCLK_NUM,
                .setting.mclk_sel = SENSOR_PLL1_CLK_DIV4,
                .setting.mclk_div = 16, /* 594/16 = 37.125 MHz */
            },
            {K_FALSE},
            {K_FALSE},
        },
#else
        .mclk_setting = {
            {K_FALSE},
            {K_FALSE},
            {K_FALSE},
        },
#endif
        .reg_list = imx415_mipi2lane_raw10_3840x2160_15fps_mclk_37m125,
        .sensor_ae_info = &sensor_csi0_ae_info[1],
    },
    {
        .index = 2,
        .sensor_type = IMX415_MIPI_CSI0_2LANE_3840X2160_25FPS_10BIT_LINEAR,
        .size = {
            .bounds_width = 3840,
            .bounds_height = 2160,
            .top = 0,
            .left = 0,
            .width = 3840,
            .height = 2160,
        },
        .fps = 25000,
        .hdr_mode = SENSOR_MODE_LINEAR,
        .bit_width = 10,
        .bayer_pattern = BAYER_PAT_GBRG,
        .mipi_info = {
            .csi_id = 0,
            .mipi_lanes = 2,
            .data_type = 0x2B,
        },
#if defined (CONFIG_MPP_SENSOR_IMX415_ON_CSI0_USE_CHIP_CLK)
        .mclk_setting = {
            {
                .mclk_setting_en = K_TRUE,
                .setting.id = CONFIG_MPP_CSI_DEV0_MCLK_NUM,
                .setting.mclk_sel = SENSOR_PLL1_CLK_DIV4,
                .setting.mclk_div = 16, /* 594/16 = 37.125 MHz */
            },
            {K_FALSE},
            {K_FALSE},
        },
#else
        .mclk_setting = {
            {K_FALSE},
            {K_FALSE},
            {K_FALSE},
        },
#endif
        .reg_list = imx415_mipi2lane_raw10_3840x2160_25fps_mclk_37m125,
        .sensor_ae_info = &sensor_csi0_ae_info[2],
    },
    {
        .index = 3,
        .sensor_type = IMX415_MIPI_CSI0_2LANE_3840X2160_30FPS_10BIT_LINEAR,
        .size = {
            .bounds_width = 3840,
            .bounds_height = 2160,
            .top = 0,
            .left = 0,
            .width = 3840,
            .height = 2160,
        },
        .fps = 30000,
        .hdr_mode = SENSOR_MODE_LINEAR,
        .bit_width = 10,
        .bayer_pattern = BAYER_PAT_GBRG,
        .mipi_info = {
            .csi_id = 0,
            .mipi_lanes = 2,
            .data_type = 0x2B,
        },
#if defined (CONFIG_MPP_SENSOR_IMX415_ON_CSI0_USE_CHIP_CLK)
        .mclk_setting = {
            {
                .mclk_setting_en = K_TRUE,
                .setting.id = CONFIG_MPP_CSI_DEV0_MCLK_NUM,
                .setting.mclk_sel = SENSOR_PLL1_CLK_DIV4,
                .setting.mclk_div = 16, /* 594/16 = 37.125 MHz */
            },
            {K_FALSE},
            {K_FALSE},
        },
#else
        .mclk_setting = {
            {K_FALSE},
            {K_FALSE},
            {K_FALSE},
        },
#endif
        .reg_list = imx415_mipi2lane_raw10_3840x2160_30fps_mclk_37m125,
        .sensor_ae_info = &sensor_csi0_ae_info[3],
    },
    {
        .index = 4,
        .sensor_type = IMX415_MIPI_CSI0_2LANE_1920X1080_30FPS_10BIT_LINEAR,
        .size = {
            .bounds_width = 1920,
            .bounds_height = 1080,
            .top = 0,
            .left = 0,
            .width = 1920,
            .height = 1080,
        },
        .fps = 30000,
        .hdr_mode = SENSOR_MODE_LINEAR,
        .bit_width = 10,
        .bayer_pattern = BAYER_PAT_GBRG,
        .mipi_info = {
            .csi_id = 0,
            .mipi_lanes = 2,
            .data_type = 0x2B,
        },
#if defined (CONFIG_MPP_SENSOR_IMX415_ON_CSI0_USE_CHIP_CLK)
        .mclk_setting = {
            {
                .mclk_setting_en = K_TRUE,
                .setting.id = CONFIG_MPP_CSI_DEV0_MCLK_NUM,
                .setting.mclk_sel = SENSOR_PLL1_CLK_DIV4,
                .setting.mclk_div = 16, /* 594/16 = 37.125 MHz */
            },
            {K_FALSE},
            {K_FALSE},
        },
#else
        .mclk_setting = {
            {K_FALSE},
            {K_FALSE},
            {K_FALSE},
        },
#endif
        .reg_list = imx415_mipi2lane_raw10_1920x1080_30fps_mclk_37m125,
        .sensor_ae_info = &sensor_csi0_ae_info[3],
    },
    {
        .index = 5,
        .sensor_type = IMX415_MIPI_CSI0_2LANE_1280X720_30FPS_10BIT_LINEAR,
        .size = {
            .bounds_width = 1280,
            .bounds_height = 720,
            .top = 0,
            .left = 0,
            .width = 1280,
            .height = 720,
        },
        .fps = 30000,
        .hdr_mode = SENSOR_MODE_LINEAR,
        .bit_width = 10,
        .bayer_pattern = BAYER_PAT_GBRG,
        .mipi_info = {
            .csi_id = 0,
            .mipi_lanes = 2,
            .data_type = 0x2B,
        },
#if defined (CONFIG_MPP_SENSOR_IMX415_ON_CSI0_USE_CHIP_CLK)
        .mclk_setting = {
            {
                .mclk_setting_en = K_TRUE,
                .setting.id = CONFIG_MPP_CSI_DEV0_MCLK_NUM,
                .setting.mclk_sel = SENSOR_PLL1_CLK_DIV4,
                .setting.mclk_div = 16, /* 594/16 = 37.125 MHz */
            },
            {K_FALSE},
            {K_FALSE},
        },
#else
        .mclk_setting = {
            {K_FALSE},
            {K_FALSE},
            {K_FALSE},
        },
#endif
        .reg_list = imx415_mipi2lane_raw10_1280x720_30fps_mclk_37m125,
        .sensor_ae_info = &sensor_csi0_ae_info[3],
    },
    {
        .index = 6,
        .sensor_type = IMX415_MIPI_CSI0_2LANE_1920X1080_30FPS_12BIT_HDR2,
        .size = {
            .bounds_width = 1920,
            .bounds_height = 1080,
            .top = 0,
            .left = 0,
            .width = 1920,
            .height = 1080,
        },
        .fps = 30000,
        .hdr_mode = SENSOR_MODE_HDR_STITCH,
        .stitching_mode = SENSOR_STITCHING_L_AND_S,
        .bit_width = 12,
        .bayer_pattern = BAYER_PAT_GBRG,
        .mipi_info = {
            .csi_id = 0,
            .mipi_lanes = 2,
            .data_type = 0x2C, /* RAW12, on VC0 (long) and VC1 (short) */
        },
#if defined (CONFIG_MPP_SENSOR_IMX415_ON_CSI0_USE_CHIP_CLK)
        .mclk_setting = {
            {
                .mclk_setting_en = K_TRUE,
                .setting.id = CONFIG_MPP_CSI_DEV0_MCLK_NUM,
                .setting.mclk_sel = SENSOR_PLL1_CLK_DIV4,
                .setting.mclk_div = 16, /* 594/16 = 37.125 MHz */
            },
            {K_FALSE},
            {K_FALSE},
        },
#else
        .mclk_setting = {
            {K_FALSE},
            {K_FALSE},
            {K_FALSE},
        },
#endif
        .reg_list = imx415_mipi2lane_raw12_1920x1080_30fps_hdr2_mclk_37m125,
        .sensor_ae_info = &imx415_hdr2_ae_info,
    },
};
