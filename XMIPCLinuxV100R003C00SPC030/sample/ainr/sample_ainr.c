/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>

#include "sample_comm.h"
#include "sample_comm_sys.h"
#include "sample_comm_vgs.h"
#include "sample_comm_vi.h"
#include "sample_comm_isp.h"
#include "sample_comm_vpss.h"
#include "sample_comm_venc.h"
#include "sample_comm_livestream.h"
#include "sample_comm_vo.h"

typedef struct {
    xmedia_bool is_compress;
    // sensor
    xmedia_s32 sensor_type;
    xmedia_u32 framerate;
    vi_sensor_info sensor_info;

    // isp
    sample_isp_param isp_param;
    xmedia_isp_config isp_config;

    // vi
    xmedia_s32 vi_dev[2]; // 两路
    xmedia_s32 vi_pipe[2]; // 两路
    xmedia_s32 vi_chn[2]; // 两路
    sample_vi_config vi_config;
    sample_comm_video_param video_param;

    // vpss
    xmedia_s32 vpss_pipe[2]; // 两路
    xmedia_s32 vpss_chnl;
    xmedia_s32 vpss_ichn;
    xmedia_s32 vpss_ochn[2];
    xmedia_video_size pic_size;
    sample_vpss_config vpss_config;
    xmedia_video_size vpss_ochn_size[VPSS_MAX_OCHN_NUM];

    // venc
    xmedia_s32 venc_chnl;
    xmedia_s32 venc_chn[4];
    xmedia_s32 venc_chn_cnt;
    sample_venc_config venc_config;

    xmedia_u32 ainr_route_num; // 1或2
} sample_ainr_param;

static xmedia_bool g_ainr_force_exit = XMEDIA_FALSE;

static xmedia_void sample_ainr_usage(xmedia_char *args)
{
    printf("\n"
           "***************************************************************\n"
           "Usage: %s [scene_mode]\n"
           "scene_mode: \n"
           "    0:  单路线性ainr 25fps\n"
           "    1:  单路线性ainr(pipe1压缩) 25fps\n"
           "    2:  双路线性ainr 15fps\n"
           "    3:  双路线性ainr(pipe1压缩) 15fps\n"
           "stream_mode: VENC output \n"
           "e.g: ./sample_vio 0\n"
           "***************************************************************\n"
           "\n",
           args);
    return;
}

xmedia_void sample_ainr_handle_sig(xmedia_s32 signo)
{
    if (SIGINT == signo || SIGTSTP == signo || SIGTERM == signo) {
        g_ainr_force_exit = XMEDIA_TRUE;
    }
}

