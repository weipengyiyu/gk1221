#include "os08e10.h"
#include "os08e10_ctrl.h"
#include "i2c_dev.h"

static xmedia_s32 g_os08e10_i2c_addr[XMEDIA_SENSOR_DEV_MAX_NUM] = {
                                                          [0 ...(XMEDIA_SENSOR_DEV_MAX_NUM - 1)] = SENSOR_I2C_INVALID };
static xmedia_s32 g_os08e10_i2c_fd[XMEDIA_SENSOR_DEV_MAX_NUM]   = {
                                                          [0 ...(XMEDIA_SENSOR_DEV_MAX_NUM - 1)] = SENSOR_I2C_INVALID };

/*
 * 函数功能: os08e10 MIPI 4lane 2160p线性模式初始化序列 - 3840x2160x30fps
 * 函数参数：
 *      dev -  sensor 设备号
 * 返回值：
 *
 */
SENSOR_PRIORITY_FUNC static xmedia_s32 os08e10_4lane_linear_3840x2160_init(xmedia_u32 dev)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    ret |= os08e10_write_reg(dev, 0xfd, 0x00);
    ret |= os08e10_write_reg(dev, 0x20, 0x01);
    ret |= os08e10_write_reg(dev, 0xfd, 0x0f);
    ret |= os08e10_write_reg(dev, 0x2e, 0x02);
    ret |= os08e10_write_reg(dev, 0xfd, 0x01);
    ret |= os08e10_write_reg(dev, 0x27, 0x00);
    ret |= os08e10_write_reg(dev, 0xfd, 0x03);
    ret |= os08e10_write_reg(dev, 0x84, 0x00);
    ret |= os08e10_write_reg(dev, 0xa0, 0x01);
    ret |= os08e10_write_reg(dev, 0x9e, 0x00);
    ret |= os08e10_write_reg(dev, 0x9f, 0x60);
    ret |= os08e10_write_reg(dev, 0x9d, 0x01);
    ret |= os08e10_write_reg(dev, 0xc0, 0x00);
    ret |= os08e10_write_reg(dev, 0xc1, 0x20);
    ret |= os08e10_write_reg(dev, 0xfd, 0x00);
    ret |= os08e10_write_reg(dev, 0x20, 0x17);
    os08e10_delay_ms(2);
    ret |= os08e10_write_reg(dev, 0xfd, 0x00);
    ret |= os08e10_write_reg(dev, 0x21, 0x16);
    ret |= os08e10_write_reg(dev, 0xfd, 0x00);
    ret |= os08e10_write_reg(dev, 0x14, 0x11);
    ret |= os08e10_write_reg(dev, 0x13, 0x38);
    ret |= os08e10_write_reg(dev, 0x15, 0x11);
    ret |= os08e10_write_reg(dev, 0x18, 0x01);
    ret |= os08e10_write_reg(dev, 0x1b, 0x96);
    ret |= os08e10_write_reg(dev, 0x1d, 0x10);
    ret |= os08e10_write_reg(dev, 0x1e, 0x0c);
    ret |= os08e10_write_reg(dev, 0x1f, 0xb7);
    ret |= os08e10_write_reg(dev, 0x26, 0xf7);
    ret |= os08e10_write_reg(dev, 0x27, 0x32);
    ret |= os08e10_write_reg(dev, 0x21, 0x12);
    ret |= os08e10_write_reg(dev, 0xfd, 0x0b);
    ret |= os08e10_write_reg(dev, 0x10, 0x00);
    ret |= os08e10_write_reg(dev, 0x12, 0x04);
    ret |= os08e10_write_reg(dev, 0x13, 0x0b);
    ret |= os08e10_write_reg(dev, 0x14, 0xf6);
    ret |= os08e10_write_reg(dev, 0xfd, 0x02);
    ret |= os08e10_write_reg(dev, 0x51, 0x10);
    ret |= os08e10_write_reg(dev, 0xfd, 0x00);
    ret |= os08e10_write_reg(dev, 0x21, 0x10);
    ret |= os08e10_write_reg(dev, 0xfd, 0x00);
    ret |= os08e10_write_reg(dev, 0xfd, 0x00);
    ret |= os08e10_write_reg(dev, 0xfd, 0x0f);
    ret |= os08e10_write_reg(dev, 0x00, 0x50);
    ret |= os08e10_write_reg(dev, 0x02, 0x10);
    ret |= os08e10_write_reg(dev, 0x03, 0x03);
    ret |= os08e10_write_reg(dev, 0x13, 0x44);
    ret |= os08e10_write_reg(dev, 0x16, 0x44);
    ret |= os08e10_write_reg(dev, 0x24, 0xf7);
    ret |= os08e10_write_reg(dev, 0x2c, 0xe7);
    ret |= os08e10_write_reg(dev, 0x2a, 0x02);
    ret |= os08e10_write_reg(dev, 0x2e, 0x02);
    ret |= os08e10_write_reg(dev, 0x2f, 0x8c);
    ret |= os08e10_write_reg(dev, 0x37, 0x6c);
    ret |= os08e10_write_reg(dev, 0xfd, 0x01);
    ret |= os08e10_write_reg(dev, 0x02, 0x00);
    ret |= os08e10_write_reg(dev, 0x03, 0x02);
    ret |= os08e10_write_reg(dev, 0x04, 0x83);
    ret |= os08e10_write_reg(dev, 0x06, 0x9a);
    ret |= os08e10_write_reg(dev, 0x07, 0x08);
    ret |= os08e10_write_reg(dev, 0x24, 0x10);
    ret |= os08e10_write_reg(dev, 0x25, 0x00);
    ret |= os08e10_write_reg(dev, 0x27, 0x00);
    ret |= os08e10_write_reg(dev, 0x30, 0x03);
    ret |= os08e10_write_reg(dev, 0x31, 0x00);
    ret |= os08e10_write_reg(dev, 0x3b, 0x14);
    ret |= os08e10_write_reg(dev, 0x3c, 0x00);
    ret |= os08e10_write_reg(dev, 0x4d, 0x00);
    ret |= os08e10_write_reg(dev, 0x4e, 0x00);
    ret |= os08e10_write_reg(dev, 0x4f, 0x46);
    ret |= os08e10_write_reg(dev, 0xe4, 0x0f);
    ret |= os08e10_write_reg(dev, 0xfd, 0x02);
    ret |= os08e10_write_reg(dev, 0xa9, 0x77);
    ret |= os08e10_write_reg(dev, 0xf7, 0x01);
    ret |= os08e10_write_reg(dev, 0xc3, 0x24);
    ret |= os08e10_write_reg(dev, 0xc4, 0x12);
    ret |= os08e10_write_reg(dev, 0xc5, 0x01);
    ret |= os08e10_write_reg(dev, 0xca, 0x03);
    ret |= os08e10_write_reg(dev, 0xcb, 0x0c);
    ret |= os08e10_write_reg(dev, 0xcc, 0x0f);
    ret |= os08e10_write_reg(dev, 0xcd, 0x0f);
    ret |= os08e10_write_reg(dev, 0xce, 0xff);
    ret |= os08e10_write_reg(dev, 0xcf, 0xff);
    ret |= os08e10_write_reg(dev, 0xd0, 0xff);
    ret |= os08e10_write_reg(dev, 0x36, 0xc1);
    ret |= os08e10_write_reg(dev, 0x02, 0x04);
    ret |= os08e10_write_reg(dev, 0x04, 0x0f);
    ret |= os08e10_write_reg(dev, 0x05, 0x00);
    ret |= os08e10_write_reg(dev, 0x06, 0x08);
    ret |= os08e10_write_reg(dev, 0x07, 0x70);
    ret |= os08e10_write_reg(dev, 0x0a, 0x06);
    ret |= os08e10_write_reg(dev, 0x0b, 0x06);
    ret |= os08e10_write_reg(dev, 0x0c, 0x0e);
    ret |= os08e10_write_reg(dev, 0x0d, 0x0e);
    ret |= os08e10_write_reg(dev, 0x0e, 0x02);
    ret |= os08e10_write_reg(dev, 0x0f, 0x06);
    ret |= os08e10_write_reg(dev, 0x10, 0x10);
    ret |= os08e10_write_reg(dev, 0x11, 0x14);
    ret |= os08e10_write_reg(dev, 0x17, 0x00);
    ret |= os08e10_write_reg(dev, 0x19, 0x00);
    ret |= os08e10_write_reg(dev, 0x1a, 0x0f);
    ret |= os08e10_write_reg(dev, 0x1b, 0x00);
    ret |= os08e10_write_reg(dev, 0x1c, 0x08);
    ret |= os08e10_write_reg(dev, 0x1d, 0x70);
    ret |= os08e10_write_reg(dev, 0x3b, 0x00);
    ret |= os08e10_write_reg(dev, 0x3d, 0x00);
    ret |= os08e10_write_reg(dev, 0x3e, 0x0f);
    ret |= os08e10_write_reg(dev, 0x3f, 0x00);
    ret |= os08e10_write_reg(dev, 0x40, 0x08);
    ret |= os08e10_write_reg(dev, 0x41, 0x70);
    ret |= os08e10_write_reg(dev, 0xe4, 0x08);
    ret |= os08e10_write_reg(dev, 0xe5, 0x0f);
    ret |= os08e10_write_reg(dev, 0xe6, 0x78);
    ret |= os08e10_write_reg(dev, 0xe7, 0x08);
    ret |= os08e10_write_reg(dev, 0xfd, 0x05);
    ret |= os08e10_write_reg(dev, 0x2f, 0x08);
    ret |= os08e10_write_reg(dev, 0x2e, 0x08);
    ret |= os08e10_write_reg(dev, 0xfd, 0x0a);
    ret |= os08e10_write_reg(dev, 0x0c, 0xaa);
    ret |= os08e10_write_reg(dev, 0x0d, 0x54);
    ret |= os08e10_write_reg(dev, 0x0f, 0x20);
    ret |= os08e10_write_reg(dev, 0x10, 0x33);
    ret |= os08e10_write_reg(dev, 0x11, 0x44);
    ret |= os08e10_write_reg(dev, 0x12, 0x77);
    ret |= os08e10_write_reg(dev, 0x13, 0x43);
    ret |= os08e10_write_reg(dev, 0x14, 0x42);
    ret |= os08e10_write_reg(dev, 0x15, 0x42);
    ret |= os08e10_write_reg(dev, 0x16, 0xc2);
    ret |= os08e10_write_reg(dev, 0x17, 0xc2);
    ret |= os08e10_write_reg(dev, 0x18, 0xc2);
    ret |= os08e10_write_reg(dev, 0x2e, 0x30);
    ret |= os08e10_write_reg(dev, 0x30, 0x08);
    ret |= os08e10_write_reg(dev, 0x31, 0x18);
    ret |= os08e10_write_reg(dev, 0x33, 0x50);
    ret |= os08e10_write_reg(dev, 0x34, 0x31);
    ret |= os08e10_write_reg(dev, 0x3a, 0xc0);
    ret |= os08e10_write_reg(dev, 0x35, 0xc3);
    ret |= os08e10_write_reg(dev, 0x36, 0xf6);
    ret |= os08e10_write_reg(dev, 0x38, 0x0d);
    ret |= os08e10_write_reg(dev, 0x19, 0x46);
    ret |= os08e10_write_reg(dev, 0x1a, 0x46);
    ret |= os08e10_write_reg(dev, 0x1b, 0x4a);
    ret |= os08e10_write_reg(dev, 0x1c, 0x4c);
    ret |= os08e10_write_reg(dev, 0x1d, 0x96);
    ret |= os08e10_write_reg(dev, 0x1e, 0x92);
    ret |= os08e10_write_reg(dev, 0x40, 0x46);
    ret |= os08e10_write_reg(dev, 0x41, 0x46);
    ret |= os08e10_write_reg(dev, 0x42, 0x4a);
    ret |= os08e10_write_reg(dev, 0x43, 0x4c);
    ret |= os08e10_write_reg(dev, 0x44, 0x96);
    ret |= os08e10_write_reg(dev, 0x45, 0x92);
    ret |= os08e10_write_reg(dev, 0x50, 0x2f);
    ret |= os08e10_write_reg(dev, 0x53, 0x2f);
    ret |= os08e10_write_reg(dev, 0x51, 0x18);
    ret |= os08e10_write_reg(dev, 0x52, 0x16);
    ret |= os08e10_write_reg(dev, 0x59, 0x10);
    ret |= os08e10_write_reg(dev, 0x5a, 0x10);
    ret |= os08e10_write_reg(dev, 0xb8, 0x00);
    ret |= os08e10_write_reg(dev, 0xb9, 0x00);
    ret |= os08e10_write_reg(dev, 0x57, 0xd5);
    ret |= os08e10_write_reg(dev, 0x5c, 0x2d);
    ret |= os08e10_write_reg(dev, 0x5d, 0x3a);
    ret |= os08e10_write_reg(dev, 0x5e, 0x16);
    ret |= os08e10_write_reg(dev, 0x5f, 0x10);
    ret |= os08e10_write_reg(dev, 0x67, 0x01);
    ret |= os08e10_write_reg(dev, 0x7b, 0x20);
    ret |= os08e10_write_reg(dev, 0x7d, 0x1e);
    ret |= os08e10_write_reg(dev, 0x8e, 0x2f);
    ret |= os08e10_write_reg(dev, 0x8f, 0x02);
    ret |= os08e10_write_reg(dev, 0x90, 0x60);
    ret |= os08e10_write_reg(dev, 0x91, 0x1a);
    ret |= os08e10_write_reg(dev, 0x92, 0x30);
    ret |= os08e10_write_reg(dev, 0x93, 0x42);
    ret |= os08e10_write_reg(dev, 0x95, 0x50);
    ret |= os08e10_write_reg(dev, 0x99, 0x2b);
    ret |= os08e10_write_reg(dev, 0x9a, 0x1b);
    ret |= os08e10_write_reg(dev, 0xa4, 0x00);
    ret |= os08e10_write_reg(dev, 0xa8, 0x06);
    ret |= os08e10_write_reg(dev, 0xb0, 0x2e);
    ret |= os08e10_write_reg(dev, 0xb7, 0x14);
    ret |= os08e10_write_reg(dev, 0x86, 0x44);
    ret |= os08e10_write_reg(dev, 0xd0, 0x48);
    ret |= os08e10_write_reg(dev, 0xd1, 0x48);
    ret |= os08e10_write_reg(dev, 0xd2, 0x51);
    ret |= os08e10_write_reg(dev, 0xd3, 0x53);
    ret |= os08e10_write_reg(dev, 0xd4, 0x53);
    ret |= os08e10_write_reg(dev, 0x88, 0x43);
    ret |= os08e10_write_reg(dev, 0xd5, 0x47);
    ret |= os08e10_write_reg(dev, 0xd6, 0x47);
    ret |= os08e10_write_reg(dev, 0xd7, 0x4f);
    ret |= os08e10_write_reg(dev, 0xd8, 0x50);
    ret |= os08e10_write_reg(dev, 0xd9, 0x50);
    ret |= os08e10_write_reg(dev, 0x8c, 0x50);
    ret |= os08e10_write_reg(dev, 0xdf, 0x50);
    ret |= os08e10_write_reg(dev, 0xe0, 0x50);
    ret |= os08e10_write_reg(dev, 0xe1, 0x54);
    ret |= os08e10_write_reg(dev, 0xe2, 0x54);
    ret |= os08e10_write_reg(dev, 0xe3, 0x54);
    ret |= os08e10_write_reg(dev, 0xea, 0x10);
    ret |= os08e10_write_reg(dev, 0x1f, 0x0b);
    ret |= os08e10_write_reg(dev, 0x20, 0x18);
    ret |= os08e10_write_reg(dev, 0x21, 0x30);
    ret |= os08e10_write_reg(dev, 0x22, 0x60);
    ret |= os08e10_write_reg(dev, 0x23, 0xc0);
    ret |= os08e10_write_reg(dev, 0x25, 0x0e);
    ret |= os08e10_write_reg(dev, 0x26, 0x11);
    ret |= os08e10_write_reg(dev, 0x27, 0x43);
    ret |= os08e10_write_reg(dev, 0x28, 0x8c);
    ret |= os08e10_write_reg(dev, 0x29, 0x93);
    ret |= os08e10_write_reg(dev, 0x2a, 0xfe);
    ret |= os08e10_write_reg(dev, 0x2b, 0xaa);
    ret |= os08e10_write_reg(dev, 0x2c, 0xbb);
    ret |= os08e10_write_reg(dev, 0x2d, 0xaf);
    ret |= os08e10_write_reg(dev, 0xfd, 0x0b);
    ret |= os08e10_write_reg(dev, 0x86, 0x08);
    ret |= os08e10_write_reg(dev, 0x87, 0x0c);
    ret |= os08e10_write_reg(dev, 0x88, 0x47);
    ret |= os08e10_write_reg(dev, 0x89, 0xb0);
    ret |= os08e10_write_reg(dev, 0x8b, 0x69);
    ret |= os08e10_write_reg(dev, 0x8c, 0x99);
    ret |= os08e10_write_reg(dev, 0x1b, 0x00);
    ret |= os08e10_write_reg(dev, 0x1c, 0x7c);
    ret |= os08e10_write_reg(dev, 0x80, 0x40);
    ret |= os08e10_write_reg(dev, 0x85, 0x08);
    ret |= os08e10_write_reg(dev, 0x83, 0xcc);
    ret |= os08e10_write_reg(dev, 0x84, 0x98);
    ret |= os08e10_write_reg(dev, 0xfd, 0x07);
    ret |= os08e10_write_reg(dev, 0x00, 0xff);
    ret |= os08e10_write_reg(dev, 0x01, 0x60);
    ret |= os08e10_write_reg(dev, 0x0f, 0x8a);
    ret |= os08e10_write_reg(dev, 0x10, 0xf0);
    ret |= os08e10_write_reg(dev, 0x16, 0x00);
    ret |= os08e10_write_reg(dev, 0x17, 0x08);
    ret |= os08e10_write_reg(dev, 0x42, 0x00);
    ret |= os08e10_write_reg(dev, 0x43, 0x80);
    ret |= os08e10_write_reg(dev, 0x44, 0x00);
    ret |= os08e10_write_reg(dev, 0x45, 0x80);
    ret |= os08e10_write_reg(dev, 0x46, 0x00);
    ret |= os08e10_write_reg(dev, 0x47, 0x80);
    ret |= os08e10_write_reg(dev, 0x48, 0x00);
    ret |= os08e10_write_reg(dev, 0x49, 0x80);
    ret |= os08e10_write_reg(dev, 0x4c, 0x30);
    ret |= os08e10_write_reg(dev, 0x4d, 0x00);
    ret |= os08e10_write_reg(dev, 0x4e, 0x10);
    ret |= os08e10_write_reg(dev, 0xb0, 0x00);
    ret |= os08e10_write_reg(dev, 0xbb, 0x00);
    ret |= os08e10_write_reg(dev, 0xdb, 0x04);
    ret |= os08e10_write_reg(dev, 0xfd, 0x04);
    ret |= os08e10_write_reg(dev, 0x88, 0x80);
    ret |= os08e10_write_reg(dev, 0xfd, 0x0c);
    ret |= os08e10_write_reg(dev, 0x00, 0x04);
    ret |= os08e10_write_reg(dev, 0x01, 0xad);
    ret |= os08e10_write_reg(dev, 0x0c, 0x05);
    ret |= os08e10_write_reg(dev, 0x02, 0xbc);
    ret |= os08e10_write_reg(dev, 0x03, 0xb8);
    ret |= os08e10_write_reg(dev, 0x04, 0x1a);
    ret |= os08e10_write_reg(dev, 0x05, 0x18);
    ret |= os08e10_write_reg(dev, 0xfd, 0x02);
    ret |= os08e10_write_reg(dev, 0xb0, 0x00);
    ret |= os08e10_write_reg(dev, 0xb1, 0x04);
    ret |= os08e10_write_reg(dev, 0xb2, 0x08);
    ret |= os08e10_write_reg(dev, 0xb3, 0x70);
    ret |= os08e10_write_reg(dev, 0xb4, 0x00);
    ret |= os08e10_write_reg(dev, 0xb5, 0x04);
    ret |= os08e10_write_reg(dev, 0xb6, 0x0f);
    ret |= os08e10_write_reg(dev, 0xb7, 0x00);
    ret |= os08e10_write_reg(dev, 0x99, 0x00);
    ret |= os08e10_write_reg(dev, 0x9a, 0x0f);
    ret |= os08e10_write_reg(dev, 0x9b, 0x00);
    ret |= os08e10_write_reg(dev, 0x9c, 0x0f);
    ret |= os08e10_write_reg(dev, 0x9d, 0x00);
    ret |= os08e10_write_reg(dev, 0x9e, 0x0f);
    ret |= os08e10_write_reg(dev, 0xa1, 0x70);
    ret |= os08e10_write_reg(dev, 0xa2, 0x08);
    ret |= os08e10_write_reg(dev, 0x79, 0x1b);
    ret |= os08e10_write_reg(dev, 0x7d, 0x02);
    ret |= os08e10_write_reg(dev, 0x6b, 0x00);
    ret |= os08e10_write_reg(dev, 0xa3, 0x01);
    ret |= os08e10_write_reg(dev, 0xfd, 0x01);
    ret |= os08e10_write_reg(dev, 0x01, 0x31);
    ret |= os08e10_write_reg(dev, 0xfd, 0x00);
    ret |= os08e10_write_reg(dev, 0x28, 0x74);
    ret |= os08e10_write_reg(dev, 0xfd, 0x00);
    ret |= os08e10_write_reg(dev, 0x20, 0x1f);
    ret |= os08e10_write_reg(dev, 0xfd, 0x01);

    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "os08e10_write_reg failed\n");
        return XMEDIA_FAILURE;
    } else {
        SENSOR_PRINT("==========================================================================================\n");
        SENSOR_PRINT("=== OS08E10_24MInput_MIPI_4lane_phy738Mbps_10bit_3840x2160_30fps_linear init success!=====\n");
        SENSOR_PRINT("==========================================================================================\n");
        return XMEDIA_SUCCESS;
    }
}

