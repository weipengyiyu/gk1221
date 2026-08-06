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
#include "sample_vehicle_svp.h"
#include "sample_vehicle_backlight.h"
#include "sample_vehicle_err_recovery.h"

#define ONE_CHN_0 0x01
#define ONE_CHN_1 0x12
#define ONE_CHN_2 0x24
#define ONE_CHN_3 0x38
#define FOUR_CHN_0_3 0xF
#define TWO_CHN_0_1 0x3
#define SOC_I2C1 0x1
#define SOC_I2C5 0x5

#define SVP_CTRL_FILE "/share/npu"
#define SVP_MODEL_PATH "./model"
#define SVP_CONFIDENCE 0.65f

// 4 sensors
#define ONE_SCREEN (1 << 0)
#define TWO_SCREENS (1 << 1)
#define ONE_SCREEN_AND_ECNCODING (1 << 2)
#define TWO_SCREENS_AND_ECNCODING \
    (ONE_SCREEN | TWO_SCREENS | ONE_SCREEN_AND_ECNCODING)

// 2 sensors
#define ONE_SCREEN_TWO_GRID (1 << 0)
#define TWO_SCREENS_ONE_GRID (1 << 1)

static sample_comm_sensor_type sample_media_sensor_type[MAX_SENSOR_NUM] = { SENSOR0_TYPE, SENSOR1_TYPE, SENSOR2_TYPE,
                                                                          SENSOR3_TYPE, SENSOR4_TYPE };
static sample_comm_screen_type sample_media_screen_type[3] = { SCREEN0_TYPE, SCREEN1_TYPE, SCREEN2_TYPE };

static xmedia_bool g_force_exit = XMEDIA_FALSE;

static xmedia_bool g_svp_running = XMEDIA_FALSE;

xmedia_void sample_cms_usage(xmedia_char *args)
{
    SAMPLE_PRT("\n"
           "***************************************************************\n"
           "Usage: %s work_mode link_mode\n"
           "work_mode: \n"
           "    0: one_mipi_one_grid \n"
           "link_mode: \n"
           "    0: usr sensor \n"
           "    1: usr serdes, master mode \n"
           "    2: usr serdes, pc set serdes \n"
           "e.g: ./sample_cms 0 0 || ./sample_cms 0 1\n"
           "***************************************************************\n"
           "\n",
           args);
    return;
}

static xmedia_s32 sample_cms_check_svp_ctrl_file(xmedia_void)
{
    return (access(SVP_CTRL_FILE, F_OK) == 0 ? 1 : 0);
}

static xmedia_void sample_cms_create_svp_ctrl_file(xmedia_void)
{
    char cmd[128];
    snprintf(cmd, sizeof(cmd), "touch %s", SVP_CTRL_FILE);
    system(cmd);
}

static xmedia_void sample_cms_remove_svp_ctrl_file(xmedia_void)
{
    char cmd[128];
    snprintf(cmd, sizeof(cmd), "rm -f %s", SVP_CTRL_FILE);
    system(cmd);
}

static xmedia_s32 sample_cms_run_svp(sample_vcl_media_cfg *media_cfg)
{
    xmedia_s32 ret;

    ret = sample_vcl_svp_init(media_cfg, SVP_MODEL_PATH, SVP_CONFIDENCE);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("[Error] SVP init failed\n");
        return ret;
    }

    ret = sample_vcl_svp_start();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("[Error] SVP start failed\n");
        sample_vcl_svp_deinit();
        return ret;
    }

    g_svp_running = XMEDIA_TRUE;
    return XMEDIA_SUCCESS;
}

static void sample_cms_stop_svp(void)
{
    if (g_svp_running) {
        sample_vcl_svp_stop();
        sample_vcl_svp_deinit();
        g_svp_running = XMEDIA_FALSE;
    } else {
        SAMPLE_PRT("No svp running\n");
    }
}

static xmedia_void sample_cms_clear_input_buffer(xmedia_void)
{
    char ch;

    if (!feof(stdin)) {
        while ((ch = getchar()) != '\n' && ch != EOF) {}
    }

    return;
}

static xmedia_void sample_cms_test_usage(xmedia_void)
{
    printf("Usage : \n");
    printf("\t 0) ctrl svp\n");
    printf("\t q) quit\n");

    return;
}

static xmedia_void sample_cms_set_svp(sample_vcl_media_cfg *media_cfg)
{
    xmedia_s32 ret;

    SAMPLE_PRT("---------------press enter to set svp---------------\n");
    getchar();

    ret = sample_cms_run_svp(media_cfg);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("set svp fail, exit now\n");
        goto err_svp_init;
    }
    sample_cms_create_svp_ctrl_file();

    SAMPLE_PRT("---------------press enter to exit svp---------------\n");
    getchar();

    sample_vcl_svp_stop();
    g_svp_running = XMEDIA_FALSE;

err_svp_init:
    sample_vcl_svp_deinit();

    return;
}

static xmedia_void sample_cms_test_proc(sample_vcl_media_cfg *media_cfg)
{
    xmedia_char cmd;

    while (1) {
        sample_cms_test_usage();

        scanf("%c", &cmd);
        sample_cms_clear_input_buffer();
        if ('q' == cmd) {
            sample_cms_stop_svp();
            break;
        }

        switch (cmd) {
            case '0':
                if (!sample_cms_check_svp_ctrl_file()) {
                    sample_cms_set_svp(media_cfg);
                    SAMPLE_PRT("SVP activated sucess\n");
                } else {
                    sample_cms_stop_svp();
                    sample_cms_remove_svp_ctrl_file();
                    SAMPLE_PRT("SVP stop\n");
                }

                break;

            default:
                printf("Invalid input !! please cheack and re-enter.\n");
                break;
        }

        usleep(100 * 1000);
    }

    return;
}

