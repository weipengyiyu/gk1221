/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#include <fcntl.h>
#include <pthread.h>
#include <sys/ioctl.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <string.h>
#include "sample_comm.h"
#include "sample_comm_isp.h"
#include "xmedia_mmz.h"

#define SAMPLE_CHECK_RET_RETURN(ret)                                                                                   \
    do {                                                                                                               \
        if (ret != XMEDIA_SUCCESS) {                                                                                   \
            SAMPLE_PRT("%s%d-call func failed!\n", __FUNCTION__, __LINE__);                                            \
            return ret;                                                                                                \
        }                                                                                                              \
    } while (0)

#define SAMPLE_CHECK_RET_GOTO(ret, tag)                                                                                \
    do {                                                                                                               \
        if (ret != XMEDIA_SUCCESS) {                                                                                   \
            SAMPLE_PRT("%s%d-call func failed!\n", __FUNCTION__, __LINE__);                                            \
            goto tag;                                                                                                  \
        }                                                                                                              \
    } while (0)

static xmedia_u64 g_isp_fpn_buff[ISP_MAX_PIPE_NUM] = { 0 };
static xmedia_bool g_isp_task_exit[ISP_MAX_PIPE_NUM];
static pthread_t   g_isp_task_id[ISP_MAX_PIPE_NUM] = { 0 };
static xmedia_bool g_multi_pipe_mode = XMEDIA_FALSE;
static xmedia_s32 g_multi_pipe_id[2];   // [0]-master, [1]-slave

typedef struct {
    xmedia_s32 pipe;
    xmedia_video_wdr_mode wdr_mode;
    xmedia_s32 sensor_type;
    xmedia_float max_fps;
} sample_comm_isp_task_param;

typedef struct {
    xmedia_u64 last_exp;
    xmedia_u32 last_fps;
    xmedia_u32 last_level;
    xmedia_u32 stable_count;
} sampel_comm_isp_dynamic_fps;

