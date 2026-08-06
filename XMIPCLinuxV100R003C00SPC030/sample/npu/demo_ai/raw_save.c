#include "raw_save.h"
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/types.h>
#include <unistd.h>
#include <errno.h>

/* SDK头文件 - VI pipe获取原始RAW帧 */
#include "xmedia_vi.h"
#include "xmedia_isp.h"
#include "xmedia_mmz.h"
#include "sample_comm.h"

/* ==================== 内部配置 ==================== */

/* 单帧保存旧格式头 (兼容已有解析工具) */
typedef struct {
    char     magic[8];            /* "RAW_SAVE\0" */
    uint64_t frame_id;
    uint64_t timestamp_ns;        /* 采集时间戳 */
    uint32_t width;               /* RAW图像宽度 */
    uint32_t height;              /* RAW图像高度 */
    uint32_t size;                /* RAW数据大小(bytes) */
    uint32_t bayer_fmt;           /* Bayer格式 (0=RGGB, 1=GRBG, ...) */
    uint32_t bit_depth;           /* 位深 (8/10/12/14/16) */
    uint8_t  reserved[64];
} raw_single_file_header_t;

/* 乒乓模式单帧最大缓存数 */
#define RAW_PINGPONG_MAX_FRAMES      60

/* 磁盘保留空间 (1GB) */
#define RAW_RESERVED_BYTES           (1ULL * 1024ULL * 1024ULL * 1024ULL)

/* 乒乓模式状态 */
enum {
    RAW_STATE_IDLE      = 0,   /* 空闲/未使能 */
    RAW_STATE_CAPTURE   = 1,   /* 采集中 (乒乓模式缓冲阶段) */
    RAW_STATE_WRITE     = 2,   /* 落盘中 (乒乓模式写入阶段) */
};

/* 默认参数 */
#define RAW_DEFAULT_MODE          0    /* 默认降帧模式 */
#define RAW_DEFAULT_FPS           5    /* 默认5fps */
#define RAW_DEFAULT_BURST_FRAMES  24   /* 默认缓存24帧 (~300MB@12.4MB/帧) */
#define RAW_DEFAULT_SAVE_SEC      4    /* 默认落盘4秒(降帧用) */

/* ==================== 数据结构 ==================== */

typedef struct {
    uint8_t         *data;          /* RAW数据拷贝 (虚拟地址) */
    uint64_t         phy_addr;      /* MMZ物理地址 */
    uint32_t         size;          /* 数据大小 */
    uint64_t         frame_id;      /* 帧编号 */
    uint64_t         pts;           /* 帧PTS (与YUV对齐) */
    uint32_t         width;         /* 图像宽 */
    uint32_t         height;        /* 图像高 */
    uint32_t         bayer_fmt;     /* Bayer格式 */
    uint32_t         bit_depth;     /* 位深 */
} raw_queue_item_t;

static struct {
    /* 环形缓冲区 */
    raw_queue_item_t ring[RAW_PINGPONG_MAX_FRAMES];
    volatile int     head;           /* 采集线程写入位置 */
    volatile int     tail;           /* 写入线程读取位置 */
    int              ring_capacity;  /* 当前缓冲区容量 */

    /* VI pipe */
    int              vi_pipe;

    /* 保存目录 */
    char             save_dir[256];

    /* 运行控制 */
    volatile int     enable;         /* 总开关 */
    volatile int     mode;           /* 0=降帧 1=乒乓 */
    volatile int     state;          /* 乒乓模式状态机 */

    /* 降帧模式参数 */
    int              fps;            /* 每秒保存帧数 */
    struct timespec  last_save_ts;   /* 上次保存时间（限速用） */

    /* 乒乓模式参数 */
    int              burst_frames;   /* 缓存帧数 */
    int              save_sec;       /* 落盘秒数(保留兼容) */
    volatile int     trigger;        /* 手动触发标志 */

    /* 乒乓模式计数器 */
    int              burst_count;    /* 当前已缓存帧数 */
    int              burst_target;   /* 目标缓存帧数 */

    /* 统计 */
    uint64_t         frame_counter;  /* 采集帧计数 */
    uint64_t         saved_count;    /* 已保存帧数 */
    uint64_t         skip_count;     /* 因限速跳过的帧数 */
    uint64_t         drop_count;     /* 因缓冲满丢弃的帧数 */

    /* 采集线程 */
    pthread_t        capture_thread;
    volatile int     capture_running;

    /* 写入线程 + 同步 */
    pthread_t        write_thread;
    pthread_mutex_t  mutex;
    pthread_cond_t   cond;
    volatile int     write_running;

