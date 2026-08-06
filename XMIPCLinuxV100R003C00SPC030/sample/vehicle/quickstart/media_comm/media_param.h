#ifndef __MEDIA_PARAM_H__
#define __MEDIA_PARAM_H__

#include "media_comm.h"


/****************************************************
***************support sensor list*******************
GALAXYCORE_GC8613_MIPI_8M_30FPS_14BIT
SMART_SC3338_MIPI_3M_30FPS_10BIT
*****************************************************/

#ifdef GALAXYCORE_GC8613_MIPI_8M_30FPS_14BIT
static xmedia_isp_config MEDIA_COMM_ISP_CFG_SENSOR0 = {
    .fps = 30,
    .size = {
        .width = 3840,
        .height = 2160,
    },
    .bayer_fmt = XMEDIA_VIDEO_BAYER_FMT_BGGR,
    .pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_RAW,
    .wdr_mode = XMEDIA_VIDEO_WDR_MODE_NONE,
    .mode_config = {
        .work_mode = XMEDIA_ISP_WORK_MODE_MASTER,
        .master_mode = {
            .blend_stat_enable = XMEDIA_FALSE,
            .slave_num = 0,
        },
    },
};

static xmedia_vi_dev_config MEDIA_COMM_VI_DEV_CFG_SENSOR0  = {
    .intf_type = XMEDIA_INTF_TYPE_MIPI_CSI,
    .mipi_attr = {
        .input_data_type = XMEDIA_INTF_MIPI_CSI_DATA_TYPE_RAW_14BIT,
        .lane_mode = XMEDIA_VI_MIPI_LANE_DIVIDE_MODE_4_LANE,
        .wdr_format = XMEDIA_VIDEO_WDR_FMT_NONE,
    },
};

static xmedia_vi_pipe_config MEDIA_COMM_VI_PIPE_CFG_SENSOR0  = {
    .bit_width = XMEDIA_VIDEO_DATA_WIDTH_14,
    .compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE,
    .frm_rate_ctrl = {
        .src_frm_rate = -1,
        .dst_frm_rate = -1,
    },
    .isp_bypass = XMEDIA_FALSE,
    .pipe_bypass_mode = XMEDIA_VI_PIPE_BYPASS_NONE,
    .pix_fmt = XMEDIA_VIDEO_PIXEL_FMT_RAW,
    .gdc_en = XMEDIA_FALSE, //default false
    .in_size = {
        .width = 3840,
        .height = 2160,
    },
    .bnr_attr = {
        .bnr_en = XMEDIA_TRUE,
        .compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_LINE,
    },
};

static xmedia_vi_chn_config MEDIA_COMM_VI_CHN_CFG_SENSOR0  = {
    .compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE,
    .dynamic_range = XMEDIA_VIDEO_DYNAMIC_RANGE_SDR,
    .flip_en = XMEDIA_FALSE,
    .mirror_en = XMEDIA_FALSE,
    .pix_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420,
    .video_fmt = XMEDIA_VIDEO_FMT_LINEAR,
    .depth = 0,
    .frm_rate_ctrl = {
        .src_frm_rate = -1,
        .dst_frm_rate = -1,
    },
    .out_size = {
        .width = 3840,
        .height = 2160,
    },
};
#endif

#ifdef SMART_SC3338_MIPI_3M_30FPS_10BIT
static xmedia_isp_config MEDIA_COMM_ISP_CFG_SENSOR0 = {
    .fps = 30,
    .size = {
        .width = 2304,
        .height = 1296,
    },
    .bayer_fmt = XMEDIA_VIDEO_BAYER_FMT_BGGR,
    .pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_RAW,
    .wdr_mode = XMEDIA_VIDEO_WDR_MODE_NONE,
    .mode_config = {
        .work_mode = XMEDIA_ISP_WORK_MODE_MASTER,
        .master_mode = {
            .blend_stat_enable = XMEDIA_FALSE,
            .slave_num = 0,
        },
    },
};

