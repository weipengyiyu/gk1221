ifeq ($(CFG_XMEDIA_EXPORT_FLAG),)
        SDK_DIR := $(shell  cd $(CURDIR)/../.. && /bin/pwd)
endif

include $(SDK_DIR)/build/base.mk
include $(SAMPLE_DIR)/sample_base.mk

TARGET := usb_camera

USB_VIDEO := true
USB_AUDIO := true

UVC_CFLAGS :=
UAC_CFLAGS :=

INCLUDES := $(SAMPLE_INCLUDES)

INCLUDES += -I$(SDK_DIR)/sample/usb_camera

SRCS := $(wildcard ./*.c)

ifeq ($(USB_VIDEO),true)
UVC_CFLAGS := -DUVC_COMPILE=1
INCLUDES += -I$(SDK_DIR)/sample/usb_camera/video

SRCS += $(wildcard ./video/*.c)
endif

ifeq ($(USB_AUDIO),true)
UAC_CFLAGS := -DUAC_COMPILE=1
INCLUDES += -I$(SDK_DIR)/sample/usb_camera/audio
INCLUDES += -I$(SDK_DIR)/sample/usb_camera/audio/hal
INCLUDES += -I$(SDK_DIR)/sample/usb_camera/audio/stream
INCLUDES += -I$(SDK_DIR)/sample/usb_camera/audio/alsa/install/include

UAC_CFLAGS += -L$(SDK_DIR)/sample/usb_camera/audio/alsa/install/lib

SRCS += $(wildcard ./audio/*.c)
SRCS += $(wildcard ./audio/hal/*.c)
SRCS += $(wildcard ./audio/stream/*.c)

GMP_LIBS += -lasound
endif

LIBS := $(SAMPLE_LIBS) $(SAMPLE_COMMON_LIB)

CFLAGS := $(SAMPLE_CFLAGS) $(DUG_CFLAGS) $(UVC_CFLAGS) $(UAC_CFLAGS) $(LIBS) $(INCLUDES)

OBJS := $(patsubst %.c, %.o, $(SRCS))

.PHONY: prepare all clean

all: prepare target

clean:
	$(AT)rm -rf $(OBJS) $(TARGET)

target: $(OBJS)
	$(AT)$(CC) -o $(TARGET) $^ $(CFLAGS)

%.o : %.c
	$(AT)$(CC) -c -o $@ $< $(CFLAGS)

$(OBJS): prepare

ifeq ($(USB_AUDIO),true)
prepare:
	make -C audio/alsa all

distclean: clean
	make -C audio/alsa clean
else
prepare:

endif
