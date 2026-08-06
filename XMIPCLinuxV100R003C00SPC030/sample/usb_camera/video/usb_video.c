/*
 * Copyright (c) XMEDIA. All rights reserved.
 */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <strings.h>
#include <errno.h>
#include <signal.h>
#include <pthread.h>

#include <linux/videodev2.h>
#include <linux/uvcvideo.h>
#include <linux/usb/video.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/time.h>

#define USB_VIDEO_DEV "/dev/video0"
#define INVALID_HANDLE (-1)

#define USE_V4L2_MEMORY_MMAP 1

#define TRUE  1
#define FALSE 0

#define SUCCESS 0
#define FAILURE (-1)

//#define USB_VIDEO_DEBUG 1

#define VIDEO_LOGE(format, ...) printf("\033[;31m" "[Error] " format " %s [%d].\033[0m\n", ## __VA_ARGS__, strerror(errno), errno)
#define VIDEO_LOGT(format, ...) printf(format, ## __VA_ARGS__)

#ifdef USB_VIDEO_DEBUG
#define VIDEO_LOGW(format, ...) printf(format, ## __VA_ARGS__)
#define VIDEO_LOGI(format, ...) printf("\033[;32m" "[Info] " format "\033[0m\n", ## __VA_ARGS__)
#else
#define VIDEO_LOGW(format, ...)
#define VIDEO_LOGI(format, ...)
#endif

#define STREAM_BUF_NUMS 4
#define STREAM_BUF_LENS (0x500000)

/* linux-4.9.y/drivers/media/usb/uvc/uvc_v4l2.c +1471
 * const struct v4l2_ioctl_ops uvc_ioctl_ops {}
 * const struct v4l2_file_operations uvc_fops {}
 */

/* **** UVC V4L2 BUF TYPE **** *
 * V4L2_CAP_VIDEO_CAPTURE | V4L2_CAP_STREAMING (UVC Host)
 * V4L2_BUF_TYPE_VIDEO_OUTPUT | V4L2_CAP_STREAMING (UVC Device)
 */

/* **** UVC V4L2 IOCTL CMD ****
 * VIDIOC_QUERYCAP |
 * VIDIOC_ENUM_FRAMESIZES | VIDIOC_ENUM_FRAMEINTERVALS |
 * VIDIOC_ENUM_FMT | VIDIOC_G_FMT | VIDIOC_S_FMT | VIDIOC_TRY_FMT |
 * VIDIOC_G_PARM | VIDIOC_S_PARM
 * VIDIOC_QBUF | VIDIOC_DQBUF | VIDIOC_REQBUFS | VIDIOC_QUERYBUF | VIDIOC_EXPBUF | VIDIOC_CREATE_BUFS |
 * VIDIOC_STREAMON | VIDIOC_STREAMOFF |
 * VIDIOC_G_CTRL | VIDIOC_S_CTRL | VIDIOC_G_EXT_CTRLS | VIDIOC_S_EXT_CTRLS | VIDIOC_TRY_EXT_CTRLS |
 * VIDIOC_ENUMINPUT | VIDIOC_G_INPUT | VIDIOC_S_INPUT |
 * VIDIOC_QUERYMENU | VIDIOC_QUERYCTRL | VIDIOC_QUERY_EXT_CTRL |
 * VIDIOC_G_SELECTION |
 * VIDIOC_SUBSCRIBE_EVENT | VIDIOC_UNSUBSCRIBE_EVENT
 *
 * VIDIOC_QUERYBUF: For V4L2_MEMORY_MMAP
 */

static int g_video_fd = INVALID_HANDLE;
static int g_reqbufs_num = 0;
static int g_usb_video_quit = FALSE;

struct stream_buf {
    unsigned int index;
    unsigned int length;
    unsigned int memory; // enum v4l2_memory
    unsigned char *ptr;
};

struct format_frame {
    unsigned int format_type;
    unsigned int frame_width;
    unsigned int frame_height;
    unsigned int frame_interval;
};

typedef struct format_frame_node {
    unsigned int index;
    struct format_frame frame;
    struct format_frame_node *next;
} format_frame_node_t;

format_frame_node_t *g_node_head = NULL;
struct stream_buf g_stream_bufs[STREAM_BUF_NUMS];

static int add_format_frame_node_tail(struct format_frame *type)
{
    format_frame_node_t *new_node = NULL;
    format_frame_node_t *cur_node = NULL;
    static int frame_num = 0;

    VIDEO_LOGI("######## %s", __func__);

    new_node = (format_frame_node_t *)malloc(sizeof(format_frame_node_t));
    if (new_node == NULL) {
        VIDEO_LOGE();
        return FAILURE;
    }

    new_node->index = frame_num;
    new_node->next = NULL;
    memcpy(&new_node->frame, type, sizeof(struct format_frame));

    if (g_node_head == NULL) {
        g_node_head = new_node;
    } else {
        cur_node = g_node_head;
        while (cur_node->next != NULL) {
            cur_node = cur_node->next;
        }
        cur_node->next = new_node;
    }

    frame_num++;

    return 0;
}

