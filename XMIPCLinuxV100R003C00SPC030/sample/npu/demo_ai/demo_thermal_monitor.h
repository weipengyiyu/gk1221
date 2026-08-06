/*
 * demo_ai high/low temperature monitor
 * 高低温监控模块: 周期性采集芯片温度、频率、电源状态，
 * 识别高低温导致的传感器异常、系统卡死、应用层异常。
 *
 * 市场高低温测试参考指标:
 *   AEC-Q100 Grade 2: -40°C ~ +105°C (环境)
 *   AEC-Q100 Grade 3: -40°C ~  +85°C (环境)
 *   车载ADAS通常要求在 -30°C ~ +85°C 范围内稳定运行
 *
 * 判断依据(分层):
 *   Layer 1 — Sensor/硬件层: 温度传感器值、时钟频率、电源电压
 *   Layer 2 — 系统层: 驱动状态(/proc/umap)、中断计数、丢帧
 *   Layer 3 — 应用层: NPU推理帧率、RTSP推流、健康心跳
 *
 * 高低温典型故障模式:
 *   高温: NPU/DDR降频、Sensor热噪声增大、SD卡写入失败、电源纹波
 *   低温: Sensor起振困难(30s~几分钟)、晶振频率漂移、SD卡可靠性下降
 */

#ifndef __DEMO_THERMAL_MONITOR_H__
#define __DEMO_THERMAL_MONITOR_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <time.h>

/* 最多监控的热源数量 */
#define DEMO_THERMAL_ZONE_MAX   16
/* 最多监控的时钟域数量 */
#define DEMO_THERMAL_CLK_MAX    8
/* 最多记录的历史温度样本(用于趋势分析) */
#define DEMO_THERMAL_HISTORY    32

/* 温度阈值(毫摄氏度, 与sysfs一致) */
#define DEMO_THERMAL_WARN_MC     85000   /*  85°C WARN */
#define DEMO_THERMAL_HIGH_MC     95000   /*  95°C HIGH  */
#define DEMO_THERMAL_CRIT_MC    105000   /* 105°C CRIT */
#define DEMO_THERMAL_COLD_WARN_MC (-15000) /* -15°C WARN */
#define DEMO_THERMAL_COLD_HIGH_MC (-25000) /* -25°C HIGH */

/* 温度变化率告警 (mc/s, 快速升温通常意味着散热失效) */
#define DEMO_THERMAL_RISE_RATE_WARN  5000   /* 5°C/s */

/* GK1221 平台高低温测试代理指标阈值 (无硬件温度传感器时使用) */
#define DEMO_THERMAL_DDR_BW_WARN      85    /* DDR带宽利用率 >85% 视为高热负载 */
#define DEMO_THERMAL_DDR_BW_CRIT      95    /* DDR带宽利用率 >95% 视为临界 */
#define DEMO_THERMAL_NPU_IRQ_DELTA_WARN  50000  /* NPU中断增量异常阈值(每采样周期) */
#define DEMO_THERMAL_IRQ_TRACK_MAX    8     /* 最多跟踪的中断源数量 */

typedef enum {
    DEMO_THERMAL_SOURCE_CPU = 0,
    DEMO_THERMAL_SOURCE_NPU,
    DEMO_THERMAL_SOURCE_DDR,
    DEMO_THERMAL_SOURCE_BOARD,
    DEMO_THERMAL_SOURCE_AMBIENT,
    DEMO_THERMAL_SOURCE_SENSOR,   /* sensor chip temperature */
    DEMO_THERMAL_SOURCE_PMIC,
    DEMO_THERMAL_SOURCE_DDR_BW,   /* DDR bandwidth proxy (GK1221) */
    DEMO_THERMAL_SOURCE_NPU_IRQ,  /* NPU interrupt rate proxy (GK1221) */
    DEMO_THERMAL_SOURCE_MAX
} demo_thermal_source_id;

typedef enum {
    DEMO_THERMAL_STATUS_OK = 0,
    DEMO_THERMAL_STATUS_WARN,      /* 接近阈值 */
    DEMO_THERMAL_STATUS_HIGH,      /* 超过高阈值 */
    DEMO_THERMAL_STATUS_CRIT,      /* 超过临界 */
    DEMO_THERMAL_STATUS_COLD_WARN, /* 低温告警 */
} demo_thermal_status;

/* 单个热源的快照 */
typedef struct {
    demo_thermal_source_id id;
    char name[32];            /* e.g. "cpu-thermal", "npu-thermal" */
    char sysfs_path[128];     /* /sys/class/thermal/thermal_zoneX/temp */
    int temp_mc;              /* 当前温度 (毫摄氏度, -1=未读到) */
    demo_thermal_status status;
    int warn_count;           /* 连续告警次数 */
    int history_mc[DEMO_THERMAL_HISTORY];
    int history_idx;
    int trend_mc_per_s;       /* 温度变化趋势 (mc/s), 正=升温 */
    int peak_mc;              /* 历史最高 */
    int min_mc;               /* 历史最低 */
} demo_thermal_zone;

