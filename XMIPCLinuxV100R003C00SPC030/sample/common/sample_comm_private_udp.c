#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <errno.h>
#include <time.h>

#include "sample_comm_private_udp.h"

#define MAX_PKT_SIZE 1400               // 推荐MTU大小

static xmedia_s32 g_sockfd;
static xmedia_s32 g_sn_cnt;
static xmedia_bool g_sock_inited = XMEDIA_FALSE;
static sample_socket_packet_head g_packet_head = {0};
struct sockaddr_in g_dest_addr = {0};

static sample_socket_packet_head *get_packet_head(xmedia_s32 sn, xmedia_s32 len_payload, xmedia_u8 bframe_end, xmedia_u8 bslice_end, xmedia_u32 pts)
{
    sample_socket_packet_head *head = &g_packet_head;

    head->magic = 0x5a5a5a5a;
    head->sn = sn;
    head->len_payload = len_payload;
    head->bframe_end = bframe_end;
    head->bslice_end = bslice_end;
    head->rsv1 = 0;
    head->rsv2 = 0;
    head->pts = pts;

    return head;
}

static xmedia_s32 socket_get_fd(xmedia_void)
{
    return g_sockfd;
}

xmedia_s32 sample_comm_socket_lowdelay_send_init(xmedia_void)
{
    xmedia_s32 opt;
    xmedia_s32 priority;
    xmedia_s32 enable;

    if(g_sock_inited) {
        SAMPLE_PRT("socket inited!\n");
        return XMEDIA_SUCCESS;
    }

    g_sn_cnt = 0;

    g_sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (g_sockfd < 0) {
        SAMPLE_PRT("socket creation failed\n");
        return XMEDIA_FAILURE;
    }

    // 设置socket为低延迟模式
    opt = 1;
    setsockopt(g_sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    setsockopt(g_sockfd, SOL_SOCKET, SO_REUSEPORT, &opt, sizeof(opt));

    priority = 6;
    setsockopt(g_sockfd, SOL_SOCKET, SO_PRIORITY, &priority, sizeof(priority));

    enable = 1;
    setsockopt(g_sockfd, SOL_SOCKET, SO_TIMESTAMPING, &enable, sizeof(enable));

    g_dest_addr.sin_family = AF_INET;
    g_dest_addr.sin_port = htons(TARGET_PORT);
    if (inet_pton(AF_INET, TARGET_IP, &g_dest_addr.sin_addr) <= 0) {
        SAMPLE_ERR("sin_addr error!\n");
        close(g_sockfd);
        return XMEDIA_FAILURE;
    }

    g_sock_inited = XMEDIA_TRUE;

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_socket_lowdelay_send_deinit(xmedia_void)
{
    if(!g_sock_inited) {
        SAMPLE_PRT("socket has deinit!\n");
        return XMEDIA_SUCCESS;
    }

    g_sn_cnt = 0;
    close(g_sockfd);

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_socket_lowdelay_send_stream_data(xmedia_venc_stream *st_stream)
{
    if (!g_sock_inited) {
        return XMEDIA_FAILURE;
    }

    if (st_stream  == XMEDIA_NULL) {
        SAMPLE_ERR("st_stream null!\n");
        return XMEDIA_FAILURE;
    }

    xmedia_s32 i, j;
    xmedia_u32 send_count = 0;
    xmedia_u32 total_size = 0;
    xmedia_u32 send_size = 0;
    xmedia_u8 send_buff[MAX_PKT_SIZE] = { 0 };
    xmedia_u8 *st_start = XMEDIA_NULL;
    xmedia_s32 fd_sock = socket_get_fd();
    sample_socket_packet_head *head = XMEDIA_NULL;
    xmedia_s32 head_len = sizeof(sample_socket_packet_head);
    xmedia_s32 data_len = MAX_PKT_SIZE - head_len;
    xmedia_u32 pts = 0;
    xmedia_u8 bframe_end = 0;

    for (i = 0; i < st_stream->pack_count; i++) {
        st_start = st_stream->pack[i].vir_addr + st_stream->pack[i].offset;
        total_size = st_stream->pack[i].len - st_stream->pack[i].offset;
        bframe_end = st_stream->pack[i].is_frame_end;
        send_count = total_size / data_len;
        pts = st_stream->pack[i].pts / 1000;

        if (send_count == 0) {
            ++g_sn_cnt;
            head = get_packet_head(g_sn_cnt, total_size, bframe_end, 0, pts);
            memcpy(send_buff, (xmedia_u8 *)head, head_len);
            memcpy(send_buff + head_len, st_start, total_size);
            send_size = sendto(fd_sock, send_buff, total_size + head_len, MSG_DONTWAIT,
                (struct sockaddr*)&g_dest_addr, sizeof(g_dest_addr));
            if (send_size < 0) {
                SAMPLE_ERR("send stream error %s\n", strerror(errno));
            }
        } else {
            for (j = 0; j < send_count; j++) {
                ++g_sn_cnt;
                if (total_size - (j + 1) * data_len == 0) {
                    head = get_packet_head(g_sn_cnt, data_len, bframe_end, 0, pts);
                } else {
                    head = get_packet_head(g_sn_cnt, data_len, 0, 0, pts);
                }

                memcpy(send_buff, (xmedia_u8 *)head, head_len);
                memcpy(send_buff + head_len, st_start + j * data_len, data_len);
                send_size = sendto(fd_sock, send_buff, MAX_PKT_SIZE, MSG_DONTWAIT,
                    (struct sockaddr*)&g_dest_addr, sizeof(g_dest_addr));
                if (send_size < 0) {
                    SAMPLE_ERR("send stream error %s\n", strerror(errno));
                }
            }

            if (total_size - j * data_len != 0) {
                ++g_sn_cnt;
                head = get_packet_head(g_sn_cnt, total_size - j * data_len, bframe_end, 0, pts);
                memcpy(send_buff, (xmedia_u8 *)head, head_len);
                memcpy(send_buff + head_len, st_start + j * data_len, total_size - j * data_len);
                send_size = sendto(fd_sock, send_buff, (total_size - j * data_len) + head_len, MSG_DONTWAIT,
                    (struct sockaddr*)&g_dest_addr, sizeof(g_dest_addr));
                if (send_size < 0) {
                    SAMPLE_ERR("send stream error %s\n", strerror(errno));
                }
            }
        }
    }

    return XMEDIA_SUCCESS;
}