#include "config.h"
#include "string.h"
#include "stdlib.h"
#include "stdio.h"
#include "xmedia_type.h"
#include "xmedia_isp.h"
#include "xmedia_errcode.h"
#include "isp_def.h"
#include "hal_isp.h"
#include "i2c_dev.h"
#include "reserved_mem.h"

typedef union
{
    struct
    {
        unsigned int    enable                              : 1; /* [0 : 0]  */
        unsigned int    reserved_0                          : 31; /* [31 : 1]  */
    } bits;

    unsigned int    u32;
} u_blc1_ch0_blc1000;

typedef union
{
    struct
    {
        unsigned int    global_offset_0                     : 16; /* [15 : 0]  */
        unsigned int    global_offset_1                     : 16; /* [31 : 16]  */
    } bits;

    unsigned int    u32;
} u_blc1_ch0_blc1001;

typedef union
{
    struct
    {
        unsigned int    global_offset_2                     : 16; /* [15 : 0]  */
        unsigned int    global_offset_3                     : 16; /* [31 : 16]  */
    } bits;

    unsigned int    u32;
} u_blc1_ch0_blc1002;

typedef union
{
    struct
    {
        unsigned int    enable                              : 1; /* [0 : 0]  */
        unsigned int    reserved_0                          : 31; /* [31 : 1]  */
    } bits;

    unsigned int    u32;
} u_blc1_ch1_blc1000;

typedef union
{
    struct
    {
        unsigned int    global_offset_0                     : 16; /* [15 : 0]  */
        unsigned int    global_offset_1                     : 16; /* [31 : 16]  */
    } bits;


    unsigned int    u32;
} u_blc1_ch1_blc1001;

typedef union
{
    struct
    {
        unsigned int    global_offset_2                     : 16; /* [15 : 0]  */
        unsigned int    global_offset_3                     : 16; /* [31 : 16]  */
    } bits;

    unsigned int    u32;
} u_blc1_ch1_blc1002;

typedef union
{
    struct
    {
        unsigned int    enable                              : 1; /* [0 : 0]  */
        unsigned int    reserved_0                          : 31; /* [31 : 1]  */
    } bits;

    unsigned int    u32;
} u_dgn1_ch0_hreg000;

typedef union
{
    struct
    {
        unsigned int    digital_gain_0                      : 16; /* [15 : 0]  */
        unsigned int    digital_gain_1                      : 16; /* [31 : 16]  */
    } bits;

    unsigned int    u32;
} u_dgn1_ch0_digital_gain;

typedef union
{
    struct
    {
        unsigned int    blc_in_0                            : 16; /* [15 : 0]  */
        unsigned int    blc_in_1                            : 16; /* [31 : 16]  */
    } bits;

    unsigned int    u32;
} u_dgn1_ch0_blc_in;

typedef union
{
    struct
    {
        unsigned int    blc_out_0                           : 16; /* [15 : 0]  */
        unsigned int    blc_out_1                           : 16; /* [31 : 16]  */
    } bits;

    unsigned int    u32;
} u_dgn1_ch0_blc_out;

typedef union
{
    struct
    {
        unsigned int    enable                              : 1; /* [0 : 0]  */
        unsigned int    reserved_0                          : 31; /* [31 : 1]  */
    } bits;

    unsigned int    u32;
} u_dgn1_ch1_hreg000;

typedef union
{
    struct
    {
        unsigned int    digital_gain_0                      : 16; /* [15 : 0]  */
        unsigned int    digital_gain_1                      : 16; /* [31 : 16]  */
    } bits;

    unsigned int    u32;
} u_dgn1_ch1_digital_gain;

typedef union
{
    struct
    {
        unsigned int    blc_in_0                            : 16; /* [15 : 0]  */
        unsigned int    blc_in_1                            : 16; /* [31 : 16]  */
    } bits;

    unsigned int    u32;
} u_dgn1_ch1_blc_in;

typedef union
{
    struct
    {
        unsigned int    blc_out_0                           : 16; /* [15 : 0]  */
        unsigned int    blc_out_1                           : 16; /* [31 : 16]  */
    } bits;

    unsigned int    u32;
} u_dgn1_ch1_blc_out;

typedef union
{
    struct
    {
        unsigned int    ae_cfa_enable                       : 1; /* [0 : 0]  */
        unsigned int    reserved_2                          : 15; /* [15 : 1]  */
        unsigned int    ae_cfa_tile_num_col                 : 5; /* [20 : 16]  */
        unsigned int    reserved_1                          : 3; /* [23 : 21]  */
        unsigned int    ae_cfa_tile_num_row                 : 4; /* [27 : 24]  */
        unsigned int    reserved_0                          : 4; /* [31 : 28]  */
    } bits;

    unsigned int    u32;
} u_aac_be000;

typedef union
{
    struct
    {
        unsigned int    ae_cfa_tile_col_start               : 12; /* [11 : 00]  */
        unsigned int    reserved_1                          : 4; /* [15 : 12]  */
        unsigned int    ae_cfa_tile_row_start               : 12; /* [27 : 16]  */
        unsigned int    reserved_0                          : 4; /* [31 : 28]  */
    } bits;

    unsigned int    u32;
} u_aac_be001;

typedef union
{
    struct
    {
        unsigned int    ae_cfa_tile_max_thresh              : 16; /* [15 : 00]  */
        unsigned int    ae_cfa_tile_min_thresh              : 16; /* [31 : 16]  */
    } bits;

    unsigned int    u32;
} u_aac_be002;

typedef union
{
    struct
    {
        unsigned int    ae_cfa_tile_width                   : 9; /* [08 : 00]  */
        unsigned int    reserved_2                          : 7; /* [15 : 9]  */
        unsigned int    ae_cfa_tile_height                  : 9; /* [24 : 16]  */
        unsigned int    reserved_1                          : 3; /* [27 : 25]  */
        unsigned int    ae_stat_location                    : 2; /* [29 : 28]  */
        unsigned int    reserved_0                          : 2; /* [31 : 30]  */
    } bits;

    unsigned int    u32;
} u_aac_be003;

typedef union
{
    struct
    {
        unsigned int    hist_cfa_mode                       : 2; /* [01 : 00]  */
        unsigned int    hist_fourmode                       : 2; /* [03 : 02]  */
        unsigned int    single_color_bin                    : 2; /* [05 : 04]  */
        unsigned int    hist_offset_x                       : 1; /* [06 : 06]  */
        unsigned int    hist_offset_y                       : 1; /* [07 : 07]  */
        unsigned int    hist_skipmode_x                     : 3; /* [10 : 08]  */
        unsigned int    reserved_2                          : 1; /* [11 : 11]  */
        unsigned int    hist_skipmode_y                     : 3; /* [14 : 12]  */
        unsigned int    reserved_1                          : 1; /* [15 : 15]  */
        unsigned int    hist_sqrtmode                       : 1; /* [16 : 16]  */
        unsigned int    avg_sqrtmode                        : 1; /* [17 : 17]  */
        unsigned int    reserved_0                          : 14; /* [31 : 18]  */
    } bits;

    unsigned int    u32;
} u_aac_be004;

typedef union
{
    struct
    {
        unsigned int    awb_cfa_enable                      : 1; /* [00 : 00]  */
        unsigned int    reserved_2                          : 15; /* [15 : 1]  */
        unsigned int    awb_cfa_tile_num_col                : 5; /* [20 : 16]  */
        unsigned int    reserved_1                          : 3; /* [23 : 21]  */
        unsigned int    awb_cfa_tile_num_row                : 5; /* [28 : 24]  */
        unsigned int    reserved_0                          : 3; /* [31 : 29]  */
    } bits;

    unsigned int    u32;
} u_aac_be065;

typedef union
{
    struct
    {
        unsigned int    awb_cfa_tile_col_start              : 12; /* [11 : 00]  */
        unsigned int    reserved_1                          : 4; /* [15 : 12]  */
        unsigned int    awb_cfa_tile_row_start              : 12; /* [27 : 16]  */
        unsigned int    reserved_0                          : 4; /* [31 : 28]  */
    } bits;

    unsigned int    u32;
} u_aac_be066;

typedef union
{
    struct
    {
        unsigned int    awb_cfa_tile_min_thresh             : 16; /* [15 : 00]  */
        unsigned int    awb_cfa_tile_max_thresh             : 16; /* [31 : 16]  */
    } bits;

    unsigned int    u32;
} u_aac_be067;

typedef union
{
    struct
    {
        unsigned int    awb_cfa_tile_width                  : 8; /* [07 : 00]  */
        unsigned int    awb_cfa_tile_height                 : 8; /* [15 : 08]  */
        unsigned int    reserved_1                          : 12; /* [27 : 16]  */
        unsigned int    awb_stat_location                   : 2; /* [29 : 28]  */
        unsigned int    reserved_0                          : 2; /* [31 : 30]  */
    } bits;

    unsigned int    u32;
} u_aac_be068;

typedef union
{
    struct
    {
        unsigned int    awb_cfa_tile_max_r_g                : 12; /* [11 : 00]  */
        unsigned int    reserved_1                          : 4; /* [15 : 12]  */
        unsigned int    awb_cfa_tile_min_r_g                : 12; /* [27 : 16]  */
        unsigned int    reserved_0                          : 4; /* [31 : 28]  */
    } bits;

    unsigned int    u32;
} u_aac_be069;

typedef union
{
    struct
    {
        unsigned int    awb_cfa_tile_max_b_g                : 12; /* [11 : 00]  */
        unsigned int    reserved_1                          : 4; /* [15 : 12]  */
        unsigned int    awb_cfa_tile_min_b_g                : 12; /* [27 : 16]  */
        unsigned int    reserved_0                          : 4; /* [31 : 28]  */
    } bits;

    unsigned int    u32;
} u_aac_be070;

typedef union
{
    struct
    {
        unsigned int    awb_pseudo_y_pixel_weight_0         : 4; /* [03 : 00]  */
        unsigned int    reserved_3                          : 4; /* [7 : 4]  */
        unsigned int    awb_pseudo_y_pixel_weight_1         : 4; /* [11 : 08]  */
        unsigned int    reserved_2                          : 4; /* [15 : 12]  */
        unsigned int    awb_pseudo_y_pixel_weight_2         : 4; /* [19 : 16]  */
        unsigned int    reserved_1                          : 4; /* [23 : 20]  */
        unsigned int    awb_pseudo_y_pixel_weight_3         : 4; /* [27 : 24]  */
        unsigned int    reserved_0                          : 4; /* [31 : 28]  */
    } bits;

    unsigned int    u32;
} u_aac_be071;

typedef union
{
    struct
    {
        unsigned int    aac_gain_wb_mul_0                   : 12; /* [11 : 00]  */
        unsigned int    reserved_1                          : 4; /* [15 : 12]  */
        unsigned int    aac_gain_wb_mul_1                   : 12; /* [27 : 16]  */
        unsigned int    reserved_0                          : 4; /* [31 : 28]  */
    } bits;

    unsigned int    u32;
} u_aac_be072;

typedef union
{
    struct
    {
        unsigned int    aac_gain_wb_mul_2                   : 12; /* [11 : 00]  */
        unsigned int    reserved_0                          : 20; /* [31 : 12]  */
    } bits;

    unsigned int    u32;
} u_aac_be073;

typedef union
{
    struct
    {
        unsigned int    domain_weight_stats_ae_tile_0       : 4; /* [3 : 0]  */
        unsigned int    domain_weight_stats_ae_tile_1       : 4; /* [7 : 4]  */
        unsigned int    domain_weight_stats_ae_tile_2       : 4; /* [11 : 8]  */
        unsigned int    domain_weight_stats_ae_tile_3       : 4; /* [15 : 12]  */
        unsigned int    domain_weight_stats_ae_tile_4       : 4; /* [19 : 16]  */
        unsigned int    domain_weight_stats_ae_tile_5       : 4; /* [23 : 20]  */
        unsigned int    domain_weight_stats_ae_tile_6       : 4; /* [27 : 24]  */
        unsigned int    domain_weight_stats_ae_tile_7       : 4; /* [31 : 28]  */
    } bits;

    unsigned int    u32;
} u_aac_ae_domain_weight;


typedef union
{
    struct
    {
        unsigned int    enable                              : 1; /* [0 : 0]  */
        unsigned int    reserved_0                          : 31; /* [31 : 1]  */
    } bits;

    unsigned int    u32;
} u_blc2000;

typedef union
{
    struct
    {
        unsigned int    global_offset_0                     : 16; /* [15 : 0]  */
        unsigned int    global_offset_1                     : 16; /* [31 : 16]  */
    } bits;

    unsigned int    u32;
} u_blc2001;

typedef union
{
    struct
    {
        unsigned int    global_offset_2                     : 16; /* [15 : 0]  */
        unsigned int    global_offset_3                     : 16; /* [31 : 16]  */
    } bits;

    unsigned int    u32;
} u_blc2002;