xmedia_s32 sample_comm_isp_sensor_init(xmedia_s32 pipe, sample_isp_info *isp_info)
{
    xmedia_s32 ret;
    xmedia_sensor_mipi_lanes mipi_lanes = 0;
    xmedia_sensor_attr       attr       = {0};

    CHECK_NULL_PTR(isp_info);

    if (XMEDIA_FALSE == isp_info->isp_pipe_en || -1 == pipe) {
        return XMEDIA_FAILURE;
    }

    switch (isp_info->sensor_type) {
        case SMART_SC8238_MIPI_2M_30FPS_10BIT:
        case SMART_SC8238_MIPI_2M_15FPS_10BIT_WDR2TO1:
        case SMART_SC8238_MIPI_3M_30FPS_10BIT:
        case SMART_SC8238_MIPI_3M_15FPS_10BIT_WDR2TO1:
        case SMART_SC8238_MIPI_4M_30FPS_10BIT:
        case SMART_SC8238_MIPI_4M_15FPS_10BIT_WDR2TO1:
        case SMART_SC8238_MIPI_5M_30FPS_10BIT:
        case SMART_SC8238_MIPI_5M_15FPS_10BIT_WDR2TO1:
        case SMART_SC8238_MIPI_8M_30FPS_10BIT:
        case SMART_SC8238_MIPI_8M_15FPS_10BIT_WDR2TO1:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, sc8238);
            break;
        case GALAXYCORE_GC2053_MIPI_2M_30FPS_10BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_2L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, gc2053);
            break;
        case OMNIVISION_OS08A20_MIPI_2M_30FPS_10BIT:
        case OMNIVISION_OS08A20_MIPI_2M_30FPS_10BIT_WDR2TO1:
        case OMNIVISION_OS08A20_MIPI_4M_30FPS_10BIT:
        case OMNIVISION_OS08A20_MIPI_4M_30FPS_10BIT_WDR2TO1:
        case OMNIVISION_OS08A20_MIPI_5M_30FPS_10BIT:
        case OMNIVISION_OS08A20_MIPI_5M_30FPS_10BIT_WDR2TO1:
        case OMNIVISION_OS08A20_MIPI_8M_30FPS_10BIT:
        case OMNIVISION_OS08A20_MIPI_8M_30FPS_10BIT_WDR2TO1:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, os08a20);
            break;
        case OMNIVISION_OS05A10_MIPI_4M_30FPS_12BIT:
        case OMNIVISION_OS05A10_MIPI_4M_30FPS_10BIT_WDR2TO1:
        case OMNIVISION_OS05A10_MIPI_5M_30FPS_12BIT:
        case OMNIVISION_OS05A10_MIPI_5M_30FPS_10BIT_WDR2TO1:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, os05a10);
            break;
        case SMART_SC850SL_MIPI_8M_30FPS_12BIT:
        case SMART_SC850SL_MIPI_8M_30FPS_10BIT_WDR2TO1:
        case SMART_SC850SL_MIPI_5M_30FPS_12BIT:
        case SMART_SC850SL_MIPI_5M_30FPS_10BIT_WDR2TO1:
        case SMART_SC850SL_MIPI_4M_30FPS_12BIT:
        case SMART_SC850SL_MIPI_4M_30FPS_10BIT_WDR2TO1:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, sc850sl);
            break;
        case SMART_SC835HAI_MIPI_8M_30FPS_10BIT:
        case SMART_SC835HAI_MIPI_4M_30FPS_10BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, sc835hai);
            break;
        case SMART_SC465SL_MIPI_4M_4LANE_30FPS_12BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, sc465sl);
            break;
        case SMART_SC465SL_MIPI_4M_2LANE_30FPS_12BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_2L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, sc465sl);
            break;
        case SMART_SC465SL_MIPI_4M_30FPS_4LANE_10BIT_WDR2TO1:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, sc465sl);
            break;
        case SMART_SC235HAI_MIPI_2M_30FPS_10BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_2L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, sc235hai);
            break;
        case IMAGEDESIGN_MIS40H1_MIPI_4M_2LANE_30FPS_10BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_2L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, mis40h1);
            break;
        case SMART_SC530AI_MIPI_5M_4L_30FPS_10BIT:
        case SMART_SC530AI_MIPI_5M_4L_30FPS_10BIT_WDR2TO1:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, sc530ai);
            break;
        case SMART_SC530AI_MIPI_5M_2L_30FPS_10BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_2L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, sc530ai);
            break;
        case SMART_SC200AI_MIPI_2M_30FPS_10BIT:
        case SMART_SC200AI_MIPI_2M_30FPS_10BIT_WDR2TO1:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_2L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, sc200ai);
            break;
        case SMART_SC202CS_MIPI_2M_30FPS_10BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_1L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, sc202cs);
            break;
        case SMART_SC2331_MIPI_2M_30FPS_10BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_2L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, sc2331);
            break;
        case SMART_SC2337P_MIPI_2M_30FPS_10BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_2L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, sc2337p);
            break;
        case SMART_SC500AI_MIPI_5M_30FPS_10BIT:
        case SMART_SC500AI_MIPI_5M_30FPS_10BIT_WDR2TO1:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, sc500ai);
            break;
        case SMART_SC450AI_MIPI_4M_30FPS_10BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_2L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, sc450ai);
            break;
        case SMART_SC450AI_MIPI_4M_30FPS_10BIT_WDR2TO1:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, sc450ai);
            break;
        case SMART_SC485SL_MIPI_4M_4LANE_30FPS_12BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, sc485sl);
            break;
        case SMART_SC485SL_MIPI_4M_2LANE_30FPS_12BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_2L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, sc485sl);
            break;
        case SMART_SC3338_MIPI_3M_30FPS_10BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_2L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, sc3338);
            break;
        case OMNIVISION_OS04A10_MIPI_4M_30FPS_12BIT:
        case OMNIVISION_OS04A10_MIPI_4M_30FPS_10BIT_WDR2TO1:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, os04a10);
            break;
        case OMNIVISION_OS04C10_MIPI_4M_30FPS_10BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_2L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, os04c10);
            break;
        case OMNIVISION_OS04J10_MIPI_4M_30FPS_12BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, os04j10);
            break;
        case GALAXYCORE_GC4663_MIPI_4M_30FPS_10BIT:
        case GALAXYCORE_GC4663_MIPI_4M_25FPS_10BIT_WDR2TO1:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_2L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, gc4663);
            break;
        case GALAXYCORE_GC2083_MIPI_2M_30FPS_10BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_2L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, gc2083);
            break;
        case OMNIVISION_OS02K10_MIPI_2M_30FPS_10BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_2L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, os02k10);
            break;
        case OMNIVISION_OS02K10_MIPI_2M_30FPS_12BIT_BUILT_IN:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, os02k10);
            break;
        case SONY_IMX415_MIPI_8M_30FPS_10BIT:
        case SONY_IMX415_MIPI_8M_30FPS_10BIT_WDR2TO1:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, imx415);
            break;
        case SONY_IMX378_MIPI_2M_120FPS_10BIT:
        case SONY_IMX378_MIPI_8M_30FPS_10BIT:
        case SONY_IMX378_MIPI_12M_30FPS_12BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, imx378);
            break;
        case SONY_IMX678_MIPI_8M_30FPS_12BIT:
        case SONY_IMX678_MIPI_8M_30FPS_10BIT_WDR2TO1:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, imx678);
            break;
        case SONY_IMX766_MIPI_12M_18FPS_10BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, imx766);
            break;
        case SONY_IMX664_MIPI_4M_60FPS_10BIT:
        case SONY_IMX664_MIPI_1M_240FPS_10BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, imx664);
            break;
        case SONY_IMX307_MIPI_2M_2L_30FPS_10BIT:
        case SONY_IMX307_MIPI_2M_2L_30FPS_10BIT_WDR2TO1:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_2L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, imx307);
            break;
        case GALAXYCORE_GC5603_MIPI_5M_30FPS_10BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_2L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, gc5603);
            break;
        case OMNIVISION_OX03F10_MIPI_1M_10FPS_14BIT_BUILT_IN:
        case OMNIVISION_OX03F10_MIPI_3M_60FPS_14BIT_BUILT_IN:
        case OMNIVISION_OX03F10_MIPI_3M_60FPS_10BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, ox03f10);
            break;
        case SMART_SC4336_MIPI_4M_30FPS_10BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_2L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, sc4336);
            break;
        case OMNIVISION_OX05B1S_MIPI_1M_30FPS_10BIT:
        case OMNIVISION_OX05B1S_MIPI_5M_60FPS_10BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, ox05b1s);
            break;
        case CVSENS_CV8001_MIPI_8M_20FPS_10BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_2L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, cv8001);
            break;
        case OMNIVISION_OS08E10_MIPI_8M_30FPS_10BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, os08e10);
            break;
        case OMNIVISION_OV12890_MIPI_8M_30FPS_10BIT:
        case OMNIVISION_OV12890_MIPI_12M_25FPS_10BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, ov12890);
            break;
        case GALAXYCORE_GC4602_MIPI_4M_30FPS_10BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, gc4602);
            break;
        case SONY_IMX258_MIPI_2M_30FPS_10BIT:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_2L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, imx258);
            break;
        case SONY_imx728_MIPI_2M_30FPS_12BIT_BUILT_IN:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, imx728);
            break;    
        case OMNIVISION_OX03C10_MIPI_2M_30FPS_12BIT_BUILT_IN:
            mipi_lanes = XMEDIA_SENSOR_MIPI_LANES_4L;
            XMEDIA_SENSOR_REGISTER_DRIVER(pipe, ox03c10);
            break; 

     

        default:
            SAMPLE_ERR("sensor %d type not supported\n", isp_info->sensor_type);
            break;
    }

    ret = xmedia_sensor_init(pipe, &isp_info->sns_cfg);
    CHECK_RET(ret, "sensor init");

    ret = xmedia_sensor_set_mipi_lanes(pipe, mipi_lanes);
    CHECK_RET(ret, "sensor set mipi lanes");

    if (isp_info->i2c_addr_en == XMEDIA_TRUE) {
        ret= xmedia_sensor_set_dev_addr(pipe, isp_info->i2c_addr);
        CHECK_RET(ret, "isp set i2c addr");
    }

    attr.width    = isp_info->isp_config.size.width;
    attr.height   = isp_info->isp_config.size.height;
    attr.wdr_mode = isp_info->isp_config.wdr_mode;
    ret = xmedia_sensor_set_attr(pipe, &attr);
    CHECK_RET(ret, "sensor set attr");

    SAMPLE_PRT("sensor i2c_id = %u, clk_id = %u\n", isp_info->sns_cfg.comm_bus.i2c_dev, isp_info->sns_cfg.ctrl_sig.clk_ch);

    ret = xmedia_sensor_set_work_mode(pipe, isp_info->sns_work_mode);
    CHECK_RET(ret, "sensor set work mode");

    if (isp_info->sns_work_mode == XMEDIA_SENSOR_WORK_MODE_SLAVE) {
        ret= xmedia_sensor_set_trig_signal(pipe, &isp_info->signal);
        CHECK_RET(ret, "isp set trig signal");
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_isp_sensor_exit(xmedia_s32 pipe, sample_comm_sensor_type sensor_type)
{
    xmedia_s32 ret;

    if (-1 == pipe) {
        return XMEDIA_FAILURE;
    }

    ret = xmedia_sensor_exit(pipe);
    CHECK_RET(ret, "sensor exit");

    switch (sensor_type) {
        case SMART_SC8238_MIPI_2M_30FPS_10BIT:
        case SMART_SC8238_MIPI_2M_15FPS_10BIT_WDR2TO1:
        case SMART_SC8238_MIPI_3M_30FPS_10BIT:
        case SMART_SC8238_MIPI_3M_15FPS_10BIT_WDR2TO1:
        case SMART_SC8238_MIPI_4M_30FPS_10BIT:
        case SMART_SC8238_MIPI_4M_15FPS_10BIT_WDR2TO1:
        case SMART_SC8238_MIPI_5M_30FPS_10BIT:
        case SMART_SC8238_MIPI_5M_15FPS_10BIT_WDR2TO1:

        case SMART_SC8238_MIPI_8M_30FPS_10BIT:
        case SMART_SC8238_MIPI_8M_15FPS_10BIT_WDR2TO1:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, sc8238);
            break;
        case GALAXYCORE_GC2053_MIPI_2M_30FPS_10BIT:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, gc2053);
            break;
        case OMNIVISION_OS08A20_MIPI_2M_30FPS_10BIT:
        case OMNIVISION_OS08A20_MIPI_2M_30FPS_10BIT_WDR2TO1:
        case OMNIVISION_OS08A20_MIPI_4M_30FPS_10BIT:
        case OMNIVISION_OS08A20_MIPI_4M_30FPS_10BIT_WDR2TO1:
        case OMNIVISION_OS08A20_MIPI_5M_30FPS_10BIT:
        case OMNIVISION_OS08A20_MIPI_5M_30FPS_10BIT_WDR2TO1:
        case OMNIVISION_OS08A20_MIPI_8M_30FPS_10BIT:
        case OMNIVISION_OS08A20_MIPI_8M_30FPS_10BIT_WDR2TO1:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, os08a20);
            break;
        case OMNIVISION_OS05A10_MIPI_4M_30FPS_12BIT:
        case OMNIVISION_OS05A10_MIPI_4M_30FPS_10BIT_WDR2TO1:
        case OMNIVISION_OS05A10_MIPI_5M_30FPS_12BIT:
        case OMNIVISION_OS05A10_MIPI_5M_30FPS_10BIT_WDR2TO1:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, os05a10);
            break;
        case SMART_SC850SL_MIPI_8M_30FPS_12BIT:
        case SMART_SC850SL_MIPI_8M_30FPS_10BIT_WDR2TO1:
        case SMART_SC850SL_MIPI_5M_30FPS_12BIT:
        case SMART_SC850SL_MIPI_5M_30FPS_10BIT_WDR2TO1:
        case SMART_SC850SL_MIPI_4M_30FPS_12BIT:
        case SMART_SC850SL_MIPI_4M_30FPS_10BIT_WDR2TO1:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, sc850sl);
            break;
        case SMART_SC835HAI_MIPI_8M_30FPS_10BIT:
        case SMART_SC835HAI_MIPI_4M_30FPS_10BIT:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, sc835hai);
            break;
        case SMART_SC465SL_MIPI_4M_4LANE_30FPS_12BIT:
        case SMART_SC465SL_MIPI_4M_2LANE_30FPS_12BIT:
        case SMART_SC465SL_MIPI_4M_30FPS_4LANE_10BIT_WDR2TO1:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, sc465sl);
            break;
        case SMART_SC235HAI_MIPI_2M_30FPS_10BIT:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, sc235hai);
            break;
        case IMAGEDESIGN_MIS40H1_MIPI_4M_2LANE_30FPS_10BIT:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, mis40h1);
            break;
        case SMART_SC530AI_MIPI_5M_4L_30FPS_10BIT:
        case SMART_SC530AI_MIPI_5M_2L_30FPS_10BIT:
        case SMART_SC530AI_MIPI_5M_4L_30FPS_10BIT_WDR2TO1:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, sc530ai);
            break;
        case SMART_SC200AI_MIPI_2M_30FPS_10BIT:
        case SMART_SC200AI_MIPI_2M_30FPS_10BIT_WDR2TO1:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, sc200ai);
            break;
        case SMART_SC202CS_MIPI_2M_30FPS_10BIT:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, sc202cs);
            break;
        case SMART_SC2331_MIPI_2M_30FPS_10BIT:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, sc2331);
            break;
        case SMART_SC2337P_MIPI_2M_30FPS_10BIT:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, sc2337p);
            break;
        case SMART_SC500AI_MIPI_5M_30FPS_10BIT:
        case SMART_SC500AI_MIPI_5M_30FPS_10BIT_WDR2TO1:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, sc500ai);
            break;
        case SMART_SC450AI_MIPI_4M_30FPS_10BIT:
        case SMART_SC450AI_MIPI_4M_30FPS_10BIT_WDR2TO1:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, sc450ai);
            break;
        case SMART_SC3338_MIPI_3M_30FPS_10BIT:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, sc3338);
            break;
        case OMNIVISION_OS04C10_MIPI_4M_30FPS_10BIT:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, os04c10);
            break;
        case OMNIVISION_OS04J10_MIPI_4M_30FPS_12BIT:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, os04j10);
            break;
        case GALAXYCORE_GC4663_MIPI_4M_30FPS_10BIT:
        case GALAXYCORE_GC4663_MIPI_4M_25FPS_10BIT_WDR2TO1:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, gc4663);
            break;
        case GALAXYCORE_GC2083_MIPI_2M_30FPS_10BIT:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, gc2083);
            break;
        case OMNIVISION_OS02K10_MIPI_2M_30FPS_10BIT:
        case OMNIVISION_OS02K10_MIPI_2M_30FPS_12BIT_BUILT_IN:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, os02k10);
            break;
        case SONY_IMX415_MIPI_8M_30FPS_10BIT:
        case SONY_IMX415_MIPI_8M_30FPS_10BIT_WDR2TO1:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, imx415);
            break;
        case SONY_IMX378_MIPI_2M_120FPS_10BIT:
        case SONY_IMX378_MIPI_8M_30FPS_10BIT:
        case SONY_IMX378_MIPI_12M_30FPS_12BIT:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, imx378);
            break;
        case SONY_IMX678_MIPI_8M_30FPS_12BIT:
        case SONY_IMX678_MIPI_8M_30FPS_10BIT_WDR2TO1:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, imx678);
            break;
        case SONY_IMX766_MIPI_12M_18FPS_10BIT:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, imx766);
            break;
        case SONY_IMX664_MIPI_4M_60FPS_10BIT:
        case SONY_IMX664_MIPI_1M_240FPS_10BIT:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, imx664);
            break;
        case SONY_IMX307_MIPI_2M_2L_30FPS_10BIT:
        case SONY_IMX307_MIPI_2M_2L_30FPS_10BIT_WDR2TO1:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, imx307);
            break;
        case GALAXYCORE_GC5603_MIPI_5M_30FPS_10BIT:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, gc5603);
            break;
        case OMNIVISION_OX03F10_MIPI_1M_10FPS_14BIT_BUILT_IN:
        case OMNIVISION_OX03F10_MIPI_3M_60FPS_14BIT_BUILT_IN:
        case OMNIVISION_OX03F10_MIPI_3M_60FPS_10BIT:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, ox03f10);
            break;
        case SMART_SC4336_MIPI_4M_30FPS_10BIT:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, sc4336);
            break;
        case OMNIVISION_OS04A10_MIPI_4M_30FPS_12BIT:
        case OMNIVISION_OS04A10_MIPI_4M_30FPS_10BIT_WDR2TO1:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, os04a10);
            break;
        case OMNIVISION_OX05B1S_MIPI_1M_30FPS_10BIT:
        case OMNIVISION_OX05B1S_MIPI_5M_60FPS_10BIT:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, ox05b1s);
            break;
        case CVSENS_CV8001_MIPI_8M_20FPS_10BIT:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, cv8001);
            break;
        case SMART_SC485SL_MIPI_4M_4LANE_30FPS_12BIT:
        case SMART_SC485SL_MIPI_4M_2LANE_30FPS_12BIT:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, sc485sl);
            break;
        case OMNIVISION_OS08E10_MIPI_8M_30FPS_10BIT:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, os08e10);
            break;
        case OMNIVISION_OV12890_MIPI_8M_30FPS_10BIT:
        case OMNIVISION_OV12890_MIPI_12M_25FPS_10BIT:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, ov12890);
            break;
        case GALAXYCORE_GC4602_MIPI_4M_30FPS_10BIT:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, gc4602);
            break;
        case SONY_IMX258_MIPI_2M_30FPS_10BIT:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, imx258);
            break;
        case SONY_imx728_MIPI_2M_30FPS_12BIT_BUILT_IN:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, imx728);
            break;  

        case OMNIVISION_OX03C10_MIPI_2M_30FPS_12BIT_BUILT_IN:
            XMEDIA_SENSOR_UNREGISTER_DRIVER(pipe, ox03c10);
            break;    

        default:
            SAMPLE_ERR("sensor %d type not c\n", sensor_type);
            break;
    }
    return XMEDIA_SUCCESS;
}