static xmedia_vi_dev_config MEDIA_COMM_VI_DEV_CFG_SENSOR0 = {
    .intf_type = XMEDIA_INTF_TYPE_MIPI_CSI,
    .mipi_attr = {
        .input_data_type = XMEDIA_INTF_MIPI_CSI_DATA_TYPE_RAW_10BIT,
        .lane_mode = XMEDIA_VI_MIPI_LANE_DIVIDE_MODE_2_LANE,
        .wdr_format = XMEDIA_VIDEO_WDR_FMT_NONE,
    },
};

static xmedia_vi_pipe_config MEDIA_COMM_VI_PIPE_CFG_SENSOR0 = {
    .bit_width = XMEDIA_VIDEO_DATA_WIDTH_10,
    .compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE,
    .frm_rate_ctrl = {
        .src_frm_rate = -1,
        .dst_frm_rate = -1,
    },
    .isp_bypass = XMEDIA_FALSE,
    .pipe_bypass_mode = XMEDIA_VI_PIPE_BYPASS_NONE,
    .pix_fmt = XMEDIA_VIDEO_PIXEL_FMT_RAW,
    .gdc_en = XMEDIA_FALSE, //default false
    .in_size = {
        .width = 2304,
        .height = 1296,
    },
    .bnr_attr = {
        .bnr_en = XMEDIA_TRUE,
        .compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_LINE,
    },
};

static xmedia_vi_chn_config MEDIA_COMM_VI_CHN_CFG_SENSOR0 = {
    .compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE,
    .dynamic_range = XMEDIA_VIDEO_DYNAMIC_RANGE_SDR,
    .flip_en = XMEDIA_FALSE,
    .mirror_en = XMEDIA_FALSE,
    .pix_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420,
    .video_fmt = XMEDIA_VIDEO_FMT_LINEAR,
    .depth = 0,
    .frm_rate_ctrl = {
        .src_frm_rate = -1,
        .dst_frm_rate = -1,
    },
    .out_size = {
        .width = 2304,
        .height = 1296,
    },
};
#endif

#ifdef OMNIVISION_OS08A20_MIPI_8M_30FPS_10BIT
static xmedia_isp_config MEDIA_COMM_ISP_CFG_SENSOR0 = {
    .fps = 30,
    .size = {
        .width = 3840,
        .height = 2160,
    },
    .bayer_fmt = XMEDIA_VIDEO_BAYER_FMT_BGGR,
    .pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_RAW,
    .wdr_mode = XMEDIA_VIDEO_WDR_MODE_NONE,
    .mode_config = {
        .work_mode = XMEDIA_ISP_WORK_MODE_MASTER,
        .master_mode = {
            .blend_stat_enable = XMEDIA_FALSE,
            .slave_num = 0,
        },
    },
};

static xmedia_vi_dev_config MEDIA_COMM_VI_DEV_CFG_SENSOR0 = {
    .intf_type = XMEDIA_INTF_TYPE_MIPI_CSI,
    .mipi_attr = {
        .input_data_type = XMEDIA_INTF_MIPI_CSI_DATA_TYPE_RAW_10BIT,
        .lane_mode = XMEDIA_VI_MIPI_LANE_DIVIDE_MODE_4_LANE,
        .wdr_format = XMEDIA_VIDEO_WDR_FMT_NONE,
    },
};

static xmedia_vi_pipe_config MEDIA_COMM_VI_PIPE_CFG_SENSOR0 = {
    .bit_width = XMEDIA_VIDEO_DATA_WIDTH_10,
    .compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE,
    .frm_rate_ctrl = {
        .src_frm_rate = -1,
        .dst_frm_rate = -1,
    },
    .isp_bypass = XMEDIA_FALSE,
    .pipe_bypass_mode = XMEDIA_VI_PIPE_BYPASS_NONE,
    .pix_fmt = XMEDIA_VIDEO_PIXEL_FMT_RAW,
    .gdc_en = XMEDIA_FALSE, //default false
    .in_size = {
        .width = 3840,
        .height = 2160,
    },
    .bnr_attr = {
        .bnr_en = XMEDIA_TRUE,
        .compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_LINE,
    },
};

