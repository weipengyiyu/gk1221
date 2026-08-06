#ifndef __OFF_DUTY_DETECT__
#define __OFF_DUTY_DETECT__

#include "svp_comm.h"
#include "yolov5.h"
#include "svp_bytetracker.h"
#include "svp_movement.h"

#ifdef __cplusplus
extern "C" {
#endif

xmedia_s32 xmedia_process_off_duty_detect(xmedia_s32 handle, xmedia_svp_input_image *svp_src_img,
    xmedia_svp_off_duty_input_info *input_info, xmedia_svp_off_duty_output_info *output_info);


#ifdef __cplusplus
}
#endif

#endif
