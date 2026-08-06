#include <stdio.h>
#include <string.h>
#include "i2c_dev.h"
#include "sc202cs.h"
#include "sc202cs_ctrl.h"

static xmedia_s32 g_sc202cs_i2c_addr[XMEDIA_SENSOR_DEV_MAX_NUM] =
                                                       { [0 ...(XMEDIA_SENSOR_DEV_MAX_NUM - 1)] = SENSOR_I2C_INVALID };

static xmedia_s32 g_sc202cs_i2c_fd[XMEDIA_SENSOR_DEV_MAX_NUM] =
                                                       { [0 ...(XMEDIA_SENSOR_DEV_MAX_NUM - 1)] = SENSOR_I2C_INVALID };

#define SC202CS_REG_ADDR_MIRROR_FLIP 0x3221

/*
 * 函数功能: sc202cs MIPI 1lane 线性模式初始化序列 - 1600x1200x30fps
 * 函数参数：
 *      dev -  sensor 设备号
 * 返回值：
 *
 */
static xmedia_s32 sc202cs_1lane_linear_1600x1200_init(xmedia_u32 dev)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    ret |= sc202cs_write_reg(dev, 0x0103,0x01);
    ret |= sc202cs_write_reg(dev, 0x0100,0x00);
    ret |= sc202cs_write_reg(dev, 0x36e9,0x80);
    ret |= sc202cs_write_reg(dev, 0x36e9,0x24);
    ret |= sc202cs_write_reg(dev, 0x301f,0x44);
    ret |= sc202cs_write_reg(dev, 0x320c,0x06);
    ret |= sc202cs_write_reg(dev, 0x320d,0x80);
    ret |= sc202cs_write_reg(dev, 0x320e,0x05);
    ret |= sc202cs_write_reg(dev, 0x320f,0xa2);
    ret |= sc202cs_write_reg(dev, 0x3250,0x40);
    ret |= sc202cs_write_reg(dev, 0x3301,0xff);
    ret |= sc202cs_write_reg(dev, 0x3304,0x68);
    ret |= sc202cs_write_reg(dev, 0x3306,0x40);
    ret |= sc202cs_write_reg(dev, 0x3308,0x08);
    ret |= sc202cs_write_reg(dev, 0x3309,0xa8);
    ret |= sc202cs_write_reg(dev, 0x330b,0xb0);
    ret |= sc202cs_write_reg(dev, 0x330c,0x18);
    ret |= sc202cs_write_reg(dev, 0x330d,0xff);
    ret |= sc202cs_write_reg(dev, 0x330e,0x20);
    ret |= sc202cs_write_reg(dev, 0x331e,0x59);
    ret |= sc202cs_write_reg(dev, 0x331f,0x99);
    ret |= sc202cs_write_reg(dev, 0x3333,0x10);
    ret |= sc202cs_write_reg(dev, 0x335e,0x06);
    ret |= sc202cs_write_reg(dev, 0x335f,0x08);
    ret |= sc202cs_write_reg(dev, 0x3364,0x1f);
    ret |= sc202cs_write_reg(dev, 0x337c,0x02);
    ret |= sc202cs_write_reg(dev, 0x337d,0x0a);
    ret |= sc202cs_write_reg(dev, 0x338f,0xa0);
    ret |= sc202cs_write_reg(dev, 0x3390,0x01);
    ret |= sc202cs_write_reg(dev, 0x3391,0x03);
    ret |= sc202cs_write_reg(dev, 0x3392,0x1f);
    ret |= sc202cs_write_reg(dev, 0x3393,0xff);
    ret |= sc202cs_write_reg(dev, 0x3394,0xff);
    ret |= sc202cs_write_reg(dev, 0x3395,0xff);
    ret |= sc202cs_write_reg(dev, 0x33a2,0x04);
    ret |= sc202cs_write_reg(dev, 0x33ad,0x0c);
    ret |= sc202cs_write_reg(dev, 0x33b1,0x20);
    ret |= sc202cs_write_reg(dev, 0x33b3,0x38);
    ret |= sc202cs_write_reg(dev, 0x33f9,0x40);
    ret |= sc202cs_write_reg(dev, 0x33fb,0x48);
    ret |= sc202cs_write_reg(dev, 0x33fc,0x0f);
    ret |= sc202cs_write_reg(dev, 0x33fd,0x1f);
    ret |= sc202cs_write_reg(dev, 0x349f,0x03);
    ret |= sc202cs_write_reg(dev, 0x34a6,0x03);
    ret |= sc202cs_write_reg(dev, 0x34a7,0x1f);
    ret |= sc202cs_write_reg(dev, 0x34a8,0x38);
    ret |= sc202cs_write_reg(dev, 0x34a9,0x30);
    ret |= sc202cs_write_reg(dev, 0x34ab,0xb0);
    ret |= sc202cs_write_reg(dev, 0x34ad,0xb0);
    ret |= sc202cs_write_reg(dev, 0x34f8,0x1f);
    ret |= sc202cs_write_reg(dev, 0x34f9,0x20);
    ret |= sc202cs_write_reg(dev, 0x3630,0xa0);
    ret |= sc202cs_write_reg(dev, 0x3631,0x92);
    ret |= sc202cs_write_reg(dev, 0x3632,0x64);
    ret |= sc202cs_write_reg(dev, 0x3633,0x43);
    ret |= sc202cs_write_reg(dev, 0x3637,0x49);
    ret |= sc202cs_write_reg(dev, 0x363a,0x85);
    ret |= sc202cs_write_reg(dev, 0x363c,0x0f);
    ret |= sc202cs_write_reg(dev, 0x3650,0x31);
    ret |= sc202cs_write_reg(dev, 0x3670,0x0d);
    ret |= sc202cs_write_reg(dev, 0x3674,0xc0);
    ret |= sc202cs_write_reg(dev, 0x3675,0xa0);
    ret |= sc202cs_write_reg(dev, 0x3676,0xa0);
    ret |= sc202cs_write_reg(dev, 0x3677,0x92);
    ret |= sc202cs_write_reg(dev, 0x3678,0x96);
    ret |= sc202cs_write_reg(dev, 0x3679,0x9a);
    ret |= sc202cs_write_reg(dev, 0x367c,0x03);
    ret |= sc202cs_write_reg(dev, 0x367d,0x0f);
    ret |= sc202cs_write_reg(dev, 0x367e,0x01);
    ret |= sc202cs_write_reg(dev, 0x367f,0x0f);
    ret |= sc202cs_write_reg(dev, 0x3698,0x83);
    ret |= sc202cs_write_reg(dev, 0x3699,0x86);
    ret |= sc202cs_write_reg(dev, 0x369a,0x8c);
    ret |= sc202cs_write_reg(dev, 0x369b,0x94);
    ret |= sc202cs_write_reg(dev, 0x36a2,0x01);
    ret |= sc202cs_write_reg(dev, 0x36a3,0x03);
    ret |= sc202cs_write_reg(dev, 0x36a4,0x07);
    ret |= sc202cs_write_reg(dev, 0x36ae,0x0f);
    ret |= sc202cs_write_reg(dev, 0x36af,0x1f);
    ret |= sc202cs_write_reg(dev, 0x36bd,0x22);
    ret |= sc202cs_write_reg(dev, 0x36be,0x22);
    ret |= sc202cs_write_reg(dev, 0x36bf,0x22);
    ret |= sc202cs_write_reg(dev, 0x36d0,0x01);
    ret |= sc202cs_write_reg(dev, 0x370f,0x02);
    ret |= sc202cs_write_reg(dev, 0x3721,0x6c);
    ret |= sc202cs_write_reg(dev, 0x3722,0x8d);
    ret |= sc202cs_write_reg(dev, 0x3725,0xc5);
    ret |= sc202cs_write_reg(dev, 0x3727,0x14);
    ret |= sc202cs_write_reg(dev, 0x3728,0x04);
    ret |= sc202cs_write_reg(dev, 0x37b7,0x04);
    ret |= sc202cs_write_reg(dev, 0x37b8,0x04);
    ret |= sc202cs_write_reg(dev, 0x37b9,0x06);
    ret |= sc202cs_write_reg(dev, 0x37bd,0x07);
    ret |= sc202cs_write_reg(dev, 0x37be,0x0f);
    ret |= sc202cs_write_reg(dev, 0x3901,0x02);
    ret |= sc202cs_write_reg(dev, 0x3903,0x40);
    ret |= sc202cs_write_reg(dev, 0x3905,0x8d);
    ret |= sc202cs_write_reg(dev, 0x3907,0x00);
    ret |= sc202cs_write_reg(dev, 0x3908,0x41);
    ret |= sc202cs_write_reg(dev, 0x391f,0x41);
    ret |= sc202cs_write_reg(dev, 0x3933,0x80);
    ret |= sc202cs_write_reg(dev, 0x3934,0x02);
    ret |= sc202cs_write_reg(dev, 0x3937,0x6f);
    ret |= sc202cs_write_reg(dev, 0x393a,0x01);
    ret |= sc202cs_write_reg(dev, 0x393d,0x01);
    ret |= sc202cs_write_reg(dev, 0x393e,0xc0);
    ret |= sc202cs_write_reg(dev, 0x39dd,0x41);
    ret |= sc202cs_write_reg(dev, 0x3e00,0x00);
    ret |= sc202cs_write_reg(dev, 0x3e01,0x59);
    ret |= sc202cs_write_reg(dev, 0x3e02,0xc0);
    ret |= sc202cs_write_reg(dev, 0x3e09,0x00);
    ret |= sc202cs_write_reg(dev, 0x4509,0x28);
    ret |= sc202cs_write_reg(dev, 0x450d,0x61);
    ret |= sc202cs_write_reg(dev, 0x4800,0x44);
    ret |= sc202cs_write_reg(dev, 0x0100,0x01);

    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sc202cs_write_reg failed\n");
        return XMEDIA_FAILURE;
    } else {
        SENSOR_PRINT("=================================================================================\n");
        SENSOR_PRINT("========= SC202CS_24MInput_MIPI_1lane_10bit_1600x1200_30fps init success!==========\n");
        SENSOR_PRINT("=================================================================================\n");
        return XMEDIA_SUCCESS;
    }
}

