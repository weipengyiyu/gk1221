#include <stdlib.h>
#include <string.h>
#include "ov12890.h"
#include "ov12890_ctrl.h"
#include "ov12890_ex.h"
#include "xmedia_isp.h"

#define OV12890_NAME          "OV12890"
#define OV12890_SPECS_MAX_NUM 2

#ifdef __linux__
#define OV12890_ISP_DEFAULT_SUPPORT
#endif

#define OV12890_8M_BIT_RATE_LINEAR   1488
#define OV12890_12M_BIT_RATE_LINEAR  1104

#define OV12890_REG_ADDR_STANDBY 0x0100

#define OV12890_RES_IS_2160P(w, h) ((w) == 3840 && (h) == 2160)
#define OV12890_RES_IS_3072P(w, h) ((w) == 4096 && (h) == 3072)

#define OV12890_ERR_MODE_PRINT(sns_attr)                                                                               \
    do {                                                                                                               \
        SENSOR_TRACE(MODULE_DBG_ERR, "Not support! Width:%d, Height:%d, WDRMode:%d\n", sns_attr->width,                \
                     sns_attr->height, sns_attr->wdr_mode);                                                            \
    } while (0)

// awb static param for Fuji Lens New IR_Cut
#define OV12890_CALIBRATE_STATIC_TEMP       5000
#define OV12890_CALIBRATE_STATIC_WB_R_GAIN  369
#define OV12890_CALIBRATE_STATIC_WB_GR_GAIN 256
#define OV12890_CALIBRATE_STATIC_WB_GB_GAIN 256
#define OV12890_CALIBRATE_STATIC_WB_B_GAIN  660

// Calibration results for Auto WB Planck
#define OV12890_CALIBRATE_AWB_P1 108
#define OV12890_CALIBRATE_AWB_P2 8
#define OV12890_CALIBRATE_AWB_Q1 (-140)
#define OV12890_CALIBRATE_AWB_A1 219225
#define OV12890_CALIBRATE_AWB_B1 128
#define OV12890_CALIBRATE_AWB_C1 (-152450)

// Rgain and Bgain of the golden sample
#define OV12890_GOLDEN_RGAIN 0
#define OV12890_GOLDEN_BGAIN 0

sensor_context *g_ov12890_ctx[XMEDIA_SENSOR_DEV_MAX_NUM]    = { XMEDIA_NULL };
#define OV12890_SET_CONTEXT(dev, sns_ctx) g_ov12890_ctx[dev] = sns_ctx
#define OV12890_GET_CONTEXT(dev, sns_ctx) sns_ctx = g_ov12890_ctx[dev]

static xmedia_u32 g_ov12890_exposure[XMEDIA_SENSOR_DEV_MAX_NUM]      = { 0 };
static xmedia_u16 g_ov12890_sample_r_gain[XMEDIA_SENSOR_DEV_MAX_NUM] = { 0 };
static xmedia_u16 g_ov12890_sample_b_gain[XMEDIA_SENSOR_DEV_MAX_NUM] = { 0 };
static xmedia_u16 g_ov12890_wb_gain[XMEDIA_SENSOR_DEV_MAX_NUM][SENSOR_AWB_CHN_GIAN_MAX_NUM] = { { 0 } };
static xmedia_s32 g_ov12890_dev_map[XMEDIA_SENSOR_DEV_MAX_NUM] =
                                                        { [0 ... XMEDIA_SENSOR_DEV_MAX_NUM - 1] = SENSOR_DEV_INVALID };

static const xmedia_sensor_property g_ov12890_property[OV12890_SPECS_MAX_NUM] = {
    {
        // width, height, wdr_mode
        3840, 2160, XMEDIA_VIDEO_WDR_MODE_NONE,
        // wdr_format, max_fps, input_clock
        XMEDIA_VIDEO_WDR_FMT_VC, 60, XMEDIA_SENSOR_CLOCK_FREQ_24MHZ,
        // output_intf, pixel_format, bit_width
        XMEDIA_INTF_TYPE_MIPI_CSI, XMEDIA_VIDEO_PIXEL_FMT_RAW, XMEDIA_VIDEO_DATA_WIDTH_10,
        // bayer_format - mirror&flip /mirror /flip /normal
        { XMEDIA_VIDEO_BAYER_FMT_BGGR, XMEDIA_VIDEO_BAYER_FMT_BGGR,
          XMEDIA_VIDEO_BAYER_FMT_BGGR, XMEDIA_VIDEO_BAYER_FMT_BGGR },
        // vcid, bit_rate
        { 0 }, OV12890_8M_BIT_RATE_LINEAR,
    },

    {
        // width, height, wdr_mode
        4096, 3072, XMEDIA_VIDEO_WDR_MODE_NONE,
        // wdr_format, max_fps, input_clock
        XMEDIA_VIDEO_WDR_FMT_VC, 30, XMEDIA_SENSOR_CLOCK_FREQ_24MHZ,
        // output_intf, pixel_format, bit_width
        XMEDIA_INTF_TYPE_MIPI_CSI, XMEDIA_VIDEO_PIXEL_FMT_RAW, XMEDIA_VIDEO_DATA_WIDTH_10,
        // bayer_format - mirror&flip /mirror /flip /normal
        { XMEDIA_VIDEO_BAYER_FMT_BGGR, XMEDIA_VIDEO_BAYER_FMT_BGGR,
          XMEDIA_VIDEO_BAYER_FMT_BGGR, XMEDIA_VIDEO_BAYER_FMT_BGGR },
        // vcid, bit_rate
        { 0 }, OV12890_12M_BIT_RATE_LINEAR,
    },
};

