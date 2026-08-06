/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#include "ser_ctr.h"

const unsigned int ser_data_rate_cfg[][2]={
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

static ser_container g_serdes_ctr = {SERDES_NULL};
static int g_fd[MAX_MASTER_I2C_NUM] = {SERDES_I2C_INVALID};
static unsigned int g_i2c_burst_mode = 0;


static int ser_open_i2c(unsigned int dev)
{
    if(g_fd[dev] < 0)
    {
       g_fd[dev] = OpenI2C(dev);
       if(g_fd[dev]<0)
       {
           return SERDES_FAILED;
       }
    }
    return SERDES_SUCCESS;
}

static int ser_close_i2c(unsigned int dev)
{
    return  CloseI2C(g_fd[dev]);
}

static int ser_reg_read(int fd,unsigned int i2c_addr,unsigned int reg_addr)
{
    return ReadI2C(fd,i2c_addr,reg_addr,g_i2c_burst_mode);
}

static int ser_reg_write(int fd,unsigned int i2c_addr,unsigned int reg_addr,unsigned int data_write)
{

    return WriteI2C(fd,i2c_addr,reg_addr,data_write,g_i2c_burst_mode);
}

static int ser_mipi_param_set(unsigned int dev, serdatarate_cfg datarate,int data_lane_num){
    int ret = SERDES_SUCCESS;
    int val[2];
    int i=0, ser_data_rate_num =0;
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
            ser_data_rate_num = 0;
            break;
        case SER_DATA_RATE_1800:
            ser_data_rate_num = 1;
            break;
        case SER_DATA_RATE_1500:
            ser_data_rate_num = 2;
            break;
        case SER_DATA_RATE_1000:
            ser_data_rate_num = 3;
            break;
        case SER_DATA_RATE_600:
            ser_data_rate_num = 4;
            break;
        case SER_DATA_RATE_400:
            ser_data_rate_num = 5;
            break;
        case SER_DATA_RATE_200:
            ser_data_rate_num = 6;
            break;
        case SER_DATA_RATE_100:
            ser_data_rate_num = 7;
            break;
        case SER_DATA_RATE_80:
            for(i=0;i<2;i++)
            ser_data_rate_num = 8;
            break;
        default:
            printf("datarate don't support\n");
            return SERDES_FAILED;
    }
        for(i=0;i<2;i++)
    {
        val[i] = ser_data_rate_cfg[ser_data_rate_num][i];
    }

    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,SER_MIPI_DATARATE_CTR1_ADDR,SER_MIPI_RESET);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,SER_MIPI_DATARATE_CTR1_ADDR,SER_MIPI_UNRESET);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,SER_MIPI_DATARATE_CTR0_ADDR,data_lane);
    //关闭自适应
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0xC108, 0x16);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0x8108, 0x16);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0x8100, 0x00);

    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0x8a0c, 0x00);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0x920c, 0x00);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0x9a0c, 0x00);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0xca0c, 0x00);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0xd20c, 0x00);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0xda0c, 0x00);
    //LDO
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0x8A04, 0x5D);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0x8A05, 0x01);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0x9204, 0x5D);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0x9205, 0x01);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0x9a04, 0x5D);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0x9a05, 0x01);
    //LDO
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0xCA04, 0x5D);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0xCA05, 0x01);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0xD204, 0x5D);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0xD205, 0x01);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0xDa04, 0x5D);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0xDa05, 0x01);
    //EQ
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0x8804, 0x7E);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0x9004, 0x7E);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0x9804, 0x7E);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0xc804, 0x7E);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0xd004, 0x7E);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr, 0xd804, 0x7E);

    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,SER_MIPI_DATARATE_CTR2_ADDR,SER_MIPI_DATARATE_CTR2_DEFAULT_VALUE);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,SER_MIPI_DATARATE_CTR3_ADDR,SER_MIPI_UNRESET);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,SER_MIPI_DATARATE_CTR3_ADDR,SER_MIPI_RESET);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,SER_MIPI_DATARATE_CTR3_ADDR,SER_MIPI_UNRESET);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,SER_MIPI_DATARATE_PYH0_CTR0_ADDR,SER_MIPI_DATARATE_PYH0_CTR0_DEFAULT_VALUE);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,SER_MIPI_DATARATE_PYH0_CTR1_ADDR,SER_MIPI_DATARATE_PYH0_CTR1_DEFAULT_VALUE);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,SER_MIPI_DATARATE_PYH0_CTR2_ADDR,val[0]);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,SER_MIPI_DATARATE_PYH0_CTR3_ADDR,val[1]);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,SER_MIPI_DATARATE_PYH1_CTR0_ADDR,SER_MIPI_DATARATE_PYH1_CTR0_DEFAULT_VALUE);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,SER_MIPI_DATARATE_PYH1_CTR1_ADDR,SER_MIPI_DATARATE_PYH1_CTR1_DEFAULT_VALUE);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,SER_MIPI_DATARATE_PYH1_CTR2_ADDR,val[0]);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,SER_MIPI_DATARATE_PYH1_CTR3_ADDR,val[1]);
    return ret;
}
int ser_param_set(ser_container *ser_param)
{
    int ret = SERDES_SUCCESS;
    int val = 0;
    unsigned int data = 0;
    unsigned int dev =g_fd[g_serdes_ctr.i2c_dev];
    data = ser_reg_read(dev,g_serdes_ctr.i2c_addr,SERDES_STATUS_ADDR);
    if(((data>>4)&0x0f)!=0xd)
    {
        return SERDES_FAILED;
    }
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

    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,IO_MUX10_CTRL0_ADDR,IO_MUX10_CTRL0_DEFAULT_VAL);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,CLK_OUT_SEL_ADDR,val);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,CLK_RESET_CTL3_ADDR,SENSOR_CLK_OUT_EN);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,SER_LINK_SEL_GER_ADDR,SER_LINK_SEL_GER_DEFAULT_VALUE);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,SER_SCL_HIGH_TIME_ADDR,SER_SCL_HIGH_TIME_DEFAULT_VALUE);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,SER_SCL_LOW_TIME_ADDR,SER_SCL_LOW_TIME_DEFAULT_VALUE);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,SER_RX_PORT_CTL_ADDR,SER_RX_PORT_CTL_DEFAULT_VALUE);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,SER_LINK_I2C_CONFIG_ADDR,SER_LINK_I2C_CONFIG_DEFAULT_VALUE);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,SENSOR_RESET_GPIO_SRC_ADDR,GPIO_SRC_DEVICE_STATUS);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,SENSOR_RESET_GPIO_OUT_VALUE_ADDR,GPIO_OUT_VALUE_LOW);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,SENSOR_RESET_GPIO_ADDR,GPIO_OUT_MODE);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,SENSOR_RESET_GPIO_OUT_VALUE_ADDR,GPIO_OUT_VALUE_HIGH);
    ret |= ser_mipi_param_set(dev,ser_param->datarate,ser_param->data_num);
    ret |= ser_reg_write(dev,g_serdes_ctr.i2c_addr,SER_AGGT_ADDR,SER_AGGT_ENABLE);
    return ret;
}

int ser_init(ser_container *ser_param)
{
    int ret = SERDES_SUCCESS;
    ser_container *ser = SERDES_NULL;

    memset(g_fd,SERDES_I2C_INVALID,sizeof(g_fd));
    if(NULL == ser_param)
    {
        perror("ser_param is NULL\n");
        return SERDES_FAILED;
    }

    ser = &g_serdes_ctr;
    memcpy(ser,ser_param,sizeof(ser_container));

    if(ser_open_i2c(ser->i2c_dev)!=SERDES_SUCCESS){
        perror("init failed\n");
        return SERDES_FAILED;
    }
    return ret;
}

void ser_deinit(ser_container *ser_param)
{
    if (NULL == ser_param) {
       perror("ser_param is NULL\n");
       return ;
    }

    ser_close_i2c(ser_param->i2c_dev);
    g_fd[ser_param->i2c_dev] = SERDES_I2C_INVALID;
    memset(&g_serdes_ctr,0,sizeof(g_serdes_ctr));

    return;
}
