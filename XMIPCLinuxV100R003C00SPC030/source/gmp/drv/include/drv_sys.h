/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#ifndef DRV_SYS_H
#define DRV_SYS_H

#include "xmedia_type.h"
#include "xmedia_video_common.h"
#include "xmedia_sys.h"
#include "osal.h"

#ifdef __cplusplus
extern "C" {
#endif /* End of #ifdef __cplusplus */

#define SYS_DDR_MAXNUM                16

#define SYS_SEND_DATA_BLOCK_MASK      0x1
#define SYS_SEND_DATA_BLOCK_OFFSET    0
#define SYS_SEND_DATA_NOBLOCK         ((0 << SYS_SEND_DATA_BLOCK_OFFSET) & SYS_SEND_DATA_BLOCK_MASK)
#define SYS_SEND_DATA_BLOCK           ((1 << SYS_SEND_DATA_BLOCK_OFFSET) & SYS_SEND_DATA_BLOCK_MASK)

#define SYS_SEND_DATA_DELAY_MASK      0x6
#define SYS_SEND_DATA_DELAY_OFFSET    1
#define SYS_SEND_DATA_FINISH          ((0 << SYS_SEND_DATA_DELAY_OFFSET) & SYS_SEND_DATA_DELAY_MASK)
#define SYS_SEND_DATA_LOWDELAY        ((1 << SYS_SEND_DATA_DELAY_OFFSET) & SYS_SEND_DATA_DELAY_MASK)
#define SYS_SEND_DATA_LOWDELAY_FINISH ((2 << SYS_SEND_DATA_DELAY_OFFSET) & SYS_SEND_DATA_DELAY_MASK)

#define SYS_FRAME_FLAG_ROTATION_MASK        0x3
#define SYS_FRAME_FLAG_ROTATION_OFFSET      0
#define SYS_FRAME_FLAG_ROTATION_0           ((0 << SYS_FRAME_FLAG_ROTATION_OFFSET) & SYS_FRAME_FLAG_ROTATION_MASK)
#define SYS_FRAME_FLAG_ROTATION_90          ((1 << SYS_FRAME_FLAG_ROTATION_OFFSET) & SYS_FRAME_FLAG_ROTATION_MASK)
#define SYS_FRAME_FLAG_ROTATION_180         ((2 << SYS_FRAME_FLAG_ROTATION_OFFSET) & SYS_FRAME_FLAG_ROTATION_MASK)
#define SYS_FRAME_FLAG_ROTATION_270         ((3 << SYS_FRAME_FLAG_ROTATION_OFFSET) & SYS_FRAME_FLAG_ROTATION_MASK)

/*
 * 当前仅VI/VPSS/GDC/VENC这4个模块支持同时复位，
 * 新增支持同时复位的模块时同步修改下列宏定义
 */
#define SYS_MAX_RESET_MOD_NUM      4
#define SYS_RESET_MOD_VI           0
#define SYS_RESET_MOD_VPSS         1
#define SYS_RESET_MOD_GDC          2
#define SYS_RESET_MOD_VENC         3

typedef struct {
    xmedia_u32 num;
    xmedia_void *mmz_name[SYS_DDR_MAXNUM];
} mpp_sys_ddr_name;

typedef enum {
    MPP_DATA_VI_FRAME,
    MPP_DATA_VOU_FRAME,
    MPP_DATA_VDEC_FRAME,
    MPP_DATA_VIDEO_FRAME,
    MPP_DATA_VOU_WBC_FRAME,
    MPP_DATA_AUDIO_FRAME,
    MPP_DATA_VPSS_FRAME,
    MPP_DATA_DPU_RECT_FRAME,
    MPP_DATA_AVS_FRAME,
    MPP_DATA_MCF_FRAME,
    MPP_DATA_MAX
} mpp_data_type;

typedef struct {
    xmedia_mod_id mod_id;
    xmedia_u32 max_dev_cnt;
    xmedia_u32 max_chn_cnt;
    xmedia_s32 (*give_bind_call_back)(xmedia_s32 dev_id, xmedia_s32 chn_id, xmedia_sys_bind_dest *bind_send);
} bind_sender_info;

typedef struct {
    xmedia_mod_id mod_id;
    xmedia_u32 max_dev_cnt;
    xmedia_u32 max_chn_cnt;
    xmedia_s32 (*call_back)(xmedia_s32 dev_id, xmedia_s32 chn_id, xmedia_bool is_block, mpp_data_type data_type, xmedia_void *data);
    xmedia_s32 (*reset_call_back)(xmedia_s32 dev_id, xmedia_s32 chn_id, xmedia_void *data);
    // query函数仅VO/VENC支持，其他模块定义一个空函数返回成功即可
    xmedia_s32 (*query)(xmedia_s32 dev_id, xmedia_s32 chn_id,
        const xmedia_void *query_info, xmedia_void *query_result);
    xmedia_bool is_support_delay_date;
} bind_reveiver_info;

typedef struct {
    xmedia_bool osd_en;
    xmedia_bool zme_en;
    xmedia_u32 zme_in_height;
    xmedia_u32 zme_out_height;
} sys_share_budget;

typedef struct {
    xmedia_mod_id mod_id;
    xmedia_video_pixel_format pixel_format;
    xmedia_video_compress_mode compress_mode;
    xmedia_video_data_width bit_width;
    xmedia_u32 bayer_mode;
    xmedia_u32 width;
    xmedia_u32 height;
    xmedia_bool is_mirror;
    xmedia_bool is_tile;  /* only compress by GDC is 1. */
    xmedia_u32 tile_height;  /* GDC */
    sys_share_budget share_budget;
} sys_global_cmp_input;

typedef enum {
    SYS_VI_MIPI_PHY_CLK_EN,
    SYS_VI_MIPI_RX_CLK_EN,
    SYS_VI_MIPI_RESET_SEL,
    SYS_VI_MIPI_PIXEL_CLK_SET,
    SYS_VI_MIPI_PIXEL_CLK_GET,
    SYS_VI_CAP_CLK_EN,
    SYS_VI_CAP_GET_CLK_EN,
    SYS_VI_CAP_CLK_SET,
    SYS_VI_CAP_CLK_GET,
    SYS_VI_PORT_RESET_SEL,
    SYS_VI_PORT_RESET_GET,
    SYS_VI_FE_RESET_SEL,
    SYS_VI_FE_RESET_GET,
    SYS_VI_PROC_CLK_EN,
    SYS_VI_PROC_GET_CLK_EN,
    SYS_VI_PROC_RESET_SEL,
    SYS_VI_PROC_RESET_GET,
    SYS_VI_PROC_CLK_SET,
    SYS_VI_PROC_CLK_GET,
    SYS_VI_CMOS_CLK_EN,
    SYS_VI_CMOS_CLK_SEL,
    SYS_VI_PROT_GET_CLK,
    SYS_VPSS_RESET_SEL,
    SYS_VPSS_RESET_GET,
    SYS_VPSS_CLK_EN,
    SYS_VPSS_GET_CLK_EN,
    SYS_VPSS_CLK_SET,
    SYS_VPSS_CLK_GET,
    SYS_JPGE_RESET_SEL,
    SYS_JPGE_RESET_GET,
    SYS_JPGE_CLK_EN,
    SYS_JPGE_CLK_SET,
    SYS_JPGE_CLK_GET,
    SYS_VEDU_RESET_SEL,
    SYS_VEDU_RESET_STA,
    SYS_VEDU_CLK_EN,
    SYS_VEDU_CLK_SET,
    SYS_VEDU_CLK_GET,
    SYS_VEDU_CABAC_CLK_SET,
    SYS_VEDU_CABAC_CLK_GET,
    SYS_VO_VOU_HD_CKSEL,
    SYS_VO_VOU_PPC_CKSEL,
    SYS_VO_LVDS_POR_SRST,
    SYS_VO_MIPITX_PLL_REF_CKSEL,
    SYS_VO_LVDS_CKSEL,
    SYS_VO_LCD_DIV_CFG,
    SYS_VO_PLL_DIV_CFG,
    SYS_VO_VOU_HD_CKEN,
    SYS_VO_VOU_SRST_REQ,
    SYS_VO_VOU_SRST_GET,
    SYS_VO_LCD_DIV_CKEN,
    SYS_VO_PLL_DIV_CKEN,
    SYS_VO_BT_HD_CKSEL,
    SYS_VO_LCD_HD_CKSEL,
    SYS_VO_MIPITX_HD_CKSEL,
    SYS_VO_LVDSTX_HD_CKSEL,
    SYS_VO_BT_PCTRL,
    SYS_VO_LCD_PCTRL,
    SYS_VO_MIPITX_PCTRL,
    SYS_VO_LVDSTX_PCTRL,
    SYS_VO_BT_CKEN,
    SYS_VO_LCD_CKEN,
    SYS_VO_MIPITX_CKEN,
    SYS_VO_LVDSTX_CKEN,
    SYS_GET_SYS_APB_CLK,
    SYS_GET_SYSCNT_VAL,
    SYS_SENSOR_CLK_EN,
    SYS_SENSOR_RST_SEL,
    SYS_SENSOR_CLK_SET,
    SYS_SENSOR_CLK_GET,
    SYS_AIAO_RESET_SEL,
    SYS_AIAO_CLK_EN,
    SYS_AIAO_PLL_CLK_EN,
    SYS_CODEC_DIG_RESET_SEL,
    SYS_CODEC_ANA_RESET_SEL,
    SYS_AIAO_CLK_SEL,
    SYS_AIAO_PLL_CLK_SEL,
    SYS_CODEC_DOLPHIN_DMIC_CLK_EN,
    SYS_CODEC_DOLPHIN_DAC_CLK_EN,
    SYS_CODEC_DOLPHIN_ADC_CLK_EN,
    SYS_CODEC_DOLPHIN_DMIC_RESET_SEL,
    SYS_CODEC_DOLPHIN_DAC_RESET_SEL,
    SYS_CODEC_DOLPHIN_ADC_RESET_SEL,
    SYS_ADC_MCLK_CLK_SEL,
    SYS_DAC_MCLK_CLK_SEL,
    SYS_DMIC_MCLK_CLK_SEL,
    SYS_VGS_CLK_EN,
    SYS_VGS_RESET_SEL,
    SYS_VGS_RESET_GET,
    SYS_VGS_CLK_SET,
    SYS_VGS_CLK_GET,
    SYS_GZIP_VGS_MEM_SEL,
    SYS_TDE_CLK_EN,
    SYS_TDE_RESET_SEL,
    SYS_TDE_RESET_GET,
    SYS_TDE_CLK_SET,
    SYS_TDE_CLK_GET,
    SYS_GDC_CLK_EN,
    SYS_GDC_RESET_SEL,
    SYS_GDC_RESET_GET,
    SYS_GDC_CLK_SET,
    SYS_GDC_CLK_GET,
    SYS_VPU_EC_OD_EN,
    SYS_VPU_EC_CLK_SEL,
    SYS_IVE_RESET_SEL,
    SYS_IVE_RESET_GET,
    SYS_IVE_CLK_EN,
    SYS_IVE_GET_CLK_EN,
    SYS_IVE_CLK_SET,
    SYS_IVE_CLK_GET,
    SYS_MAX
} sys_func_id;

typedef struct {
    xmedia_u32 chroma_en;
    xmedia_u32 is_lossless;
    xmedia_u32 cmp_mode;
    xmedia_u32 esl_qp;
    xmedia_u32 mirror_en;
    xmedia_u32 frame_width;
    xmedia_u32 frame_height;
    xmedia_u32 rm_debug_en;

    /* rc parameter */
    xmedia_u32 smth_thr;
    xmedia_u32 still_thr;
    xmedia_u32 big_grad_thr;
    xmedia_u32 diff_thr;
    xmedia_u32 noise_pix_num_thr;
    xmedia_u32 qp_inc1_bits_thr;
    xmedia_u32 qp_inc2_bits_thr;
    xmedia_u32 buf_fullness_thr_reg0;
    xmedia_u32 buf_fullness_thr_reg1;
    xmedia_u32 buf_fullness_thr_reg2;
    xmedia_u32 qp_rge_reg0;
    xmedia_u32 qp_rge_reg1;
    xmedia_u32 qp_rge_reg2;
    xmedia_u32 bits_offset_reg0;
    xmedia_u32 bits_offset_reg1;
    xmedia_u32 bits_offset_reg2;
    xmedia_u32 est_err_gain_map;
    xmedia_u32 buffer_init_bits;
    xmedia_u32 first_mb_adj_bits;
    xmedia_u32 first_row_adj_bits;
    xmedia_u32 first_col_adj_bits;
    xmedia_u32 smooth_status_thr;
    xmedia_s32 budget_mb_bits;
    xmedia_u32 budget_mb_bits_last;
    xmedia_u32 min_mb_bits;
    xmedia_u32 max_mb_qp;

    xmedia_u32 luma_min_value_bits;
    xmedia_u32 luma_delta_bits;

    xmedia_u32 bits_diff_thr0;
    xmedia_u32 bits_diff_thr1;
    xmedia_u32 bits_diff_thr2;
    xmedia_u32 bits_diff_thr3;
    xmedia_u32 buf_status_thr0;
    xmedia_u32 buf_status_thr1;
    xmedia_u32 buf_status_thr2;
    xmedia_u32 smooth_ana_thr0;
    xmedia_u32 smooth_ana_thr1;

    xmedia_u32 qp_force_en;
} cmp_seg_128x1_output;

typedef struct {
    xmedia_u16 fbc_rc_ratio;
    xmedia_u16 lossless_max_bit;
    xmedia_u16 extra_budget;
    xmedia_u16 cr_ratio_begin;
    xmedia_u16 cr_ratio_end;
    xmedia_u16 tile_max_bit;
    xmedia_u16 lossy_max_bit;
    xmedia_u16 lossless_max_bit_under;
    xmedia_u8 tile_extra_budget;
    xmedia_bool head_dw_enable;
    xmedia_u32 under_budget;
    xmedia_u16 fbc_flush_cycle;
    xmedia_bool fbc_sta_clr_enalbe;
    xmedia_bool share_budget_en;
    xmedia_u16 share_budget_begin;
    xmedia_u16 share_budget_end;
} cmp_seg_256x1_output;

typedef struct {
    xmedia_mod_id mod_id;
    xmedia_u32 dev_id;
    xmedia_s32 entity_id;
} sys_reset_cfg;

typedef struct {
    xmedia_video_size input;
    xmedia_video_size output;
} sys_scale_param;

typedef struct {
    xmedia_u64 h_luma_coeff_addr;
    xmedia_u64 h_chr_coeff_addr;
    xmedia_u64 v_luma_coeff_addr;
    xmedia_u64 v_chr_coeff_addr;
    xmedia_void *h_luma_coeff_vir;
    xmedia_void *h_chr_coeff_vir;
    xmedia_void *v_luma_coeff_vir;
    xmedia_void *v_chr_coeff_vir;
} sys_coeff_cfg;

xmedia_s32 drv_sys_mod_init(xmedia_void);
xmedia_void drv_sys_mod_exit(xmedia_void);

xmedia_u64 drv_sys_get_timestamp(void);
xmedia_u64 drv_sys_get_local_cur_pts(void);
xmedia_void drv_sys_sync_timestamp(xmedia_u64 base, xmedia_bool is_init);
xmedia_s32 drv_sys_get_timezone(xmedia_s32 *timezone);
xmedia_s32 drv_sys_get_gps_info(xmedia_gps_info *gps_info);
xmedia_s32 drv_sys_get_now_string(xmedia_u8 *now_time);
xmedia_s32 drv_sys_get_chip_id(xmedia_u32 *chip_id);

xmedia_s32 drv_sys_get_stride(xmedia_u32 width, xmedia_u32 *stride);
xmedia_u32 drv_sys_get_chip_version(xmedia_void);
xmedia_s32 drv_sys_mod_ctrl(xmedia_chn_info *chn_info, sys_func_id func_id, xmedia_void *io_args);

xmedia_s32 drv_sys_bind_register_sender(bind_sender_info *info);
xmedia_s32 drv_sys_bind_unregister_sender(xmedia_mod_id mod_id);
xmedia_s32 drv_sys_bind_register_receiver(bind_reveiver_info *info);
xmedia_s32 drv_sys_bind_unregister_reveiver(xmedia_mod_id mod_id);
xmedia_s32 drv_sys_bind_send_data(xmedia_mod_id mod_id, xmedia_s32 dev_id, xmedia_s32 chn_id,
    xmedia_u32 flag, mpp_data_type data_type, xmedia_void *data);
xmedia_s32 drv_sys_bind_reset_data(xmedia_mod_id mod_id, xmedia_s32 dev_id, xmedia_s32 chn_id, xmedia_void *priv);
xmedia_s32 drv_sys_bind_query(xmedia_mod_id mod_id, xmedia_s32 dev_id, xmedia_s32 chn_id,
    const xmedia_void *query_info, xmedia_void *query_result);
xmedia_s32 drv_sys_get_bind_by_src_with_lock(xmedia_chn_info *src_chn, xmedia_sys_bind_dest *bind_dest);
xmedia_s32 drv_sys_get_bind_num_by_src(xmedia_chn_info *src_chn, xmedia_u32 *bind_num);
xmedia_s32 drv_get_bind_by_dest_inner(xmedia_chn_info *dest_chn, xmedia_chn_info *src_chn);

xmedia_s32 drv_sys_get_mmz_name(xmedia_chn_info *chn_info, xmedia_void **mmz_name);
xmedia_s32 drv_sys_get_mem_ddr(xmedia_chn_info *chn_info, mpp_sys_ddr_name *mem_ddr);

xmedia_s32 drv_sys_get_scale_coeff(xmedia_mod_id mod_id, sys_scale_param *param, sys_coeff_cfg *coeff_cfg);

xmedia_u64 drv_sys_get_sched_clock(void);

xmedia_void drv_sys_get_cmp_seg_cfg(sys_global_cmp_input *sys_cmp_in,
    cmp_seg_256x1_output *y_cmp_cfg, cmp_seg_256x1_output *c_cmp_cfg);

xmedia_s32 drv_sys_decompress(xmedia_u32 x);

xmedia_s32 drv_sys_get_config(xmedia_sys_config *config);

xmedia_u64 drv_sys_get_efuse_addr(xmedia_void);

#define VERSION_MAGIC   20240123

typedef enum {
    MOD_NOTICE_STOP = 0x11,
} drv_mod_notice_id;

typedef enum {
    MOD_STATE_FREE = 0x11,
    MOD_STATE_BUSY = 0X22,
} drv_mod_state;

typedef xmedia_void func_mod_exit(xmedia_u32 tgid);
typedef xmedia_void func_mod_notify(drv_mod_notice_id notice_id, xmedia_u32 tgid);
typedef xmedia_void func_mod_query_state(drv_mod_state *state, xmedia_u32 tgid);
typedef xmedia_u32 func_mod_ver_checker(xmedia_void);

// 对于VI/VPSS/VENC模块，根据entity_id(VI/VPSS是pipe_id，VENC是chn_id)找到对应dev，对于GDC模块直接使用dev_id
typedef xmedia_s32 func_mod_reset_dev(xmedia_u32 dev_id, xmedia_s32 entity_id);
typedef xmedia_s32 func_mod_unreset_dev(xmedia_u32 dev_id, xmedia_s32 entity_id);
// 只有VI/VPSS才需要启动新任务，其他模块直接返回成功
typedef xmedia_s32 func_mod_start_task(xmedia_u32 dev_id, xmedia_s32 entity_id);

typedef struct {
    struct osal_list_head list;
    xmedia_u32 mod_id;

    func_mod_exit *func_exit;
    func_mod_query_state *func_query_state;
    func_mod_notify *func_notify;
    func_mod_ver_checker *func_ver_checker;

    func_mod_reset_dev *func_reset_dev;
    func_mod_unreset_dev *func_unreset_dev;
    func_mod_start_task *func_start_task;
} drv_mod_umap;

xmedia_void drv_sys_init_mod_list(xmedia_void);
xmedia_u32 drv_sys_get_tgid(xmedia_void);
xmedia_void drv_sys_stop_modules(xmedia_u32 tgid);
xmedia_s32 drv_sys_query_modules(xmedia_u32 tgid);
xmedia_void drv_sys_exit_modules(xmedia_u32 tgid);
xmedia_s32 drv_sys_register_modules(drv_mod_umap *module_info);
xmedia_void drv_sys_unregister_modules(xmedia_u32 mod_id);

xmedia_s32 drv_sys_reset_atomic_init(xmedia_void);
xmedia_void drv_sys_reset_atomic_exit(xmedia_void);
xmedia_s32 drv_sys_reset_modules(const sys_reset_cfg *reset_cfg);

xmedia_void drv_sys_update_wrap_en(xmedia_mod_id mod_id, xmedia_s32 entity_id, xmedia_bool wrap_en);

#ifdef __cplusplus
}
#endif /* End of #ifdef __cplusplus */

#endif /* DRV_SYS_H */

