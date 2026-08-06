/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <fcntl.h>
#include <errno.h>
#include <unistd.h>
#include <signal.h>

#include <sys/ioctl.h>
#include <sys/mman.h>
#include "sample_comm.h"
#include "sample_comm_sys.h"
#include "sample_comm_vi.h"
#include "sample_comm_vpss.h"
#include "sample_comm_mcf.h"
#include "sample_comm_vo.h"
#include "sample_comm_isp.h"
#include "sample_comm_vgs.h"
#include "sample_comm_venc.h"
#include "sample_comm_region.h"

#include "sample_vehicle_serdes.h"
#include "sample_vehicle_gfbg.h"
#include "sample_vehicle_crop.h"
#include "sample_vehicle_view.h"
#include "sample_vehicle_media.h"
#include "sample_vehicle_backlight.h"
#include "sample_vehicle_err_recovery.h"
#include "sample_vehicle_gui.h"

#define ONE_CHN_0 0x01
#define ONE_CHN_1 0x12
#define ONE_CHN_2 0x24
#define ONE_CHN_3 0x38
#define FOUR_CHN_0_3 0xF
#define TWO_CHN_0_1 0x3
#define SOC_I2C1 0x1
#define SOC_I2C5 0x5

// 4 sensors
#define ONE_SCREEN (1 << 0)
#define TWO_SCREENS (1 << 1)
#define ONE_SCREEN_AND_ECNCODING (1 << 2)
#define TWO_SCREENS_AND_ECNCODING \
    (ONE_SCREEN | TWO_SCREENS | ONE_SCREEN_AND_ECNCODING)

// 2 sensors
#define ONE_SCREEN_TWO_GRID (1 << 0)
#define TWO_SCREENS_ONE_GRID (1 << 1)

static xmedia_s32 g_ldc_en = XMEDIA_FALSE;

typedef struct {
    xmedia_s32 vpss_pipe;
    xmedia_s32 vpss_ochn;
    xmedia_u32 vpss_pipe_w;
    xmedia_u32 vpss_pipe_h;
    xmedia_video_rect view_rect;
} sample_avm_vo_chn_bind_info;

typedef struct {
    xmedia_video_size screen_size;
    xmedia_s32 vo_chn_num;
    sample_avm_vo_chn_bind_info vo_chn_bind_info[VO_MAX_CHN_NUM];
} sample_avm_vo_dev_bind_info;

typedef struct {
    xmedia_s32 vo_dev_num;
    sample_avm_vo_dev_bind_info vo_dev_bind_info[VO_MAX_DEV_NUM];
} sample_avm_vo_info;

static sample_comm_sensor_type sample_media_sensor_type[MAX_SENSOR_NUM] = { SENSOR0_TYPE, SENSOR1_TYPE, SENSOR2_TYPE,
                                                                          SENSOR3_TYPE, SENSOR4_TYPE };
static sample_comm_screen_type sample_media_screen_type[3] = { SCREEN0_TYPE, SCREEN1_TYPE, SCREEN2_TYPE };

static xmedia_bool g_force_exit = XMEDIA_FALSE;

static sample_avm_vo_info g_vo_info;

static xmedia_s32 g_ui_exit_flag = 0;

xmedia_void sample_avm_usage(xmedia_char *args)
{
    SAMPLE_PRT("\n"
           "***************************************************************\n"
           "Usage: %s work_mode link_mode\n"
           "work_mode: \n"
           "    0: one_mipi_one_grid \n"
           "    1: one_mipi_two_grid \n"
           "    2: two_mipi_two_grid \n"
           "    3: two_mipi_four_grid \n"
           "    4: venc_slice_lowdelay \n"
           "    5: playback \n"
           "link_mode: \n"
           "    0: usr sensor \n"
           "    1: usr serdes, master mode \n"
           "    2: usr serdes, pc set serdes \n"
           "    filepath: playback file \n"
           "demo_mode: \n"
           "    any value: enable ldc \n"
           "e.g: ./sample_avm 0 0 || ./sample_avm 0 1 || ./sample_avm 0 1 1 || ./sample_avm 5 xxx.h265\n"
           "***************************************************************\n"
           "\n",
           args);
    return;
}

static xmedia_void sample_avm_test_usage(xmedia_void)
{
    printf("Usage : \n");
    printf("\t 0) set/add osd.\n");
    printf("\t 1) set vo chn crop size.\n");
    printf("\t 2) show vo chn camera.\n");
    printf("\t 3) set backlight pwm duty.\n");
    printf("\t 4) show lvgl gui (m menu/setting change, up/down setting change index).\n");
    printf("\t q) quit\n");

    return;
}

static xmedia_void sample_avm_four_grid_output_mode_usage(xmedia_void)
{
    printf("Usage : 4 output modes\n");
    printf("\t 0) 1 screen.\n");
    printf("\t 1) 2 screens.\n");
    printf("\t 2) 1 screen and save encoding.\n");
    printf("\t 3) 2 screens and save encoding.\n");

    return;
}

static xmedia_void sample_avm_clear_input_buffer(xmedia_void)
{
    char ch;

    if (!feof(stdin)) {
        while ((ch = getchar()) != '\n' && ch != EOF) {}
    }

    return;
}

static xmedia_char sample_avm_four_grid_get_output_mode(xmedia_void)
{
    xmedia_char mode = 0;

    sample_avm_four_grid_output_mode_usage();

    scanf("%c", &mode);
    sample_avm_clear_input_buffer();

    switch (mode) {
        case '0':
            mode = ONE_SCREEN;
           break;
        case '1':
            mode = TWO_SCREENS;
            break;
        case '2':
            mode = ONE_SCREEN_AND_ECNCODING;
            break;
        case '3':
            mode = TWO_SCREENS_AND_ECNCODING;
            break;
        default:
            printf("use default mode 0\n");
            break;
    }

    return mode;
}

static xmedia_void sample_avm_two_sensor_output_mode_usage(xmedia_void)
{
    printf("Usage : 4 output modes\n");
    printf("\t 0) 1 screen, 2 gird.\n");
    printf("\t 1) 2 screen, 1 gird.\n");

    return;
}

static xmedia_char sample_avm_two_sensor_get_output_mode(xmedia_void)
{
    xmedia_char mode = 0;

    sample_avm_two_sensor_output_mode_usage();

    scanf("%c", &mode);
    sample_avm_clear_input_buffer();

    switch (mode) {
        case '0':
            mode = ONE_SCREEN_TWO_GRID;
           break;
        case '1':
            mode = TWO_SCREENS_ONE_GRID;
            break;
        default:
            printf("use default mode 0\n");
            break;
    }

    return mode;
}

static xmedia_void sample_avm_set_ui(xmedia_void)
{
    xmedia_s32 ret;
    sample_vehicle_gfbg_cfg gfbg_cfg = {0};
    sample_avm_vo_info *vo_info = &g_vo_info;

    SAMPLE_PRT("---------------press enter to set ui---------------\n");
    getchar();

    ret = sample_vehicle_gfbg_init(vo_info->vo_dev_bind_info[0].screen_size.width, vo_info->vo_dev_bind_info[0].screen_size.height);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("gfbg init failed!\n");
        return;
    }

    gfbg_cfg.file_num = 3;
    gfbg_cfg.file_info[0].rect.x = 50;
    gfbg_cfg.file_info[0].rect.y = 50;
    gfbg_cfg.file_info[0].rect.width = 3;
    gfbg_cfg.file_info[0].rect.height = 64;
    snprintf(gfbg_cfg.file_info[0].filepath, 64, "./res/ch0_3_64.rgb");

    gfbg_cfg.file_info[1].rect.x = 100;
    gfbg_cfg.file_info[1].rect.y = 100;
    gfbg_cfg.file_info[1].rect.width = 128;
    gfbg_cfg.file_info[1].rect.height = 32;
    snprintf(gfbg_cfg.file_info[1].filepath, 64, "./res/ch1_128_32.rgb");

    gfbg_cfg.file_info[2].rect.x = 300;
    gfbg_cfg.file_info[2].rect.y = 300;
    gfbg_cfg.file_info[2].rect.width = 6;
    gfbg_cfg.file_info[2].rect.height = 144;
    snprintf(gfbg_cfg.file_info[2].filepath, 64, "./res/ch2_6_144.rgb");

    (xmedia_void)sample_vehicle_gfbg_set_param(&gfbg_cfg);

    usleep(100 * 1000);
    SAMPLE_PRT("---------------press enter to set ui agin---------------\n");
    getchar();

    gfbg_cfg.file_num = 1;
    gfbg_cfg.file_info[0].rect.x = 200;
    gfbg_cfg.file_info[0].rect.y = 200;
    gfbg_cfg.file_info[0].rect.width = 80;
    gfbg_cfg.file_info[0].rect.height = 80;
    snprintf(gfbg_cfg.file_info[0].filepath, 64, "./res/ch3_80_80.rgb");

    (xmedia_void)sample_vehicle_gfbg_set_param(&gfbg_cfg);

    usleep(100 * 1000);
    SAMPLE_PRT("---------------press enter to exit ui---------------\n");
    getchar();

    sample_vehicle_gfbg_exit();

    return;
}

static xmedia_u32 sample_avm_set_crop_dev_num(xmedia_void)
{
    xmedia_u32 dev_num;
    sample_avm_vo_info *vo_info = &g_vo_info;

set:
    SAMPLE_PRT("---------------please set crop vo dev num---------------\n");
    scanf("%d", &dev_num);
    sample_avm_clear_input_buffer();

    if (dev_num >= vo_info->vo_dev_num) {
        SAMPLE_PRT("dev_num not support, set again!\n");
        goto set;
    }

    return dev_num;
}

static xmedia_u32 sample_avm_set_crop_chn_num(xmedia_u32 dev_num)
{
    xmedia_u32 chn_num;
    sample_avm_vo_info *vo_info = &g_vo_info;

set:
    SAMPLE_PRT("---------------please set crop vo chn num---------------\n");
    scanf("%d", &chn_num);
    sample_avm_clear_input_buffer();

    if (chn_num >= vo_info->vo_dev_bind_info[dev_num].vo_chn_num) {
        SAMPLE_PRT("chn_num not support, set again!\n");
        goto set;
    }

    return chn_num;
}

static xmedia_void sample_avm_set_crop_size(sample_avm_vo_chn_bind_info *vo_chn_bind_info, sample_vehicle_crop_cfg *crop_cfg)
{
    xmedia_u32 x;
    xmedia_u32 y;
    xmedia_u32 width;
    xmedia_u32 height;
    xmedia_float ratio;

set:
    SAMPLE_PRT("---------------please set crop size: x y w h---------------\n");
    scanf("%d%d%d%d", &x, &y, &width, &height);
    sample_avm_clear_input_buffer();

    if (width < 32 || height < 32) {
        SAMPLE_PRT("width=%d or height=%d < 32, set again!\n", width, height);
        goto set;
    }

    if (x + width > vo_chn_bind_info->vpss_pipe_w) {
        SAMPLE_PRT("x=%d + width=%d > %d, set again!\n", x, width, vo_chn_bind_info->vpss_pipe_w);
        goto set;
    }

    if (y + height > vo_chn_bind_info->vpss_pipe_h) {
        SAMPLE_PRT("y=%d + height=%d > %d, set again!\n", y, height, vo_chn_bind_info->vpss_pipe_h);
        goto set;
    }

    ratio = (xmedia_float)vo_chn_bind_info->vpss_pipe_w / width;
    if (ratio > 16) {
        SAMPLE_PRT("width(%d) and vpss_pipe_w(%d) out of zoom_ratio[1, 16], set again!\n", width, vo_chn_bind_info->vpss_pipe_w);
        goto set;
    }

    ratio = (xmedia_float)vo_chn_bind_info->vpss_pipe_h / height;
    if (ratio > 16) {
        SAMPLE_PRT("height(%d) and vpss_pipe_h(%d) out of zoom_ratio[1, 16], set again!\n", height, vo_chn_bind_info->vpss_pipe_h);
        goto set;
    }

    crop_cfg->rect.x = XM_ALIGN_DOWN(x, 2);
    crop_cfg->rect.y = XM_ALIGN_DOWN(y, 2);
    crop_cfg->rect.width = XM_ALIGN_DOWN(width, 2);
    crop_cfg->rect.height = XM_ALIGN_DOWN(height, 2);

    return;
}

static xmedia_void sample_avm_set_crop(xmedia_void)
{
    xmedia_u32 dev_num;
    xmedia_u32 chn_num;
    sample_vehicle_crop_cfg crop_cfg;
    sample_avm_vo_info *vo_info = &g_vo_info;
    sample_avm_vo_chn_bind_info *vo_chn_bind_info = XMEDIA_NULL;

    dev_num = sample_avm_set_crop_dev_num();
    chn_num = sample_avm_set_crop_chn_num(dev_num);

    // 设置VPSS输出通道裁剪属性
    crop_cfg.enable = XMEDIA_TRUE;
    vo_chn_bind_info = &vo_info->vo_dev_bind_info[dev_num].vo_chn_bind_info[chn_num];
    sample_avm_set_crop_size(vo_chn_bind_info, &crop_cfg);
    crop_cfg.vproc_info.vpss_pipe = vo_chn_bind_info->vpss_pipe;
    crop_cfg.vproc_info.vpss_ochn = vo_chn_bind_info->vpss_ochn;

    sample_vehicle_crop_set_param(&crop_cfg);

    usleep(100 * 1000);
    SAMPLE_PRT("---------------press enter to close vo chn%d crop image---------------\n", chn_num);
    getchar();

    crop_cfg.enable = XMEDIA_FALSE;
    sample_vehicle_crop_set_param(&crop_cfg);

    return;
}

static xmedia_void sample_avm_set_view(xmedia_void)
{
    xmedia_s32 i, j;
    xmedia_s32 vo_chn[SAMPLE_VEHICLE_VIEW_NUM];
    xmedia_s32 vpss_pipe;
    xmedia_s32 vpss_ochn;
    xmedia_s32 vo_view_handle;
    sample_vehicle_view_cfg view_cfg;
    sample_avm_vo_info *vo_info = &g_vo_info;

    SAMPLE_PRT("press enter to show no.1 camera\n");
    getchar();

    for (i = 0; i < vo_info->vo_dev_num; i++) {
        for (j = 0; j < vo_info->vo_dev_bind_info[i].vo_chn_num; j++) {
            vo_chn[j] = j;
            vpss_pipe = vo_info->vo_dev_bind_info[i].vo_chn_bind_info[j].vpss_pipe;
            vpss_ochn = vo_info->vo_dev_bind_info[i].vo_chn_bind_info[j].vpss_ochn;

            sample_comm_sys_vpss_unbind_vo(vpss_pipe, vpss_ochn, i, j);
        }

        sample_comm_vo_stop(i, i, vo_chn, vo_info->vo_dev_bind_info[i].vo_chn_num);
    }

    vo_view_handle = 0;
    view_cfg.screen_type = sample_media_screen_type[0];
    view_cfg.vo_dev = 0;
    view_cfg.view_num = 1;
    view_cfg.vo_chn[0] = vo_view_handle;
    view_cfg.view_rect[0].x = 0;
    view_cfg.view_rect[0].y = 0;
    view_cfg.view_rect[0].width = vo_info->vo_dev_bind_info[0].screen_size.width;
    view_cfg.view_rect[0].height = vo_info->vo_dev_bind_info[0].screen_size.height;
    view_cfg.view_info[0].vpss_pipe = vo_info->vo_dev_bind_info[0].vo_chn_bind_info[vo_view_handle].vpss_pipe;
    view_cfg.view_info[0].vpss_ochn = vo_info->vo_dev_bind_info[0].vo_chn_bind_info[vo_view_handle].vpss_ochn;

    sample_vehicle_view_set_param(&view_cfg);

    if (vo_info->vo_dev_bind_info[0].vo_chn_num > 1) {
        usleep(100 * 1000);
        SAMPLE_PRT("press enter to show no.2 camera\n");
        getchar();

        sample_comm_sys_vpss_unbind_vo(view_cfg.view_info[0].vpss_pipe, view_cfg.view_info[0].vpss_ochn, view_cfg.vo_dev, view_cfg.vo_chn[0]);
        sample_comm_vo_stop(view_cfg.vo_dev, view_cfg.vo_dev, view_cfg.vo_chn, view_cfg.view_num);

        vo_view_handle = 1;
        view_cfg.screen_type = sample_media_screen_type[0];
        view_cfg.vo_dev = 0;
        view_cfg.view_num = 1;
        view_cfg.vo_chn[0] = vo_view_handle;
        view_cfg.view_rect[0].x = 0;
        view_cfg.view_rect[0].y = 0;
        view_cfg.view_rect[0].width = vo_info->vo_dev_bind_info[0].screen_size.width;
        view_cfg.view_rect[0].height = vo_info->vo_dev_bind_info[0].screen_size.height;
        view_cfg.view_info[0].vpss_pipe = vo_info->vo_dev_bind_info[0].vo_chn_bind_info[vo_view_handle].vpss_pipe;
        view_cfg.view_info[0].vpss_ochn = vo_info->vo_dev_bind_info[0].vo_chn_bind_info[vo_view_handle].vpss_ochn;

        sample_vehicle_view_set_param(&view_cfg);
    }

    usleep(100 * 1000);
    SAMPLE_PRT("press enter to close show no. camera\n");
    getchar();

    sample_comm_sys_vpss_unbind_vo(view_cfg.view_info[0].vpss_pipe, view_cfg.view_info[0].vpss_ochn, view_cfg.vo_dev, view_cfg.vo_chn[0]);
    sample_comm_vo_stop(view_cfg.vo_dev, view_cfg.vo_dev, view_cfg.vo_chn, view_cfg.view_num);

    view_cfg.screen_type = sample_media_screen_type[0];

    for (i = 0; i < vo_info->vo_dev_num; i++) {
        view_cfg.vo_dev = i;
        view_cfg.view_num = vo_info->vo_dev_bind_info[i].vo_chn_num;

        for (j = 0; j < vo_info->vo_dev_bind_info[i].vo_chn_num; j++) {
            view_cfg.vo_chn[j] = j;
            view_cfg.view_rect[j].x = vo_info->vo_dev_bind_info[i].vo_chn_bind_info[j].view_rect.x;
            view_cfg.view_rect[j].y = vo_info->vo_dev_bind_info[i].vo_chn_bind_info[j].view_rect.y;
            view_cfg.view_rect[j].width = vo_info->vo_dev_bind_info[i].vo_chn_bind_info[j].view_rect.width;
            view_cfg.view_rect[j].height = vo_info->vo_dev_bind_info[i].vo_chn_bind_info[j].view_rect.height;
            view_cfg.view_info[j].vpss_pipe = vo_info->vo_dev_bind_info[i].vo_chn_bind_info[j].vpss_pipe;
            view_cfg.view_info[j].vpss_ochn = vo_info->vo_dev_bind_info[i].vo_chn_bind_info[j].vpss_ochn;
        }

        sample_vehicle_view_set_param(&view_cfg);
    }

    return;
}

