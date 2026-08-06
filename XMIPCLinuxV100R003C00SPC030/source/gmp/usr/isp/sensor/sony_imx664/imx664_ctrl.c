#include <stdio.h>
#include <string.h>
#include "i2c_dev.h"
#include "imx664.h"
#include "imx664_ctrl.h"

#define IMX664_REG_ADDR_MIRROR 0x3020
#define IMX664_REG_ADDR_FLIP   0x3021

static xmedia_s32 g_imx664_i2c_addr[XMEDIA_SENSOR_DEV_MAX_NUM] =
                                                     { [0 ...(XMEDIA_SENSOR_DEV_MAX_NUM - 1)] = SENSOR_I2C_INVALID };

static xmedia_s32 g_imx664_i2c_fd[XMEDIA_SENSOR_DEV_MAX_NUM] =
                                                     { [0 ...(XMEDIA_SENSOR_DEV_MAX_NUM - 1)] = SENSOR_I2C_INVALID };

static const xmedia_u16 g_imx664_init_cfg[][IMX664_MAX_MODE+1] = {
    {0x3000, 0x01, 0x01,},
    {0x3001, 0x00, 0x00,},
    {0x3002, 0x01, 0x01,},
    {0x3014, 0x00, 0x01,},
    {0x3015, 0x00, 0x05,}, //0，2
    {0x3018, 0x04, 0x00,},
    {0x301A, 0x00, 0x00,},
    {0x301B, 0x00, 0x00,},
    {0x301C, 0x00, 0x00,},
    {0x301E, 0x01, 0x01,},
    {0x3020, 0x00, 0x00,},
    {0x3021, 0x00, 0x00,},
    {0x3022, 0x00, 0x00,},
    {0x3023, 0x00, 0x00,},
    {0x3028, 0x39, 0x72,},
    {0x3029, 0x03, 0x06,},
    {0x302A, 0x00, 0x00,},
    {0x302C, 0x77, 0xEE,},//0x77, 0x77
    {0x302D, 0x01, 0x02,},//0x01, 0x01
    {0x3030, 0x00, 0x00,},
    {0x3031, 0x00, 0x00,},
    {0x3032, 0x00, 0x00,},
    {0x303C, 0xC8, 0x00,},
    {0x303D, 0x02, 0x00,},
    {0x303E, 0x00, 0x80,},//0x00, 0x90
    {0x303F, 0x05, 0x0A,},
    {0x3040, 0x03, 0x03,},
    {0x3044, 0x9C, 0x00,},
    {0x3045, 0x01, 0x00,},
    {0x3046, 0xD0, 0xF0,},//0xD0, 0x04
    {0x3047, 0x02, 0x05,},//0x02, 0x06
    {0x304C, 0x00, 0x00,},
    {0x304D, 0x00, 0x00,},
    {0x3050, 0x08, 0x08,},
    {0x3051, 0x00, 0x00,},
    {0x3052, 0x00, 0x00,},
    {0x3054, 0x1A, 0x1A,},
    {0x3055, 0x00, 0x00,},
    {0x3056, 0x00, 0x00,},
    {0x3058, 0x4C, 0x4C,},
    {0x3059, 0x00, 0x00,},
    {0x305A, 0x00, 0x00,},
    {0x3060, 0x32, 0x32,},
    {0x3061, 0x00, 0x00,},
    {0x3062, 0x00, 0x00,},
    {0x3064, 0x6A, 0x6A,},
    {0x3065, 0x00, 0x00,},
    {0x3066, 0x00, 0x00,},
    {0x3070, 0x00, 0x00,},
    {0x3071, 0x00, 0x00,},
    {0x3072, 0x00, 0x00,},
    {0x3073, 0x00, 0x00,},
    {0x3074, 0x00, 0x00,},
    {0x3075, 0x00, 0x00,},
    {0x30A4, 0xAA, 0xAA,},
    {0x30A6, 0x00, 0x00,},
    {0x30CC, 0x00, 0x00,},
    {0x30CD, 0x00, 0x00,},
    {0x30DC, 0x32, 0x32,},
    {0x30DD, 0x40, 0x40,},
    {0x310C, 0x01, 0x01,},
    {0x3130, 0x01, 0x01,},
    {0x3148, 0x00, 0x00,},
    {0x315E, 0x10, 0x10,},
    {0x3400, 0x01, 0x01,},
    {0x3412, 0x01, 0x01,},
    {0x3460, 0x21, 0x21,},
    {0x3492, 0x08, 0x08,},
    {0x3890, 0x08, 0x08,},
    {0x3891, 0x00, 0x00,},
    {0x3893, 0x00, 0x00,},
    {0x3930, 0x01, 0x01,},
    {0x3B1D, 0x17, 0x17,},
    {0x3C00, 0x0A, 0x0A,},
    {0x3C01, 0x0A, 0x0A,},
    {0x3C04, 0x02, 0x02,},
    {0x3C08, 0x1F, 0x1F,},
    {0x3C09, 0x1F, 0x1F,},
    {0x3C0A, 0x1F, 0x1F,},
    {0x3C0B, 0x1F, 0x1F,},
    {0x3C0C, 0x1F, 0x1F,},
    {0x3C0D, 0x1F, 0x1F,},
    {0x3C0E, 0x1F, 0x1F,},
    {0x3C0F, 0x1F, 0x1F,},
    {0x3C30, 0x73, 0x73,},
    {0x3C34, 0x03, 0x03,},
    {0x3C3C, 0x20, 0x20,},
    {0x3C44, 0x06, 0x06,},
    {0x3CB8, 0x00, 0x00,},
    {0x3CBA, 0xFF, 0xFF,},
    {0x3CBB, 0x03, 0x03,},
    {0x3CBC, 0xFF, 0xFF,},
    {0x3CBD, 0x03, 0x03,},
    {0x3CC2, 0xFF, 0xFF,},
    {0x3CC8, 0xFF, 0xFF,},
    {0x3CC9, 0x03, 0x03,},
    {0x3CCA, 0x00, 0x00,},
    {0x3CCE, 0xFF, 0xFF,},
    {0x3CCF, 0x03, 0x03,},
    {0x3CD0, 0xFF, 0xFF,},
    {0x3E00, 0x31, 0x31,},
    {0x3E02, 0x04, 0x04,},
    {0x3E03, 0x00, 0x00,},
    {0x3E20, 0x04, 0x04,},
    {0x3E21, 0x00, 0x00,},
    {0x3E22, 0x31, 0x31,},
    {0x3E24, 0xB0, 0xB0,},
    {0x3E2C, 0x38, 0x38,},
    {0x4470, 0xFF, 0xFF,},
    {0x4471, 0x00, 0x00,},
    {0x4478, 0x00, 0x00,},
    {0x4479, 0xFF, 0xFF,},
    {0x4490, 0x05, 0x05,},
    {0x4494, 0x19, 0x19,},
    {0x4495, 0x00, 0x00,},
    {0x4496, 0x55, 0x55,},
    {0x4497, 0x01, 0x01,},
    {0x4498, 0xA1, 0xA1,},
    {0x449A, 0xA0, 0xA0,},
    {0x449C, 0x9B, 0x9B,},
    {0x449E, 0x96, 0x96,},
    {0x44A0, 0x91, 0x91,},
    {0x44A2, 0x87, 0x87,},
    {0x44A4, 0x7D, 0x7D,},
    {0x44A6, 0x78, 0x78,},
    {0x44B8, 0xA1, 0xA1,},
    {0x44BA, 0xA0, 0xA0,},
    {0x44BC, 0x9B, 0x9B,},
    {0x44BE, 0x96, 0x96,},
    {0x44C0, 0x91, 0x91,},
    {0x44C2, 0x87, 0x87,},
    {0x44C4, 0x7D, 0x7D,},
    {0x44C6, 0x78, 0x78,},
    {0x44C8, 0xB6, 0xB6,},
    {0x44C9, 0x01, 0x01,},
    {0x44CA, 0xB6, 0xB6,},
    {0x44CB, 0x01, 0x01,},
    {0x44CC, 0xB1, 0xB1,},
    {0x44CD, 0x01, 0x01,},
    {0x44CE, 0xB1, 0xB1,},
    {0x44CF, 0x01, 0x01,},
    {0x44D0, 0xA7, 0xA7,},
    {0x44D1, 0x01, 0x01,},
    {0x44D2, 0xA2, 0xA2,},
    {0x44D3, 0x01, 0x01,},
    {0x44D4, 0xA2, 0xA2,},
    {0x44D5, 0x01, 0x01,},
    {0x44D6, 0x93, 0x93,},
    {0x44D7, 0x01, 0x01,},
    {0x44E8, 0xB6, 0xB6,},
    {0x44E9, 0x01, 0x01,},
    {0x44EA, 0xB6, 0xB6,},
    {0x44EB, 0x01, 0x01,},
    {0x44EC, 0xB1, 0xB1,},
    {0x44ED, 0x01, 0x01,},
    {0x44EE, 0xB1, 0xB1,},
    {0x44EF, 0x01, 0x01,},
    {0x44F0, 0xA7, 0xA7,},
    {0x44F1, 0x01, 0x01,},
    {0x44F2, 0xA2, 0xA2,},
    {0x44F3, 0x01, 0x01,},
    {0x44F4, 0xA2, 0xA2,},
    {0x44F5, 0x01, 0x01,},
    {0x44F6, 0x93, 0x93,},
    {0x44F7, 0x01, 0x01,},
    {0x4534, 0x22, 0x22,},
    {0x4538, 0x22, 0x22,},
    {0x4539, 0x22, 0x22,},
    {0x453A, 0x22, 0x22,},
    {0x453B, 0x22, 0x22,},
    {0x453C, 0x22, 0x22,},
    {0x453D, 0x22, 0x22,},
    {0x453E, 0x22, 0x22,},
    {0x453F, 0x22, 0x22,},
    {0x4540, 0x22, 0x22,},
    {0x4544, 0x22, 0x22,},
    {0x4545, 0x22, 0x22,},
    {0x4546, 0x22, 0x22,},
    {0x4547, 0x22, 0x22,},
    {0x4548, 0x22, 0x22,},
    {0x4549, 0x22, 0x22,},
    {0x454A, 0x22, 0x22,},
    {0x454B, 0x22, 0x22,},
    {0x454C, 0x22, 0x22,},
    {0x4550, 0x22, 0x22,},
    {0x4551, 0x22, 0x22,},
    {0x4552, 0x22, 0x22,},
    {0x4553, 0x22, 0x22,},
    {0x4554, 0x22, 0x22,},
    {0x4555, 0x22, 0x22,},
    {0x4556, 0x22, 0x22,},
    {0x4557, 0x22, 0x22,},
    {0x4558, 0x22, 0x22,},
    {0x455C, 0x22, 0x22,},
    {0x455D, 0x22, 0x22,},
    {0x455E, 0x22, 0x22,},
    {0x455F, 0x22, 0x22,},
    {0x4560, 0x22, 0x22,},
    {0x4561, 0x22, 0x22,},
    {0x4562, 0x22, 0x22,},
    {0x4563, 0x22, 0x22,},
    {0x4564, 0x22, 0x22,},
    {0x4E30, 0x01, 0x01,},
    {0x4E31, 0x00, 0x00,},
    {0x4E32, 0x03, 0x03,},
    {0x4E33, 0x02, 0x02,},
    {0x3000, 0x00, 0x00,},
    {0x3002, 0x00, 0x00,},
};

