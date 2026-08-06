#include <string.h>
#include <stdlib.h>
#include <unistd.h>


#include "media_comm.h"
#include "aov_media.h"

#define SENSOR_NUM0    0
#define AOV_CHN0_WIDTH      2560//2304//3840
#define AOV_CHN0_HEIGHT     1440//1296//2160
#define AOV_CHN1_WIDTH      640
#define AOV_CHN1_HEIGHT     360
#define NORMAL_CHN0_WIDTH   1920
#define NORMAL_CHN0_HEIGHT  1080
#define NPU_CHN_WIDTH       640
#define NPU_CHN_HEIGHT       360

#define MCU_CPU_SYNC_REG      0x1202014c
#define MCU_END_VALUE         0xbeef0002
#define MCU_ALREADY_END_VALUE 0xbeef0003

xmedia_s32 media_start()
{
    xmedia_s32 s32Ret = XMEDIA_FAILURE;
    xmedia_s32 pool_num = 0;
    xmedia_s32 blk_size = 0;
    xmedia_s32 vi_dev = 2;
    xmedia_s32 vi_pipe = 0;
    xmedia_s32 vpss_ichn = 0;
    xmedia_s32 vpss_ochn[3] = {0, 1, 2};
    xmedia_s32 vpss_pipe = 0;
    media_comm_sys_config sys_cfg = {0};
    media_comm_isp_cfg isp_cfg = {0};
    media_comm_vi_cfg vi_cfg = {0};
    media_comm_vpss_cfg vpss_cfg = {0};
    media_comm_venc_cfg venc_cfg = {0};
    //xmedia_vi_lowdelay_attr vi_cap_lowdelay = {0};
    //xmedia_vi_lowdelay_attr vi_proc_lowdelay = {0};

    /*sys init*/
    for (xmedia_s32 i = 0; i < VI_MAX_PIPE_NUM; i++)
    {
        sys_cfg.sys_conf.pipe_mode[i].vicap_viproc_mode = XMEDIA_WORK_MODE_OFFLINE;
        sys_cfg.sys_conf.pipe_mode[i].gdc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;
        sys_cfg.sys_conf.pipe_mode[i].viproc_vpss_mode = XMEDIA_WORK_MODE_ONLINE;
    }
    sys_cfg.sys_conf.pipe_mode[0].vicap_viproc_mode = XMEDIA_WORK_MODE_ONLINE;

    blk_size = media_comm_sys_get_buffer_size(AOV_CHN0_WIDTH, AOV_CHN0_HEIGHT, XMEDIA_VIDEO_FMT_LINEAR, XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420,
                                             XMEDIA_VIDEO_DATA_WIDTH_8, XMEDIA_VIDEO_COMPRESS_MODE_NONE);
    sys_cfg.vb_conf.common_pool[pool_num].block_size = blk_size;
    sys_cfg.vb_conf.common_pool[pool_num].block_cnt = 2;
    pool_num ++;

    blk_size = media_comm_sys_get_buffer_size(NORMAL_CHN0_WIDTH, NORMAL_CHN0_HEIGHT, XMEDIA_VIDEO_FMT_LINEAR, XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420,
                                             XMEDIA_VIDEO_DATA_WIDTH_8, XMEDIA_VIDEO_COMPRESS_MODE_NONE);
    sys_cfg.vb_conf.common_pool[pool_num].block_size = blk_size;
    sys_cfg.vb_conf.common_pool[pool_num].block_cnt = 2;
    pool_num ++;

    blk_size = media_comm_sys_get_buffer_size(NPU_CHN_WIDTH, NPU_CHN_HEIGHT, XMEDIA_VIDEO_FMT_LINEAR, XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420,
                                             XMEDIA_VIDEO_DATA_WIDTH_8, XMEDIA_VIDEO_COMPRESS_MODE_NONE);
    sys_cfg.vb_conf.common_pool[pool_num].block_size = blk_size;
    sys_cfg.vb_conf.common_pool[pool_num].block_cnt = 3;
    pool_num ++;

    blk_size = media_comm_sys_get_wrap_buffer_size(AOV_CHN0_WIDTH, AOV_CHN0_HEIGHT, XMEDIA_VIDEO_FMT_LINEAR, XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420,
                                             XMEDIA_VIDEO_DATA_WIDTH_8, XMEDIA_VIDEO_COMPRESS_MODE_NONE,AOV_CHN0_HEIGHT / 2);
    sys_cfg.vb_conf.common_pool[pool_num].block_size = blk_size;
    sys_cfg.vb_conf.common_pool[pool_num].block_cnt = 1;
    pool_num ++;

    sys_cfg.vb_conf.max_pool_cnt = pool_num;
    sys_cfg.vb_conf.supplement_config = 1;

    s32Ret = media_comm_sys_init(&sys_cfg);
    if (XMEDIA_SUCCESS != s32Ret) {
        MEDIA_PRT("sys init fail \n");
        goto error0;
    }

#if 0
    media_comm_set_reg(MCU_CPU_SYNC_REG, MCU_END_VALUE);
    MEDIA_PRT("media start set %lld us\n",media_comm_get_cur_time());

    while(1)
    {
        if (MCU_ALREADY_END_VALUE == media_comm_get_reg(MCU_CPU_SYNC_REG))
        {
            MEDIA_PRT("mcu end set %lld us\n",media_comm_get_cur_time());
            break;
        }
        usleep(1000*2);
    }
#endif

    /*media init*/
    s32Ret = media_comm_media_init();
    if (XMEDIA_SUCCESS != s32Ret) {
        MEDIA_PRT("media init fail \n");
        goto error1;
    }

    /*isp init*/
    isp_cfg.en_quickstart = XMEDIA_FALSE;
    isp_cfg.sns_num = MEDIA_SENSOR0;
    isp_cfg.isp_pipe = vi_pipe;
    isp_cfg.vi_dev = vi_dev;

    s32Ret = media_comm_isp_init(isp_cfg);
    if (XMEDIA_SUCCESS != s32Ret) {
        MEDIA_PRT("isp init fail \n");
        goto error2;
    }

    /*vi init*/
    vi_cfg.vi_dev_work_num = 1;
    vi_cfg.vi_dev[0] = vi_dev;
    vi_cfg.en_quickstart[0] = XMEDIA_FALSE;
    vi_cfg.vi_grp_param.vi_grp_work_num = 0;
    vi_cfg.vi_pipe_param[0].vi_pipe_work_num = 1;
    vi_cfg.vi_pipe_param[0].vi_pipe[0] = vi_pipe;

#if 0
    vi_cap_lowdelay.enable = XMEDIA_FALSE;
    vi_cap_lowdelay.line_cnt = 32;
    vi_cap_lowdelay.one_buf_en = XMEDIA_FALSE;

    vi_proc_lowdelay.enable = XMEDIA_FALSE;
    vi_proc_lowdelay.line_cnt = 32;
    vi_proc_lowdelay.one_buf_en = XMEDIA_FALSE;

    memcpy(&vi_cfg.vi_pipe_cfg[0].vi_pipe_info[0].vi_cap_lowdelay, &vi_cap_lowdelay, sizeof(xmedia_vi_lowdelay_attr));
    memcpy(&vi_cfg.vi_pipe_cfg[0].vi_pipe_info[0].vi_proc_lowdelay, &vi_proc_lowdelay, sizeof(xmedia_vi_lowdelay_attr));
#endif

    s32Ret = media_comm_vi_start(&vi_cfg);
    if (XMEDIA_SUCCESS != s32Ret) {
        MEDIA_PRT("vi start fail \n");
        goto error3;
    }

    s32Ret = media_comm_isp_start(vi_pipe, XMEDIA_FALSE);
    if (XMEDIA_SUCCESS != s32Ret) {
        MEDIA_PRT("isp start fail \n");
        goto error4;
    }

    /*vpss init*/
    vpss_cfg.vpss_pipe_work_num = 1;
    vpss_cfg.vpss_pipe[0] = vpss_pipe;

    vpss_cfg.pipe_cfg[0].max_w = AOV_CHN0_WIDTH;
    vpss_cfg.pipe_cfg[0].max_h = AOV_CHN0_HEIGHT;
    vpss_cfg.pipe_cfg[0].dync_range = XMEDIA_VIDEO_DYNAMIC_RANGE_SDR;
    vpss_cfg.pipe_cfg[0].frm_rate_ctrl.src_frm_rate = -1;
    vpss_cfg.pipe_cfg[0].frm_rate_ctrl.dst_frm_rate = -1;
    vpss_cfg.pipe_cfg[0].pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    vpss_cfg.pipe_cfg[0].nr_attr.nr_en = XMEDIA_TRUE;
    vpss_cfg.pipe_cfg[0].nr_attr.compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;
    vpss_cfg.pipe_cfg[0].stitch_blend_cfg.stitch_blend_en = XMEDIA_FALSE;

    vpss_cfg.vpss_ochn_info[0].vpss_ochn_work_num = 1;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn[0] = vpss_ochn[0];
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[0].cmp_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[0].depth = 0;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[0].dync_range = XMEDIA_VIDEO_DYNAMIC_RANGE_SDR;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[0].flip_en = XMEDIA_FALSE;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[0].mirror_en = XMEDIA_FALSE;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[0].frm_rate_ctrl.src_frm_rate = -1;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[0].frm_rate_ctrl.dst_frm_rate = -1;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[0].width = AOV_CHN0_WIDTH;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[0].height = AOV_CHN0_HEIGHT;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[0].pix_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[0].video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[0].mode = XMEDIA_VPSS_OCHN_MODE_USER;

    xmedia_vpss_low_delay_attr vpss_lowdelay_cfg = {0};
    vpss_lowdelay_cfg.enable = XMEDIA_FALSE;
    vpss_lowdelay_cfg.line_cnt = 16;
    vpss_lowdelay_cfg.one_buf_en = XMEDIA_FALSE;

    xmedia_video_wrap_attr vpss_wrap_cfg = {0};
    vpss_wrap_cfg.enable = XMEDIA_TRUE;
    vpss_wrap_cfg.buf_line = AOV_CHN0_HEIGHT / 2;
    vpss_wrap_cfg.buf_size = blk_size;

    memcpy(&vpss_cfg.vpss_ochn_info[0].vpss_lowdelay_cfg[0], &vpss_lowdelay_cfg, sizeof(xmedia_vpss_low_delay_attr));
    memcpy(&vpss_cfg.vpss_ochn_info[0].vpss_wrap_cfg[0], &vpss_wrap_cfg, sizeof(xmedia_video_wrap_attr));

    vpss_cfg.vpss_ochn_info[0].vpss_ochn_work_num += 1;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn[1] = vpss_ochn[1];
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[1].cmp_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[1].depth = 0;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[1].dync_range = XMEDIA_VIDEO_DYNAMIC_RANGE_SDR;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[1].flip_en = XMEDIA_FALSE;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[1].mirror_en = XMEDIA_FALSE;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[1].frm_rate_ctrl.src_frm_rate = -1;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[1].frm_rate_ctrl.dst_frm_rate = -1;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[1].width = NORMAL_CHN0_WIDTH;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[1].height = NORMAL_CHN0_HEIGHT;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[1].pix_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[1].video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[1].mode = XMEDIA_VPSS_OCHN_MODE_USER;


    vpss_cfg.vpss_ochn_info[0].vpss_ochn_work_num += 1;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn[2] = vpss_ochn[2];
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[2].cmp_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[2].depth = 1;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[2].dync_range = XMEDIA_VIDEO_DYNAMIC_RANGE_SDR;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[2].flip_en = XMEDIA_FALSE;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[2].mirror_en = XMEDIA_FALSE;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[2].frm_rate_ctrl.src_frm_rate = -1;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[2].frm_rate_ctrl.dst_frm_rate = -1;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[2].width = NPU_CHN_WIDTH;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[2].height = NPU_CHN_HEIGHT;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[2].pix_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[2].video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    vpss_cfg.vpss_ochn_info[0].vpss_ochn_cfg[2].mode = XMEDIA_VPSS_OCHN_MODE_USER;

    vpss_lowdelay_cfg.enable = XMEDIA_FALSE;
    memcpy(&vpss_cfg.vpss_ochn_info[0].vpss_lowdelay_cfg[1], &vpss_lowdelay_cfg, sizeof(xmedia_vpss_low_delay_attr));
    //memcpy(&vpss_cfg.vpss_ochn_info[0].vpss_lowdelay_cfg[2], &vpss_lowdelay_cfg, sizeof(xmedia_vpss_low_delay_attr));

    s32Ret = media_comm_vpss_start(&vpss_cfg);
    if (XMEDIA_SUCCESS != s32Ret) {
        MEDIA_PRT("vpss start fail \n");
        goto error5;
    }

    s32Ret = media_comm_vi_bind_vpss(vi_pipe, 0, vpss_pipe, vpss_ichn);
    if (XMEDIA_SUCCESS != s32Ret) {
        MEDIA_PRT("vi bind vpss fail \n");
        goto error6;
    }

    /*venc init*/
    venc_cfg.src_frame_rate = 30;
    venc_cfg.dst_frame_rate = 30;
    venc_cfg.max_pic_width = AOV_CHN0_WIDTH;
    venc_cfg.max_pic_height = AOV_CHN0_HEIGHT;
    venc_cfg.en_type = PT_H265;
    venc_cfg.profile = 0;
    venc_cfg.rcn_ref_share_buf = XMEDIA_FALSE;
    venc_cfg.rc_mode = VENC_RC_MODE_H265CBR;

    venc_cfg.venc_gop_attr.gop_mode = VENC_GOPMODE_NORMALP;
    venc_cfg.venc_gop_attr.normal_p.ip_qp_delta = 2;

    s32Ret = media_comm_venc_start(0, &venc_cfg);
    if (XMEDIA_SUCCESS != s32Ret) {
        MEDIA_PRT("venc start fail \n");
        goto error7;
    }

    s32Ret = media_comm_sys_vpss_bind_venc(vpss_pipe, vpss_ochn[0], 0);
    if (XMEDIA_SUCCESS != s32Ret) {
        MEDIA_PRT("vpss bind venc fail \n");
        goto error8;
    }

    aov_media_param media_param = {0};

    media_param.isp_pipe = vi_pipe;
    media_param.vpss_pipe = vpss_pipe;
    media_param.svp_vpss_ochn = vpss_ochn[2];

    media_param.normal_chn_param.s32Cnt = 1;
    media_param.normal_chn_param.venc_chn[0] = 0;

    media_param.aov_chn_param.s32Cnt = 1;
    media_param.aov_chn_param.venc_chn[0] = 0;
    media_param.aov_chn_param.chn_max_size[0] = media_comm_venc_get_max_chn_size(0);
    media_param.aov_chn_param.chn_threshold_size[0] = 80*1024;

    s32Ret = aov_media_npu_init();
    if (XMEDIA_SUCCESS != s32Ret) {
        MEDIA_PRT("npu init fail \n");
    }

    s32Ret = aov_media_venc_thread_create(&media_param.aov_chn_param, &media_param.normal_chn_param);
    if (XMEDIA_SUCCESS != s32Ret) {
        MEDIA_PRT("venc thread create  fail\n");
    }

    s32Ret = aov_media_start(&media_param);
    if (XMEDIA_SUCCESS != s32Ret) {
        MEDIA_PRT("media start fail \n");
    }

    return XMEDIA_SUCCESS;

error8:
    media_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[0], 0);
error7:
    media_comm_venc_stop(0);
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

    return XMEDIA_FAILURE;
}

xmedia_s32 media_stop()
{
    return XMEDIA_SUCCESS;
}

xmedia_s32 main(xmedia_void)
{
    xmedia_s32 s32Ret = XMEDIA_FAILURE;

    s32Ret = xmedia_pm_init();
    if (XMEDIA_SUCCESS != s32Ret) {
        MEDIA_PRT("pm init fail \n");
    }

    media_comm_mem_open();

    s32Ret = media_start();
    if (XMEDIA_SUCCESS != s32Ret) {
        MEDIA_ERR("aov media start fail %d\n",s32Ret);
        return XMEDIA_FAILURE;
    }

    while(1)
    {
        usleep(1000*1000);
    }

    media_comm_mem_close();
}