static xmedia_void sample_ui_signal_handle(xmedia_s32 signo)
{
    signal(SIGINT, SIG_IGN);
    signal(SIGTERM, SIG_IGN);

    if (signo == SIGINT || signo == SIGTERM) {
        g_ui_exit_flag = 1;
    }
}

static xmedia_void sample_avm_show_ui(xmedia_void)
{
    sample_avm_vo_info *vo_info = &g_vo_info;

    signal(SIGINT, sample_ui_signal_handle);
    signal(SIGTERM, sample_ui_signal_handle);

    SAMPLE_PRT("press enter to show ui\n");
    getchar();

    ui_init(vo_info->vo_dev_bind_info[0].screen_size.width, vo_info->vo_dev_bind_info[0].screen_size.height);

    SAMPLE_PRT("press ctrl + c to exit show ui\n");
    while (!g_ui_exit_flag) {
        sleep(1);
    }

    ui_exit();
    g_ui_exit_flag = 0;

    return;
}

static xmedia_void sample_avm_test_proc(xmedia_void)
{
    xmedia_char cmd;
    xmedia_u32 duty;

    while (1) {
        sample_avm_test_usage();

        scanf("%c", &cmd);
        sample_avm_clear_input_buffer();
        if ('q' == cmd) {
            break;
        }

        switch (cmd) {
            case '0':
                sample_avm_set_ui();
                break;
            case '1':
                sample_avm_set_crop();
                break;
            case '2':
                sample_avm_set_view();
                break;
            case '3':
                printf("pls intput duty value(of million):");
                scanf("%d", &duty);
                printf("input value: %d\n", duty);
                sample_vehicle_backlight_set_dutycycle(duty);
                break;
            case '4':
                sample_avm_show_ui();
            default:
                printf("Invalid input !! please cheack and re-enter.\n");
                break;
        }

        usleep(100 * 1000);
    }

    return;
}

xmedia_void sample_avm_handle_sig(xmedia_s32 signo)
{
    if (SIGINT == signo || SIGTSTP == signo || SIGTERM == signo) {
        g_force_exit = XMEDIA_TRUE;
    }
}

// 宽高要求最低以2对齐，宽高最小值 32 * 32
xmedia_s32 sample_avm_set_vo_four_grid(sample_vo_config *vo_config)
{
    xmedia_u32 width_a;
    xmedia_u32 width_screen;
    xmedia_u32 height_screen;
    xmedia_video_rect* out_rect_a = XMEDIA_NULL;
    xmedia_video_rect* out_rect_b = XMEDIA_NULL;
    xmedia_video_rect* out_rect_c = XMEDIA_NULL;
    xmedia_video_rect* out_rect_d = XMEDIA_NULL;

    if (vo_config == XMEDIA_NULL) {
        SAMPLE_PRT("vo_config is null!\n");
        return XMEDIA_FAILURE;
    }

    width_screen = vo_config->layer_config.img_size.width;
    height_screen = vo_config->layer_config.img_size.height;
    out_rect_a = &vo_config->chn_attr[0].out_rect;
    out_rect_b = &vo_config->chn_attr[1].out_rect;
    out_rect_c = &vo_config->chn_attr[2].out_rect;
    out_rect_d = &vo_config->chn_attr[3].out_rect;

    if ((0 == width_screen) || (0 == height_screen)) {
        SAMPLE_PRT("screen width = %u, height = %u, param ill\n", width_screen, height_screen);
        return XMEDIA_FAILURE;
    }

    width_a = (width_screen / 3) & (~1);

    out_rect_a->x = 0;
    out_rect_a->y = 0;
    out_rect_a->width = width_a;
    out_rect_a->height = height_screen;

    out_rect_b->x = width_a;
    out_rect_b->y = 0;
    out_rect_b->width = width_screen - width_a * 2;
    out_rect_b->height = height_screen / 2;

    out_rect_c->x = width_a;
    out_rect_c->y = out_rect_b->height;
    out_rect_c->width = width_screen - width_a * 2;
    out_rect_c->height = height_screen - out_rect_b->height;

    out_rect_d->x = width_screen - width_a;
    out_rect_d->y = 0;
    out_rect_d->width = width_a;
    out_rect_d->height = height_screen;

    SAMPLE_PRT("screen width = %u, height = %u\n", width_screen ,height_screen);
    SAMPLE_PRT("v0 (%u %u %u %u) \n", out_rect_a->x, out_rect_a->y, out_rect_a->width, out_rect_a->height);
    SAMPLE_PRT("v1 (%u %u %u %u) \n", out_rect_b->x, out_rect_b->y, out_rect_b->width, out_rect_b->height);
    SAMPLE_PRT("v2 (%u %u %u %u) \n", out_rect_c->x, out_rect_c->y, out_rect_c->width, out_rect_c->height);
    SAMPLE_PRT("v3 (%u %u %u %u) \n", out_rect_d->x, out_rect_d->y, out_rect_d->width, out_rect_d->height);

    return XMEDIA_SUCCESS;
}

// 宽高要求最低以2对齐，宽高最小值 32 * 32
xmedia_s32 sample_avm_set_vo_three_grid(sample_vo_config *vo_config)
{
    xmedia_u32 width_a;
    xmedia_u32 width_screen;
    xmedia_u32 height_screen;
    xmedia_video_rect* out_rect_a = XMEDIA_NULL;
    xmedia_video_rect* out_rect_b = XMEDIA_NULL;
    xmedia_video_rect* out_rect_c = XMEDIA_NULL;

    if (vo_config == XMEDIA_NULL) {
        SAMPLE_PRT("vo_config is null!\n");
        return XMEDIA_FAILURE;
    }

    width_screen = vo_config->layer_config.img_size.width;
    height_screen = vo_config->layer_config.img_size.height;
    out_rect_a = &vo_config->chn_attr[0].out_rect;
    out_rect_b = &vo_config->chn_attr[1].out_rect;
    out_rect_c = &vo_config->chn_attr[2].out_rect;

    if ((0 == width_screen) || (0 == height_screen)) {
        SAMPLE_PRT("screen width = %u, height = %u, param ill\n", width_screen, height_screen);
        return XMEDIA_FAILURE;
    }

    width_a = (width_screen / 3) & (~1);

    out_rect_a->x = 0;
    out_rect_a->y = 0;
    out_rect_a->width = width_a;
    out_rect_a->height = height_screen;

    out_rect_b->x = width_a;
    out_rect_b->y = 0;
    out_rect_b->width = width_screen - width_a * 2;
    out_rect_b->height = height_screen;

    out_rect_c->x = width_screen - width_a;
    out_rect_c->y = 0;
    out_rect_c->width = width_a;
    out_rect_c->height = height_screen;

    SAMPLE_PRT("screen width = %u, height = %u\n", width_screen ,height_screen);
    SAMPLE_PRT("v0 (%u %u %u %u) \n", out_rect_a->x, out_rect_a->y, out_rect_a->width, out_rect_a->height);
    SAMPLE_PRT("v1 (%u %u %u %u) \n", out_rect_b->x, out_rect_b->y, out_rect_b->width, out_rect_b->height);
    SAMPLE_PRT("v2 (%u %u %u %u) \n", out_rect_c->x, out_rect_c->y, out_rect_c->width, out_rect_c->height);

    return XMEDIA_SUCCESS;
}

static xmedia_bool sample_avm_is_wdr_type(sample_comm_sensor_type sensor_type) {

    if (sensor_type == OMNIVISION_OX03F10_MIPI_3M_60FPS_14BIT_BUILT_IN ||
        sensor_type == OMNIVISION_OX03F10_MIPI_1M_10FPS_14BIT_BUILT_IN) {
        return XMEDIA_TRUE;
    } else {
        return XMEDIA_FALSE;
    }
}

