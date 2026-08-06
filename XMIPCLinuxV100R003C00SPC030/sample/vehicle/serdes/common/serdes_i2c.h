/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#ifndef __SERDES_I2C_CTR_H__
#define __SERDES_I2C_CTR_H__


#include <stdio.h>
#include <ctype.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <linux/i2c-dev.h>
#include <linux/fb.h>

#define XM_SERDES

#define SERDES_SUCCESS (0)
#define SERDES_FAILED (-1)
#define SERDES_NULL (0L)
#define SERDES_ADDR_BYTE 2
#define SERDES_DATA_BYTE 1
#define MAX_MASTER_I2C_NUM 8

int OpenI2C(unsigned char i2c_dev);
int CloseI2C(int fd);
unsigned int ReadI2C(int fd, unsigned int addr,unsigned int reg_addr,unsigned int read_mode);
unsigned int WriteI2C(int fd, unsigned int addr,unsigned int reg_addr,unsigned int value,unsigned int write_mode);

#endif