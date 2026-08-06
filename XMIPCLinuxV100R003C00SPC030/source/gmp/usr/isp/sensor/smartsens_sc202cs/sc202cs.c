#include <stdlib.h>
#include <string.h>
#include "sc202cs.h"
#include "sc202cs_ctrl.h"
#include "sc202cs_ex.h"

#define SC202CS_NAME          "SC202CS"
#define SC202CS_SPECS_MAX_NUM 1

#ifdef __linux__
#define SC202CS_ISP_DEFAULT_SUPPORT
#endif

#define SC202CS_2M_1080P_BIT_RATE_LINEAR  1500

#define SC202CS_REG_ADDR_STANDBY 0x0100

#define SC202CS_RES_IS_1200(w, h) ((w) == 1600 && (h) == 1200)

#define SC202CS_ERR_MODE_PRINT(sns_attr)                                                                   \
    do {                                                                                                 \
        SENSOR_TRACE(MODULE_DBG_ERR, "Not support! Width:%d, Height:%d, WDRMode:%d\n", sns_attr->width,  \
                     sns_attr->height, sns_attr->wdr_mode);                                              \
    } while (0)

// awb static param for Fuji Lens New IR_Cut
#define SC202CS_CALIBRATE_STATIC_TEMP       5000
#define SC202CS_CALIBRATE_STATIC_WB_R_GAIN  369
#define SC202CS_CALIBRATE_STATIC_WB_GR_GAIN 256
#define SC202CS_CALIBRATE_STATIC_WB_GB_GAIN 256
#define SC202CS_CALIBRATE_STATIC_WB_B_GAIN  660

// Calibration results for Auto WB Planck
#define SC202CS_CALIBRATE_AWB_P1 108
#define SC202CS_CALIBRATE_AWB_P2 8
#define SC202CS_CALIBRATE_AWB_Q1 (-140)
#define SC202CS_CALIBRATE_AWB_A1 219225
#define SC202CS_CALIBRATE_AWB_B1 128
#define SC202CS_CALIBRATE_AWB_C1 (-152450)

// Rgain and Bgain of the golden sample
#define SC202CS_GOLDEN_RGAIN 0
#define SC202CS_GOLDEN_BGAIN 0

#define SC202CS_AGAIN_INDEX_MAX 64
#define SC202CS_AGAIN_INDEX     10

sensor_context *g_sc202cs_ctx[XMEDIA_SENSOR_DEV_MAX_NUM]     = { XMEDIA_NULL };
#define SC202CS_SET_CTX(dev, sns_ctx) g_sc202cs_ctx[dev] = sns_ctx
#define SC202CS_GET_CTX(dev, sns_ctx) sns_ctx = g_sc202cs_ctx[dev]

static xmedia_u32 g_sc202cs_exposure[XMEDIA_SENSOR_DEV_MAX_NUM]      = { 0 };
static xmedia_u16 g_sc202cs_sample_r_gain[XMEDIA_SENSOR_DEV_MAX_NUM] = { 0 };
static xmedia_u16 g_sc202cs_sample_b_gain[XMEDIA_SENSOR_DEV_MAX_NUM] = { 0 };
static xmedia_u16 g_sc202cs_wb_gain[XMEDIA_SENSOR_DEV_MAX_NUM][SENSOR_AWB_CHN_GIAN_MAX_NUM] = { { 0 } };
static xmedia_s32 g_sc202cs_dev_map[XMEDIA_SENSOR_DEV_MAX_NUM] =
                                                        { [0 ... XMEDIA_SENSOR_DEV_MAX_NUM - 1] = SENSOR_DEV_INVALID };

static const xmedia_sensor_property g_sc202cs_property[SC202CS_SPECS_MAX_NUM] = {
    {
        // width, height, wdr_mode
        1600, 1200, XMEDIA_VIDEO_WDR_MODE_NONE,
        // wdr_format, max_fps, input_clock
        XMEDIA_VIDEO_WDR_FMT_VC, 30, XMEDIA_SENSOR_CLOCK_FREQ_24MHZ,
        // output_intf, pixel_format, bit_width
        XMEDIA_INTF_TYPE_MIPI_CSI, XMEDIA_VIDEO_PIXEL_FMT_RAW, XMEDIA_VIDEO_DATA_WIDTH_10,
        // bayer_format - mirror&flip /mirror /flip /normal
        { XMEDIA_VIDEO_BAYER_FMT_BGGR, XMEDIA_VIDEO_BAYER_FMT_BGGR,
          XMEDIA_VIDEO_BAYER_FMT_BGGR, XMEDIA_VIDEO_BAYER_FMT_BGGR },
        // vcid, bit_rate (TODO: bit_rate to be confirmed)
        { 0 }, SC202CS_2M_1080P_BIT_RATE_LINEAR,
    },
};

//static const xmedia_u32 g_sc202cs_again_table[SC202CS_AGAIN_INDEX_MAX] = {
//    1024, 1088, 1152, 1216, 1280, 1344, 1408, 1472, 1536, 1600, 1664, 1728, 1792, 1856,
//    1920, 1984, 2048, 2176, 2304, 2432, 2560, 2688, 2816, 2944, 3072, 3200, 3328, 3456,
//    3584, 3712, 3840, 3968, 4096, 4352, 4608, 4864, 5120, 5376, 5632, 5888, 6144, 6400,
//    6656, 6912, 7168, 7424, 7680, 7936, 8192, 8704, 9216, 9728, 10240, 10752, 11264,
//    11776, 12288, 12800, 13312, 13824, 14336, 14848, 15360, 15872
//};

static xmedia_float sc202cs_again_real_cal[SC202CS_AGAIN_INDEX]  = {128,  1,    256,  2,    512,
                                                                4,    1024, 8,    2048, 16};
static xmedia_float sc202cs_again_reg_table[SC202CS_AGAIN_INDEX] = {128,  0x00, 256,  0x01, 512,
                                                                0x03, 1024, 0x07, 2048, 0x0f};

