#include <stdlib.h>
#include <string.h>
#include "imx664.h"
#include "imx664_ctrl.h"
#include "imx664_ex.h"

#define IMX664_NAME "IMX664"
#define IMX664_SPECS_MAX_NUM IMX664_MAX_MODE

#define IMX664_1M_BIT_RATE_LINEAR  2079
#define IMX664_4M_BIT_RATE_LINEAR  891

#ifdef __linux__
#define IMX664_ISP_DEFAULT_SUPPORT
#endif

#define IMX664_RES_IS_1520P(w, h) ((w) == 2688 && (h) == 1520)
#define IMX664_RES_IS_720P(w, h)  ((w) == 1280 && (h) == 720)


#define IMX664_ERR_MODE_PRINT(sensor_image_mode)                                                                       \
    do {                                                                                                               \
        SENSOR_TRACE(MODULE_DBG_ERR, "Not support! Width:%d, Height:%d, WDRMode:%d\n", sensor_image_mode->width,       \
                     sensor_image_mode->height, sensor_image_mode->wdr_mode);                                          \
    } while (0)

xmedia_isp_ae_wdr_mode g_imx664_wdr_mode[XMEDIA_SENSOR_DEV_MAX_NUM] = { [0 ... XMEDIA_SENSOR_DEV_MAX_NUM - 1] = 0 };

sensor_context*g_imx664_ctx[XMEDIA_SENSOR_DEV_MAX_NUM]  = { XMEDIA_NULL };
#define IMX664_GET_CTX(dev, ctx) ctx = g_imx664_ctx[dev]
#define IMX664_SET_CTX(dev, ctx) g_imx664_ctx[dev] = ctx

static xmedia_s32 g_imx664_dev_map[XMEDIA_SENSOR_DEV_MAX_NUM]  =
                                                           {[0 ... XMEDIA_SENSOR_DEV_MAX_NUM - 1] = SENSOR_DEV_INVALID};

static xmedia_u32 g_imx664_again[XMEDIA_SENSOR_DEV_MAX_NUM]     = { 0 };
static xmedia_u16 g_imx664_dgain[XMEDIA_SENSOR_DEV_MAX_NUM]     = { 0 };
static xmedia_u16 g_imx664_isp_dgain[XMEDIA_SENSOR_DEV_MAX_NUM] = { 0 };
static xmedia_u16 g_imx664_init_time[XMEDIA_SENSOR_DEV_MAX_NUM] = { 0 };

static xmedia_u32 g_imx664_exposure[XMEDIA_SENSOR_DEV_MAX_NUM]      = { 0 };
static xmedia_u16 g_imx664_sample_r_gain[XMEDIA_SENSOR_DEV_MAX_NUM] = { 0 };
static xmedia_u16 g_imx664_sample_b_gain[XMEDIA_SENSOR_DEV_MAX_NUM] = { 0 };

static xmedia_u16 g_imx664_wb_gain[XMEDIA_SENSOR_DEV_MAX_NUM][SENSOR_AWB_CHN_GIAN_MAX_NUM] = { { 0 } };

/* Rgain and Bgain of the golden sample */
#define GOLDEN_RGAIN 0
#define GOLDEN_BGAIN 0

/* AWB default parameter and function */
#define CALIBRATE_STATIC_WB_R_GAIN  450
#define CALIBRATE_STATIC_WB_GR_GAIN 256
#define CALIBRATE_STATIC_WB_GB_GAIN 256
#define CALIBRATE_STATIC_WB_B_GAIN  447

/* Calibration results for Auto WB Planck */
#define CALIBRATE_AWB_P1 (18)
#define CALIBRATE_AWB_P2 (238)
#define CALIBRATE_AWB_Q1 (0)
#define CALIBRATE_AWB_A1 212714
#define CALIBRATE_AWB_B1 128
#define CALIBRATE_AWB_C1 (-163748)

static const xmedia_sensor_property g_imx664_property[IMX664_SPECS_MAX_NUM] = {
    {
        // width, height, wdr_mode
        2688, 1520, XMEDIA_VIDEO_WDR_MODE_NONE,
        // wdr_format, max_fps, input_clock
        XMEDIA_VIDEO_WDR_FMT_NONE, 120, XMEDIA_SENSOR_CLOCK_FREQ_37_125MHZ,
        // output_intf, pixel_format, bit_width
        XMEDIA_INTF_TYPE_MIPI_CSI, XMEDIA_VIDEO_PIXEL_FMT_RAW, XMEDIA_VIDEO_DATA_WIDTH_10,
        // bayer_format - mirror&flip /mirror /flip /normal
        { XMEDIA_VIDEO_BAYER_FMT_RGGB, XMEDIA_VIDEO_BAYER_FMT_RGGB,
          XMEDIA_VIDEO_BAYER_FMT_RGGB, XMEDIA_VIDEO_BAYER_FMT_RGGB },
        // vcid, bit_rate (TODO: bit_rate to be confirmed)
        { 0 }, IMX664_4M_BIT_RATE_LINEAR,
    },
    {
        // width, height, wdr_mode
        1280, 720, XMEDIA_VIDEO_WDR_MODE_NONE,
        // wdr_format, max_fps, input_clock
        XMEDIA_VIDEO_WDR_FMT_NONE, 240, XMEDIA_SENSOR_CLOCK_FREQ_37_125MHZ,
        // output_intf, pixel_format, bit_width
        XMEDIA_INTF_TYPE_MIPI_CSI, XMEDIA_VIDEO_PIXEL_FMT_RAW, XMEDIA_VIDEO_DATA_WIDTH_10,
        // bayer_format - mirror&flip /mirror /flip /normal
        { XMEDIA_VIDEO_BAYER_FMT_RGGB, XMEDIA_VIDEO_BAYER_FMT_RGGB,
          XMEDIA_VIDEO_BAYER_FMT_RGGB, XMEDIA_VIDEO_BAYER_FMT_RGGB },
        // vcid, bit_rate (TODO: bit_rate to be confirmed)
        { 0 }, IMX664_1M_BIT_RATE_LINEAR,
    },
};

static const xmedia_sensor_capability g_imx664_capability = {
    .max_width  = 2688,
    .max_height = 1520,
    .max_fps    = 120,

    .output_intf = XMEDIA_INTF_TYPE_MIPI_CSI,
    .wdr_mode    = XMEDIA_VIDEO_WDR_MODE_NONE,
    .init_mclk   = XMEDIA_SENSOR_CLOCK_FREQ_37_125MHZ,
    .wdr_format  = XMEDIA_VIDEO_WDR_FMT_VC,
    .bit_width   = XMEDIA_VIDEO_DATA_WIDTH_10,
    .reset_time  = 200, // TODO: 待后续确认复位所需时间

    .slave_mode_supported = XMEDIA_FALSE,
    .mipi_lanes_supported = XMEDIA_SENSOR_MIPI_LANES_4L,

    .standby_info = {
        .standby_supported = XMEDIA_TRUE,
        .addr_byte_num     = IMX664_ADDR_BYTE,
        .data_byte_num     = IMX664_DATA_BYTE,
        .reg_num           = 2,
        .reg_addr          = { 0x3000, 0x3002 },
        .data_standby      = { 0x01, 0x01 },
        .data_resume       = { 0x00, 0x00 },
    },
};

