/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#ifndef __SAMPLE_SERDES_H__
#define __SAMPLE_SERDES_H__

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "common.h"
#include "xmedia_type.h"
#include "sample_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    xmedia_u32 work_mode;
    xmedia_u32 chn_mask;
    xmedia_u32 i2c0;
    xmedia_u32 i2c1;
    xmedia_s32 sensor_type;
    xmedia_bool thread_start;
} sample_vcl_serdes_cfg;

xmedia_s32 s100_d100_init(sample_vcl_serdes_cfg *serdes_cfg);

xmedia_void s100_d100_deinit(xmedia_void);

#ifdef __cplusplus
}
#endif

#endif