xmedia_s32 sample_avm_set_vo_two_half_grid(sample_vo_config *vo_config)
{
    xmedia_u32 width_screen;
    xmedia_u32 height_screen;
    xmedia_video_rect* out_rect_a = XMEDIA_NULL;
    xmedia_video_rect* out_rect_b = XMEDIA_NULL;

    if (vo_config == XMEDIA_NULL) {
        SAMPLE_PRT("vo_config is null!\n");
        return XMEDIA_FAILURE;
    }

    width_screen = vo_config->layer_config.img_size.width;
    height_screen = vo_config->layer_config.img_size.height;
    out_rect_a = &vo_config->chn_attr[0].out_rect;
    out_rect_b = &vo_config->chn_attr[1].out_rect;

    if ((0 == width_screen) || (0 == height_screen)) {
        SAMPLE_PRT("screen width = %u, height = %u, param ill\n", width_screen, height_screen);
        return XMEDIA_FAILURE;
    }

    out_rect_a->x = 0;
    out_rect_a->y = 0;
    out_rect_a->width = XM_ALIGN_DOWN(width_screen / 2, 2);
    out_rect_a->height = height_screen;

    out_rect_b->x = out_rect_a->width;
    out_rect_b->y = 0;
    out_rect_b->width = width_screen - out_rect_a->width;
    out_rect_b->height = height_screen;

    SAMPLE_PRT("screen width = %u, height = %u\n", width_screen ,height_screen);
    SAMPLE_PRT("v0 (%u %u %u %u) \n", out_rect_a->x, out_rect_a->y, out_rect_a->width, out_rect_a->height);
    SAMPLE_PRT("v1 (%u %u %u %u) \n", out_rect_b->x, out_rect_b->y, out_rect_b->width, out_rect_b->height);

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_avm_set_vo_two_grid(sample_vo_config *vo_config)
{
    xmedia_u32 width_screen;
    xmedia_u32 height_screen;
    xmedia_video_rect* out_rect_a = XMEDIA_NULL;
    xmedia_video_rect* out_rect_b = XMEDIA_NULL;

    if (vo_config == XMEDIA_NULL) {
        SAMPLE_PRT("vo_config is null!\n");
        return XMEDIA_FAILURE;
    }

    width_screen = vo_config->layer_config.img_size.width;
    height_screen = vo_config->layer_config.img_size.height;
    out_rect_a = &vo_config->chn_attr[0].out_rect;
    out_rect_b = &vo_config->chn_attr[1].out_rect;

    if ((0 == width_screen) || (0 == height_screen)) {
        SAMPLE_PRT("screen width = %u, height = %u, param ill\n", width_screen, height_screen);
        return XMEDIA_FAILURE;
    }

    out_rect_a->x = 0;
    out_rect_a->y = 0;
    out_rect_a->width = XM_ALIGN_DOWN(width_screen / 3, 2);
    out_rect_a->height = height_screen;

    out_rect_b->x = out_rect_a->width;
    out_rect_b->y = 0;
    out_rect_b->width = width_screen - out_rect_a->width;
    out_rect_b->height = height_screen;

    SAMPLE_PRT("screen width = %u, height = %u\n", width_screen ,height_screen);
    SAMPLE_PRT("v0 (%u %u %u %u) \n", out_rect_a->x, out_rect_a->y, out_rect_a->width, out_rect_a->height);
    SAMPLE_PRT("v1 (%u %u %u %u) \n", out_rect_b->x, out_rect_b->y, out_rect_b->width, out_rect_b->height);

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_avm_set_vo_one_grid(sample_vo_config *vo_config)
{
    xmedia_u32 width_screen;
    xmedia_u32 height_screen;
    xmedia_video_rect* out_rect_a = XMEDIA_NULL;

    if (vo_config == XMEDIA_NULL) {
        SAMPLE_PRT("vo_config is null!\n");
        return XMEDIA_FAILURE;
    }

    width_screen = vo_config->layer_config.img_size.width;
    height_screen = vo_config->layer_config.img_size.height;
    out_rect_a = &vo_config->chn_attr[0].out_rect;

    if ((0 == width_screen) || (0 == height_screen)) {
        SAMPLE_PRT("screen width = %u, height = %u, param ill\n", width_screen, height_screen);
        return XMEDIA_FAILURE;
    }

    out_rect_a->x = 0;
    out_rect_a->y = 0;
    out_rect_a->width = width_screen;
    out_rect_a->height = height_screen;

    SAMPLE_PRT("screen width = %u, height = %u\n", width_screen ,height_screen);
    SAMPLE_PRT("v0 (%u %u %u %u) \n", out_rect_a->x, out_rect_a->y, out_rect_a->width, out_rect_a->height);

    return XMEDIA_SUCCESS;
}

static xmedia_u32 sample_avm_get_phy_rate(xmedia_s32 sensor_type)
{
    xmedia_u32 phy_rate = 0;

    switch (sensor_type) {
        case OMNIVISION_OS08A20_MIPI_8M_30FPS_10BIT:
        case OMNIVISION_OS08A20_MIPI_2M_30FPS_10BIT:
            phy_rate = 1000;
            break;
        case OMNIVISION_OX03F10_MIPI_3M_60FPS_10BIT:
        case OMNIVISION_OX03F10_MIPI_3M_60FPS_14BIT_BUILT_IN:
            phy_rate = 1800;
            break;
        default:
            phy_rate = 1000;
            printf("sensor_type[%d] don't support! use def phy_rate[%d].\n", sensor_type, phy_rate);
            break;
    }

    return phy_rate;
}

xmedia_s32 sample_avm_one_mipi_one_grid(xmedia_s32 link_mode)
{
    xmedia_s32 i, j;
    xmedia_s32 ret = XMEDIA_SUCCESS;

    xmedia_s32 vi_dev0 = 0;
    xmedia_s32 vi_pipe = 0;
    xmedia_s32 vi_chn = 0;
    xmedia_s32 vi_grp = 0;
    xmedia_u32 cache_line = 0;
    xmedia_u32 phy_rate;

    xmedia_s32 sensor_type = sample_media_sensor_type[0];
    xmedia_s32 sensor_num = 1;
    xmedia_u32 framerate = 0;
    vi_sensor_info sensor_info = {0};
    xmedia_bool mirror = XMEDIA_FALSE;
    xmedia_bool flip = XMEDIA_FALSE;

    xmedia_s32 vpss_chnl = 0;
    xmedia_s32 vpss_pipe_num = 1;
    xmedia_s32 vpss_pipe[] = {0};
    xmedia_s32 vpss_ichn = 0;
    xmedia_s32 vpss_ochn_num = 2;
    xmedia_s32 vpss_ochn[] = {0, 1};

    xmedia_s32 vo_dev0_no = 0;
    xmedia_s32 vo_dev0_layer = vo_dev0_no;
    xmedia_s32 vo_dev0_chn_num = 2;
    xmedia_vo_chn vo_dev0_chn[] = {0, 1};
    xmedia_s32 vo_dev2_no = 2;
    xmedia_s32 vo_dev2_layer = vo_dev2_no;
    xmedia_s32 vo_dev2_chn_num = 2;
    xmedia_vo_chn vo_dev2_chn[] = {0, 1};

    xmedia_s32 venc_chn[] = {0};

    xmedia_u32 serdes_work_mode = 0;
    xmedia_u32 chn_mask = ONE_CHN_0;

    sample_vcl_media_cfg media_cfg;
    sample_vi_config *vi_config = &media_cfg.vi_cfg.vi_config;
    sample_comm_video_param *video_param = &media_cfg.vi_cfg.video_param;
    sample_isp_param *isp_param = &media_cfg.isp_cfg.isp_param;
    xmedia_isp_config isp_config = {0};
    sample_vcl_vpss_cfg *vpss_cfg = &media_cfg.vpss_cfg;
    sample_vcl_vo_dev_cfg *vo_dev_cfg;
    sample_vcl_venc_cfg *venc_cfg = &media_cfg.venc_cfg;
    sample_vo_config vo_config_tmp;
    xmedia_u32 width_tmp, height_tmp, freq_tmp;
    sample_vehicle_backlight_param pwm_param = {0};

    memset(&media_cfg, 0, sizeof(sample_vcl_media_cfg));

    if (g_ldc_en) {
        media_cfg.work_mode = WORK_MODE_ONLINE_OFFLINE;
    } else {
        media_cfg.work_mode = WORK_MODE_ONLINE_ONLINE;
    }
    

    for (i = 0; i < sensor_num; i++) {
        media_cfg.sensor_cfg[i].sensor_en = XMEDIA_TRUE;
        media_cfg.sensor_cfg[i].sensor_type = sample_media_sensor_type[i];
    }

    video_param->video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    video_param->pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    video_param->data_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    video_param->compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;

    sample_comm_vi_get_sensor_info(sensor_type, &sensor_info);
    sample_comm_vi_get_framerate_by_sensor(sensor_type, &framerate);
    if ((OMNIVISION_OX03F10_MIPI_3M_60FPS_14BIT_BUILT_IN == sensor_type) ||
        (OMNIVISION_OX03F10_MIPI_3M_60FPS_10BIT == sensor_type)) {
        framerate = 50;
    }

    // configure vi
    vi_config->dev_info[vi_dev0].dev_en = XMEDIA_TRUE;
    vi_config->dev_info[vi_dev0].dev_no = vi_dev0;
    vi_config->dev_info[vi_dev0].sensor_type = sensor_type;
    vi_config->pipe_info[vi_pipe].pipe_en = XMEDIA_TRUE;
    vi_config->pipe_info[vi_pipe].pipe_no = vi_pipe;
    vi_config->pipe_info[vi_pipe].chn_info[vi_chn].chn_en = XMEDIA_TRUE;
    vi_config->pipe_info[vi_pipe].chn_info[vi_chn].chn_no = vi_chn;
    if (g_ldc_en) {
        vi_config->pipe_info[vi_pipe].pipe_config.gdc_en = XMEDIA_TRUE;
    }
    vi_config->dev_bind_pipe[vi_dev0].pipe[0] = vi_pipe;
    vi_config->dev_bind_pipe[vi_dev0].pipe[1] = -1;

    if (link_mode == SERDES_MODE || link_mode == SERDES_PC_MODE) {
        phy_rate = sample_avm_get_phy_rate(sensor_type);
        if (phy_rate == 0) {
            SAMPLE_PRT("can't find phy rate\n");
            return XMEDIA_FAILURE;
        }

        vi_config->dev_info[vi_dev0].mipi_phy_en = XMEDIA_TRUE;
        vi_config->dev_info[vi_dev0].mipi_phy_config.mipi_rate = phy_rate;
    }

    if (sample_avm_is_wdr_type(sensor_type) == XMEDIA_TRUE) {
        if (sensor_info.wdr_mode != XMEDIA_VIDEO_WDR_MODE_BUILT_IN) {
            SAMPLE_PRT("not support wdr_mode[%d]!\n", sensor_info.wdr_mode);
            return XMEDIA_FAILURE;
        }

        vi_config->grp_info[vi_grp].grp    = vi_grp;
        vi_config->grp_info[vi_grp].grp_en = XMEDIA_TRUE;
        vi_config->grp_info[vi_grp].grp_config.grp_type = XMEDIA_VI_GRP_TYPE_WDR;
        vi_config->grp_info[vi_grp].grp_config.wdr_grp_config.pipe_id[0] = vi_pipe;
        vi_config->grp_info[vi_grp].grp_config.wdr_grp_config.pipe_id[1] = -1;
        vi_config->grp_info[vi_grp].grp_config.wdr_grp_config.wdr_mode   = sensor_info.wdr_mode;
        vi_config->grp_info[vi_grp].grp_config.wdr_grp_config.cache_line = cache_line;
    }

    // configure isp
    isp_config.bayer_fmt = XMEDIA_VIDEO_BAYER_FMT_RGGB;
    isp_config.fps = framerate;
    isp_config.mode_config.work_mode = XMEDIA_ISP_WORK_MODE_MASTER;
    isp_config.mode_config.master_mode.blend_stat_enable = XMEDIA_FALSE;
    isp_config.mode_config.master_mode.slave_num = 0;
    isp_config.pixel_fmt = sensor_info.pixel_format;
    isp_config.size.height = sensor_info.height;
    isp_config.size.width = sensor_info.width;
    isp_config.wdr_mode = sensor_info.wdr_mode;

    isp_param->pipe[vi_pipe] = vi_pipe;
    isp_param->isp_info[vi_pipe].isp_pipe_en = XMEDIA_TRUE;
    isp_param->isp_info[vi_pipe].sensor_type = sensor_type;
    isp_param->isp_info[vi_pipe].mirror = mirror;
    isp_param->isp_info[vi_pipe].flip = flip;
    if (link_mode == SERDES_PC_MODE) {
        isp_param->isp_info[vi_pipe].isp_sensor_en = XMEDIA_FALSE;
    } else {
        isp_param->isp_info[vi_pipe].isp_sensor_en = XMEDIA_TRUE;
    }

    memcpy(&(isp_param->isp_info[vi_pipe].isp_config), &isp_config, sizeof(xmedia_isp_config));

    // configure serdes
    media_cfg.link_mode = link_mode;
    if (link_mode == SERDES_MODE) {
        media_cfg.serdes_cfg.work_mode = serdes_work_mode;
        media_cfg.serdes_cfg.chn_mask = chn_mask;
        media_cfg.serdes_cfg.i2c0 = SOC_I2C1;
        media_cfg.serdes_cfg.i2c1 = SOC_I2C5;
        media_cfg.serdes_cfg.sensor_type = sensor_type;
    }

    // configure vpss
    for (i = 0; i < vpss_pipe_num; i++) {
        vpss_cfg->vpss_main_cfg.pipe_info[i].pipe_en = XMEDIA_TRUE;
        vpss_cfg->vpss_main_cfg.pipe_info[i].pipe_no = vpss_pipe[i];
        vpss_cfg->vpss_sup_cfg[i].pic_size.width = sensor_info.width;
        vpss_cfg->vpss_sup_cfg[i].pic_size.height = sensor_info.height;
        vpss_cfg->vpss_sup_cfg[i].vpss_ichn = vpss_ichn;
        for (j = 0; j < vpss_ochn_num; j++) {
            vpss_chnl = vpss_ochn[j];
            vpss_cfg->vpss_main_cfg.pipe_info[i].chn_info[j].chn_en = XMEDIA_TRUE;
            vpss_cfg->vpss_main_cfg.pipe_info[i].chn_info[j].chn_no = vpss_chnl;
            vpss_cfg->vpss_sup_cfg[i].vpss_ochn_size[j].width = sensor_info.width;
            vpss_cfg->vpss_sup_cfg[i].vpss_ochn_size[j].height = sensor_info.height;
        }
    }

    // vi bind vpss
    for (i = 0; i < vpss_pipe_num; i++) {
        vpss_cfg->vpss_bind_cfg[i].bind_cfg_en = XMEDIA_TRUE;
        vpss_cfg->vpss_bind_cfg[i].src_chn.mod_id = MOD_ID_VI;
        vpss_cfg->vpss_bind_cfg[i].src_chn.dev_id = vi_pipe;
        vpss_cfg->vpss_bind_cfg[i].src_chn.chn_id = vi_chn;
        vpss_cfg->vpss_bind_cfg[i].dst_chn.mod_id = MOD_ID_VPSS;
        vpss_cfg->vpss_bind_cfg[i].dst_chn.dev_id = vpss_pipe[i];
        vpss_cfg->vpss_bind_cfg[i].dst_chn.chn_id = vpss_ichn;
    }

    // configure vo_dev0
    vo_dev_cfg = &media_cfg.vo_dev_cfg[0];
    vo_dev_cfg->vo_en = XMEDIA_TRUE;
    vo_dev_cfg->vo_dev = vo_dev0_no;
    vo_dev_cfg->vo_layer = vo_dev0_layer;
    vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev0_chn_num;
    memcpy(vo_dev_cfg->vo_chn_cfg.vo_chn, vo_dev0_chn, vo_dev0_chn_num * sizeof(xmedia_vo_chn));
    vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev0_chn_num;
    vo_dev_cfg->callback = sample_avm_set_vo_two_grid;
    vo_dev_cfg->vo_input.screen_type = sample_media_screen_type[0];
    vo_dev_cfg->vo_input.square_sort = vo_dev0_chn_num;
    vo_dev_cfg->vo_config.layer_config.part_mode = XMEDIA_VO_PARTITION_MODE_MULTI;
    vo_dev_cfg->vo_config.lowdelay_attr.enable = XMEDIA_TRUE;
    vo_dev_cfg->vo_config.lowdelay_attr.mode = XMEDIA_VO_LOW_DELAY_NORMAL;

    // vo bind vpss
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].bind_cfg_en = XMEDIA_TRUE;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.mod_id = MOD_ID_VPSS;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.dev_id = vpss_pipe[0];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.chn_id = vpss_ochn[0];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.mod_id = MOD_ID_VO;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.dev_id = vo_dev0_no;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.chn_id = vo_dev0_chn[0];

    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].bind_cfg_en = XMEDIA_TRUE;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.mod_id = MOD_ID_VPSS;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.dev_id = vpss_pipe[0];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.chn_id = vpss_ochn[1];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.mod_id = MOD_ID_VO;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.dev_id = vo_dev0_no;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.chn_id = vo_dev0_chn[1];

    // vpss-> vo_dev0 low delay
    vpss_cfg->vpss_main_cfg.pipe_info[0].chn_info[0].lowdelay_attr.enable = XMEDIA_TRUE;
    vpss_cfg->vpss_main_cfg.pipe_info[0].chn_info[0].lowdelay_attr.line_cnt = 16;
    vpss_cfg->vpss_main_cfg.pipe_info[0].chn_info[1].lowdelay_attr.enable = XMEDIA_TRUE;
    vpss_cfg->vpss_main_cfg.pipe_info[0].chn_info[1].lowdelay_attr.line_cnt = 16;

    // configure vo_dev2
    vo_dev_cfg = &media_cfg.vo_dev_cfg[2];
    vo_dev_cfg->framerate = framerate;
    vo_dev_cfg->vo_en = XMEDIA_TRUE;
    vo_dev_cfg->vo_dev = vo_dev2_no;
    vo_dev_cfg->vo_layer = vo_dev2_layer;
    vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev2_chn_num;
    memcpy(vo_dev_cfg->vo_chn_cfg.vo_chn, vo_dev2_chn, vo_dev2_chn_num * sizeof(xmedia_vo_chn));
    vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev2_chn_num;
    vo_dev_cfg->callback = sample_avm_set_vo_two_grid;
    vo_dev_cfg->vo_input.screen_type = sample_media_screen_type[2];
    vo_dev_cfg->vo_input.square_sort = vo_dev2_chn_num;
    /**
     * 预设虚拟屏幕layer大小：为了设置虚拟VO的屏幕和实际屏幕大小一致,
     * 需要先获取第一块屏幕的大小
     */
    ret = sample_comm_vo_get_dev_config(sample_media_screen_type[0], &vo_config_tmp, &width_tmp, &height_tmp, &freq_tmp);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("can not get dev config information!\n");
        return XMEDIA_FAILURE;
    }
    vo_dev_cfg->vo_config.layer_config.img_size.width = width_tmp;
    vo_dev_cfg->vo_config.layer_config.img_size.height = height_tmp;

    // vo bind vpss
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].bind_cfg_en = XMEDIA_TRUE;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.mod_id = MOD_ID_VPSS;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.dev_id = vpss_pipe[0];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.chn_id = vpss_ochn[0];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.mod_id = MOD_ID_VO;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.dev_id = vo_dev2_no;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.chn_id = vo_dev2_chn[0];

    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].bind_cfg_en = XMEDIA_TRUE;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.mod_id = MOD_ID_VPSS;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.dev_id = vpss_pipe[0];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.chn_id = vpss_ochn[1];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.mod_id = MOD_ID_VO;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.dev_id = vo_dev2_no;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.chn_id = vo_dev2_chn[1];

    // configure venc
    venc_cfg->framerate = framerate;
    venc_cfg->stream_cfg.live_enable = XMEDIA_TRUE;
    venc_cfg->stream_cfg.save_stream = XMEDIA_FALSE;
    venc_cfg->stream_cfg.save_jpeg = XMEDIA_FALSE;
    strcpy(venc_cfg->stream_cfg.save_path, ".");
    //venc_cfg->stream_cfg.record_cfg.rec_enable = XMEDIA_TRUE;
    //venc_cfg->stream_cfg.record_cfg.rec_duration = 60;
    //strcpy(venc_cfg->stream_cfg.save_path, "movie");

    if (venc_cfg->stream_cfg.live_enable || venc_cfg->stream_cfg.save_stream || venc_cfg->stream_cfg.save_jpeg) {
        venc_cfg->venc_size[0].width = width_tmp;
        venc_cfg->venc_size[0].height = height_tmp;
        venc_cfg->venc_config.chn_info[0].venc_en = XMEDIA_TRUE;
        venc_cfg->venc_config.chn_info[0].venc_chn = venc_chn[0];
        venc_cfg->venc_config.chn_info[0].payload_type = PT_H265;
        venc_cfg->venc_config.chn_info[0].rc_mode = VENC_RC_MODE_H265CBR;

        // bind vo_dev2
        venc_cfg->venc_bind_cfg[0].bind_cfg_en = XMEDIA_TRUE;
        venc_cfg->venc_bind_cfg[0].src_chn.mod_id = MOD_ID_VO;
        venc_cfg->venc_bind_cfg[0].src_chn.dev_id = vo_dev2_no;
        venc_cfg->venc_bind_cfg[0].src_chn.chn_id = 0;
        venc_cfg->venc_bind_cfg[0].dst_chn.mod_id = MOD_ID_VENC;
        venc_cfg->venc_bind_cfg[0].dst_chn.dev_id = 0;
        venc_cfg->venc_bind_cfg[0].dst_chn.chn_id = venc_chn[0];
    }

    ret = sample_vcl_media_sys_init(sensor_num, &sensor_info, &media_cfg);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sys init failed !\n");
        return XMEDIA_FAILURE;
    }

    ret = sample_vcl_media_sys_start(&media_cfg);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("media sys start failed !\n");
        goto err_media_sys_init;
    }

    sample_vcl_err_recovery_init(&media_cfg);

    ret = sample_vehicle_crop_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("crop init failed !\n");
        goto err_media_sys_start;
    }

    ret = sample_vehicle_view_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("view init failed !\n");
        goto err_crop_init;
    }

    vo_dev_cfg = &media_cfg.vo_dev_cfg[0];

    g_vo_info.vo_dev_num = 1;
    g_vo_info.vo_dev_bind_info[0].screen_size.width = vo_dev_cfg->vo_config.layer_config.img_size.width;
    g_vo_info.vo_dev_bind_info[0].screen_size.height = vo_dev_cfg->vo_config.layer_config.img_size.height;
    g_vo_info.vo_dev_bind_info[0].vo_chn_num = vo_dev0_chn_num;
    for (i = 0; i < vo_dev0_chn_num; i++) {
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].vpss_pipe = vpss_pipe[i];
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].vpss_ochn = vpss_ochn[i];
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].vpss_pipe_w = sensor_info.width;
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].vpss_pipe_h = sensor_info.height;
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].view_rect.x = vo_dev_cfg->vo_config.chn_attr[i].out_rect.x;
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].view_rect.y = vo_dev_cfg->vo_config.chn_attr[i].out_rect.y;
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].view_rect.width = vo_dev_cfg->vo_config.chn_attr[i].out_rect.width;
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].view_rect.height = vo_dev_cfg->vo_config.chn_attr[i].out_rect.height;
    }

    pwm_param.pipe = vi_pipe;
    pwm_param.sensor_type = sensor_type;
    if (link_mode != SERDES_PC_MODE) {
        sample_vehicle_backlight_create_task(&pwm_param);
    }

    sample_avm_test_proc();

    PAUSE(g_force_exit);

    sample_vcl_err_recovery_exit();
    if (link_mode != SERDES_PC_MODE) {
        sample_vehicle_backlight_destroy_task();
    }
    sample_vehicle_view_exit();

err_crop_init:
    sample_vehicle_crop_exit();

err_media_sys_start:
    sample_vcl_media_sys_stop(&media_cfg);

err_media_sys_init:
    sample_vcl_media_sys_exit(&media_cfg);

    return ret;
}