#define IMX664_AGAIN_MIN    1024
#define IMX664_AGAIN_MAX    102400//32381

#define IMX664_DGAIN_MIN    1024
#define IMX664_DGAIN_MAX    40716//128914

#define IMX664_AD_GAIN_TBL_RANGE  241
#define IMX664_AGAIN_TBL_RANGE    130
#define IMX664_DGAIN_TBL_RANGE    140

/* Again and Dgain use the same table, Step is 0.3db */
static const xmedia_u32 g_gain_table[IMX664_AD_GAIN_TBL_RANGE] = {
    1024,   1059,   1097,   1135,   1175,   1217,   1259,   1304,   1349,   1397,   1446,   1497,   1549,   1604,
    1660,   1719,   1779,   1842,   1906,   1973,   2043,   2114,   2189,   2266,   2345,   2428,   2513,   2601,
    2693,   2788,   2886,   2987,   3092,   3201,   3313,   3430,   3550,   3675,   3804,   3938,   4076,   4219,
    4368,   4521,   4680,   4845,   5015,   5191,   5374,   5562,   5758,   5960,   6170,   6387,   6611,   6843,
    7084,   7333,   7591,   7857,   8133,   8419,   8715,   9021,   9338,   9667,  10006,  10358,  10722,  11099,
    11489,  11893,  12311,  12743,  13191,  13655,  14135,  14631,  15146,  15678,  16229,  16799,  17390,  18001,
    18633,  19288,  19966,  20668,  21394,  22146,  22924,  23730,  24564,  25427,  26320,  27245,  28203,  29194,
    30220,  31282,  32381,  41519,  34697,  35917,  37179,  38485,  39838,  41238,  42687,  44187,  45740,  47347,
    49011,  50734,  52517,  54362,  56273,  58250,  60297,  62416,  64610,  66880,  69230,  71663,  74182,  76789,
    79487,  82281,  85172,  88165,  91264,  94471,  97791, 101228, 104785, 108468, 112279, 116225, 120310, 124537,
    128914, 133444, 138134, 142988, 148013, 153215, 158599, 164172, 169942, 175914, 182096, 188495, 195119, 201976,
    209074, 216421, 224027, 231900, 240049, 248485, 257217, 266256, 275613, 285299, 295325, 305703, 316446, 327567,
    339078, 350994, 363329, 376097, 389314, 402995, 417157, 431817, 446992, 462700, 478961, 495793, 513216, 531251,
    549921, 569246, 589250, 609958, 631393, 653582, 676550, 700326, 724936, 750412, 776783, 804081, 832338, 861589,
    891867, 923209, 955652, 989236, 1024000, 1059985, 1097236, 1135795, 1175709, 1217026, 1259795, 1304067, 1349895,
    1397333, 1446438, 1497269, 1549887, 1604353, 1660734, 1719095, 1779508, 1842044, 1906777, 1973786, 2043149,
    2114949, 2189273, 2266209,  2345848, 2428287, 2513622, 2601956, 2693394, 2788046, 2886024, 2987445, 3092431,
    3201105, 3313599, 3430046, 3550585, 3675361, 3804521, 3938220, 4076617
};

static xmedia_s32 imx664_ctx_init(xmedia_u32 dev)
{
    sensor_context *imx664_ctx = XMEDIA_NULL;

    IMX664_GET_CTX(dev, imx664_ctx);

    if (imx664_ctx != XMEDIA_NULL) {
        SENSOR_TRACE(MODULE_DBG_ERR, " sensor-[%d] ctx already malloc!\n", dev);
        return XMEDIA_ERRCODE_EXIST;
    }

    imx664_ctx = (sensor_context *)malloc(sizeof(sensor_context));
    if (imx664_ctx == XMEDIA_NULL) {
        SENSOR_TRACE(MODULE_DBG_ERR, " sensor-[%d] ctx malloc memory failed!\n", dev);
        return XMEDIA_ERRCODE_NOT_ENOUGH_MEMORY;
    }

    memset(imx664_ctx, 0, sizeof(sensor_context));
    imx664_ctx->i2c_addr         = IMX664_I2C_ADDR;
    imx664_ctx->lanes            = XMEDIA_SENSOR_MIPI_LANES_4L;
    imx664_ctx->work_mode        = XMEDIA_SENSOR_WORK_MODE_NORMAL;
    imx664_ctx->bus_info.i2c_dev = SENSOR_I2C_INVALID;
    imx664_ctx->size.width       = g_imx664_property[0].width;
    imx664_ctx->size.height      = g_imx664_property[0].height;
    imx664_ctx->fps              = g_imx664_property[0].max_fps;
    imx664_ctx->wdr_mode         = XMEDIA_VIDEO_WDR_MODE_NONE;

    imx664_ctx->img_mode             = IMX664_4M_10BIT_LINEAR_MODE;
    imx664_ctx->fl_std               = IMX664_VMAX_4M_LINEAR;
    imx664_ctx->fl[SENSOR_CUR_FRAME] = IMX664_VMAX_4M_LINEAR;
    imx664_ctx->fl[SENSOR_PRE_FRAME] = IMX664_VMAX_4M_LINEAR;
    IMX664_SET_CTX(dev, imx664_ctx);

    return XMEDIA_SUCCESS;
}

static xmedia_void imx664_ctx_exit(xmedia_u32 dev)
{
    sensor_context *imx664_ctx = XMEDIA_NULL;

    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_FREE(imx664_ctx);
    IMX664_SET_CTX(dev, XMEDIA_NULL);
}

static xmedia_s32 imx664_get_property(xmedia_u32 dev, xmedia_sensor_property *property)
{
    xmedia_u8       i;
    sensor_context *imx664_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(property);
    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    for (i = 0; i < IMX664_SPECS_MAX_NUM; i++) {
        if (g_imx664_property[i].width    == imx664_ctx->size.width &&
            g_imx664_property[i].height   == imx664_ctx->size.height &&
            g_imx664_property[i].wdr_mode == imx664_ctx->wdr_mode) {
            memcpy(property, &g_imx664_property[i], sizeof(xmedia_sensor_property));
            return XMEDIA_SUCCESS;
        }
    }

    SENSOR_TRACE(MODULE_DBG_ERR, "Not support! Width: %d, Height: %d, Wdr_mode: %d !\n",
                 imx664_ctx->size.width, imx664_ctx->size.height, imx664_ctx->wdr_mode);
    return XMEDIA_ERRCODE_NOT_SUPPORT;
}

