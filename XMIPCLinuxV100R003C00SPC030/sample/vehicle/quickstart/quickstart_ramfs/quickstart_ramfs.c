#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>

#include "quickstart_comm.h"

#define MCU_CPU_SYNC_REG      0x1202014c
#define MCU_END_VALUE         0xbeef0002
#define MCU_ALREADY_END_VALUE 0xbeef0003

#ifdef OMNIVISION_OX03F10_MIPI_3M_60FPS_14BIT_BUILT_IN
#define SENSOR_MAX_WIDTH      1920
#define SENSOR_MAX_HEIGHT     1536
#endif

#ifdef OMNIVISION_OS08A20_MIPI_8M_30FPS_10BIT
#define SENSOR_MAX_WIDTH      3840
#define SENSOR_MAX_HEIGHT     2160
#endif

static xmedia_s32 g_demo_exit_flag = 0;

static media_comm_screen_type media_screen_type[1] = { SCREEN0_TYPE };

static xmedia_void signal_handle(xmedia_s32 signo)
{
    signal(SIGTERM, SIG_IGN);

    if (signo == SIGTERM) {
        g_demo_exit_flag = 1;
    }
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

xmedia_void quickstart_media_start(xmedia_void)
{
    xmedia_s32 ret = XMEDIA_FAILURE;
    xmedia_s32 pool_num = 0;
    xmedia_s32 blk_size = 0;
    xmedia_s32 vi_dev = 0;
    xmedia_s32 vi_pipe = 0;
    xmedia_s32 vpss_ichn = 0;
    xmedia_s32 vpss_ochn[3] = {0, 1, 2};
    xmedia_s32 vpss_pipe = 0;
    xmedia_s32 venc_chn[2] = {0,1};
    media_comm_sys_config sys_cfg = {0};
    media_comm_isp_cfg isp_cfg = {0};
    media_comm_vi_cfg vi_cfg = {0};
    media_comm_vpss_cfg vpss_cfg = {0};
    media_comm_venc_cfg venc_cfg = {0};

    xmedia_s32 vo_dev = 0;
    xmedia_s32 vo_layer = vo_dev;
    xmedia_s32 vo_chn[2] = { 0, 1 };
    xmedia_s32 vo_chn_num = 2;
    media_common_vo_cfg vo_config = { 0 };
    xmedia_s32 screen_type = media_screen_type[0];

    bin_module_info module = {0};

    signal(SIGTERM, signal_handle);

    /*sys init*/
    sys_cfg.sys_conf.pipe_mode[0].vicap_viproc_mode = XMEDIA_WORK_MODE_ONLINE;
    for (xmedia_s32 i = 0; i < VI_MAX_PIPE_NUM; i++)
    {
        sys_cfg.sys_conf.pipe_mode[i+1].vicap_viproc_mode = XMEDIA_WORK_MODE_OFFLINE;
        sys_cfg.sys_conf.pipe_mode[i].gdc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;
        sys_cfg.sys_conf.pipe_mode[i].viproc_vpss_mode = XMEDIA_WORK_MODE_ONLINE;
    }

    blk_size = media_comm_sys_get_buffer_size(SENSOR_MAX_WIDTH, SENSOR_MAX_HEIGHT, XMEDIA_VIDEO_FMT_LINEAR, XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420,
                                             XMEDIA_VIDEO_DATA_WIDTH_8, XMEDIA_VIDEO_COMPRESS_MODE_NONE);
    sys_cfg.vb_conf.common_pool[pool_num].block_size = blk_size;
    sys_cfg.vb_conf.common_pool[pool_num].block_cnt = 5;
    pool_num ++;

    blk_size = media_comm_sys_get_buffer_size(1920, 1080, XMEDIA_VIDEO_FMT_LINEAR, XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420,
                                             XMEDIA_VIDEO_DATA_WIDTH_8, XMEDIA_VIDEO_COMPRESS_MODE_NONE);
    sys_cfg.vb_conf.common_pool[pool_num].block_size = blk_size;
    sys_cfg.vb_conf.common_pool[pool_num].block_cnt = 3;
    pool_num ++;

    blk_size = media_comm_sys_get_buffer_size(640, 360, XMEDIA_VIDEO_FMT_LINEAR, XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420,
                                             XMEDIA_VIDEO_DATA_WIDTH_8, XMEDIA_VIDEO_COMPRESS_MODE_NONE);
    sys_cfg.vb_conf.common_pool[pool_num].block_size = blk_size;
    sys_cfg.vb_conf.common_pool[pool_num].block_cnt = 3;
    pool_num ++;

    blk_size = media_comm_sys_get_wrap_buffer_size(SENSOR_MAX_WIDTH, SENSOR_MAX_HEIGHT, XMEDIA_VIDEO_FMT_LINEAR, XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420,
                                             XMEDIA_VIDEO_DATA_WIDTH_8, XMEDIA_VIDEO_COMPRESS_MODE_NONE,SENSOR_MAX_HEIGHT);
    sys_cfg.vb_conf.common_pool[pool_num].block_size = blk_size;
    sys_cfg.vb_conf.common_pool[pool_num].block_cnt = 1;
    pool_num ++;

    sys_cfg.vb_conf.max_pool_cnt = pool_num;
    sys_cfg.vb_conf.supplement_config = 1;

    ret = media_comm_sys_init(&sys_cfg);
    if (XMEDIA_SUCCESS != ret) {
        MEDIA_PRT("sys init fail \n");
        return;
    }

    //media_comm_set_reg(MCU_CPU_SYNC_REG, MCU_END_VALUE);
    MEDIA_PRT("media start set %lld us\n", media_comm_get_cur_time());

    while (1) {
        if (MCU_ALREADY_END_VALUE == media_comm_get_reg(MCU_CPU_SYNC_REG)) {
            MEDIA_PRT("mcu end set %lld us\n",media_comm_get_cur_time());
            break;
        }

        usleep(2 * 1000);
    }

    /*media init*/
    ret = media_comm_media_init();
    if (XMEDIA_SUCCESS != ret) {
        MEDIA_PRT("media init fail \n");
        goto error0;
    }

    /*isp init*/
    isp_cfg.en_quickstart = XMEDIA_TRUE;
    isp_cfg.sns_num = MEDIA_SENSOR0;
    isp_cfg.isp_pipe = vi_pipe;
    isp_cfg.vi_dev = vi_dev;

    ret = media_comm_isp_init(isp_cfg);
    if (XMEDIA_SUCCESS != ret) {
        MEDIA_PRT("isp init fail \n");
        goto error1;
    }

    /*vi init*/
    vi_cfg.vi_dev_work_num = 1;
    vi_cfg.vi_dev[0] = vi_dev;
    vi_cfg.en_quickstart[0] = XMEDIA_TRUE;
    vi_cfg.vi_pipe_param[0].vi_pipe_work_num = 1;
    vi_cfg.vi_pipe_param[0].vi_pipe[0] = vi_pipe;

#ifdef OMNIVISION_OX03F10_MIPI_3M_60FPS_14BIT_BUILT_IN
    vi_cfg.vi_grp_param.vi_grp_work_num = 1;
    vi_cfg.vi_grp_param.vi_grp[0] = 0;
    vi_cfg.vi_grp_param.vi_grp_cfg[0].grp_type = XMEDIA_VI_GRP_TYPE_WDR;
    vi_cfg.vi_grp_param.vi_grp_cfg[0].wdr_grp_config.pipe_id[0] = vi_pipe;
    vi_cfg.vi_grp_param.vi_grp_cfg[0].wdr_grp_config.pipe_id[1] = -1;
    vi_cfg.vi_grp_param.vi_grp_cfg[0].wdr_grp_config.wdr_mode   = XMEDIA_VIDEO_WDR_MODE_BUILT_IN;
    vi_cfg.vi_grp_param.vi_grp_cfg[0].wdr_grp_config.cache_line = 0;
#else
    vi_cfg.vi_grp_param.vi_grp_work_num = 0;
#endif

    ret = media_comm_vi_start(&vi_cfg);
    if (XMEDIA_SUCCESS != ret) {
        MEDIA_PRT("vi start fail \n");
        goto error2;
    }

    ret = media_comm_isp_start(vi_pipe, XMEDIA_FALSE);
    if (XMEDIA_SUCCESS != ret) {
        MEDIA_PRT("isp start fail \n");
        goto error3;
    }

    ret = media_comm_set_isp_ae_attr(vi_pipe);
    if (XMEDIA_SUCCESS != ret) {
        MEDIA_PRT("set isp ae attr fail \n");
        goto error3;
    }

    /*vpss init*/
    vpss_cfg.vpss_pipe_work_num = 1;
    vpss_cfg.vpss_pipe[0] = vpss_pipe;

    vpss_cfg.pipe_cfg[0].max_w = SENSOR_MAX_WIDTH;
    vpss_cfg.pipe_cfg[0].max_h = SENSOR_MAX_HEIGHT;
    vpss_cfg.pipe_cfg[0].dync_range = XMEDIA_VIDEO_DYNAMIC_RANGE_SDR;
    vpss_cfg.pipe_cfg[0].frm_rate_ctrl.src_frm_rate = -1;
    vpss_cfg.pipe_cfg[0].frm_rate_ctrl.dst_frm_rate = -1;
    vpss_cfg.pipe_cfg[0].pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    vpss_cfg.pipe_cfg[0].nr_attr.nr_en = XMEDIA_FALSE;
    vpss_cfg.pipe_cfg[0].nr_attr.compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;
    vpss_cfg.pipe_cfg[0].stitch_blend_cfg.stitch_blend_en = XMEDIA_FALSE;

    vpss_cfg.vpss_ochn_info[0].vpss_ochn_work_num = 1;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn[0] = vpss_ochn[0];
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[0].cmp_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[0].depth = 1;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[0].dync_range = XMEDIA_VIDEO_DYNAMIC_RANGE_SDR;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[0].flip_en = XMEDIA_FALSE;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[0].mirror_en = XMEDIA_FALSE;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[0].frm_rate_ctrl.src_frm_rate = -1;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[0].frm_rate_ctrl.dst_frm_rate = -1;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[0].width = SENSOR_MAX_WIDTH;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[0].height = SENSOR_MAX_HEIGHT;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[0].pix_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[0].video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[0].mode = XMEDIA_VPSS_OCHN_MODE_USER;

    xmedia_vpss_low_delay_attr vpss_lowdelay_cfg = {0};
    vpss_lowdelay_cfg.enable = XMEDIA_FALSE;
    vpss_lowdelay_cfg.line_cnt = 16;
    vpss_lowdelay_cfg.one_buf_en = XMEDIA_FALSE;

    xmedia_video_wrap_attr vpss_wrap_cfg = {0};
    vpss_wrap_cfg.enable = XMEDIA_FALSE;
    vpss_wrap_cfg.buf_line = ALIGN_UP(SENSOR_MAX_HEIGHT/2, 32);
    vpss_wrap_cfg.buf_size = blk_size;

    memcpy(&vpss_cfg.vpss_ochn_info[0].vpss_lowdelay_cfg[0], &vpss_lowdelay_cfg, sizeof(xmedia_vpss_low_delay_attr));
    memcpy(&vpss_cfg.vpss_ochn_info[0].vpss_wrap_cfg[0], &vpss_wrap_cfg, sizeof(xmedia_video_wrap_attr));

    vpss_cfg.vpss_ochn_info[0].vpss_ochn_work_num += 1;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn[1] = vpss_ochn[1];
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[1].cmp_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[1].depth = 1;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[1].dync_range = XMEDIA_VIDEO_DYNAMIC_RANGE_SDR;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[1].flip_en = XMEDIA_FALSE;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[1].mirror_en = XMEDIA_FALSE;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[1].frm_rate_ctrl.src_frm_rate = -1;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[1].frm_rate_ctrl.dst_frm_rate = -1;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[1].width = 1920;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[1].height = 1080;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[1].pix_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[1].video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[1].mode = XMEDIA_VPSS_OCHN_MODE_USER;

    vpss_lowdelay_cfg.enable = XMEDIA_FALSE;
    memcpy(&vpss_cfg.vpss_ochn_info[0].vpss_lowdelay_cfg[1], &vpss_lowdelay_cfg, sizeof(xmedia_vpss_low_delay_attr));

    vpss_cfg.vpss_ochn_info[0].vpss_ochn_work_num += 1;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn[2] = vpss_ochn[2];
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[2].cmp_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[2].depth = 1;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[2].dync_range = XMEDIA_VIDEO_DYNAMIC_RANGE_SDR;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[2].flip_en = XMEDIA_FALSE;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[2].mirror_en = XMEDIA_FALSE;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[2].frm_rate_ctrl.src_frm_rate = -1;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[2].frm_rate_ctrl.dst_frm_rate = -1;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[2].width = 640;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[2].height = 360;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[2].pix_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[2].video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[2].mode = XMEDIA_VPSS_OCHN_MODE_USER;

    vpss_lowdelay_cfg.enable = XMEDIA_FALSE;
    memcpy(&vpss_cfg.vpss_ochn_info[0].vpss_lowdelay_cfg[2], &vpss_lowdelay_cfg, sizeof(xmedia_vpss_low_delay_attr));

    ret = media_comm_vpss_start(&vpss_cfg);
    if (XMEDIA_SUCCESS != ret) {
        MEDIA_PRT("vpss start fail \n");
        goto error4;
    }

    ret = media_comm_vi_bind_vpss(vi_pipe, 0, vpss_pipe, vpss_ichn);
    if (XMEDIA_SUCCESS != ret) {
        MEDIA_PRT("vi bind vpss fail \n");
        goto error5;
    }

    if (screen_type == DEMO_LVDS_1920X720_RGB888_24BIT || screen_type == MICROTECH_MTF101_FT01_LVDS_800X1280_RGB666_18BIT) {
        lvds_backlight_set();
    } else if (screen_type == SATOZ_SAT935_MIPI_800X1280_RGB8888_24BIT) {
        mipi_backlight_set();
    }

    ret = media_comm_vo_get_default_config(screen_type, &vo_config);
    if (ret != XMEDIA_SUCCESS) {
        MEDIA_PRT("get vo default config failed !\n");
        goto error5;
    }

    ret = media_comm_vo_start(vo_dev, vo_layer, vo_chn, vo_chn_num, XMEDIA_TRUE, &vo_config);
    if (ret != XMEDIA_SUCCESS) {
        MEDIA_PRT("vo start failed !\n");
        goto error6;
    }

    ret = media_comm_sys_vpss_bind_vo(vpss_pipe, vpss_ochn[0], vo_layer, vo_chn[0]);
    if (ret != XMEDIA_SUCCESS) {
        MEDIA_PRT("vpss bind vo failed !\n");
        goto error7;
    }

    ret = media_comm_sys_vpss_bind_vo(vpss_pipe, vpss_ochn[1], vo_layer, vo_chn[1]);
    if (ret != XMEDIA_SUCCESS) {
        MEDIA_PRT("vpss bind vo failed !\n");
        goto error8;
    }

    /*venc init*/
#ifdef OMNIVISION_OX03F10_MIPI_3M_60FPS_14BIT_BUILT_IN
    venc_cfg.src_frame_rate = 60;
    venc_cfg.dst_frame_rate = 60;
#else
    venc_cfg.src_frame_rate = 30;
    venc_cfg.dst_frame_rate = 30;
#endif
    venc_cfg.max_pic_width = SENSOR_MAX_WIDTH;
    venc_cfg.max_pic_height = SENSOR_MAX_HEIGHT;
    venc_cfg.en_type = PT_H265;
    venc_cfg.profile = 0;
    venc_cfg.rcn_ref_share_buf = XMEDIA_FALSE;
    venc_cfg.rc_mode = VENC_RC_MODE_H265CBR;

    venc_cfg.venc_gop_attr.gop_mode = VENC_GOPMODE_NORMALP;
    venc_cfg.venc_gop_attr.normal_p.ip_qp_delta = 2;

    ret = media_comm_venc_start(venc_chn[0], &venc_cfg);
    if (XMEDIA_SUCCESS != ret) {
        MEDIA_PRT("venc start fail \n");
        goto error9;
    }

    ret = media_comm_sys_vpss_bind_venc(vpss_pipe, vpss_ochn[0], venc_chn[0]);
    if (XMEDIA_SUCCESS != ret) {
        MEDIA_PRT("vpss bind venc fail \n");
        goto error10;
    }

    /*venc init*/
    venc_cfg.max_pic_width = 1920;
    venc_cfg.max_pic_height = 1080;

    ret = media_comm_venc_start(venc_chn[1], &venc_cfg);
    if (XMEDIA_SUCCESS != ret) {
        MEDIA_PRT("venc start fail \n");
        goto error11;
    }

    ret = media_comm_sys_vpss_bind_venc(vpss_pipe, vpss_ochn[1], venc_chn[1]);
    if (XMEDIA_SUCCESS != ret) {
        MEDIA_PRT("vpss bind venc fail \n");
        goto error12;
    }

    quickstart_comm_svp_thread_create();

    module.vi.enable = XMEDIA_TRUE;
    module.vi.pipe = vi_pipe;
    module.vpss.enable = XMEDIA_TRUE;
    module.vpss.pipe = vpss_ichn;
    module.mcf.enable = XMEDIA_FALSE;

    ret = media_comm_scene_auto_enable(&module);
    if (ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("scene auto enable fail\n");
        goto error13;
    }

    MEDIA_PRT("quickstart_ramfs start end\n");

    while (1) {
        if (g_demo_exit_flag) {
            MEDIA_PRT("quickstart_media_stop\n");
            break;
        }

        usleep(100 * 1000);
    }

error13:
    media_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[1], venc_chn[1]);
error12:
    media_comm_venc_stop(venc_chn[1]);
error11:
    media_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[0], venc_chn[0]);
error10:
    media_comm_venc_stop(venc_chn[0]);
error9:
    media_comm_sys_vpss_unbind_vo(vpss_pipe, vpss_ochn[1], vo_layer, vo_chn[1]);
error8:
    media_comm_sys_vpss_unbind_vo(vpss_pipe, vpss_ochn[0], vo_layer, vo_chn[0]);
error7:
    media_comm_vo_stop(vo_dev, vo_layer, vo_chn, vo_chn_num);
error6:
    media_comm_vi_unbind_vpss(vi_pipe, 0, vpss_pipe, vpss_ichn);
error5:
    media_comm_vpss_stop(&vpss_cfg);
error4:
    media_comm_isp_stop(vi_pipe, XMEDIA_FALSE);
error3:
    media_comm_vi_stop(&vi_cfg);
error2:
    media_comm_isp_exit(isp_cfg.isp_pipe, isp_cfg.sns_num);
error1:
    media_comm_media_exit();
error0:
    media_comm_sys_exit();

    return;
}

xmedia_s32 main(int argc, char **argv)
{
    media_comm_mem_open();

    quickstart_media_start();

    media_comm_mem_close();

    return 0;
}