xmedia_bool sample_comm_isp_is_wdr_mode(sample_comm_sensor_type sensor_type)
{
    if (sensor_type == SONY_IMX290_MIPI_2M_30FPS_10BIT_WDR2TO1 ||
        sensor_type == SONY_IMX307_MIPI_2M_2L_30FPS_10BIT_WDR2TO1 ||
        sensor_type == SONY_IMX678_MIPI_8M_30FPS_10BIT_WDR2TO1 ||
        sensor_type == GALAXYCORE_GC4663_MIPI_4M_25FPS_10BIT_WDR2TO1 ||
        sensor_type == SMART_SC8238_MIPI_2M_15FPS_10BIT_WDR2TO1 ||
        sensor_type == SMART_SC8238_MIPI_3M_15FPS_10BIT_WDR2TO1 ||
        sensor_type == SMART_SC8238_MIPI_4M_15FPS_10BIT_WDR2TO1 ||
        sensor_type == SMART_SC8238_MIPI_5M_15FPS_10BIT_WDR2TO1 ||
        sensor_type == SMART_SC8238_MIPI_8M_15FPS_10BIT_WDR2TO1 ||
        sensor_type == OMNIVISION_OS08A20_MIPI_2M_30FPS_10BIT_WDR2TO1 ||
        sensor_type == OMNIVISION_OS08A20_MIPI_4M_30FPS_10BIT_WDR2TO1 ||
        sensor_type == OMNIVISION_OS08A20_MIPI_5M_30FPS_10BIT_WDR2TO1 ||
        sensor_type == OMNIVISION_OS08A20_MIPI_8M_30FPS_10BIT_WDR2TO1 ||
        sensor_type == OMNIVISION_OS05A10_MIPI_4M_30FPS_10BIT_WDR2TO1 ||
        sensor_type == OMNIVISION_OS05A10_MIPI_5M_30FPS_10BIT_WDR2TO1 ||
        sensor_type == SMART_SC850SL_MIPI_8M_30FPS_10BIT_WDR2TO1 ||
        sensor_type == SMART_SC850SL_MIPI_5M_30FPS_10BIT_WDR2TO1 ||
        sensor_type == SMART_SC850SL_MIPI_4M_30FPS_10BIT_WDR2TO1 ||
        sensor_type == SMART_SC450AI_MIPI_4M_30FPS_10BIT_WDR2TO1 ||
        sensor_type == SMART_SC200AI_MIPI_2M_30FPS_10BIT_WDR2TO1 ||
        sensor_type == SMART_SC500AI_MIPI_5M_30FPS_10BIT_WDR2TO1 ||
        sensor_type == SMART_SC530AI_MIPI_5M_4L_30FPS_10BIT_WDR2TO1 ||
        sensor_type == OMNIVISION_OS04A10_MIPI_4M_30FPS_10BIT_WDR2TO1 ||
        sensor_type == SMART_SC465SL_MIPI_4M_30FPS_4LANE_10BIT_WDR2TO1 ||
        sensor_type == SONY_IMX415_MIPI_8M_30FPS_10BIT_WDR2TO1
        ) {
        return XMEDIA_TRUE;
    }

    return XMEDIA_FALSE;
}

