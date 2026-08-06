/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#include "ser_ctr.h"

STAGE1_CONST_GLOBAL const unsigned int ser_data_rate_cfg[][2]={
    {0x16,0x1},
    {0x10,0x1},
    {0xd,0x1},
    {0x9,0x1},
    {0x5,0x2},
    {0x3,0x3},
    {0x0,0x5},
    {0x0,0x9},
    {0x0,0xb},
};

STAGE1_GLOBAL static ser_container g_serdes_ctr[SERDES_CTR_MAX_NUM] ={SERDES_NULL};

STAGE1_FUNC static int ser_open_i2c(unsigned int dev)
{
    if (g_serdes_ctr[dev].fd < 0) {
        g_serdes_ctr[dev].fd = i2c_open(dev);
        if (g_serdes_ctr[dev].fd < 0) {
            printf("Open %s error!\n");
            return SERDES_FAILED;
        }
    }
    return SERDES_SUCCESS;
}
STAGE1_FUNC static int ser_close_i2c(unsigned int dev)
{
    if (g_serdes_ctr[dev].fd >= 0) {
        i2c_close(g_serdes_ctr[dev].fd);
        g_serdes_ctr[dev].fd = SERDES_I2C_INVALID;
    }

    return SERDES_SUCCESS;
}
STAGE1_FUNC static int serdes_reg_read(unsigned int dev,unsigned int i2c_addr,unsigned int reg_addr,unsigned int *data)
{
    int ret = SERDES_SUCCESS;
    unsigned char buf[4];

    memset(buf, 0x0, 4);
    if(g_serdes_ctr[dev].fd<0){
        printf("dev:%d don't init,please init first!",dev);
        return SERDES_FAILED;
    }

    ret = i2c_read(g_serdes_ctr[dev].fd, i2c_addr, reg_addr, SERDES_ADDR_BYTE, buf, SERDES_DATA_BYTE);
    if (ret < 0) {
        printf("dev:%d read i2c addr:0x%x failed!\n", dev, reg_addr);
        return ret;
    }

    if (SERDES_DATA_BYTE == 2) {
            *data = buf[1] | (buf[0] << 8);
    } else
            *data  = buf[0];

    return SERDES_SUCCESS;
}
STAGE1_FUNC static int serdes_reg_write(unsigned int dev,unsigned int i2c_addr,unsigned int reg_addr,unsigned int data_write)
{
    int ret = SERDES_SUCCESS;
    int index = 0;
    unsigned char buf[8];

    if(g_serdes_ctr[dev].fd<0){
        printf("dev:%d don't init,please init first!",dev);
        return SERDES_FAILED;
    }

    if (SERDES_ADDR_BYTE == 2) {
        buf[index] = (reg_addr >> 8) & 0xff;
        index++;
        buf[index] = reg_addr & 0xff;
        index++;
    } else {
        buf[index] = reg_addr & 0xff;
        index++;
    }
    if (SERDES_DATA_BYTE == 2) {
        buf[index] = (data_write >> 8) & 0xff;
        index++;
        buf[index] = data_write & 0xff;
        index++;
    } else {
        buf[index] = data_write & 0xff;
        index++;
    }

    ret = i2c_write(g_serdes_ctr[dev].fd, i2c_addr, buf, SERDES_ADDR_BYTE + SERDES_DATA_BYTE);
    if (ret < 0) {
        printf("i2c write error:dev:0x%x dev_addr: 0x%x, reg_addr: 0x%x, data: 0x%x\n", dev,i2c_addr, reg_addr, data_write);
        ret = SERDES_FAILED;
        return ret;
    }

    return SERDES_SUCCESS;
}