static xmedia_s32 sample_ainr_other_mod_init(xmedia_void)
{
    xmedia_s32 ret;

    ret = sample_comm_vgs_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_comm_vgs_init failed!\n");
        return ret;
    }

    ret = sample_comm_vi_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_comm_vi_init failed!\n");
        sample_comm_vgs_exit();
        return ret;
    }

    ret = sample_comm_vpss_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_comm_vpss_init failed!\n");
        sample_comm_vgs_exit();
        sample_comm_vi_exit();
        return ret;
    }

    ret = sample_comm_vo_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_comm_vo_init failed!\n");
        sample_comm_vgs_exit();
        sample_comm_vi_exit();
        sample_comm_vpss_exit();
        return ret;
    }

    ret = sample_comm_venc_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_comm_venc_init failed!\n");
        sample_comm_vgs_exit();
        sample_comm_vi_exit();
        sample_comm_vpss_exit();
        sample_comm_vo_exit();
        return ret;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_void sample_ainr_vb_pool_init(sample_ainr_param *ai_param, sample_sys_config *sys_config,
    xmedia_u32 ainr_route_num)
{
    xmedia_vb_base_info vb_base_info = { 0 };
    xmedia_vb_cal_cfg vb_cfg = { 0 };
    xmedia_u32 pool_index = ((ainr_route_num == 1) ? 0 : 5);
    xmedia_s32 i;

    // vicap 输出(npu输入)
    vb_base_info.width = ai_param->sensor_info.width;
    vb_base_info.height = ai_param->sensor_info.height;
    vb_base_info.video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    vb_base_info.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_RAW;
    vb_base_info.bit_width = XMEDIA_VIDEO_DATA_WIDTH_12;
    vb_base_info.align = DEFAULT_ALIGN;
    vb_base_info.cmp_mode = (ai_param->is_compress == XMEDIA_TRUE) ? XMEDIA_VIDEO_COMPRESS_MODE_SLICE :
        XMEDIA_VIDEO_COMPRESS_MODE_NONE;
    vb_base_info.ainr_attr.ainr_en = XMEDIA_TRUE;
    vb_base_info.ainr_attr.ainr_direction = XMEDIA_VB_AINR_DIRECTION_INPUT;
    xmedia_vb_get_buffer_config(&vb_base_info, &vb_cfg);
    sys_config->vb_conf.common_pool[pool_index].block_size = vb_cfg.vb_size;
    sys_config->vb_conf.common_pool[pool_index].block_cnt = 3;
    // npu 输出
    vb_base_info.ainr_attr.ainr_direction = XMEDIA_VB_AINR_DIRECTION_OUTPUT;
    vb_base_info.cmp_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;
    xmedia_vb_get_buffer_config(&vb_base_info, &vb_cfg);
    sys_config->vb_conf.common_pool[pool_index + 1].block_size = vb_cfg.vb_size;
    sys_config->vb_conf.common_pool[pool_index + 1].block_cnt = 2;
    // viproc 输出
    vb_base_info.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    vb_base_info.bit_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    vb_base_info.cmp_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;
    vb_base_info.ainr_attr.ainr_en = XMEDIA_FALSE;
    xmedia_vb_get_buffer_config(&vb_base_info, &vb_cfg);
    sys_config->vb_conf.common_pool[pool_index + 2].block_size = vb_cfg.vb_size;
    sys_config->vb_conf.common_pool[pool_index + 2].block_cnt = 3;
    // vpss 输出
    vb_base_info.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    vb_base_info.bit_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    vb_base_info.cmp_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;
    vb_base_info.ainr_attr.ainr_en = XMEDIA_FALSE;
    xmedia_vb_get_buffer_config(&vb_base_info, &vb_cfg);
    sys_config->vb_conf.common_pool[pool_index + 3].block_size = vb_cfg.vb_size;
    sys_config->vb_conf.common_pool[pool_index + 3].block_cnt = 3;
    vb_base_info.width = 640;
    vb_base_info.height = 480;
    xmedia_vb_get_buffer_config(&vb_base_info, &vb_cfg);
    sys_config->vb_conf.common_pool[pool_index + 4].block_size = vb_cfg.vb_size;
    sys_config->vb_conf.common_pool[pool_index + 4].block_cnt = 3;

    if (ainr_route_num == 2) {
        for (i = 0; i < 8; i++) {
            sys_config->vb_conf.common_pool[i].map_mode = XMEDIA_VB_MAP_MODE_CACHED;
        }
        sys_config->vb_conf.common_pool[5].block_cnt = 20;
    }
}

static xmedia_void sample_ainr_scene_init(sample_sys_config *sys_config, sample_ainr_param *ai_param)
{
    sys_config->scene_cap.need_set_scene = XMEDIA_TRUE;
    sys_config->scene_cap.npu_load = XMEDIA_NPU_LOAD_SUPPER;
    sys_config->scene_cap.scene_capability.vi_chn.width = ai_param->sensor_info.width;
    sys_config->scene_cap.scene_capability.vi_chn.height = ai_param->sensor_info.height;
    if (ai_param->sensor_info.wdr_mode != XMEDIA_VIDEO_WDR_MODE_NONE &&
        ai_param->sensor_info.wdr_mode != XMEDIA_VIDEO_WDR_MODE_BUILT_IN) {
        sys_config->scene_cap.scene_capability.vi_chn.wdr_enable = XMEDIA_TRUE;
    } else {
        sys_config->scene_cap.scene_capability.vi_chn.wdr_enable = XMEDIA_FALSE;
    }

    sys_config->scene_cap.scene_capability.vpu_chn[0].vpu_chn_id = ai_param->venc_chn[0];
    sys_config->scene_cap.scene_capability.vpu_chn[0].capability.framerate = ai_param->framerate;
    sys_config->scene_cap.scene_capability.vpu_chn[0].capability.width = ai_param->sensor_info.width;
    sys_config->scene_cap.scene_capability.vpu_chn[0].capability.height = ai_param->sensor_info.height;
    sys_config->scene_cap.scene_capability.vpu_chn[1].vpu_chn_id = ai_param->venc_chn[1];
    sys_config->scene_cap.scene_capability.vpu_chn[1].capability.framerate = ai_param->framerate;
    sys_config->scene_cap.scene_capability.vpu_chn[1].capability.width = 640;
    sys_config->scene_cap.scene_capability.vpu_chn[1].capability.height = 480;

    if (ai_param->ainr_route_num == 2) {
        sys_config->scene_cap.scene_capability.vpu_chn[2].vpu_chn_id = ai_param->venc_chn[2];
        sys_config->scene_cap.scene_capability.vpu_chn[2].capability.framerate = ai_param->framerate;
        sys_config->scene_cap.scene_capability.vpu_chn[2].capability.width = ai_param->sensor_info.width;
        sys_config->scene_cap.scene_capability.vpu_chn[2].capability.height = ai_param->sensor_info.height;
        sys_config->scene_cap.scene_capability.vpu_chn[3].vpu_chn_id = ai_param->venc_chn[3];
        sys_config->scene_cap.scene_capability.vpu_chn[3].capability.framerate = ai_param->framerate;
        sys_config->scene_cap.scene_capability.vpu_chn[3].capability.width = 640;
        sys_config->scene_cap.scene_capability.vpu_chn[3].capability.height = 480;
    }
}

