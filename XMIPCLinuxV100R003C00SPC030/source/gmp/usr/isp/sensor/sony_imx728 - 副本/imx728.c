#include <stdlib.h>
#include <string.h>
#include "imx728.h"
#include "imx728_ctrl.h"
#include "imx728_ex.h"

#define IMX728_NAME "IMX728"
#define IMX728_SPECS_MAX_NUM 2

#define IMX728_8M_BIT_RATE_LINEAR 1440
#define IMX728_8M_BIT_RATE_WDR    1440

#ifdef __linux__
#define IMX728_ISP_DEFAULT_SUPPORT
#endif

// #define SUPPORT_DEBUG

#ifdef SUPPORT_DEBUG
    // #define DEBUG(...) printf(__VA_ARGS__);
    #define DEBUG(...)
#else
    #define DEBUG(...)
#endif

#define IMX728_RES_IS_1080P(w, h) ((w) == 3840 && (h) == 2160)

#define high_2bits(x) (((x) & 0x300) >> 8)

#define IMX728_ERR_MODE_PRINT(sensor_image_mode)                                                                       \
    do {                                                                                                               \
        SENSOR_TRACE(MODULE_DBG_ERR, "Not support! Width:%d, Height:%d, WDRMode:%d\n", sensor_image_mode->width,       \
                     sensor_image_mode->height, sensor_image_mode->wdr_mode);                                          \
    } while (0)

#define IS_LINE_WDR_MODE(mode)      (((mode) == XMEDIA_VIDEO_WDR_MODE_BUILT_IN) ||  \
        ((mode) == XMEDIA_VIDEO_WDR_MODE_3TO1_LINE) || ((mode) == XMEDIA_VIDEO_WDR_MODE_4TO1_LINE))

imx728_state_s g_imx728_state[XMEDIA_SENSOR_DEV_MAX_NUM]     = {{0}};
xmedia_isp_ae_wdr_mode m_wdr_mode[XMEDIA_SENSOR_DEV_MAX_NUM] = { [0 ... XMEDIA_SENSOR_DEV_MAX_NUM - 1] = 0 };

sensor_context *g_imx728_ctx[XMEDIA_SENSOR_DEV_MAX_NUM] = { XMEDIA_NULL };
#define IMX728_SET_CTX(dev, ctx) g_imx728_ctx[dev] = ctx

static xmedia_s32 g_imx728_dev_map[XMEDIA_SENSOR_DEV_MAX_NUM]  =
                                                        { [0 ... XMEDIA_SENSOR_DEV_MAX_NUM - 1] = SENSOR_DEV_INVALID };
static xmedia_u32 g_lines_per_500ms[XMEDIA_SENSOR_DEV_MAX_NUM]      = { 0 };
static xmedia_u32 g_imx728_exposure[XMEDIA_SENSOR_DEV_MAX_NUM]      = { 0 };
static xmedia_u16 g_imx728_sample_r_gain[XMEDIA_SENSOR_DEV_MAX_NUM] = { 0 };
static xmedia_u16 g_imx728_sample_b_gain[XMEDIA_SENSOR_DEV_MAX_NUM] = { 0 };
static xmedia_u16 g_imx728_wb_gain[XMEDIA_SENSOR_DEV_MAX_NUM][SENSOR_AWB_CHN_GIAN_MAX_NUM] = { { 0 } };

// Rgain and Bgain of the golden sample
#define GOLDEN_RGAIN 0
#define GOLDEN_BGAIN 0

/* AWB default parameter and function */
#define CALIBRATE_STATIC_WB_R_GAIN  445
#define CALIBRATE_STATIC_WB_GR_GAIN 256
#define CALIBRATE_STATIC_WB_GB_GAIN 256
#define CALIBRATE_STATIC_WB_B_GAIN  669

/* Calibration results for Auto WB Planck */
#define CALIBRATE_AWB_P1 100
#define CALIBRATE_AWB_P2 37
#define CALIBRATE_AWB_Q1 (-118)
#define CALIBRATE_AWB_A1 204157
#define CALIBRATE_AWB_B1 128
#define CALIBRATE_AWB_C1 (-140493)



#define GAIN_NODE_NUM    240
#define DGAIN_NODE_NUM   280
#define AGAIN_NODE_NUM 101

static const xmedia_u32 g_again_table[] = {
1024,  1036,  1048,  1060,  1072,  1085,  1097,  1110,  1123,  1136,  
1149,  1162,  1176,  1189,  1203,  1217,  1231,  1245,  1260,  1274,  
1289,  1304,  1319,  1334,  1350,  1366,  1381,  1397,  1414,  1430,  
1446,  1463,  1480,  1497,  1515,  1532,  1550,  1568,  1586,  1604,  
1623,  1642,  1661,  1680,  1699,  1719,  1739,  1759,  1780,  1800,  
1821,  1842,  1863,  1885,  1907,  1929,  1951,  1974,  1997,  2020,  
2043,  2067,  2091,  2115,  2139,  2164,  2189,  2215,  2240,  2266,  
2292,  2319,  2346,  2373,  2400,  2428,  2456,  2485,  2514,  2543,  
2572,  2602,  2632,  2663,  2693,  2725,  2756,  2788,  2820,  2853,    
2886,  2919,  2953,  2987,  3022,  3057,  3092,  3128,  3164,  3201,  
3238,  3276,  3314,  3352,  3391,  3430,  3470,  3510,  3551,  3592,  
3633,  3675,  3718,  3761,  3805,  3849,  3893,  3938,  3984,  4030,  
4077,  4124,  4172,  4220,  4269,  4318,  4368,  4419,  4470,  4522,  
4574,  4627,  4681,  4735,  4790,  4845,  4901,  4958,  5015,  5073,  
5132,  5192,  5252,  5313,  5374,  5436,  5499,  5563,  5627,  5692,  
5758,  5825,  5893,  5961,  6030,  6100,  6170,  6242,  6314,  6387,  
6461,  6536,  6611,  6688,  6766,  6844,  6923,  7003,  7084,  7166,  
7249,  7333,  7418,  7504,  7591,  7679,  7768,  7858,  7949,  8041,  
8134,  8228,  8323,  8420,  8517,  8616,  8716,  8817,  8919,  9022,  
9126,  9232,  9339,  9447,  9557,  9667,  9779,  9892,  10007,  10123,  
10240,  10359,  10479,  10600,  10723,  10847,  10972,  11099,  11228,  11358,  
11489,  11623,  11757,  11893,  12031,  12170,  12311,  12454,  12598,  12744,  
12891,  13041,  13192,  13344,  13499,  13655,  13813,  13973,  14135,  14299,  
14464,  14632,  14801,  14973,  15146,  15321,  15499,  15678,  15860,  16044,  
16229,  16800,  17390,  18001,  18634,  19289,  19966,  20668,  21394,  22146,  
22925,  23730,  24564,  25427,  26321,  27246,  28203,  29194,  30220,  31282,  32382 };


