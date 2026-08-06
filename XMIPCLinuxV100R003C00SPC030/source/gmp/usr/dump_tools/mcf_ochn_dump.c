/*
 * Copyright (c) XMEDIA. All rights reserved.
 */
#include <sys/mman.h>
#include <fcntl.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <errno.h>

#include "xmedia_sys.h"
#include "xmedia_mmz.h"
#include "xmedia_vb.h"
#include "xmedia_mcf.h"

#define VALUE_BETWEEN(x,min,max) (((x) >= (min)) && ((x) <= (max)))

#define MCF_MAX_FRAME_CNT   50

static xmedia_u32 g_mcf_depth_flag = 0;
static volatile sig_atomic_t g_mcf_signal_flag = 0;
static xmedia_u32 g_mcf_continuous_dump = 0;

static xmedia_s32 g_mcf_pipe_id = 0;
static xmedia_s32 g_mcf_ochn_id = 0;
static xmedia_u32 g_mcf_ori_depth = 0;
static xmedia_video_frame_info g_mcf_frame_info;
static xmedia_video_frame_info g_mcf_multi_frame_info[MCF_MAX_FRAME_CNT];

static FILE* g_mcf_fd = XMEDIA_NULL;

static void mcf_dump_8bit_yuv(xmedia_video_frame *video_frame, FILE *fd)
{
    unsigned int w, h;
    char* virt_addr_y;
    char* virt_addr_c;
    char* mem_content;
    unsigned char tmp_buff[8192];
    xmedia_u64 phy_addr;
    xmedia_u32 c_height;
    xmedia_u32 size;
    xmedia_char* page_addr[2];
    xmedia_bool uv_invert;
    xmedia_video_pixel_format pixel_fmt = video_frame->pixel_fmt;

    uv_invert = (pixel_fmt == XMEDIA_VIDEO_PIXEL_FMT_YUV_SEMIPLANAR_420) ? XMEDIA_TRUE : XMEDIA_FALSE;

    if (video_frame->compress_mode != XMEDIA_VIDEO_COMPRESS_MODE_NONE) {
        video_frame->stride.y_stride = video_frame->width;
        video_frame->stride.c_stride = video_frame->width;
    }

    if ((pixel_fmt == XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420) ||
        (pixel_fmt == XMEDIA_VIDEO_PIXEL_FMT_YUV_SEMIPLANAR_420)) {
        size = video_frame->stride.y_stride * video_frame->height * 3 / 2;
        c_height = video_frame->height / 2;
    } else if (pixel_fmt == XMEDIA_VIDEO_PIXEL_FMT_YUV_400) {
        size = video_frame->stride.y_stride * video_frame->height;
        c_height = video_frame->height;
    } else {
        size = video_frame->stride.y_stride * video_frame->height * 3 / 2;
        c_height = video_frame->height / 2;
    }

    phy_addr = video_frame->addr.y_phy_addr;

    page_addr[0] = (xmedia_char*)xmedia_mmz_map(phy_addr, size, XMEDIA_FALSE);
    if (XMEDIA_NULL == page_addr[0]) {
        return;
    }

    virt_addr_y = page_addr[0];
    virt_addr_c = virt_addr_y + (video_frame->stride.y_stride) * (video_frame->height);

    fprintf(stderr, "saving......Y......");
    fflush(stderr);
    for (h = 0; h < video_frame->height; h++) {
        mem_content = virt_addr_y + h * video_frame->stride.y_stride;
        fwrite(mem_content, video_frame->width, 1, fd);
    }

    if (pixel_fmt != XMEDIA_VIDEO_PIXEL_FMT_YUV_400) {
        fflush(fd);
        fprintf(stderr, "U......");
        fflush(stderr);

        for (h = 0; h < c_height; h++) {
            mem_content = virt_addr_c + h * video_frame->stride.c_stride;

            if (!uv_invert) {
                mem_content += 1;
            }

            for (w = 0; w < video_frame->width / 2; w++) {
                tmp_buff[w] = *mem_content;
                mem_content += 2;
            }
            fwrite(tmp_buff, video_frame->width / 2, 1, fd);
        }
        fflush(fd);

        fprintf(stderr, "V......");
        fflush(stderr);
        for (h = 0; h < c_height; h++) {
            mem_content = virt_addr_c + h * video_frame->stride.c_stride;

            if (uv_invert) {
                mem_content += 1;
            }

            for (w = 0; w < video_frame->width / 2; w++) {
                tmp_buff[w] = *mem_content;
                mem_content += 2;
            }
            fwrite(tmp_buff, video_frame->width / 2, 1, fd);
        }
    }
    fflush(fd);

    fprintf(stderr, "done!\n");
    fflush(stderr);

    xmedia_mmz_unmap(page_addr[0]);
    page_addr[0] = XMEDIA_NULL;
}

