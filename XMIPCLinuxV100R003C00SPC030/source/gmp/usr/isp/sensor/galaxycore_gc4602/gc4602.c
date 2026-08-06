#include <stdlib.h>
#include <string.h>
#include "gc4602.h"
#include "gc4602_ctrl.h"
#include "gc4602_ex.h"
#include "xmedia_isp.h"

#ifdef __linux__
// #define GC4602_ISP_DEFAULT_SUPPORT
#endif

#define gc4602_NAME          "GC4602"
#define gc4602_SPECS_MAX_NUM 1

#define GC4602_BIT_RATE 500

#define GC4602_MAX_DELAY_VALID_FRAME_NUM 2

#define GC4602_EXP_OFFSET 8

#define GC4602_RES_IS_1520P(w, h) ((w) == 2688 && (h) == 1520)

#define GC4602_ERR_MODE_PRINT(sensor_image_mode)                                                                       \
    do {                                                                                                               \
        SENSOR_TRACE(MODULE_DBG_ERR, "Not support! Width:%d, Height:%d, WDRMode:%d\n", sensor_image_mode->width,       \
                     sensor_image_mode->height, sensor_image_mode->wdr_mode);                                          \
    } while (0)

SENSOR_PRIORITY_DATA static sensor_context *g_gc4602_ctx[XMEDIA_SENSOR_DEV_MAX_NUM] = { XMEDIA_NULL };
#define GC4602_GET_CTX(dev, ctx) ctx = g_gc4602_ctx[dev]
#define GC4602_SET_CTX(dev, ctx) g_gc4602_ctx[dev] = ctx

SENSOR_PRIORITY_DATA static xmedia_s32 g_gc4602_dev_map[XMEDIA_SENSOR_DEV_MAX_NUM] = {
    [0 ... XMEDIA_SENSOR_DEV_MAX_NUM - 1] = SENSOR_DEV_INVALID
};

static xmedia_u32  g_gc4602_linesper500ms[XMEDIA_SENSOR_DEV_MAX_NUM]                        = { 0 };
static xmedia_u32  g_gc4602_exposure[XMEDIA_SENSOR_DEV_MAX_NUM]                             = { 0 };
static xmedia_u16  g_gc4602_wb_gain[XMEDIA_SENSOR_DEV_MAX_NUM][SENSOR_AWB_CHN_GIAN_MAX_NUM] = { { 0 } };
static xmedia_u16  g_gc4602_sample_r_gain[XMEDIA_SENSOR_DEV_MAX_NUM]                        = { 0 };
static xmedia_u16  g_gc4602_sample_b_gain[XMEDIA_SENSOR_DEV_MAX_NUM]                        = { 0 };
static xmedia_u16  g_gc4602_init_ccm[XMEDIA_SENSOR_DEV_MAX_NUM][CCM_MATRIX_SIZE]            = { { 0 } };
static xmedia_bool g_gc4602_abisirmode[XMEDIA_SENSOR_DEV_MAX_NUM]                           = { XMEDIA_FALSE };

SENSOR_PRIORITY_RODATA static const xmedia_sensor_property g_gc4602_property[gc4602_SPECS_MAX_NUM] = {
    {
      // width, height, wdr_mode
      2688, 1520, XMEDIA_VIDEO_WDR_MODE_NONE,
      // wdr_format, max_fps, input_clock
      XMEDIA_VIDEO_WDR_FMT_NONE, 30.0, XMEDIA_SENSOR_CLOCK_FREQ_24MHZ,
      // output_intf, pixel_format, bit_width
      XMEDIA_INTF_TYPE_MIPI_CSI, XMEDIA_VIDEO_PIXEL_FMT_RAW, XMEDIA_VIDEO_DATA_WIDTH_10,
      // bayer_format - mirror&flip /mirror /flip /normal
      { XMEDIA_VIDEO_BAYER_FMT_GRBG, XMEDIA_VIDEO_BAYER_FMT_GRBG,
        XMEDIA_VIDEO_BAYER_FMT_GRBG, XMEDIA_VIDEO_BAYER_FMT_GRBG },
     // vcid, bit_rate
      { 0 }, GC4602_BIT_RATE
    },
};

#define GC4602_AGAIN_MAX_NUM 18
#define GC4602_AGAIN_INDEX   9
static const xmedia_u32 regvaltable[GC4602_AGAIN_MAX_NUM][GC4602_AGAIN_INDEX] = {
    // 02aa, 02ab, 02a9, 14ac  1467, 1468, 00a8, 00a9, 02cd     |  实际倍数 |Again dB|
    { 0x00, 0x02, 0x00, 0x03, 0x15, 0x15, 0x01, 0x00, 0x42 }, //|     1.000 |  0.000 |
    { 0x00, 0x03, 0x00, 0x03, 0x17, 0x17, 0x01, 0x18, 0x42 }, //|     1.385 |  2.827 |
    { 0x00, 0x04, 0x00, 0x03, 0x19, 0x19, 0x01, 0x3d, 0x42 }, //|     1.954 |  5.821 |
    { 0x00, 0x05, 0x00, 0x03, 0x1c, 0x1c, 0x02, 0x2c, 0x42 }, //|     2.696 |  8.613 |
    { 0x00, 0x02, 0x01, 0x03, 0x20, 0x20, 0x04, 0x00, 0x42 }, //|     4.005 | 12.051 |
    { 0x00, 0x02, 0x00, 0x00, 0x15, 0x15, 0x01, 0x00, 0x42 }, //|     4.761 | 13.553 |
    { 0x00, 0x03, 0x00, 0x00, 0x17, 0x17, 0x01, 0x18, 0x42 }, //|     6.587 | 16.374 |
    { 0x00, 0x04, 0x00, 0x00, 0x19, 0x19, 0x01, 0x3D, 0x42 }, //|     9.315 | 19.384 |
    { 0x00, 0x05, 0x00, 0x00, 0x1c, 0x1c, 0x02, 0x2C, 0x42 }, //|    12.844 | 22.174 |
    { 0x00, 0x02, 0x01, 0x00, 0x20, 0x20, 0x03, 0x3F, 0x42 }, //|    19.027 | 25.587 |
    { 0x00, 0x03, 0x01, 0x00, 0x1d, 0x1d, 0x05, 0x21, 0x72 }, //|    26.269 | 28.389 |
    { 0x00, 0x04, 0x01, 0x00, 0x1f, 0x1f, 0x07, 0x32, 0x72 }, //|    37.058 | 31.378 |
    { 0x00, 0x05, 0x01, 0x00, 0x20, 0x20, 0x0A, 0x2E, 0x72 }, //|    51.102 | 34.169 |
    { 0x00, 0x06, 0x01, 0x00, 0x21, 0x21, 0x0E, 0x3F, 0x72 }, //|    71.395 | 37.073 |
    { 0x04, 0xb6, 0x01, 0x00, 0x23, 0x23, 0x15, 0x05, 0x72 }, //|   100.369 | 40.032 |
    { 0x08, 0x06, 0x01, 0x00, 0x26, 0x26, 0x1D, 0x1F, 0x72 }, //|   140.443 | 42.950 |
    { 0x0a, 0x66, 0x01, 0x00, 0x29, 0x29, 0x29, 0x2C, 0x72 }, //|   198.511 | 45.956 |
    { 0x0c, 0x06, 0x01, 0x00, 0x2d, 0x2d, 0x39, 0x25, 0x72 }, //|   274.146 | 48.760 |
};

