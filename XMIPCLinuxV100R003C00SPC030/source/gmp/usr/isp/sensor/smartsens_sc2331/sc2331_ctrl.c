#include <stdio.h>
#include <string.h>
#include "i2c_dev.h"
#include "sc2331.h"
#include "sc2331_ctrl.h"

static xmedia_s32 g_sc2331_i2c_addr[XMEDIA_SENSOR_DEV_MAX_NUM] =
                                                       { [0 ...(XMEDIA_SENSOR_DEV_MAX_NUM - 1)] = SENSOR_I2C_INVALID };

static xmedia_s32 g_sc2331_i2c_fd[XMEDIA_SENSOR_DEV_MAX_NUM] =
                                                       { [0 ...(XMEDIA_SENSOR_DEV_MAX_NUM - 1)] = SENSOR_I2C_INVALID };

#define SC2331_REG_ADDR_MIRROR_FLIP 0x3221

xmedia_void sc2331_delay_ms(xmedia_s32 ms)
{
    sleep_us(ms * 1000);
}

/*
 * 函数功能: sc2331 MIPI 2lane 1080p线性模式初始化序列 - 1920x1080x30fps
 * 函数参数：
 *      dev -  sensor 设备号
 * 返回值：
 *
 */
static xmedia_s32 sc2331_2lane_linear_1920x1080_init(xmedia_u32 dev)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    ret |= sc2331_write_reg(dev, 0x0103, 0x01);
    ret |= sc2331_write_reg(dev, 0x0100, 0x00);
    ret |= sc2331_write_reg(dev, 0x36e9, 0x80);
    ret |= sc2331_write_reg(dev, 0x37f9, 0x80);
    ret |= sc2331_write_reg(dev, 0x300a, 0x20);
    ret |= sc2331_write_reg(dev, 0x3018, 0x3a);
    ret |= sc2331_write_reg(dev, 0x3019, 0x0c);
    ret |= sc2331_write_reg(dev, 0x301f, 0x46);
    ret |= sc2331_write_reg(dev, 0x3032, 0xa0);
    ret |= sc2331_write_reg(dev, 0x3200, 0x00);
    ret |= sc2331_write_reg(dev, 0x3201, 0x00);
    ret |= sc2331_write_reg(dev, 0x3202, 0x00);
    ret |= sc2331_write_reg(dev, 0x3203, 0x00);
    ret |= sc2331_write_reg(dev, 0x3204, 0x07);
    ret |= sc2331_write_reg(dev, 0x3205, 0x87);
    ret |= sc2331_write_reg(dev, 0x3206, 0x04);
    ret |= sc2331_write_reg(dev, 0x3207, 0x3f);
    ret |= sc2331_write_reg(dev, 0x3208, 0x07);
    ret |= sc2331_write_reg(dev, 0x3209, 0x80);
    ret |= sc2331_write_reg(dev, 0x320a, 0x04);
    ret |= sc2331_write_reg(dev, 0x320b, 0x38);
    ret |= sc2331_write_reg(dev, 0x320c, 0x08);
    ret |= sc2331_write_reg(dev, 0x320d, 0x98);
    ret |= sc2331_write_reg(dev, 0x320e, 0x04);
    ret |= sc2331_write_reg(dev, 0x320f, 0xcb);
    ret |= sc2331_write_reg(dev, 0x3210, 0x00);
    ret |= sc2331_write_reg(dev, 0x3211, 0x04);
    ret |= sc2331_write_reg(dev, 0x3212, 0x00);
    ret |= sc2331_write_reg(dev, 0x3213, 0x04);
    ret |= sc2331_write_reg(dev, 0x3258, 0x0e);
    ret |= sc2331_write_reg(dev, 0x3301, 0x06);
    ret |= sc2331_write_reg(dev, 0x3302, 0x10);
    ret |= sc2331_write_reg(dev, 0x3304, 0x68);
    ret |= sc2331_write_reg(dev, 0x3306, 0x90);
    ret |= sc2331_write_reg(dev, 0x3308, 0x18);
    ret |= sc2331_write_reg(dev, 0x3309, 0x80);
    ret |= sc2331_write_reg(dev, 0x330a, 0x01);
    ret |= sc2331_write_reg(dev, 0x330b, 0x48);
    ret |= sc2331_write_reg(dev, 0x330d, 0x18);
    ret |= sc2331_write_reg(dev, 0x331c, 0x02);
    ret |= sc2331_write_reg(dev, 0x331e, 0x59);
    ret |= sc2331_write_reg(dev, 0x331f, 0x71);
    ret |= sc2331_write_reg(dev, 0x3333, 0x10);
    ret |= sc2331_write_reg(dev, 0x3334, 0x40);
    ret |= sc2331_write_reg(dev, 0x3364, 0x56);
    ret |= sc2331_write_reg(dev, 0x3390, 0x08);
    ret |= sc2331_write_reg(dev, 0x3391, 0x09);
    ret |= sc2331_write_reg(dev, 0x3392, 0x0b);
    ret |= sc2331_write_reg(dev, 0x3393, 0x0a);
    ret |= sc2331_write_reg(dev, 0x3394, 0x2a);
    ret |= sc2331_write_reg(dev, 0x3395, 0x2a);
    ret |= sc2331_write_reg(dev, 0x3396, 0x48);
    ret |= sc2331_write_reg(dev, 0x3397, 0x49);
    ret |= sc2331_write_reg(dev, 0x3398, 0x4b);
    ret |= sc2331_write_reg(dev, 0x3399, 0x06);
    ret |= sc2331_write_reg(dev, 0x339a, 0x0a);
    ret |= sc2331_write_reg(dev, 0x339b, 0x30);
    ret |= sc2331_write_reg(dev, 0x339c, 0x48);
    ret |= sc2331_write_reg(dev, 0x33ad, 0x2c);
    ret |= sc2331_write_reg(dev, 0x33ae, 0x38);
    ret |= sc2331_write_reg(dev, 0x33b3, 0x40);
    ret |= sc2331_write_reg(dev, 0x349f, 0x02);
    ret |= sc2331_write_reg(dev, 0x34a6, 0x09);
    ret |= sc2331_write_reg(dev, 0x34a7, 0x0f);
    ret |= sc2331_write_reg(dev, 0x34a8, 0x30);
    ret |= sc2331_write_reg(dev, 0x34a9, 0x28);
    ret |= sc2331_write_reg(dev, 0x34f8, 0x5f);
    ret |= sc2331_write_reg(dev, 0x34f9, 0x28);
    ret |= sc2331_write_reg(dev, 0x3630, 0xc6);
    ret |= sc2331_write_reg(dev, 0x3633, 0x33);
    ret |= sc2331_write_reg(dev, 0x3637, 0x6b);
    ret |= sc2331_write_reg(dev, 0x363c, 0xc1);
    ret |= sc2331_write_reg(dev, 0x363e, 0xc2);
    ret |= sc2331_write_reg(dev, 0x3670, 0x2e);
    ret |= sc2331_write_reg(dev, 0x3674, 0xc5);
    ret |= sc2331_write_reg(dev, 0x3675, 0xc7);
    ret |= sc2331_write_reg(dev, 0x3676, 0xcb);
    ret |= sc2331_write_reg(dev, 0x3677, 0x44);
    ret |= sc2331_write_reg(dev, 0x3678, 0x48);
    ret |= sc2331_write_reg(dev, 0x3679, 0x48);
    ret |= sc2331_write_reg(dev, 0x367c, 0x08);
    ret |= sc2331_write_reg(dev, 0x367d, 0x0b);
    ret |= sc2331_write_reg(dev, 0x367e, 0x0b);
    ret |= sc2331_write_reg(dev, 0x367f, 0x0f);
    ret |= sc2331_write_reg(dev, 0x3690, 0x33);
    ret |= sc2331_write_reg(dev, 0x3691, 0x33);
    ret |= sc2331_write_reg(dev, 0x3692, 0x33);
    ret |= sc2331_write_reg(dev, 0x3693, 0x84);
    ret |= sc2331_write_reg(dev, 0x3694, 0x85);
    ret |= sc2331_write_reg(dev, 0x3695, 0x8d);
    ret |= sc2331_write_reg(dev, 0x3696, 0x9c);
    ret |= sc2331_write_reg(dev, 0x369c, 0x0b);
    ret |= sc2331_write_reg(dev, 0x369d, 0x0f);
    ret |= sc2331_write_reg(dev, 0x369e, 0x09);
    ret |= sc2331_write_reg(dev, 0x369f, 0x0b);
    ret |= sc2331_write_reg(dev, 0x36a0, 0x0f);
    ret |= sc2331_write_reg(dev, 0x36ea, 0x09);
    ret |= sc2331_write_reg(dev, 0x36eb, 0x0c);
    ret |= sc2331_write_reg(dev, 0x36ec, 0x1c);
    ret |= sc2331_write_reg(dev, 0x36ed, 0x28);
    ret |= sc2331_write_reg(dev, 0x370f, 0x01);
    ret |= sc2331_write_reg(dev, 0x3722, 0x05);
    ret |= sc2331_write_reg(dev, 0x3724, 0x20);
    ret |= sc2331_write_reg(dev, 0x3725, 0x91);
    ret |= sc2331_write_reg(dev, 0x3771, 0x05);
    ret |= sc2331_write_reg(dev, 0x3772, 0x05);
    ret |= sc2331_write_reg(dev, 0x3773, 0x05);
    ret |= sc2331_write_reg(dev, 0x377a, 0x0b);
    ret |= sc2331_write_reg(dev, 0x377b, 0x0f);
    ret |= sc2331_write_reg(dev, 0x37fa, 0x09);
    ret |= sc2331_write_reg(dev, 0x37fb, 0x32);
    ret |= sc2331_write_reg(dev, 0x37fc, 0x11);
    ret |= sc2331_write_reg(dev, 0x37fd, 0x37);
    ret |= sc2331_write_reg(dev, 0x3900, 0x19);
    ret |= sc2331_write_reg(dev, 0x3905, 0xb8);
    ret |= sc2331_write_reg(dev, 0x391b, 0x80);
    ret |= sc2331_write_reg(dev, 0x391c, 0x04);
    ret |= sc2331_write_reg(dev, 0x391d, 0x81);
    ret |= sc2331_write_reg(dev, 0x3933, 0xc0);
    ret |= sc2331_write_reg(dev, 0x3934, 0x08);
    ret |= sc2331_write_reg(dev, 0x3940, 0x72);
    ret |= sc2331_write_reg(dev, 0x3941, 0x00);
    ret |= sc2331_write_reg(dev, 0x3942, 0x00);
    ret |= sc2331_write_reg(dev, 0x3943, 0x09);
    ret |= sc2331_write_reg(dev, 0x3946, 0x10);
    ret |= sc2331_write_reg(dev, 0x3957, 0x86);
    ret |= sc2331_write_reg(dev, 0x3e00, 0x00);
    ret |= sc2331_write_reg(dev, 0x3e01, 0x98);
    ret |= sc2331_write_reg(dev, 0x3e02, 0x90);
    ret |= sc2331_write_reg(dev, 0x3e08, 0x00);
    ret |= sc2331_write_reg(dev, 0x440e, 0x02);
    ret |= sc2331_write_reg(dev, 0x4509, 0x28);
    ret |= sc2331_write_reg(dev, 0x450d, 0x10);
    ret |= sc2331_write_reg(dev, 0x4800, 0x44);
    ret |= sc2331_write_reg(dev, 0x3250, 0x40); // continus clk_lane
    ret |= sc2331_write_reg(dev, 0x4819, 0x06);
    ret |= sc2331_write_reg(dev, 0x481b, 0x03);
    ret |= sc2331_write_reg(dev, 0x481d, 0x0b);
    ret |= sc2331_write_reg(dev, 0x481f, 0x03);
    ret |= sc2331_write_reg(dev, 0x4821, 0x08);
    ret |= sc2331_write_reg(dev, 0x4823, 0x03);
    ret |= sc2331_write_reg(dev, 0x4825, 0x03);
    ret |= sc2331_write_reg(dev, 0x4827, 0x03);
    ret |= sc2331_write_reg(dev, 0x4829, 0x05);
    ret |= sc2331_write_reg(dev, 0x5780, 0x66);
    ret |= sc2331_write_reg(dev, 0x578d, 0x40);
    ret |= sc2331_write_reg(dev, 0x5799, 0x06);
    ret |= sc2331_write_reg(dev, 0x36e9, 0x53);
    ret |= sc2331_write_reg(dev, 0x37f9, 0x53);
    ret |= sc2331_write_reg(dev, 0x440d, 0x10);
    ret |= sc2331_write_reg(dev, 0x440e, 0x01);
    ret |= sc2331_write_reg(dev, 0x0100, 0x01);

    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sc2331_write_reg failed\n");
        return XMEDIA_FAILURE;
    } else {
        SENSOR_PRINT("=================================================================================\n");
        SENSOR_PRINT("========= SC2331_24MInput_MIPI_2lane_10bit_1920x1080_30fps init success!=========\n");
        SENSOR_PRINT("=================================================================================\n");
        return XMEDIA_SUCCESS;
    }
}

