/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#include "demo_npu.h"
#include "demo_health_log.h"
#include "demo_thermal_monitor.h"
#include "sample_comm_vo.h"
#include "raw_save.h"
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <time.h>
#include <errno.h>

#define SQ_ADAS_ENET_ONLY 0

/*
 * SD capture mux (mode=sd_mux_v2): YUV and VENC may run together or alone.
 *
 * Mode A — ISP/VPSS YUV (clarity):
 *   och0 3840x2160 NV21 ≈ 12.44 MB/frame
 *   capture: acquire → skip? → pack → release → enqueue
 *   writer:  async fwrite (must not block acquire)
 *   skip default in app=20; board script auto-calibrates from dd
 *
 * Mode B — VENC bitstream (encoded compare):
 *   venc chn0 H.265 CBR ≈ 8 Mbps ≈ 1.0 MB/s
 *   get-stream thread writes /mnt/sd (same packs as RTSP)
 *   venc chn1 (640x640/640x360) and venc chn2 (1920x1080) also supported.
 *
 * Ctrl (one command per file write; file is unlinked after read):
 *   skip=N | och0=1/0 | och1=1/0 | och2=1/0 |
 *   venc0=1/0 | venc1=1/0 | venc2=1/0 |
 *   both=1/0  (och0+venc0 together) | all=0
 */
#define VPSS_YUV_RECORD_ENABLE             1
#define RAW_SAVE_ENABLE                    1
#define RAW_SAVE_DIR                       "/mnt/sd/raw"
#define VPSS_YUV_RECORD_DIR                "/mnt/sd"
#define VPSS_YUV_RECORD_CTRL_PATH          VPSS_YUV_RECORD_DIR "/vpss_yuv_record.ctrl"
#define VPSS_YUV_RECORD_STATUS_PATH        VPSS_YUV_RECORD_DIR "/vpss_yuv_record.status"
#define VPSS_YUV_RECORD_RESERVED_BYTES     (1ULL * 1024ULL * 1024ULL * 1024ULL)
#define VPSS_YUV_RECORD_ACQUIRE_TIMEOUT_MS 40
#define VPSS_YUV_RECORD_IDLE_SLEEP_US      20000
#define VPSS_YUV_RECORD_PATH_MAX           256
#define VPSS_YUV_RECORD_SEGMENT_MAX_BYTES  (1536ULL * 1024ULL * 1024ULL)
#define VPSS_YUV_RECORD_QUEUE_MAX_ITEMS    8
#define VPSS_YUV_RECORD_QUEUE_MAX_BYTES    (96ULL * 1024ULL * 1024ULL) /* ~8 x 4K */
/* SD≈24MB/s; 4K NV21 needs skip≈16; default 20 leaves margin (solo or +venc). */
#define VPSS_YUV_RECORD_SKIP_INTERVAL_DEFAULT  20
#define VPSS_YUV_RECORD_SKIP_INTERVAL_MIN      1
#define VPSS_YUV_RECORD_SKIP_INTERVAL_MAX      300
#define VPSS_YUV_RECORD_FRAME_BYTES_4K     (3840ULL * 2160ULL * 3ULL / 2ULL)
#define VPSS_YUV_RECORD_ASSUME_FPS         30U
#define VENC_SD_RECORD_SEGMENT_MAX_BYTES   VPSS_YUV_RECORD_SEGMENT_MAX_BYTES

xmedia_s32 sample_venc_save_stream(FILE *pFd, xmedia_venc_stream *pstStream);

static unsigned long long sample_timespec_diff_us(const struct timespec *end,
                                                  const struct timespec *start)
{
    long long sec = (long long)end->tv_sec - (long long)start->tv_sec;
    long long nsec = (long long)end->tv_nsec - (long long)start->tv_nsec;
    return (unsigned long long)(sec * 1000000LL + nsec / 1000LL);
}

typedef struct {
    xmedia_s32 ochn;
    xmedia_bool enabled;
    FILE *fp;
    xmedia_u32 segment_index;
    xmedia_u64 segment_bytes;
    xmedia_u64 total_frames;
    xmedia_u64 acquired_frames;
    xmedia_u64 dropped_frames;
    xmedia_u64 skip_seq;
    xmedia_u32 session_id;
    time_t session_time;
    char current_path[VPSS_YUV_RECORD_PATH_MAX];
} sample_vpss_yuv_recorder;

typedef struct {
    sample_vpss_yuv_recorder *rec;
    xmedia_u8 *data;
    xmedia_u64 data_size;
    xmedia_u32 width;
    xmedia_u32 height;
    xmedia_u32 session_id;
} sample_vpss_yuv_record_item;

typedef struct {
    pthread_t thread;
    pthread_mutex_t mutex;
    pthread_cond_t cond;
    sample_vpss_yuv_record_item items[VPSS_YUV_RECORD_QUEUE_MAX_ITEMS];
    xmedia_u32 head;
    xmedia_u32 tail;
    xmedia_u32 count;
    xmedia_u64 queued_bytes;
    xmedia_bool running;
} sample_vpss_yuv_record_queue;

typedef struct {
    pthread_t thread;
    xmedia_bool running;
    xmedia_s32 vpss_pipe;
    xmedia_s32 vpss_chn0;
    xmedia_s32 vpss_chn1;
    xmedia_s32 vpss_chn2;
} sample_vpss_yuv_capture;

typedef struct {
    xmedia_bool enabled;
    FILE *fp;
    xmedia_u32 segment_index;
    xmedia_u64 segment_bytes;
    xmedia_u64 total_bytes;
    xmedia_u64 total_packs;
    xmedia_u32 session_id;
    time_t session_time;
    char ext[16];
    char current_path[VPSS_YUV_RECORD_PATH_MAX];
} sample_venc_sd_recorder;

static pthread_mutex_t g_vpss_record_state_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t g_venc_sd_mutex = PTHREAD_MUTEX_INITIALIZER;
static unsigned int g_vpss_record_skip_interval = VPSS_YUV_RECORD_SKIP_INTERVAL_DEFAULT;
static sample_vpss_yuv_record_queue g_vpss_record_queue;
static sample_vpss_yuv_recorder g_recorder_och0 = {
    .ochn = 0, .enabled = XMEDIA_FALSE, .fp = XMEDIA_NULL
};
static sample_vpss_yuv_recorder g_recorder_och1 = {
    .ochn = 1, .enabled = XMEDIA_FALSE, .fp = XMEDIA_NULL
};
static sample_vpss_yuv_recorder g_recorder_och2 = {
    .ochn = 2, .enabled = XMEDIA_FALSE, .fp = XMEDIA_NULL
};
static sample_vpss_yuv_capture g_vpss_record_capture;
static sample_venc_sd_recorder g_venc_sd_rec[VENC_MAX_CHN_NUM] = {
    [0] = { .enabled = XMEDIA_FALSE, .fp = XMEDIA_NULL, .ext = ".h265" },
    [1] = { .enabled = XMEDIA_FALSE, .fp = XMEDIA_NULL, .ext = ".h265" },
    [2] = { .enabled = XMEDIA_FALSE, .fp = XMEDIA_NULL, .ext = ".h265" },
};

/* Helper to get venc_chn from a recorder pointer offset in the array. */
static inline xmedia_s32 venc_sd_rec_chn(const sample_venc_sd_recorder *rec)
{
    return (xmedia_s32)(rec - g_venc_sd_rec);
}

static void sample_venc_sd_record_set_enabled_by_chn(xmedia_s32 venc_chn, xmedia_bool enabled);
static xmedia_bool sample_venc_sd_record_try_enable_by_chn(xmedia_s32 venc_chn);

static unsigned int sample_vpss_record_get_skip_interval(void)
{
    unsigned int interval =
        __atomic_load_n(&g_vpss_record_skip_interval, __ATOMIC_ACQUIRE);
    if (interval < VPSS_YUV_RECORD_SKIP_INTERVAL_MIN) {
        return VPSS_YUV_RECORD_SKIP_INTERVAL_MIN;
    }
    if (interval > VPSS_YUV_RECORD_SKIP_INTERVAL_MAX) {
        return VPSS_YUV_RECORD_SKIP_INTERVAL_MAX;
    }
    return interval;
}

static void sample_vpss_record_set_skip_interval(unsigned int interval)
{
    if (interval < VPSS_YUV_RECORD_SKIP_INTERVAL_MIN) {
        interval = VPSS_YUV_RECORD_SKIP_INTERVAL_MIN;
    } else if (interval > VPSS_YUV_RECORD_SKIP_INTERVAL_MAX) {
        interval = VPSS_YUV_RECORD_SKIP_INTERVAL_MAX;
    }
    __atomic_store_n(&g_vpss_record_skip_interval, interval, __ATOMIC_RELEASE);
    DEMO_LOG_I("VPSS YUV record skip_interval=%u", interval);
}

static xmedia_bool sample_vpss_record_should_save(sample_vpss_yuv_recorder *rec)
{
    unsigned int interval = sample_vpss_record_get_skip_interval();

    rec->skip_seq++;
    __atomic_add_fetch(&rec->acquired_frames, 1, __ATOMIC_RELAXED);
    return (rec->skip_seq % (xmedia_u64)interval) == 0ULL ? XMEDIA_TRUE : XMEDIA_FALSE;
}

static xmedia_u64 sample_vpss_record_free_bytes(void)
{
    struct statvfs fs;

    if (statvfs(VPSS_YUV_RECORD_DIR, &fs) != 0) {
        return 0;
    }
    return (xmedia_u64)fs.f_bavail * (xmedia_u64)fs.f_frsize;
}

static xmedia_bool sample_sd_any_yuv_enabled(void)
{
    return (__atomic_load_n(&g_recorder_och0.enabled, __ATOMIC_ACQUIRE) == XMEDIA_TRUE) ||
           (__atomic_load_n(&g_recorder_och1.enabled, __ATOMIC_ACQUIRE) == XMEDIA_TRUE) ||
           (__atomic_load_n(&g_recorder_och2.enabled, __ATOMIC_ACQUIRE) == XMEDIA_TRUE);
}

static xmedia_bool sample_sd_any_venc_enabled(void)
{
    xmedia_s32 ch;

    for (ch = 0; ch < VENC_MAX_CHN_NUM; ch++) {
        if (__atomic_load_n(&g_venc_sd_rec[ch].enabled, __ATOMIC_ACQUIRE) == XMEDIA_TRUE) {
            return XMEDIA_TRUE;
        }
    }
    return XMEDIA_FALSE;
}

static void sample_vpss_record_close(sample_vpss_yuv_recorder *rec)
{
    if (rec->fp != XMEDIA_NULL) {
        (void)fflush(rec->fp);
        fclose(rec->fp);
        rec->fp = XMEDIA_NULL;
    }
    rec->segment_bytes = 0;
    rec->current_path[0] = '\0';
}

/* Wait until no queued items belong to rec (stop capture first, then drain). */
static void sample_vpss_record_wait_queue_drain(sample_vpss_yuv_recorder *rec)
{
    sample_vpss_yuv_record_queue *queue = &g_vpss_record_queue;
    int round;
    int i;

    for (round = 0; round < 100; ++round) { /* ~2s @ 20ms */
        xmedia_bool has = XMEDIA_FALSE;

        pthread_mutex_lock(&queue->mutex);
        for (i = 0; i < (int)queue->count; ++i) {
            xmedia_u32 idx = (queue->head + (xmedia_u32)i) % VPSS_YUV_RECORD_QUEUE_MAX_ITEMS;
            if (queue->items[idx].rec == rec) {
                has = XMEDIA_TRUE;
                break;
            }
        }
        pthread_mutex_unlock(&queue->mutex);
        if (has != XMEDIA_TRUE) {
            return;
        }
        usleep(20000);
    }
    DEMO_LOG_W("YUV queue drain timeout ochn=%d (may drop tail frames)", rec->ochn);
}

static void sample_vpss_record_set_enabled(sample_vpss_yuv_recorder *rec, xmedia_bool enabled)
{
    if (enabled == XMEDIA_TRUE) {
        pthread_mutex_lock(&g_vpss_record_state_mutex);
        if (__atomic_load_n(&rec->enabled, __ATOMIC_ACQUIRE) == XMEDIA_TRUE) {
            pthread_mutex_unlock(&g_vpss_record_state_mutex);
            return;
        }
        sample_vpss_record_close(rec);
        rec->segment_index = 0;
        rec->total_frames = 0;
        rec->skip_seq = 0;
        __atomic_store_n(&rec->acquired_frames, 0, __ATOMIC_RELEASE);
        __atomic_store_n(&rec->dropped_frames, 0, __ATOMIC_RELEASE);
        __atomic_add_fetch(&rec->session_id, 1, __ATOMIC_ACQ_REL);
        rec->session_time = time(XMEDIA_NULL);
        __atomic_store_n(&rec->enabled, XMEDIA_TRUE, __ATOMIC_RELEASE);
        DEMO_LOG_I("VPSS YUV recording enabled ochn=%d mode=sd_mux_v2 skip=%u",
                   rec->ochn, sample_vpss_record_get_skip_interval());
        pthread_mutex_unlock(&g_vpss_record_state_mutex);
    } else {
        if (__atomic_exchange_n(&rec->enabled, XMEDIA_FALSE, __ATOMIC_ACQ_REL) == XMEDIA_FALSE) {
            return;
        }
        /* Stop new enqueue first, drain queued frames, then close file. */
        sample_vpss_record_wait_queue_drain(rec);
        pthread_mutex_lock(&g_vpss_record_state_mutex);
        sample_vpss_record_close(rec);
        DEMO_LOG_I("VPSS YUV recording disabled ochn=%d frames=%llu dropped=%llu",
                   rec->ochn, rec->total_frames,
                   __atomic_load_n(&rec->dropped_frames, __ATOMIC_ACQUIRE));
        pthread_mutex_unlock(&g_vpss_record_state_mutex);
    }
}

static xmedia_s32 sample_vpss_record_open_segment(sample_vpss_yuv_recorder *rec,
                                                   const xmedia_video_frame_info *frame_info)
{
    const xmedia_video_frame *frame = &frame_info->frame;
    struct tm time_info;
    char time_str[32];
    int n;

    sample_vpss_record_close(rec);
    if (localtime_r(&rec->session_time, &time_info) == XMEDIA_NULL ||
        strftime(time_str, sizeof(time_str), "%Y%m%d_%H%M%S", &time_info) == 0) {
        (void)snprintf(time_str, sizeof(time_str), "%ld", (long)rec->session_time);
    }
    n = snprintf(rec->current_path, sizeof(rec->current_path),
                 VPSS_YUV_RECORD_DIR "/vpss_och%d_%ux%u_nv21_%s_%d_seg%03u.yuv",
                 rec->ochn, frame->width, frame->height,
                 time_str, (int)getpid(), rec->segment_index);
    if (n < 0 || n >= (int)sizeof(rec->current_path)) {
        rec->current_path[0] = '\0';
        return XMEDIA_FAILURE;
    }

    rec->fp = fopen(rec->current_path, "wb");
    if (rec->fp == XMEDIA_NULL) {
        DEMO_LOG_E("open VPSS YUV segment failed ochn=%d path=%s",
                   rec->ochn, rec->current_path);
        return XMEDIA_FAILURE;
    }
    /* Large stdio buffer: avoid thousands of tiny SD writes per frame. */
    (void)setvbuf(rec->fp, XMEDIA_NULL, _IOFBF, 1024U * 1024U);
    /* Force rwxrwxrwx (777) regardless of umask; ignore errors on FAT/vfat. */
    if (fchmod(fileno(rec->fp), S_IRWXU | S_IRWXG | S_IRWXO) != 0) {
        DEMO_LOG_W("chmod 777 VPSS YUV segment failed ochn=%d path=%s errno=%d",
                   rec->ochn, rec->current_path, errno);
    }
    rec->segment_index++;
    DEMO_LOG_I("VPSS YUV segment opened ochn=%d path=%s",
               rec->ochn, rec->current_path);
    return XMEDIA_SUCCESS;
}

