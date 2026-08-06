#ifndef __RCNN_DETECT_720P_H__
#define __RCNN_DETECT_720P_H__

#include <stdio.h>
#include <string.h>

#include "xmedia_svp_std.h"
#include "xmedia_svp.h"
#include "svp_nms.h"
#include "xmedia_svp_quantize.h"
#include "svp_core.h"
#include "yolov5.h"
#include "svp_bytetracker.h"
#include "svp_movement.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    detect_param *detect_info;
    xmedia_u64 resize_phyaddr;
    xmedia_s32 tracker_idx;
    xmedia_bool *id_flag;
    xmedia_u32 change_thr;
    svp_ive_img sad_pre_img;
    xmedia_bool pre_img_fill;
} svp_rcnn_720p_info;

typedef struct {
    xmedia_svp_task_cfg cfg;
    svp_rcnn_720p_info info;
    xmedia_void *priv;
} xmedia_svp_rcnn_720p_context;

xmedia_s32 rcnn_detect_720p_init(xmedia_void *context, const xmedia_svp_task_cfg cfg);

xmedia_s32 rcnn_detect_720p_uninit(xmedia_void *context);

xmedia_s32 rcnn_detect_720p_set_attr(xmedia_void *context, const xmedia_svp_rcnn_attr *task_attr);

xmedia_s32 rcnn_detect_720p_get_attr(xmedia_void *context, xmedia_svp_rcnn_attr *task_attr);

xmedia_s32 rcnn_detect_720p_process(xmedia_void *context, const xmedia_svp_task_input *input,
    xmedia_svp_detect_result_info *output);

#ifdef __cplusplus
}
#endif

#endif
