/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#ifndef __SAMPLE_VEHICLE_CROP_H__
#define __SAMPLE_VEHICLE_CROP_H__

#include "sample_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    xmedia_s32 vpss_pipe;
    xmedia_s32 vpss_ochn;
} sample_vehicle_crop_vproc_info;

typedef struct {
    xmedia_bool enable;
    xmedia_video_rect rect;
    sample_vehicle_crop_vproc_info vproc_info;
} sample_vehicle_crop_cfg;

xmedia_s32 sample_vehicle_crop_init(xmedia_void);

xmedia_void sample_vehicle_crop_exit(xmedia_void);

xmedia_s32 sample_vehicle_crop_set_param(sample_vehicle_crop_cfg *crop_cfg);

#ifdef __cplusplus
}
#endif

#endif

