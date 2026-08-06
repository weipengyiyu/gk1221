/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#include <pthread.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <sys/prctl.h>

#include "sample_vehicle_media.h"
#include "sample_vehicle_err_recovery.h"
#include "des_ctr.h"

typedef struct {
    pthread_t pid;
    xmedia_bool is_init;
} sample_ser_param;

static sample_ser_param g_ser_param;

static xmedia_void* sample_media_sys_err_recovery(void *param)
{
    #ifdef XM_SERDES
    xmedia_s32 ret;
    sample_vcl_media_cfg *media_cfg = (sample_vcl_media_cfg *)param;

    prctl(PR_SET_NAME, (xmedia_ulong)(uintptr_t)"sample_avm_err_recovery", 0, 0, 0);

    while (g_ser_param.is_init) {
        if (!des_video_check() && !des_link_status_check()) {
            usleep(200 * 1000);
            continue;
        }

        while (g_ser_param.is_init) {
            ret = s100_d100_init(&media_cfg->serdes_cfg);
            if (ret != XMEDIA_SUCCESS) {
                SAMPLE_PRT("s100_d100_init failed!\n");
                usleep(200 * 1000);
                continue;
            }

            if (!g_ser_param.is_init) {
                break;
            }

            SAMPLE_PRT("media sys stop");
            sample_vcl_media_sys_stop(media_cfg);
            SAMPLE_PRT("media sys restart");
            sample_vcl_media_sys_start(media_cfg);
            break;
        }
    }
    #endif

    return XMEDIA_NULL;
}

xmedia_s32 sample_vcl_err_recovery_init(sample_vcl_media_cfg *media_cfg)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    if (media_cfg == XMEDIA_NULL) {
        SAMPLE_ERR("null pointer!\n");
        return XMEDIA_FAILURE;
    }

    if (media_cfg->link_mode != SERDES_MODE && media_cfg->link_mode != SERDES_PC_MODE) {
        SAMPLE_PRT("only support serdes mode\n");
        return XMEDIA_NULL;
    }

    if (g_ser_param.is_init == XMEDIA_TRUE) {
        SAMPLE_PRT("already init!\n");
        return XMEDIA_SUCCESS;
    }

    g_ser_param.is_init = XMEDIA_TRUE;
    ret = pthread_create(&g_ser_param.pid, NULL, sample_media_sys_err_recovery, (void *)media_cfg);
    
    return ret;
}

xmedia_void sample_vcl_err_recovery_exit(xmedia_void)
{
    if (g_ser_param.is_init == XMEDIA_FALSE) {
        SAMPLE_PRT("not init!\n");
        return;
    }

    g_ser_param.is_init = XMEDIA_FALSE;
    pthread_join(g_ser_param.pid, NULL);

    return;
}


