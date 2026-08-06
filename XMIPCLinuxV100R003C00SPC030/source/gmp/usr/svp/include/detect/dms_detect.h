#ifndef __DMS_DETECT_H__
#define __DMS_DETECT_H__

#include <stdio.h>
#include <string.h>
#include <math.h>

#include "xmedia_svp_std.h"
#include "xmedia_svp.h"
#include "svp_comm.h"
#include "yolov5.h"
#include "yolov8.h"
#include "svp_bytetracker.h"
#include "svp_movement.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DMS_KEYPOINT 68
#define DMS_CLOSE_EYES_WARN_TIME 1
#define DMS_YAWN_WARN_TIME 1
#define DMS_DISTRACT_WARN_TIME 1
#define DMS_SMOKE_WARN_TIME 1
#define DMS_PHONE_WARN_TIME 1
#define DMS_INT_FRAME 5
#define DMS_EYES_THRE 0.25
#define DMS_OUT_MOUTH_THRES 1.3
#define DMS_IN_MOUTH_THRES 0.7
#define DMS_SMOKE_THRES 0.1
#define DMS_PHONE_THRES 0.1

typedef struct {
    detect_param *detect_info;
    xmedia_u32 warn_time;
} xmedia_svp_dms_information;

typedef struct {
    xmedia_svp_task_cfg cfg;
    xmedia_svp_dms_information info;
    xmedia_void *priv;
} xmedia_svp_dms_context;

typedef struct {
    time_t close_eyes_start_time;
    time_t yawn_start_time;
    time_t phone_start_time;
    time_t smoke_start_time;
    time_t distract_start_time;
    xmedia_bool close_eyes;
    xmedia_bool yawn;
    xmedia_bool phone;
    xmedia_bool smoke;
    xmedia_bool distract;
    xmedia_s32 id;
    xmedia_u8 close_eyes_frame;
    xmedia_u8 yawn_frame;
    xmedia_u8 phone_frame;
    xmedia_u8 smoke_frame;
    xmedia_u8 distract_frame;
    xmedia_u8 id_frame;
} svp_dms_alarm_report;

xmedia_s32 detect_dms_init(xmedia_void *context, const xmedia_svp_task_cfg cfg);

xmedia_s32 detect_dms_uninit(xmedia_void *context);

xmedia_s32 detect_dms_set_attr(xmedia_void *context, const xmedia_svp_dms_attr *task_attr);

xmedia_s32 detect_dms_get_attr(xmedia_void *context, xmedia_svp_dms_attr *task_attr);

xmedia_s32 detect_dms_process(xmedia_void *context, const xmedia_svp_task_input *input,
    xmedia_svp_dms_result *output);

#ifdef __cplusplus
}
#endif

#endif
