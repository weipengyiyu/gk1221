/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#ifndef __SAMPLE_COMM_MCF_H__
#define __SAMPLE_COMM_MCF_H__

#include "xmedia_type.h"
#include "xmedia_sys.h"
#include "xmedia_vb.h"
#include "xmedia_mcf.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    xmedia_bool enable;
} mcf_ochn_info;

typedef struct {
    xmedia_bool enable;
    xmedia_mcf_pipe_config pipe_config;
    mcf_ochn_info chn_info[MCF_MAX_OCHN_NUM];
} mcf_pipe_info;

typedef struct {
    mcf_pipe_info pipe_info[MCF_MAX_PIPE_NUM];
} sample_mcf_config;

xmedia_void sample_comm_mcf_get_default_cfg(sample_mcf_config *mcf_cfg, xmedia_video_size *in_size,
    sample_comm_video_param *video_param);

xmedia_s32 sample_comm_mcf_start(sample_mcf_config *mcf_cfg);

xmedia_s32 sample_comm_mcf_stop(sample_mcf_config *mcf_cfg);

xmedia_s32 sample_comm_mcf_init();

xmedia_s32 sample_comm_mcf_exit();

#ifdef __cplusplus
}
#endif

#endif
