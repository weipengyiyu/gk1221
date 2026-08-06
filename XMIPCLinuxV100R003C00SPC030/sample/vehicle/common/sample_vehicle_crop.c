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

#include "sample_vehicle_crop.h"
#include "sample_comm_vpss.h"

typedef struct {
    pthread_t thread_id;
    xmedia_bool thread_start_flg;
} sample_vehicle_crop_thread_data;

static xmedia_bool g_is_crop_inited = XMEDIA_FALSE;

static xmedia_bool g_is_crop_update = XMEDIA_FALSE;

static sample_vehicle_crop_thread_data g_thread_data;

static sample_vehicle_crop_cfg g_crop_cfg;

static pthread_mutex_t g_pthread_mutex = PTHREAD_MUTEX_INITIALIZER;

static xmedia_s32 sample_vehicle_crop_proc(sample_vehicle_crop_cfg *crop_cfg)
{
    xmedia_s32 ret;
    xmedia_s32 pipe_id;
    xmedia_s32 chn_id;
    xmedia_video_crop_attr crop_info;

    pthread_mutex_lock(&g_pthread_mutex);

    pipe_id = crop_cfg->vproc_info.vpss_pipe;
    chn_id = crop_cfg->vproc_info.vpss_ochn;

    ret = xmedia_vpss_get_ochn_pre_crop(pipe_id, chn_id, &crop_info);
    if (ret != XMEDIA_SUCCESS) {
        pthread_mutex_unlock(&g_pthread_mutex);
        SAMPLE_PRT("xmedia_vpss_get_ochn_pre_crop error\n");
        return XMEDIA_FAILURE;
    }

    crop_info.enable = crop_cfg->enable;
    crop_info.coord_mode = XMEDIA_VIDEO_COORD_MODE_ABS;
    crop_info.rect.x = crop_cfg->rect.x;
    crop_info.rect.y = crop_cfg->rect.y;
    crop_info.rect.width = crop_cfg->rect.width;
    crop_info.rect.height = crop_cfg->rect.height;

    ret = xmedia_vpss_set_ochn_pre_crop(pipe_id, chn_id, &crop_info);
    if (ret != XMEDIA_SUCCESS) {
        pthread_mutex_unlock(&g_pthread_mutex);
        SAMPLE_PRT("xmedia_vpss_set_ochn_pre_crop error\n");
        return XMEDIA_FAILURE;
    }

    g_is_crop_update = XMEDIA_FALSE;
    pthread_mutex_unlock(&g_pthread_mutex);

    return XMEDIA_SUCCESS;
}

static xmedia_void *sample_vehicle_crop_proc_thread(xmedia_void *arg)
{
    xmedia_s32 ret;
    xmedia_char thread_name[64] = {0};
    sample_vehicle_crop_thread_data *thread_data = (sample_vehicle_crop_thread_data *)arg;
    sample_vehicle_crop_cfg *crop_cfg = &g_crop_cfg;

    snprintf(thread_name, sizeof(thread_name) - 1, "vehicle_crop_proc");
    prctl(PR_SET_NAME, (xmedia_ulong)(uintptr_t)thread_name, 0, 0, 0);

    while (XMEDIA_TRUE == thread_data->thread_start_flg) {
        if (g_is_crop_update) {
            ret = sample_vehicle_crop_proc(crop_cfg);
            if (ret != XMEDIA_SUCCESS) {
                SAMPLE_PRT("sample_vehicle_crop_proc fail,ret:%x\n", ret);
            }
        } else {
            usleep(30 * 1000);
        }
    }

    return XMEDIA_NULL;
}

static xmedia_s32 sample_vehicle_crop_init_thread(xmedia_void)
{
    xmedia_s32 ret;

    g_thread_data.thread_id = (pthread_t)-1;
    g_thread_data.thread_start_flg = XMEDIA_TRUE;

    ret = pthread_create(&g_thread_data.thread_id, XMEDIA_NULL, sample_vehicle_crop_proc_thread, (xmedia_void *)&g_thread_data);
    if (ret != XMEDIA_SUCCESS) {
        g_thread_data.thread_start_flg = XMEDIA_FALSE;
        SAMPLE_PRT("create proc_data_thread fail,ret:%x\n", ret);
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vehicle_crop_deinit_thread(xmedia_void)
{
    g_thread_data.thread_start_flg = XMEDIA_FALSE;

    if ((pthread_t)-1 != g_thread_data.thread_id) {
        (xmedia_void)pthread_join(g_thread_data.thread_id, XMEDIA_NULL);
        g_thread_data.thread_id = (pthread_t)-1;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_vehicle_crop_init(xmedia_void)
{
    xmedia_s32 ret;

    if (g_is_crop_inited == XMEDIA_TRUE) {
        SAMPLE_PRT("vehicle crop has been inited\n");
        return XMEDIA_FAILURE;
    }

    ret = sample_vehicle_crop_init_thread();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("create proc_data_thread fail,ret:%x\n", ret);
        return XMEDIA_FAILURE;
    }

    g_is_crop_inited = XMEDIA_TRUE;

    return XMEDIA_SUCCESS;
}

xmedia_void sample_vehicle_crop_exit(xmedia_void)
{
    if (g_is_crop_inited != XMEDIA_TRUE) {
        SAMPLE_PRT("vehicle crop don't init\n");
        return;
    }

    g_is_crop_inited = XMEDIA_FALSE;

    (xmedia_void)sample_vehicle_crop_deinit_thread();

    return;
}

xmedia_s32 sample_vehicle_crop_set_param(sample_vehicle_crop_cfg *crop_cfg)
{
    if (XMEDIA_NULL == crop_cfg) {
        SAMPLE_PRT("crop_cfg is NULL\n");
        return XMEDIA_FAILURE;
    }
    
    if (g_is_crop_inited != XMEDIA_TRUE) {
        SAMPLE_PRT("vehicle crop don't init\n");
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(&g_pthread_mutex);
    memcpy(&g_crop_cfg, crop_cfg, sizeof(sample_vehicle_crop_cfg));
    g_is_crop_update = XMEDIA_TRUE;
    pthread_mutex_unlock(&g_pthread_mutex);

    return XMEDIA_SUCCESS;
}