// /*
//  * demo_ai high/low temperature monitor — implementation
//  *
//  * 采集来源:
//  *   /sys/class/thermal/thermal_zone*/temp  (标准 thermal, 需 CONFIG_THERMAL)
//  *   /sys/class/hwmon/hwmon*/temp*_input     (ARM 平台备选)
//  *   /proc/umap/npu                          (XMedia NPU 温度字段,如有)
//  *
//  * GK1221 平台 (CONFIG_THERMAL is not set, 无 cpufreq):
//  *   /proc/temperature     → 芯片温度 (e.g. "Temperature      : 82")
//  *   /proc/ddr_bandwidth   → DDR 带宽利用率辅助热负载判断
//  *   /proc/ddr_info        → DDR 类型
//  *   /proc/interrupts      → NPU/VI/VPSS/VENC 中断率异常检测
//  */

#include "demo_thermal_monitor.h"
#include "demo_health_log.h"
#include "demo_main.h"   /* extern g_adas_config: 运行态停止/恢复模型算法 */

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-truncation"

static int g_thermal_disk_enable = 0;
static int g_thermal_serial_enable = 0;

/* ── 持续超温保护状态机 ──
 * g_npu_protect_state:     0=正常 1=超温计时中
 * g_npu_protect_triggered: 1=已触发停止模型算法（降温后恢复）
 * g_overheat_start:        超温计时起点(CLOCK_MONOTONIC) */
static int g_npu_protect_state = 0;
static int g_npu_protect_triggered = 0;
static struct timespec g_overheat_start;