xmedia_void imx664_delay_ms(xmedia_s32 ms)
{
    sleep_us(ms * 1000);
}

xmedia_s32 imx664_init_seq(xmedia_u32 dev, xmedia_u32 seq_mode)
{
    xmedia_u32 i = 0, num = 0;
    xmedia_u16 addr = 0, data = 0;
    xmedia_s32 ret = 0;

    num = sizeof(g_imx664_init_cfg) / sizeof(g_imx664_init_cfg[0]);
    for (i = 0; i < num; i++) {
        addr = g_imx664_init_cfg[i][0];
        data = g_imx664_init_cfg[i][seq_mode];

        ret += imx664_write_reg(dev, addr, data);
    }

    return ret;
}

xmedia_s32 imx664_4lane_linear_2688x1520_init(xmedia_u32 dev)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    ret = imx664_init_seq(dev, IMX664_4M_10BIT_LINEAR_MODE);
    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "imx664_write_reg failed.\n");
        return XMEDIA_FAILURE;
    }

    SENSOR_PRINT("=================================================================================\n");
    SENSOR_PRINT("============== imx664 sensor 2688x1520 10bit linear init success!  ================\n");
    SENSOR_PRINT("=================================================================================\n");

    return XMEDIA_SUCCESS;

}

xmedia_s32 imx664_4lane_linear_1280x720_init(xmedia_u32 dev)
{
/*
    xmedia_s32 ret = XMEDIA_SUCCESS;

    ret = imx664_init_seq(dev, IMX664_1M_10BIT_LINEAR_MODE);
    if (ret != XMEDIA_SUCCESS) {
        SENSOR_TRACE(MODULE_DBG_ERR, "imx664_write_reg failed.\n");
        return XMEDIA_FAILURE;
    }
*/
    imx664_write_reg(dev,0x3000,0x01);  //STANDBY
    imx664_write_reg(dev,0x3001,0x00);  //REGHOLD
    imx664_write_reg(dev,0x3002,0x00);  //XMSTA
    imx664_write_reg(dev,0x3014,0x01);  //INCK_SEL[3:0]     0x00:74.25,0x01:37.125 0X03:27M:0X04:24M  0X02:72M
    imx664_write_reg(dev,0x3015,0x01);  //DATARATE_SEL[3:0]      0x00:2376 mbps,0x02:1782 mpbs  0x01:2079 mbps
    imx664_write_reg(dev,0x3018,0x04);  //WINMODE[3:0]    0x00, crop mode       0x04
    imx664_write_reg(dev,0x301A,0x00);  //WDMODE[7:0]
    imx664_write_reg(dev,0x301B,0x00);  //ADDMODE[1:0]
    imx664_write_reg(dev,0x301C,0x00);  //THIN_V_EN[7:0]
    imx664_write_reg(dev,0x301E,0x01);  //VCMODE[7:0]
    imx664_write_reg(dev,0x3020,0x00);  //HREVERSE
    imx664_write_reg(dev,0x3021,0x00);  //VREVERSE
    imx664_write_reg(dev,0x3022,0x00);  //ADBIT[1:0]
    imx664_write_reg(dev,0x3023,0x00);  //MDBIT
    imx664_write_reg(dev,0x3028,0x39);  //VMAX[19:0]        0x39
    imx664_write_reg(dev,0x3029,0x03);  //VMAX[19:0]       0x03
    imx664_write_reg(dev,0x302A,0x00);  //VMAX[19:0]
    imx664_write_reg(dev,0x302C,0x77);  //HMAX[15:0] // 0x0177 375 120fps,2EE 750 60FPS   ,0x5dc 1500 30fps
    imx664_write_reg(dev,0x302D,0x01);  //HMAX[15:0]
    imx664_write_reg(dev,0x3030,0x00);  //FDG_SEL0[1:0]
    imx664_write_reg(dev,0x3031,0x00);  //FDG_SEL1[1:0]
    imx664_write_reg(dev,0x3032,0x00);  //FDG_SEL2[1:0]
    imx664_write_reg(dev,0x303C,0xc8);  //PIX_HST[12:0] //0x00
    imx664_write_reg(dev,0x303D,0x02);  //PIX_HST[12:0]
    imx664_write_reg(dev,0x303E,0x00);  //PIX_HWIDTH[12:0] 0x90
    imx664_write_reg(dev,0x303F,0x05);  //PIX_HWIDTH[12:0]
    imx664_write_reg(dev,0x3040,0x03);  //LANEMODE[2:0]
    imx664_write_reg(dev,0x3044,0x9c);  //PIX_VST[11:0] //0x00
    imx664_write_reg(dev,0x3045,0x01);  //PIX_VST[11:0]
    imx664_write_reg(dev,0x3046,0xd0);  //PIX_VWIDTH[11:0]   0x04
    imx664_write_reg(dev,0x3047,0x02);  //PIX_VWIDTH[11:0]   0x06
    imx664_write_reg(dev,0x304C,0x00);  //GAIN_HG0[10:0]
    imx664_write_reg(dev,0x304D,0x00);  //GAIN_HG0[10:0]
    imx664_write_reg(dev,0x3050,0x08);  //SHR0[19:0]
    imx664_write_reg(dev,0x3051,0x00);  //SHR0[19:0]
    imx664_write_reg(dev,0x3052,0x00);  //SHR0[19:0]
    imx664_write_reg(dev,0x3054,0x1A);  //SHR1[19:0]
    imx664_write_reg(dev,0x3055,0x00);  //SHR1[19:0]
    imx664_write_reg(dev,0x3056,0x00);  //SHR1[19:0]
    imx664_write_reg(dev,0x3058,0x4C);  //SHR2[19:0]
    imx664_write_reg(dev,0x3059,0x00);  //SHR2[19:0]
    imx664_write_reg(dev,0x305A,0x00);  //SHR2[19:0]
    imx664_write_reg(dev,0x3060,0x32);  //RHS1[19:0]
    imx664_write_reg(dev,0x3061,0x00);  //RHS1[19:0]
    imx664_write_reg(dev,0x3062,0x00);  //RHS1[19:0]
    imx664_write_reg(dev,0x3064,0x6A);  //RHS2[19:0]
    imx664_write_reg(dev,0x3065,0x00);  //RHS2[19:0]
    imx664_write_reg(dev,0x3066,0x00);  //RHS2[19:0]
    imx664_write_reg(dev,0x3070,0x00);  //GAIN_0[10:0]
    imx664_write_reg(dev,0x3071,0x00);  //GAIN_0[10:0]
    imx664_write_reg(dev,0x3072,0x00);  //GAIN_1[10:0]
    imx664_write_reg(dev,0x3073,0x00);  //GAIN_1[10:0]
    imx664_write_reg(dev,0x3074,0x00);  //GAIN_2[10:0]
    imx664_write_reg(dev,0x3075,0x00);  //GAIN_2[10:0]
    imx664_write_reg(dev,0x30A4,0xAA);  //XVSOUTSEL[1:0]
    imx664_write_reg(dev,0x30A6,0x00);  //XVS_DRV[1:0]
    imx664_write_reg(dev,0x30CC,0x00);  //Sensor_register
    imx664_write_reg(dev,0x30CD,0x00);  //Sensor_register
    imx664_write_reg(dev,0x30DC,0x32);  //BLKLEVEL[9:0]
    imx664_write_reg(dev,0x30DD,0x40);  //BLKLEVEL[9:0]
    imx664_write_reg(dev,0x310C,0x01);  //Sensor_register
    imx664_write_reg(dev,0x3130,0x01);  //Sensor_register
    imx664_write_reg(dev,0x3148,0x00);  //Sensor_register
    imx664_write_reg(dev,0x315E,0x10);  //Sensor_register
    imx664_write_reg(dev,0x3400,0x01);  //GAIN_PGC_FIDMD
    imx664_write_reg(dev,0x3412,0x01);  //Sensor_register
    imx664_write_reg(dev,0x3460,0x21);  //Sensor_register
    imx664_write_reg(dev,0x3492,0x08);  //Sensor_register
    imx664_write_reg(dev,0x3890,0x08);  //HFR_EN[3:0]
    imx664_write_reg(dev,0x3891,0x00);  //HFR_EN[3:0]
    imx664_write_reg(dev,0x3893,0x00);  //Sensor_register
    imx664_write_reg(dev,0x3930,0x01);  //Sensor_register
    imx664_write_reg(dev,0x3B1D,0x17);  //Sensor_register
    imx664_write_reg(dev,0x3C00,0x0A);  //Sensor_register
    imx664_write_reg(dev,0x3C01,0x0A);  //Sensor_register
    imx664_write_reg(dev,0x3C04,0x02);  //Sensor_register
    imx664_write_reg(dev,0x3C08,0x1F);  //Sensor_register
    imx664_write_reg(dev,0x3C09,0x1F);  //Sensor_register
    imx664_write_reg(dev,0x3C0A,0x1F);  //Sensor_register
    imx664_write_reg(dev,0x3C0B,0x1F);  //Sensor_register
    imx664_write_reg(dev,0x3C0C,0x1F);  //Sensor_register
    imx664_write_reg(dev,0x3C0D,0x1F);  //Sensor_register
    imx664_write_reg(dev,0x3C0E,0x1F);  //Sensor_register
    imx664_write_reg(dev,0x3C0F,0x1F);  //Sensor_register
    imx664_write_reg(dev,0x3C30,0x73);  //Sensor_register
    imx664_write_reg(dev,0x3C34,0x03);  //Sensor_register
    imx664_write_reg(dev,0x3C3C,0x20);  //Sensor_register
    imx664_write_reg(dev,0x3C44,0x06);  //Sensor_register
    imx664_write_reg(dev,0x3CB8,0x00);  //Sensor_register
    imx664_write_reg(dev,0x3CBA,0xFF);  //Sensor_register
    imx664_write_reg(dev,0x3CBB,0x03);  //Sensor_register
    imx664_write_reg(dev,0x3CBC,0xFF);  //Sensor_register
    imx664_write_reg(dev,0x3CBD,0x03);  //Sensor_register
    imx664_write_reg(dev,0x3CC2,0xFF);  //Sensor_register
    imx664_write_reg(dev,0x3CC8,0xFF);  //Sensor_register
    imx664_write_reg(dev,0x3CC9,0x03);  //Sensor_register
    imx664_write_reg(dev,0x3CCA,0x00);  //Sensor_register
    imx664_write_reg(dev,0x3CCE,0xFF);  //Sensor_register
    imx664_write_reg(dev,0x3CCF,0x03);  //Sensor_register
    imx664_write_reg(dev,0x3CD0,0xFF);  //Sensor_register
    imx664_write_reg(dev,0x3E00,0x31);  //Sensor_register
    imx664_write_reg(dev,0x3E02,0x04);  //Sensor_register
    imx664_write_reg(dev,0x3E03,0x00);  //Sensor_register
    imx664_write_reg(dev,0x3E20,0x04);  //Sensor_register
    imx664_write_reg(dev,0x3E21,0x00);  //Sensor_register
    imx664_write_reg(dev,0x3E22,0x31);  //Sensor_register
    imx664_write_reg(dev,0x3E24,0xB0);  //Sensor_register
    imx664_write_reg(dev,0x3E2C,0x38);  //Sensor_register
    imx664_write_reg(dev,0x4470,0xFF);  //Sensor_register
    imx664_write_reg(dev,0x4471,0x00);  //Sensor_register
    imx664_write_reg(dev,0x4478,0x00);  //Sensor_register
    imx664_write_reg(dev,0x4479,0xFF);  //Sensor_register
    imx664_write_reg(dev,0x4490,0x05);  //Sensor_register
    imx664_write_reg(dev,0x4494,0x19);  //Sensor_register
    imx664_write_reg(dev,0x4495,0x00);  //Sensor_register
    imx664_write_reg(dev,0x4496,0x55);  //Sensor_register
    imx664_write_reg(dev,0x4497,0x01);  //Sensor_register
    imx664_write_reg(dev,0x4498,0xA1);  //Sensor_register
    imx664_write_reg(dev,0x449A,0xA0);  //Sensor_register
    imx664_write_reg(dev,0x449C,0x9B);  //Sensor_register
    imx664_write_reg(dev,0x449E,0x96);  //Sensor_register
    imx664_write_reg(dev,0x44A0,0x91);  //Sensor_register
    imx664_write_reg(dev,0x44A2,0x87);  //Sensor_register
    imx664_write_reg(dev,0x44A4,0x7D);  //Sensor_register
    imx664_write_reg(dev,0x44A6,0x78);  //Sensor_register
    imx664_write_reg(dev,0x44B8,0xA1);  //Sensor_register
    imx664_write_reg(dev,0x44BA,0xA0);  //Sensor_register
    imx664_write_reg(dev,0x44BC,0x9B);  //Sensor_register
    imx664_write_reg(dev,0x44BE,0x96);  //Sensor_register
    imx664_write_reg(dev,0x44C0,0x91);  //Sensor_register
    imx664_write_reg(dev,0x44C2,0x87);  //Sensor_register
    imx664_write_reg(dev,0x44C4,0x7D);  //Sensor_register
    imx664_write_reg(dev,0x44C6,0x78);  //Sensor_register
    imx664_write_reg(dev,0x44C8,0xB6);  //Sensor_register
    imx664_write_reg(dev,0x44C9,0x01);  //Sensor_register
    imx664_write_reg(dev,0x44CA,0xB6);  //Sensor_register
    imx664_write_reg(dev,0x44CB,0x01);  //Sensor_register
    imx664_write_reg(dev,0x44CC,0xB1);  //Sensor_register
    imx664_write_reg(dev,0x44CD,0x01);  //Sensor_register
    imx664_write_reg(dev,0x44CE,0xB1);  //Sensor_register
    imx664_write_reg(dev,0x44CF,0x01);  //Sensor_register
    imx664_write_reg(dev,0x44D0,0xA7);  //Sensor_register
    imx664_write_reg(dev,0x44D1,0x01);  //Sensor_register
    imx664_write_reg(dev,0x44D2,0xA2);  //Sensor_register
    imx664_write_reg(dev,0x44D3,0x01);  //Sensor_register
    imx664_write_reg(dev,0x44D4,0xA2);  //Sensor_register
    imx664_write_reg(dev,0x44D5,0x01);  //Sensor_register
    imx664_write_reg(dev,0x44D6,0x93);  //Sensor_register
    imx664_write_reg(dev,0x44D7,0x01);  //Sensor_register
    imx664_write_reg(dev,0x44E8,0xB6);  //Sensor_register
    imx664_write_reg(dev,0x44E9,0x01);  //Sensor_register
    imx664_write_reg(dev,0x44EA,0xB6);  //Sensor_register
    imx664_write_reg(dev,0x44EB,0x01);  //Sensor_register
    imx664_write_reg(dev,0x44EC,0xB1);  //Sensor_register
    imx664_write_reg(dev,0x44ED,0x01);  //Sensor_register
    imx664_write_reg(dev,0x44EE,0xB1);  //Sensor_register
    imx664_write_reg(dev,0x44EF,0x01);  //Sensor_register
    imx664_write_reg(dev,0x44F0,0xA7);  //Sensor_register
    imx664_write_reg(dev,0x44F1,0x01);  //Sensor_register
    imx664_write_reg(dev,0x44F2,0xA2);  //Sensor_register
    imx664_write_reg(dev,0x44F3,0x01);  //Sensor_register
    imx664_write_reg(dev,0x44F4,0xA2);  //Sensor_register
    imx664_write_reg(dev,0x44F5,0x01);  //Sensor_register
    imx664_write_reg(dev,0x44F6,0x93);  //Sensor_register
    imx664_write_reg(dev,0x44F7,0x01);  //Sensor_register
    imx664_write_reg(dev,0x4534,0x22);  //Sensor_register
    imx664_write_reg(dev,0x4538,0x22);  //Sensor_register
    imx664_write_reg(dev,0x4539,0x22);  //Sensor_register
    imx664_write_reg(dev,0x453A,0x22);  //Sensor_register
    imx664_write_reg(dev,0x453B,0x22);  //Sensor_register
    imx664_write_reg(dev,0x453C,0x22);  //Sensor_register
    imx664_write_reg(dev,0x453D,0x22);  //Sensor_register
    imx664_write_reg(dev,0x453E,0x22);  //Sensor_register
    imx664_write_reg(dev,0x453F,0x22);  //Sensor_register
    imx664_write_reg(dev,0x4540,0x22);  //Sensor_register
    imx664_write_reg(dev,0x4544,0x22);  //Sensor_register
    imx664_write_reg(dev,0x4545,0x22);  //Sensor_register
    imx664_write_reg(dev,0x4546,0x22);  //Sensor_register
    imx664_write_reg(dev,0x4547,0x22);  //Sensor_register
    imx664_write_reg(dev,0x4548,0x22);  //Sensor_register
    imx664_write_reg(dev,0x4549,0x22);  //Sensor_register
    imx664_write_reg(dev,0x454A,0x22);  //Sensor_register
    imx664_write_reg(dev,0x454B,0x22);  //Sensor_register
    imx664_write_reg(dev,0x454C,0x22);  //Sensor_register
    imx664_write_reg(dev,0x4550,0x22);  //Sensor_register
    imx664_write_reg(dev,0x4551,0x22);  //Sensor_register
    imx664_write_reg(dev,0x4552,0x22);  //Sensor_register
    imx664_write_reg(dev,0x4553,0x22);  //Sensor_register
    imx664_write_reg(dev,0x4554,0x22);  //Sensor_register
    imx664_write_reg(dev,0x4555,0x22);  //Sensor_register
    imx664_write_reg(dev,0x4556,0x22);  //Sensor_register
    imx664_write_reg(dev,0x4557,0x22);  //Sensor_register
    imx664_write_reg(dev,0x4558,0x22);  //Sensor_register
    imx664_write_reg(dev,0x455C,0x22);  //Sensor_register
    imx664_write_reg(dev,0x455D,0x22);  //Sensor_register
    imx664_write_reg(dev,0x455E,0x22);  //Sensor_register
    imx664_write_reg(dev,0x455F,0x22);  //Sensor_register
    imx664_write_reg(dev,0x4560,0x22);  //Sensor_register
    imx664_write_reg(dev,0x4561,0x22);  //Sensor_register
    imx664_write_reg(dev,0x4562,0x22);  //Sensor_register
    imx664_write_reg(dev,0x4563,0x22);  //Sensor_register
    imx664_write_reg(dev,0x4564,0x22);  //Sensor_register
    imx664_write_reg(dev,0x4E30,0x01);  //Sensor_register
    imx664_write_reg(dev,0x4E31,0x00);  //Sensor_register
    imx664_write_reg(dev,0x4E32,0x03);  //Sensor_register
    imx664_write_reg(dev,0x4E33,0x02);  //Sensor_register

    imx664_write_reg(dev, 0x3000, 0x00);  // standby
    imx664_delay_ms(20); // 20ms
    imx664_write_reg(dev, 0x3002, 0x00);  // master mode start

    SENSOR_PRINT("=================================================================================\n");
    SENSOR_PRINT("============== imx664 sensor 1280x720 10bit linear init success!  ================\n");
    SENSOR_PRINT("=================================================================================\n");

    return XMEDIA_SUCCESS;
}


