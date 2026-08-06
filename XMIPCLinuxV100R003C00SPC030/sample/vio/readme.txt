注意：1，一定要接屏幕才能开背光，不接屏幕可能会烧板子
     2，还有频率默认配置为120KHZ，超过120 会有烧屏ic的风险，占空比默认配置为0

一, 根据版型与屏配置背光控制初始化引脚（根据实际平台，选择对应配置）
1, C3200B_RB_B板接MIPI屏背光控制脚:
#pwm:
xmmm 0x11980068 0x1002  #0x2：PWM15；背光
xmmm 0x120C0114 0x1001  #0x1：GPIO5_6；复位脚
#gpio5_6屏复位
xmmm 0x120B5400 0x40
xmmm 0x120B5100 0x40
xmmm 0x120B5100 0x0
xmmm 0x120B5100 0x40

2, C3200A_EVB板接MIPI屏背光控制脚
#pwm
xmmm 0x11980040 0x1005 //0x5：PWM15，EVB板上有两个GPIO口都能复用成pwm15,此处要根据硬件原理图选择正确的IO口
xmmm 0x1198009C 0x1000 //0x0: GPIO0_3: 复位脚
#gpio0_3屏复位
xmmm 0x120B0400 0x8
xmmm 0x120B0020 0x8
xmmm 0x120B0020 0x0
xmmm 0x120B0020 0x8

3，C3200A_EVB板接LVDS屏背光控制脚
#pwm
xmmm 0x112C0030 0x1005 //0x5: PWM12,背光
#屏无需复位

4，C3200B_RB_C板接lcd屏背光控制脚
#pwm
xmmm 0x11980068 0x1002 //#0x2：PWM15；背光
#屏无需复位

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

2，使用直接写寄存器设置PWM
A，pwm15初始化，并配置占空比为50%
xmmm 0x120101bc 0x382 //[9:8]PWM时钟选择，0x1：50MHZ，bit[7]:打开pwm时钟, bit[1]:打开OTP时钟避免系统挂死
xmmm 0x120801e0 0xc8  //配置pwm频率为120KHZ
xmmm 0x120801e4 0x64  //设置占空比为50%
xmmm 0x120801ec 0x5   //更新使能pwm配置
修改占空比为80%:
xmmm 0x120801e0 0xC8
xmmm 0x120801e4 0xa0
xmmm 0x120801ec 0x5
B，设置PWM12初始化，并配置占空比为50%
xmmm 0x120101bc 0x382
xmmm 0x12080180 0xc8
xmmm 0x12080184 0x64
xmmm 0x1208018c 0x5
修改占空比为80%：
xmmm 0x12080180 0xC8
xmmm 0x12080184 0xa0
xmmm 0x1208018c 0x5
完成版型与屏背光配置引脚初始化与pwm命令或者寄存器设置以后，就可以点亮背光了