xmedia_s32 sc2331_init_image(xmedia_u32 dev, xmedia_u8 image_mode)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    switch(image_mode) {
        case SC2331_2M_1080P_10BIT_LINEAR_MODE:
            ret = sc2331_2lane_linear_1920x1080_init(dev);
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support, please check image param!\n");
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return ret;
}

SENSOR_PRIORITY_FUNC xmedia_s32 sc2331_set_slave_addr(xmedia_u32 dev, xmedia_u32 slave_addr)
{
    xmedia_s32 ret;

    if (g_sc2331_i2c_fd[dev] < 0) {
        SENSOR_PRINT("Sensor dev [%d], i2c not open. please init i2c at first.\n", dev);
        return XMEDIA_ERRCODE_NOT_INIT;
    }

    ret = i2c_set_slave_addr(g_sc2331_i2c_fd[dev], slave_addr);
    if (ret < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "I2C_SLAVE_FORCE error!\n");
        i2c_close(g_sc2331_i2c_fd[dev]);
        g_sc2331_i2c_fd[dev] = SENSOR_I2C_INVALID;
        return XMEDIA_FAILURE;
    }

    g_sc2331_i2c_addr[dev] = slave_addr;
    SENSOR_PRINT("Sensor dev [%d] set slave addr 0x%x success.\n", dev, slave_addr);

    return XMEDIA_SUCCESS;
}