STAGE1_FUNC static int ser_mipi_param_set(unsigned int dev, serdatarate_cfg datarate,int data_lane_num){
    int ret = SERDES_SUCCESS;
    int val[2];
    int i=0 ;
    int data_lane;

    switch(data_lane_num){
        case 4:
            data_lane = SER_MIPI_DATA_LANE_FOUR;
            break;
        case 3:
            data_lane = SER_MIPI_DATA_LANE_THREE;
            break;
        case 2:
            data_lane = SER_MIPI_DATA_LANE_TWO;
            break;
        case 1:
            data_lane = SER_MIPI_DATA_LANE_ONE;
            break;
        default:
            data_lane = SER_MIPI_DATA_LANE_FOUR;
            break;
    }
    switch(datarate){
        case SER_DATA_RATE_2500:
            for(i=0;i<2;i++)
            {
                val[i] = ser_data_rate_cfg[0][i];
            }
            break;
        case SER_DATA_RATE_1800:
            for(i=0;i<2;i++)
            {
                val[i] = ser_data_rate_cfg[1][i];
            }
            break;
        case SER_DATA_RATE_1500:
            for(i=0;i<2;i++)
            {
                val[i] = ser_data_rate_cfg[2][i];
            }
            break;
        case SER_DATA_RATE_1000:
            for(i=0;i<2;i++)
            {
                val[i] = ser_data_rate_cfg[3][i];
            }
            break;
        case SER_DATA_RATE_600:
            for(i=0;i<2;i++)
            {
                val[i] = ser_data_rate_cfg[4][i];
            }
            break;
        case SER_DATA_RATE_400:
            for(i=0;i<2;i++)
            {
                val[i] = ser_data_rate_cfg[5][i];
            }
            break;
        case SER_DATA_RATE_200:
            for(i=0;i<2;i++)
            {
                val[i] = ser_data_rate_cfg[6][i];
            }
            break;
        case SER_DATA_RATE_100:
            for(i=0;i<2;i++)
            {
                val[i] = ser_data_rate_cfg[7][i];
            }
            break;
        case SER_DATA_RATE_80:
            for(i=0;i<2;i++)
            {
                val[i] = ser_data_rate_cfg[8][i];
            }
            break;
        default:
            printf("datarate don't support\n");
            return SERDES_FAILED;
    }
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,SER_MIPI_DATARATE_CTR1_ADDR,SER_MIPI_RESET);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,SER_MIPI_DATARATE_CTR1_ADDR,SER_MIPI_UNRESET);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,SER_MIPI_DATARATE_CTR0_ADDR,data_lane);
    //关闭自适应
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0xC108, 0x16);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0x8108, 0x16);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0x8100, 0x00);

    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0x8a0c, 0x00);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0x920c, 0x00);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0x9a0c, 0x00);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0xca0c, 0x00);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0xd20c, 0x00);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0xda0c, 0x00);
    //LDO
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0x8A04, 0x5D);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0x8A05, 0x01);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0x9204, 0x5D);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0x9205, 0x01);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0x9a04, 0x5D);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0x9a05, 0x01);
    //LDO
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0xCA04, 0x5D);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0xCA05, 0x01);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0xD204, 0x5D);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0xD205, 0x01);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0xDa04, 0x5D);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0xDa05, 0x01);
    //EQ
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0x8804, 0x7E);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0x9004, 0x7E);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0x9804, 0x7E);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0xc804, 0x7E);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0xd004, 0x7E);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr, 0xd804, 0x7E);

    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,SER_MIPI_DATARATE_CTR2_ADDR,SER_MIPI_DATARATE_CTR2_DEFAULT_VALUE);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,SER_MIPI_DATARATE_CTR3_ADDR,SER_MIPI_UNRESET);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,SER_MIPI_DATARATE_CTR3_ADDR,SER_MIPI_RESET);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,SER_MIPI_DATARATE_CTR3_ADDR,SER_MIPI_UNRESET);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,SER_MIPI_DATARATE_PYH0_CTR0_ADDR,SER_MIPI_DATARATE_PYH0_CTR0_DEFAULT_VALUE);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,SER_MIPI_DATARATE_PYH0_CTR1_ADDR,SER_MIPI_DATARATE_PYH0_CTR1_DEFAULT_VALUE);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,SER_MIPI_DATARATE_PYH0_CTR2_ADDR,val[0]);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,SER_MIPI_DATARATE_PYH0_CTR3_ADDR,val[1]);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,SER_MIPI_DATARATE_PYH1_CTR0_ADDR,SER_MIPI_DATARATE_PYH1_CTR0_DEFAULT_VALUE);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,SER_MIPI_DATARATE_PYH1_CTR1_ADDR,SER_MIPI_DATARATE_PYH1_CTR1_DEFAULT_VALUE);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,SER_MIPI_DATARATE_PYH1_CTR2_ADDR,val[0]);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,SER_MIPI_DATARATE_PYH1_CTR3_ADDR,val[1]);
    return ret;
}
STAGE1_FUNC int ser_param_set(ser_container *ser_param)
{
    int ret = SERDES_SUCCESS;
    int val = 0;
    unsigned int data = 0;
    unsigned int dev =ser_param->i2c_dev;
    ret |= serdes_reg_read(dev,g_serdes_ctr[dev].i2c_addr,SERDES_STATUS_ADDR,&data);
    switch(ser_param->clk_cfg)
    {
    case CLK_12M:
        val = 0x0;
        break;
    case CLK_18M:
        val = 0x1;
        break;
    case CLK_20M:
        val = 0x2;
        break;
    case CLK_24M:
        val = 0x3;
        break;
    case CLK_25M:
        val = 0x4;
        break;
    case CLK_27M:
        val = 0x5;
        break;
    case CLK_36M:
        val = 0x6;
        break;
    case CLK_37M:
        val = 0x7;
        break;
    case CLK_50M:
        val = 0x8;
        break;
    case CLK_54M:
        val = 0x9;
        break;
    case CLK_72M:
        val = 0xa;
        break;
    case CLK_74M:
        val = 0xb;
        break;
    default:
        printf("sensor clk don't support\n");
        return SERDES_FAILED;
    }

    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,IO_MUX10_CTRL0_ADDR,IO_MUX10_CTRL0_DEFAULT_VAL);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,CLK_OUT_SEL_ADDR,val);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,CLK_RESET_CTL3_ADDR,SENSOR_CLK_OUT_EN);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,SER_LINK_SEL_GER_ADDR,SER_LINK_SEL_GER_DEFAULT_VALUE);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,SER_SCL_HIGH_TIME_ADDR,SER_SCL_HIGH_TIME_DEFAULT_VALUE);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,SER_SCL_LOW_TIME_ADDR,SER_SCL_LOW_TIME_DEFAULT_VALUE);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,SER_RX_PORT_CTL_ADDR,SER_RX_PORT_CTL_DEFAULT_VALUE);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,SER_LINK_I2C_CONFIG_ADDR,SER_LINK_I2C_CONFIG_DEFAULT_VALUE);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,SENSOR_RESET_GPIO_SRC_ADDR,GPIO_SRC_DEVICE_STATUS);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,SENSOR_RESET_GPIO_OUT_VALUE_ADDR,GPIO_OUT_VALUE_LOW);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,SENSOR_RESET_GPIO_ADDR,GPIO_OUT_MODE);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,SENSOR_RESET_GPIO_OUT_VALUE_ADDR,GPIO_OUT_VALUE_HIGH);
    ret |= ser_mipi_param_set(dev,ser_param->datarate,ser_param->data_num);
    ret |= serdes_reg_write(dev,g_serdes_ctr[dev].i2c_addr,SER_AGGT_ADDR,SER_AGGT_ENABLE);

    return ret;
}

