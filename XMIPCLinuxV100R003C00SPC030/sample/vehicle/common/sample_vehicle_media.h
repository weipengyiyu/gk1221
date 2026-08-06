/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#ifndef __SAMPLE_VEHICLE_MEDIA_H__
#define __SAMPLE_VEHICLE_MEDIA_H__

#include "sample_comm.h"
#include "sample_comm_sys.h"
#include "sample_comm_vi.h"
#include "sample_comm_vpss.h"
#include "sample_comm_mcf.h"
#include "sample_comm_vo.h"
#include "sample_comm_isp.h"
#include "sample_comm_vgs.h"
#include "sample_comm_venc.h"
#include "sample_comm_region.h"
#include "sample_comm_vdec.h"
#include "sample_vehicle_serdes.h"
#ifdef __cplusplus
extern "C" {
#endif

#define VCL_SENSOR_MAX_NUM 4

typedef xmedia_s32 (*sample_vcl_set_vo_callback)(sample_vo_config *vo_config);

typedef enum {
    WORK_MODE_OFFLINE_OFFLINE = 0,
    WORK_MODE_OFFLINE_ONLINE,
    WORK_MODE_ONLINE_OFFLINE,
    WORK_MODE_ONLINE_ONLINE,
    WORK_MODE_MAX,
} sample_vcl_work_mode;

typedef enum {
    SENSOR_MODE = 0,
    SERDES_MODE,
    SERDES_PC_MODE
} sample_vcl_link_mode;

typedef struct {
    xmedia_bool bind_cfg_en;
    xmedia_chn_info src_chn;
    xmedia_chn_info dst_chn;
} sample_vcl_bind_cfg;

typedef struct {
    xmedia_bool sensor_en;
    xmedia_s32 sensor_type;
} sample_vcl_sensor_cfg;

typedef struct {
    sample_vi_config vi_config;
    sample_comm_video_param video_param;
} sample_vcl_vi_cfg;

typedef struct {
    sample_isp_param isp_param;
} sample_vcl_isp_cfg;

typedef struct {
    xmedia_s32 vpss_ichn;
    xmedia_video_size pic_size;
    xmedia_video_size vpss_ochn_size[VPSS_MAX_OCHN_NUM];
} sample_vcl_vpss_supplement_cfg;

typedef struct {
    sample_vpss_config vpss_main_cfg;
    sample_vcl_vpss_supplement_cfg vpss_sup_cfg[VPSS_MAX_PIPE_NUM];
    sample_vcl_bind_cfg vpss_bind_cfg[VPSS_MAX_PIPE_NUM];
} sample_vcl_vpss_cfg;

typedef struct {
    xmedia_s32 vo_chn_num;
    xmedia_vo_chn vo_chn[VO_MAX_CHN_NUM];
    sample_vcl_bind_cfg vo_bind_cfg[VO_MAX_CHN_NUM];
} sample_vcl_vo_chn_cfg;

typedef struct {
    xmedia_bool vo_en;
    xmedia_s32 vo_dev;
    xmedia_s32 vo_layer;
    xmedia_u32 framerate;
    sample_vcl_vo_chn_cfg vo_chn_cfg;
    sample_vo_config_input vo_input;
    sample_vo_config vo_config;
    sample_vcl_set_vo_callback callback;
} sample_vcl_vo_dev_cfg;

typedef struct {
    xmedia_bool rec_enable;
    xmedia_u32 rec_duration; // 单位s
} sample_vcl_record_cfg;

typedef struct {
    xmedia_bool live_enable;
    xmedia_s32 save_stream;
    xmedia_bool save_jpeg;
    xmedia_char save_path[VENC_FILE_PATH_SIZE];
    xmedia_bool private_udp_enable;
    sample_vcl_record_cfg record_cfg;
} sample_vcl_venc_stream_cfg;

typedef struct {
    xmedia_u32 framerate;
    sample_venc_config venc_config;
    xmedia_video_size venc_size[VENC_MAX_CHN_NUM];
    sample_vcl_bind_cfg venc_bind_cfg[VENC_MAX_CHN_NUM];
    xmedia_bool jpeg_cap_lowdelay;
    sample_vcl_venc_stream_cfg stream_cfg;
} sample_vcl_venc_cfg;

typedef struct {
    xmedia_u32 vdec_chn_num;
    xmedia_bool compress_en;
    xmedia_s32 dec_width;
    xmedia_s32 dec_height;
    xmedia_payload_type vdec_type;
    xmedia_vdec_send_mode send_mode;
} sample_vcl_vdec_cfg;

typedef struct {
    sample_vcl_link_mode link_mode;
    sample_vcl_work_mode work_mode;
    sample_vcl_sensor_cfg sensor_cfg[VCL_SENSOR_MAX_NUM];
    sample_vcl_isp_cfg isp_cfg;
    sample_vcl_vi_cfg vi_cfg;
    sample_vcl_vpss_cfg vpss_cfg;
    sample_vcl_vo_dev_cfg vo_dev_cfg[VO_MAX_DEV_NUM];
    sample_vcl_venc_cfg venc_cfg;
    sample_vcl_serdes_cfg serdes_cfg;
    sample_vcl_vdec_cfg vdec_cfg;
} sample_vcl_media_cfg;

xmedia_s32 sample_vcl_media_sys_init(xmedia_s32 sensor_num, vi_sensor_info *sensor_info, sample_vcl_media_cfg *media_cfg);

xmedia_void sample_vcl_media_sys_exit(sample_vcl_media_cfg *media_cfg);

xmedia_s32 sample_vcl_media_sys_start(sample_vcl_media_cfg *media_cfg);

xmedia_void sample_vcl_media_sys_stop(sample_vcl_media_cfg *media_cfg);

xmedia_s32 sample_vcl_media_playback_start(sample_vcl_media_cfg *media_cfg);

xmedia_void sample_vcl_media_playback_stop(sample_vcl_media_cfg *media_cfg);

xmedia_s32 sample_vcl_media_venc_capture_jpeg(xmedia_s32 venc_chn, xmedia_s32 snap_cnt, xmedia_bool save_jpeg, xmedia_bool save_thumbnail, xmedia_char *save_path);

xmedia_s32 sample_vcl_media_sys_memopen(xmedia_void);

xmedia_void sample_vcl_media_sys_memclose(xmedia_void);

xmedia_s32 sample_vcl_media_sys_set_reg(xmedia_u32 addr, xmedia_u32 value);

xmedia_s32 sample_vcl_media_sys_get_reg(xmedia_u32 addr, xmedia_u32 *value);

#ifdef __cplusplus
}
#endif

#endif

