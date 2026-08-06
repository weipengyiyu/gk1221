ifeq ($(CFG_XMEDIA_EXPORT_FLAG),)
        SDK_DIR := $(shell  cd $(CURDIR)/../../.. && /bin/pwd)
endif

include $(SDK_DIR)/build/base.mk
include $(SAMPLE_DIR)/sample_base.mk

CXX := $(TOOLCHAIN)-g++
# arm-gcc12.2.0-linux

TARGET := test_xmm

LIBS := $(SAMPLE_LIBS) $(SAMPLE_COMMON_LIB)
LIBS += -L./3rdparty/opencv/lib -lopencv_imgcodecs -lopencv_imgproc -lopencv_core
LIBS += ./3rdparty/opencv/lib/libopencv_video.a
LIBS += ./3rdparty/opencv/lib/libopencv_videoio.a
LIBS += ./3rdparty/opencv/lib/liblibpng.a
LIBS += ./3rdparty/opencv/lib/liblibjpeg-turbo.a
LIBS += ./3rdparty/opencv/lib/liblibopenjp2.a
LIBS += ./3rdparty/opencv/lib/libzlib.a

LIBS += -ldl -lpthread -lm

INCLUDES := $(SAMPLE_INCLUDES)
INCLUDES += -I./3rdparty/opencv/include
INCLUDES += -I./

CFLAGS := $(SAMPLE_CFLAGS) $(LIBS) $(INCLUDES) -g -O0

SRCS := $(wildcard ./*.c)

OBJS := $(patsubst %.c, %.o, $(SRCS))

.PHONY: all clean

all: $(OBJS)
	$(AT)$(CXX) -o $(TARGET) $^ $(CFLAGS) $(LIBS)

%.o : %.c
	$(AT)$(CXX) -c -o $@ $< $(CFLAGS)

clean:
	$(AT)rm -rf $(OBJS) $(TARGET)