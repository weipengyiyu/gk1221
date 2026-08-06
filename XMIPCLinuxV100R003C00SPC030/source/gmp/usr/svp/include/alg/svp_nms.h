#ifndef __SVP_NMS_H__
#define __SVP_NMS_H__
#include <math.h>
#include <stdlib.h>
#include "xmedia_svp_std.h"
#include "xmedia_svp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SVP_EPSILON 0.000001f

xmedia_s32 det_nms(xmedia_svp_detect_result *vec_bbox, xmedia_u32 vec_bbox_len,
                                                      xmedia_float threshold, xmedia_u32 *picked_bbox_len);
xmedia_float iou(xmedia_svp_detect_result *box1, xmedia_svp_detect_result *box2);
xmedia_float iou_with_negative(xmedia_svp_detect_result *box1, xmedia_svp_detect_result *box2);

#ifdef __cplusplus
}
#endif

#endif