/* Pack NV21 into a tightly packed buffer (DDR copy; hold VPSS frame only this long). */
static xmedia_s32 sample_vpss_pack_yuv420sp(xmedia_u8 *dst,
                                             const xmedia_video_frame_info *frame_info)
{
    const xmedia_video_frame *frame;
    xmedia_u64 y_phy_addr;
    xmedia_u64 c_phy_addr;
    xmedia_u32 y_stride;
    xmedia_u32 c_stride;
    xmedia_u32 row;
    xmedia_u8 *y_vir;
    xmedia_u8 *c_vir;
    xmedia_u32 y_map_size;
    xmedia_u32 c_map_size;

    if (dst == XMEDIA_NULL || frame_info == XMEDIA_NULL) {
        return XMEDIA_FAILURE;
    }

    frame = &frame_info->frame;
    if (frame->compress_mode != XMEDIA_VIDEO_COMPRESS_MODE_NONE ||
        frame->pixel_fmt != XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420 ||
        frame->width == 0 || frame->height == 0) {
        DEMO_LOG_W("skip YUV dump: unsupported frame width=%u height=%u pixel_fmt=%d compress=%d",
                   frame->width, frame->height, frame->pixel_fmt, frame->compress_mode);
        return XMEDIA_FAILURE;
    }

    y_phy_addr = frame->addr.y_phy_addr != 0 ?
                 frame->addr.y_phy_addr : frame->addr.y_head_phy_addr;
    c_phy_addr = frame->addr.c_phy_addr != 0 ?
                 frame->addr.c_phy_addr : frame->addr.c_head_phy_addr;
    y_stride = frame->stride.y_stride != 0 ? frame->stride.y_stride : frame->width;
    c_stride = frame->stride.c_stride != 0 ? frame->stride.c_stride : frame->width;
    y_map_size = y_stride * frame->height;
    c_map_size = c_stride * (frame->height / 2);
    if (c_phy_addr == 0) {
        c_phy_addr = y_phy_addr + y_map_size;
    }

    y_vir = (xmedia_u8 *)xmedia_mmz_map(y_phy_addr, y_map_size, XMEDIA_FALSE);
    c_vir = (xmedia_u8 *)xmedia_mmz_map(c_phy_addr, c_map_size, XMEDIA_FALSE);
    if (y_vir == XMEDIA_NULL || c_vir == XMEDIA_NULL) {
        if (y_vir != XMEDIA_NULL) {
            xmedia_mmz_unmap(y_vir);
        }
        if (c_vir != XMEDIA_NULL) {
            xmedia_mmz_unmap(c_vir);
        }
        DEMO_LOG_E("map VPSS YUV failed width=%u height=%u", frame->width, frame->height);
        return XMEDIA_FAILURE;
    }

    /* Contiguous planes + stride==width: one memcpy each (fast path). */
    if (y_stride == frame->width && c_stride == frame->width) {
        memcpy(dst, y_vir, (size_t)frame->width * frame->height);
        memcpy(dst + frame->width * frame->height, c_vir,
               (size_t)frame->width * frame->height / 2);
    } else {
        for (row = 0; row < frame->height; ++row) {
            memcpy(dst + row * frame->width, y_vir + row * y_stride, frame->width);
        }
        for (row = 0; row < frame->height / 2; ++row) {
            memcpy(dst + frame->width * frame->height + row * frame->width,
                   c_vir + row * c_stride, frame->width);
        }
    }

    xmedia_mmz_unmap(y_vir);
    xmedia_mmz_unmap(c_vir);
    return XMEDIA_SUCCESS;
}

/* Write an already-packed NV21 buffer (call AFTER VPSS release).
 * While stopping: enabled=0 but fp still open → still accept drain writes. */
static xmedia_s32 sample_vpss_record_write_packed(sample_vpss_yuv_recorder *rec,
                                                   xmedia_u32 width,
                                                   xmedia_u32 height,
                                                   const xmedia_u8 *data,
                                                   xmedia_u64 data_size,
                                                   xmedia_u64 *free_bytes)
{
    xmedia_video_frame_info frame_info = {0};
    xmedia_bool enabled;

    if (data == XMEDIA_NULL || data_size == 0) {
        return XMEDIA_SUCCESS;
    }

    enabled = __atomic_load_n(&rec->enabled, __ATOMIC_ACQUIRE);
    /* Stopped and file already closed: drop (should not happen after drain-wait). */
    if (enabled != XMEDIA_TRUE && rec->fp == XMEDIA_NULL) {
        return XMEDIA_SUCCESS;
    }

    if (*free_bytes == 0 ||
        *free_bytes <= VPSS_YUV_RECORD_RESERVED_BYTES + data_size) {
        DEMO_LOG_E("stop VPSS YUV recording: insufficient space ochn=%d free=%llu reserve=%llu",
                   rec->ochn, *free_bytes, (xmedia_u64)VPSS_YUV_RECORD_RESERVED_BYTES);
        __atomic_store_n(&rec->enabled, XMEDIA_FALSE, __ATOMIC_RELEASE);
        sample_vpss_record_close(rec);
        return XMEDIA_FAILURE;
    }

    if (rec->fp == XMEDIA_NULL) {
        if (enabled != XMEDIA_TRUE) {
            return XMEDIA_SUCCESS;
        }
        frame_info.frame.width = width;
        frame_info.frame.height = height;
        if (sample_vpss_record_open_segment(rec, &frame_info) != XMEDIA_SUCCESS) {
            __atomic_store_n(&rec->enabled, XMEDIA_FALSE, __ATOMIC_RELEASE);
            return XMEDIA_FAILURE;
        }
    }

    if (fwrite(data, 1, (size_t)data_size, rec->fp) != data_size) {
        DEMO_LOG_E("write VPSS YUV failed ochn=%d path=%s",
                   rec->ochn, rec->current_path);
        __atomic_add_fetch(&rec->dropped_frames, 1, __ATOMIC_RELAXED);
        __atomic_store_n(&rec->enabled, XMEDIA_FALSE, __ATOMIC_RELEASE);
        sample_vpss_record_close(rec);
        return XMEDIA_FAILURE;
    }

    rec->segment_bytes += data_size;
    rec->total_frames++;
    if (*free_bytes >= data_size) {
        *free_bytes -= data_size;
    } else {
        *free_bytes = 0;
    }
    if ((rec->total_frames % 30ULL) == 0ULL) {
        DEMO_LOG_I("VPSS YUV recording ochn=%d saved=%llu segment_bytes=%llu free=%llu",
                   rec->ochn, rec->total_frames, rec->segment_bytes, *free_bytes);
    }

    if (rec->segment_bytes + data_size > VPSS_YUV_RECORD_SEGMENT_MAX_BYTES) {
        DEMO_LOG_I("VPSS YUV segment rollover ochn=%d seg=%u bytes=%llu",
                   rec->ochn, rec->segment_index, rec->segment_bytes);
        sample_vpss_record_close(rec);
    }
    return XMEDIA_SUCCESS;
}

static void sample_venc_sd_record_close_locked(sample_venc_sd_recorder *rec)
{
    if (rec->fp != XMEDIA_NULL) {
        (void)fflush(rec->fp);
        fclose(rec->fp);
        rec->fp = XMEDIA_NULL;
    }
    rec->segment_bytes = 0;
    rec->current_path[0] = '\0';
}

static void sample_venc_sd_record_set_enabled_by_chn(xmedia_s32 venc_chn, xmedia_bool enabled)
{
    sample_venc_sd_recorder *rec;

    if (venc_chn < 0 || venc_chn >= VENC_MAX_CHN_NUM) {
        return;
    }
    rec = &g_venc_sd_rec[venc_chn];

    if (enabled == XMEDIA_TRUE) {
        pthread_mutex_lock(&g_venc_sd_mutex);
        if (__atomic_load_n(&rec->enabled, __ATOMIC_ACQUIRE) == XMEDIA_TRUE) {
            pthread_mutex_unlock(&g_venc_sd_mutex);
            return;
        }
        sample_venc_sd_record_close_locked(rec);
        rec->segment_index = 0;
        rec->total_bytes = 0;
        rec->total_packs = 0;
        __atomic_add_fetch(&rec->session_id, 1, __ATOMIC_ACQ_REL);
        rec->session_time = time(XMEDIA_NULL);
        __atomic_store_n(&rec->enabled, XMEDIA_TRUE, __ATOMIC_RELEASE);
        DEMO_LOG_I("VENC SD recording enabled chn%d mode=sd_mux_v2", venc_chn);
        pthread_mutex_unlock(&g_venc_sd_mutex);
    } else {
        if (__atomic_exchange_n(&rec->enabled, XMEDIA_FALSE, __ATOMIC_ACQ_REL) ==
            XMEDIA_FALSE) {
            return;
        }
        pthread_mutex_lock(&g_venc_sd_mutex);
        sample_venc_sd_record_close_locked(rec);
        DEMO_LOG_I("VENC SD recording disabled chn%d bytes=%llu packs=%llu",
                   venc_chn, rec->total_bytes, rec->total_packs);
        pthread_mutex_unlock(&g_venc_sd_mutex);
    }
}

static xmedia_bool sample_venc_sd_record_try_enable_by_chn(xmedia_s32 venc_chn)
{
    if (venc_chn < 0 || venc_chn >= VENC_MAX_CHN_NUM) {
        return XMEDIA_FALSE;
    }
    if (__atomic_load_n(&g_venc_sd_rec[venc_chn].enabled, __ATOMIC_ACQUIRE) == XMEDIA_TRUE) {
        return XMEDIA_TRUE;
    }
    /* VENC may run together with YUV (sd_mux_v2); concurrent, not frame-aligned. */
    sample_venc_sd_record_set_enabled_by_chn(venc_chn, XMEDIA_TRUE);
    return XMEDIA_TRUE;
}

static xmedia_s32 sample_venc_sd_record_open_segment_locked(sample_venc_sd_recorder *rec)
{
    struct tm time_info;
    char time_str[32];
    int n;
    const char *ext = rec->ext[0] ? rec->ext : ".h265";

    sample_venc_sd_record_close_locked(rec);
    if (localtime_r(&rec->session_time, &time_info) == XMEDIA_NULL ||
        strftime(time_str, sizeof(time_str), "%Y%m%d_%H%M%S", &time_info) == 0) {
        (void)snprintf(time_str, sizeof(time_str), "%ld", (long)rec->session_time);
    }
    /* Derive channel number from the recorder's pointer offset in the array. */
    xmedia_s32 chn_idx = venc_sd_rec_chn(rec);
    n = snprintf(rec->current_path, sizeof(rec->current_path),
                 VPSS_YUV_RECORD_DIR "/venc_chn%d_%s_%d_seg%03u%s",
                 chn_idx, time_str, (int)getpid(), rec->segment_index, ext);
    if (n < 0 || n >= (int)sizeof(rec->current_path)) {
        rec->current_path[0] = '\0';
        return XMEDIA_FAILURE;
    }

    rec->fp = fopen(rec->current_path, "wb");
    if (rec->fp == XMEDIA_NULL) {
        DEMO_LOG_E("open VENC SD segment failed path=%s", rec->current_path);
        return XMEDIA_FAILURE;
    }
    (void)setvbuf(rec->fp, XMEDIA_NULL, _IOFBF, 256U * 1024U);
    if (fchmod(fileno(rec->fp), S_IRWXU | S_IRWXG | S_IRWXO) != 0) {
        DEMO_LOG_W("chmod VENC SD segment failed path=%s errno=%d",
                   rec->current_path, errno);
    }
    rec->segment_index++;
    DEMO_LOG_I("VENC SD segment opened path=%s", rec->current_path);
    return XMEDIA_SUCCESS;
}

/* Called from venc get-stream thread; ~1MB/s so sync fwrite is fine.
 * Supports venc_chn 0, 1, 2 (chn3 is JPEG snapshot, not saved to SD). */
static void sample_venc_sd_record_on_stream(xmedia_s32 venc_chn,
                                            const char *file_ext,
                                            xmedia_venc_stream *stream)
{
    sample_venc_sd_recorder *rec;
    xmedia_u64 free_bytes;
    xmedia_u64 write_bytes = 0;
    xmedia_s32 i;

    if (venc_chn < 0 || venc_chn >= VENC_MAX_CHN_NUM || stream == XMEDIA_NULL) {
        return;
    }
    rec = &g_venc_sd_rec[venc_chn];

    if (__atomic_load_n(&rec->enabled, __ATOMIC_ACQUIRE) != XMEDIA_TRUE) {
        return;
    }

    for (i = 0; i < stream->pack_count; ++i) {
        if (stream->pack[i].len > stream->pack[i].offset) {
            write_bytes += (xmedia_u64)(stream->pack[i].len - stream->pack[i].offset);
        }
    }

    pthread_mutex_lock(&g_venc_sd_mutex);
    if (__atomic_load_n(&rec->enabled, __ATOMIC_ACQUIRE) != XMEDIA_TRUE) {
        pthread_mutex_unlock(&g_venc_sd_mutex);
        return;
    }

    if (file_ext != XMEDIA_NULL && file_ext[0] != '\0') {
        size_t ext_len = strlen(file_ext);
        if (ext_len >= sizeof(rec->ext)) {
            ext_len = sizeof(rec->ext) - 1U;
        }
        memcpy(rec->ext, file_ext, ext_len);
        rec->ext[ext_len] = '\0';
    }

    free_bytes = sample_vpss_record_free_bytes();
    if (free_bytes == 0 ||
        free_bytes <= VPSS_YUV_RECORD_RESERVED_BYTES + write_bytes) {
        DEMO_LOG_E("stop VENC SD recording chn%d: insufficient space free=%llu",
                   venc_chn, free_bytes);
        __atomic_store_n(&rec->enabled, XMEDIA_FALSE, __ATOMIC_RELEASE);
        sample_venc_sd_record_close_locked(rec);
        pthread_mutex_unlock(&g_venc_sd_mutex);
        return;
    }

    if (rec->fp == XMEDIA_NULL &&
        sample_venc_sd_record_open_segment_locked(rec) != XMEDIA_SUCCESS) {
        __atomic_store_n(&rec->enabled, XMEDIA_FALSE, __ATOMIC_RELEASE);
        pthread_mutex_unlock(&g_venc_sd_mutex);
        return;
    }

    if (sample_venc_save_stream(rec->fp, stream) != XMEDIA_SUCCESS) {
        DEMO_LOG_E("write VENC SD failed chn%d path=%s",
                   venc_chn, rec->current_path);
        __atomic_store_n(&rec->enabled, XMEDIA_FALSE, __ATOMIC_RELEASE);
        sample_venc_sd_record_close_locked(rec);
        pthread_mutex_unlock(&g_venc_sd_mutex);
        return;
    }

    rec->segment_bytes += write_bytes;
    rec->total_bytes += write_bytes;
    rec->total_packs++;
    if ((rec->total_packs % 300ULL) == 0ULL) {
        DEMO_LOG_I("VENC SD recording chn%d bytes=%llu packs=%llu",
                   venc_chn, rec->total_bytes, rec->total_packs);
    }
    if (rec->segment_bytes + write_bytes > VENC_SD_RECORD_SEGMENT_MAX_BYTES) {
        DEMO_LOG_I("VENC SD segment rollover chn%d seg=%u bytes=%llu",
                   venc_chn, rec->segment_index, rec->segment_bytes);
        sample_venc_sd_record_close_locked(rec);
    }
    pthread_mutex_unlock(&g_venc_sd_mutex);
}

static const char *sample_sd_record_active_mode(void)
{
    xmedia_bool venc_on = sample_sd_any_venc_enabled();
    xmedia_bool yuv_on = sample_sd_any_yuv_enabled();

    if (venc_on == XMEDIA_TRUE && yuv_on == XMEDIA_TRUE) {
        return "both";
    }
    if (venc_on == XMEDIA_TRUE) {
        return "venc";
    }
    if (yuv_on == XMEDIA_TRUE) {
        return "yuv";
    }
    return "idle";
}

