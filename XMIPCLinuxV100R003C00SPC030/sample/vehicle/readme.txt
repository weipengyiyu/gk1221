各用例使用说明:
    sample_avm：
        功能描述：车载周视演示，支持fb叠加、crop、屏场景切换演示
        命令格式：./sample_avm [work_mode] [link_mode] <demo_mode>
            work_mode:
                0  主模式 1路mipi 1路vo  支持1路serdes 支持虚拟VO
                1  主模式 1路mipi 2路vo  支持2路serdes 支持虚拟VO
                2  主模式 2路mipi 2路vo  支持2路serdes 支持虚拟VO 支持双屏
                3  主模式 2路mipi 4路vo  支持4路serdes 支持虚拟VO 支持双屏
                4  jpeg 低延时slice模式抓图
            link_mode:
                0  普通的 sensor
                1  serdes
                2  PC 端配置serdes 需先跑sample 再PC配置serdes
            demo_mode:
                任意值即可开启ldc，不输入就不开启ldc
    sample_cms：
        功能描述：车载cms演示，支持npu+ainr
        命令格式：./sample_avm [work_mode] [link_mode] 
            work_mode:
                0: one_mipi_one_grid
            link_mode:
                0: usr sensor
                1: usr serdes, master mode 
                2: usr serdes, pc set serdes
            模型可使用sample/ainr、sample/npu中的model放入cms文件夹下
            程序运行npu开关：0：控制npu，如果npu未运行则输入会开启；如果npu在运行会关闭


注意:
    1. serdes 时候请使用支持serdes的sdk,
    2. fb叠图支持格式是bgra8888，默认fb加载内存是支持1920*1080 argb1555的双buff内存8100K
       如果使用屏幕过大请按实际情况修改加载ko的 load 脚本文件, 例如1920*1080 argb8888，修改如下
       >> insmod xm_fb.ko video="gfbg:vram0_size:16200,vram1_size:0"
    3. res资源目录需要放在执行程序的当前目录下。
    4. C3200A_RB_A_VA(J310AP) 亮屏寄存器设定如下
         点亮mipi:
           xmmm 0x11980068 0x1032
           xmmm 0x120C0110 0x1001
           xmmm 0x120101bc 0x28A
           xmmm 0x12080f30 0x3e8
           xmmm 0x12080f20 0x1F4
           xmmm 0x12080f00 0x5
           xmmm 0x120BA400 0xff
           xmmm 0x120BA3fc 0x0
           xmmm 0x120BA3fc 0xff
         点亮LVDS
           xmmm 0x112c0030 0x1035
           xmmm 0x120101bc 0x28A
           xmmm 0x120B0400 0xff
           xmmm 0x120B03fc 0x0
           xmmm 0x120B03fc 0xff
           echo 12 > /sys/class/pwm/pwmchip0/export
           echo 8333 > /sys/class/pwm/pwmchip0/pwm12/period
           echo 8300 > /sys/class/pwm/pwmchip0/pwm12/duty_cycle
           echo 0 > /sys/class/pwm/pwmchip0/pwm12/enable
           echo 1 > /sys/class/pwm/pwmchip0/pwm12/enable
    5. 更换sensor或者屏幕需要修改sample_base.mk。例如:

         SENSOR0_TYPE := OMNIVISION_OS08A20_MIPI_2M_30FPS_10BIT
         SENSOR1_TYPE := OMNIVISION_OS08A20_MIPI_2M_30FPS_10BIT
         SENSOR2_TYPE := OMNIVISION_OS08A20_MIPI_2M_30FPS_10BIT
         SENSOR3_TYPE := OMNIVISION_OS08A20_MIPI_2M_30FPS_10BIT
         SENSOR4_TYPE := OMNIVISION_OS08A20_MIPI_2M_30FPS_10BIT

         SAMPLE_CFLAGS += -DSENSOR0_TYPE=$(SENSOR0_TYPE)
         SAMPLE_CFLAGS += -DSENSOR1_TYPE=$(SENSOR1_TYPE)
         SAMPLE_CFLAGS += -DSENSOR2_TYPE=$(SENSOR2_TYPE)
         SAMPLE_CFLAGS += -DSENSOR3_TYPE=$(SENSOR3_TYPE)
         SAMPLE_CFLAGS += -DSENSOR4_TYPE=$(SENSOR4_TYPE)

         SCREEN0_TYPE := SATOZ_SAT935_MIPI_800X1280_RGB8888_24BIT
         SCREEN1_TYPE := MICROTECH_MTF101_FS16_LVDS_1280X800_RGB888_24BIT
         SAMPLE_CFLAGS += -DSCREEN0_TYPE=$(SCREEN0_TYPE) -DSCREEN1_TYPE=$(SCREEN1_TYPE)
