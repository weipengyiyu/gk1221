/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#ifndef __SAMPLE_VEHICLE_ERR_RECOVERY_H__
#define __SAMPLE_VEHICLE_ERR_RECOVERY_H__

#include "sample_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

xmedia_s32 sample_vcl_err_recovery_init(sample_vcl_media_cfg *media_cfg);

xmedia_void sample_vcl_err_recovery_exit(xmedia_void);

#ifdef __cplusplus
}
#endif

#endif
