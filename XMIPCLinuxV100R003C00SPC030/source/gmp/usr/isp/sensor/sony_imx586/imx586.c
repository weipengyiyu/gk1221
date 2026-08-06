#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "imx586.h"
#include "imx586_ctrl.h"
#include "imx586_ex.h"

#define IMX586_NAME                              "IMX586"
#define IMX586_FULL_LINES_MAX                    0xFFFF
#define IMX586_VMAX_4LANE_3840X2160_30FPS_LINEAR 3064
#define IMX586_VMAX_4LANE_8000X3000_6FPS_LINEAR  6060
#define IMX586_EXP_OFFSET_LINEAR                 48 // 由 CIT_MARGIN 决定，寄存器地址是 0x4bc2 0x4bc3

#ifdef __linux__
#define IMX586_ISP_DEFAULT_SUPPORT
#endif

#define IMX586_RES_IS_8000X6000(w, h) ((w) == 8000 && (h) == 6000)
#define IMX586_RES_IS_3840X2160(w, h) ((w) == 3840 && (h) == 2160)
#define IMX586_RES_IS_2000X1128(w, h) ((w) == 2000 && (h) == 1128)

#define IMX586_ERR_MODE_PRINT(sensor_image_mode)                                                                       \
    do {                                                                                                               \
        SENSOR_TRACE(MODULE_DBG_ERR, "Not support! Width:%d, Height:%d, WDRMode:%d\n", sensor_image_mode->width,       \
                     sensor_image_mode->height, sensor_image_mode->wdr_mode);                                          \
    } while (0)

sensor_context *g_imx586_ctx[XMEDIA_SENSOR_DEV_MAX_NUM] = { XMEDIA_NULL };
#define IMX586_GET_CTX(dev, ctx) ctx = g_imx586_ctx[dev]
#define IMX586_SET_CTX(dev, ctx) g_imx586_ctx[dev] = ctx

static xmedia_s32 g_imx586_dev_map[XMEDIA_SENSOR_DEV_MAX_NUM] = { [0 ... XMEDIA_SENSOR_DEV_MAX_NUM - 1] =
                                                                      SENSOR_DEV_INVALID };

static xmedia_u32 g_imx586_exposure[XMEDIA_SENSOR_DEV_MAX_NUM]                             = { 0 };
static xmedia_u16 g_imx586_sample_r_gain[XMEDIA_SENSOR_DEV_MAX_NUM]                        = { 0 };
static xmedia_u16 g_imx586_sample_b_gain[XMEDIA_SENSOR_DEV_MAX_NUM]                        = { 0 };
static xmedia_u16 g_imx586_wb_gain[XMEDIA_SENSOR_DEV_MAX_NUM][SENSOR_AWB_CHN_GIAN_MAX_NUM] = { { 0 } };

#define IMX586_SPECS_MAX_NUM 2
static const xmedia_sensor_property g_imx586_property[IMX586_SPECS_MAX_NUM] = {
    {
        // width, height, wdr_mode
        3840, 2160, XMEDIA_VIDEO_WDR_MODE_NONE,
        // wdr_format, max_fps, input_clock
        XMEDIA_VIDEO_WDR_FMT_NONE, 30.0, XMEDIA_SENSOR_CLOCK_FREQ_24MHZ,
        // output_intf, pixel_format, bit_width
        XMEDIA_INTF_TYPE_MIPI_CSI, XMEDIA_VIDEO_PIXEL_FMT_RAW, XMEDIA_VIDEO_DATA_WIDTH_10,
        // bayer_format - mirror&flip /mirror /flip /normal
        { XMEDIA_VIDEO_BAYER_FMT_RGGB, XMEDIA_VIDEO_BAYER_FMT_RGGB,
        XMEDIA_VIDEO_BAYER_FMT_RGGB, XMEDIA_VIDEO_BAYER_FMT_RGGB },
        // vcid, bit_rate (TODO: bit_rate to be confirmed)
        { 0 }, 1398,
    },
    {
        // width, height, wdr_mode
        8000, 6000, XMEDIA_VIDEO_WDR_MODE_NONE,
        // wdr_format, max_fps, input_clock
        XMEDIA_VIDEO_WDR_FMT_NONE, 6.0, XMEDIA_SENSOR_CLOCK_FREQ_24MHZ,
        // output_intf, pixel_format, bit_width
        XMEDIA_INTF_TYPE_MIPI_CSI, XMEDIA_VIDEO_PIXEL_FMT_RAW, XMEDIA_VIDEO_DATA_WIDTH_10,
        // bayer_format - mirror&flip /mirror /flip /normal
        { XMEDIA_VIDEO_BAYER_FMT_RGGB, XMEDIA_VIDEO_BAYER_FMT_RGGB,
        XMEDIA_VIDEO_BAYER_FMT_RGGB, XMEDIA_VIDEO_BAYER_FMT_RGGB },
        // vcid, bit_rate (TODO: bit_rate to be confirmed)
        { 0 }, 1398,
    },
};

static const xmedia_sensor_capability g_imx586_capability = {
    .max_width  = 3840,
    .max_height = 2160,
    .max_fps    = 30,

    .wdr_mode   = XMEDIA_VIDEO_WDR_MODE_NONE,
    .init_mclk  = XMEDIA_SENSOR_CLOCK_FREQ_24MHZ,
    .wdr_format = XMEDIA_VIDEO_WDR_FMT_NONE,
    .bit_width  = XMEDIA_VIDEO_DATA_WIDTH_10,
    .reset_time = 200, // TODO: 待后续确认复位所需时间

    .slave_mode_supported = XMEDIA_FALSE,
    .mipi_lanes_supported = XMEDIA_SENSOR_MIPI_LANES_4L,

    .standby_info = {
        .standby_supported = XMEDIA_FALSE,
        .addr_byte_num     = IMX586_ADDR_BYTE,
        .data_byte_num     = IMX586_DATA_BYTE,
        .reg_num           = 1,
        .reg_addr          = { 0x0100 }, // 根据文档写的，未验证
        .data_standby      = { 0x00 },
        .data_resume       = { 0x01 },
    },
};