xmedia_void sample_comm_isp_set_multi_pipe_mode(xmedia_bool multi_pipe_mode,
    xmedia_s32 master_pipe_id, xmedia_s32 slave_pipe_id)
{
    g_multi_pipe_mode = multi_pipe_mode;
    g_multi_pipe_id[0] = master_pipe_id;
    g_multi_pipe_id[1] = slave_pipe_id;
}

xmedia_void sample_comm_isp_get_sensor_info(sample_isp_param *isp_param, sample_vi_config *vi_config)
{
    xmedia_s32 i;
    xmedia_s32 dev;
    xmedia_s32 pipe;

    for (dev = 0; dev < VI_MAX_DEV_NUM; dev++) {
        if (vi_config->dev_info[dev].dev_en == XMEDIA_FALSE) {
            continue;
        }

        for (i = 0; i < VI_DEV_BIND_PIPE_NUM; i++) {
            pipe = vi_config->dev_bind_pipe[dev].pipe[i];
            if (pipe == -1) {
                continue;
            }

            if (isp_param->isp_info[pipe].isp_pipe_en == XMEDIA_FALSE) {
                continue;
            }

            if (isp_param->isp_info[pipe].isp_sensor_en == XMEDIA_FALSE) {
                continue;
            }

            isp_param->isp_info[pipe].sns_cfg.ctrl_sig.clk_ch = vi_config->dev_info[dev].sns_clk_id;
            isp_param->isp_info[pipe].sns_cfg.ctrl_sig.rst_ch = vi_config->dev_info[dev].sns_clk_id;
            isp_param->isp_info[pipe].sns_cfg.comm_bus.type = XMEDIA_SENSOR_BUS_TYPE_I2C;
            isp_param->isp_info[pipe].sns_cfg.comm_bus.i2c_dev = vi_config->dev_info[dev].i2c_id;
            if (isp_param->isp_info[pipe].serdes_enable != XMEDIA_TRUE) {
                isp_param->isp_info[pipe].i2c_addr_en = vi_config->dev_info[dev].dev_i2c_en;
                isp_param->isp_info[pipe].i2c_addr = vi_config->dev_info[dev].dev_i2c_addr;
            }
        }
    }
}

static xmedia_void sample_comm_isp_set_dynamic_fps(xmedia_s32 pipe, xmedia_u32 iso, xmedia_u32 exp_time, xmedia_s32 sensor_type, xmedia_float max_fps)
{
    static sampel_comm_isp_dynamic_fps dynamic_fps[ISP_MAX_PIPE_NUM] = {0};
    xmedia_u64 exp = (xmedia_u64)iso * exp_time;
    xmedia_u64 *ptr_threshold = NULL;
    xmedia_float fps;
    xmedia_isp_attr isp_attr = {0};
    xmedia_u32 exp_level = 0;
    xmedia_u32 fps_max_num = 6;

    xmedia_u64 exp_ltoh_threshold[16] = {5000000,10000000,20000000,40000000,80000000,80000000};
    xmedia_u64 exp_htol_threshold[16] = {5000000,10000000,20000000,40000000,80000000,80000000};
    xmedia_float fps_threshold[16] = {30.0, 20.0, 12.0, 10.0, 10.0,10.0};

    if (SMART_SC200AI_MIPI_2M_30FPS_10BIT == sensor_type) {
        xmedia_u64 exp_ltoh_threshold_sns[6] = {58000000, 100000000, 420000000, 900000000,3000000000,4800000000};
        xmedia_u64 exp_htol_threshold_sns[6] = {45000000,  58000000, 110000000, 420000000, 900000000,3000000000};
        xmedia_float fps_threshold_sns[6] = {30.0, 20.0, 15.0, 10.0, 7.0, 3.0};
        fps_max_num = 6;

        memcpy(exp_ltoh_threshold, exp_ltoh_threshold_sns, sizeof(xmedia_u64)*fps_max_num);
        memcpy(exp_htol_threshold, exp_htol_threshold_sns, sizeof(xmedia_u64)*fps_max_num);
        memcpy(fps_threshold, fps_threshold_sns, sizeof(xmedia_float)*fps_max_num);
    } else if (SMART_SC450AI_MIPI_4M_30FPS_10BIT == sensor_type) {
        xmedia_u64 exp_ltoh_threshold_sns[6] = {58000000, 100000000, 420000000, 900000000,3000000000,4800000000};
        xmedia_u64 exp_htol_threshold_sns[6] = {45000000,   58000000, 110000000, 420000000, 900000000,3000000000};
        xmedia_float fps_threshold_sns[6] = {30.0, 20.0, 15.0, 10.0, 7.0, 6.0};
        fps_max_num = 6;

        memcpy(exp_ltoh_threshold, exp_ltoh_threshold_sns, sizeof(xmedia_u64)*fps_max_num);
        memcpy(exp_htol_threshold, exp_htol_threshold_sns, sizeof(xmedia_u64)*fps_max_num);
        memcpy(fps_threshold, fps_threshold_sns, sizeof(xmedia_float)*fps_max_num);
    } else if (OMNIVISION_OS04A10_MIPI_4M_30FPS_12BIT == sensor_type) {
        xmedia_u64 exp_ltoh_threshold_sns[6] = {32000000, 64000000, 128000000, 512000000, 1024000000, 1504000000};
        xmedia_u64 exp_htol_threshold_sns[6] = {34000000, 68000000, 132000000, 520000000, 1104000000, 1604000000};
        xmedia_float fps_threshold_sns[6] = {25.0, 25.0, 25.0, 25.0, 12.0, 12.0};
        fps_max_num = 6;

        memcpy(exp_ltoh_threshold, exp_ltoh_threshold_sns, sizeof(xmedia_u64)*fps_max_num);
        memcpy(exp_htol_threshold, exp_htol_threshold_sns, sizeof(xmedia_u64)*fps_max_num);
        memcpy(fps_threshold, fps_threshold_sns, sizeof(xmedia_float)*fps_max_num);
    } else if (SMART_SC485SL_MIPI_4M_4LANE_30FPS_12BIT == sensor_type) {
        xmedia_u64 exp_ltoh_threshold_sns[6] = {32000000, 64000000, 128000000, 512000000, 1024000000, 1504000000};
        xmedia_u64 exp_htol_threshold_sns[6] = {34000000, 68000000, 132000000, 520000000, 1104000000, 1604000000};
        xmedia_float fps_threshold_sns[6] = {25.0, 25.0, 25.0, 25.0, 12.0, 12.0};
        fps_max_num = 6;

        memcpy(exp_ltoh_threshold, exp_ltoh_threshold_sns, sizeof(xmedia_u64)*fps_max_num);
        memcpy(exp_htol_threshold, exp_htol_threshold_sns, sizeof(xmedia_u64)*fps_max_num);
        memcpy(fps_threshold, fps_threshold_sns, sizeof(xmedia_float)*fps_max_num);
    } else if (OMNIVISION_OX03F10_MIPI_3M_60FPS_14BIT_BUILT_IN == sensor_type) {
        xmedia_u64 exp_ltoh_threshold_sns[6] = {14000000, 180000000, 220000000,  270000000, 270000000, 270000000};
        xmedia_u64 exp_htol_threshold_sns[6] = {14000000, 180000000, 220000000,  270000000, 270000000, 270000000};
        xmedia_float fps_threshold_sns[6] =    {50.0, 40.0, 30.0, 25.0, 20.0, 20.0};
        fps_max_num = 6;

        memcpy(exp_ltoh_threshold, exp_ltoh_threshold_sns, sizeof(xmedia_u64)*fps_max_num);
        memcpy(exp_htol_threshold, exp_htol_threshold_sns, sizeof(xmedia_u64)*fps_max_num);
        memcpy(fps_threshold, fps_threshold_sns, sizeof(xmedia_float)*fps_max_num);
    } else {
        usleep(100 * 1000);
        return;
    }

    if (max_fps < fps_threshold[0]) {
        usleep(100 * 1000);
        return;
    }

    if (exp >= dynamic_fps[pipe].last_exp) {
        ptr_threshold = exp_ltoh_threshold;
    } else {
        ptr_threshold = exp_htol_threshold;
    }

    if (exp > ptr_threshold[fps_max_num - 1]) {
        exp_level = fps_max_num - 1;
    } else {
        for (exp_level = 0;(exp > ptr_threshold[exp_level]) && (exp_level < fps_max_num);exp_level++ ) {
            }
    }

    if (exp_level == dynamic_fps[pipe].last_level)
    {
        dynamic_fps[pipe].stable_count++;
    } else {
        dynamic_fps[pipe].stable_count = 0;
        dynamic_fps[pipe].last_level = exp_level;
    }

    dynamic_fps[pipe].last_exp = exp;

    if (dynamic_fps[pipe].stable_count > 15)
    {
        fps = fps_threshold[exp_level];
        if (fps != dynamic_fps[pipe].last_fps) {
            xmedia_isp_get_attr(pipe, &isp_attr);
            isp_attr.fps = fps;
            xmedia_isp_set_attr(pipe, &isp_attr);

            if (g_multi_pipe_mode == XMEDIA_TRUE) {
                xmedia_isp_get_attr(g_multi_pipe_id[1], &isp_attr);
                isp_attr.fps = fps;
                xmedia_isp_set_attr(g_multi_pipe_id[1], &isp_attr);
            }

            dynamic_fps[pipe].last_fps = fps;
        }
        dynamic_fps[pipe].stable_count = 0;
    }
}

