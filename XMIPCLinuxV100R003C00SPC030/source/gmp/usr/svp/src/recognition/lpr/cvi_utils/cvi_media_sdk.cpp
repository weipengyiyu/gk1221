#include "cvi_media_sdk.h"
#include <inttypes.h>

#include "xmedia_vgs.h"
#include "xmedia_vb.h"

int creat_video_frame_byaddr(const void* viraddr, const xmedia_u64& phyaddr, const int& src_w, const int& src_h, xmedia_video_pixel_format fmt,
    xmedia_video_frame_info *inoutput_frame, xmedia_u64 &inoutput_frame_viraddr)
{

    memset(&inoutput_frame->frame, 0, sizeof(xmedia_video_frame));
    int stride = src_w;
    int u32MainYSize = stride * src_h;
    inoutput_frame->frame.addr.y_phy_addr = phyaddr;
    inoutput_frame->frame.addr.c_phy_addr = inoutput_frame->frame.addr.y_phy_addr + u32MainYSize;
    inoutput_frame_viraddr = (xmedia_u64)viraddr;

    inoutput_frame->frame.width = src_w;
    inoutput_frame->frame.height = src_h;
    inoutput_frame->frame.stride.y_stride = stride;
    inoutput_frame->frame.stride.c_stride = stride;

    inoutput_frame->frame.compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;
    inoutput_frame->frame.pixel_fmt = fmt;
    inoutput_frame->frame.video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    inoutput_frame->frame.dynamic_range = XMEDIA_VIDEO_DYNAMIC_RANGE_SDR;

    inoutput_frame->frame.pts = 0;
    inoutput_frame->frame.time_ref = 0;
    inoutput_frame->mod_id = MOD_ID_USER;

    //inoutput_frame->pool_id = VB_INVALID_POOLID;
    // inoutput_frame->enModId = MOD_ID_VGS;
    return 0;
}


/* VGS 支持对一幅图像进行缩放， 最大支持图像宽高均放大 16 倍，最大支持图像宽高均缩小 30 倍。 支持单分量（Y）缩放 */
int api_cv_resize(xmedia_video_frame_info *input_frame, xmedia_video_frame_info *output_frame)
{
    xmedia_s32 ret;
    xmedia_s32 hHandle;
    xmedia_vgs_frame_info stTask;
    xmedia_video_scale_mode enScaleCoefMode;

    memset(&stTask, 0, sizeof(stTask));

    ret = xmedia_vgs_init();
    if(ret != XMEDIA_SUCCESS) {
        printf("xmedia_vgs_init failed %#x!\n", ret);
        return ret;
    }

    ret = xmedia_vgs_create_job(&hHandle);
    if (XMEDIA_SUCCESS != ret)
    {
        xmedia_vgs_exit();
        printf("xmedia_vgs_create_job failed %#x!\n", ret);
        return XMEDIA_FAILURE;
    }

    memcpy(&stTask.img_in, input_frame, sizeof(xmedia_video_frame_info));
    memcpy(&stTask.img_out, output_frame, sizeof(xmedia_video_frame_info));

    // app_cv_writeyuv(&stTask.stImgIn);
    enScaleCoefMode = XMEDIA_VIDEO_SCALE_MODE_NORMAL;
    ret = xmedia_vgs_add_task_scale(hHandle, &stTask, enScaleCoefMode);
    if (XMEDIA_SUCCESS != ret) {
        xmedia_vgs_cancel_job(hHandle);
        xmedia_vgs_exit();
        printf("xmedia_vgs_add_task_scale failed %#x!\n", ret);
        return XMEDIA_FAILURE;
    }

    ret = xmedia_vgs_submit_job(hHandle);
    if (XMEDIA_SUCCESS != ret) {
        xmedia_vgs_cancel_job(hHandle);
        xmedia_vgs_exit();
        printf("xmedia_vgs_submit_job failed %#x!\n", ret);
        return XMEDIA_FAILURE;
    }

    ret = xmedia_vgs_wait_job(hHandle, 2000);
    if (ret != XMEDIA_SUCCESS) {
        xmedia_vgs_exit();
        printf("xmedia_vgs_wait_job failed %#x!\n", ret);
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

int api_cv_roi_resize(xmedia_video_frame_info *input_frame, cv_rect_t& roi, xmedia_video_frame_info *output_frame)
{

    xmedia_video_frame_info roi_frame = *input_frame;

    int stride = input_frame->frame.stride.y_stride;
    // int u32MainYSize = stride * input_frame->stVFrame.u32Height;
    roi_frame.frame.addr.y_phy_addr += (stride * roi.y + roi.x);
    roi_frame.frame.addr.c_phy_addr += (stride * roi.y/2 + roi.x);

    roi_frame.frame.width = roi.width;
    roi_frame.frame.height = roi.height;
    roi_frame.frame.stride.y_stride = stride;
    roi_frame.frame.stride.c_stride = stride;


    xmedia_s32 ret;
    xmedia_s32 hHandle;
    xmedia_vgs_frame_info stTask;
    xmedia_video_scale_mode enScaleCoefMode;

    memset(&stTask, 0, sizeof(stTask));

    ret = xmedia_vgs_init();
    if(ret != XMEDIA_SUCCESS) {
        printf("xmedia_vgs_init failed %#x!\n", ret);
        return ret;
    }

    ret = xmedia_vgs_create_job(&hHandle);
    if (XMEDIA_SUCCESS != ret)
    {
        xmedia_vgs_exit();
        printf("xmedia_vgs_create_job failed %#x!\n", ret);
        return XMEDIA_FAILURE;
    }

    memcpy(&stTask.img_in, &roi_frame, sizeof(xmedia_video_frame_info));
    memcpy(&stTask.img_out, output_frame, sizeof(xmedia_video_frame_info));

    // app_cv_writeyuv(&stTask.stImgIn);
    enScaleCoefMode = XMEDIA_VIDEO_SCALE_MODE_NORMAL;
    ret = xmedia_vgs_add_task_scale(hHandle, &stTask, enScaleCoefMode);
    if (XMEDIA_SUCCESS != ret) {
        xmedia_vgs_cancel_job(hHandle);
        xmedia_vgs_exit();
        printf("xmedia_vgs_add_task_scale failed %#x!\n", ret);
        return XMEDIA_FAILURE;
    }

    ret = xmedia_vgs_submit_job(hHandle);
    if (XMEDIA_SUCCESS != ret) {
        xmedia_vgs_cancel_job(hHandle);
        xmedia_vgs_exit();
        printf("xmedia_vgs_submit_job failed %#x!\n", ret);
        return XMEDIA_FAILURE;
    }

    ret = xmedia_vgs_wait_job(hHandle, 2000);
    if (ret != XMEDIA_SUCCESS) {
        xmedia_vgs_exit();
        printf("xmedia_vgs_wait_job failed %#x!\n", ret);
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}