    /* RAW格式信息 (从ISP配置获取) */
    uint32_t         bayer_fmt;
    uint32_t         bit_depth;
    uint32_t         frame_width;
    uint32_t         frame_height;
    uint32_t         frame_stride;
    uint32_t         frame_size;     /* stride_y * height */
} g_raw = {
    .head = 0, .tail = 0, .ring_capacity = RAW_QUEUE_MAX_ITEMS_DEFAULT,
    .vi_pipe = -1,
    .enable = 0, .mode = RAW_DEFAULT_MODE, .state = RAW_STATE_IDLE,
    .fps = RAW_DEFAULT_FPS,
    .burst_frames = RAW_DEFAULT_BURST_FRAMES, .save_sec = RAW_DEFAULT_SAVE_SEC,
    .trigger = 0, .burst_count = 0, .burst_target = RAW_DEFAULT_BURST_FRAMES,
    .frame_counter = 0, .saved_count = 0, .skip_count = 0, .drop_count = 0,
    .capture_running = 0, .write_running = 0,
    .bayer_fmt = 0, .bit_depth = 12,
    .frame_width = 0, .frame_height = 0, .frame_stride = 0, .frame_size = 0,
    .mutex = PTHREAD_MUTEX_INITIALIZER,
    .cond  = PTHREAD_COND_INITIALIZER,
};

/* ==================== 环形缓冲区操作 ==================== */

static inline int ring_next(int pos)  { return (pos + 1) % g_raw.ring_capacity; }
static inline int ring_full(void)    { return ring_next(g_raw.head) == g_raw.tail; }
static inline int ring_empty(void)   { return g_raw.head == g_raw.tail; }
static inline int ring_count(void)
{
    int c = g_raw.head - g_raw.tail;
    if (c < 0) c += g_raw.ring_capacity;
    return c;
}

/* 释放缓冲区中一个条目的数据 (MMZ释放) */
static void ring_free_item(int idx)
{
    if (g_raw.ring[idx].data) {
        xmedia_mmz_unmap(g_raw.ring[idx].data);
        g_raw.ring[idx].data = NULL;
    }
    if (g_raw.ring[idx].phy_addr) {
        xmedia_mmz_free(g_raw.ring[idx].phy_addr);
        g_raw.ring[idx].phy_addr = 0;
    }
    g_raw.ring[idx].size = 0;
}

/* 清空整个环形缓冲区 */
static void ring_clear(void)
{
    while (!ring_empty()) {
        ring_free_item(g_raw.tail);
        g_raw.tail = ring_next(g_raw.tail);
    }
}

/* ==================== 磁盘空间检查 ==================== */

static uint64_t raw_disk_free_bytes(void)
{
    struct statvfs fs;
    if (statvfs(g_raw.save_dir, &fs) != 0) {
        return 0;
    }
    return (uint64_t)fs.f_bavail * (uint64_t)fs.f_frsize;
}

/* ==================== 批量文件写入 ==================== */

/*
 * 将环形缓冲区中所有帧写入一个批量文件
 * 文件: <save_dir>/raw_<timestamp>_<w>x<h>_<bit>bit_<seg>.seg
 */