typedef union
{
    struct
    {
        unsigned int    enable                              : 1; /* [0 : 0]  */
        unsigned int    reserved_0                          : 15; /* [15 : 1]  */
        unsigned int    multiplier_single                   : 16; /* [31 : 16]  */
    } bits;

    unsigned int    u32;
} u_dgn2_hreg000;

typedef union
{
    struct
    {
        unsigned int    enable                              : 1; /* [0 : 0]  */
        unsigned int    reserved_0                          : 31; /* [31 : 1]  */
    } bits;

    unsigned int    u32;
} u_dgn3_hreg000;

typedef union
{
    struct
    {
        unsigned int    multiplier_4ch_0                    : 12; /* [11 : 0]  */
        unsigned int    reserved_1                          : 4; /* [15 : 12]  */
        unsigned int    multiplier_4ch_1                    : 12; /* [27 : 16]  */
        unsigned int    reserved_0                          : 4; /* [31 : 28]  */
    } bits;

    unsigned int    u32;
} u_dgn3_multiplier_4ch;

typedef union
{
    struct
    {
        unsigned int    enable                              : 1; /* [0 : 0]  */
        unsigned int    reserved_1                          : 1; /* [1 : 1]  */
        unsigned int    param_0                             : 7; /* [8 : 2]  */
        unsigned int    param_1                             : 7; /* [15 : 9]  */
        unsigned int    reserved_0                          : 16; /* [31 : 16]  */
    } bits;

    unsigned int    u32;
} u_cds_h000;

typedef union
{
    struct
    {
        unsigned int    cds_enable                          : 1; /* [0 : 0]  */
        unsigned int    cds_type                            : 1; /* [1 : 1]  */
        unsigned int    cds_param_0                         : 7; /* [8 : 2]  */
        unsigned int    cds_param_1                         : 7; /* [15 : 9]  */
        unsigned int    reserved_0                          : 16; /* [31 : 16]  */
    } bits;

    unsigned int    u32;
} u_cds_v000;

typedef union {
    struct {
        unsigned int enable     : 1;  /* [0 : 0]  */
        unsigned int reserved_2 : 4;  /* [4 : 1]  */
        unsigned int bit_input  : 5;  /* [9 : 5]  */
        unsigned int reserved_1 : 6;  /* [15 : 10]  */
        unsigned int bit_output : 5;  /* [20 : 16]  */
        unsigned int reserved_0 : 11; /* [31 : 21]  */
    } bits;

    unsigned int u32;

} u_expander000;

typedef union {
    struct {
        unsigned int lut_0      : 21; /* [20 : 0]  */
        unsigned int reserved_0 : 11; /* [31 : 21]  */
    } bits;

    unsigned int u32;

} u_expander_lut;

typedef union {
    struct {
        unsigned int en                  : 1;  /* [0 : 0]  */
        unsigned int avg_luma_en         : 1;  /* [1 : 1]  */
        unsigned int detail_gain_en      : 1;  /* [2 : 2]  */
        unsigned int ltmc_en             : 1;  /* [3 : 3]  */
        unsigned int enable              : 1;  /* [4 : 4]  */
        unsigned int debug_dump_img_type : 1;  /* [5 : 5]  */
        unsigned int reserved_0          : 26; /* [31 : 6]  */
    } bits;

    unsigned int u32;

} u_drc000;

typedef union {
    struct {
        unsigned int luma_r_weight : 10; /* [9 : 0]  */
        unsigned int luma_g_weight : 10; /* [19 : 10]  */
        unsigned int luma_b_weight : 10; /* [29 : 20]  */
        unsigned int reserved_0    : 2;  /* [31 : 30]  */
    } bits;

    unsigned int u32;

} u_drc001;

typedef union {
    struct {
        unsigned int sigma_r         : 15; /* [14 : 0]  */
        unsigned int reserved_1      : 2;  /* [16 : 15]  */
        unsigned int auto_r_rate_min : 10; /* [26 : 17]  */
        unsigned int reserved_0      : 5;  /* [31 : 27]  */
    } bits;

    unsigned int u32;

} u_drc002;

typedef union {
    struct {
        unsigned int luma_th_low     : 20; /* [19 : 0]  */
        unsigned int auto_r_rate_slo : 10; /* [29 : 20]  */
        unsigned int reserved_0      : 2;  /* [31 : 30]  */
    } bits;

    unsigned int u32;

} u_drc003;

typedef union {
    struct {
        unsigned int luma_th_high    : 20; /* [19 : 0]  */
        unsigned int auto_r_rate_max : 10; /* [29 : 20]  */
        unsigned int reserved_0      : 2;  /* [31 : 30]  */
    } bits;

    unsigned int u32;

} u_drc004;

typedef union {
    struct {
        unsigned int sigma_s_coeff_mul : 17; /* [16 : 0]  */
        unsigned int mix_v             : 3;  /* [19 : 17]  */
        unsigned int reserved_0        : 12; /* [31 : 20]  */
    } bits;

    unsigned int u32;

} u_drc005;

typedef union {
    struct {
        unsigned int cfa_blending_pos_r_lut_0 : 9; /* [8 : 0]  */
        unsigned int reserved_2               : 1; /* [9 : 9]  */
        unsigned int cfa_blending_pos_r_lut_1 : 9; /* [18 : 10]  */
        unsigned int reserved_1               : 1; /* [19 : 19]  */
        unsigned int cfa_blending_pos_r_lut_2 : 9; /* [28 : 20]  */
        unsigned int reserved_0               : 3; /* [31 : 29]  */
    } bits;

    unsigned int u32;

} u_drc016;

typedef union {
    struct {
        unsigned int cfa_blending_pos_r_lut_3 : 9;  /* [8 : 0]  */
        unsigned int reserved_0               : 23; /* [31 : 9]  */
    } bits;

    unsigned int u32;

} u_drc017;

typedef union {
    struct {
        unsigned int cfa_blending_neg_r_lut_0 : 9; /* [8 : 0]  */
        unsigned int reserved_2               : 1; /* [9 : 9]  */
        unsigned int cfa_blending_neg_r_lut_1 : 9; /* [18 : 10]  */
        unsigned int reserved_1               : 1; /* [19 : 19]  */
        unsigned int cfa_blending_neg_r_lut_2 : 9; /* [28 : 20]  */
        unsigned int reserved_0               : 3; /* [31 : 29]  */
    } bits;

    unsigned int u32;

} u_drc018;

typedef union {
    struct {
        unsigned int cfa_blending_neg_r_lut_3 : 9;  /* [8 : 0]  */
        unsigned int reserved_0               : 23; /* [31 : 9]  */
    } bits;

    unsigned int u32;

} u_drc019;

typedef union {
    struct {
        unsigned int cfa_refine_r_lut_0 : 9; /* [8 : 0]  */
        unsigned int reserved_2         : 1; /* [9 : 9]  */
        unsigned int cfa_refine_r_lut_1 : 9; /* [18 : 10]  */
        unsigned int reserved_1         : 1; /* [19 : 19]  */
        unsigned int cfa_refine_r_lut_2 : 9; /* [28 : 20]  */
        unsigned int reserved_0         : 3; /* [31 : 29]  */
    } bits;

    unsigned int u32;

} u_drc020;

typedef union {
    struct {
        unsigned int cfa_refine_r_lut_3 : 9;  /* [8 : 0]  */
        unsigned int reserved_1         : 1;  /* [9 : 9]  */
        unsigned int cfa_refine_r_lut_4 : 9;  /* [18 : 10]  */
        unsigned int reserved_0         : 13; /* [31 : 19]  */
    } bits;

    unsigned int u32;

} u_drc021;

typedef union {
    struct {
        unsigned int tm_value_0 : 12; /* [11 : 0]  */
        unsigned int reserved_1 : 4;  /* [15 : 12]  */
        unsigned int tm_value_1 : 12; /* [27 : 16]  */
        unsigned int reserved_0 : 4;  /* [31 : 28]  */
    } bits;

    unsigned int u32;

} u_drc_tm_value;

typedef struct {
    volatile u_blc1_ch0_blc1000                   blc1_ch0_blc1000;
    volatile u_blc1_ch0_blc1001                   blc1_ch0_blc1001;
    volatile u_blc1_ch0_blc1002                   blc1_ch0_blc1002;
} u_blc1_ch0_regs;

typedef struct {
    volatile u_blc1_ch1_blc1000                   blc1_ch1_blc1000;
    volatile u_blc1_ch1_blc1001                   blc1_ch1_blc1001;
    volatile u_blc1_ch1_blc1002                   blc1_ch1_blc1002;
} u_blc1_ch1_regs;

typedef struct {
    volatile u_dgn1_ch0_hreg000                   dgn1_ch0_hreg000;
    volatile u_dgn1_ch0_digital_gain              dgn1_ch0_digital_gain[2];
    volatile u_dgn1_ch0_blc_in                    dgn1_ch0_blc_in[2];
    volatile u_dgn1_ch0_blc_out                   dgn1_ch0_blc_out[2];
} u_dgn1_ch0_regs;

typedef struct {
    volatile u_dgn1_ch1_hreg000                   dgn1_ch1_hreg000;
    volatile u_dgn1_ch1_digital_gain              dgn1_ch1_digital_gain[2];
    volatile u_dgn1_ch1_blc_in                    dgn1_ch1_blc_in[2];
    volatile u_dgn1_ch1_blc_out                   dgn1_ch1_blc_out[2];
} u_dgn1_ch1_regs;

#define ISP_AAC_AE_WEIGHT_LUT_LENGTH  48

typedef struct {
    volatile u_aac_be000                          aac_be000;
    volatile u_aac_be001                          aac_be001;
    volatile u_aac_be002                          aac_be002;
    volatile u_aac_be003                          aac_be003;
    volatile u_aac_be004                          aac_be004;
    volatile u_aac_be065                          aac_be065;
    volatile u_aac_be066                          aac_be066;
    volatile u_aac_be067                          aac_be067;
    volatile u_aac_be068                          aac_be068;
    volatile u_aac_be069                          aac_be069;
    volatile u_aac_be070                          aac_be070;
    volatile u_aac_be071                          aac_be071;
    volatile u_aac_be072                          aac_be072;
    volatile u_aac_be073                          aac_be073;
    volatile u_aac_ae_domain_weight               aac_ae_domain_weight[ISP_AAC_AE_WEIGHT_LUT_LENGTH];
} u_aac_be_regs;

typedef struct {
    volatile u_blc2000                            blc2000;
    volatile u_blc2001                            blc2_global_offset0;
    volatile u_blc2002                            blc2_global_offset1;
} u_blc2_regs;

typedef struct {
    volatile u_dgn2_hreg000                       dgn2_hreg000;
} u_dgn2_regs;

typedef struct {
    volatile u_dgn3_hreg000                       dgn3_hreg000;
    volatile u_dgn3_multiplier_4ch                dgn3_multiplier_4ch[2];
} u_dgn3_regs;

typedef struct {
    volatile u_cds_h000                           cds_h000;
    volatile u_cds_v000                           cds_v000;
} u_cds_regs;

#define ISP_EXPANDER_LUT_LENGTH 257

typedef struct {
    volatile u_expander000  expander000;
    volatile xmedia_u32     reserved53[7];
    volatile u_expander_lut expander_lut[ISP_EXPANDER_LUT_LENGTH];
    volatile xmedia_u32     reserved54[7];
} u_expander_regs;

#define ISP_DRC_TM_VALUE_LUT_LENGTH 512

typedef struct {
    volatile u_drc000       drc000;
    volatile u_drc001       drc001;
    volatile u_drc002       drc002;
    volatile u_drc003       drc003;
    volatile u_drc004       drc004;
    volatile u_drc005       drc005;
    volatile u_drc016       drc016;
    volatile u_drc017       drc017;
    volatile u_drc018       drc018;
    volatile u_drc019       drc019;
    volatile u_drc020       drc020;
    volatile u_drc021       drc021;
    volatile u_drc_tm_value drc_tm_value[ISP_DRC_TM_VALUE_LUT_LENGTH];
} u_drc_regs;

typedef struct {
    u_blc1_ch0_regs blc1_ch0;
    u_blc1_ch1_regs blc1_ch1;
    u_dgn1_ch0_regs dgn1_ch0;
    u_dgn1_ch1_regs dgn1_ch1;
    u_blc2_regs     blc2;
    u_dgn2_regs     dgn2;
    u_dgn3_regs     dgn3;
    u_cds_regs      cds;
    u_aac_be_regs   aac;
    u_expander_regs expander;
    u_drc_regs      drc;
} xmedia_isp_regs;