static const xmedia_sensor_capability g_sc202cs_capability = {
    .max_width   = 1600,
    .max_height  = 1200,
    .max_fps     = 30,

    .output_intf = XMEDIA_INTF_TYPE_MIPI_CSI,
    .init_mclk   = XMEDIA_SENSOR_CLOCK_FREQ_24MHZ,
    .wdr_mode    = XMEDIA_VIDEO_WDR_MODE_NONE,
    .wdr_format  = XMEDIA_VIDEO_WDR_FMT_VC,
    .bit_width   = XMEDIA_VIDEO_DATA_WIDTH_10,
    .reset_time  = 200, // TODO: 待后续确认复位所需时间

    .slave_mode_supported  = XMEDIA_TRUE,
    .mipi_lanes_supported  = XMEDIA_SENSOR_MIPI_LANES_1L,
    .standby_info = {
        .standby_supported = XMEDIA_FALSE,
        .addr_byte_num     = SC202CS_ADDR_BYTE,
        .data_byte_num     = SC202CS_DATA_BYTE,
        .reg_num           = 1,
        .reg_addr          = { SC202CS_REG_ADDR_STANDBY },
        .data_standby      = { 0x00 },
        .data_resume       = { 0x01 },
    },
};

static xmedia_sensor_trig_attr g_sc202cs_trig_attr = {
    .trig_mode       = 0,
    .hs_enable       = XMEDIA_FALSE,
    .vs_enable       = XMEDIA_TRUE,
    .hs_invert       = 0,
    .vs_invert       = 0,
    .hs_time         = 0,
    .vs_time         = (1.0 / 30.0) * 1000000,
    .vs_active       = 1 * ((1.0 / (SC202CS_VMAX_2M_1200_LINEAR * 30.0)) * 1000000), // the time of 1 line
    .delay_frame_num = 2,
};

static xmedia_s32 sc202cs_ctx_init(xmedia_u32 dev)
{
    sensor_context *sc202cs_ctx = XMEDIA_NULL;

    SC202CS_GET_CTX(dev, sc202cs_ctx);
    if (sc202cs_ctx != XMEDIA_NULL) {
        SENSOR_TRACE(MODULE_DBG_ERR, " sensor-[%d] ctx already malloc!\n", dev);
        return XMEDIA_ERRCODE_EXIST;
    }

    sc202cs_ctx = (sensor_context *)malloc(sizeof(sensor_context));
    if (sc202cs_ctx == XMEDIA_NULL) {
        SENSOR_TRACE(MODULE_DBG_ERR, " sensor-[%d] ctx malloc memory failed!\n", dev);
        return XMEDIA_ERRCODE_NOT_ENOUGH_MEMORY;
    }

    memset(sc202cs_ctx, 0, sizeof(sensor_context));
    sc202cs_ctx->i2c_addr         = SC202CS_I2C_ADDR;
    sc202cs_ctx->lanes            = XMEDIA_SENSOR_MIPI_LANES_1L;
    sc202cs_ctx->work_mode        = XMEDIA_SENSOR_WORK_MODE_NORMAL;
    sc202cs_ctx->bus_info.i2c_dev = SENSOR_I2C_INVALID;
    sc202cs_ctx->size.width       = 1600;
    sc202cs_ctx->size.height      = 1200;
    sc202cs_ctx->fps              = g_sc202cs_property[0].max_fps;
    sc202cs_ctx->wdr_mode         = XMEDIA_VIDEO_WDR_MODE_NONE;

    sc202cs_ctx->img_mode             = SC202CS_2M_1600X1200_10BIT_LINEAR_MODE;
    sc202cs_ctx->fl_std               = SC202CS_VMAX_2M_1200_LINEAR;
    sc202cs_ctx->fl[SENSOR_CUR_FRAME] = SC202CS_VMAX_2M_1200_LINEAR;
    sc202cs_ctx->fl[SENSOR_PRE_FRAME] = SC202CS_VMAX_2M_1200_LINEAR;

    SC202CS_SET_CTX(dev, sc202cs_ctx);
    return XMEDIA_SUCCESS;
}

static xmedia_void sc202cs_ctx_exit(xmedia_u32 dev)
{
    sensor_context *sc202cs_ctx = XMEDIA_NULL;

    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_FREE(sc202cs_ctx);
    SC202CS_SET_CTX(dev, XMEDIA_NULL);
}

static xmedia_s32 sc202cs_get_property(xmedia_u32 dev, xmedia_sensor_property *property)
{
    xmedia_u8       i;
    sensor_context *sc202cs_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(property);
    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    for (i = 0; i < SC202CS_SPECS_MAX_NUM; i++) {
        if (g_sc202cs_property[i].width == sc202cs_ctx->size.width &&
            g_sc202cs_property[i].height == sc202cs_ctx->size.height &&
            g_sc202cs_property[i].wdr_mode == sc202cs_ctx->wdr_mode) {
            memcpy(property, &g_sc202cs_property[i], sizeof(xmedia_sensor_property));
            return XMEDIA_SUCCESS;
        }
    }

    SENSOR_TRACE(MODULE_DBG_ERR, "Not support! Width: %d, Height: %d, Wdr_mode: %d !\n",
                    sc202cs_ctx->size.width, sc202cs_ctx->size.height, sc202cs_ctx->wdr_mode);

    return XMEDIA_ERRCODE_NOT_SUPPORT;
}

