ifeq ($(CFG_XMEDIA_EXPORT_FLAG),)
        SDK_DIR := $(shell  cd $(CURDIR)/../../ && /bin/pwd)
endif

include $(SDK_DIR)/build/base.mk
include $(SDK_DIR)/sample/aov/aov_base.mk

INCLUDES := -I$(SDK_DIR)/sample/aov/
INCLUDES += -I$(SDK_DIR)/sample/aov/media_comm
INCLUDES += -I$(SDK_DIR)/sample/aov/aov_comm
INCLUDES += $(SAMPLE_INCLUDES)

LIBS := $(SAMPLE_LIBS)

TARGET:= sample_aov

CFLAGS := $(SAMPLE_CFLAGS) $(LIBS) $(INCLUDES)

SRCS := $(wildcard ./aov_main.c)
SRCS += $(wildcard ./aov_media.c)
SRCS += $(wildcard ./media_comm/media_comm.c)
SRCS += $(wildcard ./aov_comm/periph_comm.c)

OBJS := $(patsubst %.c, %.o, $(SRCS))


.PHONY: all clean

all: $(OBJS)
	$(AT)$(CC) -o $(TARGET) $^ $(CFLAGS)
	$(AT)$(STRIP) $(TARGET)

%.o : %.c
	$(AT)$(CC) -c -o $@ $< $(CFLAGS)

clean:
	$(AT)rm -rf $(OBJS) $(TARGET)