static xmedia_s32 sample_ainr_sys_prepare(sample_ainr_param *ai_param)
{
    xmedia_s32 ret;
    sample_sys_config sys_config = { 0 };
    xmedia_u32 i;

    // 系统模式，固定全离线
    for (i = 0; i < VI_MAX_PIPE_NUM; i++) {
        sys_config.sys_conf.pipe_mode[i].vicap_viproc_mode = XMEDIA_WORK_MODE_OFFLINE;
        sys_config.sys_conf.pipe_mode[i].viproc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;
        sys_config.sys_conf.pipe_mode[i].gdc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;
    }

    // vb 池子
    sys_config.vb_conf.max_pool_cnt = 30;
    sample_ainr_vb_pool_init(ai_param, &sys_config, 1);
    if (ai_param->ainr_route_num == 2) {
        sample_ainr_vb_pool_init(ai_param, &sys_config, 2);
    }

    sys_config.vb_conf.supplement_config = 1;

    sample_ainr_scene_init(&sys_config, ai_param);

    ret = sample_comm_sys_init(&sys_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_comm_sys_init failed!\n");
        return ret;
    }

    ret = sample_ainr_other_mod_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_ainr_other_mod_init failed!\n");
        sample_comm_sys_exit();
        return ret;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_void sample_ainr_sys_unprepare()
{
    sample_comm_vgs_exit();
    sample_comm_vi_exit();
    sample_comm_vpss_exit();
    sample_comm_vo_exit();
    sample_comm_venc_exit();

    xmedia_scene_exit();
    sample_comm_sys_exit();
}

static xmedia_s32 sample_ainr_isp_prepare(sample_ainr_param *ai_param)
{
    xmedia_s32 ret;

    ret = sample_comm_isp_init(&ai_param->isp_param, &ai_param->vi_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("isp init failed!\n");
        return ret;
    }

    ret = sample_comm_isp_ainr_init(&ai_param->isp_param, &ai_param->vi_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("isp ainr init failed!\n");
        sample_comm_isp_exit(&ai_param->isp_param);
        return ret;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_void sample_ainr_isp_unprepare(sample_ainr_param *ai_param)
{
    sample_comm_isp_ainr_exit(&ai_param->isp_param);
    sample_comm_isp_exit(&ai_param->isp_param);
}

static xmedia_s32 sample_ainr_other_mod_run(sample_ainr_param *ai_param)
{
    xmedia_s32 ret;
    sample_vpss_config *vpss_config = &ai_param->vpss_config;
    xmedia_s32 vpss_pipe;
    xmedia_s32 vpss_chnl;
    xmedia_video_size pic_size = { 0 };
    xmedia_u32 i;
    xmedia_payload_type payload_type[VENC_MAX_CHN_NUM] = { PT_H265, PT_H265, PT_JPEG };
    xmedia_venc_rc_mode rc_mode[VENC_MAX_CHN_NUM] = {VENC_RC_MODE_H265CBR,VENC_RC_MODE_H265CBR};

    pic_size.width = ai_param->sensor_info.width;
    pic_size.height = ai_param->sensor_info.height;

    // vpss config
    for (i = 0; i < ai_param->ainr_route_num; i++) {
        vpss_pipe = ai_param->vpss_pipe[i];
        ret = sample_comm_vpss_get_default_pipe_cfg(&vpss_config->pipe_info[vpss_pipe].pipe_config, pic_size,
            &ai_param->video_param);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("get default pipe cfg failed !\n");
            return ret;
        }

        ai_param->vpss_ochn_size[0].width = ai_param->sensor_info.width;
        ai_param->vpss_ochn_size[0].height = ai_param->sensor_info.height;
        ai_param->vpss_ochn_size[1].width = 640;
        ai_param->vpss_ochn_size[1].height = 480;
        vpss_config->pipe_info[vpss_pipe].pipe_en = XMEDIA_TRUE;
        vpss_config->pipe_info[vpss_pipe].pipe_no = vpss_pipe;

        vpss_chnl = ai_param->vpss_ochn[0];
        vpss_config->pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_en = XMEDIA_TRUE;
        vpss_config->pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_no = ai_param->vpss_ochn[0];
        ret = sample_comm_vpss_get_default_ochn_cfg(&vpss_config->pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_config,
                                                    ai_param->vpss_ochn_size[vpss_chnl], &ai_param->video_param);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("get default pipe cfg failed !\n");
            return ret;
        }

        vpss_chnl = ai_param->vpss_ochn[1];
        vpss_config->pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_en = XMEDIA_TRUE;
        vpss_config->pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_no = ai_param->vpss_ochn[1];
        ret = sample_comm_vpss_get_default_ochn_cfg(&vpss_config->pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_config,
                                                    ai_param->vpss_ochn_size[vpss_chnl], &ai_param->video_param);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("get default pipe cfg failed !\n");
            return ret;
        }
    }

    // vpss start
    ret = sample_comm_vpss_start(vpss_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vpss start failed !\n");
        return ret;
    }

    for (i = 0; i < ai_param->ainr_route_num; i++) {
        ret = sample_comm_sys_vi_bind_vpss(ai_param->vi_pipe[i], ai_param->vi_chn[i], ai_param->vpss_pipe[i],
            ai_param->vpss_ichn);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vi bind vpss failed !\n");
            for (; i > 0; ) {
                i = i - 1;
                sample_comm_sys_vi_unbind_vpss(ai_param->vi_pipe[i], ai_param->vi_chn[i], ai_param->vpss_pipe[i],
                    ai_param->vpss_ichn);
            }
            goto FAIL0;
        }
    }

    // venc init
    app_liveserver_init();
    app_liveserver_start(ai_param->vpss_ochn_size, ai_param->venc_chn_cnt, ai_param->framerate, payload_type);

    for (i = 0; i < ai_param->ainr_route_num; i++) {
        ai_param->venc_chnl = ai_param->venc_chn[i * 2];
        ai_param->venc_config.chn_info[ai_param->venc_chnl].venc_en = XMEDIA_TRUE;
        ai_param->venc_config.chn_info[ai_param->venc_chnl].venc_chn = ai_param->venc_chnl;
        ai_param->venc_config.chn_info[ai_param->venc_chnl].payload_type = payload_type[i];
        ai_param->venc_config.chn_info[ai_param->venc_chnl].rc_mode = rc_mode[i];
        sample_comm_venc_get_default_chn_info(ai_param->vpss_ochn_size[0], ai_param->framerate,
            &ai_param->venc_config.chn_info[ai_param->venc_chnl]);

        ai_param->venc_chnl = ai_param->venc_chn[i * 2 + 1];
        ai_param->venc_config.chn_info[ai_param->venc_chnl].venc_en = XMEDIA_TRUE;
        ai_param->venc_config.chn_info[ai_param->venc_chnl].venc_chn = ai_param->venc_chnl;
        ai_param->venc_config.chn_info[ai_param->venc_chnl].payload_type = payload_type[i];
        ai_param->venc_config.chn_info[ai_param->venc_chnl].rc_mode = rc_mode[i];
        sample_comm_venc_get_default_chn_info(ai_param->vpss_ochn_size[1], ai_param->framerate,
            &ai_param->venc_config.chn_info[ai_param->venc_chnl]);
    }

    ret = sample_comm_venc_start(&ai_param->venc_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("venc start failed !\n");
        goto FAIL1;
    }

    for (i = 0; i < ai_param->ainr_route_num; i++) {
        ret = sample_comm_sys_vpss_bind_venc(ai_param->vpss_pipe[i], ai_param->vpss_ochn[0],
            ai_param->venc_chn[i * 2]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind venc failed !\n");
            for (; i > 0; ) {
                i = i - 1;
                sample_comm_sys_vpss_unbind_venc(ai_param->vpss_pipe[i], ai_param->vpss_ochn[0], ai_param->venc_chn[i * 2]);
                sample_comm_sys_vpss_unbind_venc(ai_param->vpss_pipe[i], ai_param->vpss_ochn[1], ai_param->venc_chn[i * 2 + 1]);
            }
            goto FAIL2;
        }

        ret = sample_comm_sys_vpss_bind_venc(ai_param->vpss_pipe[i], ai_param->vpss_ochn[1],
            ai_param->venc_chn[i * 2 + 1]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind venc failed !\n");
            sample_comm_sys_vpss_unbind_venc(ai_param->vpss_pipe[i], ai_param->vpss_ochn[0], ai_param->venc_chn[i * 2]);
            for (; i > 0; i--) {
                i = i - 1;
                sample_comm_sys_vpss_unbind_venc(ai_param->vpss_pipe[i], ai_param->vpss_ochn[0], ai_param->venc_chn[i * 2]);
                sample_comm_sys_vpss_unbind_venc(ai_param->vpss_pipe[i], ai_param->vpss_ochn[1], ai_param->venc_chn[i * 2 + 1]);
            }
            goto FAIL2;
        }
    }

    ret = sample_comm_venc_start_get_stream(ai_param->venc_chn, ai_param->venc_chn_cnt, XMEDIA_TRUE,
        XMEDIA_FALSE, ".");
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("venc start get stream failed !\n");
        goto FAIL3;
    }

    return XMEDIA_SUCCESS;