static void show_format_frame_node_all(void)
{
    format_frame_node_t *cur_node = NULL;

    VIDEO_LOGI("######## %s", __func__);

    cur_node = g_node_head;
    while (cur_node != NULL) {
        VIDEO_LOGT("\n######### Format Frame %u. \n", cur_node->index);
        VIDEO_LOGT("    %c%c%c%c\n", cur_node->frame.format_type & 0xFF,
                (cur_node->frame.format_type >> 8) & 0xFF,
                (cur_node->frame.format_type >> 16) & 0xFF,
                (cur_node->frame.format_type >> 24) & 0xFF);
        VIDEO_LOGT("    %u x %u P\n", cur_node->frame.frame_width, cur_node->frame.frame_height);
        VIDEO_LOGT("    %u FPS\n", cur_node->frame.frame_interval);
        cur_node = cur_node->next;
    }
}

static void get_format_frame_node(struct format_frame *frame, unsigned int index)
{
    format_frame_node_t *cur_node = NULL;

    VIDEO_LOGI("######## %s", __func__);

    cur_node = g_node_head;
    memcpy(frame, &cur_node->frame, sizeof(struct format_frame));
    while (cur_node != NULL) {
        if (cur_node->index == index) {
            memcpy(frame, &cur_node->frame, sizeof(struct format_frame));
            break;
        } else {
            cur_node = cur_node->next;
        }
    }
}

static void del_format_frame_node_all(void)
{
    format_frame_node_t *cur_node = NULL;

    VIDEO_LOGI("######## %s", __func__);

    while (g_node_head != NULL) {
        cur_node = g_node_head;
        g_node_head = cur_node->next;
        free(cur_node);
    }
}

#if 0
static void usb_video_signal(int signo)
{
    VIDEO_LOGI("######## %s", __func__);

    signal(SIGINT, SIG_IGN);
    signal(SIGTERM, SIG_IGN);

    if (signo == SIGINT || signo == SIGTERM) {
        VIDEO_LOGI("SIGINT/SIGTERM");
        g_usb_video_quit = TRUE;
    }
}
#endif

/*
 * @type : enum v4l2_buf_type
 */
static int is_video_capture(unsigned int type)
{
    VIDEO_LOGI("######## %s", __func__);

    if ((type & V4L2_BUF_TYPE_VIDEO_CAPTURE) && (type & V4L2_CAP_STREAMING)) {
        VIDEO_LOGI("Support video capture.");
        return TRUE;
    } else {
        VIDEO_LOGW("Unsupport video capture.");
        return FALSE;
    }
}

static int stream_bufs_init(void)
{
    int i;

    VIDEO_LOGI("######## %s", __func__);

#ifndef USE_V4L2_MEMORY_MMAP

    for (i = 0; i < STREAM_BUF_NUMS; ++i) {
        g_stream_bufs[i].ptr = (unsigned char *)malloc(STREAM_BUF_LENS * sizeof(unsigned char));
        if (g_stream_bufs[i].ptr == NULL) {
            VIDEO_LOGE("malloc fail.");
            goto init_fail;
        } else {
            g_stream_bufs[i].index = i;
            g_stream_bufs[i].memory = V4L2_MEMORY_USERPTR;
            g_stream_bufs[i].length = STREAM_BUF_LENS;
            memset(g_stream_bufs[i].ptr, 0, g_stream_bufs[i].length);
        }
    }

#else

    for (i = 0; i < STREAM_BUF_NUMS; ++i) {
        /* init by set_querybuf */
        g_stream_bufs[i].index = i;
        g_stream_bufs[i].ptr = MAP_FAILED;
        g_stream_bufs[i].length = 0;
        g_stream_bufs[i].memory = V4L2_MEMORY_MMAP;
    }

#endif

    return SUCCESS;

#ifndef USE_V4L2_MEMORY_MMAP

init_fail:

    for ( ; i > 0; --i) {
        if (g_stream_bufs[i].ptr != NULL) {
            free(g_stream_bufs[i].ptr);
            g_stream_bufs[i].ptr = NULL;
            g_stream_bufs[i].length = 0;
            g_stream_bufs[i].index = 0;
            g_stream_bufs[i].memory = 0;
        }
    }

    return FAILURE;

#endif
}

static int stream_bufs_deinit(void)
{
    int i;

#ifndef USE_V4L2_MEMORY_MMAP

    for (i = 0; i < STREAM_BUF_NUMS; ++i) {
        if (g_stream_bufs[i].ptr != NULL) {
            free(g_stream_bufs[i].ptr);
            g_stream_bufs[i].ptr = NULL;
            g_stream_bufs[i].length = 0;
            g_stream_bufs[i].index = 0;
            g_stream_bufs[i].memory = 0;
        }
    }

#else

    for (i = 0; i < STREAM_BUF_NUMS; ++i) {
        if (g_stream_bufs[i].ptr != MAP_FAILED) {
            munmap(g_stream_bufs[i].ptr, g_stream_bufs[i].length);
            g_stream_bufs[i].ptr = MAP_FAILED;
            g_stream_bufs[i].index = 0;
            g_stream_bufs[i].length = 0;
            g_stream_bufs[i].memory = 0;
        }
    }

#endif

    return SUCCESS;
}