static const xmedia_u32 analog_gain_table[GC4602_AGAIN_MAX_NUM] = {
    1024,  1408,  2000,  2752,  4096,  4864,   6736,   9536,   13152,
    19472, 26896, 37936, 52320, 73104, 102768, 143808, 203264, 280720,
};

SENSOR_PRIORITY_RODATA static const xmedia_sensor_capability g_gc4602_capability = {
    .max_width  = 2688,
    .max_height = 1520,
    .max_fps    = 30.0,
    .init_mclk  = XMEDIA_SENSOR_CLOCK_FREQ_24MHZ,

    .wdr_mode   = XMEDIA_VIDEO_WDR_MODE_NONE,
    .wdr_format = XMEDIA_VIDEO_WDR_FMT_NONE,
    .bit_width  = XMEDIA_VIDEO_DATA_WIDTH_10,
    .reset_time = 200, // TODO: 待后续确认复位所需时间
    .slave_mode_supported = XMEDIA_FALSE,
    .mipi_lanes_supported = XMEDIA_SENSOR_MIPI_LANES_4L,

    .standby_info = {
        .standby_supported = XMEDIA_FALSE,
        .addr_byte_num     = GC4602_ADDR_BYTE,
        .data_byte_num     = GC4602_DATA_BYTE,
        .reg_num           = 0,
        // .reg_addr          = { TBD },
        // .data_standby      = { TBD },
        // .data_resume       = { TBD },
    },
};

static const xmedia_sensor_trig_attr g_gc4602_trig_attr = {
    .trig_mode       = 0,
    .hs_enable       = XMEDIA_FALSE,
    .vs_enable       = XMEDIA_TRUE,
    .hs_invert       = 0,
    .vs_invert       = 0,
    .hs_time         = 0,
    .vs_time         = (1.0 / 30.0) * 1000000,
    .vs_active       = 1 * ((1.0 / (GC4602_4M_VMAX_LINEAR * 30.0)) * 1000000), // the time of 1 line
    .delay_frame_num = GC4602_MAX_DELAY_VALID_FRAME_NUM,
};

SENSOR_PRIORITY_FUNC static xmedia_s32 gc4602_ctx_init(xmedia_u32 dev)
{
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    GC4602_GET_CTX(dev, gc4602_ctx);
    if (gc4602_ctx != XMEDIA_NULL) {
        SENSOR_TRACE(MODULE_DBG_ERR, " sensor-[%d] ctx already malloc!\n", dev);
        return XMEDIA_ERRCODE_EXIST;
    }

    gc4602_ctx = (sensor_context *)malloc(sizeof(sensor_context));
    if (gc4602_ctx == XMEDIA_NULL) {
        SENSOR_TRACE(MODULE_DBG_ERR, " sensor-[%d] ctx malloc memory failed!\n", dev);
        return XMEDIA_ERRCODE_NOT_ENOUGH_MEMORY;
    }

    memset(gc4602_ctx, 0, sizeof(sensor_context));
    gc4602_ctx->i2c_addr             = GC4602_I2C_ADDR;
    gc4602_ctx->lanes                = XMEDIA_SENSOR_MIPI_LANES_4L;
    gc4602_ctx->work_mode            = XMEDIA_SENSOR_WORK_MODE_NORMAL;
    gc4602_ctx->bus_info.i2c_dev     = SENSOR_I2C_INVALID;
    gc4602_ctx->size.width           = g_gc4602_property[0].width;
    gc4602_ctx->size.height          = g_gc4602_property[0].height;
    gc4602_ctx->fps                  = g_gc4602_property[0].max_fps;
    gc4602_ctx->wdr_mode             = g_gc4602_property[0].wdr_mode;
    gc4602_ctx->img_mode             = GC4602_4M_10BIT_LINEAR_MODE;
    gc4602_ctx->fl_std               = GC4602_4M_VMAX_LINEAR;
    gc4602_ctx->fl[SENSOR_CUR_FRAME] = GC4602_4M_VMAX_LINEAR;
    gc4602_ctx->fl[SENSOR_PRE_FRAME] = GC4602_4M_VMAX_LINEAR;

    GC4602_SET_CTX(dev, gc4602_ctx);
    return XMEDIA_SUCCESS;
}

static xmedia_void gc4602_ctx_exit(xmedia_u32 dev)
{
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_FREE(gc4602_ctx);
    GC4602_SET_CTX(dev, XMEDIA_NULL);

    return;
}

SENSOR_PRIORITY_FUNC static xmedia_s32 gc4602_get_property(xmedia_u32 dev, xmedia_sensor_property *property)
{
    xmedia_u8       i;
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(property);
    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    for (i = 0; i < gc4602_SPECS_MAX_NUM; i++) {
        if (g_gc4602_property[i].width == gc4602_ctx->size.width &&
            g_gc4602_property[i].height == gc4602_ctx->size.height &&
            g_gc4602_property[i].wdr_mode == gc4602_ctx->wdr_mode) {
            memcpy(property, &g_gc4602_property[i], sizeof(xmedia_sensor_property));
            return XMEDIA_SUCCESS;
        }
    }

    SENSOR_TRACE(MODULE_DBG_ERR, "Not support! Please check input param!\n");
    return XMEDIA_ERRCODE_NOT_SUPPORT;
}

static xmedia_s32 gc4602_set_work_mode(xmedia_u32 dev, xmedia_sensor_work_mode work_mode)
{
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    if (work_mode != XMEDIA_SENSOR_WORK_MODE_NORMAL) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Sensor work mode param invalid!\n");
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    gc4602_ctx->work_mode = work_mode;
    return XMEDIA_SUCCESS;
}

static xmedia_s32 gc4602_set_mipi_lanes(xmedia_u32 dev, xmedia_sensor_mipi_lanes mipi_lanes)
{
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    if (mipi_lanes != XMEDIA_SENSOR_MIPI_LANES_4L) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Invalid mipi lanes [%d]! \n", mipi_lanes);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    gc4602_ctx->lanes = mipi_lanes;
    return XMEDIA_SUCCESS;
}