xmedia_s32 imx664_init_image(xmedia_u32 dev, xmedia_u8 image_mode)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    switch(image_mode) {
        case IMX664_4M_10BIT_LINEAR_MODE:
            ret = imx664_4lane_linear_2688x1520_init(dev);
            break;

        case IMX664_1M_10BIT_LINEAR_MODE:
            ret = imx664_4lane_linear_1280x720_init(dev);
            break;

        default:
            SENSOR_TRACE(MODULE_DBG_ERR, "Not support, please check image param!\n");
            return XMEDIA_ERRCODE_NOT_SUPPORT;
    }

    return ret;
}

xmedia_s32 imx664_set_slave_addr(xmedia_u32 dev, xmedia_u32 slave_addr)
{
    xmedia_s32  ret;

    if (g_imx664_i2c_fd[dev] < 0) {
        SENSOR_PRINT("Sensor dev [%d], i2c not open. please init i2c at first.\n", dev);
        return XMEDIA_ERRCODE_NOT_INIT;
    }

    ret = i2c_set_slave_addr(g_imx664_i2c_fd[dev], slave_addr);
    if (ret < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "I2C_SLAVE_FORCE error!\n");
        i2c_close(g_imx664_i2c_fd[dev]);
        g_imx664_i2c_fd[dev] = SENSOR_I2C_INVALID;
        return XMEDIA_FAILURE;
    }

    g_imx664_i2c_addr[dev] = slave_addr;
    SENSOR_PRINT("Sensor dev [%d] set slave addr 0x%x success.\n", dev, slave_addr);

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx664_i2c_init(xmedia_u32 dev, xmedia_s8 i2c_dev, xmedia_u32 i2c_addr)
{
    xmedia_s32 ret;

    if (g_imx664_i2c_fd[dev] >= 0) {
        SENSOR_PRINT("====== Sensor dev [%d], i2c already init !=======\n", dev);
        return XMEDIA_SUCCESS;
    }

    if (i2c_dev == SENSOR_I2C_INVALID) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Sensor i2c dev invalid! Please set i2c dev at first!\n");
        return XMEDIA_ERRCODE_NOT_CONFIG;
    }

    g_imx664_i2c_fd[dev] = i2c_open(i2c_dev);
    if (g_imx664_i2c_fd[dev] < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "Open /dev/i2c_drv-%u error!\n", i2c_dev);
        return XMEDIA_ERRCODE_OPEN_FAILED;
    }

    ret = imx664_set_slave_addr(dev, i2c_addr);
    SENSOR_CHECK_RET_RETURN(ret);

    SENSOR_PRINT("====== i2c[%d] init success!=======\n", i2c_dev);
    return XMEDIA_SUCCESS;
}