static xmedia_void *sample_comm_isp_task(xmedia_void *args)
{
    sample_comm_isp_task_param param = *((sample_comm_isp_task_param *)args);
    xmedia_s32 pipe = param.pipe;
    xmedia_ae_exp_info exp_info;
    xmedia_s32 ret;

    while (XMEDIA_FALSE == g_isp_task_exit[pipe])
    {
        ret = xmedia_ae_query_exposure_info(pipe, &exp_info);
        if (ret !=  XMEDIA_SUCCESS) {
            SAMPLE_ERR("xmedia_ae_query_exposure_info failed !\n");
            continue;
        }

        if ((g_multi_pipe_mode == XMEDIA_FALSE) ||
            ((g_multi_pipe_mode == XMEDIA_TRUE) && (pipe == g_multi_pipe_id[0]))) {
            sample_comm_isp_set_dynamic_fps(pipe, exp_info.iso, exp_info.exp_time, param.sensor_type, param.max_fps);
        }

        usleep(30000);
    }
    return XMEDIA_NULL;
}

static xmedia_s32 sample_comm_isp_create_task(sample_comm_isp_task_param task_param)
{
    xmedia_s32 ret;

    g_isp_task_exit[task_param.pipe] = XMEDIA_FALSE;
    ret = pthread_create(&g_isp_task_id[task_param.pipe], NULL, sample_comm_isp_task, &task_param);
    usleep(20 * 1000);
    return ret;
}

static xmedia_void sample_comm_isp_task_exit(xmedia_s32 pipe)
{
    g_isp_task_exit[pipe] = XMEDIA_TRUE;
    if (g_isp_task_id[pipe]) {
        pthread_join(g_isp_task_id[pipe],NULL);
    }

}

