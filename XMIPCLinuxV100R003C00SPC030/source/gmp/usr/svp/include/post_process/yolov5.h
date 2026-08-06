#ifndef __YOLOV5__
#define __YOLOV5__
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <sys/stat.h>

#include "svp_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifdef USE_NEON_VFPV4
#include <arm_neon.h>
#endif

xmedia_s32 detect_process(detect_param *param, const xmedia_svp_input_image *input_image,
                                xmedia_svp_detect_result_info *result, const xmedia_svp_detect_anchors anchors_yaml);
xmedia_s32 detect_init(detect_param *param, const xmedia_svp_alg_type type,
                       const xmedia_svp_modules *model, xmedia_s32 layer_num);
xmedia_s32 detect_deinit(detect_param *param);
xmedia_s32 detect_set_attr(detect_param *param, const xmedia_svp_detect_base_attr *ex_attr);
xmedia_s32 detect_get_attr(detect_param *param, xmedia_svp_detect_base_attr *ex_attr);
xmedia_s32 svp_get_detect_result_yolov5_bz(detect_param *param, xmedia_svp_detect_result_info *result,
        const xmedia_svp_detect_anchors anchors_yaml);

#ifdef __cplusplus
}
#endif

#endif