#define IMX586_AGAIN_TABLE_NUM 897
static const xmedia_u32 g_again_table[IMX586_AGAIN_TABLE_NUM] = {
    1150,  1151,  1152,  1154,  1155,  1156,  1157,  1158,  1160,  1161,  1162,  1164,  1165,  1166,  1167,  1169,
    1170,  1171,  1172,  1175,  1176,  1177,  1179,  1180,  1181,  1182,  1184,  1185,  1186,  1188,  1189,  1190,
    1192,  1193,  1194,  1196,  1197,  1198,  1200,  1201,  1202,  1204,  1205,  1206,  1208,  1209,  1210,  1212,
    1213,  1215,  1217,  1218,  1220,  1221,  1222,  1224,  1225,  1227,  1228,  1229,  1231,  1232,  1234,  1235,
    1237,  1238,  1239,  1241,  1242,  1244,  1245,  1247,  1248,  1250,  1251,  1252,  1254,  1255,  1257,  1258,
    1261,  1262,  1264,  1265,  1267,  1268,  1270,  1271,  1273,  1274,  1276,  1277,  1279,  1280,  1282,  1283,
    1285,  1286,  1288,  1290,  1291,  1293,  1294,  1296,  1297,  1299,  1300,  1303,  1305,  1306,  1308,  1309,
    1311,  1313,  1314,  1316,  1317,  1319,  1321,  1322,  1324,  1326,  1327,  1329,  1330,  1332,  1334,  1335,
    1337,  1339,  1340,  1342,  1345,  1347,  1348,  1350,  1352,  1353,  1355,  1357,  1358,  1360,  1362,  1364,
    1365,  1367,  1369,  1371,  1372,  1374,  1376,  1378,  1379,  1381,  1383,  1385,  1386,  1389,  1391,  1393,
    1395,  1397,  1398,  1400,  1402,  1404,  1406,  1407,  1409,  1411,  1413,  1415,  1417,  1419,  1421,  1422,
    1424,  1426,  1428,  1431,  1433,  1435,  1437,  1439,  1441,  1443,  1444,  1446,  1448,  1450,  1452,  1454,
    1456,  1458,  1460,  1462,  1464,  1466,  1468,  1470,  1473,  1475,  1477,  1479,  1481,  1483,  1485,  1487,
    1490,  1492,  1494,  1496,  1498,  1500,  1502,  1504,  1506,  1508,  1511,  1513,  1516,  1518,  1520,  1522,
    1524,  1527,  1529,  1531,  1533,  1535,  1537,  1540,  1542,  1544,  1546,  1549,  1551,  1553,  1555,  1559,
    1561,  1563,  1565,  1568,  1570,  1572,  1575,  1577,  1579,  1581,  1584,  1586,  1589,  1591,  1593,  1596,
    1598,  1601,  1604,  1606,  1609,  1611,  1613,  1616,  1618,  1621,  1623,  1626,  1628,  1631,  1633,  1636,
    1638,  1641,  1644,  1647,  1649,  1652,  1654,  1657,  1659,  1662,  1664,  1667,  1670,  1672,  1675,  1677,
    1680,  1683,  1686,  1689,  1692,  1694,  1697,  1700,  1702,  1705,  1708,  1710,  1713,  1716,  1719,  1721,
    1724,  1727,  1731,  1734,  1736,  1739,  1742,  1745,  1748,  1751,  1753,  1756,  1759,  1762,  1765,  1768,
    1772,  1775,  1778,  1781,  1783,  1786,  1789,  1792,  1795,  1798,  1801,  1804,  1808,  1811,  1815,  1818,
    1821,  1824,  1827,  1830,  1833,  1836,  1839,  1843,  1846,  1849,  1852,  1855,  1860,  1863,  1866,  1869,
    1873,  1876,  1879,  1882,  1886,  1889,  1892,  1896,  1900,  1903,  1907,  1910,  1914,  1917,  1920,  1924,
    1927,  1931,  1934,  1938,  1942,  1946,  1949,  1953,  1956,  1960,  1964,  1967,  1971,  1974,  1978,  1982,
    1986,  1990,  1994,  1997,  2001,  2005,  2009,  2012,  2016,  2020,  2024,  2029,  2032,  2036,  2040,  2044,
    2048,  2052,  2056,  2060,  2064,  2068,  2073,  2077,  2081,  2085,  2089,  2093,  2097,  2101,  2105,  2109,
    2115,  2119,  2123,  2127,  2131,  2136,  2140,  2144,  2148,  2153,  2158,  2162,  2167,  2171,  2175,  2180,
    2184,  2189,  2193,  2199,  2203,  2208,  2212,  2217,  2221,  2226,  2231,  2235,  2241,  2246,  2250,  2255,
    2260,  2265,  2269,  2274,  2279,  2285,  2290,  2295,  2300,  2305,  2310,  2314,  2319,  2326,  2331,  2336,
    2341,  2346,  2351,  2356,  2361,  2367,  2373,  2378,  2383,  2389,  2394,  2399,  2405,  2410,  2416,  2422,
    2427,  2433,  2438,  2444,  2450,  2456,  2462,  2467,  2473,  2479,  2485,  2490,  2497,  2503,  2509,  2515,
    2521,  2526,  2532,  2538,  2545,  2551,  2558,  2564,  2570,  2576,  2583,  2589,  2596,  2602,  2608,  2615,
    2621,  2628,  2635,  2641,  2648,  2654,  2661,  2669,  2675,  2682,  2689,  2695,  2702,  2710,  2717,  2724,
    2731,  2738,  2745,  2753,  2760,  2767,  2774,  2781,  2788,  2797,  2804,  2811,  2819,  2826,  2834,  2842,
    2850,  2857,  2865,  2872,  2881,  2889,  2897,  2905,  2912,  2920,  2929,  2937,  2945,  2954,  2962,  2971,
    2979,  2987,  2996,  3004,  3014,  3022,  3031,  3039,  3048,  3057,  3066,  3075,  3084,  3094,  3103,  3112,
    3121,  3130,  3140,  3149,  3158,  3168,  3177,  3187,  3197,  3206,  3216,  3227,  3236,  3246,  3256,  3267,
    3277,  3287,  3297,  3308,  3319,  3329,  3339,  3351,  3361,  3372,  3382,  3394,  3405,  3416,  3426,  3438,
    3449,  3461,  3472,  3484,  3495,  3507,  3518,  3531,  3542,  3554,  3567,  3579,  3591,  3603,  3616,  3628,
    3641,  3654,  3666,  3679,  3693,  3705,  3718,  3731,  3745,  3758,  3771,  3786,  3799,  3813,  3827,  3841,
    3855,  3870,  3884,  3898,  3913,  3927,  3942,  3957,  3972,  3987,  4002,  4017,  4033,  4049,  4064,  4080,
    4096,  4112,  4128,  4144,  4161,  4178,  4194,  4211,  4228,  4246,  4263,  4280,  4298,  4315,  4333,  4351,
    4369,  4388,  4406,  4425,  4443,  4462,  4481,  4500,  4520,  4539,  4559,  4579,  4599,  4619,  4640,  4660,
    4681,  4702,  4724,  4744,  4767,  4788,  4810,  4832,  4855,  4877,  4900,  4923,  4946,  4969,  4993,  5018,
    5041,  5066,  5090,  5115,  5140,  5165,  5191,  5217,  5243,  5270,  5296,  5323,  5349,  5377,  5405,  5433,
    5461,  5490,  5518,  5548,  5578,  5607,  5637,  5668,  5699,  5730,  5761,  5793,  5826,  5858,  5891,  5924,
    5958,  5991,  6026,  6061,  6096,  6132,  6169,  6204,  6241,  6279,  6317,  6355,  6394,  6433,  6473,  6513,
    6554,  6595,  6637,  6679,  6722,  6765,  6809,  6854,  6899,  6944,  6991,  7037,  7085,  7133,  7182,  7231,
    7282,  7333,  7384,  7436,  7490,  7544,  7598,  7653,  7710,  7767,  7825,  7884,  7944,  8005,  8066,  8129,
    8192,  8257,  8322,  8389,  8456,  8525,  8594,  8666,  8738,  8812,  8886,  8962,  9040,  9118,  9198,  9279,
    9362,  9446,  9532,  9619,  9709,  9800,  9892,  9986,  10082, 10181, 10280, 10382, 10486, 10591, 10700, 10810,
    10923, 11038, 11155, 11275, 11397, 11523, 11651, 11782, 11915, 12052, 12193, 12336, 12483, 12633, 12788, 12945,
    13107, 13273, 13443, 13618, 13797, 13981, 14170, 14364, 14563, 14769, 14980, 15197, 15420, 15651, 15887, 16132,
    16384, 16644, 16912, 17190, 17477, 17773, 18079, 18396, 18725, 19065, 19418, 19785, 20165, 20560, 20972, 21400,
    21845, 22310, 22795, 23302, 23832, 24386, 24966, 25575, 26214, 26886, 27594, 28340, 29127, 29959, 30841, 31775,
    32768, 33825, 34952, 36157, 37449, 38836, 40330, 41943, 43691, 45591, 47662, 49932, 52429, 55188, 58254, 61681,
    65536,
};