#define ISP_BE_BASE_ADDR          0x11200000
#define ISP_BE_CTL_BASE_ADDR      (ISP_BE_BASE_ADDR + 0x160)
#define ISP_BE_COMMON_BASE_ADDR   (ISP_BE_BASE_ADDR + 0x260)
#define ISP_BE_FPN_BASE_ADDR      (ISP_BE_BASE_ADDR + 0x740)
#define ISP_BE_BLC1_CH0_BASE_ADDR (ISP_BE_BASE_ADDR + 0x760)
#define ISP_BE_BLC1_CH1_BASE_ADDR (ISP_BE_BASE_ADDR + 0x780)
#define ISP_BE_DGN1_CH0_BASE_ADDR (ISP_BE_BASE_ADDR + 0x7A0)
#define ISP_BE_DGN1_CH1_BASE_ADDR (ISP_BE_BASE_ADDR + 0x7c0)
#define ISP_BE_BPC_CH0_BASE_ADDR  (ISP_BE_BASE_ADDR + 0x7e0)
#define ISP_BE_BPC_CH1_BASE_ADDR  (ISP_BE_BASE_ADDR + 0x8a0)
#define ISP_BE_RGBIR_BASE_ADDR    (ISP_BE_BASE_ADDR + 0x960)
#define ISP_BE_AAC_BASE_ADDR      (ISP_BE_BASE_ADDR + 0x9a0)
#define ISP_BE_HDR_BASE_ADDR      (ISP_BE_BASE_ADDR + 0xba0)
#define ISP_BE_EXPANDER_BASE_ADDR (ISP_BE_BASE_ADDR + 0xc00)
#define ISP_BE_COMP_BASE_ADDR     (ISP_BE_BASE_ADDR + 0x1040)
#define ISP_BE_BNR_BASE_ADDR      (ISP_BE_BASE_ADDR + 0x1060)
#define ISP_BE_DCMP_BASE_ADDR     (ISP_BE_BASE_ADDR + 0x2320)
#define ISP_BE_BLC2_BASE_ADDR     (ISP_BE_BASE_ADDR + 0x2340)
#define ISP_BE_MLSC_BASE_ADDR     (ISP_BE_BASE_ADDR + 0x2360)
#define ISP_BE_RLSC_BASE_ADDR     (ISP_BE_BASE_ADDR + 0x2380)
#define ISP_BE_DGN2_BASE_ADDR     (ISP_BE_BASE_ADDR + 0x27c0)
#define ISP_BE_DGN3_BASE_ADDR     (ISP_BE_BASE_ADDR + 0x27e0)
#define ISP_BE_DRC_BASE_ADDR      (ISP_BE_BASE_ADDR + 0x2800)
#define ISP_BE_DMS_BASE_ADDR      (ISP_BE_BASE_ADDR + 0x3860)
#define ISP_BE_CLC_BASE_ADDR      (ISP_BE_BASE_ADDR + 0x38a0)
#define ISP_BE_DH_BASE_ADDR       (ISP_BE_BASE_ADDR + 0x4100)
#define ISP_BE_3DLUT_BASE_ADDR    (ISP_BE_BASE_ADDR + 0x4140)
#define ISP_BE_RYC_BASE_ADDR      (ISP_BE_BASE_ADDR + 0x8e40)
#define ISP_BE_CUS_V_BASE_ADDR    (ISP_BE_BASE_ADDR + 0x8e80)
#define ISP_BE_CDS_H_BASE_ADDR    (ISP_BE_BASE_ADDR + 0x8ea0)
#define ISP_BE_LCE_BASE_ADDR      (ISP_BE_BASE_ADDR + 0x8ec0)
#define ISP_BE_CDS_V_BASE_ADDR    (ISP_BE_BASE_ADDR + 0x92e0)
#define ISP_BE_DIS_BASE_ADDR      (ISP_BE_BASE_ADDR + 0x9300)
#define ISP_BE_REF_BASE_ADDR      (ISP_BE_BASE_ADDR + 0x9320)

#define ISP_CRG_SENSOR_CLK_BASE_ADDR 0x120100F0

#define ISP_RGB_CHN_NUM 3

typedef struct {
    xmedia_u32 less_range_cnt;
    xmedia_u32 greater_range_cnt;
    xmedia_u32 rgb_avg_value[ISP_RGB_CHN_NUM];
} isp_be_awb_zone;

typedef struct {
    xmedia_u32 rgb_avg_value[ISP_RGB_CHN_NUM];
} isp_be_awb_global;

#define ISP_BAYER_CHN_NUM 4

typedef struct {
    xmedia_u32 rggb_avg_value[ISP_BAYER_CHN_NUM];
} isp_be_ae_zone;

typedef struct {
    xmedia_u32 rggb_avg_value[ISP_BAYER_CHN_NUM];
} isp_be_ae_global;

typedef struct {
    xmedia_u32 isp_dgain0[XMEDIA_ISP_WDR_CHN_MAX_NUM][XMEDIA_ISP_BAYER_PATTERN_NUM];
    xmedia_u32 isp_dgain1[XMEDIA_ISP_WDR_CHN_MAX_NUM][XMEDIA_ISP_BAYER_PATTERN_NUM];
    xmedia_u32 isp_dgain2;
    xmedia_u32 exp_ratio[XMEDIA_ISP_WDR_EXP_RATIO_MAX_NUM];
    xmedia_u16 gain_mul[XMEDIA_ISP_WDR_CHN_MAX_NUM]
                       [XMEDIA_ISP_BAYER_PATTERN_NUM]; // 除此参数区分长短帧，其余的所有通道使用一套配置
} isp_ae_sync_cfg;

typedef struct {
    xmedia_bool             valid;
    xmedia_sensor_regs_info sns;
    isp_ae_sync_cfg         ae;
} isp_sync_cfg;

#define ISP_STATISTICS_BUFFER_NUM 2
#define ISP_SYNC_BUFF_MAX_NUM     6

typedef struct {
    xmedia_u32 frame_cnt;
    xmedia_u16 blc[XMEDIA_SENSOR_BAYER_CHN_NUM];

    xmedia_u8     sync_index;
    isp_sync_cfg  sync_buff[ISP_SYNC_BUFF_MAX_NUM];
    isp_sync_cfg *sync_node[ISP_SYNC_BUFF_MAX_NUM];

    // 以下统计信息buffer都是按照实际分块数来分配的内存，并非是按照最大分块数分配的内存，需要小心使用，谨防越界
    xmedia_u8 ae_zone_row_num;
    xmedia_u8 ae_zone_col_num;
    xmedia_u8 awb_zone_row_num;
    xmedia_u8 awb_zone_col_num;
    xmedia_u8 awb_zone_width;
    xmedia_u8 awb_zone_height;

    /*
     * ping-pong buffer index 示意
     *   ----------------------------------------------------
     *   |init |fs |early |fe |fs |early |fe |fs |early |fe |
     *   ----------------------------------------------------
     * w       |---> 0 <--|   |---> 1 <--|   |---> 0 <--|
     * r                   0              1              0
     * c  0         1              0              1
     *
     * w 表示硬件正在使用的buffer索引
     * r 表示软件格式化统计信息正在使用的buffer索引
     * c 表示软件配置到寄存器的buffer索引
     */
    // 硬件输出统计信息使用的ping-pong buffer
    xmedia_u8          read_index;
    xmedia_u64         aac_statistics_buffer[ISP_STATISTICS_BUFFER_NUM]; // ping-pong
    isp_be_awb_zone   *awb_zone[ISP_STATISTICS_BUFFER_NUM];
    isp_be_awb_global *awb_global[ISP_STATISTICS_BUFFER_NUM];
    isp_be_ae_zone    *ae_zone[ISP_STATISTICS_BUFFER_NUM];
    isp_be_ae_global  *ae_global[ISP_STATISTICS_BUFFER_NUM];

    // 软件使用的统计信息buffer,主要是给ae和awb库用
    xmedia_u32                   *awb_zone_head_addr;
    xmedia_u32                   *awb_zone_avg_r;
    xmedia_u32                   *awb_zone_avg_g;
    xmedia_u32                   *awb_zone_avg_b;
    xmedia_u32                   *awb_zone_valid_count;
    xmedia_isp_ae_stat_global_avg ae_global_avg;
} xmedia_isp_context;

#define ISP_PRINT(fmt, ...) printf("[ISP][Func]:%s [Line]:%d [Info]: " fmt, __FUNCTION__, __LINE__, ##__VA_ARGS__)
#define ISP_DGAIN_PRECISION 256
#define ISP_DIV_0_TO_1(a)   ((a) == 0 ? 1 : (a))
#define ISP_MAX2(x, y)      ((x) > (y) ? (x) : (y))
#define ISP_ABS(x)          ((x) >= 0 ? (x) : (-(x)))

static xmedia_isp_config  g_isp_cfg[ISP_PIPE_MAX_NUM];
static xmedia_isp_regs    g_isp_reg[ISP_PIPE_MAX_NUM];
static xmedia_isp_context g_isp_ctx[ISP_PIPE_MAX_NUM];

#define DMA_ALIGN          32
#define ISP_ALIGN_UP(x, a) ((((x) + ((a)-1)) / a) * a)

STAGE1_FUNC xmedia_void delay(xmedia_u32 us)
{
    xmedia_u32 i, j;

    for (i = us; i > 0; i--) {
        for (j = 100; j > 0; j--) {
            asm("nop");
            asm("nop");
            asm("nop");
            asm("nop");
            asm("nop");
        }
    }
}

STAGE1_FUNC static xmedia_u32 isp_read_reg(xmedia_u32 addr)
{
    return *((xmedia_u32 *)addr);
}

STAGE1_FUNC static xmedia_void isp_write_reg(xmedia_u32 addr, xmedia_u32 value)
{
    *((xmedia_u32 *)addr) = value;
}

STAGE1_FUNC xmedia_s32 hal_sensor_reset(xmedia_u32 ch, xmedia_bool enable)
{
    xmedia_u32 value;

    value  = isp_read_reg(ISP_CRG_SENSOR_CLK_BASE_ADDR);
    value &= ~(0x1 << 1 << (ch * 8)); // clear reset bit
    value |= (enable << 1 << (ch * 8));
    isp_write_reg(ISP_CRG_SENSOR_CLK_BASE_ADDR, value);

    return XMEDIA_SUCCESS;
}

STAGE1_FUNC xmedia_s32 hal_sensor_set_mclk(xmedia_u32 ch, xmedia_u32 clk)
{
    xmedia_u32 value;
    xmedia_u32 clk_value;

    value  = isp_read_reg(ISP_CRG_SENSOR_CLK_BASE_ADDR);
    value &= ~(0x1 << (ch * 8)); // clear clk_en bit
    isp_write_reg(ISP_CRG_SENSOR_CLK_BASE_ADDR, value);

    value  = isp_read_reg(ISP_CRG_SENSOR_CLK_BASE_ADDR);
    value &= ~(0xF << 2 << (ch * 8)); // clear clk_sel bit
    if (clk == 74250000) {
        clk_value = 0;
    } else if (clk == 72000000) {
        clk_value = 1;
    } else if (clk == 54000000) {
        clk_value = 2;
    } else if (clk == 50000000) {
        clk_value = 3;
    } else if (clk == 37125000) {
        clk_value = 4;
    } else if (clk == 36000000) {
        clk_value = 5;
    } else if (clk == 27000000) {
        clk_value = 6;
    } else if (clk == 25000000) {
        clk_value = 7;
    } else if (clk == 24000000) {
        clk_value = 8;
    } else if (clk == 20000000) {
        clk_value = 9;
    } else if (clk == 18000000) {
        clk_value = 10;
    } else if (clk == 12000000) {
        clk_value = 11;
    } else {
        return XMEDIA_ERRCODE_INVALID_PARAM;
    }
    value |= (clk_value << 2 << (ch * 8));
    isp_write_reg(ISP_CRG_SENSOR_CLK_BASE_ADDR, value);

    value  = isp_read_reg(ISP_CRG_SENSOR_CLK_BASE_ADDR);
    value &= ~(0x1 << (ch * 8)); // clear clk_en bit
    value |= (0x1 << (ch * 8));  // set clk_en bit
    isp_write_reg(ISP_CRG_SENSOR_CLK_BASE_ADDR, value);

    return XMEDIA_SUCCESS;
}

