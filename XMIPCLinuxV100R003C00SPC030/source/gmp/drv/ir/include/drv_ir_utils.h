/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#ifndef __IR_UTILS_H__
#define __IR_UTILS_H__

#include "xmedia_type.h"

#define ir_debug DEBUG_IR
#define ir_info  INFO_IR
#define ir_error ERR_IR
#define ir_warn  WARN_IR

xmedia_void  ir_insert_key_tail(ir_buffer *head, key_attr *key);
key_attr *ir_first_write_key(ir_buffer *head);
key_attr *ir_first_read_key(ir_buffer *head);
key_attr *ir_get_write_key_n(ir_buffer *head, xmedia_u32 n);
key_attr *ir_get_prev_write_key(ir_buffer *head);
key_attr *ir_get_read_key_n(ir_buffer *head, xmedia_u32 n);
key_attr *ir_next_reader_clr_inc(ir_buffer *head);
key_attr *ir_reader_inc(ir_buffer *head);
/* return 1 while d is in [min, max] */
static inline xmedia_s32 data_fallin(xmedia_u32 d, xmedia_u32 min, xmedia_u32 max)
{
    return (d >= min && d <= max);
}
#define TO_STR(is_pulse)    ((is_pulse) ? "pulse" : "space")
static inline xmedia_s32 geq_margin(xmedia_u32 d1, xmedia_u32 d2, xmedia_u32 margin)
{
    return d1 > (d2 - margin);
}

static inline xmedia_s32 eq_margin(xmedia_u32 d1, xmedia_u32 d2, xmedia_u32 margin)
{
    return ((d1 > (d2 - margin)) && (d1 < (d2 + margin)));
}
typedef struct {
    xmedia_u32  duration;
    xmedia_u32  pulse;          /* 1:pulse  0:space */
} ir_signal;
static inline xmedia_u32 is_transition(ir_signal *x, ir_signal *y)
{
    return x->pulse != y->pulse;
}

static inline xmedia_void decrease_duration(ir_signal *signal, xmedia_u32 duration)
{
    if (duration > signal->duration) {
        signal->duration = 0;
    } else {
        signal->duration -= duration;
    }
}
#endif