static int get_querycap(void)
{
    int ret;
    struct v4l2_capability camera_cap = {0};

    VIDEO_LOGI("######## %s", __func__);

    ret = ioctl(g_video_fd, VIDIOC_QUERYCAP, &camera_cap);
    if (ret < 0) {
        VIDEO_LOGE("VIDIOC_QUERYCAP fail.");
        return FAILURE;
    }

    VIDEO_LOGW("driver: %s\n", camera_cap.driver);
    VIDEO_LOGW("card: %s\n", camera_cap.card);
    VIDEO_LOGW("bus_info: %s\n", camera_cap.bus_info);
    VIDEO_LOGW("vesion: 0x%08x\n", camera_cap.version); // KERNEL_VERSION
    /* V4L2_CAP_DEVICE_CAPS | V4L2_CAP_EXT_PIX_FORMAT | V4L2_CAP_STREAMING | V4L2_CAP_VIDEO_CAPTURE */
    VIDEO_LOGW("capabilities: 0x%08x\n", camera_cap.capabilities); // V4L2_CAP_*
    /* V4L2_CAP_EXT_PIX_FORMAT | V4L2_CAP_STREAMING | V4L2_CAP_VIDEO_CAPTURE */
    VIDEO_LOGI("device_caps: 0x%08x\n", camera_cap.device_caps); // V4L2_CAP_*

    is_video_capture(camera_cap.device_caps);

    return SUCCESS;
}

static int get_enum_fmt(void)
{
    int ret, i;
    struct v4l2_fmtdesc fmtdesc = {0};

    VIDEO_LOGI("######## %s", __func__);

    for (i = 0; ; i++) {
        memset(&fmtdesc, 0, sizeof(struct v4l2_fmtdesc));
        fmtdesc.index = i;
        fmtdesc.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        ret = ioctl(g_video_fd, VIDIOC_ENUM_FMT, &fmtdesc);
        if (ret < 0) {
            break;
        } else {
            VIDEO_LOGW("index: %u\n", fmtdesc.index);
            VIDEO_LOGW("type: %u\n", fmtdesc.type); // v4l2_buf_type
            VIDEO_LOGW("flags: %u\n", fmtdesc.flags); // V4L2_PIX_FMT_FLAG_*
            VIDEO_LOGW("description: %s\n", fmtdesc.description);
            VIDEO_LOGW("pixelformat: %c%c%c%c\n", (fmtdesc.pixelformat & 0xff), (fmtdesc.pixelformat >> 8) & 0xff,
                    (fmtdesc.pixelformat >> 16) & 0xff, (fmtdesc.pixelformat >> 24) & 0xff); // V4L2_PIX_FMT_*
            VIDEO_LOGW("\n");
        }
    }

    return SUCCESS;
}

static int get_enum_framesize(void)
{
    int ret, index_format, index_frame;
    struct v4l2_fmtdesc fmtdesc;
    struct v4l2_frmsizeenum frmsizeenum;

    VIDEO_LOGI("######## %s", __func__);

    /* ENUM_FMT */
    for (index_format = 0; ; index_format++) {
        memset(&fmtdesc, 0, sizeof(struct v4l2_fmtdesc));
        fmtdesc.index = index_format;
        fmtdesc.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        ret = ioctl(g_video_fd, VIDIOC_ENUM_FMT, &fmtdesc);
        if (ret < 0) {
            break;
        } else {
            VIDEO_LOGI("\n######## Format %u\n", fmtdesc.index);
            VIDEO_LOGW("type: %u\n", fmtdesc.type);
            VIDEO_LOGW("flags: %u\n", fmtdesc.flags);
            VIDEO_LOGW("description: %s\n", fmtdesc.description);
            VIDEO_LOGW("pixelformat: %c%c%c%c\n", (fmtdesc.pixelformat & 0xff), (fmtdesc.pixelformat >> 8) & 0xff,
                    (fmtdesc.pixelformat >> 16) & 0xff, (fmtdesc.pixelformat >> 24) & 0xff);

            /* ENUM_FRAMESIZES */
            for (index_frame = 0; ; index_frame++) {
                memset(&frmsizeenum, 0, sizeof(struct v4l2_frmsizeenum));
                frmsizeenum.index = index_frame;
                frmsizeenum.pixel_format = fmtdesc.pixelformat;
                ret = ioctl(g_video_fd, VIDIOC_ENUM_FRAMESIZES, &frmsizeenum);
                if (ret < 0) {
                    break;
                } else {
                    VIDEO_LOGI("\n######## Frame %u\n", frmsizeenum.index);
                    VIDEO_LOGW("type: 0x%08x\n", frmsizeenum.type);
                    VIDEO_LOGW("width: %u\n", frmsizeenum.discrete.width);
                    VIDEO_LOGW("height: %u\n", frmsizeenum.discrete.height);
                }
            }
        }
    }

    return SUCCESS;
}

