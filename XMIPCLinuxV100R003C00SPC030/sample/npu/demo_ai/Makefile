ifeq ($(CFG_XMEDIA_EXPORT_FLAG),)
    SDK_DIR := $(shell  cd $(CURDIR)/../../.. && /bin/pwd)
endif

include $(SDK_DIR)/build/base.mk
include $(SAMPLE_DIR)/sample_base.mk
#$(info '$(TOOLCHAIN)' )

CPP := $(TOOLCHAIN)-g++

TARGET := demo_ai

LIBS := -lxmedia_svp $(SAMPLE_LIBS)

INCLUDES := $(SAMPLE_INCLUDES)
INCLUDES += -I./common/lib/ffmpeg/include
INCLUDES += -I./common
INCLUDES += -I./common/font
INCLUDES += -I./common/data_base
INCLUDES += -I./common/data_base/include
INCLUDES += -I./common/lib/opencv/include
INCLUDES += -I./common/lib/include

ifeq ($(TOOLCHAIN),arm-gcc12.2.0-linux)
	LIBS += -L./common/lib/ffmpeg/arm-gcc12.2.0-linux-gnueabi -lavformat -lavcodec -lavutil -lswscale -lswresample -lmp4v2
	LIBS += -L./common/lib/cjson/arm-gcc12.2.0-linux-gnueabi -lcjson
	LIBS += -L./common/lib/SQLite/$(TOOLCHAIN) -lsqlite3
    LIBS += -L./common/lib/opencv/arm-gcc12.2.0-linux-gnueabi -lopencv_calib3d -lopencv_imgproc -lopencv_features2d \
            -lopencv_core -lopencv_flann -lzlib
	LIBS += -L./common/lib/lib -lss_sync -liniparser -lmp4_demux 
endif

INCLUDES += -I./common/lib/mp4_ffmpeg
INCLUDES += -I./common/lib/mp4_ffmpeg/record
INCLUDES += -I./common/lib/mp4_ffmpeg/record/mux_demux
INCLUDES += -I./common/lib/mp4_ffmpeg/record/storage_management
INCLUDES += -I./common/lib/mp4_ffmpeg/dataBuffer
INCLUDES += -I./common/lib/capability_set_parse_yz

CFLAGS := $(SAMPLE_CFLAGS) $(LIBS) $(INCLUDES) -Os -ffunction-sections -fdata-sections -Wl,--gc-sections
CFLAGS += -DUSE_OSD
# CFLAGS += -DADD_LANE
CFLAGS += -DMP4_RECORD
#CFLAGS += -DDEBUG_TIME
#CFLAGS += -DCHECK_SMVENC
#CFLAGS += -DADD_NVM

SRCS := $(wildcard ./*.c)
SRCS += $(wildcard ./common/data_base/*.c)
SRCS += $(wildcard ./common/font/*.c)
SRCS += $(wildcard ./common/lib/mp4_ffmpeg/dataBuffer/*.c)
SRCS += $(wildcard ./common/lib/mp4_ffmpeg/record/*.c)
SRCS += $(wildcard ./common/lib/mp4_ffmpeg/record/storage_management/*.c)
SRCS += $(wildcard ./common/lib/capability_set_parse_yz/*.c)
CPP_SRCS := $(wildcard ./common/*.cpp)

OBJS := $(patsubst %.c, %.o, $(SRCS))
CPP_OBJS := $(patsubst %.cpp, %.o, $(CPP_SRCS))
.PHONY: all clean

all: $(OBJS) $(CPP_OBJS)
	$(AT)$(CC) -o $(TARGET) $^ $(CFLAGS)
	@echo "Copying demo_ai from sample/npu/demo_ai/demo_ai to ../board/jmapp/"
	@if [ -e "$(SDK_DIR)/sample/npu/demo_ai/demo_ai" ]; then \
		if [ -e "$(SDK_DIR)/../board/jmapp/demo_ai" ]; then \
			rm -rf "$(SDK_DIR)/../board/jmapp/demo_ai"; \
		fi; \
		cp $(SDK_DIR)/sample/npu/demo_ai/demo_ai $(SDK_DIR)/../board/jmapp/; \
		cp $(SDK_DIR)/sample/npu/demo_ai/config_1221.ini $(SDK_DIR)/../board/jmapp/config_1221.ini; \
		echo "demo_ai copied successfully"; \
	fi
# 	@echo "Copying ko from $(SDK_KO_DIR) to $(JMAPP_SRC_DIR)/lib "
# 	@if [ -e "$(SDK_KO_DIR)" ]; then \
# 		if [ -e "$(JMAPP_SRC_DIR)/lib/ko" ]; then \
# 			rm -rf "$(JMAPP_SRC_DIR)/lib/ko"; \
# 		fi; \
# 		cp -rf $(SDK_KO_DIR) $(JMAPP_SRC_DIR)/lib; \
# 		echo "lib ko copied successfully"; \
# 	fi

	@echo "=== start build jmapp_image target ==="
	@echo "cur time: $(shell date)"
	@echo "out folder: $(XM_JMAPP_IMAGE_DIR)"
	@echo "src dir: $(JMAPP_SRC_DIR)"
	@echo "would general img: $(JMAPP_YAFFS2_IMAGE)"
	@echo "check tools exist: $(MKYAFFS)"
	@if [ -x "$(MKYAFFS)" ]; then \
		echo "tool $(MKYAFFS) exist "; \
	else \
		echo "err: tools $(MKYAFFS) not exist or not execual"; \
		exit 1; \
	fi
	@if [ -d "$(JMAPP_SRC_DIR)" ]; then \
		echo "src dir $(JMAPP_SRC_DIR) exist"; \
		echo "src dir files count: $$(find $(JMAPP_SRC_DIR) -type f | wc -l)"; \
		echo "src dir sizes: $$(du -sh $(JMAPP_SRC_DIR) | cut -f1)"; \
	else \
		echo "warring: src dir $(JMAPP_SRC_DIR) not exist or null"; \
	fi
	##$(AT)$(MAKE) -f $(SDK_DIR)/build/rootfs_image.mk $(JMAPP_YAFFS2_IMAGE)
	@echo "=== jmapp_image target gerneral finish ==="
	@echo "general img:"
	@for img in $(JMAPP_YAFFS2_IMAGE); do \
		if [ -f "$$img" ]; then \
			echo "  $$img ($$(ls -lh $$img | awk '{print $$5}'))"; \
		else \
			echo "  $$img (not exist)"; \
		fi; \
	done


$(OBJS) : %.o: %.c
	$(AT)$(CC) -c -o $@ $< $(CFLAGS)

$(CPP_OBJS) : %.o: %.cpp
	$(AT)$(CPP) -c -o $@ $< $(CFLAGS)

clean:
	$(AT)rm -rf $(OBJS) $(CPP_OBJS) $(TARGET)
	$(AT)rm -vf $(JMAPP_YAFFS2_IMAGE)
	$(AT)rm -rf $(XM_JMAPP_IMAGE_DIR)	