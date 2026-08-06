注意：1，一定要接屏幕才能开背光，不接屏幕可能会烧板子
          2，还有频率默认配置为120KHZ，超过120 会有烧屏ic的风险，占空比默认配置为0
          3，若单板原理图中需要对屏幕进行Reset，则需要设置相应的GPIO管脚复用，
          4，请注意，输入背光命令前，先读取 0x120101bc 寄存器的值，保存其他位不变，将7~9位设置为101，例如：
               读取的寄存器值为 0x2400000a，则背光命令中的时钟寄存器改为：
               xmmm 0x120101bc 0x2400028a

************************************************************************************************************************************************************
PILOT
一, 根据版型与屏配置背光控制初始化引脚（根据实际平台，选择对应配置）
J310AP_RB_A板接MIPI竖屏800x1280背光控制脚，无需更改硬件
#pwm:
xmmm 0x11980040 0x1035        # PWM15
xmmm 0x1198009C 0x1000        # GPIO0_3复用

#pwm15配置，有寄存器加扰修改
xmmm 0x120101bc 0x2400028a    #时钟命令，看注意事项
xmmm 0x12080f30 0x3e8
xmmm 0x12080f20 0x1F4
xmmm 0x12080f00 0x5

xmmm 0x120B0400 0xff
xmmm 0x120B03fc 0x0
xmmm 0x120B03fc 0xff
或
xmmm 0x11980040 0x1035        # PWM15
xmmm 0x1198009C 0x1000        # GPIO0_3复用
xmmm 0x120101bc 0x2400028a    # 时钟命令，看注意事项
xmmm 0x120B0400 0xff
xmmm 0x120B03fc 0x0
xmmm 0x120B03fc 0xff
echo 15 > /sys/class/pwm/pwmchip0/export
echo 8333 > /sys/class/pwm/pwmchip0/pwm15/period
echo 8300 > /sys/class/pwm/pwmchip0/pwm15/duty_cycle
echo 0 > /sys/class/pwm/pwmchip0/pwm15/enable
echo 1 > /sys/class/pwm/pwmchip0/pwm15/enable
************************************************************************************************************************************************************
1) J310AP_EVB板接LVDS竖屏800x120背光控制脚，若屏需要I2C初始化，则取下R337、R338，焊接R21、R24。
xmmm 0x112c0030 0x1035
xmmm 0x120101bc 0x2400028a
echo 12 > /sys/class/pwm/pwmchip0/export                   #pwm12通道使能
echo 8333 > /sys/class/pwm/pwmchip0/pwm12/period           #设置PWM周期
echo 8300 > /sys/class/pwm/pwmchip0/pwm12/duty_cycle       #设置PWM占空比
echo 0 > /sys/class/pwm/pwmchip0/pwm12/enable              #PWM去使能
echo 1 > /sys/class/pwm/pwmchip0/pwm12/enable              #PWM使能
或
xmmm 0x112C0030 0x1035        # PWM12
xmmm 0x120101bc 0x2400028a    # 时钟命令，看注意事项
xmmm 0x12080c30 0x3e8
xmmm 0x12080c20 0x3E8
xmmm 0x12080c00 0x5

2) J310AP_EVB板接MIPI竖屏800x1280背光控制脚
补焊R96 0欧姆电阻即可  默认开启背光
************************************************************************************************************************************************************
J310AP_RB_B板接SLCD240x320屏背光控制脚，取下R617,补焊R628
xmmm 0x11980040 0x1035       # PWM15
xmmm 0x1198009C 0x1000       # GPIO0_3复用
xmmm 0x120101bc 0x2400028a   # 时钟命令，看注意事项
xmmm 0x12080f30 0x3e8        # xmmm 0x12080180 0x3e8 周期数
xmmm 0x12080f20 0x1F4        # 高电平拍数
xmmm 0x12080f00 0x5          # PWm 使能 模式选择

xmmm 0x120101BC 0x0f000  #SSP 时钟与软复位
xmmm 0x1198003c 0x4          # GPIO8_3  slcd复位
xmmm 0x120B8400 0xff
xmmm 0x120B83fc 0xff
xmmm 0x120B83fc 0x0
xmmm 0x120B83fc 0xff
# SPI1 管脚复用
xmmm 0x11980030 0x1          # SPI1_SLCK
xmmm 0x11980034 0x1
xmmm 0x11980038 0x1
然后再加载SPI驱动
************************************************************************************************************************************************************
1) J3310AP_RBC板接MIPI竖屏800x1280背光控制脚
xmmm 0x1198009c 0x1000       # GPIO0_3复用
xmmm 0x11980040 0x1035       # 0x5：PWM15管脚复用
xmmm 0x120101bc 0x240028a    #时钟命令，看注意事项
xmmm 0x12080f30 0x3e8
xmmm 0x12080f20 0x1F4
xmmm 0x12080f00 0x5