static void sample_vpss_record_write_status(const sample_vpss_yuv_recorder *rec0,
                                             const sample_vpss_yuv_recorder *rec1,
                                             const sample_vpss_yuv_recorder *rec2)
{
    FILE *fp;
    unsigned int skip;
    double est_yuv_mbps;
    xmedia_s32 ch;
    char ch_path[VPSS_YUV_RECORD_PATH_MAX];
    xmedia_u64 ch_bytes;
    xmedia_u64 ch_packs;

    if (pthread_mutex_trylock(&g_vpss_record_state_mutex) != 0) {
        return;
    }
    fp = fopen(VPSS_YUV_RECORD_STATUS_PATH, "w");
    if (fp == XMEDIA_NULL) {
        pthread_mutex_unlock(&g_vpss_record_state_mutex);
        return;
    }

    skip = sample_vpss_record_get_skip_interval();
    est_yuv_mbps = ((double)VPSS_YUV_RECORD_FRAME_BYTES_4K *
                    (double)VPSS_YUV_RECORD_ASSUME_FPS) /
                   ((double)skip * 1000.0 * 1000.0);

    fprintf(fp, "active=%s mode=sd_mux_v2\n", sample_sd_record_active_mode());
    fprintf(fp, "och0=%d saved=%llu acquired=%llu dropped=%llu file=%s\n",
            __atomic_load_n(&rec0->enabled, __ATOMIC_ACQUIRE),
            rec0->total_frames,
            __atomic_load_n(&rec0->acquired_frames, __ATOMIC_ACQUIRE),
            __atomic_load_n(&rec0->dropped_frames, __ATOMIC_ACQUIRE),
            rec0->current_path[0] ? rec0->current_path : "-");
    fprintf(fp, "och1=%d saved=%llu acquired=%llu dropped=%llu file=%s\n",
            __atomic_load_n(&rec1->enabled, __ATOMIC_ACQUIRE),
            rec1->total_frames,
            __atomic_load_n(&rec1->acquired_frames, __ATOMIC_ACQUIRE),
            __atomic_load_n(&rec1->dropped_frames, __ATOMIC_ACQUIRE),
            rec1->current_path[0] ? rec1->current_path : "-");
    fprintf(fp, "och2=%d saved=%llu acquired=%llu dropped=%llu file=%s\n",
            __atomic_load_n(&rec2->enabled, __ATOMIC_ACQUIRE),
            rec2->total_frames,
            __atomic_load_n(&rec2->acquired_frames, __ATOMIC_ACQUIRE),
            __atomic_load_n(&rec2->dropped_frames, __ATOMIC_ACQUIRE),
            rec2->current_path[0] ? rec2->current_path : "-");

    /* Report each VENC channel status. */
    pthread_mutex_lock(&g_venc_sd_mutex);
    for (ch = 0; ch < VENC_MAX_CHN_NUM; ch++) {
        ch_bytes = g_venc_sd_rec[ch].total_bytes;
        ch_packs = g_venc_sd_rec[ch].total_packs;
        if (g_venc_sd_rec[ch].current_path[0]) {
            (void)snprintf(ch_path, sizeof(ch_path), "%s", g_venc_sd_rec[ch].current_path);
        } else {
            ch_path[0] = '-';
            ch_path[1] = '\0';
        }
        fprintf(fp, "venc%d=%d bytes=%llu packs=%llu file=%s\n",
                ch,
                __atomic_load_n(&g_venc_sd_rec[ch].enabled, __ATOMIC_ACQUIRE),
                ch_bytes, ch_packs, ch_path);
    }
    pthread_mutex_unlock(&g_venc_sd_mutex);

    fprintf(fp,
            "skip_interval=%u est_yuv_MBps=%.1f q=%u/%llu free_bytes=%llu\n",
            skip, est_yuv_mbps,
            g_vpss_record_queue.count,
            g_vpss_record_queue.queued_bytes,
            sample_vpss_record_free_bytes());
    fclose(fp);
    pthread_mutex_unlock(&g_vpss_record_state_mutex);
}

static xmedia_void *sample_vpss_record_worker(xmedia_void *arg)
{
    sample_vpss_yuv_record_queue *queue = (sample_vpss_yuv_record_queue *)arg;
    sample_vpss_yuv_record_item item;
    xmedia_u64 free_bytes = 0;
    time_t last_free_check = 0;

    DEMO_LOG_I("VPSS YUV writer thread start mode=sd_mux_v2");

    for (;;) {
        pthread_mutex_lock(&queue->mutex);
        while (queue->count == 0 && queue->running == XMEDIA_TRUE) {
            pthread_cond_wait(&queue->cond, &queue->mutex);
        }
        if (queue->count == 0 && queue->running != XMEDIA_TRUE) {
            pthread_mutex_unlock(&queue->mutex);
            break;
        }
        item = queue->items[queue->head];
        queue->head = (queue->head + 1) % VPSS_YUV_RECORD_QUEUE_MAX_ITEMS;
        queue->count--;
        queue->queued_bytes -= item.data_size;
        pthread_mutex_unlock(&queue->mutex);

        /* Same session: write even after enabled=0 so stop can drain the queue. */
        if (__atomic_load_n(&item.rec->session_id, __ATOMIC_ACQUIRE) == item.session_id) {
            time_t now = time(XMEDIA_NULL);
            if (last_free_check == 0 || now != last_free_check) {
                free_bytes = sample_vpss_record_free_bytes();
                last_free_check = now;
            }
            pthread_mutex_lock(&g_vpss_record_state_mutex);
            (void)sample_vpss_record_write_packed(item.rec, item.width, item.height,
                                                  item.data, item.data_size,
                                                  &free_bytes);
            pthread_mutex_unlock(&g_vpss_record_state_mutex);
        }
        free(item.data);
    }

    DEMO_LOG_I("VPSS YUV writer thread exit");
    return XMEDIA_NULL;
}

static xmedia_s32 sample_vpss_record_queue_start(void)
{
    sample_vpss_yuv_record_queue *queue = &g_vpss_record_queue;

    memset(queue, 0, sizeof(*queue));
    if (pthread_mutex_init(&queue->mutex, XMEDIA_NULL) != 0) {
        return XMEDIA_FAILURE;
    }
    if (pthread_cond_init(&queue->cond, XMEDIA_NULL) != 0) {
        pthread_mutex_destroy(&queue->mutex);
        return XMEDIA_FAILURE;
    }
    queue->running = XMEDIA_TRUE;
    if (pthread_create(&queue->thread, XMEDIA_NULL, sample_vpss_record_worker,
                       queue) != 0) {
        queue->running = XMEDIA_FALSE;
        pthread_cond_destroy(&queue->cond);
        pthread_mutex_destroy(&queue->mutex);
        return XMEDIA_FAILURE;
    }
    (void)pthread_setname_np(queue->thread, "yuv_rec_wr");
    return XMEDIA_SUCCESS;
}

static void sample_vpss_record_queue_stop(void)
{
    sample_vpss_yuv_record_queue *queue = &g_vpss_record_queue;

    pthread_mutex_lock(&queue->mutex);
    queue->running = XMEDIA_FALSE;
    pthread_cond_signal(&queue->cond);
    pthread_mutex_unlock(&queue->mutex);
    pthread_join(queue->thread, XMEDIA_NULL);
    pthread_cond_destroy(&queue->cond);
    pthread_mutex_destroy(&queue->mutex);
}

static xmedia_s32 sample_vpss_record_enqueue_packed(sample_vpss_yuv_recorder *rec,
                                                     xmedia_u8 *data,
                                                     xmedia_u64 data_size,
                                                     xmedia_u32 width,
                                                     xmedia_u32 height)
{
    sample_vpss_yuv_record_queue *queue = &g_vpss_record_queue;
    sample_vpss_yuv_record_item item = {0};

    pthread_mutex_lock(&queue->mutex);
    if (queue->running != XMEDIA_TRUE ||
        queue->count >= VPSS_YUV_RECORD_QUEUE_MAX_ITEMS ||
        queue->queued_bytes + data_size > VPSS_YUV_RECORD_QUEUE_MAX_BYTES ||
        __atomic_load_n(&rec->enabled, __ATOMIC_ACQUIRE) != XMEDIA_TRUE) {
        pthread_mutex_unlock(&queue->mutex);
        __atomic_add_fetch(&rec->dropped_frames, 1, __ATOMIC_RELAXED);
        free(data);
        return XMEDIA_FAILURE;
    }

    item.rec = rec;
    item.data = data;
    item.data_size = data_size;
    item.width = width;
    item.height = height;
    item.session_id = __atomic_load_n(&rec->session_id, __ATOMIC_ACQUIRE);
    queue->items[queue->tail] = item;
    queue->tail = (queue->tail + 1) % VPSS_YUV_RECORD_QUEUE_MAX_ITEMS;
    queue->count++;
    queue->queued_bytes += data_size;
    pthread_cond_signal(&queue->cond);
    pthread_mutex_unlock(&queue->mutex);
    return XMEDIA_SUCCESS;
}

static xmedia_bool sample_vpss_record_try_enable(sample_vpss_yuv_recorder *rec0,
                                                  sample_vpss_yuv_recorder *rec1,
                                                  sample_vpss_yuv_recorder *rec2,
                                                  sample_vpss_yuv_recorder *target)
{
    xmedia_u32 enabled_count = 0;

    if (__atomic_load_n(&target->enabled, __ATOMIC_ACQUIRE) == XMEDIA_TRUE) {
        return XMEDIA_TRUE;
    }
    enabled_count += __atomic_load_n(&rec0->enabled, __ATOMIC_ACQUIRE) == XMEDIA_TRUE;
    enabled_count += __atomic_load_n(&rec1->enabled, __ATOMIC_ACQUIRE) == XMEDIA_TRUE;
    enabled_count += __atomic_load_n(&rec2->enabled, __ATOMIC_ACQUIRE) == XMEDIA_TRUE;
    if (enabled_count >= 1) {
        DEMO_LOG_W("reject VPSS YUV recording ochn=%d: only one channel may record",
                   target->ochn);
        return XMEDIA_FALSE;
    }
    /* YUV may run together with venc (sd_mux_v2). */
    sample_vpss_record_set_enabled(target, XMEDIA_TRUE);
    return XMEDIA_TRUE;
}

static void sample_vpss_record_poll_control(sample_vpss_yuv_recorder *rec0,
                                             sample_vpss_yuv_recorder *rec1,
                                             sample_vpss_yuv_recorder *rec2)
{
    FILE *fp;
    char line[64];
    xmedia_bool changed = XMEDIA_FALSE;

    fp = fopen(VPSS_YUV_RECORD_CTRL_PATH, "r");
    if (fp == XMEDIA_NULL) {
        return;
    }

    while (fgets(line, sizeof(line), fp) != XMEDIA_NULL) {
        if (strncmp(line, "och0=1", 6) == 0) {
            changed = sample_vpss_record_try_enable(rec0, rec1, rec2, rec0);
        } else if (strncmp(line, "och0=0", 6) == 0) {
            sample_vpss_record_set_enabled(rec0, XMEDIA_FALSE);
            changed = XMEDIA_TRUE;
        } else if (strncmp(line, "och1=1", 6) == 0) {
            changed = sample_vpss_record_try_enable(rec0, rec1, rec2, rec1);
        } else if (strncmp(line, "och1=0", 6) == 0) {
            sample_vpss_record_set_enabled(rec1, XMEDIA_FALSE);
            changed = XMEDIA_TRUE;
        } else if (strncmp(line, "och2=1", 6) == 0) {
            changed = sample_vpss_record_try_enable(rec0, rec1, rec2, rec2);
        } else if (strncmp(line, "och2=0", 6) == 0) {
            sample_vpss_record_set_enabled(rec2, XMEDIA_FALSE);
            changed = XMEDIA_TRUE;
        } else if (strncmp(line, "venc0=1", 7) == 0) {
            changed = sample_venc_sd_record_try_enable_by_chn(0);
        } else if (strncmp(line, "venc0=0", 7) == 0) {
            sample_venc_sd_record_set_enabled_by_chn(0, XMEDIA_FALSE);
            changed = XMEDIA_TRUE;
        } else if (strncmp(line, "venc1=1", 7) == 0) {
            changed = sample_venc_sd_record_try_enable_by_chn(1);
        } else if (strncmp(line, "venc1=0", 7) == 0) {
            sample_venc_sd_record_set_enabled_by_chn(1, XMEDIA_FALSE);
            changed = XMEDIA_TRUE;
        } else if (strncmp(line, "venc2=1", 7) == 0) {
            changed = sample_venc_sd_record_try_enable_by_chn(2);
        } else if (strncmp(line, "venc2=0", 7) == 0) {
            sample_venc_sd_record_set_enabled_by_chn(2, XMEDIA_FALSE);
            changed = XMEDIA_TRUE;
        } else if (strncmp(line, "both=1", 6) == 0) {
            /* Concurrent och0 + venc0 (not frame-aligned). */
            changed = sample_vpss_record_try_enable(rec0, rec1, rec2, rec0);
            if (sample_venc_sd_record_try_enable_by_chn(0) == XMEDIA_TRUE) {
                changed = XMEDIA_TRUE;
            }
        } else if (strncmp(line, "both=0", 6) == 0) {
            sample_vpss_record_set_enabled(rec0, XMEDIA_FALSE);
            sample_venc_sd_record_set_enabled_by_chn(0, XMEDIA_FALSE);
            changed = XMEDIA_TRUE;
        } else if (strncmp(line, "all=1", 5) == 0) {
            DEMO_LOG_W("reject all=1: use both=1, ochN=1, or vencN=1");
            changed = XMEDIA_TRUE;
        } else if (strncmp(line, "all=0", 5) == 0) {
            xmedia_s32 ch;

            sample_vpss_record_set_enabled(rec0, XMEDIA_FALSE);
            sample_vpss_record_set_enabled(rec1, XMEDIA_FALSE);
            sample_vpss_record_set_enabled(rec2, XMEDIA_FALSE);
            for (ch = 0; ch < VENC_MAX_CHN_NUM; ch++) {
                sample_venc_sd_record_set_enabled_by_chn(ch, XMEDIA_FALSE);
            }
            changed = XMEDIA_TRUE;
        } else if (strncmp(line, "skip=", 5) == 0) {
            int skip_val = atoi(line + 5);
            if (skip_val >= (int)VPSS_YUV_RECORD_SKIP_INTERVAL_MIN &&
                skip_val <= (int)VPSS_YUV_RECORD_SKIP_INTERVAL_MAX) {
                sample_vpss_record_set_skip_interval((unsigned int)skip_val);
                changed = XMEDIA_TRUE;
            } else {
                DEMO_LOG_W("reject skip=%d: valid [%d,%d]",
                           skip_val, VPSS_YUV_RECORD_SKIP_INTERVAL_MIN,
                           VPSS_YUV_RECORD_SKIP_INTERVAL_MAX);
                changed = XMEDIA_TRUE;
            }
        }
    }
    fclose(fp);
    (void)unlink(VPSS_YUV_RECORD_CTRL_PATH);

    if (changed == XMEDIA_TRUE) {
        sample_vpss_record_write_status(rec0, rec1, rec2);
    }
}

/*
 * acquire → skip? → pack → release → enqueue (writer does fwrite).
 * Capture must not wait on SD; otherwise och0 stays ~1fps.
 */