static xmedia_void isp_reg_init_aac(xmedia_u32 pipe)
{
    xmedia_u16 zone_width, zone_height, zone_col_start, zone_row_start;

    // aac
    // 分块数按照分块最大宽高计算,向上取整后再计算分块宽高,分块宽高需要为偶数,起始点也要为偶数,分块区域需要居中
    zone_width     = ((g_isp_cfg[pipe].size.width / g_isp_ctx[pipe].ae_zone_col_num) >> 1 << 1);
    zone_height    = ((g_isp_cfg[pipe].size.height / g_isp_ctx[pipe].ae_zone_row_num) >> 1 << 1);
    zone_col_start = (g_isp_cfg[pipe].size.width - zone_width * g_isp_ctx[pipe].ae_zone_col_num) >> 2 << 1;
    zone_row_start = (g_isp_cfg[pipe].size.height - zone_height * g_isp_ctx[pipe].ae_zone_row_num) >> 2 << 1;

    // 1. ae只需要全局均值,不需要分块均值和直方图统计信息
    // 2. 全局均值和分块均值是由同一个寄存器控制开关,所以分块均值相关的寄存器也需要配置
    // 3. 全局均值的统计范围是由分块均值统计范围决定,所以分块均值统计范围需要尽量覆盖全图
    g_isp_reg[pipe].aac.aac_be000.bits.ae_cfa_enable          = 1;
    g_isp_reg[pipe].aac.aac_be000.bits.ae_cfa_tile_num_col    = g_isp_ctx[pipe].ae_zone_col_num - 1;
    g_isp_reg[pipe].aac.aac_be000.bits.ae_cfa_tile_num_row    = g_isp_ctx[pipe].ae_zone_row_num - 1;
    g_isp_reg[pipe].aac.aac_be001.bits.ae_cfa_tile_col_start  = zone_col_start;
    g_isp_reg[pipe].aac.aac_be001.bits.ae_cfa_tile_row_start  = zone_row_start;
    g_isp_reg[pipe].aac.aac_be002.bits.ae_cfa_tile_max_thresh = 65535;
    g_isp_reg[pipe].aac.aac_be002.bits.ae_cfa_tile_min_thresh = 0;
    g_isp_reg[pipe].aac.aac_be003.bits.ae_cfa_tile_width      = zone_width - 1;
    g_isp_reg[pipe].aac.aac_be003.bits.ae_cfa_tile_height     = zone_height - 1;
    g_isp_reg[pipe].aac.aac_be003.bits.ae_stat_location       = XMEDIA_ISP_AE_SWITCH_AFTER_DGN2;
    g_isp_reg[pipe].aac.aac_be004.bits.hist_cfa_mode          = 0;
    g_isp_reg[pipe].aac.aac_be004.bits.hist_fourmode          = 0;
    g_isp_reg[pipe].aac.aac_be004.bits.single_color_bin       = 0;
    g_isp_reg[pipe].aac.aac_be004.bits.hist_offset_x          = 0;
    g_isp_reg[pipe].aac.aac_be004.bits.hist_offset_y          = 0;
    g_isp_reg[pipe].aac.aac_be004.bits.hist_skipmode_x        = 0;
    g_isp_reg[pipe].aac.aac_be004.bits.hist_skipmode_y        = 0;
    g_isp_reg[pipe].aac.aac_be004.bits.hist_sqrtmode          = 0;
    g_isp_reg[pipe].aac.aac_be004.bits.avg_sqrtmode           = 0;

    // 分块数按照分块最大宽高计算,向上取整后再计算分块宽高,分块宽高需要为偶数,起始点也要为偶数,分块区域需要居中
    zone_width     = (g_isp_cfg[pipe].size.width / g_isp_ctx[pipe].awb_zone_col_num) >> 1 << 1;
    zone_height    = (g_isp_cfg[pipe].size.height / g_isp_ctx[pipe].awb_zone_row_num) >> 1 << 1;
    zone_col_start = (g_isp_cfg[pipe].size.width - zone_width * g_isp_ctx[pipe].awb_zone_col_num) >> 2 << 1;
    zone_row_start = (g_isp_cfg[pipe].size.height - zone_height * g_isp_ctx[pipe].awb_zone_row_num) >> 2 << 1;

    g_isp_ctx[pipe].awb_zone_width  = zone_width;
    g_isp_ctx[pipe].awb_zone_height = zone_height;

    g_isp_reg[pipe].aac.aac_be065.bits.awb_cfa_enable              = 1;
    g_isp_reg[pipe].aac.aac_be065.bits.awb_cfa_tile_num_col        = g_isp_ctx[pipe].awb_zone_col_num - 1;
    g_isp_reg[pipe].aac.aac_be065.bits.awb_cfa_tile_num_row        = g_isp_ctx[pipe].awb_zone_row_num - 1;
    g_isp_reg[pipe].aac.aac_be066.bits.awb_cfa_tile_col_start      = zone_col_start;
    g_isp_reg[pipe].aac.aac_be066.bits.awb_cfa_tile_row_start      = zone_row_start;
    g_isp_reg[pipe].aac.aac_be067.bits.awb_cfa_tile_min_thresh     = 0;
    g_isp_reg[pipe].aac.aac_be067.bits.awb_cfa_tile_max_thresh     = 65535;
    g_isp_reg[pipe].aac.aac_be068.bits.awb_cfa_tile_width          = zone_width - 1;
    g_isp_reg[pipe].aac.aac_be068.bits.awb_cfa_tile_height         = zone_height - 1;
    g_isp_reg[pipe].aac.aac_be068.bits.awb_stat_location           = XMEDIA_ISP_AWB_SWITCH_AFTER_DG2;
    g_isp_reg[pipe].aac.aac_be069.bits.awb_cfa_tile_max_r_g        = 2047;
    g_isp_reg[pipe].aac.aac_be069.bits.awb_cfa_tile_min_r_g        = 0;
    g_isp_reg[pipe].aac.aac_be070.bits.awb_cfa_tile_max_b_g        = 2047;
    g_isp_reg[pipe].aac.aac_be070.bits.awb_cfa_tile_min_b_g        = 0;
    g_isp_reg[pipe].aac.aac_be071.bits.awb_pseudo_y_pixel_weight_0 = 4;
    g_isp_reg[pipe].aac.aac_be071.bits.awb_pseudo_y_pixel_weight_1 = 5;
    g_isp_reg[pipe].aac.aac_be071.bits.awb_pseudo_y_pixel_weight_2 = 2;
    g_isp_reg[pipe].aac.aac_be071.bits.awb_pseudo_y_pixel_weight_3 = 5;
    g_isp_reg[pipe].aac.aac_be072.bits.aac_gain_wb_mul_0           = ISP_DGAIN_PRECISION;
    g_isp_reg[pipe].aac.aac_be072.bits.aac_gain_wb_mul_1           = ISP_DGAIN_PRECISION;
    g_isp_reg[pipe].aac.aac_be073.bits.aac_gain_wb_mul_2           = ISP_DGAIN_PRECISION;
}

static xmedia_void isp_reg_init_blc(xmedia_u32 pipe)
{
    // blc
    g_isp_reg[pipe].blc1_ch0.blc1_ch0_blc1000.bits.enable          = 0;
    g_isp_reg[pipe].blc1_ch0.blc1_ch0_blc1001.bits.global_offset_0 = g_isp_ctx[pipe].blc[0];
    g_isp_reg[pipe].blc1_ch0.blc1_ch0_blc1001.bits.global_offset_1 = g_isp_ctx[pipe].blc[1];
    g_isp_reg[pipe].blc1_ch0.blc1_ch0_blc1002.bits.global_offset_2 = g_isp_ctx[pipe].blc[2];
    g_isp_reg[pipe].blc1_ch0.blc1_ch0_blc1002.bits.global_offset_3 = g_isp_ctx[pipe].blc[3];
    g_isp_reg[pipe].blc1_ch1.blc1_ch1_blc1000.bits.enable          = 0;
    g_isp_reg[pipe].blc1_ch1.blc1_ch1_blc1001.bits.global_offset_0 = g_isp_ctx[pipe].blc[0];
    g_isp_reg[pipe].blc1_ch1.blc1_ch1_blc1001.bits.global_offset_1 = g_isp_ctx[pipe].blc[1];
    g_isp_reg[pipe].blc1_ch1.blc1_ch1_blc1002.bits.global_offset_2 = g_isp_ctx[pipe].blc[2];
    g_isp_reg[pipe].blc1_ch1.blc1_ch1_blc1002.bits.global_offset_3 = g_isp_ctx[pipe].blc[3];
    g_isp_reg[pipe].blc2.blc2000.bits.enable                       = 1;
    g_isp_reg[pipe].blc2.blc2_global_offset0.bits.global_offset_0  = g_isp_ctx[pipe].blc[0];
    g_isp_reg[pipe].blc2.blc2_global_offset0.bits.global_offset_1  = g_isp_ctx[pipe].blc[1];
    g_isp_reg[pipe].blc2.blc2_global_offset1.bits.global_offset_2  = g_isp_ctx[pipe].blc[2];
    g_isp_reg[pipe].blc2.blc2_global_offset1.bits.global_offset_3  = g_isp_ctx[pipe].blc[3];
}

static xmedia_void isp_reg_init_cds(xmedia_u32 pipe)
{
    // cds
    g_isp_reg[pipe].cds.cds_h000.bits.enable      = 1;
    g_isp_reg[pipe].cds.cds_h000.bits.param_0     = 64;
    g_isp_reg[pipe].cds.cds_h000.bits.param_1     = 0;
    g_isp_reg[pipe].cds.cds_v000.bits.cds_enable  = 1;
    g_isp_reg[pipe].cds.cds_v000.bits.cds_type    = 0;
    g_isp_reg[pipe].cds.cds_v000.bits.cds_param_0 = 64;
    g_isp_reg[pipe].cds.cds_v000.bits.cds_param_1 = 0;
}

static xmedia_void isp_reg_init_dgn(xmedia_u32 pipe)
{
    // dgn
    g_isp_reg[pipe].dgn1_ch0.dgn1_ch0_hreg000.bits.enable                 = 1;
    g_isp_reg[pipe].dgn1_ch0.dgn1_ch0_digital_gain[0].bits.digital_gain_0 = ISP_DGAIN_PRECISION;
    g_isp_reg[pipe].dgn1_ch0.dgn1_ch0_digital_gain[0].bits.digital_gain_1 = ISP_DGAIN_PRECISION;
    g_isp_reg[pipe].dgn1_ch0.dgn1_ch0_digital_gain[1].bits.digital_gain_0 = ISP_DGAIN_PRECISION;
    g_isp_reg[pipe].dgn1_ch0.dgn1_ch0_digital_gain[1].bits.digital_gain_1 = ISP_DGAIN_PRECISION;
    g_isp_reg[pipe].dgn1_ch0.dgn1_ch0_blc_in[0].bits.blc_in_0             = g_isp_ctx[pipe].blc[0];
    g_isp_reg[pipe].dgn1_ch0.dgn1_ch0_blc_in[0].bits.blc_in_1             = g_isp_ctx[pipe].blc[1];
    g_isp_reg[pipe].dgn1_ch0.dgn1_ch0_blc_in[1].bits.blc_in_0             = g_isp_ctx[pipe].blc[2];
    g_isp_reg[pipe].dgn1_ch0.dgn1_ch0_blc_in[1].bits.blc_in_1             = g_isp_ctx[pipe].blc[3];
    g_isp_reg[pipe].dgn1_ch0.dgn1_ch0_blc_out[0].bits.blc_out_0           = g_isp_ctx[pipe].blc[0];
    g_isp_reg[pipe].dgn1_ch0.dgn1_ch0_blc_out[0].bits.blc_out_1           = g_isp_ctx[pipe].blc[1];
    g_isp_reg[pipe].dgn1_ch0.dgn1_ch0_blc_out[1].bits.blc_out_0           = g_isp_ctx[pipe].blc[2];
    g_isp_reg[pipe].dgn1_ch0.dgn1_ch0_blc_out[1].bits.blc_out_1           = g_isp_ctx[pipe].blc[3];
    g_isp_reg[pipe].dgn1_ch1.dgn1_ch1_hreg000.bits.enable                 = 1;
    g_isp_reg[pipe].dgn1_ch1.dgn1_ch1_digital_gain[0].bits.digital_gain_0 = ISP_DGAIN_PRECISION;
    g_isp_reg[pipe].dgn1_ch1.dgn1_ch1_digital_gain[0].bits.digital_gain_1 = ISP_DGAIN_PRECISION;
    g_isp_reg[pipe].dgn1_ch1.dgn1_ch1_digital_gain[1].bits.digital_gain_0 = ISP_DGAIN_PRECISION;
    g_isp_reg[pipe].dgn1_ch1.dgn1_ch1_digital_gain[1].bits.digital_gain_1 = ISP_DGAIN_PRECISION;
    g_isp_reg[pipe].dgn1_ch1.dgn1_ch1_blc_in[0].bits.blc_in_0             = g_isp_ctx[pipe].blc[0];
    g_isp_reg[pipe].dgn1_ch1.dgn1_ch1_blc_in[0].bits.blc_in_1             = g_isp_ctx[pipe].blc[1];
    g_isp_reg[pipe].dgn1_ch1.dgn1_ch1_blc_in[1].bits.blc_in_0             = g_isp_ctx[pipe].blc[2];
    g_isp_reg[pipe].dgn1_ch1.dgn1_ch1_blc_in[1].bits.blc_in_1             = g_isp_ctx[pipe].blc[3];
    g_isp_reg[pipe].dgn1_ch1.dgn1_ch1_blc_out[0].bits.blc_out_0           = g_isp_ctx[pipe].blc[0];
    g_isp_reg[pipe].dgn1_ch1.dgn1_ch1_blc_out[0].bits.blc_out_1           = g_isp_ctx[pipe].blc[1];
    g_isp_reg[pipe].dgn1_ch1.dgn1_ch1_blc_out[1].bits.blc_out_0           = g_isp_ctx[pipe].blc[2];
    g_isp_reg[pipe].dgn1_ch1.dgn1_ch1_blc_out[1].bits.blc_out_1           = g_isp_ctx[pipe].blc[3];
    g_isp_reg[pipe].dgn2.dgn2_hreg000.bits.enable                         = 1;
    g_isp_reg[pipe].dgn2.dgn2_hreg000.bits.multiplier_single              = ISP_DGAIN_PRECISION;
    g_isp_reg[pipe].dgn3.dgn3_hreg000.bits.enable                         = 1;
    g_isp_reg[pipe].dgn3.dgn3_multiplier_4ch[0].bits.multiplier_4ch_0     = ISP_DGAIN_PRECISION;
    g_isp_reg[pipe].dgn3.dgn3_multiplier_4ch[0].bits.multiplier_4ch_1     = ISP_DGAIN_PRECISION;
    g_isp_reg[pipe].dgn3.dgn3_multiplier_4ch[1].bits.multiplier_4ch_0     = ISP_DGAIN_PRECISION;
    g_isp_reg[pipe].dgn3.dgn3_multiplier_4ch[1].bits.multiplier_4ch_1     = ISP_DGAIN_PRECISION;
}

