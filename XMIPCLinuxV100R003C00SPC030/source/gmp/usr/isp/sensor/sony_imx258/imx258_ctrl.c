#include <stdio.h>
#include <string.h>
#include "i2c_dev.h"
#include "imx258.h"
#include "imx258_ctrl.h"

#define IMX258_REG_MIRROR_FLIP 0x0101

static xmedia_s32 g_imx258_i2c_addr[XMEDIA_SENSOR_DEV_MAX_NUM] =
                                                     { [0 ...(XMEDIA_SENSOR_DEV_MAX_NUM - 1)] = SENSOR_I2C_INVALID };

static xmedia_s32 g_imx258_i2c_fd[XMEDIA_SENSOR_DEV_MAX_NUM] =
                                                     { [0 ...(XMEDIA_SENSOR_DEV_MAX_NUM - 1)] = SENSOR_I2C_INVALID };

xmedia_void imx258_delay_ms(xmedia_s32 ms)
{
    sleep_us(ms * 1000);
}

xmedia_s32 imx258_2lane_linear_1920x1080_init(xmedia_u32 dev)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    ret |= imx258_write_reg(dev, 0x0100, 0x00);
    ret |= imx258_write_reg(dev, 0x0136, 0x18);
    ret |= imx258_write_reg(dev, 0x0137, 0x00);
    ret |= imx258_write_reg(dev, 0x3051, 0x00);
    ret |= imx258_write_reg(dev, 0x6B11, 0xCF);
    ret |= imx258_write_reg(dev, 0x7FF0, 0x08);
    ret |= imx258_write_reg(dev, 0x7FF1, 0x0F);
    ret |= imx258_write_reg(dev, 0x7FF2, 0x08);
    ret |= imx258_write_reg(dev, 0x7FF3, 0x1B);
    ret |= imx258_write_reg(dev, 0x7FF4, 0x23);
    ret |= imx258_write_reg(dev, 0x7FF5, 0x60);
    ret |= imx258_write_reg(dev, 0x7FF6, 0x00);
    ret |= imx258_write_reg(dev, 0x7FF7, 0x01);
    ret |= imx258_write_reg(dev, 0x7FF8, 0x00);
    ret |= imx258_write_reg(dev, 0x7FF9, 0x78);
    ret |= imx258_write_reg(dev, 0x7FFA, 0x01);
    ret |= imx258_write_reg(dev, 0x7FFB, 0x00);
    ret |= imx258_write_reg(dev, 0x7ffC, 0x00);
    ret |= imx258_write_reg(dev, 0x7FFD, 0x00);
    ret |= imx258_write_reg(dev, 0x7FFE, 0x00);
    ret |= imx258_write_reg(dev, 0x7FFF, 0x03);
    ret |= imx258_write_reg(dev, 0x7F76, 0x03);
    ret |= imx258_write_reg(dev, 0x7F77, 0xFE);
    ret |= imx258_write_reg(dev, 0x7FA8, 0x03);
    ret |= imx258_write_reg(dev, 0x7FA9, 0xFE);
    ret |= imx258_write_reg(dev, 0x7B24, 0x81);
    ret |= imx258_write_reg(dev, 0x7B25, 0x01);
    ret |= imx258_write_reg(dev, 0x6564, 0x07);
    ret |= imx258_write_reg(dev, 0x6B0D, 0x41);
    ret |= imx258_write_reg(dev, 0x653D, 0x04);
    ret |= imx258_write_reg(dev, 0x6B05, 0x8C);
    ret |= imx258_write_reg(dev, 0x6B06, 0xF9);
    ret |= imx258_write_reg(dev, 0x6B08, 0x65);
    ret |= imx258_write_reg(dev, 0x6B09, 0xFC);
    ret |= imx258_write_reg(dev, 0x6B0A, 0xCF);
    ret |= imx258_write_reg(dev, 0x6B0B, 0xD2);
    ret |= imx258_write_reg(dev, 0x6700, 0x0E);
    ret |= imx258_write_reg(dev, 0x6707, 0x0E);
    ret |= imx258_write_reg(dev, 0x9104, 0x00);
    ret |= imx258_write_reg(dev, 0x7421, 0x1C);
    ret |= imx258_write_reg(dev, 0x7423, 0xC8);
    ret |= imx258_write_reg(dev, 0x5F04, 0x00);
    ret |= imx258_write_reg(dev, 0x5F05, 0xED);
    ret |= imx258_write_reg(dev, 0x94C7, 0xFF);
    ret |= imx258_write_reg(dev, 0x94C8, 0xFF);
    ret |= imx258_write_reg(dev, 0x94C9, 0xFF);
    ret |= imx258_write_reg(dev, 0x95C7, 0xFF);
    ret |= imx258_write_reg(dev, 0x95C8, 0xFF);
    ret |= imx258_write_reg(dev, 0x95C9, 0xFF);
    ret |= imx258_write_reg(dev, 0x94C4, 0x3F);
    ret |= imx258_write_reg(dev, 0x94C5, 0x3F);
    ret |= imx258_write_reg(dev, 0x94C6, 0x3F);
    ret |= imx258_write_reg(dev, 0x95C4, 0x3F);
    ret |= imx258_write_reg(dev, 0x95C5, 0x3F);
    ret |= imx258_write_reg(dev, 0x95C6, 0x3F);
    ret |= imx258_write_reg(dev, 0x94C1, 0x02);
    ret |= imx258_write_reg(dev, 0x94C2, 0x02);
    ret |= imx258_write_reg(dev, 0x94C3, 0x02);
    ret |= imx258_write_reg(dev, 0x95C1, 0x02);
    ret |= imx258_write_reg(dev, 0x95C2, 0x02);
    ret |= imx258_write_reg(dev, 0x95C3, 0x02);
    ret |= imx258_write_reg(dev, 0x94BE, 0x0C);
    ret |= imx258_write_reg(dev, 0x94BF, 0x0C);
    ret |= imx258_write_reg(dev, 0x94C0, 0x0C);
    ret |= imx258_write_reg(dev, 0x95BE, 0x0C);
    ret |= imx258_write_reg(dev, 0x95BF, 0x0C);
    ret |= imx258_write_reg(dev, 0x95C0, 0x0C);
    ret |= imx258_write_reg(dev, 0x94D0, 0x74);
    ret |= imx258_write_reg(dev, 0x94D1, 0x74);
    ret |= imx258_write_reg(dev, 0x94D2, 0x74);
    ret |= imx258_write_reg(dev, 0x95D0, 0x74);
    ret |= imx258_write_reg(dev, 0x95D1, 0x74);
    ret |= imx258_write_reg(dev, 0x95D2, 0x74);
    ret |= imx258_write_reg(dev, 0x94CD, 0x2E);
    ret |= imx258_write_reg(dev, 0x94CE, 0x2E);
    ret |= imx258_write_reg(dev, 0x94CF, 0x2E);
    ret |= imx258_write_reg(dev, 0x95CD, 0x2E);
    ret |= imx258_write_reg(dev, 0x95CE, 0x2E);
    ret |= imx258_write_reg(dev, 0x95CF, 0x2E);
    ret |= imx258_write_reg(dev, 0x94CA, 0x4C);
    ret |= imx258_write_reg(dev, 0x94CB, 0x4C);
    ret |= imx258_write_reg(dev, 0x94CC, 0x4C);
    ret |= imx258_write_reg(dev, 0x95CA, 0x4C);
    ret |= imx258_write_reg(dev, 0x95CB, 0x4C);
    ret |= imx258_write_reg(dev, 0x95CC, 0x4C);
    ret |= imx258_write_reg(dev, 0x900E, 0x32);
    ret |= imx258_write_reg(dev, 0x9010, 0x32);
    ret |= imx258_write_reg(dev, 0x94E2, 0xFF);
    ret |= imx258_write_reg(dev, 0x94E3, 0xFF);
    ret |= imx258_write_reg(dev, 0x94E4, 0xFF);
    ret |= imx258_write_reg(dev, 0x95E2, 0xFF);
    ret |= imx258_write_reg(dev, 0x95E3, 0xFF);
    ret |= imx258_write_reg(dev, 0x95E4, 0xFF);
    ret |= imx258_write_reg(dev, 0x94DF, 0x6E);
    ret |= imx258_write_reg(dev, 0x94E0, 0x6E);
    ret |= imx258_write_reg(dev, 0x94E1, 0x6E);
    ret |= imx258_write_reg(dev, 0x95DF, 0x6E);
    ret |= imx258_write_reg(dev, 0x95E0, 0x6E);
    ret |= imx258_write_reg(dev, 0x95E1, 0x6E);
    ret |= imx258_write_reg(dev, 0x7FCC, 0x01);
    ret |= imx258_write_reg(dev, 0x0112, 0x0A);
    ret |= imx258_write_reg(dev, 0x0113, 0x0A);
    ret |= imx258_write_reg(dev, 0x0114, 0x01);
    ret |= imx258_write_reg(dev, 0x0301, 0x0A);
    ret |= imx258_write_reg(dev, 0x0303, 0x02);
    ret |= imx258_write_reg(dev, 0x0305, 0x04);
    ret |= imx258_write_reg(dev, 0x0306, 0x00);
    ret |= imx258_write_reg(dev, 0x0307, 0xc8);
    ret |= imx258_write_reg(dev, 0x0309, 0x0A);
    ret |= imx258_write_reg(dev, 0x030B, 0x01);
    ret |= imx258_write_reg(dev, 0x030D, 0x06);
    ret |= imx258_write_reg(dev, 0x030E, 0x00);
    ret |= imx258_write_reg(dev, 0x030F, 0xb0);
    ret |= imx258_write_reg(dev, 0x0310, 0x01);
    ret |= imx258_write_reg(dev, 0x0820, 0x0C);
    ret |= imx258_write_reg(dev, 0x0821, 0x60);
    ret |= imx258_write_reg(dev, 0x0822, 0x00);
    ret |= imx258_write_reg(dev, 0x0823, 0x00);
    ret |= imx258_write_reg(dev, 0x0342, 0x14);
    ret |= imx258_write_reg(dev, 0x0343, 0x70);
    ret |= imx258_write_reg(dev, 0x0340, 0x05);
    ret |= imx258_write_reg(dev, 0x0341, 0xf9);
    ret |= imx258_write_reg(dev, 0x0344, 0x00);
    ret |= imx258_write_reg(dev, 0x0345, 0xb0);
    ret |= imx258_write_reg(dev, 0x0346, 0x01);
    ret |= imx258_write_reg(dev, 0x0347, 0xe0);
    ret |= imx258_write_reg(dev, 0x0348, 0x0F);//10
    ret |= imx258_write_reg(dev, 0x0349, 0xBF);//6f
    ret |= imx258_write_reg(dev, 0x034A, 0x0a);//c
    ret |= imx258_write_reg(dev, 0x034B, 0x4F);//2f
    ret |= imx258_write_reg(dev, 0x0381, 0x01);
    ret |= imx258_write_reg(dev, 0x0383, 0x01);
    ret |= imx258_write_reg(dev, 0x0385, 0x01);
    ret |= imx258_write_reg(dev, 0x0387, 0x01);
    ret |= imx258_write_reg(dev, 0x0900, 0x01);
    ret |= imx258_write_reg(dev, 0x0901, 0x12);
    ret |= imx258_write_reg(dev, 0x0401, 0x01);
    ret |= imx258_write_reg(dev, 0x0405, 0x20);
    ret |= imx258_write_reg(dev, 0x0408, 0x00);
    ret |= imx258_write_reg(dev, 0x0409, 0x00);
    ret |= imx258_write_reg(dev, 0x040A, 0x00);
    ret |= imx258_write_reg(dev, 0x040B, 0x00);
    ret |= imx258_write_reg(dev, 0x040C, 0x0F);
    ret |= imx258_write_reg(dev, 0x040D, 0x10);
    ret |= imx258_write_reg(dev, 0x040E, 0x04);
    ret |= imx258_write_reg(dev, 0x040F, 0x38);
    ret |= imx258_write_reg(dev, 0x3038, 0x00);
    ret |= imx258_write_reg(dev, 0x303A, 0x00);
    ret |= imx258_write_reg(dev, 0x303B, 0x10);
    ret |= imx258_write_reg(dev, 0x034C, 0x07);
    ret |= imx258_write_reg(dev, 0x034D, 0x88);
    ret |= imx258_write_reg(dev, 0x034E, 0x04);
    ret |= imx258_write_reg(dev, 0x034F, 0x38);
    ret |= imx258_write_reg(dev, 0x0202, 0x03);
    ret |= imx258_write_reg(dev, 0x0203, 0x16);
    ret |= imx258_write_reg(dev, 0x0204, 0x01);
    ret |= imx258_write_reg(dev, 0x0205, 0x00);
    ret |= imx258_write_reg(dev, 0x020E, 0x01);
    ret |= imx258_write_reg(dev, 0x020F, 0x00);
    ret |= imx258_write_reg(dev, 0x94DC, 0x20);
    ret |= imx258_write_reg(dev, 0x94DD, 0x20);
    ret |= imx258_write_reg(dev, 0x94DE, 0x20);
    ret |= imx258_write_reg(dev, 0x95DC, 0x20);
    ret |= imx258_write_reg(dev, 0x95DD, 0x20);
    ret |= imx258_write_reg(dev, 0x95DE, 0x20);
    ret |= imx258_write_reg(dev, 0x7FB0, 0x00);
    ret |= imx258_write_reg(dev, 0x3030, 0x00);
    ret |= imx258_write_reg(dev, 0x3032, 0x00);
    ret |= imx258_write_reg(dev, 0x300D, 0x00);
    ret |= imx258_write_reg(dev, 0x0220, 0x00);
    ret |= imx258_write_reg(dev, 0x4041, 0x00);
    ret |= imx258_write_reg(dev, 0x4040, 0x00);
    ret |= imx258_write_reg(dev, 0x0100, 0x01);

    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "imx258_write_reg failed.\n");
        return XMEDIA_FAILURE;
    }

    SENSOR_PRINT("=================================================================================\n");
    SENSOR_PRINT("========== imx258 1080p@30fps 10bit 2lane linear init success!  =================\n");
    SENSOR_PRINT("=================================================================================\n");

    return XMEDIA_SUCCESS;

}