SENSOR_PRIORITY_FUNC xmedia_s32 os08e10_init_image(xmedia_u32 dev, xmedia_u8 image_mode)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    switch (image_mode) {
        case OS08E10_8M_30FPS_10BIT_LINEAR_MODE:
            ret = os08e10_4lane_linear_3840x2160_init(dev);
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support, please check image param!\n");
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return ret;
}

SENSOR_PRIORITY_FUNC xmedia_s32 os08e10_set_slave_addr(xmedia_u32 dev, xmedia_u32 slave_addr)
{
    xmedia_s32 ret;

    if (g_os08e10_i2c_fd[dev] < 0) {
        SENSOR_PRINT("Sensor dev [%d], i2c not open. please init i2c at first.\n", dev);
        return XMEDIA_ERRCODE_NOT_INIT;
    }

    ret = i2c_set_slave_addr(g_os08e10_i2c_fd[dev], slave_addr);
    if (ret < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "I2C_SLAVE_FORCE error!\n");
        i2c_close(g_os08e10_i2c_fd[dev]);
        g_os08e10_i2c_fd[dev] = SENSOR_I2C_INVALID;
        return XMEDIA_FAILURE;
    }

    g_os08e10_i2c_addr[dev] = slave_addr;
    SENSOR_PRINT("Sensor dev [%d] set slave addr 0x%x success.\n", dev, slave_addr);

    return XMEDIA_SUCCESS;
}

