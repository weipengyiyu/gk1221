# demo_ai 高低温测试指南

## 1. 概述

本文档描述如何使用 demo_ai 内置的高低温监控模块，对 ADAS 系统进行高低温环境测试，快速定位测试过程中的故障原因（sensor / 系统 / 应用）。

## 2. 市场调研：高低温测试指标与标准

### 2.1 国际/国内标准

| 标准/规范     | 环境温度范围        | 适用场景                  |
|--------------|---------------------|--------------------------|
| AEC-Q100 G2  | -40°C ~ +105°C      | 汽车引擎舱电子            |
| AEC-Q100 G3  | -40°C ~ +85°C       | 汽车乘员舱电子            |
| ISO 16750-4  | -40°C ~ +85°C       | 道路车辆环境测试标准       |
| GB/T 28046   | -40°C ~ +85°C       | 中国道路车辆环境测试       |
| 行业惯例     | -30°C ~ +80°C       | 主流ADAS厂商企业内部标准   |

### 2.2 测试温度点

典型的温度曲线（各驻留2小时）：
```
-30°C → -20°C → -10°C → 0°C → +25°C(常温) → +50°C → +65°C → +80°C → +85°C → +65°C → +25°C
```

### 2.3 判断依据（三层诊断）

```
Layer 1 - Sensor/硬件层:
  - 芯片温度: /sys/class/thermal/*/temp
  - CPU/NPU/DDR 频率: 是否因温度降频
  - VI 中断: vi_lost(中断丢失), vi_vb_fail(vb分配失败)
  - ISP: vpss_reset(异常复位计数)
  - PMIC: 供电电压是否异常

Layer 2 - 系统层:
  - 驱动状态: /proc/umap/* 各模块统计
  - 内存: vb_free, vb_min_free (buffer pool)
  - 网络: carrier, rx_dropped, tx_dropped
  - SD卡: statvfs 可用空间, 写入错误

Layer 3 - 应用层:
  - NPU推理: npu_fps, svp_ok/fail
  - RTSP推流: rtsp_h, venc_send_fail
  - 检测结果: targets_avg, conf_avg
  - 管线心跳: 各模块 stall 检测
```

### 2.4 典型高低温故障模式

| 故障现象           | 温度区间     | 可能原因                       | 日志关键字                     |
|-------------------|-------------|-------------------------------|-------------------------------|
| Sensor无图/花屏    | <-15°C      | Sensor晶振起振异常/I2C通信失败  | VI no data, vi_lost骤增       |
| NPU推理卡死        | >85°C       | NPU热保护降频/关闭              | THERMAL_WARN, npu_fps下降      |
| DDR读写错误        | >75°C       | DDR时序受温度影响              | vb_fail, svp_fail              |
| SD卡写入失败       | >70°C或<-10°C | SD卡控制器温漂                | DISK, write failed            |
| 网络断连           | >80°C       | PHY热保护(部分车载PHY)         | NET LINK_DOWN, carrier=0      |
| 系统卡死/重启      | >95°C       | CPU热保护/PMIC过温关断         | CRASH, thermal CRIT           |

## 3. 功能实现

### 3.1 新增文件

```
sample/npu/demo_ai/
├── demo_thermal_monitor.h    # 热监控接口定义 (新建)
├── demo_thermal_monitor.c    # 热监控实现: sysfs温度/频率/电源采集 (新建)
├── demo_health_log.h         # 健康日志接口 (已修改: 添加thermal模块开关)
├── demo_health_log.c         # 健康日志实现 (已修改: 集成热监控到monitor线程)
└── docs/
    └── THERMAL_TEST_GUIDE.md # 本文件
```

### 3.2 监控层级

```
monitor_thread() [每2秒循环]
├── demo_thermal_monitor_sample()   # 采集温度/频率/电源
│   ├── scan /sys/class/thermal/*/temp    → 温度(mc)
│   ├── scan /sys/devices/system/cpu/cpufreq/ → CPU频率
│   ├── read /proc/umap/npu          → NPU频率
│   ├── read /proc/umap/ddr_ost_qos  → DDR频率
│   └── scan PMIC 供电电压/电流       → 功耗估算
├── demo_thermal_monitor_log()       # 温度告警时立即落盘
├── check_media_hw_health()          # VI/VPSS/NPU/VENC 硬件统计
├── log_pipe_health()                # 管线健康汇总
└── 其他已有模块...
```

### 3.3 温度阈值

