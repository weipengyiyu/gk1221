#include <stdlib.h>
#include <string.h>
#include "imx378.h"
#include "imx378_ctrl.h"
#include "imx378_ex.h"

#define IMX378_NAME "IMX378"
#define IMX378_SPECS_MAX_NUM 3

#define IMX378_2M_BIT_RATE_LINEAR   1440
#define IMX378_8M_BIT_RATE_LINEAR   1440
#define IMX378_12M_BIT_RATE_LINEAR  1440

#ifdef __linux__
#define IMX378_ISP_DEFAULT_SUPPORT
#endif

#define IMX378_RES_IS_1080P(w, h) ((w) == 1920 && (h) == 1080)
#define IMX378_RES_IS_2160P(w, h) ((w) == 3840 && (h) == 2160)
#define IMX378_RES_IS_3000P(w, h) ((w) == 4000 && (h) == 3000)

#define IMX378_ERR_MODE_PRINT(sensor_image_mode)                                                                       \
    do {                                                                                                               \
        SENSOR_TRACE(MODULE_DBG_ERR, "Not support! Width:%d, Height:%d, WDRMode:%d\n", sensor_image_mode->width,       \
                     sensor_image_mode->height, sensor_image_mode->wdr_mode);                                          \
    } while (0)

xmedia_isp_ae_wdr_mode g_imx378_wdr_mode[XMEDIA_SENSOR_DEV_MAX_NUM] = { [0 ... XMEDIA_SENSOR_DEV_MAX_NUM - 1] = 0 };

sensor_context*g_imx378_ctx[XMEDIA_SENSOR_DEV_MAX_NUM]  = { XMEDIA_NULL };
#define IMX378_GET_CTX(dev, ctx) ctx = g_imx378_ctx[dev]
#define IMX378_SET_CTX(dev, ctx) g_imx378_ctx[dev] = ctx

static xmedia_s32 g_imx378_dev_map[XMEDIA_SENSOR_DEV_MAX_NUM]  =
                                                           {[0 ... XMEDIA_SENSOR_DEV_MAX_NUM - 1] = SENSOR_DEV_INVALID};

static xmedia_u32 g_imx378_again[XMEDIA_SENSOR_DEV_MAX_NUM]     = { 0 };
static xmedia_u16 g_imx378_dgain[XMEDIA_SENSOR_DEV_MAX_NUM]     = { 0 };
static xmedia_u16 g_imx378_isp_dgain[XMEDIA_SENSOR_DEV_MAX_NUM] = { 0 };
static xmedia_u16 g_imx378_init_time[XMEDIA_SENSOR_DEV_MAX_NUM] = { 0 };

static xmedia_u32 g_imx378_exposure[XMEDIA_SENSOR_DEV_MAX_NUM]      = { 0 };
static xmedia_u16 g_imx378_sample_r_gain[XMEDIA_SENSOR_DEV_MAX_NUM] = { 0 };
static xmedia_u16 g_imx378_sample_b_gain[XMEDIA_SENSOR_DEV_MAX_NUM] = { 0 };

static xmedia_u16 g_imx378_wb_gain[XMEDIA_SENSOR_DEV_MAX_NUM][SENSOR_AWB_CHN_GIAN_MAX_NUM] = { { 0 } };

/* Rgain and Bgain of the golden sample */
#define GOLDEN_RGAIN 0
#define GOLDEN_BGAIN 0

/* AWB default parameter and function */
#define CALIBRATE_STATIC_WB_R_GAIN  450
#define CALIBRATE_STATIC_WB_GR_GAIN 256
#define CALIBRATE_STATIC_WB_GB_GAIN 256
#define CALIBRATE_STATIC_WB_B_GAIN  447

/* Calibration results for Auto WB Planck */
#define CALIBRATE_AWB_P1 (129)
#define CALIBRATE_AWB_P2 (-4)
#define CALIBRATE_AWB_Q1 (-131)
#define CALIBRATE_AWB_A1 130616
#define CALIBRATE_AWB_B1 128
#define CALIBRATE_AWB_C1 (-65291)

static const xmedia_sensor_property g_imx378_property[IMX378_SPECS_MAX_NUM] = {
    {
        // width, height, wdr_mode
        1920, 1080, XMEDIA_VIDEO_WDR_MODE_NONE,
        // wdr_format, max_fps, input_clock
        XMEDIA_VIDEO_WDR_FMT_NONE, 120, XMEDIA_SENSOR_CLOCK_FREQ_24MHZ,
        // output_intf, pixel_format, bit_width
        XMEDIA_INTF_TYPE_MIPI_CSI, XMEDIA_VIDEO_PIXEL_FMT_RAW, XMEDIA_VIDEO_DATA_WIDTH_10,
        // bayer_format - mirror&flip /mirror /flip /normal
        { XMEDIA_VIDEO_BAYER_FMT_RGGB, XMEDIA_VIDEO_BAYER_FMT_RGGB,
          XMEDIA_VIDEO_BAYER_FMT_RGGB, XMEDIA_VIDEO_BAYER_FMT_RGGB },
        // vcid, bit_rate (TODO: bit_rate to be confirmed)
        { 0 }, IMX378_2M_BIT_RATE_LINEAR,
    },
    {
        // width, height, wdr_mode
        3840, 2160, XMEDIA_VIDEO_WDR_MODE_NONE,
        // wdr_format, max_fps, input_clock
        XMEDIA_VIDEO_WDR_FMT_NONE, 30, XMEDIA_SENSOR_CLOCK_FREQ_24MHZ,
        // output_intf, pixel_format, bit_width
        XMEDIA_INTF_TYPE_MIPI_CSI, XMEDIA_VIDEO_PIXEL_FMT_RAW, XMEDIA_VIDEO_DATA_WIDTH_10,
        // bayer_format - mirror&flip /mirror /flip /normal
        { XMEDIA_VIDEO_BAYER_FMT_RGGB, XMEDIA_VIDEO_BAYER_FMT_RGGB,
          XMEDIA_VIDEO_BAYER_FMT_RGGB, XMEDIA_VIDEO_BAYER_FMT_RGGB },
        // vcid, bit_rate (TODO: bit_rate to be confirmed)
        { 0 }, IMX378_8M_BIT_RATE_LINEAR,
    },
    {
        // width, height, wdr_mode
        4000, 3000, XMEDIA_VIDEO_WDR_MODE_NONE,
        // wdr_format, max_fps, input_clock
        XMEDIA_VIDEO_WDR_FMT_NONE, 30, XMEDIA_SENSOR_CLOCK_FREQ_24MHZ,
        // output_intf, pixel_format, bit_width
        XMEDIA_INTF_TYPE_MIPI_CSI, XMEDIA_VIDEO_PIXEL_FMT_RAW, XMEDIA_VIDEO_DATA_WIDTH_12,
        // bayer_format - mirror&flip /mirror /flip /normal
        { XMEDIA_VIDEO_BAYER_FMT_RGGB, XMEDIA_VIDEO_BAYER_FMT_RGGB,
          XMEDIA_VIDEO_BAYER_FMT_RGGB, XMEDIA_VIDEO_BAYER_FMT_RGGB },
        // vcid, bit_rate (TODO: bit_rate to be confirmed)
        { 0 }, IMX378_12M_BIT_RATE_LINEAR,
    },
};

