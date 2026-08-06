/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#include "des_ctr.h"
static const unsigned int data_rate_cfg[][19]={
    {0x1a,0x0f,0x14,0x17,0x01,0x10,0x17,0x06,0x0f,0x13,0x13,0x0a,0x00,0x00,0x40,0x06,0,0,0},//2500
    {0x15,0x09,0x0f,0x11,0x01,0x0b,0x12,0x06,0x0b,0x13,0x0e,0x2b,0x00,0x00,0x80,0x04,0,0,0},//1800
    {0x12,0x07,0x0d,0x0e,0x01,0x08,0x10,0x06,0x09,0x13,0x0c,0x24,0x00,0x00,0xc0,0x03,0,0,0},//1500
    {0x0e,0x04,0x09,0x09,0x01,0x04,0x0c,0x06,0x06,0x13,0x08,0x18,0x00,0x05,0x0a,0x04,0,0,0},//1000
    {0x0c,0x00,0x06,0x05,0x01,0x01,0x09,0x06,0x03,0x13,0x05,0x0e,0x00,0x05,0x03,0x06,0,0,0},//600
    {0x0a,0x0f,0x04,0x03,0x01,0x10,0x08,0x06,0x0f,0x13,0x03,0x09,0x01,0x05,0x03,0x04,0,0,0},//400
    {0x08,0x0f,0x03,0x02,0x01,0x10,0x08,0x06,0x0f,0x09,0x02,0x04,0x01,0x05,0x04,0x04,0,0,0},//200
    {0x08,0x0f,0x02,0x01,0x02,0x10,0x08,0x06,0x0f,0x04,0x01,0x02,0x01,0x05,0x05,0x04,0,0,0},//100
    {0x08,0x0f,0x02,0x00,0x02,0x10,0x08,0x06,0x0f,0x03,0x01,0x01,0x01,0x05,0x05,0x23,0,0,0},//80
};
static const uint32_t pmem_value []={
    0x00001117,0xe0010113,0x00010433,0x316000ef,0x800007b7,0x1487a703,0x55134795,0x891d0047,0x40a78533,
    0x00151793,0x078a97aa,0x07868f89,0x00777513,0x551397aa,0x891d0087,0x551397aa,0x891d0107,0x8082953e,
    0x80000737,0x14472883,0x95b34785,0xd89300b7,0xf8930088,0x8f130038,0x8e93fff5,0x85b30018,0x9eb340b7,
    0x179301d7,0xe793008f,0xc11c00b7,0x8e2e887a,0x430587ae,0x46814701,0x06334f85,0x062240f0,0x00b66613,
    0x4110c110,0x8a058211,0x04661d63,0x536396be,0x8e3e00fe,0x0107d363,0x0705883e,0x406f8333,0x00ff4463,
    0x04b7d563,0x7701411c,0x8ff9177d,0x00020737,0xc11c8fd9,0x0737411c,0x9bf98000,0x535cc11c,0x0027e793,
    0x411cd35c,0x0207e793,0x8082c11c,0xfa07c1e3,0x00879613,0x00d66613,0x1463b745,0x078501f3,0x17fdbf65,
    0x13e3bf55,0x9c63ffd7,0xd7930008,0xd4634016,0x07b30006,0x674140f0,0x073107a2,0x87b3a03d,0x85b341c6,
    0x06934107,0xd663ffe7,0x07b30205,0x460140f8,0xdd634701,0x478500c7,0xdce38f99,0x177dfc07,0x072267c1,
    0x8fd907a9,0xbf41c11c,0x96360705,0x8736b7cd,0x883a4601,0x973687b2,0xdce30605,0xbf45ff05,0xfd7d157d,
    0x47858082,0x00d796b3,0x16fd4118,0x00c697b3,0xfff7c793,0x8ff98eed,0x00c696b3,0xc1148edd,0x47018082,
    0x5d634781,0x17fd06e5,0x00179713,0x4595973e,0x8d9d070a,0x07868f99,0x4781953e,0x00179713,0x5063973e,
    0x881306e5,0x0693fff7,0x47010015,0x00171793,0xd86397ba,0x069304f6,0x0509fff7,0x17934601,0x97b20016,
    0x04f55163,0x00c59793,0x00459713,0x07938f5d,0x07c2fff6,0x05d28fd9,0x97138fcd,0xe7b30086,0x8fd90107,
    0x03000737,0x07378fd9,0x24238000,0x808214f7,0x07590785,0x0785b749,0x0705bf61,0x0605b765,0x7139bf5d,
    0xda26dc22,0xde06ca66,0xd64ed84a,0xd256d452,0xce5ed05a,0xc86acc62,0x84aac66e,0x842a3be1,0x02b00c93,
    0x0493c489,0x0c93f7d0,0x0ab70830,0x4d818000,0x4d014a01,0x8c134981,0x4b85018a,0x144aa783,0x0017e793,
    0x14faa223,0x144aa783,0xffed8b85,0x144aa783,0x0017db13,0x0047f693,0x001b7b13,0x5b63c695,0x04050794,
    0x008cd363,0x49018466,0x99634a05,0x9613037d,0x46a10039,0x856285a2,0x098535e9,0x4d819d22,0xa8294a01,
    0xc3a98ba1,0x0484d463,0x5363147d,0x84260094,0x057a0063,0x4d858952,0x9d634791,0x551302f9,0x3d75402d,
    0x50f24505,0x54d25462,0x59b25942,0x5a925a22,0x4bf25b02,0x4cd24c62,0x4db24d42,0x80826121,0x19e34901,
    0xbf69fd7a,0xbfe54905,0xbf614901,0x012b6933,0x00090c63,0x80000537,0x46a10561,0x00399613,0x3d9185a2,
    0xbf654509,0x35b58522,0x7119bf35,0xdca267b9,0x0437daa6,0xd6ce8000,0xd8cade86,0xd2d6d4d2,0xceded0da,
    0xcae6cce2,0xc6eec8ea,0x2b478793,0x16f42223,0x035757b7,0x75778793,0x14f42423,0x040107b7,0x20478793,
    0x14f42a23,0x12042e23,0x14042023,0x12042a23,0x12000793,0x14f42623,0x0e0e37b7,0x78578793,0x10f42223,
    0x27700793,0x14f42823,0x17c42783,0x0513777d,0x8ff93e80,0x0117e793,0x16f42e23,0x222333d1,0x401c0204,
    0x80000737,0xc01c9bf9,0x00442983,0xd9934004,0x80e50089,0xf7938885,0x94be0079,0x048e0489,0x10072683,
    0x10070793,0xdafd8a85,0x10072683,0x80000437,0x0026e693,0x10d72023,0x18072683,0x0016e693,0x18d72023,
    0x10072703,0x00476713,0x4398c398,0x07876713,0x2783c398,0x8b911804,0x2783dfed,0x9a131004,0xe7930024,
    0x20233807,0x290310f4,0x07b310c4,0x0786009a,0x00895913,0x7793c23e,0x7b130019,0x93630079,0x459d2e07,
    0x11040513,0x459d3131,0x11440513,0x459d3111,0x11840513,0x459d3ef5,0x11c40513,0x27033ed5,0x77f91644,
    0x00f78a93,0x015777b3,0x16f42223,0x0513459d,0x3ee91204,0x0513459d,0x3ec91244,0x16442783,0x05134599,
    0xf7b31284,0xe7930157,0x22232b07,0x3e6d16f4,0x10c42783,0x1afd7ae1,0x45126721,0x0157f7b3,0x26238fd9,
    0x397d10f4,0x0513459d,0x3e6912c4,0x0513459d,0x3e491304,0x10c42783,0x0157fab3,0x11542623,0x800006b7,
    0x1006a783,0x177d7741,0x67418ff9,0x94d28fd9,0x10f6a023,0x00295913,0x00249793,0x4913d63e,0x77930019,
    0xda3e002b,0x0069f993,0x00197793,0x37b3dc3e,0x44810130,0x07b7de3e,0x87930010,0xc426f007,0x0c93d83e,
    0x07b707f0,0xa6838000,0x8a8510c7,0xa583ced5,0x470910c7,0x898d8189,0x22e58163,0x8063470d,0x470528e5,
    0x4ae59563,0x1007a703,0x800006b7,0xa0239b3d,0xa70310e7,0x77131387,0xac23fbf7,0xa70312e7,0x67131347,
    0xaa230027,0xa70312e7,0x9b4116c7,0x00976713,0x16e7a623,0x16c6a783,0x0017f713,0x83c1ff65,0x47058b9d,
    0x22e78363,0x8b634711,0x471500e7,0x8763458d,0x471900e7,0x83634589,0x459100e7,0x800007b7,0x1007a703,
    0x01076713,0x10e7a023,0x1387a703,0x04076713,0x12e7ac23,0x1347a703,0xaa239b75,0xa70312e7,0x9b4116c7,
    0x16e7a623,0x80000537,0x460146a1,0x05130592,0x3e5110c5,0x80000437,0x47a24044,0x888d80b9,0xf29787e3,
    0x9e634785,0x27834af4,0x65051804,0xc8050513,0x0027e793,0x18f42023,0x18042703,0xff0107b7,0xfff78913,
    0x01277733,0x006607b7,0x20238f5d,0x36a918e4,0x18042783,0x00110737,0xf7b34512,0x8fd90127,0x18f42023,
    0x57e23e15,0x44078663,0x836357f2,0x27834407,0x07371444,0x177dfff9,0x22238ff9,0x298314f4,0x4c1c0044,
    0xf0000737,0xfff70913,0x0017e793,0x2783cc1c,0x27831444,0x450114c4,0x0127f7b3,0x14f42623,0x3a69365d,
    0x14c42703,0x100007b7,0x77338a2a,0x8f5d0127,0x14e42623,0x36714501,0x3abd892a,0x02991f63,0x0089d993,
    0x0049f993,0x02098963,0x014507b3,0x47158785,0x02f75363,0x14442703,0x01875513,0x00371693,0xcb63893d,
    0x953e3a06,0x08300793,0x00a7d463,0x08300513,0x04373c6d,0x468d8000,0x85ca4641,0x14440513,0x4c1c3469,
    0xcc1c9bf9,0x06634785,0x505c00f9,0x0207e793,0x07b7d05c,0x53d88000,0xfff7c693,0x00176713,0x4398d3d8,
    0x00176713,0x4398c398,0x8f5d8f75,0xb3f5c398,0x11042783,0x0087e793,0x10f42823,0x12442783,0x0207e793,
    0x12f42223,0x12c42783,0x0087e793,0x12f42623,0x13042783,0x0207e793,0x12f42823,0xa703bbb5,0x06371007,
    0x9b3d8000,0x10e7a023,0x1387a703,0xfbf77713,0x12e7ac23,0x1347a703,0x00276713,0x12e7aa23,0x16c7a703,
    0x67139b41,0xa62300b7,0x278316e7,0xf71316c6,0xff650017,0x8b9d83e1,0x8a634705,0x471100e7,0x00e78963,
    0x88634715,0x471900e7,0x4595bbcd,0x85b6bbd5,0x458dbbc5,0x57d2b3f5,0x20079b63,0xfff00537,0x06374701,
    0x43598000,0x0ff50513,0x13462583,0x0015f793,0x177de78d,0x07938836,0x83850017,0x07a25442,0x00175893,
    0x0117e7b3,0x8fe107a2,0x8fcd8de9,0x12f62a23,0xfc080ae3,0x0705a801,0x1ee37563,0xe793525c,0xd25c0047,
    0x800004b7,0x1404a783,0x14048413,0x80000d37,0x0087d713,0xc03a8b1d,0x07136705,0x8f7d8007,0x0737d43a,
    0xdb930800,0x8ff90187,0x40dcd03e,0xa7034088,0x83a11384,0x77138165,0xac23f007,0xa70312e4,0xa98315c4,
    0x8b9d1384,0xd9938905,0xf99300e9,0x86930039,0x49850029,0x99b30789,0x769300d9,0x83110037,0x8b0d97aa,
    0x00279613,0x17330705,0x068500e6,0x00d616b3,0xa703c83a,0xc63610c4,0x16fd76e1,0x00379513,0x07968f75,
    0x8f5566a1,0xa623953e,0x050610e4,0xa78330d1,0xfb931384,0x0c37007b,0xe7938000,0xac230027,0xa78312f4,
    0x44811404,0x07f7f713,0xf79383c1,0xca3a07f7,0x4ae2cc3e,0x4ad2e091,0x00449793,0x00449713,0x9793ce3e,
    0x8fd90034,0x0014c713,0xd23e8fd9,0x0b134a01,0x469d138d,0x4601e491,0x852285d6,0x469d388d,0x85d64641,
    0x30a58522,0x46955792,0x65b34609,0x855a00fa,0x453238a9,0x49018dd6,0x454230b1,0x278330a1,0xe793000b,
    0x20230017,0x278300fb,0x8b85000b,0x2783ffed,0x9713000b,0x43630017,0x98630e07,0x27830b9d,0xe793024c,
    0x22230087,0x478502fc,0x08f91d63,0x01bceb63,0x161347f2,0x469d001a,0x85ee963e,0x13cd0513,0x0a113009,
    0x10e347a1,0x2783f8fa,0xece913cd,0x0087d713,0x07f77713,0x07f7f793,0x470297ba,0x85b38385,0x572240e7,
    0x4702e701,0x00f705b3,0x4601469d,0xf0ef8522,0x4785fccf,0x04f49163,0x800007b7,0x1387a703,0x16fd76e1,
    0x08076713,0x12e7ac23,0x10c7a703,0xa6238f75,0x073710e7,0x27838000,0xe7931387,0x2c230807,0x278312f7,
    0xdee31387,0x4595fe07,0x4801b6e5,0x84cab3fd,0x4905b5cd,0x1763b73d,0x85b30209,0xd46301b9,0x059300bc,
    0x8dae07f0,0x469de499,0x85ee4601,0xf0ef8522,0x469df60f,0x85ee4641,0xf0ef8522,0xb701f54f,0xb7cd0d85,
    0xf20d81e3,0xf20915e3,0x033de263,0x413d8db3,0xe499469d,0x85ee4601,0xf0ef8522,0x469df30f,0x85ee4641,
    0xf0ef8522,0xb711f24f,0xb7cd4d81,0x0107d713,0x771383e1,0xf79307f7,0x97ba07f7,0x83855702,0x417785b3,
    0x85b3e319,0x469d00fb,0xb72d4641,0x40a78533,0xc4055ce3,0xb9894501,0x035057b7,0x80000737,0x05078793,
    0x14f72423,0x14472783,0xfff906b7,0x8ff516fd,0x8fd566c1,0x14f72223,0x98e3b989,0x2783c404,0x55321804,
    0x20239bf5,0xf0ef18f4,0xb935eaef,0,
};