static void sample_vpss_record_capture_one(sample_vpss_yuv_recorder *rec,
                                            xmedia_s32 vpss_pipe,
                                            xmedia_s32 vpss_chn)
{
    xmedia_video_frame_info frame_info = {0};
    xmedia_u8 *packed = XMEDIA_NULL;
    xmedia_u64 frame_bytes;
    xmedia_s32 ret;

    if (__atomic_load_n(&rec->enabled, __ATOMIC_ACQUIRE) != XMEDIA_TRUE) {
        return;
    }

    ret = xmedia_vpss_acquire_ochn_frame(vpss_pipe, vpss_chn, &frame_info,
                                         VPSS_YUV_RECORD_ACQUIRE_TIMEOUT_MS);
    if (ret != XMEDIA_SUCCESS) {
        return;
    }

    if (sample_vpss_record_should_save(rec) != XMEDIA_TRUE) {
        (void)xmedia_vpss_release_ochn_frame(vpss_pipe, vpss_chn, &frame_info);
        return;
    }

    frame_bytes = (xmedia_u64)frame_info.frame.width *
                  (xmedia_u64)frame_info.frame.height * 3ULL / 2ULL;
    packed = (xmedia_u8 *)malloc((size_t)frame_bytes);
    if (packed == XMEDIA_NULL ||
        sample_vpss_pack_yuv420sp(packed, &frame_info) != XMEDIA_SUCCESS) {
        free(packed);
        __atomic_add_fetch(&rec->dropped_frames, 1, __ATOMIC_RELAXED);
        (void)xmedia_vpss_release_ochn_frame(vpss_pipe, vpss_chn, &frame_info);
        return;
    }

    (void)xmedia_vpss_release_ochn_frame(vpss_pipe, vpss_chn, &frame_info);

    demo_health_note_vpss_frame(rec->ochn, frame_info.frame.width,
                                frame_info.frame.height);
    /* Ownership of packed transfers to queue (or freed on drop). */
    (void)sample_vpss_record_enqueue_packed(rec, packed, frame_bytes,
                                            frame_info.frame.width,
                                            frame_info.frame.height);
}

static xmedia_void *sample_vpss_record_capture_proc(xmedia_void *arg)
{
    sample_vpss_yuv_capture *cap = (sample_vpss_yuv_capture *)arg;
    time_t last_status_time = 0;

    DEMO_LOG_I("SD capture mux thread start mode=sd_mux_v2");

    while (__atomic_load_n(&cap->running, __ATOMIC_ACQUIRE) == XMEDIA_TRUE) {
        xmedia_bool any_yuv;
        xmedia_bool venc_on;
        time_t now;

        sample_vpss_record_poll_control(&g_recorder_och0, &g_recorder_och1,
                                        &g_recorder_och2);

        any_yuv = sample_sd_any_yuv_enabled();
        venc_on = sample_sd_any_venc_enabled();

        if (any_yuv == XMEDIA_TRUE) {
            sample_vpss_record_capture_one(&g_recorder_och0, cap->vpss_pipe,
                                           cap->vpss_chn0);
            sample_vpss_record_capture_one(&g_recorder_och1, cap->vpss_pipe,
                                           cap->vpss_chn1);
            sample_vpss_record_capture_one(&g_recorder_och2, cap->vpss_pipe,
                                           cap->vpss_chn2);
        } else if (venc_on != XMEDIA_TRUE) {
            usleep(VPSS_YUV_RECORD_IDLE_SLEEP_US);
        } else {
            /* VENC dump runs in get-stream; only refresh status here. */
            usleep(VPSS_YUV_RECORD_IDLE_SLEEP_US);
        }

        now = time(XMEDIA_NULL);
        if ((any_yuv == XMEDIA_TRUE || venc_on == XMEDIA_TRUE) &&
            (last_status_time == 0 || (now - last_status_time) >= 1)) {
            last_status_time = now;
            sample_vpss_record_write_status(&g_recorder_och0, &g_recorder_och1,
                                            &g_recorder_och2);
        }
    }

    DEMO_LOG_I("VPSS YUV capture thread exit");
    return XMEDIA_NULL;
}

static xmedia_s32 sample_vpss_record_capture_start(xmedia_s32 vpss_pipe)
{
    sample_vpss_yuv_capture *cap = &g_vpss_record_capture;

    if (sample_vpss_record_queue_start() != XMEDIA_SUCCESS) {
        DEMO_LOG_E("start VPSS YUV writer queue failed");
        return XMEDIA_FAILURE;
    }

    memset(cap, 0, sizeof(*cap));
    cap->vpss_pipe = vpss_pipe;
    cap->vpss_chn0 = 0;
    cap->vpss_chn1 = 1;
    cap->vpss_chn2 = 2;
    __atomic_store_n(&cap->running, XMEDIA_TRUE, __ATOMIC_RELEASE);

    if (pthread_create(&cap->thread, XMEDIA_NULL,
                       sample_vpss_record_capture_proc, cap) != 0) {
        __atomic_store_n(&cap->running, XMEDIA_FALSE, __ATOMIC_RELEASE);
        sample_vpss_record_queue_stop();
        DEMO_LOG_E("start VPSS YUV capture thread failed");
        return XMEDIA_FAILURE;
    }
    (void)pthread_setname_np(cap->thread, "yuv_rec_cap");
    return XMEDIA_SUCCESS;
}

static void sample_vpss_record_capture_stop(void)
{
    sample_vpss_yuv_capture *cap = &g_vpss_record_capture;

    if (__atomic_exchange_n(&cap->running, XMEDIA_FALSE, __ATOMIC_ACQ_REL) ==
        XMEDIA_TRUE) {
        pthread_join(cap->thread, XMEDIA_NULL);
    }
    sample_vpss_record_queue_stop();
}

static xmedia_bool is_show_lane = XMEDIA_TRUE;
static xmedia_s32 g_svp_handle = -1;
static xmedia_s32 g_svp_second_handle = -1;
static xmedia_s32 g_svp_multi_handle[MAX_HANDLE_NUM] = {-1};
xmedia_bool g_svp_start_flag = XMEDIA_FALSE;
pthread_t g_svp_thread;
static pthread_t g_venc_pid;
static venc_get_stream_para venc_stream_para;
static sample_comm_sensor_type sample_venc_sensor_type[MAX_SENSOR_NUM] = {
    SENSOR0_TYPE,SENSOR1_TYPE,SENSOR2_TYPE,SENSOR3_TYPE,SENSOR4_TYPE
};

// 车牌保存的文件名
static FILE *g_lpr_file;
static save_picture_name g_save_picture_name;
capability_set_config_s g_config;

capability_set_config_s g_adas_config;

#define main sample_ainr_main
#include "../ainr/sample_ainr.c"
#undef main

#define main sample_vdec_main
#include "../vdec/sample_vdec.c"
#undef main

xmedia_s32 app_liveserver_send_stream_data(xcam_handle venc_handle, xmedia_payload_type payload_type,
    xmedia_venc_stream *stream)
{
    xcam_livestream_rtsp_data rtsp_data;
    xcam_bool is_key_frame = XCAM_FALSE;
    xmedia_venc_data_type data_type;
    xmedia_s32 ret;
    xmedia_u64 cur_pts = 0;
    xmedia_u64 stream_bytes = 0;

    if (xcam_liveserver_is_init() == XCAM_FALSE) {
        return XCAM_LIVESERVER_ERR_NOT_INIT;
    }

    //data_type = stream->pack[stream->pack_count - 1].data_type;
    data_type = stream->pack[0].data_type;
    if (payload_type == PT_H265) {
    #if 1
        is_key_frame = ((data_type.h265e_type == H265E_NALU_VPS)
            || (data_type.h265e_type == H265E_NALU_ISLICE)) ? XMEDIA_TRUE : XMEDIA_FALSE;
    #else
        is_key_frame = ((0x00 == stream->pack[stream->pack_count - 1].vir_addr[0]) &&
                        (0x00 == stream->pack[stream->pack_count - 1].vir_addr[1]) &&
                        (0x01 == stream->pack[stream->pack_count - 1].vir_addr[2]) &&
                        (0x14 == ((stream->pack[stream->pack_count - 1].vir_addr[3] >> 0x01) & 0x3f)));
    #endif
    } else if (payload_type == PT_H264) {
        is_key_frame = ((data_type.h264e_type == H264E_NALU_IDRSLICE)
            || (data_type.h264e_type == H264E_NALU_ISLICE)
            || (data_type.h264e_type == H264E_NALU_SPS)) ? XMEDIA_TRUE : XMEDIA_FALSE;
    }

    xmedia_sys_get_cur_pts(&cur_pts);
    rtsp_data.pts_us = cur_pts;
    rtsp_data.seq_num = stream->seq;
    rtsp_data.is_key_frame = is_key_frame;
    rtsp_data.block_cnt = stream->pack_count;
    for (xcam_u32 idx = 0; idx < stream->pack_count; ++idx) {
        rtsp_data.data_ptr[idx] = stream->pack[idx].vir_addr;
        rtsp_data.data_len[idx] = stream->pack[idx].len;
        stream_bytes += stream->pack[idx].len;
    }

    ret = xcam_liveserver_send_video_data(venc_handle, &rtsp_data);
    if (ret != XCAM_SUCCESS) {
        demo_health_note_rtsp_fail(ret);
    } else {
        unsigned long long pack_pts = stream->pack[0].pts;
        demo_health_note_rtsp_stream(venc_handle, stream_bytes);
        if (pack_pts > 0 && cur_pts >= pack_pts) {
            demo_health_note_rtsp_latency((int)venc_handle, cur_pts - pack_pts);
        }
        demo_health_note_thread_alive(DEMO_HEALTH_THR_VENC);
    }

    return ret;
}

