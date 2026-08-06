
cd source/kernel/linux-5.10.y
make ARCH=arm CROSS_COMPILE=arm-gcc12.2.0-linux- O=$(pwd)/../../../out/xm1221v105/linux-5.10.y/ menuconfig