#define GPIO_CTR_POC_NUM 1
static des_container g_serdes_ctr = {0};
static int g_fd[MAX_MASTER_I2C_NUM] = {SERDES_I2C_INVALID};
static unsigned int g_defult_i2c_unm = 0;
static unsigned int g_frame_num[4] = {0,0,0,0};
static unsigned int g_frame_num_last[4] = {0,0,0,0};
static int des_open_i2c(unsigned int dev)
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

static int des_close_i2c(unsigned int dev)
{
    return  CloseI2C(g_fd[dev]);
}

static int des_reg_read(int fd,unsigned int i2c_addr,unsigned int reg_addr)
{
    return ReadI2C(fd,i2c_addr,reg_addr,0);
}

static int des_reg_write_burst(int fd,unsigned int i2c_addr,unsigned int reg_addr,unsigned int data_write)
{

    return WriteI2C(fd,i2c_addr,reg_addr,data_write,1);
}

static int des_reg_write(int fd,unsigned int i2c_addr,unsigned int reg_addr,unsigned int data_write)
{

    return WriteI2C(fd,i2c_addr,reg_addr,data_write,0);
}

//link通路选择
static int des_i2c_link_set(des_i2c_ctr *i2c_param)
{
    int ret = SERDES_SUCCESS;
    int val = 0;
    unsigned int dev = g_fd[g_defult_i2c_unm];

    memcpy(&(g_serdes_ctr.i2c_cfg),i2c_param,sizeof(g_serdes_ctr.i2c_cfg));
    val = (LINK_READ_SEL(g_serdes_ctr.i2c_cfg. read_sel)|LINK0_ENABLE(g_serdes_ctr.i2c_cfg.link_enable[0])|
            LINK1_ENABLE(g_serdes_ctr.i2c_cfg.link_enable[1])|LINK2_ENABLE(g_serdes_ctr.i2c_cfg.link_enable[2])|LINK3_ENABLE(g_serdes_ctr.i2c_cfg.link_enable[3]));
    ret = des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,DES_LINK_SEL_GER_ADDR,val);
    return ret;
}

