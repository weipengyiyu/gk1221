ifeq ($(CFG_XMEDIA_EXPORT_FLAG),)
        SDK_DIR := $(shell  cd $(CURDIR)/../../.. && /bin/pwd)
endif

include $(SDK_DIR)/build/base.mk
include $(SAMPLE_DIR)/sample_base.mk
include $(SAMPLE_DIR)/vehicle/sample_vehicle_base.mk

LIB_NAME := libsample_vehicle_common

SDK_USR_CFLAGS += $(SAMPLE_VEHICLE_INCLUDES) $(SAMPLE_VEHICLE_COMMON_LIB) $(SAMPLE_CFLAGS) $(SAMPLE_LIBS) $(SAMPLE_COMMON_LIB) $(SAMPLE_INCLUDES) -Wno-stringop-overread

SRCS := sample_vehicle_crop.c
SRCS += sample_vehicle_gfbg.c
SRCS += sample_vehicle_media.c
SRCS += sample_vehicle_svp.c
SRCS += sample_vehicle_view.c
SRCS += sample_vehicle_serdes.c
SRCS += sample_vehicle_backlight.c
SRCS += sample_vehicle_err_recovery.c
SRCS += sample_vehicle_gui.c
SRCS += sample_vehicle_pq_load.c

include $(SDK_DIR)/build/sdk_lib_rules.mk