// static const xmedia_u32 g_gain_table[GAIN_NODE_NUM] = {
static const xmedia_u32 g_dgain_table[] = {
1024,    1036,    1048,    1060,    1072,    1085,    1097,    1110,    1123,    1136,  
1149,    1162,    1176,    1189,    1203,    1217,    1231,    1245,    1260,    1274,  
1289,    1304,    1319,    1334,    1350,    1366,    1381,    1397,    1414,    1430,  
1446,    1463,    1480,    1497,    1515,    1532,    1550,    1568,    1586,    1604,  
1623,    1642,    1661,    1680,    1699,    1719,    1739,    1759,    1780,    1800,  
1821,    1842,    1863,    1885,    1907,    1929,    1951,    1974,    1997,    2020,  
2043,    2067,    2091,    2115,    2139,    2164,    2189,    2215,    2240,    2266,  
2292,    2319,    2346,    2373,    2400,    2428,    2456,    2485,    2514,    2543,  
2572,    2602,    2632,    2663,    2693,    2725,    2756,    2788,    2820,    2853,  
2886,    2919,    2953,    2987,    3022,    3057,    3092,    3128,    3164,    3201,  
3238,    3276,    3314,    3352,    3391,    3430,    3470,    3510,    3551,    3592,  
3633,    3675,    3718,    3761,    3805,    3849,    3893,    3938,    3984,    4030,  
4077,    4124,    4172,    4220,    4269,    4318,    4368,    4419,    4470,    4522,  
4574,    4627,    4681,    4735,    4790,    4845,    4901,    4958,    5015,    5073,  
5132,    5192,    5252,    5313,    5374,    5436,    5499,    5563,    5627,    5692,  
5758,    5825,    5893,    5961,    6030,    6100,    6170,    6242,    6314,    6387,  
6461,    6536,    6611,    6688,    6766,    6844,    6923,    7003,    7084,    7166,  
7249,    7333,    7418,    7504,    7591,    7679,    7768,    7858,    7949,    8041,  
8134,    8228,    8323,    8420,    8517,    8616,    8716,    8817,    8919,    9022,  
9126,    9232,    9339,    9447,    9557,    9667,    9779,    9892,    10007,   10123,  
10240,   10359,   10479,   10600,   10723,   10847,   10972,   11099,   11228,   11358,  
11489,   11623,   11757,   11893,   12031,   12170,   12311,   12454,   12598,   12744,  
12891,   13041,   13192,   13344,   13499,   13655,   13813,   13973,   14135,   14299,  
14464,   14632,   14801,   14973,   15146,   15321,   15499,   15678,   15860,   16044,  
16229,   16417,   16607,   16800,   16994,   17191,   17390,   17591,   17795,   18001,  
18210,   18420,   18634,   18850,   19068,   19289,   19512,   19738,   19966,   20198,  
20431,   20668,   20907,   21149,   21394,   21642,   21893,   22146,   22403,   22662,  
22925,   23190,   23458,   23730,   24005,   24283,   24564,   24848,   25136,   25427,  
25722,   26020,   26321,   26626,   26934,   27246,   27561,   27880,   28203,   28530,  
28860,   29194,   29532,   29874,   30220,   30570,   30924,   31282,   31645,   32011,  
32382,   32757,   33136,   33520,   33908,   34300,   34698,   35099,   35506,   35917,  
36333,   36754,   37179,   37610,   38045,   38486,   38931,   39382,   39838,   40300,  
40766,   41238,   41716,   42199,   42687,   43182,   43682,   44188,   44699,   45217,  
45740,   46270,   46806,   47348,   47896,   48451,   49012,   49579,   50153,   50734,  
51322,   51916,   52517,   53125,   53740,   54363,   54992,   55629,   56273,   56925,  
57584,   58251,   58925,   59607,   60298,   60996,   61702,   62417,   63139,   63870,  
64610,   65358,   66115,   66881,   67655,   68438,   69231,   70033,   70843,   71664,  
72494,   73333,   74182,   75041,   75910,   76789,   77678,   78578,   79488,   80408,  
81339,   82281,   83234,   84198,   85173,   86159,   87157,   88166,   89187,   90219,  
91264,   92321,   93390,   94471,   95565,   96672,   97791,   98924,   100069,  101228,  
102400,  103586,  104785,  105999,  107226,  108468,  109724,  110994,  112279,  113580,  
114895,  116225,  117571,  118932,  120310,  121703,  123112,  124537,  125980,  127438,  
128914,  130407,  131917,  133444,  134989,  136553,  138134,  139733,  141351,  142988,  
144644,  146319,  148013,  149727,  151461,  153215,  154989,  156783,  158599,  160435,  
162293,  164172,  166073,  167996,  169942,  171910,  173900,  175914,  177951,  180011,  
182096,  184204,  186337,  188495,  190678,  192886,  195119,  197379,  199664,  201976,  
204315,  206681,  209074,  211495,  213944,  216421,  218927,  221462,  224027,  226621,  
229245,  231900,  234585,  237301,  240049,  242829,  245640,  248485,  251362,  254273,  257217
};

static const xmedia_sensor_property g_imx728_property[IMX728_SPECS_MAX_NUM] = {
    {
        // width, height, wdr_mode
        3840, 2160, XMEDIA_VIDEO_WDR_MODE_NONE,
        // wdr_format, max_fps, input_clock
        XMEDIA_VIDEO_WDR_FMT_VC, 30, XMEDIA_SENSOR_CLOCK_FREQ_24MHZ,
        // output_intf, pixel_format, bit_width
        XMEDIA_INTF_TYPE_MIPI_CSI, XMEDIA_VIDEO_PIXEL_FMT_RAW, XMEDIA_VIDEO_DATA_WIDTH_12,
        // bayer_format - mirror&flip /mirror /flip /normal
        { XMEDIA_VIDEO_BAYER_FMT_RGGB, XMEDIA_VIDEO_BAYER_FMT_RGGB,
          XMEDIA_VIDEO_BAYER_FMT_RGGB, XMEDIA_VIDEO_BAYER_FMT_RGGB },
        // vcid, bit_rate (TODO: bit_rate to be confirmed)
        { 0 }, IMX728_8M_BIT_RATE_LINEAR,
    },
    {
        // width, height, wdr_mode
        3840, 2160, XMEDIA_VIDEO_WDR_MODE_BUILT_IN,
        // wdr_format, max_fps, input_clock
        XMEDIA_VIDEO_WDR_FMT_VC, 30, XMEDIA_SENSOR_CLOCK_FREQ_24MHZ,
        // output_intf, pixel_format,  bit_width
        XMEDIA_INTF_TYPE_MIPI_CSI, XMEDIA_VIDEO_PIXEL_FMT_RAW, XMEDIA_VIDEO_DATA_WIDTH_12,
        // bayer_format - mirror&flip /mirror /flip /normal
        { XMEDIA_VIDEO_BAYER_FMT_RGGB, XMEDIA_VIDEO_BAYER_FMT_RGGB,
          XMEDIA_VIDEO_BAYER_FMT_RGGB, XMEDIA_VIDEO_BAYER_FMT_RGGB },
        // vcid, bit_rate (TODO: bit_rate to be confirmed)
        { 0, 1 }, IMX728_8M_BIT_RATE_WDR,
    },
};

static const xmedia_sensor_capability g_imx728_capability = {
    .max_width  = 3840,
    .max_height = 2160,
    .max_fps    = 30,

    .output_intf = XMEDIA_INTF_TYPE_MIPI_CSI,
    .wdr_mode    = XMEDIA_VIDEO_WDR_MODE_NONE,
    .init_mclk   = XMEDIA_SENSOR_CLOCK_FREQ_24MHZ,
    .wdr_format  = XMEDIA_VIDEO_WDR_FMT_DOL,
    .bit_width   = XMEDIA_VIDEO_DATA_WIDTH_12,
    .reset_time  = 200, // TODO: 待后续确认复位所需时间

    .slave_mode_supported = XMEDIA_FALSE,
    .mipi_lanes_supported = XMEDIA_SENSOR_MIPI_LANES_4L,

    .standby_info = {
        .standby_supported = XMEDIA_FALSE,
        .addr_byte_num     = IMX728_ADDR_BYTE,
        .data_byte_num     = IMX728_DATA_BYTE,
        .reg_num           = 2,
        .reg_addr          = { 0x3000 },
        .data_standby      = { 0x01 },
        .data_resume       = { 0x00 },
    },
};

static xmedia_s32 imx728_ctx_init(xmedia_u32 dev)
{
    sensor_context *imx728_ctx = XMEDIA_NULL;

    IMX728_GET_CTX(dev, imx728_ctx);
    if (imx728_ctx != XMEDIA_NULL) {
        SENSOR_TRACE(MODULE_DBG_ERR, " sensor-[%d] ctx already malloc!\n", dev);
        return XMEDIA_ERRCODE_EXIST;
    }

    imx728_ctx = (sensor_context *)malloc(sizeof(sensor_context));
    if (imx728_ctx == XMEDIA_NULL) {
        SENSOR_TRACE(MODULE_DBG_ERR, " sensor-[%d] ctx malloc memory failed!\n", dev);
        return XMEDIA_ERRCODE_NOT_ENOUGH_MEMORY;
    }

    memset(imx728_ctx, 0, sizeof(sensor_context));

    imx728_ctx->i2c_addr         = IMX728_I2C_ADDR;
    imx728_ctx->lanes            = XMEDIA_SENSOR_MIPI_LANES_4L;
    imx728_ctx->work_mode        = XMEDIA_SENSOR_WORK_MODE_NORMAL;
    imx728_ctx->bus_info.i2c_dev = SENSOR_I2C_INVALID;
    imx728_ctx->size.width       = 3840;
    imx728_ctx->size.height      = 2160;
    imx728_ctx->fps = g_imx728_property[0].max_fps;
    imx728_ctx->wdr_mode         = XMEDIA_VIDEO_WDR_MODE_NONE;

    imx728_ctx->img_mode             = IMX728_8M_12BIT_LINEAR_MODE;
    imx728_ctx->fl_std               = IMX728_VMAX_8M30_LINEAR;
    imx728_ctx->fl[SENSOR_CUR_FRAME] = IMX728_VMAX_8M30_LINEAR;
    imx728_ctx->fl[SENSOR_PRE_FRAME] = IMX728_VMAX_8M30_LINEAR;
    IMX728_SET_CTX(dev, imx728_ctx);

    return XMEDIA_SUCCESS;
}

static xmedia_void imx728_ctx_exit(xmedia_u32 dev)
{
    sensor_context *imx728_ctx = XMEDIA_NULL;

    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_FREE(imx728_ctx);
    IMX728_SET_CTX(dev, XMEDIA_NULL);
}

static xmedia_s32 imx728_get_property(xmedia_u32 dev, xmedia_sensor_property *property)
{
    xmedia_u8       i;
    sensor_context *imx728_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(property);
    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    for (i = 0; i < IMX728_SPECS_MAX_NUM; i++) {
        if (g_imx728_property[i].width == imx728_ctx->size.width &&
            g_imx728_property[i].height == imx728_ctx->size.height &&
            g_imx728_property[i].wdr_mode == imx728_ctx->wdr_mode) {
            memcpy(property, &g_imx728_property[i], sizeof(xmedia_sensor_property));
            return XMEDIA_SUCCESS;
        }
    }
    SENSOR_TRACE(MODULE_DBG_ERR, "Not support! Width: %d, Height: %d, Wdr_mode: %d !\n",
                    imx728_ctx->size.width, imx728_ctx->size.height, imx728_ctx->wdr_mode);

    return XMEDIA_ERRCODE_NOT_SUPPORT;
}