| 级别          | 阈值(mc)     | 温度(°C)     | 说明                   |
|--------------|-------------|-------------|------------------------|
| COLD_WARN    | <-15000     | <-15°C      | 低温告警(sensor风险)    |
| COLD_HIGH    | <-25000     | <-25°C      | 严重低温               |
| OK           | 中间值       | 正常范围     |                         |
| WARN         | >85000      | >85°C       | 高温告警(接近降频)      |
| HIGH         | >95000      | >95°C       | 严重高温(已降频风险)    |
| CRIT         | >105000     | >105°C      | 临界(即将关断)         |

### 3.4 温度变化率检测

- 升温速率 > 5°C/s 且温度 > 85°C → 散热异常告警

## 4. 使用方法

### 4.1 修改 ai_config.json

在 `./model/ai_config.json` 中添加 health_log 配置（如已存在则修改）：

```json
{
  "health_log_enable": 1,
  "health_log_dir": "/mnt/sd",
  "health_log_modules": {
    "core": 1,
    "net": 1,
    "hw": 1,
    "bandwidth": 1,
    "latency": 1,
    "detect": 0,
    "stage": 0,
    "soft_send": 0,
    "pipe": 1,
    "disk": 0,
    "thermal": 1
  }
}
```

关键字段:
- `health_log_enable`: 1=启用日志落盘(高低温测试必须开启)
- `health_log_modules.thermal`: 1=启用热监控
- `health_log_modules.hw`: 1=启用硬件统计(VI/VPSS/NPU/VENC 驱动数据)
- `health_log_modules.pipe`: 1=启用管线健康汇总(包含各层判断)
- `health_log_modules.bandwidth`: 1=启用带宽统计(VI/VPSS/NPU/RTSP 吞吐量)
- `health_log_modules.latency`: 1=启用时延统计(NPU耗时/RTSP端到端)

### 4.2 运行测试

```bash
# 部署到设备后
cd /mnt/jmapp
# 确保 SD 卡可写
mkdir -p /mnt/sd

# 启动应用(正常启动流程)
./demo_ai &

# 监控日志
tail -f /mnt/sd/demo_ai_*.log

# 实时监控温度
while true; do cat /sys/class/thermal/thermal_zone*/temp; sleep 2; done

# CPU频率
while true; do cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq; sleep 2; done
```

### 4.3 日志分析

系统会根据温度变化自动输出不同级别的日志：

#### 正常情况（温度OK）
```
2026-08-03 10:00:00 [INFO] THERMAL_STATUS overall=OK throttle=0 zones=5 clks=3
2026-08-03 10:00:00 [INFO] THERMAL_ZONE cpu-thermal(CPU) temp=55.3C peak=56.0C min=22.0C trend=0.2C/s warn_cnt=0 status=0
2026-08-03 10:00:00 [INFO] THERMAL_ZONE npu-thermal(NPU) temp=52.1C peak=53.0C min=21.5C trend=0.1C/s warn_cnt=0 status=0
2026-08-03 10:00:00 [INFO] THERMAL_CLK cpu=cpu0=1200/1500MHz npu=800/800MHz ddr=1600/1600MHz
```

#### 高温告警
```
2026-08-03 14:30:00 [WARN] THERMAL_STATUS overall=WARN throttle=1 zones=5 clks=3
2026-08-03 14:30:00 [WARN] THERMAL_ZONE npu-thermal(NPU) temp=89.2C peak=89.2C min=30.1C trend=3.5C/s warn_cnt=3 status=1
2026-08-03 14:30:00 [INFO] THERMAL_CLK cpu=cpu0=800/1500MHz(THROTTLED) npu=400/800MHz(THROTTLED) ddr=1600/1600MHz
2026-08-03 14:30:00 [WARN] PIPE_HEALTH status=WARN vi=OK vpss=OK npu=WARN rtsp=OK net=OK ...
```

#### 低温告警
```
2026-08-04 06:00:00 [WARN] THERMAL_STATUS overall=COLD_WARN throttle=0 zones=5 clks=3
2026-08-04 06:00:00 [WARN] THERMAL_ZONE cpu-thermal(CPU) temp=-18.5C peak=55.0C min=-18.5C trend=-0.5C/s warn_cnt=5 status=4
2026-08-04 06:00:10 [WARN] HW_CHAIN_CORE vi_fps=0 vi_lost=1523 ...  <-- Sensor异常!
2026-08-04 06:00:10 [INFO] PIPE_HEALTH status=HIGH vi=WARN vpss=WARN npu=HIGH ...
```

