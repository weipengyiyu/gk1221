SDK_DIR=$(pwd)/../../../../
SRC_DIR=$(pwd)
INITRAMDISK_DIR=${SDK_DIR}/source/initramdisk/scripts
INITRAMDISK_PARAM_DIR=${SDK_DIR}/tools/linux/utils/bin
CHIP=xm1221v105
AI_MODLE=${SDK_DIR}/sample/npu/demo_ai/model/gnn_person_detect_640x360_rgb888hwc_v0101_20241124.bin
PQBIN=${SDK_DIR}/sample/scene_auto/ox03f10/ox03f10_linear_isp_vpss.bin
# PQBIN=${SDK_DIR}/sample/scene_auto/os08a20/os08a20_linear_isp_vpss.bin

function update_src()
{
	cp -rf ${SRC_DIR}/src/mcu ${SDK_DIR}
	cp -rf ${SRC_DIR}/src/Makefile.riscv ${SDK_DIR}/source/gmp/usr/isp/sensor
}

function make_img()
{
	cd ${SDK_DIR}
	# cp ${SDK_DIR}/configs/${CHIP}/${CHIP}evb_linux-5.10_quickstart_cfg.mk ${SDK_DIR}/cfg.mk
	cp ${SDK_DIR}/configs/${CHIP}/${CHIP}rbc_linux-5.10_quickstart_cfg.mk ${SDK_DIR}/cfg.mk
	source build/env.sh
	make clean
	make build -j64
	cd -
}

function make_samlpe()
{
	cd ${SDK_DIR}/sample/vehicle/quickstart
	make clean
	make
	cd -
}

function update_initramdisk()
{
	cd ${INITRAMDISK_DIR}
	tar -zxvf initramdisk.tgz
	cp ${SDK_DIR}/sample/vehicle/quickstart/quickstart_ramfs/sample_quickstart ${INITRAMDISK_DIR}/initramdisk/root
	cp ${SRC_DIR}/src/init ${INITRAMDISK_DIR}/initramdisk/
	rm -rf ${INITRAMDISK_DIR}/initramdisk/param
	cd -
}

function update_ai_modle()
{
	cd ${INITRAMDISK_DIR}/initramdisk
	mkdir param
	cd -
	cp ${AI_MODLE} ${INITRAMDISK_DIR}/initramdisk/param/
	cp ${PQBIN} ${INITRAMDISK_DIR}/initramdisk/param/
}

function re_compress_initramdisk()
{
	cd ${INITRAMDISK_DIR}
	rm -rf initramdisk.tgz
	tar -zcvf initramdisk.tgz initramdisk/
	rm -rf initramdisk/
	cd -
}

function update_kernel_param()
{
	cp ${SRC_DIR}/src/fakeroot-scripts-initramdisk ${INITRAMDISK_PARAM_DIR}/
}

function update_kernel_img()
{
	cd ${SDK_DIR}
	make initrd_clean
	make linux -j64
	cd -
}

function update_rootfs()
{
	cd ${SDK_DIR}
	cp ${SDK_DIR}/sample/vehicle/quickstart/quickstart_rootfs/quickstart_rootfs ${SDK_DIR}/out/${CHIP}/rootfs/usr/bin
	cp ${SRC_DIR}/src/S01udev ${SDK_DIR}/out/${CHIP}/rootfs/etc/init.d
	make jffs2_clean
	make jffs2
	cd -
}

update_src
make_img
make_samlpe
update_initramdisk
update_ai_modle
re_compress_initramdisk
update_kernel_param
update_kernel_img
update_rootfs