SENSOR_PRIORITY_FUNC static xmedia_s32 gc4602_set_bus_info(xmedia_u32 dev, const xmedia_sensor_commbus *sns_bus_info)
{
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(sns_bus_info);
    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    if (sns_bus_info->type == XMEDIA_SENSOR_BUS_TYPE_I2C) {
        gc4602_ctx->bus_info.i2c_dev = sns_bus_info->i2c_dev;
    } else if (sns_bus_info->type == XMEDIA_SENSOR_BUS_TYPE_SPI) {
        gc4602_ctx->bus_info.spi_info.spi_dev = sns_bus_info->spi_info.spi_dev;
        gc4602_ctx->bus_info.spi_info.spi_cs  = sns_bus_info->spi_info.spi_cs;
    } else {
        SENSOR_TRACE(MODULE_DBG_ERR,
                     "Not support [%d], the value of bus type is {%d-i2c, %d-spi}, please check input type!\n",
                     sns_bus_info->type, XMEDIA_SENSOR_BUS_TYPE_I2C, XMEDIA_SENSOR_BUS_TYPE_SPI);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return XMEDIA_SUCCESS;
}

// one i2c dev shared by multiple sensors
static xmedia_s32 gc4602_set_dev_addr(xmedia_u32 dev, xmedia_u32 slave_addr)
{
    xmedia_s32      ret;
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    gc4602_ctx->i2c_addr = slave_addr;
    ret                  = gc4602_set_slave_addr(dev, slave_addr);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 gc4602_get_dev_addr(xmedia_u32 dev, xmedia_u32 *slave_addr)
{
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(slave_addr);
    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    *slave_addr = gc4602_ctx->i2c_addr;
    return XMEDIA_SUCCESS;
}

// called by ISP
SENSOR_PRIORITY_FUNC static xmedia_s32 gc4602_init(xmedia_u32 dev, xmedia_sensor_init_mode init_mode)
{
    xmedia_s32      ret;
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    gc4602_ctx->init_mode = init_mode;
    ret                   = gc4602_i2c_init(dev, gc4602_ctx->bus_info.i2c_dev, gc4602_ctx->i2c_addr);
    SENSOR_CHECK_RET_RETURN(ret);

    gc4602_ctx->init = XMEDIA_TRUE;

    return XMEDIA_SUCCESS;
}

SENSOR_PRIORITY_FUNC static xmedia_s32 gc4602_exit(xmedia_u32 dev)
{
    xmedia_s32      ret;
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    ret = gc4602_i2c_exit(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    gc4602_ctx->init = XMEDIA_FALSE;
    return XMEDIA_SUCCESS;
}

static xmedia_s32 gc4602_mirror(xmedia_u32 dev, xmedia_bool mirror_en)
{
    xmedia_s32      ret;
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    gc4602_ctx->mirror_en = mirror_en;
    ret                   = gc4602_set_mirror_flip(dev, mirror_en, gc4602_ctx->flip_en);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 gc4602_flip(xmedia_u32 dev, xmedia_bool flip_en)
{
    xmedia_s32      ret;
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    gc4602_ctx->flip_en = flip_en;
    ret                 = gc4602_set_mirror_flip(dev, gc4602_ctx->mirror_en, flip_en);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

SENSOR_PRIORITY_FUNC static xmedia_s32 gc4602_set_image_mode(sensor_context *gc4602_ctx, xmedia_u8 *image_mode,
                                                             const xmedia_sensor_attr *sns_attr)
{
    if (gc4602_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_NONE) {
        if (GC4602_RES_IS_1520P(sns_attr->width, sns_attr->height)) {
            *image_mode        = GC4602_4M_10BIT_LINEAR_MODE;
            gc4602_ctx->fl_std = GC4602_4M_VMAX_LINEAR;
            return XMEDIA_SUCCESS;
        }
    }

    GC4602_ERR_MODE_PRINT(sns_attr);
    return XMEDIA_ERRCODE_NOT_SUPPORT;
}

SENSOR_PRIORITY_FUNC static xmedia_s32 gc4602_set_wdr_mode(xmedia_u32 dev, xmedia_u8 wdr_mode)
{
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    switch (wdr_mode) {
        case XMEDIA_VIDEO_WDR_MODE_NONE:
            gc4602_ctx->wdr_mode = XMEDIA_VIDEO_WDR_MODE_NONE;
            SENSOR_PRINT("linear mode\n");
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "NOT support this mode!\n");
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    memset(gc4602_ctx->wdr_int_time, 0, sizeof(gc4602_ctx->wdr_int_time));
    return XMEDIA_SUCCESS;
}

SENSOR_PRIORITY_FUNC static xmedia_void gc4602_init_common_reg_info(sensor_context *gc4602_ctx)
{
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_EXP_L].delay_frame_num    = 2;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_EXP_L].reg_addr           = GC4602_REG_EXP_ADDR_L;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_EXP_H].delay_frame_num    = 2;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_EXP_H].reg_addr           = GC4602_REG_EXP_ADDR_H;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_AGC_L].delay_frame_num    = 2;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_AGC_L].reg_addr           = GC4602_REG_AGAIN_ADDR_L;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_AGC_H].delay_frame_num    = 2;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_AGC_H].reg_addr           = GC4602_REG_AGAIN_ADDR_H;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_AGC_COL].delay_frame_num  = 2;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_AGC_COL].reg_addr         = GC4602_REG_AGAIN_COL_ADDR;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_AGC_EXT0].delay_frame_num = 2;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_AGC_EXT0].reg_addr        = GC4602_REG_AGAIN_EXT0_ADDR;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_AGC_EXT1].delay_frame_num = 2;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_AGC_EXT1].reg_addr        = GC4602_REG_AGAIN_EXT1_ADDR;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_AGC_EXT2].delay_frame_num = 2;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_AGC_EXT2].reg_addr        = GC4602_REG_AGAIN_EXT2_ADDR;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_AGC_EXT3].delay_frame_num = 2;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_AGC_EXT3].reg_addr        = GC4602_REG_AGAIN_EXT3_ADDR;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_AGC_EXT4].delay_frame_num = 2;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_AGC_EXT4].reg_addr        = GC4602_REG_AGAIN_EXT4_ADDR;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_AGC_EXT5].delay_frame_num = 2;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_AGC_EXT5].reg_addr        = GC4602_REG_AGAIN_EXT5_ADDR;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_DGC_L].delay_frame_num    = 2;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_DGC_L].reg_addr           = GC4602_REG_DGAIN_ADDR_L;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_DGC_H].delay_frame_num    = 2;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_DGC_H].reg_addr           = GC4602_REG_DGAIN_ADDR_H;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_VMAX_L].delay_frame_num   = 1;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_VMAX_L].reg_addr          = GC4602_REG_VMAX_ADDR_L;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_VMAX_H].delay_frame_num   = 1;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_VMAX_H].reg_addr          = GC4602_REG_VMAX_ADDR_H;

    return;
}

SENSOR_PRIORITY_FUNC static xmedia_s32 gc4602_init_reg_info(xmedia_u32 dev)
{
    xmedia_u32      i;
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].com_bus.i2c_dev        = gc4602_ctx->bus_info.i2c_dev;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].cfg_to_valid_delay_max = GC4602_MAX_DELAY_VALID_FRAME_NUM;
    gc4602_ctx->regs_info[SENSOR_CUR_FRAME].reg_num                = GC4602_REG_MAX_NUM;

    for (i = 0; i < gc4602_ctx->regs_info[SENSOR_CUR_FRAME].reg_num; i++) {
        gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].update        = XMEDIA_TRUE;
        gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].dev_addr      = gc4602_ctx->i2c_addr;
        gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].addr_byte_num = GC4602_ADDR_BYTE;
        gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].data_byte_num = GC4602_DATA_BYTE;
    }

    // init general register - The registers should init both in linear and 2to1 wdr mode
    gc4602_init_common_reg_info(gc4602_ctx);

    return XMEDIA_SUCCESS;
}

