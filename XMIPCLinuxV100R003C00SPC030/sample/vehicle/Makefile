ifeq ($(CFG_SDK_EXPORT_FLAG),)
    SDK_DIR := $(shell cd $(CURDIR)/../.. && /bin/pwd)
endif

include $(SDK_DIR)/build/base.mk

objects :=
objects += avm
objects += cms

objects_clean := $(addsuffix _clean, $(objects))

.PHONY: all clean prepare $(objects) $(objects_clean) common common_clean serdes serdes_clean bsp bsp_clean

all: prepare $(objects)

clean: $(objects_clean)

$(objects): serdes common bsp
	$(AT)$(MAKE) -C $@

$(objects_clean): serdes_clean common_clean bsp_clean
	$(AT)$(MAKE) -C $(patsubst %_clean, %, $@) clean

common:
	$(AT)$(MAKE) -C $(SDK_DIR)/sample/vehicle/common

common_clean:
	$(AT)$(MAKE) -C $(SDK_DIR)/sample/vehicle/common clean

serdes:
	$(AT)$(MAKE) -C $(SDK_DIR)/sample/vehicle/serdes

serdes_clean:
	$(AT)$(MAKE) -C $(SDK_DIR)/sample/vehicle/serdes clean

bsp:
	$(AT)$(MAKE) -C $(SDK_DIR)/sample/vehicle/bsp

bsp_clean:
	$(AT)$(MAKE) -C $(SDK_DIR)/sample/vehicle/bsp clean

prepare:

