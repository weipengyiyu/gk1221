
#include "serdes_i2c.h"


static int i2c_write(int fd, unsigned int addr,unsigned int reg_addr,unsigned int value)
{
    int ret = SERDES_SUCCESS;
    int index = 0;
    unsigned char buf[8];

    if(fd<0){
        printf("dev don't init,please init first!");
        return SERDES_FAILED;
    }

    ret = ioctl(fd, I2C_SLAVE_FORCE, (addr >> 1));
    if(ret < 0) {
        strerror(ret);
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
        buf[index] = (value >> 8) & 0xff;
        index++;
        buf[index] = value & 0xff;
        index++;
    } else {
        buf[index] = value & 0xff;
        index++;
    }

    ret = write(fd, buf, (SERDES_ADDR_BYTE + SERDES_DATA_BYTE));
    if(ret < 0) {
        printf("i2c write error: dev_addr: 0x%x, reg_addr: 0x%x, data: 0x%x\n", addr, reg_addr, value);
        ret = SERDES_FAILED;
        return ret;
    }

    return SERDES_SUCCESS;
}

static int i2c_write_burst(int fd, unsigned int addr,unsigned int reg_addr,unsigned int value)
{
    int ret = SERDES_SUCCESS;
    int index = 0;
    unsigned char buf[8];

    if (fd<0) {
        printf("dev don't init,please init first!");
        return SERDES_FAILED;
    }

    ret = ioctl(fd, I2C_SLAVE_FORCE, (addr >> 1));
    if(ret < 0) {
        strerror(ret);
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

    buf[index + 0] = (value >> 0) & 0xff;
    buf[index + 1] = (value >> 8) & 0xff;
    buf[index + 2] = (value >> 16) & 0xff;
    buf[index + 3] = (value >> 24) & 0xff;

    ret = write(fd, buf, (SERDES_ADDR_BYTE + 4));
    if(ret < 0) {
        printf("i2c write error: dev_addr: 0x%x, reg_addr: 0x%x, data: 0x%x\n", addr, reg_addr, value);
        ret = SERDES_FAILED;
        return ret;
    }

    return SERDES_SUCCESS;
}


static int i2c_read(int fd, unsigned int addr,unsigned int reg_addr)
{
    int ret = SERDES_SUCCESS;
    unsigned char buf[4];
    static struct i2c_rdwr_ioctl_data rdwr;
    static struct i2c_msg msg[2];

    memset(buf, 0x0, 4);
    if(fd<0){
        printf("dev don't init,please init first!");
        return SERDES_FAILED;
    }

    ret = ioctl(fd, I2C_SLAVE_FORCE, addr >> 1);
    if (ret < 0) {
        strerror(ret);
        return SERDES_FAILED;
    }

    msg[0].addr = addr >> 1;
    msg[0].flags = 0;
    msg[0].len = SERDES_ADDR_BYTE;
    msg[0].buf = buf;
    msg[1].addr = addr >> 1;
    msg[1].flags = 0;
    msg[1].flags |= I2C_M_RD;
    msg[1].len = SERDES_DATA_BYTE;
    msg[1].buf = buf;
    rdwr.msgs = &msg[0];
    rdwr.nmsgs = (__u32)2;

    if (SERDES_ADDR_BYTE == 2) {
        buf[0] = (reg_addr >> 8) & 0xff;
        buf[1] = reg_addr & 0xff;
    } else
        buf[0] = reg_addr & 0xff;
    ret = ioctl(fd, I2C_RDWR, &rdwr);
    if (ret != 2) {
        ret = SERDES_FAILED;
        return ret;
    }
    if (SERDES_DATA_BYTE == 2) {
        return (buf[1] | (buf[0] << 8));
    } else
        return buf[0];
}

static int i2c_read_burst(int fd, unsigned int addr,unsigned int reg_addr)
{
    return 0;
}

int OpenI2C(unsigned char i2c_dev)
{
    char i2c_dev_file[16];

    snprintf(i2c_dev_file, sizeof(i2c_dev_file), "/dev/i2c-%u", i2c_dev);
    int fd = open(i2c_dev_file, O_RDWR, S_IRUSR | S_IWUSR);

    return fd;
}

int CloseI2C(int fd)
{
    if(fd < 0){
        perror("dev not init,unnesessary close");
        return SERDES_FAILED;
    }
    return close(fd);
}

unsigned int ReadI2C(int fd, unsigned int addr,unsigned int reg_addr,unsigned int read_mode)
{
    unsigned int ret = 0;
    if(read_mode == 0)
    {
        ret = i2c_read(fd,addr,reg_addr);
    }else{
        ret = i2c_read_burst(fd,addr,reg_addr);
    }
    return ret;
}

unsigned int WriteI2C(int fd, unsigned int addr,unsigned int reg_addr,unsigned int value,unsigned int write_mode)
{
    unsigned int ret;
    if(write_mode == 0)
    {
        ret = i2c_write(fd,addr,reg_addr,value);
    }else{
        ret = i2c_write_burst(fd,addr,reg_addr,value);
    }
    return ret;
}