xmedia_s32 sample_venc_save_stream(FILE* pFd, xmedia_venc_stream* pstStream)
{
    xmedia_s32 i;

    for (i = 0; i < pstStream->pack_count; i++) {
        fwrite(pstStream->pack[i].vir_addr + pstStream->pack[i].offset,
               pstStream->pack[i].len - pstStream->pack[i].offset, 1, pFd);
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_venc_sys_init(sample_sys_config *sys_config)
{
    xmedia_s32 ret = 0;

    ret = sample_comm_sys_init(sys_config);
    if(ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_comm_sys_init failed!\n");
        return ret;
    }

    //in online-online mode,vi and vpss must be reset at the same time
    ret = sample_comm_vi_init();
    if(ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_comm_vi_init failed!\n");
        return ret;
    }

    ret = sample_comm_vpss_init();
    if(ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_comm_vpss_init failed!\n");
        return ret;
    }

    ret = sample_comm_venc_init();
    if(ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_comm_venc_init failed!\n");
        return ret;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_venc_stop_get_stream(void)
{
    if (XMEDIA_TRUE == venc_stream_para.thread_start) {
        venc_stream_para.thread_start = XMEDIA_FALSE;

        if (g_venc_pid > 0) {
            pthread_join(g_venc_pid, 0);
        }
    }
    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_venc_exit(xmedia_void)
{
    sample_venc_stop_get_stream();
    xmedia_venc_exit();
    return XMEDIA_SUCCESS;
}

xmedia_void venc_sys_exit(void)
{
    sample_venc_exit();
    sample_comm_vpss_exit();
    sample_comm_vi_exit();
    sample_comm_sys_exit();
}

xmedia_void sample_venc_handle_sig(xmedia_s32 signo)
{
    if (SIGINT == signo || SIGTSTP == signo || SIGTERM == signo) {
        DEMO_LOG_W("signal %d received, shutting down", signo);
        demo_health_log_deinit();
        venc_sys_exit();
        SAMPLE_PRT("\033[0;31mprogram exit abnormally!\033[0;39m\n");
    }

    exit(0);
}

xmedia_void* sample_svp_proc(xmedia_void* p)
{
    xmedia_s32 ret;
    xmedia_s32 vpss_pipe = 0;
    xmedia_s32 vpss_chn = 1,vpss_chn_big = 2;
    xmedia_s32 venc_chn = 1, venc_chn_big = 2;
    xmedia_s32 venc_picture_chn = 3;
    xmedia_s32 milli_sec = 20000;
    // xmedia_svp_input_image svp_src_img;
    // xmedia_svp_input_image svp_src_img_big;
    xmedia_video_frame_info video_frame,video_frame_big;
    sample_ai_configs *ai_ex_configs = (sample_ai_configs *)p;
    xmedia_u64 small_phy = 0;
    // xmedia_u32 small_stride = 0;
    // xmedia_u32 small_len = 0;
    xmedia_void *small_vir = XMEDIA_NULL;
    xmedia_u8 *small_tmp_buf = XMEDIA_NULL;
    // xmedia_video_frame_info resized_frame;
    xmedia_bool has_small_resized = XMEDIA_FALSE;
    xmedia_u32 file_height;
    xmedia_u32 file_width;
    xmedia_u32 big_height = 1080;
    xmedia_u32 big_width = 1920;
    xmedia_u32 config_yuv_height = 0;
    xmedia_u32 config_yuv_width = 0;
    xmedia_u32 image_size;
    xmedia_u32 big_image_size = big_height * big_width * 3 / 2;
    xmedia_u8* data_yuv = XMEDIA_NULL;
    xmedia_char filePath[512];
    DIR *dir = XMEDIA_NULL;
    struct video_decoder* v_decoder = NULL;
    xmedia_s32 target_num = 0;
    xmedia_svp_task_input task_input;

    SAMPLE_PRT("svp_proc input_type : %d\n", ai_ex_configs->input_type);
    DEMO_LOG_I("svp thread enter input_type=%d detect_type=%d",
               ai_ex_configs->input_type, ai_ex_configs->detect_type);
    if (ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_PERSON_NMV_720P_RCNN) {
        file_height = 720;
        file_width = 1280;
    } else if (ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_BARREL ||
               ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_SQ_ADAS) {
        file_height = 640;
        file_width = 640;
    } else {
        file_height = 360;
        file_width = 640;
    }
    
    image_size = file_height * file_width * 3 / 2;

    if (ai_ex_configs->input_type == SAMPLE_AI_INPUT_TYPE_JPEG ||
        ai_ex_configs->input_type == SAMPLE_AI_INPUT_TYPE_YUV) {
        dir = opendir(ai_ex_configs->input_path);
        if (dir == XMEDIA_NULL) {
            SAMPLE_PRT("opendir %s failed\n",ai_ex_configs->input_path);
            g_svp_start_flag = XMEDIA_FALSE;
            return XMEDIA_NULL;
        }
        if (ai_ex_configs->input_type == SAMPLE_AI_INPUT_TYPE_YUV) {
            config_yuv_height = ai_ex_configs->input_image_h;
            config_yuv_width = ai_ex_configs->input_image_w;
            if (config_yuv_height % 2 == 1 || config_yuv_width % 2 == 1) {
                SAMPLE_PRT("yuv_height or uv_width error, yuv_height : %d yuv_width : %d\n",
                config_yuv_height, config_yuv_width);
                closedir(dir);
                g_svp_start_flag = XMEDIA_FALSE;
                return XMEDIA_NULL;
           }
           data_yuv = (xmedia_u8*)malloc(config_yuv_height * config_yuv_width * 3 / 2);
        }
    }

    if (ai_ex_configs->input_type == SAMPLE_AI_INPUT_TYPE_VIDEO) {
        v_decoder = (struct video_decoder*)calloc(1, sizeof(struct video_decoder));
        ret = video_decode_init(ai_ex_configs->input_path, v_decoder, ai_ex_configs, file_height, file_width);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("video_decode_init failed\n");
            g_svp_start_flag = XMEDIA_FALSE;
        }
    }

    xmedia_u8 *data_tmp = (xmedia_u8 *)malloc(image_size  * sizeof(xmedia_u8));
    xmedia_u8 *data_big_tmp = (xmedia_u8 *)malloc(big_image_size  * sizeof(xmedia_u8));

#if VPSS_YUV_RECORD_ENABLE
    (void)mkdir(VPSS_YUV_RECORD_DIR, 0755);
    (void)unlink(VPSS_YUV_RECORD_CTRL_PATH);
    sample_vpss_record_set_skip_interval(VPSS_YUV_RECORD_SKIP_INTERVAL_DEFAULT);
    if (sample_vpss_record_capture_start(vpss_pipe) != XMEDIA_SUCCESS) {
        DEMO_LOG_E("start VPSS YUV capture thread failed");
    }
    sample_vpss_record_write_status(&g_recorder_och0, &g_recorder_och1, &g_recorder_och2);
    DEMO_LOG_I("SD mux ready mode=sd_mux_v2 skip=%u ctrl=%s",
               sample_vpss_record_get_skip_interval(), VPSS_YUV_RECORD_CTRL_PATH);
#endif

    while (g_svp_start_flag == XMEDIA_TRUE) {
#if RAW_SAVE_ENABLE
        raw_save_poll_control();
#endif
        struct timespec ts_acq_begin, ts_acq_done, ts_npu_done, ts_send_done, ts_release_done;
        xmedia_u64 frame_pts_us = 0;
        xmedia_u64 sys_pts_us = 0;
        unsigned long long acquire_us = 0;
        unsigned long long npu_us = 0;
        unsigned long long send_us = 0;
        unsigned long long hold_us = 0;
        unsigned long long frame_age_us = 0;

        clock_gettime(CLOCK_MONOTONIC, &ts_acq_begin);
        ret = xmedia_vpss_acquire_ochn_frame(vpss_pipe, vpss_chn, &video_frame, milli_sec);
        if (XMEDIA_SUCCESS != ret) {
            demo_health_note_vpss_fail(ret);
            continue;
        }
        demo_health_note_vpss_frame(vpss_chn, video_frame.frame.width,
                                    video_frame.frame.height);
        ret = xmedia_vpss_acquire_ochn_frame(vpss_pipe, vpss_chn_big, &video_frame_big, milli_sec);
        if (XMEDIA_SUCCESS != ret) {
            demo_health_note_vpss_fail(ret);
            (void)xmedia_vpss_release_ochn_frame(vpss_pipe, vpss_chn, &video_frame);
            continue;
        }
        clock_gettime(CLOCK_MONOTONIC, &ts_acq_done);
        acquire_us = sample_timespec_diff_us(&ts_acq_done, &ts_acq_begin);
        demo_health_note_pipe_stage(DEMO_HEALTH_PIPE_VPSS_ACQUIRE, acquire_us);
        demo_health_note_vpss_frame(vpss_chn_big, video_frame_big.frame.width,
                                    video_frame_big.frame.height);

        frame_pts_us = video_frame.frame.pts;
        if (ai_ex_configs->input_type == SAMPLE_AI_INPUT_TYPE_SENSOR) {
            xmedia_sys_get_cur_pts(&sys_pts_us);
            if (frame_pts_us > 0 && sys_pts_us >= frame_pts_us) {
                frame_age_us = sys_pts_us - frame_pts_us;
            }
        }

        if (ai_ex_configs->input_type == SAMPLE_AI_INPUT_TYPE_JPEG ||
            ai_ex_configs->input_type == SAMPLE_AI_INPUT_TYPE_YUV) {
            if (ai_ex_configs->start_num <= ai_ex_configs->end_num) {
                // 构建文件路径
                snprintf(filePath, sizeof(filePath), "%s/%s_%0*d.%s", ai_ex_configs->input_path, ai_ex_configs->prefix,
                    ai_ex_configs->padding_width, ai_ex_configs->start_num, ai_ex_configs->extension);
                ai_ex_configs->start_num++;

                // 如果文件不存在
                if (access(filePath, F_OK) != 0) {
                    SAMPLE_PRT("%s file does not exist, continue!\n", filePath);
                    ret = xmedia_vpss_release_ochn_frame(vpss_pipe, vpss_chn, &video_frame);
                    ret = xmedia_vpss_release_ochn_frame(vpss_pipe, vpss_chn_big, &video_frame_big);
                    if (ret != XMEDIA_SUCCESS) {
                        SAMPLE_PRT("xmedia_vpss_release_ochn_frame failed with %#x!\n", ret);
                    }
                    continue;
                }
                if(ai_ex_configs->input_type == SAMPLE_AI_INPUT_TYPE_JPEG) {
                    memset((xmedia_void *)data_tmp, 0, image_size * sizeof(xmedia_u8));
                    jpeg_to_yuv_mt(filePath, data_tmp, data_big_tmp, ai_ex_configs, file_height, file_width);
                } else {
                    get_input_one_data(data_yuv, config_yuv_width, config_yuv_height, filePath);
                    sample_yuv_resize(data_yuv, config_yuv_width, config_yuv_height, data_tmp,
                        data_big_tmp, ai_ex_configs);
                }
                if (ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_RECOGNITION) {
                    const xmedia_char *json = "./model/face.json";
                    read_json1(json, filePath, ai_ex_configs->person_name);
                }
            } else {
                closedir(dir);
                ret = xmedia_vpss_release_ochn_frame(vpss_pipe, vpss_chn, &video_frame);
                ret = xmedia_vpss_release_ochn_frame(vpss_pipe, vpss_chn_big, &video_frame_big);
                if (ret != XMEDIA_SUCCESS) {
                    SAMPLE_PRT("xmedia_vpss_release_ochn_frame failed with %#x!\n", ret);
                }
                SAMPLE_PRT("please input q to quit!\n");
                break;
            }
        }

        if (ai_ex_configs->input_type == SAMPLE_AI_INPUT_TYPE_VIDEO) {
            ret = video_decoder_process(data_tmp, data_big_tmp, v_decoder, ai_ex_configs, &g_svp_start_flag,
                                        file_height, file_width);
            if (ret != XMEDIA_SUCCESS) {
                SAMPLE_PRT("video_decoder_process failed with %#x!\n", ret);
                ret = xmedia_vpss_release_ochn_frame(vpss_pipe, vpss_chn, &video_frame);
                ret = xmedia_vpss_release_ochn_frame(vpss_pipe, vpss_chn_big, &video_frame_big);
                if (ret != XMEDIA_SUCCESS) {
                    SAMPLE_PRT("xmedia_vpss_release_ochn_frame failed with %#x!\n", ret);
                }
                SAMPLE_PRT("please input q to quit!\n");
                break;
            }
        }

        // svp_src_img.frame = &video_frame;
        // svp_src_img_big.frame = &video_frame_big;
        task_input.frame_num = 2;
        xmedia_video_frame_info frame_info[2];
        frame_info[0] = video_frame;
        /* by default use big frame as second frame */
        frame_info[1] = video_frame_big;
        task_input.frame = frame_info;

        if(ai_ex_configs->input_type != SAMPLE_AI_INPUT_TYPE_SENSOR) {
            xmedia_void *p_yuv_data =
                (xmedia_void*)xmedia_mmz_map(video_frame.frame.addr.y_head_phy_addr,
                                             file_width * file_height * 3 / 2, XMEDIA_FALSE);
            memcpy(p_yuv_data, (void *)data_tmp,file_width * file_height * 3 / 2);
#if 0
            // 保存yuv图像
            FILE *fp_yuv = fopen("save_yuv.bin","wb");
            if (fp_yuv == NULL) {
                SVP_TRACE(MODULE_DBG_ERR, "open file fail! \n");
            }
            fwrite((void*)p_yuv_data, 640*360*3/2, 1, fp_yuv);
            fclose(fp_yuv);
#endif
            xmedia_mmz_unmap(p_yuv_data);
            xmedia_void *p_yuv_data_big =
                (xmedia_void*)xmedia_mmz_map(video_frame_big.frame.addr.y_head_phy_addr, 1920*1080*3/2, XMEDIA_FALSE);
            memcpy(p_yuv_data_big, (void *)data_big_tmp,1920*1080*3/2);
            xmedia_mmz_unmap(p_yuv_data_big);

                /* For SQ_ADAS we keep the original flow: small stream (video_frame)
                 * is 640x640 for YOLO, and `adas_task.c` will internally resize
                 * `small_frame` to lane model input (SVP_LANE_INPUT_* constants)
                 * and use the big stream (video_frame_big) for plate/roi operations.
                 * No extra temporary MMZ frame is created here to avoid breaking
                 * expectations in `adas_task.c` (frame_info[1] must remain big frame).
                 */
        }

        target_num = 0;
        {
            struct timespec ts_npu_begin;
            clock_gettime(CLOCK_MONOTONIC, &ts_npu_begin);
            if (ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_SQ_ADAS) {
                ret = sq_adas_process(g_svp_handle, &task_input, &target_num, is_show_lane);
            } else if (ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_SQ_ISP) {
                ret = XMEDIA_SUCCESS;
            } else if (ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_SQ_AI_ISP) {
                ret = sq_ai_isp_process(g_svp_handle, &task_input, &target_num);
            }
            clock_gettime(CLOCK_MONOTONIC, &ts_npu_done);
            npu_us = sample_timespec_diff_us(&ts_npu_done, &ts_npu_begin);
            demo_health_note_pipe_stage(DEMO_HEALTH_PIPE_NPU, npu_us);
        }
        if (ret == XMEDIA_SUCCESS &&
            (ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_SQ_ADAS ||
             ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_SQ_AI_ISP)) {
            demo_health_note_npu_frame((xmedia_u64)video_frame.frame.width *
                                       (xmedia_u64)video_frame.frame.height * 3ULL / 2ULL);
        }
        
       xmedia_s32 valid_frame_flag = 1;
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("sample process failed with %#x!\n", ret);
            demo_health_note_svp_fail(ret);
            g_svp_start_flag = XMEDIA_FALSE;
            valid_frame_flag = 0;
        } else if (ai_ex_configs->detect_type != SAMPLE_SVP_ALG_TYPE_SQ_ISP) {
            demo_health_note_svp_ok(target_num);
        }

        if (valid_frame_flag == 1) {
            struct timespec ts_send_begin, ts_send_one;
            xmedia_s32 ret1;
            xmedia_s32 ret2;
            unsigned long long send1_us;
            unsigned long long send2_us;
            xmedia_u64 now_pts = 0;

            clock_gettime(CLOCK_MONOTONIC, &ts_send_begin);
            ret1 = xmedia_venc_send_frame(venc_chn, &video_frame, milli_sec);
            clock_gettime(CLOCK_MONOTONIC, &ts_send_one);
            send1_us = sample_timespec_diff_us(&ts_send_one, &ts_send_begin);
            demo_health_note_soft_send(venc_chn, ret1 == XMEDIA_SUCCESS, send1_us);

            clock_gettime(CLOCK_MONOTONIC, &ts_send_begin);
            ret2 = xmedia_venc_send_frame(venc_chn_big, &video_frame_big, milli_sec);
            clock_gettime(CLOCK_MONOTONIC, &ts_send_done);
            send2_us = sample_timespec_diff_us(&ts_send_done, &ts_send_begin);
            demo_health_note_soft_send(venc_chn_big, ret2 == XMEDIA_SUCCESS, send2_us);
            send_us = send1_us + send2_us;
            demo_health_note_pipe_stage(DEMO_HEALTH_PIPE_VENC_SEND, send_us);

            if (ai_ex_configs->input_type == SAMPLE_AI_INPUT_TYPE_SENSOR) {
                xmedia_sys_get_cur_pts(&now_pts);
                if (frame_pts_us > 0 && now_pts >= frame_pts_us) {
                    demo_health_note_e2e(now_pts - frame_pts_us);
                }
            }

            ret = (ret1 != XMEDIA_SUCCESS) ? ret1 : ret2;
            if (ret != XMEDIA_SUCCESS) {
                SAMPLE_PRT("xmedia_venc_send_frame failed with %#x!\n", ret);
                demo_health_note_venc_send_fail(ret);
            }
            if (target_num > 0 && (ai_ex_configs->output_type & SAMPLE_AI_OUTPUT_TYPE_JPEG)) {
                ret = xmedia_venc_send_frame(venc_picture_chn, &video_frame, milli_sec);
                if (ret != XMEDIA_SUCCESS) {
                    SAMPLE_PRT("xmedia_venc_send_frame failed with %#x!\n", ret);
                    demo_health_note_venc_send_fail(ret);
                }
            }
        }

        ret = xmedia_vpss_release_ochn_frame(vpss_pipe, vpss_chn, &video_frame);
        ret = xmedia_vpss_release_ochn_frame(vpss_pipe, vpss_chn_big, &video_frame_big);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("xmedia_vpss_release_ochn_frame failed with %#x!\n", ret);
        }
        clock_gettime(CLOCK_MONOTONIC, &ts_release_done);
        hold_us = sample_timespec_diff_us(&ts_release_done, &ts_acq_begin);
        demo_health_note_pipe_stage(DEMO_HEALTH_PIPE_FRAME_HOLD, hold_us);
        if (ai_ex_configs->input_type == SAMPLE_AI_INPUT_TYPE_SENSOR) {
            demo_health_note_npu_timing(frame_pts_us, hold_us, npu_us, frame_age_us);
        }

        /* cleanup temporary resized small frame resources if created */
        if (has_small_resized) {
            if (small_vir) {
                xmedia_mmz_unmap(small_vir);
                small_vir = XMEDIA_NULL;
            }
            if (small_phy) {
                xmedia_mmz_free(small_phy);
                small_phy = 0;
            }
            if (small_tmp_buf) {
                free(small_tmp_buf);
                small_tmp_buf = XMEDIA_NULL;
            }
            has_small_resized = XMEDIA_FALSE;
        }

    }

    if (ai_ex_configs->input_type == SAMPLE_AI_INPUT_TYPE_YUV) {
        free(data_yuv);
        data_yuv = XMEDIA_NULL;
    }

    if (ai_ex_configs->input_type == SAMPLE_AI_INPUT_TYPE_VIDEO) {
        sws_freeContext(v_decoder->sws_context_big);
        sws_freeContext(v_decoder->sws_context);
        av_free(v_decoder->buffer);
        av_free(v_decoder->buffer_big);
        av_frame_free(&v_decoder->frame);
        av_frame_free(&v_decoder->frame_nv21);
        av_frame_free(&v_decoder->frame_nv21_big);
        av_packet_free(&v_decoder->packet);
        av_free(v_decoder->packet);
        avcodec_free_context(&v_decoder->codec_ctx);
        avformat_close_input(&v_decoder->format_ctx);
        free(v_decoder);
    }

    free(data_tmp);
    free(data_big_tmp);

#if VPSS_YUV_RECORD_ENABLE
    {
        xmedia_s32 ch;

        sample_vpss_record_set_enabled(&g_recorder_och0, XMEDIA_FALSE);
        sample_vpss_record_set_enabled(&g_recorder_och1, XMEDIA_FALSE);
        sample_vpss_record_set_enabled(&g_recorder_och2, XMEDIA_FALSE);
        for (ch = 0; ch < VENC_MAX_CHN_NUM; ch++) {
            sample_venc_sd_record_set_enabled_by_chn(ch, XMEDIA_FALSE);
        }
        sample_vpss_record_capture_stop();
        sample_vpss_record_write_status(&g_recorder_och0, &g_recorder_och1, &g_recorder_och2);
        xmedia_u64 total_venc_bytes = 0;
        for (ch = 0; ch < VENC_MAX_CHN_NUM; ch++) {
            total_venc_bytes += g_venc_sd_rec[ch].total_bytes;
        }
        DEMO_LOG_I("SD mux stopped och0_saved=%llu venc_bytes=%llu skip=%u",
                   g_recorder_och0.total_frames, total_venc_bytes,
                   sample_vpss_record_get_skip_interval());
    }
#endif

    DEMO_LOG_I("svp thread exit");
    SAMPLE_PRT("exit svp thread........\n");
    return NULL;

}

xmedia_s32 sample_svp_start(sample_svp_alg_type detect_type, sample_ai_configs *ai_ex_configs)
{
    xmedia_s32 ret;
    xmedia_svp_task_cfg task_cfg;
    // xmedia_svp_modules rcnn_modules[2] = {0};
    // xmedia_svp_rcnn_attr rcnn_attr;

    memset(g_svp_multi_handle, -1, sizeof(xmedia_s32) * MAX_HANDLE_NUM);

    ret = xmedia_svp_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("svp alg init error.\n");
        demo_health_stage("svp_init", 0, "xmedia_svp_init failed");
        return XMEDIA_FAILURE;
    }
    demo_health_stage("svp_init", 1, NULL);
    ai_ex_configs->detect_type = detect_type;

    if (detect_type == SAMPLE_SVP_ALG_TYPE_PERSON || detect_type == SAMPLE_SVP_ALG_TYPE_FACE) {
        ret = xmedia_venc_enable_svc(0, XMEDIA_TRUE);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("xmedia_venc_enable_svc fail.\n");
        }
    }

    switch (detect_type) {
 
        case SAMPLE_SVP_ALG_TYPE_SQ_ADAS:
            printf("YOLOv5 + ENET + LANE（SQ ADAS） init...\n");
            xmedia_svp_modules sq_adas_modules[3] = {0};

            sq_adas_modules[0].alg_type = XMEDIA_SVP_ALG_TYPE_OPEN_SOURCE;
            sq_adas_modules[0].load_mode = XMEDIA_SVP_MODEL_FILE;
            sq_adas_modules[0].format = XMEDIA_SVP_INPUTDATA_FORMAT_RGB888;
            sq_adas_modules[0].pathname = "./model/gnn_opensource_yolov5_detect_640x640_rgb888hwc_v0101_20250519.bin";

            sq_adas_modules[1].load_mode = XMEDIA_SVP_MODEL_FILE;
            sq_adas_modules[1].format = XMEDIA_SVP_INPUTDATA_FORMAT_RGB888;
            sq_adas_modules[1].pathname = "./model/gnn_laneline_detect_640x360_rgb888hwc_v0102_20250715.bin";

            {
                FILE *fp = NULL;
                fp = fopen(sq_adas_modules[0].pathname, "rb");
                if (fp == NULL) {
                    SAMPLE_PRT("sq_adas: YOLO model not found: %s\n", sq_adas_modules[0].pathname);
                    return XMEDIA_FAILURE;
                }
                fclose(fp);
                fp = fopen(sq_adas_modules[1].pathname, "rb");
                if (fp == NULL) {
                    SAMPLE_PRT("sq_adas: ENET model not found: %s\n", sq_adas_modules[1].pathname);
                    SAMPLE_PRT("sq_adas: ENET model is optional, continuing without ENET...\n");
                } else {
                    fclose(fp);
                }
            }

            task_cfg.module_num = 2;
            task_cfg.task_type = XMEDIA_SVP_TASK_TYPE_ADAS;
            task_cfg.modules = sq_adas_modules;
            ret = xmedia_svp_task_create(&g_svp_handle, task_cfg);
            if(ret != XMEDIA_SUCCESS) {
                SAMPLE_PRT("xmedia_svp_task_create error ret : %d\n", ret);
                xmedia_svp_uninit();
                return XMEDIA_FAILURE;
            }
            
            xmedia_svp_adas_attr adas_attr;
            if (ai_ex_configs->is_enable) {
                adas_attr.nmv_attr.detect_threshold = ai_ex_configs->detect_threshold;
                adas_attr.nmv_attr.iou_threshold = ai_ex_configs->iou_threshold;
                adas_attr.nmv_attr.max_target_num = ai_ex_configs->max_target_num;
                adas_attr.nmv_attr.classifier_threshold = ai_ex_configs->sample_classifier_thres;
            } else {
                adas_attr.nmv_attr.detect_threshold = 0.65f;
                adas_attr.nmv_attr.iou_threshold = 0.4f;
                adas_attr.nmv_attr.max_target_num = 10;
                adas_attr.nmv_attr.classifier_threshold = 0.01;
            }

            if (ai_ex_configs->is_enable) {
                adas_attr.bytetracker_attr.enable = ai_ex_configs->byte_tracker_enable;
                adas_attr.bytetracker_attr.high_score_thres = ai_ex_configs->high_score_thres;
                adas_attr.bytetracker_attr.activated_tracker_thres = ai_ex_configs->activated_tracker_thres;
                adas_attr.bytetracker_attr.tracked_tracker_thres = ai_ex_configs->tracked_tracker_thres;
                adas_attr.bytetracker_attr.unactivated_tracker_thres = ai_ex_configs->unactivated_tracker_thres;
                adas_attr.bytetracker_attr.track_age_thres = ai_ex_configs->track_age_thres;
            } else {
                adas_attr.bytetracker_attr.enable = XMEDIA_FALSE;
                adas_attr.bytetracker_attr.high_score_thres = 0.5f;
                adas_attr.bytetracker_attr.activated_tracker_thres = 0.1f;
                adas_attr.bytetracker_attr.tracked_tracker_thres = 0.1f;
                adas_attr.bytetracker_attr.unactivated_tracker_thres = 0.1f;
                adas_attr.bytetracker_attr.track_age_thres = 5;
            }
            
            ret = xmedia_svp_task_set_attr(g_svp_handle, &adas_attr);
            if(ret != XMEDIA_SUCCESS) {
                SAMPLE_PRT("xmedia_svp_task_set_attr error ret : %d\n", ret);
                xmedia_svp_uninit();
                return XMEDIA_FAILURE;
            }
            printf("YOLOv5 + LANE + ENET（SQ ADAS）init sucess!\n");
            demo_health_stage("svp_adas_model", 1, "yolo+lane ready");
            break;
        case SAMPLE_SVP_ALG_TYPE_SQ_ISP:
            printf("[sample_svp_start:]SQ ISP init, no load model...\n");

            break;
        case SAMPLE_SVP_ALG_TYPE_SQ_AI_ISP:
        {
            printf("Single model (YOLOv5) init for SQ_AI_ISP...\n");
            xmedia_svp_modules single_module;
            memset(&single_module, 0, sizeof(single_module));

            // 配置单个模型（根据您的模型文件路径和格式调整）
            single_module.alg_type = XMEDIA_SVP_ALG_TYPE_OPEN_SOURCE;
            single_module.load_mode = XMEDIA_SVP_MODEL_FILE;
            single_module.format = XMEDIA_SVP_INPUTDATA_FORMAT_RGB888; // 若模型要求 RGB，VPSS输出YUV需转换
            single_module.pathname = "./model/ai_isp.bin";    // 替换为实际模型路径

            // 检查模型文件是否存在
            FILE *fp = fopen(single_module.pathname, "rb");
            if (fp == NULL) {
                SAMPLE_PRT("SQ_AI_ISP model not found: %s\n", single_module.pathname);
                xmedia_svp_uninit();
                return XMEDIA_FAILURE;
            }
            fclose(fp);

            task_cfg.module_num = 1;
            task_cfg.task_type = XMEDIA_SVP_TASK_TYPE_AI_ISP; // 根据实际任务类型选择，这里需要单独实现
            task_cfg.modules = &single_module;
            ret = xmedia_svp_task_create(&g_svp_handle, task_cfg);
            if (ret != XMEDIA_SUCCESS) {
                SAMPLE_PRT("xmedia_svp_task_create for SQ_AI_ISP failed, ret=%d\n", ret);
                xmedia_svp_uninit();
                return XMEDIA_FAILURE;
            }

            xmedia_svp_ai_isp_attr ai_isp_attr;
            if (ai_ex_configs->is_enable) {
                ai_isp_attr.is_exist = XMEDIA_TRUE;
            } else {
                ai_isp_attr.is_exist = XMEDIA_FALSE;
            }
            ret = xmedia_svp_task_set_attr(g_svp_handle, &ai_isp_attr);
            if (ret != XMEDIA_SUCCESS) {
                SAMPLE_PRT("xmedia_svp_task_set_attr for SQ_AI_ISP failed, ret=%d\n", ret);
                xmedia_svp_uninit();
                return XMEDIA_FAILURE;
            }

            ret = xmedia_svp_task_set_attr(g_svp_handle, &adas_attr);
            if (ret != XMEDIA_SUCCESS) {
                SAMPLE_PRT("xmedia_svp_task_set_attr for SQ_AI_ISP failed, ret=%d\n", ret);
                xmedia_svp_uninit();
                return XMEDIA_FAILURE;
            }
            printf("Single model init success for SQ_AI_ISP!\n");
            demo_health_stage("svp_ai_isp_model", 1, "single model ready");
            break;
        }
        default :
            SAMPLE_PRT("set detect type failed! \n");
            break;
    }

    g_svp_start_flag = XMEDIA_TRUE;

    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_JOINABLE);
    pthread_attr_setstacksize(&attr, 1024*1024*2); // 设置2M栈空间大小
    pthread_create(&g_svp_thread, &attr, sample_svp_proc, ai_ex_configs);  // 在这个地方调用了sample_svp_proc，npu处理流程
    pthread_setname_np(g_svp_thread,"svp_pthread_t");
    demo_health_stage("svp_thread", 1, "sample_svp_proc started");

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_svp_stop(sample_ai_configs *ai_ex_configs)
{
    g_svp_start_flag = XMEDIA_FALSE;
    usleep(200000);

    if (ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_RECOGNITION) {
        xmedia_svp_fr_destroy(g_svp_handle);
        svp_deinit_database(ai_ex_configs->g_db_handle);
    } else if (ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_ATTRIBUTE) {
        xmedia_svp_fva_destroy(g_svp_handle);
    } else if (ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_AGE ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_MASK ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_GLASSES ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_GENDER) {
        xmedia_svp_fr_destroy(g_svp_handle);
    } else if (ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_LPR) {
        xmedia_svp_lpr_destroy(g_svp_handle);
        fclose(g_lpr_file);
    } else if (ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_VEHICLE_RECOGNITION) {
        xmedia_svp_vehicle_destroy(g_svp_handle);
    } else if (ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_GESTURE_RECOGNITION) {
        xmedia_svp_gesture_destroy(g_svp_handle);
    } else if (ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_PERSON_CAR_NMV) {
        for (xmedia_u8 i = 0; i < MAX_HANDLE_NUM; i++) {
            if (g_svp_multi_handle[i] != -1) {
                xmedia_svp_destroy(g_svp_multi_handle[i]);
                g_svp_multi_handle[i] = -1;
            }
        }
    } else if (ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_UAV_HOVER ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_DMS ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_AOV_PERSON ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_ADAS ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_PERSON_RCNN ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_CAR_RCNN ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_PET_RCNN ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_PERSON_NMV_RCNN ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_PERSON_NMV_720P_RCNN ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_SQ_AI_ISP ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_SQ_ISP ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_SQ_ADAS) {
        xmedia_svp_task_destroy(g_svp_handle);
    } else {
        xmedia_svp_destroy(g_svp_handle);
        if (ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_BOUNDARY &&
            ai_ex_configs->boundary_type == XMEDIA_SVP_CLASS_TYPE_PERSON_CAR_AND) {
            xmedia_svp_destroy(g_svp_second_handle);
        }
    }

    g_svp_handle = -1;
    g_svp_second_handle = -1;
    xmedia_svp_uninit();

    SAMPLE_PRT("svp_stop successfully!!! \n");

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_venc_start(sample_venc_config *venc_cfg)
{
    xmedia_s32 i;
    sample_venc_chn_info *chn_param = NULL;
    for (i = 0; i < VENC_MAX_CHN_NUM; i++) {
        chn_param = &venc_cfg->chn_info[i];

        if (chn_param->venc_en == XMEDIA_FALSE) {
            continue;
        }

        CHECK_RET(sample_comm_venc_create_chn(chn_param), "create venc chn");
        CHECK_RET(sample_comm_venc_start_chn(chn_param->venc_chn), "start venc chn");
    }

    return XMEDIA_SUCCESS;
}

xmedia_void* sample_venc_get_stream_proc(xmedia_void *pData)
{
    venc_get_stream_para *param = (venc_get_stream_para*)pData;
    xmedia_s32 chn_cnt = param->cnt;
    xmedia_s32 i;
    xmedia_s32 ret = XMEDIA_FAILURE;
    xmedia_venc_chn_attr venc_chn_attr;
    xmedia_payload_type payload_type[VENC_MAX_CHN_NUM];
    xmedia_char file_post_fix[VENC_MAX_CHN_NUM][10];

    xmedia_char file_name[VENC_MAX_CHN_NUM][512];
    xmedia_char file_stream_path[128];
    xmedia_char file_jpeg_path[128];
    FILE *file_ptr[VENC_MAX_CHN_NUM];

    struct timeval time_out;
    xmedia_venc_stream venc_stream;
    xmedia_venc_chn_status stat;
    xmedia_u32 picture_cnt[VENC_MAX_CHN_NUM] = {0};
    xmedia_u32 venc_mask = 0;

    if (chn_cnt >= VENC_MAX_CHN_NUM) {
        SAMPLE_PRT("input venc chn count invaild\n");
        return XMEDIA_NULL;
    }

    memset(file_stream_path, 0, 128);
    memset(file_jpeg_path, 0, 128);
    snprintf(file_stream_path, 128, "%s", param->save_stream_path);
    snprintf(file_jpeg_path, 128, "%s", param->save_jpeg_path);
    mkdir(file_stream_path, S_IRWXU|S_IRWXG|S_IRWXO);
    mkdir(file_jpeg_path, S_IRWXU|S_IRWXG|S_IRWXO);

    for (i = 0; i < chn_cnt; ++i) {
        if (param->venc_chn[i] < 0) {
            continue;
        }
        ret = xmedia_venc_get_chn_attr(param->venc_chn[i], &venc_chn_attr);
        if (XMEDIA_SUCCESS != ret) {
            SAMPLE_PRT("xmedia_venc_get_chn_attr chn[%d] failed with %#x!\n", param->venc_chn[i], ret);
            return XMEDIA_NULL;
        }

        payload_type[i] = venc_chn_attr.venc_attr.en_type;

        ret = sample_comm_venc_get_file_post_fix(payload_type[i], file_post_fix[i]);
        if (XMEDIA_SUCCESS != ret) {
            SAMPLE_PRT("sample_comm_venc_get_file_post_fix [%d] failed with %#x!\n", payload_type[i], ret);
            return XMEDIA_NULL;
        }

        if (param->save_stream == XMEDIA_TRUE) {
            if (PT_JPEG != payload_type[i]) {
                snprintf(file_name[i], 512, "%s/stream_chn%d%s", file_stream_path, i, file_post_fix[i]);
                file_ptr[i] = fopen(file_name[i], "wb");
                if (!file_ptr[i]) {
                    SAMPLE_PRT("open file %s failed!\n", file_name[i]);
                    return XMEDIA_NULL;
                }
                chmod(file_name[i], S_IRUSR|S_IWUSR|S_IRGRP|S_IROTH);
            } else if (param->save_jpeg) {
            }
        }
        venc_mask |= 1 << param->venc_chn[i];
    }

    while (param->thread_start) {
        time_out.tv_sec  = 2;
        time_out.tv_usec = 0;
        ret = xmedia_venc_select(venc_mask, &time_out);
        if (ret == XMEDIA_ERRCODE_INVALID_PARAM || ret == XMEDIA_FAILURE) {
            SAMPLE_PRT("select err\n");
            break;
        } else if (ret == XMEDIA_ERRCODE_TIMEOUT) {
            param->stream_timeout_cnt++;
            SAMPLE_PRT("get venc stream time out, continue. \n");
            demo_health_note_venc_timeout(param->stream_timeout_cnt);
            continue;
        }

        for (i = 0; i < chn_cnt; ++i) {
            if (param->venc_chn[i] < 0) {
                continue;
            }
            ret = xmedia_venc_query_status(param->venc_chn[i], &stat);
            if (XMEDIA_SUCCESS != ret) {
                SAMPLE_PRT("xmedia_venc_query_status chn[%d] failed with %#x!\n", i, ret);
                break;
            }

            if (0 == stat.cur_packs) {
                continue;
            } else if ((param->save_jpeg != XMEDIA_TRUE) && (payload_type[i] == PT_JPEG)) {
                continue;
            }

            memset(&venc_stream, 0, sizeof(venc_stream));
            venc_stream.pack = (xmedia_venc_pack*)malloc(sizeof(xmedia_venc_pack) * stat.cur_packs);
            if (XMEDIA_NULL == venc_stream.pack) {
                SAMPLE_PRT("malloc stream pack failed!\n");
                break;
            }

            venc_stream.pack_count = stat.cur_packs;
            ret = xmedia_venc_get_stream(param->venc_chn[i], &venc_stream, XMEDIA_TRUE);
            if (XMEDIA_SUCCESS != ret) {
                free(venc_stream.pack);
                venc_stream.pack = XMEDIA_NULL;
                xmedia_venc_release_stream(param->venc_chn[i], &venc_stream);
                SAMPLE_PRT("xmedia_venc_get_stream failed with %#x!\n", ret);
                break;
            }

            if ((param->save_jpeg == XMEDIA_TRUE) && (payload_type[i] == PT_JPEG)) {
                if (g_save_picture_name.target_num != 0) {
                    strcat(g_save_picture_name.save_name, file_post_fix[i]);
                    snprintf(file_name[i], 512, "%s/%d_%d%s", file_jpeg_path, picture_cnt[i],
                        g_save_picture_name.target_num, g_save_picture_name.save_name);
                } else {
                    snprintf(file_name[i], 512, "%s/snap%d_%d%s", file_jpeg_path, i, picture_cnt[i], file_post_fix[i]);
                }
                file_ptr[i] = fopen(file_name[i], "wb");
                if (!file_ptr[i]) {
                    SAMPLE_PRT("open file err!\n");
                    xmedia_venc_release_stream(param->venc_chn[i], &venc_stream);
                    return XMEDIA_NULL;
                }
                ret = sample_venc_save_stream(file_ptr[i], &venc_stream);
                if (XMEDIA_SUCCESS != ret) {
                    SAMPLE_PRT("save stream failed!\n");
                    free(venc_stream.pack);
                    venc_stream.pack = XMEDIA_NULL;
                    xmedia_venc_release_stream(param->venc_chn[i], &venc_stream);
                    break;
                }
                fclose(file_ptr[i]);
                picture_cnt[i]++;
            }

            if ((payload_type[i] == PT_H264) || (payload_type[i] == PT_H265)) {
                demo_health_note_thread_alive(DEMO_HEALTH_THR_VENC);
                app_liveserver_send_stream_data(i, payload_type[i], &venc_stream);
#if VPSS_YUV_RECORD_ENABLE
                /* Runtime SD dump (vencN=1); may run with YUV. */
                sample_venc_sd_record_on_stream(param->venc_chn[i],
                                                file_post_fix[i], &venc_stream);
#endif
            }

            if ((param->save_stream == XMEDIA_TRUE) && (PT_JPEG != payload_type[i])) {
                ret = sample_venc_save_stream(file_ptr[i], &venc_stream);
                if (XMEDIA_SUCCESS != ret) {
                    SAMPLE_PRT("save stream failed!\n");
                    free(venc_stream.pack);
                    venc_stream.pack = XMEDIA_NULL;
                    xmedia_venc_release_stream(param->venc_chn[i], &venc_stream);
                    break;
                }
            }

            ret = xmedia_venc_release_stream(param->venc_chn[i], &venc_stream);
            if (XMEDIA_SUCCESS != ret) {
                SAMPLE_PRT("xmedia_venc_release_stream failed!\n");
                free(venc_stream.pack);
                venc_stream.pack = XMEDIA_NULL;
                break;
            }

            free(venc_stream.pack);
            venc_stream.pack = XMEDIA_NULL;
        }
    }

    if (param->save_stream == XMEDIA_TRUE) {
        for (i = 0; i < chn_cnt; ++i) {
            if (param->venc_chn[i] < 0) {
                continue;
            }
            if (PT_JPEG != payload_type[i]) {
                fclose(file_ptr[i]);
            }
        }
    }

    return (xmedia_void*)XMEDIA_SUCCESS;
}
xmedia_s32 sample_venc_start_get_stream(xmedia_s32 venc_chn[], xmedia_s32 cnt, xmedia_bool save_stream,
    xmedia_bool save_jpeg, xmedia_char *save_stream_path,xmedia_char *save_jpeg_path)
{
    xmedia_u32 i;

    memset(&venc_stream_para, 0, sizeof(venc_stream_para));
    venc_stream_para.thread_start = XMEDIA_TRUE;
    venc_stream_para.cnt = cnt;
    for(i = 0; i < cnt; i++) {
        venc_stream_para.venc_chn[i] = venc_chn[i];
    }
    venc_stream_para.save_jpeg = save_jpeg;
    venc_stream_para.save_stream = save_stream;

    if (save_stream_path != NULL) {
        strcpy(venc_stream_para.save_stream_path, save_stream_path);
    }
    if (save_jpeg_path != NULL) {
        strcpy(venc_stream_para.save_jpeg_path, save_jpeg_path);
    }

    return pthread_create(&g_venc_pid, 0, sample_venc_get_stream_proc, (xmedia_void*)&venc_stream_para);
}

xmedia_s32 demo_vpss2_alloffline_h265_person_0(sample_svp_alg_type detect_type, sample_ai_configs *ai_ex_configs)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_s32 sensor_type = sample_venc_sensor_type[0];
    xmedia_u32 framerate = 0;
    xmedia_s32 blk_size = 0;
    vi_sensor_info sensor_info = {0};
    xmedia_video_size pic_size = {0};
    sample_comm_video_param video_param = {0};
    sample_sys_config sys_config = {0};
    sample_vi_config vi_config = {0};
    sample_isp_param isp_param = {0};
    xmedia_isp_config isp_config = {0};
    sample_vpss_config vpss_config = {0};
    xmedia_video_size vpss_ochn_size[VPSS_MAX_OCHN_NUM];
    sample_venc_config venc_config = {0};
    xmedia_payload_type payload_type[VENC_MAX_CHN_NUM] = { PT_H265, PT_H265, PT_H265, PT_JPEG };
    xmedia_venc_rc_mode rc_mode[VENC_MAX_CHN_NUM] = {VENC_RC_MODE_H265CBR, VENC_RC_MODE_H265CBR, VENC_RC_MODE_H265CBR};

    xmedia_u32 i;
    xmedia_s32 chnl = 0;
    xmedia_s32 vi_dev = 2;
    xmedia_s32 vi_pipe = 0;
    xmedia_s32 vi_chn = 0;
    xmedia_u32 sensor_clk_ch = 1;
    xmedia_u32 sensor_rst_ch = 1;
    xmedia_s32 vpss_pipe = 0;
    xmedia_s32 vpss_ichn = 0;
    xmedia_s32 vpss_ochn[3] = {0,1,2};
    xmedia_s32 venc_chn[4] = {0,1,2,3};
    xmedia_s32 venc_chn_cnt = 0;
    xmedia_bool venc_snap = XMEDIA_FALSE;
    xmedia_bool mirror = XMEDIA_FALSE;
    xmedia_bool flip = XMEDIA_FALSE;
    
    /* VO debug variables (declared here for scope across both if blocks) */
    xmedia_s32 vo_chn_num = 1;
    sample_comm_screen_type screen0_type = C3200B_EVB_BT656_1280X720_UYVY422;
    xmedia_s32 vo_dev = 0;
    xmedia_s32 vo_layer = vo_dev;
    xmedia_s32 vo_chn[1] = { 0 };
    sample_vo_config_input vo_input = { 0 };
    sample_vo_config vo_config = { 0 };

    if (g_config.vo_enable_debug) {
        vo_input.square_sort = vo_chn_num;
        vo_input.screen_type = screen0_type;
    }


    capability_set_init(); 
    get_capability_set(&g_config);   
    memcpy(&g_adas_config, &g_config, sizeof(capability_set_config_s));
    demo_health_stage("config", 1, "config_1221.ini loaded");

    printf("---jm  g_adas_config.is_load_lane_model=%d, g_adas_config.is_load_detect_model=%d, "
           "detect_run_period=%d, lane_run_period=%d\n",
           g_adas_config.is_load_lane_model, g_adas_config.is_load_detect_model,
           g_adas_config.detect_run_period, g_adas_config.lane_run_period);

    vi_dev = g_config.vi_dev;
    printf("---jm  g_config.vi_sensor_type=%d, g_config.vi_dev=%d, g_config.i2c_id=%d, g_config.sns_clk_id=%d, vi_dev=%d \n" , g_config.vi_sensor_type, g_config.vi_dev, g_config.i2c_id, g_config.sns_clk_id, vi_dev);
    if( g_config.vi_sensor_type == 0) 
    {
        sensor_type = OMNIVISION_OX03C10_MIPI_2M_30FPS_12BIT_BUILT_IN;
         printf("---jm OMNIVISION_OX03C10_MIPI_2M_30FPS_12BIT_BUILT_IN vi_sensor_type =%d \n",g_config.vi_sensor_type );
    }
    else if( g_config.vi_sensor_type == 1 ) 
    {
        sensor_type = SONY_imx728_MIPI_2M_30FPS_12BIT_BUILT_IN;
         printf("---jm SONY_imx728_MIPI_2M_30FPS_12BIT_BUILT_IN vi_sensor_type =%d \n",g_config.vi_sensor_type );
    }
    else if( g_config.vi_sensor_type == 2 )  //sc530ai
    {
       sensor_type = SMART_SC530AI_MIPI_5M_2L_30FPS_10BIT;
        printf("---jm SMART_SC530AI_MIPI_5M_2L_30FPS_10BIT vi_sensor_type =%d \n",g_config.vi_sensor_type );
    }
    else if( g_config.vi_sensor_type == 3 )  //sc465
    {
       sensor_type = SMART_SC465SL_MIPI_4M_4LANE_30FPS_12BIT;
        printf("---jm SMART_SC465SL_MIPI_4M_4LANE_30FPS_12BIT vi_sensor_type =%d \n",g_config.vi_sensor_type );
    }
    else if( g_config.vi_sensor_type == 4 )  //sc450
    {
       sensor_type = SMART_SC450AI_MIPI_4M_30FPS_10BIT;
        printf("---jm SMART_SC450AI_MIPI_4M_30FPS_10BIT vi_sensor_type =%d \n",g_config.vi_sensor_type );
    }

    video_param.video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    video_param.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    video_param.data_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    video_param.compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;

    sample_comm_vi_get_sensor_info(sensor_type, &sensor_info);
    sample_comm_vi_get_framerate_by_sensor(sensor_type,&framerate);

    vpss_ochn_size[0].width = sensor_info.width;
    vpss_ochn_size[0].height = sensor_info.height;
    if (detect_type == SAMPLE_SVP_ALG_TYPE_BARREL) {
        vpss_ochn_size[1].width = 640;
        vpss_ochn_size[1].height = 640;
    } else if (detect_type == SAMPLE_SVP_ALG_TYPE_SQ_ADAS) {
        vpss_ochn_size[1].width = 640;
        vpss_ochn_size[1].height = 640; // YOLOv5需要640x640，车道线检测会自己resize
    } else if (detect_type == SAMPLE_SVP_ALG_TYPE_PERSON_NMV_720P_RCNN) {
        vpss_ochn_size[1].width = 1280;
        vpss_ochn_size[1].height = 720;
    } else if (detect_type == SAMPLE_SVP_ALG_TYPE_SQ_AI_ISP) {
        vpss_ochn_size[1].width = 640;   // 模型输入宽度
        vpss_ochn_size[1].height = 640;  // 模型输入高度
    } else {
        vpss_ochn_size[1].width = 640;
        vpss_ochn_size[1].height = 360;
    }
    vpss_ochn_size[2].width = 1920;
    vpss_ochn_size[2].height = 1080;

    //sys init
    sys_config.sys_conf.pipe_mode[0].vicap_viproc_mode = XMEDIA_WORK_MODE_OFFLINE;
    sys_config.sys_conf.pipe_mode[0].viproc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;
    sys_config.sys_conf.pipe_mode[0].gdc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;
    sys_config.vb_conf.max_pool_cnt = 20;

    pic_size.width = sensor_info.width;
    pic_size.height = sensor_info.height;

    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param.video_fmt, sensor_info.pixel_format,
                                                sensor_info.bit_width,video_param.compress_mode);
    sys_config.vb_conf.common_pool[0].block_size = blk_size;
    sys_config.vb_conf.common_pool[0].block_cnt  = 6;

    blk_size = sample_comm_sys_get_buffer_size(vpss_ochn_size[0], video_param.video_fmt, video_param.pixel_fmt,
                                                video_param.data_width,video_param.compress_mode);
    sys_config.vb_conf.common_pool[1].block_size = blk_size;
    sys_config.vb_conf.common_pool[1].block_cnt  = 4;

    blk_size = sample_comm_sys_get_buffer_size(vpss_ochn_size[1], video_param.video_fmt, video_param.pixel_fmt,
                                                video_param.data_width,video_param.compress_mode);
    sys_config.vb_conf.common_pool[2].block_size = blk_size;
    sys_config.vb_conf.common_pool[2].block_cnt  = 4;

    blk_size = sample_comm_sys_get_buffer_size(vpss_ochn_size[2], video_param.video_fmt, video_param.pixel_fmt,
                                                video_param.data_width,video_param.compress_mode);
    sys_config.vb_conf.common_pool[3].block_size = blk_size;
    sys_config.vb_conf.common_pool[3].block_cnt  = 4;

    sys_config.vb_conf.supplement_config = (1 << 0) | (1 << 1);

    ret = sample_venc_sys_init(&sys_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sys init failed !\n");
        demo_health_stage("sys_init", 0, "sample_venc_sys_init failed");
        return ret;
    }
    demo_health_stage("sys_init", 1, NULL);

    vi_config.dev_info[vi_dev].dev_en = XMEDIA_TRUE;
    vi_config.dev_info[vi_dev].dev_no = vi_dev;
    vi_config.dev_info[vi_dev].sensor_type = sensor_type;
    vi_config.dev_info[vi_dev].i2c_id = g_adas_config.i2c_id;
    vi_config.dev_info[vi_dev].sns_clk_id = g_adas_config.sns_clk_id;
    
    vi_config.pipe_info[vi_pipe].pipe_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe].pipe_no = vi_pipe;
    vi_config.pipe_info[vi_pipe].chn_info[vi_chn].chn_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe].chn_info[vi_chn].chn_no = vi_chn;
    vi_config.dev_bind_pipe[vi_dev].pipe[0] = vi_pipe;
    vi_config.dev_bind_pipe[vi_dev].pipe[1] = -1;


    isp_config.fps = framerate;
    isp_config.mode_config.work_mode = XMEDIA_ISP_WORK_MODE_MASTER;
    isp_config.mode_config.master_mode.blend_stat_enable = XMEDIA_FALSE;
    isp_config.mode_config.master_mode.slave_num = 0;
    isp_config.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_RAW;
    isp_config.size.height = sensor_info.height;
    isp_config.size.width = sensor_info.width;

    // isp init with XMEDIA_VIDEO_BAYER_FMT_GRBG
    isp_config.wdr_mode = sensor_info.wdr_mode;
    isp_config.bayer_fmt = XMEDIA_VIDEO_BAYER_FMT_RGGB;
    // isp init
    isp_param.pipe[0] = vi_pipe;
    isp_param.isp_info[0].isp_pipe_en = XMEDIA_TRUE;
    isp_param.isp_info[0].isp_sensor_en = XMEDIA_TRUE;
    isp_param.isp_info[0].sensor_type = sensor_type;
    isp_param.isp_info[0].sns_clk_ch = sensor_clk_ch;
    isp_param.isp_info[0].sns_rst_ch = sensor_rst_ch;
    isp_param.isp_info[0].mirror = mirror;
    isp_param.isp_info[0].flip = flip;
    memcpy(&(isp_param.isp_info[0].isp_config),&isp_config, sizeof(xmedia_isp_config));

    // isp init
    ret = sample_comm_isp_init(&isp_param, &vi_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("isp init failed!\n");
        demo_health_stage("isp_init", 0, NULL);
        goto exit0;
    }
    demo_health_stage("isp_init", 1, NULL);

    // vi init
    ret = sample_comm_vi_start(&vi_config, &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("start vi failed!\n");
        demo_health_stage("vi_start", 0, NULL);
        goto exit1;
    }
    demo_health_stage("vi_start", 1, NULL);

   // isp start
   ret = sample_comm_isp_start(&isp_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("start isp failed!\n");
        demo_health_stage("isp_start", 0, NULL);
        goto exit2;
    }
    demo_health_stage("isp_start", 1, NULL);

    // vpss init
    pic_size.width = sensor_info.width;
    pic_size.height = sensor_info.height;
    ret = sample_comm_vpss_get_default_pipe_cfg(&vpss_config.pipe_info[0].pipe_config, pic_size, &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        goto exit2;
    }

    vpss_config.pipe_info[vpss_pipe].pipe_en = XMEDIA_TRUE;
    vpss_config.pipe_info[vpss_pipe].pipe_no = vpss_pipe;

    chnl = vpss_ochn[0];
    vpss_config.pipe_info[vpss_pipe].chn_info[chnl].chn_en = XMEDIA_TRUE;
    vpss_config.pipe_info[vpss_pipe].chn_info[chnl].chn_no = vpss_ochn[0];
    ret = sample_comm_vpss_get_default_ochn_cfg(&vpss_config.pipe_info[vpss_pipe].chn_info[chnl].chn_config,
        vpss_ochn_size[0], &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        goto exit2;
    }

    chnl = vpss_ochn[1];
    vpss_config.pipe_info[vpss_pipe].chn_info[chnl].chn_en = XMEDIA_TRUE;
    vpss_config.pipe_info[vpss_pipe].chn_info[chnl].chn_no = vpss_ochn[1];
    ret = sample_comm_vpss_get_default_ochn_cfg(&vpss_config.pipe_info[vpss_pipe].chn_info[chnl].chn_config,
        vpss_ochn_size[1],&video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        goto exit2;
    }

    chnl = vpss_ochn[2];
    vpss_config.pipe_info[vpss_pipe].chn_info[chnl].chn_en = XMEDIA_TRUE;
    vpss_config.pipe_info[vpss_pipe].chn_info[chnl].chn_no = vpss_ochn[2];
    ret = sample_comm_vpss_get_default_ochn_cfg(&vpss_config.pipe_info[vpss_pipe].chn_info[chnl].chn_config,
        vpss_ochn_size[2],&video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        goto exit2;
    }



    ret = sample_comm_vpss_start(&vpss_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vpss start failed !\n");
        demo_health_stage("vpss_start", 0, NULL);
        goto exit2;
    }
    demo_health_stage("vpss_start", 1, NULL);


    ret = sample_comm_sys_vi_bind_vpss(vi_pipe, vi_chn, vpss_pipe, vpss_ichn);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vi bind vpss failed !\n");
        demo_health_stage("vi_bind_vpss", 0, NULL);
        goto exit3;
    }
    demo_health_stage("vi_bind_vpss", 1, NULL);   