int des_soft_reset(des_i2c_ctr *i2c_param)
{
    int ret = SERDES_SUCCESS;
    unsigned int dev = g_fd[g_defult_i2c_unm];

    ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,SYS_RESET_ADDR,SYS_SOFT_RESET);
    usleep(3000);
    return ret;
}

int des_hard_reset(des_i2c_ctr *i2c_param)
{
    int ret = SERDES_SUCCESS;
    unsigned int dev = g_fd[g_defult_i2c_unm];

    ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0x2f,0x1);
    ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0x2e,0xf0);
    ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0x25,0x8);
    ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,SYS_RESET_ADDR,SYS_HARD_RESET);
    usleep(3000);
    return ret;
}

static int des_i2c_fun_set(unsigned int dev)
{
    int ret = SERDES_SUCCESS;
    ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,LOCAL_TIME_OUT_INT_EN_ADDR,0x01);
    ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,I2C_LINK_TIME_OUT_NUM,0xff);
    ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,I2C_MSGC_CRC_INT_EN_ADDR,0x01);
    ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,I2C_MSGC_CRC_INT_EN_ADDR,0x00);
    ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,I2C_FUSA_INT_EN_ADDR,0x00);
    return ret;
}

int des_link_status_check(void)
{
    int ret = SERDES_SUCCESS;
    int count = 0;
    unsigned int dev = 0,val = 0;
    unsigned int link_sts[MAX_NUM_SERIALIZER] = {0};

    for (count = 0 ; count < MAX_NUM_SERIALIZER ; count++) {
        if(g_serdes_ctr.i2c_cfg.link_enable[count]==true)
        {
            val = (count<<4|0xf);
            if(g_serdes_ctr.i2c_cfg.link_i2c_sel[count] == true ){
                g_defult_i2c_unm = g_serdes_ctr.i2c_cfg.i2c_id[I2C1];
                dev = g_fd[g_defult_i2c_unm];
            }else{
                g_defult_i2c_unm = g_serdes_ctr.i2c_cfg.i2c_id[I2C0];
                dev = g_fd[g_defult_i2c_unm];
            }
            des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,DES_LINK_SEL_GER_ADDR,val);
            link_sts[count]=des_reg_read(dev,g_serdes_ctr.i2c_cfg.i2c_addr, DES_STATUS_ADDR);
            link_sts[count] = (link_sts[count]>> 4) & 0x0F;
        }else{
            link_sts[count] = 0xd;
        }
    }
    for (count = 0 ; count < MAX_NUM_SERIALIZER ; count++) {
        if((link_sts[count]!= 0xd)) {
            printf("link:%d is unlinked\n",count);
            ret = SERDES_FAILED;
        }
    }
    return ret;
}
static int gpio_ctr_poc_linkup(des_i2c_ctr *i2c_param ,int gpio_num){

    int count = 0;
    unsigned int dev = g_fd[g_defult_i2c_unm];;
    unsigned int val = 0,link_cnt = 0;
    unsigned int time_out = 40;

     while(time_out!=0) {
            if(des_link_status_check()!= SERDES_SUCCESS)
            {
                link_cnt = 0;
            }else{
                link_cnt++;
            }
            if (link_cnt >= 5) {
                for (count = 0 ; count < MAX_NUM_SERIALIZER ; count++) {
                    if(i2c_param->link_enable[count]==true)
                    {
                        val = (count<<4|1<<count);
                        des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,DES_LINK_SEL_GER_ADDR,val);
                        des_reg_write(dev,0x20,0x419,0x1);
                        des_reg_write(dev,0x20,0x6012,0xff);
                    }
                }
                return SERDES_SUCCESS;
            }
            if(link_cnt == 0){
                des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,GPIO_CTR0_ADDR(gpio_num),GPIO_OUTPUT_HIGH);
                des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0xd1,0x3);
                des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0xd4,0x3);
                des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0xd7,0x3);
                des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0xda,0x3);
                des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0x25,0x1);
                usleep(10000);
                des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0x3d,0xf);
                des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,GPIO_CTR0_ADDR(gpio_num),GPIO_OUTPUT_LOW);
                usleep(10000);
                des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0x003d,0x0);
                usleep(5000);
                time_out--;
            }
    }
    return SERDES_FAILED;
}