static const xmedia_u32 g_again_reg_table[IMX586_AGAIN_TABLE_NUM] = {
    112, 113, 114, 115, 116, 117, 118,  119,  120,  121,  122,  123,  124,  125,  126,  127, 128, 129, 130, 131, 132,
    133, 134, 135, 136, 137, 138, 139,  140,  141,  142,  143,  144,  145,  146,  147,  148, 149, 150, 151, 152, 153,
    154, 155, 156, 157, 158, 159, 160,  161,  162,  163,  164,  165,  166,  167,  168,  169, 170, 171, 172, 173, 174,
    175, 176, 177, 178, 179, 180, 181,  182,  183,  184,  185,  186,  187,  188,  189,  190, 191, 192, 193, 194, 195,
    196, 197, 198, 199, 200, 201, 202,  203,  204,  205,  206,  207,  208,  209,  210,  211, 212, 213, 214, 215, 216,
    217, 218, 219, 220, 221, 222, 223,  224,  225,  226,  227,  228,  229,  230,  231,  232, 233, 234, 235, 236, 237,
    238, 239, 240, 241, 242, 243, 244,  245,  246,  247,  248,  249,  250,  251,  252,  253, 254, 255, 256, 257, 258,
    259, 260, 261, 262, 263, 264, 265,  266,  267,  268,  269,  270,  271,  272,  273,  274, 275, 276, 277, 278, 279,
    280, 281, 282, 283, 284, 285, 286,  287,  288,  289,  290,  291,  292,  293,  294,  295, 296, 297, 298, 299, 300,
    301, 302, 303, 304, 305, 306, 307,  308,  309,  310,  311,  312,  313,  314,  315,  316, 317, 318, 319, 320, 321,
    322, 323, 324, 325, 326, 327, 328,  329,  330,  331,  332,  333,  334,  335,  336,  337, 338, 339, 340, 341, 342,
    343, 344, 345, 346, 347, 348, 349,  350,  351,  352,  353,  354,  355,  356,  357,  358, 359, 360, 361, 362, 363,
    364, 365, 366, 367, 368, 369, 370,  371,  372,  373,  374,  375,  376,  377,  378,  379, 380, 381, 382, 383, 384,
    385, 386, 387, 388, 389, 390, 391,  392,  393,  394,  395,  396,  397,  398,  399,  400, 401, 402, 403, 404, 405,
    406, 407, 408, 409, 410, 411, 412,  413,  414,  415,  416,  417,  418,  419,  420,  421, 422, 423, 424, 425, 426,
    427, 428, 429, 430, 431, 432, 433,  434,  435,  436,  437,  438,  439,  440,  441,  442, 443, 444, 445, 446, 447,
    448, 449, 450, 451, 452, 453, 454,  455,  456,  457,  458,  459,  460,  461,  462,  463, 464, 465, 466, 467, 468,
    469, 470, 471, 472, 473, 474, 475,  476,  477,  478,  479,  480,  481,  482,  483,  484, 485, 486, 487, 488, 489,
    490, 491, 492, 493, 494, 495, 496,  497,  498,  499,  500,  501,  502,  503,  504,  505, 506, 507, 508, 509, 510,
    511, 512, 513, 514, 515, 516, 517,  518,  519,  520,  521,  522,  523,  524,  525,  526, 527, 528, 529, 530, 531,
    532, 533, 534, 535, 536, 537, 538,  539,  540,  541,  542,  543,  544,  545,  546,  547, 548, 549, 550, 551, 552,
    553, 554, 555, 556, 557, 558, 559,  560,  561,  562,  563,  564,  565,  566,  567,  568, 569, 570, 571, 572, 573,
    574, 575, 576, 577, 578, 579, 580,  581,  582,  583,  584,  585,  586,  587,  588,  589, 590, 591, 592, 593, 594,
    595, 596, 597, 598, 599, 600, 601,  602,  603,  604,  605,  606,  607,  608,  609,  610, 611, 612, 613, 614, 615,
    616, 617, 618, 619, 620, 621, 622,  623,  624,  625,  626,  627,  628,  629,  630,  631, 632, 633, 634, 635, 636,
    637, 638, 639, 640, 641, 642, 643,  644,  645,  646,  647,  648,  649,  650,  651,  652, 653, 654, 655, 656, 657,
    658, 659, 660, 661, 662, 663, 664,  665,  666,  667,  668,  669,  670,  671,  672,  673, 674, 675, 676, 677, 678,
    679, 680, 681, 682, 683, 684, 685,  686,  687,  688,  689,  690,  691,  692,  693,  694, 695, 696, 697, 698, 699,
    700, 701, 702, 703, 704, 705, 706,  707,  708,  709,  710,  711,  712,  713,  714,  715, 716, 717, 718, 719, 720,
    721, 722, 723, 724, 725, 726, 727,  728,  729,  730,  731,  732,  733,  734,  735,  736, 737, 738, 739, 740, 741,
    742, 743, 744, 745, 746, 747, 748,  749,  750,  751,  752,  753,  754,  755,  756,  757, 758, 759, 760, 761, 762,
    763, 764, 765, 766, 767, 768, 769,  770,  771,  772,  773,  774,  775,  776,  777,  778, 779, 780, 781, 782, 783,
    784, 785, 786, 787, 788, 789, 790,  791,  792,  793,  794,  795,  796,  797,  798,  799, 800, 801, 802, 803, 804,
    805, 806, 807, 808, 809, 810, 811,  812,  813,  814,  815,  816,  817,  818,  819,  820, 821, 822, 823, 824, 825,
    826, 827, 828, 829, 830, 831, 832,  833,  834,  835,  836,  837,  838,  839,  840,  841, 842, 843, 844, 845, 846,
    847, 848, 849, 850, 851, 852, 853,  854,  855,  856,  857,  858,  859,  860,  861,  862, 863, 864, 865, 866, 867,
    868, 869, 870, 871, 872, 873, 874,  875,  876,  877,  878,  879,  880,  881,  882,  883, 884, 885, 886, 887, 888,
    889, 890, 891, 892, 893, 894, 895,  896,  897,  898,  899,  900,  901,  902,  903,  904, 905, 906, 907, 908, 909,
    910, 911, 912, 913, 914, 915, 916,  917,  918,  919,  920,  921,  922,  923,  924,  925, 926, 927, 928, 929, 930,
    931, 932, 933, 934, 935, 936, 937,  938,  939,  940,  941,  942,  943,  944,  945,  946, 947, 948, 949, 950, 951,
    952, 953, 954, 955, 956, 957, 958,  959,  960,  961,  962,  963,  964,  965,  966,  967, 968, 969, 970, 971, 972,
    973, 974, 975, 976, 977, 978, 979,  980,  981,  982,  983,  984,  985,  986,  987,  988, 989, 990, 991, 992, 993,
    994, 995, 996, 997, 998, 999, 1000, 1001, 1002, 1003, 1004, 1005, 1006, 1007, 1008,
};

#define IMX586_DGAIN_TABLE_NUM 241
static const xmedia_u32 g_dgain_table[IMX586_DGAIN_TABLE_NUM] = {
    1024,  1034,  1044,  1065,  1075,  1085,  1096,  1106,  1126,  1137,  1147,  1167,  1178,  1188,  1208,  1219,
    1229,  1239,  1260,  1280,  1290,  1300,  1321,  1331,  1352,  1362,  1382,  1393,  1413,  1423,  1444,  1464,
    1485,  1495,  1516,  1536,  1546,  1567,  1587,  1608,  1628,  1638,  1659,  1679,  1700,  1720,  1741,  1761,
    1782,  1802,  1823,  1843,  1864,  1884,  1905,  1925,  1956,  1976,  1997,  2017,  2048,  2068,  2089,  2120,
    2140,  2161,  2191,  2212,  2243,  2263,  2294,  2324,  2345,  2376,  2396,  2427,  2458,  2488,  2509,  2540,
    2570,  2601,  2632,  2662,  2693,  2724,  2755,  2785,  2816,  2857,  2888,  2918,  2949,  2990,  3021,  3052,
    3092,  3123,  3164,  3205,  3236,  3072,  3308,  3348,  3389,  3430,  3471,  3512,  3553,  3594,  3635,  3676,
    3717,  3758,  3799,  3850,  3891,  3942,  3983,  4024,  4076,  4127,  4168,  4219,  4270,  4321,  4372,  4424,
    4465,  4516,  4577,  4628,  4680,  4741,  4792,  4844,  4905,  4956,  5018,  5069,  5130,  5192,  5253,  5315,
    5376,  5437,  5499,  5560,  5632,  5693,  5765,  5827,  5888,  5960,  6031,  6103,  6175,  6236,  6308,  6390,
    6461,  6533,  6615,  6687,  6769,  6840,  6922,  7004,  7086,  7168,  7250,  7332,  7424,  7506,  7588,  7680,
    7772,  7854,  7946,  8038,  8131,  8233,  8325,  8417,  8520,  8612,  8714,  8817,  8919,  9021,  9124,  9236,
    9339,  9452,  9554,  9667,  9779,  9892,  10004, 10127, 10240, 10363, 10476, 10598, 10721, 10844, 10967, 11100,
    11223, 11356, 11489, 11622, 11756, 11889, 12032, 12175, 12308, 12452, 12595, 12749, 12892, 13036, 13189, 13343,
    13496, 13660, 13814, 13967, 14131, 14295, 14469, 14633, 14797, 14971, 15145, 15319, 15503, 15677, 15862, 16046,
    16230,
};

static const xmedia_u32 g_dgain_reg_table[IMX586_DGAIN_TABLE_NUM] = {
    256,  259,  262,  265,  268,  271,  274,  277,  281,  284,  287,  291,  294,  297,  301,  304,  308,  311,  315,
    319,  322,  326,  330,  334,  337,  341,  345,  349,  353,  357,  362,  366,  370,  374,  379,  383,  387,  392,
    396,  401,  406,  410,  415,  420,  425,  430,  435,  440,  445,  450,  455,  461,  466,  471,  477,  482,  488,
    493,  499,  505,  511,  517,  523,  529,  535,  541,  547,  554,  560,  567,  573,  580,  586,  593,  600,  607,
    614,  621,  628,  636,  643,  650,  658,  666,  673,  681,  689,  697,  705,  713,  722,  730,  738,  747,  756,
    764,  773,  782,  791,  800,  810,  819,  828,  838,  848,  858,  867,  877,  888,  898,  908,  919,  929,  940,
    951,  962,  973,  985,  996,  1007, 1019, 1031, 1043, 1055, 1067, 1080, 1092, 1105, 1117, 1130, 1144, 1157, 1170,
    1184, 1197, 1211, 1225, 1239, 1254, 1268, 1283, 1298, 1313, 1328, 1344, 1359, 1375, 1391, 1407, 1423, 1440, 1456,
    1473, 1490, 1507, 1525, 1543, 1560, 1578, 1597, 1615, 1634, 1653, 1672, 1691, 1711, 1731, 1751, 1771, 1792, 1812,
    1833, 1855, 1876, 1898, 1920, 1942, 1964, 1987, 2010, 2033, 2057, 2081, 2105, 2129, 2154, 2179, 2204, 2230, 2255,
    2282, 2308, 2335, 2362, 2389, 2417, 2445, 2473, 2502, 2531, 2560, 2590, 2620, 2650, 2681, 2712, 2743, 2775, 2807,
    2839, 2872, 2906, 2939, 2973, 3008, 3043, 3078, 3113, 3149, 3186, 3223, 3260, 3298, 3336, 3375, 3414, 3453, 3493,
    3534, 3575, 3616, 3658, 3700, 3743, 3787, 3830, 3875, 3920, 3965, 4011, 4057,
};

