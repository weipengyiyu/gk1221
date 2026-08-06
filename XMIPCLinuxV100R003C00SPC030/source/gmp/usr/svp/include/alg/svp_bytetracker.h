#ifndef __SVP_BYTETRACKER__
#define __SVP_BYTETRACKER__

#include "svp_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

xmedia_s32 svp_bytetracker(xmedia_svp_detect_result_info* result, svp_tracklet* tracklet, detect_param* param,
    xmedia_s32* tracker_idx, xmedia_bool* id_flag);

xmedia_s32 assignment_optimal(xmedia_s32* assignment, xmedia_float* dist_matrix_in, xmedia_u32 row,
    xmedia_u32 col);

xmedia_s32 svp_bytetracker_set_attr(detect_param *param, const xmedia_svp_bytetracker_attr attr);

xmedia_s32 svp_bytetracker_get_attr(detect_param *param, xmedia_svp_bytetracker_attr *attr);

#ifdef __cplusplus
}
#endif

#endif