static xmedia_s32 mcf_restore(xmedia_s32 pipe_id, xmedia_s32 ochn_id)
{
    xmedia_s32 ret = XMEDIA_FAILURE;
    xmedia_u32 i;

    if (g_mcf_continuous_dump == 0) {
        if (g_mcf_frame_info.pool_id != VB_INVALID_POOLID) {
            ret = xmedia_mcf_release_ochn_frame(pipe_id, ochn_id, &g_mcf_frame_info);
            if (ret != XMEDIA_SUCCESS) {
                printf("pipe(%d) ochn(%d) release frame failed!\n", pipe_id, ochn_id);
            }

            g_mcf_frame_info.pool_id = VB_INVALID_POOLID;
        }
    } else {
        for (i = 0; i < MCF_MAX_FRAME_CNT; i++) {
            if (g_mcf_multi_frame_info[i].pool_id != VB_INVALID_POOLID) {
                ret = xmedia_mcf_release_ochn_frame(pipe_id, ochn_id, &g_mcf_multi_frame_info[i]);
                if (ret != XMEDIA_SUCCESS) {
                    printf("pipe(%d) ochn(%d) release frame failed!\n", pipe_id, ochn_id);
                }

                g_mcf_multi_frame_info[i].pool_id = VB_INVALID_POOLID;
            }
        }
    }

    if (g_mcf_fd != XMEDIA_NULL) {
        fclose(g_mcf_fd);
        g_mcf_fd = XMEDIA_NULL;
    }

    if (g_mcf_depth_flag != 0) {
        ret = xmedia_mcf_set_ochn_depth(pipe_id, ochn_id, g_mcf_ori_depth) ;
        if (ret != XMEDIA_SUCCESS) {
            printf("pipe(%d) ochn(%d) set depth failed!\n", pipe_id, ochn_id);
        }

        g_mcf_depth_flag = 0;
    }

    ret = xmedia_mcf_exit();
    if (ret != XMEDIA_SUCCESS) {
        printf("mcf exit failed!\n");
    }

    return XMEDIA_SUCCESS;
}

void mcf_ochn_dump_handle_signal(xmedia_s32 signal)
{
    if (g_mcf_signal_flag != 0) {
        exit(-1);
    }

    if (signal == SIGINT || signal == SIGTERM) {
        g_mcf_signal_flag++;
        mcf_restore(g_mcf_pipe_id, g_mcf_ochn_id);
        g_mcf_signal_flag--;
        printf("\033[0;31mprogram termination abnormally!\033[0;39m\n");
    }

    exit(-1);
}

static xmedia_void mcf_uncontinuous_dump(xmedia_s32 pipe_id, xmedia_s32 ochn_id,
    xmedia_u32 frame_cnt, xmedia_char *yuv_name)
{
    xmedia_s32 ret;
    xmedia_u32 cnt = frame_cnt;
    xmedia_s32 millisec = -1;

    while (cnt--) {
        if (xmedia_mcf_acquire_ochn_frame(pipe_id, ochn_id, &g_mcf_frame_info, millisec) != XMEDIA_SUCCESS) {
            printf("pipe(%d) ochn(%d) get frame failed!\n", pipe_id, ochn_id);
            usleep(1000);
            continue;
        }

        printf("pipe(%d) ochn(%d) save frame %d!\n", pipe_id, ochn_id, cnt);

        mcf_dump_8bit_yuv(&g_mcf_frame_info.frame, g_mcf_fd);

        ret = xmedia_mcf_release_ochn_frame(pipe_id, ochn_id, &g_mcf_frame_info);
        if (ret != XMEDIA_SUCCESS) {
            printf("pipe(%d) ochn(%d) release frame failed!\n", pipe_id, ochn_id);
            return;
        }

        g_mcf_frame_info.pool_id = VB_INVALID_POOLID;
    }

    return;
}

