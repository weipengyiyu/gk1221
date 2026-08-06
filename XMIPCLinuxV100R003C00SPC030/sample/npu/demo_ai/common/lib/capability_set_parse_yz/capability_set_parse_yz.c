#include <stdio.h>
#include <string.h>
#include "iniparser.h"
#include "capability_set_parse_yz.h"


// #define CONFIG_NAME_DEFAULT "config_tyz.ini"
// #define CONFIG_NAME "/mnt/data/config_tyz.ini"

#define CONFIG_NAME_DEFAULT "config_1221.ini"
#define CONFIG_NAME "/mnt/data/config_1221.ini"

static capability_set_config_s g_config;

int capability_set_init(void)
{
    dictionary  *config_ini = NULL;
    /* 解析config.ini文件获得参数 */
    if (access(CONFIG_NAME_DEFAULT, F_OK) == 0)
    {
        printf("[%s:%d]----------------------------->CONFIG_NAME_DEFAULT=%s \n", __FUNCTION__, __LINE__, CONFIG_NAME_DEFAULT);
        config_ini = iniparser_load(CONFIG_NAME_DEFAULT);
    }
    else
    {
        printf("[%s:%d]------------------------------>CONFIG_NAME=%s \n", __FUNCTION__, __LINE__, CONFIG_NAME);
        config_ini = iniparser_load(CONFIG_NAME);
    }

    // config_ini = iniparser_load(CONFIG_NAME);
    if(NULL == config_ini)
    {
    	printf("error, cannot parse %s file, use default config\n",CONFIG_NAME);
    	g_config.ai_isp_enable = 1;
        g_config.record_enable = 1;
        g_config.rtsp_server_enable = 1;
        g_config.scene_auto_enable = 1;
        g_config.pq_bin_enable = 0;

        g_config.record_chn_cnt = 0;

        g_config.record_minute = 3;


        strncpy(g_config.record_path, "/mnt/app/record", sizeof(g_config.record_path));
        strncpy(g_config.scene_auto_path, "./sensor_ox03c10", sizeof(g_config.scene_auto_path));
        strncpy(g_config.pq_bin_path, "./ipcamera.bin", sizeof(g_config.pq_bin_path));
        g_config.health_log_enable = 0;
        strncpy(g_config.health_log_path, "/mnt/sd", sizeof(g_config.health_log_path) - 1);
        g_config.health_log_path[sizeof(g_config.health_log_path) - 1] = '\0';

        return 0;
	}


    g_config.ai_isp_enable   = iniparser_getint(config_ini, "MODULE_STATE:bAIisp",   1);
    g_config.record_enable = iniparser_getint(config_ini,"MODULE_STATE:bRecord",1);
    g_config.rtsp_server_enable = iniparser_getint(config_ini,"MODULE_STATE:bRtspServer",1);
    g_config.scene_auto_enable  = iniparser_getint(config_ini,"MODULE_STATE:bSceneAuto",1);
    g_config.pq_bin_enable  = iniparser_getint(config_ini,"MODULE_STATE:bPqBin",0);
    g_config.osd_enable     = iniparser_getint(config_ini,"MODULE_STATE:osd_enable",0);
    g_config.bit_width  = iniparser_getint(config_ini,"MODULE_STATE:bit_width",1); // 判断是否 是16bit的数据
    g_config.detec_car_line_coor_enable  = iniparser_getint(config_ini,"MODULE_STATE:detec_car_line_coor_enable",1); // 判断是否 是16bit的数据
    // new add val
    g_config.detect_height_limit  = iniparser_getint(config_ini,"MODULE_STATE:detect_height_limit",1); // 高度限制
    g_config.vi_dev = iniparser_getint(config_ini,"MODULE_STATE:vi_dev",1);
    g_config.i2c_id = iniparser_getint(config_ini,"MODULE_STATE:i2c_id",1);
    g_config.sns_clk_id = iniparser_getint(config_ini,"MODULE_STATE:sns_clk_id",1);
    g_config.is_load_lane_model = iniparser_getint(config_ini,"MODULE_STATE:is_load_lane_model",1);
    g_config.is_load_detect_model = iniparser_getint(config_ini,"MODULE_STATE:is_load_detect_model",1);
    g_config.detect_run_period = iniparser_getint(config_ini,"MODULE_STATE:detect_run_period",1);
    g_config.lane_run_period = iniparser_getint(config_ini,"MODULE_STATE:lane_run_period",1);
    /* ── 持续超温保护：停止模型算法 ── */
    g_config.thermal_npu_protect_enable = iniparser_getint(config_ini, "MODULE_STATE:thermal_npu_protect_enable", 1);
    g_config.thermal_npu_stop_temp      = iniparser_getint(config_ini, "MODULE_STATE:thermal_npu_stop_temp", 134);
    g_config.thermal_npu_stop_duration  = iniparser_getint(config_ini, "MODULE_STATE:thermal_npu_stop_duration", 1800);
    g_config.thermal_npu_hyst_temp      = iniparser_getint(config_ini, "MODULE_STATE:thermal_npu_hyst_temp", 5);
    g_config.thermal_npu_resume_temp    = iniparser_getint(config_ini, "MODULE_STATE:thermal_npu_resume_temp", 100);
    if (g_config.detect_run_period <= 0) {
        g_config.detect_run_period = 1;
    }
    if (g_config.lane_run_period <= 0) {
        g_config.lane_run_period = 1;
    }
    g_config.health_log_enable = iniparser_getint(config_ini,"MODULE_STATE:health_log_enable",0);
    {
        const char *log_path = iniparser_getstring(config_ini, "MODULE_STATE:health_log_path", "/mnt/sd");
        size_t n;

        if (log_path == NULL || log_path[0] == '\0') {
            log_path = "/mnt/sd";
        }
        /* 去掉配置里可能带的引号 */
        if (log_path[0] == '"' || log_path[0] == '\'') {
            log_path++;
        }
        strncpy(g_config.health_log_path, log_path, sizeof(g_config.health_log_path) - 1);
        g_config.health_log_path[sizeof(g_config.health_log_path) - 1] = '\0';
        n = strlen(g_config.health_log_path);
        if (n > 0 && (g_config.health_log_path[n - 1] == '"' ||
                      g_config.health_log_path[n - 1] == '\'')) {
            g_config.health_log_path[n - 1] = '\0';
            n--;
        }
        /* 去掉末尾 '/' */
        while (n > 1 && g_config.health_log_path[n - 1] == '/') {
            g_config.health_log_path[n - 1] = '\0';
            n--;
        }
    }
    /* 默认只开轻量模块；stage(TIME_PROFILE) 默认关，避免热路径刷盘 */
    g_config.health_log_mod_core = iniparser_getint(config_ini, "MODULE_STATE:health_log_mod_core", 1);
    g_config.health_log_mod_net = iniparser_getint(config_ini, "MODULE_STATE:health_log_mod_net", 1);
    g_config.health_log_mod_hw = iniparser_getint(config_ini, "MODULE_STATE:health_log_mod_hw", 0);
    g_config.health_log_mod_bandwidth = iniparser_getint(config_ini, "MODULE_STATE:health_log_mod_bandwidth", 0);
    g_config.health_log_mod_latency = iniparser_getint(config_ini, "MODULE_STATE:health_log_mod_latency", 0);
    g_config.health_log_mod_detect = iniparser_getint(config_ini, "MODULE_STATE:health_log_mod_detect", 0);
    g_config.health_log_mod_stage = iniparser_getint(config_ini, "MODULE_STATE:health_log_mod_stage", 0);
    g_config.health_log_mod_soft_send = iniparser_getint(config_ini, "MODULE_STATE:health_log_mod_soft_send", 0);
    g_config.health_log_mod_pipe = iniparser_getint(config_ini, "MODULE_STATE:health_log_mod_pipe", 1);
    g_config.health_log_mod_disk = iniparser_getint(config_ini, "MODULE_STATE:health_log_mod_disk", 0);
    g_config.health_log_mod_thermal = iniparser_getint(config_ini, "MODULE_STATE:health_log_mod_thermal", 0);
    g_config.health_log_mod_thermal_serial = iniparser_getint(config_ini, "MODULE_STATE:health_log_mod_thermal_serial", 0);

    g_config.bit_align_mode = iniparser_getint(config_ini,"MODULE_STATE:bit_align_mode",1);

    g_config.record_chn_cnt = iniparser_getint(config_ini,"RECORD:channel_count",1);
    g_config.record_minute = iniparser_getint(config_ini,"RECORD:record_minute",1);
    g_config.rec_bit_ration  = iniparser_getint(config_ini,"RECORD:rec_bit_ration",1);
    g_config.rec_fps  = iniparser_getint(config_ini,"RECORD:rec_fps",1);
     g_config.rec_width  = iniparser_getint(config_ini,"RECORD:rec_width",1);
     g_config.rec_height  = iniparser_getint(config_ini,"RECORD:rec_height",1);
    
    // const char *value = NULL;

    // /* 模块路径解析 */
    // value = iniparser_getstring(config_ini, "RECORD:record_path", "/mnt/sd/record");
    // strncpy(g_config.record_path, value, sizeof(g_config.record_path));

    // // value = iniparser_getstring(config_ini, "SCENE_AUTO:arg_path", "./sensor_ox03c10");
    // value = iniparser_getstring(config_ini, "SCENE_AUTO:arg_path", "./s");
    // strncpy(g_config.scene_auto_path, value, sizeof(g_config.scene_auto_path));

    // value = iniparser_getstring(config_ini, "PQ_BIN:pq_bin_path", "./ipcamera.bin");
    // strncpy(g_config.pq_bin_path, value, sizeof(g_config.pq_bin_path));

    // value = iniparser_getstring(config_ini, "PQ_BIN:pq_bin_path", "./ipcamera.bin");
    // strncpy(g_config.pq_bin_path, value, sizeof(g_config.pq_bin_path));

    int data =0;
   // iniparser_getint(dictionary * d, const char * key, int notfound);   //返回idictionary对象的section:key对应的整形值   
    data = iniparser_getint(config_ini, "VI:linear_built", 1);
    g_config.vi_linear_built = data;
    
    data = iniparser_getint(config_ini, "VI:bydOrMipi", 1);
    g_config.vi_bydOrMipi = data;

    data = iniparser_getint(config_ini, "VI:sensor_num", 1);
    g_config.vi_sensor_num = data;

    data = iniparser_getint(config_ini, "VI:vi_sensor_type", 1);
    g_config.vi_sensor_type = data;
	printf("\n\n\n\n[%s:%d]-----------vi_sensor_type:%d\n", __FUNCTION__, __LINE__,data);



    g_config.vi_MIPI_sensor_mode =  iniparser_getint(config_ini, "VI:MIPI_sensor_mode", 1);
    g_config.vi_VI_VO_MODE =  iniparser_getint(config_ini, "VI:VI_VO_MODE", 1);

    g_config.vo_MIPI_HDMI =  iniparser_getint(config_ini, "VO:MIPI_HDMI", 1);
    g_config.vo_HDMI_IMUX =  iniparser_getint(config_ini, "VO:HDMI_IMUX", 1);

    g_config.vo_HDMI_pip0 =  iniparser_getint(config_ini, "VO:HDMI_pip0", 1);
    g_config.vo_HDMI_CHN0 =  iniparser_getint(config_ini, "VO:HDMI_CHN0", 1);

    g_config.vo_HDMI_pip1 =  iniparser_getint(config_ini, "VO:HDMI_pip1", 1);
    g_config.vo_HDMI_CHN1 =  iniparser_getint(config_ini, "VO:HDMI_CHN1", 1);

    g_config.vo_HDMI_pip2 =  iniparser_getint(config_ini, "VO:HDMI_pip2", 1);
    g_config.vo_HDMI_CHN2 =  iniparser_getint(config_ini, "VO:HDMI_CHN2", 1);

    g_config.vo_HDMI_pip3 =  iniparser_getint(config_ini, "VO:HDMI_pip3", 1);
    g_config.vo_HDMI_CHN3 =  iniparser_getint(config_ini, "VO:HDMI_CHN3", 1);

    g_config.vo_mipi_pip =  iniparser_getint(config_ini, "VO:mipi_pip", 1);
    g_config.vo_mipi_CHN =  iniparser_getint(config_ini, "VO:mipi_CHN", 1);
    g_config.mipi_sel_display =  iniparser_getint(config_ini, "VO:mipi_sel_display", 1);

    g_config.vo_mipi_CHN =  iniparser_getint(config_ini, "VO:mipi_CHN", 1);

    g_config.vo_enable_debug = iniparser_getint(config_ini, "VO:vo_enable_debug", 0);

    g_config.lowdelay.vi_pipe0 = iniparser_getint(config_ini, "LOWDELAY:vi_pipe0", 1);
    g_config.lowdelay.vi_pipe0_LowDelay = iniparser_getint(config_ini, "LOWDELAY:vi_pipe0_LowDelay", 1);
    g_config.lowdelay.vi_pipe0_LowDelay_chn = iniparser_getint(config_ini, "LOWDELAY:vi_pipe0_LowDelay_chn", 1);
    
    g_config.lowdelay.vi_pipe1 = iniparser_getint(config_ini, "LOWDELAY:vi_pipe1", 1);
    g_config.lowdelay.vi_pipe1_LowDelay = iniparser_getint(config_ini, "LOWDELAY:vi_pipe1_LowDelay", 1);
    g_config.lowdelay.vi_pipe1_LowDelay_chn = iniparser_getint(config_ini, "LOWDELAY:vi_pipe1_LowDelay_chn", 1);
   
    g_config.lowdelay.vi_pipe2 = iniparser_getint(config_ini, "LOWDELAY:vi_pipe2", 1);
    g_config.lowdelay.vi_pipe2_LowDelay = iniparser_getint(config_ini, "LOWDELAY:vi_pipe2_LowDelay", 1);
    g_config.lowdelay.vi_pipe2_LowDelay_chn = iniparser_getint(config_ini, "LOWDELAY:vi_pipe2_LowDelay_chn", 1);

    g_config.lowdelay.vi_pipe3 = iniparser_getint(config_ini, "LOWDELAY:vi_pipe3", 1);
    g_config.lowdelay.vi_pipe3_LowDelay = iniparser_getint(config_ini, "LOWDELAY:vi_pipe3_LowDelay", 1);
    g_config.lowdelay.vi_pipe3_LowDelay_chn = iniparser_getint(config_ini, "LOWDELAY:vi_pipe3_LowDelay_chn", 1);

    g_config.lowdelay.low_printf_en = iniparser_getint(config_ini, "LOWDELAY:low_printf_en", 1);
    g_config.lowdelay.low_printf_pip = iniparser_getint(config_ini, "LOWDELAY:low_printf_pip", 1);

    // ========   VPSS
    g_config.vpss.pip0_vpss_en = iniparser_getint(config_ini, "VPSS:pip0_vpss_en", 1);
    g_config.vpss.pip1_vpss_en = iniparser_getint(config_ini, "VPSS:pip1_vpss_en", 1);
    g_config.vpss.pip2_vpss_en = iniparser_getint(config_ini, "VPSS:pip2_vpss_en", 1);
    g_config.vpss.pip3_vpss_en = iniparser_getint(config_ini, "VPSS:pip3_vpss_en", 1);
    
    // ========== venc
    g_config.venc.venc_num = iniparser_getint(config_ini, "VENC:venc_num", 1);
    g_config.venc.pip0_venc_en = iniparser_getint(config_ini, "VENC:pip0_venc_en", 1);
    g_config.venc.pip1_venc_en = iniparser_getint(config_ini, "VENC:pip1_venc_en", 1);
    g_config.venc.pip2_venc_en = iniparser_getint(config_ini, "VENC:pip2_venc_en", 1);
    g_config.venc.pip3_venc_en = iniparser_getint(config_ini, "VENC:pip3_venc_en", 1);

    g_config.VI.vi_num = iniparser_getint(config_ini, "VI:vi_num", 1);
    g_config.VI.pip0_vi_en = iniparser_getint(config_ini, "VI:pip0_vi_en", 1);
    g_config.VI.pip1_vi_en = iniparser_getint(config_ini, "VI:pip1_vi_en", 1);
    g_config.VI.pip2_vi_en = iniparser_getint(config_ini, "VI:pip2_vi_en", 1);
    g_config.VI.pip3_vi_en = iniparser_getint(config_ini, "VI:pip3_vi_en", 1);

 // g_config.ai_isp.bAIisp_en   = iniparser_getint(config_ini, "AI_ISP:bAIisp_en",   1);  g_config.ai_isp_enable
    g_config.ai_isp.bAIisp_en   = g_config.ai_isp_enable;
    g_config.ai_isp.bAIisp_num  = iniparser_getint(config_ini, "AI_ISP:bAIisp_num",  1);
    g_config.ai_isp.bAIisp_mode = iniparser_getint(config_ini, "AI_ISP:bAIisp_mode", 1);



	iniparser_freedict(config_ini);

    return 0;
}