static xmedia_s32 sample_comm_isp_set_bayer_out_fmt(xmedia_u32 isp_pipe,
        xmedia_video_bayer_format bayer_in_fmt)
{
    xmedia_s32 ret;
    xmedia_isp_rgbir_attr rgbir_attr = { 0 };

    ret = xmedia_isp_get_rgbir_attr(isp_pipe, &rgbir_attr);
    CHECK_RET(ret, "get rgbir attr failed");

    if (bayer_in_fmt == XMEDIA_VIDEO_BAYER_FMT_RGGB ||
        bayer_in_fmt == XMEDIA_VIDEO_BAYER_FMT_GRBG ||
        bayer_in_fmt == XMEDIA_VIDEO_BAYER_FMT_GBRG ||
        bayer_in_fmt == XMEDIA_VIDEO_BAYER_FMT_BGGR) {
        return XMEDIA_SUCCESS;
    } else if(bayer_in_fmt == XMEDIA_VIDEO_BAYER_FMT_GRGBI ||
              bayer_in_fmt == XMEDIA_VIDEO_BAYER_FMT_GBGRI ||
              bayer_in_fmt == XMEDIA_VIDEO_BAYER_FMT_IRGBG ||
              bayer_in_fmt == XMEDIA_VIDEO_BAYER_FMT_IBGRG) {
        rgbir_attr.out_pattern = XMEDIA_VIDEO_BAYER_FMT_GRBG;
    } else {
        rgbir_attr.out_pattern = XMEDIA_VIDEO_BAYER_FMT_RGGB;
    }

    ret = xmedia_isp_set_rgbir_attr(isp_pipe, &rgbir_attr);
    CHECK_RET(ret, "set rgbir attr failed");

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_isp_load_pq_bin(sample_isp_pq_info *pq_info)
{
    xmedia_s32 ret;
    xmedia_s32 exit_status;
    xmedia_char cmd[128];

    CHECK_NULL_PTR(pq_info);
    CHECK_NULL_PTR(pq_info->bin_file_path);

    // 1. 检查pq_bin工具是否存在
    if (access("./pq_bin", F_OK) == 0) {
        snprintf(cmd, sizeof(cmd) - 1, "./pq_bin %d %d %d %d %d %d %d %s",
                pq_info->isp_en, pq_info->vpss_en, pq_info->mcf_en,
                pq_info->vi_pipe, pq_info->vpss_pipe, pq_info->mcf_pipe, pq_info->mcf_ichn,
                pq_info->bin_file_path);
    } else if (access("../pq_bin/pq_bin", F_OK) == 0) {
        snprintf(cmd, sizeof(cmd) - 1, "../pq_bin/pq_bin %d %d %d %d %d %d %d %s",
                pq_info->isp_en, pq_info->vpss_en, pq_info->mcf_en,
                pq_info->vi_pipe, pq_info->vpss_pipe, pq_info->mcf_pipe, pq_info->mcf_ichn,
                pq_info->bin_file_path);
    } else {
        SAMPLE_ERR("pq_bin not exist.\n");
        return XMEDIA_ERRCODE_NOT_EXIST;
    }

    // 2. 检查算法参数二进制文件是否存在
    if (access(pq_info->bin_file_path, F_OK) != 0) {
        SAMPLE_ERR("%s not exist.\n", pq_info->bin_file_path);
        return XMEDIA_ERRCODE_NOT_EXIST;
    }

    // 3. 运行pq_bin工具以导入算法参数
    SAMPLE_PRT("import pq: %s\n", cmd);
    ret = system(cmd);
    if(ret == -1) {
        SAMPLE_ERR("load pq bin failed. child process could not be created.\n");
        return XMEDIA_FAILURE;
    } else {
        if(WIFEXITED(ret)) {
            exit_status = WEXITSTATUS(ret);
            if(exit_status != 0) {
                SAMPLE_ERR("load pq bin failed.\n");
                return XMEDIA_FAILURE;
            }
        } else {
            SAMPLE_ERR("load pq bin failed.\n");
            return XMEDIA_FAILURE;
        }
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_isp_enable_fpn(xmedia_u32 isp_pipe)
{
    FILE *file = XMEDIA_NULL;
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_u32 file_size;
    xmedia_u32 buff_size;
    xmedia_void *fpn_buff = XMEDIA_NULL;
    xmedia_isp_attr isp_attr = { 0 };
    xmedia_isp_fpn_attr fpn_attr = { 0 };

    // 1. 检查bin文件是否存在
    if (access("FPN.bin", F_OK) != 0) {
        SAMPLE_ERR("FPN.bin not exist.\n");
        return XMEDIA_ERRCODE_NOT_EXIST;
    }

    // 2. 检查大小是否合适
    file = fopen("FPN.bin", "rb");
    if (file == XMEDIA_NULL) {
        SAMPLE_ERR("open FPN.bin failed.\n");
        return XMEDIA_ERRCODE_OPEN_FAILED;
    }

    fseek(file, 0, SEEK_END);
    file_size = ftell(file);
    fseek(file, 0, SEEK_SET);

    xmedia_isp_get_attr(isp_pipe, &isp_attr);
    buff_size = (isp_attr.size.width + 15) / 16 * 16 * isp_attr.size.height;

    if (file_size != buff_size) {
        SAMPLE_ERR("file size not match. file_size = %u. buff_size = %u.\n", file_size, buff_size);
        ret = XMEDIA_FAILURE;
        goto EXIT;
    }

    // 3. 申请buffer,读取文件
    g_isp_fpn_buff[isp_pipe] = xmedia_mmz_alloc(NULL, "isp_fpn_bin", buff_size);
    if (g_isp_fpn_buff[isp_pipe] == XMEDIA_NULL) {
        SAMPLE_ERR("xmedia_mmz_alloc failed. size = %u.\n", buff_size);
        ret = XMEDIA_ERRCODE_NOT_ENOUGH_MEMORY;
        goto EXIT;
    }

    fpn_buff = xmedia_mmz_map(g_isp_fpn_buff[isp_pipe], buff_size, XMEDIA_FALSE);
    if (fpn_buff == XMEDIA_NULL) {
        SAMPLE_ERR("xmedia_mmz_map failed. size = %u.\n", buff_size);
        ret = XMEDIA_ERRCODE_NOT_ENOUGH_MEMORY;
        goto EXIT;
    }

    fread(fpn_buff, buff_size, 1, file);
    xmedia_mmz_unmap(fpn_buff);

    fpn_attr.enable = XMEDIA_TRUE;
    fpn_attr.fpn_frm_info.frame.addr.y_phy_addr = g_isp_fpn_buff[isp_pipe];
    ret = xmedia_isp_set_fpn_attr(isp_pipe, &fpn_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_ERR("xmedia_isp_set_fpn_attr failed.\n");
    }
    SAMPLE_PRT("xmedia_isp_set_fpn_attr success.\n");

EXIT:
    fclose(file);
    return ret;
}

xmedia_s32 sample_comm_isp_disable_fpn(xmedia_u32 isp_pipe)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_isp_fpn_attr fpn_attr = { 0 };

    fpn_attr.enable = XMEDIA_FALSE;
    ret = xmedia_isp_set_fpn_attr(isp_pipe, &fpn_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_ERR("xmedia_isp_set_fpn_attr failed.\n");
        return ret;
    }

    if (g_isp_fpn_buff[isp_pipe] == XMEDIA_NULL) {
        return XMEDIA_SUCCESS;
    }

    ret = xmedia_mmz_free(g_isp_fpn_buff[isp_pipe]);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_ERR("xmedia_mmz_free failed.\n");
        return ret;
    }
    g_isp_fpn_buff[isp_pipe] = XMEDIA_NULL;

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_isp_init(sample_isp_param *isp_param, sample_vi_config *vi_config)
{
    xmedia_s32 ret;
    xmedia_s32 i = 0;
    sample_comm_isp_task_param task_param;

    xmedia_isp_config *isp_cfg = XMEDIA_NULL;
    CHECK_NULL_PTR(isp_param);

    // 根据板子类型确定vi_config的i2c, 然后给sensor配置i2c的相关信息和sensor的其他属性
    sample_comm_isp_get_sensor_info(isp_param, vi_config);

    for (i = 0; i < ISP_MAX_PIPE_NUM; i++) {
        if (XMEDIA_FALSE == isp_param->isp_info[i].isp_pipe_en) {
            continue;
        }

        if (-1 == isp_param->pipe[i]) {
            continue;
        }

        // printf("---tyz sample_comm_isp_init 002 \n\n");

        if (XMEDIA_TRUE == isp_param->isp_info[i].isp_sensor_en) {
            // 注册sensor驱动，并配备sensor线序、i2c等
            ret = sample_comm_isp_sensor_init(isp_param->pipe[i], &(isp_param->isp_info[i]));
            if (XMEDIA_SUCCESS != ret) {
                SAMPLE_ERR("sensor init fail\n");
                return ret;
            }
        }

        isp_cfg = &(isp_param->isp_info[i].isp_config);

        if (isp_param->isp_info[i].isp_sensor_en == XMEDIA_TRUE) {
            // 向ISP注册AE库
            ret = xmedia_ae_register(isp_param->pipe[i]);
            CHECK_RET(ret, "ae register");

            // 向ISP注册AWB库
            ret = xmedia_awb_register(isp_param->pipe[i]);
            CHECK_RET(ret, "awb register");

            ret = sample_comm_isp_get_sensor_bayer_fmt(isp_param->pipe[i], isp_cfg->size, isp_cfg->wdr_mode,
                                                    isp_param->isp_info[i].mirror, isp_param->isp_info[i].flip,
                                                    &isp_cfg->bayer_fmt);
            CHECK_RET(ret, "get bayer fmt failed");
        }

        // 初始化isp firmware
        ret = xmedia_isp_init(isp_param->pipe[i], isp_cfg);
        CHECK_RET(ret, "isp init");

        if (isp_param->isp_info[i].isp_sensor_en == XMEDIA_TRUE) {
            task_param.sensor_type = isp_param->isp_info[i].sensor_type;
            task_param.pipe = isp_param->pipe[i];
            task_param.wdr_mode = isp_cfg->wdr_mode;
            task_param.max_fps = isp_cfg->fps;
            sample_comm_isp_create_task(task_param);
            // When in rgbir mode, need set bayer out fmt after setting mirror or flip.
            ret = sample_comm_isp_get_sensor_bayer_fmt(isp_param->pipe[i], isp_cfg->size, isp_cfg->wdr_mode,
                                        isp_param->isp_info[i].mirror, isp_param->isp_info[i].flip,
                                        &isp_cfg->bayer_fmt);
            CHECK_RET(ret, "get bayer fmt failed");

            ret = sample_comm_isp_set_bayer_out_fmt(isp_param->pipe[i], isp_cfg->bayer_fmt);
            CHECK_RET(ret, "set bayer out failed");
        }
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_isp_exit(sample_isp_param *isp_param)
{
    xmedia_s32 i = 0;
    xmedia_s32 ret;

    CHECK_NULL_PTR(isp_param);

    for (i = 0; i < ISP_MAX_PIPE_NUM; i++) {
        if (XMEDIA_FALSE == isp_param->isp_info[i].isp_pipe_en) {
            continue;
        }

        if (-1 == isp_param->pipe[i]) {
            continue;
        }

        if (isp_param->isp_info[i].isp_sensor_en == XMEDIA_TRUE) {
            sample_comm_isp_task_exit(isp_param->pipe[i]);
        }

        ret = xmedia_isp_exit(isp_param->pipe[i]);
        CHECK_RET(ret, "isp exit");

        if (XMEDIA_TRUE == isp_param->isp_info[i].isp_sensor_en) {
            ret = xmedia_ae_unregister(isp_param->pipe[i]);
            CHECK_RET(ret, "ae unregister");

            ret = xmedia_awb_unregister(isp_param->pipe[i]);
            CHECK_RET(ret, "awb unregister");

            ret = sample_comm_isp_sensor_exit(isp_param->pipe[i], isp_param->isp_info[i].sensor_type);
            if (ret != XMEDIA_SUCCESS) {
                SAMPLE_PRT("xmedia_isp_exit fail!\n");
                return ret;
            }
        }
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_isp_start(sample_isp_param *isp_param)
{
    xmedia_s32 i = 0;
    xmedia_s32 ret;

    CHECK_NULL_PTR(isp_param);
    for (i = 0; i < ISP_MAX_PIPE_NUM; i++) {
        if (XMEDIA_FALSE == isp_param->isp_info[i].isp_pipe_en) {
            continue;
        }

        if (-1 == isp_param->pipe[i]) {
            continue;
        }

        // 运行ISP firmware
        ret = xmedia_isp_start(isp_param->pipe[i]);
        CHECK_RET(ret, "isp start");

        if (XMEDIA_TRUE == isp_param->isp_info[i].isp_sensor_en) {
            ret = xmedia_sensor_start(isp_param->pipe[i]);
            CHECK_RET(ret, "sensor start");

            if (isp_param->isp_info[i].mirror) {
                ret = xmedia_sensor_mirror(isp_param->pipe[i], isp_param->isp_info[i].mirror);
                CHECK_RET(ret, "sensor mirror");
            }

            if (isp_param->isp_info[i].flip) {
                ret = xmedia_sensor_flip(isp_param->pipe[i], isp_param->isp_info[i].flip);
                CHECK_RET(ret, "sensor flip");
            }
        }
    }
    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_isp_stop(sample_isp_param *isp_param)
{
    xmedia_s32 i = 0;
    xmedia_s32 ret;

    CHECK_NULL_PTR(isp_param);
    for (i = 0; i < ISP_MAX_PIPE_NUM; i++) {
        if (XMEDIA_FALSE == isp_param->isp_info[i].isp_pipe_en) {
            continue;
        }

        if (-1 == isp_param->pipe[i]) {
            continue;
        }

        ret = xmedia_isp_stop(isp_param->pipe[i]);
        CHECK_RET(ret, "isp stop");

        if (XMEDIA_TRUE == isp_param->isp_info[i].isp_sensor_en) {
            ret = xmedia_sensor_stop(isp_param->pipe[i]);
            CHECK_RET(ret, "sensor stop");
        }
    }
    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_isp_get_sensor_bayer_fmt(xmedia_u32 pipe, xmedia_video_size size, xmedia_video_wdr_mode wdr_mode,
                                                xmedia_bool mirror, xmedia_bool flip,
                                                xmedia_video_bayer_format *bayer_fmt)
{
    xmedia_sensor_property property;
    xmedia_s32 ret;

    ret = xmedia_sensor_get_property(pipe, &property);
    CHECK_RET(ret, "get sensor property");

    if (mirror && flip) {
        *bayer_fmt = property.bayer_format[XMEDIA_SENSOR_MIRROR_FLIP_TYPE_MIRROR_FLIP];
    } else if (mirror) {
        *bayer_fmt = property.bayer_format[XMEDIA_SENSOR_MIRROR_FLIP_TYPE_MIRROR];
    } else if (flip) {
        *bayer_fmt = property.bayer_format[XMEDIA_SENSOR_MIRROR_FLIP_TYPE_FLIP];
    } else {
        *bayer_fmt = property.bayer_format[XMEDIA_SENSOR_MIRROR_FLIP_TYPE_NORMAL];
    }

    return ret;
}

xmedia_s32 sample_comm_isp_get_sensor_property(xmedia_s32 dev, sample_vi_config *vi_info,
    xmedia_sensor_property *property)
{
    xmedia_s32 ret;
    xmedia_s32 j;
    xmedia_s32 min_pipe = -1;

    if (vi_info->dev_info[dev].sensor_type == RAYTHINK_ELF_C256_DC_256_192_8BIT) {
        property->bit_rate = 0;
        return XMEDIA_SUCCESS;
    }

    if (sample_comm_isp_is_wdr_mode(vi_info->dev_info[dev].sensor_type)) {
        for (j = 0; j < VI_DEV_BIND_PIPE_NUM - 1; j++) {
            min_pipe = (vi_info->dev_bind_pipe[dev].pipe[j] <= vi_info->dev_bind_pipe[dev].pipe[j + 1] ?
                vi_info->dev_bind_pipe[dev].pipe[j] : vi_info->dev_bind_pipe[dev].pipe[j + 1]);
        }
        if (min_pipe != -1) {
            ret = xmedia_sensor_get_property(min_pipe, property);
            CHECK_RET(ret, "sensor get property");
        }
    } else {
        for (j = 0; j < VI_DEV_BIND_PIPE_NUM; j++) {
            if (vi_info->dev_bind_pipe[dev].pipe[j] != -1) {
                ret = xmedia_sensor_get_property(vi_info->dev_bind_pipe[dev].pipe[j], property);
                CHECK_RET(ret, "sensor get property");
            }
       }
   }

   return XMEDIA_SUCCESS;
}

#define AINR_MODE_FLIE_NUM 3

static xmedia_char *g_ainr_4M_model_name[AINR_MODE_FLIE_NUM] = {"model/4M_uncompress/neuron_network_0.xmm",
                                                             "model/4M_uncompress/neuron_network_1.xmm",
                                                             "model/4M_uncompress/neuron_network_2.xmm" };

static xmedia_char *g_ainr_4M_comp_model_name[AINR_MODE_FLIE_NUM] = {"model/4M_compress/neuron_network_0.xmm",
                                                                  "model/4M_compress/neuron_network_1.xmm",
                                                                  "model/4M_compress/neuron_network_2.xmm" };

static xmedia_char *g_ainr_5M_model_name[AINR_MODE_FLIE_NUM] = {"model/5M_uncompress/neuron_network_0.xmm",
                                                             "model/5M_uncompress/neuron_network_1.xmm",
                                                             "model/5M_uncompress/neuron_network_2.xmm" };

static xmedia_char *g_ainr_5M_comp_model_name[AINR_MODE_FLIE_NUM] = {"model/5M_compress/neuron_network_0.xmm",
                                                                  "model/5M_compress/neuron_network_1.xmm",
                                                                  "model/5M_compress/neuron_network_2.xmm" };

static xmedia_char *g_ainr_8M_model_name[AINR_MODE_FLIE_NUM] = {"model/8M_uncompress/neuron_network_0.xmm",
                                                             "model/8M_uncompress/neuron_network_1.xmm",
                                                             "model/8M_uncompress/neuron_network_2.xmm" };

static xmedia_char *g_ainr_8M_comp_model_name[AINR_MODE_FLIE_NUM] = {"model/8M_compress/neuron_network_0.xmm",
                                                                  "model/8M_compress/neuron_network_1.xmm",
                                                                  "model/8M_compress/neuron_network_2.xmm" };


static xmedia_s32 sample_comm_isp_get_file_size(const char *filename)
{
    xmedia_s32 ret;
    xmedia_s32 len;

    FILE *fp = fopen(filename, "r");

    if (!fp) {
        SAMPLE_PRT("cannot open %s\n", filename);
        return -1;
    }

    SAMPLE_PRT("model path：%s\n", filename);
    ret = fseek(fp, 0, SEEK_END);
    if (ret != 0) {
        fclose(fp);
        return -1;
    }

    len = ftell(fp);
    fclose(fp);

    return len;
}

static xmedia_s32 sample_comm_isp_copy_file_to_buff(const char *src_file, char *des,
                                       unsigned int offset, unsigned int size)
{
    xmedia_s32 ret;
    xmedia_u32 count;
    FILE *fp = fopen(src_file, "r");

    if (fp == NULL) {
        return -1;
    }

    ret = fseek(fp, offset, SEEK_SET);
    if (ret != 0) {
        fclose(fp);
        return -1;
    }

    count = fread(des, 1, size, fp);
    if (count != size) {
        SAMPLE_PRT("want to read size = 0x%x, in fact count = 0x%x\n", size, count);
        fclose(fp);
        return -1;
    }

    fclose(fp);

    return XMEDIA_SUCCESS;
}

// 将model读到buff中, 并返回buff地址
static xmedia_s32 sample_comm_isp_ainr_read_model_from_file_to_buff(xmedia_char *model_name, xmedia_char** model_des)
{
    xmedia_s32 ret;
    xmedia_s32 model_size = 0;
    xmedia_char *model = NULL;

    //读取网络模型文件到内存
    model_size = sample_comm_isp_get_file_size(model_name);
    if (model_size < 0) {
        SAMPLE_PRT("get model file size err.\n");
        return XMEDIA_FAILURE;
    }

    model = malloc(model_size);
    if (model == XMEDIA_NULL) {
        SAMPLE_PRT("malloc err\n");
        return XMEDIA_ERRCODE_NOT_ENOUGH_MEMORY;
    }

    ret = sample_comm_isp_copy_file_to_buff(model_name, model, 0, model_size);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("read model file failed!\n");
        free(model);
        return XMEDIA_FAILURE;
    }

    SAMPLE_PRT("read model from file to buff successed.\n");
    *model_des = model;
    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_comm_isp_ainr_load_model(sample_isp_param *isp_param, sample_vi_config *vi_config,
    xmedia_u32 index)
{
    xmedia_s32 ret = 0;
    xmedia_char *model[XMEDIA_ISP_AINR_MODEL_MAX_NUM] = { XMEDIA_NULL };
    xmedia_u8 i;
    xmedia_char **load_model_name = XMEDIA_NULL;
    xmedia_u32 raw_size = 0;

    raw_size = isp_param->isp_info[index].isp_config.size.width * isp_param->isp_info[index].isp_config .size.height;
    if ((raw_size >> 20) < 4) { // 当前4M模型 2688*1520
        if (vi_config->pipe_info[index].pipe_config.compress_mode == XMEDIA_VIDEO_COMPRESS_MODE_SLICE) {
            load_model_name = g_ainr_4M_comp_model_name;
        } else {
            load_model_name = g_ainr_4M_model_name;
        }
    } else if ((raw_size >> 20) >= 4 && (raw_size >> 20) < 5) { // 当前5M模型 2880*1620
        if (vi_config->pipe_info[index].pipe_config.compress_mode == XMEDIA_VIDEO_COMPRESS_MODE_SLICE) {
            load_model_name = g_ainr_5M_comp_model_name;
        } else {
            load_model_name = g_ainr_5M_model_name;
        }
    } else { // 当前8M模型 3840*2160
        if (vi_config->pipe_info[index].pipe_config.compress_mode == XMEDIA_VIDEO_COMPRESS_MODE_SLICE) {
            load_model_name = g_ainr_8M_comp_model_name;
        } else {
            load_model_name = g_ainr_8M_model_name;
        }
    }

    for (i = 0; i < AINR_MODE_FLIE_NUM; i++) {
        ret = sample_comm_isp_ainr_read_model_from_file_to_buff(load_model_name[i], &model[i]);
        SAMPLE_CHECK_RET_GOTO(ret, ERR0);
    }

    ret = xmedia_isp_load_ainr_model(isp_param->pipe[index], (xmedia_void *)model);
    SAMPLE_CHECK_RET_GOTO(ret, ERR0);

ERR0:
    for (i = 0; i < AINR_MODE_FLIE_NUM; i++) {
        free(model[i]);
    }
    return ret;
}

static xmedia_s32 sample_comm_isp_ainr_unload_model(sample_isp_param *isp_param)
{
    xmedia_u8 i;
    xmedia_s32 ret;
    xmedia_isp_ainr_attr ainr_attr = {0};

    for (i = 0; i < VI_MAX_PIPE_NUM; i++) {
        if (isp_param->isp_info[i].isp_pipe_en == XMEDIA_FALSE) {
            continue;
        }

        if (-1 == isp_param->pipe[i]) {
            continue;
        }

        // 卸载模型前, 关闭ainr
        ret = xmedia_isp_get_ainr_attr(isp_param->pipe[i], &ainr_attr);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_ERR("pipe %d isp get ainr attr failed\n", isp_param->pipe[i]);
            return ret;
        }

        ainr_attr.enable = XMEDIA_FALSE;
        ret = xmedia_isp_set_ainr_attr(isp_param->pipe[i], &ainr_attr);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_ERR("pipe %d isp set ainr attr failed\n", isp_param->pipe[i]);
            return ret;
        }

        xmedia_isp_unload_ainr_model(isp_param->pipe[i]);
    }

    return XMEDIA_SUCCESS;
}

// 必须在isp init后调用
xmedia_s32 sample_comm_isp_ainr_init(sample_isp_param *isp_param, sample_vi_config *vi_config)
{
    xmedia_u8  i;
    xmedia_s32 ret;
    xmedia_isp_ainr_attr ainr_attr = {0};
    xmedia_isp_bnr_attr bnr_attr = {0};

    for (i = 0; i < ISP_MAX_PIPE_NUM; i++) {
        if (XMEDIA_FALSE == isp_param->isp_info[i].isp_pipe_en) {
            continue;
        }

        if (-1 == isp_param->pipe[i]) {
            continue;
        }

        // 0. 加载模型前, 关闭ainr
        ret = xmedia_isp_get_ainr_attr(isp_param->pipe[i], &ainr_attr);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_ERR("pipe %d isp get ainr attr failed\n", isp_param->pipe[i]);
            return ret;
        }
        ainr_attr.enable = XMEDIA_FALSE;
        ret = xmedia_isp_set_ainr_attr(isp_param->pipe[i], &ainr_attr);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_ERR("pipe %d isp set ainr attr failed\n", isp_param->pipe[i]);
            return ret;
        }

        // 1.加载模型
        ret = sample_comm_isp_ainr_load_model(isp_param, vi_config, i);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_ERR("isp load model failed\n");
            return ret;
        }

        // 2.设置ainr
        ainr_attr.enable  = XMEDIA_TRUE;
        ainr_attr.op_type = XMEDIA_VIDEO_OPERATION_MODE_MANUAL;
        ainr_attr.manual_attr.pos_gain = 64;
        ainr_attr.manual_attr.gau_gain = 64;
        ret = xmedia_isp_set_ainr_attr(isp_param->pipe[i], &ainr_attr);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_ERR("pipe %d isp set ainr attr failed\n", isp_param->pipe[i]);
            sample_comm_isp_ainr_unload_model(isp_param);
            return ret;
        }

        // 3.设置bnr中的tnr开启(目前默认按照ainr post模式，必须开启tnr)
        ret = xmedia_isp_get_bnr_attr(isp_param->pipe[i], &bnr_attr);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_ERR("pipe %d isp set bnr attr failed\n", isp_param->pipe[i]);
            sample_comm_isp_ainr_unload_model(isp_param);
            return ret;
        }
        bnr_attr.enable = XMEDIA_TRUE;
        bnr_attr.ainr_pos_switch = XMEDIA_ISP_BNR_AINR_POS_POST;
        bnr_attr.tnr_enable = XMEDIA_TRUE;
        ret = xmedia_isp_set_bnr_attr(isp_param->pipe[i], &bnr_attr);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_ERR("pipe %d isp set bnr attr failed\n", isp_param->pipe[i]);
            sample_comm_isp_ainr_unload_model(isp_param);
            return ret;
        }
    }

    return XMEDIA_SUCCESS;
}

// 必须在isp exit前调用
xmedia_void sample_comm_isp_ainr_exit(sample_isp_param *isp_param)
{
    sample_comm_isp_ainr_unload_model(isp_param);
    return;
}
