#ifndef __SVP_MOVEMENT__
#define __SVP_MOVEMENT__

#include "svp_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

xmedia_s32 svp_detect_movement(svp_movement_result *movement_result, xmedia_svp_detect_result_info* result,
                              detect_param *param);

#ifdef __cplusplus
}
#endif

#endif