static int get_enum_frameintervals(void)
{
    int ret, index_format, index_frame, index_interval;
    struct format_frame frame_type;
    struct v4l2_fmtdesc fmtdesc;
    struct v4l2_frmsizeenum frmsizeenum;
    struct v4l2_frmivalenum frmivalenum;

    VIDEO_LOGI("######## %s", __func__);

    /* ENUM_FMT */
    for (index_format = 0; ; index_format++) {
        memset(&fmtdesc, 0, sizeof(struct v4l2_fmtdesc));
        memset(&frame_type, 0, sizeof(struct format_frame));
        fmtdesc.index = index_format;
        fmtdesc.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        ret = ioctl(g_video_fd, VIDIOC_ENUM_FMT, &fmtdesc);
        if (ret < 0) {
            break;
        } else {
            VIDEO_LOGI("\n######## Format %u\n", fmtdesc.index);
            VIDEO_LOGW("type: %u\n", fmtdesc.type);
            VIDEO_LOGW("flags: %u\n", fmtdesc.flags);
            VIDEO_LOGW("description: %s\n", fmtdesc.description);
            VIDEO_LOGW("pixelformat: %c%c%c%c\n", (fmtdesc.pixelformat & 0xff), (fmtdesc.pixelformat >> 8) & 0xff,
                    (fmtdesc.pixelformat >> 16) & 0xff, (fmtdesc.pixelformat >> 24) & 0xff);

            frame_type.format_type = fmtdesc.pixelformat;

            /* ENUM_FRAMESIZES */
            for (index_frame = 0; ; index_frame++) {
                memset(&frmsizeenum, 0, sizeof(struct v4l2_frmsizeenum));
                frmsizeenum.index = index_frame;
                frmsizeenum.pixel_format = fmtdesc.pixelformat;
                ret = ioctl(g_video_fd, VIDIOC_ENUM_FRAMESIZES, &frmsizeenum);
                if (ret < 0) {
                    break;
                } else {
                    VIDEO_LOGI("\n######## Frame %u\n", frmsizeenum.index);
                    VIDEO_LOGW("type: 0x%08x\n", frmsizeenum.type);
                    VIDEO_LOGW("width: %u\n", frmsizeenum.discrete.width);
                    VIDEO_LOGW("height: %u\n", frmsizeenum.discrete.height);

                    frame_type.frame_width = frmsizeenum.discrete.width;
                    frame_type.frame_height = frmsizeenum.discrete.height;

                    /* ENUM_FRAMEINTERVALS */
                    for (index_interval = 0; ; index_interval++) {
                        memset(&frmivalenum, 0, sizeof(struct v4l2_frmivalenum));
                        frmivalenum.pixel_format = frmsizeenum.pixel_format;
                        frmivalenum.width = frmsizeenum.discrete.width;
                        frmivalenum.height = frmsizeenum.discrete.height;
                        frmivalenum.index = index_interval;
                        ret = ioctl(g_video_fd, VIDIOC_ENUM_FRAMEINTERVALS, &frmivalenum);
                        if (ret < 0) {
                            break;
                        } else {
                            VIDEO_LOGI("######## Frame Intervals %u\n", frmivalenum.index);
                            if (frmivalenum.type == V4L2_FRMIVAL_TYPE_DISCRETE) {
                                VIDEO_LOGW("FPS: %d/%d\n", frmivalenum.discrete.numerator, frmivalenum.discrete.denominator);
                            }

                            frame_type.frame_interval = frmivalenum.discrete.denominator;
                            add_format_frame_node_tail(&frame_type);
                        }
                    }
                }
            }
        }
    }

    show_format_frame_node_all();

    return SUCCESS;
}

static int get_cur_fmt(int *pixelformat)
{
    int ret;
    struct v4l2_format format = {0};

    VIDEO_LOGI("######## %s", __func__);

    memset(&format, 0, sizeof(struct v4l2_format));
    format.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    ret = ioctl(g_video_fd, VIDIOC_G_FMT, &format);
    if (ret < 0) {
        VIDEO_LOGE("VIDIOC_G_FMT fail.");
        return FAILURE;
    }

    // struct v4l2_pix_format
    VIDEO_LOGT("\n######### Cur Format Frame \n");
    VIDEO_LOGT("    %c%c%c%c\n", (format.fmt.pix.pixelformat & 0xff),
            (format.fmt.pix.pixelformat >> 8) & 0xff,
            (format.fmt.pix.pixelformat >> 16) & 0xff,
            (format.fmt.pix.pixelformat >> 24) & 0xff); // V4L2_PIX_FMT_*
    VIDEO_LOGT("    %u x %u P\n", format.fmt.pix.width, format.fmt.pix.height);
    VIDEO_LOGW("field: %u\n", format.fmt.pix.field);
    VIDEO_LOGW("bytesperline: %u\n", format.fmt.pix.bytesperline);
    VIDEO_LOGW("sizeimage: %u\n", format.fmt.pix.sizeimage);
    VIDEO_LOGW("colorspace: %u\n", format.fmt.pix.colorspace);
    VIDEO_LOGW("priv: 0x%08x\n", format.fmt.pix.priv); // V4L2_PIX_FMT_PRIV_MAGIC
    VIDEO_LOGW("flags: %u\n", format.fmt.pix.flags); // V4L2_PIX_FMT_FLAG_*
    VIDEO_LOGW("ycbcr_enc: %u\n", format.fmt.pix.ycbcr_enc);
    VIDEO_LOGW("quantization: %u\n", format.fmt.pix.quantization);
    VIDEO_LOGW("xfer_func: %u\n", format.fmt.pix.xfer_func);

    if (pixelformat != NULL) {
        *pixelformat = format.fmt.pix.pixelformat;
    }

    return SUCCESS;
}

static int get_cur_param(void)
{
    int ret;
    struct v4l2_streamparm parm;

    VIDEO_LOGI("######## %s", __func__);

    memset(&parm, 0, sizeof(struct v4l2_streamparm));
    parm.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    ret = ioctl(g_video_fd, VIDIOC_G_PARM, &parm);
    if (ret < 0) {
        VIDEO_LOGE("VIDIOC_G_PARM fail.");
        return FAILURE;
    }

    VIDEO_LOGT("    %u FPS\n", parm.parm.capture.timeperframe.denominator);

    return SUCCESS;
}

