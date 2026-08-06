#ifndef __DRV_IR_IOCTL_H__
#define __DRV_IR_IOCTL_H__

#include "xmedia_type.h"
#include "drv_type_ioctl.h"

/********************************* Ioctl definitions ************/
/* 1:check keyup */
#define CMD_IR_ENABLE_KEYUP _IOW(IOC_TYPE_IR, 0x1, xmedia_u32)

/* 1:check repkey, 0:hardware behave */
#define CMD_IR_ENABLE_REPKEY _IOW(IOC_TYPE_IR, 0x2, xmedia_u32)
#define CMD_IR_SET_REPKEY_TIMEOUT _IOW(IOC_TYPE_IR, 0x3, xmedia_u32)

/* 1:enable ir, 0:disable ir */
#define CMD_IR_SET_ENABLE _IOW(IOC_TYPE_IR, 0x4, xmedia_u32)
#define CMD_IR_RESET _IO(IOC_TYPE_IR, 0x5)
#define CMD_IR_SET_BLOCKTIME _IOW(IOC_TYPE_IR, 0x6, xmedia_u32)
#define CMD_IR_SET_FORMAT _IOW(IOC_TYPE_IR, 0x7, xmedia_u32)
#define CMD_IR_SET_BUF _IOW(IOC_TYPE_IR, 0x8, xmedia_u32)

/* raw symbol fetch(1) or key fetch(0) */
#define CMD_IR_SET_FETCH_METHOD _IOW(IOC_TYPE_IR, 0x9, xmedia_u32)

/* enable or disalbe a protocol */
#define CMD_IR_SET_PROT_ENABLE _IOW(IOC_TYPE_IR, 0xa, xmedia_u32)
#define CMD_IR_SET_PROT_DISABLE _IOW(IOC_TYPE_IR, 0xb, xmedia_u32)
#define CMD_IR_GET_PROT_ENABLED _IOWR(IOC_TYPE_IR, 0xc, xmedia_u32)

#endif /* __DRV_IR_IOCTL_H__ */