2) J3310AP_RBC板接LVDS横屏1280x800背光控制脚
xmmm 0x112C0030 0x1035       # PWM12
xmmm 0x120101bc 0x2400028a   # 时钟命令，看注意事项
xmmm 0x12080c30 0x3e8
xmmm 0x12080c20 0x3e8
xmmm 0x12080c00 0x5
************************************************************************************************************************************************************
J310BP_RBA板接MIPI竖屏800x1280背光控制脚：
xmmm 0x11980068 0x1032      # PWM15
xmmm 0x120c0110 0x1001      # GPIO0_4复用
xmmm 0x120101bc 0x2400028a  # 时钟命令，看注意事项
xmmm 0x12080f30 0x3e8
xmmm 0x12080f20 0x1F4
xmmm 0x12080f00 0x5
************************************************************************************************************************************************************
1) J310BP_RBB板接MIPI竖屏800x1280背光控制脚
xmmm 0x11980068 0x1032      # PWM15
xmmm 0x120C0110 0x1001      # GPIO0_4复用
xmmm 0x120101bc 0x28a       # 时钟命令，看注意事项
xmmm 0x12080f30 0x3e8
xmmm 0x12080f20 0x1F4
xmmm 0x12080f00 0x5

2) J310BP_RBB板接BT1120_TO_HDMI,拆掉：R26 R25 R20 R21 R22 R24 R16  补焊：R280 R281 R282 R283 R284 R14 R547 R546
#接线情况：
#J310BP_RBB板(J45)：  BTtoHDMI 小板
#GPIO8_6          :   RST
#GPIO7_4          :   I2C1_SCL
#GPIO7_3          :   I2C1_SDA
#3.3V             :   3.3V

#管脚复用
xmmm 0x11980044 0x0
xmmm 0x11980048 0x0
xmmm 0x11980058 0x0
xmmm 0x1198005c 0x0
xmmm 0x112c0020 0x0
xmmm 0x112c0024 0x0
xmmm 0x112c0044 0x0
xmmm 0x112c0048 0x0
xmmm 0x112C0044 0x1400 #复用GPIO
xmmm 0x112C0048 0x1400 #复用GPIO
xmmm 0x11980084 0x1404 #i2c1_scl
xmmm 0x11980080 0x1404 #i2c1_sda

xmmm 0x11980020 0x57  #data0
xmmm 0x11980018 0x57  #data1
xmmm 0x1198001c 0x57  #data2
xmmm 0x1198002c 0x57  #data3
xmmm 0x11980028 0x57  #data4
xmmm 0x1198003c 0x57  #data5
xmmm 0x11980034 0x57  #data6
xmmm 0x11980038 0x57  #data7
xmmm 0x11980040 0x57  #data8
xmmm 0x11980048 0x57  #data9
xmmm 0x11980030 0x57  #data10
xmmm 0x11980058 0x57  #data11
xmmm 0x11980044 0x57  #data12
xmmm 0x1198004c 0x57  #data13
xmmm 0x11980064 0x57  #data14
xmmm 0x1198005c 0x57  #data15
xmmm 0x11980060 0x57  #clk

xmmm 0x1198006C  0x1400  # GPIO8_6  复位
xmmm 0x120B8400  0x80
xmmm 0x120B8100  0x00
sleep 0.2
xmmm 0x120B8100  0x80
sleep 0.4
************************************************************************************************************************************************************
1) J310BP_EVB板接MIPI竖屏800x1280背光控制脚
xmmm 0x11980068 0x1032   # PWM15
xmmm 0x120C0110 0x1001   # GPIO0_4复用
xmmm 0x120101bc 0x28a    # 时钟命令，看注意事项
xmmm 0x12080f30 0x3e8
xmmm 0x12080f20 0x1F4
xmmm 0x12080f00 0x5

2) J310BP_EVB板接PLCD800x480屏背光控制脚
拆掉：R2 R6 R37 R38 R40 R42 R48 R52 R61 R75 R51 R101 R125 R34 R231 R198 R160 R234 R236 R56 R239 R232 R32
补焊：R77 R78 R80 R81 R83 R86 R92 R98 R99 R100 R55 R120 R127 R129 R230 R196 R167 R235 R237 R144 R245 R233 R33（改板后，网口无法使用）