xmedia_void sample_cms_handle_sig(xmedia_s32 signo)
{
    if (SIGINT == signo || SIGTSTP == signo || SIGTERM == signo) {
        g_force_exit = XMEDIA_TRUE;
    }
}

static xmedia_bool sample_cms_is_wdr_type(sample_comm_sensor_type sensor_type) {

    if (sensor_type == OMNIVISION_OX03F10_MIPI_3M_60FPS_14BIT_BUILT_IN ||
        sensor_type == OMNIVISION_OX03F10_MIPI_1M_10FPS_14BIT_BUILT_IN) {
        return XMEDIA_TRUE;
    } else {
        return XMEDIA_FALSE;
    }
}

static xmedia_u32 sample_cms_get_phy_rate(xmedia_s32 sensor_type)
{
    xmedia_u32 phy_rate = 0;

    switch (sensor_type) {
        case OMNIVISION_OS08A20_MIPI_8M_30FPS_10BIT:
        case OMNIVISION_OS08A20_MIPI_2M_30FPS_10BIT:
            phy_rate = 1000;
            break;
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

xmedia_s32 sample_cms_one_mipi_one_grid(xmedia_s32 link_mode)
{
    xmedia_s32 i, j;
    xmedia_s32 ret = XMEDIA_SUCCESS;

    xmedia_s32 vi_dev0 = 0;
    xmedia_s32 vi_pipe = 1;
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
    xmedia_s32 vo_dev0_chn_num = 1;
    xmedia_vo_chn vo_dev0_chn[] = {0};

    xmedia_u32 serdes_work_mode = 0;
    xmedia_u32 chn_mask = ONE_CHN_0;

    sample_vcl_media_cfg media_cfg;
    sample_vi_config *vi_config = &media_cfg.vi_cfg.vi_config;
    sample_comm_video_param *video_param = &media_cfg.vi_cfg.video_param;
    sample_isp_param *isp_param = &media_cfg.isp_cfg.isp_param;
    xmedia_isp_config isp_config = {0};
    sample_vcl_vpss_cfg *vpss_cfg = &media_cfg.vpss_cfg;
    sample_vcl_vo_dev_cfg *vo_dev_cfg;

    memset(&media_cfg, 0, sizeof(sample_vcl_media_cfg));

    media_cfg.work_mode = WORK_MODE_OFFLINE_OFFLINE;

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
    vi_config->pipe_info[vi_pipe].pipe_config.gdc_en = XMEDIA_TRUE;
    vi_config->pipe_info[vi_pipe].chn_info[vi_chn].chn_en = XMEDIA_TRUE;
    vi_config->pipe_info[vi_pipe].chn_info[vi_chn].chn_no = vi_chn;
    vi_config->dev_bind_pipe[vi_dev0].pipe[0] = vi_pipe;
    vi_config->dev_bind_pipe[vi_dev0].pipe[1] = -1;

    if (link_mode == SERDES_MODE) {
        phy_rate = sample_cms_get_phy_rate(sensor_type);
        if (phy_rate == 0) {
            SAMPLE_PRT("can't find phy rate\n");
            return XMEDIA_FAILURE;
        }

        vi_config->dev_info[vi_dev0].mipi_phy_en = XMEDIA_TRUE;
        vi_config->dev_info[vi_dev0].mipi_phy_config.mipi_rate = phy_rate;
    }

    if (sample_cms_is_wdr_type(sensor_type) == XMEDIA_TRUE) {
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

    isp_param->ainr_open = XMEDIA_TRUE;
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

    // pipe 0 ochn2 for svp
    vpss_cfg->vpss_sup_cfg[0].vpss_ochn_size[1].width = SAMPLE_VCL_SVP_WIDTH;
    vpss_cfg->vpss_sup_cfg[0].vpss_ochn_size[1].height = SAMPLE_VCL_SVP_HEIGHT;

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

    // vpss-> vo_dev0 low delay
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

    sample_vcl_err_recovery_init(&media_cfg);

    if (sample_cms_check_svp_ctrl_file()) {
        SAMPLE_PRT("Detected control file, auto started SVP...\n");
        if (sample_cms_run_svp(&media_cfg) != XMEDIA_SUCCESS) {
            sample_cms_remove_svp_ctrl_file();
        }
    } else {
        SAMPLE_PRT("NO control file, need started SVP...\n");
    }

    if (isp_param->ainr_open == XMEDIA_TRUE) {
        ret = sample_comm_isp_enable_fpn(vi_pipe);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("isp enable fpn failed!\n");
        }
    }

    sample_cms_test_proc(&media_cfg);

    PAUSE(g_force_exit);

    if (isp_param->ainr_open == XMEDIA_TRUE) {
        sample_comm_isp_disable_fpn(vi_pipe);
    }

    sample_vcl_err_recovery_exit();
    sample_vcl_media_sys_stop(&media_cfg);

err_media_sys_init:
    sample_vcl_media_sys_exit(&media_cfg);

    return ret;
}

int main(int argc, char **argv)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    sample_vcl_link_mode link_mode = 0;
    xmedia_s32 work_mode = 0;

    signal(SIGINT, sample_cms_handle_sig);
    signal(SIGTERM, sample_cms_handle_sig);

    if (argc != 3 ) {
        sample_cms_usage(argv[0]);
        return 0;
    }

    work_mode = atoi(argv[1]);
    link_mode = atoi(argv[2]);

    sample_vehicle_backlight_init();

    switch (work_mode) {
        case 0:
            ret = sample_cms_one_mipi_one_grid(link_mode);
            break;
        default:
            sample_cms_usage(argv[0]);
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