static xmedia_void mcf_continuous_dump(xmedia_s32 pipe_id, xmedia_s32 ochn_id,
    xmedia_u32 frame_cnt, xmedia_char *yuv_name)
{
    xmedia_s32 ret;
    xmedia_u32 cnt = frame_cnt;
    xmedia_s32 millisec = -1;
    xmedia_u32 get_frame_cnt = 0;

    while (cnt--) {
        if (xmedia_mcf_acquire_ochn_frame(pipe_id, ochn_id, &g_mcf_multi_frame_info[get_frame_cnt], millisec) !=
            XMEDIA_SUCCESS) {
            printf("pipe(%d) ochn(%d) get frame failed!\n", pipe_id, ochn_id);
            usleep(1000);
            continue;
        }

        get_frame_cnt++;
        if (get_frame_cnt >= MCF_MAX_FRAME_CNT) {
            printf("pipe(%d) ochn(%d) get frame cnt err!\n", pipe_id, ochn_id);
            return;
        }
    }

    cnt = 0;

    while (cnt < get_frame_cnt) {
        printf("pipe(%d) ochn(%d) save frame %d!\n", pipe_id, ochn_id, (get_frame_cnt - cnt - 1));

        mcf_dump_8bit_yuv(&g_mcf_multi_frame_info[cnt].frame, g_mcf_fd);

        ret = xmedia_mcf_release_ochn_frame(pipe_id, ochn_id, &g_mcf_multi_frame_info[cnt]);
        if (ret != XMEDIA_SUCCESS) {
            printf("pipe(%d) ochn(%d) release frame failed!\n", pipe_id, ochn_id);
            return;
        }

        g_mcf_multi_frame_info[cnt].pool_id = VB_INVALID_POOLID;

        cnt++;
    }

    return;
}

xmedia_void mcf_misc_dump(xmedia_s32 pipe_id, xmedia_s32 ochn_id, xmedia_u32 frame_cnt)
{
    xmedia_s32 ret;
    xmedia_char yuv_name[128];
    xmedia_char pixel_format[10];
    xmedia_char sys_chmod[140];
    xmedia_u32 cnt = frame_cnt;
    xmedia_u32 depth = 2;
    xmedia_s32 millisec = -1;

    ret = xmedia_mcf_init();
    if (ret != XMEDIA_SUCCESS) {
        printf("mcf init failed!\n");
        return;
    }

    ret = xmedia_mcf_get_ochn_depth(pipe_id, ochn_id, &g_mcf_ori_depth);
    if (ret != XMEDIA_SUCCESS) {
        printf("pipe(%d) ochn(%d) get ochn depth failed!\n", pipe_id, ochn_id);
        return;
    }

    ret = xmedia_mcf_set_ochn_depth(pipe_id, ochn_id, depth);
    if (ret != XMEDIA_SUCCESS) {
        printf("pipe(%d) ochn(%d) set ochn depth failed!\n", pipe_id, ochn_id);
        return;
    }

    g_mcf_depth_flag = 1;

    memset(&g_mcf_frame_info, 0, sizeof(xmedia_video_frame_info));
    g_mcf_frame_info.pool_id = VB_INVALID_POOLID;

    if (xmedia_mcf_acquire_ochn_frame(pipe_id, ochn_id, &g_mcf_frame_info, millisec) != XMEDIA_SUCCESS) {
        printf("pipe(%d) ochn(%d) get frame failed!\n", pipe_id, ochn_id);
        goto EXIT;
    }

    switch (g_mcf_frame_info.frame.pixel_fmt) {
        case XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420:
        case XMEDIA_VIDEO_PIXEL_FMT_YUV_SEMIPLANAR_420:
            snprintf(pixel_format, 10, "P420");
            break;

        case XMEDIA_VIDEO_PIXEL_FMT_YUV_400:
            snprintf(pixel_format, 10, "YUV400");
            break;

        default:
            snprintf(pixel_format, 10, "P420");
            break;
    }

    snprintf(yuv_name, 128, "./pipe%d_ochn%d_%dx%d_%s_%d.yuv", pipe_id, ochn_id,
        g_mcf_frame_info.frame.width, g_mcf_frame_info.frame.height, pixel_format, cnt);

    printf("pipe(%d) ochn(%d) dump frame to file: \"%s\"\n", pipe_id, ochn_id, yuv_name);

    fflush(stdout);

    ret = xmedia_mcf_release_ochn_frame(pipe_id, ochn_id, &g_mcf_frame_info);
    if (ret != XMEDIA_SUCCESS) {
        printf("pipe(%d) ochn(%d) release frame failed!\n", pipe_id, ochn_id);
        goto EXIT;
    }

    g_mcf_frame_info.pool_id = VB_INVALID_POOLID;

    g_mcf_fd = fopen(yuv_name, "wb");
    if (g_mcf_fd == XMEDIA_NULL) {
        printf("open file failed:%s!\n", strerror(errno));
        goto EXIT;
    }

    if (g_mcf_continuous_dump == 0) {
        mcf_uncontinuous_dump(pipe_id, ochn_id, frame_cnt, yuv_name);
    } else {
        mcf_continuous_dump(pipe_id, ochn_id, frame_cnt, yuv_name);
    }

    sprintf(sys_chmod, "chmod 666 %s", yuv_name);
    system(sys_chmod);

EXIT:
    mcf_restore(pipe_id, ochn_id);

    return;
}

