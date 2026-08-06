#ifndef __RAW_SAVE_H__
#define __RAW_SAVE_H__

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <stdint.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * raw_save - Sensor RAW数据异步保存模块 (双模式)
 *
 * 模式0 (mode=0): 降帧连续保存
 *   采集线程全帧率获取RAW，写入线程按 fps 间隔降帧落盘
 *   永不暂停采集，适合长时间监控记录
 *
 * 模式1 (mode=1): 乒乓批量落盘
 *   先连续缓存 burst_frames 帧到DDR环形缓冲，
 *   然后自动将DDR数据批量写入SD卡，
 *   写完后立即恢复采集，循环。
 *
 * Ctrl 文件接口: /mnt/sd/raw_record.ctrl
 *   mode=0|1        切换保存模式
 *   raw=1|0         启停保存
 *   fps=N           降帧模式: 每秒保存帧数(1/2/3/5/10)
 *   burst_frames=N  乒乓模式: 连续缓存帧数(1~24)
 *   trigger=1       手动触发一次乒乓保存
 *   save_sec=N      (仅降帧模式保留)
 */

#define RAW_QUEUE_MAX_ITEMS_DEFAULT   8    /* 降帧模式环形缓冲容量 */
#define RAW_RING_FRAMES_MAX          120   /* 乒乓模式最大缓冲帧数(4秒@30fps) */
#define RAW_PINGPONG_MAX_FRAMES_MMZ  24    /* 乒乓模式MMZ安全缓存帧数(~300MB@12.4MB/帧) */

/* 批量文件头 (每个帧在批量文件中的条目头) */
typedef struct {
    uint64_t frame_id;           /* 帧序号 */
    uint64_t pts;                /* 帧PTS (与YUV对齐) */
    uint32_t frame_bytes;        /* 帧数据大小 */
    uint8_t  reserved[4];
} raw_frame_entry_t;              /* 16 bytes */

/* 批量文件段头 */
typedef struct {
    char     magic[8];            /* "RAW_SEG\0" */
    uint32_t version;             /* 格式版本号 */
    uint32_t frame_count;         /* 本段帧数 */
    uint32_t width;               /* 图像宽度 */
    uint32_t height;              /* 图像高度 */
    uint32_t bayer_fmt;           /* Bayer格式 */
    uint32_t bit_depth;           /* 位深 */
    uint64_t segment_bytes;       /* 段总大小 */
    uint64_t first_pts;           /* 首帧PTS */
    uint64_t last_pts;            /* 末帧PTS */
    uint8_t  reserved[48];        /* 填充到96字节 */
} raw_segment_header_t;

/* 统计信息 */
typedef struct {
    uint64_t captured_frames;     /* 采集总帧数 */
    uint64_t saved_frames;        /* 已保存帧数 */
    uint64_t skipped_frames;      /* 跳过的帧数 */
    uint64_t dropped_frames;      /* 丢弃的帧数(缓冲满) */
    uint32_t ring_frames;         /* 当前环形缓冲中帧数 */
    uint32_t ring_bytes_mb;       /* 当前环形缓冲中数据量(MB) */
    int      mode;                /* 当前模式 */
    int      enable;              /* 是否启用 */
    int      fps;                 /* 降帧模式fps */
    int      burst_frames;        /* 乒乓模式缓存帧数 */
    uint32_t save_sec;            /* 降帧模式落盘秒数(保留兼容) */
} raw_save_stats_t;

/* === API === */

/* 初始化RAW保存模块
 * vi_pipe:   VI pipe号（通常为0）
 * save_dir:  保存目录路径
 * enable:    1=启用
 * 返回0成功 */
int raw_save_init(int vi_pipe, const char *save_dir, int enable);

/* 运行时控制 */
void raw_save_set_enable(int enable);
int  raw_save_get_enable(void);
void raw_save_set_mode(int mode);          /* 0=降帧 1=乒乓 */
int  raw_save_get_mode(void);
void raw_save_set_fps(int fps);            /* 降帧模式: 每秒帧数 */
void raw_save_set_burst_frames(int frames);/* 乒乓模式: 缓存帧数 */
void raw_save_set_save_sec(int sec);       /* 降帧落盘秒数(保留兼容) */
void raw_save_trigger(void);               /* 手动触发乒乓保存 */

/* 获取统计信息 */
void raw_save_get_stats(raw_save_stats_t *stats);
uint64_t raw_save_get_frame_count(void);

/* 轮询 ctrl 文件 (应定期调用, 与VPSS YUV ctrl同频) */
void raw_save_poll_control(void);

/* 反初始化 */
void raw_save_uninit(void);

#ifdef __cplusplus
}
#endif

#endif /* __RAW_SAVE_H__ */