STAGE1_FUNC int ser_init(ser_container *ser_param)
{
    int ret = SERDES_SUCCESS;
    ser_container *ser = SERDES_NULL;

    if(NULL == ser_param)
    {
        printf("ser_param is NULL\n");
        return SERDES_FAILED;
    }

    if(ser_param->i2c_dev >= SERDES_CTR_MAX_NUM)
    {
       printf("param ill dev num >= max_num] failed\n");
        return SERDES_FAILED;
    }
    ser = &g_serdes_ctr[ser_param->i2c_dev];
    memcpy(ser,ser_param,sizeof(ser_container));
    ser->fd = SERDES_I2C_INVALID;
    ser->i2c_addr = ser_param->i2c_addr;

    if(ser_open_i2c(ser->i2c_dev)!=0){
        printf("init failed");
        return SERDES_FAILED;
    }
    return ret;
}

STAGE1_FUNC void ser_deinit(ser_container *ser_param)
{
    ser_container *ser = SERDES_NULL;
    if(NULL == ser_param)
    {
       printf("ser_param is NULL\n");
       return ;
    }

    if(ser_param->i2c_dev >= SERDES_CTR_MAX_NUM)
    {
       printf("param ill dev num >= max_num] failed\n");
       return ;
    }

    ser = &g_serdes_ctr[ser_param->i2c_dev];

    if(ser != SERDES_NULL)
    {
        ser_close_i2c(ser_param->i2c_dev);
        ser->fd = SERDES_I2C_INVALID;
    }
}