static int raw_write_batch(uint64_t first_pts, uint64_t last_pts, int seg_idx)
{
    raw_queue_item_t items[RAW_PINGPONG_MAX_FRAMES];
    int item_count = 0;
    struct tm time_info;
    char time_str[32];
    time_t now;
    int i;

    /* 锁内取出所有数据 */
    pthread_mutex_lock(&g_raw.mutex);
    while (!ring_empty()) {
        int idx = g_raw.tail;
        items[item_count] = g_raw.ring[idx];
        g_raw.ring[idx].data = NULL;
        g_raw.tail = ring_next(g_raw.tail);
        item_count++;
    }
    pthread_mutex_unlock(&g_raw.mutex);

    if (item_count == 0) return 0;

    /* 基准时间戳 */
    now = time(NULL);
    localtime_r(&now, &time_info);
    strftime(time_str, sizeof(time_str), "%Y%m%d_%H%M%S", &time_info);

    /*
     * 乒乓模式: 逐帧保存为独立文件 (与降帧模式drop_文件格式一致)
     * 文件: pingpong_<timestamp>_<w>x<h>_<bit>bit_<frame_id>.bin
     */
    for (i = 0; i < item_count; i++) {
        char filepath[384];
        snprintf(filepath, sizeof(filepath),
                 "%s/pingpong_%s_%ux%u_%ubit_%020llu.bin",
                 g_raw.save_dir, time_str,
                 items[i].width, items[i].height, items[i].bit_depth,
                 (unsigned long long)items[i].frame_id);

        /* 磁盘空间检查 */
        uint64_t free_bytes = raw_disk_free_bytes();
        if (free_bytes <= RAW_RESERVED_BYTES + items[i].size) {
            printf("[raw_save] WARN: disk full, stop saving\n");
            __atomic_store_n(&g_raw.enable, 0, __ATOMIC_RELEASE);
            if (items[i].data) xmedia_mmz_unmap(items[i].data);
            if (items[i].phy_addr) xmedia_mmz_free(items[i].phy_addr);
            continue;
        }

        FILE *fp = fopen(filepath, "wb");
        if (!fp) {
            printf("[raw_save] ERROR: open %s failed: %d\n", filepath, errno);
            if (items[i].data) xmedia_mmz_unmap(items[i].data);
            if (items[i].phy_addr) xmedia_mmz_free(items[i].phy_addr);
            continue;
        }

        /* 写入单帧头 + 数据 (与drop_格式完全一致) */
        raw_single_file_header_t hdr;
        memset(&hdr, 0, sizeof(hdr));
        memcpy(hdr.magic, "RAW_SAVE", 8);
        hdr.frame_id     = items[i].frame_id;
        hdr.timestamp_ns = items[i].pts;
        hdr.width        = items[i].width;
        hdr.height       = items[i].height;
        hdr.size         = items[i].size;
        hdr.bayer_fmt    = items[i].bayer_fmt;
        hdr.bit_depth    = items[i].bit_depth;
        fwrite(&hdr, sizeof(hdr), 1, fp);
        fwrite(items[i].data, 1, items[i].size, fp);
        fclose(fp);

        __sync_fetch_and_add(&g_raw.saved_count, 1);

        if (items[i].data) xmedia_mmz_unmap(items[i].data);
        if (items[i].phy_addr) xmedia_mmz_free(items[i].phy_addr);
    }

    printf("[raw_save] pingpong: wrote %d frames\n", item_count);
    return item_count;
}

/* ==================== 写入线程 ==================== */

