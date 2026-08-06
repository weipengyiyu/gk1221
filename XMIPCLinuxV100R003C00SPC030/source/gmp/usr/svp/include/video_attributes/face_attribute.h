#ifndef __FACE_ATTRIBUTE__
#define __FACE_ATTRIBUTE__

#include <stdio.h>
#include <string.h>

#include "xmedia_svp_std.h"
#include "xmedia_svp.h"
#include "svp_comm.h"
#include "yolov5.h"
#include "svp_bytetracker.h"

#ifdef __cplusplus
extern "C" {
#endif

xmedia_s32 video_attribute_face_create(xmedia_svp_complex_module *mod);
xmedia_s32 video_attribute_face_destroy(xmedia_svp_complex_module *mod);

#ifdef __cplusplus
}
#endif

#endif
