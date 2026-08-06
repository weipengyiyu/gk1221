ifeq ($(CFG_SDK_EXPORT_FLAG),)
    ifneq ($(srctree),)
    KERNEL_DIR := $(srctree)
    SDK_DIR := $(shell cd $(KERNEL_DIR)/../../.. && /bin/pwd)
    else
    SDK_DIR := $(shell cd $(CURDIR)/../../../.. && /bin/pwd)
    endif
endif

include $(SDK_DIR)/build/base.mk

IR_ROOT_DRV := $(GMP_DIR)/drv/ir

MOD_NAME := xm_ir

#===============================================================================
# local variables
#===============================================================================

#配置值为y后变为--模式0，由硬件解码按键，即输出解码后的完整数据帧。#此开关仅用于测试，慎用！
CFG_IR_WORK_HARDWARE_DECODE_KEY = n

#数据码型--当IR_CFG [ir_mode]=0时有效，即CFG_IR_WORK_MODE_0 = y时有效
#0：NEC with simple repeat code 的数据格式；
#1：TC9012 的数据格式；
#2：NEC with full repeat code的数据格式；
#3：SONY 的数据格式。
CFG_IR_FORMAT = 0

CFG_IR_NEC_SUPPORT = y
CFG_IR_RC6_SUPPORT = n
CFG_IR_RC5_SUPPORT = n
CFG_IR_RSTEP_SUPPORT = n
CFG_IR_SONY_SUPPORT = n
CFG_IR_TC9012_SUPPORT = n
CFG_IR_CREDIT_SUPPORT = n
CFG_IR_XMP_SUPPORT = n

ifeq ($(CFG_IR_WORK_HARDWARE_DECODE_KEY), y)
SRCS := drivers/drv_ir_intf_hardware_decode_key.c \
        drivers/drv_ir_utils.c
SDK_KER_CFLAGS += -DIR_FORMAT=$(CFG_IR_FORMAT)
else
SRCS := drivers/drv_ir_intf.c

#### driver ####
SRCS += protocol/drv_ir_protocol_entry.c \
        drivers/drv_ir_utils.c          \

SRCS += protocol/drv_ir_polsat.c

ifeq ($(CFG_IR_NEC_SUPPORT), y)
SRCS += protocol/drv_ir_nec.o
SDK_KER_CFLAGS += -DNEC_SUPPORT
endif

ifeq ($(CFG_IR_RC6_SUPPORT), y)
SRCS += protocol/drv_ir_rc6.o
SDK_KER_CFLAGS += -DRC6_SUPPORT
endif

ifeq ($(CFG_IR_RC5_SUPPORT), y)
SRCS += protocol/drv_ir_rc5.o
SDK_KER_CFLAGS += -DRC5_SUPPORT
endif

ifeq ($(CFG_IR_RSTEP_SUPPORT), y)
SRCS += protocol/drv_ir_rstep.o
SDK_KER_CFLAGS += -DRSTEP_SUPPORT
endif

ifeq ($(CFG_IR_SONY_SUPPORT), y)
SRCS += protocol/drv_ir_sony.o
SDK_KER_CFLAGS += -DSONY_SUPPORT
endif

ifeq ($(CFG_IR_TC9012_SUPPORT), y)
SRCS += protocol/drv_ir_tc9012.o
SDK_KER_CFLAGS += -DTC9012_SUPPORT
endif

ifeq ($(CFG_IR_CREDIT_SUPPORT), y)
SRCS += protocol/drv_ir_credit.o
SDK_KER_CFLAGS += -DCREDIT_SUPPORT
endif

ifeq ($(CFG_IR_XMP_SUPPORT), y)
SRCS += protocol/drv_ir_xmp.o
SDK_KER_CFLAGS += -DXMP_SUPPORT
endif

endif # CFG_IR_WORK_HARDWARE_DECODE_KEY

SDK_KER_CFLAGS += -I$(IR_ROOT_DRV)/drivers
SDK_KER_CFLAGS += -I$(IR_ROOT_DRV)/include
SDK_KER_CFLAGS += -I$(GMP_DIR)/include
SDK_KER_CFLAGS += -I$(GMP_DIR)/drv/osal/include
SDK_KER_CFLAGS += -I$(GMP_DIR)/drv/include
SDK_KER_CFLAGS += -I$(GMP_DIR)/usr/include

SDK_KER_CFLAGS += -DUSER_BIT_32 -DKERNEL_BIT_32 -Wno-date-time -D_GNU_SOURCE
SDK_KER_CFLAGS += -DAMP_NONSECURE_VERSION -DXMEDIA_PROC_SUPPORT

$(info $(SDK_KER_CFLAGS))
$(info $(SRCS))

include $(SDK_DIR)/build/sdk_ko_rules.mk