static xmedia_s32 imx586_ctx_init(xmedia_u32 dev)
{
    sensor_context *imx586_ctx = XMEDIA_NULL;

    IMX586_GET_CTX(dev, imx586_ctx);
    if (imx586_ctx != XMEDIA_NULL) {
        SENSOR_TRACE(MODULE_DBG_ERR, " sensor-[%d] ctx already malloc!\n", dev);
        return XMEDIA_ERRCODE_EXIST;
    }

    imx586_ctx = (sensor_context *)malloc(sizeof(sensor_context));
    if (imx586_ctx == XMEDIA_NULL) {
        SENSOR_TRACE(MODULE_DBG_ERR, " sensor-[%d] ctx malloc memory failed!\n", dev);
        return XMEDIA_ERRCODE_NOT_ENOUGH_MEMORY;
    }

    memset(imx586_ctx, 0, sizeof(sensor_context));
    imx586_ctx->i2c_addr             = IMX586_I2C_ADDR;
    imx586_ctx->lanes                = XMEDIA_SENSOR_MIPI_LANES_4L;
    imx586_ctx->work_mode            = XMEDIA_SENSOR_WORK_MODE_NORMAL;
    imx586_ctx->bus_info.i2c_dev     = SENSOR_I2C_INVALID;
    imx586_ctx->size.width           = g_imx586_property[0].width;
    imx586_ctx->size.height          = g_imx586_property[0].height;
    imx586_ctx->fps                  = g_imx586_property[0].max_fps;
    imx586_ctx->wdr_mode             = g_imx586_property[0].wdr_mode;
    imx586_ctx->img_mode             = IMX586_4LANE_3840X2160_30FPS_LINEAR_MODE;
    imx586_ctx->fl_std               = IMX586_VMAX_4LANE_3840X2160_30FPS_LINEAR;
    imx586_ctx->fl[SENSOR_CUR_FRAME] = IMX586_VMAX_4LANE_3840X2160_30FPS_LINEAR;
    imx586_ctx->fl[SENSOR_PRE_FRAME] = IMX586_VMAX_4LANE_3840X2160_30FPS_LINEAR;

    IMX586_SET_CTX(dev, imx586_ctx);
    return XMEDIA_SUCCESS;
}

static xmedia_void imx586_ctx_exit(xmedia_u32 dev)
{
    sensor_context *imx586_ctx = XMEDIA_NULL;

    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_FREE(imx586_ctx);
    IMX586_SET_CTX(dev, imx586_ctx);

    return;
}

static xmedia_s32 imx586_get_property(xmedia_u32 dev, xmedia_sensor_property *property)
{
    xmedia_u8       i;
    sensor_context *imx586_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(property);
    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    for (i = 0; i < IMX586_SPECS_MAX_NUM; i++) {
        if (g_imx586_property[i].width == imx586_ctx->size.width &&
            g_imx586_property[i].height == imx586_ctx->size.height &&
            g_imx586_property[i].wdr_mode == imx586_ctx->wdr_mode) {
            memcpy(property, &g_imx586_property[i], sizeof(xmedia_sensor_property));
            return XMEDIA_SUCCESS;
        }
    }
    SENSOR_TRACE(MODULE_DBG_ERR, "Not support! Please check input param!\n");
    return XMEDIA_ERRCODE_NOT_SUPPORT;
}

static xmedia_s32 imx586_set_work_mode(xmedia_u32 dev, xmedia_sensor_work_mode work_mode)
{
    sensor_context *imx586_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    if (work_mode != XMEDIA_SENSOR_WORK_MODE_NORMAL) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Sensor work mode param invalid!\n");
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    imx586_ctx->work_mode = work_mode;
    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_set_bus_info(xmedia_u32 dev, const xmedia_sensor_commbus *sns_bus_info)
{
    sensor_context *imx586_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(sns_bus_info);
    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    if (sns_bus_info->type == XMEDIA_SENSOR_BUS_TYPE_I2C) {
        imx586_ctx->bus_info.i2c_dev = sns_bus_info->i2c_dev;
    } else if (sns_bus_info->type == XMEDIA_SENSOR_BUS_TYPE_SPI) {
        imx586_ctx->bus_info.spi_info.spi_dev = sns_bus_info->spi_info.spi_dev;
        imx586_ctx->bus_info.spi_info.spi_cs  = sns_bus_info->spi_info.spi_cs;
    } else {
        SENSOR_TRACE(MODULE_DBG_ERR,
                     "Not support [%d], the value of bus type is {%d-i2c, %d-spi}, please check input type!\n",
                     sns_bus_info->type, XMEDIA_SENSOR_BUS_TYPE_I2C, XMEDIA_SENSOR_BUS_TYPE_SPI);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return XMEDIA_SUCCESS;
}

// one i2c dev shared by multiple sensors
static xmedia_s32 imx586_set_dev_addr(xmedia_u32 dev, xmedia_u32 slave_addr)
{
    xmedia_s32      ret;
    sensor_context *imx586_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    imx586_ctx->i2c_addr = slave_addr;
    ret                  = imx586_set_slave_addr(dev, slave_addr);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_get_dev_addr(xmedia_u32 dev, xmedia_u32 *slave_addr)
{
    sensor_context *imx586_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(slave_addr);
    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    *slave_addr = imx586_ctx->i2c_addr;
    return XMEDIA_SUCCESS;
}

// called by ISP
static xmedia_s32 imx586_init(xmedia_u32 dev, xmedia_sensor_init_mode init_mode)
{
    xmedia_s32      ret;
    sensor_context *imx586_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    imx586_ctx->init_mode = init_mode;
    ret                   = imx586_i2c_init(dev, imx586_ctx->bus_info.i2c_dev, imx586_ctx->i2c_addr);
    SENSOR_CHECK_RET_RETURN(ret);

    imx586_ctx->init = XMEDIA_TRUE;

    return XMEDIA_SUCCESS;
}

// new added
static xmedia_s32 imx586_exit(xmedia_u32 dev)
{
    xmedia_s32      ret;
    sensor_context *imx586_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    ret = imx586_i2c_exit(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    imx586_ctx->init = XMEDIA_FALSE;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_mirror(xmedia_u32 dev, xmedia_bool mirror_en)
{
    xmedia_s32      ret;
    sensor_context *imx586_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    imx586_ctx->mirror_en = mirror_en;
    ret                   = imx586_set_mirror_flip(dev, mirror_en, imx586_ctx->flip_en);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_flip(xmedia_u32 dev, xmedia_bool flip_en)
{
    xmedia_s32      ret;
    sensor_context *imx586_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    imx586_ctx->flip_en = flip_en;
    ret                 = imx586_set_mirror_flip(dev, imx586_ctx->mirror_en, flip_en);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_set_image_mode(sensor_context *imx586_ctx, xmedia_u8 *image_mode,
                                        const xmedia_sensor_attr *sns_attr)
{
    SENSOR_CHECK_PTR_RETURN(sns_attr);
    SENSOR_CHECK_PTR_RETURN(image_mode);

    if (imx586_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_NONE) {
        if (IMX586_RES_IS_3840X2160(sns_attr->width, sns_attr->height)) {
            if (imx586_ctx->lanes == XMEDIA_SENSOR_MIPI_LANES_4L) {
                *image_mode        = IMX586_4LANE_3840X2160_30FPS_LINEAR_MODE;
                imx586_ctx->fl_std = IMX586_VMAX_4LANE_3840X2160_30FPS_LINEAR;
            } else {
                SENSOR_TRACE(MODULE_DBG_ERR, "not support %dlane.\n", imx586_ctx->lanes);
                return XMEDIA_ERRCODE_NOT_SUPPORT;
            }
        } else 
        if (IMX586_RES_IS_8000X6000(sns_attr->width, sns_attr->height)) {
            if (imx586_ctx->lanes == XMEDIA_SENSOR_MIPI_LANES_4L) {
                *image_mode        = IMX586_4LANE_8000X6000_6FPS_LINEAR_MODE;
                imx586_ctx->fl_std = IMX586_VMAX_4LANE_8000X3000_6FPS_LINEAR;
            } else {
                SENSOR_TRACE(MODULE_DBG_ERR, "not support %dlane.\n", imx586_ctx->lanes);
                return XMEDIA_ERRCODE_NOT_SUPPORT;
            }
        }
    } else {
        IMX586_ERR_MODE_PRINT(sns_attr);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    imx586_ctx->size.width  = sns_attr->width;
    imx586_ctx->size.height = sns_attr->height;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_set_wdr_mode(xmedia_u32 dev, xmedia_u8 wdr_mode)
{
    sensor_context *imx586_ctx = XMEDIA_NULL;

    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    switch (wdr_mode) {
        case XMEDIA_VIDEO_WDR_MODE_NONE:
            imx586_ctx->wdr_mode = XMEDIA_VIDEO_WDR_MODE_NONE;
            SENSOR_PRINT("linear mode\n");
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "NOT support this mode! wdr_mode=%d.\n", wdr_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }
    memset(imx586_ctx->wdr_int_time, 0, sizeof(imx586_ctx->wdr_int_time));

    return XMEDIA_SUCCESS;
}

static xmedia_void imx586_init_common_reg_info(sensor_context *imx586_ctx)
{
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_GROUP_HOLD_START].delay_frame_num = 2;
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_GROUP_HOLD_START].reg_addr        = IMX586_REG_ADDR_GROUP_HOLD;
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_GROUP_HOLD_START].data            = 1;
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_EXP_H].delay_frame_num            = 2;
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_EXP_H].reg_addr                   = IMX586_REG_ADDR_EXP_H;
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_EXP_L].delay_frame_num            = 2;
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_EXP_L].reg_addr                   = IMX586_REG_ADDR_EXP_L;
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_AGAIN_H].delay_frame_num          = 2;
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_AGAIN_H].reg_addr                 = IMX586_REG_ADDR_AGAIN_H;
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_AGAIN_L].delay_frame_num          = 2;
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_AGAIN_L].reg_addr                 = IMX586_REG_ADDR_AGAIN_L;
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_DGAIN_H].delay_frame_num          = 2;
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_DGAIN_H].reg_addr                 = IMX586_REG_ADDR_DGAIN_H;
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_DGAIN_L].delay_frame_num          = 2;
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_DGAIN_L].reg_addr                 = IMX586_REG_ADDR_DGAIN_L;
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_VMAX_H].delay_frame_num           = 2;
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_VMAX_H].reg_addr                  = IMX586_REG_ADDR_VMAX_H;
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_VMAX_L].delay_frame_num           = 2;
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_VMAX_L].reg_addr                  = IMX586_REG_ADDR_VMAX_L;
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_GROUP_HOLD_END].delay_frame_num   = 2;
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_GROUP_HOLD_END].reg_addr          = IMX586_REG_ADDR_GROUP_HOLD;
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_GROUP_HOLD_END].data              = 0;

    return;
}