xmedia_s32 imx664_i2c_exit(xmedia_u32 dev)
{
    xmedia_s32 ret;

    ret = i2c_close(g_imx664_i2c_fd[dev]);
    if(ret < 0 ) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d] close i2c failed!\n", dev);
        return ret;
    }

    g_imx664_i2c_fd[dev] = SENSOR_I2C_INVALID;

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx664_read_reg(xmedia_u32 dev, xmedia_u32 addr,xmedia_u32 *data)
{
    xmedia_s32 ret;
    xmedia_u8  buf[IMX664_DATA_BYTE];

    if (g_imx664_i2c_fd[dev] < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d]'s i2c is not init!\n", dev);
        return XMEDIA_ERRCODE_NOT_INIT;
    }

    ret = i2c_read(g_imx664_i2c_fd[dev], g_imx664_i2c_addr[dev], addr, IMX664_ADDR_BYTE, buf, IMX664_DATA_BYTE);
    if (ret < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d] read i2c addr [0x%X] failed!\n", dev, addr);
        return ret;
    }

    *data = buf[0]; //IMX664_DATA_BYTE == 1

    return XMEDIA_SUCCESS;
}


xmedia_s32 imx664_write_reg(xmedia_u32 dev, xmedia_u32 addr, xmedia_u32 data)
{
    xmedia_u32 idx = 0;
    xmedia_s32 ret;
    xmedia_u8  buf[8];

    if (g_imx664_i2c_fd[dev] < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "sensor dev[%d]'s i2c is not init!\n", dev);
        return XMEDIA_ERRCODE_NOT_INIT;
    }

    buf[idx] = (addr >> 8) & 0xff;  //IMX664_ADDR_BYTE == 2
    idx++;
    buf[idx] = addr & 0xff;
    idx++;
    buf[idx] = data & 0xff;        //IMX664_DATA_BYTE == 1

    ret = i2c_write(g_imx664_i2c_fd[dev], g_imx664_i2c_addr[dev], buf, IMX664_ADDR_BYTE + IMX664_DATA_BYTE);
    if (ret < 0) {
        SENSOR_TRACE(MODULE_DBG_ERR, "I2C_WRITE error!\n");
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 imx664_set_mirror_flip(xmedia_u32 dev, xmedia_bool mirror_en, xmedia_bool flip_en)
{
    xmedia_s32 ret;
    xmedia_u32 mirror_type;
    xmedia_u32 flip_type;

    imx664_read_reg(dev, IMX664_REG_ADDR_MIRROR, &mirror_type);
    imx664_read_reg(dev, IMX664_REG_ADDR_FLIP, &flip_type);

    if (mirror_en) {
        mirror_type |= 0x01;
    } else {
        mirror_type &= 0xfe;
    }

    if (flip_en) {
        flip_type |= 0x01;
    } else {
        flip_type &= 0xfe;
    }

    ret =  imx664_write_reg(dev, IMX664_REG_ADDR_MIRROR, mirror_type);
    ret |= imx664_write_reg(dev, IMX664_REG_ADDR_FLIP, flip_type);

    if (ret != XMEDIA_SUCCESS) {
            SENSOR_TRACE(MODULE_DBG_ERR, "imx664_write_reg failed\n");
    }

    return XMEDIA_SUCCESS;
}