static int load_and_wirte_pmem(unsigned int dev,unsigned int pmem_link_sel) {
    int ret = SERDES_SUCCESS;

    des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0x0033,0x05);// D100 pnswap for no efuse
    des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0x003d,0x0f);
    des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0x419,pmem_link_sel);
    des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0x6810,0x00);
    des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0x6811,0x00);
    des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0x6812,0x02);
    for (unsigned int i = 0; pmem_value[i]!=0; i ++) {
        des_reg_write_burst(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0x6814,pmem_value[i]);
    }
    des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0x6812,0x01);

    return ret;
}

int serdes_auto_link(des_i2c_ctr *i2c_param)
{
    int ret = SERDES_SUCCESS;
    unsigned int dev = g_fd[g_defult_i2c_unm];

    des_hard_reset(i2c_param);
    des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,GPIO_CTR0_ADDR(GPIO_CTR_POC_NUM),GPIO_OUTPUT_HIGH);
    des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,IO_MUX0_CTRL0_ADDR(GPIO_CTR_POC_NUM),GPIO_OUTPUT_CTR);
    des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,GPIO_CTR1_ADDR(GPIO_CTR_POC_NUM),GPIO_OUTPUT_DEVICE_STATE_MODE);

    usleep(1000);

    if(load_and_wirte_pmem(dev,0x5) != SERDES_SUCCESS)
    {
        printf("load pmem error\n");
        return SERDES_FAILED;
    }


    des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0x3d,0x0);
    des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0xd1,0x3);
    des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0xd4,0x3);
    des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0xd7,0x3);
    des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0xda,0x3);
    des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0x25,0x1);
    usleep(1000);
    ret|= des_i2c_link_set(i2c_param);
    des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr, 0x401,0x4);
    des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr, 0x402,0x19);
    des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr, 0x406,0x2);

    if(i2c_param->i2c_id_enable[1] == true && i2c_param->i2c_id_enable[0] == false)
    {
        g_defult_i2c_unm = g_serdes_ctr.i2c_cfg.i2c_id[I2C1];
        dev = g_fd[g_defult_i2c_unm];
        des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr, 0x405,0x1f);
    }
    else{
        g_defult_i2c_unm = g_serdes_ctr.i2c_cfg.i2c_id[I2C0];
        dev = g_fd[g_defult_i2c_unm];
        des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr, 0x405,0x10);
    }
    des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0x3d,0xf);
    des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,GPIO_CTR0_ADDR(GPIO_CTR_POC_NUM),GPIO_OUTPUT_LOW);
    usleep(10000);

    des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr, 0x003d,0x0);
    usleep(5000);
    ret|= gpio_ctr_poc_linkup(i2c_param,GPIO_CTR_POC_NUM);
    ret|= des_i2c_link_set(i2c_param);
    return ret;
}