static xmedia_s32 imx586_init_reg_info(xmedia_u32 dev)
{
    xmedia_u32      i;
    sensor_context *imx586_ctx = XMEDIA_NULL;

    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    imx586_ctx->regs_info[SENSOR_CUR_FRAME].com_bus.i2c_dev        = imx586_ctx->bus_info.i2c_dev;
    imx586_ctx->regs_info[SENSOR_CUR_FRAME].cfg_to_valid_delay_max = 2; // maximum delay valid frames
    imx586_ctx->regs_info[SENSOR_CUR_FRAME].reg_num                = IMX586_REG_MAX_NUM;

    for (i = 0; i < imx586_ctx->regs_info[SENSOR_CUR_FRAME].reg_num; i++) {
        imx586_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].update        = XMEDIA_TRUE;
        imx586_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].dev_addr      = imx586_ctx->i2c_addr;
        imx586_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].addr_byte_num = IMX586_ADDR_BYTE;
        imx586_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].data_byte_num = IMX586_DATA_BYTE;
    }

    // init general register - The registers should init both in linear and 2to1 wdr mode
    imx586_init_common_reg_info(imx586_ctx);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_set_attr(xmedia_u32 dev, const xmedia_sensor_attr *sns_attr)
{
    xmedia_s32      ret;
    sensor_context *imx586_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(sns_attr);
    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    // set wdr mode
    ret = imx586_set_wdr_mode(dev, sns_attr->wdr_mode);
    SENSOR_CHECK_RET_RETURN(ret);

    // set image mode
    ret = imx586_set_image_mode(imx586_ctx, &imx586_ctx->img_mode, sns_attr);
    SENSOR_CHECK_RET_RETURN(ret);

    imx586_ctx->fl[SENSOR_CUR_FRAME] = imx586_ctx->fl_std;
    imx586_ctx->fl[SENSOR_PRE_FRAME] = imx586_ctx->fl[SENSOR_CUR_FRAME];

    ret = imx586_init_reg_info(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_set_mipi_lanes(xmedia_u32 dev, xmedia_sensor_mipi_lanes mipi_lanes)
{
    sensor_context    *imx586_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    if (mipi_lanes != XMEDIA_SENSOR_MIPI_LANES_4L) {
        SENSOR_TRACE(MODULE_DBG_ERR, "not support mipi lanes [%d]! \n", mipi_lanes);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    imx586_ctx->lanes = mipi_lanes;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_get_isp_default(xmedia_u32 dev, xmedia_sensor_isp_default *isp_default)
{
    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(isp_default);

    memset(isp_default, 0, sizeof(xmedia_sensor_isp_default));
#ifdef IMX586_ISP_DEFAULT_SUPPORT
    // TO-DO: alg add param
    isp_default->ainr             = XMEDIA_NULL;
    isp_default->anti_false_color = XMEDIA_NULL;
    isp_default->blc              = XMEDIA_NULL;
    isp_default->bnr              = XMEDIA_NULL;
    isp_default->clut_attr        = XMEDIA_NULL;
    isp_default->crosstalk        = XMEDIA_NULL;
    isp_default->csc              = XMEDIA_NULL;
    isp_default->dehaze           = XMEDIA_NULL;
    isp_default->demosaic         = XMEDIA_NULL;
    isp_default->dpc_dynamic      = XMEDIA_NULL;
    isp_default->dpc_static       = XMEDIA_NULL;
    isp_default->drc              = XMEDIA_NULL;
    isp_default->expander         = XMEDIA_NULL;
    isp_default->fpn              = XMEDIA_NULL;
    isp_default->gamma            = XMEDIA_NULL;
    isp_default->gcac             = XMEDIA_NULL;
    isp_default->hlc              = XMEDIA_NULL;
    isp_default->lcac             = XMEDIA_NULL;
    isp_default->lce              = XMEDIA_NULL;
    isp_default->mlsc_attr        = XMEDIA_NULL;
    isp_default->mlsc_lut         = XMEDIA_NULL;
    isp_default->pd_struct        = XMEDIA_NULL;
    isp_default->radial_crop      = XMEDIA_NULL;
    isp_default->rgbir            = XMEDIA_NULL;
    isp_default->rlsc_attr        = XMEDIA_NULL;
    isp_default->rlsc_lut         = XMEDIA_NULL;
    isp_default->sharpen          = XMEDIA_NULL;
    isp_default->stnr             = XMEDIA_NULL;
    isp_default->wdr              = XMEDIA_NULL;
    isp_default->ca               = XMEDIA_NULL;

    return XMEDIA_SUCCESS;
#else
    SENSOR_TRACE(MODULE_DBG_WARN, "Not support isp getting default param from imx586!\n ");

    return XMEDIA_ERRCODE_NOT_SUPPORT;
#endif
}

static xmedia_s32 imx586_get_isp_black_level(xmedia_u32 dev, xmedia_sensor_black_level *black_level)
{
    sensor_context *imx586_ctx = XMEDIA_NULL;
    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(black_level);
    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    // Don't need to update black level when iso change
    black_level->update = XMEDIA_FALSE;

    if (imx586_ctx->wdr_mode == XMEDIA_VIDEO_WDR_MODE_NONE) { // black level of linear mode
            black_level->black_level[0] = 0x100; // 256
            black_level->black_level[1] = 0x100; // 256
            black_level->black_level[2] = 0x100; // 256
            black_level->black_level[3] = 0x100; // 256
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_get_bayer_pattern(xmedia_u32 dev, xmedia_video_bayer_format *bayer_pattern)
{
    xmedia_u8                      i;
    xmedia_sensor_mirror_flip_type type;
    sensor_context                *imx586_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(bayer_pattern);
    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    if (imx586_ctx->mirror_en && imx586_ctx->flip_en) {
        type = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_MIRROR_FLIP;
    } else if (imx586_ctx->mirror_en && (!imx586_ctx->flip_en)) {
        type = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_MIRROR;
    } else if ((!imx586_ctx->mirror_en) && imx586_ctx->flip_en) {
        type = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_FLIP;
    } else {
        type = XMEDIA_SENSOR_MIRROR_FLIP_TYPE_NORMAL;
    }

    for (i = 0; i < IMX586_SPECS_MAX_NUM; i++) {
        if (g_imx586_property[i].width == imx586_ctx->size.width &&
            g_imx586_property[i].height == imx586_ctx->size.height &&
            g_imx586_property[i].wdr_mode == imx586_ctx->wdr_mode) {
            *bayer_pattern = g_imx586_property[i].bayer_format[type];
            break;
        }
    }

    if (i >= IMX586_SPECS_MAX_NUM) {
        *bayer_pattern = XMEDIA_VIDEO_BAYER_MAX;
        SENSOR_TRACE(MODULE_DBG_ERR, "ERR! Get bayer pattern failed!\n");
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_get_capability(xmedia_sensor_capability *capability)
{
    SENSOR_CHECK_PTR_RETURN(capability);
    memcpy(capability, &g_imx586_capability, sizeof(xmedia_sensor_capability));
    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_set_ae_wdr_attr(xmedia_u32 dev, xmedia_isp_ae_wdr_mode ae_wdr_mode)
{
    sensor_context *imx586_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    if (ae_wdr_mode >= XMEDIA_ISP_AE_WDR_MODE_MAX) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Not supported AE wdr mode!\n");
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    imx586_ctx->ae_wdr_mode = ae_wdr_mode;
    // maxtimegetcnt[dev]      = 0;

    return XMEDIA_SUCCESS;
}

// 用户期望第一帧生效的参数，且AE/AWB头几帧计算的基础
static xmedia_s32 imx586_set_init_param(xmedia_u32 dev, const xmedia_sensor_init_param *init_param)
{ // TODO: xmedia_sensor_init_param是否可以定义在ctx里？
    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(init_param);

    g_imx586_exposure[dev]      = init_param->exposure;
    g_imx586_sample_r_gain[dev] = init_param->sample_rgain;
    g_imx586_sample_b_gain[dev] = init_param->sample_bgain;

    g_imx586_wb_gain[dev][SENSOR_AWB_CHN_GIAN_R] = init_param->wb_rgain;
    g_imx586_wb_gain[dev][SENSOR_AWB_CHN_GIAN_G] = init_param->wb_ggain;
    g_imx586_wb_gain[dev][SENSOR_AWB_CHN_GIAN_B] = init_param->wb_bgain;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_get_ae_common_default(xmedia_u32 dev, sensor_context *sns_ctx,
                                               xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    sensor_context *imx586_ctx = XMEDIA_NULL;

    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    memset(&ae_sns_dft->ae_route_attr, 0, sizeof(xmedia_isp_ae_route));

    ae_sns_dft->full_lines_std = imx586_ctx->fl_std;
    ae_sns_dft->flicker_freq   = 50 * 256;
    ae_sns_dft->full_lines_max = IMX586_FULL_LINES_MAX;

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

    memcpy(&ae_sns_dft->piris_attr, &g_piris_attr, sizeof(xmedia_isp_piris_attr));
    ae_sns_dft->max_iris_f_no = XMEDIA_ISP_IRIS_F_NO_1_4;
    ae_sns_dft->min_iris_f_no = XMEDIA_ISP_IRIS_F_NO_5_6;

    ae_sns_dft->ae_route_ex_valid           = XMEDIA_FALSE;
    ae_sns_dft->ae_route_attr.total_num     = 0;
    ae_sns_dft->ae_ext_route_attr.total_num = 0;

    ae_sns_dft->lines_per_500ms = imx586_ctx->fl_std * 30 / 2;

    return XMEDIA_SUCCESS;
}

static xmedia_void imx586_get_ae_linear_default(xmedia_u32 dev, sensor_context *sns_ctx,
                                                xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    ae_sns_dft->max_again        = 65536;
    ae_sns_dft->min_again        = 1150;
    ae_sns_dft->max_again_target = ae_sns_dft->max_again;
    ae_sns_dft->min_again_target = ae_sns_dft->min_again;

    ae_sns_dft->max_dgain        = 16230;
    ae_sns_dft->min_dgain        = 1024;
    ae_sns_dft->max_dgain_target = ae_sns_dft->max_dgain;
    ae_sns_dft->min_dgain_target = ae_sns_dft->min_dgain;

    ae_sns_dft->ae_compensation = 0x38;
    ae_sns_dft->ae_exp_mode     = XMEDIA_ISP_AE_STRATEGY_EXP_HIGHLIGHT_PRIOR;

    ae_sns_dft->init_exposure = g_imx586_exposure[dev] ? g_imx586_exposure[dev] : 148859;

    ae_sns_dft->max_int_time        = sns_ctx->fl_std - IMX586_EXP_OFFSET_LINEAR;
    ae_sns_dft->min_int_time        = 16;
    ae_sns_dft->max_int_time_target = 65535;
    ae_sns_dft->min_int_time_target = 16;

    return;
}

static xmedia_s32 imx586_get_ae_default(xmedia_u32 dev, xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    xmedia_s32      ret;
    sensor_context *imx586_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(ae_sns_dft);
    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    memset(&ae_sns_dft->ae_route_attr, 0, sizeof(xmedia_isp_ae_route));

    ret = imx586_get_ae_common_default(dev, imx586_ctx, ae_sns_dft);
    SENSOR_CHECK_RET_RETURN(ret);

    switch (imx586_ctx->wdr_mode) {
        default:
        case XMEDIA_VIDEO_WDR_MODE_NONE:
            imx586_get_ae_linear_default(dev, imx586_ctx, ae_sns_dft);
            break;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_update_inttime(xmedia_u32 dev, xmedia_u32 int_time)
{
    sensor_context *imx586_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    imx586_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX586_REG_EXP_H].data = SENSOR_HIGH_8BITS(int_time);
    imx586_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[IMX586_REG_EXP_L].data = SENSOR_LOW_8BITS(int_time);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_calc_again(xmedia_u32 dev, xmedia_u32 *again_lin, xmedia_u32 *again_db)
{
    xmedia_u32 i;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(again_lin);
    SENSOR_CHECK_PTR_RETURN(again_db);

    if (*again_lin >= g_again_table[IMX586_AGAIN_TABLE_NUM - 1]) {
        *again_lin = g_again_table[IMX586_AGAIN_TABLE_NUM - 1];
        *again_db  = g_again_reg_table[IMX586_AGAIN_TABLE_NUM - 1];
        return XMEDIA_SUCCESS;
    }

    for (i = 1; i < IMX586_AGAIN_TABLE_NUM; i++) {
        if (*again_lin < g_again_table[i]) {
            *again_lin = g_again_table[i - 1];
            *again_db  = g_again_reg_table[i - 1];
            break;
        }
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_calc_dgain(xmedia_u32 dev, xmedia_u32 *dgain_lin, xmedia_u32 *dgain_db)
{
    xmedia_s32 i;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(dgain_lin);
    SENSOR_CHECK_PTR_RETURN(dgain_db);

    if (*dgain_lin >= g_dgain_table[IMX586_DGAIN_TABLE_NUM - 1]) {
        *dgain_lin = g_dgain_table[IMX586_DGAIN_TABLE_NUM - 1];
        *dgain_db  = g_dgain_reg_table[IMX586_DGAIN_TABLE_NUM - 1];
        return XMEDIA_SUCCESS;
    }

    for (i = 1; i < IMX586_DGAIN_TABLE_NUM; i++) {
        if (*dgain_lin < g_dgain_table[i]) {
            *dgain_lin = g_dgain_table[i - 1];
            *dgain_db  = g_dgain_reg_table[i - 1];
            break;
        }
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_update_gains(xmedia_u32 dev, xmedia_u32 again, xmedia_u32 dgain)
{
    sensor_context *imx586_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_AGAIN_H].data = SENSOR_HIGH_8BITS(again);
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_AGAIN_L].data = SENSOR_LOW_8BITS(again);
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_DGAIN_H].data = SENSOR_HIGH_8BITS(dgain);
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_DGAIN_L].data = SENSOR_LOW_8BITS(dgain);

    return XMEDIA_SUCCESS;
}

#define GOLDEN_RGAIN 0
#define GOLDEN_BGAIN 0

static xmedia_s32 imx586_get_awb_default(xmedia_u32 dev, xmedia_isp_awb_sensor_default *awb_sns_dft)
{
    sensor_context *imx586_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(awb_sns_dft);
    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    memset(awb_sns_dft, 0, sizeof(xmedia_isp_awb_sensor_default));
    awb_sns_dft->wb_ref_temp = 4950;

    awb_sns_dft->gain_offset[XMEDIA_SENSOR_BAYER_CHN_R]  = 0x1C2;
    awb_sns_dft->gain_offset[XMEDIA_SENSOR_BAYER_CHN_GR] = 0x100;
    awb_sns_dft->gain_offset[XMEDIA_SENSOR_BAYER_CHN_GB] = 0x100;
    awb_sns_dft->gain_offset[XMEDIA_SENSOR_BAYER_CHN_B]  = 0x1BF;

    awb_sns_dft->wb_para[0]      = -53;
    awb_sns_dft->wb_para[1]      = 309;
    awb_sns_dft->wb_para[2]      = 0;
    awb_sns_dft->wb_para[3]      = 160279;
    awb_sns_dft->wb_para[4]      = 128;
    awb_sns_dft->wb_para[5]      = -110119;
    awb_sns_dft->golden_rgain    = GOLDEN_RGAIN;
    awb_sns_dft->golden_bgain    = GOLDEN_BGAIN;
    awb_sns_dft->awb_runinterval = 2;
    switch (imx586_ctx->wdr_mode) {
        default:
        case XMEDIA_VIDEO_WDR_MODE_NONE:
            memcpy(&awb_sns_dft->ccm, &g_awb_ccm, sizeof(xmedia_isp_awb_ccm));
            memcpy(&awb_sns_dft->agc_tbl, &g_awb_agc_table, sizeof(xmedia_isp_awb_agc_table));
            break;
    }

    awb_sns_dft->init_rgain   = g_imx586_wb_gain[dev][0];
    awb_sns_dft->init_ggain   = g_imx586_wb_gain[dev][1];
    awb_sns_dft->init_bgain   = g_imx586_wb_gain[dev][2];
    awb_sns_dft->sample_rgain = g_imx586_sample_r_gain[dev];
    awb_sns_dft->sample_bgain = g_imx586_sample_b_gain[dev];

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_get_max_fps(xmedia_u8 img_mode, xmedia_float *max_fps)
{
    switch (img_mode) {
        case IMX586_4LANE_3840X2160_30FPS_LINEAR_MODE:
            *max_fps = 30.0;
            break;

        case IMX586_4LANE_8000X6000_6FPS_LINEAR_MODE:
            *max_fps = 6.0;
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support img mode: %d\n", img_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_standby(xmedia_u32 dev)
{
    imx586_write_reg(dev, 0x0100, 0x00); // STANDBY

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_resume(xmedia_u32 dev)
{
    imx586_write_reg(dev, 0x0100, 0x01); // standby

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_config_init_param(xmedia_u32 dev)
{
    xmedia_u32      i;
    sensor_context *imx586_ctx   = XMEDIA_NULL;
    xmedia_s32      ret          = XMEDIA_SUCCESS;
    xmedia_u32      reg_data_sum = 0;

    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    // exceptional process for AE unregister. exclude GROUP_HOLD.
    for (i = 1; i < imx586_ctx->regs_info[SENSOR_CUR_FRAME].reg_num - 1; i++) {
        reg_data_sum += imx586_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].data;
    }

    if (reg_data_sum == 0) {
        return XMEDIA_SUCCESS;
    }

    SENSOR_PRINT("config init param.\n");
    for (i = 0; i < imx586_ctx->regs_info[SENSOR_CUR_FRAME].reg_num; i++) {
        ret |= imx586_write_reg(dev, imx586_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].reg_addr,
                                imx586_ctx->regs_info[SENSOR_CUR_FRAME].i2c_data[i].data);
    }

    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d] config init param failed!\n", dev);
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_start(xmedia_u32 dev)
{
    xmedia_s32               ret;
    xmedia_u8                img_mode;
    xmedia_sensor_mipi_lanes mipi_lanes;
    xmedia_sensor_work_mode  work_mode;
    sensor_context          *imx586_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    work_mode  = imx586_ctx->work_mode;
    mipi_lanes = imx586_ctx->lanes;
    img_mode   = imx586_ctx->img_mode;

    printf("imx586_ctx->lanes = %d\n", mipi_lanes);

    if (work_mode != XMEDIA_SENSOR_WORK_MODE_NORMAL || mipi_lanes != XMEDIA_SENSOR_MIPI_LANES_4L) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Not support, please check param!\n");
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    if (imx586_ctx->init_mode == XMEDIA_SENSOR_INIT_MODE_NORMAL) {
        ret = imx586_init_image(dev, img_mode);
        SENSOR_CHECK_RET_RETURN(ret);
    }

    imx586_delay_ms(10);
    ret = imx586_config_init_param(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = imx586_set_mirror_flip(dev, imx586_ctx->mirror_en, imx586_ctx->flip_en);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_stop(xmedia_u32 dev)
{
    xmedia_s32 ret;

    SENSOR_CHECK_DEV_RETURN(dev);
    ret = imx586_standby(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_search_dev(xmedia_u32 pipe, xmedia_u32 *dev)
{
    xmedia_u32 index;

    SENSOR_CHECK_PTR_RETURN(dev);

    for (index = 0; index < XMEDIA_SENSOR_DEV_MAX_NUM; index++) {
        if (g_imx586_dev_map[index] == SENSOR_DEV_INVALID) {
            g_imx586_dev_map[index] = pipe;
            *dev                    = index;
            return XMEDIA_SUCCESS;
        }
    }

    SENSOR_TRACE(MODULE_DBG_ERR, "all sensor dev are registered!\n");
    return XMEDIA_FAILURE;
}

static xmedia_s32 imx586_match_dev(xmedia_u32 pipe, xmedia_u32 *dev)
{
    xmedia_u32 index;

    SENSOR_CHECK_PTR_RETURN(dev);

    for (index = 0; index < XMEDIA_SENSOR_DEV_MAX_NUM; index++) {
        if (g_imx586_dev_map[index] == pipe) {
            *dev = index;
            return XMEDIA_SUCCESS;
        }
    }

    SENSOR_TRACE(MODULE_DBG_ERR, "There is no sensor dev to match pipe[%d]!\n", pipe);
    return XMEDIA_ERRCODE_NOT_BIND;
}

static xmedia_s32 imx586_get_min_fps(xmedia_u8 img_mode, xmedia_float *min_fps)
{ // TO-DO：min fps is to be confirmed.
    switch (img_mode) {
        case IMX586_4LANE_3840X2160_30FPS_LINEAR_MODE:
            *min_fps = 1.403;
            break;

        case IMX586_4LANE_8000X6000_6FPS_LINEAR_MODE:
            *min_fps = 1.403;
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support img mode: %d\n", img_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }
    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_get_vmax(xmedia_u8 img_mode, xmedia_u32 *vmax)
{
    switch (img_mode) {
        case IMX586_4LANE_3840X2160_30FPS_LINEAR_MODE:
            *vmax = IMX586_VMAX_4LANE_3840X2160_30FPS_LINEAR;
            break;

        case IMX586_4LANE_8000X6000_6FPS_LINEAR_MODE:
            *vmax = IMX586_VMAX_4LANE_8000X3000_6FPS_LINEAR;
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support img mode: %d\n", img_mode);
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }
    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_get_reg_info(xmedia_u32 dev, xmedia_sensor_regs_info *sns_regs_info)
{
    xmedia_s32      i;
    sensor_context *imx586_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(sns_regs_info);
    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    for (i = 0; i < imx586_ctx->regs_info[0].reg_num; i++) {
        if (imx586_ctx->regs_info[0].i2c_data[i].data == imx586_ctx->regs_info[1].i2c_data[i].data) {
            imx586_ctx->regs_info[0].i2c_data[i].update = XMEDIA_FALSE;
        } else {
            imx586_ctx->regs_info[0].i2c_data[i].update                           = XMEDIA_TRUE;
        }
    }

    for (i = 1; i < imx586_ctx->regs_info[0].reg_num - 1; i++) {
        if (imx586_ctx->regs_info[0].i2c_data[i].update == XMEDIA_TRUE) {
            imx586_ctx->regs_info[0].i2c_data[IMX586_REG_GROUP_HOLD_START].update = XMEDIA_TRUE;
            imx586_ctx->regs_info[0].i2c_data[IMX586_REG_GROUP_HOLD_END].update   = XMEDIA_TRUE;
            break;
        }
    }

    memcpy(sns_regs_info, &imx586_ctx->regs_info[0], sizeof(xmedia_sensor_regs_info));
    memcpy(&imx586_ctx->regs_info[1], &imx586_ctx->regs_info[0], sizeof(xmedia_sensor_regs_info));

    imx586_ctx->fl[1] = imx586_ctx->fl[0];
    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_calc_fps(xmedia_float fps, sensor_context *imx586_ctx, xmedia_u32 *full_lines)
{
    xmedia_s32   ret;
    xmedia_float max_fps;
    xmedia_float min_fps;
    xmedia_u32   vmax;

    ret = imx586_get_max_fps(imx586_ctx->img_mode, &max_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = imx586_get_min_fps(imx586_ctx->img_mode, &min_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = imx586_get_vmax(imx586_ctx->img_mode, &vmax);
    SENSOR_CHECK_RET_RETURN(ret);

    if ((fps > max_fps) || (fps < min_fps)) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Not support Fps: %f, range of fps is [%f, %f]\n", fps, min_fps, max_fps);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    *full_lines = vmax * max_fps / SENSOR_DIV_0_TO_1_FLOAT(fps);
    *full_lines = SENSOR_MIN(*full_lines, IMX586_FULL_LINES_MAX);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_set_fps(xmedia_u32 dev, xmedia_float fps, xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    xmedia_u32      full_lines;
    xmedia_s32      ret;
    sensor_context *imx586_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(ae_sns_dft);
    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    ret = imx586_calc_fps(fps, imx586_ctx, &full_lines);
    SENSOR_CHECK_RET_RETURN(ret);

    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_VMAX_H].data = SENSOR_HIGH_8BITS(full_lines);
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_VMAX_L].data = SENSOR_LOW_8BITS(full_lines);

    imx586_ctx->fl_std               = full_lines;
    imx586_ctx->fps                  = fps;
    imx586_ctx->fl[SENSOR_CUR_FRAME] = imx586_ctx->fl_std;
    ae_sns_dft->fps                  = fps;
    ae_sns_dft->full_lines_std       = imx586_ctx->fl_std;
    ae_sns_dft->max_int_time         = imx586_ctx->fl_std - IMX586_EXP_OFFSET_LINEAR;
    ae_sns_dft->full_lines           = imx586_ctx->fl[SENSOR_CUR_FRAME];

    SENSOR_PRINT("dev[%d]- imx586 set fps: %f\n", dev, fps);
    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_set_slow_framerate(xmedia_u32 dev, xmedia_u32 full_lines,
                                            xmedia_isp_ae_sensor_default *ae_sns_dft)
{
    sensor_context *imx586_ctx = XMEDIA_NULL;
    xmedia_float    max_fps;
    xmedia_u32      vmax;
    xmedia_s32      ret;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(ae_sns_dft);
    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    if (imx586_ctx->work_mode != XMEDIA_SENSOR_WORK_MODE_NORMAL) {
        SENSOR_TRACE(MODULE_DBG_ERR, "work mode[%d] param invalid!\n", imx586_ctx->work_mode);
        return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    full_lines += IMX586_EXP_OFFSET_LINEAR;

    ret = imx586_get_max_fps(imx586_ctx->img_mode, &max_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = imx586_get_vmax(imx586_ctx->img_mode, &vmax);
    SENSOR_CHECK_RET_RETURN(ret);

    full_lines        = SENSOR_MIN(full_lines, IMX586_FULL_LINES_MAX);
    imx586_ctx->fl[0] = full_lines;
    imx586_ctx->fps   = max_fps * vmax / full_lines;

    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_VMAX_H].data = SENSOR_HIGH_8BITS(imx586_ctx->fl[0]);
    imx586_ctx->regs_info[0].i2c_data[IMX586_REG_VMAX_L].data = SENSOR_LOW_8BITS(imx586_ctx->fl[0]);

    ae_sns_dft->full_lines   = imx586_ctx->fl[0];
    ae_sns_dft->max_int_time = imx586_ctx->fl[0] - IMX586_EXP_OFFSET_LINEAR;

    SENSOR_PRINT("dev[%d]- imx586 set fps: %f\n", dev, imx586_ctx->fps);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_get_max_inttime(xmedia_u32 dev, xmedia_sensor_ae_inttime_attr *inttime_attr)
{
    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_get_fps(xmedia_u32 dev, xmedia_float *fps, xmedia_float *min_fps, xmedia_float *max_fps)
{
    xmedia_s32      ret;
    sensor_context *imx586_ctx = XMEDIA_NULL;

    SENSOR_CHECK_DEV_RETURN(dev);
    SENSOR_CHECK_PTR_RETURN(fps);
    SENSOR_CHECK_PTR_RETURN(min_fps);
    SENSOR_CHECK_PTR_RETURN(max_fps);
    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    ret = imx586_get_min_fps(imx586_ctx->img_mode, min_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    ret = imx586_get_max_fps(imx586_ctx->img_mode, max_fps);
    SENSOR_CHECK_RET_RETURN(ret);
    *fps = imx586_ctx->fps;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 imx586_init_register_func(xmedia_sensor_register_info *info)
{
    SENSOR_CHECK_PTR_RETURN(info);

    memcpy(info->sensor_name, IMX586_NAME, sizeof(IMX586_NAME));

    // Called by user
    info->isp_func.pfn_sensor_get_property   = imx586_get_property;
    info->isp_func.pfn_sensor_set_work_mode  = imx586_set_work_mode;
    info->isp_func.pfn_sensor_set_mipi_lanes = imx586_set_mipi_lanes;
    info->isp_func.pfn_sensor_mirror         = imx586_mirror;
    info->isp_func.pfn_sensor_flip           = imx586_flip;
    info->isp_func.pfn_sensor_set_bus_info   = imx586_set_bus_info;
    info->isp_func.pfn_sensor_set_dev_addr   = imx586_set_dev_addr;
    info->isp_func.pfn_sensor_set_init_param = imx586_set_init_param;
    info->isp_func.pfn_sensor_start          = imx586_start;
    info->isp_func.pfn_sensor_stop           = imx586_stop;
    info->isp_func.pfn_sensor_standby        = imx586_standby;
    info->isp_func.pfn_sensor_resume         = imx586_resume;
    info->isp_func.pfn_sensor_write_reg      = imx586_write_reg;
    info->isp_func.pfn_sensor_read_reg       = imx586_read_reg;
    info->isp_func.pfn_sensor_init           = imx586_init;
    info->isp_func.pfn_sensor_exit           = imx586_exit;

    // called by ISP
    info->isp_func.pfn_sensor_set_attr            = imx586_set_attr;
    info->isp_func.pfn_sensor_get_isp_default     = imx586_get_isp_default;
    info->isp_func.pfn_sensor_get_isp_black_level = imx586_get_isp_black_level;
    info->isp_func.pfn_sensor_get_reg_info        = imx586_get_reg_info;
    info->isp_func.pfn_sensor_get_bayer_pattern   = imx586_get_bayer_pattern;
    info->isp_func.pfn_sensor_get_capability      = imx586_get_capability;
    info->isp_func.pfn_sensor_get_dev_addr        = imx586_get_dev_addr;
    info->isp_func.pfn_sensor_get_fps             = imx586_get_fps;

    // AE
    info->ae_func.pfn_sensor_get_ae_default     = imx586_get_ae_default;
    info->ae_func.pfn_sensor_set_fps            = imx586_set_fps;
    info->ae_func.pfn_sensor_set_slow_framerate = imx586_set_slow_framerate;
    info->ae_func.pfn_sensor_get_max_inttime    = imx586_get_max_inttime;
    info->ae_func.pfn_sensor_update_inttime     = imx586_update_inttime;
    info->ae_func.pfn_sensor_calc_again         = imx586_calc_again;
    info->ae_func.pfn_sensor_calc_dgain         = imx586_calc_dgain;
    info->ae_func.pfn_sensor_update_gains       = imx586_update_gains;
    info->ae_func.pfn_sensor_set_ae_wdr_attr    = imx586_set_ae_wdr_attr;

    // AWB
    info->awb_func.pfn_sensor_get_awb_default = imx586_get_awb_default;

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx586_register(xmedia_u32 pipe)
{
    xmedia_s32                  ret;
    xmedia_u32                  dev;
    xmedia_sensor_register_info info;

    SENSOR_CHECK_PIPE_RETURN(pipe);

    ret = imx586_search_dev(pipe, &dev);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = imx586_ctx_init(dev);
    SENSOR_CHECK_RET_RETURN(ret);

    memset(&info, 0, sizeof(xmedia_sensor_register_info));

    info.dev_id = dev;
    ret         = imx586_init_register_func(&info);
    SENSOR_CHECK_RET_RETURN(ret);

    ret = xmedia_isp_register_sensor(pipe, &info);
    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "IMX586 register failed! error code = 0x%x.\n", ret);
        return ret;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx586_unregister(xmedia_u32 pipe)
{
    xmedia_s32 ret;
    xmedia_u32 dev;
    sensor_context *imx586_ctx = XMEDIA_NULL;

    SENSOR_CHECK_PIPE_RETURN(pipe);

    ret = imx586_match_dev(pipe, &dev);
    if (ret != XMEDIA_SUCCESS) {
        SENSOR_PRINT("IMX586 need not unregister function!\n");
        return XMEDIA_SUCCESS;
    }

    IMX586_GET_CTX(dev, imx586_ctx);
    SENSOR_CHECK_PTR_RETURN(imx586_ctx);

    if (imx586_ctx->init == XMEDIA_TRUE) {
        SENSOR_PRINT("Operation not allowed, please EXIT at first!\n");
        return XMEDIA_ERRCODE_NOT_PERMITTED;
    }

    ret = xmedia_isp_unregister_sensor(pipe, dev);
    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "IMX586 unregister function failed!\n");
        return XMEDIA_FAILURE;
    }

    imx586_ctx_exit(dev);
    g_imx586_dev_map[dev] = SENSOR_DEV_INVALID;

    return XMEDIA_SUCCESS;
}
