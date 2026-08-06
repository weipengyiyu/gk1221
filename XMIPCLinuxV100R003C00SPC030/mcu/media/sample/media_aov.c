#include <malloc.h>
#include <timer.h>

#include "media_sample.h"
#include "media_comm.h"


#ifdef SENSOR_SC3338_SUPPORT
#define MCU_SENSOR_WIDTH   2304
#define MCU_SENSOR_HEIGHT  1296
#endif

#ifdef SENSOR_SC450AI_SUPPORT
#define MCU_SENSOR_WIDTH   2560
#define MCU_SENSOR_HEIGHT  1440
#endif

#ifdef SENSOR_OS08A20_SUPPORT
#define MCU_SENSOR_WIDTH   3840
#define MCU_SENSOR_HEIGHT  2160
#endif

#ifdef SENSOR_GC2053_SUPPORT
#define MCU_SENSOR_WIDTH   1920
#define MCU_SENSOR_HEIGHT  1080
#endif

#define COLD_OR_HOT_START_REG 0x12020150
#define COLD_START            0//bit[0]
#define HOT_START             1//bit[0]

STAGE1_FUNC static xmedia_void aov_sensor_register(xmedia_s32 isp_pipe)
{
#ifdef SENSOR_OS08A20_SUPPORT
    XMEDIA_SENSOR_REGISTER_DRIVER(isp_pipe, os08a20);
#elif SENSOR_SC3338_SUPPORT
    XMEDIA_SENSOR_REGISTER_DRIVER(isp_pipe, sc3338);
#elif SENSOR_GC2053_SUPPORT
    XMEDIA_SENSOR_REGISTER_DRIVER(isp_pipe, gc2053);
#elif SENSOR_SC450AI_SUPPORT
    XMEDIA_SENSOR_REGISTER_DRIVER(isp_pipe, sc450ai);
#else
    #error "should define sensor type first"
#endif
}

#ifdef AOV_QUICKSTART
STAGE1_FUNC static xmedia_void aov_sensor_unregister(xmedia_s32 isp_pipe)
{
#ifdef SENSOR_OS08A20_SUPPORT
    XMEDIA_SENSOR_UNREGISTER_DRIVER(isp_pipe, os08a20);
#elif SENSOR_SC3338_SUPPORT
    XMEDIA_SENSOR_UNREGISTER_DRIVER(isp_pipe, sc3338);
#elif SENSOR_GC2053_SUPPORT
    XMEDIA_SENSOR_UNREGISTER_DRIVER(isp_pipe, gc2053);
#elif SENSOR_SC450AI_SUPPORT
    XMEDIA_SENSOR_UNREGISTER_DRIVER(isp_pipe, sc450ai);
#else
    #error "should define sensor type first"
#endif
}

STAGE1_FUNC static xmedia_void aov_vi_get_devcfg(xmedia_vi_dev_config *vi_dev_cfg)
{
#ifdef SENSOR_OS08A20_SUPPORT
    vi_dev_cfg->mipi_lane_num = XMEDIA_VI_MIPI_LANE_DIVIDE_MODE_4_LANE;
    vi_dev_cfg->data_type = XMEDIA_INTF_MIPI_CSI_DATA_TYPE_RAW_10BIT;
    vi_dev_cfg->mipi_rate = 0;
#elif SENSOR_SC3338_SUPPORT
    vi_dev_cfg->mipi_lane_num = XMEDIA_VI_MIPI_LANE_DIVIDE_MODE_2_LANE;
    vi_dev_cfg->data_type = XMEDIA_INTF_MIPI_CSI_DATA_TYPE_RAW_10BIT;
    vi_dev_cfg->mipi_rate = 0;
#elif SENSOR_GC2053_SUPPORT
    vi_dev_cfg->mipi_lane_num = XMEDIA_VI_MIPI_LANE_DIVIDE_MODE_2_LANE;
    vi_dev_cfg->data_type = XMEDIA_INTF_MIPI_CSI_DATA_TYPE_RAW_10BIT;
    vi_dev_cfg->mipi_rate = 0;
#elif SENSOR_SC450AI_SUPPORT
    vi_dev_cfg->mipi_lane_num = XMEDIA_VI_MIPI_LANE_DIVIDE_MODE_2_LANE;
    vi_dev_cfg->data_type = XMEDIA_INTF_MIPI_CSI_DATA_TYPE_RAW_10BIT;
    vi_dev_cfg->mipi_rate = 0;
#else
    #error "should define sensor type first"
#endif
}
#endif


#ifndef AOV_QUICKSTART

STAGE1_FUNC xmedia_s32 aov_media_preinit()
{
    return 0;
}