/* 时钟/频率监控 */
typedef struct {
    char name[32];
    char sysfs_path[128];     /* /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq */
    unsigned int freq_khz;    /* 当前频率 (kHz), 0=未读到 */
    unsigned int freq_max_khz;
    unsigned int freq_min_khz;
    int throttled;            /* 是否因温度降频 (0/1/-1=unknown) */
} demo_thermal_clk;

/* 电源监控(如果系统支持) */
typedef struct {
    int voltage_mv;           /* 核心电压 (mV), -1=未读到 */
    int current_ma;           /* 电流 (mA), -1=未读到 */
    int power_mw;             /* 功耗 (mW), -1=未读到 */
} demo_thermal_power;

/* 热监控整体状态 */
typedef struct {
    demo_thermal_zone zones[DEMO_THERMAL_ZONE_MAX];
    int zone_count;
    demo_thermal_clk clks[DEMO_THERMAL_CLK_MAX];
    int clk_count;
    demo_thermal_power power;
    demo_thermal_status overall_status;
    time_t last_update;
    int throttle_active;      /* 是否有任何组件因温度降频 */
    int sensor_startup_ok;    /* sensor是否正常启动 (用于低温判断) */
    time_t sensor_startup_time;
    /* ── GK1221 平台代理指标 ── */
    int proc_temperature_c;   /* /proc/temperature 原始值 (°C), -1=未读到 */
    int ddr_bw_percent;       /* DDR带宽利用率百分比 (-1=未读到) */
    int ddr_bw_peak;          /* DDR带宽利用率历史峰值 */
    unsigned long long irq_prev[DEMO_THERMAL_IRQ_TRACK_MAX];  /* 上一采样周期中断计数 */
    unsigned long long irq_curr[DEMO_THERMAL_IRQ_TRACK_MAX];  /* 当前采样周期中断计数 */
    char irq_names[DEMO_THERMAL_IRQ_TRACK_MAX][32];           /* 中断名称 */
    int irq_count;            /* 实际跟踪的中断源数量 */
    int irq_zero_count[DEMO_THERMAL_IRQ_TRACK_MAX]; /* 连续归零次数, 防抖 */
    int gk1221_platform;      /* 1=GK1221平台(无thermal/cpufreq), 0=标准平台 */
    float cpu_load_1min;      /* /proc/loadavg 1分钟负载 */
    int mem_free_kb;          /* /proc/meminfo MemFree (kB) */
    unsigned long long sd_wr_ms;     /* /proc/diskstats mmcblk wr_ms (写耗时ms) */
} demo_thermal_state;

/*
 * 初始化热监控: 扫描 /sys/class/thermal/ 和 /sys/devices/system/cpu/cpufreq/
 * 返回0成功, -1失败。
 */
int demo_thermal_monitor_init(void);

/*
 * 采集一次热/频率/电源数据，写入 state。
 * 通常在监控线程中调用 (e.g. 每2秒一次)。
 * 返回值: 0=正常, 1=有WARN, 2=有CRIT
 */
int demo_thermal_monitor_sample(demo_thermal_state *state);

/*
 * 将热监控结果格式化为日志行并写入 health log。
 * 调用 demo_health_log() 宏输出。
 */
void demo_thermal_monitor_log(const demo_thermal_state *state);

/*
 * 获取当前热状态总体判断, 用于关联到其他模块告警:
 * "OK" / "WARN_<source>" / "HIGH_<source>" / "CRIT_<source>"
 */
const char *demo_thermal_monitor_status_str(const demo_thermal_state *state);

/*
 * 判断 sensor 是否因低温异常:
 *   - 低温下sensor初始化可能失败或耗时较长
 *   - 返回 1 表示疑似低温导致sensor异常
 */
int demo_thermal_is_sensor_cold_fault(const demo_thermal_state *state);

/*
 * 销毁资源
 */
void demo_thermal_monitor_deinit(void);

/* 设置 THERMAL 日志输出: disk=1落盘, serial=1串口 (由 config_1221.ini 控制) */
void demo_thermal_monitor_set_output(int disk_enable, int serial_enable);

/* 持续超温保护：温度连续超过 stop_temp 达 stop_duration 秒后停止 detect/lane
 * 模型算法（运行态置 g_adas_config.is_load_*_model=0），温度降到 resume_temp
 * 以下自动恢复。由 monitor 线程每次热采样后调用。
 * 阈值/时长/容差/恢复阈值 由 config_1221.ini [MODULE_STATE] 配置。 */
void demo_thermal_npu_protect_update(const demo_thermal_state *state);

#ifdef __cplusplus
}
#endif

#endif /* __DEMO_THERMAL_MONITOR_H__ */