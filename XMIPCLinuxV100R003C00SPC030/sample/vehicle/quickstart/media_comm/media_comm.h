#ifndef __MEDIA_COMM_H__
#define __MEDIA_COMM_H__

#include <stdio.h>

#include "xmedia_type.h"
#include "xmedia_video_common.h"
#include "xmedia_sys.h"
#include "xmedia_vb.h"
#include "xmedia_vi.h"
#include "xmedia_isp.h"
#include "xmedia_ae.h"
#include "xmedia_awb.h"
#include "xmedia_venc.h"
#include "xmedia_vpss.h"
#include "xmedia_vgs.h"
#include "xmedia_svp.h"
#include "xmedia_tde.h"
#include "xmedia_scene.h"
#include "xmedia_pm.h"
#include "xmedia_vo.h"

#define MAGIC_DATA_LEN 16

typedef struct vi_info {
    xmedia_s32 enable;
    xmedia_s32 pipe;
} bin_vi_info;

typedef struct vpss_info {
    xmedia_s32 enable;
    xmedia_s32 pipe;
} bin_vpss_info;

typedef struct mcf_info {
    xmedia_s32 enable;
    xmedia_s32 pipe;
    xmedia_s32 ichn;
} bin_mcf_info;

typedef struct module_info {
    bin_vi_info vi;
    bin_vpss_info vpss;
    bin_mcf_info mcf;
} bin_module_info;

static const xmedia_u8 magic_isp[MAGIC_DATA_LEN] = "ISP_BIN";
static const xmedia_u8 magic_vpss[MAGIC_DATA_LEN] = "VPSS_BIN";
static const xmedia_u8 magic_mcf[MAGIC_DATA_LEN] = "MCF_BIN";

#define MEDIA_PRINTF 1
#define MEDIA_ERROR  1

#define SUB_STREAM_1080P_SUPPORT

#define VI_MAX_BIND_PIPE   2

#define MEDIA_PRT(fmt...)   \
    do {\
       if(MEDIA_PRINTF == 1)\
       {\
            printf("[%s]-%d: ", __FUNCTION__, __LINE__);\
            printf(fmt);\
       }\
    }while(0)

#define MEDIA_ERR(fmt...)   \
    do {\
       if(MEDIA_ERROR == 1)\
       {\
           printf("[%s]-%d: ", __FUNCTION__, __LINE__);\
           printf(fmt);\
       }\
    }while(0)

#ifndef CHECK_RET
#define CHECK_RET(express, name)\
    do {\
        xmedia_s32 express_ret;\
        express_ret = express;\
        if (XMEDIA_SUCCESS != express_ret) {\
            printf("%s failed at %s: line: %d with %#x!\n", name, __FUNCTION__, __LINE__, express_ret);\
            return express_ret;\
        }\
    } while (0)
#endif

typedef enum {
    MICROTECH_MTF050_LCD_800X480 = 0,
    SATOZ_SAT935_MIPI_800X1280_RGB8888_24BIT,
    SIL9024_BT1120_1920X1080P60,
    MICROTECH_MTF101_FT01_LVDS_800X1280_RGB666_18BIT,
    MICROTECH_MTF101_FS16_LVDS_1280X800_RGB888_24BIT,
    C3200B_EVB_BT656_1280X720_UYVY422,
    DEMO_LVDS_1920X720_RGB888_24BIT,
    MIPI_TO_HDMI_1920X1080_RGB888_24BIT,
    MTF024QV33B_SLCD_240X320_18BIT,
    VIRTUAL_SCREEN_MIPI_3840X2160P30,
    MIPI_TO_HDMI_3840X2160_RGB888_24BIT,
    HX_M090P24349A_LVDS_VESA_1920X384_RGB888_24BIT,
    ST7701S_MIPI_480X640_RGB888_24BIT,
    MEDIA_COMM_SCREEN_TYPE_INVALID,
} media_comm_screen_type;

typedef enum {
   IPC_RB_A = 0,
   IPC_RB_B,
   IPC_RB_C,
   IPC_EVB,
   CAR_EVB,
} media_comm_board_type;

typedef enum media_comm_sensor_num {
    MEDIA_SENSOR0 = 0,
    MEDIA_SENSOR1,
} media_comm_sensor_num;

typedef struct media_comm_sys_config {
    xmedia_sys_config sys_conf;
    xmedia_vb_config vb_conf;
} media_comm_sys_config;