static const xmedia_sensor_capability g_ov12890_capability = {
    .max_width   = 4096,
    .max_height  = 3072,
    .max_fps     = 30,

    .output_intf = XMEDIA_INTF_TYPE_MIPI_CSI,
    .init_mclk   = XMEDIA_SENSOR_CLOCK_FREQ_24MHZ,
    .wdr_mode    = XMEDIA_VIDEO_WDR_MODE_NONE,
    .wdr_format  = XMEDIA_VIDEO_WDR_FMT_VC,
    .bit_width   = XMEDIA_VIDEO_DATA_WIDTH_10,
    .reset_time  = 200, // TODO: 待后续确认复位所需时间

    .slave_mode_supported  = XMEDIA_FALSE,
    .mipi_lanes_supported  = XMEDIA_SENSOR_MIPI_LANES_4L,
    .standby_info = {
        .standby_supported = XMEDIA_FALSE,
        .addr_byte_num     = OV12890_ADDR_BYTE,
        .data_byte_num     = OV12890_DATA_BYTE,
        .reg_num           = 1,
        .reg_addr          = { OV12890_REG_ADDR_STANDBY },
        .data_standby      = { 0x00 },
        .data_resume       = { 0x01 },
    },
};

static xmedia_s32 ov12890_ctx_init(xmedia_u32 dev)
{
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    if (ov12890_ctx != XMEDIA_NULL) {
        SENSOR_TRACE(MODULE_DBG_ERR, " sensor-[%d] ctx already malloc!\n", dev);
        return XMEDIA_ERRCODE_EXIST;
    }

    ov12890_ctx = (sensor_context *)malloc(sizeof(sensor_context));
    if (ov12890_ctx == XMEDIA_NULL) {
        SENSOR_TRACE(MODULE_DBG_ERR, " sensor-[%d] ctx malloc memory failed!\n", dev);
        return XMEDIA_ERRCODE_NOT_ENOUGH_MEMORY;
    }

    memset(ov12890_ctx, 0, sizeof(sensor_context));
    ov12890_ctx->i2c_addr         = OV12890_I2C_ADDR;
    ov12890_ctx->lanes            = XMEDIA_SENSOR_MIPI_LANES_4L;
    ov12890_ctx->work_mode        = XMEDIA_SENSOR_WORK_MODE_NORMAL;
    ov12890_ctx->bus_info.i2c_dev = SENSOR_I2C_INVALID;
    ov12890_ctx->size.width       = 3840;
    ov12890_ctx->size.height      = 2160;
    ov12890_ctx->wdr_mode         = XMEDIA_VIDEO_WDR_MODE_NONE;
    ov12890_ctx->fps              = 30;

    ov12890_ctx->img_mode             = OV12890_8M_10BIT_LINEAR_MODE;
    ov12890_ctx->fl_std               = OV12890_VMAX_8M_LINEAR;
    ov12890_ctx->fl[SENSOR_CUR_FRAME] = OV12890_VMAX_8M_LINEAR;
    ov12890_ctx->fl[SENSOR_PRE_FRAME] = OV12890_VMAX_8M_LINEAR;

    OV12890_SET_CONTEXT(dev, ov12890_ctx);
    return XMEDIA_SUCCESS;
}

static xmedia_void ov12890_ctx_exit(xmedia_u32 dev)
{
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_FREE(ov12890_ctx);
    OV12890_SET_CONTEXT(dev, XMEDIA_NULL);
}

static xmedia_s32 ov12890_get_property(xmedia_u32 dev, xmedia_sensor_property *property)
{
    xmedia_u8       i;
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(property);
    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    for (i = 0; i < OV12890_SPECS_MAX_NUM; i++) {
        if (g_ov12890_property[i].width == ov12890_ctx->size.width &&
            g_ov12890_property[i].height == ov12890_ctx->size.height &&
            g_ov12890_property[i].wdr_mode == ov12890_ctx->wdr_mode) {
            memcpy(property, &g_ov12890_property[i], sizeof(xmedia_sensor_property));
            return XMEDIA_SUCCESS;
        }
    }

    SENSOR_TRACE(MODULE_DBG_ERR, "Not support! Width: %d, Height: %d, Wdr_mode: %d !\n",
                    ov12890_ctx->size.width, ov12890_ctx->size.height, ov12890_ctx->wdr_mode);

    return XMEDIA_ERRCODE_NOT_SUPPORT;
}