FAIL3:
    for (i = 0; i < ai_param->ainr_route_num; i++) {
        sample_comm_sys_vpss_unbind_venc(ai_param->vpss_pipe[i], ai_param->vpss_ochn[0], ai_param->venc_chn[i * 2]);
        sample_comm_sys_vpss_unbind_venc(ai_param->vpss_pipe[i], ai_param->vpss_ochn[1], ai_param->venc_chn[i * 2 + 1]);
    }
FAIL2:
    sample_comm_venc_stop(&ai_param->venc_config);
FAIL1:
    for (i = 0; i < ai_param->ainr_route_num; i++) {
        sample_comm_sys_vi_unbind_vpss(ai_param->vi_pipe[i], ai_param->vi_chn[i], ai_param->vpss_pipe[i],
            ai_param->vpss_ichn);
    }
FAIL0:
    sample_comm_vpss_stop(vpss_config);
    return ret;
}

static xmedia_s32 sample_ainr_process_run(sample_ainr_param *ai_param)
{
    xmedia_s32 ret;
    xmedia_char filename[] = "pq.bin";
    sample_isp_pq_info pq_info = { 0 };

    ret = sample_comm_vi_start(&ai_param->vi_config, &ai_param->video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("start vi failed!\n");
        return ret;
    }

    ret = sample_comm_isp_start(&ai_param->isp_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("start isp failed!\n");
        sample_comm_vi_stop(&ai_param->vi_config);
        return ret;
    }

    ret = sample_ainr_other_mod_run(ai_param);
    if (ret != XMEDIA_SUCCESS) {
        sample_comm_isp_stop(&ai_param->isp_param);
        sample_comm_vi_stop(&ai_param->vi_config);
        return ret;
    }

    pq_info.isp_en = XMEDIA_TRUE;
    pq_info.vpss_en = XMEDIA_TRUE;
    pq_info.mcf_en = XMEDIA_FALSE;
    pq_info.vi_pipe = 1;
    pq_info.vpss_pipe = 1;
    pq_info.mcf_pipe = 0;
    pq_info.mcf_ichn = 0;
    pq_info.bin_file_path = filename;
    ret = sample_comm_isp_load_pq_bin(&pq_info);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("isp load pq bin failed!\n");
    }

    ret = sample_comm_isp_enable_fpn(1);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("isp enable fpn failed!\n");
    }

    return XMEDIA_SUCCESS;
}