SENSOR_PRIORITY_FUNC xmedia_s32 sc2331_i2c_init(xmedia_u32 dev, xmedia_s8 i2c_dev, xmedia_u32 i2c_addr)
{
    xmedia_s32 ret;

    if (g_sc2331_i2c_fd[dev] >= 0) {
        SENSOR_PRINT("====== Sensor dev [%d], i2c already init !=======\n", dev);
        return XMEDIA_SUCCESS;
    }

    if (i2c_dev == SENSOR_I2C_INVALID) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Sensor i2c dev invalid! Please set i2c dev at first!\n");
        return XMEDIA_ERRCODE_NOT_CONFIG;
    }

    g_sc2331_i2c_fd[dev] = i2c_open(i2c_dev);
    if (g_sc2331_i2c_fd[dev] < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Open /dev/i2c_drv-%u error!\n", i2c_dev);
        return XMEDIA_ERRCODE_OPEN_FAILED;
    }

    ret = sc2331_set_slave_addr(dev, i2c_addr);
    SENSOR_CHECK_RET_RETURN(ret);
    SENSOR_PRINT("====== i2c[%d] init success!=======\n", i2c_dev);
    return XMEDIA_SUCCESS;
}

SENSOR_PRIORITY_FUNC xmedia_s32 sc2331_i2c_exit(xmedia_u32 dev)
{
    xmedia_s32 ret;

    ret = i2c_close(g_sc2331_i2c_fd[dev]);
    if(ret < 0 ) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d] close i2c failed!\n", dev);
        return ret;
    }

    g_sc2331_i2c_fd[dev] = SENSOR_I2C_INVALID;

    return XMEDIA_SUCCESS;
}