#define ISP_DRC_TM_VALUE_NUM 1024
static xmedia_u16 g_isp_drc_tm_value[ISP_DRC_TM_VALUE_NUM] = {
    0,    117,  182,  232,  275,  311,  344,  373,  400,  425,  448,  470,  490,  509,  527,  544,  560,  576,  590,
    604,  618,  631,  643,  655,  667,  678,  689,  699,  710,  719,  729,  738,  747,  756,  764,  773,  781,  788,
    796,  804,  811,  818,  825,  832,  838,  845,  851,  857,  863,  869,  875,  881,  886,  892,  897,  903,  908,
    913,  918,  923,  928,  932,  937,  942,  946,  951,  955,  959,  963,  968,  972,  976,  980,  984,  987,  991,
    995,  999,  1002, 1006, 1009, 1013, 1016, 1020, 1023, 1026, 1029, 1033, 1036, 1039, 1042, 1045, 1048, 1051, 1054,
    1057, 1060, 1062, 1065, 1068, 1071, 1073, 1076, 1079, 1081, 1084, 1086, 1089, 1091, 1094, 1096, 1099, 1101, 1103,
    1106, 1108, 1110, 1112, 1115, 1117, 1119, 1121, 1123, 1126, 1128, 1130, 1132, 1134, 1136, 1138, 1140, 1142, 1144,
    1146, 1147, 1149, 1151, 1153, 1155, 1157, 1158, 1160, 1162, 1164, 1166, 1167, 1169, 1171, 1172, 1174, 1176, 1177,
    1179, 1180, 1182, 1184, 1185, 1187, 1188, 1190, 1191, 1193, 1194, 1196, 1197, 1199, 1200, 1202, 1203, 1204, 1206,
    1207, 1209, 1210, 1211, 1213, 1214, 1215, 1217, 1218, 1219, 1221, 1222, 1223, 1224, 1226, 1227, 1228, 1229, 1231,
    1232, 1233, 1234, 1235, 1236, 1238, 1239, 1240, 1241, 1242, 1243, 1244, 1246, 1247, 1248, 1249, 1250, 1251, 1252,
    1253, 1254, 1255, 1256, 1257, 1258, 1259, 1260, 1261, 1262, 1263, 1264, 1265, 1266, 1267, 1268, 1269, 1270, 1271,
    1272, 1273, 1274, 1275, 1276, 1277, 1278, 1278, 1279, 1280, 1281, 1282, 1283, 1284, 1285, 1285, 1286, 1287, 1288,
    1289, 1290, 1291, 1291, 1292, 1293, 1294, 1295, 1295, 1296, 1298, 1299, 1301, 1302, 1304, 1306, 1307, 1308, 1310,
    1311, 1313, 1314, 1316, 1317, 1318, 1320, 1321, 1322, 1324, 1325, 1326, 1328, 1329, 1330, 1331, 1333, 1334, 1335,
    1336, 1337, 1339, 1340, 1341, 1342, 1343, 1344, 1345, 1347, 1348, 1349, 1350, 1351, 1352, 1353, 1354, 1355, 1356,
    1357, 1358, 1359, 1360, 1361, 1362, 1363, 1364, 1365, 1366, 1367, 1368, 1369, 1370, 1371, 1371, 1372, 1373, 1374,
    1375, 1376, 1377, 1378, 1378, 1379, 1380, 1381, 1382, 1383, 1383, 1384, 1385, 1386, 1387, 1387, 1388, 1389, 1390,
    1391, 1391, 1392, 1393, 1394, 1394, 1395, 1396, 1397, 1397, 1398, 1399, 1399, 1400, 1401, 1402, 1402, 1403, 1404,
    1404, 1405, 1406, 1406, 1407, 1408, 1408, 1409, 1410, 1410, 1411, 1412, 1412, 1413, 1413, 1414, 1415, 1415, 1416,
    1416, 1417, 1418, 1418, 1419, 1420, 1421, 1422, 1424, 1425, 1426, 1427, 1428, 1429, 1430, 1431, 1432, 1433, 1434,
    1435, 1436, 1437, 1438, 1439, 1440, 1441, 1442, 1443, 1444, 1445, 1446, 1447, 1448, 1449, 1450, 1451, 1452, 1452,
    1453, 1454, 1455, 1456, 1457, 1458, 1458, 1459, 1460, 1461, 1462, 1462, 1463, 1464, 1465, 1466, 1466, 1467, 1468,
    1469, 1469, 1470, 1471, 1472, 1472, 1473, 1474, 1474, 1475, 1476, 1477, 1477, 1478, 1479, 1479, 1480, 1481, 1481,
    1482, 1483, 1483, 1484, 1485, 1485, 1486, 1487, 1487, 1488, 1489, 1489, 1490, 1490, 1491, 1492, 1492, 1493, 1493,
    1494, 1495, 1495, 1496, 1496, 1497, 1498, 1498, 1499, 1499, 1500, 1501, 1501, 1502, 1502, 1503, 1503, 1504, 1504,
    1505, 1506, 1506, 1507, 1507, 1508, 1508, 1509, 1509, 1510, 1510, 1511, 1511, 1512, 1513, 1513, 1514, 1514, 1515,
    1516, 1517, 1518, 1519, 1520, 1521, 1522, 1523, 1524, 1525, 1525, 1526, 1527, 1528, 1529, 1530, 1531, 1532, 1533,
    1534, 1535, 1536, 1536, 1537, 1538, 1539, 1540, 1541, 1542, 1542, 1543, 1544, 1545, 1546, 1547, 1547, 1548, 1549,
    1550, 1551, 1552, 1552, 1553, 1554, 1555, 1556, 1556, 1557, 1558, 1559, 1559, 1560, 1561, 1562, 1562, 1563, 1564,
    1565, 1565, 1566, 1567, 1568, 1568, 1569, 1570, 1571, 1571, 1572, 1573, 1573, 1574, 1575, 1576, 1576, 1577, 1578,
    1578, 1579, 1580, 1580, 1581, 1582, 1582, 1583, 1584, 1585, 1585, 1586, 1587, 1587, 1588, 1588, 1589, 1590, 1590,
    1591, 1592, 1592, 1593, 1594, 1594, 1595, 1596, 1596, 1597, 1597, 1598, 1599, 1599, 1600, 1601, 1601, 1602, 1602,
    1603, 1604, 1604, 1605, 1605, 1606, 1607, 1607, 1608, 1608, 1609, 1610, 1610, 1611, 1612, 1613, 1614, 1615, 1617,
    1618, 1619, 1620, 1621, 1622, 1623, 1624, 1625, 1626, 1627, 1629, 1630, 1631, 1632, 1633, 1634, 1635, 1636, 1637,
    1638, 1639, 1640, 1641, 1642, 1643, 1644, 1644, 1645, 1646, 1647, 1648, 1649, 1650, 1651, 1652, 1653, 1654, 1654,
    1655, 1656, 1657, 1658, 1659, 1660, 1660, 1661, 1662, 1663, 1664, 1664, 1665, 1666, 1667, 1668, 1668, 1669, 1670,
    1671, 1671, 1672, 1673, 1674, 1674, 1675, 1676, 1677, 1677, 1678, 1679, 1680, 1680, 1681, 1682, 1682, 1683, 1684,
    1685, 1685, 1686, 1687, 1687, 1688, 1689, 1689, 1690, 1691, 1692, 1692, 1693, 1694, 1694, 1695, 1696, 1696, 1697,
    1698, 1698, 1699, 1700, 1700, 1701, 1702, 1703, 1703, 1704, 1705, 1705, 1706, 1707, 1707, 1708, 1709, 1709, 1710,
    1711, 1712, 1712, 1713, 1714, 1714, 1715, 1716, 1716, 1718, 1719, 1721, 1722, 1724, 1725, 1726, 1728, 1729, 1731,
    1732, 1734, 1735, 1737, 1738, 1740, 1742, 1743, 1745, 1746, 1748, 1750, 1751, 1753, 1755, 1756, 1758, 1760, 1761,
    1763, 1765, 1767, 1768, 1770, 1772, 1774, 1776, 1778, 1779, 1781, 1783, 1785, 1787, 1789, 1791, 1793, 1795, 1797,
    1799, 1801, 1803, 1805, 1808, 1810, 1812, 1814, 1816, 1819, 1821, 1823, 1825, 1828, 1830, 1832, 1835, 1837, 1840,
    1842, 1845, 1847, 1850, 1852, 1855, 1857, 1860, 1862, 1865, 1868, 1870, 1873, 1876, 1879, 1881, 1884, 1887, 1890,
    1893, 1896, 1898, 1901, 1904, 1907, 1910, 1913, 1916, 1920, 1923, 1926, 1929, 1932, 1935, 1939, 1942, 1945, 1948,
    1952, 1955, 1958, 1962, 1965, 1969, 1972, 1976, 1979, 1983, 1986, 1990, 1994, 1997, 2001, 2005, 2008, 2012, 2016,
    2020, 2024, 2028, 2031, 2039, 2047, 2055, 2064, 2072, 2080, 2089, 2098, 2106, 2115, 2124, 2133, 2143, 2152, 2161,
    2171, 2181, 2190, 2200, 2210, 2220, 2231, 2241, 2252, 2262, 2273, 2284, 2295, 2306, 2317, 2328, 2340, 2352, 2363,
    2375, 2387, 2399, 2411, 2424, 2436, 2449, 2462, 2474, 2487, 2501, 2514, 2527, 2541, 2554, 2568, 2582, 2596, 2610,
    2625, 2639, 2654, 2669, 2683, 2698, 2714, 2729, 2744, 2760, 2776, 2791, 2807, 2824, 2840, 2856, 2873, 2889, 2906,
    2923, 2940, 2958, 2975, 2993, 3010, 3028, 3046, 3064, 3083, 3101, 3120, 3139, 3157, 3177, 3196, 3215, 3235, 3254,
    3274, 3294, 3314, 3335, 3355, 3376, 3396, 3417, 3438, 3460, 3481, 3503, 3524, 3546, 3568, 3591, 3613, 3635, 3658,
    3681, 3704, 3727, 3751, 3774, 3798, 3822, 3846, 3870, 3894, 3919, 3944, 3969, 3994, 4019, 4044, 4070
};