xmmm 0x1198006c 0x0     # GPIO8_6  复位
xmmm 0x120B8400 0xff
xmmm 0x120B83fc 0xff
xmmm 0x120B83fc 0x0
xmmm 0x120B83fc 0xff

xmmm 0x11980040 0x1035  # PWM15
xmmm 0x120101bc 0x28a   # PWm 时钟选择
xmmm 0x12080f30 0x3e8   # xmmm 0x12080180 0x3e8 周期数
xmmm 0x12080f20 0x3e8   # 高电平拍数
xmmm 0x12080f00 0x5     # PWm 使能 模式选择

#管脚复用
xmmm 0x119800cc 0x2
xmmm 0x119800c4 0x2
xmmm 0x119800c8 0x2
xmmm 0x119800d4 0x2
xmmm 0x119800d8 0x2
xmmm 0x119800b4 0x2
xmmm 0x119800b8 0x2
xmmm 0x1198008c 0x2
xmmm 0x119800b0 0x2
xmmm 0x119800ac 0x2
xmmm 0x1198007c 0x2
xmmm 0x1198009c 0x2
xmmm 0x11980094 0x2
xmmm 0x11980078 0x2
xmmm 0x119800a8 0x2
xmmm 0x119800a0 0x2
xmmm 0x11980098 0x2
xmmm 0x119800a4 0x2
xmmm 0x11980084 0x2
xmmm 0x11980088 0x2
xmmm 0x11980080 0x2
xmmm 0x11980090 0x2
xmmm 0x11980074 0x2
xmmm 0x11980070 0x2
xmmm 0x119800d0 0x2
xmmm 0x119800bc 0x2
xmmm 0x119800c0 0x2
xmmm 0x11980064 0x2
************************************************************************************************************************************************************
J310CP_RBA接MIPI竖屏800x1280背光控制脚
xmmm 0x120C0110 0x1001       # GPIO0_4复用
xmmm 0x11980068 0x1032       # PWM15
xmmm 0x120101bc 0x2400028a   # 时钟命令，看注意事项
xmmm 0x12080f30 0x3e8
xmmm 0x12080f20 0x1F4
xmmm 0x12080f00 0x5
************************************************************************************************************************************************************
二,完成版型与屏背光配置引脚初始化以后，就可以使用pwm背光(目前支持pwm命令设置与写寄存器设置两种模式，如下两种任选一种调节背光)
1, 使用pwm命令来设置:
A.首先pwm初始化默认值，此处以PWM15来举例说明
echo 15 > /sys/class/pwm/pwmchip0/export //申请PWM15，如果是pwm12的话这里就传12来申请
echo 8333 > /sys/class/pwm/pwmchip0/pwm15/period //默认周期120KHZ
echo 0 > /sys/class/pwm/pwmchip0/pwm15/duty_cycle //默认占空比0,此时背光还不会亮
echo 1 > /sys/class/pwm/pwmchip0/pwm15/enable
B，亮度调试，举例配置PWM15占空比为50%
echo 4176 > /sys/class/pwm/pwmchip0/pwm15/duty_cycle //50%举例: X = 50% * period
echo 0 > /sys/class/pwm/pwmchip0/pwm15/enable
echo 1 > /sys/class/pwm/pwmchip0/pwm15/enable //占空比为50%的时候，背光点亮

************************************************************************************************************************************************************
MPW
1.C3200B_RB_B板接MIPI屏背光控制脚
xmmm 0x11980068 0x1002  #PWM15
xmmm 0x120c0114 0x1001  #GPIO5_6
#gpio5_6屏复位
xmmm 0x120b5400 0x40
xmmm 0x120b5100 0x40
xmmm 0x120b5100 0x0
xmmm 0x120b5100 0x40

2.C3200A_EVB接MIPI屏背光控制脚
xmmm 0x11980040 0x1005 #PWM15
xmmm 0x1198009c 0x1000 #GPIO0_3
#gpio0_3屏复位
xmmm 0x120b0400 0x8
xmmm 0x120b0020 0x8
xmmm 0x120b0020 0x0
xmmm 0x120b0020 0x8

3.C3200A_EVB接LVDS屏背光控制脚
xmmm 0x112c0030 0x1005 #PWM12；背光
#屏无需复位

4.C3200B_RB_C接lcd屏背光控制脚
xmmm 0x11980068 0x1002 #PWM15
#屏无需复位