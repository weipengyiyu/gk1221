#ifndef __NON_MOTORIZED_VEHICLE_DETECT__
#define __NON_MOTORIZED_VEHICLE_DETECT__

#include <stdio.h>
#include <string.h>

#include "xmedia_svp_std.h"
#include "xmedia_svp.h"
#include "svp_comm.h"
#include "yolov5.h"
#include "svp_bytetracker.h"
#include "svp_movement.h"

#ifdef __cplusplus
extern "C" {
#endif


xmedia_s32 detect_non_motorized_vehicle_create(xmedia_svp_base_module* mod);
xmedia_s32 detect_non_motorized_vehicle_destroy(xmedia_svp_base_module* mod);

#ifdef __cplusplus
}
#endif

#endif