static xmedia_void isp_reg_init_drc(xmedia_u32 pipe)
{
    xmedia_s32 i;

    g_isp_reg[pipe].drc.drc000.bits.en                       = XMEDIA_TRUE;
    g_isp_reg[pipe].drc.drc000.bits.avg_luma_en              = XMEDIA_FALSE;
    g_isp_reg[pipe].drc.drc000.bits.detail_gain_en           = XMEDIA_FALSE;
    g_isp_reg[pipe].drc.drc000.bits.ltmc_en                  = XMEDIA_FALSE;
    g_isp_reg[pipe].drc.drc000.bits.debug_dump_img_type      = XMEDIA_FALSE;
    g_isp_reg[pipe].drc.drc001.bits.luma_r_weight            = 306;
    g_isp_reg[pipe].drc.drc001.bits.luma_g_weight            = 601;
    g_isp_reg[pipe].drc.drc001.bits.luma_b_weight            = 117;
    g_isp_reg[pipe].drc.drc002.bits.sigma_r                  = 5980;
    g_isp_reg[pipe].drc.drc002.bits.auto_r_rate_min          = 102;
    g_isp_reg[pipe].drc.drc003.bits.auto_r_rate_slo          = 20;
    g_isp_reg[pipe].drc.drc003.bits.luma_th_low              = 209664;
    g_isp_reg[pipe].drc.drc004.bits.auto_r_rate_max          = 1015;
    g_isp_reg[pipe].drc.drc004.bits.luma_th_high             = 943488;
    g_isp_reg[pipe].drc.drc005.bits.sigma_s_coeff_mul        = 145;
    g_isp_reg[pipe].drc.drc005.bits.mix_v                    = 0;
    g_isp_reg[pipe].drc.drc016.bits.cfa_blending_pos_r_lut_0 = 0;
    g_isp_reg[pipe].drc.drc016.bits.cfa_blending_pos_r_lut_1 = 0;
    g_isp_reg[pipe].drc.drc016.bits.cfa_blending_pos_r_lut_2 = 0;
    g_isp_reg[pipe].drc.drc017.bits.cfa_blending_pos_r_lut_3 = 0;
    g_isp_reg[pipe].drc.drc018.bits.cfa_blending_neg_r_lut_0 = 0;
    g_isp_reg[pipe].drc.drc018.bits.cfa_blending_neg_r_lut_1 = 0;
    g_isp_reg[pipe].drc.drc018.bits.cfa_blending_neg_r_lut_2 = 0;
    g_isp_reg[pipe].drc.drc019.bits.cfa_blending_neg_r_lut_3 = 0;
    g_isp_reg[pipe].drc.drc020.bits.cfa_refine_r_lut_0       = 0;
    g_isp_reg[pipe].drc.drc020.bits.cfa_refine_r_lut_1       = 0;
    g_isp_reg[pipe].drc.drc020.bits.cfa_refine_r_lut_2       = 0;
    g_isp_reg[pipe].drc.drc021.bits.cfa_refine_r_lut_3       = 0;
    g_isp_reg[pipe].drc.drc021.bits.cfa_refine_r_lut_4       = 0;

    // TM value
    for (i = 0; i < ISP_DRC_TM_VALUE_NUM / 2; i++) {
        g_isp_reg[pipe].drc.drc_tm_value[i].bits.tm_value_0 = g_isp_drc_tm_value[i * 2 + 0];
        g_isp_reg[pipe].drc.drc_tm_value[i].bits.tm_value_1 = g_isp_drc_tm_value[i * 2 + 1];
    }

    isp_write_reg(ISP_BE_DRC_BASE_ADDR, g_isp_reg[pipe].drc.drc000.u32);
    isp_write_reg(ISP_BE_DRC_BASE_ADDR + 0x4, g_isp_reg[pipe].drc.drc001.u32);
    isp_write_reg(ISP_BE_DRC_BASE_ADDR + 0x8, g_isp_reg[pipe].drc.drc002.u32);
    isp_write_reg(ISP_BE_DRC_BASE_ADDR + 0xc, g_isp_reg[pipe].drc.drc003.u32);
    isp_write_reg(ISP_BE_DRC_BASE_ADDR + 0x10, g_isp_reg[pipe].drc.drc004.u32);
    isp_write_reg(ISP_BE_DRC_BASE_ADDR + 0x14, g_isp_reg[pipe].drc.drc005.u32);
    isp_write_reg(ISP_BE_DRC_BASE_ADDR + 0x40, g_isp_reg[pipe].drc.drc016.u32);
    isp_write_reg(ISP_BE_DRC_BASE_ADDR + 0x44, g_isp_reg[pipe].drc.drc017.u32);
    isp_write_reg(ISP_BE_DRC_BASE_ADDR + 0x48, g_isp_reg[pipe].drc.drc018.u32);
    isp_write_reg(ISP_BE_DRC_BASE_ADDR + 0x4c, g_isp_reg[pipe].drc.drc019.u32);
    isp_write_reg(ISP_BE_DRC_BASE_ADDR + 0x50, g_isp_reg[pipe].drc.drc020.u32);
    isp_write_reg(ISP_BE_DRC_BASE_ADDR + 0x54, g_isp_reg[pipe].drc.drc021.u32);
    for (i = 0; i < ISP_DRC_TM_VALUE_LUT_LENGTH; i++) {
        isp_write_reg(ISP_BE_DRC_BASE_ADDR + (0x60 + i * 0x4), g_isp_reg[pipe].drc.drc_tm_value[i].u32);
    }
}

static xmedia_u16 isp_expander_get_index(xmedia_u16 x, xmedia_u16 *x_lut, xmedia_u16 knee_point_num)
{
    xmedia_u16 index;

    for (index = 0; index < knee_point_num; index++) {
        if(x <= x_lut[index]){
            break;
        }
    }

    return index;
}

static xmedia_u32 isp_expander_get_value_from_lut(xmedia_u32 y2, xmedia_u32 y1, xmedia_u16 x2, xmedia_u16 x1, xmedia_u16 index)
{
    xmedia_u32 offset = 0;

    if (x1 == x2) {
        offset = y2;
    } else if (y1 <= y2) {
        offset = y1 + (ISP_ABS(y2 - y1) * ISP_ABS(index - x1) + ISP_ABS((x2 - x1) / 2)) / ISP_ABS((x2 - x1));
    } else if (y1 > y2) {
        offset = y1 - (ISP_ABS(y2 - y1) * ISP_ABS(index - x1) + ISP_ABS((x2 - x1) / 2)) / ISP_ABS((x2 - x1));
    }

    return offset;
}

static xmedia_void isp_expander_parse_lut(const xmedia_isp_expander_attr *expander_attr,
    xmedia_u32 lut[ISP_EXPANDER_LUT_LENGTH])
{
    xmedia_s32 i;
    xmedia_s32 idx_high, idx_low;
    xmedia_u16 x_lut[ISP_EXPANDER_LUT_LENGTH] = { 0 };
    xmedia_u32 y_lut[ISP_EXPANDER_LUT_LENGTH] = { 0 };

    if (expander_attr->knee_point_num == 0) {
        return;
    }

    for (i = 1; i <= expander_attr->knee_point_num; i++) {
        x_lut[i] = expander_attr->knee_point_coord[i - 1].x;
        y_lut[i] = expander_attr->knee_point_coord[i - 1].y;
    }

    for(i = 0; i < ISP_EXPANDER_LUT_LENGTH; i++){
        idx_high = isp_expander_get_index(i, x_lut, expander_attr->knee_point_num);
        idx_low  = ISP_MAX2(idx_high - 1, 0);
        lut[i]   = isp_expander_get_value_from_lut(y_lut[idx_high], y_lut[idx_low], x_lut[idx_high], x_lut[idx_low], i);
    }
}

