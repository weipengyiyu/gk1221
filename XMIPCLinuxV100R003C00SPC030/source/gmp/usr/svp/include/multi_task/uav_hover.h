#ifndef __UAV_HOVER_H__
#define __UAV_HOVER_H__

#include <stdio.h>
#include <string.h>

#include "xmedia_svp_std.h"
#include "xmedia_svp.h"
#include "svp_comm.h"
#include "yolov5.h"
#include "svp_deepsort.h"
#include "svp_movement.h"
#include "gesture_recognition.h"

#ifdef __cplusplus
extern "C" {
#endif

#define UAV_IOU_THRES 0.5

typedef struct {
    xmedia_u32 focal_length_px;
    xmedia_u32 head_width;
    xmedia_u32 palm_width;
} svp_uav_distance_param;

typedef struct {
    detect_param *person_detect_info;
    detect_param *head_detect_info;
    detect_param *gesture_detect_info;
    recognition_attr *gesture_recognition_info;
    xmedia_svp_deepsort_context *deepsort_context;
} xmedia_svp_uav_information;

typedef struct {
    xmedia_svp_task_cfg cfg;
    xmedia_svp_uav_information info;
    xmedia_void *priv;
} xmedia_svp_uav_context;

xmedia_s32 uav_hover_init(xmedia_void *context, const xmedia_svp_task_cfg cfg);

xmedia_s32 uav_hover_uninit(xmedia_void *context);

xmedia_s32 uav_hover_set_attr(xmedia_void *context, const xmedia_svp_uav_attr *task_attr);

xmedia_s32 uav_hover_get_attr(xmedia_void *context, xmedia_svp_uav_attr *task_attr);

xmedia_s32 uav_hover_process(xmedia_void *context, const xmedia_svp_task_input *input,
    xmedia_svp_uav_result *output);

#ifdef __cplusplus
}
#endif

#endif