SENSOR_PRIORITY_FUNC static xmedia_s32 gc4602_set_attr(xmedia_u32 dev, const xmedia_sensor_attr *sns_attr)
{
    xmedia_s32      ret;
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(sns_attr);
    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    // set wdr mode
    ret = gc4602_set_wdr_mode(dev, sns_attr->wdr_mode);
    SENSOR_CHECK_RET_RETURN(ret);

    // set image mode
    ret = gc4602_set_image_mode(gc4602_ctx, &gc4602_ctx->img_mode, sns_attr);
    SENSOR_CHECK_RET_RETURN(ret);

    gc4602_ctx->size.width           = sns_attr->width;
    gc4602_ctx->size.height          = sns_attr->height;
    gc4602_ctx->fl[SENSOR_CUR_FRAME] = gc4602_ctx->fl_std;
    gc4602_ctx->fl[SENSOR_PRE_FRAME] = gc4602_ctx->fl[SENSOR_CUR_FRAME];

    ret = gc4602_init_reg_info(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

// 与ISP算法相关的参数交互
static xmedia_s32 gc4602_get_isp_default(xmedia_u32 dev, xmedia_sensor_isp_default *isp_default)
{
    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(isp_default);

    memset(isp_default, 0, sizeof(xmedia_sensor_isp_default));
#ifdef GC4602_ISP_DEFAULT_SUPPORT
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
    SENSOR_TRACE(MODULE_DBG_WARN, "Not support isp getting default param from gc4602!\n ");
    return XMEDIA_ERRCODE_NOT_SUPPORT;
#endif
}

static xmedia_s32 gc4602_get_isp_black_level(xmedia_u32 dev, xmedia_sensor_black_level *black_level)
{
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(black_level);
    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    // Don't need to update black level when iso change
    black_level->update = XMEDIA_FALSE;

    black_level->black_level[XMEDIA_SENSOR_BAYER_CHN_R]  = 256;
    black_level->black_level[XMEDIA_SENSOR_BAYER_CHN_GR] = 256;
    black_level->black_level[XMEDIA_SENSOR_BAYER_CHN_GB] = 256;
    black_level->black_level[XMEDIA_SENSOR_BAYER_CHN_B]  = 256;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 gc4602_get_reg_info(xmedia_u32 dev, xmedia_sensor_regs_info *sns_regs_info)
{
    xmedia_s32      i;
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(sns_regs_info);
    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    for (i = 0; i < gc4602_ctx->regs_info[SENSOR_CUR_FRAME].reg_num; i++) {
        if (gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].data ==
            gc4602_ctx->regs_info[SENSOR_PRE_FRAME].i2c_data[i].data) {
            gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].update = XMEDIA_FALSE;
        } else {
            gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].update = XMEDIA_TRUE;
        }
    }

    // 单独配置 vmax 高位寄存器不会生效，需要在配置低位寄存器后才会生效
    if (gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_VMAX_H].update == XMEDIA_TRUE) {
        gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_VMAX_L].update = XMEDIA_TRUE;
    }

    // 单独配置dgain高位寄存器不会生效，需要与低位寄存器联动配置
    if (gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_DGC_H].update == XMEDIA_TRUE) {
        gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[GC4602_REG_DGC_L].update = XMEDIA_TRUE;
    }

    memcpy(sns_regs_info, &gc4602_ctx->regs_info[SENSOR_CUR_FRAME], sizeof(xmedia_sensor_regs_info));
    memcpy(&gc4602_ctx->regs_info[SENSOR_PRE_FRAME], &gc4602_ctx->regs_info[SENSOR_CUR_FRAME],
           sizeof(xmedia_sensor_regs_info));

    gc4602_ctx->fl[SENSOR_PRE_FRAME] = gc4602_ctx->fl[SENSOR_CUR_FRAME];

    return XMEDIA_SUCCESS;
}

static xmedia_s32 gc4602_get_bayer_pattern(xmedia_u32 dev, xmedia_video_bayer_format *bayer_pattern)
{
    xmedia_u8                      i;
    xmedia_sensor_mirror_flip_type type;
    sensor_context                *gc4602_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(bayer_pattern);
    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    if (gc4602_ctx->mirror_en && gc4602_ctx->flip_en) {
        type = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_MIRROR_FLIP;
    } else if (gc4602_ctx->mirror_en && (!gc4602_ctx->flip_en)) {
        type = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_MIRROR;
    } else if ((!gc4602_ctx->mirror_en) && gc4602_ctx->flip_en) {
        type = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_FLIP;
    } else {
        type = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_NORMAL;
    }

    for (i = 0; i < gc4602_SPECS_MAX_NUM; i++) {
        if (g_gc4602_property[i].width == gc4602_ctx->size.width &&
            g_gc4602_property[i].height == gc4602_ctx->size.height &&
            g_gc4602_property[i].wdr_mode == gc4602_ctx->wdr_mode) {
            *bayer_pattern = g_gc4602_property[i].bayer_format[type];
            return XMEDIA_SUCCESS;
        }
    }

    *bayer_pattern = XMEDIA_VIDEO_BAYER_MAX;
    SENSOR_TRACE(MODULE_DBG_ERR, "ERR! Get bayer pattern failed!\n");
    return XMEDIA_ERRCODE_NOT_SUPPORT;
}

SENSOR_PRIORITY_FUNC static xmedia_s32 gc4602_get_capability(xmedia_sensor_capability *capability)
{
    SENSOR_CHECK_PTR_RETURN(capability);
    memcpy(capability, &g_gc4602_capability, sizeof(xmedia_sensor_capability));
    return XMEDIA_SUCCESS;
}

static xmedia_s32 gc4602_get_trig_attr(xmedia_sensor_trig_attr *trig_attr)
{
    SENSOR_CHECK_PTR_RETURN(trig_attr);
    memcpy(trig_attr, &g_gc4602_trig_attr, sizeof(xmedia_sensor_trig_attr));
    return XMEDIA_SUCCESS;
}