xmedia_s32 imx258_2lane_linear_4208x3120_init(xmedia_u32 dev)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    ret |= imx258_write_reg(dev, 0x0136, 0x18);
    ret |= imx258_write_reg(dev, 0x0137, 0x00);
    ret |= imx258_write_reg(dev, 0x3051, 0x00);
    ret |= imx258_write_reg(dev, 0x6b11, 0xcf);
    ret |= imx258_write_reg(dev, 0x7ff0, 0x08);
    ret |= imx258_write_reg(dev, 0x7ff1, 0x0f);
    ret |= imx258_write_reg(dev, 0x7ff2, 0x08);
    ret |= imx258_write_reg(dev, 0x7ff3, 0x1b);
    ret |= imx258_write_reg(dev, 0x7ff4, 0x23);
    ret |= imx258_write_reg(dev, 0x7ff5, 0x60);
    ret |= imx258_write_reg(dev, 0x7ff6, 0x00);
    ret |= imx258_write_reg(dev, 0x7ff7, 0x01);
    ret |= imx258_write_reg(dev, 0x7ff8, 0x00);
    ret |= imx258_write_reg(dev, 0x7ff9, 0x78);
    ret |= imx258_write_reg(dev, 0x7ffa, 0x01);
    ret |= imx258_write_reg(dev, 0x7ffb, 0x00);
    ret |= imx258_write_reg(dev, 0x7ffc, 0x00);
    ret |= imx258_write_reg(dev, 0x7ffd, 0x00);
    ret |= imx258_write_reg(dev, 0x7ffe, 0x00);
    ret |= imx258_write_reg(dev, 0x7fff, 0x03);
    ret |= imx258_write_reg(dev, 0x7f76, 0x03);
    ret |= imx258_write_reg(dev, 0x7f77, 0xfe);
    ret |= imx258_write_reg(dev, 0x7fa8, 0x03);
    ret |= imx258_write_reg(dev, 0x7fa9, 0xfe);
    ret |= imx258_write_reg(dev, 0x7b24, 0x81);
    ret |= imx258_write_reg(dev, 0x7b25, 0x01);
    ret |= imx258_write_reg(dev, 0x6564, 0x07);
    ret |= imx258_write_reg(dev, 0x6b0d, 0x41);
    ret |= imx258_write_reg(dev, 0x653d, 0x04);
    ret |= imx258_write_reg(dev, 0x6b05, 0x8c);
    ret |= imx258_write_reg(dev, 0x6b06, 0xf9);
    ret |= imx258_write_reg(dev, 0x6b08, 0x65);
    ret |= imx258_write_reg(dev, 0x6b09, 0xfc);
    ret |= imx258_write_reg(dev, 0x6b0a, 0xcf);
    ret |= imx258_write_reg(dev, 0x6b0b, 0xd2);
    ret |= imx258_write_reg(dev, 0x6700, 0x0e);
    ret |= imx258_write_reg(dev, 0x6707, 0x0e);
    ret |= imx258_write_reg(dev, 0x5f04, 0x00);
    ret |= imx258_write_reg(dev, 0x5f05, 0xed);
    ret |= imx258_write_reg(dev, 0x0112, 0x0a);
    ret |= imx258_write_reg(dev, 0x0113, 0x0a);
    ret |= imx258_write_reg(dev, 0x0114, 0x01);
    ret |= imx258_write_reg(dev, 0x0301, 0x05);
    ret |= imx258_write_reg(dev, 0x0303, 0x04);
    ret |= imx258_write_reg(dev, 0x0305, 0x02);
    ret |= imx258_write_reg(dev, 0x0306, 0x00);
    ret |= imx258_write_reg(dev, 0x0307, 0x6c);
    ret |= imx258_write_reg(dev, 0x0309, 0x0a);
    ret |= imx258_write_reg(dev, 0x030b, 0x01);
    ret |= imx258_write_reg(dev, 0x030d, 0x02);
    ret |= imx258_write_reg(dev, 0x030e, 0x00);
    ret |= imx258_write_reg(dev, 0x030f, 0x42);
    ret |= imx258_write_reg(dev, 0x0310, 0x01);
    ret |= imx258_write_reg(dev, 0x0820, 0x0c);
    ret |= imx258_write_reg(dev, 0x0821, 0x60);
    ret |= imx258_write_reg(dev, 0x0822, 0x00);
    ret |= imx258_write_reg(dev, 0x0823, 0x00);
    ret |= imx258_write_reg(dev, 0x4648, 0x41);
    ret |= imx258_write_reg(dev, 0x7420, 0x00);
    ret |= imx258_write_reg(dev, 0x7421, 0x1c);
    ret |= imx258_write_reg(dev, 0x7422, 0x00);
    ret |= imx258_write_reg(dev, 0x7423, 0xc8);
    ret |= imx258_write_reg(dev, 0x9104, 0x00);
    ret |= imx258_write_reg(dev, 0x0342, 0x22);
    ret |= imx258_write_reg(dev, 0x0343, 0x00);
    ret |= imx258_write_reg(dev, 0x0340, 0x0c);
    ret |= imx258_write_reg(dev, 0x0341, 0x50);
    ret |= imx258_write_reg(dev, 0x0344, 0x00);
    ret |= imx258_write_reg(dev, 0x0345, 0x00);
    ret |= imx258_write_reg(dev, 0x0346, 0x00);
    ret |= imx258_write_reg(dev, 0x0347, 0x00);
    ret |= imx258_write_reg(dev, 0x0348, 0x10);
    ret |= imx258_write_reg(dev, 0x0349, 0x6f);
    ret |= imx258_write_reg(dev, 0x034a, 0x0c);
    ret |= imx258_write_reg(dev, 0x034b, 0x2f);
    ret |= imx258_write_reg(dev, 0x0381, 0x01);
    ret |= imx258_write_reg(dev, 0x0383, 0x01);
    ret |= imx258_write_reg(dev, 0x0385, 0x01);
    ret |= imx258_write_reg(dev, 0x0387, 0x01);
    ret |= imx258_write_reg(dev, 0x0900, 0x00);
    ret |= imx258_write_reg(dev, 0x0901, 0x11);
    ret |= imx258_write_reg(dev, 0x0401, 0x00);
    ret |= imx258_write_reg(dev, 0x0404, 0x00);
    ret |= imx258_write_reg(dev, 0x0405, 0x10);
    ret |= imx258_write_reg(dev, 0x0408, 0x00);
    ret |= imx258_write_reg(dev, 0x0409, 0x00);
    ret |= imx258_write_reg(dev, 0x040a, 0x00);
    ret |= imx258_write_reg(dev, 0x040b, 0x00);
    ret |= imx258_write_reg(dev, 0x040c, 0x10);
    ret |= imx258_write_reg(dev, 0x040d, 0x70);
    ret |= imx258_write_reg(dev, 0x040e, 0x0c);
    ret |= imx258_write_reg(dev, 0x040f, 0x30);
    ret |= imx258_write_reg(dev, 0x3038, 0x00);
    ret |= imx258_write_reg(dev, 0x303a, 0x00);
    ret |= imx258_write_reg(dev, 0x303b, 0x10);
    ret |= imx258_write_reg(dev, 0x300d, 0x00);
    ret |= imx258_write_reg(dev, 0x034c, 0x10);
    ret |= imx258_write_reg(dev, 0x034d, 0x70);
    ret |= imx258_write_reg(dev, 0x034e, 0x0c);
    ret |= imx258_write_reg(dev, 0x034f, 0x30);
    ret |= imx258_write_reg(dev, 0x0202, 0x0c);
    ret |= imx258_write_reg(dev, 0x0203, 0x46);
    ret |= imx258_write_reg(dev, 0x0204, 0x00);
    ret |= imx258_write_reg(dev, 0x0205, 0x00);
    ret |= imx258_write_reg(dev, 0x020e, 0x01);
    ret |= imx258_write_reg(dev, 0x020f, 0x00);
    ret |= imx258_write_reg(dev, 0x0210, 0x01);
    ret |= imx258_write_reg(dev, 0x0211, 0x00);
    ret |= imx258_write_reg(dev, 0x0212, 0x01);
    ret |= imx258_write_reg(dev, 0x0213, 0x00);
    ret |= imx258_write_reg(dev, 0x0214, 0x01);
    ret |= imx258_write_reg(dev, 0x0215, 0x00);
    ret |= imx258_write_reg(dev, 0x7bcd, 0x00);
    ret |= imx258_write_reg(dev, 0x94dc, 0x20);
    ret |= imx258_write_reg(dev, 0x94dd, 0x20);
    ret |= imx258_write_reg(dev, 0x94de, 0x20);
    ret |= imx258_write_reg(dev, 0x95dc, 0x20);
    ret |= imx258_write_reg(dev, 0x95dd, 0x20);
    ret |= imx258_write_reg(dev, 0x95de, 0x20);
    ret |= imx258_write_reg(dev, 0x7fb0, 0x00);
    ret |= imx258_write_reg(dev, 0x9010, 0x32);
    ret |= imx258_write_reg(dev, 0x9419, 0x04);
    ret |= imx258_write_reg(dev, 0x941b, 0x04);
    ret |= imx258_write_reg(dev, 0x9519, 0x04);
    ret |= imx258_write_reg(dev, 0x951b, 0x04);
    ret |= imx258_write_reg(dev, 0x3030, 0x00);
    ret |= imx258_write_reg(dev, 0x3032, 0x00);
    ret |= imx258_write_reg(dev, 0x0220, 0x00);
    ret |= imx258_write_reg(dev, 0x0100, 0x01);

    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "imx258_write_reg failed.\n");
        return XMEDIA_FAILURE;
    }

    SENSOR_PRINT("=================================================================================\n");
    SENSOR_PRINT("========== imx258 sensor 4208x3120@15fps 10bit 2lane linear init success!  ======\n");
    SENSOR_PRINT("=================================================================================\n");

    return XMEDIA_SUCCESS;
}