static void* raw_write_thread(void *arg)
{
    (void)arg;
    int seg_idx = 0;
    uint64_t first_pts = 0, last_pts = 0;
    int has_pending = 0;

    printf("[raw_save] writer thread started\n");

    while (g_raw.write_running) {
        int mode = __atomic_load_n(&g_raw.mode, __ATOMIC_ACQUIRE);
        int enable = __atomic_load_n(&g_raw.enable, __ATOMIC_ACQUIRE);
        int state = __atomic_load_n(&g_raw.state, __ATOMIC_ACQUIRE);

        if (mode == 0) {
            /* ========= 模式0: 降帧连续保存 ========= */
            pthread_mutex_lock(&g_raw.mutex);
            while (ring_empty() && g_raw.write_running &&
                   __atomic_load_n(&g_raw.mode, __ATOMIC_ACQUIRE) == 0) {
                struct timespec ts;
                clock_gettime(CLOCK_REALTIME, &ts);
                ts.tv_sec += 1;
                pthread_cond_timedwait(&g_raw.cond, &g_raw.mutex, &ts);
            }
            if (!g_raw.write_running) {
                pthread_mutex_unlock(&g_raw.mutex);
                break;
            }
            if (ring_empty()) {
                pthread_mutex_unlock(&g_raw.mutex);
                continue;
            }

            /* 取出一帧 */
            raw_queue_item_t item;
            int idx = g_raw.tail;
            memcpy(&item, &g_raw.ring[idx], sizeof(item));
            g_raw.ring[idx].data = NULL;
            g_raw.tail = ring_next(g_raw.tail);
            pthread_mutex_unlock(&g_raw.mutex);

            /* 写文件 */
            if (item.data && item.size > 0 && enable) {
                char filepath[384];
                char time_str[32];
                struct tm time_info;
                time_t now = time(NULL);
                localtime_r(&now, &time_info);
                strftime(time_str, sizeof(time_str), "%Y%m%d_%H%M%S", &time_info);
                snprintf(filepath, sizeof(filepath), "%s/drop_%s_%ux%u_%ubit_%020llu.bin",
                         g_raw.save_dir, time_str,
                         item.width, item.height, item.bit_depth,
                         (unsigned long long)item.frame_id);

                /* 磁盘空间检查 */
                uint64_t free_bytes = raw_disk_free_bytes();
                if (free_bytes <= RAW_RESERVED_BYTES + item.size) {
                    printf("[raw_save] WARN: disk full, stop saving\n");
                    __atomic_store_n(&g_raw.enable, 0, __ATOMIC_RELEASE);
                    if (item.data) xmedia_mmz_unmap(item.data);
                    if (item.phy_addr) xmedia_mmz_free(item.phy_addr);
                    continue;
                }

                FILE *fp = fopen(filepath, "wb");
                if (fp) {
                    /* 写旧格式单帧头 + 数据 (兼容已有工具) */
                    raw_single_file_header_t hdr;
                    memset(&hdr, 0, sizeof(hdr));
                    memcpy(hdr.magic, "RAW_SAVE", 8);
                    hdr.frame_id     = item.frame_id;
                    hdr.timestamp_ns = item.pts;
                    hdr.width        = item.width;
                    hdr.height       = item.height;
                    hdr.size         = item.size;
                    hdr.bayer_fmt    = item.bayer_fmt;
                    hdr.bit_depth    = item.bit_depth;
                    fwrite(&hdr, sizeof(hdr), 1, fp);
                    fwrite(item.data, 1, item.size, fp);
                    fclose(fp);
                    __sync_fetch_and_add(&g_raw.saved_count, 1);
                }
                /* MMZ释放 */
                if (item.data) xmedia_mmz_unmap(item.data);
                if (item.phy_addr) xmedia_mmz_free(item.phy_addr);
            } else {
                if (item.data) xmedia_mmz_unmap(item.data);
                if (item.phy_addr) xmedia_mmz_free(item.phy_addr);
            }

        } else {
            /* ========= 模式1: 乒乓批量落盘 =========
             * 流程: 采集burst_frames帧 → state=WRITE
             *       → 写线程write_batch → 立即切回CAPTURE → 循环
             */
            if (state == RAW_STATE_CAPTURE) {
                /* ---- 缓冲阶段: 等待采集线程缓存满 ---- */
                pthread_mutex_lock(&g_raw.mutex);
                while (g_raw.write_running &&
                       __atomic_load_n(&g_raw.mode, __ATOMIC_ACQUIRE) == 1 &&
                       __atomic_load_n(&g_raw.state, __ATOMIC_ACQUIRE) == RAW_STATE_CAPTURE &&
                       !__atomic_load_n(&g_raw.trigger, __ATOMIC_ACQUIRE)) {
                    pthread_cond_wait(&g_raw.cond, &g_raw.mutex);
                }

                if (__atomic_load_n(&g_raw.trigger, __ATOMIC_ACQUIRE)) {
                    __atomic_store_n(&g_raw.trigger, 0, __ATOMIC_RELEASE);
                }

                if (g_raw.write_running &&
                    __atomic_load_n(&g_raw.state, __ATOMIC_ACQUIRE) == RAW_STATE_WRITE) {
                    if (ring_count() > 0) {
                        int first_idx = g_raw.tail;
                        int last_idx = (g_raw.head - 1 + g_raw.ring_capacity) % g_raw.ring_capacity;
                        first_pts = g_raw.ring[first_idx].pts;
                        last_pts = g_raw.ring[last_idx].pts;
                    }
                    g_raw.burst_count = 0;
                    has_pending = 1;
                    printf("[raw_save] pingpong: capture done, %d frames to write\n", ring_count());
                }
                pthread_mutex_unlock(&g_raw.mutex);

            } else if (state == RAW_STATE_WRITE) {
                /* ---- 写入阶段: 落盘后立即切回采集 ---- */
                if (has_pending) {
                    int n = raw_write_batch(first_pts, last_pts, seg_idx++);
                    if (n > 0) {
                        printf("[raw_save] pingpong: wrote %d frames, seg=%d\n", n, seg_idx-1);
                    }
                    has_pending = 0;
                }

                /* 立即切回采集 */
                pthread_mutex_lock(&g_raw.mutex);
                __atomic_store_n(&g_raw.state, RAW_STATE_CAPTURE, __ATOMIC_RELEASE);
                g_raw.burst_count = 0;
                g_raw.burst_target = g_raw.ring_capacity;
                ring_clear();
                pthread_cond_signal(&g_raw.cond);
                pthread_mutex_unlock(&g_raw.mutex);
                printf("[raw_save] pingpong: write done, switch back to capture\n");

            } else {
                usleep(50000);
            }
        }
    }

    printf("[raw_save] writer thread exit\n");
    return NULL;
}

/* ==================== 采集线程 ==================== */