xmedia_s32 sample_avm_one_mipi_two_grid(xmedia_s32 link_mode)
{
    xmedia_s32 i, j;
    xmedia_s32 ret = XMEDIA_SUCCESS;

    xmedia_s32 vi_dev0 = 0;
    xmedia_s32 vi_pipe_num = 2;
    xmedia_s32 vi_pipe[] = {0, 1};
    xmedia_s32 vi_chn = 0;
    xmedia_s32 vi_grp[] = {0, 1};
    xmedia_u32 cache_line = 0;
    xmedia_u32 phy_rate;

    xmedia_s32 sensor_type = sample_media_sensor_type[0];
    xmedia_s32 sensor_num = 2;
    xmedia_u32 framerate = 0;
    vi_sensor_info sensor_info = {0};
    xmedia_bool mirror = XMEDIA_FALSE;
    xmedia_bool flip = XMEDIA_FALSE;

    xmedia_s32 vpss_chnl = 0;
    xmedia_s32 vpss_pipe_num = 2;
    xmedia_s32 vpss_pipe[] = {0, 1};
    xmedia_s32 vpss_ichn = 0;
    xmedia_s32 vpss_ochn_num = 2;
    xmedia_s32 vpss_ochn[] = {0, 1};

    xmedia_s32 vo_dev0_no = 0;
    xmedia_s32 vo_dev0_layer = vo_dev0_no;
    xmedia_s32 vo_dev0_chn_num = 2;
    xmedia_vo_chn vo_dev0_chn[] = {0, 1};
    xmedia_s32 vo_dev1_no = 1;
    xmedia_s32 vo_dev1_layer = vo_dev1_no;
    xmedia_s32 vo_dev1_chn_num = 1;
    xmedia_vo_chn vo_dev1_chn[] = {0};
    xmedia_s32 vo_dev2_no = 2;
    xmedia_s32 vo_dev2_layer = vo_dev2_no;
    xmedia_s32 vo_dev2_chn_num = 2;
    xmedia_vo_chn vo_dev2_chn[] = {0, 1};

    xmedia_s32 venc_chn[] = {0};
    xmedia_video_size venc_size[] = {{1280, 720}};

    xmedia_u32 serdes_work_mode = 1;
    xmedia_u32 chn_mask = TWO_CHN_0_1;
    xmedia_char output_mode;

    sample_vcl_media_cfg media_cfg;
    sample_vi_config *vi_config = &media_cfg.vi_cfg.vi_config;
    sample_comm_video_param *video_param = &media_cfg.vi_cfg.video_param;
    sample_isp_param *isp_param = &media_cfg.isp_cfg.isp_param;
    xmedia_isp_config isp_config = {0};
    sample_vcl_vpss_cfg *vpss_cfg = &media_cfg.vpss_cfg;
    sample_vcl_vo_dev_cfg *vo_dev_cfg;
    sample_vcl_venc_cfg *venc_cfg = &media_cfg.venc_cfg;
    sample_vehicle_backlight_param pwm_param = {0};

    memset(&media_cfg, 0, sizeof(sample_vcl_media_cfg));

    media_cfg.work_mode = WORK_MODE_OFFLINE_ONLINE;

    output_mode = sample_avm_two_sensor_get_output_mode();

    for (i = 0; i < sensor_num; i++) {
        media_cfg.sensor_cfg[i].sensor_en = XMEDIA_TRUE;
        media_cfg.sensor_cfg[i].sensor_type = sample_media_sensor_type[i];
    }

    video_param->video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    video_param->pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    video_param->data_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    video_param->compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;

    sample_comm_vi_get_sensor_info(sensor_type, &sensor_info);
    sample_comm_vi_get_framerate_by_sensor(sensor_type, &framerate);
    if ((OMNIVISION_OX03F10_MIPI_3M_60FPS_14BIT_BUILT_IN == sensor_type) ||
        (OMNIVISION_OX03F10_MIPI_3M_60FPS_10BIT == sensor_type)) {
        framerate = 50;
    }

    // configure vi
    vi_config->dev_info[vi_dev0].dev_en = XMEDIA_TRUE;
    vi_config->dev_info[vi_dev0].dev_no = vi_dev0;
    vi_config->dev_info[vi_dev0].sensor_type = sensor_type;

    if (link_mode == SERDES_MODE || link_mode == SERDES_PC_MODE) {
        phy_rate = sample_avm_get_phy_rate(sensor_type);
        if (phy_rate == 0) {
            SAMPLE_PRT("can't find phy rate\n");
            return XMEDIA_FAILURE;
        }

        vi_config->dev_info[vi_dev0].mipi_phy_en = XMEDIA_TRUE;
        vi_config->dev_info[vi_dev0].mipi_phy_config.mipi_rate = phy_rate;
    }

    for (i = 0; i < vi_pipe_num; i++) {
        vi_config->pipe_info[vi_pipe[i]].pipe_en = XMEDIA_TRUE;
        vi_config->pipe_info[vi_pipe[i]].pipe_no = vi_pipe[i];
        vi_config->pipe_info[vi_pipe[i]].chn_info[vi_chn].chn_en = XMEDIA_TRUE;
        vi_config->pipe_info[vi_pipe[i]].chn_info[vi_chn].chn_no = vi_chn;
        vi_config->dev_bind_pipe[vi_dev0].pipe[i] = vi_pipe[i];
        if (link_mode == SERDES_MODE || link_mode == SERDES_PC_MODE) {
            vi_config->pipe_info[vi_pipe[i]].vc_en = XMEDIA_TRUE;
            vi_config->pipe_info[vi_pipe[i]].vc_num = i % 2;
        }

        if (sample_avm_is_wdr_type(sensor_type) == XMEDIA_TRUE) {
            if (sensor_info.wdr_mode != XMEDIA_VIDEO_WDR_MODE_BUILT_IN) {
                SAMPLE_PRT("not support wdr_mode[%d]!\n", sensor_info.wdr_mode);
                return XMEDIA_FAILURE;
            }

            vi_config->grp_info[vi_grp[i]].grp    = vi_grp[i];
            vi_config->grp_info[vi_grp[i]].grp_en = XMEDIA_TRUE;
            vi_config->grp_info[vi_grp[i]].grp_config.grp_type = XMEDIA_VI_GRP_TYPE_WDR;
            vi_config->grp_info[vi_grp[i]].grp_config.wdr_grp_config.pipe_id[0] = vi_pipe[i];
            vi_config->grp_info[vi_grp[i]].grp_config.wdr_grp_config.pipe_id[1] = -1;
            vi_config->grp_info[vi_grp[i]].grp_config.wdr_grp_config.wdr_mode   = sensor_info.wdr_mode;
            vi_config->grp_info[vi_grp[i]].grp_config.wdr_grp_config.cache_line = cache_line;
        }
    }

    // configure isp
    isp_config.bayer_fmt = XMEDIA_VIDEO_BAYER_FMT_RGGB;
    isp_config.fps = framerate;
    isp_config.mode_config.work_mode = XMEDIA_ISP_WORK_MODE_MASTER;
    isp_config.mode_config.master_mode.blend_stat_enable = XMEDIA_FALSE;
    isp_config.mode_config.master_mode.slave_num = 0;
    isp_config.pixel_fmt = sensor_info.pixel_format;
    isp_config.size.height = sensor_info.height;
    isp_config.size.width = sensor_info.width;
    isp_config.wdr_mode = sensor_info.wdr_mode;

    for (i = 0; i < vi_pipe_num; i++) {
        isp_param->pipe[i] = vi_pipe[i];
        isp_param->isp_info[i].isp_pipe_en = XMEDIA_TRUE;
        isp_param->isp_info[i].sensor_type = sensor_type;
        isp_param->isp_info[i].mirror = mirror;
        isp_param->isp_info[i].flip = flip;
        if (link_mode == SERDES_MODE) {
            isp_param->isp_info[i].serdes_enable = XMEDIA_TRUE;
            isp_param->isp_info[i].i2c_addr_en = XMEDIA_TRUE;
            isp_param->isp_info[i].i2c_addr = 0x62 + 2 * i;
        }

        if ((link_mode == SENSOR_MODE) && (vi_config->dev_bind_pipe[vi_dev0].pipe[1] == vi_pipe[i])) {
            isp_param->isp_info[i].sns_cfg.init_mode = XMEDIA_SENSOR_INIT_MODE_SKIP;
        }

        if (link_mode == SERDES_PC_MODE) {
            isp_param->isp_info[i].isp_sensor_en = XMEDIA_FALSE;
        } else {
            isp_param->isp_info[i].isp_sensor_en = XMEDIA_TRUE;
        }

        memcpy(&(isp_param->isp_info[i].isp_config), &isp_config, sizeof(xmedia_isp_config));
    }

    // configure serdes
    media_cfg.link_mode = link_mode;
    if (link_mode == SERDES_MODE) {
        media_cfg.serdes_cfg.work_mode = serdes_work_mode;
        media_cfg.serdes_cfg.chn_mask = chn_mask;
        media_cfg.serdes_cfg.i2c0 = SOC_I2C1;
        media_cfg.serdes_cfg.i2c1 = SOC_I2C5;
        media_cfg.serdes_cfg.sensor_type = sensor_type;
    }

    // configure vpss
    for (i = 0; i < vpss_pipe_num; i++) {
        vpss_cfg->vpss_main_cfg.pipe_info[i].pipe_en = XMEDIA_TRUE;
        vpss_cfg->vpss_main_cfg.pipe_info[i].pipe_no = vpss_pipe[i];
        vpss_cfg->vpss_sup_cfg[i].pic_size.width = sensor_info.width;
        vpss_cfg->vpss_sup_cfg[i].pic_size.height = sensor_info.height;
        vpss_cfg->vpss_sup_cfg[i].vpss_ichn = vpss_ichn;
        for (j = 0; j < vpss_ochn_num; j++) {
            vpss_chnl = vpss_ochn[j];
            vpss_cfg->vpss_main_cfg.pipe_info[i].chn_info[j].chn_en = XMEDIA_TRUE;
            vpss_cfg->vpss_main_cfg.pipe_info[i].chn_info[j].chn_no = vpss_chnl;
            vpss_cfg->vpss_sup_cfg[i].vpss_ochn_size[j].width = sensor_info.width;
            vpss_cfg->vpss_sup_cfg[i].vpss_ochn_size[j].height = sensor_info.height;
        }
    }
    // vi bind vpss
    for (i = 0; i < vpss_pipe_num; i++) {
        vpss_cfg->vpss_bind_cfg[i].bind_cfg_en = XMEDIA_TRUE;
        vpss_cfg->vpss_bind_cfg[i].src_chn.mod_id = MOD_ID_VI;
        vpss_cfg->vpss_bind_cfg[i].src_chn.dev_id = vi_pipe[i];
        vpss_cfg->vpss_bind_cfg[i].src_chn.chn_id = vi_chn;
        vpss_cfg->vpss_bind_cfg[i].dst_chn.mod_id = MOD_ID_VPSS;
        vpss_cfg->vpss_bind_cfg[i].dst_chn.dev_id = vpss_pipe[i];
        vpss_cfg->vpss_bind_cfg[i].dst_chn.chn_id = vpss_ichn;
    }

    if (output_mode & ONE_SCREEN_TWO_GRID) {
        // configure vo_dev0
        vo_dev_cfg = &media_cfg.vo_dev_cfg[0];
        vo_dev_cfg->vo_en = XMEDIA_TRUE;
        vo_dev_cfg->vo_dev = vo_dev0_no;
        vo_dev_cfg->vo_layer = vo_dev0_layer;
        vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev0_chn_num;
        memcpy(vo_dev_cfg->vo_chn_cfg.vo_chn, vo_dev0_chn, vo_dev0_chn_num * sizeof(xmedia_vo_chn));
        vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev0_chn_num;
        vo_dev_cfg->callback = sample_avm_set_vo_two_grid;
        vo_dev_cfg->vo_input.screen_type = sample_media_screen_type[0];
        vo_dev_cfg->vo_input.square_sort = vo_dev0_chn_num;
        vo_dev_cfg->vo_config.layer_config.part_mode = XMEDIA_VO_PARTITION_MODE_MULTI;
        vo_dev_cfg->vo_config.lowdelay_attr.enable = XMEDIA_TRUE;
        vo_dev_cfg->vo_config.lowdelay_attr.mode = XMEDIA_VO_LOW_DELAY_NORMAL;

        // vo bind vpss
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].bind_cfg_en = XMEDIA_TRUE;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.mod_id = MOD_ID_VPSS;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.dev_id = vpss_pipe[0];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.chn_id = vpss_ochn[0];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.mod_id = MOD_ID_VO;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.dev_id = vo_dev0_no;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.chn_id = vo_dev0_chn[0];

        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].bind_cfg_en = XMEDIA_TRUE;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.mod_id = MOD_ID_VPSS;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.dev_id = vpss_pipe[1];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.chn_id = vpss_ochn[0];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.mod_id = MOD_ID_VO;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.dev_id = vo_dev0_no;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.chn_id = vo_dev0_chn[1];

        // vpss-> vo_dev0 low delay
        vpss_cfg->vpss_main_cfg.pipe_info[0].chn_info[0].lowdelay_attr.enable = XMEDIA_TRUE;
        vpss_cfg->vpss_main_cfg.pipe_info[0].chn_info[0].lowdelay_attr.line_cnt = 16;
        vpss_cfg->vpss_main_cfg.pipe_info[1].chn_info[0].lowdelay_attr.enable = XMEDIA_TRUE;
        vpss_cfg->vpss_main_cfg.pipe_info[1].chn_info[0].lowdelay_attr.line_cnt = 16;
    } else if (output_mode & TWO_SCREENS_ONE_GRID) {
        vo_dev_cfg = &media_cfg.vo_dev_cfg[0];
        vo_dev_cfg->vo_en = XMEDIA_TRUE;
        vo_dev_cfg->vo_dev = vo_dev0_no;
        vo_dev_cfg->vo_layer = vo_dev0_layer;
        vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev0_chn_num;
        memcpy(vo_dev_cfg->vo_chn_cfg.vo_chn, vo_dev0_chn, vo_dev0_chn_num * sizeof(xmedia_vo_chn));
        vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev0_chn_num;
        vo_dev_cfg->callback = sample_avm_set_vo_two_grid;
        vo_dev_cfg->vo_input.screen_type = sample_media_screen_type[0];
        vo_dev_cfg->vo_input.square_sort = vo_dev0_chn_num;
        vo_dev_cfg->vo_config.layer_config.part_mode = XMEDIA_VO_PARTITION_MODE_MULTI;
        vo_dev_cfg->vo_config.lowdelay_attr.enable = XMEDIA_TRUE;
        vo_dev_cfg->vo_config.lowdelay_attr.mode = XMEDIA_VO_LOW_DELAY_NORMAL;

        // vo bind vpss
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].bind_cfg_en = XMEDIA_TRUE;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.mod_id = MOD_ID_VPSS;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.dev_id = vpss_pipe[0];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.chn_id = vpss_ochn[0];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.mod_id = MOD_ID_VO;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.dev_id = vo_dev0_no;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.chn_id = vo_dev0_chn[0];

        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].bind_cfg_en = XMEDIA_TRUE;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.mod_id = MOD_ID_VPSS;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.dev_id = vpss_pipe[0];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.chn_id = vpss_ochn[1];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.mod_id = MOD_ID_VO;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.dev_id = vo_dev0_no;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.chn_id = vo_dev0_chn[1];

        // vpss-> vo_dev0 low delay
        vpss_cfg->vpss_main_cfg.pipe_info[0].chn_info[0].lowdelay_attr.enable = XMEDIA_TRUE;
        vpss_cfg->vpss_main_cfg.pipe_info[0].chn_info[0].lowdelay_attr.line_cnt = 16;

        // configure vo_dev1
        vo_dev_cfg = &media_cfg.vo_dev_cfg[1];
        vo_dev_cfg->vo_en = XMEDIA_TRUE;
        vo_dev_cfg->vo_dev = vo_dev1_no;
        vo_dev_cfg->vo_layer = vo_dev1_layer;
        vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev1_chn_num;
        memcpy(vo_dev_cfg->vo_chn_cfg.vo_chn, vo_dev1_chn, vo_dev1_chn_num * sizeof(xmedia_vo_chn));
        vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev1_chn_num;
        vo_dev_cfg->vo_input.screen_type = sample_media_screen_type[1];
        vo_dev_cfg->vo_input.square_sort = vo_dev1_chn_num;
        vo_dev_cfg->vo_config.layer_config.part_mode = XMEDIA_VO_PARTITION_MODE_MULTI;
        vo_dev_cfg->vo_config.lowdelay_attr.enable = XMEDIA_TRUE;
        vo_dev_cfg->vo_config.lowdelay_attr.mode = XMEDIA_VO_LOW_DELAY_NORMAL;

        // vo bind vpss
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].bind_cfg_en = XMEDIA_TRUE;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.mod_id = MOD_ID_VPSS;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.dev_id = vpss_pipe[1];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.chn_id = vpss_ochn[0];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.mod_id = MOD_ID_VO;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.dev_id = vo_dev1_no;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.chn_id = vo_dev1_chn[0];

        // vpss-> vo_dev1 low delay
        vpss_cfg->vpss_main_cfg.pipe_info[1].chn_info[0].lowdelay_attr.enable = XMEDIA_TRUE;
        vpss_cfg->vpss_main_cfg.pipe_info[1].chn_info[0].lowdelay_attr.line_cnt = 16;
    }
    // configure vo_dev2
    vo_dev_cfg = &media_cfg.vo_dev_cfg[2];
    vo_dev_cfg->vo_en = XMEDIA_TRUE;
    vo_dev_cfg->vo_dev = vo_dev2_no;
    vo_dev_cfg->vo_layer = vo_dev2_layer;
    vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev2_chn_num;
    memcpy(vo_dev_cfg->vo_chn_cfg.vo_chn, vo_dev2_chn, vo_dev2_chn_num * sizeof(xmedia_vo_chn));
    vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev2_chn_num;
    vo_dev_cfg->callback = sample_avm_set_vo_two_grid;
    vo_dev_cfg->vo_input.screen_type = sample_media_screen_type[2];
    vo_dev_cfg->vo_input.square_sort = vo_dev2_chn_num;

    // vo bind vpss
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].bind_cfg_en = XMEDIA_TRUE;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.mod_id = MOD_ID_VPSS;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.dev_id = vpss_pipe[0];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.chn_id = vpss_ochn[0];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.mod_id = MOD_ID_VO;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.dev_id = vo_dev2_no;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.chn_id = vo_dev2_chn[0];

    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].bind_cfg_en = XMEDIA_TRUE;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.mod_id = MOD_ID_VPSS;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.dev_id = vpss_pipe[1];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.chn_id = vpss_ochn[0];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.mod_id = MOD_ID_VO;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.dev_id = vo_dev2_no;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.chn_id = vo_dev2_chn[1];

    // configure venc
    venc_cfg->framerate = framerate;
    venc_cfg->stream_cfg.live_enable = XMEDIA_TRUE;
    venc_cfg->stream_cfg.save_stream = XMEDIA_FALSE;
    venc_cfg->stream_cfg.save_jpeg = XMEDIA_FALSE;
    strcpy(venc_cfg->stream_cfg.save_path, ".");

    if (venc_cfg->stream_cfg.live_enable || venc_cfg->stream_cfg.save_stream || venc_cfg->stream_cfg.save_jpeg) {
        venc_cfg->venc_size[0].width = venc_size[0].width;
        venc_cfg->venc_size[0].height = venc_size[0].height;
        venc_cfg->venc_config.chn_info[0].venc_en = XMEDIA_TRUE;
        venc_cfg->venc_config.chn_info[0].venc_chn = venc_chn[0];
        venc_cfg->venc_config.chn_info[0].payload_type = PT_H265;
        venc_cfg->venc_config.chn_info[0].rc_mode = VENC_RC_MODE_H265CBR;

        // venc4 bind vo_dev2
        venc_cfg->venc_bind_cfg[0].bind_cfg_en = XMEDIA_TRUE;
        venc_cfg->venc_bind_cfg[0].src_chn.mod_id = MOD_ID_VO;
        venc_cfg->venc_bind_cfg[0].src_chn.dev_id = vo_dev2_no;
        venc_cfg->venc_bind_cfg[0].src_chn.chn_id = 0;
        venc_cfg->venc_bind_cfg[0].dst_chn.mod_id = MOD_ID_VENC;
        venc_cfg->venc_bind_cfg[0].dst_chn.dev_id = 0;
        venc_cfg->venc_bind_cfg[0].dst_chn.chn_id = venc_chn[0];
    }

    ret = sample_vcl_media_sys_init(sensor_num, &sensor_info, &media_cfg);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sys init failed !\n");
        return XMEDIA_FAILURE;
    }

    ret = sample_vcl_media_sys_start(&media_cfg);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("media sys start failed !\n");
        goto err_media_sys_init;
    }

    sample_vcl_err_recovery_init(&media_cfg);

    ret = sample_vehicle_crop_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("crop init failed !\n");
        goto err_media_sys_start;
    }

    ret = sample_vehicle_view_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("view init failed !\n");
        goto err_crop_init;
    }

    vo_dev_cfg = &media_cfg.vo_dev_cfg[0];

    g_vo_info.vo_dev_num = 1;
    g_vo_info.vo_dev_bind_info[0].screen_size.width = vo_dev_cfg->vo_config.layer_config.img_size.width;
    g_vo_info.vo_dev_bind_info[0].screen_size.height = vo_dev_cfg->vo_config.layer_config.img_size.height;
    g_vo_info.vo_dev_bind_info[0].vo_chn_num = vo_dev0_chn_num;
    for (i = 0; i < vo_dev0_chn_num; i++) {
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].vpss_pipe = vpss_pipe[i];
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].vpss_ochn = vpss_ochn[0];
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].vpss_pipe_w = sensor_info.width;
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].vpss_pipe_h = sensor_info.height;
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].view_rect.x = vo_dev_cfg->vo_config.chn_attr[i].out_rect.x;
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].view_rect.y = vo_dev_cfg->vo_config.chn_attr[i].out_rect.y;
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].view_rect.width = vo_dev_cfg->vo_config.chn_attr[i].out_rect.width;
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].view_rect.height = vo_dev_cfg->vo_config.chn_attr[i].out_rect.height;
    }

    pwm_param.pipe = vi_pipe[0];
    pwm_param.sensor_type = sensor_type;
    if (link_mode != SERDES_PC_MODE) {
        sample_vehicle_backlight_create_task(&pwm_param);
    }

    sample_avm_test_proc();

    PAUSE(g_force_exit);

    sample_vcl_err_recovery_exit();
    if (link_mode != SERDES_PC_MODE) {
        sample_vehicle_backlight_destroy_task();
    }
    sample_vehicle_view_exit();

