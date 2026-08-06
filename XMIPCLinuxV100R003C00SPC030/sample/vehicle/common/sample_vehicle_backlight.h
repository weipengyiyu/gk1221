/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#ifndef __SAMPLE_VEHICLE_BACKLIGHT_H__
#define __SAMPLE_VEHICLE_BACKLIGHT_H__

#include "sample_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    xmedia_s32 pipe;
    xmedia_s32 sensor_type;
} sample_vehicle_backlight_param;

xmedia_s32 sample_vehicle_backlight_create_task(sample_vehicle_backlight_param *param);
xmedia_s32 sample_vehicle_backlight_destroy_task(xmedia_void);

xmedia_s32 sample_vehicle_backlight_init(xmedia_void);
xmedia_s32 sample_vehicle_backlight_deinit(xmedia_void);
xmedia_s32 sample_vehicle_backlight_set_dutycycle(xmedia_u32 duty_of_million);

#ifdef __cplusplus
}
#endif

#endif