xmedia_s32 aov_media_start()
{
    xmedia_u32 start_mode = 0;
    xmedia_s32 isp_pipe = 0;
    xmedia_s32 s32Ret = XMEDIA_FAILURE;
    xmedia_sensor_config sensor_cfg = {0};

    start_mode = media_comm_read_reg(COLD_OR_HOT_START_REG);
    start_mode &= 0x1;

    if (start_mode == COLD_START) {
        return 0;
    } else if (start_mode == HOT_START) {
        sensor_cfg.comm_bus.type = XMEDIA_SENSOR_BUS_TYPE_I2C;
        sensor_cfg.init_mode = XMEDIA_SENSOR_INIT_MODE_SKIP;
        sensor_cfg.comm_bus.i2c_dev = 5;
        sensor_cfg.ctrl_sig.clk_ch = 2;
        sensor_cfg.ctrl_sig.rst_ch = 2;

        s32Ret = i2c_init(sensor_cfg.comm_bus.i2c_dev);
        if (s32Ret != 0) {
            MEDIA_ERR("i2c init error\n");
            return s32Ret;
        }

        aov_sensor_register(isp_pipe);

        sensor_cfg.init_mode = XMEDIA_SENSOR_INIT_MODE_SKIP;

        s32Ret = drv_sensor_init(isp_pipe, &sensor_cfg);
        if (s32Ret != XMEDIA_SUCCESS) {
            MEDIA_ERR("sensor init fail\n");
            return s32Ret;
        }

        s32Ret = drv_sensor_resume(isp_pipe);
        if (s32Ret != XMEDIA_SUCCESS) {
            MEDIA_ERR("sensor resume fail , restart \n");
        }
    }

    return XMEDIA_SUCCESS;
}

#else