err_crop_init:
    sample_vehicle_crop_exit();

err_media_sys_start:
    sample_vcl_media_sys_stop(&media_cfg);

err_media_sys_init:
    sample_vcl_media_sys_exit(&media_cfg);

    return ret;
}

xmedia_s32 sample_avm_two_mipi_two_grid(sample_vcl_link_mode link_mode)
{
    xmedia_s32 i, j;
    xmedia_s32 ret = XMEDIA_SUCCESS;

    xmedia_s32 vi_dev0 = 0;
    xmedia_s32 vi_dev1 = 2;
    xmedia_s32 vi_pipe_num = 2;
    xmedia_s32 vi_pipe[] = {0, 1};
    xmedia_s32 vi_chn = 0;
    xmedia_s32 vi_grp[] = {0, 1};
    xmedia_u32 cache_line = 0;
    xmedia_u32 phy_rate;

    xmedia_s32 sensor_type = sample_media_sensor_type[0];
    xmedia_s32 sensor_num = 2;
    xmedia_u32 framerate = 0;
    vi_sensor_info sensor_info = {0};
    xmedia_bool mirror = XMEDIA_FALSE;
    xmedia_bool flip = XMEDIA_FALSE;

    xmedia_s32 vpss_chnl = 0;
    xmedia_s32 vpss_pipe_num = 2;
    xmedia_s32 vpss_pipe[] = {0, 1};
    xmedia_s32 vpss_ichn = 0;
    xmedia_s32 vpss_ochn_num = 2;
    xmedia_s32 vpss_ochn[] = {0, 1};

    xmedia_s32 vo_dev0_no = 0;
    xmedia_s32 vo_dev0_layer = vo_dev0_no;
    xmedia_s32 vo_dev0_chn_num = 2;
    xmedia_vo_chn vo_dev0_chn[] = {0, 1};
    xmedia_s32 vo_dev1_no = 1;
    xmedia_s32 vo_dev1_layer = vo_dev1_no;
    xmedia_s32 vo_dev1_chn_num = 1;
    xmedia_vo_chn vo_dev1_chn[] = {0};
    xmedia_s32 vo_dev2_no = 2;
    xmedia_s32 vo_dev2_layer = vo_dev2_no;
    xmedia_s32 vo_dev2_chn_num = 2;
    xmedia_vo_chn vo_dev2_chn[] = {0, 1};

    xmedia_s32 venc_chn[] = {0};
    xmedia_video_size venc_size[] = {{1280, 720}};

    xmedia_u32 serdes_work_mode = 2;
    xmedia_u32 chn_mask = TWO_CHN_0_1;
    xmedia_char output_mode;

    sample_vcl_media_cfg media_cfg;
    sample_vi_config *vi_config = &media_cfg.vi_cfg.vi_config;
    sample_comm_video_param *video_param = &media_cfg.vi_cfg.video_param;
    sample_isp_param *isp_param = &media_cfg.isp_cfg.isp_param;
    xmedia_isp_config isp_config = {0};
    sample_vcl_vpss_cfg *vpss_cfg = &media_cfg.vpss_cfg;
    sample_vcl_vo_dev_cfg *vo_dev_cfg;
    sample_vcl_venc_cfg *venc_cfg = &media_cfg.venc_cfg;

    memset(&media_cfg, 0, sizeof(sample_vcl_media_cfg));

    media_cfg.work_mode = WORK_MODE_OFFLINE_OFFLINE;

    // get output mode
    output_mode = sample_avm_two_sensor_get_output_mode();

    for (i = 0; i < sensor_num; i++) {
        media_cfg.sensor_cfg[i].sensor_en = XMEDIA_TRUE;
        media_cfg.sensor_cfg[i].sensor_type = sample_media_sensor_type[i];
    }

    video_param->video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    video_param->pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    video_param->data_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    video_param->compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;

    sample_comm_vi_get_sensor_info(sensor_type, &sensor_info);
    sample_comm_vi_get_framerate_by_sensor(sensor_type, &framerate);
    if ((OMNIVISION_OX03F10_MIPI_3M_60FPS_14BIT_BUILT_IN == sensor_type) ||
        (OMNIVISION_OX03F10_MIPI_3M_60FPS_10BIT == sensor_type)) {
        framerate = 50;
    }

    // configure vi
    vi_config->dev_info[vi_dev0].dev_en = XMEDIA_TRUE;
    vi_config->dev_info[vi_dev0].dev_no = vi_dev0;
    vi_config->dev_info[vi_dev0].sensor_type = sensor_type;
    vi_config->dev_bind_pipe[vi_dev0].pipe[0] = vi_pipe[0];
    vi_config->dev_bind_pipe[vi_dev0].pipe[1] = -1;

    vi_config->dev_info[vi_dev1].dev_en = XMEDIA_TRUE;
    vi_config->dev_info[vi_dev1].dev_no = vi_dev1;
    vi_config->dev_info[vi_dev1].sensor_type = sensor_type;
    vi_config->dev_bind_pipe[vi_dev1].pipe[0] = vi_pipe[1];
    vi_config->dev_bind_pipe[vi_dev1].pipe[1] = -1;
    if (link_mode == SERDES_MODE || link_mode == SERDES_PC_MODE) {
        phy_rate = sample_avm_get_phy_rate(sensor_type);
        if (phy_rate == 0) {
            SAMPLE_PRT("can't find phy rate\n");
            return XMEDIA_FAILURE;
        }

        vi_config->dev_info[vi_dev0].mipi_phy_en = XMEDIA_TRUE;
        vi_config->dev_info[vi_dev0].mipi_phy_config.mipi_rate = phy_rate;
        vi_config->dev_info[vi_dev1].mipi_phy_en = XMEDIA_TRUE;
        vi_config->dev_info[vi_dev1].mipi_phy_config.mipi_rate = phy_rate;
    }

    for (i = 0; i < vi_pipe_num; i++) {
        vi_config->pipe_info[vi_pipe[i]].pipe_en = XMEDIA_TRUE;
        vi_config->pipe_info[vi_pipe[i]].pipe_no = vi_pipe[i];
        vi_config->pipe_info[vi_pipe[i]].lowdelay_attr.enable = XMEDIA_TRUE;
        vi_config->pipe_info[vi_pipe[i]].lowdelay_attr.line_cnt = sensor_info.height / 2;
        vi_config->pipe_info[vi_pipe[i]].chn_info[vi_chn].chn_en = XMEDIA_TRUE;
        vi_config->pipe_info[vi_pipe[i]].chn_info[vi_chn].chn_no = vi_chn;
        vi_config->pipe_info[vi_pipe[i]].chn_info[vi_chn].lowdelay_attr.enable = XMEDIA_TRUE;
        vi_config->pipe_info[vi_pipe[i]].chn_info[vi_chn].lowdelay_attr.line_cnt = 16;
        if (link_mode == SERDES_MODE || link_mode == SERDES_PC_MODE) {
            vi_config->pipe_info[vi_pipe[i]].vc_en = XMEDIA_TRUE;
            vi_config->pipe_info[vi_pipe[i]].vc_num = 0;
        }

        if (sample_avm_is_wdr_type(sensor_type) == XMEDIA_TRUE) {
            if (sensor_info.wdr_mode != XMEDIA_VIDEO_WDR_MODE_BUILT_IN) {
                SAMPLE_PRT("not support wdr_mode[%d]!\n", sensor_info.wdr_mode);
                return XMEDIA_FAILURE;
            }

            vi_config->grp_info[vi_grp[i]].grp    = vi_grp[i];
            vi_config->grp_info[vi_grp[i]].grp_en = XMEDIA_TRUE;
            vi_config->grp_info[vi_grp[i]].grp_config.grp_type = XMEDIA_VI_GRP_TYPE_WDR;
            vi_config->grp_info[vi_grp[i]].grp_config.wdr_grp_config.pipe_id[0] = vi_pipe[i];
            vi_config->grp_info[vi_grp[i]].grp_config.wdr_grp_config.pipe_id[1] = -1;
            vi_config->grp_info[vi_grp[i]].grp_config.wdr_grp_config.wdr_mode   = sensor_info.wdr_mode;
            vi_config->grp_info[vi_grp[i]].grp_config.wdr_grp_config.cache_line = cache_line;
        }
    }

    // configure isp
    isp_config.bayer_fmt = XMEDIA_VIDEO_BAYER_FMT_RGGB;
    isp_config.fps = framerate;
    isp_config.mode_config.work_mode = XMEDIA_ISP_WORK_MODE_MASTER;
    isp_config.mode_config.master_mode.blend_stat_enable = XMEDIA_FALSE;
    isp_config.mode_config.master_mode.slave_num = 0;
    isp_config.pixel_fmt = sensor_info.pixel_format;
    isp_config.size.height = sensor_info.height;
    isp_config.size.width = sensor_info.width;
    isp_config.wdr_mode = sensor_info.wdr_mode;

    for (i = 0; i < vi_pipe_num; i++) {
        isp_param->pipe[i] = vi_pipe[i];
        isp_param->isp_info[i].isp_pipe_en = XMEDIA_TRUE;
        isp_param->isp_info[i].sensor_type = sensor_type;
        isp_param->isp_info[i].mirror = mirror;
        isp_param->isp_info[i].flip = flip;
        if (link_mode == SERDES_MODE) {
            isp_param->isp_info[i].serdes_enable = XMEDIA_TRUE;
            isp_param->isp_info[i].i2c_addr_en = XMEDIA_TRUE;
            isp_param->isp_info[i].i2c_addr = 0x62 + 2 * i;
        }

        if (link_mode == SERDES_PC_MODE) {
            isp_param->isp_info[i].isp_sensor_en = XMEDIA_FALSE;
        } else {
            isp_param->isp_info[i].isp_sensor_en = XMEDIA_TRUE;
        }

        memcpy(&(isp_param->isp_info[i].isp_config), &isp_config, sizeof(xmedia_isp_config));
    }

    // configure serdes
    media_cfg.link_mode = link_mode;
    if (link_mode == SERDES_MODE) {
        media_cfg.serdes_cfg.work_mode = serdes_work_mode;
        media_cfg.serdes_cfg.chn_mask = chn_mask;
        media_cfg.serdes_cfg.i2c0 = SOC_I2C1;
        media_cfg.serdes_cfg.i2c1 = SOC_I2C5;
        media_cfg.serdes_cfg.sensor_type = sensor_type;
    }

    // configure vpss
    for (i = 0; i < vpss_pipe_num; i++) {
        vpss_cfg->vpss_main_cfg.pipe_info[i].pipe_en = XMEDIA_TRUE;
        vpss_cfg->vpss_main_cfg.pipe_info[i].pipe_no = vpss_pipe[i];
        vpss_cfg->vpss_sup_cfg[i].pic_size.width = sensor_info.width;
        vpss_cfg->vpss_sup_cfg[i].pic_size.height = sensor_info.height;
        vpss_cfg->vpss_sup_cfg[i].vpss_ichn = vpss_ichn;
        for (j = 0; j < vpss_ochn_num; j++) {
            vpss_chnl = vpss_ochn[j];
            vpss_cfg->vpss_main_cfg.pipe_info[i].chn_info[j].chn_en = XMEDIA_TRUE;
            vpss_cfg->vpss_main_cfg.pipe_info[i].chn_info[j].chn_no = vpss_chnl;
            vpss_cfg->vpss_sup_cfg[i].vpss_ochn_size[j].width = sensor_info.width;
            vpss_cfg->vpss_sup_cfg[i].vpss_ochn_size[j].height = sensor_info.height;
        }
    }

    // vi bind vpss
    for (i = 0; i < vpss_pipe_num; i++) {
        vpss_cfg->vpss_bind_cfg[i].bind_cfg_en = XMEDIA_TRUE;
        vpss_cfg->vpss_bind_cfg[i].src_chn.mod_id = MOD_ID_VI;
        vpss_cfg->vpss_bind_cfg[i].src_chn.dev_id = vi_pipe[i];
        vpss_cfg->vpss_bind_cfg[i].src_chn.chn_id = vi_chn;
        vpss_cfg->vpss_bind_cfg[i].dst_chn.mod_id = MOD_ID_VPSS;
        vpss_cfg->vpss_bind_cfg[i].dst_chn.dev_id = vpss_pipe[i];
        vpss_cfg->vpss_bind_cfg[i].dst_chn.chn_id = vpss_ichn;
    }

    if (output_mode & ONE_SCREEN_TWO_GRID) {
        // configure vo_dev0
        vo_dev_cfg = &media_cfg.vo_dev_cfg[0];
        vo_dev_cfg->vo_en = XMEDIA_TRUE;
        vo_dev_cfg->vo_dev = vo_dev0_no;
        vo_dev_cfg->vo_layer = vo_dev0_layer;
        vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev0_chn_num;
        memcpy(vo_dev_cfg->vo_chn_cfg.vo_chn, vo_dev0_chn, vo_dev0_chn_num * sizeof(xmedia_vo_chn));
        vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev0_chn_num;
        vo_dev_cfg->callback = sample_avm_set_vo_two_half_grid;
        vo_dev_cfg->vo_input.screen_type = sample_media_screen_type[0];
        vo_dev_cfg->vo_input.square_sort = vo_dev0_chn_num;
        vo_dev_cfg->vo_config.layer_config.part_mode = XMEDIA_VO_PARTITION_MODE_MULTI;
        vo_dev_cfg->vo_config.lowdelay_attr.enable = XMEDIA_TRUE;
        vo_dev_cfg->vo_config.lowdelay_attr.mode = XMEDIA_VO_LOW_DELAY_NORMAL;

        // vo bind vpss
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].bind_cfg_en = XMEDIA_TRUE;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.mod_id = MOD_ID_VPSS;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.dev_id = vpss_pipe[0];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.chn_id = vpss_ochn[0];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.mod_id = MOD_ID_VO;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.dev_id = vo_dev0_no;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.chn_id = vo_dev0_chn[0];

        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].bind_cfg_en = XMEDIA_TRUE;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.mod_id = MOD_ID_VPSS;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.dev_id = vpss_pipe[1];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.chn_id = vpss_ochn[0];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.mod_id = MOD_ID_VO;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.dev_id = vo_dev0_no;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.chn_id = vo_dev0_chn[1];

        // vpss-> vo_dev0 low delay
        vpss_cfg->vpss_main_cfg.pipe_info[0].chn_info[0].lowdelay_attr.enable = XMEDIA_TRUE;
        vpss_cfg->vpss_main_cfg.pipe_info[0].chn_info[0].lowdelay_attr.line_cnt = 16;
        vpss_cfg->vpss_main_cfg.pipe_info[1].chn_info[0].lowdelay_attr.enable = XMEDIA_TRUE;
        vpss_cfg->vpss_main_cfg.pipe_info[1].chn_info[0].lowdelay_attr.line_cnt = 16;
    } else if (output_mode & TWO_SCREENS_ONE_GRID) {
        vo_dev_cfg = &media_cfg.vo_dev_cfg[0];
        vo_dev_cfg->vo_en = XMEDIA_TRUE;
        vo_dev_cfg->vo_dev = vo_dev0_no;
        vo_dev_cfg->vo_layer = vo_dev0_layer;
        vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev0_chn_num;
        memcpy(vo_dev_cfg->vo_chn_cfg.vo_chn, vo_dev0_chn, vo_dev0_chn_num * sizeof(xmedia_vo_chn));
        vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev0_chn_num;
        vo_dev_cfg->callback = sample_avm_set_vo_two_grid;
        vo_dev_cfg->vo_input.screen_type = sample_media_screen_type[0];
        vo_dev_cfg->vo_input.square_sort = vo_dev0_chn_num;
        vo_dev_cfg->vo_config.layer_config.part_mode = XMEDIA_VO_PARTITION_MODE_MULTI;
        vo_dev_cfg->vo_config.lowdelay_attr.enable = XMEDIA_TRUE;
        vo_dev_cfg->vo_config.lowdelay_attr.mode = XMEDIA_VO_LOW_DELAY_NORMAL;

        // vo bind vpss
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].bind_cfg_en = XMEDIA_TRUE;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.mod_id = MOD_ID_VPSS;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.dev_id = vpss_pipe[0];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.chn_id = vpss_ochn[0];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.mod_id = MOD_ID_VO;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.dev_id = vo_dev0_no;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.chn_id = vo_dev0_chn[0];

        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].bind_cfg_en = XMEDIA_TRUE;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.mod_id = MOD_ID_VPSS;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.dev_id = vpss_pipe[0];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.chn_id = vpss_ochn[1];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.mod_id = MOD_ID_VO;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.dev_id = vo_dev0_no;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.chn_id = vo_dev0_chn[1];

        // vpss-> vo_dev0 low delay
        vpss_cfg->vpss_main_cfg.pipe_info[0].chn_info[0].lowdelay_attr.enable = XMEDIA_TRUE;
        vpss_cfg->vpss_main_cfg.pipe_info[0].chn_info[0].lowdelay_attr.line_cnt = 16;

        // configure vo_dev1
        vo_dev_cfg = &media_cfg.vo_dev_cfg[1];
        vo_dev_cfg->vo_en = XMEDIA_TRUE;
        vo_dev_cfg->vo_dev = vo_dev1_no;
        vo_dev_cfg->vo_layer = vo_dev1_layer;
        vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev1_chn_num;
        memcpy(vo_dev_cfg->vo_chn_cfg.vo_chn, vo_dev1_chn, vo_dev1_chn_num * sizeof(xmedia_vo_chn));
        vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev1_chn_num;
        vo_dev_cfg->vo_input.screen_type = sample_media_screen_type[1];
        vo_dev_cfg->vo_input.square_sort = vo_dev1_chn_num;
        vo_dev_cfg->vo_config.layer_config.part_mode = XMEDIA_VO_PARTITION_MODE_MULTI;
        vo_dev_cfg->vo_config.lowdelay_attr.enable = XMEDIA_TRUE;
        vo_dev_cfg->vo_config.lowdelay_attr.mode = XMEDIA_VO_LOW_DELAY_NORMAL;

        // vo bind vpss
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].bind_cfg_en = XMEDIA_TRUE;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.mod_id = MOD_ID_VPSS;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.dev_id = vpss_pipe[1];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.chn_id = vpss_ochn[0];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.mod_id = MOD_ID_VO;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.dev_id = vo_dev1_no;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.chn_id = vo_dev1_chn[0];

        // vpss-> vo_dev1 low delay
        vpss_cfg->vpss_main_cfg.pipe_info[1].chn_info[0].lowdelay_attr.enable = XMEDIA_TRUE;
        vpss_cfg->vpss_main_cfg.pipe_info[1].chn_info[0].lowdelay_attr.line_cnt = 16;
    }

    // configure vo_dev2
    vo_dev_cfg = &media_cfg.vo_dev_cfg[2];
    vo_dev_cfg->vo_en = XMEDIA_TRUE;
    vo_dev_cfg->vo_dev = vo_dev2_no;
    vo_dev_cfg->vo_layer = vo_dev2_layer;
    vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev2_chn_num;
    memcpy(vo_dev_cfg->vo_chn_cfg.vo_chn, vo_dev2_chn, vo_dev2_chn_num * sizeof(xmedia_vo_chn));
    vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev2_chn_num;
    vo_dev_cfg->callback = sample_avm_set_vo_two_half_grid;
    vo_dev_cfg->vo_input.screen_type = sample_media_screen_type[2];
    vo_dev_cfg->vo_input.square_sort = vo_dev2_chn_num;

    // vo bind vpss
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].bind_cfg_en = XMEDIA_TRUE;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.mod_id = MOD_ID_VPSS;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.dev_id = vpss_pipe[0];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.chn_id = vpss_ochn[0];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.mod_id = MOD_ID_VO;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.dev_id = vo_dev2_no;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.chn_id = vo_dev2_chn[0];

    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].bind_cfg_en = XMEDIA_TRUE;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.mod_id = MOD_ID_VPSS;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.dev_id = vpss_pipe[1];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.chn_id = vpss_ochn[0];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.mod_id = MOD_ID_VO;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.dev_id = vo_dev2_no;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.chn_id = vo_dev2_chn[1];

    // configure venc
    venc_cfg->framerate = framerate;
    venc_cfg->stream_cfg.live_enable = XMEDIA_TRUE;
    venc_cfg->stream_cfg.save_stream = XMEDIA_FALSE;
    venc_cfg->stream_cfg.save_jpeg = XMEDIA_FALSE;
    strcpy(venc_cfg->stream_cfg.save_path, ".");

    if (venc_cfg->stream_cfg.live_enable || venc_cfg->stream_cfg.save_stream || venc_cfg->stream_cfg.save_jpeg) {
        venc_cfg->venc_size[0].width = venc_size[0].width;
        venc_cfg->venc_size[0].height = venc_size[0].height;
        venc_cfg->venc_config.chn_info[0].venc_en = XMEDIA_TRUE;
        venc_cfg->venc_config.chn_info[0].venc_chn = venc_chn[0];
        venc_cfg->venc_config.chn_info[0].payload_type = PT_H265;
        venc_cfg->venc_config.chn_info[0].rc_mode = VENC_RC_MODE_H265CBR;

        // venc4 bind vo_dev2
        venc_cfg->venc_bind_cfg[0].bind_cfg_en = XMEDIA_TRUE;
        venc_cfg->venc_bind_cfg[0].src_chn.mod_id = MOD_ID_VO;
        venc_cfg->venc_bind_cfg[0].src_chn.dev_id = vo_dev2_no;
        venc_cfg->venc_bind_cfg[0].src_chn.chn_id = 0;
        venc_cfg->venc_bind_cfg[0].dst_chn.mod_id = MOD_ID_VENC;
        venc_cfg->venc_bind_cfg[0].dst_chn.dev_id = 0;
        venc_cfg->venc_bind_cfg[0].dst_chn.chn_id = venc_chn[0];
    }

    ret = sample_vcl_media_sys_init(sensor_num, &sensor_info, &media_cfg);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sys init failed !\n");
        return XMEDIA_FAILURE;
    }

    ret = sample_vcl_media_sys_start(&media_cfg);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("media sys start failed !\n");
        goto err_media_sys_init;
    }

    sample_vcl_err_recovery_init(&media_cfg);

    ret = sample_vehicle_crop_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("crop init failed !\n");
        goto err_media_sys_start;
    }

    ret = sample_vehicle_view_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("view init failed !\n");
        goto err_crop_init;
    }

    vo_dev_cfg = &media_cfg.vo_dev_cfg[0];

    g_vo_info.vo_dev_num = 1;
    g_vo_info.vo_dev_bind_info[0].screen_size.width = vo_dev_cfg->vo_config.layer_config.img_size.width;
    g_vo_info.vo_dev_bind_info[0].screen_size.height = vo_dev_cfg->vo_config.layer_config.img_size.height;
    g_vo_info.vo_dev_bind_info[0].vo_chn_num = vo_dev0_chn_num;
    for (i = 0; i < vo_dev0_chn_num; i++) {
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].vpss_pipe = vpss_pipe[i];
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].vpss_ochn = vpss_ochn[0];
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].vpss_pipe_w = sensor_info.width;
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].vpss_pipe_h = sensor_info.height;
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].view_rect.x = vo_dev_cfg->vo_config.chn_attr[i].out_rect.x;
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].view_rect.y = vo_dev_cfg->vo_config.chn_attr[i].out_rect.y;
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].view_rect.width = vo_dev_cfg->vo_config.chn_attr[i].out_rect.width;
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].view_rect.height = vo_dev_cfg->vo_config.chn_attr[i].out_rect.height;
    }

    sample_avm_test_proc();

    PAUSE(g_force_exit);

    sample_vcl_err_recovery_exit();
    sample_vehicle_view_exit();