SENSOR_PRIORITY_FUNC xmedia_s32 sc2331_read_reg(xmedia_u32 dev, xmedia_u32 addr, xmedia_u32 *data)
{
    xmedia_s32 ret;
    xmedia_u8  buf[SC2331_DATA_BYTE];

    if (g_sc2331_i2c_fd[dev] < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d]'s i2c is not init!\n", dev);
        return XMEDIA_ERRCODE_NOT_INIT;
    }

    ret = i2c_read(g_sc2331_i2c_fd[dev], g_sc2331_i2c_addr[dev], addr, SC2331_ADDR_BYTE, buf, SC2331_DATA_BYTE);
    if (ret < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d] read i2c addr [0x%X] failed!\n", dev, addr);
        return ret;
    }

    *data = buf[0]; //SC2331_DATA_BYTE == 1

    return XMEDIA_SUCCESS;
}

SENSOR_PRIORITY_FUNC xmedia_s32 sc2331_write_reg(xmedia_u32 dev, xmedia_u32 addr, xmedia_u32 data)
{
    xmedia_u32 idx = 0;
    xmedia_s32 ret;
    xmedia_u8  buf[8];

    if (g_sc2331_i2c_fd[dev] < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d]'s i2c is not init!\n", dev);
        return XMEDIA_ERRCODE_NOT_INIT;
    }

    buf[idx] = (addr >> 8) & 0xff;
    idx++;
    buf[idx] = addr & 0xff;
    idx++;
    buf[idx] = data & 0xff;

    ret = i2c_write(g_sc2331_i2c_fd[dev], g_sc2331_i2c_addr[dev], buf, SC2331_ADDR_BYTE + SC2331_DATA_BYTE);
    if (ret < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "I2C_WRITE error!\n");
        return XMEDIA_FAILURE;
    }
    return XMEDIA_SUCCESS;
}
xmedia_s32 sc2331_set_mirror_flip(xmedia_u32 dev, xmedia_bool mirror_en, xmedia_bool flip_en)
{
    xmedia_s32 ret;
    xmedia_u32 mirror_flip_type;

    sc2331_read_reg(dev, SC2331_REG_ADDR_MIRROR_FLIP, &mirror_flip_type);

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

    ret = sc2331_write_reg(dev, SC2331_REG_ADDR_MIRROR_FLIP, mirror_flip_type);

    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sc2331_write_reg failed\n");
    }

    return XMEDIA_SUCCESS;
}