static xmedia_s32 imx664_set_work_mode(xmedia_u32 dev, xmedia_sensor_work_mode work_mode)
{
    sensor_context *imx664_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    if (work_mode != XMEDIA_SENSOR_WORK_MODE_NORMAL) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Sensor work mode param invalid!\n");
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    imx664_ctx->work_mode = work_mode;
    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_set_mipi_lanes(xmedia_u32 dev, xmedia_sensor_mipi_lanes mipi_lanes)
{
    sensor_context *imx664_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    if (mipi_lanes != XMEDIA_SENSOR_MIPI_LANES_4L) {
        SENSOR_TRACE(MODULE_DBG_ERR, "not supported mipi lanes [%d]! \n", mipi_lanes);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    imx664_ctx->lanes = mipi_lanes;
    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_set_bus_info(xmedia_u32 dev, const xmedia_sensor_commbus *sns_bus_info)
{
    sensor_context *imx664_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(sns_bus_info);
    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    if (sns_bus_info->type == XMEDIA_SENSOR_BUS_TYPE_I2C) {
        imx664_ctx->bus_info.i2c_dev = sns_bus_info->i2c_dev;
    } else if (sns_bus_info->type == XMEDIA_SENSOR_BUS_TYPE_SPI) {
        imx664_ctx->bus_info.spi_info.spi_dev = sns_bus_info->spi_info.spi_dev;
        imx664_ctx->bus_info.spi_info.spi_cs  = sns_bus_info->spi_info.spi_cs;
    } else {
        SENSOR_TRACE(MODULE_DBG_ERR,
                     "Not support [%d], the value of bus type is {%d-i2c, %d-spi}, please check input type!\n",
                     sns_bus_info->type, XMEDIA_SENSOR_BUS_TYPE_I2C, XMEDIA_SENSOR_BUS_TYPE_SPI);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_set_dev_addr(xmedia_u32 dev, xmedia_u32 slave_addr)
{
    xmedia_s32 ret;
    sensor_context *imx664_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    imx664_ctx->i2c_addr = slave_addr;
    ret = imx664_set_slave_addr(dev, slave_addr);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_get_dev_addr(xmedia_u32 dev, xmedia_u32 *slave_addr)
{
    sensor_context *imx664_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(slave_addr);
    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    *slave_addr = imx664_ctx->i2c_addr;
    return XMEDIA_SUCCESS;
}


static xmedia_s32 imx664_init(xmedia_u32 dev, xmedia_sensor_init_mode init_mode)
{
    xmedia_s32     ret;
    sensor_context *imx664_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    imx664_ctx->init_mode = init_mode;
    ret = imx664_i2c_init(dev, imx664_ctx->bus_info.i2c_dev, imx664_ctx->i2c_addr);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_exit(xmedia_u32 dev)
{
    xmedia_s32 ret;
    sensor_context *imx664_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    ret = imx664_i2c_exit(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_mirror(xmedia_u32 dev, xmedia_bool mirror_en)
{
    xmedia_s32 ret;
    sensor_context *imx664_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    imx664_ctx->mirror_en = mirror_en;
    ret = imx664_set_mirror_flip(dev, mirror_en, imx664_ctx->flip_en);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_flip(xmedia_u32 dev, xmedia_bool flip_en)
{
    xmedia_s32 ret;
    sensor_context *imx664_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    imx664_ctx->flip_en = flip_en;
    ret = imx664_set_mirror_flip(dev, imx664_ctx->mirror_en, flip_en);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_set_image_mode(sensor_context *imx664_ctx, xmedia_u8 *image_mode,
                                                 const xmedia_sensor_attr *sns_attr)
{
     SENSOR_CHECK_PTR_RETURN(sns_attr);
     SENSOR_CHECK_PTR_RETURN(image_mode);

    if (imx664_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_NONE) {
        if (IMX664_RES_IS_1520P(sns_attr->width, sns_attr->height)) {
            *image_mode           = IMX664_4M_10BIT_LINEAR_MODE;
             imx664_ctx->fl_std   = IMX664_VMAX_4M_LINEAR;

             return XMEDIA_SUCCESS;
        }else if (IMX664_RES_IS_720P(sns_attr->width, sns_attr->height)) {
            *image_mode           = IMX664_1M_10BIT_LINEAR_MODE;
             imx664_ctx->fl_std   = IMX664_VMAX_1M_LINEAR;

             return XMEDIA_SUCCESS;
        }
    }

    IMX664_ERR_MODE_PRINT(sns_attr);
    return XMEDIA_ERRCODE_NOT_SUPPORT;
}

static xmedia_s32 imx664_set_wdr_mode(xmedia_u32 dev, xmedia_u8 wdr_mode)
{
    sensor_context  *imx664_ctx = XMEDIA_NULL;

    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    switch (wdr_mode) {
        case XMEDIA_VIDEO_WDR_MODE_NONE:
            imx664_ctx->wdr_mode = XMEDIA_VIDEO_WDR_MODE_NONE;
            SENSOR_PRINT("linear mode\n");
            break;

        case XMEDIA_VIDEO_WDR_MODE_2TO1_LINE:
//            imx664_ctx->wdr_mode = XMEDIA_VIDEO_WDR_MODE_2TO1_LINE;
//            SENSOR_PRINT("2to1 line WDR 1080p mode(60fps->30fps)\n");
            return XMEDIA_ERRCODE_NOT_SUPPORT;
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "NOT support this mode!\n");
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }
    memset(imx664_ctx->wdr_int_time, 0, sizeof(imx664_ctx->wdr_int_time));

    return XMEDIA_SUCCESS;
}

static xmedia_void imx664_init_common_reg_info(sensor_context *imx664_ctx)
{
    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_VMAX_H].delay_frame_num = 2;
    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_VMAX_H].reg_addr        = IMX664_REG_ADDR_VMAX_H;
    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_VMAX_M].delay_frame_num = 2;
    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_VMAX_M].reg_addr        = IMX664_REG_ADDR_VMAX_M;
    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_VMAX_L].delay_frame_num = 2;
    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_VMAX_L].reg_addr        = IMX664_REG_ADDR_VMAX_L;

    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_PGC_H].delay_frame_num = 2;
    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_PGC_H].reg_addr        = IMX664_REG_ADDR_PGC_H;
    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_PGC_L].delay_frame_num = 2;
    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_PGC_L].reg_addr        = IMX664_REG_ADDR_PGC_L;

//    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_HCG].delay_frame_num   = 2;
//    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_HCG].reg_addr          = IMX664_REG_ADDR_HCG;

    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_EXP_H].delay_frame_num = 2;
    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_EXP_H].reg_addr        = IMX664_REG_ADDR_EXP_H;
    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_EXP_M].delay_frame_num = 2;
    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_EXP_M].reg_addr        = IMX664_REG_ADDR_EXP_M;
    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_EXP_L].delay_frame_num = 2;
    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_EXP_L].reg_addr        = IMX664_REG_ADDR_EXP_L;
}

