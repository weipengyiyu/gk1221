#ifndef __BOUNDARY_DETECT__
#define __BOUNDARY_DETECT__

#include "svp_comm.h"
#include "yolov5.h"
#include "svp_bytetracker.h"
#include "svp_movement.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_RESERVE_POINT_NUM 20

xmedia_s32 xmedia_check_boundary_information(xmedia_svp_handle_info* handle_info,
    xmedia_svp_boundary_input_info *input_info, xmedia_svp_base_module *g_svp_module[]);

xmedia_s32 xmedia_process_frame_svp_boundary(xmedia_svp_handle_info* handle_info, xmedia_svp_input_image svp_src_img,
    xmedia_svp_boundary_input_info *input_info,xmedia_svp_boundary_output_info *output_info);

#ifdef __cplusplus
}
#endif

#endif