xmedia_s32 hal_isp_init_expander(xmedia_u32 pipe, const xmedia_isp_expander_attr *attr)
{
    xmedia_u32 expander_lut[ISP_EXPANDER_LUT_LENGTH] = { 0 };
    xmedia_s32 i;

    if (pipe >= ISP_PIPE_MAX_NUM) {
        return XMEDIA_ERRCODE_INVALID_PARAM;
    }

    if (attr == XMEDIA_NULL) {
        return XMEDIA_ERRCODE_NULL_PTR;
    }

    isp_expander_parse_lut(attr, expander_lut);

    g_isp_reg[pipe].expander.expander000.bits.enable     = attr->enable;
    g_isp_reg[pipe].expander.expander000.bits.bit_input  = attr->bit_depth_in;
    g_isp_reg[pipe].expander.expander000.bits.bit_output = attr->bit_depth_out;
    for (i = 0; i < ISP_EXPANDER_LUT_LENGTH; i++) {
         g_isp_reg[pipe].expander.expander_lut[i].bits.lut_0 = expander_lut[i];
    }

    isp_write_reg(ISP_BE_EXPANDER_BASE_ADDR, g_isp_reg[pipe].expander.expander000.u32);
    for (i = 0; i < ISP_EXPANDER_LUT_LENGTH; i++) {
        isp_write_reg(ISP_BE_EXPANDER_BASE_ADDR + 0x20 + i* 0x4, g_isp_reg[pipe].expander.expander_lut[i].u32);
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 isp_reg_init(xmedia_u32 pipe)
{
    xmedia_s32 i;
    xmedia_u32 value;
    xmedia_u32 bayer_pattern = 0;

    if (pipe >= ISP_PIPE_MAX_NUM) {
        return XMEDIA_ERRCODE_INVALID_PARAM;
    }

    if (g_isp_cfg[pipe].bayer_fmt == XMEDIA_VIDEO_BAYER_FMT_RGGB) {
        bayer_pattern = 0;
    } else if (g_isp_cfg[pipe].bayer_fmt == XMEDIA_VIDEO_BAYER_FMT_BGGR) {
        bayer_pattern = 1;
    } else if (g_isp_cfg[pipe].bayer_fmt == XMEDIA_VIDEO_BAYER_FMT_GRBG) {
        bayer_pattern = 2;
    } else if (g_isp_cfg[pipe].bayer_fmt == XMEDIA_VIDEO_BAYER_FMT_GBRG) {
        bayer_pattern = 3;
    } else {
        puts("bayer_pattern - ");
        putdec(g_isp_cfg[pipe].bayer_fmt);
        puts(" is invalid.\n");
    }

    memset(&g_isp_reg[pipe], 0, sizeof(xmedia_isp_regs));

    isp_reg_init_aac(pipe);
    isp_reg_init_blc(pipe);
    isp_reg_init_cds(pipe);
    isp_reg_init_dgn(pipe);

    isp_write_reg(ISP_BE_CTL_BASE_ADDR, 0x0);
    isp_write_reg(ISP_BE_CTL_BASE_ADDR + 0x4, 0x0);
    value  = isp_read_reg(ISP_BE_COMMON_BASE_ADDR);
    value &= ~((1 << 6) | (1 << 3) | (1 << 2) | (1 << 1));
    value |= ((1 << 3) | (1 << 2));
    isp_write_reg(ISP_BE_COMMON_BASE_ADDR, value);
    value  = isp_read_reg(ISP_BE_COMMON_BASE_ADDR + 0x4);
    value &= ~((1 << 13) | (1 << 12) | (0xF << 8) | (0x3 << 4) | (0xF << 0));
    value |= ((bayer_pattern << 4) | (bayer_pattern << 0));
    isp_write_reg(ISP_BE_COMMON_BASE_ADDR + 0x4, value);
    isp_write_reg(ISP_BE_COMMON_BASE_ADDR + 0x8, 64 | (((1 << 18) / 64) << 16)); // 64为一倍曝光比
    isp_write_reg(ISP_BE_COMMON_BASE_ADDR + 0x1e0, 0x0);
    isp_write_reg(ISP_BE_COMMON_BASE_ADDR + 0x1e4, 0x0);
    isp_write_reg(ISP_BE_COMMON_BASE_ADDR + 0x1e8, 0x0);
    isp_write_reg(ISP_BE_COMMON_BASE_ADDR + 0x1f4, 0x0);
    isp_write_reg(ISP_BE_COMMON_BASE_ADDR + 0x1f8, g_isp_ctx[pipe].aac_statistics_buffer[0]);
    g_isp_ctx[pipe].read_index = 1;

    isp_write_reg(ISP_BE_FPN_BASE_ADDR, 0x0);
    isp_write_reg(ISP_BE_BLC1_CH0_BASE_ADDR, g_isp_reg[pipe].blc1_ch0.blc1_ch0_blc1000.u32);
    isp_write_reg(ISP_BE_BLC1_CH0_BASE_ADDR + 0x4, g_isp_reg[pipe].blc1_ch0.blc1_ch0_blc1001.u32);
    isp_write_reg(ISP_BE_BLC1_CH0_BASE_ADDR + 0x8, g_isp_reg[pipe].blc1_ch0.blc1_ch0_blc1002.u32);
    isp_write_reg(ISP_BE_BLC1_CH1_BASE_ADDR, g_isp_reg[pipe].blc1_ch1.blc1_ch1_blc1000.u32);
    isp_write_reg(ISP_BE_BLC1_CH1_BASE_ADDR + 0x4, g_isp_reg[pipe].blc1_ch1.blc1_ch1_blc1001.u32);
    isp_write_reg(ISP_BE_BLC1_CH1_BASE_ADDR + 0x8, g_isp_reg[pipe].blc1_ch1.blc1_ch1_blc1002.u32);
    isp_write_reg(ISP_BE_DGN1_CH0_BASE_ADDR, g_isp_reg[pipe].dgn1_ch0.dgn1_ch0_hreg000.u32);
    isp_write_reg(ISP_BE_DGN1_CH0_BASE_ADDR + 0x4, g_isp_reg[pipe].dgn1_ch0.dgn1_ch0_digital_gain[0].u32);
    isp_write_reg(ISP_BE_DGN1_CH0_BASE_ADDR + 0x8, g_isp_reg[pipe].dgn1_ch0.dgn1_ch0_digital_gain[1].u32);
    isp_write_reg(ISP_BE_DGN1_CH1_BASE_ADDR, g_isp_reg[pipe].dgn1_ch1.dgn1_ch1_hreg000.u32);
    isp_write_reg(ISP_BE_DGN1_CH1_BASE_ADDR + 0x4, g_isp_reg[pipe].dgn1_ch1.dgn1_ch1_digital_gain[0].u32);
    isp_write_reg(ISP_BE_DGN1_CH1_BASE_ADDR + 0x8, g_isp_reg[pipe].dgn1_ch1.dgn1_ch1_digital_gain[1].u32);
    isp_write_reg(ISP_BE_BPC_CH0_BASE_ADDR, 0x0);
    isp_write_reg(ISP_BE_BPC_CH1_BASE_ADDR, 0x0);
    isp_write_reg(ISP_BE_RGBIR_BASE_ADDR, 0x0);
    isp_write_reg(ISP_BE_AAC_BASE_ADDR, g_isp_reg[pipe].aac.aac_be000.u32);
    isp_write_reg(ISP_BE_AAC_BASE_ADDR + 0x4, g_isp_reg[pipe].aac.aac_be001.u32);
    isp_write_reg(ISP_BE_AAC_BASE_ADDR + 0x8, g_isp_reg[pipe].aac.aac_be002.u32);
    isp_write_reg(ISP_BE_AAC_BASE_ADDR + 0xC, g_isp_reg[pipe].aac.aac_be003.u32);
    isp_write_reg(ISP_BE_AAC_BASE_ADDR + 0x10, g_isp_reg[pipe].aac.aac_be004.u32);
    isp_write_reg(ISP_BE_AAC_BASE_ADDR + 0x104, g_isp_reg[pipe].aac.aac_be065.u32);
    isp_write_reg(ISP_BE_AAC_BASE_ADDR + 0x108, g_isp_reg[pipe].aac.aac_be066.u32);
    isp_write_reg(ISP_BE_AAC_BASE_ADDR + 0x10C, g_isp_reg[pipe].aac.aac_be067.u32);
    isp_write_reg(ISP_BE_AAC_BASE_ADDR + 0x110, g_isp_reg[pipe].aac.aac_be068.u32);
    isp_write_reg(ISP_BE_AAC_BASE_ADDR + 0x114, g_isp_reg[pipe].aac.aac_be069.u32);
    isp_write_reg(ISP_BE_AAC_BASE_ADDR + 0x118, g_isp_reg[pipe].aac.aac_be070.u32);
    isp_write_reg(ISP_BE_AAC_BASE_ADDR + 0x11C, g_isp_reg[pipe].aac.aac_be071.u32);
    isp_write_reg(ISP_BE_AAC_BASE_ADDR + 0x120, g_isp_reg[pipe].aac.aac_be072.u32);
    isp_write_reg(ISP_BE_AAC_BASE_ADDR + 0x124, g_isp_reg[pipe].aac.aac_be073.u32);
    for (i = 0; i < ISP_AAC_AE_WEIGHT_LUT_LENGTH; i++) {
        isp_write_reg(ISP_BE_AAC_BASE_ADDR + 0x140 + i * 0x4, 0x11111111);
    }
    isp_write_reg(ISP_BE_HDR_BASE_ADDR, 0x0);
    isp_write_reg(ISP_BE_EXPANDER_BASE_ADDR, 0x0);
    isp_write_reg(ISP_BE_COMP_BASE_ADDR, 0x0);
    isp_write_reg(ISP_BE_BNR_BASE_ADDR, 0x0);
    isp_write_reg(ISP_BE_DCMP_BASE_ADDR, 0x0);
    isp_write_reg(ISP_BE_BLC2_BASE_ADDR, g_isp_reg[pipe].blc2.blc2000.u32);
    isp_write_reg(ISP_BE_BLC2_BASE_ADDR + 0x4, g_isp_reg[pipe].blc2.blc2_global_offset0.u32);
    isp_write_reg(ISP_BE_BLC2_BASE_ADDR + 0x8, g_isp_reg[pipe].blc2.blc2_global_offset1.u32);
    isp_write_reg(ISP_BE_MLSC_BASE_ADDR, 0x0);
    isp_write_reg(ISP_BE_RLSC_BASE_ADDR, 0x0);
    isp_write_reg(ISP_BE_DGN2_BASE_ADDR, g_isp_reg[pipe].dgn2.dgn2_hreg000.u32);
    isp_write_reg(ISP_BE_DGN3_BASE_ADDR, g_isp_reg[pipe].dgn3.dgn3_hreg000.u32);
    isp_write_reg(ISP_BE_DGN3_BASE_ADDR + 0x4, g_isp_reg[pipe].dgn3.dgn3_multiplier_4ch[0].u32);
    isp_write_reg(ISP_BE_DGN3_BASE_ADDR + 0x8, g_isp_reg[pipe].dgn3.dgn3_multiplier_4ch[1].u32);
    isp_write_reg(ISP_BE_DRC_BASE_ADDR, 0x0);
    isp_write_reg(ISP_BE_DMS_BASE_ADDR, 0x0);
    isp_write_reg(ISP_BE_CLC_BASE_ADDR, 0x0);
    isp_write_reg(ISP_BE_DH_BASE_ADDR, 0x0);
    isp_write_reg(ISP_BE_3DLUT_BASE_ADDR, 0x0);
    isp_write_reg(ISP_BE_RYC_BASE_ADDR, 0x0);
    isp_write_reg(ISP_BE_CUS_V_BASE_ADDR, 0x0);
    isp_write_reg(ISP_BE_CDS_H_BASE_ADDR, g_isp_reg[pipe].cds.cds_h000.u32);
    isp_write_reg(ISP_BE_LCE_BASE_ADDR, 0x0);
    isp_write_reg(ISP_BE_CDS_V_BASE_ADDR, g_isp_reg[pipe].cds.cds_v000.u32);
    isp_write_reg(ISP_BE_DIS_BASE_ADDR, 0x0);

    if (g_isp_cfg[pipe].wdr_mode == XMEDIA_VIDEO_WDR_MODE_BUILT_IN ||
        g_isp_cfg[pipe].wdr_mode == XMEDIA_VIDEO_WDR_MODE_2TO1_LINE) {
        isp_reg_init_drc(pipe);
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 isp_init_buffer(xmedia_u32 pipe)
{
    xmedia_u32 addr, size, zone_num;
    xmedia_u32 awb_zone_size, awb_global_size, ae_zone_size, ae_global_size;

    g_isp_ctx[pipe].ae_zone_col_num  = (g_isp_cfg[pipe].size.width + 511) / 512;
    g_isp_ctx[pipe].ae_zone_row_num  = (g_isp_cfg[pipe].size.height + 511) / 512;
    g_isp_ctx[pipe].awb_zone_col_num = (g_isp_cfg[pipe].size.width + 255) / 256;
    g_isp_ctx[pipe].awb_zone_row_num = (g_isp_cfg[pipe].size.height + 255) / 256;

    awb_zone_size   = g_isp_ctx[pipe].awb_zone_row_num * g_isp_ctx[pipe].awb_zone_col_num * sizeof(isp_be_awb_zone);
    awb_global_size = sizeof(isp_be_awb_global);
    ae_zone_size    = g_isp_ctx[pipe].ae_zone_row_num * g_isp_ctx[pipe].ae_zone_col_num * sizeof(isp_be_ae_zone);
    ae_global_size  = sizeof(isp_be_ae_global);
    size            = awb_zone_size + awb_global_size + ae_zone_size + ae_global_size;
    size            = ISP_ALIGN_UP(size, DMA_ALIGN);
    addr            = (xmedia_u32)reserved_mem_align(DMA_ALIGN, size * ISP_STATISTICS_BUFFER_NUM);
    if (addr == XMEDIA_NULL) {
        return XMEDIA_ERRCODE_NOT_ENOUGH_MEMORY;
    }
    memset((xmedia_void *)addr, 0, size * ISP_STATISTICS_BUFFER_NUM);

    g_isp_ctx[pipe].aac_statistics_buffer[0] = addr;
    g_isp_ctx[pipe].awb_zone[0]   = (isp_be_awb_zone *)(xmedia_uintptr_t)g_isp_ctx[pipe].aac_statistics_buffer[0];
    g_isp_ctx[pipe].awb_global[0] = (isp_be_awb_global *)((xmedia_u8 *)g_isp_ctx[pipe].awb_zone[0] + awb_zone_size);
    g_isp_ctx[pipe].ae_zone[0]    = (isp_be_ae_zone *)((xmedia_u8 *)g_isp_ctx[pipe].awb_global[0] + awb_global_size);
    g_isp_ctx[pipe].ae_global[0]  = (isp_be_ae_global *)((xmedia_u8 *)g_isp_ctx[pipe].ae_zone[0] + ae_zone_size);

    g_isp_ctx[pipe].aac_statistics_buffer[1] = addr + size;
    g_isp_ctx[pipe].awb_zone[1]   = (isp_be_awb_zone *)(xmedia_uintptr_t)g_isp_ctx[pipe].aac_statistics_buffer[1];
    g_isp_ctx[pipe].awb_global[1] = (isp_be_awb_global *)((xmedia_u8 *)g_isp_ctx[pipe].awb_zone[1] + awb_zone_size);
    g_isp_ctx[pipe].ae_zone[1]    = (isp_be_ae_zone *)((xmedia_u8 *)g_isp_ctx[pipe].awb_global[1] + awb_global_size);
    g_isp_ctx[pipe].ae_global[1]  = (isp_be_ae_global *)((xmedia_u8 *)g_isp_ctx[pipe].ae_zone[1] + ae_zone_size);

    addr = (xmedia_u32)malloc(awb_zone_size);
    if (addr == XMEDIA_NULL) {
        return XMEDIA_ERRCODE_NOT_ENOUGH_MEMORY;
    }
    memset((xmedia_void *)addr, 0, awb_zone_size);

    zone_num                             = g_isp_ctx[pipe].awb_zone_row_num * g_isp_ctx[pipe].awb_zone_col_num;
    g_isp_ctx[pipe].awb_zone_head_addr   = (xmedia_u32 *)(xmedia_uintptr_t)addr;
    g_isp_ctx[pipe].awb_zone_avg_r       = g_isp_ctx[pipe].awb_zone_head_addr;
    g_isp_ctx[pipe].awb_zone_avg_g       = g_isp_ctx[pipe].awb_zone_avg_r + zone_num;
    g_isp_ctx[pipe].awb_zone_avg_b       = g_isp_ctx[pipe].awb_zone_avg_g + zone_num;
    g_isp_ctx[pipe].awb_zone_valid_count = g_isp_ctx[pipe].awb_zone_avg_b + zone_num;

#if ISP_COUNT_SIZE_DEBUG
    puts("aac_stat_buff size = ");
    putdec(size * ISP_STATISTICS_BUFFER_NUM);
    puts(".\n");
    puts("awb_zone_size size = ");
    putdec(awb_zone_size);
    puts(".\n");
#endif

    return XMEDIA_SUCCESS;
}

xmedia_s32 hal_isp_init(xmedia_u32 pipe, xmedia_isp_config *cfg, xmedia_sensor_black_level *blc)
{
    xmedia_u32 i;
    xmedia_s32 ret;

    if (pipe >= ISP_PIPE_MAX_NUM || cfg == XMEDIA_NULL) {
        return XMEDIA_ERRCODE_INVALID_PARAM;
    }

    memcpy(&g_isp_cfg[pipe], cfg, sizeof(xmedia_isp_config));

    ret = isp_init_buffer(pipe);
    if (ret != XMEDIA_SUCCESS) {
        return ret;
    }

    for (i = 0; i < XMEDIA_SENSOR_BAYER_CHN_NUM; i++) {
        g_isp_ctx[pipe].blc[i] = blc->black_level[i];
    }

    isp_reg_init(pipe);

#if ISP_COUNT_SIZE_DEBUG
    puts("g_isp_cfg size = ");
    putdec(sizeof(g_isp_cfg));
    puts(".\n");
    puts("g_isp_reg size = ");
    putdec(sizeof(g_isp_reg));
    puts(".\n");
    puts("g_isp_ctx size = ");
    putdec(sizeof(g_isp_ctx));
    puts(".\n");
#endif

    return XMEDIA_SUCCESS;
}

xmedia_s32 hal_isp_stat(xmedia_u32 pipe, xmedia_isp_statistics *stat)
{
    stat->ae_stat.frame_cnt                        = g_isp_ctx[pipe].frame_cnt;
    stat->ae_stat.ae_stat_global_avg.global_avg[0] = g_isp_ctx[pipe].ae_global_avg.global_avg[0];
    stat->ae_stat.ae_stat_global_avg.global_avg[1] = g_isp_ctx[pipe].ae_global_avg.global_avg[1];
    stat->ae_stat.ae_stat_global_avg.global_avg[2] = g_isp_ctx[pipe].ae_global_avg.global_avg[2];
    stat->ae_stat.ae_stat_global_avg.global_avg[3] = g_isp_ctx[pipe].ae_global_avg.global_avg[3];

    stat->awb_stat.frame_cnt            = g_isp_ctx[pipe].frame_cnt;
    stat->awb_stat.awb_zone_avg_r       = g_isp_ctx[pipe].awb_zone_avg_r;
    stat->awb_stat.awb_zone_avg_g       = g_isp_ctx[pipe].awb_zone_avg_g;
    stat->awb_stat.awb_zone_avg_b       = g_isp_ctx[pipe].awb_zone_avg_b;
    stat->awb_stat.awb_zone_valid_count = g_isp_ctx[pipe].awb_zone_valid_count;
    stat->awb_stat.awb_stat_switch      = XMEDIA_ISP_AWB_SWITCH_AFTER_DG2;
    stat->awb_stat.awb_width            = g_isp_ctx[pipe].awb_zone_width;
    stat->awb_stat.awb_height           = g_isp_ctx[pipe].awb_zone_height;
    stat->awb_stat.awb_zone_row_num     = g_isp_ctx[pipe].awb_zone_row_num;
    stat->awb_stat.awb_zone_col_num     = g_isp_ctx[pipe].awb_zone_col_num;

    return XMEDIA_SUCCESS;
}

xmedia_s32 hal_isp_update(xmedia_u32 pipe, xmedia_isp_result *result, xmedia_sensor_regs_info *reg_info)
{
    xmedia_u32 i;
    xmedia_u32 blc_gain;
    xmedia_u32 dg1_value, dg2_value;

    // sensor 和 ae gain 需要做同步后再配置到寄存器，所以先存放在同步数组里
    // update sensor config
    for (i = ISP_SYNC_BUFF_MAX_NUM - 1; i >= 1; i--) {
        g_isp_ctx[pipe].sync_node[i] = g_isp_ctx[pipe].sync_node[i - 1];
    }

    g_isp_ctx[pipe].sync_node[0] = &g_isp_ctx[pipe].sync_buff[g_isp_ctx[pipe].sync_index];
    g_isp_ctx[pipe].sync_index   = (g_isp_ctx[pipe].sync_index + 1) % ISP_SYNC_BUFF_MAX_NUM;
    memcpy(&g_isp_ctx[pipe].sync_node[0]->sns, reg_info, sizeof(xmedia_sensor_regs_info));

    // update ae config
    blc_gain = 4095 * 256 / ISP_DIV_0_TO_1(4096 - g_isp_ctx[pipe].blc[0]) + 1;
    if (result->ae_result.isp_dgain <= 0x400) {
        dg1_value = result->ae_result.isp_dgain;
        dg2_value = 0x100;
    } else if (result->ae_result.isp_dgain <= 0x1000) {
        dg1_value = 0x400;
        dg2_value = result->ae_result.isp_dgain >> 2;
    } else {
        dg1_value = result->ae_result.isp_dgain >> 2;
        dg2_value = 0x400;
    }

    for (i = 0; i < XMEDIA_ISP_BAYER_PATTERN_NUM; i++) {
        g_isp_ctx[pipe].sync_node[0]->ae.isp_dgain1[0][i] =
            (result->ae_result.wdr_gain[0] * dg1_value * blc_gain) >> 16;
    }

    g_isp_ctx[pipe].sync_node[0]->ae.isp_dgain2 = dg2_value;

    // awb gain 不需要做同步，可以直接配置给寄存器
    // update awb config
    g_isp_reg[pipe].dgn3.dgn3_multiplier_4ch[0].bits.multiplier_4ch_0 = result->awb_result.white_balance_gain[0];
    g_isp_reg[pipe].dgn3.dgn3_multiplier_4ch[0].bits.multiplier_4ch_1 = result->awb_result.white_balance_gain[1];
    g_isp_reg[pipe].dgn3.dgn3_multiplier_4ch[1].bits.multiplier_4ch_0 = result->awb_result.white_balance_gain[2];
    g_isp_reg[pipe].dgn3.dgn3_multiplier_4ch[1].bits.multiplier_4ch_1 = result->awb_result.white_balance_gain[3];

    return XMEDIA_SUCCESS;
}

xmedia_s32 hal_isp_format_statistics(xmedia_u32 pipe)
{
    xmedia_u8        index = g_isp_ctx[pipe].read_index;
    xmedia_u32       i;
    isp_be_awb_zone *awb_zone = XMEDIA_NULL;

    g_isp_ctx[pipe].frame_cnt++;
    // ae只需要全局均值,所以只格式化了全局均值,而不格式化分块均值
    g_isp_ctx[pipe].ae_global_avg.global_avg[0] = g_isp_ctx[pipe].ae_global[index]->rggb_avg_value[0];
    g_isp_ctx[pipe].ae_global_avg.global_avg[1] = g_isp_ctx[pipe].ae_global[index]->rggb_avg_value[1];
    g_isp_ctx[pipe].ae_global_avg.global_avg[2] = g_isp_ctx[pipe].ae_global[index]->rggb_avg_value[2];
    g_isp_ctx[pipe].ae_global_avg.global_avg[3] = g_isp_ctx[pipe].ae_global[index]->rggb_avg_value[3];

    // awb只需要分块均值,所以只格式化了分块均值,而不格式化全局均值
    for (i = 0; i < g_isp_ctx[pipe].awb_zone_row_num * g_isp_ctx[pipe].awb_zone_col_num; i++) {
        awb_zone                                = &g_isp_ctx[pipe].awb_zone[index][i];
        g_isp_ctx[pipe].awb_zone_avg_r[i]       = awb_zone->rgb_avg_value[0];
        g_isp_ctx[pipe].awb_zone_avg_g[i]       = awb_zone->rgb_avg_value[1];
        g_isp_ctx[pipe].awb_zone_avg_b[i]       = awb_zone->rgb_avg_value[2];
        g_isp_ctx[pipe].awb_zone_valid_count[i] = g_isp_ctx[pipe].awb_zone_width * g_isp_ctx[pipe].awb_zone_height -
                                                  awb_zone->greater_range_cnt - awb_zone->less_range_cnt;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 hal_isp_config(xmedia_u32 pipe)
{
    xmedia_u8  index = g_isp_ctx[pipe].read_index;
    xmedia_u32 value;

    isp_write_reg(ISP_BE_CTL_BASE_ADDR + 0x4, 0x0);
    value  = isp_read_reg(ISP_BE_COMMON_BASE_ADDR);
    value &= ~((1 << 6) | (1 << 3) | (1 << 2) | (1 << 1));
    value |= (1 << 3);
    isp_write_reg(ISP_BE_COMMON_BASE_ADDR, value);

    g_isp_ctx[pipe].read_index = (index + 1) % ISP_STATISTICS_BUFFER_NUM;
    isp_write_reg(ISP_BE_COMMON_BASE_ADDR + 0x1f8, g_isp_ctx[pipe].aac_statistics_buffer[index]);
    isp_write_reg(ISP_BE_DGN1_CH0_BASE_ADDR, g_isp_reg[pipe].dgn1_ch0.dgn1_ch0_hreg000.u32);
    isp_write_reg(ISP_BE_DGN1_CH0_BASE_ADDR + 0x4, g_isp_reg[pipe].dgn1_ch0.dgn1_ch0_digital_gain[0].u32);
    isp_write_reg(ISP_BE_DGN1_CH0_BASE_ADDR + 0x8, g_isp_reg[pipe].dgn1_ch0.dgn1_ch0_digital_gain[1].u32);
    isp_write_reg(ISP_BE_DGN1_CH1_BASE_ADDR, g_isp_reg[pipe].dgn1_ch1.dgn1_ch1_hreg000.u32);
    isp_write_reg(ISP_BE_DGN1_CH1_BASE_ADDR + 0x4, g_isp_reg[pipe].dgn1_ch1.dgn1_ch1_digital_gain[0].u32);
    isp_write_reg(ISP_BE_DGN1_CH1_BASE_ADDR + 0x8, g_isp_reg[pipe].dgn1_ch1.dgn1_ch1_digital_gain[1].u32);
    isp_write_reg(ISP_BE_DGN2_BASE_ADDR, g_isp_reg[pipe].dgn2.dgn2_hreg000.u32);
    isp_write_reg(ISP_BE_DGN3_BASE_ADDR, g_isp_reg[pipe].dgn3.dgn3_hreg000.u32);
    isp_write_reg(ISP_BE_DGN3_BASE_ADDR + 0x4, g_isp_reg[pipe].dgn3.dgn3_multiplier_4ch[0].u32);
    isp_write_reg(ISP_BE_DGN3_BASE_ADDR + 0x8, g_isp_reg[pipe].dgn3.dgn3_multiplier_4ch[1].u32);

    return XMEDIA_SUCCESS;
}

static isp_sync_cfg *isp_sync_get_sns_cfg(xmedia_u32 pipe, xmedia_u32 index)
{
    xmedia_u8     delay_cfg_frame_num;
    isp_sync_cfg *sync_cfg = g_isp_ctx[pipe].sync_node[0];
    isp_sync_cfg *cur_cfg  = XMEDIA_NULL;
    isp_sync_cfg *pre_cfg  = XMEDIA_NULL;

    if (sync_cfg == XMEDIA_NULL) {
        return XMEDIA_NULL;
    }

    delay_cfg_frame_num = sync_cfg->sns.cfg_to_valid_delay_max - sync_cfg->sns.i2c_data[index].delay_frame_num;
    if (delay_cfg_frame_num > ISP_SYNC_BUFF_MAX_NUM - 2) {
        return XMEDIA_NULL;
    }

    cur_cfg = g_isp_ctx[pipe].sync_node[delay_cfg_frame_num];
    pre_cfg = g_isp_ctx[pipe].sync_node[delay_cfg_frame_num + 1];
    if (cur_cfg == XMEDIA_NULL) {
        return XMEDIA_NULL;
    }

    if (pre_cfg != XMEDIA_NULL && pre_cfg == cur_cfg) {
        return XMEDIA_NULL;
    }

    return cur_cfg;
}

static xmedia_void isp_sync_set_sns_cfg(xmedia_u32 pipe, xmedia_sensor_regs_info *reg_info, xmedia_u32 index)
{
    xmedia_s32 fd;
    xmedia_u8  buf[8];
    xmedia_s32 i;
    xmedia_u32 len = 0;

    fd = i2c_open(g_isp_ctx[pipe].sync_node[0]->sns.com_bus.i2c_dev);
    if (fd < 0) {
        puts("i2c open failed.\n");
        return;
    }

    for (i = reg_info->i2c_data[index].addr_byte_num - 1; i >= 0; i--) {
        buf[len++] = ((reg_info->i2c_data[index].reg_addr >> (i * 8)) & 0xFF);
    }

    for (i = reg_info->i2c_data[index].data_byte_num - 1; i >= 0; i--) {
        buf[len++] = ((reg_info->i2c_data[index].data >> (i * 8)) & 0xFF);
    }

    i2c_write(fd, reg_info->i2c_data[index].dev_addr, buf, len);

    i2c_close(fd);
}

static xmedia_bool isp_is_online_mode()
{
    return XMEDIA_TRUE; // TODO: 待后续完善
}

static xmedia_void isp_sync_get_sync_index(xmedia_u8 cfg_to_valid_delay_max, xmedia_u8 *be_index)
{
    if (isp_is_online_mode()) {
        *be_index = cfg_to_valid_delay_max - 1;
    } else {
        *be_index = cfg_to_valid_delay_max;
    }
}

xmedia_s32 hal_isp_sync(xmedia_u32 pipe)
{
    xmedia_u32    i;
    isp_sync_cfg *sync_cfg = XMEDIA_NULL;
    xmedia_u8     be_index;

    if (g_isp_ctx[pipe].sync_node[0] == XMEDIA_NULL) {
        return XMEDIA_ERRCODE_NULL_PTR;
    }

    for (i = 0; i < g_isp_ctx[pipe].sync_node[0]->sns.reg_num; i++) {
        sync_cfg = isp_sync_get_sns_cfg(pipe, i);
        if (sync_cfg == XMEDIA_NULL) {
            continue;
        }
        if (sync_cfg->sns.i2c_data[i].update == XMEDIA_TRUE) {
            isp_sync_set_sns_cfg(pipe, &sync_cfg->sns, i);
        }
    }

    isp_sync_get_sync_index(g_isp_ctx[pipe].sync_node[0]->sns.cfg_to_valid_delay_max, &be_index);
    sync_cfg = g_isp_ctx[pipe].sync_node[be_index];
    if (sync_cfg != XMEDIA_NULL) {
        g_isp_reg[pipe].dgn1_ch0.dgn1_ch0_digital_gain[0].bits.digital_gain_0 = sync_cfg->ae.isp_dgain1[0][0];
        g_isp_reg[pipe].dgn1_ch0.dgn1_ch0_digital_gain[0].bits.digital_gain_1 = sync_cfg->ae.isp_dgain1[0][1];
        g_isp_reg[pipe].dgn1_ch0.dgn1_ch0_digital_gain[1].bits.digital_gain_0 = sync_cfg->ae.isp_dgain1[0][2];
        g_isp_reg[pipe].dgn1_ch0.dgn1_ch0_digital_gain[1].bits.digital_gain_1 = sync_cfg->ae.isp_dgain1[0][3];
        g_isp_reg[pipe].dgn1_ch1.dgn1_ch1_digital_gain[0].bits.digital_gain_0 = sync_cfg->ae.isp_dgain1[1][0];
        g_isp_reg[pipe].dgn1_ch1.dgn1_ch1_digital_gain[0].bits.digital_gain_1 = sync_cfg->ae.isp_dgain1[1][1];
        g_isp_reg[pipe].dgn1_ch1.dgn1_ch1_digital_gain[1].bits.digital_gain_0 = sync_cfg->ae.isp_dgain1[1][2];
        g_isp_reg[pipe].dgn1_ch1.dgn1_ch1_digital_gain[1].bits.digital_gain_1 = sync_cfg->ae.isp_dgain1[1][3];
        g_isp_reg[pipe].dgn2.dgn2_hreg000.bits.multiplier_single              = sync_cfg->ae.isp_dgain2;
    }

    return XMEDIA_SUCCESS;
}