static void* raw_capture_thread(void *arg)
{
    (void)arg;
    int ret;
    xmedia_video_frame_info frame_info;
    xmedia_isp_config isp_cfg;

    ret = xmedia_isp_get_config(g_raw.vi_pipe, &isp_cfg);
    if (ret == XMEDIA_SUCCESS) {
        g_raw.bayer_fmt = (uint32_t)isp_cfg.bayer_fmt;
    }

    xmedia_vi_frame_dump_attr dump_attr;
    memset(&dump_attr, 0, sizeof(dump_attr));
    dump_attr.enable = XMEDIA_TRUE;
    dump_attr.depth = 4;
    ret = xmedia_vi_set_pipe_frame_dump_attr(g_raw.vi_pipe, &dump_attr);
    if (ret != XMEDIA_SUCCESS) {
        printf("[raw_save] WARN: set VI pipe dump attr failed, ret=%d\n", ret);
    }

    printf("[raw_save] capture thread started, pipe=%d\n", g_raw.vi_pipe);

    while (g_raw.capture_running) {
        memset(&frame_info, 0, sizeof(frame_info));
        ret = xmedia_vi_acquire_pipe_frame(g_raw.vi_pipe, &frame_info, 500);
        if (ret != XMEDIA_SUCCESS) {
            usleep(1000);
            continue;
        }

        if (frame_info.frame.pixel_fmt != XMEDIA_VIDEO_PIXEL_FMT_RAW) {
            xmedia_vi_release_pipe_frame(g_raw.vi_pipe, &frame_info);
            continue;
        }

        uint32_t w = frame_info.frame.width;
        uint32_t h = frame_info.frame.height;
        uint32_t stride_y = frame_info.frame.stride.y_stride;
        uint32_t raw_size = stride_y * h;
        uint64_t pts = frame_info.frame.pts;

        if (g_raw.frame_width == 0) {
            g_raw.frame_width = w;
            g_raw.frame_height = h;
            g_raw.frame_stride = stride_y;
            g_raw.frame_size = raw_size;
            g_raw.bit_depth = 12;
        }

        uint64_t frame_id = __sync_fetch_and_add(&g_raw.frame_counter, 1);

        int mode = __atomic_load_n(&g_raw.mode, __ATOMIC_ACQUIRE);
        int state = __atomic_load_n(&g_raw.state, __ATOMIC_ACQUIRE);
        int enable = __atomic_load_n(&g_raw.enable, __ATOMIC_ACQUIRE);

        if (mode == 1 && state != RAW_STATE_CAPTURE) {
            xmedia_vi_release_pipe_frame(g_raw.vi_pipe, &frame_info);
            continue;
        }

        if (!enable) {
            xmedia_vi_release_pipe_frame(g_raw.vi_pipe, &frame_info);
            continue;
        }

        /* 降帧模式: 帧率限制 */
        if (mode == 0 && g_raw.fps > 0) {
            struct timespec now;
            clock_gettime(CLOCK_REALTIME, &now);
            if (g_raw.last_save_ts.tv_sec > 0) {
                long elapsed_ms = (now.tv_sec - g_raw.last_save_ts.tv_sec) * 1000
                                + (now.tv_nsec - g_raw.last_save_ts.tv_nsec) / 1000000;
                if (elapsed_ms < (1000 / g_raw.fps)) {
                    __sync_fetch_and_add(&g_raw.skip_count, 1);
                    xmedia_vi_release_pipe_frame(g_raw.vi_pipe, &frame_info);
                    continue;
                }
            }
            g_raw.last_save_ts = now;
        }

        /* 乒乓模式: 缓存计数 */
        if (mode == 1) {
            if (g_raw.burst_count >= g_raw.burst_target) {
                __sync_fetch_and_add(&g_raw.drop_count, 1);
                xmedia_vi_release_pipe_frame(g_raw.vi_pipe, &frame_info);
                continue;
            }
        }

        /* 映射 + 拷贝 (MMZ分配) */
        void *virt_addr = NULL;
        if (frame_info.frame.addr.y_phy_addr != 0) {
            virt_addr = xmedia_mmz_map(frame_info.frame.addr.y_phy_addr,
                                        raw_size, XMEDIA_FALSE);
        } else if (frame_info.frame.addr.y_head_phy_addr != 0) {
            virt_addr = xmedia_mmz_map(frame_info.frame.addr.y_head_phy_addr,
                                        raw_size, XMEDIA_FALSE);
        }

        if (virt_addr) {
            uint64_t mmz_phy = xmedia_mmz_alloc(NULL, "raw_frame", raw_size);
            uint8_t *raw_mmz = NULL;
            if (mmz_phy) {
                raw_mmz = (uint8_t *)xmedia_mmz_map(mmz_phy, raw_size, XMEDIA_FALSE);
            }
            if (raw_mmz) {
                memcpy(raw_mmz, virt_addr, raw_size);
                xmedia_mmz_unmap(virt_addr);
                xmedia_vi_release_pipe_frame(g_raw.vi_pipe, &frame_info);

                pthread_mutex_lock(&g_raw.mutex);
                if (ring_full()) {
                    ring_free_item(g_raw.tail);
                    g_raw.tail = ring_next(g_raw.tail);
                    __sync_fetch_and_add(&g_raw.drop_count, 1);
                }

                int idx = g_raw.head;
                g_raw.ring[idx].data         = raw_mmz;
                g_raw.ring[idx].phy_addr     = mmz_phy;
                g_raw.ring[idx].size         = raw_size;
                g_raw.ring[idx].frame_id     = frame_id;
                g_raw.ring[idx].pts          = pts;
                g_raw.ring[idx].width        = w;
                g_raw.ring[idx].height       = h;
                g_raw.ring[idx].bayer_fmt    = g_raw.bayer_fmt;
                g_raw.ring[idx].bit_depth    = g_raw.bit_depth;

                g_raw.head = ring_next(g_raw.head);

                if (mode == 1) {
                    g_raw.burst_count++;
                }

                /* 乒乓模式: 缓存满后触发写入 */
                if (mode == 1 && g_raw.burst_count >= g_raw.burst_target) {
                    __atomic_store_n(&g_raw.state, RAW_STATE_WRITE, __ATOMIC_RELEASE);
                }

                pthread_cond_signal(&g_raw.cond);
                pthread_mutex_unlock(&g_raw.mutex);

            } else {
                if (mmz_phy) xmedia_mmz_free(mmz_phy);
                xmedia_mmz_unmap(virt_addr);
                xmedia_vi_release_pipe_frame(g_raw.vi_pipe, &frame_info);
            }
        } else {
            xmedia_vi_release_pipe_frame(g_raw.vi_pipe, &frame_info);
        }
    }

    printf("[raw_save] capture thread exit\n");
    return NULL;
}