static xmedia_s32 sc202cs_set_work_mode(xmedia_u32 dev, xmedia_sensor_work_mode work_mode)
{
    sensor_context *sc202cs_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    if (work_mode != XMEDIA_SENSOR_WORK_MODE_NORMAL && work_mode != XMEDIA_SENSOR_WORK_MODE_SLAVE ) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Sensor work mode param invalid!\n");
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    sc202cs_ctx->work_mode = work_mode;
    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_set_mipi_lanes(xmedia_u32 dev, xmedia_sensor_mipi_lanes mipi_lanes)
{
    sensor_context *sc202cs_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    if (mipi_lanes != XMEDIA_SENSOR_MIPI_LANES_1L) {
        SENSOR_TRACE(MODULE_DBG_ERR, "No support mipi lanes [%d]! \n", mipi_lanes);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    sc202cs_ctx->lanes = mipi_lanes;
    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_set_bus_info(xmedia_u32 dev, const xmedia_sensor_commbus *sns_bus_info)
{
    sensor_context *sc202cs_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(sns_bus_info);
    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    if (sns_bus_info->type == XMEDIA_SENSOR_BUS_TYPE_I2C) {
        sc202cs_ctx->bus_info.i2c_dev = sns_bus_info->i2c_dev;
    } else if (sns_bus_info->type == XMEDIA_SENSOR_BUS_TYPE_SPI) {
        sc202cs_ctx->bus_info.spi_info.spi_dev = sns_bus_info->spi_info.spi_dev;
        sc202cs_ctx->bus_info.spi_info.spi_cs  = sns_bus_info->spi_info.spi_cs;
    } else {
        SENSOR_TRACE(MODULE_DBG_ERR,
                     "Not support [%d], the value of bus type is {%d-i2c, %d-spi}, please check input type!\n",
                     sns_bus_info->type, XMEDIA_SENSOR_BUS_TYPE_I2C, XMEDIA_SENSOR_BUS_TYPE_SPI);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return XMEDIA_SUCCESS;
}

// one i2c dev shared by multiple sensors
static xmedia_s32 sc202cs_set_dev_addr(xmedia_u32 dev, xmedia_u32 slave_addr)
{
    xmedia_s32      ret;
    sensor_context *sc202cs_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    sc202cs_ctx->i2c_addr = slave_addr;
    ret = sc202cs_set_slave_addr(dev, slave_addr);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_get_dev_addr(xmedia_u32 dev, xmedia_u32 *slave_addr)
{
    sensor_context *sc202cs_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(slave_addr);
    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    *slave_addr = sc202cs_ctx->i2c_addr;
    return XMEDIA_SUCCESS;
}


static xmedia_s32 sc202cs_init(xmedia_u32 dev, xmedia_sensor_init_mode init_mode)
{
    xmedia_s32      ret;
    sensor_context *sc202cs_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    sc202cs_ctx->init_mode = init_mode;

    ret = sc202cs_i2c_init(dev, sc202cs_ctx->bus_info.i2c_dev, sc202cs_ctx->i2c_addr);
    SENSOR_CHECK_RET_RETURN(ret);

    sc202cs_ctx->init = XMEDIA_TRUE;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_exit(xmedia_u32 dev)
{
    xmedia_s32      ret;
    sensor_context *sc202cs_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    ret = sc202cs_i2c_exit(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    sc202cs_ctx->init = XMEDIA_FALSE;
    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_mirror(xmedia_u32 dev, xmedia_bool mirror_en)
{
    xmedia_s32      ret;
    sensor_context *sc202cs_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    sc202cs_ctx->mirror_en = mirror_en;
    ret = sc202cs_set_mirror_flip(dev, mirror_en, sc202cs_ctx->flip_en);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_flip(xmedia_u32 dev, xmedia_bool flip_en)
{
    xmedia_s32      ret;
    sensor_context *sc202cs_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    sc202cs_ctx->flip_en = flip_en;
    ret = sc202cs_set_mirror_flip(dev, sc202cs_ctx->mirror_en, flip_en);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_set_image_mode(sensor_context *sc202cs_ctx, xmedia_u8 *image_mode,
                                        const xmedia_sensor_attr *sns_attr)
{
    SENSOR_CHECK_PTR_RETURN(image_mode);

    if (sc202cs_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_NONE) {
        if (SC202CS_RES_IS_1200(sns_attr->width, sns_attr->height)) {
            *image_mode         = SC202CS_2M_1600X1200_10BIT_LINEAR_MODE;
            sc202cs_ctx->fl_std = SC202CS_VMAX_2M_1200_LINEAR;
        } else {
            SC202CS_ERR_MODE_PRINT(sns_attr);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
        }
    } else {
        SC202CS_ERR_MODE_PRINT(sns_attr);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    sc202cs_ctx->size.width  = sns_attr->width;
    sc202cs_ctx->size.height = sns_attr->height;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_set_wdr_mode(xmedia_u32 dev, xmedia_u8 wdr_mode)
{
    sensor_context *sc202cs_ctx = XMEDIA_NULL;

    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    switch (wdr_mode) {
        case XMEDIA_VIDEO_WDR_MODE_NONE:
            sc202cs_ctx->wdr_mode = XMEDIA_VIDEO_WDR_MODE_NONE;
            SENSOR_PRINT("linear mode\n");
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "NOT support this mode!\n");
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    memset(sc202cs_ctx->wdr_int_time, 0, sizeof(sc202cs_ctx->wdr_int_time));

    return XMEDIA_SUCCESS;
}

static xmedia_void sc202cs_init_common_reg_info(sensor_context *sc202cs_ctx)
{
    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_EXP_H].delay_frame_num = 0;
    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_EXP_H].reg_addr        = SC202CS_REG_ADDR_EXP_H;
    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_EXP_M].delay_frame_num = 0;
    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_EXP_M].reg_addr        = SC202CS_REG_ADDR_EXP_M;
    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_EXP_L].delay_frame_num = 0;
    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_EXP_L].reg_addr        = SC202CS_REG_ADDR_EXP_L;

    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_AGAIN_H].delay_frame_num = 0;
    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_AGAIN_H].reg_addr        = SC202CS_REG_ADDR_AGAIN_H;
    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_AGAIN_L].delay_frame_num = 0;
    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_AGAIN_L].reg_addr        = SC202CS_REG_ADDR_AGAIN_L;

    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_DGAIN_H].delay_frame_num = 0;
    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_DGAIN_H].reg_addr        = SC202CS_REG_ADDR_DGAIN_H;
    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_DGAIN_L].delay_frame_num = 0;
    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_DGAIN_L].reg_addr        = SC202CS_REG_ADDR_DGAIN_L;

    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_VMAX_H].delay_frame_num = 0;
    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_VMAX_H].reg_addr        = SC202CS_REG_ADDR_VMAX_H;
    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_VMAX_L].delay_frame_num = 0;
    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_VMAX_L].reg_addr        = SC202CS_REG_ADDR_VMAX_L;

    return;
}

