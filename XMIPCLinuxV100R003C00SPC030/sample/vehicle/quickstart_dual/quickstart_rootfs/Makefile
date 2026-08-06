ifeq ($(CFG_XMEDIA_EXPORT_FLAG),)
        SDK_DIR := $(shell  cd $(CURDIR)/../../../.. && /bin/pwd)
endif

include $(SDK_DIR)/build/base.mk
include $(SAMPLE_DIR)/sample_base.mk
include $(SAMPLE_DIR)/vehicle/sample_vehicle_base.mk

TARGET := quickstart_rootfs

LIBS :=  $(SAMPLE_VEHICLE_COMMON_LIB) $(SAMPLE_LIBS) $(SAMPLE_COMMON_LIB)

INCLUDES := $(SAMPLE_VEHICLE_INCLUDES) $(SAMPLE_INCLUDES)

CFLAGS := $(SAMPLE_CFLAGS) $(LIBS) $(INCLUDES) -Wl,--gc-sections

SRCS := $(wildcard ./*.c)

OBJS := $(patsubst %.c, %.o, $(SRCS))

.PHONY: all clean

all: $(OBJS)
	$(AT)$(CC) -o $(TARGET) $^ $(CFLAGS)
	$(AT)$(STRIP) $(TARGET)

%.o : %.c
	$(AT)$(CC) -c -o $@ $< $(CFLAGS)

clean:
	$(AT)rm -rf $(OBJS) $(TARGET)