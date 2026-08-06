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
#include <sys/mman.h>

#include "sample_vehicle_gfbg.h"
#include "gfbg.h"

#define FBDEV_PATH "/dev/fb0"

typedef struct {
    pthread_t thread_id;
    xmedia_bool thread_start_flg;
} sample_vehicle_gfbg_thread_data;

static struct fb_var_screeninfo g_vinfo;
static struct fb_fix_screeninfo g_finfo;
static struct fb_bitfield g_r32 = {16, 8, 0};
static struct fb_bitfield g_g32 = {8, 8, 0};
static struct fb_bitfield g_b32 = {0, 8, 0};
static struct fb_bitfield g_a32 = {24, 8, 0};
static xmedia_s32 g_screensize = 0;
static xmedia_s32 g_fbfd = -1;
static xmedia_s32 g_flush_count = 0;
static xmedia_char *g_fbp = XMEDIA_NULL;

static xmedia_bool g_is_gfbg_update = XMEDIA_FALSE;

static sample_vehicle_gfbg_thread_data g_thread_data;

static sample_vehicle_gfbg_cfg g_gfbg_cfg;

static pthread_mutex_t g_pthread_mutex = PTHREAD_MUTEX_INITIALIZER;

static xmedia_void *sample_vehicle_gfbg_get_disp_buf1(xmedia_void)
{
    return (xmedia_void *)g_fbp;
}

static xmedia_void *sample_vehicle_gfbg_get_disp_buf2(xmedia_void)
{
    return (xmedia_void *)g_fbp + g_finfo.line_length * g_vinfo.yres;
}

static xmedia_s32 sample_vehicle_gfbg_get_disp_size(xmedia_void)
{
    return (g_finfo.line_length * g_vinfo.yres);
}

static xmedia_s32 sample_vehicle_gfbg_buff_flush(xmedia_void *buff)
{
    if (buff == NULL) {
        return XMEDIA_FAILURE;
    }

    if (buff == sample_vehicle_gfbg_get_disp_buf2()) {
        g_vinfo.yoffset = g_vinfo.yres;
    } else {
        g_vinfo.yoffset = 0;
    }

    if (ioctl(g_fbfd, FBIOPAN_DISPLAY, &g_vinfo) < 0) {
        SAMPLE_PRT("FBIOPAN_DISPLAY failed\n");
        return XMEDIA_FAILURE;
    }

    if (ioctl(g_fbfd, GFBG_GET_VBLANK, XMEDIA_NULL) < 0) {
        SAMPLE_PRT("GFBG_GET_VBLANK_GFBG failed\n");
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vehicle_gfbg_get_bgra8888(const xmedia_char *filename, xmedia_char *buff, xmedia_u32 len)
{
    FILE *file = XMEDIA_NULL;
    xmedia_char *path = XMEDIA_NULL;

    if (filename == XMEDIA_NULL || buff == XMEDIA_NULL) {
        SAMPLE_PRT("null ptr\n");
        return XMEDIA_FAILURE;
    }

    path = realpath(filename, XMEDIA_NULL);
    if (path == XMEDIA_NULL) {
        return XMEDIA_FAILURE;
    }

    file = fopen(path, "rb");
    if (file == XMEDIA_NULL) {
        SAMPLE_PRT("Open file failed:%s!\n", filename);
        free(path);
        return XMEDIA_FAILURE;
    }

    (xmedia_void)fread(buff, 1, len, file);

    fclose(file);
    free(path);
    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vehicle_gfbg_proc(sample_vehicle_gfbg_cfg *gfbg_cfg)
{
    xmedia_s32 ret;
    xmedia_s32 i;
    xmedia_u32 len = 0;
    xmedia_s32 x = 0;
    xmedia_s32 y = 0;
    xmedia_s32 pixel_count = 0;
    xmedia_u32 video_width = g_vinfo.xres;
    xmedia_char *argb_buff = XMEDIA_NULL;
    xmedia_s32 *gfbg_buff = XMEDIA_NULL;
    xmedia_s32 *argb_tmp = XMEDIA_NULL;
    sample_vehicle_gfbg_file_info *file_info = XMEDIA_NULL;

    if (g_flush_count % 2 == 0) {
        gfbg_buff = (xmedia_s32 *)sample_vehicle_gfbg_get_disp_buf1();
    } else {
        gfbg_buff = (xmedia_s32 *)sample_vehicle_gfbg_get_disp_buf2();
    }

    memset(gfbg_buff, 0, sample_vehicle_gfbg_get_disp_size());

    pthread_mutex_lock(&g_pthread_mutex);
    for (i = 0; i < gfbg_cfg->file_num; i++) {
        file_info = &gfbg_cfg->file_info[i];

        pixel_count = file_info->rect.width * file_info->rect.height;
        len = pixel_count * 4;

        argb_buff = malloc(len);
        if (argb_buff == XMEDIA_NULL) {
            pthread_mutex_unlock(&g_pthread_mutex);
            SAMPLE_PRT("malloc error\n");
            return XMEDIA_FAILURE;
        }

        /* 文件是bgra8888的，但是读到内存后为argb8888排布 */
        ret = sample_vehicle_gfbg_get_bgra8888(file_info->filepath, argb_buff, len);
        if (ret != XMEDIA_SUCCESS) {
            free(argb_buff);
            pthread_mutex_unlock(&g_pthread_mutex);
            SAMPLE_PRT("sample_vehicle_gfbg_get_bgra8888 error\n");
            return XMEDIA_FAILURE;
        }

        argb_tmp = (xmedia_s32 *)argb_buff;
        for (y = file_info->rect.y; y < file_info->rect.y + file_info->rect.height ; y++) {
            x = file_info->rect.x + y * video_width;
            memcpy(&gfbg_buff[x], argb_tmp, file_info->rect.width * 4);
            argb_tmp += file_info->rect.width;
        }

        free(argb_buff);
    }

    ret = sample_vehicle_gfbg_buff_flush(gfbg_buff);
    if (ret != XMEDIA_SUCCESS) {
        pthread_mutex_unlock(&g_pthread_mutex);
        SAMPLE_PRT("sample_vehicle_gfbg_buff_flush error\n");
        return ret;
    }

    g_flush_count++;

    g_is_gfbg_update = XMEDIA_FALSE;
    pthread_mutex_unlock(&g_pthread_mutex);

    return XMEDIA_SUCCESS;
}

static xmedia_void *sample_vehicle_gfbg_proc_thread(xmedia_void *arg)
{
    xmedia_s32 ret;
    xmedia_char thread_name[64] = {0};
    sample_vehicle_gfbg_thread_data *thread_data = (sample_vehicle_gfbg_thread_data *)arg;
    sample_vehicle_gfbg_cfg *gfbg_cfg = &g_gfbg_cfg;

    snprintf(thread_name, sizeof(thread_name) - 1, "vehicle_gfbg_proc");
    prctl(PR_SET_NAME, (xmedia_ulong)(uintptr_t)thread_name, 0, 0, 0);

    while (XMEDIA_TRUE == thread_data->thread_start_flg) {
        if (g_is_gfbg_update) {
            ret = sample_vehicle_gfbg_proc(gfbg_cfg);
            if (ret != XMEDIA_SUCCESS) {
                SAMPLE_PRT("sample_vehicle_gfbg_proc fail,ret:%x\n", ret);
            }
        } else {
            usleep(30 * 1000);
        }
    }

    return XMEDIA_NULL;
}

static xmedia_s32 sample_vehicle_gfbg_init_thread(xmedia_void)
{
    xmedia_s32 ret;

    g_thread_data.thread_id = (pthread_t)-1;
    g_thread_data.thread_start_flg = XMEDIA_TRUE;

    ret = pthread_create(&g_thread_data.thread_id, XMEDIA_NULL, sample_vehicle_gfbg_proc_thread, (xmedia_void *)&g_thread_data);
    if (ret != XMEDIA_SUCCESS) {
        g_thread_data.thread_start_flg = XMEDIA_FALSE;
        SAMPLE_PRT("create proc_data_thread fail,ret:%x\n", ret);
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vehicle_gfbg_deinit_thread(xmedia_void)
{
    g_thread_data.thread_start_flg = XMEDIA_FALSE;

    if ((pthread_t)-1 != g_thread_data.thread_id) {
        (xmedia_void)pthread_join(g_thread_data.thread_id, XMEDIA_NULL);
        g_thread_data.thread_id = (pthread_t)-1;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_vehicle_gfbg_init(xmedia_u32 width, xmedia_u32 height)
{
    xmedia_s32 ret;
    xmedia_bool state = XMEDIA_TRUE;
    gfbg_drv_alpha alpha = {0};

    if (g_fbfd != -1) {
        SAMPLE_PRT("vehicle gfbg has been inited\n");
        return XMEDIA_FAILURE;
    }

    g_fbfd = open(FBDEV_PATH, O_RDWR);
    if (g_fbfd == -1) {
        SAMPLE_PRT("cannot open framebuffer device\n");
        return XMEDIA_FAILURE;
    }

    if (ioctl(g_fbfd, GFBG_GET_ALPHA, &alpha) < 0) {
        SAMPLE_PRT("GFBG_PUT_ALPHA failed !\n");
        goto err;
    }

    alpha.global_alpha = XMEDIA_TRUE;
    alpha.global_alpha_value = 255;

    if (ioctl(g_fbfd, GFBG_PUT_ALPHA, &alpha) == -1) {
        SAMPLE_PRT("GFBG_PUT_ALPHA failed\n");
        goto err;
    }

    if (ioctl(g_fbfd, FBIOGET_VSCREENINFO, &g_vinfo) == -1) {
        SAMPLE_PRT("FBIOGET_VSCREENINFO failed\n");
        goto err;
    }

    g_vinfo.xres_virtual = width;
    g_vinfo.yres_virtual = height * 2;
    g_vinfo.xres = width;
    g_vinfo.yres = height;
    g_vinfo.activate = FB_ACTIVATE_NOW | FB_ACTIVATE_FORCE;
    g_vinfo.bits_per_pixel = 32;
    g_vinfo.xoffset = 0;
    g_vinfo.yoffset = 0;
    g_vinfo.red = g_r32;
    g_vinfo.green = g_g32;
    g_vinfo.blue = g_b32;
    g_vinfo.transp = g_a32;

    if (ioctl(g_fbfd, FBIOPUT_VSCREENINFO, &g_vinfo) < 0) {
        SAMPLE_PRT("FBIOPUT_VSCREENINFO failed\n");
        goto err;
    }

    if (ioctl(g_fbfd, GFBG_PUT_SHOW, &state) < 0) {
        SAMPLE_PRT("FBIOPUT_SHOW_GFBG failed\n");
        goto err;
    }

    if (ioctl(g_fbfd, FBIOGET_FSCREENINFO, &g_finfo) == -1) {
        SAMPLE_PRT("FBIOGET_FSCREENINFO failed\n");
        goto err;
    }

    SAMPLE_PRT("%dx%d, %dbpp\n", g_vinfo.xres, g_vinfo.yres, g_vinfo.bits_per_pixel);

    g_screensize = g_finfo.smem_len;

    if (g_screensize < g_finfo.line_length * g_vinfo.yres * 2) {
        SAMPLE_PRT("invaild framebuffer size!!! g_finfo.smem_len(%d) < g_finfo.line_length * g_vinfo.yres * 2 (%d)\n",
                     g_finfo.smem_len, g_finfo.line_length * g_vinfo.yres * 2);
        goto err;
    }

    g_fbp = (xmedia_char *)mmap(XMEDIA_NULL, g_screensize, PROT_READ | PROT_WRITE, MAP_SHARED, g_fbfd, 0);
    if (g_fbp == XMEDIA_NULL) {
        SAMPLE_PRT("failed to map framebuffer device to memory\n");
        goto err;
    }

    memset(g_fbp, 0, g_screensize);

    ret = sample_vehicle_gfbg_init_thread();
    if (ret != XMEDIA_SUCCESS) {
        (xmedia_void)munmap(g_fbp, g_screensize);
        SAMPLE_PRT("create proc_data_thread fail,ret:%x\n", ret);
        goto err;
    }

    return XMEDIA_SUCCESS;

err:
    close(g_fbfd);
    g_fbfd = -1;
    return XMEDIA_FAILURE;
}

xmedia_void sample_vehicle_gfbg_exit(xmedia_void)
{
    if (g_fbfd == -1) {
        SAMPLE_PRT("vehicle gfbg don't init\n");
        return;
    }

    (xmedia_void)sample_vehicle_gfbg_deinit_thread();

    if (g_fbp) {
        (xmedia_void)munmap(g_fbp, g_screensize);
        g_fbp = XMEDIA_NULL;
    }

    close(g_fbfd);
    g_fbfd = -1;

    g_flush_count = 0;

    return;
}

xmedia_s32 sample_vehicle_gfbg_set_param(sample_vehicle_gfbg_cfg *gfbg_cfg)
{
    if (XMEDIA_NULL == gfbg_cfg) {
        SAMPLE_PRT("gfbg_cfg is NULL\n");
        return XMEDIA_FAILURE;
    }
    
    if (g_fbfd == -1) {
        SAMPLE_PRT("vehicle gfbg don't init\n");
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(&g_pthread_mutex);
    memcpy(&g_gfbg_cfg, gfbg_cfg, sizeof(sample_vehicle_gfbg_cfg));
    g_is_gfbg_update = XMEDIA_TRUE;
    pthread_mutex_unlock(&g_pthread_mutex);

    return XMEDIA_SUCCESS;
}