SENSOR_PRIORITY_FUNC xmedia_s32 os08e10_i2c_init(xmedia_u32 dev, xmedia_s8 i2c_dev, xmedia_u32 i2c_addr)
{
    xmedia_s32 ret;

    if (g_os08e10_i2c_fd[dev] >= 0) {
        SENSOR_PRINT("====== Sensor dev [%d], i2c already init !=======\n", dev);
        return XMEDIA_SUCCESS;
    }

    if (i2c_dev == SENSOR_I2C_INVALID) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Sensor i2c dev invalid! Please set i2c dev at first!\n");
        return XMEDIA_ERRCODE_NOT_CONFIG;
    }

    g_os08e10_i2c_fd[dev] = i2c_open(i2c_dev);
    if (g_os08e10_i2c_fd[dev] < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Open /dev/i2c_drv-%u error!\n", i2c_dev);
        return XMEDIA_ERRCODE_OPEN_FAILED;
    }

    ret = os08e10_set_slave_addr(dev, i2c_addr);
    SENSOR_CHECK_RET_RETURN(ret);

    SENSOR_PRINT("====== i2c[%d] init success!=======\n", i2c_dev);
    return XMEDIA_SUCCESS;
}

SENSOR_PRIORITY_FUNC xmedia_s32 os08e10_i2c_exit(xmedia_u32 dev)
{
    xmedia_s32 ret;

    ret = i2c_close(g_os08e10_i2c_fd[dev]);
    if (ret < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d] close i2c failed!\n", dev);
        return ret;
    }

    g_os08e10_i2c_fd[dev] = SENSOR_I2C_INVALID;
    return XMEDIA_SUCCESS;
}

