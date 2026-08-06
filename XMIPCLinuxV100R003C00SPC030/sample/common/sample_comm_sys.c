/*
 * Copyright (c) Hunan xmedia,Chengdu xmedia,Shandong xmedia. 2021. All rights reserved.
 */

#include <stdio.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include "sample_comm.h"
#include "xmedia_type.h"
#include "xmedia_sys.h"
#include "xmedia_vb.h"
#include "xmedia_vo.h"
#include "sample_comm_sys.h"

xmedia_s32 sample_comm_scene_init(sample_scene_capability *scene_cap)
{
    xmedia_s32 ret;

    ret = xmedia_scene_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("xmedia_scene_init failed!\n");
        return ret;
    }

    if (scene_cap->need_set_scene == XMEDIA_FALSE) {
        return XMEDIA_SUCCESS;
    }

    ret  = xmedia_scene_config(scene_cap->npu_load, &scene_cap->scene_capability);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("xmedia_scene_config failed!\n");
        xmedia_scene_exit();
        return ret;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_scene_exit(xmedia_void)
{
    xmedia_scene_exit();

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_sys_init(sample_sys_config *sys_conifg)
{
    CHECK_RET(xmedia_vb_exit(), "vb exit");

    CHECK_RET(xmedia_sys_exit(), "sys exit");

    CHECK_RET(xmedia_sys_init(&sys_conifg->sys_conf), "sys init");

    CHECK_RET(xmedia_vb_init(&sys_conifg->vb_conf), "vb init");

    CHECK_RET(sample_comm_scene_init(&sys_conifg->scene_cap), "scene init");

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_sys_exit(xmedia_void)
{
    CHECK_RET(sample_comm_scene_exit(), "scene exit");

    CHECK_RET(xmedia_vb_exit(), "vb exit");

    CHECK_RET(xmedia_sys_exit(), "sys exit");

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_sys_vi_bind_vo(xmedia_s32 vi_pipe, xmedia_s32 vi_chn, xmedia_vo_layer vo_layer,
                                      xmedia_s32 vo_chn)
{
    xmedia_chn_info src_chn;
    xmedia_chn_info dst_chn;

    src_chn.mod_id = MOD_ID_VI;
    src_chn.dev_id = vi_pipe;
    src_chn.chn_id = vi_chn;

    dst_chn.mod_id = MOD_ID_VO;
    dst_chn.dev_id = vo_layer;
    dst_chn.chn_id = vo_chn;

    CHECK_RET(xmedia_sys_bind(&src_chn, &dst_chn), "xmedia_sys_bind(VI-VO)");

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_sys_vi_unbind_vo(xmedia_s32 vi_pipe, xmedia_s32 vi_chn, xmedia_vo_layer vo_layer,
                                        xmedia_s32 vo_chn)
{
    xmedia_chn_info src_chn;
    xmedia_chn_info dst_chn;

    src_chn.mod_id = MOD_ID_VI;
    src_chn.dev_id = vi_pipe;
    src_chn.chn_id = vi_chn;

    dst_chn.mod_id = MOD_ID_VO;
    dst_chn.dev_id = vo_layer;
    dst_chn.chn_id = vo_chn;

    CHECK_RET(xmedia_sys_unbind(&src_chn, &dst_chn), "xmedia_sys_unbind(VI-VO)");

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_sys_vi_bind_vpss(xmedia_s32 vi_pipe, xmedia_s32 vi_chn, xmedia_s32 vpss_pipe,
                                        xmedia_s32 vpss_ichn)
{
    xmedia_chn_info src_chn;
    xmedia_chn_info dst_chn;

    src_chn.mod_id = MOD_ID_VI;
    src_chn.dev_id = vi_pipe;
    src_chn.chn_id = vi_chn;

    dst_chn.mod_id = MOD_ID_VPSS;
    dst_chn.dev_id = vpss_pipe;
    dst_chn.chn_id = vpss_ichn;

    CHECK_RET(xmedia_sys_bind(&src_chn, &dst_chn), "xmedia_sys_bind(VI-VPSS)");

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_sys_vi_unbind_vpss(xmedia_s32 vi_pipe, xmedia_s32 vi_chn, xmedia_s32 vpss_pipe,
                                          xmedia_s32 vpss_ichn)
{
    xmedia_chn_info src_chn;
    xmedia_chn_info dst_chn;

    src_chn.mod_id = MOD_ID_VI;
    src_chn.dev_id = vi_pipe;
    src_chn.chn_id = vi_chn;

    dst_chn.mod_id = MOD_ID_VPSS;
    dst_chn.dev_id = vpss_pipe;
    dst_chn.chn_id = vpss_ichn;

    CHECK_RET(xmedia_sys_unbind(&src_chn, &dst_chn), "xmedia_sys_unbind(VI-VPSS)");

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_sys_vi_bind_mcf(xmedia_s32 vi_pipe, xmedia_s32 vi_chn, xmedia_s32 mcf_pipe,
                                        xmedia_s32 mcf_ichn)
{
    xmedia_chn_info src_chn;
    xmedia_chn_info dst_chn;

    src_chn.mod_id = MOD_ID_VI;
    src_chn.dev_id = vi_pipe;
    src_chn.chn_id = vi_chn;

    dst_chn.mod_id = MOD_ID_MCF;
    dst_chn.dev_id = mcf_pipe;
    dst_chn.chn_id = mcf_ichn;

    CHECK_RET(xmedia_sys_bind(&src_chn, &dst_chn), "xmedia_sys_bind(VI-MCF)");

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_sys_vi_unbind_mcf(xmedia_s32 vi_pipe, xmedia_s32 vi_chn, xmedia_s32 mcf_pipe,
                                          xmedia_s32 mcf_ichn)
{
    xmedia_chn_info src_chn;
    xmedia_chn_info dst_chn;

    src_chn.mod_id = MOD_ID_VI;
    src_chn.dev_id = vi_pipe;
    src_chn.chn_id = vi_chn;

    dst_chn.mod_id = MOD_ID_MCF;
    dst_chn.dev_id = mcf_pipe;
    dst_chn.chn_id = mcf_ichn;

    CHECK_RET(xmedia_sys_unbind(&src_chn, &dst_chn), "xmedia_sys_unbind(VI-MCF)");

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_sys_vi_bind_venc(xmedia_s32 vi_pipe, xmedia_s32 vi_chn, xmedia_s32 venc_chn)
{
    xmedia_chn_info src_chn;
    xmedia_chn_info dst_chn;

    src_chn.mod_id = MOD_ID_VI;
    src_chn.dev_id = vi_pipe;
    src_chn.chn_id = vi_chn;

    dst_chn.mod_id = MOD_ID_VENC;
    dst_chn.dev_id = 0;
    dst_chn.chn_id = venc_chn;

    CHECK_RET(xmedia_sys_bind(&src_chn, &dst_chn), "xmedia_sys_bind(VI-VENC)");

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_sys_vi_unbind_venc(xmedia_s32 vi_pipe, xmedia_s32 vi_chn, xmedia_s32 venc_chn)
{
    xmedia_chn_info src_chn;
    xmedia_chn_info dst_chn;

    src_chn.mod_id = MOD_ID_VI;
    src_chn.dev_id = vi_pipe;
    src_chn.chn_id = vi_chn;

    dst_chn.mod_id = MOD_ID_VENC;
    dst_chn.dev_id = 0;
    dst_chn.chn_id = venc_chn;

    CHECK_RET(xmedia_sys_unbind(&src_chn, &dst_chn), "xmedia_sys_unbind(VI-VENC)");

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_sys_mcf_bind_vpss(xmedia_s32 mcf_pipe, xmedia_s32 mcf_chn, xmedia_s32 vpss_pipe,
                                        xmedia_s32 vpss_ichn)
{
    xmedia_chn_info src_chn;
    xmedia_chn_info dst_chn;

    src_chn.mod_id = MOD_ID_MCF;
    src_chn.dev_id = mcf_pipe;
    src_chn.chn_id = mcf_chn;

    dst_chn.mod_id = MOD_ID_VPSS;
    dst_chn.dev_id = vpss_pipe;
    dst_chn.chn_id = vpss_ichn;

    CHECK_RET(xmedia_sys_bind(&src_chn, &dst_chn), "xmedia_sys_bind(MCF-VPSS)");

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_sys_mcf_unbind_vpss(xmedia_s32 mcf_pipe, xmedia_s32 mcf_chn, xmedia_s32 vpss_pipe,
                                          xmedia_s32 vpss_ichn)
{
    xmedia_chn_info src_chn;
    xmedia_chn_info dst_chn;

    src_chn.mod_id = MOD_ID_MCF;
    src_chn.dev_id = mcf_pipe;
    src_chn.chn_id = mcf_chn;

    dst_chn.mod_id = MOD_ID_VPSS;
    dst_chn.dev_id = vpss_pipe;
    dst_chn.chn_id = vpss_ichn;

    CHECK_RET(xmedia_sys_unbind(&src_chn, &dst_chn), "xmedia_sys_unbind(MCF-VPSS)");

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_sys_vpss_bind_vo(xmedia_s32 vpss_pipe, xmedia_s32 vpss_ochn, xmedia_vo_layer vo_layer,
                                        xmedia_s32 vo_chn)
{
    xmedia_chn_info src_chn;
    xmedia_chn_info dst_chn;

    src_chn.mod_id = MOD_ID_VPSS;
    src_chn.dev_id = vpss_pipe;
    src_chn.chn_id = vpss_ochn;

    dst_chn.mod_id = MOD_ID_VO;
    dst_chn.dev_id = vo_layer;
    dst_chn.chn_id = vo_chn;

    CHECK_RET(xmedia_sys_bind(&src_chn, &dst_chn), "xmedia_sys_bind(VPSS-VO)");

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_sys_vpss_unbind_vo(xmedia_s32 vpss_pipe, xmedia_s32 vpss_ochn, xmedia_vo_layer vo_layer,
                                          xmedia_s32 vo_chn)
{
    xmedia_chn_info src_chn;
    xmedia_chn_info dst_chn;

    src_chn.mod_id = MOD_ID_VPSS;
    src_chn.dev_id = vpss_pipe;
    src_chn.chn_id = vpss_ochn;

    dst_chn.mod_id = MOD_ID_VO;
    dst_chn.dev_id = vo_layer;
    dst_chn.chn_id = vo_chn;

    CHECK_RET(xmedia_sys_unbind(&src_chn, &dst_chn), "xmedia_sys_unbind(VPSS-VO)");

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_sys_vpss_bind_venc(xmedia_s32 vpss_pipe, xmedia_s32 vpss_ochn, xmedia_s32 venc_chn)
{
    xmedia_chn_info src_chn;
    xmedia_chn_info dst_chn;

    src_chn.mod_id = MOD_ID_VPSS;
    src_chn.dev_id = vpss_pipe;
    src_chn.chn_id = vpss_ochn;

    dst_chn.mod_id = MOD_ID_VENC;
    dst_chn.dev_id = 0;
    dst_chn.chn_id = venc_chn;

    CHECK_RET(xmedia_sys_bind(&src_chn, &dst_chn), "xmedia_sys_bind(VPSS-VENC)");

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_sys_vpss_unbind_venc(xmedia_s32 vpss_pipe, xmedia_s32 vpss_ochn, xmedia_s32 venc_chn)
{
    xmedia_chn_info src_chn;
    xmedia_chn_info dst_chn;

    src_chn.mod_id = MOD_ID_VPSS;
    src_chn.dev_id = vpss_pipe;
    src_chn.chn_id = vpss_ochn;

    dst_chn.mod_id = MOD_ID_VENC;
    dst_chn.dev_id = 0;
    dst_chn.chn_id = venc_chn;

    CHECK_RET(xmedia_sys_unbind(&src_chn, &dst_chn), "xmedia_sys_unbind(VPSS-VENC)");

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_sys_vdec_bind_vpss(xmedia_s32 vdec_chn, xmedia_s32 vpss_pipe, xmedia_s32 vpss_ichn)
{
    xmedia_chn_info src_chn;
    xmedia_chn_info dst_chn;

    src_chn.mod_id = MOD_ID_VDEC;
    src_chn.dev_id = 0;
    src_chn.chn_id = vdec_chn;

    dst_chn.mod_id = MOD_ID_VPSS;
    dst_chn.dev_id = vpss_pipe;
    dst_chn.chn_id = vpss_ichn;

    CHECK_RET(xmedia_sys_bind(&src_chn, &dst_chn), "xmedia_sys_bind(VDEC-VPSS)");

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_sys_vdec_unbind_vpss(xmedia_s32 vdec_chn, xmedia_s32 vpss_pipe, xmedia_s32 vpss_ichn)
{
    xmedia_chn_info src_chn;
    xmedia_chn_info dst_chn;

    src_chn.mod_id = MOD_ID_VDEC;
    src_chn.dev_id = 0;
    src_chn.chn_id = vdec_chn;

    dst_chn.mod_id = MOD_ID_VPSS;
    dst_chn.dev_id = vpss_pipe;
    dst_chn.chn_id = vpss_ichn;

    CHECK_RET(xmedia_sys_unbind(&src_chn, &dst_chn), "xmedia_sys_unbind(VDEC-VPSS)");

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_vdec_bind_vo(xmedia_vo_dev vo_dev, xmedia_vo_chn vo_chn, xmedia_s32 vdec_chn)
{
    xmedia_chn_info src_chn;
    xmedia_chn_info dst_chn;

    src_chn.mod_id = MOD_ID_VDEC;
    src_chn.dev_id = 0;
    src_chn.chn_id = vdec_chn;

    dst_chn.mod_id = MOD_ID_VO;
    dst_chn.dev_id = vo_dev;
    dst_chn.chn_id = vo_chn;

    CHECK_RET(xmedia_sys_bind(&src_chn, &dst_chn), "xmedia_sys_bind(VDEC-VO)");

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_vdec_unbind_vo(xmedia_vo_dev vo_dev, xmedia_vo_chn vo_chn, xmedia_s32 vdec_chn)
{
    xmedia_chn_info src_chn;
    xmedia_chn_info dst_chn;

    src_chn.mod_id = MOD_ID_VDEC;
    src_chn.dev_id = 0;
    src_chn.chn_id = vdec_chn;

    dst_chn.mod_id = MOD_ID_VO;
    dst_chn.dev_id = vo_dev;
    dst_chn.chn_id = vo_chn;

    CHECK_RET(xmedia_sys_unbind(&src_chn, &dst_chn), "xmedia_sys_unbind(VDEC-VO)");

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_vo_bind_venc(xmedia_vo_dev vo_dev, xmedia_s32 venc_chn)
{
    xmedia_chn_info src_chn;
    xmedia_chn_info dst_chn;

    src_chn.mod_id = MOD_ID_VO;
    src_chn.dev_id = vo_dev;
    src_chn.chn_id = 0;

    dst_chn.mod_id = MOD_ID_VENC;
    dst_chn.dev_id = 0;
    dst_chn.chn_id = venc_chn;

    CHECK_RET(xmedia_sys_bind(&src_chn, &dst_chn), "xmedia_sys_bind(VO-VENC)");

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_vo_unbind_venc(xmedia_vo_dev vo_dev, xmedia_s32 venc_chn)
{
    xmedia_chn_info src_chn;
    xmedia_chn_info dst_chn;

    src_chn.mod_id = MOD_ID_VO;
    src_chn.dev_id = vo_dev;
    src_chn.chn_id = 0;

    dst_chn.mod_id = MOD_ID_VENC;
    dst_chn.dev_id = 0;
    dst_chn.chn_id = venc_chn;


    CHECK_RET(xmedia_sys_unbind(&src_chn, &dst_chn), "xmedia_sys_unbind(VO-VENC)");

    return XMEDIA_SUCCESS;
}

pic_size_e sample_comm_sys_get_picszie_by_wxh(xmedia_u32 width, xmedia_u32 height)
{
    pic_size_e pic_size;

    if ((width == 352) && (height == 288)) {
        pic_size = PIC_CIF;
    } else if ((width == 640) && (height == 360)) {
        pic_size = PIC_360P;
    } else if ((width == 640) && (height == 480)) {
        pic_size = PIC_VGA;
    } else if ((width == 640) && (height == 360)) {
        pic_size = PIC_640x360;
    } else if ((width == 720) && (height == 576)) {
        pic_size = PIC_D1_PAL;
    } else if ((width == 720) && (height == 480)) {
        pic_size = PIC_D1_NTSC;
    } else if ((width == 1280) && (height == 720)) {
        pic_size = PIC_720P;
    } else if ((width == 1920) && (height == 1080)) {
        pic_size = PIC_1080P;
    } else if ((width == 2304) && (height == 1296)) {
        pic_size = PIC_2304x1296;
    } else if ((width == 2560) && (height == 1440)) {
        pic_size = PIC_2560x1440;
    } else if ((width == 2560) && (height == 1920)) {
        pic_size = PIC_2560x1920;
    } else if ((width == 2592) && (height == 1520)) {
        pic_size = PIC_2592x1520;
    } else if ((width == 2592) && (height == 1944)) {
        pic_size = PIC_2592x1944;
    } else if ((width == 2592) && (height == 1536)) {
        pic_size = PIC_2592x1536;
    } else if ((width == 2688) && (height == 1520)) {
        pic_size = PIC_2688x1520;
    } else if ((width == 2716) && (height == 1524)) {
        pic_size = PIC_2716x1524;
    } else if ((width == 3840) && (height == 2160)) {
        pic_size = PIC_3840x2160;
    } else if ((width == 3000) && (height == 3000)) {
        pic_size = PIC_3000x3000;
    } else if ((width == 4000) && (height == 3000)) {
        pic_size = PIC_4000x3000;
    } else if ((width == 4096) && (height == 2160)) {
        pic_size = PIC_4096x2160;
    } else if ((width == 7680) && (height == 4320)) {
        pic_size = PIC_7680x4320;
    } else if ((width == 3840) && (height == 8640)) {
        pic_size = PIC_3840x8640;
    } else if ((width == 2688) && (height == 1536)) {
        pic_size = PIC_2688x1536;
    } else if ((width == 2688) && (height == 1944)) {
        pic_size = PIC_2688x1944;
    } else if ((width == 2880) && (height == 1620)) {
        pic_size = PIC_2880x1620;
    } else if ((width == 3072) && (height == 1728)) {
        pic_size = PIC_3072x1728;
    } else {
        pic_size = PIC_BUTT;
    }

    return pic_size;
}

xmedia_s32 sample_comm_sys_get_ainr_buffer_size(xmedia_video_size *pic_size, xmedia_video_format video_fmt,
                                            xmedia_video_pixel_format pixel_fmt, xmedia_video_data_width data_width,
                                            xmedia_video_compress_mode compress_mode, xmedia_vb_ainr_direction ainr_direction)
{
    xmedia_vb_base_info vb_base_info = { 0 };
    xmedia_vb_cal_cfg vb_cfg = { 0 };

    vb_base_info.width = pic_size->width;
    vb_base_info.height = pic_size->height;
    vb_base_info.video_fmt = video_fmt;
    vb_base_info.pixel_fmt = pixel_fmt;
    vb_base_info.bit_width = data_width;
    vb_base_info.align = DEFAULT_ALIGN;
    vb_base_info.cmp_mode = compress_mode;

    vb_base_info.ainr_attr.ainr_en = XMEDIA_TRUE;
    vb_base_info.ainr_attr.ainr_direction = ainr_direction;

    xmedia_vb_get_buffer_config(&vb_base_info, &vb_cfg);

    return vb_cfg.vb_size;
}

xmedia_s32 sample_comm_sys_get_buffer_size(xmedia_video_size pic_size, xmedia_video_format video_fmt,
                                           xmedia_video_pixel_format pixel_fmt, xmedia_video_data_width data_width,
                                           xmedia_video_compress_mode compress_mode)
{
    xmedia_vb_base_info vb_base_info = { 0 };
    xmedia_vb_cal_cfg vb_cfg = { 0 };

    vb_base_info.width = pic_size.width;
    vb_base_info.height = pic_size.height;
    vb_base_info.video_fmt = video_fmt;
    vb_base_info.pixel_fmt = pixel_fmt;
    vb_base_info.bit_width = data_width;
    vb_base_info.align = DEFAULT_ALIGN;
    vb_base_info.cmp_mode = compress_mode;

    xmedia_vb_get_buffer_config(&vb_base_info, &vb_cfg);

    return vb_cfg.vb_size;
}

xmedia_s32 sample_comm_sys_getchar_timeout(xmedia_u32 timeout_ms)
{
    fd_set read_fds;
    struct timeval timeout;
    xmedia_s32 retval;

    FD_ZERO(&read_fds);
    FD_SET(STDIN_FILENO, &read_fds);

    timeout.tv_sec = timeout_ms / 1000;
    timeout.tv_usec = (timeout_ms % 1000) * 1000;

    retval = select(STDIN_FILENO + 1, &read_fds, XMEDIA_NULL, XMEDIA_NULL, &timeout);
    if (retval <= 0) {
        return XMEDIA_FAILURE;
    } else {
        if (FD_ISSET(STDIN_FILENO, &read_fds)) {
            retval = getchar();
            return retval;
        }
    }

    return XMEDIA_FAILURE;
}


xmedia_u32 sample_comm_from_venc_get_vi_table(xmedia_s32 venc_chn[], xmedia_s32 cnt,xmedia_s32 vi_chn[])
{
    xmedia_u32 i;
    xmedia_u32 ret;
    xmedia_chn_info src_vpss_chn;
    xmedia_chn_info src_vi_chn;
    xmedia_chn_info dst_chn;
    xmedia_u32 vi_pipe_total = 0;

    dst_chn.mod_id = MOD_ID_VENC;
    dst_chn.dev_id = 0;
    for(i = 0; i < cnt; i++){
        dst_chn.chn_id = i;
        ret = xmedia_sys_get_bind_by_dest(&dst_chn, &src_vpss_chn);
        if(ret != XMEDIA_SUCCESS){
            SAMPLE_PRT("xmedia_sys_get_bind_by_dest failed (0x%x)\n",ret);
            continue;
        }
        if(src_vpss_chn.mod_id == MOD_ID_VPSS){
            if(src_vpss_chn.chn_id >= 1)//此处只找dev_id即可
                continue;
            ret = xmedia_sys_get_bind_by_dest(&src_vpss_chn, &src_vi_chn);
            if(ret != XMEDIA_SUCCESS){
                SAMPLE_PRT("xmedia_sys_get_bind_by_dest failed (0x%x)\n",ret);
                continue;
            }
            vi_chn[vi_pipe_total] = src_vi_chn.dev_id;
            vi_pipe_total++;
        }
    }
    return vi_pipe_total;
}

xmedia_u32 sample_comm_from_vi_get_venc_table(xmedia_u32 vi_pipe, xmedia_u32* venc_chn)
{
    xmedia_s32 ret;
    xmedia_u32 j, k, m;
    xmedia_chn_info vi_pipe_info;
    xmedia_sys_bind_dest vi_bind_dst;
    xmedia_sys_bind_dest vpss_bind_dst;
    xmedia_u32 num = 0;

    vi_pipe_info.mod_id = MOD_ID_VI;
    vi_pipe_info.dev_id = vi_pipe;
    vi_pipe_info.chn_id = 0;

    ret = xmedia_sys_get_bind_by_src(&vi_pipe_info,&vi_bind_dst);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("xmedia_sys_get_bind_by_src failed !\n");
        return num;
    }

    if(vi_bind_dst.num > 0){
        for(j = 0; j < vi_bind_dst.num; j++){
            //根据vi的目的在获取下一级的目的
            xmedia_chn_info vpss_pipe_info;
            memcpy(&vpss_pipe_info,&vi_bind_dst.mpp_chn[j],sizeof(xmedia_chn_info));
            for(m = 0; m < VPSS_MAX_OCHN_NUM; m++){
                vpss_pipe_info.chn_id = m;
                ret = xmedia_sys_get_bind_by_src(&vpss_pipe_info,&vpss_bind_dst);
                if (ret != XMEDIA_SUCCESS) {
                    SAMPLE_PRT("xmedia_sys_get_bind_by_src failed !\n");
                    return num;
                }
                if(vpss_bind_dst.num > 0){
                    for(k = 0; k < vpss_bind_dst.num; k++){
                        /*SAMPLE_PRT("vpss_pipe%d chn_%d dst : %d  %d  %d \n", vpss_pipe_info.dev_id,
                                vpss_pipe_info.chn_id,
                                vpss_bind_dst.mpp_chn[k].mod_id,
                                vpss_bind_dst.mpp_chn[k].dev_id,
                                vpss_bind_dst.mpp_chn[k].chn_id);*/
                        if(vpss_bind_dst.mpp_chn[k].mod_id == MOD_ID_VENC){
                            // 此处保存实际修改帧率的通道
                            venc_chn[num] = vpss_bind_dst.mpp_chn[k].chn_id;
                            num++;
                        }
                    }
                }
            }
        }
    }

    return num;
}