#if RAW_SAVE_ENABLE
    raw_save_init(vi_pipe, RAW_SAVE_DIR, 0);
    printf("[raw_save] initialized dir=%s (disabled by default, use ctrl to enable)\n", RAW_SAVE_DIR);
#else
    printf("[raw_save] disabled (RAW_SAVE_ENABLE=0)\n");
#endif





	if (g_config.vo_enable_debug) {
        xmedia_vo_init();


        // vo init
        ret = sample_comm_vo_get_default_config(vo_input, &vo_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("get vo default config failed !\n");
            goto exit4;
        }
        printf("-----------------vo_config -----------width:%d height:%d x:%d y:%d \n ",vo_config.chn_attr[0].out_rect.width,vo_config.chn_attr[0].out_rect.height,vo_config.chn_attr[0].out_rect.x,vo_config.chn_attr[0].out_rect.y);
        ret = sample_comm_vo_start(vo_dev, vo_layer, vo_chn, vo_chn_num, XMEDIA_TRUE, &vo_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vo start failed !\n");
            goto exit5;
        }

        ret = sample_comm_sys_vpss_bind_vo(vpss_pipe, vpss_ochn[1], vo_layer, vo_chn[0]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind vo failed !\n");
            goto exit6;
        }
	}


    //rtsp init
    app_liveserver_init();
    if (ai_ex_configs->output_type & SAMPLE_AI_OUTPUT_TYPE_JPEG) {
        venc_snap = XMEDIA_TRUE;
    } else {
        venc_snap = XMEDIA_FALSE;
    }
    if (venc_snap == XMEDIA_TRUE) {
        venc_chn_cnt = 4;
        app_liveserver_start(vpss_ochn_size,venc_chn_cnt-1,framerate,payload_type);
    } else {
        venc_chn_cnt = 3;
        app_liveserver_start(vpss_ochn_size,venc_chn_cnt,framerate,payload_type);
    }
    demo_health_stage("rtsp", 1, "liveserver started");
    demo_health_note_rtsp_ready(1);
    for(i = 0; i < venc_chn_cnt; i++) {
        venc_chn[i] = i;
    }

    // venc_init
    chnl = venc_chn[0];
    venc_config.chn_info[chnl].venc_en = XMEDIA_TRUE;
    venc_config.chn_info[chnl].venc_chn = chnl;
    venc_config.chn_info[chnl].payload_type = payload_type[chnl];
    venc_config.chn_info[chnl].rc_mode = rc_mode[chnl];
    sample_comm_venc_get_default_chn_info(vpss_ochn_size[0],framerate,&venc_config.chn_info[chnl]);

    chnl = venc_chn[1];
    venc_config.chn_info[chnl].venc_en = XMEDIA_TRUE;
    venc_config.chn_info[chnl].venc_chn = chnl;
    venc_config.chn_info[chnl].payload_type = payload_type[chnl];
    venc_config.chn_info[chnl].rc_mode = rc_mode[chnl];
    sample_comm_venc_get_default_chn_info(vpss_ochn_size[1],framerate,&venc_config.chn_info[chnl]);

    chnl = venc_chn[2];
    venc_config.chn_info[chnl].venc_en = XMEDIA_TRUE;
    venc_config.chn_info[chnl].venc_chn = chnl;
    venc_config.chn_info[chnl].payload_type = payload_type[chnl];
    venc_config.chn_info[chnl].rc_mode = rc_mode[chnl];
    sample_comm_venc_get_default_chn_info(vpss_ochn_size[2],framerate,&venc_config.chn_info[chnl]);

    if(venc_snap){
        chnl = venc_chn[3];
        venc_config.chn_info[chnl].venc_en = XMEDIA_TRUE;
        venc_config.chn_info[chnl].venc_chn = chnl;
        venc_config.chn_info[chnl].payload_type = PT_JPEG;
        venc_config.chn_info[chnl].rc_mode = VENC_RC_MODE_MJPEGCBR;
        venc_config.chn_info[chnl].support_dcf = XMEDIA_FALSE;
        venc_config.chn_info[chnl].mpf_cnt = 0;
        sample_comm_venc_get_default_chn_info(vpss_ochn_size[1],framerate,&venc_config.chn_info[chnl]);
    }

    ret = sample_venc_start(&venc_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("venc start failed !\n");
        demo_health_stage("venc_start", 0, NULL);
        goto exit4;
    }
    demo_health_stage("venc_start", 1, NULL);

    ret = sample_comm_sys_vpss_bind_venc(vpss_pipe, vpss_ochn[0], venc_chn[0]);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vpss bind venc failed !\n");
        goto exit5;
    }

    if((ai_ex_configs->output_type & SAMPLE_AI_OUTPUT_TYPE_VIDEO) &&
        (ai_ex_configs->output_type & SAMPLE_AI_OUTPUT_TYPE_JPEG)) {
        ret = sample_venc_start_get_stream(venc_chn, venc_chn_cnt, XMEDIA_TRUE, XMEDIA_TRUE,
            ai_ex_configs->output_video_path,ai_ex_configs->output_jpg_path);
    } else if ((ai_ex_configs->output_type & SAMPLE_AI_OUTPUT_TYPE_VIDEO) &&
        !(ai_ex_configs->output_type & SAMPLE_AI_OUTPUT_TYPE_JPEG)) {
        ret = sample_venc_start_get_stream(venc_chn, venc_chn_cnt, XMEDIA_TRUE, XMEDIA_FALSE,
            ai_ex_configs->output_video_path,ai_ex_configs->output_jpg_path);
    } else if (!(ai_ex_configs->output_type & SAMPLE_AI_OUTPUT_TYPE_VIDEO) &&
        (ai_ex_configs->output_type & SAMPLE_AI_OUTPUT_TYPE_JPEG)) {
        ret = sample_venc_start_get_stream(venc_chn, venc_chn_cnt, XMEDIA_FALSE, XMEDIA_TRUE,
            ai_ex_configs->output_video_path,ai_ex_configs->output_jpg_path);
    } else {
        ret = sample_venc_start_get_stream(venc_chn, venc_chn_cnt, XMEDIA_FALSE, XMEDIA_FALSE,
            ai_ex_configs->output_video_path,ai_ex_configs->output_jpg_path);
    }
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("venc start get stream failed !\n");
        demo_health_stage("venc_get_stream", 0, NULL);
        goto exit6;
    }
    demo_health_stage("venc_get_stream", 1, NULL);