int enum_extcontrols(void)
{
    int ret;
    struct v4l2_queryctrl query_ctl = {0};
    struct v4l2_control ctrl = {0};

    do {
        query_ctl.id |= V4L2_CTRL_FLAG_NEXT_CTRL;
        ret = ioctl(g_video_fd, VIDIOC_QUERYCTRL, &query_ctl);
        if (ret < 0) {
            VIDEO_LOGE("V4L2_CTRL_FLAG_NEXT_CTRL fail.");
            return FAILURE;
        }

        if (query_ctl.flags & V4L2_CTRL_FLAG_DISABLED) {
            VIDEO_LOGI("%s disabled.", query_ctl.name);
            continue;
        }

        if (query_ctl.type == V4L2_CTRL_TYPE_CTRL_CLASS) {
            VIDEO_LOGI("%-14s", query_ctl.name);
            continue;
        }

        ctrl.id = query_ctl.id;
        ret = ioctl(g_video_fd, VIDIOC_G_CTRL, &ctrl);
        if (ret < 0) {
            VIDEO_LOGE("%s VIDIOC_G_CTRL fail", query_ctl.name);
        } else {
            VIDEO_LOGT("%-14s : id=%08x, type=%d, minimum=%d, maximum=%d\n"
                    "\t\t value = %d, step=%d, default_value=%d\n",
                    query_ctl.name, query_ctl.id, query_ctl.type, query_ctl.minimum, query_ctl.maximum,
                    ctrl.value, query_ctl.step, query_ctl.default_value);
        }

    } while (1);
    return SUCCESS;
}

static int get_cur_ctrl(void)
{
    VIDEO_LOGI("######## %s", __func__);

    return SUCCESS;
}

static int get_cur_ext_ctrls(void)
{
    VIDEO_LOGI("######## %s", __func__);

    return SUCCESS;
}

#define V4L2_CID_XU_BASE (V4L2_CID_LASTP1 + 1)
#define V4L2_CID_XU_SC1  (V4L2_CID_XU_BASE + 1)
#define V4L2_CID_XU_SC2  (V4L2_CID_XU_BASE + 2)

int register_xu_controls(void)
{
    int ret;
    struct uvc_xu_control_mapping new_ctl = {
        .id = V4L2_CID_XU_SC1,
        .name = "sample1",
        .entity = {'X', 'M', 'E', 'D', 'I', 'A', 'E', 'X', 'T', 'E', 'N', 'S', 'I', 'O', 'N', '1'},
        .selector = 0x1,
        .size = 32, /* Data Bits */
        .offset = 0,
        .v4l2_type = V4L2_CTRL_TYPE_INTEGER,
        .data_type = UVC_CTRL_DATA_TYPE_UNSIGNED,
    };

    ret = ioctl(g_video_fd, UVCIOC_CTRL_MAP, &new_ctl);
    if (ret < 0) {
        VIDEO_LOGE("UVCIOC_CTRL_MAP fail.");
        return FAILURE;
    }

    return SUCCESS;
}

int set_xu_control(void)
{
    int ret;
    struct v4l2_control ctrl = {0};
    struct v4l2_queryctrl query_ctrl = {0};

    query_ctrl.id = V4L2_CID_XU_SC1;
    ret = ioctl(g_video_fd, VIDIOC_QUERYCTRL, &query_ctrl);
    if (ret < 0) {
        VIDEO_LOGE("VIDIOC_QUERYCTRL fail, ret=0x%08x", ret);
        return FAILURE;
    }

    if (query_ctrl.flags & V4L2_CTRL_FLAG_DISABLED) {
        VIDEO_LOGI("%s disabled", query_ctrl.name);
        return SUCCESS;
    }

    if (V4L2_CTRL_TYPE_CTRL_CLASS == query_ctrl.type) {
        VIDEO_LOGI("%-14s ok", query_ctrl.name);
        return SUCCESS;
    }

    ctrl.id = query_ctrl.id;
    ret = ioctl(g_video_fd, VIDIOC_G_CTRL, &ctrl);
    if (ret < 0) {
        VIDEO_LOGE("%s VIDIOC_G_CTRL fail.", query_ctrl.name);
        return FAILURE;
    }

    VIDEO_LOGT("%-14s : id=%08x, type=%d, minimum=%d, maximum=%d\n"
            "\t\t value = %d, step=%d, default_value=%d\n",
            query_ctrl.name, query_ctrl.id, query_ctrl.type, query_ctrl.minimum, query_ctrl.maximum,
            ctrl.value, query_ctrl.step, query_ctrl.default_value);

    VIDEO_LOGT("VIDIOC_G_CTRL: value = %d\n", ctrl.value);
    ctrl.id = V4L2_CID_XU_SC1;
    ctrl.value = 99;
    ret = ioctl(g_video_fd, VIDIOC_S_CTRL, &ctrl);
    if (ret < 0) {
        VIDEO_LOGE("VIDIOC_S_CTRL fai.");
        return FAILURE;
    }
    VIDEO_LOGT("VIDIOC_S_CTRL: value = %d ok.\n", ctrl.value);

    ret = ioctl(g_video_fd, VIDIOC_G_CTRL, &ctrl);
    if (ret < 0) {
        VIDEO_LOGE("VIDIOC_G_CTRL fai.");
        return FAILURE;
    }

    VIDEO_LOGT("VIDIOC_G_CTRL: value = %d\n", ctrl.value);

    return SUCCESS;
}

static int usb_video_get_attr(void)
{
    VIDEO_LOGI("######## %s", __func__);

    get_querycap();
    get_enum_fmt();
    get_enum_framesize();
    get_enum_frameintervals();
    get_cur_ctrl();
    get_cur_ext_ctrls();

    register_xu_controls();
    enum_extcontrols();
    set_xu_control();

    return SUCCESS;
}

