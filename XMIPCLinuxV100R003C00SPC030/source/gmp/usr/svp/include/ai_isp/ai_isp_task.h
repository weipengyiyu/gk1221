#ifndef __AI_ISP_TASK_H__
#define __AI_ISP_TASK_H__

#include <stdio.h>
#include <string.h>

#include "xmedia_svp_std.h"
#include "xmedia_svp.h"
#include "svp_comm.h"
#include "yolov5.h"
#include "svp_bytetracker.h"
#include "svp_movement.h"

typedef struct {
    xmedia_svp_task_cfg cfg;
    xmedia_npu_model   npu_model;      // 直接保存 NPU 模型句柄
} xmedia_svp_ai_isp_context;

#ifdef __cplusplus
extern "C" {
#endif

xmedia_s32 ai_isp_init(xmedia_void *context, const xmedia_svp_task_cfg cfg);
xmedia_s32 ai_isp_uninit(xmedia_void *context);
xmedia_s32 ai_isp_set_attr(xmedia_void *context, const xmedia_svp_ai_isp_attr *attr);
xmedia_s32 ai_isp_get_attr(xmedia_void *context, xmedia_svp_ai_isp_attr *attr);
xmedia_s32 ai_isp_process(xmedia_void *context, const xmedia_svp_task_input *input,
                          xmedia_svp_ai_isp_attr *output);

#ifdef __cplusplus
}
#endif

#endif // __AI_ISP_TASK_H__
