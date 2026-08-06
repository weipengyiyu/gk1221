#ifndef __FIREWORKS_DETECT_H__
#define __FIREWORKS_DETECT_H__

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

xmedia_s32 detect_fireworks_create(xmedia_svp_base_module* mod);
xmedia_s32 detect_fireworks_destroy(xmedia_svp_base_module* mod);

#ifdef __cplusplus
}
#endif

#endif