static xmedia_void sample_ainr_process_exit(sample_ainr_param *ai_param)
{
    xmedia_u32 i;

    PAUSE(g_ainr_force_exit);
    sample_comm_venc_stop_get_stream();
    app_liveserver_stop();
    app_liveserver_deinit();

    for (i = 0; i < ai_param->ainr_route_num; i++) {
        sample_comm_sys_vpss_unbind_venc(ai_param->vpss_pipe[i], ai_param->vpss_ochn[1], ai_param->venc_chn[i * 2 + 1]);
        sample_comm_sys_vpss_unbind_venc(ai_param->vpss_pipe[i], ai_param->vpss_ochn[0], ai_param->venc_chn[i * 2]);
    }

    sample_comm_venc_stop(&ai_param->venc_config);
    sample_comm_venc_exit();

    for (i = 0; i < ai_param->ainr_route_num; i++) {
        sample_comm_sys_vi_unbind_vpss(ai_param->vi_pipe[i], ai_param->vi_chn[i], ai_param->vpss_pipe[i],
            ai_param->vpss_ichn);
    }
    sample_comm_vpss_stop(&ai_param->vpss_config);
    sample_comm_vpss_exit();
    sample_comm_isp_stop(&ai_param->isp_param);
    sample_comm_vi_stop(&ai_param->vi_config);
    sample_comm_isp_disable_fpn(1);
    sample_comm_isp_ainr_exit(&ai_param->isp_param);
    sample_comm_isp_exit(&ai_param->isp_param);
    sample_comm_vi_exit();
    sample_comm_vgs_exit();
    sample_comm_sys_exit();
}