static int set_try_cur_fmt(struct v4l2_format *type)
{
    int ret;
    struct v4l2_format format;

    VIDEO_LOGI("######## %s", __func__);

    memset(&format, 0, sizeof(struct v4l2_format));
    format.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    ret = ioctl(g_video_fd, VIDIOC_G_FMT, &format);
    if (ret < 0) {
        VIDEO_LOGE("VIDIOC_G_FMT fail.");
    }

#if 0
    format.fmt.pix.pixelformat = type->fmt.pix.pixelformat;
    format.fmt.pix.width = type->fmt.pix.width;
    format.fmt.pix.height = type->fmt.pix.height;
    //format.fmt.pix.sizeimage = ;
    //format.fmt.pix.bytesperline = 0;
    //format.fmt.pix.colorspace = V4L2_COLORSPACE_DEFAULT;
    //format.fmt.pix.field = V4L2_FIELD_NONE;
    //format.fmt.pix.flags = V4L2_PIX_FMT_FLAG_PREMUL_ALPHA;
    //format.fmt.pix.priv = V4L2_PIX_FMT_PRIV_MAGIC;
    //format.fmt.pix.quantization = V4L2_QUANTIZATION_DEFAULT;
    //format.fmt.pix.xfer_func = ;
    //format.fmt.pix.ycbcr_enc = ;

    ret = ioctl(g_video_fd, VIDIOC_TRY_FMT, &format);
    if (ret < 0) {
        VIDEO_LOGE("VIDIOC_TRY_FMT fail.");
        return FAILURE;
    }
#endif

    return SUCCESS;

}

static int set_cur_fmt(struct v4l2_format *type)
{
    int ret;
    struct v4l2_format format;

    VIDEO_LOGI("######## %s", __func__);

    memset(&format, 0, sizeof(struct v4l2_format));
    format.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    ret = ioctl(g_video_fd, VIDIOC_G_FMT, &format);
    if (ret < 0) {
        VIDEO_LOGE("VIDIOC_G_FMT fail.");
    }

    format.fmt.pix.pixelformat = type->fmt.pix.pixelformat;
    format.fmt.pix.width = type->fmt.pix.width;
    format.fmt.pix.height = type->fmt.pix.height;
    //format.fmt.pix.sizeimage = ;
    //format.fmt.pix.bytesperline = 0;
    //format.fmt.pix.colorspace = V4L2_COLORSPACE_DEFAULT;
    //format.fmt.pix.field = V4L2_FIELD_NONE;
    //format.fmt.pix.flags = V4L2_PIX_FMT_FLAG_PREMUL_ALPHA;
    //format.fmt.pix.priv = V4L2_PIX_FMT_PRIV_MAGIC;
    //format.fmt.pix.quantization = V4L2_QUANTIZATION_DEFAULT;
    //format.fmt.pix.xfer_func = ;
    //format.fmt.pix.ycbcr_enc = ;

    /* include VIDIOC_TRY_FMT */
    ret = ioctl(g_video_fd, VIDIOC_S_FMT, &format);
    if (ret < 0) {
        VIDEO_LOGE("VIDIOC_S_FMT fail.");
        return FAILURE;
    }

    return SUCCESS;
}

static int set_cur_param(struct v4l2_streamparm *type)
{
    int ret;
    struct v4l2_streamparm parm;

    VIDEO_LOGI("######## %s", __func__);

    memset(&parm, 0, sizeof(struct v4l2_streamparm));
    parm.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    ret = ioctl(g_video_fd, VIDIOC_G_PARM, &parm);
    if (ret < 0) {
        VIDEO_LOGE("VIDIOC_G_PARM fail.");
        return FAILURE;
    }

    parm.parm.capture.timeperframe.denominator = type->parm.capture.timeperframe.denominator;
    ret = ioctl(g_video_fd, VIDIOC_S_PARM, &parm);
    if (ret < 0) {
        VIDEO_LOGE("VIDIOC_S_PARM fail.");
        return FAILURE;
    }

    return SUCCESS;
}

static int set_qbuf(struct v4l2_buffer *userbuf)
{
    int ret;
    struct v4l2_buffer stream_buffer;

    VIDEO_LOGI("######## %s", __func__);

    memset(&stream_buffer, 0, sizeof(struct v4l2_buffer));
    stream_buffer.index = userbuf->index;
    stream_buffer.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    stream_buffer.memory = userbuf->memory;
    if (stream_buffer.memory == V4L2_MEMORY_USERPTR) {
        stream_buffer.m.userptr= userbuf->m.userptr;
    } else if (stream_buffer.memory == V4L2_MEMORY_MMAP) {
        stream_buffer.m.offset = userbuf->m.offset;
    } else {
        VIDEO_LOGW("Unsupport memory.");
    }

    stream_buffer.length = userbuf->length;
    ret = ioctl(g_video_fd, VIDIOC_QBUF, &stream_buffer);
    if (ret < 0) {
        VIDEO_LOGE("VIDIOC_QBUF fail.");
        return FAILURE;
    }

    return SUCCESS;
}

