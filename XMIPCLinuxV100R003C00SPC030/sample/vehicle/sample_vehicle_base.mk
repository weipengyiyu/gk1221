SAMPLE_VEHICLE_LIB_MODE := static

VEHICLE_DIR = $(SDK_DIR)/sample/vehicle

SAMPLE_VEHICLE_INCLUDES := -I$(VEHICLE_DIR)/common
SAMPLE_VEHICLE_INCLUDES += -I$(VEHICLE_DIR)/serdes/common
SAMPLE_VEHICLE_INCLUDES += -I$(VEHICLE_DIR)/bsp
SAMPLE_VEHICLE_INCLUDES += -I$(VEHICLE_DIR)/serdes/xm/des
SAMPLE_VEHICLE_INCLUDES += -I$(VEHICLE_DIR)/serdes/xm/ser
SAMPLE_VEHICLE_INCLUDES += -I$(VEHICLE_DIR)/serdes/max
SAMPLE_VEHICLE_INCLUDES += -I$(SDK_DIR)/source/gmp/drv/fb/include
SAMPLE_VEHICLE_INCLUDES += -I$(VEHICLE_DIR)/third_party/lvgl/include
SAMPLE_VEHICLE_INCLUDES += -I$(VEHICLE_DIR)/third_party/lvgl/include/lv_drivers
SAMPLE_VEHICLE_INCLUDES += -I$(VEHICLE_DIR)/third_party/lvgl/include/lvgl/src

SAMPLE_VEHICLE_LIB := -llvgl -lsample_vehicle_common -lserdes_common -lserdes_des -lserdes_ser -lserdes_max -lxmedia_svp
SAMPLE_VEHICLE_LIB += -lsample_vehicle_bsp

ifeq ($(SAMPLE_VEHICLE_LIB_MODE), static)
SAMPLE_VEHICLE_COMMON_LIB += -L$(OUT_DIR)/lib/static -L$(VEHICLE_DIR)/third_party/lvgl/lib
SAMPLE_VEHICLE_COMMON_LIB += -Wl,-Bstatic,--start-group $(SAMPLE_VEHICLE_LIB) -Wl,--end-group,-Bdynamic

else ifeq ($(SAMPLE_VEHICLE_LIB_MODE), share)
SAMPLE_VEHICLE_COMMON_LIB += -L$(OUT_DIR)/lib/share
SAMPLE_VEHICLE_COMMON_LIB += -Wl,--start-group $(SAMPLE_VEHICLE_LIB) -Wl,--end-group
endif