err_crop_init:
    sample_vehicle_crop_exit();

err_media_sys_start:
    sample_vcl_media_sys_stop(&media_cfg);

err_media_sys_init:
    sample_vcl_media_sys_exit(&media_cfg);

    return ret;
}

xmedia_s32 sample_avm_two_mipi_four_grid(sample_vcl_link_mode link_mode)
{
    xmedia_s32 i, j;
    xmedia_s32 ret = XMEDIA_SUCCESS;

    xmedia_s32 vi_dev0 = 0;
    xmedia_s32 vi_dev1 = 2;
    xmedia_s32 vi_pipe_num = 4;
    xmedia_s32 vi_pipe[] = {0, 1, 2, 3};
    xmedia_s32 vi_chn = 0;
    xmedia_s32 vi_grp[] = {0, 1, 2, 3};
    xmedia_u32 cache_line = 0;
    xmedia_u32 phy_rate;

    xmedia_s32 sensor_type = sample_media_sensor_type[0];
    xmedia_s32 sensor_num = 4;
    xmedia_u32 framerate = 0;
    vi_sensor_info sensor_info = {0};
    xmedia_bool mirror = XMEDIA_FALSE;
    xmedia_bool flip = XMEDIA_FALSE;

    xmedia_s32 vpss_chnl = 0;
    xmedia_s32 vpss_pipe_num = 4;
    xmedia_s32 vpss_pipe[] = {0, 1, 2, 3};
    xmedia_s32 vpss_ichn = 0;
    xmedia_s32 vpss_ochn_num = 1;
    xmedia_s32 vpss_ochn[] = {0};

    xmedia_s32 venc_chnl = 0;
    xmedia_s32 venc_chn_cnt = 4;
    xmedia_s32 venc_chn[] = {0, 1, 2, 3, 4};
    xmedia_video_size venc_size[] = {{1280, 720}, {1280, 720}, {1280, 720},
                                      {1280, 720}, {1280, 720}};

    xmedia_s32 vo_dev0_no = 0;
    xmedia_s32 vo_dev0_layer = vo_dev0_no;
    xmedia_s32 vo_dev0_chn_num = 4;
    xmedia_vo_chn vo_dev0_chn[] = {0, 1, 2, 3};
    xmedia_s32 vo_dev1_no = 1;
    xmedia_s32 vo_dev1_layer = vo_dev1_no;
    xmedia_s32 vo_dev1_chn_num = 3;
    xmedia_s32 vo_dev1_chn[] = {0, 1, 2};
    xmedia_s32 vo_dev2_no = 2;
    xmedia_s32 vo_dev2_layer = vo_dev2_no;
    xmedia_s32 vo_dev2_chn_num = 3;
    xmedia_vo_chn vo_dev2_chn[] = {0, 1, 2};

    xmedia_u32 serdes_work_mode = 3;
    xmedia_u32 chn_mask = FOUR_CHN_0_3;
    xmedia_char output_mode;

    sample_vcl_media_cfg media_cfg;
    sample_vi_config *vi_config = &media_cfg.vi_cfg.vi_config;
    sample_comm_video_param *video_param = &media_cfg.vi_cfg.video_param;
    sample_isp_param *isp_param = &media_cfg.isp_cfg.isp_param;
    xmedia_isp_config isp_config = {0};
    sample_vcl_vpss_cfg *vpss_cfg = &media_cfg.vpss_cfg;
    sample_vcl_vo_dev_cfg *vo_dev_cfg;
    sample_vcl_venc_cfg *venc_cfg = &media_cfg.venc_cfg;

    memset(&media_cfg, 0, sizeof(sample_vcl_media_cfg));

    media_cfg.work_mode = WORK_MODE_OFFLINE_OFFLINE;

    // get output mode
    output_mode = sample_avm_four_grid_get_output_mode();

    for (i = 0; i < sensor_num; i++) {
        media_cfg.sensor_cfg[i].sensor_en = XMEDIA_TRUE;
        media_cfg.sensor_cfg[i].sensor_type = sample_media_sensor_type[i];
    }

    video_param->video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    video_param->pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    video_param->data_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    video_param->compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;

    sample_comm_vi_get_sensor_info(sensor_type, &sensor_info);
    sample_comm_vi_get_framerate_by_sensor(sensor_type, &framerate);
    if ((OMNIVISION_OX03F10_MIPI_3M_60FPS_14BIT_BUILT_IN == sensor_type) ||
        (OMNIVISION_OX03F10_MIPI_3M_60FPS_10BIT == sensor_type)) {
        framerate = 30;
    }

    // configure vi
    vi_config->dev_info[vi_dev0].dev_en = XMEDIA_TRUE;
    vi_config->dev_info[vi_dev0].dev_no = vi_dev0;
    vi_config->dev_info[vi_dev0].sensor_type = sensor_type;
    vi_config->dev_bind_pipe[vi_dev0].pipe[0] = vi_pipe[0];
    vi_config->dev_bind_pipe[vi_dev0].pipe[1] = vi_pipe[1];

    vi_config->dev_info[vi_dev1].dev_en = XMEDIA_TRUE;
    vi_config->dev_info[vi_dev1].dev_no = vi_dev1;
    vi_config->dev_info[vi_dev1].sensor_type = sensor_type;
    vi_config->dev_bind_pipe[vi_dev1].pipe[0] = vi_pipe[2];
    vi_config->dev_bind_pipe[vi_dev1].pipe[1] = vi_pipe[3];
    if (link_mode == SERDES_MODE || link_mode == SERDES_PC_MODE) {
        phy_rate = sample_avm_get_phy_rate(sensor_type);
        if (phy_rate == 0) {
            SAMPLE_PRT("can't find phy rate\n");
            return XMEDIA_FAILURE;
        }

        vi_config->dev_info[vi_dev0].mipi_phy_en = XMEDIA_TRUE;
        vi_config->dev_info[vi_dev0].mipi_phy_config.mipi_rate = phy_rate;
        vi_config->dev_info[vi_dev1].mipi_phy_en = XMEDIA_TRUE;
        vi_config->dev_info[vi_dev1].mipi_phy_config.mipi_rate = phy_rate;
    }

    for (i = 0; i < vi_pipe_num; i++) {
        vi_config->pipe_info[vi_pipe[i]].pipe_en = XMEDIA_TRUE;
        vi_config->pipe_info[vi_pipe[i]].pipe_no = vi_pipe[i];
        vi_config->pipe_info[vi_pipe[i]].chn_info[vi_chn].chn_en = XMEDIA_TRUE;
        vi_config->pipe_info[vi_pipe[i]].chn_info[vi_chn].chn_no = vi_chn;
        if (link_mode == SERDES_MODE || link_mode == SERDES_PC_MODE) {
            vi_config->pipe_info[vi_pipe[i]].vc_en = XMEDIA_TRUE;
            vi_config->pipe_info[vi_pipe[i]].vc_num = i % 2;
        }

        if (sample_avm_is_wdr_type(sensor_type) == XMEDIA_TRUE) {
            if (sensor_info.wdr_mode != XMEDIA_VIDEO_WDR_MODE_BUILT_IN) {
                SAMPLE_PRT("not support wdr_mode[%d]!\n", sensor_info.wdr_mode);
                return XMEDIA_FAILURE;
            }

            vi_config->grp_info[vi_grp[i]].grp    = vi_grp[i];
            vi_config->grp_info[vi_grp[i]].grp_en = XMEDIA_TRUE;
            vi_config->grp_info[vi_grp[i]].grp_config.grp_type = XMEDIA_VI_GRP_TYPE_WDR;
            vi_config->grp_info[vi_grp[i]].grp_config.wdr_grp_config.pipe_id[0] = vi_pipe[i];
            vi_config->grp_info[vi_grp[i]].grp_config.wdr_grp_config.pipe_id[1] = -1;
            vi_config->grp_info[vi_grp[i]].grp_config.wdr_grp_config.wdr_mode   = sensor_info.wdr_mode;
            vi_config->grp_info[vi_grp[i]].grp_config.wdr_grp_config.cache_line = cache_line;
        }
    }

    // configure isp
    isp_config.bayer_fmt = XMEDIA_VIDEO_BAYER_FMT_RGGB;
    isp_config.fps = framerate;
    isp_config.mode_config.work_mode = XMEDIA_ISP_WORK_MODE_MASTER;
    isp_config.mode_config.master_mode.blend_stat_enable = XMEDIA_FALSE;
    isp_config.mode_config.master_mode.slave_num = 0;
    isp_config.pixel_fmt = sensor_info.pixel_format;
    isp_config.size.height = sensor_info.height;
    isp_config.size.width = sensor_info.width;
    isp_config.wdr_mode = sensor_info.wdr_mode;

    for (i = 0; i < vi_pipe_num; i++) {
        isp_param->pipe[i] = vi_pipe[i];
        isp_param->isp_info[i].isp_pipe_en = XMEDIA_TRUE;
        isp_param->isp_info[i].sensor_type = sensor_type;
        isp_param->isp_info[i].mirror = mirror;
        isp_param->isp_info[i].flip = flip;
        if (link_mode == SERDES_MODE) {
            isp_param->isp_info[i].serdes_enable = XMEDIA_TRUE;
            isp_param->isp_info[i].i2c_addr_en = XMEDIA_TRUE;
            isp_param->isp_info[i].i2c_addr = 0x62 + 2 * i;
        }

        if ((link_mode == SENSOR_MODE) && ((vi_config->dev_bind_pipe[vi_dev0].pipe[1] == vi_pipe[i]) || (vi_config->dev_bind_pipe[vi_dev1].pipe[1] == vi_pipe[i]))) {
            isp_param->isp_info[i].sns_cfg.init_mode = XMEDIA_SENSOR_INIT_MODE_SKIP;
        }

        if (link_mode == SERDES_PC_MODE) {
            isp_param->isp_info[i].isp_sensor_en = XMEDIA_FALSE;
        } else {
            isp_param->isp_info[i].isp_sensor_en = XMEDIA_TRUE;
        }

        memcpy(&(isp_param->isp_info[i].isp_config), &isp_config, sizeof(xmedia_isp_config));
    }

    // configure serdes
    media_cfg.link_mode = link_mode;
    if (link_mode == SERDES_MODE) {
        media_cfg.serdes_cfg.work_mode = serdes_work_mode;
        media_cfg.serdes_cfg.chn_mask = chn_mask;
        media_cfg.serdes_cfg.i2c0 = SOC_I2C1;
        media_cfg.serdes_cfg.i2c1 = SOC_I2C5;
        media_cfg.serdes_cfg.sensor_type = sensor_type;
    }

    // configure vpss
    for (i = 0; i < vpss_pipe_num; i++) {
        vpss_cfg->vpss_main_cfg.pipe_info[i].pipe_en = XMEDIA_TRUE;
        vpss_cfg->vpss_main_cfg.pipe_info[i].pipe_no = vpss_pipe[i];
        vpss_cfg->vpss_sup_cfg[i].pic_size.width = sensor_info.width;
        vpss_cfg->vpss_sup_cfg[i].pic_size.height = sensor_info.height;
        vpss_cfg->vpss_sup_cfg[i].vpss_ichn = vpss_ichn;
        for (j = 0; j < vpss_ochn_num; j++) {
            vpss_chnl = vpss_ochn[j];
            vpss_cfg->vpss_main_cfg.pipe_info[i].chn_info[j].chn_en = XMEDIA_TRUE;
            vpss_cfg->vpss_main_cfg.pipe_info[i].chn_info[j].chn_no = vpss_chnl;
            vpss_cfg->vpss_sup_cfg[i].vpss_ochn_size[j].width = sensor_info.width;
            vpss_cfg->vpss_sup_cfg[i].vpss_ochn_size[j].height = sensor_info.height;
        }
    }

    // vi bind vpss
    for (i = 0; i < vpss_pipe_num; i++) {
        vpss_cfg->vpss_bind_cfg[i].bind_cfg_en = XMEDIA_TRUE;
        vpss_cfg->vpss_bind_cfg[i].src_chn.mod_id = MOD_ID_VI;
        vpss_cfg->vpss_bind_cfg[i].src_chn.dev_id = vi_pipe[i];
        vpss_cfg->vpss_bind_cfg[i].src_chn.chn_id = vi_chn;
        vpss_cfg->vpss_bind_cfg[i].dst_chn.mod_id = MOD_ID_VPSS;
        vpss_cfg->vpss_bind_cfg[i].dst_chn.dev_id = vpss_pipe[i];
        vpss_cfg->vpss_bind_cfg[i].dst_chn.chn_id = vpss_ichn;
    }

    // configure vo_dev0
    vo_dev_cfg = &media_cfg.vo_dev_cfg[0];
    vo_dev_cfg->vo_en = XMEDIA_TRUE;
    vo_dev_cfg->vo_dev = vo_dev0_no;
    vo_dev_cfg->vo_layer = vo_dev0_layer;
    vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev0_chn_num;
    memcpy(vo_dev_cfg->vo_chn_cfg.vo_chn, vo_dev0_chn, vo_dev0_chn_num * sizeof(xmedia_vo_chn));
    vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev0_chn_num;
    vo_dev_cfg->callback = sample_avm_set_vo_four_grid;
    vo_dev_cfg->vo_input.screen_type = sample_media_screen_type[0];
    vo_dev_cfg->vo_input.square_sort = vo_dev0_chn_num;
    vo_dev_cfg->vo_config.layer_config.part_mode = XMEDIA_VO_PARTITION_MODE_MULTI;
    vo_dev_cfg->vo_config.lowdelay_attr.enable = XMEDIA_TRUE;
    vo_dev_cfg->vo_config.lowdelay_attr.mode = XMEDIA_VO_LOW_DELAY_NORMAL;

    // vo bind vpss
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].bind_cfg_en = XMEDIA_TRUE;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.mod_id = MOD_ID_VPSS;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.dev_id = vpss_pipe[0];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.chn_id = vpss_ochn[0];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.mod_id = MOD_ID_VO;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.dev_id = vo_dev0_no;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.chn_id = vo_dev0_chn[0];

    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].bind_cfg_en = XMEDIA_TRUE;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.mod_id = MOD_ID_VPSS;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.dev_id = vpss_pipe[1];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.chn_id = vpss_ochn[0];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.mod_id = MOD_ID_VO;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.dev_id = vo_dev0_no;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.chn_id = vo_dev0_chn[1];

    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[2].bind_cfg_en = XMEDIA_TRUE;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[2].src_chn.mod_id = MOD_ID_VPSS;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[2].src_chn.dev_id = vpss_pipe[2];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[2].src_chn.chn_id = vpss_ochn[0];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[2].dst_chn.mod_id = MOD_ID_VO;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[2].dst_chn.dev_id = vo_dev0_no;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[2].dst_chn.chn_id = vo_dev0_chn[2];

    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[3].bind_cfg_en = XMEDIA_TRUE;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[3].src_chn.mod_id = MOD_ID_VPSS;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[3].src_chn.dev_id = vpss_pipe[3];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[3].src_chn.chn_id = vpss_ochn[0];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[3].dst_chn.mod_id = MOD_ID_VO;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[3].dst_chn.dev_id = vo_dev0_no;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[3].dst_chn.chn_id = vo_dev0_chn[3];

    // vpss-> vo_dev0 low delay
    vpss_cfg->vpss_main_cfg.pipe_info[0].chn_info[0].lowdelay_attr.enable = XMEDIA_TRUE;
    vpss_cfg->vpss_main_cfg.pipe_info[0].chn_info[0].lowdelay_attr.line_cnt = 16;
    vpss_cfg->vpss_main_cfg.pipe_info[1].chn_info[0].lowdelay_attr.enable = XMEDIA_TRUE;
    vpss_cfg->vpss_main_cfg.pipe_info[1].chn_info[0].lowdelay_attr.line_cnt = 16;
    vpss_cfg->vpss_main_cfg.pipe_info[2].chn_info[0].lowdelay_attr.enable = XMEDIA_TRUE;
    vpss_cfg->vpss_main_cfg.pipe_info[2].chn_info[0].lowdelay_attr.line_cnt = 16;
    vpss_cfg->vpss_main_cfg.pipe_info[3].chn_info[0].lowdelay_attr.enable = XMEDIA_TRUE;
    vpss_cfg->vpss_main_cfg.pipe_info[3].chn_info[0].lowdelay_attr.line_cnt = 16;

    // configure vo_dev1
    if (output_mode & TWO_SCREENS) {
        vo_dev_cfg = &media_cfg.vo_dev_cfg[1];
        vo_dev_cfg->vo_en = XMEDIA_TRUE;
        vo_dev_cfg->vo_dev = vo_dev1_no;
        vo_dev_cfg->vo_layer = vo_dev1_layer;
        vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev1_chn_num;
        memcpy(vo_dev_cfg->vo_chn_cfg.vo_chn, vo_dev1_chn, vo_dev1_chn_num * sizeof(xmedia_vo_chn));
        vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev1_chn_num;
        vo_dev_cfg->callback = sample_avm_set_vo_three_grid;
        vo_dev_cfg->vo_input.screen_type = sample_media_screen_type[1];
        vo_dev_cfg->vo_input.square_sort = vo_dev1_chn_num;
        vo_dev_cfg->vo_config.layer_config.part_mode = XMEDIA_VO_PARTITION_MODE_MULTI;
        vo_dev_cfg->vo_config.lowdelay_attr.enable = XMEDIA_TRUE;
        vo_dev_cfg->vo_config.lowdelay_attr.mode = XMEDIA_VO_LOW_DELAY_NORMAL;

        // vo bind vpss
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].bind_cfg_en = XMEDIA_TRUE;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.mod_id = MOD_ID_VPSS;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.dev_id = vpss_pipe[0];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.chn_id = vpss_ochn[0];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.mod_id = MOD_ID_VO;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.dev_id = vo_dev1_no;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.chn_id = vo_dev1_chn[0];

        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].bind_cfg_en = XMEDIA_TRUE;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.mod_id = MOD_ID_VPSS;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.dev_id = vpss_pipe[1];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.chn_id = vpss_ochn[0];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.mod_id = MOD_ID_VO;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.dev_id = vo_dev1_no;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.chn_id = vo_dev1_chn[1];

        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[2].bind_cfg_en = XMEDIA_TRUE;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[2].src_chn.mod_id = MOD_ID_VPSS;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[2].src_chn.dev_id = vpss_pipe[3];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[2].src_chn.chn_id = vpss_ochn[0];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[2].dst_chn.mod_id = MOD_ID_VO;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[2].dst_chn.dev_id = vo_dev1_no;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[2].dst_chn.chn_id = vo_dev1_chn[2];

        // vpss-> vo_dev0 low delay
        vpss_cfg->vpss_main_cfg.pipe_info[0].chn_info[0].lowdelay_attr.enable = XMEDIA_TRUE;
        vpss_cfg->vpss_main_cfg.pipe_info[0].chn_info[0].lowdelay_attr.line_cnt = 16;
        vpss_cfg->vpss_main_cfg.pipe_info[1].chn_info[0].lowdelay_attr.enable = XMEDIA_TRUE;
        vpss_cfg->vpss_main_cfg.pipe_info[1].chn_info[0].lowdelay_attr.line_cnt = 16;
        vpss_cfg->vpss_main_cfg.pipe_info[3].chn_info[0].lowdelay_attr.enable = XMEDIA_TRUE;
        vpss_cfg->vpss_main_cfg.pipe_info[3].chn_info[0].lowdelay_attr.line_cnt = 16;
    }

    // configure vo_dev2
    if (output_mode & ONE_SCREEN_AND_ECNCODING) {
        vo_dev_cfg = &media_cfg.vo_dev_cfg[2];
        vo_dev_cfg->vo_en = XMEDIA_TRUE;
        vo_dev_cfg->vo_dev = vo_dev2_no;
        vo_dev_cfg->vo_layer = vo_dev2_layer;
        vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev2_chn_num;
        memcpy(vo_dev_cfg->vo_chn_cfg.vo_chn, vo_dev2_chn, vo_dev2_chn_num * sizeof(xmedia_vo_chn));
        vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev2_chn_num;
        vo_dev_cfg->callback = sample_avm_set_vo_three_grid;
        vo_dev_cfg->vo_input.screen_type = sample_media_screen_type[2];
        vo_dev_cfg->vo_input.square_sort = vo_dev2_chn_num;

        // vo bind vpss
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].bind_cfg_en = XMEDIA_TRUE;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.mod_id = MOD_ID_VPSS;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.dev_id = vpss_pipe[0];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.chn_id = vpss_ochn[0];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.mod_id = MOD_ID_VO;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.dev_id = vo_dev2_no;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.chn_id = vo_dev2_chn[0];

        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].bind_cfg_en = XMEDIA_TRUE;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.mod_id = MOD_ID_VPSS;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.dev_id = vpss_pipe[1];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].src_chn.chn_id = vpss_ochn[0];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.mod_id = MOD_ID_VO;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.dev_id = vo_dev2_no;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[1].dst_chn.chn_id = vo_dev2_chn[1];

        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[2].bind_cfg_en = XMEDIA_TRUE;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[2].src_chn.mod_id = MOD_ID_VPSS;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[2].src_chn.dev_id = vpss_pipe[3];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[2].src_chn.chn_id = vpss_ochn[0];
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[2].dst_chn.mod_id = MOD_ID_VO;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[2].dst_chn.dev_id = vo_dev2_no;
        vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[2].dst_chn.chn_id = vo_dev2_chn[2];

        // vpss-> vo_dev0 low delay
        vpss_cfg->vpss_main_cfg.pipe_info[0].chn_info[0].lowdelay_attr.enable = XMEDIA_TRUE;
        vpss_cfg->vpss_main_cfg.pipe_info[0].chn_info[0].lowdelay_attr.line_cnt = 16;
        vpss_cfg->vpss_main_cfg.pipe_info[1].chn_info[0].lowdelay_attr.enable = XMEDIA_TRUE;
        vpss_cfg->vpss_main_cfg.pipe_info[1].chn_info[0].lowdelay_attr.line_cnt = 16;
        vpss_cfg->vpss_main_cfg.pipe_info[3].chn_info[0].lowdelay_attr.enable = XMEDIA_TRUE;
        vpss_cfg->vpss_main_cfg.pipe_info[3].chn_info[0].lowdelay_attr.line_cnt = 16;
    }

    venc_cfg->framerate = framerate;
    venc_cfg->stream_cfg.live_enable = XMEDIA_TRUE;
    venc_cfg->stream_cfg.save_stream = XMEDIA_FALSE;
    venc_cfg->stream_cfg.save_jpeg = XMEDIA_FALSE;
    strcpy(venc_cfg->stream_cfg.save_path, ".");

    if (venc_cfg->stream_cfg.live_enable || venc_cfg->stream_cfg.save_stream || venc_cfg->stream_cfg.save_jpeg) {
        // configure venc0~3
        for (i = 0; i < venc_chn_cnt; i++) {
            venc_chnl = venc_chn[i];
            venc_cfg->venc_size[i].width = venc_size[i].width;
            venc_cfg->venc_size[i].height = venc_size[i].height;
            venc_cfg->venc_config.chn_info[i].venc_en = XMEDIA_TRUE;
            venc_cfg->venc_config.chn_info[i].venc_chn = venc_chnl;
            venc_cfg->venc_config.chn_info[i].payload_type = PT_H265;
            venc_cfg->venc_config.chn_info[i].rc_mode = VENC_RC_MODE_H265CBR;
            // venc bind vpss
            venc_cfg->venc_bind_cfg[i].bind_cfg_en = XMEDIA_TRUE;
            venc_cfg->venc_bind_cfg[i].src_chn.mod_id = MOD_ID_VPSS;
            venc_cfg->venc_bind_cfg[i].src_chn.dev_id = vpss_pipe[i];
            venc_cfg->venc_bind_cfg[i].src_chn.chn_id = vpss_ochn[0];
            venc_cfg->venc_bind_cfg[i].dst_chn.mod_id = MOD_ID_VENC;
            venc_cfg->venc_bind_cfg[i].dst_chn.dev_id = 0;
            venc_cfg->venc_bind_cfg[i].dst_chn.chn_id = venc_chnl;
        }

        // configure venc4
        if (output_mode & ONE_SCREEN_AND_ECNCODING) {
            xmedia_s32 tmp = venc_chn_cnt + 1;

            venc_cfg->venc_size[tmp].width = venc_size[4].width;
            venc_cfg->venc_size[tmp].height = venc_size[4].height;
            venc_cfg->venc_config.chn_info[tmp].venc_en = XMEDIA_TRUE;
            venc_cfg->venc_config.chn_info[tmp].venc_chn = venc_chn[4];
            venc_cfg->venc_config.chn_info[tmp].payload_type = PT_H265;
            venc_cfg->venc_config.chn_info[tmp].rc_mode = VENC_RC_MODE_H265CBR;
            // venc4 bind vo_dev2
            venc_cfg->venc_bind_cfg[tmp].bind_cfg_en = XMEDIA_TRUE;
            venc_cfg->venc_bind_cfg[tmp].src_chn.mod_id = MOD_ID_VO;
            venc_cfg->venc_bind_cfg[tmp].src_chn.dev_id = vo_dev2_no;
            venc_cfg->venc_bind_cfg[tmp].src_chn.chn_id = 0;
            venc_cfg->venc_bind_cfg[tmp].dst_chn.mod_id = MOD_ID_VENC;
            venc_cfg->venc_bind_cfg[tmp].dst_chn.dev_id = 0;
            venc_cfg->venc_bind_cfg[tmp].dst_chn.chn_id = venc_chn[4];
        }
    }

    ret = sample_vcl_media_sys_init(sensor_num, &sensor_info, &media_cfg);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sys init failed !\n");
        return XMEDIA_FAILURE;
    }

    ret = sample_vcl_media_sys_start(&media_cfg);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("media sys start failed !\n");
        goto err_media_sys_init;
    }

    sample_vcl_err_recovery_init(&media_cfg);

    ret = sample_vehicle_crop_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("crop init failed !\n");
        goto err_media_sys_start;
    }

    ret = sample_vehicle_view_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("view init failed !\n");
        goto err_crop_init;
    }

    vo_dev_cfg = &media_cfg.vo_dev_cfg[0];

    g_vo_info.vo_dev_num = 1;
    g_vo_info.vo_dev_bind_info[0].screen_size.width = vo_dev_cfg->vo_config.layer_config.img_size.width;
    g_vo_info.vo_dev_bind_info[0].screen_size.height = vo_dev_cfg->vo_config.layer_config.img_size.height;
    g_vo_info.vo_dev_bind_info[0].vo_chn_num = vo_dev0_chn_num;
    for (i = 0; i < vo_dev0_chn_num; i++) {
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].vpss_pipe = vpss_pipe[i];
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].vpss_ochn = vpss_ochn[0];
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].vpss_pipe_w = sensor_info.width;
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].vpss_pipe_h = sensor_info.height;
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].view_rect.x = vo_dev_cfg->vo_config.chn_attr[i].out_rect.x;
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].view_rect.y = vo_dev_cfg->vo_config.chn_attr[i].out_rect.y;
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].view_rect.width = vo_dev_cfg->vo_config.chn_attr[i].out_rect.width;
        g_vo_info.vo_dev_bind_info[0].vo_chn_bind_info[i].view_rect.height = vo_dev_cfg->vo_config.chn_attr[i].out_rect.height;
    }

    sample_avm_test_proc();

    PAUSE(g_force_exit);

    sample_vcl_err_recovery_exit();
    sample_vehicle_view_exit();