static const xmedia_sensor_capability g_imx378_capability = {
    .max_width  = 4000,
    .max_height = 3000,
    .max_fps    = 30,

    .output_intf = XMEDIA_INTF_TYPE_MIPI_CSI,
    .wdr_mode    = XMEDIA_VIDEO_WDR_MODE_NONE,
    .init_mclk   = XMEDIA_SENSOR_CLOCK_FREQ_24MHZ,
    .wdr_format  = XMEDIA_VIDEO_WDR_FMT_VC,
    .bit_width   = XMEDIA_VIDEO_DATA_WIDTH_10,
    .reset_time  = 200, // TODO: 待后续确认复位所需时间

    .slave_mode_supported = XMEDIA_FALSE,
    .mipi_lanes_supported = XMEDIA_SENSOR_MIPI_LANES_4L,

    .standby_info = {
        .standby_supported = XMEDIA_TRUE,
        .addr_byte_num     = IMX378_ADDR_BYTE,
        .data_byte_num     = IMX378_DATA_BYTE,
        .reg_num           = 1,
        .reg_addr          = { 0x0100 },
        .data_standby      = { 0x00 },
        .data_resume       = { 0x01 },
    },
};

static xmedia_s32 imx378_ctx_init(xmedia_u32 dev)
{
    sensor_context *imx378_ctx = XMEDIA_NULL;

    IMX378_GET_CTX(dev, imx378_ctx);

    if (imx378_ctx != XMEDIA_NULL) {
        SENSOR_TRACE(MODULE_DBG_ERR, " sensor-[%d] ctx already malloc!\n", dev);
        return XMEDIA_ERRCODE_EXIST;
    }

    imx378_ctx = (sensor_context *)malloc(sizeof(sensor_context));
    if (imx378_ctx == XMEDIA_NULL) {
        SENSOR_TRACE(MODULE_DBG_ERR, " sensor-[%d] ctx malloc memory failed!\n", dev);
        return XMEDIA_ERRCODE_NOT_ENOUGH_MEMORY;
    }

    memset(imx378_ctx, 0, sizeof(sensor_context));
    imx378_ctx->i2c_addr         = IMX378_I2C_ADDR;
    imx378_ctx->lanes            = XMEDIA_SENSOR_MIPI_LANES_2L;
    imx378_ctx->work_mode        = XMEDIA_SENSOR_WORK_MODE_NORMAL;
    imx378_ctx->bus_info.i2c_dev = SENSOR_I2C_INVALID;
    imx378_ctx->size.width       = 3840;
    imx378_ctx->size.height      = 2160;
    imx378_ctx->fps              = g_imx378_property[0].max_fps;
    imx378_ctx->wdr_mode         = XMEDIA_VIDEO_WDR_MODE_NONE;

    imx378_ctx->img_mode             = IMX378_8M_10BIT_LINEAR_MODE;
    imx378_ctx->fl_std               = IMX378_VMAX_8M_LINEAR;
    imx378_ctx->fl[SENSOR_CUR_FRAME] = IMX378_VMAX_8M_LINEAR;
    imx378_ctx->fl[SENSOR_PRE_FRAME] = IMX378_VMAX_8M_LINEAR;
    IMX378_SET_CTX(dev, imx378_ctx);

    return XMEDIA_SUCCESS;
}

static xmedia_void imx378_ctx_exit(xmedia_u32 dev)
{
    sensor_context *imx378_ctx = XMEDIA_NULL;

    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_FREE(imx378_ctx);
    IMX378_SET_CTX(dev, XMEDIA_NULL);
}

static xmedia_s32 imx378_get_property(xmedia_u32 dev, xmedia_sensor_property *property)
{
    xmedia_u8       i;
    sensor_context *imx378_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(property);
    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    for (i = 0; i < IMX378_SPECS_MAX_NUM; i++) {
        if (g_imx378_property[i].width    == imx378_ctx->size.width &&
            g_imx378_property[i].height   == imx378_ctx->size.height &&
            g_imx378_property[i].wdr_mode == imx378_ctx->wdr_mode) {
            memcpy(property, &g_imx378_property[i], sizeof(xmedia_sensor_property));
            return XMEDIA_SUCCESS;
        }
    }

    SENSOR_TRACE(MODULE_DBG_ERR, "Not support! Width: %d, Height: %d, Wdr_mode: %d !\n",
                 imx378_ctx->size.width, imx378_ctx->size.height, imx378_ctx->wdr_mode);
    return XMEDIA_ERRCODE_NOT_SUPPORT;
}

