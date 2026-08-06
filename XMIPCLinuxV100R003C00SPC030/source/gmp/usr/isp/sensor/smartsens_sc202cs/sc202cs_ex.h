#ifndef __SC202CS_EX_H__
#define __SC202CS_EX_H__

#ifdef __cplusplus
extern "C" {
#endif

// Piris attr
static const xmedia_isp_piris_attr g_sc202cs_piris_attr = {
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

static const xmedia_isp_awb_ccm g_sc202cs_awb_ccm = {
    4,
    {
        {
            6150,
            {

                0x018C,  0x805D,  0x802F,
                0x803E,  0x0184,  0x8046,
                0x8001,  0x80C5,  0x01C6
            },
        },

        {
            4850,
            {

                0x01FA,  0x80E0,  0x801A,
                0x8063,  0x0177,  0x8014,
                0x8013,  0x811F,  0x0232
            },
        },

        {
            3650,
            {

                0x01CB,  0x8030,  0x809B,
                0x806B,  0x01BD,  0x8052,
                0x800C,  0x80ED,  0x01F9
            },
        },

        {
            2650,
            {
                0x01B9,  0x80A5,  0x8014,
                0x8090,  0x01A7,  0x8017,
                0x801D,  0x8159,  0x0276
            },
        },
    },
};

static const xmedia_isp_awb_agc_table g_sc202cs_awb_agc_table = {
    /* bvalid */
    1,

    /* saturation */
    /*  1,    2,    4,    8,   16,   32,   64,  128,  256,  512, 1024, 2048, 4096, 8192, 16384, 32768 */
    {0x80, 0x78, 0x73, 0x6E, 0x69, 0x5F, 0x58, 0x50, 0x48, 0x40, 0x38, 0x38, 0x38, 0x38,  0x38,  0x38}
};

#ifdef __cplusplus
}
#endif

#endif