static xmedia_s32 sc202cs_init_reg_info(xmedia_u32 dev)
{
    xmedia_u32      i;
    sensor_context *sc202cs_ctx = XMEDIA_NULL;

    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].com_bus.i2c_dev        = sc202cs_ctx->bus_info.i2c_dev;
    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].cfg_to_valid_delay_max = 2; // maximum delay valid frames
    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].reg_num                = SC202CS_REG_MAX_NUM;

    for (i = 0; i < sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].reg_num; i++) {
        sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].update        = XMEDIA_TRUE;
        sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].dev_addr      = sc202cs_ctx->i2c_addr;
        sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].addr_byte_num = SC202CS_ADDR_BYTE;
        sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].data_byte_num = SC202CS_DATA_BYTE;
    }

    // init general register - The registers should init both in linear and 2to1 wdr mode
    sc202cs_init_common_reg_info(sc202cs_ctx);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_set_attr(xmedia_u32 dev, const xmedia_sensor_attr *sns_attr)
{
    xmedia_s32      ret;
    sensor_context *sc202cs_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(sns_attr);
    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    // Set wdr mode
    ret = sc202cs_set_wdr_mode(dev, sns_attr->wdr_mode);
    SENSOR_CHECK_RET_RETURN(ret);

    // Set image mode
    ret = sc202cs_set_image_mode(sc202cs_ctx, &sc202cs_ctx->img_mode, sns_attr);
    SENSOR_CHECK_RET_RETURN(ret);

    sc202cs_ctx->fl[SENSOR_CUR_FRAME] = sc202cs_ctx->fl_std;
    sc202cs_ctx->fl[SENSOR_PRE_FRAME] = sc202cs_ctx->fl[SENSOR_CUR_FRAME];

    ret = sc202cs_init_reg_info(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_get_isp_default(xmedia_u32 dev, xmedia_sensor_isp_default *isp_default)
{
    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(isp_default);

    memset(isp_default, 0, sizeof(xmedia_sensor_isp_default));
#ifdef SC202CS_ISP_DEFAULT_SUPPORT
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
    SENSOR_TRACE(MODULE_DBG_WARN, "Not support isp getting default param from sc202cs!\n ");
    return XMEDIA_ERRCODE_NOT_SUPPORT;
#endif
}

static xmedia_s32 sc202cs_get_isp_black_level(xmedia_u32 dev, xmedia_sensor_black_level *black_level)
{
    sensor_context *sc202cs_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(black_level);
    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    // Don't need to update black level when iso change
    black_level->update = XMEDIA_FALSE;

    if (sc202cs_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_NONE) {
        black_level->black_level[XMEDIA_SENSOR_BAYER_CHN_R]  = 0x104;
        black_level->black_level[XMEDIA_SENSOR_BAYER_CHN_GR] = 0x104;
        black_level->black_level[XMEDIA_SENSOR_BAYER_CHN_GB] = 0x104;
        black_level->black_level[XMEDIA_SENSOR_BAYER_CHN_B]  = 0x104;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_get_bayer_pattern(xmedia_u32 dev, xmedia_video_bayer_format *bayer_pattern)
{
    xmedia_u8                      i;
    xmedia_sensor_mirror_flip_type type;
    sensor_context                *sc202cs_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(bayer_pattern);
    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    if (sc202cs_ctx->mirror_en && sc202cs_ctx->flip_en) {
        type = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_MIRROR_FLIP;
    } else if (sc202cs_ctx->mirror_en && (!sc202cs_ctx->flip_en)) {
        type = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_MIRROR;
    } else if ((!sc202cs_ctx->mirror_en) && sc202cs_ctx->flip_en) {
        type = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_FLIP;
    } else {
        type = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_NORMAL;
    }

    for (i = 0; i < SC202CS_SPECS_MAX_NUM; i++) {
        if (g_sc202cs_property[i].width == sc202cs_ctx->size.width &&
            g_sc202cs_property[i].height == sc202cs_ctx->size.height &&
            g_sc202cs_property[i].wdr_mode == sc202cs_ctx->wdr_mode) {
            *bayer_pattern = g_sc202cs_property[i].bayer_format[type];
            break;
        }
    }

    if (i >= SC202CS_SPECS_MAX_NUM) {
        *bayer_pattern = XMEDIA_VIDEO_BAYER_MAX;
        SENSOR_TRACE(MODULE_DBG_ERR, "ERR! Get bayer pattern failed!\n");
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_get_capability(xmedia_sensor_capability *capability)
{
    SENSOR_CHECK_PTR_RETURN(capability);

    memcpy(capability, &g_sc202cs_capability, sizeof(xmedia_sensor_capability));

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_get_trig_attr(xmedia_sensor_trig_attr *trig_attr)
{
    SENSOR_CHECK_PTR_RETURN(trig_attr);
    memcpy(trig_attr, &g_sc202cs_trig_attr, sizeof(xmedia_sensor_trig_attr));
    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_set_ae_wdr_attr(xmedia_u32 dev, xmedia_isp_ae_wdr_mode ae_wdr_mode)
{
    sensor_context *sc202cs_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    if (ae_wdr_mode >= XMEDIA_ISP_AE_WDR_MODE_MAX) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Not supported AE wdr mode!\n");
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    sc202cs_ctx->ae_wdr_mode = ae_wdr_mode;

    return XMEDIA_SUCCESS;
}

// 用户期望第一帧生效的参数，且AE/AWB头几帧计算的基础
static xmedia_s32 sc202cs_set_init_param(xmedia_u32 dev, const xmedia_sensor_init_param *init_param)
{
    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(init_param);

    g_sc202cs_exposure[dev]      = init_param->exposure;
    g_sc202cs_sample_r_gain[dev] = init_param->sample_rgain;
    g_sc202cs_sample_b_gain[dev] = init_param->sample_bgain;

    g_sc202cs_wb_gain[dev][SENSOR_AWB_CHN_GIAN_R] = init_param->wb_rgain;
    g_sc202cs_wb_gain[dev][SENSOR_AWB_CHN_GIAN_G] = init_param->wb_ggain;
    g_sc202cs_wb_gain[dev][SENSOR_AWB_CHN_GIAN_B] = init_param->wb_bgain;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_get_ae_common_default(xmedia_u32 dev, sensor_context *sns_ctx,
                                               xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    ae_sns_dft->full_lines_std = sns_ctx->fl_std;
    ae_sns_dft->flicker_freq   = 50 * 256;
    ae_sns_dft->full_lines_max = SC202CS_FULL_LINES_MAX;

    ae_sns_dft->again_accu.accu_type = XMEDIA_ISP_AE_ACCURACY_TYPE_LINEAR;
    ae_sns_dft->again_accu.accuracy  = 0.0078125;

    ae_sns_dft->dgain_accu.accu_type = XMEDIA_ISP_AE_ACCURACY_TYPE_LINEAR;
    ae_sns_dft->dgain_accu.accuracy  = 0.0078125;

    ae_sns_dft->ispdgain_shift      = 8;
    ae_sns_dft->min_ispdgain_target = 1 << ae_sns_dft->ispdgain_shift;
    ae_sns_dft->max_ispdgain_target = 4 << ae_sns_dft->ispdgain_shift;
    ae_sns_dft->ispdgain_sep_thd    = 32 << ae_sns_dft->ispdgain_shift;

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

static xmedia_void sc202cs_get_ae_linear_default(xmedia_u32 dev, sensor_context *sns_ctx,
                                                xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    ae_sns_dft->int_time_accu.accu_type = XMEDIA_ISP_AE_ACCURACY_TYPE_LINEAR;
    ae_sns_dft->int_time_accu.accuracy  = 1;
    ae_sns_dft->int_time_accu.offset    = 0;

    ae_sns_dft->max_again        = 2048;
    ae_sns_dft->min_again        = 0x80;
    ae_sns_dft->max_again_target = ae_sns_dft->max_again;
    ae_sns_dft->min_again_target = ae_sns_dft->min_again;

    ae_sns_dft->max_dgain        = 508;
    ae_sns_dft->min_dgain        = 0x80;
    ae_sns_dft->max_dgain_target = ae_sns_dft->max_dgain;
    ae_sns_dft->min_dgain_target = ae_sns_dft->min_dgain;

    ae_sns_dft->ae_compensation = 0x40;
    ae_sns_dft->ae_exp_mode     = XMEDIA_ISP_AE_STRATEGY_EXP_HIGHLIGHT_PRIOR;

    ae_sns_dft->init_exposure = g_sc202cs_exposure[dev] ? g_sc202cs_exposure[dev] : 148859;

    ae_sns_dft->max_int_time        = sns_ctx->fl_std - SC202CS_EXP_OFFSET_LINEAR;
    ae_sns_dft->min_int_time        = 1;
    ae_sns_dft->max_int_time_target = 65535;
    ae_sns_dft->min_int_time_target = 1;

    return;
}

static xmedia_s32 sc202cs_get_ae_default(xmedia_u32 dev, xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    xmedia_s32      ret;
    sensor_context *sc202cs_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(ae_sns_dft);
    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    memset(&ae_sns_dft->ae_route_attr, 0, sizeof(xmedia_isp_ae_route));

    ret = sc202cs_get_ae_common_default(dev, sc202cs_ctx, ae_sns_dft);
    SENSOR_CHECK_RET_RETURN(ret);

    switch (sc202cs_ctx->wdr_mode) {
        case XMEDIA_VIDEO_WDR_MODE_NONE:
            sc202cs_get_ae_linear_default(dev, sc202cs_ctx, ae_sns_dft);
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "No support %d ! \n", sc202cs_ctx->wdr_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_update_inttime(xmedia_u32 dev, xmedia_u32 int_time)
{
    sensor_context *sc202cs_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_EXP_H].data = (int_time & 0x30000) >> 16;
    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_EXP_M].data = SENSOR_MIDDLE_8BITS(int_time);
    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_EXP_L].data = SENSOR_LOWER_4BITS(int_time);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_calc_again(xmedia_u32 dev, xmedia_u32 *again_lin, xmedia_u32 *again_db)
{
//    xmedia_s32       i;
//    static xmedia_u8 againmax = SC202CS_AGAIN_INDEX_MAX - 1;
//
//    SENSOR_CHECK_DEV_RETURN(dev);
//    SENSOR_CHECK_PTR_RETURN(again_lin);
//    SENSOR_CHECK_PTR_RETURN(again_db);
//
//    if (*again_lin >= g_sc202cs_again_table[againmax]) {
//        *again_db = againmax;
//    } else {
//        for (i = 1; i < SC202CS_AGAIN_INDEX_MAX - 1; i++) {
//            if (*again_lin < g_sc202cs_again_table[i]) {
//                *again_db = i - 1;
//                break;
//            }
//        }
//    }
//
//    *again_lin = g_sc202cs_again_table[*again_db];

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_calc_dgain(xmedia_u32 dev, xmedia_u32 *dgain_lin, xmedia_u32 *dgain_db)
{
//    SENSOR_CHECK_DEV_RETURN(dev);
//    SENSOR_CHECK_PTR_RETURN(dgain_lin);
//    SENSOR_CHECK_PTR_RETURN(dgain_db);
//
//    *dgain_db = *dgain_lin / 1024;
//    if (*dgain_db == 3) {
//        *dgain_db = 2;
//    } else if (*dgain_db >= 4 && *dgain_db < 8) {
//        *dgain_db = 4;
//    } else if (*dgain_db >= 8) {
//        *dgain_db = 8;
//    }
//
//    *dgain_lin = *dgain_db * 1024;

    return XMEDIA_SUCCESS;
}

static xmedia_u16 dgain_mapping_realgain_to_sensor_gain(xmedia_float gain_real)
{
    xmedia_u16 sensor_gain;
    xmedia_u32 dgain       = gain_real * 128;
    xmedia_u8 dcoarse_gain = 0;
    xmedia_u8 dfine_gain   = 0;
    xmedia_u8 reg_0x3e06   = 0;

    for(dcoarse_gain = 1; dcoarse_gain <= 16; dcoarse_gain = dcoarse_gain * 2) {
        if(dgain < (128 * 2 * dcoarse_gain)) {
            break;
        }
    }

    dfine_gain = dgain / dcoarse_gain;

    for ( ; dcoarse_gain >= 2; dcoarse_gain = dcoarse_gain / 2) {
        reg_0x3e06 = (reg_0x3e06 << 1) | 0x01;
    }
    sensor_gain = ((xmedia_u16)reg_0x3e06) << 8;
    sensor_gain += dfine_gain;

    return sensor_gain;
}

static xmedia_s32 sc202cs_update_gains(xmedia_u32 dev, xmedia_u32 again, xmedia_u32 dgain)
{
    sensor_context *sc202cs_ctx = XMEDIA_NULL;
    xmedia_float f_dgain;
    xmedia_u8    again_index;
    xmedia_u16   again1,dgain1;

    SENSOR_CHECK_DEV_RETURN(dev);
    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    for(again_index = 8; again_index >= 0 ;again_index -= 2) {
        if(again >= sc202cs_again_real_cal[again_index])
        break;
    }
    again1  = sc202cs_again_reg_table[again_index + 1];
    f_dgain = (again / sc202cs_again_real_cal[again_index] ) * dgain / 128.0;

    dgain1  = dgain_mapping_realgain_to_sensor_gain(f_dgain);

    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_DGAIN_H].data = SENSOR_HIGH_8BITS(dgain1);
    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_DGAIN_L].data = SENSOR_LOW_8BITS (dgain1);
    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_AGAIN_H].data = 0X1F;
    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_AGAIN_L].data = SENSOR_LOW_8BITS (again1);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_get_awb_default(xmedia_u32 dev, xmedia_isp_awb_sensor_default *awb_sns_dft)
{
    sensor_context *sc202cs_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(awb_sns_dft);
    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    memset(awb_sns_dft, 0, sizeof(xmedia_isp_awb_sensor_default));
    awb_sns_dft->wb_ref_temp = SC202CS_CALIBRATE_STATIC_TEMP;

    awb_sns_dft->gain_offset[XMEDIA_SENSOR_BAYER_CHN_R]  = SC202CS_CALIBRATE_STATIC_WB_R_GAIN;
    awb_sns_dft->gain_offset[XMEDIA_SENSOR_BAYER_CHN_GR] = SC202CS_CALIBRATE_STATIC_WB_GR_GAIN;
    awb_sns_dft->gain_offset[XMEDIA_SENSOR_BAYER_CHN_GB] = SC202CS_CALIBRATE_STATIC_WB_GB_GAIN;
    awb_sns_dft->gain_offset[XMEDIA_SENSOR_BAYER_CHN_B]  = SC202CS_CALIBRATE_STATIC_WB_B_GAIN;

    // 0 ~ 5: point index on the awb curve param
    awb_sns_dft->wb_para[0] = SC202CS_CALIBRATE_AWB_P1;
    awb_sns_dft->wb_para[1] = SC202CS_CALIBRATE_AWB_P2;
    awb_sns_dft->wb_para[2] = SC202CS_CALIBRATE_AWB_Q1;
    awb_sns_dft->wb_para[3] = SC202CS_CALIBRATE_AWB_A1;
    awb_sns_dft->wb_para[4] = SC202CS_CALIBRATE_AWB_B1;
    awb_sns_dft->wb_para[5] = SC202CS_CALIBRATE_AWB_C1;

    awb_sns_dft->golden_rgain = SC202CS_GOLDEN_RGAIN;
    awb_sns_dft->golden_bgain = SC202CS_GOLDEN_BGAIN;
    awb_sns_dft->awb_runinterval = 2;
    switch (sc202cs_ctx->wdr_mode) {
        case XMEDIA_VIDEO_WDR_MODE_NONE:
            memcpy(&awb_sns_dft->ccm, &g_sc202cs_awb_ccm, sizeof(xmedia_isp_awb_ccm));
            memcpy(&awb_sns_dft->agc_tbl, &g_sc202cs_awb_agc_table, sizeof(xmedia_isp_awb_agc_table));
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "No support %d ! \n", sc202cs_ctx->wdr_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    awb_sns_dft->init_rgain   = g_sc202cs_wb_gain[dev][SENSOR_AWB_CHN_GIAN_R];
    awb_sns_dft->init_ggain   = g_sc202cs_wb_gain[dev][SENSOR_AWB_CHN_GIAN_G];
    awb_sns_dft->init_bgain   = g_sc202cs_wb_gain[dev][SENSOR_AWB_CHN_GIAN_B];
    awb_sns_dft->sample_rgain = g_sc202cs_sample_r_gain[dev];
    awb_sns_dft->sample_bgain = g_sc202cs_sample_b_gain[dev];

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_standby(xmedia_u32 dev)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    SENSOR_CHECK_DEV_RETURN(dev);
    ret = sc202cs_write_reg(dev, SC202CS_REG_ADDR_STANDBY, 0x00);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_resume(xmedia_u32 dev)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    SENSOR_CHECK_DEV_RETURN(dev);
    ret = sc202cs_write_reg(dev, SC202CS_REG_ADDR_STANDBY, 0x01);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_config_init_param(xmedia_u32 dev)
{
    xmedia_u32      i;
    sensor_context *sc202cs_ctx  = XMEDIA_NULL;
    xmedia_s32      ret          = XMEDIA_SUCCESS;
    xmedia_u32      reg_data_sum = 0;

    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    // exceptional process for AE unregister
    for (i = 0; i < sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].reg_num; i++) {
        reg_data_sum += sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].data;
    }

    if (reg_data_sum == 0) {
        return XMEDIA_SUCCESS;
    }

    for (i = 0; i < sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].reg_num; i++) {
        ret |= sc202cs_write_reg(dev, sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].reg_addr,
                                sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].data);
    }

    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d] config init param failed!\n", dev);
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_start(xmedia_u32 dev)
{
    xmedia_s32      ret;
    sensor_context *sc202cs_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    if (sc202cs_ctx->init_mode == XMEDIA_SENSOR_INIT_MODE_NORMAL) {
        ret = sc202cs_init_image(dev, sc202cs_ctx->img_mode, sc202cs_ctx->work_mode);
        SENSOR_CHECK_RET_RETURN(ret);
    }

    ret = sc202cs_config_init_param(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = sc202cs_set_mirror_flip(dev, sc202cs_ctx->mirror_en, sc202cs_ctx->flip_en);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_stop(xmedia_u32 dev)
{
    xmedia_s32 ret;

    SENSOR_CHECK_DEV_RETURN(dev);
    ret = sc202cs_standby(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_search_dev(xmedia_u32 pipe, xmedia_u32 *dev)
{
    xmedia_u32 index;

    SENSOR_CHECK_PTR_RETURN(dev);

    for (index = 0; index < XMEDIA_SENSOR_DEV_MAX_NUM; index++) {
        if (g_sc202cs_dev_map[index] == SENSOR_DEV_INVALID) {
            g_sc202cs_dev_map[index] = pipe;
            *dev                     = index;
            return XMEDIA_SUCCESS;
        }
    }

    SENSOR_TRACE(MODULE_DBG_ERR, "all sensor dev are registered!\n");
    return XMEDIA_ERRCODE_BINDED;
}

static xmedia_s32 sc202cs_match_dev(xmedia_u32 pipe, xmedia_u32 *dev)
{
    xmedia_u32 index;

    SENSOR_CHECK_PTR_RETURN(dev);

    for (index = 0; index < XMEDIA_SENSOR_DEV_MAX_NUM; index++) {
        if (g_sc202cs_dev_map[index] == pipe) {
            *dev = index;
            return XMEDIA_SUCCESS;
        }
    }

    SENSOR_TRACE(MODULE_DBG_ERR, "There is no sensor dev to match pipe[%d]!\n", pipe);
    return XMEDIA_ERRCODE_NOT_BIND;
}

static xmedia_s32 sc202cs_get_min_fps(xmedia_u8 img_mode, xmedia_float *min_fps)
{
    switch (img_mode) {
        case SC202CS_2M_1600X1200_10BIT_LINEAR_MODE:
            *min_fps = 1.5;
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support img mode: %d\n", img_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_get_vmax(xmedia_u8 img_mode, xmedia_u32 *vmax)
{
    switch (img_mode) {
        case SC202CS_2M_1600X1200_10BIT_LINEAR_MODE:
            *vmax = SC202CS_VMAX_2M_1200_LINEAR;
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support img mode: %d\n", img_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_get_max_fps(xmedia_u8 img_mode, xmedia_float *max_fps)
{
    switch (img_mode) {
        case SC202CS_2M_1600X1200_10BIT_LINEAR_MODE:
            *max_fps = 30.0;
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support img mode: %d\n", img_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_calc_fps(xmedia_float fps, sensor_context *sns_ctx, xmedia_u32 *full_lines)
{
    xmedia_s32   ret;
    xmedia_u32   vmax;
    xmedia_float max_fps, min_fps;

    ret = sc202cs_get_max_fps(sns_ctx->img_mode, &max_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = sc202cs_get_min_fps(sns_ctx->img_mode, &min_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = sc202cs_get_vmax(sns_ctx->img_mode, &vmax);
    SENSOR_CHECK_RET_RETURN(ret);

    if ((fps > max_fps) || (fps < min_fps)) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Not support Fps: %f, range of fps is (%f, %f]\n", fps, min_fps, max_fps);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    *full_lines = vmax * max_fps / SENSOR_DIV_0_TO_1_FLOAT(fps);
    *full_lines = SENSOR_MIN(*full_lines, SC202CS_FULL_LINES_MAX);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_get_reg_info(xmedia_u32 dev, xmedia_sensor_regs_info *sns_regs_info)
{
    xmedia_s32      i;
    sensor_context *sc202cs_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(sns_regs_info);
    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    for (i = 0; i < sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].reg_num; i++) {
        if (sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].data ==
            sc202cs_ctx->regs_info[SENSOR_PRE_FRAME].i2c_data[i].data) {
            sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].update = XMEDIA_FALSE;
        } else {
            sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].update = XMEDIA_TRUE;
        }
    }

    memcpy(sns_regs_info, &sc202cs_ctx->regs_info[SENSOR_CUR_FRAME], sizeof(xmedia_sensor_regs_info));
    memcpy(&sc202cs_ctx->regs_info[SENSOR_PRE_FRAME], &sc202cs_ctx->regs_info[SENSOR_CUR_FRAME],
           sizeof(xmedia_sensor_regs_info));

    sc202cs_ctx->fl[SENSOR_PRE_FRAME] = sc202cs_ctx->fl[SENSOR_CUR_FRAME];

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_set_fps(xmedia_u32 dev, xmedia_float fps, xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    xmedia_u32      full_lines;
    xmedia_s32      ret;
    sensor_context *sc202cs_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(ae_sns_dft);
    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    ret = sc202cs_calc_fps(fps, sc202cs_ctx, &full_lines);
    SENSOR_CHECK_RET_RETURN(ret);

    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_VMAX_H].data = SENSOR_HIGH_8BITS(full_lines);
    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_VMAX_L].data = SENSOR_LOW_8BITS(full_lines);

    sc202cs_ctx->fl[SENSOR_CUR_FRAME] = full_lines;
    sc202cs_ctx->fl_std               = sc202cs_ctx->fl[SENSOR_CUR_FRAME];
    sc202cs_ctx->fps                  = fps;

    ae_sns_dft->fps            = fps;
    ae_sns_dft->full_lines_std = sc202cs_ctx->fl_std;
    ae_sns_dft->full_lines     = sc202cs_ctx->fl_std;
    ae_sns_dft->max_int_time   = sc202cs_ctx->fl[SENSOR_CUR_FRAME] - SC202CS_EXP_OFFSET_LINEAR;

    SENSOR_PRINT("dev[%d]- sc202cs set fps: %f\n", dev, fps);
    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_get_min_fps_vmax(xmedia_u8 img_mode, xmedia_u32 *vmax)
{
    xmedia_float max_fps;
    xmedia_float min_fps;
    xmedia_u32   vmax_max_fps;
    xmedia_s32   ret;

    ret = sc202cs_get_max_fps(img_mode, &max_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = sc202cs_get_min_fps(img_mode, &min_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = sc202cs_get_vmax(img_mode, &vmax_max_fps);
    SENSOR_CHECK_RET_RETURN(ret);

    *vmax = (vmax_max_fps) * max_fps / min_fps;

    return XMEDIA_SUCCESS;
}

// line wdr模式下，根据AE期望曝光比，返回不同模式下长短帧的最大/最小曝光时间
static xmedia_s32 sc202cs_get_max_inttime(xmedia_u32 dev, xmedia_sensor_ae_inttime_attr *inttime_attr)
{
    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(inttime_attr);

    return XMEDIA_SUCCESS;
}

/*
 * 线性：full_lines, AE期望的曝光时间, VMAX = full_lines + EXP_OFFSET_LINEAR
 * 2TO1 WDR: full_lines, AE期望的长帧+短帧的曝光时间, VMAX = full_lines + EXP_OFFSET_WDR
 * 注意：2to1 wdr模式下，曝光比和ae wdr mode 由AE传入，调用本接口前，AE需先调用sc202cs_get_max_inttime
 */
static xmedia_s32 sc202cs_set_slow_framerate(xmedia_u32 dev, xmedia_u32 full_lines,
                                            xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    sensor_context *sc202cs_ctx = XMEDIA_NULL;
    xmedia_u32     vmax_min_fps;
    xmedia_s32     ret;
    xmedia_float   min_fps;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(ae_sns_dft);
    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    if (sc202cs_ctx->work_mode != XMEDIA_SENSOR_WORK_MODE_NORMAL) {
        SENSOR_TRACE(MODULE_DBG_ERR, "work mode[%d] param invalid!\n", sc202cs_ctx->work_mode);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    ret = sc202cs_get_min_fps_vmax(sc202cs_ctx->img_mode, &vmax_min_fps);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = sc202cs_get_min_fps(sc202cs_ctx->img_mode, &min_fps);
    SENSOR_CHECK_RET_RETURN(ret);

    full_lines                        = (full_lines > vmax_min_fps) ? vmax_min_fps : full_lines;
    sc202cs_ctx->fl[SENSOR_CUR_FRAME] = full_lines;
    sc202cs_ctx->fps                  = min_fps * vmax_min_fps / full_lines;

    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_VMAX_H].data = SENSOR_HIGH_8BITS(full_lines);
    sc202cs_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[SC202CS_REG_VMAX_L].data = SENSOR_LOW_8BITS(full_lines);

    ae_sns_dft->full_lines   = sc202cs_ctx->fl[SENSOR_CUR_FRAME];
    ae_sns_dft->max_int_time = sc202cs_ctx->fl[SENSOR_CUR_FRAME] - SC202CS_EXP_OFFSET_LINEAR;

    SENSOR_PRINT("dev[%d]- sc202cs set fps: %f\n", dev, sc202cs_ctx->fps);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_get_fps(xmedia_u32 dev, xmedia_float *fps, xmedia_float *min_fps, xmedia_float *max_fps)
{
    xmedia_s32 ret;
    sensor_context *sc202cs_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(fps);
    SENSOR_CHECK_PTR_RETURN(min_fps);
    SENSOR_CHECK_PTR_RETURN(max_fps);
    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    ret = sc202cs_get_min_fps(sc202cs_ctx->img_mode, min_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = sc202cs_get_max_fps(sc202cs_ctx->img_mode, max_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    *fps = sc202cs_ctx->fps;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sc202cs_init_register_func(xmedia_sensor_register_info *info)
{
    SENSOR_CHECK_PTR_RETURN(info);
    memcpy(info->sensor_name, SC202CS_NAME, sizeof(SC202CS_NAME));

    // Called by user
    info->isp_func.pfn_sensor_get_property     = sc202cs_get_property;
    info->isp_func.pfn_sensor_set_work_mode    = sc202cs_set_work_mode;
    info->isp_func.pfn_sensor_set_mipi_lanes   = sc202cs_set_mipi_lanes;
    info->isp_func.pfn_sensor_mirror           = sc202cs_mirror;
    info->isp_func.pfn_sensor_flip             = sc202cs_flip;
    info->isp_func.pfn_sensor_set_bus_info     = sc202cs_set_bus_info;
    info->isp_func.pfn_sensor_set_dev_addr     = sc202cs_set_dev_addr;
    info->isp_func.pfn_sensor_set_init_param   = sc202cs_set_init_param;
    info->isp_func.pfn_sensor_start            = sc202cs_start;
    info->isp_func.pfn_sensor_stop             = sc202cs_stop;
    info->isp_func.pfn_sensor_standby          = sc202cs_standby;
    info->isp_func.pfn_sensor_resume           = sc202cs_resume;
    info->isp_func.pfn_sensor_write_reg        = sc202cs_write_reg;
    info->isp_func.pfn_sensor_read_reg         = sc202cs_read_reg;
    info->isp_func.pfn_sensor_init             = sc202cs_init;
    info->isp_func.pfn_sensor_exit             = sc202cs_exit;
    info->isp_func.pfn_sensor_set_attr         = sc202cs_set_attr;

    // called by ISP
    info->isp_func.pfn_sensor_get_isp_default     = sc202cs_get_isp_default;
    info->isp_func.pfn_sensor_get_isp_black_level = sc202cs_get_isp_black_level;
    info->isp_func.pfn_sensor_get_reg_info        = sc202cs_get_reg_info;
    info->isp_func.pfn_sensor_get_bayer_pattern   = sc202cs_get_bayer_pattern;
    info->isp_func.pfn_sensor_get_capability      = sc202cs_get_capability;
    info->isp_func.pfn_sensor_get_dev_addr        = sc202cs_get_dev_addr;
    info->isp_func.pfn_sensor_get_fps             = sc202cs_get_fps;
    info->isp_func.pfn_sensor_get_trig_attr       = sc202cs_get_trig_attr;

    // AE
    info->ae_func.pfn_sensor_get_ae_default     = sc202cs_get_ae_default;
    info->ae_func.pfn_sensor_set_fps            = sc202cs_set_fps;
    info->ae_func.pfn_sensor_set_slow_framerate = sc202cs_set_slow_framerate;
    info->ae_func.pfn_sensor_get_max_inttime    = sc202cs_get_max_inttime;
    info->ae_func.pfn_sensor_update_inttime     = sc202cs_update_inttime;
    info->ae_func.pfn_sensor_calc_again         = sc202cs_calc_again;
    info->ae_func.pfn_sensor_calc_dgain         = sc202cs_calc_dgain;
    info->ae_func.pfn_sensor_update_gains       = sc202cs_update_gains;
    info->ae_func.pfn_sensor_set_ae_wdr_attr    = sc202cs_set_ae_wdr_attr;

    // AWB
    info->awb_func.pfn_sensor_get_awb_default = sc202cs_get_awb_default;

    return XMEDIA_SUCCESS;
}

xmedia_s32 sc202cs_register(xmedia_u32 pipe)
{
    xmedia_s32                  ret;
    xmedia_u32                  dev;
    xmedia_sensor_register_info info;

    SENSOR_CHECK_PIPE_RETURN(pipe);

    ret = sc202cs_search_dev(pipe, &dev);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = sc202cs_ctx_init(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    memset(&info, 0, sizeof(xmedia_sensor_register_info));
    info.dev_id = dev;
    ret         = sc202cs_init_register_func(&info);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = xmedia_isp_register_sensor(pipe, &info);
    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "SC202CS register failed! error code = %d.\n", ret);
        return ret;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 sc202cs_unregister(xmedia_u32 pipe)
{
    xmedia_s32      ret;
    xmedia_u32      dev;
    sensor_context *sc202cs_ctx = XMEDIA_NULL;

    SENSOR_CHECK_PIPE_RETURN(pipe);
    ret = sc202cs_match_dev(pipe, &dev);
    SENSOR_CHECK_RET_RETURN(ret);

    SC202CS_GET_CTX(dev, sc202cs_ctx);
    SENSOR_CHECK_PTR_RETURN(sc202cs_ctx);

    if (sc202cs_ctx->init == XMEDIA_TRUE) {
        SENSOR_PRINT("Operation not allowed, please EXIT at first!\n");
        return XMEDIA_ERRCODE_NOT_PERMITTED;
    }

    ret = xmedia_isp_unregister_sensor(pipe, dev);
    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "SC202CS unregister function failed!\n");
        return ret;
    }

    sc202cs_ctx_exit(dev);
    g_sc202cs_dev_map[dev] = SENSOR_DEV_INVALID;

    return XMEDIA_SUCCESS;
}