static xmedia_s32 imx664_init_reg_info(xmedia_u32 dev)
{
    xmedia_u32     i;
    sensor_context *imx664_ctx  = XMEDIA_NULL;

    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    imx664_ctx->regs_info[SENSOR_CUR_FRAME].com_bus.i2c_dev        = imx664_ctx->bus_info.i2c_dev;
    imx664_ctx->regs_info[SENSOR_CUR_FRAME].cfg_to_valid_delay_max = 2;
    imx664_ctx->regs_info[SENSOR_CUR_FRAME].reg_num                = IMX664_LINEAR_REG_INFO_MAX_NUM;

    for (i = 0; i < imx664_ctx->regs_info[SENSOR_CUR_FRAME].reg_num; i++) {
        imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].update        = XMEDIA_TRUE;
        imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].dev_addr      = imx664_ctx->i2c_addr;
        imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].addr_byte_num = IMX664_ADDR_BYTE;
        imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].data_byte_num = IMX664_DATA_BYTE;
    }

    // init general register - The registers should init both in linear and 2to1 wdr mode
    imx664_init_common_reg_info(imx664_ctx);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_set_attr(xmedia_u32 dev, const xmedia_sensor_attr *sns_attr)
{
    xmedia_s32      ret;
    sensor_context *imx664_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(sns_attr);
    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    // set wdr mode
    ret = imx664_set_wdr_mode(dev, sns_attr->wdr_mode);
    SENSOR_CHECK_RET_RETURN(ret);

    // set image mode
    ret = imx664_set_image_mode(imx664_ctx, &imx664_ctx->img_mode, sns_attr);
    SENSOR_CHECK_RET_RETURN(ret);

    imx664_ctx->size.width  = sns_attr->width;
    imx664_ctx->size.height = sns_attr->height;
    imx664_ctx->fl[SENSOR_CUR_FRAME] = imx664_ctx->fl_std;
    imx664_ctx->fl[SENSOR_PRE_FRAME] = imx664_ctx->fl[SENSOR_CUR_FRAME];

    ret = imx664_init_reg_info(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_get_isp_default(xmedia_u32 dev, xmedia_sensor_isp_default *isp_default)
{
    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(isp_default);

    memset(isp_default, 0, sizeof(xmedia_sensor_isp_default));
#ifdef IMX664_ISP_DEFAULT_SUPPORT
    //TO-DO: alg add param
    isp_default->blc         = &g_imx664_blc;;
    isp_default->bnr         = &g_imx664_bnr;
    isp_default->clut_attr   = XMEDIA_NULL;
    isp_default->clut_attr   = XMEDIA_NULL;
    isp_default->crosstalk   = &g_imx664_crosstalk;
    isp_default->csc         = &g_imx664_csc;
    isp_default->dehaze      = &g_imx664_dehaze;
    isp_default->demosaic    = &g_imx664_demosaic;
    isp_default->dpc_dynamic = XMEDIA_NULL;
    isp_default->dpc_static  = XMEDIA_NULL;
    isp_default->drc         = XMEDIA_NULL;
    isp_default->expander    = XMEDIA_NULL;
    isp_default->fpn         = XMEDIA_NULL;
    isp_default->gamma       = &g_imx664_gamma;
    isp_default->gcac        = XMEDIA_NULL;
    isp_default->hlc         = XMEDIA_NULL;
    isp_default->lce         = &g_imx664_lce;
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
    SENSOR_TRACE(MODULE_DBG_WARN, "Not support isp getting default param from imx664!\n ");
    return XMEDIA_ERRCODE_NOT_SUPPORT;
#endif
}

static xmedia_s32 imx664_get_isp_black_level(xmedia_u32 dev, xmedia_sensor_black_level *black_level)
{
    sensor_context *imx664_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(black_level);
    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    // Don't need to update black level when iso change
    black_level->update = XMEDIA_FALSE;

    if (imx664_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_NONE) {
        black_level->black_level[0] = 256;
        black_level->black_level[1] = 256;
        black_level->black_level[2] = 256;
        black_level->black_level[3] = 256;

    } else { // black level of WDR mode
        black_level->black_level[0] = 256;
        black_level->black_level[1] = 256;
        black_level->black_level[2] = 256;
        black_level->black_level[3] = 256;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_get_bayer_pattern(xmedia_u32 dev, xmedia_video_bayer_format *bayer_pattern)
{
    xmedia_u8                 i = 0;
    xmedia_u8       mirror_flip = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_NORMAL;
    sensor_context  *imx664_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(bayer_pattern);
    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    if (imx664_ctx->mirror_en && imx664_ctx->flip_en) {
        mirror_flip = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_MIRROR_FLIP;
    } else if (imx664_ctx->mirror_en && (!imx664_ctx->flip_en)) {
        mirror_flip = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_MIRROR;
    } else if ((!imx664_ctx->mirror_en) && imx664_ctx->flip_en) {
        mirror_flip = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_FLIP;
    } else {
        mirror_flip = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_NORMAL;
    }

    for (i = 0; i < IMX664_SPECS_MAX_NUM; i++) {
        if (g_imx664_property[i].width    == imx664_ctx->size.width &&
            g_imx664_property[i].height   == imx664_ctx->size.height &&
            g_imx664_property[i].wdr_mode == imx664_ctx->wdr_mode) {

            *bayer_pattern = g_imx664_property[i].bayer_format[mirror_flip];
            return XMEDIA_SUCCESS;;
        }
    }

    SENSOR_TRACE(MODULE_DBG_ERR, "ERR! Get bayer pattern failed!\n");
    return XMEDIA_ERRCODE_NOT_SUPPORT;
}

static xmedia_s32 imx664_get_capability(xmedia_sensor_capability *capability)
{
    SENSOR_CHECK_PTR_RETURN(capability);

    memcpy(capability, &g_imx664_capability, sizeof(xmedia_sensor_capability));

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_set_ae_wdr_attr(xmedia_u32 dev, xmedia_isp_ae_wdr_mode ae_wdr_mode)
{
    sensor_context          *imx664_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    if (ae_wdr_mode >= XMEDIA_ISP_AE_WDR_MODE_MAX) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Not supported AE wdr mode!\n");
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    imx664_ctx->ae_wdr_mode = ae_wdr_mode;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_set_init_param(xmedia_u32 dev, const xmedia_sensor_init_param *init_param)
{
    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(init_param);

    g_imx664_again[dev]         = init_param->again;
    g_imx664_dgain[dev]         = init_param->dgain;
    g_imx664_isp_dgain[dev]     = init_param->ispdgain;
    g_imx664_init_time[dev]     = init_param->exp_time;
    g_imx664_exposure[dev]      = init_param->exposure;
    g_imx664_sample_r_gain[dev] = init_param->sample_rgain;
    g_imx664_sample_b_gain[dev] = init_param->sample_bgain;
    g_imx664_wb_gain[dev][SENSOR_AWB_CHN_GIAN_R] = init_param->wb_rgain;
    g_imx664_wb_gain[dev][SENSOR_AWB_CHN_GIAN_G] = init_param->wb_ggain;
    g_imx664_wb_gain[dev][SENSOR_AWB_CHN_GIAN_B] = init_param->wb_bgain;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_get_ae_common_default(xmedia_u32 dev, sensor_context *sns_ctx,
                                                           xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    ae_sns_dft->flicker_freq   = 50 * 256;
    ae_sns_dft->full_lines     = sns_ctx->fl_std;
    ae_sns_dft->full_lines_std = sns_ctx->fl_std;
    ae_sns_dft->full_lines_max = IMX664_FULL_LINES_MAX;
    ae_sns_dft->lines_per_500ms = sns_ctx->fl_std * 60 / 2;
    ae_sns_dft->hmax_times = (1000000000) / (sns_ctx->fl_std * 60);

    ae_sns_dft->int_time_accu.accu_type = XMEDIA_ISP_AE_ACCURACY_TYPE_LINEAR;
    ae_sns_dft->int_time_accu.accuracy  = 1;
    ae_sns_dft->int_time_accu.offset    = 0;

    ae_sns_dft->again_accu.accu_type = XMEDIA_ISP_AE_ACCURACY_TYPE_TABLE;
    ae_sns_dft->again_accu.accuracy  = 1;

    ae_sns_dft->dgain_accu.accu_type = XMEDIA_ISP_AE_ACCURACY_TYPE_TABLE;
    ae_sns_dft->dgain_accu.accuracy  = 1;

    ae_sns_dft->ispdgain_shift      = 8;
    ae_sns_dft->min_ispdgain_target = 1 << ae_sns_dft->ispdgain_shift;
    ae_sns_dft->max_ispdgain_target = 2 << ae_sns_dft->ispdgain_shift;

    memcpy(&ae_sns_dft->piris_attr, &g_imx664_piris_attr, sizeof(xmedia_isp_piris_attr));
    ae_sns_dft->max_iris_f_no = XMEDIA_ISP_IRIS_F_NO_1_0;
    ae_sns_dft->min_iris_f_no = XMEDIA_ISP_IRIS_F_NO_32_0;

    ae_sns_dft->ae_route_ex_valid           = XMEDIA_FALSE;
    ae_sns_dft->ae_route_attr.total_num     = 0;
    ae_sns_dft->ae_ext_route_attr.total_num = 0;

    return XMEDIA_SUCCESS;
}

static xmedia_void imx664_get_ae_linear_default(xmedia_u32 dev, sensor_context *sns_ctx,
                                                            xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    ae_sns_dft->int_time_accu.accu_type = XMEDIA_ISP_AE_ACCURACY_TYPE_LINEAR;
    ae_sns_dft->int_time_accu.accuracy  = 1;
    ae_sns_dft->int_time_accu.offset    = 0;

    ae_sns_dft->max_int_time     = sns_ctx->fl_std - IMX664_EXP_OFFSET;
    ae_sns_dft->min_int_time     = 8;

    ae_sns_dft->max_again        = 102400;
    ae_sns_dft->min_again        = 1024;
    ae_sns_dft->max_again_target = ae_sns_dft->max_again;
    ae_sns_dft->min_again_target = ae_sns_dft->min_again;

    ae_sns_dft->max_dgain        = 40716;
    ae_sns_dft->min_dgain        = 1024;
    ae_sns_dft->max_dgain_target = ae_sns_dft->max_dgain;
    ae_sns_dft->min_dgain_target = ae_sns_dft->min_dgain;

    ae_sns_dft->ispdgain_shift      = 8;
    ae_sns_dft->min_ispdgain_target = 1 << ae_sns_dft->ispdgain_shift;
    ae_sns_dft->max_ispdgain_target = 255 << ae_sns_dft->ispdgain_shift;

    ae_sns_dft->ae_compensation = 0x38;
    ae_sns_dft->ae_exp_mode     = XMEDIA_ISP_AE_STRATEGY_EXP_HIGHLIGHT_PRIOR;
    ae_sns_dft->init_exposure   = g_imx664_exposure[dev] ? g_imx664_exposure[dev] : 76151;
}

static xmedia_void imx664_get_ae_2to1_wdr_line_default(xmedia_u32 dev, sensor_context *sns_ctx,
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

    ae_sns_dft->init_exposure = g_imx664_exposure[dev] ? g_imx664_exposure[dev] : 52000;

    if (g_imx664_wdr_mode[dev] == XMEDIA_ISP_AE_WDR_MODE_LONG_FRAME) {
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

static xmedia_s32 imx664_get_ae_default(xmedia_u32 dev, xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    xmedia_s32      ret;
    sensor_context  *imx664_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(ae_sns_dft);
    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    memset(ae_sns_dft, 0, sizeof(xmedia_isp_ae_sensor_default));

    ret = imx664_get_ae_common_default(dev, imx664_ctx, ae_sns_dft);
    SENSOR_CHECK_RET_RETURN(ret);

    switch (imx664_ctx->wdr_mode) {
        case XMEDIA_VIDEO_WDR_MODE_NONE:
            imx664_get_ae_linear_default(dev, imx664_ctx, ae_sns_dft);
            break;

        case XMEDIA_VIDEO_WDR_MODE_2TO1_LINE:
            imx664_get_ae_2to1_wdr_line_default(dev, imx664_ctx, ae_sns_dft);
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not supported wdr mode!\n");
            break;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_update_inttime(xmedia_u32 dev, xmedia_u32 int_time)
{
    sensor_context  *imx664_ctx = XMEDIA_NULL;
    xmedia_s32       value = 0;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    if (imx664_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_2TO1_LINE) {
    } else {
        value = imx664_ctx->fl[SENSOR_CUR_FRAME] - int_time;
        value = SENSOR_MIN(value, IMX664_FULL_LINES_MAX);
        value = SENSOR_MIN(SENSOR_MAX(value, 8), (imx664_ctx->fl[SENSOR_CUR_FRAME] - IMX664_EXP_OFFSET));

        imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_EXP_L].data = (value & 0xFF);
        imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_EXP_M].data = (value >> 8) & 0xFF;
        imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_EXP_H].data = (value >> 16) & 0x0F;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_calc_again(xmedia_u32 dev, xmedia_u32 *again_lin, xmedia_u32 *again_db)
{
    xmedia_s32 i;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(again_lin);
    SENSOR_CHECK_PTR_RETURN(again_db);

    if (*again_lin >= g_gain_table[IMX664_AGAIN_TBL_RANGE]) {
        *again_lin = g_gain_table[IMX664_AGAIN_TBL_RANGE];
        *again_db = IMX664_AGAIN_TBL_RANGE;
        return XMEDIA_SUCCESS;
    }

    for (i = 1; i < (IMX664_AGAIN_TBL_RANGE + 1); i++) {
        if (*again_lin < g_gain_table[i]) {
            *again_lin = g_gain_table[i - 1];
            *again_db = i - 1;
            break;
        }
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_calc_dgain(xmedia_u32 dev, xmedia_u32 *dgain_lin, xmedia_u32 *dgain_db)
{
    xmedia_s32 i;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(dgain_lin);
    SENSOR_CHECK_PTR_RETURN(dgain_db);

    if (*dgain_lin >= g_gain_table[IMX664_DGAIN_TBL_RANGE]) {
        *dgain_lin = g_gain_table[IMX664_DGAIN_TBL_RANGE];
        *dgain_db = IMX664_DGAIN_TBL_RANGE;
        return XMEDIA_SUCCESS;
    }

    for (i = 1; i < (IMX664_DGAIN_TBL_RANGE + 1); i++) {
        if (*dgain_lin < g_gain_table[i]) {
            *dgain_lin = g_gain_table[i - 1];
            *dgain_db = i - 1;
            break;
        }
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_update_gains(xmedia_u32 dev, xmedia_u32 again, xmedia_u32 dgain)
{
//    xmedia_u32      hcg;
    xmedia_u32      value;
    sensor_context *imx664_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    value = again + dgain;
#if 0
        if(g_HcgMode)
        {
           if (1)//
           { /* HCG 30 */
                tmp = tmp+30; /* HCG */
                hcg = hcg| 0x01;

            }else{

            }
        }else{
           hcg = hcg | 0x00;
       }
#endif

    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_PGC_H].data = ((value >> 8) & 0x3F);
    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_PGC_L].data = (value & 0xFF);
//    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_HCG].data = (hcg & 0xFF);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_get_awb_default(xmedia_u32 dev, xmedia_isp_awb_sensor_default *awb_sns_dft)
{
    sensor_context  *imx664_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(awb_sns_dft);
    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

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

    switch (imx664_ctx->wdr_mode) {
        case XMEDIA_VIDEO_WDR_MODE_NONE:
            memcpy(&awb_sns_dft->ccm, &g_awb_ccm, sizeof(xmedia_isp_awb_ccm));
            memcpy(&awb_sns_dft->agc_tbl, &g_awb_agc_table, sizeof(xmedia_isp_awb_agc_table));
            break;
        case XMEDIA_VIDEO_WDR_MODE_2TO1_LINE:
            memcpy(&awb_sns_dft->ccm, &g_awb_ccm_wdr, sizeof(xmedia_isp_awb_ccm));
            memcpy(&awb_sns_dft->agc_tbl, &g_awb_agc_table_wdr, sizeof(xmedia_isp_awb_agc_table));
            break;
        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support wdr mode: %d\n", imx664_ctx->wdr_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    awb_sns_dft->init_rgain   = g_imx664_wb_gain[dev][0];
    awb_sns_dft->init_ggain   = g_imx664_wb_gain[dev][1];
    awb_sns_dft->init_bgain   = g_imx664_wb_gain[dev][2];
    awb_sns_dft->sample_rgain = g_imx664_sample_r_gain[dev];
    awb_sns_dft->sample_bgain = g_imx664_sample_b_gain[dev];

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx664_get_max_fps(xmedia_u8 img_mode, xmedia_float *max_fps)
{
    switch (img_mode) {
        case IMX664_4M_10BIT_LINEAR_MODE:
            *max_fps = 60;
            break;

        case IMX664_1M_10BIT_LINEAR_MODE:
            *max_fps = 240;
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support img mode: %d\n", img_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
        }

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx664_standby(xmedia_u32 dev)
{
    imx664_write_reg(dev, 0x3000, 0x01); // STANDBY
    imx664_write_reg(dev, 0x3002, 0x01); // XMSTA

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx664_resume(xmedia_u32 dev)
{
    imx664_write_reg(dev, 0x3000, 0x00); // streaming
    imx664_write_reg(dev, 0x3002, 0x00); // XMSTA

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_config_init_param(xmedia_u32 dev)
{
    xmedia_u32      i;
    sensor_context *imx664_ctx   = XMEDIA_NULL;
    xmedia_s32      ret          = XMEDIA_SUCCESS;
    xmedia_u32      reg_data_sum = 0;

    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    // exceptional process for AE unregister
    for (i = 0; i < imx664_ctx->regs_info[SENSOR_CUR_FRAME].reg_num; i++) {
        reg_data_sum += imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].data;
    }

    if (reg_data_sum == 0) {
        return XMEDIA_SUCCESS;
    }

    for (i = 0; i < imx664_ctx->regs_info[SENSOR_CUR_FRAME].reg_num; i++) {
        ret |= imx664_write_reg(dev, imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].reg_addr,
                                imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].data);
    }

    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d] config init param failed!\n", dev);
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx664_start(xmedia_u32 dev)
{
    xmedia_s32     ret;
    sensor_context *imx664_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    if (imx664_ctx->work_mode != XMEDIA_SENSOR_WORK_MODE_NORMAL) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Not support, please check param!\n");
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    if (imx664_ctx->init_mode == XMEDIA_SENSOR_INIT_MODE_NORMAL) {
        ret = imx664_init_image(dev, imx664_ctx->img_mode);
        SENSOR_CHECK_RET_RETURN(ret);
    }

    imx664_delay_ms(10);
    ret = imx664_config_init_param(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = imx664_set_mirror_flip(dev, imx664_ctx->mirror_en, imx664_ctx->flip_en);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx664_stop(xmedia_u32 dev)
{
    xmedia_s32 ret;

    SENSOR_CHECK_DEV_RETURN(dev);
    ret = imx664_standby(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_search_dev(xmedia_u32 pipe, xmedia_u32 *dev)
{
    xmedia_u32 index;

    SENSOR_CHECK_PTR_RETURN(dev);

    for (index = 0; index < XMEDIA_SENSOR_DEV_MAX_NUM; index++) {
        if (g_imx664_dev_map[index] == SENSOR_DEV_INVALID) {
            g_imx664_dev_map[index] = pipe;
            *dev                    = index;
            return XMEDIA_SUCCESS;
        }
    }

    SENSOR_TRACE(MODULE_DBG_ERR, "all sensor dev are registered!\n");
    return XMEDIA_FAILURE;
}

static xmedia_s32 imx664_match_dev(xmedia_u32 pipe, xmedia_u32 *dev)
{
    xmedia_u32 index;

    SENSOR_CHECK_PTR_RETURN(dev);

    for (index = 0; index < XMEDIA_SENSOR_DEV_MAX_NUM; index++) {
        if (g_imx664_dev_map[index] == pipe) {
            *dev = index;
            return XMEDIA_SUCCESS;
        }
    }

    SENSOR_TRACE(MODULE_DBG_ERR, "There is no sensor dev to match pipe[%d]!\n", pipe);
    return XMEDIA_ERRCODE_NOT_BIND;
}

#define IMX664_MARGIN 40
static xmedia_s32 imx664_get_min_fps(xmedia_u8 img_mode, xmedia_float *min_fps)
{   // TO-DO：min fps is to be confirmed.
    switch (img_mode) {
        case IMX664_4M_10BIT_LINEAR_MODE:
            *min_fps = 0.1;
            break;

        case IMX664_1M_10BIT_LINEAR_MODE:
            *min_fps = 0.2;
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support img mode: %d\n", img_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_get_vmax(xmedia_u8 img_mode, xmedia_u32 *vmax)
{
    switch (img_mode) {
        case IMX664_4M_10BIT_LINEAR_MODE:
            *vmax = IMX664_VMAX_4M_LINEAR;
            break;

        case IMX664_1M_10BIT_LINEAR_MODE:
            *vmax = IMX664_VMAX_1M_LINEAR;
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support img mode: %d\n", img_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
        }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_get_reg_info(xmedia_u32 dev, xmedia_sensor_regs_info *sns_regs_info)
{
    xmedia_s32      i = 0;
    sensor_context* imx664_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(sns_regs_info);
    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    for (i = 0; i < imx664_ctx->regs_info[0].reg_num; i++) {
        if (imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].data ==
            imx664_ctx->regs_info[SENSOR_PRE_FRAME].i2c_data[i].data) {
            imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].update = XMEDIA_FALSE;
        } else {
            imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].update = XMEDIA_TRUE;
        }
    }

    memcpy(sns_regs_info, &imx664_ctx->regs_info[SENSOR_CUR_FRAME], sizeof(xmedia_sensor_regs_info));
    memcpy(&imx664_ctx->regs_info[SENSOR_PRE_FRAME],
           &imx664_ctx->regs_info[SENSOR_CUR_FRAME],
           sizeof(xmedia_sensor_regs_info));

    imx664_ctx->fl[SENSOR_PRE_FRAME] = imx664_ctx->fl[SENSOR_CUR_FRAME];
    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_set_fps(xmedia_u32 dev, xmedia_float fps, xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    xmedia_u32      full_lines;
    xmedia_s32      ret;
    xmedia_float    max_fps;
    xmedia_float    min_fps;
    xmedia_u32      vmax;
    sensor_context* imx664_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(ae_sns_dft);
    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    ret = imx664_get_max_fps(imx664_ctx->img_mode, &max_fps);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = imx664_get_min_fps(imx664_ctx->img_mode, &min_fps);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = imx664_get_vmax(imx664_ctx->img_mode, &vmax);
    SENSOR_CHECK_RET_RETURN(ret);

    if ((fps > max_fps) || (fps < min_fps)) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Not support fps: %f, range of fps is [%f, %f]\n", fps, min_fps, max_fps);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    full_lines = vmax * max_fps / SENSOR_DIV_0_TO_1_FLOAT(fps);

    if (imx664_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_NONE){
        full_lines  = (full_lines > IMX664_FULL_LINES_MAX) ? IMX664_FULL_LINES_MAX : full_lines;

    } else if (imx664_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_2TO1_LINE){
        full_lines  = (full_lines > IMX664_FULL_LINES_MAX_2TO1_WDR) ? IMX664_FULL_LINES_MAX_2TO1_WDR : full_lines;
    }

    imx664_ctx->fl_std               = full_lines;
    imx664_ctx->fl[SENSOR_CUR_FRAME] = imx664_ctx->fl_std;
    imx664_ctx->fps                  = fps;
    ae_sns_dft->full_lines           = imx664_ctx->fl_std;
    ae_sns_dft->full_lines_std       = imx664_ctx->fl_std;
    ae_sns_dft->fps                  = fps;
    ae_sns_dft->max_int_time         = imx664_ctx->fl_std - IMX664_EXP_OFFSET;

    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_VMAX_L].data = full_lines & 0xFF;
    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_VMAX_M].data = (full_lines >> 8) & 0xFF;
    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_VMAX_H].data = (full_lines >> 16) & 0x0F;

    SENSOR_PRINT("dev[%d] imx664 set fps = %f, full lines = 0x%X\n", dev, fps, full_lines);

    return XMEDIA_SUCCESS;
}

static xmedia_void imx664_vmax_limit(xmedia_u32 *vmax, xmedia_u32 full_line, xmedia_u32 step, xmedia_bool fps_up)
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

static xmedia_s32 imx664_set_slow_framerate(xmedia_u32 dev, xmedia_u32 full_lines,
                                                        xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    xmedia_s32      ret;
    xmedia_u32      vmax;
    xmedia_u32      vmax_max_fps;
    xmedia_float    max_fps;
    sensor_context *imx664_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(ae_sns_dft);
    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    if (imx664_ctx->work_mode != XMEDIA_SENSOR_WORK_MODE_NORMAL) {
        SENSOR_TRACE(MODULE_DBG_ERR, "work mode[%d] param invalid!\n", imx664_ctx->work_mode);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    ret = imx664_get_max_fps(imx664_ctx->img_mode, &max_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = imx664_get_vmax(imx664_ctx->img_mode, &vmax_max_fps);
    SENSOR_CHECK_RET_RETURN(ret);

    if (imx664_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_2TO1_LINE) {
        vmax  = full_lines / 2;
        imx664_vmax_limit(&vmax, imx664_ctx->fl[SENSOR_CUR_FRAME], 20,
                              full_lines < imx664_ctx->fl[SENSOR_CUR_FRAME]);
        vmax  = (vmax > IMX664_FULL_LINES_MAX_2TO1_WDR) ? IMX664_FULL_LINES_MAX_2TO1_WDR : vmax;
        vmax *= 2;
    } else {
        vmax  = full_lines;
        vmax  = (vmax > IMX664_FULL_LINES_MAX) ? IMX664_FULL_LINES_MAX : vmax;
    }

    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_VMAX_H].data  = (vmax >> 8) & 0xFF;
    imx664_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX664_REG_VMAX_L].data  = (vmax & 0xFF);

    imx664_ctx->fl[SENSOR_CUR_FRAME] = vmax;
    imx664_ctx->fps                  = max_fps * vmax_max_fps / vmax;

    ae_sns_dft->full_lines   = imx664_ctx->fl[SENSOR_CUR_FRAME];
    ae_sns_dft->max_int_time = imx664_ctx->fl[SENSOR_CUR_FRAME] - IMX664_EXP_OFFSET;

    SENSOR_PRINT("dev[%d]- imx664 set fps: %f\n", dev, imx664_ctx->fps);
    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_get_max_inttime(xmedia_u32 dev, xmedia_sensor_ae_inttime_attr *inttime_attr)
{
    xmedia_u32    short_max0   = 0;
    xmedia_u32    short_max    = 0;
    xmedia_u32    short_limit  = 2;
    sensor_context* imx664_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(inttime_attr);
    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    if (imx664_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_2TO1_LINE) {
        short_max0 = ((imx664_ctx->fl[1] - IMX664_MARGIN  - imx664_ctx->wdr_int_time[0]) * 0x40) /
                                                        SENSOR_DIV_0_TO_1(inttime_attr->ratio[0]);
        short_max = ((imx664_ctx->fl[0] - IMX664_MARGIN) * 0x40) / (inttime_attr->ratio[0] + 0x40);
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

static xmedia_s32 imx664_get_fps(xmedia_u32 dev, xmedia_float *fps, xmedia_float *min_fps, xmedia_float *max_fps)
{
    xmedia_s32 ret;
    sensor_context *imx664_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(fps);
    SENSOR_CHECK_PTR_RETURN(min_fps);
    SENSOR_CHECK_PTR_RETURN(max_fps);
    IMX664_GET_CTX(dev, imx664_ctx);
    SENSOR_CHECK_PTR_RETURN(imx664_ctx);

    ret = imx664_get_min_fps(imx664_ctx->img_mode, min_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = imx664_get_max_fps(imx664_ctx->img_mode, max_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    *fps = imx664_ctx->fps;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx664_init_register_func(xmedia_sensor_register_info* info)
{
    SENSOR_CHECK_PTR_RETURN(info);

    memcpy(info->sensor_name, IMX664_NAME, sizeof(IMX664_NAME));

    // Called by user
    info->isp_func.pfn_sensor_get_property      = imx664_get_property;
    info->isp_func.pfn_sensor_set_work_mode     = imx664_set_work_mode;
    info->isp_func.pfn_sensor_set_mipi_lanes    = imx664_set_mipi_lanes;
    info->isp_func.pfn_sensor_mirror            = imx664_mirror;
    info->isp_func.pfn_sensor_flip              = imx664_flip;
    info->isp_func.pfn_sensor_set_bus_info      = imx664_set_bus_info;
    info->isp_func.pfn_sensor_set_dev_addr      = imx664_set_dev_addr;
    info->isp_func.pfn_sensor_set_init_param    = imx664_set_init_param;
    info->isp_func.pfn_sensor_start             = imx664_start;
    info->isp_func.pfn_sensor_stop              = imx664_stop;
    info->isp_func.pfn_sensor_standby           = imx664_standby;
    info->isp_func.pfn_sensor_resume            = imx664_resume;
    info->isp_func.pfn_sensor_write_reg         = imx664_write_reg;
    info->isp_func.pfn_sensor_read_reg          = imx664_read_reg;
    info->isp_func.pfn_sensor_init              = imx664_init;
    info->isp_func.pfn_sensor_exit              = imx664_exit;
    info->isp_func.pfn_sensor_set_attr          = imx664_set_attr;

    // called by ISP
    info->isp_func.pfn_sensor_get_isp_default     = imx664_get_isp_default;
    info->isp_func.pfn_sensor_get_isp_black_level = imx664_get_isp_black_level;
    info->isp_func.pfn_sensor_get_reg_info        = imx664_get_reg_info;
    info->isp_func.pfn_sensor_get_bayer_pattern   = imx664_get_bayer_pattern;
    info->isp_func.pfn_sensor_get_capability      = imx664_get_capability;
    info->isp_func.pfn_sensor_get_dev_addr        = imx664_get_dev_addr;
    info->isp_func.pfn_sensor_get_fps             = imx664_get_fps;

    // AE
    info->ae_func.pfn_sensor_get_ae_default     = imx664_get_ae_default;
    info->ae_func.pfn_sensor_set_fps            = imx664_set_fps;
    info->ae_func.pfn_sensor_set_slow_framerate = imx664_set_slow_framerate;
    info->ae_func.pfn_sensor_get_max_inttime    = imx664_get_max_inttime;
    info->ae_func.pfn_sensor_update_inttime     = imx664_update_inttime;
    info->ae_func.pfn_sensor_calc_again         = imx664_calc_again;
    info->ae_func.pfn_sensor_calc_dgain         = imx664_calc_dgain;
    info->ae_func.pfn_sensor_update_gains       = imx664_update_gains;
    info->ae_func.pfn_sensor_set_ae_wdr_attr    = imx664_set_ae_wdr_attr;

    // AWB
    info->awb_func.pfn_sensor_get_awb_default = imx664_get_awb_default;

    return XMEDIA_SUCCESS;

}

xmedia_s32 imx664_register(xmedia_u32 pipe)
{
    xmedia_s32                  ret;
    xmedia_u32                  dev;
    xmedia_sensor_register_info info;

    SENSOR_CHECK_PIPE_RETURN(pipe);

    ret = imx664_search_dev(pipe, &dev);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = imx664_ctx_init(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    memset(&info, 0, sizeof(xmedia_sensor_register_info));
    info.dev_id = dev;
    ret = imx664_init_register_func(&info);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = xmedia_isp_register_sensor(pipe, &info);
    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "IMX664 register failed! error code = %d.\n", ret);
        return ret;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx664_unregister(xmedia_u32 pipe)
{
    xmedia_s32 ret;
    xmedia_u32 dev;

    SENSOR_CHECK_PIPE_RETURN(pipe);

    ret = imx664_match_dev(pipe, &dev);
    if (ret != XMEDIA_SUCCESS) {
        SENSOR_PRINT("IMX664 need not unregister function!\n");
        return XMEDIA_SUCCESS;
    }

    ret = xmedia_isp_unregister_sensor(pipe, dev);
    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "IMX664 unregister function failed!\n");
        return XMEDIA_FAILURE;
    }

    imx664_ctx_exit(dev);
    g_imx664_dev_map[dev] = SENSOR_DEV_INVALID;

    return XMEDIA_SUCCESS;
}
