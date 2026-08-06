ifeq ($(CFG_XMEDIA_EXPORT_FLAG),)
        SDK_DIR := $(shell  cd $(CURDIR)/../.. && /bin/pwd)
endif

include $(SDK_DIR)/build/base.mk
include $(SAMPLE_DIR)/sample_base.mk

TARGET := uvc_app

UVC_ENABLE := true
UAC_ENABLE := false

UVC_CFLAGS :=
UAC_CFLAGS :=

INCLUDES := $(SAMPLE_INCLUDES)

INCLUDES += -I$(SDK_DIR)/sample/uvc_app
INCLUDES += -I$(SDK_DIR)/sample/uvc_app/debug
INCLUDES += -I$(SDK_DIR)/sample/uvc_app/common

DUG_CFLAGS := -DDEBUG_LEVEL=3
#DUG_CFLAGS += -DPRINT_COLOR_ON=1
#DUG_CFLAGS += -DDUMP_STREAM_DATA=1

SRCS := $(wildcard ./*.c)
SRCS += $(wildcard ./common/*.c)
SRCS += $(wildcard ./debug/*.c)

ifeq ($(UVC_ENABLE),true)
UVC_CFLAGS := -DUVC_COMPILE=1
INCLUDES += -I$(SDK_DIR)/sample/uvc_app/video
INCLUDES += -I$(SDK_DIR)/sample/uvc_app/video/hal
INCLUDES += -I$(SDK_DIR)/sample/uvc_app/video/stream
INCLUDES += -I$(SDK_DIR)/sample/uvc_app/video/hal/uapi

SRCS += $(wildcard ./video/*.c)
SRCS += $(wildcard ./video/hal/*.c)
SRCS += $(wildcard ./video/stream/*.c)
endif

ifeq ($(UAC_ENABLE),true)
UAC_CFLAGS := -DUAC_COMPILE=1
INCLUDES += -I$(SDK_DIR)/sample/uvc_app/audio
INCLUDES += -I$(SDK_DIR)/sample/uvc_app/audio/hal
INCLUDES += -I$(SDK_DIR)/sample/uvc_app/audio/stream
INCLUDES += -I$(SDK_DIR)/sample/uvc_app/audio/alsa/install/include

UAC_CFLAGS += -L$(SDK_DIR)/sample/uvc_app/audio/alsa/install/lib

SRCS += $(wildcard ./audio/*.c)
SRCS += $(wildcard ./audio/hal/*.c)
SRCS += $(wildcard ./audio/stream/*.c)

GMP_LIBS += -lasound
endif

LIBS := $(SAMPLE_LIBS) $(SAMPLE_COMMON_LIB)

CFLAGS := $(SAMPLE_CFLAGS) $(DUG_CFLAGS) $(UVC_CFLAGS) $(UAC_CFLAGS) $(LIBS) $(INCLUDES)

OBJS := $(patsubst %.c, %.o, $(SRCS))

.PHONY: all clean prepare

all: prepare target

clean:
	$(AT)rm -rf $(OBJS) $(TARGET)

target: $(OBJS)
	$(AT)$(CC) -o $(TARGET) $^ $(CFLAGS)

%.o : %.c
	$(AT)$(CC) -c -o $@ $< $(CFLAGS)

$(OBJS): prepare

ifeq ($(UAC_ENABLE),true)
prepare:
	make -C audio/alsa all

distclean: clean
	make -C audio/alsa clean
else
prepare:

endif