static xmedia_vi_chn_config MEDIA_COMM_VI_CHN_CFG_SENSOR0 = {
    .compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE,
    .dynamic_range = XMEDIA_VIDEO_DYNAMIC_RANGE_SDR,
    .flip_en = XMEDIA_FALSE,
    .mirror_en = XMEDIA_FALSE,
    .pix_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420,
    .video_fmt = XMEDIA_VIDEO_FMT_LINEAR,
    .depth = 0,
    .frm_rate_ctrl = {
        .src_frm_rate = -1,
        .dst_frm_rate = -1,
    },
    .out_size = {
        .width = 3840,
        .height = 2160,
    },
};


#endif

#ifdef GALAXYCORE_GC2053_MIPI_2M_30FPS_10BIT

static xmedia_isp_config MEDIA_COMM_ISP_CFG_SENSOR0 = {
    .fps = 30,
    .size = {
        .width = 1920,
        .height = 1080,
    },
    .bayer_fmt = XMEDIA_VIDEO_BAYER_FMT_BGGR,
    .pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_RAW,
    .wdr_mode = XMEDIA_VIDEO_WDR_MODE_NONE,
    .mode_config = {
        .work_mode = XMEDIA_ISP_WORK_MODE_MASTER,
        .master_mode = {
            .blend_stat_enable = XMEDIA_FALSE,
            .slave_num = 0,
        },
    },
};

static xmedia_vi_dev_config MEDIA_COMM_VI_DEV_CFG_SENSOR0 = {
    .intf_type = XMEDIA_INTF_TYPE_MIPI_CSI,
    .mipi_attr = {
        .input_data_type = XMEDIA_INTF_MIPI_CSI_DATA_TYPE_RAW_10BIT,
        .lane_mode = XMEDIA_VI_MIPI_LANE_DIVIDE_MODE_2_LANE,
        .wdr_format = XMEDIA_VIDEO_WDR_FMT_NONE,
    },
};

static xmedia_vi_pipe_config MEDIA_COMM_VI_PIPE_CFG_SENSOR0 = {
    .bit_width = XMEDIA_VIDEO_DATA_WIDTH_10,
    .compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE,
    .frm_rate_ctrl = {
        .src_frm_rate = -1,
        .dst_frm_rate = -1,
    },
    .isp_bypass = XMEDIA_FALSE,
    .pipe_bypass_mode = XMEDIA_VI_PIPE_BYPASS_NONE,
    .pix_fmt = XMEDIA_VIDEO_PIXEL_FMT_RAW,
    .gdc_en = XMEDIA_FALSE, //default false
    .in_size = {
        .width = 1920,
        .height = 1080,
    },
    .bnr_attr = {
        .bnr_en = XMEDIA_TRUE,
        .compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_LINE,
    },
};

static xmedia_vi_chn_config MEDIA_COMM_VI_CHN_CFG_SENSOR0 = {
    .compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE,
    .dynamic_range = XMEDIA_VIDEO_DYNAMIC_RANGE_SDR,
    .flip_en = XMEDIA_FALSE,
    .mirror_en = XMEDIA_FALSE,
    .pix_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420,
    .video_fmt = XMEDIA_VIDEO_FMT_LINEAR,
    .depth = 0,
    .frm_rate_ctrl = {
        .src_frm_rate = -1,
        .dst_frm_rate = -1,
    },
    .out_size = {
        .width = 1920,
        .height = 1080,
    },
};

#endif

#ifdef SMART_SC450AI_MIPI_4M_30FPS_10BIT

