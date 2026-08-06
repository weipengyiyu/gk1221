#ifndef __AOV_MEDIA_H__
#define __AOV_MEDIA_H__
#include "media_comm.h"

#define NPU_NORMAL_STATE_CONTINUE_COUNT  30
#define VENC_THRESHOLD_UPDATE   1
//#define AOV_APP_TIMESTAMP 1

typedef struct aov_svp_result{
    xmedia_bool cur_detect_result;
    xmedia_bool mpl_detect_fail;
} aov_svp_result;

typedef struct venc_aov_chn_param {
    xmedia_s32  s32Cnt;
    xmedia_u32  venc_chn[VENC_MAX_CHN_NUM];
    xmedia_s32  chn_max_size[VENC_MAX_CHN_NUM];
    xmedia_s32  chn_threshold_size[VENC_MAX_CHN_NUM];
} venc_aov_chn_param;

typedef struct venc_normal_chn_param {
    xmedia_s32  s32Cnt;
    xmedia_u32  venc_chn[VENC_MAX_CHN_NUM];
} venc_normal_chn_param;

typedef struct aov_stream_thread_param {
    xmedia_bool thread_start;
    venc_aov_chn_param aov_chn_param;
    venc_normal_chn_param normal_chn_param;
} aov_stream_thread_param;

typedef struct aov_media_param {
    xmedia_u32 isp_pipe;
    xmedia_s32 vpss_pipe;
    xmedia_s32 svp_vpss_ochn;
    venc_aov_chn_param aov_chn_param;
    venc_normal_chn_param normal_chn_param;
} aov_media_param;

xmedia_s32 aov_media_npu_init();
xmedia_s32 aov_media_npu_exit();
xmedia_s32 aov_media_venc_thread_create(venc_aov_chn_param* aov_chn_param, venc_normal_chn_param* normal_chn_param);
xmedia_s32 aov_media_venc_thread_destory();
xmedia_s32 aov_media_start(aov_media_param *media_param);
xmedia_s32 aov_media_stop();



#endif   //__AOV_MEDIA_H__