//i2c模式配置
int des_i2c_cfg_set(des_i2c_ctr *i2c_param)
{
    int ret = SERDES_SUCCESS;
    unsigned int dev = g_fd[g_defult_i2c_unm];

    memcpy(&(g_serdes_ctr.i2c_cfg),i2c_param,sizeof(g_serdes_ctr.i2c_cfg));
    int val = 0;

    val = (0B1<<g_serdes_ctr.i2c_cfg.i2c_pt);
    ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,I2C_CONTROL_TIMEOUT_ENABLE_ADDR,I2C_TIMEOUT_ENABLE);
    ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,LINK_I2C_CONFIG_ADDR,val);

    val =0 ;
    for (int i=0;i<MAX_NUM_SERIALIZER;i++)
    {
        if(g_serdes_ctr.i2c_cfg.link_enable[i] == true)
        {
            int link = 0;
            link = ((i<<4)|(1<<i));
            g_serdes_ctr.i2c_cfg.sensor_i2c_addr[i]=i2c_param->sensor_i2c_addr[i];
            g_serdes_ctr.i2c_cfg.sensor_alias_addr[i]=i2c_param->sensor_alias_addr[i];
            g_serdes_ctr.i2c_cfg.alias_addr[i] = i2c_param->alias_addr[i];
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,DES_LINK_SEL_GER_ADDR,link);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,LINK_SLAVE0_ID_ADDR,g_serdes_ctr.i2c_cfg.sensor_i2c_addr[i]);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,LINK_SLAVE0_ALIAS_ID,g_serdes_ctr.i2c_cfg.sensor_alias_addr[i]);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,LINK_DEVICE_ALIAS_ID_ADDR,g_serdes_ctr.i2c_cfg.alias_addr[i]);
        }
        val = val | (i2c_param->link_i2c_sel[i]<<i);
    }
    ret |= des_i2c_link_set(i2c_param);
    ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,I2C_RX_PORT_CTL_ADDR,val);
    ret |= des_i2c_fun_set(dev);
    return ret;
}