SENSOR_PRIORITY_FUNC xmedia_s32 os08e10_read_reg(xmedia_u32 dev, xmedia_u32 addr, xmedia_u32 *data)
{
    xmedia_s32 ret;
    xmedia_u8  buf[OS08E10_DATA_BYTE];

    if (g_os08e10_i2c_fd[dev] < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d]'s i2c is not init!\n", dev);
        return XMEDIA_ERRCODE_NOT_INIT;
    }

    ret = i2c_read(g_os08e10_i2c_fd[dev], g_os08e10_i2c_addr[dev], addr, OS08E10_ADDR_BYTE, buf, OS08E10_DATA_BYTE);
    if (ret < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d] read i2c addr [0x%X] failed!\n", dev, addr);
        return ret;
    }

    *data = buf[0]; // OS08E10_DATA_BYTE == 1

    return XMEDIA_SUCCESS;
}

SENSOR_PRIORITY_FUNC xmedia_s32 os08e10_write_reg(xmedia_u32 dev, xmedia_u32 addr, xmedia_u32 data)
{
    xmedia_s32 idx = 0;
    xmedia_u8  buf[OS08E10_ADDR_BYTE + OS08E10_DATA_BYTE];
    xmedia_s32 ret = 0;

    if (g_os08e10_i2c_fd[dev] < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d]'s i2c is not open!\n", dev);
        return XMEDIA_FAILURE;
    }

    buf[idx++] = addr & 0xFF; // OS08E10_ADDR_BYTE == 1
    buf[idx]   = data & 0xFF; // OS08E10_DATA_BYTE == 1

    ret = i2c_write(g_os08e10_i2c_fd[dev], g_os08e10_i2c_addr[dev], buf, OS08E10_ADDR_BYTE + OS08E10_DATA_BYTE);
    if (ret < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "I2C_WRITE error!\n");
        return XMEDIA_FAILURE;
    }
    return XMEDIA_SUCCESS;
}