/* ==================== ctrl文件解析 ==================== */

#define RAW_CTRL_PATH   "/mnt/sd/raw_record.ctrl"
#define RAW_STATUS_PATH "/mnt/sd/raw_record.status"

void raw_save_poll_control(void)
{
    FILE *fp;
    char line[64];
    int changed = 0;

    fp = fopen(RAW_CTRL_PATH, "r");
    if (!fp) return;

    while (fgets(line, sizeof(line), fp)) {
        if (strncmp(line, "raw=1", 5) == 0) {
            raw_save_set_enable(1);
            changed = 1;
        } else if (strncmp(line, "raw=0", 5) == 0) {
            raw_save_set_enable(0);
            changed = 1;
        } else if (strncmp(line, "mode=0", 6) == 0) {
            raw_save_set_mode(0);
            changed = 1;
        } else if (strncmp(line, "mode=1", 6) == 0) {
            raw_save_set_mode(1);
            changed = 1;
        } else if (strncmp(line, "fps=", 4) == 0) {
            int v = atoi(line + 4);
            if (v >= 1 && v <= 30) {
                raw_save_set_fps(v);
                changed = 1;
            }
        } else if (strncmp(line, "burst_frames=", 13) == 0) {
            int v = atoi(line + 13);
            if (v >= 1 && v <= RAW_PINGPONG_MAX_FRAMES_MMZ) {
                raw_save_set_burst_frames(v);
                changed = 1;
            }
        } else if (strncmp(line, "trigger=1", 9) == 0) {
            raw_save_trigger();
            changed = 1;
        }
    }
    fclose(fp);
    unlink(RAW_CTRL_PATH);

    if (changed) {
        FILE *sfp = fopen(RAW_STATUS_PATH, "w");
        if (sfp) {
            raw_save_stats_t stats;
            raw_save_get_stats(&stats);
            fprintf(sfp, "enable=%d mode=%d fps=%d\n",
                    stats.enable, stats.mode, stats.fps);
            fprintf(sfp, "burst_frames=%d save_sec=%u\n",
                    stats.burst_frames, stats.save_sec);
            fprintf(sfp, "captured=%lu saved=%lu skipped=%lu dropped=%lu\n",
                    (unsigned long)stats.captured_frames,
                    (unsigned long)stats.saved_frames,
                    (unsigned long)stats.skipped_frames,
                    (unsigned long)stats.dropped_frames);
            fprintf(sfp, "ring_frames=%u ring_bytes=%uMB\n",
                    stats.ring_frames, stats.ring_bytes_mb);
            fprintf(sfp, "free_bytes=%llu\n",
                    (unsigned long long)raw_disk_free_bytes());
            fclose(sfp);
        }
    }
}

/* ==================== 公共API ==================== */

