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
#include "sample_vehicle_crop.h"
#include "sample_vehicle_view.h"
#include "sample_vehicle_media.h"

#define TWO_CHN_0_1 0x3
#define SOC_I2C1 0x1
#define SOC_I2C5 0x5

#define MEM_DEV_NODE        "/dev/mem"

static xmedia_s32 g_memdev = 0;

static sample_comm_sensor_type sample_media_sensor_type[MAX_SENSOR_NUM] = { SENSOR0_TYPE, SENSOR1_TYPE, SENSOR2_TYPE,
                                                                          SENSOR3_TYPE, SENSOR4_TYPE };
static sample_comm_screen_type sample_media_screen_type[3] = { SCREEN0_TYPE, SCREEN1_TYPE, SCREEN2_TYPE };

static xmedia_s32 g_demo_exit_flag = 0;

static xmedia_void *memmap(xmedia_u32 phy_addr, xmedia_u32 size)
{
    xmedia_u32 diff;
    xmedia_u32 page_phy;
    xmedia_u32 page_size;
    xmedia_u8 *page_addr;

    page_phy = phy_addr & 0xfffff000;
    diff = phy_addr - page_phy;

    page_size = ((size + diff - 1) & 0xfffff000) + 0x1000;
    page_addr = mmap((xmedia_void *)0, page_size, PROT_READ|PROT_WRITE, MAP_SHARED, g_memdev, page_phy);
    if (MAP_FAILED == page_addr ) {
        perror("mmap error\n");
        return NULL;
    }

    return (void *)(page_addr + diff);
}

static xmedia_s32 memunmap(xmedia_void *vir_addr, xmedia_u32 size)
{
    xmedia_u32 page_addr;
    xmedia_u32 page_size;
    xmedia_u32 diff;

    page_addr = (((xmedia_u32)vir_addr) & 0xfffff000);
    diff = (xmedia_u32)vir_addr - page_addr;
    page_size = ((size + diff - 1) & 0xfffff000) + 0x1000;

    return munmap((xmedia_void*)page_addr, page_size);
}

static xmedia_s32 media_quickstart_mem_open(xmedia_void)
{
    if (g_memdev <= 0) {
        g_memdev = open(MEM_DEV_NODE, O_CREAT|O_RDWR|O_SYNC);
        if (g_memdev <= 0) {
            return -1;
        }
    }

    return 0;
}

static xmedia_void media_quickstart_mem_close(xmedia_void)
{
    close(g_memdev);
}

static xmedia_void media_comm_set_reg(xmedia_u32 addr,xmedia_u32 value)
{
    xmedia_u32 *port_vir_addr;
    port_vir_addr = memmap(addr,sizeof(value));
    *port_vir_addr = value;
    memunmap(port_vir_addr,sizeof(value));
}


static xmedia_void mipi_backlight_set(xmedia_void)
{
    media_comm_set_reg(0x11980040, 0x1035);
    media_comm_set_reg(0x1198009c, 0x1000);
    media_comm_set_reg(0x120101bc, 0x28A);
    media_comm_set_reg(0x12080f30, 0x3e8);
    media_comm_set_reg(0x12080f20, 0x1f4);
    media_comm_set_reg(0x12080f00, 0x5);
    media_comm_set_reg(0x120b0400, 0xff);
    media_comm_set_reg(0x120b03fc, 0x0);
    media_comm_set_reg(0x120b03fc, 0xff);
}

static xmedia_void lvds_backlight_set(xmedia_void)
{
    media_comm_set_reg(0x112c0030, 0x1035);
    media_comm_set_reg(0x120101bc, 0x28a);
    media_comm_set_reg(0x12080c30, 0x3e8);
    media_comm_set_reg(0x12080c20, 0x3e8);
    media_comm_set_reg(0x12080c00, 0x5);
}

static xmedia_void signal_handle(xmedia_s32 signo)
{
    signal(SIGTERM, SIG_IGN);

    if (signo == SIGTERM) {
        g_demo_exit_flag = 1;
    }
}

static xmedia_s32 sample_avm_set_vo_two_grid(sample_vo_config *vo_config)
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

static xmedia_bool sample_avm_is_wdr_type(sample_comm_sensor_type sensor_type) {

    if (sensor_type == OMNIVISION_OX03F10_MIPI_3M_60FPS_14BIT_BUILT_IN ||
        sensor_type == OMNIVISION_OX03F10_MIPI_1M_10FPS_14BIT_BUILT_IN) {
        return XMEDIA_TRUE;
    } else {
        return XMEDIA_FALSE;
    }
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

static xmedia_s32 sample_quickstart_dual(sample_vcl_link_mode link_mode)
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

    xmedia_u32 serdes_work_mode = 2;
    xmedia_u32 chn_mask = TWO_CHN_0_1;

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
    if (link_mode == SERDES_MODE) {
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
        vi_config->pipe_info[vi_pipe[i]].pipe_config.gdc_en = XMEDIA_TRUE;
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

    lvds_backlight_set();
    mipi_backlight_set();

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

    while(1)
    {
        if (g_demo_exit_flag)
        {
            SAMPLE_PRT("quickstart_media_stop\n");
            break;
        }
        usleep(1000);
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

int main(int argc, char **argv)
{
    signal(SIGTERM, signal_handle);

    media_quickstart_mem_open();

    sample_quickstart_dual(SERDES_MODE);

    media_quickstart_mem_close();

    return 0;
}