/*
xmedia_s32 imx258_set_pdaf_mode(xmedia_u32 dev, xmedia_bool pdaf_en) {
    xmedia_s32 ret;

    if (pdaf_en) {
        ret |= imx258_write_reg(dev, 0x3030, 0x01); // pdaf enable
        ret |= imx258_write_reg(dev, 0x3032, 0x01); // 0:raw10, 1:BYTE2
    } else {
        ret |= imx258_write_reg(dev, 0x3030, 0x00);
        ret |= imx258_write_reg(dev, 0x3032, 0x00);
    }

    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "imx258_write_reg failed.\n");
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}
*/

xmedia_s32 imx258_init_image(xmedia_u32 dev, xmedia_u8 image_mode)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    switch (image_mode) {
        case IMX258_13M_10BIT_LINEAR_MODE:
            ret = imx258_2lane_linear_4208x3120_init(dev);
            break;

        case IMX258_2M_10BIT_LINEAR_MODE:
            ret = imx258_2lane_linear_1920x1080_init(dev);
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support, please check image param!\n");
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return ret;
}

xmedia_s32 imx258_set_slave_addr(xmedia_u32 dev, xmedia_u32 slave_addr)
{
    xmedia_s32 ret;

    if (g_imx258_i2c_fd[dev] < 0) {
        SENSOR_PRINT("Sensor dev [%d], i2c not open. please init i2c at first.\n", dev);
        return XMEDIA_ERRCODE_NOT_INIT;
    }

    ret = i2c_set_slave_addr(g_imx258_i2c_fd[dev], slave_addr);
    if (ret < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "I2C_SLAVE_FORCE error!\n");
        i2c_close(g_imx258_i2c_fd[dev]);
        g_imx258_i2c_fd[dev] = SENSOR_I2C_INVALID;
        return XMEDIA_FAILURE;
    }

    g_imx258_i2c_addr[dev] = slave_addr;
    SENSOR_PRINT("Sensor dev [%d] set slave addr 0x%x success.\n", dev, slave_addr);

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx258_i2c_init(xmedia_u32 dev, xmedia_s8 i2c_dev, xmedia_u32 i2c_addr)
{
    xmedia_s32 ret;

    if (g_imx258_i2c_fd[dev] >= 0) {
        SENSOR_PRINT("====== Sensor dev [%d], i2c already init !=======\n", dev);
        return XMEDIA_SUCCESS;
    }

    if (i2c_dev == SENSOR_I2C_INVALID) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Sensor i2c dev invalid! Please set i2c dev at first!\n");
        return XMEDIA_ERRCODE_NOT_CONFIG;
    }

    g_imx258_i2c_fd[dev] = i2c_open(i2c_dev);
    if (g_imx258_i2c_fd[dev] < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Open /dev/i2c_drv-%u error!\n", i2c_dev);
        return XMEDIA_ERRCODE_OPEN_FAILED;
    }

    ret = imx258_set_slave_addr(dev, i2c_addr);
    SENSOR_CHECK_RET_RETURN(ret);

    SENSOR_PRINT("====== i2c[%d] init success!=======\n", i2c_dev);
    return XMEDIA_SUCCESS;
}