### 4.4 故障定位流程

1. **查看温度状态** → `grep THERMAL_STATUS /mnt/sd/demo_ai_*.log`
   - 确定是否高/低温导致的异常

2. **查看硬件链** → `grep HW_CHAIN_CORE /mnt/sd/demo_ai_*.log`
   - vi_fps=0, vi_lost>0 → Sensor 层故障
   - vpss_reset>0 → ISP 异常复位

3. **查看管线健康** → `grep PIPE_HEALTH /mnt/sd/demo_ai_*.log`
   - vi=WARN → VI/Sensor问题
   - vpss=WARN → VPSS/ISP问题
   - npu=WARN/HIGH → NPU推理问题
   - rtsp=WARN → 推流问题
   - net=HIGH → 网络问题

4. **查看频率降频** → `grep THERMAL_CLK /mnt/sd/demo_ai_*.log`
   - THROTTLED 标记表明温度已触发降频

5. **交叉验证**
   - 如果温度正常但仍有异常 → 非温度问题
   - 如果温度过高且有降频/卡死 → 散热系统需要改善
   - 如果温度过低且VI异常 → Sensor低温特性需要确认

## 5. 离线日志分析工具

```bash
#!/bin/bash
# analyze_thermal_log.sh - 分析温度测试日志
LOG=${1:-/mnt/sd/demo_ai_*.log}

echo "=== 温度峰值 ==="
grep "THERMAL_ZONE" "$LOG" | awk '{print $4, $6, $8}' | sort -t= -k2 -nr | head -20

echo "=== 温度告警事件 ==="
grep "THERMAL_STATUS overall=WARN\|HIGH\|CRIT\|COLD" "$LOG"

echo "=== 降频事件 ==="
grep "THROTTLED" "$LOG"

echo "=== Sensor异常(VIO) ==="
grep "vi_fps=0\|vi_lost=[1-9]" "$LOG"

echo "=== 管线异常 ==="
grep "PIPE_HEALTH status=WARN\|HIGH" "$LOG"
```

## 6. 测试报告模板

```
高低温测试报告
===============
日期: 2026-08-03 ~ 2026-08-04
设备: GK1221 + IMX728
固件版本: V1.4.0
温度范围: -30°C ~ +85°C

测试结果:
  温度范围  | Sensor | 系统 | 应用 | 备注
  ---------|--------|------|------|-----
  -30°C    |  NG    | OK   | NG   | Sensor起振需3分钟，VI丢帧120帧
  -20°C    |  OK    | OK   | OK   | 稳定30fps
  -10°C    |  OK    | OK   | OK   | 正常
  +25°C    |  OK    | OK   | OK   | 基准
  +65°C    |  OK    | OK   | OK   | 正常
  +80°C    |  OK    | OK   | OK   | NPU温度86°C，未降频
  +85°C    |  OK    | WARN | OK   | NPU降频至400MHz，fps降至20
  +90°C    |  OK    | WARN | WARN | CPU降频800MHz，NPU fps 15

异常分析:
  - -30°C: IMX728低温起振慢，需预热方案或更换低温sensor
  - +85°C以上: NPU/CPU降频，需增加散热片或降低推理负载
```

## 7. 注意事项

1. **高低温测试前** 确保 SD 卡有足够空间（建议 > 8GB）
2. **温度变化速率** 建议 ≤ 1°C/min，避免热冲击
3. **每个温度点** 驻留不少于 30 分钟（参考 2h 标准）
4. **启动后等待** 至少 5 分钟待温度稳定再开始记录
5. **低温测试** 建议低温箱开机后等待 30 分钟以上再给设备上电
6. **高温极限测试** 需监控 THERMAL_CRIT 事件，出现后立即停止测试
7. **日志保存** 每次测试后保留完整日志文件用于离线分析

## 8. 常见问题

### Q: 日志中看不到 THERMAL 相关输出？
A: 检查 `ai_config.json` 中 `health_log_modules.thermal` 是否为 1，以及 `/sys/class/thermal/` 目录是否存在。

### Q: 温度值为0?
A: 系统可能没有 thermal zone 驱动，改用 dmesg 查看 `thermal` 相关内核日志。

### Q: 频率显示异常?
A: 确认 `/sys/devices/system/cpu/cpufreq/` 和 `/proc/umap/npu` 路径存在。