#ifdef USE_OSD
    // font init
    ret = canvas_font_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("svp canvas_font_init failed !\n");
        goto exit7;
    }
#endif


#if 1
    ret = sample_svp_start(detect_type, ai_ex_configs);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("svp start failed !\n");
        demo_health_stage("svp_start", 0, NULL);
        goto exit8;
    }
    demo_health_stage("svp_start", 1, NULL);
#endif

    DEMO_LOG_I("demo_ai RUNNING detect_type=%d show_lane=%d", detect_type, is_show_lane);
    demo_health_monitor_start();
    //PAUSE(0);
	while(1){
		usleep(2000*1000);
        demo_health_note_thread_alive(DEMO_HEALTH_THR_MAIN);
	}

exit8:
	#ifdef USE_OSD
    canvas_font_deinit();
    SAMPLE_PRT("canvas_font_deinit ok !\n");
	#endif

exit7:


    sample_svp_stop(ai_ex_configs);
    sample_venc_stop_get_stream();

    app_liveserver_stop();
    app_liveserver_deinit();
exit6:
    sample_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[0], venc_chn[0]);

exit5:
    sample_comm_venc_stop(&venc_config);

#if RAW_SAVE_ENABLE
    raw_save_uninit();
#endif

exit4:
    sample_comm_sys_vi_unbind_vpss(vi_pipe, vi_chn, vpss_pipe, vpss_ichn);