err_crop_init:
    sample_vehicle_crop_exit();

err_media_sys_start:
    sample_vcl_media_sys_stop(&media_cfg);

err_media_sys_init:
    sample_vcl_media_sys_exit(&media_cfg);

    return ret;
}

xmedia_s32 sample_avm_venc_slice_lowdelay(xmedia_s32 link_mode)
{
    xmedia_s32 i, j;
    xmedia_s32 ret = XMEDIA_SUCCESS;

    xmedia_s32 vi_dev0 = 0;
    xmedia_s32 vi_pipe = 0;
    xmedia_s32 vi_chn = 0;
    xmedia_s32 vi_grp = 0;
    xmedia_u32 cache_line = 0;
    xmedia_u32 phy_rate;

    xmedia_s32 sensor_type = sample_media_sensor_type[0];
    xmedia_s32 sensor_num = 1;
    xmedia_u32 framerate = 0;
    vi_sensor_info sensor_info = {0};
    xmedia_bool mirror = XMEDIA_FALSE;
    xmedia_bool flip = XMEDIA_FALSE;

    xmedia_s32 vpss_chnl = 0;
    xmedia_s32 vpss_pipe_num = 1;
    xmedia_s32 vpss_pipe[] = {0};
    xmedia_s32 vpss_ichn = 0;
    xmedia_s32 vpss_ochn_num = 1;
    xmedia_s32 vpss_ochn[] = {0};

    xmedia_s32 venc_chn[] = {0};

    xmedia_u32 serdes_work_mode = 0;
    xmedia_u32 chn_mask = ONE_CHN_0;

    sample_vcl_media_cfg media_cfg;
    sample_vi_config *vi_config = &media_cfg.vi_cfg.vi_config;
    sample_comm_video_param *video_param = &media_cfg.vi_cfg.video_param;
    sample_isp_param *isp_param = &media_cfg.isp_cfg.isp_param;
    xmedia_isp_config isp_config = {0};
    sample_vcl_vpss_cfg *vpss_cfg = &media_cfg.vpss_cfg;
    sample_vcl_venc_cfg *venc_cfg = &media_cfg.venc_cfg;

    memset(&media_cfg, 0, sizeof(sample_vcl_media_cfg));

    media_cfg.work_mode = WORK_MODE_ONLINE_ONLINE;

    for (i = 0; i < sensor_num; i++) {
        media_cfg.sensor_cfg[i].sensor_en = XMEDIA_TRUE;
        media_cfg.sensor_cfg[i].sensor_type = sample_media_sensor_type[i];
    }

    video_param->video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    video_param->pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    video_param->data_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    video_param->compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;

    sample_comm_vi_get_sensor_info(sensor_type, &sensor_info);
    sample_comm_vi_get_framerate_by_sensor(sensor_type, &framerate);

    // configure vi
    vi_config->dev_info[vi_dev0].dev_en = XMEDIA_TRUE;
    vi_config->dev_info[vi_dev0].dev_no = vi_dev0;
    vi_config->dev_info[vi_dev0].sensor_type = sensor_type;
    vi_config->pipe_info[vi_pipe].pipe_en = XMEDIA_TRUE;
    vi_config->pipe_info[vi_pipe].pipe_no = vi_pipe;
    vi_config->pipe_info[vi_pipe].chn_info[vi_chn].chn_en = XMEDIA_TRUE;
    vi_config->pipe_info[vi_pipe].chn_info[vi_chn].chn_no = vi_chn;
    vi_config->dev_bind_pipe[vi_dev0].pipe[0] = vi_pipe;
    vi_config->dev_bind_pipe[vi_dev0].pipe[1] = -1;
    if (link_mode == SERDES_MODE || link_mode == SERDES_PC_MODE) {
        phy_rate = sample_avm_get_phy_rate(sensor_type);
        if (phy_rate == 0) {
            SAMPLE_PRT("can't find phy rate\n");
            return XMEDIA_FAILURE;
        }

        vi_config->dev_info[vi_dev0].mipi_phy_en = XMEDIA_TRUE;
        vi_config->dev_info[vi_dev0].mipi_phy_config.mipi_rate = phy_rate;
    }

    if (sample_avm_is_wdr_type(sensor_type) == XMEDIA_TRUE) {
        if (sensor_info.wdr_mode != XMEDIA_VIDEO_WDR_MODE_BUILT_IN) {
            SAMPLE_PRT("not support wdr_mode[%d]!\n", sensor_info.wdr_mode);
            return XMEDIA_FAILURE;
        }

        vi_config->grp_info[vi_grp].grp    = vi_grp;
        vi_config->grp_info[vi_grp].grp_en = XMEDIA_TRUE;
        vi_config->grp_info[vi_grp].grp_config.grp_type = XMEDIA_VI_GRP_TYPE_WDR;
        vi_config->grp_info[vi_grp].grp_config.wdr_grp_config.pipe_id[0] = vi_pipe;
        vi_config->grp_info[vi_grp].grp_config.wdr_grp_config.pipe_id[1] = -1;
        vi_config->grp_info[vi_grp].grp_config.wdr_grp_config.wdr_mode   = sensor_info.wdr_mode;
        vi_config->grp_info[vi_grp].grp_config.wdr_grp_config.cache_line = cache_line;
    }

    // configure isp
    isp_config.bayer_fmt = XMEDIA_VIDEO_BAYER_FMT_RGGB;
    isp_config.fps = framerate;
    isp_config.mode_config.work_mode = XMEDIA_ISP_WORK_MODE_MASTER;
    isp_config.mode_config.master_mode.blend_stat_enable = XMEDIA_FALSE;
    isp_config.mode_config.master_mode.slave_num = 0;
    isp_config.pixel_fmt = sensor_info.pixel_format;
    isp_config.size.height = sensor_info.height;
    isp_config.size.width = sensor_info.width;
    isp_config.wdr_mode = sensor_info.wdr_mode;

    isp_param->pipe[vi_pipe] = vi_pipe;
    isp_param->isp_info[vi_pipe].isp_pipe_en = XMEDIA_TRUE;
    isp_param->isp_info[vi_pipe].sensor_type = sensor_type;
    isp_param->isp_info[vi_pipe].mirror = mirror;
    isp_param->isp_info[vi_pipe].flip = flip;
    if (link_mode == SERDES_PC_MODE) {
        isp_param->isp_info[vi_pipe].isp_sensor_en = XMEDIA_FALSE;
    } else {
        isp_param->isp_info[vi_pipe].isp_sensor_en = XMEDIA_TRUE;
    }

    memcpy(&(isp_param->isp_info[vi_pipe].isp_config), &isp_config, sizeof(xmedia_isp_config));

    // configure serdes
    media_cfg.link_mode = link_mode;
    if (link_mode == SERDES_MODE) {
        media_cfg.serdes_cfg.work_mode = serdes_work_mode;
        media_cfg.serdes_cfg.chn_mask = chn_mask;
        media_cfg.serdes_cfg.i2c0 = SOC_I2C1;
        media_cfg.serdes_cfg.i2c1 = SOC_I2C5;
        media_cfg.serdes_cfg.sensor_type = sensor_type;
     }

    // configure vpss
    for (i = 0; i < vpss_pipe_num; i++) {
        vpss_cfg->vpss_main_cfg.pipe_info[i].pipe_en = XMEDIA_TRUE;
        vpss_cfg->vpss_main_cfg.pipe_info[i].pipe_no = vpss_pipe[i];
        vpss_cfg->vpss_sup_cfg[i].pic_size.width = sensor_info.width;
        vpss_cfg->vpss_sup_cfg[i].pic_size.height = sensor_info.height;
        vpss_cfg->vpss_sup_cfg[i].vpss_ichn = vpss_ichn;
        for (j = 0; j < vpss_ochn_num; j++) {
            vpss_chnl = vpss_ochn[j];
            vpss_cfg->vpss_main_cfg.pipe_info[i].chn_info[j].chn_en = XMEDIA_TRUE;
            vpss_cfg->vpss_main_cfg.pipe_info[i].chn_info[j].chn_no = vpss_chnl;
            vpss_cfg->vpss_sup_cfg[i].vpss_ochn_size[j].width = sensor_info.width;
            vpss_cfg->vpss_sup_cfg[i].vpss_ochn_size[j].height = sensor_info.height;
        }
    }

    // vi bind vpss
    for (i = 0; i < vpss_pipe_num; i++) {
        vpss_cfg->vpss_bind_cfg[i].bind_cfg_en = XMEDIA_TRUE;
        vpss_cfg->vpss_bind_cfg[i].src_chn.mod_id = MOD_ID_VI;
        vpss_cfg->vpss_bind_cfg[i].src_chn.dev_id = vi_pipe;
        vpss_cfg->vpss_bind_cfg[i].src_chn.chn_id = vi_chn;
        vpss_cfg->vpss_bind_cfg[i].dst_chn.mod_id = MOD_ID_VPSS;
        vpss_cfg->vpss_bind_cfg[i].dst_chn.dev_id = vpss_pipe[i];
        vpss_cfg->vpss_bind_cfg[i].dst_chn.chn_id = vpss_ichn;
    }

    venc_cfg->framerate = framerate;
    venc_cfg->stream_cfg.private_udp_enable = XMEDIA_TRUE;
    venc_cfg->stream_cfg.live_enable = XMEDIA_FALSE;
    venc_cfg->stream_cfg.save_stream = XMEDIA_FALSE;
    venc_cfg->stream_cfg.save_jpeg = XMEDIA_FALSE;
    venc_cfg->stream_cfg.save_stream = XMEDIA_FALSE;
    strcpy(venc_cfg->stream_cfg.save_path, ".");

    if (venc_cfg->stream_cfg.live_enable || venc_cfg->stream_cfg.save_stream
        || venc_cfg->stream_cfg.save_jpeg || venc_cfg->stream_cfg.private_udp_enable) {
        venc_cfg->venc_size[0].width = sensor_info.width;
        venc_cfg->venc_size[0].height = sensor_info.height;
        venc_cfg->venc_config.chn_info[0].venc_en = XMEDIA_TRUE;
        venc_cfg->venc_config.chn_info[0].venc_chn = venc_chn[0];
        venc_cfg->venc_config.chn_info[0].payload_type = PT_H264;
        venc_cfg->venc_config.chn_info[0].rc_mode = VENC_RC_MODE_H264CBR;
        venc_cfg->venc_config.chn_info[0].venc_slice.slice_enable = XMEDIA_TRUE;
        venc_cfg->venc_config.chn_info[0].venc_slice.line_num = 4;
        venc_cfg->venc_config.chn_info[0].venc_lowdelay = XMEDIA_TRUE;

        // venc bind vpss
        venc_cfg->venc_bind_cfg[0].bind_cfg_en = XMEDIA_TRUE;
        venc_cfg->venc_bind_cfg[0].src_chn.mod_id = MOD_ID_VPSS;
        venc_cfg->venc_bind_cfg[0].src_chn.dev_id = vpss_chnl;
        venc_cfg->venc_bind_cfg[0].src_chn.chn_id = 0;
        venc_cfg->venc_bind_cfg[0].dst_chn.mod_id = MOD_ID_VENC;
        venc_cfg->venc_bind_cfg[0].dst_chn.dev_id = 0;
        venc_cfg->venc_bind_cfg[0].dst_chn.chn_id = venc_chn[0];
    }

    // vpss-> venc low delay, use one buffer
    vpss_cfg->vpss_main_cfg.pipe_info[0].chn_info[0].lowdelay_attr.enable = XMEDIA_TRUE;
    vpss_cfg->vpss_main_cfg.pipe_info[0].chn_info[0].lowdelay_attr.line_cnt = 16;

    ret = sample_vcl_media_sys_init(sensor_num, &sensor_info, &media_cfg);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sys init failed !\n");
        return XMEDIA_FAILURE;
    }

    ret = sample_vcl_media_sys_start(&media_cfg);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("media sys start failed !\n");
        goto err_media_sys_init;
    }

    PAUSE(g_force_exit);

    sample_vcl_media_sys_stop(&media_cfg);