static xmedia_void sc202cs_slave_init(xmedia_u32 dev)
{
    sc202cs_write_reg(dev, 0x0100, 0x00);
    sc202cs_write_reg(dev, 0x3222, 0x02);
    sc202cs_write_reg(dev, 0x3225, 0x10);
    sc202cs_write_reg(dev, 0x3224, 0x92);
    sc202cs_write_reg(dev, 0x3230, 0x00);
    sc202cs_write_reg(dev, 0x3231, 0x04);
    sc202cs_write_reg(dev, 0x300a, 0x20);
    sc202cs_write_reg(dev, 0x322e, 0x09);
    sc202cs_write_reg(dev, 0x322f, 0xc0);
    sc202cs_write_reg(dev, 0x0100, 0x01);

    SENSOR_PRINT("====== SC202cs slave setting init success!=======\n");
}

xmedia_s32 sc202cs_init_image(xmedia_u32 dev, xmedia_u8 image_mode, xmedia_sensor_work_mode work_mode)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    switch(image_mode) {
        case SC202CS_2M_1600X1200_10BIT_LINEAR_MODE:
            ret = sc202cs_1lane_linear_1600x1200_init(dev);
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support, please check image param!\n");
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    if (work_mode == XMEDIA_SENSOR_WORK_MODE_SLAVE && image_mode == SC202CS_2M_1600X1200_10BIT_LINEAR_MODE) {
        sc202cs_slave_init(dev);
    }

    return ret;
}