int capability_set_deinit(void)
{
    return 0;
}

int get_capability_set(capability_set_config_s *capability_set_config)
{
    memcpy(capability_set_config, &g_config, sizeof(capability_set_config_s));
#if 1
    printf("=======================get_capability_set test start\n");
    printf("ai_isp_enable:%d\n"         ,capability_set_config->ai_isp_enable);
    printf("record_enable:%d\n"         ,capability_set_config->record_enable);
    printf("detect_height_limit :%d\n"         ,capability_set_config->detect_height_limit);
    printf("detect_run_period:%d\n"            ,capability_set_config->detect_run_period);
    printf("lane_run_period:%d\n"              ,capability_set_config->lane_run_period);
    printf("health_log_enable:%d\n"            ,capability_set_config->health_log_enable);
    printf("health_log_path:%s\n"              ,capability_set_config->health_log_path);
    printf("health_log_mod: core=%d net=%d hw=%d bw=%d lat=%d det=%d stage=%d soft=%d pipe=%d disk=%d\n",
           capability_set_config->health_log_mod_core,
           capability_set_config->health_log_mod_net,
           capability_set_config->health_log_mod_hw,
           capability_set_config->health_log_mod_bandwidth,
           capability_set_config->health_log_mod_latency,
           capability_set_config->health_log_mod_detect,
           capability_set_config->health_log_mod_stage,
           capability_set_config->health_log_mod_soft_send,
           capability_set_config->health_log_mod_pipe,
           capability_set_config->health_log_mod_disk);
    printf("vi_dev:%d\n"         ,capability_set_config->vi_dev);
    printf("i2c_id:%d\n"         ,capability_set_config->i2c_id);
    printf("sns_clk_id:%d\n"         ,capability_set_config->sns_clk_id);
    printf("rtsp_server_enable:%d\n"    ,capability_set_config->rtsp_server_enable);
    printf("scene_auto_enable:%d\n"     ,capability_set_config->scene_auto_enable);
    printf("pq_bin_enable:%d\n"         ,capability_set_config->pq_bin_enable);
    printf("record_chn_cnt:%d\n"        ,capability_set_config->record_chn_cnt);
    printf("record_path:%s\n"           ,capability_set_config->record_path);
    printf("scene_auto_path:%s\n"       ,capability_set_config->scene_auto_path);
    printf("pq_bin_path:%s\n"           ,capability_set_config->pq_bin_path);

    printf("g_config.vi_linear_built:%d\n"       ,capability_set_config->vi_linear_built);
    printf("vi_bydOrMipi:%d\n"                   ,capability_set_config->vi_bydOrMipi);
    printf("vi_sensor_num:%d\n"                  ,capability_set_config->vi_sensor_num);
    printf("vi_sensor_type:%d\n"                 ,capability_set_config->vi_sensor_type);
    printf("g_config.vi_MIPI_sensor_mode:%d\n"   ,capability_set_config->vi_MIPI_sensor_mode);
    printf("g_config.vi_VI_VO_MODE:%d\n"         ,capability_set_config->vi_VI_VO_MODE);

    printf("g_config.vo_MIPI_HDMI:%d\n"          ,capability_set_config->vo_MIPI_HDMI);
    printf("g_config.vo_HDMI_IMUX:%d\n"          ,capability_set_config->vo_HDMI_IMUX);

    printf("g_config.vo_HDMI_pip:%d\n"           ,capability_set_config->vo_HDMI_pip0);
    printf("g_config.vo_HDMI_CHN:%d\n"           ,capability_set_config->vo_HDMI_CHN0);

    printf("g_config.vo_HDMI_pip1:%d\n"           ,capability_set_config->vo_HDMI_pip1);
    printf("g_config.vo_HDMI_CHN1:%d\n"           ,capability_set_config->vo_HDMI_CHN1);

    printf("g_config.vo_HDMI_pip2:%d\n"           ,capability_set_config->vo_HDMI_pip2);
    printf("g_config.vo_HDMI_CHN2:%d\n"           ,capability_set_config->vo_HDMI_CHN2);
   
    printf("g_config.vo_HDMI_pip3:%d\n"           ,capability_set_config->vo_HDMI_pip3);
    printf("g_config.vo_HDMI_CHN3:%d\n"           ,capability_set_config->vo_HDMI_CHN3);

    printf("g_config.vo_mipi_pip:%d\n"           ,capability_set_config->vo_mipi_pip);
    printf("g_config.vo_mipi_CHN:%d\n"           ,capability_set_config->vo_mipi_CHN);
    printf("g_config.mipi_sel_display:%d\n"      ,capability_set_config->mipi_sel_display); 

    printf("g_config->lowdelay.vi_pipe0:%d\n"    ,capability_set_config->lowdelay.vi_pipe0);
    printf("g_config->lowdelay.vi_pipe0_LowDelay:%d\n"       ,capability_set_config->lowdelay.vi_pipe0_LowDelay);
    printf("g_config->lowdelay.vi_pipe0_LowDelay_chn:%d\n"   ,capability_set_config->lowdelay.vi_pipe0_LowDelay_chn);

    printf("g_config.lowdelay.vi_pipe1:%d\n"                 ,capability_set_config->lowdelay.vi_pipe1);
    printf("g_config.lowdelay.vi_pipe1_LowDelay:%d\n"        ,capability_set_config->lowdelay.vi_pipe1_LowDelay);
    printf("g_config.lowdelay.vi_pipe1_LowDelay_chn:%d\n"    ,capability_set_config->lowdelay.vi_pipe1_LowDelay_chn);

    printf("g_config.lowdelay.vi_pipe2:%d\n"                 ,capability_set_config->lowdelay.vi_pipe2);
    printf("g_config.vo_mipi_pip.vi_pipe2_LowDelay:%d\n"     ,capability_set_config->lowdelay.vi_pipe2_LowDelay);
    printf("g_config.vo_mipi_CHN.vi_pipe2_LowDelay_chn:%d\n" ,capability_set_config->lowdelay.vi_pipe2_LowDelay_chn);

    printf("g_config.lowdelay.vi_pipe3:%d\n"                 ,capability_set_config->lowdelay.vi_pipe3);
    printf("g_config.lowdelay.vi_pipe3_LowDelay:%d\n"        ,capability_set_config->lowdelay.vi_pipe3_LowDelay);
    printf("g_config.lowdelay.vi_pipe3_LowDelay_chn:%d\n"    ,capability_set_config->lowdelay.vi_pipe3_LowDelay_chn);
    
    printf("g_config.vpss.pip0_vpss_en:%d\n"       ,capability_set_config->vpss.pip0_vpss_en);
    printf("g_config.vpss.pip1_vpss_en:%d\n"       ,capability_set_config->vpss.pip1_vpss_en);
    printf("g_config.vpss.pip2_vpss_en:%d\n"       ,capability_set_config->vpss.pip2_vpss_en);
    printf("g_config.vpss.pip3_vpss_en:%d\n"       ,capability_set_config->vpss.pip3_vpss_en);

    printf("g_config.venc.venc_num:%d\n"           ,capability_set_config->venc.venc_num);
    printf("g_config.venc.pip0_venc_en:%d\n"       ,capability_set_config->venc.pip0_venc_en);
    printf("g_config.venc.pip1_venc_en:%d\n"       ,capability_set_config->venc.pip1_venc_en);
    printf("g_config.venc.pip2_venc_en:%d\n"       ,capability_set_config->venc.pip2_venc_en);
    printf("g_config.venc.pip3_venc_en:%d\n"       ,capability_set_config->venc.pip3_venc_en);

    printf("g_config.VI.vi_num:%d\n"               ,capability_set_config->VI.vi_num);
    printf("g_config.VI.pip0_vi_en:%d\n"           ,capability_set_config->VI.pip0_vi_en);
    printf("g_config.VI.pip1_vi_en:%d\n"           ,capability_set_config->VI.pip1_vi_en);
    printf("g_config.VI.pip2_vi_en:%d\n"           ,capability_set_config->VI.pip2_vi_en);
    printf("g_config.VI.pip3_vi_en:%d\n"           ,capability_set_config->VI.pip3_vi_en);


 // g_config.ai_isp.bAIisp_en   = iniparser_getint(config_ini, "AI_ISP:bAIisp_en",   1);
 // g_config.ai_isp.bAIisp_num  = iniparser_getint(config_ini, "AI_ISP:bAIisp_num",  1);
 // g_config.ai_isp.bAIisp_mode = iniparser_getint(config_ini, "AI_ISP:bAIisp_mode", 1);
    printf("g_config.ai_isp.bAIisp_en:%d\n"    ,capability_set_config->ai_isp.bAIisp_en);
    printf("g_config.ai_isp.bAIisp_num:%d\n"   ,capability_set_config->ai_isp.bAIisp_num);
    printf("g_config.ai_isp.bAIisp_mode:%d\n"  ,capability_set_config->ai_isp.bAIisp_mode);


    printf("=======================get_capability_set test end\n");
#endif
    return 0;
}
