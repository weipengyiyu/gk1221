/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <time.h>
#include <errno.h>
#include <signal.h>
#include <fcntl.h>
#include <math.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/param.h>
#include <sys/ioctl.h>
#include <sys/prctl.h>

#include "sample_vehicle_view.h"
#include "sample_comm_vo.h"
#include "sample_comm_sys.h"

#include "xmedia_vpss.h"

typedef struct {
    pthread_t thread_id;
    xmedia_bool thread_start_flg;
} sample_vehicle_view_thread_data;

static xmedia_bool g_is_view_inited = XMEDIA_FALSE;

static xmedia_bool g_is_view_update = XMEDIA_FALSE;

static sample_vehicle_view_thread_data g_thread_data;

static sample_vehicle_view_cfg g_view_cfg;

static pthread_mutex_t g_pthread_mutex = PTHREAD_MUTEX_INITIALIZER;

static xmedia_s32 sample_vehicle_view_set_vpss_attr(sample_vehicle_view_cfg *view_cfg)
{
    xmedia_u32 i;
    xmedia_s32 ret;
    xmedia_vpss_ochn_attr mpi_ochn_attr;
    sample_vehicle_view_info *view_info = XMEDIA_NULL;

    /* 虚拟vo不重新配置对应宽高 */
    if ((2 == view_cfg->vo_dev) || (3 == view_cfg->vo_dev)) {
        return XMEDIA_SUCCESS;
    }

    for (i = 0; i < view_cfg->view_num; i++) {
        view_info = &view_cfg->view_info[i];

        ret = xmedia_vpss_get_ochn_attr(view_info->vpss_pipe, view_info->vpss_ochn, &mpi_ochn_attr);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("xmedia_vpss_get_ochn_attr fail,ret:%x\n", ret);
            return XMEDIA_FAILURE;
        }

        mpi_ochn_attr.width  = view_cfg->view_rect[i].width;
        mpi_ochn_attr.height = view_cfg->view_rect[i].height;

        ret = xmedia_vpss_set_ochn_attr(view_info->vpss_pipe, view_info->vpss_ochn, &mpi_ochn_attr);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("xmedia_vpss_set_ochn_attr fail,ret:%x\n", ret);
            return XMEDIA_FAILURE;
        }
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vehicle_view_get_vo_config(sample_vehicle_view_cfg *view_cfg, sample_vo_config *vo_config)
{
    xmedia_u32 i;
    xmedia_u32 freq;
    xmedia_u32 width, height;

    if ((XMEDIA_NULL == view_cfg) || (XMEDIA_NULL == vo_config)) {
        SAMPLE_PRT("view_cfg or vo_config is NULL\n");
        return XMEDIA_FAILURE;
    }

    if (sample_comm_vo_get_dev_config(view_cfg->screen_type, vo_config, &width, &height, &freq) != XMEDIA_SUCCESS) {
        SAMPLE_PRT("can not get dev config information!\n");
        return XMEDIA_FAILURE;
    }

    /* csc info */
    vo_config->dev_csc.color_info.color_gamut = XMEDIA_VIDEO_COLOR_GAMUT_BT709;
    vo_config->dev_csc.color_info.quantify_range = XMEDIA_VIDEO_COLOR_FULL_RANGE;
    vo_config->dev_csc.mode = XMEDIA_VO_DEV_MODE_VIDEO_GRAPHIC;
    vo_config->dev_csc.hue = 50;
    vo_config->dev_csc.luma = 50;
    vo_config->dev_csc.saturation = 50;
    vo_config->dev_csc.contrast = 50;

    /* layer info */
    vo_config->layer_config.img_size.width = width;
    vo_config->layer_config.img_size.height = height;
    vo_config->layer_config.pix_format = XMEDIA_VIDEO_PIXEL_FMT_YUV_SEMIPLANAR_420;
    vo_config->layer_config.bit_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    vo_config->layer_config.disp_buf_len = 0;

    /* vo使用直通模式 */
    if ((0 == view_cfg->vo_dev) || (1 == view_cfg->vo_dev)) {
        vo_config->layer_config.part_mode = XMEDIA_VO_PARTITION_MODE_MULTI;
    } else {
        /* 虚拟vo只支持SINGLE模式 */
        vo_config->layer_config.part_mode = XMEDIA_VO_PARTITION_MODE_SINGLE;
    }

    /* chn info */
    for (i = 0; i < view_cfg->view_num; i++) {
        vo_config->chn_attr[i].zorder = i;
        vo_config->chn_attr[i].out_rect.x = view_cfg->view_rect[i].x;
        vo_config->chn_attr[i].out_rect.y = view_cfg->view_rect[i].y;
        vo_config->chn_attr[i].out_rect.width = view_cfg->view_rect[i].width;
        vo_config->chn_attr[i].out_rect.height = view_cfg->view_rect[i].height;
    }

    /* lowdelay info */
    vo_config->lowdelay_attr.enable = XMEDIA_TRUE;
    vo_config->lowdelay_attr.mode = XMEDIA_VO_LOW_DELAY_NORMAL;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vehicle_view_proc(sample_vehicle_view_cfg *view_cfg)
{
    xmedia_s32 i;
    xmedia_s32 ret;
    sample_vo_config vo_config;
    sample_vehicle_view_info *view_info = XMEDIA_NULL;

    pthread_mutex_lock(&g_pthread_mutex);
    ret = sample_vehicle_view_get_vo_config(view_cfg, &vo_config);
    if (ret != XMEDIA_SUCCESS) {
        pthread_mutex_unlock(&g_pthread_mutex);
        SAMPLE_PRT("get vo default config failed !\n");
        return XMEDIA_FAILURE;
    }

    ret = sample_vehicle_view_set_vpss_attr(view_cfg);
    if (ret != XMEDIA_SUCCESS) {
        pthread_mutex_unlock(&g_pthread_mutex);
        SAMPLE_PRT("set vpss attr failed !\n");
        return XMEDIA_FAILURE;
    }

    ret = sample_comm_vo_start(view_cfg->vo_dev, view_cfg->vo_dev, view_cfg->vo_chn, view_cfg->view_num, XMEDIA_TRUE, &vo_config);
    if (ret != XMEDIA_SUCCESS) {
        pthread_mutex_unlock(&g_pthread_mutex);
        SAMPLE_PRT("vo start failed !\n");
        return XMEDIA_FAILURE;
    }

    for (i = 0; i < view_cfg->view_num; i++) {
        view_info = &view_cfg->view_info[i];

        ret = sample_comm_sys_vpss_bind_vo(view_info->vpss_pipe, view_info->vpss_ochn, view_cfg->vo_dev, view_cfg->vo_chn[i]);
        if (ret != XMEDIA_SUCCESS) {
            pthread_mutex_unlock(&g_pthread_mutex);
            SAMPLE_PRT("vpss bind vo failed !\n");
            return XMEDIA_FAILURE;
        }
    }

    g_is_view_update = XMEDIA_FALSE;
    pthread_mutex_unlock(&g_pthread_mutex);

    return XMEDIA_SUCCESS;
}

static xmedia_void *sample_vehicle_view_proc_thread(xmedia_void *arg)
{
    xmedia_s32 ret;
    xmedia_char thread_name[64] = {0};
    sample_vehicle_view_thread_data *thread_data = (sample_vehicle_view_thread_data *)arg;
    sample_vehicle_view_cfg *view_cfg = &g_view_cfg;

    snprintf(thread_name, sizeof(thread_name) - 1, "vehicle_view_proc");
    prctl(PR_SET_NAME, (xmedia_ulong)(uintptr_t)thread_name, 0, 0, 0);

    while (XMEDIA_TRUE == thread_data->thread_start_flg) {
        if (g_is_view_update) {
            ret = sample_vehicle_view_proc(view_cfg);
            if (ret != XMEDIA_SUCCESS) {
                SAMPLE_PRT("sample_vehicle_view_proc fail,ret:%x\n", ret);
            }
        } else {
            usleep(30 * 1000);
        }
    }

    return XMEDIA_NULL;
}

static xmedia_s32 sample_vehicle_view_init_thread(xmedia_void)
{
    xmedia_s32 ret;

    g_thread_data.thread_id = (pthread_t)-1;
    g_thread_data.thread_start_flg = XMEDIA_TRUE;

    ret = pthread_create(&g_thread_data.thread_id, XMEDIA_NULL, sample_vehicle_view_proc_thread, (xmedia_void *)&g_thread_data);
    if (ret != XMEDIA_SUCCESS) {
        g_thread_data.thread_start_flg = XMEDIA_FALSE;
        SAMPLE_PRT("create proc_data_thread fail,ret:%x\n", ret);
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vehicle_view_deinit_thread(xmedia_void)
{
    g_thread_data.thread_start_flg = XMEDIA_FALSE;

    if ((pthread_t)-1 != g_thread_data.thread_id) {
        (xmedia_void)pthread_join(g_thread_data.thread_id, XMEDIA_NULL);
        g_thread_data.thread_id = (pthread_t)-1;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_vehicle_view_init(xmedia_void)
{
    xmedia_s32 ret;

    if (g_is_view_inited == XMEDIA_TRUE) {
        SAMPLE_PRT("vehicle view has been inited\n");
        return XMEDIA_FAILURE;
    }

    ret = sample_vehicle_view_init_thread();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("create proc_data_thread fail,ret:%x\n", ret);
        return XMEDIA_FAILURE;
    }

    g_is_view_inited = XMEDIA_TRUE;

    return XMEDIA_SUCCESS;
}

xmedia_void sample_vehicle_view_exit(xmedia_void)
{
    if (g_is_view_inited != XMEDIA_TRUE) {
        SAMPLE_PRT("vehicle view don't init\n");
        return;
    }

    g_is_view_inited = XMEDIA_FALSE;

    (xmedia_void)sample_vehicle_view_deinit_thread();

    return;
}

xmedia_s32 sample_vehicle_view_set_param(sample_vehicle_view_cfg *view_cfg)
{
    if (XMEDIA_NULL == view_cfg) {
        SAMPLE_PRT("view_cfg is NULL\n");
        return XMEDIA_FAILURE;
    }
    
    if (g_is_view_inited != XMEDIA_TRUE) {
        SAMPLE_PRT("vehicle view don't init\n");
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(&g_pthread_mutex);
    memcpy(&g_view_cfg, view_cfg, sizeof(sample_vehicle_view_cfg));
    g_is_view_update = XMEDIA_TRUE;
    pthread_mutex_unlock(&g_pthread_mutex);

    return XMEDIA_SUCCESS;
}