int raw_save_init(int vi_pipe, const char *save_dir, int enable)
{
    if (!save_dir || vi_pipe < 0) return -1;

    struct stat st;
    if (stat(save_dir, &st) != 0) {
        mkdir(save_dir, 0755);
    }

    g_raw.vi_pipe = vi_pipe;
    strncpy(g_raw.save_dir, save_dir, sizeof(g_raw.save_dir) - 1);
    g_raw.save_dir[sizeof(g_raw.save_dir) - 1] = '\0';

    g_raw.enable        = enable;
    g_raw.mode          = RAW_DEFAULT_MODE;
    g_raw.state         = enable ? RAW_STATE_CAPTURE : RAW_STATE_IDLE;
    g_raw.fps           = RAW_DEFAULT_FPS;
    g_raw.burst_frames  = RAW_DEFAULT_BURST_FRAMES;
    g_raw.save_sec      = RAW_DEFAULT_SAVE_SEC;
    g_raw.trigger       = 0;
    g_raw.burst_count   = 0;
    g_raw.burst_target  = RAW_DEFAULT_BURST_FRAMES;
    g_raw.ring_capacity = RAW_QUEUE_MAX_ITEMS_DEFAULT;

    g_raw.frame_counter = 0;
    g_raw.saved_count   = 0;
    g_raw.skip_count    = 0;
    g_raw.drop_count    = 0;
    g_raw.head          = 0;
    g_raw.tail          = 0;
    memset(&g_raw.last_save_ts, 0, sizeof(g_raw.last_save_ts));
    memset(&g_raw.ring, 0, sizeof(g_raw.ring));

    g_raw.write_running = 1;
    if (pthread_create(&g_raw.write_thread, NULL, raw_write_thread, NULL) != 0) {
        g_raw.write_running = 0;
        return -1;
    }
    pthread_setname_np(g_raw.write_thread, "raw_write");

    g_raw.capture_running = 1;
    if (pthread_create(&g_raw.capture_thread, NULL, raw_capture_thread, NULL) != 0) {
        g_raw.capture_running = 0;
        g_raw.write_running = 0;
        pthread_join(g_raw.write_thread, NULL);
        return -1;
    }
    pthread_setname_np(g_raw.capture_thread, "raw_capture");

    printf("[raw_save] initialized: mode=%d fps=%d enable=%d dir=%s\n",
           g_raw.mode, g_raw.fps, enable, save_dir);
    return 0;
}

void raw_save_set_enable(int enable)
{
    int old = __atomic_exchange_n(&g_raw.enable, enable, __ATOMIC_ACQ_REL);
    if (enable && !old) {
        __atomic_store_n(&g_raw.state, RAW_STATE_CAPTURE, __ATOMIC_RELEASE);
        g_raw.burst_count = 0;
        pthread_mutex_lock(&g_raw.mutex);
        pthread_cond_signal(&g_raw.cond);
        pthread_mutex_unlock(&g_raw.mutex);
    } else if (!enable && old) {
        __atomic_store_n(&g_raw.state, RAW_STATE_IDLE, __ATOMIC_RELEASE);
        pthread_mutex_lock(&g_raw.mutex);
        ring_clear();
        pthread_mutex_unlock(&g_raw.mutex);
    }
    printf("[raw_save] %s\n", enable ? "enabled" : "disabled");
}

int raw_save_get_enable(void)
{
    return __atomic_load_n(&g_raw.enable, __ATOMIC_ACQUIRE);
}

void raw_save_set_mode(int mode)
{
    if (mode != 0 && mode != 1) return;
    (void)__atomic_exchange_n(&g_raw.mode, mode, __ATOMIC_ACQ_REL);

    int cap = RAW_QUEUE_MAX_ITEMS_DEFAULT;
    if (mode == 1) {
        cap = g_raw.burst_frames;
        if (cap > RAW_PINGPONG_MAX_FRAMES_MMZ)
            cap = RAW_PINGPONG_MAX_FRAMES_MMZ;
    }

    pthread_mutex_lock(&g_raw.mutex);
    g_raw.ring_capacity = cap;
    ring_clear();
    g_raw.burst_count = 0;
    g_raw.burst_target = g_raw.burst_frames;
    if (g_raw.burst_target > cap)
        g_raw.burst_target = cap;
    __atomic_store_n(&g_raw.state, RAW_STATE_CAPTURE, __ATOMIC_RELEASE);
    pthread_cond_signal(&g_raw.cond);  /* 唤醒写线程检查模式变化 */
    pthread_mutex_unlock(&g_raw.mutex);
    printf("[raw_save] mode=%s fps=%d burst_frames=%d ring=%d\n",
           mode ? "pingpong" : "dropframe",
           g_raw.fps, g_raw.burst_frames, cap);
}