static xmedia_s32 imx378_set_work_mode(xmedia_u32 dev, xmedia_sensor_work_mode work_mode)
{
    sensor_context *imx378_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    if (work_mode != XMEDIA_SENSOR_WORK_MODE_NORMAL) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Sensor work mode param invalid!\n");
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    imx378_ctx->work_mode = work_mode;
    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_set_mipi_lanes(xmedia_u32 dev, xmedia_sensor_mipi_lanes mipi_lanes)
{
    sensor_context *imx378_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    if (mipi_lanes != XMEDIA_SENSOR_MIPI_LANES_4L) {
        SENSOR_TRACE(MODULE_DBG_ERR, "not supported mipi lanes [%d]! \n", mipi_lanes);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    imx378_ctx->lanes = mipi_lanes;
    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_set_bus_info(xmedia_u32 dev, const xmedia_sensor_commbus *sns_bus_info)
{
    sensor_context *imx378_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(sns_bus_info);
    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    if (sns_bus_info->type == XMEDIA_SENSOR_BUS_TYPE_I2C) {
        imx378_ctx->bus_info.i2c_dev = sns_bus_info->i2c_dev;
    } else if (sns_bus_info->type == XMEDIA_SENSOR_BUS_TYPE_SPI) {
        imx378_ctx->bus_info.spi_info.spi_dev = sns_bus_info->spi_info.spi_dev;
        imx378_ctx->bus_info.spi_info.spi_cs  = sns_bus_info->spi_info.spi_cs;
    } else {
        SENSOR_TRACE(MODULE_DBG_ERR,
                     "Not support [%d], the value of bus type is {%d-i2c, %d-spi}, please check input type!\n",
                     sns_bus_info->type, XMEDIA_SENSOR_BUS_TYPE_I2C, XMEDIA_SENSOR_BUS_TYPE_SPI);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_set_dev_addr(xmedia_u32 dev, xmedia_u32 slave_addr)
{
    xmedia_s32 ret;
    sensor_context *imx378_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    imx378_ctx->i2c_addr = slave_addr;
    ret = imx378_set_slave_addr(dev, slave_addr);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_get_dev_addr(xmedia_u32 dev, xmedia_u32 *slave_addr)
{
    sensor_context *imx378_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(slave_addr);
    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    *slave_addr = imx378_ctx->i2c_addr;
    return XMEDIA_SUCCESS;
}


static xmedia_s32 imx378_init(xmedia_u32 dev, xmedia_sensor_init_mode init_mode)
{
    xmedia_s32     ret;
    sensor_context *imx378_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    imx378_ctx->init_mode = init_mode;
    ret = imx378_i2c_init(dev, imx378_ctx->bus_info.i2c_dev, imx378_ctx->i2c_addr);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_exit(xmedia_u32 dev)
{
    xmedia_s32 ret;
    sensor_context *imx378_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    ret = imx378_i2c_exit(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_mirror(xmedia_u32 dev, xmedia_bool mirror_en)
{
    xmedia_s32 ret;
    sensor_context *imx378_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    imx378_ctx->mirror_en = mirror_en;
    ret = imx378_set_mirror_flip(dev, mirror_en, imx378_ctx->flip_en);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_flip(xmedia_u32 dev, xmedia_bool flip_en)
{
    xmedia_s32 ret;
    sensor_context *imx378_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    imx378_ctx->flip_en = flip_en;
    ret = imx378_set_mirror_flip(dev, imx378_ctx->mirror_en, flip_en);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_set_image_mode(sensor_context *imx378_ctx, xmedia_u8 *image_mode,
                                                 const xmedia_sensor_attr *sns_attr)
{
     SENSOR_CHECK_PTR_RETURN(sns_attr);
     SENSOR_CHECK_PTR_RETURN(image_mode);

    if (imx378_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_NONE) {
        if (IMX378_RES_IS_1080P(sns_attr->width, sns_attr->height)) {
            *image_mode           = IMX378_2M_10BIT_LINEAR_MODE;
             imx378_ctx->fl_std   = IMX378_VMAX_2M_LINEAR;

             return XMEDIA_SUCCESS;
        }
        else if (IMX378_RES_IS_2160P(sns_attr->width, sns_attr->height)) {
            *image_mode           = IMX378_8M_10BIT_LINEAR_MODE;
             imx378_ctx->fl_std   = IMX378_VMAX_8M_LINEAR;

             return XMEDIA_SUCCESS;
        }
        else if (IMX378_RES_IS_3000P(sns_attr->width, sns_attr->height)) {
            *image_mode           = IMX378_12M_12BIT_LINEAR_MODE;
             imx378_ctx->fl_std   = IMX378_VMAX_12M_LINEAR;

             return XMEDIA_SUCCESS;
        }
    }

    IMX378_ERR_MODE_PRINT(sns_attr);
    return XMEDIA_ERRCODE_NOT_SUPPORT;
}

static xmedia_s32 imx378_set_wdr_mode(xmedia_u32 dev, xmedia_u8 wdr_mode)
{
    sensor_context  *imx378_ctx = XMEDIA_NULL;

    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    switch (wdr_mode) {
        case XMEDIA_VIDEO_WDR_MODE_NONE:
            imx378_ctx->wdr_mode = XMEDIA_VIDEO_WDR_MODE_NONE;
            SENSOR_PRINT("linear mode\n");
            break;

        case XMEDIA_VIDEO_WDR_MODE_2TO1_LINE:
//            imx378_ctx->wdr_mode = XMEDIA_VIDEO_WDR_MODE_2TO1_LINE;
//            SENSOR_PRINT("2to1 line WDR 1080p mode(60fps->30fps)\n");
            return XMEDIA_ERRCODE_NOT_SUPPORT;
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "NOT support this mode!\n");
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }
    memset(imx378_ctx->wdr_int_time, 0, sizeof(imx378_ctx->wdr_int_time));

    return XMEDIA_SUCCESS;
}

static xmedia_void imx378_init_common_reg_info(sensor_context *imx378_ctx)
{
    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_VMAX_H].delay_frame_num = 2;
    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_VMAX_H].reg_addr        = IMX378_REG_ADDR_VMAX_H;
    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_VMAX_L].delay_frame_num = 2;
    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_VMAX_L].reg_addr        = IMX378_REG_ADDR_VMAX_L;

    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_AGAIN_H].delay_frame_num = 2;
    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_AGAIN_H].reg_addr        = IMX378_REG_ADDR_AGAIN_H;
    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_AGAIN_L].delay_frame_num = 2;
    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_AGAIN_L].reg_addr        = IMX378_REG_ADDR_AGAIN_L;

    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_DGAIN_H].delay_frame_num = 2;
    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_DGAIN_H].reg_addr        = IMX378_REG_ADDR_DGAIN_H;
    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_DGAIN_L].delay_frame_num = 2;
    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_DGAIN_L].reg_addr        = IMX378_REG_ADDR_DGAIN_L;

    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_EXP_H].delay_frame_num = 2;
    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_EXP_H].reg_addr        = IMX378_REG_ADDR_EXP_H;
    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_EXP_L].delay_frame_num = 2;
    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_EXP_L].reg_addr        = IMX378_REG_ADDR_EXP_L;

    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_GRH_SET].delay_frame_num   = 2;
    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_GRH_SET].data              = 1;
    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_GRH_SET].reg_addr          = IMX378_REG_ADDR_GROUP_HOLD;
    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_GRH_CLEAR].delay_frame_num = 2;
    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_GRH_CLEAR].data            = 0;
    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_GRH_CLEAR].reg_addr        = IMX378_REG_ADDR_GROUP_HOLD;
}

