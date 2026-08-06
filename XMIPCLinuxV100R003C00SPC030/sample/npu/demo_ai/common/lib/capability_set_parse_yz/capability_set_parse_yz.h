#ifndef __CAPABILITY_SET_PARSE_YZ_H__
#define __CAPABILITY_SET_PARSE_YZ_H__

#ifdef __cplusplus
extern "C" {
#endif

typedef struct 
{
  int  vi_pipe0 ;
  int  vi_pipe0_LowDelay ;
  int  vi_pipe0_LowDelay_chn ;

  int  vi_pipe1 ;
  int  vi_pipe1_LowDelay ;
  int  vi_pipe1_LowDelay_chn ;

  int  vi_pipe2 ;
  int  vi_pipe2_LowDelay ;
  int  vi_pipe2_LowDelay_chn  ;

  int  vi_pipe3  ;
  int  vi_pipe3_LowDelay  ;
  int  vi_pipe3_LowDelay_chn ;

  int  low_printf_en ;
  int  low_printf_pip;
} _lowdelay;

typedef struct
{
   int bAIisp_en ;
   int bAIisp_num ;
   int bAIisp_mode ; 

} _AI_ISP ;


typedef struct
{ 
   int vi_num ;
   int pip0_vi_en;
   int pip1_vi_en;
   int pip2_vi_en;
   int pip3_vi_en;
}_vi ;

typedef struct
{ 
   int venc_num ;
   int pip0_venc_en;
   int pip1_venc_en;
   int pip2_venc_en;
   int pip3_venc_en;
}_venc ;

typedef struct 
{
   int pip0_vpss_en ;
   int pip1_vpss_en ;
   int pip2_vpss_en ;
   int pip3_vpss_en ;
}_vpss ;





typedef struct {
    /* 模块使能配置 */
    int ai_isp_enable;
    int record_enable;
    int rtsp_server_enable;
    int scene_auto_enable;
    int pq_bin_enable;
    int bit_width ; // 判断是否 是16bit的数据
    int bit_align_mode;


    /* 录制功能配置 */
    int record_chn_cnt; // 录制通道
    int record_minute;   // 录制一个视频 多少分钟 
    int rec_bit_ration ;  // // 录制码率
    int rec_fps ;
    int rec_width;
    int rec_height;
    char record_path[64];



    int venc_bit_ration;

    /* 图像自适应功能配置 */
    char scene_auto_path[64];

    /* pq_bin功能配置 */
    char pq_bin_path[64];

    int vi_linear_built ;
    int vi_bydOrMipi ;
    int vi_sensor_num ;
    int vi_sensor_type ;
    int vi_MIPI_sensor_mode ;
    int vi_VI_VO_MODE ;

    int vo_MIPI_HDMI ;
    int vo_HDMI_IMUX ;  
    int vo_HDMI_pip0 ;
    int vo_HDMI_CHN0 ;

    int vo_HDMI_pip1 ;
    int vo_HDMI_CHN1 ;
    int vo_HDMI_pip2 ;
    int vo_HDMI_CHN2 ;
    int vo_HDMI_pip3 ;
    int vo_HDMI_CHN3 ;

    int vo_mipi_pip ;
    int vo_mipi_CHN ;
    int mipi_sel_display ;

    /* VO debug output enable: 0=disable, 1=enable */
    int vo_enable_debug;

    int osd_enable ; 
    int detec_car_line_coor_enable  ;   // 检测车道线使能
    int detect_height_limit  ;   // 高度限制

    // new add val
    int vi_dev;
    int i2c_id;
    int sns_clk_id;
    int is_load_lane_model;
    int is_load_detect_model;
    /* 1=每帧进NPU；N=每N帧进一次；0 按1处理 */
    int detect_run_period;
    int lane_run_period;
    /* ── 持续超温保护：停止模型算法 ── */
    int thermal_npu_protect_enable;   /* 0=关 1=开 */
    int thermal_npu_stop_temp;        /* 超温阈值 °C */
    int thermal_npu_stop_duration;    /* 持续超温时长 秒 */
    int thermal_npu_hyst_temp;        /* 计时容差 °C，回落超此值清零重计 */
    int thermal_npu_resume_temp;      /* 触发停止后恢复阈值 °C，<=0 不恢复 */
    /* 1=开启 health 日志落盘；0=关闭（避免 SD 写拖慢 RTSP） */
    int health_log_enable;
    /* health 日志目录，默认 /mnt/sd，文件名为 demo_ai_时间_pid.log */
    char health_log_path[128];
    /* 分模块落盘：1=开 0=关（总开关为0时全部无效）。stage 含 TIME_PROFILE 热路径，默认关 */
    int health_log_mod_core;
    int health_log_mod_net;
    int health_log_mod_hw;
    int health_log_mod_bandwidth;
    int health_log_mod_latency;
    int health_log_mod_detect;
    int health_log_mod_stage;
    int health_log_mod_soft_send;
    int health_log_mod_pipe;
    int health_log_mod_disk;
    int health_log_mod_thermal;
    int health_log_mod_thermal_serial;  /* THERMAL 同步输出到串口: 1=开 0=关 */

    _lowdelay lowdelay ;
    _venc venc;
    _vpss vpss;
    _vi VI;
    _AI_ISP ai_isp;
  
} capability_set_config_s;

int capability_set_init(void);
int capability_set_deinit(void);
int get_capability_set(capability_set_config_s *capability_set_config);

#ifdef __cplusplus
}
#endif /* end of #ifdef __cplusplus */

#endif