static int des_aggt_vc_cfg(unsigned int dev,des_vc_ctr vc_ctr,int link_num){
    int ret = SERDES_SUCCESS;
    int val = 0;

    if(vc_ctr.vc_num == vc_ctr.vc_remap_num)
    {
        ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,LINK_VC_REMAP_ADDR(link_num),REMAP_DEFAULT_VALUE);
    }
    else{
        val = (((vc_ctr.vc_num) << 2*(vc_ctr.vc_remap_num)) | ((vc_ctr.vc_remap_num) << 2*(vc_ctr.vc_num)))|((~((0B11<<2*(vc_ctr.vc_remap_num)) | (0B11<<2*(vc_ctr.vc_num)))) & REMAP_DEFAULT_VALUE);
        ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,LINK_VC_REMAP_ADDR(link_num),val);
    }

    return ret;
}

//视频模式配置

int des_mipi_cfg_set(des_i2c_ctr *i2c_param, des_mipi_ctr *mipi_param)
{
    int ret = SERDES_SUCCESS;
    int value = 0,temp =0;
    int val[19];
    int sel = 0, i = 0, data_rate_num = 0;
    unsigned int data=0;
    int time_out =500;
    unsigned int dev = g_fd[g_defult_i2c_unm];

    memcpy(&(g_serdes_ctr.mipi_cfg),mipi_param,sizeof(g_serdes_ctr.mipi_cfg));
    ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,FWD_SEL_EN_ADDR,0x0);
    //读出复制配置
    for(i=0;i<MAX_NUM_AGGT;i++)
    {
        if(g_serdes_ctr.mipi_cfg.mipi_replicate_enable[i] == true)
        {
            value = value | (0B1<<i);
        }
    }
    ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,FWD_REPLICATE_ADDR,value);

    value = 0;
    //aggt选择，aggt使能
    for (i=0;i<MAX_NUM_SERIALIZER;i++)
    {
        if(g_serdes_ctr.i2c_cfg.link_enable[i] == true)
        {
            value = (value | (g_serdes_ctr.mipi_cfg.mipi_sel[i]<<i));
            if( g_serdes_ctr.mipi_cfg.vc_ctr[i].vc_remap_enable == true)
            {
                temp = temp | (0B1<<i);
                ret |= des_aggt_vc_cfg(dev,g_serdes_ctr.mipi_cfg.vc_ctr[i],i);
            }
        }
    }
    ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,FWD_MODE_ADDR,value);
    ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,VCREMAP_EN_ADDR,temp);
    ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,FWD_SEL_EN_ADDR,AGGT_ENABLE);
    for(sel = 0 ;sel < 2; sel++)
    {
        if(mipi_param->mipi_enable[sel]==true)
        {
           int data_lane = 0 ,data_rate = 0;
            switch(mipi_param->data_lane[sel]){
                case 4:
                    data_lane = MIPI_4_DATA_LANE;
                    break;
                case 3:
                    data_lane = MIPI_3_DATA_LANE;
                    break;
                case 2:
                    data_lane = MIPI_2_DATA_LANE;
                    break;
                case 1:
                    data_lane = MIPI_1_DATA_LANE;
                    break;
                default:
                    data_lane = MIPI_4_DATA_LANE;
                    break;
            }
            switch(mipi_param->datarate[sel]){
                case DATA_RATE_2500:
                    data_rate_num = 0;
                    data_rate = MIPI_DATARATE_MORE_1500;
                    break;
                case DATA_RATE_1800:
                    data_rate_num = 1;
                    data_rate = MIPI_DATARATE_MORE_1500;
                    break;
                case DATA_RATE_1500:
                    data_rate_num = 2;
                    data_rate = MIPI_DATARATE_LESS_1500;
                    break;
                case DATA_RATE_1000:
                    data_rate_num = 3;
                    data_rate = MIPI_DATARATE_LESS_1500;
                    break;
                case DATA_RATE_600:
                    data_rate_num = 4;
                    data_rate = MIPI_DATARATE_LESS_1500;
                    break;
                case DATA_RATE_400:
                    data_rate_num = 5;
                    data_rate = MIPI_DATARATE_LESS_1500;
                    break;
                case DATA_RATE_200:
                    data_rate_num = 6;
                    data_rate = MIPI_DATARATE_LESS_1500;
                    break;
                case DATA_RATE_100:
                    data_rate_num = 7;
                    data_rate = MIPI_DATARATE_LESS_1500;
                    break;
                case DATA_RATE_80:
                    data_rate_num = 8;
                    data_rate = MIPI_DATARATE_LESS_1500;
                    break;
                default:
                    printf("don't support\n");
                    return SERDES_FAILED;
            }

            for(i=0;i<19;i++)
            {
                val[i] = data_rate_cfg[data_rate_num][i];
            }

            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_RESET_CTR_ADDR,MIPI_RESET(sel));
            usleep(100);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_RESET_CTR_ADDR,MIPI_UNRESET);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_TX_ESC_SEL_ADDR(sel),0x07);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_CSI_PORT_SEL_ADDR,MIPI_CSI_PORT_SEL(sel));
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_DATARATE_CTR0_ADDR,data_rate);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_DATA_LANE_NUM_ADDR,data_lane);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_PYH_SWAP0_ADDR,MIPI_PYH_SWAP0(sel));
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_PYH_SWAP1_ADDR,MIPI_PYH_SWAP1(sel));
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_PYH_SWAP2_ADDR,MIPI_PYH_SWAP2(sel));
            //TX参数调优
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0x8001,0x84);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0x8009,0x15);

            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_DATARATE_CTR1_ADDR,val[0]);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_DATARATE_CTR2_ADDR,val[1]);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_DATARATE_CTR3_ADDR,val[2]);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_DATARATE_CTR4_ADDR,val[3]);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_DATARATE_CTR5_ADDR,val[4]);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_DATARATE_CTR6_ADDR,val[5]);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_DATARATE_CTR7_ADDR,val[6]);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_DATARATE_CTR8_ADDR,val[7]);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_DATARATE_CTR9_ADDR,val[8]);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_DATARATE_CTR10_ADDR,val[9]);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_DATARATE_CTR11_ADDR,val[10]);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_DATARATE_CTR12_ADDR,val[11]);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_DATARATE_CTR13_ADDR,val[12]);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_DATARATE_CTR14_ADDR,val[13]);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_DATARATE_CTR15_ADDR,val[14]);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_DATARATE_CTR16_ADDR,val[15]);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_PLL_ENABLE_ADDR,MIPI_PLL_ENABLE);
            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_PMA_EN_ADDR,MIPI_PMA_EN);

            if(mipi_param->datarate[sel]<=2)
            {
                ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_PHY_CTR2_ADDR,MIPI_DATARATE_MORE_1500_CTR0);
                ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_DATARATE_CTR0_ADDR,MIPI_DATARATE_MORE_1500_CTR1);
                while (time_out!=0)
                {
                    data = des_reg_read(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_PHY_CTR1_ADDR);
                    if(((data&0x80)>>7) == 1)
                        break;
                    usleep(10000);
                    time_out--;
                }
                for(int temp=0;temp<MAX_NUM_SERIALIZER;temp++)
                {
                    if(g_serdes_ctr.i2c_cfg.link_enable[temp] == true){
                        if(g_serdes_ctr.mipi_cfg.vc_ctr[temp].vc_remap_enable == true)
                        {
                            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_VC_EN_ADDR(g_serdes_ctr.mipi_cfg.vc_ctr[temp].vc_remap_num),MIPI_VC_EN);
                        }
                        else{
                            ret |= des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,MIPI_VC_EN_ADDR(g_serdes_ctr.mipi_cfg.vc_ctr[temp].vc_num),MIPI_VC_EN);
                        }
                    }

                }
            }
        }
    }
    return ret;
}

