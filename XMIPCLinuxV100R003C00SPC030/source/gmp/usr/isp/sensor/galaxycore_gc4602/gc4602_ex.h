#ifndef __GC4602_EX_H__
#define __GC4602_EX_H__
#ifdef __cplusplus
extern "C" {
#endif
// Piris attr
static const xmedia_isp_piris_attr g_gc4602_piris_attr = {
    0,
    1,
    94,
    62,
     // Step-F number mapping table. Must be from small to large. F1.0 is 1024 and F32.0 is 1
    {30, 35, 40, 45, 50, 56, 61, 67, 73, 79, 85, 92, 98, 105, 112, 120, 127, 135, 143, 150, 158,
     166, 174, 183, 191, 200, 208, 217, 225, 234, 243, 252, 261, 270, 279, 289, 298, 307, 316, 325, 335, 344,
     353, 362, 372, 381, 390, 399, 408, 417, 426, 435, 444, 453, 462, 470, 478, 486, 493, 500, 506, 512},
    XMEDIA_ISP_IRIS_F_NO_1_4,
    XMEDIA_ISP_IRIS_F_NO_5_6
};

static const xmedia_isp_awb_ccm g_gc4602_awb_ccm = {
    4,
    {
        {
            6150,
            {
                0x0228,0x8102,0x8026,
                0x8052,0x01C6,0x8074,
                0x8029,0x80D9,0x0202,
            },
        },
        {
            4850,
        {
                0x01C4,0x80CC,0x0008,
                0x8057,0x0196,0x803F,
                0x8001,0x80C5,0x01C6,
             },
        },
        {
            3650,
             {
                0x01C0,0x80AB,0x8015,
                0x8041,0x0164,0x8023,
                0x8001,0x80DA,0x01DB,
             },
        },
        {
            2650,
             {
                0x0198,0x807A,0x801E,
                0x8056,0x017D,0x8027,
                0x0027,0x814E,0x0227,
             },
        }
    }
};

static const xmedia_isp_awb_agc_table g_gc4602_awb_agc_table = {
    /* bvalid */
    1,
    /* saturation */
    /*  1,    2,    4,    8,   16,   32,   64,  128,  256,  512, 1024, 2048, 4096, 8192, 16384, 32768*/
    { 120,  120,  120,   110,  105,  100,  98,  94,  94,   90,   90,   90,   90,   90,    90,    90}
};
static const xmedia_isp_awb_agc_table g_gc4602_awb_wdr_agc_table = {
    /* bvalid */
    1,
    /* saturation */
    /*  1,    2,    4,    8,   16,   32,   64,  128,  256,  512, 1024, 2048, 4096, 8192, 16384, 32768 */
    { 100,  100,   95,   90,   80,   80,   85,   78,   70,   66,   66,   66,   66,   66,    66,    66}
};

#ifdef __cplusplus
}
#endif
#endif