static xmedia_void sample_ainr_single_linear_init(sample_ainr_param *ai_param, xmedia_u32 index)
{
    xmedia_s32 vi_dev = ai_param->vi_dev[index];
    xmedia_s32 vi_pipe = ai_param->vi_pipe[index];
    xmedia_s32 vi_chn = ai_param->vi_chn[index];

    // 从sensor获取分辨率
    sample_comm_vi_get_sensor_info(ai_param->sensor_type, &ai_param->sensor_info);
    sample_comm_vi_get_framerate_by_sensor(ai_param->sensor_type, &ai_param->framerate);

    ai_param->isp_param.pipe[vi_pipe] = vi_pipe;
    ai_param->isp_param.isp_info[vi_pipe].isp_pipe_en = XMEDIA_TRUE;
    ai_param->isp_param.isp_info[vi_pipe].isp_sensor_en = XMEDIA_TRUE;
    ai_param->isp_param.isp_info[vi_pipe].sensor_type = ai_param->sensor_type;
    ai_param->isp_param.isp_info[vi_pipe].mirror = XMEDIA_FALSE;
    ai_param->isp_param.isp_info[vi_pipe].flip = XMEDIA_FALSE;

    ai_param->isp_config.mode_config.work_mode = XMEDIA_ISP_WORK_MODE_MASTER;
    ai_param->isp_config.mode_config.master_mode.blend_stat_enable = XMEDIA_FALSE;
    ai_param->isp_config.mode_config.master_mode.slave_num = 0;
    ai_param->isp_config.pixel_fmt = ai_param->sensor_info.pixel_format;
    ai_param->isp_config.size.height = ai_param->sensor_info.height;
    ai_param->isp_config.size.width = ai_param->sensor_info.width;
    ai_param->isp_config.wdr_mode = ai_param->sensor_info.wdr_mode;
    memcpy(&(ai_param->isp_param.isp_info[vi_pipe].isp_config), &ai_param->isp_config, sizeof(xmedia_isp_config));

    ai_param->vi_config.dev_info[vi_dev].dev_en = XMEDIA_TRUE;
    ai_param->vi_config.dev_info[vi_dev].dev_no = vi_dev;
    ai_param->vi_config.dev_info[vi_dev].sensor_type = ai_param->sensor_type;

    ai_param->vi_config.pipe_info[vi_pipe].pipe_en = XMEDIA_TRUE;
    ai_param->vi_config.pipe_info[vi_pipe].pipe_no = vi_pipe;
    ai_param->vi_config.pipe_info[vi_pipe].chn_info[vi_chn].chn_en = XMEDIA_TRUE;
    ai_param->vi_config.pipe_info[vi_pipe].chn_info[vi_chn].chn_no = vi_chn;

    ai_param->vi_config.dev_bind_pipe[vi_dev].pipe[0] = vi_pipe;
    ai_param->vi_config.dev_bind_pipe[vi_dev].pipe[1] = -1;

    if (vi_pipe == 1) {
        ai_param->vi_config.pipe_info[vi_pipe].pipe_config.compress_mode =
            (ai_param->is_compress == XMEDIA_TRUE) ? XMEDIA_VIDEO_COMPRESS_MODE_SLICE : XMEDIA_VIDEO_COMPRESS_MODE_NONE;
    } else {
        ai_param->vi_config.pipe_info[vi_pipe].pipe_config.compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;
    }

    ai_param->vi_config.pipe_info[vi_pipe].ainr_en = XMEDIA_TRUE;
    // 如果使用双联sensor模组,自行修改i2c地址并使能dev_i2c_en
    ai_param->vi_config.dev_info[vi_dev].dev_i2c_en = XMEDIA_FALSE;
    if (ai_param->sensor_type == OMNIVISION_OS08A20_MIPI_4M_30FPS_10BIT ||
        ai_param->sensor_type == OMNIVISION_OS08A20_MIPI_8M_30FPS_10BIT) {
        // demo 08a20双联模组的i2c地址。
        ai_param->vi_config.dev_info[vi_dev].dev_i2c_addr = vi_dev == 2 ? 0x6c : 0x20;
    }

    // vpss/venc/vo
    ai_param->video_param.video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    ai_param->video_param.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    ai_param->video_param.data_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    ai_param->video_param.compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;

    ai_param->vpss_chnl = 0;
    ai_param->vpss_ichn = 0;
    ai_param->vpss_ochn[0] = 0;
    ai_param->vpss_ochn[1] = 1;

    ai_param->venc_chnl = 0;
    if (index == 0) {
        ai_param->venc_chn[0] = 0;
        ai_param->venc_chn[1] = 1;
        ai_param->venc_chn_cnt = 2;
    } else {
        ai_param->venc_chn[2] = 2;
        ai_param->venc_chn[3] = 3;
        ai_param->venc_chn_cnt = 4;
    }

    return;
}

