#ifndef __SAMPLE_COMM_PRIVATE_UDP_H__
#define __SAMPLE_COMM_PRIVATE_UDP_H__

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif

#include "xmedia_type.h"
#include "xmedia_debug.h"
#include "sample_comm.h"
#include "sample_comm_sys.h"
#include "sample_comm_venc.h"

typedef struct {
    xmedia_s32 magic;//0x5a5a5a5a
    xmedia_s32 sn;//包计数
    xmedia_s32 len_payload;//实际ES长度
    xmedia_u8 bframe_end;//标识是否是帧尾
    xmedia_u8 bslice_end;//标识是否是SLICE尾部
    xmedia_u8 rsv1;
    xmedia_u8 rsv2;
    xmedia_u32 pts;  // pts
} sample_socket_packet_head;

#define TARGET_IP    "192.168.16.233"   // 接收端IP
#define TARGET_PORT  8000               // 接收端端口

xmedia_s32 sample_comm_socket_lowdelay_send_init(xmedia_void);
xmedia_s32 sample_comm_socket_lowdelay_send_deinit(xmedia_void);
xmedia_s32 sample_comm_socket_lowdelay_send_stream_data(xmedia_venc_stream *st_stream);

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif

#endif