int raw_save_get_mode(void)
{
    return __atomic_load_n(&g_raw.mode, __ATOMIC_ACQUIRE);
}

void raw_save_set_fps(int fps)
{
    if (fps < 1) fps = 1;
    if (fps > 30) fps = 30;
    g_raw.fps = fps;
    printf("[raw_save] fps=%d\n", fps);
}

void raw_save_set_burst_frames(int frames)
{
    if (frames < 1) frames = 1;
    if (frames > RAW_PINGPONG_MAX_FRAMES_MMZ) frames = RAW_PINGPONG_MAX_FRAMES_MMZ;
    g_raw.burst_frames = frames;
    g_raw.burst_target = frames;

    /* 如果当前是乒乓模式，立即调整ring容量 */
    if (__atomic_load_n(&g_raw.mode, __ATOMIC_ACQUIRE) == 1) {
        int cap = frames;
        if (cap > RAW_PINGPONG_MAX_FRAMES_MMZ) cap = RAW_PINGPONG_MAX_FRAMES_MMZ;
        pthread_mutex_lock(&g_raw.mutex);
        g_raw.ring_capacity = cap;
        if (g_raw.burst_target > cap) g_raw.burst_target = cap;
        pthread_mutex_unlock(&g_raw.mutex);
    }
    printf("[raw_save] burst_frames=%d\n", frames);
}

void raw_save_set_save_sec(int sec)
{
    if (sec < 1) sec = 1;
    if (sec > 30) sec = 30;
    g_raw.save_sec = sec;
    printf("[raw_save] save_sec=%d\n", sec);
}

void raw_save_trigger(void)
{
    if (__atomic_load_n(&g_raw.mode, __ATOMIC_ACQUIRE) != 1) {
        printf("[raw_save] trigger only works in pingpong mode\n");
        return;
    }
    __atomic_store_n(&g_raw.trigger, 1, __ATOMIC_RELEASE);
    pthread_mutex_lock(&g_raw.mutex);
    pthread_cond_signal(&g_raw.cond);
    pthread_mutex_unlock(&g_raw.mutex);
    printf("[raw_save] trigger=1\n");
}

void raw_save_get_stats(raw_save_stats_t *stats)
{
    if (!stats) return;
    memset(stats, 0, sizeof(*stats));

    int cap;
    pthread_mutex_lock(&g_raw.mutex);
    cap = ring_count();
    pthread_mutex_unlock(&g_raw.mutex);

    stats->captured_frames = g_raw.frame_counter;
    stats->saved_frames    = g_raw.saved_count;
    stats->skipped_frames  = g_raw.skip_count;
    stats->dropped_frames  = g_raw.drop_count;
    stats->ring_frames     = cap;
    stats->ring_bytes_mb   = (cap * g_raw.frame_size) / (1024 * 1024);
    stats->mode            = __atomic_load_n(&g_raw.mode, __ATOMIC_ACQUIRE);
    stats->enable          = __atomic_load_n(&g_raw.enable, __ATOMIC_ACQUIRE);
    stats->fps             = g_raw.fps;
    stats->burst_frames    = g_raw.burst_frames;
    stats->save_sec        = g_raw.save_sec;
}

uint64_t raw_save_get_frame_count(void)
{
    return __sync_fetch_and_add(&g_raw.saved_count, 0);
}

void raw_save_uninit(void)
{
    if (!g_raw.capture_running && !g_raw.write_running) return;

    printf("[raw_save] stopping... (captured=%lu, saved=%lu, skipped=%lu, dropped=%lu)\n",
           (unsigned long)g_raw.frame_counter,
           (unsigned long)g_raw.saved_count,
           (unsigned long)g_raw.skip_count,
           (unsigned long)g_raw.drop_count);

    if (g_raw.capture_running) {
        g_raw.capture_running = 0;
        pthread_join(g_raw.capture_thread, NULL);
    }

    if (g_raw.write_running) {
        pthread_mutex_lock(&g_raw.mutex);
        g_raw.write_running = 0;
        pthread_cond_signal(&g_raw.cond);
        pthread_mutex_unlock(&g_raw.mutex);
        pthread_join(g_raw.write_thread, NULL);
    }

    pthread_mutex_lock(&g_raw.mutex);
    ring_clear();
    pthread_mutex_unlock(&g_raw.mutex);

    xmedia_vi_frame_dump_attr dump_attr;
    memset(&dump_attr, 0, sizeof(dump_attr));
    dump_attr.enable = XMEDIA_FALSE;
    xmedia_vi_set_pipe_frame_dump_attr(g_raw.vi_pipe, &dump_attr);

    printf("[raw_save] stopped\n");
}