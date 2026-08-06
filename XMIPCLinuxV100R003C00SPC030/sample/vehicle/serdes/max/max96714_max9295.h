/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#ifndef __MAX_CTR_H__
#define __MAX_CTR_H__

#include "serdes_i2c.h"

#define MAX_9295_ADDR 0x80
#define MAX_96714_ADDR 0x50

int max96714_9295_init(int i2c_dev);
void max96714_9295_deinit(void);

#endif