xmedia_s32 os08e10_set_mirror_flip(xmedia_u32 dev, xmedia_bool mirror_en, xmedia_bool flip_en)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    /*
     * page1
     * 0x32-Bit[1:0]
     * 00: normal
     * 01: mirror
     * 10: flip
     * 11: mirror and flip
     */
    if (mirror_en && flip_en) {
        ret |= os08e10_write_reg(dev, 0xfd, 0x02);
        ret |= os08e10_write_reg(dev, 0xaa, 0x33);
        ret |= os08e10_write_reg(dev, 0xfd, 0x00);
        ret |= os08e10_write_reg(dev, 0x20, 0x27);
        os08e10_delay_ms(3);
        ret |= os08e10_write_reg(dev, 0xfd, 0x01);
        ret |= os08e10_write_reg(dev, 0x32, 0x03);
        ret |= os08e10_write_reg(dev, 0x20, 0x1f);
    } else if (mirror_en && (!flip_en)) {
        ret |= os08e10_write_reg(dev, 0xfd, 0x02);
        ret |= os08e10_write_reg(dev, 0xaa, 0x33);
        ret |= os08e10_write_reg(dev, 0xfd, 0x00);
        ret |= os08e10_write_reg(dev, 0x20, 0x27);
        os08e10_delay_ms(3);
        ret |= os08e10_write_reg(dev, 0xfd, 0x01);
        ret |= os08e10_write_reg(dev, 0x32, 0x01);
        ret |= os08e10_write_reg(dev, 0x20, 0x1f);
    } else if ((!mirror_en) && flip_en) {
        ret |= os08e10_write_reg(dev, 0xfd, 0x02);
        ret |= os08e10_write_reg(dev, 0xaa, 0x33);
        ret |= os08e10_write_reg(dev, 0xfd, 0x00);
        ret |= os08e10_write_reg(dev, 0x20, 0x27);
        os08e10_delay_ms(3);
        ret |= os08e10_write_reg(dev, 0xfd, 0x01);
        ret |= os08e10_write_reg(dev, 0x32, 0x02);
        ret |= os08e10_write_reg(dev, 0x20, 0x1f);
    } else if ((!mirror_en) && (!flip_en)) {
        ret |= os08e10_write_reg(dev, 0xfd, 0x02);
        ret |= os08e10_write_reg(dev, 0xaa, 0x33);
        ret |= os08e10_write_reg(dev, 0xfd, 0x00);
        ret |= os08e10_write_reg(dev, 0x20, 0x27);
        os08e10_delay_ms(3);
        ret |= os08e10_write_reg(dev, 0xfd, 0x01);
        ret |= os08e10_write_reg(dev, 0x32, 0x00);
        ret |= os08e10_write_reg(dev, 0x20, 0x1f);
    }

    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "os04d10_write_reg failed\n");
    }

    return XMEDIA_SUCCESS;
}
