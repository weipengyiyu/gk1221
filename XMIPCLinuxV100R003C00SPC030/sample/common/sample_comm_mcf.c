/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include "math_fun.h"
#include "xmedia_debug.h"
#include "sample_comm.h"
#include "sample_comm_mcf.h"

static xmedia_void sample_comm_mcf_get_default_pipe_cfg(xmedia_mcf_pipe_config *pipe_config, xmedia_video_size *in_size,
    sample_comm_video_param *video_param)
{
    memset(pipe_config, 0, sizeof(xmedia_mcf_pipe_config));

    pipe_config->work_mode = XMEDIA_MCF_WORK_MODE_FUSION;
    pipe_config->sync_en = XMEDIA_TRUE;
    pipe_config->frm_rate_ctrl.src_frm_rate = -1;
    pipe_config->frm_rate_ctrl.dst_frm_rate = -1;

    pipe_config->color_chn_cfg.ichn = 0;
    pipe_config->color_chn_cfg.width = in_size[0].width;
    pipe_config->color_chn_cfg.height = in_size[0].height;
    pipe_config->color_chn_cfg.pixel_format = video_param->pixel_fmt;
    pipe_config->color_chn_cfg.nr_attr.nr_en = XMEDIA_TRUE;
    pipe_config->color_chn_cfg.nr_attr.cmp_mode = XMEDIA_VIDEO_COMPRESS_MODE_LINE;
    pipe_config->color_chn_cfg.vb_num = 2;

    pipe_config->mono_chn_cfg.ichn = 1;
    pipe_config->mono_chn_cfg.width = in_size[1].width;
    pipe_config->mono_chn_cfg.height = in_size[1].height;
    pipe_config->mono_chn_cfg.pixel_format = video_param->pixel_fmt;
    pipe_config->mono_chn_cfg.nr_attr.nr_en = XMEDIA_TRUE;
    pipe_config->mono_chn_cfg.nr_attr.cmp_mode = XMEDIA_VIDEO_COMPRESS_MODE_LINE;
    pipe_config->mono_chn_cfg.vb_num = 2;

    return;
}

xmedia_void sample_comm_mcf_get_default_cfg(sample_mcf_config *mcf_cfg, xmedia_video_size *in_size,
    sample_comm_video_param *video_param)
{
    xmedia_s32 pipe_id;
    xmedia_s32 ochn_id;

    for (pipe_id = 0; pipe_id < MCF_MAX_PIPE_NUM; pipe_id++) {
        mcf_cfg->pipe_info[pipe_id].enable = (pipe_id == 0) ? XMEDIA_TRUE : XMEDIA_FALSE;

        for (ochn_id = 0; ochn_id < MCF_MAX_OCHN_NUM; ochn_id++) {
            mcf_cfg->pipe_info[pipe_id].chn_info[ochn_id].enable = XMEDIA_TRUE;
        }

        sample_comm_mcf_get_default_pipe_cfg(&mcf_cfg->pipe_info[pipe_id].pipe_config, in_size, video_param);
    }

    return;
}

xmedia_s32 sample_comm_mcf_start(sample_mcf_config *mcf_cfg)
{
    xmedia_s32 pipe_id;
    xmedia_s32 ochn_id;

    for (pipe_id = 0; pipe_id < MCF_MAX_PIPE_NUM; pipe_id++) {
        if(mcf_cfg->pipe_info[pipe_id].enable == XMEDIA_FALSE) {
            continue;
        }

        CHECK_RET(xmedia_mcf_create_pipe(pipe_id, &mcf_cfg->pipe_info[pipe_id].pipe_config), "create mcf pipe");

        for (ochn_id = 0; ochn_id < MCF_MAX_OCHN_NUM; ochn_id++) {
            if (mcf_cfg->pipe_info[pipe_id].chn_info[ochn_id].enable == XMEDIA_FALSE) {
                continue;
            }

            CHECK_RET(xmedia_mcf_enable_ochn(pipe_id, ochn_id), "enable mcf output channel");
        }

        CHECK_RET(xmedia_mcf_start_pipe(pipe_id), "start mcf pipe");
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_mcf_stop(sample_mcf_config *mcf_cfg)
{
    xmedia_s32 pipe_id;
    xmedia_s32 ochn_id;

    for (pipe_id = 0; pipe_id < MCF_MAX_PIPE_NUM; pipe_id++) {
        if (mcf_cfg->pipe_info[pipe_id].enable == XMEDIA_FALSE) {
            continue;
        }

        CHECK_RET(xmedia_mcf_stop_pipe(pipe_id), "stop mcf pipe");

        for (ochn_id = 0; ochn_id < MCF_MAX_OCHN_NUM; ochn_id++) {
            if (mcf_cfg->pipe_info[pipe_id].chn_info[ochn_id].enable == XMEDIA_FALSE) {
                continue;
            }

            CHECK_RET(xmedia_mcf_disable_ochn(pipe_id, ochn_id), "disable mcf output channel");
        }

        CHECK_RET(xmedia_mcf_destroy_pipe(pipe_id), "destroy mcf pipe");
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_mcf_init(xmedia_void)
{
    return xmedia_mcf_init();
}

xmedia_s32 sample_comm_mcf_exit(xmedia_void)
{
    return xmedia_mcf_exit();
}