static xmedia_s32 imx378_init_reg_info(xmedia_u32 dev)
{
    xmedia_u32     i;
    sensor_context *imx378_ctx  = XMEDIA_NULL;

    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    imx378_ctx->regs_info[SENSOR_CUR_FRAME].com_bus.i2c_dev        = imx378_ctx->bus_info.i2c_dev;
    imx378_ctx->regs_info[SENSOR_CUR_FRAME].cfg_to_valid_delay_max = 2;
    imx378_ctx->regs_info[SENSOR_CUR_FRAME].reg_num                = IMX378_LINEAR_REG_INFO_MAX_NUM;

    for (i = 0; i < imx378_ctx->regs_info[SENSOR_CUR_FRAME].reg_num; i++) {
        imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].update        = XMEDIA_TRUE;
        imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].dev_addr      = imx378_ctx->i2c_addr;
        imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].addr_byte_num = IMX378_ADDR_BYTE;
        imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].data_byte_num = IMX378_DATA_BYTE;
    }

    // init general register - The registers should init both in linear and 2to1 wdr mode
    imx378_init_common_reg_info(imx378_ctx);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_set_attr(xmedia_u32 dev, const xmedia_sensor_attr *sns_attr)
{
    xmedia_s32      ret;
    sensor_context *imx378_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(sns_attr);
    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    // set wdr mode
    ret = imx378_set_wdr_mode(dev, sns_attr->wdr_mode);
    SENSOR_CHECK_RET_RETURN(ret);

    // set image mode
    ret = imx378_set_image_mode(imx378_ctx, &imx378_ctx->img_mode, sns_attr);
    SENSOR_CHECK_RET_RETURN(ret);

    imx378_ctx->size.width  = sns_attr->width;
    imx378_ctx->size.height = sns_attr->height;
    imx378_ctx->fl[SENSOR_CUR_FRAME] = imx378_ctx->fl_std;
    imx378_ctx->fl[SENSOR_PRE_FRAME] = imx378_ctx->fl[SENSOR_CUR_FRAME];

    ret = imx378_init_reg_info(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_get_isp_default(xmedia_u32 dev, xmedia_sensor_isp_default *isp_default)
{
    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(isp_default);

    memset(isp_default, 0, sizeof(xmedia_sensor_isp_default));
#ifdef IMX378_ISP_DEFAULT_SUPPORT
    //TO-DO: alg add param
    isp_default->blc         = &g_imx378_blc;;
    isp_default->bnr         = &g_imx378_bnr;
    isp_default->clut_attr   = XMEDIA_NULL;
    isp_default->clut_attr   = XMEDIA_NULL;
    isp_default->crosstalk   = &g_imx378_crosstalk;
    isp_default->csc         = &g_imx378_csc;
    isp_default->dehaze      = &g_imx378_dehaze;
    isp_default->demosaic    = &g_imx378_demosaic;
    isp_default->dpc_dynamic = XMEDIA_NULL;
    isp_default->dpc_static  = XMEDIA_NULL;
    isp_default->drc         = XMEDIA_NULL;
    isp_default->expander    = XMEDIA_NULL;
    isp_default->fpn         = XMEDIA_NULL;
    isp_default->gamma       = &g_imx378_gamma;
    isp_default->gcac        = XMEDIA_NULL;
    isp_default->hlc         = XMEDIA_NULL;
    isp_default->lce         = &g_imx378_lce;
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
    SENSOR_TRACE(MODULE_DBG_WARN, "Not support isp getting default param from imx378!\n ");
    return XMEDIA_ERRCODE_NOT_SUPPORT;
#endif
}

static xmedia_s32 imx378_get_isp_black_level(xmedia_u32 dev, xmedia_sensor_black_level *black_level)
{
    sensor_context *imx378_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(black_level);
    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    // Don't need to update black level when iso change
    black_level->update = XMEDIA_FALSE;

    if (imx378_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_NONE) {
        black_level->black_level[0] = 1024;
        black_level->black_level[1] = 1024;
        black_level->black_level[2] = 1024;
        black_level->black_level[3] = 1024;

    } else { // black level of WDR mode
        black_level->black_level[0] = 1024;
        black_level->black_level[1] = 1024;
        black_level->black_level[2] = 1024;
        black_level->black_level[3] = 1024;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_get_bayer_pattern(xmedia_u32 dev, xmedia_video_bayer_format *bayer_pattern)
{
    xmedia_u8                 i = 0;
    xmedia_u8       mirror_flip = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_NORMAL;
    sensor_context  *imx378_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(bayer_pattern);
    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    if (imx378_ctx->mirror_en && imx378_ctx->flip_en) {
        mirror_flip = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_MIRROR_FLIP;
    } else if (imx378_ctx->mirror_en && (!imx378_ctx->flip_en)) {
        mirror_flip = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_MIRROR;
    } else if ((!imx378_ctx->mirror_en) && imx378_ctx->flip_en) {
        mirror_flip = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_FLIP;
    } else {
        mirror_flip = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_NORMAL;
    }

    for (i = 0; i < IMX378_SPECS_MAX_NUM; i++) {
        if (g_imx378_property[i].width    == imx378_ctx->size.width &&
            g_imx378_property[i].height   == imx378_ctx->size.height &&
            g_imx378_property[i].wdr_mode == imx378_ctx->wdr_mode) {

            *bayer_pattern = g_imx378_property[i].bayer_format[mirror_flip];
            return XMEDIA_SUCCESS;;
        }
    }

    SENSOR_TRACE(MODULE_DBG_ERR, "ERR! Get bayer pattern failed!\n");
    return XMEDIA_ERRCODE_NOT_SUPPORT;
}

static xmedia_s32 imx378_get_capability(xmedia_sensor_capability *capability)
{
    SENSOR_CHECK_PTR_RETURN(capability);

    memcpy(capability, &g_imx378_capability, sizeof(xmedia_sensor_capability));

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_set_ae_wdr_attr(xmedia_u32 dev, xmedia_isp_ae_wdr_mode ae_wdr_mode)
{
    sensor_context          *imx378_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    if (ae_wdr_mode >= XMEDIA_ISP_AE_WDR_MODE_MAX) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Not supported AE wdr mode!\n");
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    imx378_ctx->ae_wdr_mode = ae_wdr_mode;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_set_init_param(xmedia_u32 dev, const xmedia_sensor_init_param *init_param)
{
    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(init_param);

    g_imx378_again[dev]         = init_param->again;
    g_imx378_dgain[dev]         = init_param->dgain;
    g_imx378_isp_dgain[dev]     = init_param->ispdgain;
    g_imx378_init_time[dev]     = init_param->exp_time;
    g_imx378_exposure[dev]      = init_param->exposure;
    g_imx378_sample_r_gain[dev] = init_param->sample_rgain;
    g_imx378_sample_b_gain[dev] = init_param->sample_bgain;
    g_imx378_wb_gain[dev][SENSOR_AWB_CHN_GIAN_R] = init_param->wb_rgain;
    g_imx378_wb_gain[dev][SENSOR_AWB_CHN_GIAN_G] = init_param->wb_ggain;
    g_imx378_wb_gain[dev][SENSOR_AWB_CHN_GIAN_B] = init_param->wb_bgain;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_get_ae_common_default(xmedia_u32 dev, sensor_context *sns_ctx,
                                                           xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    ae_sns_dft->flicker_freq   = 50 * 256;
    ae_sns_dft->full_lines     = sns_ctx->fl_std;
    ae_sns_dft->full_lines_std = sns_ctx->fl_std;
    ae_sns_dft->full_lines_max = IMX378_FULL_LINES_MAX;
    ae_sns_dft->lines_per_500ms = sns_ctx->fl_std * 30 / 2;
    ae_sns_dft->hmax_times = (1000000000) / (sns_ctx->fl_std * 30);

    ae_sns_dft->int_time_accu.accu_type = XMEDIA_ISP_AE_ACCURACY_TYPE_LINEAR;
    ae_sns_dft->int_time_accu.accuracy  = 1;
    ae_sns_dft->int_time_accu.offset    = 0;

    ae_sns_dft->again_accu.accu_type = XMEDIA_ISP_AE_ACCURACY_TYPE_TABLE;
    ae_sns_dft->again_accu.accuracy  = 1;

    ae_sns_dft->dgain_accu.accu_type = XMEDIA_ISP_AE_ACCURACY_TYPE_LINEAR;
    ae_sns_dft->dgain_accu.accuracy  = 0.00390625;

    ae_sns_dft->ispdgain_shift      = 8;
    ae_sns_dft->min_ispdgain_target = 1 << ae_sns_dft->ispdgain_shift;
    ae_sns_dft->max_ispdgain_target = 2 << ae_sns_dft->ispdgain_shift;

    memcpy(&ae_sns_dft->piris_attr, &g_imx378_piris_attr, sizeof(xmedia_isp_piris_attr));
    ae_sns_dft->max_iris_f_no = XMEDIA_ISP_IRIS_F_NO_1_0;
    ae_sns_dft->min_iris_f_no = XMEDIA_ISP_IRIS_F_NO_32_0;

    ae_sns_dft->ae_route_ex_valid           = XMEDIA_FALSE;
    ae_sns_dft->ae_route_attr.total_num     = 0;
    ae_sns_dft->ae_ext_route_attr.total_num = 0;

    return XMEDIA_SUCCESS;
}

static xmedia_void imx378_get_ae_linear_default(xmedia_u32 dev, sensor_context *sns_ctx,
                                                            xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    ae_sns_dft->int_time_accu.accu_type = XMEDIA_ISP_AE_ACCURACY_TYPE_LINEAR;
    ae_sns_dft->int_time_accu.accuracy  = 1;
    ae_sns_dft->int_time_accu.offset    = 0;

    ae_sns_dft->max_int_time     = sns_ctx->fl_std - IMX378_EXP_OFFSET;
    ae_sns_dft->min_int_time     = 16;

    ae_sns_dft->max_again        = 22794; //22.26x
    ae_sns_dft->min_again        = 1024;
    ae_sns_dft->max_again_target = ae_sns_dft->max_again;
    ae_sns_dft->min_again_target = ae_sns_dft->min_again;

    ae_sns_dft->max_dgain        = 4057; //15.85
    ae_sns_dft->min_dgain        = 256;
    ae_sns_dft->max_dgain_target = ae_sns_dft->max_dgain;
    ae_sns_dft->min_dgain_target = ae_sns_dft->min_dgain;

    ae_sns_dft->ispdgain_shift      = 8;
    ae_sns_dft->min_ispdgain_target = 1 << ae_sns_dft->ispdgain_shift;
    ae_sns_dft->max_ispdgain_target = 255 << ae_sns_dft->ispdgain_shift;

    ae_sns_dft->ae_compensation = 0x38;
    ae_sns_dft->ae_exp_mode     = XMEDIA_ISP_AE_STRATEGY_EXP_HIGHLIGHT_PRIOR;
    ae_sns_dft->init_exposure   = g_imx378_exposure[dev] ? g_imx378_exposure[dev] : 76151;
}

 static xmedia_void imx378_get_ae_2to1_wdr_line_default(xmedia_u32 dev, sensor_context *sns_ctx,
                                                                       xmedia_isp_ae_sensor_default *ae_sns_dft)
 {
    ae_sns_dft->int_time_accu.accu_type = XMEDIA_ISP_AE_ACCURACY_TYPE_LINEAR;
    ae_sns_dft->int_time_accu.accuracy  = 6;
    ae_sns_dft->int_time_accu.offset    = 0;

    ae_sns_dft->max_int_time = sns_ctx->fl_std - 4;
    ae_sns_dft->min_int_time = 8;

    ae_sns_dft->max_int_time_target = 65535;
    ae_sns_dft->min_int_time_target = ae_sns_dft->min_int_time;

    ae_sns_dft->max_again        = 32381;
    ae_sns_dft->min_again        = 1024;
    ae_sns_dft->max_again_target = ae_sns_dft->max_again;
    ae_sns_dft->min_again_target = ae_sns_dft->min_again;

    ae_sns_dft->max_dgain        = 128914;
    ae_sns_dft->min_dgain        = 1024;
    ae_sns_dft->max_dgain_target = ae_sns_dft->max_dgain;
    ae_sns_dft->min_dgain_target = ae_sns_dft->min_dgain;
    ae_sns_dft->max_ispdgain_target = 16 << ae_sns_dft->ispdgain_shift;

    ae_sns_dft->init_exposure = g_imx378_exposure[dev] ? g_imx378_exposure[dev] : 52000;

    if (g_imx378_wdr_mode[dev] == XMEDIA_ISP_AE_WDR_MODE_LONG_FRAME) {
        ae_sns_dft->ae_compensation = 64;
        ae_sns_dft->ae_exp_mode     = XMEDIA_ISP_AE_STRATEGY_EXP_HIGHLIGHT_PRIOR;
    } else {
        ae_sns_dft->ae_compensation  = 32;
        ae_sns_dft->ae_exp_mode      = XMEDIA_ISP_AE_STRATEGY_EXP_LOWLIGHT_PRIOR;
        ae_sns_dft->man_ratio_enable = XMEDIA_FALSE;
        ae_sns_dft->ratio[0]         = 0x200;
        ae_sns_dft->ratio[1]         = 0x400;
    }
 }

static xmedia_s32 imx378_get_ae_default(xmedia_u32 dev, xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    xmedia_s32      ret;
    sensor_context  *imx378_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(ae_sns_dft);
    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    memset(ae_sns_dft, 0, sizeof(xmedia_isp_ae_sensor_default));

    ret = imx378_get_ae_common_default(dev, imx378_ctx, ae_sns_dft);
    SENSOR_CHECK_RET_RETURN(ret);

    switch (imx378_ctx->wdr_mode) {
        case XMEDIA_VIDEO_WDR_MODE_NONE:
            imx378_get_ae_linear_default(dev, imx378_ctx, ae_sns_dft);
            break;

        case XMEDIA_VIDEO_WDR_MODE_2TO1_LINE:
            imx378_get_ae_2to1_wdr_line_default(dev, imx378_ctx, ae_sns_dft);
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not supported wdr mode!\n");
            break;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_update_inttime(xmedia_u32 dev, xmedia_u32 int_time)
{
    sensor_context  *imx378_ctx = XMEDIA_NULL;
    xmedia_s32       value = 0;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    if (imx378_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_2TO1_LINE) {
    } else {
        value = SENSOR_MAX(SENSOR_MIN(int_time, 0xFFFF), 16);

        imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_EXP_L].data = (value & 0xFF);
        imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_EXP_H].data = (value >> 8) & 0xFF;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_calc_again(xmedia_u32 dev, xmedia_u32 *again_lin, xmedia_u32 *again_db)
{
    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(again_lin);
    SENSOR_CHECK_PTR_RETURN(again_db);

    *again_db = 1024 - (1024 * 1024 / *again_lin); /* 1024 means 1 */
    *again_db = SENSOR_MIN(SENSOR_MAX(*again_db, 0), 978);
    *again_lin = (1024  * 1024) / (1024 - *again_db); /* 1024 means 1 */

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_calc_dgain(xmedia_u32 dev, xmedia_u32 *dgain_lin, xmedia_u32 *dgain_db)
{
    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_update_gains(xmedia_u32 dev, xmedia_u32 again, xmedia_u32 dgain)
{
    sensor_context *imx378_ctx = XMEDIA_NULL;

    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_AGAIN_H].data = ((again >> 8) & 0x3);
    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_AGAIN_L].data = (again & 0xFF);
    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_DGAIN_H].data = ((dgain >> 8) & 0xF);
    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_DGAIN_L].data = (dgain & 0xFF);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_get_awb_default(xmedia_u32 dev, xmedia_isp_awb_sensor_default *awb_sns_dft)
{
    sensor_context  *imx378_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(awb_sns_dft);
    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    memset(awb_sns_dft, 0, sizeof(xmedia_isp_awb_sensor_default));
    awb_sns_dft->wb_ref_temp = 4950;

    awb_sns_dft->gain_offset[XMEDIA_SENSOR_BAYER_CHN_R]  = CALIBRATE_STATIC_WB_R_GAIN;
    awb_sns_dft->gain_offset[XMEDIA_SENSOR_BAYER_CHN_GR] = CALIBRATE_STATIC_WB_GR_GAIN;
    awb_sns_dft->gain_offset[XMEDIA_SENSOR_BAYER_CHN_GB] = CALIBRATE_STATIC_WB_GB_GAIN;
    awb_sns_dft->gain_offset[XMEDIA_SENSOR_BAYER_CHN_B]  = CALIBRATE_STATIC_WB_B_GAIN;

    awb_sns_dft->wb_para[0]   = CALIBRATE_AWB_P1;
    awb_sns_dft->wb_para[1]   = CALIBRATE_AWB_P2;
    awb_sns_dft->wb_para[2]   = CALIBRATE_AWB_Q1;
    awb_sns_dft->wb_para[3]   = CALIBRATE_AWB_A1;
    awb_sns_dft->wb_para[4]   = CALIBRATE_AWB_B1;
    awb_sns_dft->wb_para[5]   = CALIBRATE_AWB_C1;
    awb_sns_dft->golden_rgain = GOLDEN_RGAIN;
    awb_sns_dft->golden_bgain = GOLDEN_BGAIN;

    switch (imx378_ctx->wdr_mode) {
        case XMEDIA_VIDEO_WDR_MODE_NONE:
            memcpy(&awb_sns_dft->ccm, &g_awb_ccm, sizeof(xmedia_isp_awb_ccm));
            memcpy(&awb_sns_dft->agc_tbl, &g_awb_agc_table, sizeof(xmedia_isp_awb_agc_table));
            break;
        case XMEDIA_VIDEO_WDR_MODE_2TO1_LINE:
            memcpy(&awb_sns_dft->ccm, &g_awb_ccm_wdr, sizeof(xmedia_isp_awb_ccm));
            memcpy(&awb_sns_dft->agc_tbl, &g_awb_agc_table_wdr, sizeof(xmedia_isp_awb_agc_table));
            break;
        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support wdr mode: %d\n", imx378_ctx->wdr_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    awb_sns_dft->init_rgain   = g_imx378_wb_gain[dev][0];
    awb_sns_dft->init_ggain   = g_imx378_wb_gain[dev][1];
    awb_sns_dft->init_bgain   = g_imx378_wb_gain[dev][2];
    awb_sns_dft->sample_rgain = g_imx378_sample_r_gain[dev];
    awb_sns_dft->sample_bgain = g_imx378_sample_b_gain[dev];

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx378_get_max_fps(xmedia_u8 img_mode, xmedia_float *max_fps)
{
    switch (img_mode) {
        case IMX378_8M_10BIT_LINEAR_MODE:
        case IMX378_12M_12BIT_LINEAR_MODE:
            *max_fps = 30;
            break;

        case IMX378_2M_10BIT_LINEAR_MODE:
            *max_fps = 120;
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support img mode: %d\n", img_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
        }

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx378_standby(xmedia_u32 dev)
{
    imx378_write_reg(dev, 0x0100, 0x00); // STANDBY

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx378_resume(xmedia_u32 dev)
{
    imx378_write_reg(dev, 0x0100, 0x01); // streaming

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_config_init_param(xmedia_u32 dev)
{
    xmedia_u32      i;
    sensor_context *imx378_ctx   = XMEDIA_NULL;
    xmedia_s32      ret          = XMEDIA_SUCCESS;
    xmedia_u32      reg_data_sum = 0;

    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    // exceptional process for AE unregister
    for (i = 0; i < imx378_ctx->regs_info[SENSOR_CUR_FRAME].reg_num; i++) {
        reg_data_sum += imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].data;
    }

    if (reg_data_sum == 0) {
        return XMEDIA_SUCCESS;
    }

    for (i = 0; i < imx378_ctx->regs_info[SENSOR_CUR_FRAME].reg_num; i++) {
        ret |= imx378_write_reg(dev, imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].reg_addr,
                                imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].data);
    }

    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d] config init param failed!\n", dev);
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx378_start(xmedia_u32 dev)
{
    xmedia_s32     ret;
    sensor_context *imx378_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    if (imx378_ctx->work_mode != XMEDIA_SENSOR_WORK_MODE_NORMAL) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Not support, please check param!\n");
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    if (imx378_ctx->init_mode == XMEDIA_SENSOR_INIT_MODE_NORMAL) {
        ret = imx378_init_image(dev, imx378_ctx->img_mode);
        SENSOR_CHECK_RET_RETURN(ret);
    }

    imx378_delay_ms(10);
    ret = imx378_config_init_param(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = imx378_set_mirror_flip(dev, imx378_ctx->mirror_en, imx378_ctx->flip_en);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx378_stop(xmedia_u32 dev)
{
    xmedia_s32 ret;

    SENSOR_CHECK_DEV_RETURN(dev);
    ret = imx378_standby(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_search_dev(xmedia_u32 pipe, xmedia_u32 *dev)
{
    xmedia_u32 index;

    SENSOR_CHECK_PTR_RETURN(dev);

    for (index = 0; index < XMEDIA_SENSOR_DEV_MAX_NUM; index++) {
        if (g_imx378_dev_map[index] == SENSOR_DEV_INVALID) {
            g_imx378_dev_map[index] = pipe;
            *dev                    = index;
            return XMEDIA_SUCCESS;
        }
    }

    SENSOR_TRACE(MODULE_DBG_ERR, "all sensor dev are registered!\n");
    return XMEDIA_FAILURE;
}

static xmedia_s32 imx378_match_dev(xmedia_u32 pipe, xmedia_u32 *dev)
{
    xmedia_u32 index;

    SENSOR_CHECK_PTR_RETURN(dev);

    for (index = 0; index < XMEDIA_SENSOR_DEV_MAX_NUM; index++) {
        if (g_imx378_dev_map[index] == pipe) {
            *dev = index;
            return XMEDIA_SUCCESS;
        }
    }

    SENSOR_TRACE(MODULE_DBG_ERR, "There is no sensor dev to match pipe[%d]!\n", pipe);
    return XMEDIA_ERRCODE_NOT_BIND;
}

#define IMX378_MARGIN 40
static xmedia_s32 imx378_get_min_fps(xmedia_u8 img_mode, xmedia_float *min_fps)
{   // TO-DO：min fps is to be confirmed.
    switch (img_mode) {
        case IMX378_2M_10BIT_LINEAR_MODE:
            *min_fps = 3;
            break;

        case IMX378_8M_10BIT_LINEAR_MODE:
            *min_fps = 2;
            break;

        case IMX378_12M_12BIT_LINEAR_MODE:
            *min_fps = 2;
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support img mode: %d\n", img_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_get_vmax(xmedia_u8 img_mode, xmedia_u32 *vmax)
{
    switch (img_mode) {

        case IMX378_2M_10BIT_LINEAR_MODE:
            *vmax = IMX378_VMAX_2M_LINEAR;
            break;

        case IMX378_8M_10BIT_LINEAR_MODE:
            *vmax = IMX378_VMAX_8M_LINEAR;
            break;

        case IMX378_12M_12BIT_LINEAR_MODE:
            *vmax = IMX378_VMAX_12M_LINEAR;
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support img mode: %d\n", img_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
        }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_get_reg_info(xmedia_u32 dev, xmedia_sensor_regs_info *sns_regs_info)
{
    xmedia_s32      i = 0, flag = 0;
    sensor_context* imx378_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(sns_regs_info);
    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    for (i = 0; i < imx378_ctx->regs_info[0].reg_num; i++) {
        if (imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].data ==
            imx378_ctx->regs_info[SENSOR_PRE_FRAME].i2c_data[i].data) {
            imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].update = XMEDIA_FALSE;
        } else {
            imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].update = XMEDIA_TRUE;
            flag = 1;
        }
    }

    if(flag){
        imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_GRH_SET].update   = XMEDIA_TRUE;
        imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_GRH_CLEAR].update = XMEDIA_TRUE;
    }

    memcpy(sns_regs_info, &imx378_ctx->regs_info[SENSOR_CUR_FRAME], sizeof(xmedia_sensor_regs_info));
    memcpy(&imx378_ctx->regs_info[SENSOR_PRE_FRAME],
           &imx378_ctx->regs_info[SENSOR_CUR_FRAME],
           sizeof(xmedia_sensor_regs_info));

    imx378_ctx->fl[SENSOR_PRE_FRAME] = imx378_ctx->fl[SENSOR_CUR_FRAME];
    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_set_fps(xmedia_u32 dev, xmedia_float fps, xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    xmedia_u32      full_lines;
    xmedia_s32      ret;
    xmedia_float    max_fps;
    xmedia_float    min_fps;
    xmedia_u32      vmax;
    sensor_context* imx378_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(ae_sns_dft);
    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    ret = imx378_get_max_fps(imx378_ctx->img_mode, &max_fps);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = imx378_get_min_fps(imx378_ctx->img_mode, &min_fps);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = imx378_get_vmax(imx378_ctx->img_mode, &vmax);
    SENSOR_CHECK_RET_RETURN(ret);

    if ((fps > max_fps) || (fps < min_fps)) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Not support fps: %f, range of fps is [%f, %f]\n", fps, min_fps, max_fps);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    full_lines = vmax * max_fps / SENSOR_DIV_0_TO_1_FLOAT(fps);

    if (imx378_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_NONE){
        full_lines  = (full_lines > IMX378_FULL_LINES_MAX) ? IMX378_FULL_LINES_MAX : full_lines;

    } else if (imx378_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_2TO1_LINE){
        full_lines  = (full_lines > IMX378_FULL_LINES_MAX_2TO1_WDR) ? IMX378_FULL_LINES_MAX_2TO1_WDR : full_lines;
    }

    imx378_ctx->fl_std               = full_lines;
    imx378_ctx->fl[SENSOR_CUR_FRAME] = full_lines;
    imx378_ctx->fps                  = fps;
    ae_sns_dft->full_lines           = full_lines;
    ae_sns_dft->full_lines_std       = full_lines;
    ae_sns_dft->fps                  = fps;
    ae_sns_dft->max_int_time         = full_lines - IMX378_EXP_OFFSET;

    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_VMAX_L].data =  full_lines & 0xFF;
    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_VMAX_H].data =  (full_lines >> 8) & 0xFF;

    SENSOR_PRINT("dev[%d] imx378 set fps = %f, full lines = 0x%X\n", dev, fps, full_lines);

    return XMEDIA_SUCCESS;
}

static xmedia_void imx378_vmax_limit(xmedia_u32 *vmax, xmedia_u32 full_line, xmedia_u32 step, xmedia_bool fps_up)
{
    if (fps_up) {
        if ((*vmax) + step < full_line) {
            (*vmax) = (full_line - step);
        }
    } else {
        if ((*vmax) > full_line + step) {
            (*vmax) = (full_line + step);
        }
    }
}

static xmedia_s32 imx378_set_slow_framerate(xmedia_u32 dev, xmedia_u32 full_lines,
                                                        xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    xmedia_s32      ret;
    xmedia_u32      vmax;
    xmedia_u32      vmax_max_fps;
    xmedia_float    max_fps;
    sensor_context *imx378_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(ae_sns_dft);
    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    if (imx378_ctx->work_mode != XMEDIA_SENSOR_WORK_MODE_NORMAL) {
        SENSOR_TRACE(MODULE_DBG_ERR, "work mode[%d] param invalid!\n", imx378_ctx->work_mode);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    ret = imx378_get_max_fps(imx378_ctx->img_mode, &max_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = imx378_get_vmax(imx378_ctx->img_mode, &vmax_max_fps);
    SENSOR_CHECK_RET_RETURN(ret);

    if (imx378_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_2TO1_LINE) {
        vmax  = full_lines / 2;
        imx378_vmax_limit(&vmax, imx378_ctx->fl[SENSOR_CUR_FRAME], 20,
                              full_lines < imx378_ctx->fl[SENSOR_CUR_FRAME]);
        vmax  = (vmax > IMX378_FULL_LINES_MAX_2TO1_WDR) ? IMX378_FULL_LINES_MAX_2TO1_WDR : vmax;
        vmax *= 2;
    } else {
        vmax  = full_lines;
        vmax  = (vmax > IMX378_FULL_LINES_MAX) ? IMX378_FULL_LINES_MAX : vmax;
    }

    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_VMAX_H].data  = (vmax >> 8) & 0xFF;
    imx378_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX378_REG_VMAX_L].data  = (vmax & 0xFF);

    imx378_ctx->fl[SENSOR_CUR_FRAME] = vmax;
    imx378_ctx->fps                  = max_fps * vmax_max_fps / vmax;

    ae_sns_dft->full_lines   = imx378_ctx->fl[SENSOR_CUR_FRAME];
    ae_sns_dft->max_int_time = imx378_ctx->fl[SENSOR_CUR_FRAME] - IMX378_EXP_OFFSET;

    SENSOR_PRINT("dev[%d]- imx378 set fps: %f\n", dev, imx378_ctx->fps);
    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_get_max_inttime(xmedia_u32 dev, xmedia_sensor_ae_inttime_attr *inttime_attr)
{
    xmedia_u32    short_max0   = 0;
    xmedia_u32    short_max    = 0;
    xmedia_u32    short_limit  = 2;
    sensor_context* imx378_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(inttime_attr);
    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    if (imx378_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_2TO1_LINE) {
        short_max0 = ((imx378_ctx->fl[1] - IMX378_MARGIN  - imx378_ctx->wdr_int_time[0]) * 0x40) /
                                                        SENSOR_DIV_0_TO_1(inttime_attr->ratio[0]);
        short_max = ((imx378_ctx->fl[0] - IMX378_MARGIN) * 0x40) / (inttime_attr->ratio[0] + 0x40);
        short_max = (short_max0 < short_max) ? short_max0 : short_max;
        short_max = (short_max == 0) ? 1 : short_max;

        if (short_max >= short_limit) {
            inttime_attr->max_inttime[0] = short_max;
            inttime_attr->max_inttime[1] = (inttime_attr->max_inttime[0] * inttime_attr->ratio[0]) >> 6;
            inttime_attr->min_inttime[0] = short_limit;
            inttime_attr->min_inttime[1] = (inttime_attr->min_inttime[0] * inttime_attr->ratio[0]) >> 6;
        } else {
            short_max = short_limit;
            inttime_attr->max_inttime[0] = short_max;
            inttime_attr->max_inttime[1] = (inttime_attr->max_inttime[0] * 0xFFF) >> 6;
            inttime_attr->min_inttime[0] = inttime_attr->max_inttime[0];
            inttime_attr->min_inttime[1] = inttime_attr->max_inttime[1];
        }
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_get_fps(xmedia_u32 dev, xmedia_float *fps, xmedia_float *min_fps, xmedia_float *max_fps)
{
    xmedia_s32 ret;
    sensor_context *imx378_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(fps);
    SENSOR_CHECK_PTR_RETURN(min_fps);
    SENSOR_CHECK_PTR_RETURN(max_fps);
    IMX378_GET_CTX(dev, imx378_ctx);
    SENSOR_CHECK_PTR_RETURN(imx378_ctx);

    ret = imx378_get_min_fps(imx378_ctx->img_mode, min_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = imx378_get_max_fps(imx378_ctx->img_mode, max_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    *fps = imx378_ctx->fps;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx378_init_register_func(xmedia_sensor_register_info* info)
{
    SENSOR_CHECK_PTR_RETURN(info);

    memcpy(info->sensor_name, IMX378_NAME, sizeof(IMX378_NAME));

    // Called by user
    info->isp_func.pfn_sensor_get_property      = imx378_get_property;
    info->isp_func.pfn_sensor_set_work_mode     = imx378_set_work_mode;
    info->isp_func.pfn_sensor_set_mipi_lanes    = imx378_set_mipi_lanes;
    info->isp_func.pfn_sensor_mirror            = imx378_mirror;
    info->isp_func.pfn_sensor_flip              = imx378_flip;
    info->isp_func.pfn_sensor_set_bus_info      = imx378_set_bus_info;
    info->isp_func.pfn_sensor_set_dev_addr      = imx378_set_dev_addr;
    info->isp_func.pfn_sensor_set_init_param    = imx378_set_init_param;
    info->isp_func.pfn_sensor_start             = imx378_start;
    info->isp_func.pfn_sensor_stop              = imx378_stop;
    info->isp_func.pfn_sensor_standby           = imx378_standby;
    info->isp_func.pfn_sensor_resume            = imx378_resume;
    info->isp_func.pfn_sensor_write_reg         = imx378_write_reg;
    info->isp_func.pfn_sensor_read_reg          = imx378_read_reg;
    info->isp_func.pfn_sensor_init              = imx378_init;
    info->isp_func.pfn_sensor_exit              = imx378_exit;
    info->isp_func.pfn_sensor_set_attr          = imx378_set_attr;

    // called by ISP
    info->isp_func.pfn_sensor_get_isp_default     = imx378_get_isp_default;
    info->isp_func.pfn_sensor_get_isp_black_level = imx378_get_isp_black_level;
    info->isp_func.pfn_sensor_get_reg_info        = imx378_get_reg_info;
    info->isp_func.pfn_sensor_get_bayer_pattern   = imx378_get_bayer_pattern;
    info->isp_func.pfn_sensor_get_capability      = imx378_get_capability;
    info->isp_func.pfn_sensor_get_dev_addr        = imx378_get_dev_addr;
    info->isp_func.pfn_sensor_get_fps             = imx378_get_fps;

    // AE
    info->ae_func.pfn_sensor_get_ae_default     = imx378_get_ae_default;
    info->ae_func.pfn_sensor_set_fps            = imx378_set_fps;
    info->ae_func.pfn_sensor_set_slow_framerate = imx378_set_slow_framerate;
    info->ae_func.pfn_sensor_get_max_inttime    = imx378_get_max_inttime;
    info->ae_func.pfn_sensor_update_inttime     = imx378_update_inttime;
    info->ae_func.pfn_sensor_calc_again         = imx378_calc_again;
    info->ae_func.pfn_sensor_calc_dgain         = imx378_calc_dgain;
    info->ae_func.pfn_sensor_update_gains       = imx378_update_gains;
    info->ae_func.pfn_sensor_set_ae_wdr_attr    = imx378_set_ae_wdr_attr;

    // AWB
    info->awb_func.pfn_sensor_get_awb_default = imx378_get_awb_default;

    return XMEDIA_SUCCESS;

}

xmedia_s32 imx378_register(xmedia_u32 pipe)
{
    xmedia_s32                  ret;
    xmedia_u32                  dev;
    xmedia_sensor_register_info info;

    SENSOR_CHECK_PIPE_RETURN(pipe);

    ret = imx378_search_dev(pipe, &dev);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = imx378_ctx_init(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    memset(&info, 0, sizeof(xmedia_sensor_register_info));
    info.dev_id = dev;
    ret = imx378_init_register_func(&info);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = xmedia_isp_register_sensor(pipe, &info);
    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "IMX378 register failed! error code = %d.\n", ret);
        return ret;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx378_unregister(xmedia_u32 pipe)
{
    xmedia_s32 ret;
    xmedia_u32 dev;

    SENSOR_CHECK_PIPE_RETURN(pipe);

    ret = imx378_match_dev(pipe, &dev);
    if (ret != XMEDIA_SUCCESS) {
        SENSOR_PRINT("IMX378 need not unregister function!\n");
        return XMEDIA_SUCCESS;
    }

    ret = xmedia_isp_unregister_sensor(pipe, dev);
    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "IMX378 unregister function failed!\n");
        return XMEDIA_FAILURE;
    }

    imx378_ctx_exit(dev);
    g_imx378_dev_map[dev] = SENSOR_DEV_INVALID;

    return XMEDIA_SUCCESS;
}
