/*
  Copyright (c), 2001-2022, Shenshu Tech. Co., Ltd.
 */

#ifndef __IPCAMERA_COMM_VENC_H__
#define __IPCAMERA_COMM_VENC_H__

#include "sample_comm.h"

#ifdef __cplusplus
extern "C" {
#endif /* end of #ifdef __cplusplus */

typedef void (*RegisterVencStreamFunc)(void *pStreamInfo);
int ipcamera_comm_register_vencStream_callback(int nChannel, RegisterVencStreamFunc funcCallback);
void* ipcamera_comm_get_vencStream_callback(int nChannel);

typedef void (*RegisterAVStreamRecordFunc)(int contentType, void *pStreamInfo);
int ipcamera_comm_register_avStreamRecord_callback(int nChannel, RegisterAVStreamRecordFunc funcCallback);
void* ipcamera_comm_get_avStreamRecord_callback(int nChannel);

td_s32 ipcamera_comm_venc_mem_config(td_void);
td_s32 ipcamera_comm_venc_create(ot_venc_chn venc_chn, sample_comm_venc_chn_param *chn_param);
td_s32 ipcamera_comm_venc_start(ot_venc_chn venc_chn, sample_comm_venc_chn_param *chn_param);
td_s32 ipcamera_comm_venc_stop(ot_venc_chn venc_chn);
td_s32 ipcamera_comm_venc_snap_start(ot_venc_chn venc_chn, ot_size *size, td_bool support_dcf);
td_s32 ipcamera_comm_venc_photo_start(ot_venc_chn venc_chn, ot_size *size, td_bool support_dcf);
td_s32 ipcamera_comm_venc_snap_process(ot_venc_chn venc_chn, td_u32 snap_cnt, td_bool save_jpg, td_bool save_thm);
td_s32 ipcamera_comm_venc_save_jpeg(ot_venc_chn venc_chn, td_u32 snap_cnt);
td_s32 ipcamera_comm_venc_snap_stop(ot_venc_chn venc_chn);
td_s32 ipcamera_comm_venc_start_get_stream(ot_venc_chn ve_chn[], td_s32 cnt);
td_s32 ipcamera_comm_venc_stop_get_stream(td_s32 chn_num);
td_s32 ipcamera_comm_venc_start_get_stream_svc_t(td_s32 cnt);
td_s32 ipcamera_comm_venc_get_gop_attr(ot_venc_gop_mode gop_mode, ot_venc_gop_attr *gop_attr);
td_s32 ipcamera_comm_venc_qpmap_send_frame(ot_vpss_grp vpss_grp, ot_vpss_chn vpss_chn[],
                                         ot_venc_chn venc_chn[], td_s32 cnt, ot_size size[]);
td_s32 ipcamera_comm_venc_stop_send_qpmap_frame(td_void);
td_s32 ipcamera_comm_venc_rateauto_start(ot_venc_chn ve_chn[], td_s32 cnt, ot_vpss_grp vpss_grp, ot_vpss_chn vpss_chn[]);
td_s32 ipcamera_comm_venc_stop_rateauto(ot_venc_chn ve_chn[], td_s32 cnt);

td_s32 ipcamera_comm_venc_send_roimap_frame(ot_vpss_grp vpss_grp, sample_venc_roimap_chn_info roimap_chn_info,
    ot_size size[], ot_venc_jpeg_roi_attr roi_attr[]);
td_s32 ipcamera_comm_venc_stop_send_roimap_frame(td_void);
td_s32 ipcamera_comm_venc_save_stream(FILE *fd, ot_venc_stream *stream);



typedef struct {
    int venc_out_fps;
    int venc_width;
    int venc_height;

    int sd_free_size;
    int sd_is_full;
    int sd_is_mount;
} sd_venc_Config;

extern sd_venc_Config g_sd_venc_Config;  // 

#ifdef __cplusplus
}
#endif /* end of #ifdef __cplusplus */

#endif /* end of #ifndef __SAMPLE_COMMON_H__ */

