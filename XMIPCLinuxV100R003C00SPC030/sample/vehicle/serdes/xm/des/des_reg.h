
/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#ifndef __DES_REG_H__
#define __DES_REG_H__

#include <stdio.h>
#include <stdint.h>
#include <limits.h>
#include <unistd.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <fcntl.h>
#include <errno.h>
#include <unistd.h>
#include <signal.h>
#include <stdbool.h>
#include <sys/ioctl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <ctype.h>

#define SERDES_DEV_MAX_NUM 4
#define SERDES_I2C_INVALID -1
#define MAX_DES_I2C_NUM 2

#define I2C0 0
#define I2C1 1
#define MIPI_TX0 0
#define MIPI_TX1 1
#define LINK0_SEL 0
#define LINK1_SEL 1
#define LINK2_SEL 2
#define LINK3_SEL 3
#define MAX_NUM_SERIALIZER (4)
#define MAX_NUM_AGGT (2)
#define MAX_NUM_MIPI (2)
#define SERDES_CTR_MAX_NUM  (6)

/*addr*/
//i2c
#define SER_I2C_ADDR 0x20
#define DES_LINK_SEL_GER_ADDR 0X0419
#define I2C_CONTROL_TIMEOUT_ENABLE_ADDR 0x0402
#define I2C_RX_PORT_CTL_ADDR 0x0405
#define LINK_I2C_CONFIG_ADDR 0x0406
#define LINK_DEVICE_ID_ADDR 0x0407
#define LINK_DEVICE_ALIAS_ID_ADDR 0x0408
#define LINK_SLAVE0_ID_ADDR 0x0409
#define LINK_SLAVE0_ALIAS_ID 0x040a
#define I2C_LINK_TIME_OUT_NUM 0x0420
#define LOCAL_TIME_OUT_INT_EN_ADDR 0x0443
#define I2C_MSGC_CRC_INT_EN_ADDR 0x0444
#define I2C_FUSA_INT_EN_ADDR 0x0445
#define DES_STATUS_ADDR 0x6013
#define SYS_RESET_ADDR 0x25
//AGGT

#define FWD_SEL_EN_ADDR 0x2507
#define FWD_MODE_ADDR  0x2508
#define LINK_VC_REMAP_ADDR(link_num) (0x2503+link_num)
#define VCREMAP_EN_ADDR 0x250d
#define FWD_REPLICATE_ADDR 0x250b

#define D100_FRAME_NUM_ADDR(link_num) (0x25c4+link_num)
#define D100_HEIGHT_ADDR(link_num) (0x2580+(link_num)*17)
#define D100_WIDTH_ADDR(link_num) (0x2589+(link_num)*17)
#define D100_UNPACK_ADDR 0x3010
//GPIO
#define GPIO_CTR0_OFFSET_ADDR(gpio_num) ((gpio_num * 2) + 1)
#define GPIO_CTR1_OFFSET_ADDR(gpio_num) ((gpio_num * 2) + 2)
#define IO_MUX0_CTRL0_ADDR(gpio_num) (0x0040 + GPIO_CTR0_OFFSET_ADDR(gpio_num))
#define IO_MUX0_CTRL1_ADDR(gpio_num) (0x0040 + GPIO_CTR1_OFFSET_ADDR(gpio_num))

