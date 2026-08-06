/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#ifndef __SAMPLE_VEHICLE_GFBG_H__
#define __SAMPLE_VEHICLE_GFBG_H__

#include "sample_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SAMPLE_VEHICLE_GFBG_FILE_NUM (64)

typedef struct {
    xmedia_video_rect rect;
    xmedia_char filepath[64];
} sample_vehicle_gfbg_file_info;

typedef struct {
    xmedia_u32 file_num;
    sample_vehicle_gfbg_file_info file_info[SAMPLE_VEHICLE_GFBG_FILE_NUM];
} sample_vehicle_gfbg_cfg;

xmedia_s32 sample_vehicle_gfbg_init(xmedia_u32 width, xmedia_u32 height);

xmedia_void sample_vehicle_gfbg_exit(xmedia_void);

xmedia_s32 sample_vehicle_gfbg_set_param(sample_vehicle_gfbg_cfg *gfbg_cfg);

#ifdef __cplusplus
}
#endif

#endif