err_media_sys_init:
    sample_vcl_media_sys_exit(&media_cfg);

    return ret;
}

xmedia_s32 sample_avm_playback(xmedia_char *filepath)
{
    xmedia_s32 i, j;
    xmedia_s32 ret = XMEDIA_SUCCESS;

    xmedia_s32 sensor_type = sample_media_sensor_type[0];
    xmedia_s32 sensor_num = 1;
    vi_sensor_info sensor_info = {0};

    xmedia_s32 vpss_chnl = 0;
    xmedia_s32 vpss_pipe_num = 1;
    xmedia_s32 vpss_pipe[] = {0};
    xmedia_s32 vpss_ichn = 0;
    xmedia_s32 vpss_ochn_num = 1;
    xmedia_s32 vpss_ochn[] = {0};

    xmedia_s32 vo_dev0_no = 0;
    xmedia_s32 vo_dev0_layer = vo_dev0_no;
    xmedia_s32 vo_dev0_chn_num = 1;
    xmedia_vo_chn vo_dev0_chn[] = {0};

    sample_vcl_media_cfg media_cfg;
    sample_vcl_vdec_cfg *vdec_cfg = &media_cfg.vdec_cfg;
    sample_vcl_vpss_cfg *vpss_cfg = &media_cfg.vpss_cfg;
    sample_vcl_vo_dev_cfg *vo_dev_cfg;
    sample_comm_video_param *video_param = &media_cfg.vi_cfg.video_param;

    xmedia_s32 vdec_chnl = 0;
    xmedia_s32 vdec_num = 1;
    xmedia_u64 pts_delta_us;
    FILE *es_file = XMEDIA_NULL;
    pthread_t stm_thread[VDEC_MAX_CHN_NUM] = {0};
    vdec_thread_param thread_param[VDEC_MAX_CHN_NUM] = {0};

    es_file = fopen(filepath, "rb");
    if (es_file == XMEDIA_NULL) {
        SAMPLE_PRT("open file %s error!\n", filepath);
        return XMEDIA_FAILURE;
    }

    memset(&media_cfg, 0, sizeof(sample_vcl_media_cfg));

    sample_comm_vi_get_sensor_info(sensor_type, &sensor_info);

    video_param->video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    video_param->pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    video_param->data_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    video_param->compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;

    vdec_cfg->compress_en = XMEDIA_FALSE;
    vdec_cfg->dec_width = 800;
    vdec_cfg->dec_height = 1280;
    vdec_cfg->send_mode = XMEDIA_VDEC_SEND_MODE_FRAME;
    vdec_cfg->vdec_type = PT_H265;
    vdec_cfg->vdec_chn_num = vdec_num;
    pts_delta_us = 1000000 / 50;

    // configure vpss
    for (i = 0; i < vpss_pipe_num; i++) {
        vpss_cfg->vpss_main_cfg.pipe_info[i].pipe_en = XMEDIA_TRUE;
        vpss_cfg->vpss_main_cfg.pipe_info[i].pipe_no = vpss_pipe[i];
        vpss_cfg->vpss_sup_cfg[i].pic_size.width = vdec_cfg->dec_width;
        vpss_cfg->vpss_sup_cfg[i].pic_size.height = vdec_cfg->dec_height;
        vpss_cfg->vpss_sup_cfg[i].vpss_ichn = vpss_ichn;
        for (j = 0; j < vpss_ochn_num; j++) {
            vpss_chnl = vpss_ochn[j];
            vpss_cfg->vpss_main_cfg.pipe_info[i].chn_info[j].chn_en = XMEDIA_TRUE;
            vpss_cfg->vpss_main_cfg.pipe_info[i].chn_info[j].chn_no = vpss_chnl;
            vpss_cfg->vpss_sup_cfg[i].vpss_ochn_size[j].width = vdec_cfg->dec_width;
            vpss_cfg->vpss_sup_cfg[i].vpss_ochn_size[j].height = vdec_cfg->dec_height;
        }
    }

    // vdec bind vpss
    for (i = 0; i < vpss_pipe_num; i++) {
        vpss_cfg->vpss_bind_cfg[i].bind_cfg_en = XMEDIA_TRUE;
        vpss_cfg->vpss_bind_cfg[i].src_chn.mod_id = MOD_ID_VDEC;
        vpss_cfg->vpss_bind_cfg[i].src_chn.dev_id = 0;
        vpss_cfg->vpss_bind_cfg[i].src_chn.chn_id = vdec_chnl;
        vpss_cfg->vpss_bind_cfg[i].dst_chn.mod_id = MOD_ID_VPSS;
        vpss_cfg->vpss_bind_cfg[i].dst_chn.dev_id = vpss_pipe[i];
        vpss_cfg->vpss_bind_cfg[i].dst_chn.chn_id = vpss_ichn;
    }

    // configure vo_dev0
    vo_dev_cfg = &media_cfg.vo_dev_cfg[0];
    vo_dev_cfg->vo_en = XMEDIA_TRUE;
    vo_dev_cfg->vo_dev = vo_dev0_no;
    vo_dev_cfg->vo_layer = vo_dev0_layer;
    vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev0_chn_num;
    memcpy(vo_dev_cfg->vo_chn_cfg.vo_chn, vo_dev0_chn, vo_dev0_chn_num * sizeof(xmedia_vo_chn));
    vo_dev_cfg->vo_chn_cfg.vo_chn_num = vo_dev0_chn_num;
    vo_dev_cfg->vo_input.screen_type = sample_media_screen_type[0];
    vo_dev_cfg->vo_input.square_sort = vo_dev0_chn_num;
    vo_dev_cfg->vo_config.layer_config.part_mode = XMEDIA_VO_PARTITION_MODE_MULTI;
    vo_dev_cfg->vo_config.lowdelay_attr.enable = XMEDIA_FALSE;

    // vo bind vpss
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].bind_cfg_en = XMEDIA_TRUE;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.mod_id = MOD_ID_VPSS;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.dev_id = vpss_pipe[0];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].src_chn.chn_id = vpss_ochn[0];
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.mod_id = MOD_ID_VO;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.dev_id = vo_dev0_no;
    vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[0].dst_chn.chn_id = vo_dev0_chn[0];

    ret = sample_vcl_media_sys_init(sensor_num, &sensor_info, &media_cfg);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sys init failed !\n");
        goto err_openfile;
    }

    ret = sample_vcl_media_playback_start(&media_cfg);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("media playback start failed !\n");
        goto err_media_sys_init;
    }

    for (i = 0; i < vdec_num; i++) {
        thread_param[i].es_file = es_file;
        thread_param[i].type = vdec_cfg->vdec_type;
        thread_param[i].send_mode = vdec_cfg->send_mode;
        thread_param[i].chn_id = i;
        thread_param[i].interval_time = 10 * 1000;
        thread_param[i].pts_init = 0;
        thread_param[i].pts_increase = pts_delta_us;
        thread_param[i].thread_ctrl = THREAD_CTRL_START;
        thread_param[i].circle_send = XMEDIA_TRUE;
        thread_param[i].milli_sec = 0;
    }

    sample_comm_vdec_start_send_stream(vdec_num, &thread_param[0], &stm_thread[0]);

    sample_comm_vdec_cmd_ctrl(vdec_num, &thread_param[0]);

    sample_comm_vdec_stop_send_stream(vdec_num, &thread_param[0], &stm_thread[0]);

    sample_vcl_media_playback_stop(&media_cfg);

err_media_sys_init:
    sample_vcl_media_sys_exit(&media_cfg);

err_openfile:
    fclose(es_file);

    return ret;
}

static xmedia_void sample_avm_set_freq(xmedia_void)
{
    xmedia_s32 ret;
    xmedia_u32 value;

    /* vi_proc & vpss 提频 */
    ret = sample_vcl_media_sys_memopen();
    if (XMEDIA_SUCCESS != ret) {
        SAMPLE_PRT("sample vcl media sys memopen error\n");
        return;
    }

    ret = sample_vcl_media_sys_get_reg(0x120100a0, &value);
    if (XMEDIA_SUCCESS != ret) {
        sample_vcl_media_sys_memclose();
        SAMPLE_PRT("sample vcl media sys get reg error\n");
        return;
    }

    value &= ~(0xF << 4);              // 清除 bit[4:7]
    value |= (0x3 << 4) | (0x3 << 6);  // 设置 bit[4:5]=11: vi_proc 550MHZ, bit[6:7]=11: vpss 550MHZ

    (xmedia_void)sample_vcl_media_sys_set_reg(0x120100a0, value);

    sample_vcl_media_sys_memclose();

    return;
}

int main(int argc, char **argv)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    sample_vcl_link_mode link_mode = 0;
    xmedia_s32 work_mode = 0;

    signal(SIGINT, sample_avm_handle_sig);
    signal(SIGTERM, sample_avm_handle_sig);

    if (argc != 3  && argc != 4) {
        sample_avm_usage(argv[0]);
        return 0;
    }

    work_mode = atoi(argv[1]);
    link_mode = atoi(argv[2]);
    g_ldc_en = XMEDIA_FALSE;

    if (argc == 4) {
        g_ldc_en = XMEDIA_TRUE;
    }

    sample_vehicle_backlight_init();

    switch (work_mode) {
        case 0:
            ret = sample_avm_one_mipi_one_grid(link_mode);
            break;
        case 1:
            ret = sample_avm_one_mipi_two_grid(link_mode);
            break;
        case 2:
            sample_avm_set_freq();
            ret = sample_avm_two_mipi_two_grid(link_mode);
            break;
        case 3:
            ret = sample_avm_two_mipi_four_grid(link_mode);
            break;
        case 4:
            ret = sample_avm_venc_slice_lowdelay(link_mode);
            break;
        case 5:
            ret = sample_avm_playback(argv[2]);
            break;
        default:
            sample_avm_usage(argv[0]);
            break;
    }

    sample_vehicle_backlight_deinit();

    if (XMEDIA_SUCCESS == ret) {
        SAMPLE_PRT("program exit normally!\n");
    } else {
        SAMPLE_PRT("program exit abnormally!\n");
    }

    return 0;
}