static int set_dqbuf(struct v4l2_buffer *userbuf)
{
    int ret;
    struct v4l2_buffer stream_buffer;

    VIDEO_LOGI("######## %s", __func__);

    memset(&stream_buffer, 0, sizeof(struct v4l2_buffer));
    stream_buffer.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    stream_buffer.memory = g_stream_bufs[0].memory;
    ret = ioctl(g_video_fd, VIDIOC_DQBUF, &stream_buffer);
    if (ret < 0) {
        VIDEO_LOGE("VIDIOC_DQBUF fail.");
        return FAILURE;
    }

    if (userbuf != NULL) {
        memcpy(userbuf, &stream_buffer, sizeof(struct v4l2_buffer));
    }

    VIDEO_LOGW("index = %u\n", stream_buffer.index);
    VIDEO_LOGW("length = %u\n", stream_buffer.length);
    VIDEO_LOGW("bytesused = %u\n", stream_buffer.bytesused);
    VIDEO_LOGW("field = %u\n", stream_buffer.field);
    VIDEO_LOGW("userptr = %lu\n", stream_buffer.m.userptr);

    return SUCCESS;
}

/**
 * set_reqbufs -
 * @reqbuf:
 *
 * set_reqbufs()
 *
 * returns
 *        0 - success
 *       -1 - failure
 */
static int set_reqbufs(struct v4l2_requestbuffers *reqbuf)
{
    int ret;
    struct v4l2_requestbuffers camera_reqbufs;

    VIDEO_LOGI("######## %s", __func__);
    memset(&camera_reqbufs, 0, sizeof(struct v4l2_requestbuffers));
    camera_reqbufs.count = reqbuf->count;
    camera_reqbufs.type = V4L2_BUF_TYPE_VIDEO_CAPTURE; // For UVC Host
    camera_reqbufs.memory = reqbuf->memory;
    ret = ioctl(g_video_fd, VIDIOC_REQBUFS, &camera_reqbufs);
    if (ret < 0) {
        VIDEO_LOGE("VIDIOC_REQBUFS fail.");
        return FAILURE;
    }

    g_reqbufs_num = camera_reqbufs.count;
    VIDEO_LOGI("%u buffers allocated.", camera_reqbufs.count);

    return SUCCESS;
}

/* For V4L2_MEMORY_MMAP
 *
 */
static int set_querybuf(struct v4l2_buffer *userbuf)
{
    int ret;
    struct v4l2_buffer stream_buffer;

    VIDEO_LOGI("######## %s", __func__);

    memset(&stream_buffer, 0, sizeof(struct v4l2_buffer));
    stream_buffer.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    stream_buffer.memory = V4L2_MEMORY_MMAP;
    stream_buffer.index = userbuf->index;
    ret = ioctl(g_video_fd, VIDIOC_QUERYBUF, &stream_buffer);
    if (ret < 0) {
        VIDEO_LOGE("VIDIOC_QUERYBUF fail.");
        return FAILURE;
    }

    memcpy(userbuf, &stream_buffer, sizeof(struct v4l2_buffer));

    return SUCCESS;
}

static int set_expbuf(void)
{
    VIDEO_LOGI("######## %s", __func__);

    return SUCCESS;
}

static int set_create_bufs(void)
{
    VIDEO_LOGI("######## %s", __func__);

    return SUCCESS;
}

static int set_cur_ctrl(void)
{
    VIDEO_LOGI("######## %s", __func__);

    return SUCCESS;
}

static int set_cur_ext_ctrl(void)
{
    VIDEO_LOGI("######## %s", __func__);

    return SUCCESS;
}

static int set_try_cur_ext_ctrl(void)
{
    VIDEO_LOGI("######## %s", __func__);

    return SUCCESS;
}

static int set_format_frame_type()
{
    int index = 0;
    struct format_frame frame_type = {0};
    struct v4l2_format format = {0};
    struct v4l2_streamparm parm = {0};

    VIDEO_LOGI("######## %s", __func__);

    VIDEO_LOGT("Please enter the frame format number\n");
    VIDEO_LOGT("eg: 0 or 1 or 2 or 3... \n");
    VIDEO_LOGT("    Or enter 'q' to exit \n");
    if (scanf("%d", &index) != 1) {
        exit(0);
    }
    get_format_frame_node(&frame_type, index);

    format.fmt.pix.pixelformat = frame_type.format_type;
    format.fmt.pix.width = frame_type.frame_width;
    format.fmt.pix.height = frame_type.frame_height;
    set_cur_fmt(&format);
    /* For frame interval */
    parm.parm.capture.timeperframe.denominator = frame_type.frame_interval;
    set_cur_param(&parm);

    return SUCCESS;
}

static int usb_video_set_attr(void)
{
    VIDEO_LOGI("######## %s", __func__);

    set_try_cur_fmt(NULL);
    set_format_frame_type();
    set_expbuf();
    set_create_bufs();
    set_cur_ctrl();
    set_try_cur_ext_ctrl();
    set_cur_ext_ctrl();

    return SUCCESS;
}

static int set_stream_on(void)
{
    unsigned int camera_buf_type; // enum v4l2_buf_type
    int ret;

    VIDEO_LOGI("######## %s", __func__);

    camera_buf_type = (unsigned int)V4L2_BUF_TYPE_VIDEO_CAPTURE;
    ret = ioctl(g_video_fd, VIDIOC_STREAMON, &camera_buf_type);
    if (ret < 0) {
        VIDEO_LOGE("VIDIOC_STREAMON fail.");
        return FAILURE;
    }

    return SUCCESS;
}

static int set_stream_off(void)
{
    unsigned int camera_buf_type; // enum v4l2_buf_type
    int ret;

    VIDEO_LOGI("######## %s", __func__);

    camera_buf_type = (unsigned int)V4L2_BUF_TYPE_VIDEO_CAPTURE;
    ret = ioctl(g_video_fd, VIDIOC_STREAMOFF, &camera_buf_type);
    if (ret < 0) {
        VIDEO_LOGE("VIDIOC_STREAMOFF fail.");
        return FAILURE;
    }

    return SUCCESS;
}