#define GPOI_BASE_ADDR 0x0800
#define GPOI_REV_CDLY_ADDR  0x0801
#define GPOI_STATUS0_ADDR   0x0802
#define GPOI_STATUS1_ADDR   0x0803
#define GPOI_STATUS2_ADDR   0x0804
#define GPIO_REG0_OFFSET_ADDR(gpio_num) ((gpio_num * 4) + 5)
#define GPIO_REG1_OFFSET_ADDR(gpio_num) ((gpio_num * 4) + 6)
#define GPIO_REG2_OFFSET_ADDR(gpio_num) ((gpio_num * 4) + 7)
#define GPIO_REG3_OFFSET_ADDR(gpio_num) ((gpio_num * 4) + 8)
#define GPIO_CTR0_ADDR(gpio_num) (GPOI_BASE_ADDR + GPIO_REG0_OFFSET_ADDR(gpio_num))
#define GPIO_CTR1_ADDR(gpio_num) (GPOI_BASE_ADDR + GPIO_REG1_OFFSET_ADDR(gpio_num))
#define GPIO_CTR2_ADDR(gpio_num) (GPOI_BASE_ADDR + GPIO_REG2_OFFSET_ADDR(gpio_num))
#define GPIO_CTR3_ADDR(gpio_num) (GPOI_BASE_ADDR + GPIO_REG3_OFFSET_ADDR(gpio_num))
#define GPIO_INT_CTRL0_ADDR 0x0849
#define GPIO_INT_CTRL1_ADDR 0x084a
#define GPIO_INT_STAT0_ADDR 0x084b
#define GPIO_INT_STAT1_ADDR 0x084c
#define FS_CTRL_ADDR        0x084d
#define FS_HIGH_TIME_1_ADDR 0x084e
#define FS_HIGH_TIME_0_ADDR 0x084f
#define FS_LOW_TIME_1_ADDR  0x0850
#define FS_LOW_TIME_0_ADDR  0x0851
//MIPI
#define MIPI_RESET_CTR_ADDR 0x0029
#define MIPI_TX_ESC_SEL_ADDR(sel_num) ((sel_num) == 0 ? 0x3e : 0x3f)
#define MIPI_CSI_PORT_SEL_ADDR 0x01e0
#define MIPI_DATARATE_CTR0_ADDR 0x7804
#define MIPI_DATA_LANE_NUM_ADDR 0x780a
#define MIPI_VC_EN_ADDR(vc_num) (0x780c+vc_num)
#define MIPI_PHY_CTR1_ADDR 0x7833
#define MIPI_PHY_CTR2_ADDR 0x7854
#define MIPI_PYH_SWAP0_ADDR 0x8004
#define MIPI_PYH_SWAP1_ADDR 0x8005
#define MIPI_PYH_SWAP2_ADDR 0x8006
#define MIPI_PMA_EN_ADDR 0x8090
#define MIPI_DATARATE_CTR1_ADDR 0x8100
#define MIPI_DATARATE_CTR2_ADDR 0x8108
#define MIPI_DATARATE_CTR3_ADDR 0x8110
#define MIPI_DATARATE_CTR4_ADDR 0x8114
#define MIPI_DATARATE_CTR5_ADDR 0x811c
#define MIPI_DATARATE_CTR6_ADDR 0x8120
#define MIPI_DATARATE_CTR7_ADDR 0x8134
#define MIPI_DATARATE_CTR8_ADDR 0x8138
#define MIPI_DATARATE_CTR9_ADDR 0x814c
#define MIPI_DATARATE_CTR10_ADDR 0x814d
#define MIPI_DATARATE_CTR11_ADDR 0x8158
#define MIPI_DATARATE_CTR12_ADDR 0x8168
#define MIPI_PLL_ENABLE_ADDR 0x8200
#define MIPI_DATARATE_CTR13_ADDR 0x8201
#define MIPI_DATARATE_CTR14_ADDR 0x8204
#define MIPI_DATARATE_CTR15_ADDR 0x8205
#define MIPI_DATARATE_CTR16_ADDR 0x8206

/*value*/
//i2c
#define SYS_HARD_RESET 0x2
#define SYS_SOFT_RESET 0x1
#define I2C_TIMEOUT_ENABLE 0x19
#define LINK_READ_SEL(sel_num) (sel_num<<4)
#define LINK0_ENABLE(enable)   (enable << 0)
#define LINK1_ENABLE(enable)   (enable << 1)
#define LINK2_ENABLE(enable)   (enable << 2)
#define LINK3_ENABLE(enable)   (enable << 3)
//aggt
#define AGGT_ENABLE 0x03
#define REMAP_DEFAULT_VALUE 0xe4

#define GPIO_OUTPUT_CTR 0x80
#define GPIO_OUTPUT_DEVICE_STATE_MODE 0x6
#define GPIO_OUTPUT_HIGH 0x1
#define GPIO_OUTPUT_LOW 0x0
//mipi
#define MIPI_VC_EN 0x1d
#define MIPI_RESET(sel_num) ((sel_num) == 0 ? 0x57 : 0x5d)
#define MIPI_UNRESET 0x55
#define MIPI_4_DATA_LANE 0x1f
#define MIPI_3_DATA_LANE 0x17
#define MIPI_2_DATA_LANE 0x13
#define MIPI_1_DATA_LANE 0x11
#define MIPI_DATARATE_MORE_1500 0x8d
#define MIPI_DATARATE_LESS_1500 0x0c
#define MIPI_PMA_EN 0x20
#define MIPI_CSI_PORT_SEL(sel_num) ((sel_num) == 0 ? 0x1 : 0x12)
#define MIPI_PYH_SWAP0(sel_num) ((sel_num) == 0 ? 0x5f : 0x80)
#define MIPI_PYH_SWAP1(sel_num) ((sel_num) == 0 ? 0xc8 : 0x0b)
#define MIPI_PYH_SWAP2(sel_num) ((sel_num) == 0 ? 0x08 : 0x04)
#define MIPI_DATARATE_MORE_1500_CTR0 0x01
#define MIPI_DATARATE_MORE_1500_CTR1 0x8d
#define MIPI_DATARATE_MORE_1500_CTR2 0x05
#define MIPI_PLL_ENABLE 0x41

#endif