static xmedia_isp_config MEDIA_COMM_ISP_CFG_SENSOR0 = {
    .fps = 30,
    .size = {
        .width = 2560,
        .height = 1440,
    },
    .bayer_fmt = XMEDIA_VIDEO_BAYER_FMT_BGGR,
    .pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_RAW,
    .wdr_mode = XMEDIA_VIDEO_WDR_MODE_NONE,
    .mode_config = {
        .work_mode = XMEDIA_ISP_WORK_MODE_MASTER,
        .master_mode = {
            .blend_stat_enable = XMEDIA_FALSE,
            .slave_num = 0,
        },
    },
};

static xmedia_vi_dev_config MEDIA_COMM_VI_DEV_CFG_SENSOR0 = {
    .intf_type = XMEDIA_INTF_TYPE_MIPI_CSI,
    .mipi_attr = {
        .input_data_type = XMEDIA_INTF_MIPI_CSI_DATA_TYPE_RAW_10BIT,
        .lane_mode = XMEDIA_VI_MIPI_LANE_DIVIDE_MODE_2_LANE,
        .wdr_format = XMEDIA_VIDEO_WDR_FMT_NONE,
    },
};

static xmedia_vi_pipe_config MEDIA_COMM_VI_PIPE_CFG_SENSOR0 = {
    .bit_width = XMEDIA_VIDEO_DATA_WIDTH_10,
    .compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE,
    .frm_rate_ctrl = {
        .src_frm_rate = -1,
        .dst_frm_rate = -1,
    },
    .isp_bypass = XMEDIA_FALSE,
    .pipe_bypass_mode = XMEDIA_VI_PIPE_BYPASS_NONE,
    .pix_fmt = XMEDIA_VIDEO_PIXEL_FMT_RAW,
    .gdc_en = XMEDIA_FALSE, //default false
    .in_size = {
        .width = 2560,
        .height = 1440,
    },
    .bnr_attr = {
        .bnr_en = XMEDIA_TRUE,
        .compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_LINE,
    },
};

static xmedia_vi_chn_config MEDIA_COMM_VI_CHN_CFG_SENSOR0 = {
    .compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE,
    .dynamic_range = XMEDIA_VIDEO_DYNAMIC_RANGE_SDR,
    .flip_en = XMEDIA_FALSE,
    .mirror_en = XMEDIA_FALSE,
    .pix_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420,
    .video_fmt = XMEDIA_VIDEO_FMT_LINEAR,
    .depth = 0,
    .frm_rate_ctrl = {
        .src_frm_rate = -1,
        .dst_frm_rate = -1,
    },
    .out_size = {
        .width = 2560,
        .height = 1440,
    },
};

#endif

#ifdef SMART_SC200AI_MIPI_2M_30FPS_10BIT
static xmedia_isp_config MEDIA_COMM_ISP_CFG_SENSOR0 = {
    .fps = 30,
    .size = {
        .width = 1920,
        .height = 1080,
    },
    .bayer_fmt = XMEDIA_VIDEO_BAYER_FMT_BGGR,
    .pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_RAW,
    .wdr_mode = XMEDIA_VIDEO_WDR_MODE_NONE,
    .mode_config = {
        .work_mode = XMEDIA_ISP_WORK_MODE_MASTER,
        .master_mode = {
            .blend_stat_enable = XMEDIA_FALSE,
            .slave_num = 0,
        },
    },
};

static xmedia_vi_dev_config MEDIA_COMM_VI_DEV_CFG_SENSOR0 = {
    .intf_type = XMEDIA_INTF_TYPE_MIPI_CSI,
    .mipi_attr = {
        .input_data_type = XMEDIA_INTF_MIPI_CSI_DATA_TYPE_RAW_10BIT,
        .lane_mode = XMEDIA_VI_MIPI_LANE_DIVIDE_MODE_2_LANE,
        .wdr_format = XMEDIA_VIDEO_WDR_FMT_NONE,
    },
};

