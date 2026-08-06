/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#ifndef __SAMPLE_VEHICLE_VIEW_H__
#define __SAMPLE_VEHICLE_VIEW_H__

#include "sample_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SAMPLE_VEHICLE_VIEW_NUM (4)

typedef struct {
    xmedia_s32 vpss_pipe;
    xmedia_s32 vpss_ochn;
} sample_vehicle_view_info;

typedef struct {
    xmedia_s32 screen_type;
    xmedia_s32 vo_dev;
    xmedia_u32 view_num;
    xmedia_s32 vo_chn[SAMPLE_VEHICLE_VIEW_NUM];
    xmedia_video_rect view_rect[SAMPLE_VEHICLE_VIEW_NUM];
    sample_vehicle_view_info view_info[SAMPLE_VEHICLE_VIEW_NUM];
} sample_vehicle_view_cfg;

xmedia_s32 sample_vehicle_view_init(xmedia_void);

xmedia_void sample_vehicle_view_exit(xmedia_void);

xmedia_s32 sample_vehicle_view_set_param(sample_vehicle_view_cfg *view_cfg);

#ifdef __cplusplus
}
#endif

#endif