int des_video_check(void)
{
    int count = 0;
    unsigned int val = 0;
    unsigned int width = 0,height = 0,mipi_status =0,data_high = 0,data_low = 0,unpack = 0;
    unsigned int dev = g_fd[g_defult_i2c_unm];

    for(count = 0 ; count < MAX_NUM_SERIALIZER ; count++){
        g_frame_num_last[count] = g_frame_num[count];
    }

    for (count = 0 ; count < MAX_NUM_SERIALIZER ; count++) {
        if(g_serdes_ctr.i2c_cfg.link_enable[count]==true)
        {
            val = (count<<4|0xf);
            if(g_serdes_ctr.i2c_cfg.link_i2c_sel[count] == true ){
                g_defult_i2c_unm = g_serdes_ctr.i2c_cfg.i2c_id[I2C1];
                dev = g_fd[g_defult_i2c_unm];
            }else{
                g_defult_i2c_unm = g_serdes_ctr.i2c_cfg.i2c_id[I2C0];
                dev = g_fd[g_defult_i2c_unm];
            }
            des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,DES_LINK_SEL_GER_ADDR,val);
            g_frame_num[count]=des_reg_read(dev,g_serdes_ctr.i2c_cfg.i2c_addr, D100_FRAME_NUM_ADDR(count));
            data_low=des_reg_read(dev,g_serdes_ctr.i2c_cfg.i2c_addr, D100_HEIGHT_ADDR(count));
            data_high=des_reg_read(dev,g_serdes_ctr.i2c_cfg.i2c_addr, (D100_HEIGHT_ADDR(count)+1));
            height = ((data_high<<8)|data_low);
            data_low=des_reg_read(dev,g_serdes_ctr.i2c_cfg.i2c_addr, D100_WIDTH_ADDR(count));
            data_high=des_reg_read(dev,g_serdes_ctr.i2c_cfg.i2c_addr, (D100_WIDTH_ADDR(count)+1));
            width =((data_high<<8)|data_low);

            if(width == 0 ||height == 0){
                usleep(50000); // 启动时延时50ms获取宽高
                data_low=des_reg_read(dev,g_serdes_ctr.i2c_cfg.i2c_addr, D100_HEIGHT_ADDR(count));
                data_high=des_reg_read(dev,g_serdes_ctr.i2c_cfg.i2c_addr, (D100_HEIGHT_ADDR(count)+1));
                height = ((data_high<<8)|data_low);
                data_low=des_reg_read(dev,g_serdes_ctr.i2c_cfg.i2c_addr, D100_WIDTH_ADDR(count));
                data_high=des_reg_read(dev,g_serdes_ctr.i2c_cfg.i2c_addr, (D100_WIDTH_ADDR(count)+1));
                width =((data_high<<8)|data_low);
            }

            if(g_frame_num[count] == g_frame_num_last[count]) {
                usleep(50000);// 启动时延时50ms获取帧数
                g_frame_num[count]=des_reg_read(dev,g_serdes_ctr.i2c_cfg.i2c_addr, D100_FRAME_NUM_ADDR(count));
                if(g_frame_num[count] == g_frame_num_last[count]) {
                    printf("link:%d 's frame num don't increase\n",count);
                    return SERDES_FAILED;
                    }
            }

            unpack=des_reg_read(dev,g_serdes_ctr.i2c_cfg.i2c_addr, D100_UNPACK_ADDR);
            if(0x0 != unpack){
                printf("link:%d have unpack error:0x%x\n",count,unpack);
                return SERDES_FAILED;
            }
            switch (g_serdes_ctr.mipi_cfg.image_ctr[count].pixel_sel)
            {
                case PIXEL_FORMAT_YUV422_8B:
                    width = width/2;
                    break;
                case PIXEL_FORMAT_YUV422_10B:
                    width = width/2.5;
                    break;
                case PIXEL_FORMAT_RGB888:
                    width = width/2;
                    break;
                case PIXEL_FORMAT_RGB565:
                    width = width/3;
                    break;
                case PIXEL_FORMAT_RAW8:
                    width = width;
                    break;
                case PIXEL_FORMAT_RAW10:
                    width = width/1.25;
                    break;
                case PIXEL_FORMAT_RAW12:
                    width = width/1.5;
                    break;
                case PIXEL_FORMAT_RAW14:
                    width = width/1.75;
                    break;
                default:
                    break;
            }
            if(width != g_serdes_ctr.mipi_cfg.image_ctr[count].width)
            {
                printf("link:%d's vedio width error:%d\n",count,width);
                return SERDES_FAILED;
            }
            if(height != g_serdes_ctr.mipi_cfg.image_ctr[count].height)
            {
                printf("link:%d's vedio height error:%d\n",count,height);
                return SERDES_FAILED;
            }
        }
    }

    for(count = 0;count<2;count++){
        if(g_serdes_ctr.mipi_cfg.mipi_enable[count] == true)
        {
            des_reg_write(dev,g_serdes_ctr.i2c_cfg.i2c_addr,0x1e0,MIPI_CSI_PORT_SEL(count));
            mipi_status=des_reg_read(dev,g_serdes_ctr.i2c_cfg.i2c_addr, 0x7833);
            if(mipi_status != 0x0 && mipi_status != 0x80)
            {
                printf("mipi_csi:%d status:0x%x\n",count,mipi_status);
                return SERDES_FAILED;
            }
        }
    }
    return SERDES_SUCCESS;
}
int des_init(des_i2c_ctr *i2c_param)
{
    int ret = SERDES_SUCCESS;
    des_container *des = SERDES_NULL;
    unsigned int data = 0 ;
    if(NULL == i2c_param)
    {
        printf("i2c_param is NULL\n");
        return SERDES_FAILED;
    }

    if(i2c_param->i2c_id_enable[0] == false && i2c_param->i2c_id_enable[1] == false)
    {
       printf("invaild i2c used\n");
        return SERDES_FAILED;
    }

    des = &g_serdes_ctr;
    memset(g_fd,SERDES_I2C_INVALID,sizeof(g_fd));
    memcpy(&(des->i2c_cfg),i2c_param,sizeof(des->i2c_cfg));

    if(i2c_param->i2c_id_enable[0] == true)
    {

        if(des_open_i2c(des->i2c_cfg.i2c_id[I2C0])!=SERDES_SUCCESS){
            printf("%s(%d) init failed: %s\n", __func__, __LINE__, strerror(errno));
            return SERDES_FAILED;
        }
        g_defult_i2c_unm = des->i2c_cfg.i2c_id[I2C0];
    }

    if(i2c_param->i2c_id_enable[1] == true)
    {
        if(des_open_i2c(des->i2c_cfg.i2c_id[I2C1])!=SERDES_SUCCESS){
            printf("%s(%d) init failed: %s\n", __func__, __LINE__, strerror(errno));
            return SERDES_FAILED;
        }
        g_defult_i2c_unm = des->i2c_cfg.i2c_id[I2C1];
    }

    data = des_reg_read(g_fd[g_defult_i2c_unm],g_serdes_ctr.i2c_cfg.i2c_addr, 0x400);
    if(data!= g_serdes_ctr.i2c_cfg.i2c_addr)
    {
        memset(g_fd,SERDES_I2C_INVALID,sizeof(g_fd));
        memset(&(des->i2c_cfg),0,sizeof(des->i2c_cfg));
        return SERDES_FAILED;
    }
    return ret;
}

void des_deinit(void)
{
    des_container *des = &g_serdes_ctr;

    des_hard_reset(&(des->i2c_cfg));

    if(des->i2c_cfg.i2c_id_enable[0]== false &&des->i2c_cfg.i2c_id_enable[1] == false)
    {
        return;
    }

    if(des->i2c_cfg.i2c_id_enable[0]== true ) {
        des_close_i2c(des->i2c_cfg.i2c_id[I2C0]);
        g_fd[des->i2c_cfg.i2c_id[I2C0]] = SERDES_I2C_INVALID;
    }
    if (des->i2c_cfg.i2c_id_enable[1] == true) {
        des_close_i2c(des->i2c_cfg.i2c_id[I2C1]);
        g_fd[des->i2c_cfg.i2c_id[I2C1]] = SERDES_I2C_INVALID;
    }

    memset(des, 0, sizeof(des_container));

    return;
}
