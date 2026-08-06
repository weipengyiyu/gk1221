ifeq ($(CFG_XMEDIA_EXPORT_FLAG),)
    SDK_DIR := $(shell  cd $(CURDIR)/../../../.. && /bin/pwd)
endif

include $(SDK_DIR)/build/base.mk

LIB_NAME := libserdes_common

SDK_USR_CFLAGS += -I$(CURDIR)

SRCS += $(wildcard ./*.c)

include $(SDK_DIR)/build/sdk_lib_rules.mk