static void usage(void)
{
    printf(
        "\n"
        "*************************************************\n"
        "Usage: ./mcf_ochn_dump [pipe_id] [ochn_id] [frame_cnt] [mode]\n"
        "1)pipe_id: \n"
        "   mcf pipe id\n"
        "2)ochn_id: \n"
        "   mcf ochn id\n"
        "3)frame_cnt: \n"
        "   the count of frame to be dumped\n"
        "4)mode: \n"
        "   0: uncontinuous dump\n"
        "   1: continuous dump\n"
        "*)Example:\n"
        "   e.g : ./mcf_ochn_dump 0 0 1 0\n"
        "   e.g : ./mcf_ochn_dump 1 0 2 1\n"
        "*************************************************\n"
        "\n");
}

xmedia_s32 main(int argc, char* argv[])
{
    xmedia_u32 frame_cnt;
    xmedia_u32 i;

    printf("\nNOTICE: This tool only can be used for TESTING !!!\n");
    printf("\tTo see more usage, please enter: ./mcf_ochn_dump -h\n\n");

    if (argc > 1) {
        if (!strncmp(argv[1], "-h", 2)) {
            usage();
            exit(XMEDIA_SUCCESS);
        }
    }

    if (argc < 5) {
        usage();
        exit(XMEDIA_SUCCESS);
    }

    g_mcf_pipe_id = atoi(argv[1]);

    if (!VALUE_BETWEEN(g_mcf_pipe_id, 0, MCF_MAX_PIPE_NUM - 1)) {
        printf("mcf pipe id must be [0,%d]!\n\n", MCF_MAX_PIPE_NUM - 1);
        return -1;
    }

    g_mcf_ochn_id = atoi(argv[2]);

    if (!VALUE_BETWEEN(g_mcf_ochn_id, 0, MCF_MAX_OCHN_NUM - 1)) {
        printf("mcf ochn id must be [0,%d]!\n\n", MCF_MAX_OCHN_NUM - 1);
        return -1;
    }

    frame_cnt = atoi(argv[3]);
    if (frame_cnt < 1) {
        printf("frame_cnt can't be small than 1!\n\n");
        return -1;
    }

    g_mcf_continuous_dump = atoi(argv[4]);

    if (!VALUE_BETWEEN(g_mcf_continuous_dump, 0, 1)) {
        printf("mcf dump mode must be [0,1]!\n\n");
        return -1;
    }

    if ((g_mcf_continuous_dump == 1) && (frame_cnt > MCF_MAX_FRAME_CNT)) {
        printf("frame_cnt must be [1,%d] in continuous mode!\n\n", MCF_MAX_FRAME_CNT);
        return -1;
    }

    g_mcf_depth_flag = 0;
    g_mcf_signal_flag = 0;
    g_mcf_ori_depth = 0;
    g_mcf_fd = XMEDIA_NULL;
    g_mcf_frame_info.pool_id = VB_INVALID_POOLID;

    for (i = 0; i < MCF_MAX_FRAME_CNT; i++) {
        g_mcf_multi_frame_info[i].pool_id = VB_INVALID_POOLID;
    }

    signal(SIGINT, mcf_ochn_dump_handle_signal);
    signal(SIGTERM, mcf_ochn_dump_handle_signal);

    mcf_misc_dump(g_mcf_pipe_id, g_mcf_ochn_id, frame_cnt);

    return XMEDIA_SUCCESS;
}
