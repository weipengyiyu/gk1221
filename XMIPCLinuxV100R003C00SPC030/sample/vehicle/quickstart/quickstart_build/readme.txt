版本编译与烧录
1. cd sample/vehicle/quickstart/quickstart_build/
2. source quickstart_build.sh （编译前需修改 source/kernel/linux-5.10.y/lotus/drivers/i2c/busses/i2c-lotus.c的lotus_i2c_probe去掉lotus_i2c_hw_init(i2c);）
3. 烧录镜像即可

08a20 支持修改点
1. sample/vehicle/quickstart/quickstart_build/quickstart_build.sh
#PQBIN=ox03f10_linear_isp_vpss.bin
PQBIN=os08a20_linear_isp_vpss.bin

2. sample/vehicle/quickstart/quickstart_base.mk
SENSOR0_TYPE := OMNIVISION_OS08A20_MIPI_8M_30FPS_10BIT
#SENSOR0_TYPE := OMNIVISION_OX03F10_MIPI_3M_60FPS_14BIT_BUILT_IN

GMP_LIBS += -lsns_os08a20
#GMP_LIBS += -lsns_ox03f10

3. sample/vehicle/quickstart/quickstart_build/src/Makefile.riscv
SRCS-y += omnivision_os08a20/
#SRCS-y += omnivision_ox03f10/

4. sample/vehicle/quickstart/media_comm/media_comm.c
//#define SCENE_AUTO_BIN_PATH  "/param/ox03f10_linear_isp_vpss.bin"
#define SCENE_AUTO_BIN_PATH  "/param/os08a20_linear_isp_vpss.bin"

5. sample/vehicle/quickstart/quickstart_build/src/mcu/media/include/media_sample.h
#define SENSOR_OS08A20_SUPPORT 1
//#define SENSOR_OX03F10_SUPPORT 1

6. sample/vehicle/quickstart/quickstart_build/src/mcu/media/serdes/serdes.c
//#define SENSOR_OX03F10 1
#define SENSOR_OS08A20 1

evb/rbc 单板配置
sample/vehicle/quickstart/quickstart_build/quickstart_build.sh
#cp ${SDK_DIR}/configs/${CHIP}/${CHIP}evb_linux-5.10_quickstart_cfg.mk ${SDK_DIR}/cfg.mk
cp ${SDK_DIR}/configs/${CHIP}/${CHIP}rbc_linux-5.10_quickstart_cfg.mk ${SDK_DIR}/cfg.mk

mipi/lvds 屏选择
sample/vehicle/quickstart/quickstart_base.mk
SCREEN0_TYPE := DEMO_LVDS_1920X720_RGB888_24BIT
#SCREEN0_TYPE := SATOZ_SAT935_MIPI_800X1280_RGB8888_24BIT