static xmedia_void sample_ainr_double_linear_init(sample_ainr_param *ai_param)
{
    sample_ainr_single_linear_init(ai_param, 0);
    sample_ainr_single_linear_init(ai_param, 1);

    return;
}

static xmedia_s32 sample_ainr_single_linear(xmedia_void)
{
    xmedia_s32 ret;
    sample_ainr_param ai_param = {0};

    ai_param.sensor_type = SENSOR0_TYPE;
    ai_param.is_compress = XMEDIA_FALSE;
    ai_param.ainr_route_num = 1;
    ai_param.vi_dev[0] = 2;
    ai_param.vi_pipe[0] = 1;
    ai_param.vi_chn[0] = 0;
    ai_param.vpss_pipe[0] = 1;
    ai_param.isp_config.fps = 25; // 单路25fps
    sample_ainr_single_linear_init(&ai_param, 0);

    ret = sample_ainr_sys_prepare(&ai_param);
    if (ret != XMEDIA_SUCCESS) {
        return ret;
    }

    ret = sample_ainr_isp_prepare(&ai_param);
    if (ret != XMEDIA_SUCCESS) {
        sample_ainr_sys_unprepare();
        return ret;
    }

    ret = sample_ainr_process_run(&ai_param);
    if (ret != XMEDIA_SUCCESS) {
        sample_ainr_isp_unprepare(&ai_param);
        sample_ainr_sys_unprepare();
        return ret;
    }

    sample_ainr_process_exit(&ai_param);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_ainr_single_linear_compress(xmedia_void)
{
    xmedia_s32 ret;
    sample_ainr_param ai_param = {0};

    ai_param.sensor_type = SENSOR0_TYPE;
    ai_param.is_compress = XMEDIA_TRUE;
    ai_param.ainr_route_num = 1;
    ai_param.vi_dev[0] = 2;
    ai_param.vi_pipe[0] = 1;
    ai_param.vi_chn[0] = 0;
    ai_param.vpss_pipe[0] = 1;
    ai_param.isp_config.fps = 25; // 单路25fps
    sample_ainr_single_linear_init(&ai_param, 0);

    ret = sample_ainr_sys_prepare(&ai_param);
    if (ret != XMEDIA_SUCCESS) {
        return ret;
    }

    ret = sample_ainr_isp_prepare(&ai_param);
    if (ret != XMEDIA_SUCCESS) {
        sample_ainr_sys_unprepare();
        return ret;
    }

    ret = sample_ainr_process_run(&ai_param);
    if (ret != XMEDIA_SUCCESS) {
        sample_ainr_isp_unprepare(&ai_param);
        sample_ainr_sys_unprepare();
        return ret;
    }

    sample_ainr_process_exit(&ai_param);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_ainr_double_linear(xmedia_void)
{
    xmedia_s32 ret;
    sample_ainr_param ai_param = {0};

    ai_param.sensor_type = SENSOR0_TYPE;
    ai_param.is_compress = XMEDIA_FALSE;
    ai_param.ainr_route_num = 2;
    ai_param.vi_dev[0] = 2;
    ai_param.vi_pipe[0] = 1;
    ai_param.vi_chn[0] = 0;
    ai_param.vpss_pipe[0] = 1;
    ai_param.vi_dev[1] = 0;
    ai_param.vi_pipe[1] = 0;
    ai_param.vi_chn[1] = 0;
    ai_param.vpss_pipe[1] = 0;
    ai_param.isp_config.fps = 15; // 双路15fps
    sample_ainr_double_linear_init(&ai_param);

    ret = sample_ainr_sys_prepare(&ai_param);
    if (ret != XMEDIA_SUCCESS) {
        return ret;
    }

    ret = sample_ainr_isp_prepare(&ai_param);
    if (ret != XMEDIA_SUCCESS) {
        sample_ainr_sys_unprepare();
        return ret;
    }

    ret = sample_ainr_process_run(&ai_param);
    if (ret != XMEDIA_SUCCESS) {
        sample_ainr_isp_unprepare(&ai_param);
        sample_ainr_sys_unprepare();
        return ret;
    }

    sample_ainr_process_exit(&ai_param);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_ainr_double_linear_compress(xmedia_void)
{
    xmedia_s32 ret;
    sample_ainr_param ai_param = {0};

    ai_param.sensor_type = SENSOR0_TYPE;
    ai_param.is_compress = XMEDIA_TRUE;
    ai_param.ainr_route_num = 2;
    ai_param.vi_dev[0] = 2;
    ai_param.vi_pipe[0] = 1;
    ai_param.vi_chn[0] = 0;
    ai_param.vpss_pipe[0] = 1;
    ai_param.vi_dev[1] = 0;
    ai_param.vi_pipe[1] = 0;
    ai_param.vi_chn[1] = 0;
    ai_param.vpss_pipe[1] = 0;
    ai_param.isp_config.fps = 15; // 双路15fps
    sample_ainr_double_linear_init(&ai_param);

    ret = sample_ainr_sys_prepare(&ai_param);
    if (ret != XMEDIA_SUCCESS) {
        return ret;
    }

    ret = sample_ainr_isp_prepare(&ai_param);
    if (ret != XMEDIA_SUCCESS) {
        sample_ainr_sys_unprepare();
        return ret;
    }

    ret = sample_ainr_process_run(&ai_param);
    if (ret != XMEDIA_SUCCESS) {
        sample_ainr_isp_unprepare(&ai_param);
        sample_ainr_sys_unprepare();
        return ret;
    }

    sample_ainr_process_exit(&ai_param);

    return XMEDIA_SUCCESS;
}

int main(int argc, char **argv)
{
    xmedia_s32 scene_mode = 0;
    xmedia_s32 ret;

    signal(SIGINT, sample_ainr_handle_sig);
    signal(SIGTERM, sample_ainr_handle_sig);

    if (argc == 2) {
        if (!strncmp(argv[1], "-h", 2)) {
            sample_ainr_usage(argv[0]);
            return 0;
        }
    } else {
        sample_ainr_usage(argv[0]);
        return 0;
    }

    scene_mode = atoi(argv[1]);

    switch (scene_mode) {
        case 0:
            ret = sample_ainr_single_linear();
            break;
        case 1:
            ret = sample_ainr_single_linear_compress();
            break;
        case 2:
            ret = sample_ainr_double_linear();
            break;
        case 3:
            ret = sample_ainr_double_linear_compress();
            break;
        default:
            sample_ainr_usage(argv[0]);
            return 0;
    }

    if (ret == XMEDIA_SUCCESS) {
        SAMPLE_PRT("program exit normally!\n");
    } else {
        SAMPLE_PRT("program exit abnormally!\n");
    }

    return 0;
}