static xmedia_s32 gc4602_set_ae_wdr_attr(xmedia_u32 dev, xmedia_isp_ae_wdr_mode ae_wdr_mode)
{
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    if (ae_wdr_mode >= XMEDIA_ISP_AE_WDR_MODE_MAX) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Not supported AE wdr mode!\n");
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    gc4602_ctx->ae_wdr_mode = ae_wdr_mode;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 gc4602_set_init_param(xmedia_u32 dev, const xmedia_sensor_init_param *init_param)
{
    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(init_param);

    g_gc4602_exposure[dev]                       = init_param->exposure;
    g_gc4602_sample_r_gain[dev]                  = init_param->sample_rgain;
    g_gc4602_sample_b_gain[dev]                  = init_param->sample_bgain;
    g_gc4602_wb_gain[dev][SENSOR_AWB_CHN_GIAN_R] = init_param->wb_rgain;
    g_gc4602_wb_gain[dev][SENSOR_AWB_CHN_GIAN_G] = init_param->wb_ggain;
    g_gc4602_wb_gain[dev][SENSOR_AWB_CHN_GIAN_B] = init_param->wb_bgain;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 gc4602_get_max_fps(xmedia_u8 img_mode, xmedia_float *max_fps)
{
    switch (img_mode) {
        case GC4602_4M_10BIT_LINEAR_MODE:
            *max_fps = 30.0;
            break;
        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support img mode: %d\n", img_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }
    return XMEDIA_SUCCESS;
}

static xmedia_s32 gc4602_get_ae_common_default(xmedia_u32 dev, sensor_context *sns_ctx,
                                               xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    xmedia_s32   ret;
    xmedia_float max_fps;

    ret = gc4602_get_max_fps(sns_ctx->img_mode, &max_fps);
    SENSOR_CHECK_RET_RETURN(ret);

    ae_sns_dft->full_lines_std  = sns_ctx->fl_std;
    ae_sns_dft->flicker_freq    = 50 * 256;
    ae_sns_dft->full_lines_max  = GC4602_FULL_LINES_MAX;
    ae_sns_dft->ae_run_interval = 1;
    ae_sns_dft->init_exposure   = 10;

    ae_sns_dft->int_time_accu.accu_type = XMEDIA_ISP_AE_ACCURACY_TYPE_LINEAR;
    ae_sns_dft->int_time_accu.accuracy  = 1;
    ae_sns_dft->int_time_accu.offset    = 0;

    ae_sns_dft->again_accu.accu_type = XMEDIA_ISP_AE_ACCURACY_TYPE_TABLE;
    ae_sns_dft->again_accu.accuracy  = 1;

    ae_sns_dft->dgain_accu.accu_type = XMEDIA_ISP_AE_ACCURACY_TYPE_LINEAR;
    ae_sns_dft->dgain_accu.accuracy  = 1.0 / 1024;

    ae_sns_dft->ispdgain_shift      = 8;
    ae_sns_dft->min_ispdgain_target = 1 << ae_sns_dft->ispdgain_shift;
    ae_sns_dft->max_ispdgain_target = 2 << ae_sns_dft->ispdgain_shift;

    ae_sns_dft->max_iris_f_no = XMEDIA_ISP_IRIS_F_NO_1_0;
    ae_sns_dft->min_iris_f_no = XMEDIA_ISP_IRIS_F_NO_32_0;

    ae_sns_dft->ae_route_ex_valid           = XMEDIA_FALSE;
    ae_sns_dft->ae_route_attr.total_num     = 0;
    ae_sns_dft->ae_ext_route_attr.total_num = 0;

    if (g_gc4602_linesper500ms[dev] == 0) {
        ae_sns_dft->lines_per_500ms = sns_ctx->fl_std * 30 / 2;
    } else {
        ae_sns_dft->lines_per_500ms = g_gc4602_linesper500ms[dev];
    }

    return XMEDIA_SUCCESS;
}

static xmedia_void gc4602_get_ae_linear_default(xmedia_u32 dev, sensor_context *sns_ctx,
                                                xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    ae_sns_dft->max_again        = 280720; //274x;
    ae_sns_dft->min_again        = 1024;
    ae_sns_dft->max_again_target = ae_sns_dft->max_again;
    ae_sns_dft->min_again_target = ae_sns_dft->min_again;

    ae_sns_dft->max_dgain        = 16374; //15.99x
    ae_sns_dft->min_dgain        = 1024;
    ae_sns_dft->max_dgain_target = ae_sns_dft->max_dgain;
    ae_sns_dft->min_dgain_target = ae_sns_dft->min_dgain;

    ae_sns_dft->ae_compensation = 0x38;
    ae_sns_dft->ae_exp_mode     = XMEDIA_ISP_AE_STRATEGY_EXP_HIGHLIGHT_PRIOR;

    ae_sns_dft->init_exposure       = g_gc4602_exposure[dev] ? g_gc4602_exposure[dev] : 148859;
    ae_sns_dft->max_int_time        = sns_ctx->fl_std - GC4602_EXP_OFFSET;
    ae_sns_dft->min_int_time        = 1;
    ae_sns_dft->max_int_time_target = 65535;
    ae_sns_dft->min_int_time_target = 1;

    return;
}

static xmedia_s32 gc4602_get_ae_default(xmedia_u32 dev, xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    xmedia_s32      ret;
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(ae_sns_dft);
    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    memset(&ae_sns_dft->ae_route_attr, 0, sizeof(xmedia_isp_ae_route));

    ret = gc4602_get_ae_common_default(dev, gc4602_ctx, ae_sns_dft);
    SENSOR_CHECK_RET_RETURN(ret);

    switch (gc4602_ctx->wdr_mode) {
        case XMEDIA_VIDEO_WDR_MODE_NONE:
            gc4602_get_ae_linear_default(dev, gc4602_ctx, ae_sns_dft);
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support img mode: %d\n", gc4602_ctx->wdr_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 gc4602_get_min_fps(xmedia_u8 img_mode, xmedia_float *min_fps)
{
    switch (img_mode) {
        case GC4602_4M_10BIT_LINEAR_MODE:
            *min_fps = 2.06;
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support img mode: %d\n", img_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 gc4602_get_vmax(xmedia_u8 img_mode, xmedia_u32 *vmax)
{
    switch (img_mode) {
        case GC4602_4M_10BIT_LINEAR_MODE:
            *vmax = GC4602_4M_VMAX_LINEAR;
            break;
        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support img mode: %d\n", img_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }
    return XMEDIA_SUCCESS;
}

static xmedia_s32 gc4602_calc_fps(xmedia_float fps, sensor_context *sns_ctx, xmedia_u32 *full_lines)
{
    xmedia_s32   ret;
    xmedia_float max_fps;
    xmedia_float min_fps;
    xmedia_u32   vmax;

    ret = gc4602_get_max_fps(sns_ctx->img_mode, &max_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = gc4602_get_min_fps(sns_ctx->img_mode, &min_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = gc4602_get_vmax(sns_ctx->img_mode, &vmax);
    SENSOR_CHECK_RET_RETURN(ret);

    if ((fps > max_fps) || (fps < min_fps)) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Not support Fps: %f, range of fps is [%f, %f]\n", fps, min_fps, max_fps);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    *full_lines = vmax * max_fps / SENSOR_DIV_0_TO_1_FLOAT(fps);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 gc4602_set_fps(xmedia_u32 dev, xmedia_float fps, xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    xmedia_s32      ret;
    xmedia_u32      full_lines = GC4602_4M_VMAX_LINEAR;
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(ae_sns_dft);
    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    ret = gc4602_calc_fps(fps, gc4602_ctx, &full_lines);
    SENSOR_CHECK_RET_RETURN(ret);

    full_lines = (full_lines > GC4602_FULL_LINES_MAX) ? GC4602_FULL_LINES_MAX : full_lines;

    gc4602_ctx->fps                                           = fps;
    gc4602_ctx->fl_std                                        = full_lines;
    gc4602_ctx->regs_info[0].i2c_data[GC4602_REG_VMAX_L].data = SENSOR_LOW_8BITS(full_lines);
    gc4602_ctx->regs_info[0].i2c_data[GC4602_REG_VMAX_H].data = (full_lines >> 8) & 0x3F;

    ae_sns_dft->fps                  = fps;
    ae_sns_dft->full_lines_std       = gc4602_ctx->fl_std;
    ae_sns_dft->max_int_time         = gc4602_ctx->fl_std - GC4602_EXP_OFFSET;
    gc4602_ctx->fl[SENSOR_CUR_FRAME] = gc4602_ctx->fl_std;
    ae_sns_dft->full_lines           = gc4602_ctx->fl[SENSOR_CUR_FRAME];

    SENSOR_PRINT("dev[%d] - gc4602 set fps = %f\n", dev, fps);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 gc4602_get_min_fps_vmax(xmedia_u8 img_mode, xmedia_u32 *vmax)
{
    xmedia_float max_fps;
    xmedia_float min_fps;
    xmedia_u32   vmax_max_fps;
    xmedia_s32   ret;

    ret = gc4602_get_max_fps(img_mode, &max_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = gc4602_get_min_fps(img_mode, &min_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = gc4602_get_vmax(img_mode, &vmax_max_fps);
    SENSOR_CHECK_RET_RETURN(ret);

    *vmax = (vmax_max_fps * max_fps / min_fps);
    return XMEDIA_SUCCESS;
}

static xmedia_s32 gc4602_set_slow_framerate(xmedia_u32 dev, xmedia_u32 full_lines,
                                            xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    sensor_context *gc4602_ctx = XMEDIA_NULL;
    xmedia_u32      vmax_min_fps;
    xmedia_s32      ret;
    xmedia_float    min_fps;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(ae_sns_dft);
    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    if (gc4602_ctx->work_mode != XMEDIA_SENSOR_WORK_MODE_NORMAL) {
        SENSOR_TRACE(MODULE_DBG_ERR, "work mode[%d] param invalid!\n", gc4602_ctx->work_mode);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    ret = gc4602_get_min_fps_vmax(gc4602_ctx->img_mode, &vmax_min_fps);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = gc4602_get_min_fps(gc4602_ctx->img_mode, &min_fps);
    SENSOR_CHECK_RET_RETURN(ret);

    full_lines        = (full_lines > GC4602_FULL_LINES_MAX) ? GC4602_FULL_LINES_MAX : full_lines;
    gc4602_ctx->fl[0] = full_lines;

    gc4602_ctx->regs_info[0].i2c_data[GC4602_REG_VMAX_L].data = SENSOR_LOW_8BITS(full_lines);
    gc4602_ctx->regs_info[0].i2c_data[GC4602_REG_VMAX_H].data = (full_lines >> 8) & 0x3F;

    ae_sns_dft->full_lines   = gc4602_ctx->fl[0];
    ae_sns_dft->max_int_time = gc4602_ctx->fl[0] - GC4602_EXP_OFFSET;

    gc4602_ctx->fps = min_fps * vmax_min_fps / full_lines;

    SENSOR_PRINT("dev[%d]-gc4602 set fps %f\n", dev, gc4602_ctx->fps);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 gc4602_update_inttime(xmedia_u32 dev, xmedia_u32 int_time)
{
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    int_time = (int_time > GC4602_FULL_LINES_MAX) ? GC4602_FULL_LINES_MAX : int_time;

    gc4602_ctx->regs_info[0].i2c_data[GC4602_REG_EXP_L].data = int_time & 0XFF;
    gc4602_ctx->regs_info[0].i2c_data[GC4602_REG_EXP_H].data = (int_time >> 8) & 0x3F;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 gc4602_calc_again(xmedia_u32 dev, xmedia_u32 *again_lin, xmedia_u32 *again_db)
{
    xmedia_u32 again;
    xmedia_u32 i;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(again_lin);
    SENSOR_CHECK_PTR_RETURN(again_db);

    again = *again_lin;

    if (again >= analog_gain_table[GC4602_AGAIN_MAX_NUM - 1]) {
        *again_lin = analog_gain_table[GC4602_AGAIN_MAX_NUM - 1];
        *again_db  = GC4602_AGAIN_MAX_NUM - 1;
    } else {
        for (i = 1; i < GC4602_AGAIN_MAX_NUM; i++) {
            if (again < analog_gain_table[i]) {
                *again_lin = analog_gain_table[i - 1];
                *again_db  = i - 1;
                break;
            }
        }
    }
    return XMEDIA_SUCCESS;
}

static xmedia_s32 gc4602_calc_dgain(xmedia_u32 dev, xmedia_u32 *dgain_lin, xmedia_u32 *dgain_db)
{
    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(dgain_lin);
    SENSOR_CHECK_PTR_RETURN(dgain_db);
    return XMEDIA_SUCCESS;
}

static xmedia_s32 gc4602_update_gains(xmedia_u32 dev, xmedia_u32 again, xmedia_u32 dgain)
{
    xmedia_u8       dgain_high;
    xmedia_u8       dgain_low;
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    dgain_high = (dgain >> 8) & 0x1F;
    dgain_low  = dgain & 0xFF;

    gc4602_ctx->regs_info[0].i2c_data[GC4602_REG_AGC_H].data    = regvaltable[again][0];
    gc4602_ctx->regs_info[0].i2c_data[GC4602_REG_AGC_L].data    = regvaltable[again][1];
    gc4602_ctx->regs_info[0].i2c_data[GC4602_REG_AGC_COL].data  = regvaltable[again][2];
    gc4602_ctx->regs_info[0].i2c_data[GC4602_REG_AGC_EXT0].data = regvaltable[again][3];
    gc4602_ctx->regs_info[0].i2c_data[GC4602_REG_AGC_EXT1].data = regvaltable[again][4];
    gc4602_ctx->regs_info[0].i2c_data[GC4602_REG_AGC_EXT2].data = regvaltable[again][5];
    gc4602_ctx->regs_info[0].i2c_data[GC4602_REG_AGC_EXT3].data = regvaltable[again][6];
    gc4602_ctx->regs_info[0].i2c_data[GC4602_REG_AGC_EXT4].data = regvaltable[again][7];
    gc4602_ctx->regs_info[0].i2c_data[GC4602_REG_AGC_EXT5].data = regvaltable[again][8];
    gc4602_ctx->regs_info[0].i2c_data[GC4602_REG_DGC_L].data    = dgain_low;
    gc4602_ctx->regs_info[0].i2c_data[GC4602_REG_DGC_H].data    = dgain_high;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 gc4602_get_max_inttime(xmedia_u32 dev, xmedia_sensor_ae_inttime_attr *inttime_attr)
{
    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(inttime_attr);

    return XMEDIA_SUCCESS;
}

// AWB
// Rgain and Bgain of the golden sample
#define GOLDEN_RGAIN 0
#define GOLDEN_BGAIN 0

static xmedia_s32 gc4602_get_awb_default(xmedia_u32 dev, xmedia_isp_awb_sensor_default *awb_sns_dft)
{
    xmedia_s32      i;
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(awb_sns_dft);
    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    memset(awb_sns_dft, 0, sizeof(xmedia_isp_awb_sensor_default));
    awb_sns_dft->wb_ref_temp = 5082;

    awb_sns_dft->gain_offset[XMEDIA_SENSOR_BAYER_CHN_R]  = 446;
    awb_sns_dft->gain_offset[XMEDIA_SENSOR_BAYER_CHN_GR] = 256;
    awb_sns_dft->gain_offset[XMEDIA_SENSOR_BAYER_CHN_GB] = 256;
    awb_sns_dft->gain_offset[XMEDIA_SENSOR_BAYER_CHN_B]  = 436;

    // 0 ~ 6: point index on the awb curve param
    awb_sns_dft->wb_para[0]   = 60;
    awb_sns_dft->wb_para[1]   = 96;
    awb_sns_dft->wb_para[2]   = -100;
    awb_sns_dft->wb_para[3]   = 206542;
    awb_sns_dft->wb_para[4]   = 128;
    awb_sns_dft->wb_para[5]   = -154259;
    awb_sns_dft->golden_rgain = GOLDEN_RGAIN;
    awb_sns_dft->golden_bgain = GOLDEN_BGAIN;

    switch (gc4602_ctx->wdr_mode) {
        default:
        case XMEDIA_VIDEO_WDR_MODE_NONE:
            memcpy(&awb_sns_dft->ccm, &g_gc4602_awb_ccm, sizeof(xmedia_isp_awb_ccm));
            if (g_gc4602_abisirmode[dev] == XMEDIA_TRUE) {
                memcpy(&awb_sns_dft->agc_tbl, &g_gc4602_awb_agc_table, sizeof(xmedia_isp_awb_agc_table));
            } else {
                memcpy(&awb_sns_dft->agc_tbl, &g_gc4602_awb_agc_table, sizeof(xmedia_isp_awb_agc_table));
            }
            break;
    }

    awb_sns_dft->init_rgain      = g_gc4602_wb_gain[dev][SENSOR_AWB_CHN_GIAN_R];
    awb_sns_dft->init_ggain      = g_gc4602_wb_gain[dev][SENSOR_AWB_CHN_GIAN_G];
    awb_sns_dft->init_bgain      = g_gc4602_wb_gain[dev][SENSOR_AWB_CHN_GIAN_B];
    awb_sns_dft->sample_rgain    = g_gc4602_sample_r_gain[dev];
    awb_sns_dft->sample_bgain    = g_gc4602_sample_b_gain[dev];
    awb_sns_dft->awb_runinterval = 4;

    for (i = 0; i < XMEDIA_ISP_CCM_MATRIX_SIZE; i++) {
        awb_sns_dft->init_ccm[i] = g_gc4602_init_ccm[dev][i];
    }
    return XMEDIA_SUCCESS;
}

// standby 建议在vblank区间操作, 否则resume后图像效果有概率异常.
xmedia_s32 gc4602_standby(xmedia_u32 dev)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    SENSOR_CHECK_DEV_RETURN(dev);

    ret |= gc4602_write_reg(dev, 0x0100, 0x00);
    ret |= gc4602_write_reg(dev, 0x0a22, 0x01);
    ret |= gc4602_write_reg(dev, 0x02ce, 0x40);
    ret |= gc4602_write_reg(dev, 0x0245, 0x00);
    ret |= gc4602_write_reg(dev, 0x0331, 0x00);
    ret |= gc4602_write_reg(dev, 0x0a27, 0x00);
    ret |= gc4602_write_reg(dev, 0x0a22, 0x00);
    ret |= gc4602_write_reg(dev, 0x0a38, 0x00);

    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "gc4602_write_reg failed\n");
        return XMEDIA_FAILURE;
    }

    SENSOR_PRINT("dev[%d]-standby success.\n", dev);
    return XMEDIA_SUCCESS;
}

SENSOR_PRIORITY_FUNC xmedia_s32 gc4602_resume(xmedia_u32 dev)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    SENSOR_CHECK_DEV_RETURN(dev);

    ret |= gc4602_write_reg(dev, 0x0a38, 0x05);
    ret |= gc4602_write_reg(dev, 0x0a22, 0x17);
    ret |= gc4602_write_reg(dev, 0x0a27, 0x0b);
    ret |= gc4602_write_reg(dev, 0x0331, 0x07);
    ret |= gc4602_write_reg(dev, 0x0245, 0xd9);
    ret |= gc4602_write_reg(dev, 0x02ce, 0x45);
    ret |= gc4602_write_reg(dev, 0x0a22, 0x17);
    ret |= gc4602_write_reg(dev, 0x0100, 0x09);
    ret |= gc4602_write_reg(dev, 0x0336, 0x01);
    ret |= gc4602_write_reg(dev, 0x0336, 0x00);

    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "gc4602_write_reg failed\n");
        return XMEDIA_FAILURE;
    }

    SENSOR_PRINT("dev[%d]-resume success.\n", dev);
    return XMEDIA_SUCCESS;
}

SENSOR_PRIORITY_FUNC static xmedia_s32 gc4602_config_init_param(xmedia_u32 dev)
{
    xmedia_u32      i;
    sensor_context *gc4602_ctx   = XMEDIA_NULL;
    xmedia_s32      ret          = XMEDIA_SUCCESS;
    xmedia_u32      reg_data_sum = 0;

    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    // exceptional process for AE unregister
    for (i = 0; i < gc4602_ctx->regs_info[SENSOR_CUR_FRAME].reg_num; i++) {
        reg_data_sum += gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].data;
    }

    if (reg_data_sum == 0) {
        return XMEDIA_SUCCESS;
    }

    for (i = 0; i < gc4602_ctx->regs_info[SENSOR_CUR_FRAME].reg_num; i++) {
        ret |= gc4602_write_reg(dev, gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].reg_addr,
                                gc4602_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].data);
    }
    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d] config init param failed!\n", dev);
    }
    return XMEDIA_SUCCESS;
}

SENSOR_PRIORITY_FUNC xmedia_s32 gc4602_start(xmedia_u32 dev)
{
    xmedia_s32      ret;
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    if (gc4602_ctx->init_mode == XMEDIA_SENSOR_INIT_MODE_NORMAL) {
        ret = gc4602_init_image(dev, gc4602_ctx->img_mode, gc4602_ctx->work_mode);
        SENSOR_CHECK_RET_RETURN(ret);
    }

    gc4602_delay_ms(10);
    ret = gc4602_config_init_param(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = gc4602_set_mirror_flip(dev, gc4602_ctx->mirror_en, gc4602_ctx->flip_en);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

xmedia_s32 gc4602_stop(xmedia_u32 dev)
{
    xmedia_s32 ret;

    SENSOR_CHECK_DEV_RETURN(dev);
    ret = gc4602_standby(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

SENSOR_PRIORITY_FUNC static xmedia_s32 gc4602_search_dev(xmedia_u32 pipe, xmedia_u32 *dev)
{
    xmedia_u32 index;

    SENSOR_CHECK_PTR_RETURN(dev);

    for (index = 0; index < XMEDIA_SENSOR_DEV_MAX_NUM; index++) {
        if (g_gc4602_dev_map[index] == SENSOR_DEV_INVALID) {
            g_gc4602_dev_map[index] = pipe;
            *dev                    = index;
            return XMEDIA_SUCCESS;
        }
    }
    SENSOR_TRACE(MODULE_DBG_ERR, "all sensor dev are registered!\n");
    return XMEDIA_ERRCODE_BINDED;
}

SENSOR_PRIORITY_FUNC static xmedia_s32 gc4602_match_dev(xmedia_u32 pipe, xmedia_u32 *dev)
{
    xmedia_u32 index;

    SENSOR_CHECK_PTR_RETURN(dev);

    for (index = 0; index < XMEDIA_SENSOR_DEV_MAX_NUM; index++) {
        if (g_gc4602_dev_map[index] == pipe) {
            *dev = index;
            return XMEDIA_SUCCESS;
        }
    }
    SENSOR_TRACE(MODULE_DBG_ERR, "There is no sensor dev to match pipe[%d]!\n", pipe);
    return XMEDIA_ERRCODE_NOT_BIND;
}

static xmedia_s32 gc4602_get_fps(xmedia_u32 dev, xmedia_float *fps, xmedia_float *min_fps, xmedia_float *max_fps)
{
    xmedia_s32      ret;
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(fps);
    SENSOR_CHECK_PTR_RETURN(min_fps);
    SENSOR_CHECK_PTR_RETURN(max_fps);
    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    ret = gc4602_get_min_fps(gc4602_ctx->img_mode, min_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = gc4602_get_max_fps(gc4602_ctx->img_mode, max_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    *fps = gc4602_ctx->fps;

    return XMEDIA_SUCCESS;
}

SENSOR_PRIORITY_FUNC static xmedia_s32 gc4602_init_register_func(xmedia_sensor_register_info *info)
{
    SENSOR_CHECK_PTR_RETURN(info);

    memcpy(info->sensor_name, gc4602_NAME, sizeof(gc4602_NAME));

    // Called by user
    info->isp_func.pfn_sensor_get_property   = gc4602_get_property;
    info->isp_func.pfn_sensor_set_work_mode  = gc4602_set_work_mode;
    info->isp_func.pfn_sensor_set_mipi_lanes = gc4602_set_mipi_lanes;
    info->isp_func.pfn_sensor_mirror         = gc4602_mirror;
    info->isp_func.pfn_sensor_flip           = gc4602_flip;
    info->isp_func.pfn_sensor_set_bus_info   = gc4602_set_bus_info;
    info->isp_func.pfn_sensor_set_dev_addr   = gc4602_set_dev_addr;
    info->isp_func.pfn_sensor_set_init_param = gc4602_set_init_param;
    info->isp_func.pfn_sensor_start          = gc4602_start;
    info->isp_func.pfn_sensor_stop           = gc4602_stop;
    info->isp_func.pfn_sensor_standby        = gc4602_standby;
    info->isp_func.pfn_sensor_resume         = gc4602_resume;
    info->isp_func.pfn_sensor_write_reg      = gc4602_write_reg;
    info->isp_func.pfn_sensor_read_reg       = gc4602_read_reg;

    // called by ISP
    info->isp_func.pfn_sensor_init                = gc4602_init;
    info->isp_func.pfn_sensor_exit                = gc4602_exit;
    info->isp_func.pfn_sensor_set_attr            = gc4602_set_attr;
    info->isp_func.pfn_sensor_get_isp_default     = gc4602_get_isp_default;
    info->isp_func.pfn_sensor_get_isp_black_level = gc4602_get_isp_black_level;
    info->isp_func.pfn_sensor_get_reg_info        = gc4602_get_reg_info;
    info->isp_func.pfn_sensor_get_bayer_pattern   = gc4602_get_bayer_pattern;
    info->isp_func.pfn_sensor_get_capability      = gc4602_get_capability;
    info->isp_func.pfn_sensor_get_dev_addr        = gc4602_get_dev_addr;
    info->isp_func.pfn_sensor_get_fps             = gc4602_get_fps;
    info->isp_func.pfn_sensor_get_trig_attr       = gc4602_get_trig_attr;

    // AE
    info->ae_func.pfn_sensor_get_ae_default     = gc4602_get_ae_default;
    info->ae_func.pfn_sensor_set_fps            = gc4602_set_fps;
    info->ae_func.pfn_sensor_set_slow_framerate = gc4602_set_slow_framerate;
    info->ae_func.pfn_sensor_get_max_inttime    = gc4602_get_max_inttime;
    info->ae_func.pfn_sensor_update_inttime     = gc4602_update_inttime;
    info->ae_func.pfn_sensor_calc_again         = gc4602_calc_again;
    info->ae_func.pfn_sensor_calc_dgain         = gc4602_calc_dgain;
    info->ae_func.pfn_sensor_update_gains       = gc4602_update_gains;
    info->ae_func.pfn_sensor_set_ae_wdr_attr    = gc4602_set_ae_wdr_attr;

    // AWB
    info->awb_func.pfn_sensor_get_awb_default = gc4602_get_awb_default;

    return XMEDIA_SUCCESS;
}

SENSOR_PRIORITY_FUNC xmedia_s32 gc4602_register(xmedia_u32 pipe)
{
    xmedia_s32                  ret;
    xmedia_u32                  dev;
    xmedia_sensor_register_info info;

    SENSOR_CHECK_PIPE_RETURN(pipe);

    ret = gc4602_search_dev(pipe, &dev);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = gc4602_ctx_init(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    memset(&info, 0, sizeof(xmedia_sensor_register_info));
    info.dev_id = dev;
    ret         = gc4602_init_register_func(&info);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = xmedia_isp_register_sensor(pipe, &info);
    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "gc4602 register failed! error code = %d.\n", ret);
        return ret;
    }
    return XMEDIA_SUCCESS;
}

xmedia_s32 gc4602_unregister(xmedia_u32 pipe)
{
    xmedia_s32      ret;
    xmedia_u32      dev;
    sensor_context *gc4602_ctx = XMEDIA_NULL;

    SENSOR_CHECK_PIPE_RETURN(pipe);
    ret = gc4602_match_dev(pipe, &dev);
    SENSOR_CHECK_RET_RETURN(ret);

    GC4602_GET_CTX(dev, gc4602_ctx);
    SENSOR_CHECK_PTR_RETURN(gc4602_ctx);

    if (gc4602_ctx->init == XMEDIA_TRUE) {
        SENSOR_PRINT("Operation not allowed, please EXIT at first!\n");
        return XMEDIA_ERRCODE_NOT_PERMITTED;
    }

    ret = xmedia_isp_unregister_sensor(pipe, dev);
    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "GC4602 unregister function failed!\n");
        return ret;
    }
    gc4602_ctx_exit(dev);
    g_gc4602_dev_map[dev] = SENSOR_DEV_INVALID;

    return XMEDIA_SUCCESS;
}
