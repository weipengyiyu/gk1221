此sample支持双目双屏（ox03f10 + serdes）

sensor与屏的选择
1.sample/sample_base.mk
SENSOR0_TYPE := OMNIVISION_OX03F10_MIPI_3M_60FPS_14BIT_BUILT_IN
SENSOR1_TYPE := OMNIVISION_OX03F10_MIPI_3M_60FPS_14BIT_BUILT_IN
SENSOR2_TYPE := OMNIVISION_OX03F10_MIPI_3M_60FPS_14BIT_BUILT_IN
SENSOR3_TYPE := OMNIVISION_OX03F10_MIPI_3M_60FPS_14BIT_BUILT_IN
SENSOR4_TYPE := OMNIVISION_OX03F10_MIPI_3M_60FPS_14BIT_BUILT_IN

SCREEN0_TYPE := DEMO_LVDS_1920X720_RGB888_24BIT
SCREEN1_TYPE := SATOZ_SAT935_MIPI_800X1280_RGB8888_24BIT

evb/rbc 单板配置
1.sample/vehicle/quickstart_dual/quickstart_build/quickstart_build.sh
#cp ${SDK_DIR}/configs/${CHIP}/${CHIP}evb_linux-5.10_quickstart_cfg.mk ${SDK_DIR}/cfg.mk
cp ${SDK_DIR}/configs/${CHIP}/${CHIP}rbc_linux-5.10_quickstart_cfg.mk ${SDK_DIR}/cfg.mk

i2c 提速400K修改
1.lotus/machine/xmfalcon/dts/xmfalcon.dts
@@ -55,7 +55,7 @@
 #ifdef CONFIG_FPGA_SUPPORT
        clock-frequency = <40000>;
 #else
-       clock-frequency = <100000>;
+       clock-frequency = <400000>;
 #endif
 };

@@ -91,7 +91,7 @@
 #ifdef CONFIG_FPGA_SUPPORT
        clock-frequency = <40000>;
 #else
-       clock-frequency = <100000>;
+       clock-frequency = <400000>;
 #endif
 };

serdes 双目时候sensor驱动的修改
1.sensor/omnivision_ox03f10/ox03f10_ctrl.c
@@ -5176,11 +5176,49 @@ SENSOR_PRIORITY_FUNC xmedia_s32 ox03f10_write_reg(xmedia_u32 dev, xmedia_u32 add
     return XMEDIA_SUCCESS;
 }

+static xmedia_void ox03f10_serdes_switch_read_i2c(xmedia_u32 dev)
+{
+    xmedia_u32 cmd;
+    xmedia_char command[128] = {0};
+    FILE* fp = XMEDIA_NULL;
+
+    switch (dev) {
+        case 0:
+            cmd = 0x0f;
+            break;
+        case 1:
+            cmd = 0x01f;
+            break;
+        case 2:
+            cmd = 0x02f;
+            break;
+        case 3:
+            cmd = 0x03f;
+            break;
+        default:
+            SENSOR_TRACE(MODULE_DBG_ERR, "Not support, please check dev[%d] param!\n", dev);
+            return;
+    }
+
+    snprintf(command, sizeof(command), "i2c_write 0x1 0x40 0x419 %d 2 1", cmd);
+    fp = popen(command, "w");
+    if (fp == XMEDIA_NULL) {
+        SENSOR_TRACE(MODULE_DBG_ERR, "popen[%s] fail\n", command);
+        return;
+    }
+
+    pclose(fp);
+
+    return;
+}
+
 SENSOR_PRIORITY_FUNC xmedia_s32 ox03f10_set_mirror_flip(xmedia_u32 dev, xmedia_bool mirror_en, xmedia_bool flip_en)
 {
     xmedia_s32 ret;
     xmedia_u32 mirror_flip_type;

+    ox03f10_serdes_switch_read_i2c(dev);
+
     ox03f10_read_reg(dev, OX03F10_REG_ADDR_MIRROR_FLIP, &mirror_flip_type);

     if (mirror_en) {

sample静态编译修改
1.sample_base.mk
@@ -22,7 +22,7 @@ GMP_LIBS += -lsample_common -llive_rtsp

 ifeq ($(SAMPLE_LIB_MODE), static)
 SAMPLE_LIBS += -L$(OUT_DIR)/lib/static
-SAMPLE_LIBS += -Wl,-Bstatic,--start-group $(GMP_LIBS) -Wl,--end-group,-Bdynamic $(SYS_LIBS)
+SAMPLE_LIBS += -static -Wl,-Bstatic,--start-group $(GMP_LIBS) $(SYS_LIBS) -Wl,--end-group

2.sample/Makefile
@@ -9,8 +9,8 @@ objects += venc
 objects += vio
 objects += ainr
 objects += vdec
-objects += audio
-objects += npu
+#objects += audio
+#objects += npu
 objects += ir

pq 替换
1.sample/scene_auto/ox03f10下替换ox03f10_linear_isp_vpss.bin(需要才替换)
2.sample/vehicle/common/sample_vehicle_media.c
sample_vcl_media_load_pqbin里面
snprintf(pqbin_path, sizeof(pqbin_path), "./ox03f10_linear_isp_vpss.bin");
改成
snprintf(pqbin_path, sizeof(pqbin_path), "/param/ox03f10_linear_isp_vpss.bin");

版本编译与烧录
1. cd sample/vehicle/quickstart_dual/quickstart_build/
2. source quickstart_build.sh
3. 烧录镜像即可