static xmedia_vi_pipe_config MEDIA_COMM_VI_PIPE_CFG_SENSOR0 = {
    .bit_width = XMEDIA_VIDEO_DATA_WIDTH_10,
    .compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE,
    .frm_rate_ctrl = {
        .src_frm_rate = -1,
        .dst_frm_rate = -1,
    },
    .isp_bypass = XMEDIA_FALSE,
    .pipe_bypass_mode = XMEDIA_VI_PIPE_BYPASS_NONE,
    .pix_fmt = XMEDIA_VIDEO_PIXEL_FMT_RAW,
    .gdc_en = XMEDIA_FALSE, //default false
    .in_size = {
        .width = 1920,
        .height = 1080,
    },
    .bnr_attr = {
        .bnr_en = XMEDIA_TRUE,
        .compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_LINE,
    },
};

static xmedia_vi_chn_config MEDIA_COMM_VI_CHN_CFG_SENSOR0 = {
    .compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE,
    .dynamic_range = XMEDIA_VIDEO_DYNAMIC_RANGE_SDR,
    .flip_en = XMEDIA_FALSE,
    .mirror_en = XMEDIA_FALSE,
    .pix_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420,
    .video_fmt = XMEDIA_VIDEO_FMT_LINEAR,
    .depth = 0,
    .frm_rate_ctrl = {
        .src_frm_rate = -1,
        .dst_frm_rate = -1,
    },
    .out_size = {
        .width = 1920,
        .height = 1080,
    },
};

#endif

#ifdef OMNIVISION_OX03F10_MIPI_3M_60FPS_14BIT_BUILT_IN
static xmedia_isp_config MEDIA_COMM_ISP_CFG_SENSOR0 = {
    .fps = 60,
    .size = {
        .width = 1920,
        .height = 1536,
    },
    .bayer_fmt = XMEDIA_VIDEO_BAYER_FMT_GBRG,
    .pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_RAW,
    .wdr_mode = XMEDIA_VIDEO_WDR_MODE_BUILT_IN,
    .mode_config = {
        .work_mode = XMEDIA_ISP_WORK_MODE_MASTER,
        .master_mode = {
            .blend_stat_enable = XMEDIA_FALSE,
            .slave_num = 0,
        },
    },
};

static xmedia_vi_dev_config MEDIA_COMM_VI_DEV_CFG_SENSOR0 = {
    .intf_type = XMEDIA_INTF_TYPE_MIPI_CSI,
    .mipi_attr = {
        .input_data_type = XMEDIA_INTF_MIPI_CSI_DATA_TYPE_RAW_14BIT,
        .lane_mode = XMEDIA_VI_MIPI_LANE_DIVIDE_MODE_4_LANE,
        .wdr_format = XMEDIA_VIDEO_WDR_FMT_NONE,
    },
};

static xmedia_vi_pipe_config MEDIA_COMM_VI_PIPE_CFG_SENSOR0 = {
    .bit_width = XMEDIA_VIDEO_DATA_WIDTH_14,
    .compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE,
    .frm_rate_ctrl = {
        .src_frm_rate = -1,
        .dst_frm_rate = -1,
    },
    .isp_bypass = XMEDIA_FALSE,
    .pipe_bypass_mode = XMEDIA_VI_PIPE_BYPASS_NONE,
    .pix_fmt = XMEDIA_VIDEO_PIXEL_FMT_RAW,
    .gdc_en = XMEDIA_FALSE, //default false
    .in_size = {
        .width = 1920,
        .height = 1536,
    },
    .bnr_attr = {
        .bnr_en = XMEDIA_TRUE,
        .compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_LINE,
    },
};

static xmedia_vi_chn_config MEDIA_COMM_VI_CHN_CFG_SENSOR0 = {
    .compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE,
    .dynamic_range = XMEDIA_VIDEO_DYNAMIC_RANGE_SDR,
    .flip_en = XMEDIA_FALSE,
    .mirror_en = XMEDIA_FALSE,
    .pix_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420,
    .video_fmt = XMEDIA_VIDEO_FMT_LINEAR,
    .depth = 0,
    .frm_rate_ctrl = {
        .src_frm_rate = -1,
        .dst_frm_rate = -1,
    },
    .out_size = {
        .width = 1920,
        .height = 1536,
    },
};

#endif

#endif