SENSOR_PRIORITY_FUNC xmedia_s32 sc202cs_set_slave_addr(xmedia_u32 dev, xmedia_u32 slave_addr)
{
    xmedia_s32 ret;

    if (g_sc202cs_i2c_fd[dev] < 0) {
        SENSOR_PRINT("Sensor dev [%d], i2c not open. please init i2c at first.\n", dev);
        return XMEDIA_ERRCODE_NOT_INIT;
    }

    ret = i2c_set_slave_addr(g_sc202cs_i2c_fd[dev], slave_addr);
    if (ret < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "I2C_SLAVE_FORCE error!\n");
        i2c_close(g_sc202cs_i2c_fd[dev]);
        g_sc202cs_i2c_fd[dev] = SENSOR_I2C_INVALID;
        return XMEDIA_FAILURE;
    }

    g_sc202cs_i2c_addr[dev] = slave_addr;
    SENSOR_PRINT("Sensor dev [%d] set slave addr 0x%x success.\n", dev, slave_addr);

    return XMEDIA_SUCCESS;
}

SENSOR_PRIORITY_FUNC xmedia_s32 sc202cs_i2c_init(xmedia_u32 dev, xmedia_s8 i2c_dev, xmedia_u32 i2c_addr)
{
    xmedia_s32 ret;

    if (g_sc202cs_i2c_fd[dev] >= 0) {
        SENSOR_PRINT("====== Sensor dev [%d], i2c already init !=======\n", dev);
        return XMEDIA_SUCCESS;
    }

    if (i2c_dev == SENSOR_I2C_INVALID) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Sensor i2c dev invalid! Please set i2c dev at first!\n");
        return XMEDIA_ERRCODE_NOT_CONFIG;
    }

    g_sc202cs_i2c_fd[dev] = i2c_open(i2c_dev);
    if (g_sc202cs_i2c_fd[dev] < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Open /dev/i2c_drv-%u error!\n", i2c_dev);
        return XMEDIA_ERRCODE_OPEN_FAILED;
    }

    ret = sc202cs_set_slave_addr(dev, i2c_addr);
    SENSOR_CHECK_RET_RETURN(ret);
    SENSOR_PRINT("====== i2c[%d] init success!=======\n", i2c_dev);
    return XMEDIA_SUCCESS;
}

