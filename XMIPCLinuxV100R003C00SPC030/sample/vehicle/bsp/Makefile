ifeq ($(CFG_XMEDIA_EXPORT_FLAG),)
        SDK_DIR := $(shell  cd $(CURDIR)/../../.. && /bin/pwd)
endif

include $(SDK_DIR)/build/base.mk
include $(SAMPLE_DIR)/sample_base.mk
include $(SAMPLE_DIR)/vehicle/sample_vehicle_base.mk

LIB_NAME := libsample_vehicle_bsp

SDK_USR_CFLAGS += $(SAMPLE_VEHICLE_INCLUDES) -Wno-stringop-overread

SRCS := pwm.c
#SRCS += gpio.c
#SRCS += i2c.c

include $(SDK_DIR)/build/sdk_lib_rules.mk