static xmedia_s32 ov12890_set_work_mode(xmedia_u32 dev, xmedia_sensor_work_mode work_mode)
{
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    if (work_mode != XMEDIA_SENSOR_WORK_MODE_NORMAL) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Sensor work mode param invalid!\n");
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    ov12890_ctx->work_mode = work_mode;
    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_set_mipi_lanes(xmedia_u32 dev, xmedia_sensor_mipi_lanes mipi_lanes)
{
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    if (mipi_lanes != XMEDIA_SENSOR_MIPI_LANES_4L) {
        SENSOR_TRACE(MODULE_DBG_ERR, "No support mipi lanes [%d]! \n", mipi_lanes);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    ov12890_ctx->lanes = mipi_lanes;
    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_set_bus_info(xmedia_u32 dev, const xmedia_sensor_commbus *sns_bus_info)
{
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(sns_bus_info);
    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    if (sns_bus_info->type == XMEDIA_SENSOR_BUS_TYPE_I2C) {
        ov12890_ctx->bus_info.i2c_dev = sns_bus_info->i2c_dev;
    } else if (sns_bus_info->type == XMEDIA_SENSOR_BUS_TYPE_SPI) {
        ov12890_ctx->bus_info.spi_info.spi_dev = sns_bus_info->spi_info.spi_dev;
        ov12890_ctx->bus_info.spi_info.spi_cs  = sns_bus_info->spi_info.spi_cs;
    } else {
        SENSOR_TRACE(MODULE_DBG_ERR,
                     "Not support [%d], the value of bus type is {%d-i2c, %d-spi}, please check input type!\n",
                     sns_bus_info->type, XMEDIA_SENSOR_BUS_TYPE_I2C, XMEDIA_SENSOR_BUS_TYPE_SPI);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return XMEDIA_SUCCESS;
}

// one i2c dev shared by multiple sensors
static xmedia_s32 ov12890_set_dev_addr(xmedia_u32 dev, xmedia_u32 slave_addr)
{
    xmedia_s32      ret;
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    ov12890_ctx->i2c_addr = slave_addr;
    ret = ov12890_set_slave_addr(dev, slave_addr);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_get_dev_addr(xmedia_u32 dev, xmedia_u32 *slave_addr)
{
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(slave_addr);
    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    *slave_addr = ov12890_ctx->i2c_addr;
    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_init(xmedia_u32 dev, xmedia_sensor_init_mode init_mode)
{
    xmedia_s32      ret;
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    ov12890_ctx->init_mode = init_mode;

    ret = ov12890_i2c_init(dev, ov12890_ctx->bus_info.i2c_dev, ov12890_ctx->i2c_addr);
    SENSOR_CHECK_RET_RETURN(ret);

    ov12890_ctx->init = XMEDIA_TRUE;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_exit(xmedia_u32 dev)
{
    xmedia_s32      ret;
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    ret = ov12890_i2c_exit(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    ov12890_ctx->init = XMEDIA_FALSE;
    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_mirror(xmedia_u32 dev, xmedia_bool mirror_en)
{
    xmedia_s32      ret;
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    ov12890_ctx->mirror_en = mirror_en;
    ret = ov12890_set_mirror_flip(dev, mirror_en, ov12890_ctx->flip_en);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_flip(xmedia_u32 dev, xmedia_bool flip_en)
{
    xmedia_s32      ret;
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    ov12890_ctx->flip_en = flip_en;
    ret = ov12890_set_mirror_flip(dev, ov12890_ctx->mirror_en, flip_en);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_void ov12890_init_common_reg_info(sensor_context *ov12890_ctx)
{
    ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[OV12890_REG_EXP_H].delay_frame_num = 2;
    ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[OV12890_REG_EXP_H].reg_addr        = OV12890_REG_ADDR_EXP_H;
    ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[OV12890_REG_EXP_L].delay_frame_num = 2;
    ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[OV12890_REG_EXP_L].reg_addr        = OV12890_REG_ADDR_EXP_L;

    ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[OV12890_REG_AGAIN_H].delay_frame_num = 2;
    ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[OV12890_REG_AGAIN_H].reg_addr        = OV12890_REG_ADDR_AGAIN_H;
    ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[OV12890_REG_AGAIN_L].delay_frame_num = 2;
    ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[OV12890_REG_AGAIN_L].reg_addr        = OV12890_REG_ADDR_AGAIN_L;

    ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[OV12890_REG_VMAX_H].delay_frame_num = 2;
    ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[OV12890_REG_VMAX_H].reg_addr        = OV12890_REG_ADDR_VMAX_H;
    ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[OV12890_REG_VMAX_L].delay_frame_num = 2;
    ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[OV12890_REG_VMAX_L].reg_addr        = OV12890_REG_ADDR_VMAX_L;

    return;
}

static xmedia_s32 ov12890_init_reg_info(xmedia_sensor_work_mode work_mode, xmedia_u32 dev)
{
    xmedia_u32      i;
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    ov12890_ctx->regs_info[SENSOR_CUR_FRAME].com_bus.i2c_dev        = ov12890_ctx->bus_info.i2c_dev;
    ov12890_ctx->regs_info[SENSOR_CUR_FRAME].cfg_to_valid_delay_max = 2; // maximum delay valid frames
    ov12890_ctx->regs_info[SENSOR_CUR_FRAME].reg_num                = OV12890_REG_MAX_NUM;

    for (i = 0; i < ov12890_ctx->regs_info[SENSOR_CUR_FRAME].reg_num; i++) {
        ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].update        = XMEDIA_TRUE;
        ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].dev_addr      = ov12890_ctx->i2c_addr;
        ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].addr_byte_num = OV12890_ADDR_BYTE;
        ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].data_byte_num = OV12890_DATA_BYTE;
    }

    // init general register - The registers should init both in linear
    ov12890_init_common_reg_info(ov12890_ctx);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_set_image_mode(sensor_context *ov12890_ctx, xmedia_u8 *image_mode,
                                        const xmedia_sensor_attr *sns_attr)
{
    SENSOR_CHECK_PTR_RETURN(image_mode);

    if (ov12890_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_NONE) {
        if (OV12890_RES_IS_2160P(sns_attr->width, sns_attr->height)) {
            *image_mode         = OV12890_8M_10BIT_LINEAR_MODE;
            ov12890_ctx->fl_std = OV12890_VMAX_8M_LINEAR;
        }else if (OV12890_RES_IS_3072P(sns_attr->width, sns_attr->height)) {
            *image_mode         = OV12890_12M_10BIT_LINEAR_MODE;
            ov12890_ctx->fl_std = OV12890_VMAX_12M_LINEAR;
        }else {
            OV12890_ERR_MODE_PRINT(sns_attr);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
        }
    } else {
        OV12890_ERR_MODE_PRINT(sns_attr);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    ov12890_ctx->size.width  = sns_attr->width;
    ov12890_ctx->size.height = sns_attr->height;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_set_wdr_mode(xmedia_u32 dev, xmedia_u8 wdr_mode)
{
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    switch (wdr_mode) {
        case XMEDIA_VIDEO_WDR_MODE_NONE:
            ov12890_ctx->wdr_mode = XMEDIA_VIDEO_WDR_MODE_NONE;
            SENSOR_PRINT("linear mode\n");
            break;

        case XMEDIA_VIDEO_WDR_MODE_2TO1_LINE:
            ov12890_ctx->wdr_mode = XMEDIA_VIDEO_WDR_MODE_2TO1_LINE;
            SENSOR_PRINT("2to1 line WDR\n");
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "NOT support this mode!\n");
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    memset(ov12890_ctx->wdr_int_time, 0, sizeof(ov12890_ctx->wdr_int_time));

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_set_attr(xmedia_u32 dev, const xmedia_sensor_attr *sns_attr)
{
    xmedia_s32      ret;
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(sns_attr);
    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    // Set wdr mode
    ret = ov12890_set_wdr_mode(dev, sns_attr->wdr_mode);
    SENSOR_CHECK_RET_RETURN(ret);

    // Set image mode
    ret = ov12890_set_image_mode(ov12890_ctx, &ov12890_ctx->img_mode, sns_attr);
    SENSOR_CHECK_RET_RETURN(ret);

    ov12890_ctx->fl[SENSOR_CUR_FRAME] = ov12890_ctx->fl_std;
    ov12890_ctx->fl[SENSOR_PRE_FRAME] = ov12890_ctx->fl[SENSOR_CUR_FRAME];

    ret = ov12890_init_reg_info(ov12890_ctx->work_mode, dev);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_get_isp_default(xmedia_u32 dev, xmedia_sensor_isp_default *isp_default)
{
    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(isp_default);

    memset(isp_default, 0, sizeof(xmedia_sensor_isp_default));
#ifdef OV12890_ISP_DEFAULT_SUPPORT
    // TO-DO: alg add param
    isp_default->blc         = XMEDIA_NULL;
    isp_default->bnr         = XMEDIA_NULL;
    isp_default->clut_attr   = XMEDIA_NULL;
    isp_default->crosstalk   = XMEDIA_NULL;
    isp_default->csc         = XMEDIA_NULL;
    isp_default->dehaze      = XMEDIA_NULL;
    isp_default->demosaic    = XMEDIA_NULL;
    isp_default->dpc_dynamic = XMEDIA_NULL;
    isp_default->dpc_static  = XMEDIA_NULL;
    isp_default->drc         = XMEDIA_NULL;
    isp_default->expander    = XMEDIA_NULL;
    isp_default->fpn         = XMEDIA_NULL;
    isp_default->gamma       = XMEDIA_NULL;
    isp_default->gcac        = XMEDIA_NULL;
    isp_default->hlc         = XMEDIA_NULL;
    isp_default->lce         = XMEDIA_NULL;
    isp_default->mlsc_attr   = XMEDIA_NULL;
    isp_default->mlsc_lut    = XMEDIA_NULL;
    isp_default->radial_crop = XMEDIA_NULL;
    isp_default->rgbir       = XMEDIA_NULL;
    isp_default->rlsc_attr   = XMEDIA_NULL;
    isp_default->rlsc_lut    = XMEDIA_NULL;
    isp_default->sharpen     = XMEDIA_NULL;
    isp_default->stnr        = XMEDIA_NULL;
    isp_default->wdr         = XMEDIA_NULL;
    return XMEDIA_SUCCESS;
#else
    SENSOR_TRACE(MODULE_DBG_WARN, "Not support isp getting default param from ov12890!\n ");
    return XMEDIA_ERRCODE_NOT_SUPPORT;
#endif
}

static xmedia_s32 ov12890_get_isp_black_level(xmedia_u32 dev, xmedia_sensor_black_level *black_level)
{
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(black_level);
    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    // Don't need to update black level when iso change
    black_level->update = XMEDIA_FALSE;

    if (ov12890_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_NONE) {
        black_level->black_level[XMEDIA_SENSOR_BAYER_CHN_R]  = 0x104;
        black_level->black_level[XMEDIA_SENSOR_BAYER_CHN_GR] = 0x104;
        black_level->black_level[XMEDIA_SENSOR_BAYER_CHN_GB] = 0x104;
        black_level->black_level[XMEDIA_SENSOR_BAYER_CHN_B]  = 0x104;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_get_reg_info(xmedia_u32 dev, xmedia_sensor_regs_info *sns_regs_info)
{
    xmedia_s32      i;
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(sns_regs_info);
    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);


    if (ov12890_ctx->work_mode != XMEDIA_SENSOR_WORK_MODE_NORMAL) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Not support work mode %d.\n", ov12890_ctx->work_mode);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    for (i = 0; i < ov12890_ctx->regs_info[SENSOR_CUR_FRAME].reg_num; i++) {
        if (ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].data ==
            ov12890_ctx->regs_info[SENSOR_PRE_FRAME].i2c_data[i].data) {
            ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].update = XMEDIA_FALSE;
        } else {
            ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].update = XMEDIA_TRUE;
        }
    }

    memcpy(sns_regs_info, &ov12890_ctx->regs_info[SENSOR_CUR_FRAME], sizeof(xmedia_sensor_regs_info));
    memcpy(&ov12890_ctx->regs_info[SENSOR_PRE_FRAME], &ov12890_ctx->regs_info[SENSOR_CUR_FRAME],
           sizeof(xmedia_sensor_regs_info));

    ov12890_ctx->fl[SENSOR_PRE_FRAME] = ov12890_ctx->fl[SENSOR_CUR_FRAME];

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_get_bayer_pattern(xmedia_u32 dev, xmedia_video_bayer_format *bayer_pattern)
{
    xmedia_u8                      i;
    xmedia_sensor_mirror_flip_type type;
    sensor_context                *ov12890_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(bayer_pattern);
    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    if (ov12890_ctx->mirror_en && ov12890_ctx->flip_en) {
        type = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_MIRROR_FLIP;
    } else if (ov12890_ctx->mirror_en && (!ov12890_ctx->flip_en)) {
        type = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_MIRROR;
    } else if ((!ov12890_ctx->mirror_en) && ov12890_ctx->flip_en) {
        type = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_FLIP;
    } else {
        type = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_NORMAL;
    }

    for (i = 0; i < OV12890_SPECS_MAX_NUM; i++) {
        if (g_ov12890_property[i].width == ov12890_ctx->size.width &&
            g_ov12890_property[i].height == ov12890_ctx->size.height &&
            g_ov12890_property[i].wdr_mode == ov12890_ctx->wdr_mode) {
            *bayer_pattern = g_ov12890_property[i].bayer_format[type];
            break;
        }
    }

    if (i >= OV12890_SPECS_MAX_NUM) {
        *bayer_pattern = XMEDIA_VIDEO_BAYER_MAX;
        SENSOR_TRACE(MODULE_DBG_ERR, "ERR! Get bayer pattern failed!\n");
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_get_capability(xmedia_sensor_capability *capability)
{
    SENSOR_CHECK_PTR_RETURN(capability);

    memcpy(capability, &g_ov12890_capability, sizeof(xmedia_sensor_capability));

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_set_ae_wdr_attr(xmedia_u32 dev, xmedia_isp_ae_wdr_mode ae_wdr_mode)
{
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    if (ae_wdr_mode >= XMEDIA_ISP_AE_WDR_MODE_MAX) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Not supported AE wdr mode!\n");
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    ov12890_ctx->ae_wdr_mode = ae_wdr_mode;

    return XMEDIA_SUCCESS;
}

// 用户期望第一帧生效的参数，且AE/AWB头几帧计算的基础
static xmedia_s32 ov12890_set_init_param(xmedia_u32 dev, const xmedia_sensor_init_param *init_param)
{
    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(init_param);

    g_ov12890_exposure[dev]      = init_param->exposure;
    g_ov12890_sample_r_gain[dev] = init_param->sample_rgain;
    g_ov12890_sample_b_gain[dev] = init_param->sample_bgain;

    g_ov12890_wb_gain[dev][SENSOR_AWB_CHN_GIAN_R] = init_param->wb_rgain;
    g_ov12890_wb_gain[dev][SENSOR_AWB_CHN_GIAN_G] = init_param->wb_ggain;
    g_ov12890_wb_gain[dev][SENSOR_AWB_CHN_GIAN_B] = init_param->wb_bgain;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_get_ae_common_default(xmedia_u32 dev, sensor_context *sns_ctx,
                                               xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    ae_sns_dft->full_lines_std = sns_ctx->fl_std;
    ae_sns_dft->flicker_freq   = 50 * 256;
    ae_sns_dft->full_lines_max = OV12890_FULL_LINES_MAX;

    ae_sns_dft->again_accu.accu_type = XMEDIA_ISP_AE_ACCURACY_TYPE_LINEAR;
    ae_sns_dft->again_accu.accuracy  = 0.0078125;

    ae_sns_dft->dgain_accu.accu_type = XMEDIA_ISP_AE_ACCURACY_TYPE_LINEAR;
    ae_sns_dft->dgain_accu.accuracy  = 0.0078125;

    ae_sns_dft->ispdgain_shift      = 8;
    ae_sns_dft->min_ispdgain_target = 1 << ae_sns_dft->ispdgain_shift;
    ae_sns_dft->max_ispdgain_target = 4 << ae_sns_dft->ispdgain_shift;

    ae_sns_dft->max_iris_f_no = XMEDIA_ISP_IRIS_F_NO_1_0;
    ae_sns_dft->min_iris_f_no = XMEDIA_ISP_IRIS_F_NO_32_0;

    ae_sns_dft->ae_route_ex_valid           = XMEDIA_FALSE;
    ae_sns_dft->ae_route_attr.total_num     = 0;
    ae_sns_dft->ae_ext_route_attr.total_num = 0;

    // lines per second: VTS * max_fps
    ae_sns_dft->lines_per_500ms  = (sns_ctx->fl_std * 30) / 2;
    ae_sns_dft->man_ratio_enable = XMEDIA_FALSE;
    SENSOR_PRINT("man_ratio_enable: %d \n", ae_sns_dft->man_ratio_enable);

    return XMEDIA_SUCCESS;
}

static xmedia_void ov12890_get_ae_linear_default(xmedia_u32 dev, sensor_context *sns_ctx,
                                                xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    ae_sns_dft->int_time_accu.accu_type = XMEDIA_ISP_AE_ACCURACY_TYPE_LINEAR;
    ae_sns_dft->int_time_accu.accuracy  = 1;
    ae_sns_dft->int_time_accu.offset    = 0;

    ae_sns_dft->max_again        = 0xFFFF;
    ae_sns_dft->min_again        = 0x80;
    ae_sns_dft->max_again_target = ae_sns_dft->max_again;
    ae_sns_dft->min_again_target = ae_sns_dft->min_again;

    ae_sns_dft->max_dgain        = 0x80;
    ae_sns_dft->min_dgain        = 0x80;
    ae_sns_dft->max_dgain_target = ae_sns_dft->max_dgain;
    ae_sns_dft->min_dgain_target = ae_sns_dft->min_dgain;

    ae_sns_dft->ae_compensation = 0x40;
    ae_sns_dft->ae_exp_mode     = XMEDIA_ISP_AE_STRATEGY_EXP_HIGHLIGHT_PRIOR;

    ae_sns_dft->init_exposure = g_ov12890_exposure[dev] ? g_ov12890_exposure[dev] : 148859;

    ae_sns_dft->max_int_time        = sns_ctx->fl_std - OV12890_EXP_OFFSET_LINEAR;
    ae_sns_dft->min_int_time        = 8;
    ae_sns_dft->max_int_time_target = 0xFFFF - OV12890_EXP_OFFSET_LINEAR;
    ae_sns_dft->min_int_time_target = 8;

    return;
}

static xmedia_s32 ov12890_get_ae_default(xmedia_u32 dev, xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    xmedia_s32      ret;
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(ae_sns_dft);
    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    memset(&ae_sns_dft->ae_route_attr, 0, sizeof(xmedia_isp_ae_route));

    ret = ov12890_get_ae_common_default(dev, ov12890_ctx, ae_sns_dft);
    SENSOR_CHECK_RET_RETURN(ret);

    switch (ov12890_ctx->wdr_mode) {
        case XMEDIA_VIDEO_WDR_MODE_NONE:
            ov12890_get_ae_linear_default(dev, ov12890_ctx, ae_sns_dft);
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "No support %d ! \n", ov12890_ctx->wdr_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 ov12890_get_max_fps(xmedia_u8 img_mode, xmedia_float *max_fps)
{
    switch (img_mode) {
        case OV12890_8M_10BIT_LINEAR_MODE:
        case OV12890_12M_10BIT_LINEAR_MODE:
            *max_fps = 30.0;
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support img mode: %d\n", img_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_get_min_fps(xmedia_u8 img_mode, xmedia_float *min_fps)
{
    switch (img_mode) {
        case OV12890_8M_10BIT_LINEAR_MODE:
            *min_fps = 1.08;
            break;

        case OV12890_12M_10BIT_LINEAR_MODE:
            *min_fps = 1.53;
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support img mode: %d\n", img_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_get_vmax(xmedia_u8 img_mode, xmedia_u32 *vmax)
{
    switch (img_mode) {
        case OV12890_8M_10BIT_LINEAR_MODE:
            *vmax = OV12890_VMAX_8M_LINEAR;
            break;

        case OV12890_12M_10BIT_LINEAR_MODE:
            *vmax = OV12890_VMAX_12M_LINEAR;
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support img mode: %d\n", img_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_calc_fps(xmedia_float fps, sensor_context *sns_ctx, xmedia_u32 *full_lines)
{
    xmedia_s32   ret;
    xmedia_float max_fps;
    xmedia_float min_fps;
    xmedia_u32   vmax;

    ret = ov12890_get_max_fps(sns_ctx->img_mode, &max_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = ov12890_get_min_fps(sns_ctx->img_mode, &min_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = ov12890_get_vmax(sns_ctx->img_mode, &vmax);
    SENSOR_CHECK_RET_RETURN(ret);

    if ((fps > max_fps) || (fps < min_fps)) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Not support Fps: %f, range of fps is (%f, %f]\n", fps, min_fps, max_fps);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    *full_lines = vmax * max_fps / SENSOR_DIV_0_TO_1_FLOAT(fps);
    *full_lines = SENSOR_MIN(*full_lines, OV12890_FULL_LINES_MAX);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_set_fps(xmedia_u32 dev, xmedia_float fps, xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    xmedia_u32      full_lines;
    xmedia_s32      ret;
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(ae_sns_dft);
    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    if (ov12890_ctx->work_mode != XMEDIA_SENSOR_WORK_MODE_NORMAL) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Not support work mode %d.\n", ov12890_ctx->work_mode);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    ret = ov12890_calc_fps(fps, ov12890_ctx, &full_lines);
    SENSOR_CHECK_RET_RETURN(ret);

    ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[OV12890_REG_VMAX_H].data = SENSOR_HIGH_8BITS(full_lines);
    ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[OV12890_REG_VMAX_L].data = SENSOR_LOW_8BITS(full_lines);

    ov12890_ctx->fl[SENSOR_CUR_FRAME] = full_lines;
    ov12890_ctx->fl_std               = ov12890_ctx->fl[SENSOR_CUR_FRAME];
    ov12890_ctx->fps                  = fps;

    ae_sns_dft->fps            = fps;
    ae_sns_dft->full_lines_std = ov12890_ctx->fl_std;
    ae_sns_dft->full_lines     = ov12890_ctx->fl_std;

    if (ov12890_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_NONE) {
        ae_sns_dft->max_int_time = ov12890_ctx->fl[SENSOR_CUR_FRAME] - OV12890_EXP_OFFSET_LINEAR;
    }

    SENSOR_PRINT("dev[%d] ov12890 set fps = %f\n", dev, fps);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_get_fps(xmedia_u32 dev, xmedia_float *fps, xmedia_float *min_fps, xmedia_float *max_fps)
{
    xmedia_s32 ret;
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(fps);
    SENSOR_CHECK_PTR_RETURN(min_fps);
    SENSOR_CHECK_PTR_RETURN(max_fps);
    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    ret = ov12890_get_min_fps(ov12890_ctx->img_mode, min_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = ov12890_get_max_fps(ov12890_ctx->img_mode, max_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    *fps = ov12890_ctx->fps;

    return XMEDIA_SUCCESS;
}


static xmedia_s32 ov12890_get_min_fps_vmax(xmedia_u8 img_mode, xmedia_u32 *vmax)
{
    xmedia_float max_fps;
    xmedia_float min_fps;
    xmedia_u32   vmax_max_fps;
    xmedia_s32   ret;

    ret = ov12890_get_max_fps(img_mode, &max_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = ov12890_get_min_fps(img_mode, &min_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = ov12890_get_vmax(img_mode, &vmax_max_fps);
    SENSOR_CHECK_RET_RETURN(ret);

    *vmax = vmax_max_fps * max_fps / min_fps;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_set_slow_framerate(xmedia_u32 dev, xmedia_u32 full_lines,
                                            xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    sensor_context *ov12890_ctx = XMEDIA_NULL;
    xmedia_float    max_fps;
    xmedia_u32      vmax_min_fps, vmax_max_fps;
    xmedia_s32      ret;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(ae_sns_dft);
    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    if (ov12890_ctx->work_mode != XMEDIA_SENSOR_WORK_MODE_NORMAL) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Not support work mode %d.\n", ov12890_ctx->work_mode);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    ret = ov12890_get_max_fps(ov12890_ctx->img_mode, &max_fps);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = ov12890_get_vmax(ov12890_ctx->img_mode, &vmax_max_fps);
    SENSOR_CHECK_RET_RETURN(ret);

    full_lines = full_lines + OV12890_EXP_OFFSET_LINEAR;

    ret = ov12890_get_min_fps_vmax(ov12890_ctx->img_mode, &vmax_min_fps);
    SENSOR_CHECK_RET_RETURN(ret);

    full_lines                        = (full_lines > vmax_min_fps) ? vmax_min_fps : full_lines;
    ov12890_ctx->fl[SENSOR_CUR_FRAME] = full_lines;
    ov12890_ctx->fps                  = max_fps * vmax_max_fps / full_lines;
    ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[OV12890_REG_VMAX_H].data =
                                                                    SENSOR_HIGH_8BITS(full_lines);
    ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[OV12890_REG_VMAX_L].data =
                                                                    SENSOR_LOW_8BITS(full_lines);

    ae_sns_dft->full_lines   = ov12890_ctx->fl[SENSOR_CUR_FRAME];
    ae_sns_dft->max_int_time = ov12890_ctx->fl[SENSOR_CUR_FRAME] - OV12890_EXP_OFFSET_LINEAR;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_update_inttime(xmedia_u32 dev, xmedia_u32 int_time)
{
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    if(int_time > ov12890_ctx->fl[SENSOR_CUR_FRAME]){
        int_time = ov12890_ctx->fl[SENSOR_CUR_FRAME];
    }

    ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[OV12890_REG_EXP_H].data = (int_time >> 8) & 0xFF;
    ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[OV12890_REG_EXP_L].data = int_time & 0xFF;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_calc_again(xmedia_u32 dev, xmedia_u32 *again_lin, xmedia_u32 *again_db)
{
    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(again_lin);
    SENSOR_CHECK_PTR_RETURN(again_db);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_calc_dgain(xmedia_u32 dev, xmedia_u32 *dgain_lin, xmedia_u32 *dgain_db)
{
    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(dgain_lin);
    SENSOR_CHECK_PTR_RETURN(dgain_db);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_update_gains(xmedia_u32 dev, xmedia_u32 again, xmedia_u32 dgain)
{
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[OV12890_REG_AGAIN_H].data = SENSOR_HIGH_8BITS(again);
    ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[OV12890_REG_AGAIN_L].data = SENSOR_LOW_8BITS (again);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_get_max_inttime(xmedia_u32 dev, xmedia_sensor_ae_inttime_attr *inttime_attr)
{
    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(inttime_attr);

    return XMEDIA_SUCCESS;
}

// AWB
static xmedia_s32 ov12890_get_awb_default(xmedia_u32 dev, xmedia_isp_awb_sensor_default *awb_sns_dft)
{
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(awb_sns_dft);
    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    memset(awb_sns_dft, 0, sizeof(xmedia_isp_awb_sensor_default));
    awb_sns_dft->wb_ref_temp = OV12890_CALIBRATE_STATIC_TEMP;

    awb_sns_dft->gain_offset[XMEDIA_SENSOR_BAYER_CHN_R]  = OV12890_CALIBRATE_STATIC_WB_R_GAIN;
    awb_sns_dft->gain_offset[XMEDIA_SENSOR_BAYER_CHN_GR] = OV12890_CALIBRATE_STATIC_WB_GR_GAIN;
    awb_sns_dft->gain_offset[XMEDIA_SENSOR_BAYER_CHN_GB] = OV12890_CALIBRATE_STATIC_WB_GB_GAIN;
    awb_sns_dft->gain_offset[XMEDIA_SENSOR_BAYER_CHN_B]  = OV12890_CALIBRATE_STATIC_WB_B_GAIN;

    // 0 ~ 5: point index on the awb curve param
    awb_sns_dft->wb_para[0] = OV12890_CALIBRATE_AWB_P1;
    awb_sns_dft->wb_para[1] = OV12890_CALIBRATE_AWB_P2;
    awb_sns_dft->wb_para[2] = OV12890_CALIBRATE_AWB_Q1;
    awb_sns_dft->wb_para[3] = OV12890_CALIBRATE_AWB_A1;
    awb_sns_dft->wb_para[4] = OV12890_CALIBRATE_AWB_B1;
    awb_sns_dft->wb_para[5] = OV12890_CALIBRATE_AWB_C1;

    awb_sns_dft->golden_rgain = OV12890_GOLDEN_RGAIN;
    awb_sns_dft->golden_bgain = OV12890_GOLDEN_BGAIN;
    awb_sns_dft->awb_runinterval = 2;
    switch (ov12890_ctx->wdr_mode) {
        case XMEDIA_VIDEO_WDR_MODE_NONE:
            memcpy(&awb_sns_dft->ccm, &g_ov12890_awb_ccm, sizeof(xmedia_isp_awb_ccm));
            memcpy(&awb_sns_dft->agc_tbl, &g_ov12890_awb_agc_table, sizeof(xmedia_isp_awb_agc_table));
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "No support %d ! \n", ov12890_ctx->wdr_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    awb_sns_dft->init_rgain   = g_ov12890_wb_gain[dev][SENSOR_AWB_CHN_GIAN_R];
    awb_sns_dft->init_ggain   = g_ov12890_wb_gain[dev][SENSOR_AWB_CHN_GIAN_G];
    awb_sns_dft->init_bgain   = g_ov12890_wb_gain[dev][SENSOR_AWB_CHN_GIAN_B];
    awb_sns_dft->sample_rgain = g_ov12890_sample_r_gain[dev];
    awb_sns_dft->sample_bgain = g_ov12890_sample_b_gain[dev];

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_standby(xmedia_u32 dev)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    SENSOR_CHECK_DEV_RETURN(dev);
    ret = ov12890_write_reg(dev, OV12890_REG_ADDR_STANDBY, 0x00);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_resume(xmedia_u32 dev)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    SENSOR_CHECK_DEV_RETURN(dev);
    ret = ov12890_write_reg(dev, OV12890_REG_ADDR_STANDBY, 0x01);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_config_init_param(xmedia_u32 dev)
{
    xmedia_u32      i;
    sensor_context *ov12890_ctx   = XMEDIA_NULL;
    xmedia_s32      ret          = XMEDIA_SUCCESS;
    xmedia_u32      reg_data_sum = 0;

    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    // exceptional process for AE unregister
    for (i = 0; i < ov12890_ctx->regs_info[SENSOR_CUR_FRAME].reg_num; i++) {
        reg_data_sum += ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].data;
    }

    if (reg_data_sum == 0) {
        return XMEDIA_SUCCESS;
    }

    for (i = 0; i < ov12890_ctx->regs_info[SENSOR_CUR_FRAME].reg_num; i++) {
        ret |= ov12890_write_reg(dev, ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].reg_addr,
                                ov12890_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].data);
    }

    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d] config init param failed!\n", dev);
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_start(xmedia_u32 dev)
{
    xmedia_s32      ret;
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    if (ov12890_ctx->init_mode == XMEDIA_SENSOR_INIT_MODE_NORMAL) {
        ret = ov12890_init_image(dev, ov12890_ctx->img_mode);
        SENSOR_CHECK_RET_RETURN(ret);
    }

    ret = ov12890_config_init_param(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = ov12890_set_mirror_flip(dev, ov12890_ctx->mirror_en, ov12890_ctx->flip_en);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_stop(xmedia_u32 dev)
{
    xmedia_s32 ret;

    SENSOR_CHECK_DEV_RETURN(dev);
    ret = ov12890_standby(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ov12890_search_dev(xmedia_u32 pipe, xmedia_u32 *dev)
{
    xmedia_u32 index;

    SENSOR_CHECK_PTR_RETURN(dev);

    for (index = 0; index < XMEDIA_SENSOR_DEV_MAX_NUM; index++) {
        if (g_ov12890_dev_map[index] == SENSOR_DEV_INVALID) {
            g_ov12890_dev_map[index] = pipe;
            *dev                     = index;
            return XMEDIA_SUCCESS;
        }
    }

    SENSOR_TRACE(MODULE_DBG_ERR, "all sensor dev are registered!\n");
    return XMEDIA_ERRCODE_BINDED;
}

static xmedia_s32 ov12890_match_dev(xmedia_u32 pipe, xmedia_u32 *dev)
{
    xmedia_u32 index;

    SENSOR_CHECK_PTR_RETURN(dev);

    for (index = 0; index < XMEDIA_SENSOR_DEV_MAX_NUM; index++) {
        if (g_ov12890_dev_map[index] == pipe) {
            *dev = index;
            return XMEDIA_SUCCESS;
        }
    }

    SENSOR_TRACE(MODULE_DBG_ERR, "There is no sensor dev to match pipe[%d]!\n", pipe);
    return XMEDIA_ERRCODE_NOT_BIND;
}

static xmedia_s32 ov12890_init_register_func(xmedia_sensor_register_info *info)
{
    SENSOR_CHECK_PTR_RETURN(info);
    memcpy(info->sensor_name, OV12890_NAME, sizeof(OV12890_NAME));

    // Called by user
    info->isp_func.pfn_sensor_get_property     = ov12890_get_property;
    info->isp_func.pfn_sensor_set_work_mode    = ov12890_set_work_mode;
    info->isp_func.pfn_sensor_set_mipi_lanes   = ov12890_set_mipi_lanes;
    info->isp_func.pfn_sensor_mirror           = ov12890_mirror;
    info->isp_func.pfn_sensor_flip             = ov12890_flip;
    info->isp_func.pfn_sensor_set_bus_info     = ov12890_set_bus_info;
    info->isp_func.pfn_sensor_set_dev_addr     = ov12890_set_dev_addr;
    info->isp_func.pfn_sensor_set_init_param   = ov12890_set_init_param;
    info->isp_func.pfn_sensor_start            = ov12890_start;
    info->isp_func.pfn_sensor_stop             = ov12890_stop;
    info->isp_func.pfn_sensor_standby          = ov12890_standby;
    info->isp_func.pfn_sensor_resume           = ov12890_resume;
    info->isp_func.pfn_sensor_write_reg        = ov12890_write_reg;
    info->isp_func.pfn_sensor_read_reg         = ov12890_read_reg;
    info->isp_func.pfn_sensor_init             = ov12890_init;
    info->isp_func.pfn_sensor_exit             = ov12890_exit;
    info->isp_func.pfn_sensor_set_attr         = ov12890_set_attr;
    info->isp_func.pfn_sensor_get_fps          = ov12890_get_fps;

    // called by ISP
    info->isp_func.pfn_sensor_get_isp_default     = ov12890_get_isp_default;
    info->isp_func.pfn_sensor_get_isp_black_level = ov12890_get_isp_black_level;
    info->isp_func.pfn_sensor_get_reg_info        = ov12890_get_reg_info;
    info->isp_func.pfn_sensor_get_bayer_pattern   = ov12890_get_bayer_pattern;
    info->isp_func.pfn_sensor_get_capability      = ov12890_get_capability;
    info->isp_func.pfn_sensor_get_dev_addr        = ov12890_get_dev_addr;

    // AE
    info->ae_func.pfn_sensor_get_ae_default     = ov12890_get_ae_default;
    info->ae_func.pfn_sensor_set_fps            = ov12890_set_fps;
    info->ae_func.pfn_sensor_set_slow_framerate = ov12890_set_slow_framerate;
    info->ae_func.pfn_sensor_get_max_inttime    = ov12890_get_max_inttime;
    info->ae_func.pfn_sensor_update_inttime     = ov12890_update_inttime;
    info->ae_func.pfn_sensor_calc_again         = ov12890_calc_again;
    info->ae_func.pfn_sensor_calc_dgain         = ov12890_calc_dgain;
    info->ae_func.pfn_sensor_update_gains       = ov12890_update_gains;
    info->ae_func.pfn_sensor_set_ae_wdr_attr    = ov12890_set_ae_wdr_attr;

    // AWB
    info->awb_func.pfn_sensor_get_awb_default = ov12890_get_awb_default;

    return XMEDIA_SUCCESS;
}

xmedia_s32 ov12890_register(xmedia_u32 pipe)
{
    xmedia_s32                  ret;
    xmedia_u32                  dev;
    xmedia_sensor_register_info info;

    SENSOR_CHECK_PIPE_RETURN(pipe);

    ret = ov12890_search_dev(pipe, &dev);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = ov12890_ctx_init(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    memset(&info, 0, sizeof(xmedia_sensor_register_info));
    info.dev_id = dev;
    ret         = ov12890_init_register_func(&info);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = xmedia_isp_register_sensor(pipe, &info);
    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "OV12890 register failed! error code = %d.\n", ret);
        return ret;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 ov12890_unregister(xmedia_u32 pipe)
{
    xmedia_s32      ret;
    xmedia_u32      dev;
    sensor_context *ov12890_ctx = XMEDIA_NULL;

    SENSOR_CHECK_PIPE_RETURN(pipe);
    ret = ov12890_match_dev(pipe, &dev);
    SENSOR_CHECK_RET_RETURN(ret);

    OV12890_GET_CONTEXT(dev, ov12890_ctx);
    SENSOR_CHECK_PTR_RETURN(ov12890_ctx);

    if (ov12890_ctx->init == XMEDIA_TRUE) {
        SENSOR_PRINT("Operation not allowed, please EXIT at first!\n");
        return XMEDIA_ERRCODE_NOT_PERMITTED;
    }

    ret = xmedia_isp_unregister_sensor(pipe, dev);
    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "OV12890 unregister function failed!\n");
        return ret;
    }

    ov12890_ctx_exit(dev);
    g_ov12890_dev_map[dev] = SENSOR_DEV_INVALID;

    return XMEDIA_SUCCESS;
}