/**
 *
 * returns
 *         1 -
 *         0 -
 */
static int events_up(void)
{
    int ret = 0;
    fd_set rfds;

    struct timeval tv;

    memset(&tv, 0, sizeof(struct timeval));
    tv.tv_sec = 2;
    tv.tv_usec = 0;

    FD_ZERO(&rfds);

    FD_SET(g_video_fd, &rfds);

    ret = select(g_video_fd + 1, &rfds, NULL, NULL, &tv);
    if (ret < 0) {
        if (g_usb_video_quit != TRUE) {
            VIDEO_LOGE("select fail.");
        }
    } else if (ret == 0) {
        VIDEO_LOGW("timeout.");
    } else {
        VIDEO_LOGW("stream ok\n");
        return TRUE;
    }

    return FALSE;
}

int usb_video_init(void)
{
    VIDEO_LOGI("######## %s", __func__);

    stream_bufs_init();

    return SUCCESS;
}

int usb_video_deinit(void)
{
    VIDEO_LOGI("######## %s", __func__);

    stream_bufs_deinit();

    del_format_frame_node_all();

    return SUCCESS;
}

int usb_video_open(void)
{
    int flags = O_RDWR | O_NONBLOCK;

    VIDEO_LOGI("######## %s", __func__);

    g_video_fd = open(USB_VIDEO_DEV, flags);
    if (g_video_fd < 0) {
        VIDEO_LOGE("open %s fail.", USB_VIDEO_DEV);
        return FAILURE;
    }

    usb_video_get_attr();
    usb_video_set_attr();

    return SUCCESS;
}

int usb_video_close(void)
{
    VIDEO_LOGI("######## %s", __func__);

    if (close(g_video_fd) < 0) {
        VIDEO_LOGE("close %s fail.", USB_VIDEO_DEV);
        return FAILURE;
    } else {
        g_video_fd = INVALID_HANDLE;
    }

    return SUCCESS;
}

/* strean on */
static struct v4l2_buffer g_dump_buff = {0};

int usb_video_start(void)
{
    int i, pixelformat = 0;
    struct v4l2_requestbuffers reqbuf;

    VIDEO_LOGI("######## %s", __func__);

    memset(&reqbuf, 0, sizeof(struct v4l2_requestbuffers));
    reqbuf.count = STREAM_BUF_NUMS;
    reqbuf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
#ifndef USE_V4L2_MEMORY_MMAP
    reqbuf.memory = V4L2_MEMORY_USERPTR;
#else
    reqbuf.memory = V4L2_MEMORY_MMAP;
#endif
    set_reqbufs(&reqbuf);

    for (i = 0; i < g_reqbufs_num; ++i) {
        memset(&g_dump_buff, 0, sizeof(struct v4l2_buffer));
#ifndef USE_V4L2_MEMORY_MMAP
        if (g_stream_bufs[i].ptr == NULL || g_stream_bufs[i].length == 0) {
            VIDEO_LOGW("stream_bufs[%d] is invalid.", i);
        } else {
            g_dump_buff.index = g_stream_bufs[i].index;
            g_dump_buff.length = g_stream_bufs[i].length;
            g_dump_buff.m.userptr = (unsigned long)g_stream_bufs[i].ptr;
            g_dump_buff.memory = V4L2_MEMORY_USERPTR;
            g_dump_buff.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
            set_qbuf(&g_dump_buff);
        }
#else
        g_dump_buff.index = g_stream_bufs[i].index;
        g_dump_buff.memory = V4L2_MEMORY_MMAP;
        g_dump_buff.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        set_querybuf(&g_dump_buff);

        g_stream_bufs[i].ptr = (unsigned char *)mmap(NULL, g_dump_buff.length, PROT_READ | PROT_WRITE, MAP_SHARED, g_video_fd, g_dump_buff.m.offset);
        if (MAP_FAILED == g_stream_bufs[i].ptr) {
            VIDEO_LOGE("mmap fail.");
            return FAILURE;
        }

        g_stream_bufs[i].length = g_dump_buff.length;
        set_qbuf(&g_dump_buff);
#endif

    }
    set_stream_on();

    get_cur_fmt(&pixelformat);
    get_cur_param();

    VIDEO_LOGT("\nUSB Video Running...\n");

    return SUCCESS;
}

/* stream off */
int usb_video_stop(void)
{
    VIDEO_LOGI("######## %s", __func__);

    set_stream_off();

    return SUCCESS;
}

int usb_video_dump(char* buffer, int len)
{
    int ret_val = -1;

    if (events_up()) {
        memset(&g_dump_buff, 0, sizeof(struct v4l2_buffer));
        if (events_up()) {
            /* Get stream. */
            set_dqbuf(&g_dump_buff);

            printf("size:%d\n", g_dump_buff.bytesused);
            if (len < g_dump_buff.bytesused) {
                VIDEO_LOGE("buffer len is too small, exp_size=%d, acl_size=%d.\n", g_dump_buff.bytesused, len);
                ret_val = -1;
            } else {
                memcpy(buffer, g_stream_bufs[g_dump_buff.index].ptr, g_dump_buff.bytesused);
                ret_val = g_dump_buff.bytesused;
            }

            /* Release buf to driver. */
            set_qbuf(&g_dump_buff);
        }
    }

    return ret_val;
}
