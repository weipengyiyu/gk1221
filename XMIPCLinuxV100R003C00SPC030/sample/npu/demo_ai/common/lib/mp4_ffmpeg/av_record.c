// #include <stdio.h>
// #include <unistd.h>
// #include <pthread.h>
// #include <sys/prctl.h>
// #include <sys/statfs.h>
// #include "av_record.h"


// #define RECORD_TIME (3 * 60) //文件切片时间，单位：秒

// //录制状态 0为停止录制 1为正在录制
// static int g_recordState = 0;
// JM_AV_FORMAT_E g_format = AV_FORMAT_MP4; //默认为mp4格式


#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>
#include "av_record.h"


// #include "demo_npu.h"
// #include "common.h"
// #include "sample_comm_vo.h"

// include "xmedia_type.h"


// === 全局配置（可外部修改）===
char g_record_dir[256] =  "./"; //"/mnt/sdcard/record";
int g_segment_duration_sec = 180; // 3 minutes

// === 内部状态 ===
static FILE* g_fp = NULL;
static time_t g_file_start_time = 0;
static unsigned long g_seq_fallback = 0; // 用于 1970 时间 fallback

// 创建带唯一后缀的 .h265 文件路径
static int create_unique_filepath(char* filepath, size_t size) {
    char base_name[256];
    struct tm tm_time;
    time_t now = time(NULL);
    localtime_r(&now, &tm_time);

    // 检查是否是 1970（无效时间）
    if (tm_time.tm_year < 70) {
        snprintf(base_name, sizeof(base_name), "REC_%08lu", g_seq_fallback++);
    } else {
        snprintf(base_name, sizeof(base_name), "%04d%02d%02d_%02d%02d%02d",
                 tm_time.tm_year + 1900,
                 tm_time.tm_mon + 1,
                 tm_time.tm_mday,
                 tm_time.tm_hour,
                 tm_time.tm_min,
                 tm_time.tm_sec);
    }

    // 确保目录存在
    mkdir(g_record_dir, 0755);

    // 尝试生成唯一文件名
    for (int suffix = 0; suffix <= 99; suffix++) {
        if (suffix == 0) {
            snprintf(filepath, size, "%s/%s.h265", g_record_dir, base_name);
        } else {
            snprintf(filepath, size, "%s/%s_%d.h265", g_record_dir, base_name, suffix);
        }

        if (access(filepath, F_OK) != 0) {
            return 0; // 可用
        }
    }
    return -1; // 失败
}

// 打开新文件
static int open_new_file(void) {
    char filepath[1024];
    if (create_unique_filepath(filepath, sizeof(filepath)) != 0) {
        fprintf(stderr, "[RECORDER] Failed to generate unique filename!\n");
        return -1;
    }

    if (g_fp) fclose(g_fp);
    g_fp = fopen(filepath, "wb");
    if (!g_fp) {
        perror("[RECORDER] fopen failed");
        return -1;
    }

    g_file_start_time = time(NULL);
    printf("[RECORDER] Start new file: %s\n", filepath);
    return 0;
}

// ==================== PUBLIC API ====================

int recorder_init(void) {
    printf("---tyz  --- recorder_init \n\n");
    g_fp = NULL;
    g_file_start_time = 0;
    g_seq_fallback = 0;
    mkdir(g_record_dir, 0755); // 确保目录存在
    return 0;
}

int recorder_write_stream(const xmedia_venc_stream* pstStream) {
    if (!pstStream || pstStream->pack_count <= 0) {
        return -1;
    }

    // 检查是否需要切换文件（首次 or 超时）
    time_t now = time(NULL);
    if (!g_fp || (now - g_file_start_time >= g_segment_duration_sec)) {
        if (open_new_file() != 0) {
            return -1;
        }
    }

    // 遍历所有 pack，写入有效数据
    for (int i = 0; i < pstStream->pack_count; i++) {
        unsigned char* p_data = (unsigned char*)pstStream->pack[i].vir_addr + pstStream->pack[i].offset;
        size_t write_len = pstStream->pack[i].len - pstStream->pack[i].offset;

        if (write_len == 0) continue;

        if (fwrite(p_data, 1, write_len, g_fp) != write_len) {
            perror("[RECORDER] fwrite failed in pack");
            return -1;
        }
    }

    // 可选：刷盘（防断电）
    // fflush(g_fp);

    return XMEDIA_SUCCESS; // 或 return 0;
}
int recorder_switch_file(void) {
    return open_new_file();
}

void recorder_close(void) {
    if (g_fp) {
        fclose(g_fp);
        g_fp = NULL;
        printf("[RECORDER] Recording closed.\n");
    }
}