SENSOR_PRIORITY_FUNC xmedia_s32 sc202cs_i2c_exit(xmedia_u32 dev)
{
    xmedia_s32 ret;

    ret = i2c_close(g_sc202cs_i2c_fd[dev]);
    if(ret < 0 ) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d] close i2c failed!\n", dev);
        return ret;
    }

    g_sc202cs_i2c_fd[dev] = SENSOR_I2C_INVALID;

    return XMEDIA_SUCCESS;
}

SENSOR_PRIORITY_FUNC xmedia_s32 sc202cs_read_reg(xmedia_u32 dev, xmedia_u32 addr, xmedia_u32 *data)
{
    xmedia_s32 ret;
    xmedia_u8  buf[SC202CS_DATA_BYTE];

    if (g_sc202cs_i2c_fd[dev] < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d]'s i2c is not init!\n", dev);
        return XMEDIA_ERRCODE_NOT_INIT;
    }

    ret = i2c_read(g_sc202cs_i2c_fd[dev], g_sc202cs_i2c_addr[dev], addr, SC202CS_ADDR_BYTE, buf, SC202CS_DATA_BYTE);
    if (ret < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d] read i2c addr [0x%X] failed!\n", dev, addr);
        return ret;
    }

    *data = buf[0]; //SC202CS_DATA_BYTE == 1

    return XMEDIA_SUCCESS;
}

SENSOR_PRIORITY_FUNC xmedia_s32 sc202cs_write_reg(xmedia_u32 dev, xmedia_u32 addr, xmedia_u32 data)
{
    xmedia_u32 idx = 0;
    xmedia_s32 ret;
    xmedia_u8  buf[8];

    if (g_sc202cs_i2c_fd[dev] < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d]'s i2c is not init!\n", dev);
        return XMEDIA_ERRCODE_NOT_INIT;
    }

    buf[idx] = (addr >> 8) & 0xff;
    idx++;
    buf[idx] = addr & 0xff;
    idx++;
    buf[idx] = data & 0xff;

    ret = i2c_write(g_sc202cs_i2c_fd[dev], g_sc202cs_i2c_addr[dev], buf, SC202CS_ADDR_BYTE + SC202CS_DATA_BYTE);
    if (ret < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "I2C_WRITE error!\n");
        return XMEDIA_FAILURE;
    }
    return XMEDIA_SUCCESS;
}
xmedia_s32 sc202cs_set_mirror_flip(xmedia_u32 dev, xmedia_bool mirror_en, xmedia_bool flip_en)
{
    xmedia_s32 ret;
    xmedia_u32 mirror_flip_type;

    sc202cs_read_reg(dev, SC202CS_REG_ADDR_MIRROR_FLIP, &mirror_flip_type);

    if (mirror_en) {
        mirror_flip_type |= 0x06;
    } else {
        mirror_flip_type &= 0xf9;
    }

    if (flip_en) {
        mirror_flip_type |= 0x60;
    } else {
        mirror_flip_type &= 0x9f;
    }

    ret = sc202cs_write_reg(dev, SC202CS_REG_ADDR_MIRROR_FLIP, mirror_flip_type);

    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sc202cs_write_reg failed\n");
    }

    return XMEDIA_SUCCESS;
}
