#ifndef __MEDIA_SAMPLE_H__
#define __MEDIA_SAMPLE_H__

#include <stdio.h>

#include "xmedia_type.h"
#include "drv_vi.h"
#include "drv_isp.h"
#include "xmedia_ae.h"
#include "xmedia_awb.h"
#include "i2c_dev.h"
#include "i2c.h"
#include "compile.h"
#include "serdes.h"

//#define SENSOR_SC3338_SUPPORT 1
//#define SENSOR_SC450AI_SUPPORT 1
//#define SENSOR_OS08A20_SUPPORT 1
//#define SENSOR_GC2053_SUPPORT 1
#define SENSOR_OX03F10_SUPPORT 1

#ifdef CONFIG_MEDIA_SAMPLE_QUICKSTART
xmedia_s32 quickstart_media_preinit(void);
xmedia_s32 quickstart_media_start(void);
#endif

#ifdef CONFIG_MEDIA_SAMPLE_AOV
xmedia_s32 aov_media_preinit(void);
xmedia_s32 aov_media_start(void);
#endif

#endif /*__MEDIA_SAMPLE_H__*/