STAGE1_FUNC xmedia_s32 aov_media_preinit()
{
    xmedia_u32 start_mode = 0;
    xmedia_s32 s32Ret = XMEDIA_FAILURE;
    xmedia_s32 isp_pipe = 0;
    xmedia_s32 vi_dev = 2;
    xmedia_vi_dev_config vi_dev_cfg = {0};
    xmedia_sensor_config sensor_cfg = {0};
    xmedia_sensor_attr sensor_attr = {0};

    sensor_cfg.comm_bus.type = XMEDIA_SENSOR_BUS_TYPE_I2C;
    sensor_cfg.init_mode = XMEDIA_SENSOR_INIT_MODE_NORMAL;
    sensor_cfg.comm_bus.i2c_dev = 5;
    sensor_cfg.ctrl_sig.clk_ch = 2;
    sensor_cfg.ctrl_sig.rst_ch = 2;

    s32Ret = i2c_init(sensor_cfg.comm_bus.i2c_dev);
    if (s32Ret != 0) {
        MEDIA_ERR("i2c init error\n");
        return s32Ret;
    }

    start_mode = media_comm_read_reg(COLD_OR_HOT_START_REG);
    start_mode &= 0x1;

    if (start_mode == COLD_START) {
        drv_mipi_init();

        aov_vi_get_devcfg(&vi_dev_cfg);

        s32Ret = drv_mipi_enable(vi_dev, &vi_dev_cfg);
        if (s32Ret != XMEDIA_SUCCESS) {
            MEDIA_ERR("mipi enable fail \n");
            return s32Ret;
        }

        aov_sensor_register(isp_pipe);

        s32Ret = drv_sensor_init(isp_pipe, &sensor_cfg);
        if (s32Ret != XMEDIA_SUCCESS) {
            MEDIA_ERR("sensor init fail\n");
            return s32Ret;
        }

        sensor_attr.width = MCU_SENSOR_WIDTH;
        sensor_attr.height = MCU_SENSOR_HEIGHT;
        sensor_attr.wdr_mode = 0;

        s32Ret = drv_sensor_set_attr(isp_pipe, &sensor_attr);
        if (s32Ret != XMEDIA_SUCCESS) {
            MEDIA_ERR("sensor set attr fail\n");
            return s32Ret;
        }

        s32Ret = drv_sensor_start(isp_pipe);
        if (s32Ret != XMEDIA_SUCCESS) {
            MEDIA_ERR("sensor start fail\n");
            return s32Ret;
        }
    }else if (start_mode == HOT_START) {
        aov_sensor_register(isp_pipe);

        sensor_cfg.init_mode = XMEDIA_SENSOR_INIT_MODE_SKIP;

        s32Ret = drv_sensor_init(isp_pipe, &sensor_cfg);
        if (s32Ret != XMEDIA_SUCCESS) {
            MEDIA_ERR("sensor init fail\n");
            return s32Ret;
        }

        s32Ret = drv_sensor_resume(isp_pipe);
        if (s32Ret != XMEDIA_SUCCESS) {
            MEDIA_ERR("sensor resume fail , restart \n");
        }
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 aov_media_start()
{
    xmedia_s32 s32Ret = XMEDIA_FAILURE;
    xmedia_s32 isp_pipe = 0;
    xmedia_s32 vi_dev = 2;
    xmedia_s32 vi_pipe = 0;
    xmedia_vi_dev_config vi_dev_cfg = {0};
    xmedia_vi_pipe_config vi_pipe_cfg = {0};
    xmedia_isp_config isp_cfg = {0};
    xmedia_u32 start_mode = 0;

    start_mode = media_comm_read_reg(COLD_OR_HOT_START_REG);
    start_mode &= 0x1;

    if(start_mode == HOT_START)
    {
        return s32Ret;
    }

    s32Ret = drv_vi_init();
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("vi init fail \n");
        return s32Ret;
    }

    s32Ret = drv_vi_enable_dev(vi_dev);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("vi enable dev fail\n");
        return s32Ret;
    }

    s32Ret = drv_vi_set_dev_bind_pipe(vi_dev, vi_pipe);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("vi dev bind pipe fail\n");
        return s32Ret;
    }

    aov_vi_get_devcfg(&vi_dev_cfg);

    vi_pipe_cfg.bit_width = vi_dev_cfg.data_type;
    vi_pipe_cfg.width = MCU_SENSOR_WIDTH;
    vi_pipe_cfg.height = MCU_SENSOR_HEIGHT;
    vi_pipe_cfg.vi_work_mode = 0;
    vi_pipe_cfg.wdr_mode = XMEDIA_VIDEO_WDR_MODE_NONE;

    s32Ret = xmedia_awb_register(isp_pipe);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("awb init fail\n");
        puthex(s32Ret);
        return s32Ret;
    }

    s32Ret = xmedia_ae_register(isp_pipe);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("ae init fail\n");
        puthex(s32Ret);
        return s32Ret;
    }

    isp_cfg.size.width = MCU_SENSOR_WIDTH;
    isp_cfg.size.height = MCU_SENSOR_HEIGHT;
    isp_cfg.fps = 30;
    isp_cfg.wdr_mode = XMEDIA_VIDEO_WDR_MODE_NONE;
    isp_cfg.bayer_fmt = XMEDIA_VIDEO_BAYER_FMT_BGGR;
    isp_cfg.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_RAW;
    isp_cfg.mode_config.work_mode = XMEDIA_ISP_WORK_MODE_MASTER;
    isp_cfg.mode_config.master_mode.blend_stat_enable = XMEDIA_FALSE;
    isp_cfg.mode_config.master_mode.slave_num = 0;

    s32Ret = drv_isp_init(isp_pipe, &isp_cfg);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("isp init fail\n");
        return s32Ret;
    }

    s32Ret = drv_vi_start_pipe(vi_pipe, &vi_pipe_cfg);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("vi start pipe fail\n");
        return s32Ret;
    }

    s32Ret = drv_isp_start(isp_pipe);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("isp start fail\n");
        return s32Ret;
    }

    while(1)
    {
        if (XMEDIA_TRUE == media_comm_get_mcu_end_signal()){
            break;
        }
        s32Ret = drv_isp_process(isp_pipe);
        if (s32Ret != XMEDIA_SUCCESS) {
            MEDIA_ERR("isp process fail\n");
        }
    }

    s32Ret = drv_isp_stop(isp_pipe);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("isp stop fail\n");
        return s32Ret;
    }

    s32Ret = drv_vi_stop_pipe(vi_pipe);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("isp stop fail\n");
        return s32Ret;
    }

    s32Ret = drv_isp_exit(isp_pipe);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("isp exit fail\n");
        return s32Ret;
    }

    s32Ret = xmedia_ae_unregister(isp_pipe);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("ae exit fail\n");
        return s32Ret;
    }

    s32Ret = xmedia_awb_unregister(isp_pipe);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("awb exit fail\n");
        return s32Ret;
    }

    aov_sensor_unregister(isp_pipe);

    s32Ret = drv_vi_set_dev_unbind_pipe(vi_dev, vi_pipe);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("vi dev unbind pipe fail\n");
        return s32Ret;
    }

    s32Ret = drv_vi_disable_dev(vi_dev, &vi_dev_cfg);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("vi disable dev fail\n");
        return s32Ret;
    }

    s32Ret = drv_vi_exit();
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("vi exit fail \n");
        return s32Ret;
    }

    media_comm_set_mcu_exit_signal();

    return XMEDIA_SUCCESS;
}
#endif