static xmedia_s32 imx728_set_work_mode(xmedia_u32 dev, xmedia_sensor_work_mode work_mode)
{
    sensor_context *imx728_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    if (work_mode != XMEDIA_SENSOR_WORK_MODE_NORMAL) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Sensor work mode param invalid!\n");
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    imx728_ctx->work_mode = work_mode;
    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx728_set_mipi_lanes(xmedia_u32 dev, xmedia_sensor_mipi_lanes mipi_lanes)
{
    sensor_context *imx728_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    if (mipi_lanes != XMEDIA_SENSOR_MIPI_LANES_4L) {
        SENSOR_TRACE(MODULE_DBG_ERR, "No support mipi lanes [%d]! \n", mipi_lanes);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    imx728_ctx->lanes = mipi_lanes;
    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx728_set_bus_info(xmedia_u32 dev, const xmedia_sensor_commbus *sns_bus_info)
{
    sensor_context *imx728_ctx      = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(sns_bus_info);
    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    if (sns_bus_info->type == XMEDIA_SENSOR_BUS_TYPE_I2C) {
        imx728_ctx->bus_info.i2c_dev = sns_bus_info->i2c_dev;
    } else if (sns_bus_info->type == XMEDIA_SENSOR_BUS_TYPE_SPI) {
        imx728_ctx->bus_info.spi_info.spi_dev = sns_bus_info->spi_info.spi_dev;
        imx728_ctx->bus_info.spi_info.spi_cs  = sns_bus_info->spi_info.spi_cs;
    } else {
        SENSOR_TRACE(MODULE_DBG_ERR,
                     "Not support [%d], the value of bus type is {%d-i2c, %d-spi}, please check input type!\n",
                     sns_bus_info->type, XMEDIA_SENSOR_BUS_TYPE_I2C, XMEDIA_SENSOR_BUS_TYPE_SPI);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return XMEDIA_SUCCESS;
}

// one i2c dev shared by multiple sensors
static xmedia_s32 imx728_set_dev_addr(xmedia_u32 dev, xmedia_u32 slave_addr)
{
    xmedia_s32      ret;
    sensor_context *imx728_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    imx728_ctx->i2c_addr = slave_addr;
    ret = imx728_set_slave_addr(dev, slave_addr);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx728_get_dev_addr(xmedia_u32 dev, xmedia_u32 *slave_addr)
{
    sensor_context *imx728_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(slave_addr);
    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    *slave_addr = imx728_ctx->i2c_addr;
    return XMEDIA_SUCCESS;
}


static xmedia_s32 imx728_init(xmedia_u32 dev, xmedia_sensor_init_mode init_mode)
{
    xmedia_s32      ret;
    sensor_context *imx728_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    imx728_ctx->init_mode = init_mode;

    ret = imx728_i2c_init(dev,imx728_ctx->bus_info.i2c_dev, imx728_ctx->i2c_addr);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

// new added
static xmedia_s32 imx728_exit(xmedia_u32 dev)
{
    xmedia_s32      ret;
    sensor_context *imx728_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    ret = imx728_i2c_exit(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;

}

static xmedia_s32 imx728_mirror(xmedia_u32 dev, xmedia_bool mirror_en)
{
    xmedia_s32      ret;
    sensor_context *imx728_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    imx728_ctx->mirror_en = mirror_en;
    ret = imx728_set_mirror_flip(dev, mirror_en, imx728_ctx->flip_en);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx728_flip(xmedia_u32 dev, xmedia_bool flip_en)
{
    xmedia_s32      ret;
    sensor_context *imx728_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    imx728_ctx->flip_en = flip_en;
    ret = imx728_set_mirror_flip(dev, imx728_ctx->mirror_en, flip_en);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx728_set_image_mode(sensor_context *imx728_ctx, xmedia_u8 *image_mode,
                                        const xmedia_sensor_attr *sns_attr,xmedia_u32 dev)
{
     SENSOR_CHECK_PTR_RETURN(sns_attr);
     SENSOR_CHECK_PTR_RETURN(image_mode);

    if (imx728_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_NONE) {
        if (IMX728_RES_IS_1080P(sns_attr->width, sns_attr->height)) {
            *image_mode           = IMX728_8M_12BIT_LINEAR_MODE;
             imx728_ctx->fl_std   = IMX728_VMAX_8M30_LINEAR;
             g_imx728_state[dev].hcg = 0x1;

        } else {
            IMX728_ERR_MODE_PRINT(sns_attr);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
        }
    } else if (imx728_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_BUILT_IN) {
        if (IMX728_RES_IS_1080P(sns_attr->width, sns_attr->height)) {
            *image_mode           = IMX728_8M_10BIT_WDR_MODE;
             imx728_ctx->fl_std   = IMX728_VMAX_8M30_WDR * 2;
             g_imx728_state[dev].hcg = 0x1;
             g_imx728_state[dev].brl = 2210;

        } else {
            IMX728_ERR_MODE_PRINT(sns_attr);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
        }
    } else {
        IMX728_ERR_MODE_PRINT(sns_attr);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    imx728_ctx->size.width  = sns_attr->width;
    imx728_ctx->size.height = sns_attr->height;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx728_set_wdr_mode(xmedia_u32 dev, xmedia_u8 wdr_mode)
{
    sensor_context  *imx728_ctx = XMEDIA_NULL;

    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    switch (wdr_mode) {
        case XMEDIA_VIDEO_WDR_MODE_NONE:
            imx728_ctx->wdr_mode = XMEDIA_VIDEO_WDR_MODE_NONE;
            SENSOR_PRINT("linear mode\n");
            break;

        case XMEDIA_VIDEO_WDR_MODE_BUILT_IN:
            imx728_ctx->wdr_mode = XMEDIA_VIDEO_WDR_MODE_BUILT_IN;
            SENSOR_PRINT("XMEDIA_VIDEO_WDR_MODE_BUILT_IN >30fps)\n");
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "NOT support this mode!\n");
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }
    memset(imx728_ctx->wdr_int_time, 0, sizeof(imx728_ctx->wdr_int_time));

    return XMEDIA_SUCCESS;
}

// static xmedia_void imx728_init_common_reg_info(sensor_context *imx728_ctx)
// {
//     // imx728_ctx->regs_info[0].i2c_data[IMX728_REG_SHR0_H].delay_frame_num = 2;
//     // imx728_ctx->regs_info[0].i2c_data[IMX728_REG_SHR0_H].reg_addr        = IMX728_REG_ADDR_SHR0_H;
//     // imx728_ctx->regs_info[0].i2c_data[IMX728_REG_SHR0_M].delay_frame_num = 2;
//     // imx728_ctx->regs_info[0].i2c_data[IMX728_REG_SHR0_M].reg_addr        = IMX728_REG_ADDR_SHR0_M;
//     // imx728_ctx->regs_info[0].i2c_data[IMX728_REG_SHR0_L].delay_frame_num = 2;
//     // imx728_ctx->regs_info[0].i2c_data[IMX728_REG_SHR0_L].reg_addr        = IMX728_REG_ADDR_SHR0_L;
//     // imx728_ctx->regs_info[0].i2c_data[IMX728_REG_GAIN].delay_frame_num = 2;
//     // imx728_ctx->regs_info[0].i2c_data[IMX728_REG_GAIN].reg_addr        = IMX728_REG_ADDR_GAIN;
//     // imx728_ctx->regs_info[0].i2c_data[IMX728_REG_HCG].delay_frame_num  = 1;
//     // imx728_ctx->regs_info[0].i2c_data[IMX728_REG_HCG].reg_addr         = IMX728_REG_ADDR_HCG;
//     // imx728_ctx->regs_info[0].i2c_data[IMX728_REG_VMAX_H].delay_frame_num = 2;
//     // imx728_ctx->regs_info[0].i2c_data[IMX728_REG_VMAX_H].reg_addr        = IMX728_REG_ADDR_VMAX_H;
//     // imx728_ctx->regs_info[0].i2c_data[IMX728_REG_VMAX_M].delay_frame_num = 2;
//     // imx728_ctx->regs_info[0].i2c_data[IMX728_REG_VMAX_M].reg_addr        = IMX728_REG_ADDR_VMAX_M;
//     // imx728_ctx->regs_info[0].i2c_data[IMX728_REG_VMAX_L].delay_frame_num = 2;
//     // imx728_ctx->regs_info[0].i2c_data[IMX728_REG_VMAX_L].reg_addr        = IMX728_REG_ADDR_VMAX_L;
//     return;
// }



static xmedia_s32 imx728_init_reg_info(xmedia_u32 dev)
{
    xmedia_u32      i;
    sensor_context *imx728_ctx  = XMEDIA_NULL;

    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    imx728_ctx->regs_info[0].com_bus.i2c_dev        = imx728_ctx->bus_info.i2c_dev;
    imx728_ctx->regs_info[0].cfg_to_valid_delay_max = 2; // maximum delay valid frames
    //imx728_ctx->regs_info[SENSOR_CUR_FRAME].reg_num                = IMX728_LINEAR_REG_INFO_MAX_NUM;

    if (imx728_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_BUILT_IN) {
        imx728_ctx->regs_info[0].reg_num = IMX728_2TO1_WDR_REG_INFO_MAX_NUM;
        imx728_ctx->regs_info[0].cfg_to_valid_delay_max = 2;
    }

    for (i = 0; i < imx728_ctx->regs_info[0].reg_num; i++) {
        imx728_ctx->regs_info[0].i2c_data[i].update        = XMEDIA_TRUE;
        imx728_ctx->regs_info[0].i2c_data[i].dev_addr      = imx728_ctx->i2c_addr;
        imx728_ctx->regs_info[0].i2c_data[i].addr_byte_num = IMX728_ADDR_BYTE;
        imx728_ctx->regs_info[0].i2c_data[i].data_byte_num = IMX728_DATA_BYTE;
    }

    // init general register - The registers should init both in linear and 2to1 wdr mode
   
    // init 2to1 wdr mode Regs
    if (imx728_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_BUILT_IN) {
        // imx728_init_2to1_wdr_reg_info(imx728_ctx);
        // imx728_init_common_reg_info(imx728_ctx);

      imx728_ctx->regs_info[0].i2c_data[IMX728_EXPO_SP1_L_IDX].delay_frame_num = 0;
      imx728_ctx->regs_info[0].i2c_data[IMX728_EXPO_SP1_L_IDX].reg_addr = IMX728_EXPO_SP1_L_ADDR;
	  imx728_ctx->regs_info[0].i2c_data[IMX728_EXPO_SP1_H_IDX].delay_frame_num = 0;
      imx728_ctx->regs_info[0].i2c_data[IMX728_EXPO_SP1_H_IDX].reg_addr = IMX728_EXPO_SP1_H_ADDR;
	  imx728_ctx->regs_info[0].i2c_data[IMX728_EXPO_SP2_L_IDX].delay_frame_num = 0;
      imx728_ctx->regs_info[0].i2c_data[IMX728_EXPO_SP2_L_IDX].reg_addr = IMX728_EXPO_SP2_L_ADDR;
	  imx728_ctx->regs_info[0].i2c_data[IMX728_EXPO_SP2_H_IDX].delay_frame_num = 0;
      imx728_ctx->regs_info[0].i2c_data[IMX728_EXPO_SP2_H_IDX].reg_addr =IMX728_EXPO_SP2_H_ADDR;

    imx728_ctx->regs_info[0].i2c_data[IMX728_AGAIN_SP1HCG_L_IDX].delay_frame_num = 0;
    imx728_ctx->regs_info[0].i2c_data[IMX728_AGAIN_SP1HCG_L_IDX].reg_addr = IMX728_AGAIN_SP1HCG_L_ADDR;
	imx728_ctx->regs_info[0].i2c_data[IMX728_AGAIN_SP1HCG_H_IDX].delay_frame_num = 0;
    imx728_ctx->regs_info[0].i2c_data[IMX728_AGAIN_SP1HCG_H_IDX].reg_addr = IMX728_AGAIN_SP1HCG_H_ADDR;
   
    
    imx728_ctx->regs_info[0].i2c_data[IMX728_DGAIN_L_IDX].delay_frame_num = 0;
    imx728_ctx->regs_info[0].i2c_data[IMX728_DGAIN_L_IDX].reg_addr = IMX728_DGAIN_L_ADDR;
	imx728_ctx->regs_info[0].i2c_data[IMX728_DGAIN_H_IDX].delay_frame_num = 0;
    imx728_ctx->regs_info[0].i2c_data[IMX728_DGAIN_H_IDX].reg_addr = IMX728_DGAIN_H_ADDR;
    imx728_ctx->regs_info[0].i2c_data[IMX728_VMAX_L_IDX].delay_frame_num = 0;
    imx728_ctx->regs_info[0].i2c_data[IMX728_VMAX_L_IDX].reg_addr = IMX728_VMAX_L_ADDR;
	imx728_ctx->regs_info[0].i2c_data[IMX728_VMAX_H_IDX].delay_frame_num = 0;
    imx728_ctx->regs_info[0].i2c_data[IMX728_VMAX_H_IDX].reg_addr = IMX728_VMAX_H_ADDR;
	imx728_ctx->regs_info[0].i2c_data[IMX728_PAGE_IDX].delay_frame_num = 0;
    imx728_ctx->regs_info[0].i2c_data[IMX728_PAGE_IDX].reg_addr = IMX728_PAGE_ADDR;


   
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx728_set_attr(xmedia_u32 dev, const xmedia_sensor_attr *sns_attr)
{
    xmedia_s32      ret;
    sensor_context *imx728_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(sns_attr);
    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    // set wdr mode
    ret = imx728_set_wdr_mode(dev, sns_attr->wdr_mode);
    SENSOR_CHECK_RET_RETURN(ret);

    // set image mode
    ret = imx728_set_image_mode(imx728_ctx, &imx728_ctx->img_mode, sns_attr,dev);
    SENSOR_CHECK_RET_RETURN(ret);

    imx728_ctx->fl[SENSOR_CUR_FRAME] = imx728_ctx->fl_std;
    imx728_ctx->fl[SENSOR_PRE_FRAME] = imx728_ctx->fl[SENSOR_CUR_FRAME];

    ret = imx728_init_reg_info(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx728_get_isp_default(xmedia_u32 dev, xmedia_sensor_isp_default *isp_default)
{
        SENSOR_CHECK_DEV_RETURN(dev);
        SENSOR_CHECK_PTR_RETURN(isp_default);

        sensor_context *imx728_ctx = XMEDIA_NULL;

        IMX728_GET_CTX(dev, imx728_ctx);
        SENSOR_CHECK_PTR_RETURN(imx728_ctx);

        memset(isp_default, 0, sizeof(xmedia_sensor_isp_default));

    if (imx728_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_BUILT_IN) {
        isp_default->expander = &g_imx728_expander_attr;
     }

#ifdef IMX728_ISP_DEFAULT_SUPPORT
        //TO-DO: alg add param
        isp_default->blc         =  &g_imx728_blc;
        isp_default->bnr         =  &g_imx728_bnr;
        isp_default->clut_attr   = XMEDIA_NULL;
        isp_default->crosstalk   =  &g_imx728_crosstalk;
        isp_default->csc         =  &g_imx728_csc;
        isp_default->dehaze      =  &g_imx728_dehze;
        isp_default->demosaic    =  &g_imx728_demosaic;
        isp_default->dpc_dynamic = XMEDIA_NULL;
        isp_default->dpc_static  = XMEDIA_NULL;
        isp_default->drc         = &g_imx728_drc;
        isp_default->expander    = XMEDIA_NULL;
        isp_default->fpn         = XMEDIA_NULL;
        isp_default->gamma       =  &g_imx728_gamma;
        isp_default->gcac        = XMEDIA_NULL;
        isp_default->hlc         = XMEDIA_NULL;
        isp_default->lce         =  &g_imx728_lce;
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
        SENSOR_TRACE(MODULE_DBG_WARN, "Not support isp getting default param from imx728!\n ");

        return XMEDIA_ERRCODE_NOT_SUPPORT;
#endif
}

static xmedia_s32 imx728_get_isp_black_level(xmedia_u32 dev, xmedia_sensor_black_level *black_level)
{
    xmedia_u32      i;
    sensor_context *imx728_ctx = XMEDIA_NULL;
    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(black_level);
    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    // Don't need to update black level when iso change
    black_level->update = XMEDIA_FALSE;

    if (imx728_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_NONE) { // black level of linear mode
        for (i = 0; i < 4; i++) {
            black_level->black_level[i] = 200;
        }
    } else { // black level of DOL mode
        black_level->black_level[0] = 200;
        black_level->black_level[1] = 200;
        black_level->black_level[2] = 200;
        black_level->black_level[3] = 200;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx728_get_bayer_pattern(xmedia_u32 dev, xmedia_video_bayer_format *bayer_pattern)
{
    xmedia_u8                      i;
    xmedia_sensor_mirror_flip_type type;
    sensor_context                 *imx728_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(bayer_pattern);
    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    if (imx728_ctx->mirror_en && imx728_ctx->flip_en) {
        type = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_MIRROR_FLIP;
    } else if (imx728_ctx->mirror_en && (!imx728_ctx->flip_en)) {
        type = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_MIRROR;
    } else if ((!imx728_ctx->mirror_en) && imx728_ctx->flip_en) {
        type = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_FLIP;
    } else {
        type = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_NORMAL;
    }

    for (i = 0; i < IMX728_SPECS_MAX_NUM; i++) {
        if (g_imx728_property[i].width == imx728_ctx->size.width &&
            g_imx728_property[i].height == imx728_ctx->size.height &&
            g_imx728_property[i].wdr_mode == imx728_ctx->wdr_mode) {
            *bayer_pattern = g_imx728_property[i].bayer_format[type];
            break;
        }
    }

    if (i >= IMX728_SPECS_MAX_NUM) {
        *bayer_pattern = XMEDIA_VIDEO_BAYER_MAX;
        SENSOR_TRACE(MODULE_DBG_ERR, "ERR! Get bayer pattern failed!\n");
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx728_get_capability(xmedia_sensor_capability *capability)
{
    SENSOR_CHECK_PTR_RETURN(capability);

    memcpy(capability, &g_imx728_capability, sizeof(xmedia_sensor_capability));

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx728_set_ae_wdr_attr(xmedia_u32 dev, xmedia_isp_ae_wdr_mode ae_wdr_mode)
{
    sensor_context *imx728_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    if (ae_wdr_mode >= XMEDIA_ISP_AE_WDR_MODE_MAX) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Not supported AE wdr mode!\n");
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    imx728_ctx->ae_wdr_mode = ae_wdr_mode;

    return XMEDIA_SUCCESS;
}

// 用户期望第一帧生效的参数，且AE/AWB头几帧计算的基础
static xmedia_s32 imx728_set_init_param(xmedia_u32 dev, const xmedia_sensor_init_param *init_param)
{
    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(init_param);

    g_imx728_exposure[dev]        = init_param->exposure;
    g_imx728_sample_r_gain[dev]   = init_param->sample_rgain;
    g_imx728_sample_b_gain[dev]   = init_param->sample_bgain;

    g_imx728_wb_gain[dev][SENSOR_AWB_CHN_GIAN_R] = init_param->wb_rgain;
    g_imx728_wb_gain[dev][SENSOR_AWB_CHN_GIAN_G] = init_param->wb_ggain;
    g_imx728_wb_gain[dev][SENSOR_AWB_CHN_GIAN_B] = init_param->wb_bgain;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx728_get_ae_common_default(xmedia_u32 dev, sensor_context *sns_ctx,
                                                      xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    sensor_context *imx728_ctx = XMEDIA_NULL;
    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    memset(&ae_sns_dft->ae_route_attr, 0, sizeof(xmedia_isp_ae_route));

    ae_sns_dft->full_lines_std = imx728_ctx->fl_std;
    ae_sns_dft->flicker_freq   = 50 * 256;
    ae_sns_dft->full_lines_max = IMX728_FULL_LINES_MAX;

    ae_sns_dft->int_time_accu.accu_type = XMEDIA_ISP_AE_ACCURACY_TYPE_LINEAR;
    ae_sns_dft->int_time_accu.accuracy  = 1;
    ae_sns_dft->int_time_accu.offset    = 0;

    ae_sns_dft->again_accu.accu_type = XMEDIA_ISP_AE_ACCURACY_TYPE_LINEAR;
    ae_sns_dft->again_accu.accuracy  =  0.0625;

    ae_sns_dft->dgain_accu.accu_type = XMEDIA_ISP_AE_ACCURACY_TYPE_LINEAR;
    ae_sns_dft->dgain_accu.accuracy  = 0.0009765625;

    ae_sns_dft->ispdgain_shift      = 8;
    ae_sns_dft->min_ispdgain_target = 1 << ae_sns_dft->ispdgain_shift;
    ae_sns_dft->max_ispdgain_target = 2 << ae_sns_dft->ispdgain_shift;


    memcpy(&ae_sns_dft->piris_attr, &g_imx728_piris_attr, sizeof(xmedia_isp_piris_attr));
    ae_sns_dft->max_iris_f_no = XMEDIA_ISP_IRIS_F_NO_1_0;
    ae_sns_dft->min_iris_f_no = XMEDIA_ISP_IRIS_F_NO_32_0;

    ae_sns_dft->hmax_times = (1000000000) / (imx728_ctx->fl_std * 30);

    ae_sns_dft->ae_route_ex_valid          = XMEDIA_FALSE;
    ae_sns_dft->ae_route_attr.total_num    = 0;
    ae_sns_dft->ae_ext_route_attr.total_num = 0;

    if (g_lines_per_500ms[dev] == 0) {
        ae_sns_dft->lines_per_500ms = imx728_ctx->fl_std * 30 / 2;
    } else {
        ae_sns_dft->lines_per_500ms = g_lines_per_500ms[dev];
    }

    return XMEDIA_SUCCESS;

}

static xmedia_void imx728_get_ae_linear_default(xmedia_u32 dev, sensor_context *sns_ctx,
                                                         xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    ae_sns_dft->int_time_accu.accu_type = XMEDIA_ISP_AE_ACCURACY_TYPE_LINEAR;
    ae_sns_dft->int_time_accu.accuracy  = 2;
    ae_sns_dft->int_time_accu.offset    = 0;

    ae_sns_dft->max_again        = 16*15.9;
    ae_sns_dft->min_again        = 16;
    ae_sns_dft->max_again_target = ae_sns_dft->max_again;
    ae_sns_dft->min_again_target = ae_sns_dft->min_again;

    ae_sns_dft->max_dgain        = 128914;
    ae_sns_dft->min_dgain        = 1024;
    ae_sns_dft->max_dgain_target = ae_sns_dft->max_dgain;
    ae_sns_dft->min_dgain_target = ae_sns_dft->min_dgain;

    ae_sns_dft->ispdgain_shift      = 8;
    ae_sns_dft->min_ispdgain_target = 1 << ae_sns_dft->ispdgain_shift;
    ae_sns_dft->max_ispdgain_target = 255 << ae_sns_dft->ispdgain_shift;

    ae_sns_dft->ae_compensation = 0x38;
    ae_sns_dft->ae_exp_mode     = XMEDIA_ISP_AE_STRATEGY_EXP_HIGHLIGHT_PRIOR;
    ae_sns_dft->init_exposure = g_imx728_exposure[dev] ? g_imx728_exposure[dev] : 76151;

    ae_sns_dft->max_int_time        = sns_ctx->fl_std - 6;
    ae_sns_dft->max_int_time_target = 65535;
    ae_sns_dft->min_int_time        = 2;
    ae_sns_dft->min_int_time_target = 1;

    ae_sns_dft->ae_route_ex_valid   = XMEDIA_FALSE;

    return;
}

 static xmedia_s32 imx728_get_ae_2to1_wdr_line_default(xmedia_u32 dev, sensor_context *sns_ctx,
                                                                     xmedia_isp_ae_sensor_default *ae_sns_dft)
 {
   ae_sns_dft->int_time_accu.accu_type = XMEDIA_ISP_AE_ACCURACY_TYPE_LINEAR;
    ae_sns_dft->int_time_accu.accuracy  = 1;
    ae_sns_dft->int_time_accu.offset    = 0;

    ae_sns_dft->max_int_time = 33333;
    ae_sns_dft->min_int_time = 1;

    ae_sns_dft->max_int_time_target = 65535;
    ae_sns_dft->min_int_time_target = ae_sns_dft->min_int_time;

    ae_sns_dft->max_again        = 16*15;
    ae_sns_dft->min_again        = 16;
    ae_sns_dft->max_again_target = ae_sns_dft->max_again;
    ae_sns_dft->min_again_target = ae_sns_dft->min_again;

    ae_sns_dft->max_dgain        = 1024*20; //20480 128914
    ae_sns_dft->min_dgain        = 1024;
    ae_sns_dft->max_dgain_target = ae_sns_dft->max_dgain;
    ae_sns_dft->min_dgain_target = ae_sns_dft->min_dgain;
    ae_sns_dft->max_ispdgain_target = 16 << ae_sns_dft->ispdgain_shift;

    ae_sns_dft->init_exposure = g_imx728_exposure[dev] ? g_imx728_exposure[dev] : 52000;

    if (m_wdr_mode[dev] == XMEDIA_ISP_AE_WDR_MODE_LONG_FRAME) {
        ae_sns_dft->ae_compensation = 64;
        ae_sns_dft->ae_exp_mode     = XMEDIA_ISP_AE_STRATEGY_EXP_HIGHLIGHT_PRIOR;
    } else {
        ae_sns_dft->ae_compensation = 32;
        ae_sns_dft->ae_exp_mode         = XMEDIA_ISP_AE_STRATEGY_EXP_LOWLIGHT_PRIOR;
        ae_sns_dft->man_ratio_enable    = XMEDIA_FALSE;
        ae_sns_dft->ratio[0]            = 0x200;
        ae_sns_dft->ratio[1]            = 0x400;
    }

    return XMEDIA_SUCCESS;
 }

static xmedia_s32 imx728_get_ae_default(xmedia_u32 dev, xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    xmedia_s32      ret;
    sensor_context *imx728_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(ae_sns_dft);
    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);
    memset(&ae_sns_dft->ae_route_attr, 0, sizeof(xmedia_isp_ae_route));

    ret = imx728_get_ae_common_default(dev, imx728_ctx, ae_sns_dft);
    SENSOR_CHECK_RET_RETURN(ret);

    switch (imx728_ctx->wdr_mode) {
        case XMEDIA_VIDEO_WDR_MODE_NONE:
            imx728_get_ae_linear_default(dev, imx728_ctx, ae_sns_dft);
            break;

        case XMEDIA_VIDEO_WDR_MODE_BUILT_IN:
            imx728_get_ae_2to1_wdr_line_default(dev, imx728_ctx, ae_sns_dft);
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "No support %d ! \n", imx728_ctx->wdr_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx728_update_inttime(xmedia_u32 dev, xmedia_u32 int_time)
{
    sensor_context   *imx728_ctx = XMEDIA_NULL;
    xmedia_s32        value      = 0;
    SENSOR_CHECK_DEV_RETURN(dev);
    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    // xmedia_u32        shr0, shr1, rhs1;
    // static xmedia_u32 count[XMEDIA_SENSOR_DEV_MAX_NUM] = { [0 ...(XMEDIA_SENSOR_DEV_MAX_NUM - 1)] = 0 };
    // xmedia_s32        delta, delta_min;
    // static xmedia_u32 rhs1_last[XMEDIA_SENSOR_DEV_MAX_NUM] = { [0 ...(XMEDIA_SENSOR_DEV_MAX_NUM - 1)] = 0x8D };
    // xmedia_u32        wdr_int_time[XMEDIA_ISP_WDR_CHN_MAX_NUM];
    // SENSOR_CHECK_DEV_RETURN(dev);
    // IMX728_GET_CTX(dev, imx728_ctx);
    // SENSOR_CHECK_PTR_RETURN(imx728_ctx);
    // if (imx728_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_BUILT_IN) {
    //     if (count[dev] == 0) { // short exposure
    //         count[dev]++;
    //         imx728_ctx->wdr_int_time[0] = int_time;
    //     } else if (count[dev] == 1) { // long exposure
    //         count[dev]                  = 0;
    //         imx728_ctx->wdr_int_time[1] = int_time;
    //         }
    //         rhs1_last[dev] = rhs1;
    //         imx728_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX728_REG_SHR0_H].data = SENSOR_LOW_8BITS(shr0);
    //         imx728_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX728_REG_SHR0_M].data = SENSOR_HIGH_8BITS(shr0);
    //         imx728_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX728_REG_SHR0_L].data = SENSOR_HIGHER_16BITS(shr0);
    //         imx728_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX728_REG_SHR1_H].data = SENSOR_LOW_8BITS(shr1);
    //         imx728_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX728_REG_SHR1_M].data = SENSOR_HIGH_8BITS(shr1);
    //         imx728_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX728_REG_SHR1_L].data = SENSOR_HIGHER_16BITS(shr1);
    //         imx728_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX728_REG_RHS1_H].data = SENSOR_LOW_8BITS(rhs1);
    //         imx728_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX728_REG_RHS1_M].data = SENSOR_HIGH_8BITS(rhs1);
    //         imx728_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX728_REG_RHS1_L].data = SENSOR_HIGHER_16BITS(rhs1);
    //     }

        value=int_time/2*2;
        
        
        imx728_ctx->regs_info[0].i2c_data[IMX728_PAGE_IDX].data =0X00;
        imx728_ctx->regs_info[0].i2c_data[IMX728_EXPO_SP1_L_IDX].data =SENSOR_LOW_8BITS(value);
	    imx728_ctx->regs_info[0].i2c_data[IMX728_EXPO_SP1_H_IDX].data =SENSOR_HIGH_8BITS(value);
	    
	    imx728_ctx->regs_info[0].i2c_data[IMX728_EXPO_SP2_L_IDX].data = SENSOR_LOW_8BITS(value);
	    imx728_ctx->regs_info[0].i2c_data[IMX728_EXPO_SP2_H_IDX].data = SENSOR_HIGH_8BITS(value);
	    imx728_ctx->regs_info[0].i2c_data[IMX728_PAGE_IDX].data =0X00;
        
        DEBUG("IMX728_EXPO_SP1_Ll_IDX value=%d\n",value);
        DEBUG("IMX728_EXPO_SP1_Ll_IDX=%X\n",SENSOR_LOW_8BITS(value));
        DEBUG("IMX728_EXPO_SP1_H_IDX=%X\n",SENSOR_HIGH_8BITS(value));
        DEBUG("IMX728_EXPO_SP2_L_IDX=%X\n",SENSOR_LOW_8BITS(value));
        DEBUG("IMX728_EXPO_SP2_H_IDX=%X\n",SENSOR_HIGH_8BITS(value));
        
        
        
    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx728_calc_again(xmedia_u32 dev, xmedia_u32 *again_lin, xmedia_u32 *again_db)
{
    xmedia_u32 i;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(again_lin);
    SENSOR_CHECK_PTR_RETURN(again_db);

    if (*again_lin >= g_again_table[GAIN_NODE_NUM - 1]) {
        *again_lin = g_again_table[GAIN_NODE_NUM - 1];
        *again_db  = GAIN_NODE_NUM - 1;
        return XMEDIA_SUCCESS;
    }

    for (i = 1; i < GAIN_NODE_NUM; i++) {
        if (*again_lin < g_again_table[i]) {
            *again_lin = g_again_table[i - 1];
            *again_db  = i - 1;
            break;
        }
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx728_calc_dgain(xmedia_u32 dev, xmedia_u32 *dgain_lin, xmedia_u32 *dgain_db)
{
    xmedia_s32 i;
    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(dgain_lin);
    SENSOR_CHECK_PTR_RETURN(dgain_db);

    if (*dgain_lin >= g_dgain_table[DGAIN_NODE_NUM - 1]) {
        *dgain_lin = g_dgain_table[DGAIN_NODE_NUM - 1];
        *dgain_db  = DGAIN_NODE_NUM - 1;
        return XMEDIA_SUCCESS;
    }

    for (i = 1; i < DGAIN_NODE_NUM; i++) {
        if (*dgain_lin < g_dgain_table[i]) {
            *dgain_lin = g_dgain_table[i - 1];
            *dgain_db  = i - 1;
            break;
        }
    }

    return XMEDIA_SUCCESS;
}
static xmedia_s32 imx728_update_gains(xmedia_u32 dev, xmedia_u32 again, xmedia_u32 dgain)
{
    sensor_context *imx728_ctx = XMEDIA_NULL;

    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    DEBUG("set_again 001 :%d\n",again);
	DEBUG("set_dgain 001:%d\n",dgain);

    again = again /16 ;
    dgain = dgain /1024 ;
    DEBUG("set_again 001 :%d\n",again);
	DEBUG("set_dgain 001:%d\n",dgain);

    // if(again<=0xb4){again=0xb4;}

    imx728_ctx->regs_info[0].i2c_data[IMX728_DGAIN_L_IDX].data = SENSOR_LOW_8BITS(dgain); /* index 3  SENSOR_LOW_8BITS*/
	 	
	imx728_ctx->regs_info[0].i2c_data[IMX728_DGAIN_H_IDX].data = high_2bits(dgain); /* index 3 */
		
	imx728_ctx->regs_info[0].i2c_data[IMX728_AGAIN_SP1HCG_L_IDX].data = SENSOR_LOW_8BITS(again); /* index 3 */
		
	imx728_ctx->regs_info[0].i2c_data[IMX728_AGAIN_SP1HCG_H_IDX].data = high_2bits(again); /* index 3 */

	DEBUG("set_IMX728_AGAIN_SP1HCG_L_IDX:%x\n",SENSOR_LOW_8BITS(again));
	DEBUG("set_IMX728_AGAIN_SP1HCG_h_IDX:%x\n",high_2bits(again));
	DEBUG("set_IMX728_dGAIN_SP1HCG_L_IDX:%x\n",SENSOR_LOW_8BITS(dgain));
	DEBUG("set_IMX728_dGAIN_SP1HCG_h_IDX:%x\n",high_2bits(dgain));


    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx728_get_awb_default(xmedia_u32 dev, xmedia_isp_awb_sensor_default *awb_sns_dft)
{
    sensor_context  *imx728_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(awb_sns_dft);
    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    memset(awb_sns_dft, 0, sizeof(xmedia_isp_awb_sensor_default));
    awb_sns_dft->wb_ref_temp = 4850;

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
    awb_sns_dft->awb_runinterval = 2;
    switch (imx728_ctx->wdr_mode) {
        case XMEDIA_VIDEO_WDR_MODE_NONE:
            memcpy(&awb_sns_dft->ccm, &g_imx728_awb_ccm, sizeof(xmedia_isp_awb_ccm));
            memcpy(&awb_sns_dft->agc_tbl, &g_imx728_awb_agc_table, sizeof(xmedia_isp_awb_agc_table));
            break;
        case XMEDIA_VIDEO_WDR_MODE_BUILT_IN:
            memcpy(&awb_sns_dft->ccm, &g_imx728_awb_wdr_ccm, sizeof(xmedia_isp_awb_ccm));
            memcpy(&awb_sns_dft->agc_tbl, &g_imx728_awb_wdr_agc_table, sizeof(xmedia_isp_awb_agc_table));
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "No support %d ! \n", imx728_ctx->wdr_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    awb_sns_dft->init_rgain   = g_imx728_wb_gain[dev][0];
    awb_sns_dft->init_ggain   = g_imx728_wb_gain[dev][1];
    awb_sns_dft->init_bgain   = g_imx728_wb_gain[dev][2];
    awb_sns_dft->sample_rgain = g_imx728_sample_r_gain[dev];
    awb_sns_dft->sample_bgain = g_imx728_sample_b_gain[dev];

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx728_get_max_fps(xmedia_u8 img_mode, xmedia_float *max_fps)
{
    switch (img_mode) {
        case IMX728_8M_12BIT_LINEAR_MODE:
            *max_fps = 30;
            break;
        case IMX728_8M_10BIT_WDR_MODE:
            *max_fps = 30;
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support img mode: %d\n", img_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
        }

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx728_standby(xmedia_u32 dev)
{
    imx728_write_reg(dev, 0x3000, 0x01); // STANDBY
    imx728_write_reg(dev, 0x3002, 0x01); // XTMSTA

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx728_resume(xmedia_u32 dev)
{
    imx728_write_reg(dev, 0x3000, 0x00); // standby
    imx728_delay_ms(20);
    imx728_write_reg(dev, 0x3002, 0x00); // master mode start

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx728_config_init_param(xmedia_u32 dev)
{
    xmedia_u32      i;
    sensor_context *imx728_ctx   = XMEDIA_NULL;
    xmedia_s32      ret          = XMEDIA_SUCCESS;
    xmedia_u32      reg_data_sum = 0;

    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    // exceptional process for AE unregister
    for (i = 0; i < imx728_ctx->regs_info[SENSOR_CUR_FRAME].reg_num; i++) {
        reg_data_sum += imx728_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].data;
    }

    if (reg_data_sum == 0) {
        return XMEDIA_SUCCESS;
    }

    for (i = 0; i < imx728_ctx->regs_info[SENSOR_CUR_FRAME].reg_num; i++) {
        ret |= imx728_write_reg(dev, imx728_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].reg_addr,
                                imx728_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].data);
    }

    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d] config init param failed!\n", dev);
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx728_start(xmedia_u32 dev)
{
    xmedia_s32      ret;
    sensor_context *imx728_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    if (imx728_ctx->init_mode == XMEDIA_SENSOR_INIT_MODE_NORMAL) {
        ret = imx728_init_image(dev, imx728_ctx->img_mode);
        SENSOR_CHECK_RET_RETURN(ret);
    }

    imx728_delay_ms(10);
    ret = imx728_config_init_param(dev);
    SENSOR_CHECK_RET_RETURN(ret);
#if 0
    ret = imx728_set_mirror_flip(dev, imx728_ctx->mirror_en, imx728_ctx->flip_en);
#endif
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx728_stop(xmedia_u32 dev)
{
    xmedia_s32 ret;

    SENSOR_CHECK_DEV_RETURN(dev);
    ret = imx728_standby(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx728_search_dev(xmedia_u32 pipe, xmedia_u32 *dev)
{
    xmedia_u32 index;

    SENSOR_CHECK_PTR_RETURN(dev);

    for (index = 0; index < XMEDIA_SENSOR_DEV_MAX_NUM; index++) {
        if (g_imx728_dev_map[index] == SENSOR_DEV_INVALID) {
            g_imx728_dev_map[index] = pipe;
            *dev                    = index;
            return XMEDIA_SUCCESS;
        }
    }

    SENSOR_TRACE(MODULE_DBG_ERR, "all sensor dev are registered!\n");
    return XMEDIA_FAILURE;
}

static xmedia_s32 imx728_match_dev(xmedia_u32 pipe, xmedia_u32 *dev)
{
    xmedia_u32 index;

    SENSOR_CHECK_PTR_RETURN(dev);

    for (index = 0; index < XMEDIA_SENSOR_DEV_MAX_NUM; index++) {
        if (g_imx728_dev_map[index] == pipe) {
            *dev = index;
            return XMEDIA_SUCCESS;
        }
    }

    SENSOR_TRACE(MODULE_DBG_ERR, "There is no sensor dev to match pipe[%d]!\n", pipe);
    return XMEDIA_ERRCODE_NOT_BIND;
}

#define IMX728_MARGIN 40
static xmedia_s32 imx728_get_min_fps(xmedia_u8 img_mode, xmedia_float *min_fps)
{   // TO-DO：min fps is to be confirmed.
    switch (img_mode) {

        case IMX728_8M_12BIT_LINEAR_MODE:
            *min_fps = 10;
            break;
        case IMX728_8M_10BIT_WDR_MODE:
            *min_fps = 10;
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support img mode: %d\n", img_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }
    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx728_get_vmax(xmedia_u8 img_mode, xmedia_u32 *vmax)
{
    switch (img_mode) {

        case IMX728_8M_12BIT_LINEAR_MODE:
            *vmax = IMX728_VMAX_8M30_LINEAR;
            break;
        case IMX728_8M_10BIT_WDR_MODE:
            *vmax = IMX728_VMAX_8M30_WDR;
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support img mode: %d\n", img_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
        }
    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx728_get_reg_info(xmedia_u32 dev, xmedia_sensor_regs_info *sns_regs_info)
{
    xmedia_s32      i;
    sensor_context* imx728_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(sns_regs_info);
    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    for (i = 0; i < imx728_ctx->regs_info[0].reg_num; i++) {
        if (imx728_ctx->regs_info[0].i2c_data[i].data == imx728_ctx->regs_info[1].i2c_data[i].data) {
            imx728_ctx->regs_info[0].i2c_data[i].update = XMEDIA_FALSE;
        } else {
            imx728_ctx->regs_info[0].i2c_data[i].update = XMEDIA_TRUE;
        }
    }
    memcpy(sns_regs_info, &imx728_ctx->regs_info[0], sizeof(xmedia_sensor_regs_info));
    memcpy(&imx728_ctx->regs_info[1], &imx728_ctx->regs_info[0], sizeof(xmedia_sensor_regs_info));

    imx728_ctx->fl[1] = imx728_ctx->fl[0];
    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx728_calc_fps(xmedia_float fps, sensor_context *imx728_ctx, xmedia_u32 *full_lines)
{
    xmedia_s32   ret;
    xmedia_float max_fps;
    xmedia_float min_fps;
    xmedia_u32   vmax;

    ret = imx728_get_max_fps(imx728_ctx->img_mode, &max_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = imx728_get_min_fps(imx728_ctx->img_mode, &min_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = imx728_get_vmax(imx728_ctx->img_mode, &vmax);
    SENSOR_CHECK_RET_RETURN(ret);

    if ((fps > max_fps) || (fps < min_fps)) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Not support Fps: %f, range of fps is (%f, %f]\n", fps, min_fps, max_fps);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    *full_lines = vmax * max_fps / SENSOR_DIV_0_TO_1_FLOAT(fps);

	DEBUG ("lines_default:%d\n",*full_lines);
	DEBUG("lines_max:%d\n",vmax);
	DEBUG("max_fps:%f\n",max_fps);
	DEBUG("min_fps:%f\n",min_fps);
	DEBUG("fps1:%f\n",fps);

    if (imx728_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_NONE){
        *full_lines          = (*full_lines > IMX728_FULL_LINES_MAX) ? IMX728_FULL_LINES_MAX : *full_lines;
        *full_lines          = *full_lines + (*full_lines % 2);
        imx728_ctx->fl_std   = *full_lines;
    } else if (imx728_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_BUILT_IN){
        *full_lines          = (*full_lines > IMX728_FULL_LINES_MAX) ? IMX728_FULL_LINES_MAX : *full_lines;
        *full_lines          = *full_lines + (*full_lines % 2);
        imx728_ctx->fl_std   = *full_lines;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx728_set_fps(xmedia_u32 dev, xmedia_float fps, xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    xmedia_u32      full_lines;
    xmedia_s32      ret;
    sensor_context *imx728_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(ae_sns_dft);
    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    ret = imx728_calc_fps(fps, imx728_ctx, &full_lines);
    SENSOR_CHECK_RET_RETURN(ret);

    // imx728_ctx->regs_info[0].i2c_data[IMX728_REG_VMAX_H].data =  SENSOR_LOW_8BITS(full_lines);
    // imx728_ctx->regs_info[0].i2c_data[IMX728_REG_VMAX_M].data =  SENSOR_HIGH_8BITS(full_lines);
    // imx728_ctx->regs_info[0].i2c_data[IMX728_REG_VMAX_L].data =  SENSOR_HIGHER_16BITS(full_lines);

    imx728_ctx->fl[0]  = imx728_ctx->fl_std;
    imx728_ctx->fps                   = fps;
    ae_sns_dft->fps                   = fps;
    ae_sns_dft->full_lines_std        = imx728_ctx->fl_std;
    ae_sns_dft->max_int_time          = imx728_ctx->fl_std - 2;
    ae_sns_dft->full_lines            = imx728_ctx->fl[0];

    // DEBUG ("lines_default:%u\n");
	// DEBUG ("lines_default:%u\n",lines);
	// DEBUG("lines_max:%u\n",lines_max);
	// DEBUG("max_fps:%f\n",max_fps);
	// DEBUG("min_fps:%f\n",min_fps);
	// DEBUG("fps1:%f\n",fps);

    SENSOR_PRINT("dev[%d]- imx728 set fps: %f\n", dev, fps);

    return XMEDIA_SUCCESS;
}



static xmedia_s32 imx728_set_slow_framerate(xmedia_u32 dev, xmedia_u32 full_lines,
                                                        xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    xmedia_s32      ret;
    xmedia_u32      vmax;
    xmedia_float    max_fps;
    xmedia_u32      vmax_max_fps;
    sensor_context *imx728_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(ae_sns_dft);
    SENSOR_CHECK_PTR_RETURN(ae_sns_dft);
    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    if (imx728_ctx->work_mode != XMEDIA_SENSOR_WORK_MODE_NORMAL) {
        SENSOR_TRACE(MODULE_DBG_ERR, "work mode[%d] param invalid!\n", imx728_ctx->work_mode);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    ret = imx728_get_max_fps(imx728_ctx->img_mode, &max_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = imx728_get_vmax(imx728_ctx->img_mode, &vmax_max_fps);
    SENSOR_CHECK_RET_RETURN(ret);

    if (imx728_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_BUILT_IN) {
        vmax              = full_lines;
        vmax              = (vmax > IMX728_FULL_LINES_MAX) ? IMX728_FULL_LINES_MAX : vmax;
        vmax              = vmax + vmax % 2;
        imx728_ctx->fl[0] = vmax;
    } else {
        vmax              = full_lines;
        vmax              = (vmax > IMX728_FULL_LINES_MAX) ? IMX728_FULL_LINES_MAX : vmax;
        vmax              = vmax + vmax % 2;
        imx728_ctx->fl[0] = vmax;
    }

    imx728_ctx->fps                                           = max_fps * vmax_max_fps / vmax;
    // imx728_ctx->regs_info[0].i2c_data[IMX728_REG_VMAX_H].data = SENSOR_LOW_8BITS(vmax);
    // imx728_ctx->regs_info[0].i2c_data[IMX728_REG_VMAX_M].data = SENSOR_HIGH_8BITS(vmax);
    // imx728_ctx->regs_info[0].i2c_data[IMX728_REG_VMAX_L].data = SENSOR_HIGHER_16BITS(vmax);

    ae_sns_dft->full_lines   = imx728_ctx->fl[0];
    ae_sns_dft->max_int_time = imx728_ctx->fl[0] - 2;

    SENSOR_PRINT("dev[%d]- imx728 set fps: %f\n", dev, imx728_ctx->fps);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx728_get_max_inttime(xmedia_u32 dev, xmedia_sensor_ae_inttime_attr *inttime_attr)
{
    xmedia_u32 short_max0           = 0;
    xmedia_u32 short_max            = 0;
    xmedia_u32 short_time_min_limit = 2;
    sensor_context* imx728_ctx      = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(inttime_attr);
    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    if (imx728_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_BUILT_IN) {
        if (imx728_ctx->ae_wdr_mode == XMEDIA_ISP_AE_WDR_MODE_LONG_FRAME) {
            short_max0 = imx728_ctx->fl[1] - IMX728_MARGIN - imx728_ctx->wdr_int_time[0];
            short_max = imx728_ctx->fl[0] - IMX728_MARGIN;
            short_max = (short_max0 < short_max) ? short_max0 : short_max;
            inttime_attr->max_inttime[0] = short_time_min_limit;
            inttime_attr->min_inttime[0] = short_time_min_limit;
            inttime_attr->max_inttime[1] = short_max;
            inttime_attr->min_inttime[1] = short_time_min_limit;
        } else {
            short_max0 = ((imx728_ctx->fl[1] - IMX728_MARGIN  - imx728_ctx->wdr_int_time[0]) * 0x40) /
                    SENSOR_DIV_0_TO_1(inttime_attr->ratio[0]);
            short_max  = ((imx728_ctx->fl[0] - IMX728_MARGIN) * 0x40) / (inttime_attr->ratio[0] + 0x40);
            short_max  = (short_max0 < short_max) ? short_max0 : short_max;
            short_max  = (short_max == 0) ? 1 : short_max;

            if (short_max >= short_time_min_limit) {
                inttime_attr->max_inttime[0] = short_max;
                inttime_attr->max_inttime[1] = (inttime_attr->max_inttime[0] * inttime_attr->ratio[0]) >> 6;
                inttime_attr->min_inttime[0] = short_time_min_limit;
                inttime_attr->min_inttime[1] = (inttime_attr->min_inttime[0] * inttime_attr->ratio[0]) >> 6;
            } else {
                short_max = short_time_min_limit;
                inttime_attr->max_inttime[0] = short_max;
                inttime_attr->max_inttime[1] = (inttime_attr->max_inttime[0] * 0xFFF) >> 6;
                inttime_attr->min_inttime[0] = inttime_attr->max_inttime[0];
                inttime_attr->min_inttime[1] = inttime_attr->max_inttime[1];
            }
        }
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx728_get_fps(xmedia_u32 dev, xmedia_float *fps, xmedia_float *min_fps, xmedia_float *max_fps)
{
    xmedia_s32 ret;
    sensor_context *imx728_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(fps);
    SENSOR_CHECK_PTR_RETURN(min_fps);
    SENSOR_CHECK_PTR_RETURN(max_fps);
    IMX728_GET_CTX(dev, imx728_ctx);
    SENSOR_CHECK_PTR_RETURN(imx728_ctx);

    ret = imx728_get_min_fps(imx728_ctx->img_mode, min_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = imx728_get_max_fps(imx728_ctx->img_mode, max_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    *fps = imx728_ctx->fps;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx728_init_register_func(xmedia_sensor_register_info* info)
{
    SENSOR_CHECK_PTR_RETURN(info);

    memcpy(info->sensor_name, IMX728_NAME, sizeof(IMX728_NAME));

    // Called by user
    info->isp_func.pfn_sensor_get_property      = imx728_get_property;
    info->isp_func.pfn_sensor_set_work_mode     = imx728_set_work_mode;
    info->isp_func.pfn_sensor_set_mipi_lanes    = imx728_set_mipi_lanes;
    info->isp_func.pfn_sensor_mirror            = imx728_mirror;
    info->isp_func.pfn_sensor_flip              = imx728_flip;
    info->isp_func.pfn_sensor_set_bus_info      = imx728_set_bus_info;
    info->isp_func.pfn_sensor_set_dev_addr      = imx728_set_dev_addr;
    info->isp_func.pfn_sensor_set_init_param    = imx728_set_init_param;
    info->isp_func.pfn_sensor_start             = imx728_start;
    info->isp_func.pfn_sensor_stop              = imx728_stop;
    info->isp_func.pfn_sensor_standby           = imx728_standby;
    info->isp_func.pfn_sensor_resume            = imx728_resume;
    info->isp_func.pfn_sensor_write_reg         = imx728_write_reg;
    info->isp_func.pfn_sensor_read_reg          = imx728_read_reg;
    info->isp_func.pfn_sensor_init              = imx728_init;
    info->isp_func.pfn_sensor_exit              = imx728_exit;
    info->isp_func.pfn_sensor_set_attr          = imx728_set_attr;

    // called by ISP
    info->isp_func.pfn_sensor_get_isp_default     = imx728_get_isp_default;
    info->isp_func.pfn_sensor_get_isp_black_level = imx728_get_isp_black_level;
    info->isp_func.pfn_sensor_get_reg_info        = imx728_get_reg_info;
    info->isp_func.pfn_sensor_get_bayer_pattern   = imx728_get_bayer_pattern;
    info->isp_func.pfn_sensor_get_capability      = imx728_get_capability;
    info->isp_func.pfn_sensor_get_dev_addr        = imx728_get_dev_addr;
    info->isp_func.pfn_sensor_get_fps             = imx728_get_fps;

    // AE
    info->ae_func.pfn_sensor_get_ae_default     = imx728_get_ae_default;
    info->ae_func.pfn_sensor_set_fps            = imx728_set_fps;
    info->ae_func.pfn_sensor_set_slow_framerate = imx728_set_slow_framerate;
    info->ae_func.pfn_sensor_get_max_inttime    = imx728_get_max_inttime;
    info->ae_func.pfn_sensor_update_inttime     = imx728_update_inttime;
    info->ae_func.pfn_sensor_calc_again         = imx728_calc_again;
    info->ae_func.pfn_sensor_calc_dgain         = imx728_calc_dgain;
    info->ae_func.pfn_sensor_update_gains       = imx728_update_gains;
    info->ae_func.pfn_sensor_set_ae_wdr_attr    = imx728_set_ae_wdr_attr;

    // AWB
    info->awb_func.pfn_sensor_get_awb_default = imx728_get_awb_default;

    return XMEDIA_SUCCESS;

}

xmedia_s32 imx728_register(xmedia_u32 pipe)
{
    xmedia_s32                  ret;
    xmedia_u32                  dev;
    xmedia_sensor_register_info info;

    SENSOR_CHECK_PIPE_RETURN(pipe);

    ret = imx728_search_dev(pipe, &dev);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = imx728_ctx_init(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    memset(&info, 0, sizeof(xmedia_sensor_register_info));
    info.dev_id = dev;
    ret = imx728_init_register_func(&info);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = xmedia_isp_register_sensor(pipe, &info);
    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "IMX728 register failed! error code = %d.\n", ret);
        return ret;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx728_unregister(xmedia_u32 pipe)
{
    xmedia_s32 ret;
    xmedia_u32 dev;

    SENSOR_CHECK_PIPE_RETURN(pipe);

    ret = imx728_match_dev(pipe, &dev);
    if (ret != XMEDIA_SUCCESS) {
        SENSOR_PRINT("IMX728 need not unregister function!\n");
        return XMEDIA_SUCCESS;
    }

    ret = xmedia_isp_unregister_sensor(pipe, dev);
    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "IMX728 unregister function failed!\n");
        return XMEDIA_FAILURE;
    }

    imx728_ctx_exit(dev);
    g_imx728_dev_map[dev] = SENSOR_DEV_INVALID;

    return XMEDIA_SUCCESS;
}
