#ifndef _CVI_MEDIA_SDK_H_
#define _CVI_MEDIA_SDK_H_

#include "stdint.h"
#include "stdbool.h"
#include "stddef.h"
#include <stdlib.h>
#include <string.h>
#include <signal.h>

//#include "../common/sample_comm.h"
#include "c_def.h"

#define CVI_MAPI_SUCCESS           ((int)(0))
#define CVI_MAPI_ERR_FAILURE       ((int)(-1001))
#define CVI_MAPI_ERR_NOMEM         ((int)(-1002))
#define CVI_MAPI_ERR_TIMEOUT       ((int)(-1003))
#define CVI_MAPI_ERR_INVALID       ((int)(-1004))


int creat_video_frame_byaddr(const void* viraddr, const xmedia_u64& phyaddr, const int& src_w, const int& src_h, xmedia_video_pixel_format fmt,
                                 xmedia_video_frame_info *inoutput_frame, xmedia_u64 &inoutput_frame_viraddr);
/* VGS 支持对一幅图像进行缩放, 最大支持图像宽高均放大 16 倍,最大支持图像宽高均缩小 30 倍. 支持单分量（Y）缩放 */
int api_cv_resize(xmedia_video_frame_info *input_frame, xmedia_video_frame_info *output_frame);

int api_cv_roi_resize(xmedia_video_frame_info *input_frame, cv_rect_t& roi, xmedia_video_frame_info *output_frame);

#endif
