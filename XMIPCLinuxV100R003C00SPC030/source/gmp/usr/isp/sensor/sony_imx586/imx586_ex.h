/*
 * Copyright (c) XMEDIA. All rights reserved.
 */
#ifndef __IMX586_EX_H__
#define __IMX586_EX_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Piris attr */
static xmedia_isp_piris_attr g_piris_attr = {
/*
    0,      // bStepFNOTableChange
    1,      // bZeroIsMax
    94,     // u16TotalStep
    62,     // u16StepCount
    // Step-F number mapping table. Must be from small to large. F1.0 is 1024 and F32.0 is 1
    {30, 35, 40, 45, 50, 56, 61, 67, 73, 79, 85, 92, 98, 105, 112, 120, 127, 135, 143, 150, 158, 166, 174, 183, 191, 200, 208, 217, 225, 234, 243, 252, 261, 270, 279, 289, 298, 307, 316, 325, 335, 344, 353, 362, 372, 381, 390, 399, 408, 417, 426, 435, 444, 453, 462, 470, 478, 486, 493, 500, 506, 512},
    ISP_IRIS_F_NO_1_4, // enMaxIrisFNOTarget
    ISP_IRIS_F_NO_5_6  // enMinIrisFNOTarget
*/
};

static xmedia_isp_awb_ccm g_awb_ccm = {
    4,
    {
        {
            6420,
            { 577, 33064, 32793, 32872, 425, 32833, 5, 33063, 546 },
        },
        {
            4850,
            { 565, 33043, 32802, 32886, 413, 32807, 11, 33075, 552 },
        },
        {
            3630,
            { 549, 33037, 32792, 32890, 393, 32783, 34, 33075, 529 },
        },
        {
            2525,
            { 449, 32878, 32851, 32883, 398, 32795, 15, 33276, 749 },
        },
    },
};

static xmedia_isp_awb_agc_table g_awb_agc_table = {
    /* bvalid */
    1,

    /* 1,  2,  4,  8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384, 32768 */
    /* saturation */
    { 128, 128, 128, 128, 124, 120, 116, 112, 108, 104, 100, 94, 90, 90, 90, 90 }
};

#ifdef __cplusplus
}
#endif

#endif