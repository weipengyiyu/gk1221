
SAMPLE_LIB_MODE := static

SAMPLE_INCLUDES := -I$(SDK_DIR)/source/gmp/include \
		   -I$(SDK_DIR)/source/gmp/modules/osal/include \
		   -I$(SDK_DIR)/source/gmp/usr/include \
		   -I$(SDK_DIR)/sample/common \
		   -I$(SDK_DIR)/source/gmp/usr/common/include \
		   -I$(SDK_DIR)/source/gmp/drv/osal/include

SYS_LIBS := -lpthread -lm -lc -lrt -ldl -lstdc++

# gmp base
GMP_LIBS := -lxmedia_venc -lxmedia_vdec -lxmedia_vpss -lxmedia_region -lxmedia_vi -lxmedia_vo -lxmedia_vgs -lxmedia_ir -lxmedia_common -lxmedia_mcf -lxmedia_tde -lxmedia_cl -lxmedia_npu
GMP_LIBS += -lxmedia_audio -lxmedia_audio_vqe -lxmedia_audio_vqe_sv_npu_bcd -lxmedia_audio_vqe_sv2_3a -lxmedia_audio_vqe_sv3_3a -lxmedia_audio_vqe_sv_dereverb -lxmedia_audio_vqe_sv2_bf -lxmedia_audio_vqe_sv1_3a -lxmedia_audio_vqe_sv_vad -lxmedia_audio_vqe_sv_hpf -lxmedia_audio_vqe_sv_gain -lxmedia_audio_vqe_sv_wns -lxmedia_audio_vqe_sv_eq -lxmedia_audio_vqe_sv_ssl -lxmedia_audio_vqe_sv_ved -lxmedia_audio_vqe_sv_npu_gbd -lxmedia_audio_vqe_res -lxmedia_audio_vqe_sv_common \
-lxmedia_audio_aac_common -lxmedia_audio_aac_dec -lxmedia_audio_aac_enc -lxmedia_audio_mp3_dec -lxmedia_audio_mp3_enc -lxmedia_audio_adpcm_codec -lxmedia_audio_g711_codec -lxmedia_audio_g726_codec \
-lxmedia_isp -lxmedia_ae -lxmedia_awb -lxmedia_flatcc -lxmedia_audio_lpcm_codec -lxmedia_cipher -lxmedia_ive
GMP_LIBS += -lsns_sc8238 -lsns_gc2053 -lsns_gc2099 -lsns_os08a20 -lsns_os04a10 -lsns_os04c10 -lsns_os05a10 -lsns_sc850sl -lsns_sc530ai -lsns_sc200ai -lsns_sc500ai -lsns_sc450ai -lsns_gc4663 \
-lsns_gc8613 -lsns_os02k10 -lsns_imx678 -lsns_sc3338 -lsns_imx307 -lsns_gc5603 -lsns_ox03f10 -lsns_sc4336 -lsns_sc485sl -lsns_ox05b1s -lsns_imx415 -lsns_os04j10 -lsns_sc202cs \
-lsns_gc2083 -lsns_cv8001 -lsns_sc235hai -lsns_sc835hai -lsns_imx378 -lsns_sc2331 -lsns_os08e10 -lsns_sc2337p -lsns_sc465sl -lsns_mis40h1 -lsns_ov12890 -lsns_gc4602 -lsns_imx766 -lsns_imx664 -lsns_imx258 -lsns_imx728 \
-lsns_ox03c10  -lsns_imx728

GMP_LIBS += -lsample_common -llive_rtsp

ifeq ($(SAMPLE_LIB_MODE), static)
SAMPLE_LIBS += -L$(OUT_DIR)/lib/static
SAMPLE_LIBS += -Wl,-Bstatic,--start-group $(GMP_LIBS) -Wl,--end-group,-Bdynamic $(SYS_LIBS)

else ifeq ($(SAMPLE_LIB_MODE), share)
SAMPLE_LIBS += -L$(OUT_DIR)/lib/share
SAMPLE_LIBS += -Wl,--start-group $(GMP_LIBS) $(SYS_LIBS) -Wl,--end-group
endif

SAMPLE_COMMON_LIB := -L$(SDK_DIR)/sample/common

SAMPLE_CFLAGS := $(SDK_USR_CFLAGS)
SAMPLE_CFLAGS += -I $(SAMPLE_DIR)/live_rtsp_server/include
SAMPLE_CFLAGS += -I $(SAMPLE_DIR)/npu/demo_ai/common/lib/capability_set_parse_yz
SAMPLE_CFLAGS += -DUSER_BIT_32 -DKERNEL_BIT_32 -Wno-date-time -D_GNU_SOURCE
SAMPLE_CFLAGS += -DACODEC_TYPE_INNER -DVQE_USE_STATIC_MODULE_REGISTER -DAAC_USE_STATIC_MODULE_REGISTER -DAAC_HAVE_SBR_LIB -DCHIPSET=$(CHIPSET)

# OMNIVISION_OX03C10_MIPI_2M_30FPS_12BIT_BUILT_IN
# SONY_imx728_MIPI_2M_30FPS_12BIT_BUILT_IN
SENSOR0_TYPE := OMNIVISION_OX03C10_MIPI_2M_30FPS_12BIT_BUILT_IN
SENSOR1_TYPE := OMNIVISION_OS08A20_MIPI_8M_30FPS_10BIT
SENSOR2_TYPE := OMNIVISION_OS08A20_MIPI_8M_30FPS_10BIT
SENSOR3_TYPE := SMART_SC530AI_MIPI_5M_4L_30FPS_10BIT
SENSOR4_TYPE := SMART_SC450AI_MIPI_4M_30FPS_10BIT

SAMPLE_CFLAGS += -DSENSOR0_TYPE=$(SENSOR0_TYPE)
SAMPLE_CFLAGS += -DSENSOR1_TYPE=$(SENSOR1_TYPE)
SAMPLE_CFLAGS += -DSENSOR2_TYPE=$(SENSOR2_TYPE)
SAMPLE_CFLAGS += -DSENSOR3_TYPE=$(SENSOR3_TYPE)
SAMPLE_CFLAGS += -DSENSOR4_TYPE=$(SENSOR4_TYPE)

#SCREEN0_TYPE := MICROTECH_MTF050_LCD_800X480
SCREEN0_TYPE := SATOZ_SAT935_MIPI_800X1280_RGB8888_24BIT
SCREEN1_TYPE := MICROTECH_MTF101_FS16_LVDS_1280X800_RGB888_24BIT
SCREEN2_TYPE := VIRTUAL_SCREEN_MIPI_3840X2160P30
SAMPLE_CFLAGS += -DSCREEN0_TYPE=$(SCREEN0_TYPE) -DSCREEN1_TYPE=$(SCREEN1_TYPE) -DSCREEN2_TYPE=$(SCREEN2_TYPE)