xmedia_s32 imx258_i2c_exit(xmedia_u32 dev)
{
    xmedia_s32 ret;

    ret = i2c_close(g_imx258_i2c_fd[dev]);
    if (ret < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d] close i2c failed!\n", dev);
        return ret;
    }

    g_imx258_i2c_fd[dev] = SENSOR_I2C_INVALID;

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx258_read_reg(xmedia_u32 dev, xmedia_u32 addr, xmedia_u32 *data)
{
    xmedia_s32 ret;
    xmedia_u8  buf[IMX258_DATA_BYTE];

    if (g_imx258_i2c_fd[dev] < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d]'s i2c is not init!\n", dev);
        return XMEDIA_ERRCODE_NOT_INIT;
    }

    ret = i2c_read(g_imx258_i2c_fd[dev], g_imx258_i2c_addr[dev], addr, IMX258_ADDR_BYTE, buf, IMX258_DATA_BYTE);
    if (ret < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d] read i2c addr [0x%X] failed!\n", dev, addr);
        return ret;
    }

    *data = buf[0]; // IMX258_DATA_BYTE == 1

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx258_write_reg(xmedia_u32 dev, xmedia_u32 addr, xmedia_u32 data)
{
    xmedia_u32 idx = 0;
    xmedia_s32 ret;
    xmedia_u8  buf[8];

    if (g_imx258_i2c_fd[dev] < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d]'s i2c is not init!\n", dev);
        return XMEDIA_ERRCODE_NOT_INIT;
    }

    buf[idx] = (addr >> 8) & 0xff; // IMX258_ADDR_BYTE == 2
    idx++;
    buf[idx] = addr & 0xff;
    idx++;
    buf[idx] = data & 0xff; // IMX258_DATA_BYTE == 1

    ret = i2c_write(g_imx258_i2c_fd[dev], g_imx258_i2c_addr[dev], buf, IMX258_ADDR_BYTE + IMX258_DATA_BYTE);
    if (ret < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "I2C_WRITE error!\n");
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx258_set_mirror_flip(xmedia_u32 dev, xmedia_bool mirror_en, xmedia_bool flip_en)
{
    xmedia_s32 ret;
    xmedia_u32 mirror_flip;

    imx258_read_reg(dev, IMX258_REG_MIRROR_FLIP, &mirror_flip);

    if (mirror_en) {
        mirror_flip |= 0x01;
    } else {
        mirror_flip &= 0xfe;
    }

    if (flip_en) {
        mirror_flip |= 0x02;
    } else {
        mirror_flip &= 0xfd;
    }

    ret = imx258_write_reg(dev, IMX258_REG_MIRROR_FLIP, mirror_flip);

    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "imx258_write_reg failed\n");
    }

    return XMEDIA_SUCCESS;
}