typedef struct media_comm_isp_cfg {
    xmedia_s32 vi_dev;
    xmedia_s32 isp_pipe;
    media_comm_sensor_num sns_num;
    xmedia_bool en_quickstart;
} media_comm_isp_cfg;

typedef struct media_comm_vi_pipe_info {
     xmedia_vi_pipe_config vi_pipe_cfg;
     xmedia_vi_chn_config  vi_chn_cfg;
     xmedia_bool en_vi_cap_lowdelay;
     xmedia_vi_lowdelay_attr vi_cap_lowdelay;
     xmedia_bool en_vi_proc_lowdelay;
     xmedia_vi_lowdelay_attr vi_proc_lowdelay;
} media_comm_vi_pipe_info;

typedef struct media_comm_vi_pipe_param {
    xmedia_s32 vi_pipe_work_num;
    xmedia_s32 vi_pipe[VI_MAX_BIND_PIPE];
    media_comm_vi_pipe_info vi_pipe_info[VI_MAX_BIND_PIPE];
} media_comm_vi_pipe_param;

typedef struct media_comm_vi_grp_param {
    xmedia_s32 vi_grp_work_num;
    xmedia_s32 vi_grp[VI_MAX_GRP_NUM];
    xmedia_vi_grp_config vi_grp_cfg[VI_MAX_GRP_NUM];
} media_comm_vi_grp_param;

typedef struct media_comm_vi_cfg {
    xmedia_s32 vi_dev_work_num;
    xmedia_s32 vi_dev[VI_MAX_DEV_NUM];
    xmedia_bool en_quickstart[VI_MAX_DEV_NUM];
    xmedia_vi_dev_config vi_dev_cfg[VI_MAX_DEV_NUM];
    media_comm_vi_pipe_param vi_pipe_param[VI_MAX_DEV_NUM];
    media_comm_vi_grp_param vi_grp_param;
} media_comm_vi_cfg;

typedef struct media_comm_vpss_ochn_info {
    xmedia_s32 vpss_ochn_work_num;
    xmedia_s32 vpss_ochn[VPSS_MAX_PHY_OCHN_NUM];
    xmedia_vpss_ochn_config vpss_ochn_cfg[VPSS_MAX_PHY_OCHN_NUM];
    xmedia_vpss_low_delay_attr vpss_lowdelay_cfg[VPSS_MAX_PHY_OCHN_NUM];
    xmedia_video_wrap_attr vpss_wrap_cfg[VPSS_MAX_PHY_OCHN_NUM];
} media_comm_vpss_ochn_info;

typedef struct media_comm_vpss_cfg {
    xmedia_s32 vpss_pipe_work_num;
    xmedia_s32 vpss_pipe[VPSS_MAX_PIPE_NUM];
    xmedia_vpss_pipe_config pipe_cfg[VPSS_MAX_PIPE_NUM];
    media_comm_vpss_ochn_info vpss_ochn_info[VPSS_MAX_PIPE_NUM];
} media_comm_vpss_cfg;

typedef struct media_comm_venc_cfg {
    xmedia_u32 max_pic_width;
    xmedia_u32 max_pic_height;
    xmedia_u32 profile;
    xmedia_payload_type en_type;
    xmedia_venc_rc_mode rc_mode;
    xmedia_bool rcn_ref_share_buf;
    xmedia_u32 src_frame_rate;
    xmedia_u32 dst_frame_rate;
    xmedia_venc_gop_attr venc_gop_attr;
} media_comm_venc_cfg;

typedef struct{
    xmedia_bool enable;
    xmedia_vo_low_delay_mode mode;
} media_comm_vo_lowdelay_attr;

typedef struct{
    xmedia_vo_dev_config dev_config;
    xmedia_vo_layer_config layer_config;
    xmedia_vo_chn_attr chn_attr[VO_MAX_CHN_NUM];
    xmedia_vo_dev_csc dev_csc;
    media_comm_vo_lowdelay_attr lowdelay_attr;
} media_common_vo_cfg;