exit3:
    sample_comm_vpss_stop(&vpss_config);

exit2:
    sample_comm_isp_stop(&isp_param);

exit1:
    sample_comm_vi_stop(&vi_config);

exit0:
    sample_comm_isp_exit(&isp_param);
    venc_sys_exit();

    return ret;
}

void sample_venc_usage(char* prg_name)
{
    printf("Usage : %s <index> <is_show_lane>\n", prg_name);
    printf("index:\n");
    printf("\t  32) sq adas detect\n");
    printf("\t  33) sq adas isp\n");
    printf("\t  34) sample_ainr mode (use: %s 34 0|1|2|3)\n", prg_name);
    printf("\t  35) offline video playback (use: %s 35 <video_file> h264|h265 [options])\n", prg_name);
    printf("\t  36) sq ai isp single model inference\n");
    return;
}

int main(int argc,char **argv)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_s32 index = 0;
    sample_ai_configs ai_ex_configs;
    memset(&ai_ex_configs, 0, sizeof(sample_ai_configs));

    /* 先读配置，再决定是否开启 health 落盘及分模块开关 */
    capability_set_init();
    get_capability_set(&g_config);
    memcpy(&g_adas_config, &g_config, sizeof(capability_set_config_s));
    {
        demo_health_log_modules mods;

        memset(&mods, 0, sizeof(mods));
        mods.core = g_config.health_log_mod_core;
        mods.net = g_config.health_log_mod_net;
        mods.hw = g_config.health_log_mod_hw;
        mods.bandwidth = g_config.health_log_mod_bandwidth;
        mods.latency = g_config.health_log_mod_latency;
        mods.detect = g_config.health_log_mod_detect;
        mods.stage = g_config.health_log_mod_stage;
        mods.soft_send = g_config.health_log_mod_soft_send;
        mods.pipe = g_config.health_log_mod_pipe;
        mods.disk = g_config.health_log_mod_disk;
        mods.thermal = g_config.health_log_mod_thermal;
        demo_health_log_init(g_config.health_log_enable, g_config.health_log_path, &mods);
    }
    demo_thermal_monitor_set_output(g_config.health_log_mod_thermal,
                                     g_config.health_log_mod_thermal_serial);
    DEMO_LOG_I("demo_ai boot argc=%d health_log_enable=%d path=%s "
               "mods=core%d/net%d/hw%d/bw%d/lat%d/det%d/stage%d/soft%d/pipe%d/disk%d/thermal%d",
               argc, g_config.health_log_enable, g_config.health_log_path,
               g_config.health_log_mod_core, g_config.health_log_mod_net,
               g_config.health_log_mod_hw, g_config.health_log_mod_bandwidth,
               g_config.health_log_mod_latency, g_config.health_log_mod_detect,
               g_config.health_log_mod_stage, g_config.health_log_mod_soft_send,
               g_config.health_log_mod_pipe, g_config.health_log_mod_disk,
               g_config.health_log_mod_thermal);

    ret = get_json_conf(&ai_ex_configs);
    if (ret == XMEDIA_FAILURE) {
        ai_ex_configs.is_enable = XMEDIA_FALSE;
        demo_health_stage("ai_config_json", 0, "model/ai_config.json missing or invalid");
    } else {
        demo_health_stage("ai_config_json", 1, NULL);
    }

    signal(SIGINT, sample_venc_handle_sig);
    signal(SIGTERM, sample_venc_handle_sig);

    if (argc < 3) {
        sample_venc_usage(argv[0]);
        demo_health_log_deinit();
        return 0;
    }
    index = atoi(argv[1]);
    is_show_lane = (strcmp(argv[2], "1") == 0) ? XMEDIA_TRUE : XMEDIA_FALSE;
    DEMO_LOG_I("run index=%d show_lane=%d", index, is_show_lane);

    switch (index) {
        case 32:
            ret = demo_vpss2_alloffline_h265_person_0(SAMPLE_SVP_ALG_TYPE_SQ_ADAS, &ai_ex_configs);
            break;
        case 33:
            ret = demo_vpss2_alloffline_h265_person_0(SAMPLE_SVP_ALG_TYPE_SQ_ISP, &ai_ex_configs);
            break;
        case 34:
            ret = sample_ainr_main(argc - 1, argv + 1);
            break;
        case 35:
            ret = sample_vdec_main(argc - 1, argv + 1);
            break;
        case 36:
            ret = demo_vpss2_alloffline_h265_person_0(SAMPLE_SVP_ALG_TYPE_SQ_AI_ISP, &ai_ex_configs);
            break;
        default:
            sample_venc_usage(argv[0]);
            demo_health_log_deinit();
            return 0;
    }

    if (XMEDIA_SUCCESS == ret) {
        SAMPLE_PRT("program exit normally!\n");
        DEMO_LOG_I("program exit normally");
    } else {
        SAMPLE_PRT("program exit abnormally!\n");
        DEMO_LOG_E("program exit abnormally ret=%#x", ret);
    }

    demo_health_log_deinit();
    return 0;
}