#define THERMAL_LOG(fmt, ...) do { \
    if (g_thermal_disk_enable) DEMO_LOG_I(fmt, ##__VA_ARGS__); \
    if (g_thermal_serial_enable) printf(fmt "\n", ##__VA_ARGS__); \
} while(0)

static void mem_zero(void *dst, size_t len)
{
    size_t i;
    unsigned char *p = (unsigned char *)dst;
    for (i = 0; i < len; i++) p[i] = 0;
}

static int sysfs_read_int(const char *path, int *out)
{
    FILE *fp = fopen(path, "r");
    char buf[64];

    if (fp == NULL) return -1;
    if (fgets(buf, sizeof(buf), fp) == NULL) { fclose(fp); return -1; }
    fclose(fp);
    *out = atoi(buf);
    return 0;
}

static int sysfs_read_str(const char *path, char *out, size_t outsz)
{
    FILE *fp = fopen(path, "r");
    size_t n;

    if (fp == NULL) return -1;
    if (fgets(out, (int)outsz, fp) == NULL) { fclose(fp); return -1; }
    fclose(fp);
    n = strlen(out);
    while (n > 0 && (out[n - 1] == '\n' || out[n - 1] == '\r')) out[--n] = '\0';
    return 0;
}

/* ── GK1221: 读取 /proc/ddr_bandwidth ── */
static int gk1221_read_ddr_bandwidth(int *bw_percent, char *ddr_type, size_t ddr_type_sz)
{
    FILE *fp;
    char line[128];

    *bw_percent = -1;
    if (ddr_type != NULL) ddr_type[0] = '\0';

    fp = fopen("/proc/ddr_bandwidth", "r");
    if (fp != NULL) {
        while (fgets(line, sizeof(line), fp) != NULL) {
            float val;
            if (sscanf(line, "Bandwidth Util: %f", &val) == 1) {
                *bw_percent = (int)(val + 0.5f);
                break;
            }
        }
        fclose(fp);
    }

    if (ddr_type != NULL && ddr_type_sz > 0) {
        fp = fopen("/proc/ddr_info", "r");
        if (fp != NULL) {
            while (fgets(line, sizeof(line), fp) != NULL) {
                char typ[64];
                if (sscanf(line, "DDR Type: %63s", typ) == 1) {
                    snprintf(ddr_type, ddr_type_sz, "%s", typ);
                    break;
                }
            }
            fclose(fp);
        }
    }

    return (*bw_percent >= 0) ? 0 : -1;
}

/* ── GK1221: 读取 /proc/temperature (芯片温度) ── */
/* 格式: "Temperature      : 82"  → 返回摄氏度, temp_c 输出实际温度 */
static int gk1221_read_proc_temperature(int *temp_c)
{
    FILE *fp;
    char line[128];

    *temp_c = -1;

    fp = fopen("/proc/temperature", "r");
    if (fp == NULL) return -1;

    while (fgets(line, sizeof(line), fp) != NULL) {
        int val;
        if (sscanf(line, "Temperature : %d", &val) == 1 ||
            sscanf(line, "Temperature: %d", &val) == 1 ||
            sscanf(line, "%d", &val) == 1) {
            *temp_c = val;
            break;
        }
    }
    fclose(fp);

    return (*temp_c >= -50) ? 0 : -1;
}

/* ── GK1221: 读取 /proc/interrupts 并跟踪关键中断 ── */
static int gk1221_scan_interrupts(unsigned long long *counts, char names[][32],
                                   int max_irqs)
{
    static const char *target_names[] = {
        "npu", "vi_cap0", "vi_proc0", "vpss0",
        "intr_vo", "VEDU_0", "ive", "GDC0"
    };
    static const int target_count = sizeof(target_names) / sizeof(target_names[0]);
    FILE *fp;
    char line[256];
    int found = 0;
    int i;

    fp = fopen("/proc/interrupts", "r");
    if (fp == NULL) return 0;

    while (fgets(line, sizeof(line), fp) != NULL && found < max_irqs) {
        unsigned int irq_num;
        unsigned long long cpu0, cpu1;
        char irq_name[64];

        if (sscanf(line, "%u: %llu %llu %*s %*s %*s %63s",
                   &irq_num, &cpu0, &cpu1, irq_name) >= 4) {
            for (i = 0; i < target_count && found < max_irqs; i++) {
                if (strstr(irq_name, target_names[i]) != NULL) {
                    counts[found] = cpu0 + cpu1;
                    snprintf(names[found], 32, "%s", target_names[i]);
                    found++;
                    break;
                }
            }
        }
    }
    fclose(fp);

    return found;
}

/* ── GK1221: 从 /proc/interrupts 获取 NPU 中断计数 ── */
static unsigned long long gk1221_get_npu_irq_count(void)
{
    FILE *fp;
    char line[256];
    unsigned long long count = 0;

    fp = fopen("/proc/interrupts", "r");
    if (fp == NULL) return 0;

    while (fgets(line, sizeof(line), fp) != NULL) {
        unsigned int irq_num;
        unsigned long long cpu0, cpu1;
        char irq_name[64];

        if (sscanf(line, "%u: %llu %llu %*s %*s %*s %63s",
                   &irq_num, &cpu0, &cpu1, irq_name) >= 4) {
            if (strstr(irq_name, "npu") != NULL) {
                count = cpu0 + cpu1;
                break;
            }
        }
    }
    fclose(fp);
    return count;
}

/* ── GK1221: 检测是否 GK1221 平台 ── */
static int gk1221_is_platform(void)
{
    DIR *thermal_dir = opendir("/sys/class/thermal");
    if (thermal_dir != NULL) {
        closedir(thermal_dir);
        return 0;
    }
    FILE *fp = fopen("/proc/ddr_bandwidth", "r");
    if (fp != NULL) { fclose(fp); return 1; }
    return 1;
}

/* ── 读取 /proc/loadavg CPU 负载 ── */
static float read_loadavg(void)
{
    FILE *fp = fopen("/proc/loadavg", "r");
    float load = -1.0f;
    if (fp) { fscanf(fp, "%f", &load); fclose(fp); }
    return load;
}

/* ── 读取 /proc/meminfo MemFree ── */
static int read_memfree_kb(void)
{
    FILE *fp = fopen("/proc/meminfo", "r");
    char line[128];
    int free_kb = -1;
    if (fp == NULL) return -1;
    while (fgets(line, sizeof(line), fp)) {
        if (sscanf(line, "MemFree: %d", &free_kb) == 1) break;
    }
    fclose(fp);
    return free_kb;
}

/* ── 读取 /proc/diskstats SD 卡写耗时 ── */
static unsigned long long read_sd_wr_ms(void)
{
    FILE *fp = fopen("/proc/diskstats", "r");
    char line[256];
    if (fp == NULL) return 0;
    while (fgets(line, sizeof(line), fp)) {
        unsigned long long dummy, wr_ms;
        if (strstr(line, "mmcblk")) {
            /* /proc/diskstats: maj min name rd_comp rd_merge rd_sec rd_ms
             *   wr_comp wr_merge wr_sec wr_ms io_prog io_ms io_ms_w ... */
            if (sscanf(line, "%llu %llu %*s %llu %llu %llu %llu %llu %llu %llu %llu",
                       &dummy, &dummy, &dummy, &dummy, &dummy, &dummy,
                       &dummy, &dummy, &dummy, &wr_ms) >= 10) {
                fclose(fp);
                return wr_ms;
            }
        }
    }
    fclose(fp);
    return 0;
}

/* ── 构建 DDR BW 合成 thermal zone ── */
static void gk1221_build_ddr_bw_zone(demo_thermal_zone *z, int bw_percent)
{
    mem_zero(z, sizeof(*z));
    z->id = DEMO_THERMAL_SOURCE_DDR_BW;
    snprintf(z->name, sizeof(z->name), "ddr_bw_proxy");
    snprintf(z->sysfs_path, sizeof(z->sysfs_path), "/proc/ddr_bandwidth");
    z->temp_mc = 25000 + bw_percent * 800;
    z->peak_mc = z->temp_mc;
    z->min_mc = z->temp_mc;
    z->history_mc[0] = z->temp_mc;
    z->history_idx = 1;
    if (bw_percent >= DEMO_THERMAL_DDR_BW_CRIT)
        z->status = DEMO_THERMAL_STATUS_CRIT;
    else if (bw_percent >= DEMO_THERMAL_DDR_BW_WARN)
        z->status = DEMO_THERMAL_STATUS_WARN;
    else
        z->status = DEMO_THERMAL_STATUS_OK;
    if (z->status != DEMO_THERMAL_STATUS_OK) z->warn_count++;
    else z->warn_count = 0;
}

/* ── 构建 NPU IRQ 合成 thermal zone ── */
static void gk1221_build_npu_irq_zone(demo_thermal_zone *z,
                                       unsigned long long irq_delta,
                                       int sampling_interval_s)
{
    unsigned long long irq_rate = (sampling_interval_s > 0)
        ? (irq_delta / (unsigned long long)sampling_interval_s) : 0;
    int synthetic_temp = (int)(25000 + (irq_rate * 600 / 1000));
    if (synthetic_temp > 150000) synthetic_temp = 150000;
    if (synthetic_temp < -40000) synthetic_temp = -40000;
    mem_zero(z, sizeof(*z));
    z->id = DEMO_THERMAL_SOURCE_NPU_IRQ;
    snprintf(z->name, sizeof(z->name), "npu_irq_proxy");
    snprintf(z->sysfs_path, sizeof(z->sysfs_path), "/proc/interrupts:npu");
    z->temp_mc = synthetic_temp;
    z->peak_mc = synthetic_temp;
    z->min_mc = synthetic_temp;
    z->history_mc[0] = z->temp_mc;
    z->history_idx = 1;
    if (irq_rate >= 80000)
        z->status = DEMO_THERMAL_STATUS_CRIT;
    else if (irq_rate >= (unsigned long long)DEMO_THERMAL_NPU_IRQ_DELTA_WARN)
        z->status = DEMO_THERMAL_STATUS_WARN;
    else
        z->status = DEMO_THERMAL_STATUS_OK;
    if (z->status != DEMO_THERMAL_STATUS_OK) z->warn_count++;
    else z->warn_count = 0;
}


static void zone_set_status(demo_thermal_zone *z, int temp_mc)
{
    if (temp_mc >= DEMO_THERMAL_CRIT_MC)      z->status = DEMO_THERMAL_STATUS_CRIT;
    else if (temp_mc >= DEMO_THERMAL_HIGH_MC)  z->status = DEMO_THERMAL_STATUS_HIGH;
    else if (temp_mc >= DEMO_THERMAL_WARN_MC)  z->status = DEMO_THERMAL_STATUS_WARN;
    else if (temp_mc <= DEMO_THERMAL_COLD_WARN_MC) z->status = DEMO_THERMAL_STATUS_COLD_WARN;
    else z->status = DEMO_THERMAL_STATUS_OK;
    if (z->status != DEMO_THERMAL_STATUS_OK) z->warn_count++;
    else z->warn_count = 0;
}

static demo_thermal_source_id zone_type_to_source(const char *type)
{
    if (type == NULL) return DEMO_THERMAL_SOURCE_BOARD;
    if (strstr(type, "cpu") || strstr(type, "CPU")) return DEMO_THERMAL_SOURCE_CPU;
    if (strstr(type, "npu") || strstr(type, "NPU") || strstr(type, "nna")) return DEMO_THERMAL_SOURCE_NPU;
    if (strstr(type, "ddr") || strstr(type, "DDR") || strstr(type, "dram")) return DEMO_THERMAL_SOURCE_DDR;
    if (strstr(type, "sensor") || strstr(type, "SENSOR")) return DEMO_THERMAL_SOURCE_SENSOR;
    if (strstr(type, "pmic") || strstr(type, "PMIC")) return DEMO_THERMAL_SOURCE_PMIC;
    if (strstr(type, "ambient") || strstr(type, "amb")) return DEMO_THERMAL_SOURCE_AMBIENT;
    return DEMO_THERMAL_SOURCE_BOARD;
}

static int scan_thermal_zones(demo_thermal_zone *zones, int max_zones)
{
    DIR *dir;
    struct dirent *ent;
    int count = 0;
    char path[256];

    dir = opendir("/sys/class/thermal");
    if (dir != NULL) {
        while ((ent = readdir(dir)) != NULL && count < max_zones) {
            int temp_mc;
            char type[64];
            demo_thermal_zone *z;
            if (strncmp(ent->d_name, "thermal_zone", 12) != 0) continue;
            snprintf(path, sizeof(path), "/sys/class/thermal/%s/temp", ent->d_name);
            if (sysfs_read_int(path, &temp_mc) != 0) continue;
            snprintf(path, sizeof(path), "/sys/class/thermal/%s/type", ent->d_name);
            if (sysfs_read_str(path, type, sizeof(type)) != 0)
                snprintf(type, sizeof(type), "%s", ent->d_name);
            z = &zones[count];
            mem_zero(z, sizeof(*z));
            z->id = zone_type_to_source(type);
            snprintf(z->name, sizeof(z->name), "%s", type);
            snprintf(z->sysfs_path, sizeof(z->sysfs_path), "/sys/class/thermal/%s/temp", ent->d_name);
            z->temp_mc = temp_mc;
            z->peak_mc = temp_mc;
            z->min_mc = temp_mc;
            z->history_mc[0] = temp_mc;
            z->history_idx = 1;
            zone_set_status(z, temp_mc);
            count++;
        }
        closedir(dir);
    }

    if (count == 0) {
        int hwi;
        for (hwi = 0; hwi < 8 && count < max_zones; hwi++) {
            char base[128], name[64];
            int ti, temp_mc;
            snprintf(base, sizeof(base), "/sys/class/hwmon/hwmon%d", hwi);
            snprintf(path, sizeof(path), "%s/name", base);
            if (sysfs_read_str(path, name, sizeof(name)) != 0) continue;
            for (ti = 1; ti <= 3 && count < max_zones; ti++) {
                demo_thermal_zone *z;
                snprintf(path, sizeof(path), "%s/temp%d_input", base, ti);
                if (sysfs_read_int(path, &temp_mc) != 0) continue;
                z = &zones[count];
                mem_zero(z, sizeof(*z));
                z->id = zone_type_to_source(name);
                snprintf(z->name, sizeof(z->name), "%s_t%d", name, ti);
                snprintf(z->sysfs_path, sizeof(z->sysfs_path), "%s/temp%d_input", base, ti);
                z->temp_mc = temp_mc; z->peak_mc = temp_mc; z->min_mc = temp_mc;
                z->history_mc[0] = temp_mc; z->history_idx = 1;
                zone_set_status(z, temp_mc);
                count++;
            }
        }
    }
    return count;
}


static int scan_cpu_freqs(demo_thermal_clk *clks, int max_clks)
{
    DIR *dir;
    struct dirent *ent;
    int count = 0;
    char base[64], path[256];
    int i;

    dir = opendir("/sys/devices/system/cpu/cpufreq");
    if (dir != NULL) {
        while ((ent = readdir(dir)) != NULL && count < max_clks) {
            int freq_khz, freq_max, freq_min;
            char gov[64];
            demo_thermal_clk *c;
            if (strncmp(ent->d_name, "policy", 6) != 0) continue;
            snprintf(base, sizeof(base), "/sys/devices/system/cpu/cpufreq/%s", ent->d_name);
            snprintf(path, sizeof(path), "%s/scaling_cur_freq", base);
            if (sysfs_read_int(path, &freq_khz) != 0) continue;
            snprintf(path, sizeof(path), "%s/scaling_max_freq", base); sysfs_read_int(path, &freq_max);
            snprintf(path, sizeof(path), "%s/scaling_min_freq", base); sysfs_read_int(path, &freq_min);
            c = &clks[count];
            mem_zero(c, sizeof(*c));
            snprintf(c->name, sizeof(c->name), "cpu_%.24s", ent->d_name);
            snprintf(c->sysfs_path, sizeof(c->sysfs_path), "%s/scaling_cur_freq", base);
            c->freq_khz = (unsigned int)freq_khz;
            c->freq_max_khz = (unsigned int)(freq_max > 0 ? freq_max : freq_khz);
            c->freq_min_khz = (unsigned int)freq_min;
            c->throttled = -1;
            if (freq_khz > 0 && freq_max > 0 && freq_khz < freq_max) {
                snprintf(path, sizeof(path), "%s/scaling_governor", base);
                if (sysfs_read_str(path, gov, sizeof(gov)) == 0 &&
                    (strcmp(gov, "step_wise") == 0 || strstr(gov, "thermal")))
                    c->throttled = 1;
                else if (freq_khz < (int)(freq_max * 80u / 100u))
                    c->throttled = 0;
            }
            count++;
        }
        closedir(dir);
    }

    if (count == 0) {
        for (i = 0; i < 8 && count < max_clks; i++) {
            int freq_khz, freq_max;
            demo_thermal_clk *c;
            snprintf(base, sizeof(base), "/sys/devices/system/cpu/cpu%d/cpufreq", i);
            snprintf(path, sizeof(path), "%s/scaling_cur_freq", base);
            if (sysfs_read_int(path, &freq_khz) != 0) continue;
            snprintf(path, sizeof(path), "%s/scaling_max_freq", base); sysfs_read_int(path, &freq_max);
            c = &clks[count];
            mem_zero(c, sizeof(*c));
            snprintf(c->name, sizeof(c->name), "cpu%d", i);
            snprintf(c->sysfs_path, sizeof(c->sysfs_path), "%s/scaling_cur_freq", base);
            c->freq_khz = (unsigned int)freq_khz;
            c->freq_max_khz = (unsigned int)(freq_max > 0 ? freq_max : freq_khz);
            c->freq_min_khz = 0;
            c->throttled = (freq_khz > 0 && freq_max > 0 && freq_khz < (int)(freq_max * 80u / 100u)) ? 0 : -1;
            count++;
        }
    }
    return count;
}

static void add_npu_clk(demo_thermal_clk *clks, int *count, int max_clks)
{
    FILE *fp = fopen("/proc/umap/npu", "r");
    char line[256];
    unsigned int npu_freq = 0;

    if (fp == NULL) {
        unsigned long long irq_count = gk1221_get_npu_irq_count();
        if (*count < max_clks && irq_count > 0) {
            demo_thermal_clk *c = &clks[*count];
            mem_zero(c, sizeof(*c));
            snprintf(c->name, sizeof(c->name), "npu_irq");
            snprintf(c->sysfs_path, sizeof(c->sysfs_path), "/proc/interrupts:npu");
            c->freq_khz = (unsigned int)(irq_count % 1000000u);
            c->freq_max_khz = c->freq_khz;
            c->freq_min_khz = 0;
            c->throttled = -1;
            (*count)++;
        }
        return;
    }
    while (fgets(line, sizeof(line), fp) != NULL) {
        if (strstr(line, "frequency") || strstr(line, "freq")) {
            char *p = strstr(line, "------");
            if (p != NULL) npu_freq = (unsigned int)atoi(p + 6);
        }
    }
    fclose(fp);
    if (*count < max_clks && npu_freq > 0) {
        demo_thermal_clk *c = &clks[*count];
        mem_zero(c, sizeof(*c));
        snprintf(c->name, sizeof(c->name), "npu");
        snprintf(c->sysfs_path, sizeof(c->sysfs_path), "/proc/umap/npu");
        c->freq_khz = npu_freq * 1000u;
        c->freq_max_khz = c->freq_khz;
        c->throttled = -1;
        (*count)++;
    }
}


static void add_ddr_clk(demo_thermal_clk *clks, int *count, int max_clks)
{
    int ddr_mhz = -1;
    FILE *fp = fopen("/proc/umap/ddr_ost_qos", "r");
    char line[256];

    if (fp == NULL) {
        int bw_percent = -1;
        char ddr_type[64] = "";
        if (gk1221_read_ddr_bandwidth(&bw_percent, ddr_type, sizeof(ddr_type)) == 0
            && *count < max_clks && bw_percent > 0) {
            demo_thermal_clk *c = &clks[*count];
            mem_zero(c, sizeof(*c));
            snprintf(c->name, sizeof(c->name), "ddr_bw");
            snprintf(c->sysfs_path, sizeof(c->sysfs_path), "/proc/ddr_bandwidth");
            c->freq_khz = (unsigned int)bw_percent * 20u * 1000u;
            c->freq_max_khz = 2000u * 1000u;
            c->freq_min_khz = 0;
            c->throttled = (bw_percent >= DEMO_THERMAL_DDR_BW_WARN) ? 1 : -1;
            (*count)++;
        }
        return;
    }
    while (fgets(line, sizeof(line), fp) != NULL) {
        char type[32];
        if (sscanf(line, "%31s %d", type, &ddr_mhz) >= 2 &&
            (strstr(line, "ddr_freq") != NULL || ddr_mhz > 0))
            break;
        if (strstr(line, "ddr_freq") && strstr(line, "------")) {
            char *p = strstr(line, "------");
            if (p != NULL) ddr_mhz = atoi(p + 6);
        }
    }
    fclose(fp);
    if (*count < max_clks && ddr_mhz > 0) {
        demo_thermal_clk *c = &clks[*count];
        mem_zero(c, sizeof(*c));
        snprintf(c->name, sizeof(c->name), "ddr");
        snprintf(c->sysfs_path, sizeof(c->sysfs_path), "/proc/umap/ddr_ost_qos");
        c->freq_khz = (unsigned int)ddr_mhz * 1000u;
        c->freq_max_khz = c->freq_khz;
        c->throttled = -1;
        (*count)++;
    }
}

static int scan_gk1221_proxy_metrics(demo_thermal_state *state)
{
    int bw_percent = -1;
    char ddr_type[64] = "";
    int synthetic_count = 0;

    /* ── DDR 带宽辅助指标 ── */
    gk1221_read_ddr_bandwidth(&bw_percent, ddr_type, sizeof(ddr_type));
    state->ddr_bw_percent = bw_percent;
    if (bw_percent > state->ddr_bw_peak) state->ddr_bw_peak = bw_percent;

    if (bw_percent >= 0 && state->zone_count < DEMO_THERMAL_ZONE_MAX) {
        gk1221_build_ddr_bw_zone(&state->zones[state->zone_count], bw_percent);
        state->zone_count++;
        synthetic_count++;
    }

    /* ── NPU 中断率辅助指标 ── */
    {
        unsigned long long irq_curr[DEMO_THERMAL_IRQ_TRACK_MAX];
        char irq_names[DEMO_THERMAL_IRQ_TRACK_MAX][32];
        int irq_count;
        int i;
        int sampling_interval_s = 2;

        irq_count = gk1221_scan_interrupts(irq_curr, irq_names,
                                            DEMO_THERMAL_IRQ_TRACK_MAX);
        if (irq_count > 0) {
            for (i = 0; i < irq_count && i < DEMO_THERMAL_IRQ_TRACK_MAX; i++) {
                unsigned long long delta = 0;
                if (state->irq_prev[i] > 0 && irq_curr[i] >= state->irq_prev[i])
                    delta = irq_curr[i] - state->irq_prev[i];
                state->irq_curr[i] = irq_curr[i];
                snprintf(state->irq_names[i], sizeof(state->irq_names[i]),
                         "%s", irq_names[i]);
                if (strstr(irq_names[i], "npu") != NULL && delta > 0 &&
                    state->zone_count < DEMO_THERMAL_ZONE_MAX) {
                    gk1221_build_npu_irq_zone(
                        &state->zones[state->zone_count],
                        delta, sampling_interval_s);
                    state->zone_count++;
                    synthetic_count++;
                }
            }
            state->irq_count = irq_count;
            if (state->irq_prev[0] == 0) {
                for (i = 0; i < irq_count; i++)
                    state->irq_prev[i] = irq_curr[i];
            }
        }
    }
    return synthetic_count;
}

/* ── 中断增量跟踪: 所有平台 ── */
static void scan_interrupts_always(demo_thermal_state *state)
{
    unsigned long long irq_curr[DEMO_THERMAL_IRQ_TRACK_MAX];
    char irq_names[DEMO_THERMAL_IRQ_TRACK_MAX][32];
    int irq_count;
    int i;

    irq_count = gk1221_scan_interrupts(irq_curr, irq_names,
                                        DEMO_THERMAL_IRQ_TRACK_MAX);
    if (irq_count > 0) {
        for (i = 0; i < irq_count && i < DEMO_THERMAL_IRQ_TRACK_MAX; i++) {
            state->irq_curr[i] = irq_curr[i];
            snprintf(state->irq_names[i], sizeof(state->irq_names[i]),
                     "%s", irq_names[i]);
        }
        state->irq_count = irq_count;
        if (state->irq_prev[0] == 0) {
            for (i = 0; i < irq_count; i++)
                state->irq_prev[i] = irq_curr[i];
        }
    }
}


int demo_thermal_monitor_init(void)
{
    int temp_c = -1;
    DEMO_LOG_I("THERMAL_INIT scanning sysfs thermal/cpufreq...");
    if (gk1221_is_platform()) {
        if (gk1221_read_proc_temperature(&temp_c) == 0) {
            DEMO_LOG_I("THERMAL_INIT GK1221 platform detected: "
                       "/proc/temperature=%dC, "
                       "aux metrics (ddr_bw + npu_irq) enabled", temp_c);
        } else {
            DEMO_LOG_I("THERMAL_INIT GK1221 platform detected: "
                       "/proc/temperature unavailable, "
                       "proxy metrics only (ddr_bw + npu_irq)");
        }
    }
    return 0;
}

int demo_thermal_monitor_sample(demo_thermal_state *state)
{
    int i, ret;

    if (state == NULL) return -1;

    {
        unsigned long long prev_irq[DEMO_THERMAL_IRQ_TRACK_MAX];
        int prev_zero_count[DEMO_THERMAL_IRQ_TRACK_MAX];
        int prev_irq_count = state->irq_count;
        int prev_ddr_peak = state->ddr_bw_peak;
        memcpy(prev_irq, state->irq_prev, sizeof(prev_irq));
        memcpy(prev_zero_count, state->irq_zero_count, sizeof(prev_zero_count));
        mem_zero(state, sizeof(*state));
        memcpy(state->irq_prev, prev_irq, sizeof(prev_irq));
        memcpy(state->irq_zero_count, prev_zero_count, sizeof(prev_zero_count));
        state->irq_count = prev_irq_count;
        state->ddr_bw_peak = prev_ddr_peak;
    }

    state->last_update = time(NULL);
    state->gk1221_platform = gk1221_is_platform();

    state->zone_count = scan_thermal_zones(state->zones, DEMO_THERMAL_ZONE_MAX);

    /* /proc/temperature 任何平台都尝试 */
    {
        int temp_c = -1;
        if (gk1221_read_proc_temperature(&temp_c) == 0 &&
            state->zone_count < DEMO_THERMAL_ZONE_MAX) {
            demo_thermal_zone *z = &state->zones[state->zone_count];
            state->proc_temperature_c = temp_c;
            mem_zero(z, sizeof(*z));
            z->id = DEMO_THERMAL_SOURCE_BOARD;
            snprintf(z->name, sizeof(z->name), "chip_temp");
            snprintf(z->sysfs_path, sizeof(z->sysfs_path), "/proc/temperature");
            z->temp_mc = temp_c * 1000;
            z->peak_mc = z->temp_mc;
            z->min_mc = z->temp_mc;
            z->history_mc[0] = z->temp_mc;
            z->history_idx = 1;
            zone_set_status(z, z->temp_mc);
            state->zone_count++;
        }
    }

    /* P0 辅助指标: CPU负载 + 内存 + SD写错误 */
    state->cpu_load_1min = read_loadavg();
    state->mem_free_kb = read_memfree_kb();
    state->sd_wr_ms = read_sd_wr_ms();

    /* DDR 带宽 + NPU IRQ 代理: GK1221 必须, 标准平台作为辅助 */
    if (state->gk1221_platform || state->zone_count == 0) {
        scan_gk1221_proxy_metrics(state);
    }

    /* 中断增量跟踪: 所有平台都做, 用于判断硬件模块是否卡死 */
    scan_interrupts_always(state);

    for (i = 0; i < state->zone_count; i++) {
        demo_thermal_zone *z = &state->zones[i];
        int idx = z->history_idx % DEMO_THERMAL_HISTORY;
        int prev_idx = idx > 0 ? (idx - 1) : (DEMO_THERMAL_HISTORY - 1);
        int prev_temp = z->history_mc[prev_idx];

        z->history_mc[idx] = z->temp_mc;
        z->history_idx++;
        if (z->history_idx >= 2) z->trend_mc_per_s = (z->temp_mc - prev_temp) / 2;
        if (z->temp_mc > z->peak_mc) z->peak_mc = z->temp_mc;
        if (z->min_mc == 0 || z->temp_mc < z->min_mc) z->min_mc = z->temp_mc;
        if (z->id != DEMO_THERMAL_SOURCE_DDR_BW &&
            z->id != DEMO_THERMAL_SOURCE_NPU_IRQ) {
            zone_set_status(z, z->temp_mc);
        }
    }

    state->clk_count = scan_cpu_freqs(state->clks, DEMO_THERMAL_CLK_MAX);
    add_npu_clk(state->clks, &state->clk_count, DEMO_THERMAL_CLK_MAX);
    add_ddr_clk(state->clks, &state->clk_count, DEMO_THERMAL_CLK_MAX);

    state->overall_status = DEMO_THERMAL_STATUS_OK;
    state->throttle_active = 0;
    for (i = 0; i < state->zone_count; i++) {
        demo_thermal_zone *z = &state->zones[i];
        if (z->status > state->overall_status) state->overall_status = z->status;
        if (z->trend_mc_per_s > DEMO_THERMAL_RISE_RATE_WARN
            && z->temp_mc > DEMO_THERMAL_WARN_MC)
            if (state->overall_status < DEMO_THERMAL_STATUS_WARN)
                state->overall_status = DEMO_THERMAL_STATUS_WARN;
    }
    for (i = 0; i < state->clk_count; i++)
        if (state->clks[i].throttled == 1) state->throttle_active = 1;

    if (state->overall_status >= DEMO_THERMAL_STATUS_CRIT) ret = 2;
    else if (state->overall_status >= DEMO_THERMAL_STATUS_WARN) ret = 1;
    else ret = 0;
    return ret;
}


void demo_thermal_monitor_log(const demo_thermal_state *state)
{
    int i;
    unsigned long long npu_delta = 0, vo_delta = 0;
    int cpu_freq_cur = 0, cpu_freq_max = 0, cpu_throttled = 0;
    const char *diag = "OK";

    if (state == NULL) return;

    /* 提取关键指标 */
    for (i = 0; i < state->clk_count; i++) {
        if (strstr(state->clks[i].name, "cpu")) {
            cpu_freq_cur = (int)(state->clks[i].freq_khz / 1000u);
            cpu_freq_max = (int)(state->clks[i].freq_max_khz / 1000u);
            if (state->clks[i].throttled == 1) cpu_throttled = 1;
        }
    }

    for (i = 0; i < state->irq_count && i < DEMO_THERMAL_IRQ_TRACK_MAX; i++) {
        unsigned long long delta = 0;
        if (state->irq_prev[i] > 0 && state->irq_curr[i] >= state->irq_prev[i])
            delta = state->irq_curr[i] - state->irq_prev[i];

        if (strstr(state->irq_names[i], "npu")) npu_delta = delta;
        if (strstr(state->irq_names[i], "intr_vo")) vo_delta = delta;

        /* 防抖: 归零累计, 非零清零 */
        if (delta == 0 && state->irq_prev[i] > 0)
            ((demo_thermal_state *)state)->irq_zero_count[i]++;
        else
            ((demo_thermal_state *)state)->irq_zero_count[i] = 0;
    }

    /* 诊断: 优先级从高到低 */
    if (state->proc_temperature_c >= 85)
        diag = "CHIP_OVERHEAT";
    else if (state->proc_temperature_c <= -10)
        diag = "CHIP_COLD";
    else if (cpu_throttled)
        diag = "CPU_THROTTLED";

    /* 中断归零 ≥3 次 → STALL */
    for (i = 0; i < state->irq_count && i < DEMO_THERMAL_IRQ_TRACK_MAX; i++) {
        if (state->irq_zero_count[i] >= 3) {
            if (strstr(state->irq_names[i], "npu") && diag[0] == 'O')
                diag = "NPU_STALL";
            if (strstr(state->irq_names[i], "intr_vo") && diag[0] == 'O')
                diag = "VO_STALL";
            if (strstr(state->irq_names[i], "vi_proc0") && diag[0] == 'O')
                diag = "VI_STALL";
        }
    }

    /* ── 单行输出: SYS / HW / MOD 分层 ── */
    {
        static int full_count = 0;
        int npu_stall = 0, vo_stall = 0;
        for (i = 0; i < state->irq_count && i < DEMO_THERMAL_IRQ_TRACK_MAX; i++) {
            if (state->irq_zero_count[i] >= 3) {
                if (strstr(state->irq_names[i], "npu"))     npu_stall = 1;
                if (strstr(state->irq_names[i], "intr_vo")) vo_stall = 1;
            }
        }

        full_count++;

        /* 精简版: 每次打印 */
        {
            char brief[256];
            snprintf(brief, sizeof(brief),
                     "THERMAL: SYS=%s | HW temp=%dC cpu=%d/%d%s | MOD npu=%llu%s vo=%llu%s | load=%.1f mem=%dM wr_ms=%llu",
                     diag, state->proc_temperature_c,
                     cpu_freq_cur, cpu_freq_max, cpu_throttled ? "(T)" : "",
                     npu_delta, npu_stall ? "(S)" : "",
                     vo_delta, vo_stall ? "(S)" : "",
                     state->cpu_load_1min,
                     state->mem_free_kb / 1024,
                     state->sd_wr_ms);
            THERMAL_LOG("%s", brief);
        }

        /* 完整版: 每 2 秒 (第 4 次) 打印全部中断 */
        if (full_count % 4 == 0) {
            char full[512];
            int pos = 0;
            pos += snprintf(full + pos, sizeof(full) - (size_t)pos,
                            "THERMAL_FULL: SYS=%s | HW temp=%dC cpu=%d/%d%s | MOD",
                            diag, state->proc_temperature_c,
                            cpu_freq_cur, cpu_freq_max,
                            cpu_throttled ? "(T)" : "");
            for (i = 0; i < state->irq_count && i < DEMO_THERMAL_IRQ_TRACK_MAX; i++) {
                /* 跳过不需要显示的模块 */
                if (strstr(state->irq_names[i], "vi_cap0") ||
                    strstr(state->irq_names[i], "vi_proc0") ||
                    strstr(state->irq_names[i], "vpss0") ||
                    strstr(state->irq_names[i], "GDC0"))
                    continue;
                unsigned long long d = 0;
                int stalled = 0;
                if (state->irq_prev[i] > 0 && state->irq_curr[i] >= state->irq_prev[i])
                    d = state->irq_curr[i] - state->irq_prev[i];
                if (state->irq_zero_count[i] >= 3) stalled = 1;
                pos += snprintf(full + pos, sizeof(full) - (size_t)pos,
                                " %s=%llu%s", state->irq_names[i], d,
                                stalled ? "(S)" : "");
                if (pos >= (int)sizeof(full) - 8) break;
            }
            THERMAL_LOG("%s", full);
            /* 补充 P0 指标 */
            {
                char extra[128];
                snprintf(extra, sizeof(extra),
                         "THERMAL_FULL: load=%.1f mem=%dM wr_ms=%llu",
                         state->cpu_load_1min, state->mem_free_kb / 1024,
                         state->sd_wr_ms);
                THERMAL_LOG("%s", extra);
            }
        }
    }

    /* 更新 prev = curr */
    for (i = 0; i < state->irq_count && i < DEMO_THERMAL_IRQ_TRACK_MAX; i++) {
        ((demo_thermal_state *)state)->irq_prev[i] = state->irq_curr[i];
    }
}

/* ── 持续超温保护：停止/恢复模型算法 ──
 * 每次热采样后调用。温度连续超过 stop_temp 达到 stop_duration 秒后，
 * 置 g_adas_config.is_load_detect_model/is_load_lane_model=0 停止 NPU 推理
 * （adas_task.c 每帧检查这两个标志，立即生效）；
 * 温度降到 resume_temp 以下自动恢复。
 * 计时容差 hyst_temp：温度回落不超过该值不清零（防阈值抖动），超过则重新计时。 */
void demo_thermal_npu_protect_update(const demo_thermal_state *state)
{
    int temp, stop, dur, hyst, resume;
    struct timespec now;
    long long elapsed_s;

    if (state == NULL) return;
    if (!g_adas_config.thermal_npu_protect_enable) return;

    stop   = g_adas_config.thermal_npu_stop_temp;
    dur    = g_adas_config.thermal_npu_stop_duration;
    hyst   = g_adas_config.thermal_npu_hyst_temp;
    resume = g_adas_config.thermal_npu_resume_temp;
    if (hyst < 0) hyst = 0;
    if (dur <= 0) dur = 1;
    temp = state->proc_temperature_c;

    /* ① 超温启动计时 */
    if (temp > stop) {
        if (g_npu_protect_state == 0) {
            g_npu_protect_state = 1;
            clock_gettime(CLOCK_MONOTONIC, &g_overheat_start);
            THERMAL_LOG("THERMAL_NPU_PROTECT TIMING temp=%dC>%dC, countdown %ds",
                       temp, stop, dur);
        }
    } else if (g_npu_protect_state == 1) {
        /* 回落超过容差 → 清零重新计时（防 134/133 抖动） */
        if (temp <= stop - hyst) {
            g_npu_protect_state = 0;
            THERMAL_LOG("THERMAL_NPU_PROTECT TIMING reset temp=%dC", temp);
        }
    }

    /* ② 持续超温达时长 → 停止模型算法 */
    if (g_npu_protect_state == 1 && !g_npu_protect_triggered) {
        clock_gettime(CLOCK_MONOTONIC, &now);
        elapsed_s = now.tv_sec - g_overheat_start.tv_sec;
        if (elapsed_s >= (long long)dur) {
            g_npu_protect_triggered = 1;
            g_adas_config.is_load_detect_model = 0;   /* YOLO 停 */
            g_adas_config.is_load_lane_model   = 0;   /* 车道线停 */
            THERMAL_LOG("THERMAL_NPU_PROTECT ON temp=%dC持续%llds>=%ds, NPU算法停止",
                       temp, elapsed_s, dur);
        }
    }

    /* ③ 降温到恢复阈值 → 自动恢复 */
    if (g_npu_protect_triggered && resume > 0 && temp <= resume) {
        g_npu_protect_triggered = 0;
        g_npu_protect_state = 0;
        g_adas_config.is_load_detect_model = 1;
        g_adas_config.is_load_lane_model   = 1;
        THERMAL_LOG("THERMAL_NPU_PROTECT OFF temp=%dC<=%dC, NPU算法恢复", temp, resume);
    }
}

const char *demo_thermal_monitor_status_str(const demo_thermal_state *state)
{
    if (state == NULL) return "NA";
    switch (state->overall_status) {
        case DEMO_THERMAL_STATUS_OK: return "OK";
        case DEMO_THERMAL_STATUS_WARN: return "WARN";
        case DEMO_THERMAL_STATUS_HIGH: return "HIGH";
        case DEMO_THERMAL_STATUS_CRIT: return "CRIT";
        case DEMO_THERMAL_STATUS_COLD_WARN: return "COLD_WARN";
        default: return "UKN";
    }
}

int demo_thermal_is_sensor_cold_fault(const demo_thermal_state *state)
{
    int i;
    if (state == NULL) return 0;
    for (i = 0; i < state->zone_count; i++)
        if (state->zones[i].temp_mc < DEMO_THERMAL_COLD_WARN_MC) return 1;
    return 0;
}

void demo_thermal_monitor_deinit(void)
{
    DEMO_LOG_I("THERMAL_DEINIT thermal monitoring stopped");
}

void demo_thermal_monitor_set_output(int disk_enable, int serial_enable)
{
    g_thermal_disk_enable = disk_enable;
    g_thermal_serial_enable = serial_enable;
    DEMO_LOG_I("THERMAL_OUTPUT disk=%s serial=%s",
               disk_enable ? "ON" : "OFF", serial_enable ? "ON" : "OFF");
}

#pragma GCC diagnostic pop