xmedia_s32 media_comm_sys_init(media_comm_sys_config* sys_cfg);
xmedia_s32 media_comm_sys_exit();
xmedia_s32 media_comm_scene_init(xmedia_media_npu_load npu_load, xmedia_scene_capability *scene_capability);
xmedia_s32 media_comm_scene_exit();
xmedia_s32 media_comm_media_init();
xmedia_s32 media_comm_media_exit();
xmedia_s32 media_comm_mem_open(xmedia_void);
xmedia_void media_comm_mem_close(xmedia_void);
xmedia_void media_comm_set_reg(xmedia_u32 addr,xmedia_u32 value);
xmedia_s32 media_comm_get_reg(xmedia_u32 u32Addr);
xmedia_u64 media_comm_get_cur_time();
xmedia_s32 media_comm_vi_bind_vpss(xmedia_s32 vi_pipe, xmedia_s32 vi_chn, xmedia_s32 vpss_pipe, xmedia_s32 vpss_ichn);
xmedia_s32 media_comm_vi_unbind_vpss(xmedia_s32 vi_pipe, xmedia_s32 vi_chn, xmedia_s32 vpss_pipe, xmedia_s32 vpss_ichn);
xmedia_s32 media_comm_sys_vpss_bind_venc(xmedia_s32 vpss_pipe, xmedia_s32 vpss_ochn, xmedia_s32 venc_chn);
xmedia_s32 media_comm_sys_vpss_unbind_venc(xmedia_s32 vpss_pipe, xmedia_s32 vpss_ochn, xmedia_s32 venc_chn);
xmedia_s32 media_comm_sys_get_buffer_size(xmedia_u32 width,xmedia_u32 height, xmedia_video_format video_fmt,
                                           xmedia_video_pixel_format pixel_fmt, xmedia_video_data_width data_width,
                                           xmedia_video_compress_mode compress_mode);
xmedia_s32 media_comm_sys_get_wrap_buffer_size(xmedia_u32 width,xmedia_u32 height, xmedia_video_format video_fmt,
                                           xmedia_video_pixel_format pixel_fmt, xmedia_video_data_width data_width,
                                           xmedia_video_compress_mode compress_mode, xmedia_u32 buf_line);
xmedia_s32 media_comm_isp_init(media_comm_isp_cfg media_isp_cfg);
xmedia_s32 media_comm_isp_exit(xmedia_s32 pipe, media_comm_sensor_num sns_num);
xmedia_s32 media_comm_isp_start(xmedia_s32 pipe, xmedia_bool en_start);
xmedia_s32 media_comm_isp_stop(xmedia_s32 pipe, xmedia_bool en_start);
xmedia_s32 media_comm_vi_start(media_comm_vi_cfg* vi_cfg);
xmedia_s32 media_comm_vi_stop(media_comm_vi_cfg* vi_cfg);
xmedia_s32 media_comm_vpss_start(media_comm_vpss_cfg* vpss_cfg);
xmedia_s32 media_comm_vpss_stop(media_comm_vpss_cfg* vpss_cfg);
xmedia_s32 media_comm_venc_start(xmedia_s32 venc_chn, media_comm_venc_cfg* venc_cfg);
xmedia_s32 media_comm_venc_stop(xmedia_s32 venc_chn);
xmedia_s32 media_comm_venc_get_max_chn_size(xmedia_s32 venc_chn);

xmedia_s32 media_comm_vo_get_default_config(xmedia_s32 screen_type, media_common_vo_cfg *vo_config);
xmedia_s32 media_comm_vo_start(xmedia_vo_dev dev, xmedia_vo_layer layer, xmedia_vo_chn chn[],xmedia_s32 chn_num,
                                    xmedia_bool buf_len_set,media_common_vo_cfg *vo_config);
xmedia_s32 media_comm_vo_stop(xmedia_vo_dev dev, xmedia_vo_layer layer, xmedia_vo_chn chn[], xmedia_s32 chn_num);
xmedia_s32 media_comm_sys_vpss_bind_vo(xmedia_s32 vpss_pipe, xmedia_s32 vpss_ochn, xmedia_vo_layer vo_layer, xmedia_s32 vo_chn);
xmedia_s32 media_comm_sys_vpss_unbind_vo(xmedia_s32 vpss_pipe, xmedia_s32 vpss_ochn, xmedia_vo_layer vo_layer, xmedia_s32 vo_chn);
xmedia_s32 media_comm_scene_auto_enable(bin_module_info *module);
xmedia_s32 media_comm_set_isp_ae_attr(xmedia_s32 isp_pipe);

#endif /*__MEDIA_COMM_H__*/
