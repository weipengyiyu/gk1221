/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#ifndef __XMEDIA_IR_H__
#define __XMEDIA_IR_H__

#include "xmedia_type.h"
#include "xmedia_errcode.h"
#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif

typedef enum {
    XMEDIA_IR_KEY_STATUS_DOWN = 0,
    XMEDIA_IR_KEY_STATUS_HOLD,
    XMEDIA_IR_KEY_STATUS_UP,
    XMEDIA_IR_KEY_STATUS_BUTT
} xmedia_key_status;


xmedia_s32 xmedia_ir_init(xmedia_void);

xmedia_s32 xmedia_ir_deinit(xmedia_void);

xmedia_s32 xmedia_ir_enable(xmedia_bool benable);

xmedia_s32 xmedia_ir_get_value_with_protocol(xmedia_key_status *press_status, xmedia_u64 *keyid,
                                      xmedia_char *protocol_name, xmedia_s32 name_size, xmedia_u32 timeout);

xmedia_s32 xmedia_ir_set_fetch_mode(xmedia_s32 mode);

xmedia_s32 xmedia_ir_get_symbol(xmedia_u64* first, xmedia_u64* second, xmedia_u32 timeout);

xmedia_s32 xmedia_ir_enable_keyup(xmedia_bool benable);

xmedia_s32 xmedia_ir_enable_repeat_key(xmedia_bool benable);

xmedia_s32 xmedia_ir_set_repeat_key_timeout(xmedia_u32 timeout);

xmedia_s32 xmedia_ir_reset(xmedia_void);

xmedia_s32 xmedia_ir_enable_protocol(xmedia_char* protocol_name);

xmedia_s32 xmedia_ir_disable_protocol(xmedia_char* protocol_name);

xmedia_s32 xmedia_ir_get_protocol_enabled(xmedia_char* protocol_name, xmedia_bool *benabled);

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif

#endif
