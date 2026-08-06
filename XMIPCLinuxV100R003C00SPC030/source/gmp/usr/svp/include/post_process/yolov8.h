#ifndef __YOLOV8__
#define __YOLOV8__

#include "svp_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

xmedia_s32 yolov8_init(detect_param *param, const xmedia_svp_modules *model);

xmedia_s32 detect_keypoint_process(detect_param *param, const xmedia_svp_input_image *input_image,
    xmedia_svp_detect_result_info *result, xmedia_svp_detect_keypoint_result_info *keypoints);

#ifdef __cplusplus
}
#endif

#endif
