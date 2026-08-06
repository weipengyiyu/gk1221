/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#include <linux/device.h>
#include <linux/module.h>
#include <linux/moduleparam.h>
#include <linux/fs.h>
#include <asm/uaccess.h>
#include <asm/io.h>
#include <asm/delay.h>
#include <linux/poll.h>
#include <linux/interrupt.h>
#include <linux/types.h>
#include <linux/sched.h>
#include <linux/spinlock.h>

#include "drv_ir.h"
#include "drv_ir_protocol.h"
#include "drv_ir_utils.h"

#define RC5_NBITS           14
#define CHECK_RC5X_NBITS    8
#define RC5_UNIT            889 /* us */
#define RC5_HEADER_PULSE    (2 * RC5_UNIT)

#define RC5_BIT_START       (1 * RC5_UNIT)
#define RC5_BIT_END         (1 * RC5_UNIT)
#define RC5X_SPACE          (4 * RC5_UNIT)
#define SCALE_FACTOR    100

typedef enum {
    STATE_INACTIVE,         /* 0 */
    STATE_BIT_START,
    STATE_BIT_END,
    STATE_CHECK_RC5X,
    STATE_FINISHED,
} rc5_state;

typedef struct {
    rc5_state state;
    xmedia_u64    bits;
    xmedia_u64    scancode;
    xmedia_s32    count;
    key_attr  this_key;
    key_attr  last_key;
    xmedia_s32    has_last_key;
    ir_signal prev_signal;
} rc5_ir;

struct rc5_timer{
    xmedia_u32 index;
    struct timer_list rc5_timer_list;
};

static rc5_ir g_rc5_data[MAX_RC5_INFR_NR];
static xmedia_ulong g_rc5_repeat_next_time[MAX_RC5_INFR_NR];
static struct rc5_timer g_rc5_timer[MAX_RC5_INFR_NR];

static xmedia_void rc5_keyup_proc(struct timer_list *ptimer)
{
    key_attr *last_key = NULL;
    struct rc5_timer *curtimer = from_timer(curtimer,ptimer,rc5_timer_list);
    if (curtimer->index >= MAX_RC5_INFR_NR) {
        ir_info("rc6 keyup timer, i > MAX_RC6_INFR_NR!\n");
        return;
    }

    last_key = &g_rc5_data[curtimer->index].last_key;
    if (g_rc5_data[curtimer->index].has_last_key &&
        last_key->key_stat != KEY_STAT_UP) {
        last_key->key_stat = KEY_STAT_UP;
        if (g_ir_local.key_up_event) {
            ir_insert_key_tail(g_ir_local.key_buf, last_key);
            wake_up_interruptible(&g_ir_local.read_wait);
        }
    }
}
xmedia_void rc5_init(xmedia_void)
{
    xmedia_s32 i;
    for (i = 0; i < MAX_RC5_INFR_NR; i++) {
        timer_setup(&g_rc5_timer[i].rc5_timer_list,rc5_keyup_proc,0);
    }

    osal_memset(g_rc5_data, 0, sizeof(rc5_ir) * MAX_RC5_INFR_NR);
}
xmedia_void rc5_exit(xmedia_void)
{
    xmedia_s32 i;
    for (i = 0; i < MAX_RC5_INFR_NR; i++) {
        del_timer_sync(&g_rc5_timer[i].rc5_timer_list);
    }
}
static xmedia_s32 ir_rc5_decode(rc5_ir *data, ir_signal signal, ir_protocol *ip)
{
    xmedia_s32 i = ip->priv;
    if (i > MAX_RC5_INFR_NR) {
        goto out;
    }

    if (!geq_margin(signal.duration, RC5_UNIT, RC5_UNIT / 2)) { /* 2:RC5_UNIT half */
        goto out;
    }

again:
    ir_debug("RC5 decode started at state %i (%uus %s)\n",
               data->state, signal.duration, TO_STR(signal.pulse));

    if (!geq_margin(signal.duration, RC5_UNIT, RC5_UNIT / 2)) { /* 2:RC5_UNIT half */
        return 0;
    }

    switch (data->state) {
        case STATE_INACTIVE:
            if (!signal.pulse) {
                break;
            }

            data->state = STATE_BIT_START;
            data->count = 1;
            data->bits = 0;

            osal_memset(&data->this_key, 0, sizeof(key_attr));

            /* we just need enough bits to get to STATE_CHECK_RC5X */
            decrease_duration(&signal, RC5_BIT_START);
            goto again;
            /* fall-through */
        case STATE_BIT_START:
            if (!eq_margin(signal.duration, RC5_BIT_START, RC5_UNIT / 2)) { /* 2:RC5_UNIT half */
                break;
            }

            data->bits <<= 1;
            if (!signal.pulse) {
                data->bits |= 1;
            }

            data->count++;
            data->state = STATE_BIT_END;
            return 0;

        case STATE_BIT_END:
            if (!is_transition(&signal, &data->prev_signal)) {
                break;
            }

            if (data->count == ip->attr.wanna_bits) {
                data->scancode = data->bits;
                data->this_key.lower = data->scancode & 0x7ff;
                data->this_key.upper = 0;
                data->state = STATE_FINISHED;
            } else if (data->count == CHECK_RC5X_NBITS) {
                data->state = STATE_CHECK_RC5X;
            } else {
                data->state = STATE_BIT_START;
            }

            decrease_duration(&signal, RC5_BIT_END);
            goto again;
            /* fall-through */
        case STATE_CHECK_RC5X:

            data->state = STATE_BIT_START;
            goto again;
            /* fall-through */
        case STATE_FINISHED:
            if (signal.pulse) {
                break;
            }

            data->state = STATE_INACTIVE;
            return 0;
        default:
            break;
    }

out:
    ir_info("RC5 decode failed at state %i (%uus %s), data->count:%d\n",
              data->state, signal.duration, TO_STR(signal.pulse), data->count);
    data->state = STATE_INACTIVE;
    return -EINVAL;
}

xmedia_s32 rc5_match_find_burst(ir_buffer *head, ir_protocol *ip, key_attr *symbol)
{
    xmedia_s32 n;
    xmedia_s32 i;

    for (i = head->reader + 1, n = 1; n < MAX_DATA_BITS; n++, i++) {
        if (i >= MAX_SYMBOL_NUM) {
            i -= MAX_SYMBOL_NUM;
        }
        symbol = &head->buf[i];
        if (!symbol->upper && !symbol->lower) {
            ir_debug("%s->%d, needs more data\n",
                       __func__, __LINE__);
            return 0;
        }
        ir_debug("rc5, frame matching. symbol[l,u]:[%d, %d] at %d,"\
                   "burst:[p, s, f]:[%d, %d, %d]\n",
                   (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper, i,
                   ip->attr.burst.pluse, ip->attr.burst.space,
                   ip->attr.burst.factor);
        /* ignore lower symbol. */
        if (symbol->upper > ip->attr.burst.maxs ||
            data_fallin(symbol->upper,
                        ip->attr.burst.mins,
                        ip->attr.burst.maxs)) {
            ir_debug("rc5, frame matching: burst match at %d. symbol[l,u]:[%d, %d],"\
                       "burst:[p, s, f]:[%d, %d, %d]\n", i,
                       (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper,
                       ip->attr.burst.pluse, ip->attr.burst.space,
                       ip->attr.burst.factor);
            if (n >= ip->attr.burst_offset) {
                n = n - ip->attr.burst_offset;
            } else {
                n = ip->attr.burst_offset - n;
            }

            if (n <= RC5_BURST_OFFSET) {
                ir_debug(KERN_DEBUG"%s->%d, rc5 frame err matching :"\
                           " burst at %d, (n=%d), frame match!\n",
                           __func__, __LINE__, i, n);
                return 1;
            } else {
                ir_debug(KERN_DEBUG "%s->%d, rc5 frame err matching :"\
                           " burst at %d,(n=%d), frame not match!\n",
                           __func__, __LINE__, i, n);
                return 2; /* 2:resulr is IR_MATCH_NOT_MATCH */
            }
        }
    }
    return -1;
}

/*
 * call condition:
 * if rc5_match return not match, this routine will be called.
 */
ir_match_result rc5_match_error_handle(ir_match_type type, ir_buffer *head, ir_protocol *ip)
{
    key_attr *symbol;
    xmedia_s32 ret;

    symbol = &head->buf[head->reader];
    if (!symbol->upper && !symbol->lower) {
        return IR_MATCH_NOT_MATCH;
    }

    switch (type) {
        case IR_MTT_HEADER:
            ir_debug("rc5, header matching. symbol[l,u]:[%d, %d],"\
                       "header:[p, s, f]:[%d, %d, %d]\n",
                       (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper,
                       ip->attr.header.pluse, ip->attr.header.space,
                       ip->attr.header.factor);

            if (key_match_phase(symbol, &ip->attr.header) == 0) {
                ir_debug("rc5, header matching: match!\n");
                return IR_MATCH_MATCH;
            }
            ir_debug("rc5, header matching: header mismatch!\n");
            break;
        case IR_MTT_FRAME:
            ir_debug("rc5, frame matching. symbol[l,u]:[%d, %d],"\
                       "header:[p, s, f]:[%d, %d, %d]\n",
                       (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper,
                       ip->attr.header.pluse, ip->attr.header.space,
                       ip->attr.header.factor);

            if (key_match_phase(symbol, &ip->attr.header)) {
                ir_debug("rc5, frame matching: header mismatch!\n");
                return IR_MATCH_NOT_MATCH;
            }
            ir_debug("rc5, frame matching, header match at:%d, [l, u]:[%d, %d]\n",
                       head->reader, (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper);
            /* try find burst. */
            ret = rc5_match_find_burst(head, ip, symbol);
            if (ret == 0) {
                return IR_MATCH_NEED_MORE_DATA;
            } else if (ret == 1) {
                return IR_MATCH_MATCH;
            } else if (ret == 2) { /* 2:rc5_match_find_burst result is IR_MATCH_NOT_MATCH */
                return IR_MATCH_NOT_MATCH;
            }

            ir_debug("%s->%d, burst not found!\n", __func__, __LINE__);
            break;
        default:
            break;
    }
    return IR_MATCH_NOT_MATCH;
}
/*
 * call condition:
 * if parse_rc5 returns !0, this routine can be called.
 */
xmedia_void rc5_parse_error_handle(ir_priv *ir, ir_protocol *ip,
                               ir_buffer *symb_head, ir_buffer *key_head)
{
    key_attr *symbol;

    symbol = &symb_head->buf[symb_head->reader];
    while ((symbol->upper || symbol->lower)) {
        /* clear symbols till burst appears. */
        ir_debug("%s->%d, process symbol:[l,u] at %d:[%d, %d]\n",
                   __func__, __LINE__, symb_head->reader,
                   (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper);
        if (symbol->upper > ip->attr.burst.maxs ||
            data_fallin(symbol->upper, ip->attr.burst.mins, ip->attr.burst.maxs)) {
            (xmedia_void)ir_next_reader_clr_inc(symb_head);
            break;
        }
        symbol = ir_next_reader_clr_inc(symb_head);
    }
}

ir_match_result rc5_match(ir_match_type type,
                          ir_buffer *head,
                          const ir_protocol *ip)
{
    key_attr *symbol;
    xmedia_s32 n;
    symbol = &head->buf[head->reader];
    if (!symbol->upper && !symbol->lower) {
        return IR_MATCH_NOT_MATCH;
    }

    switch (type) {
        case IR_MTT_HEADER:
            ir_debug("rc5, header matching. symbol[l,u]:[%d, %d],"\
                       "header:[p, s, f]:[%d, %d, %d]\n",
                       (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper,
                       ip->attr.header.pluse, ip->attr.header.space,
                       ip->attr.header.factor);

            if (key_match_phase(symbol, &ip->attr.header) == 0) {
                ir_debug("rc5, header matching: match!\n");
                return IR_MATCH_MATCH;
            }
            ir_debug("rc5, header matching: header mismatch!\n");
            break;
        case IR_MTT_FRAME:
            ir_debug("rc5, frame matching. symbol[l,u]:[%d, %d],"\
                       "header:[p, s, f]:[%d, %d, %d]\n",
                       (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper,
                       ip->attr.header.pluse, ip->attr.header.space,
                       ip->attr.header.factor);

            if (key_match_phase(symbol, &ip->attr.header)) {
                ir_debug("rc5, frame matching: header mismatch!\n");
                return IR_MATCH_NOT_MATCH;
            }
            ir_debug("rc5, frame matching, header match at:%d, [l, u]:[%d, %d]\n",
                       head->reader, (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper);
            /* try find burst. */
            n = head->reader + ip->attr.burst_offset + 1;
            if (n >= MAX_SYMBOL_NUM) {
                n -= MAX_SYMBOL_NUM;
            }
            symbol = &head->buf[n];
            /* ignore lower symbol. */
            if (symbol->upper > ip->attr.burst.maxs ||
                data_fallin(symbol->upper,
                            ip->attr.burst.mins,
                            ip->attr.burst.maxs)) {
                ir_debug("rc5, frame matching: burst match at %d."\
                           " symbol[l,u]:[%d, %d],"\
                           "burst:[p, s, f]:[%d, %d, %d]\n", head->reader,
                           (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper,
                           ip->attr.burst.pluse, ip->attr.burst.space,
                           ip->attr.burst.factor);

                return IR_MATCH_MATCH;
            }
            ir_debug("%s->%d, burst not found!\n", __func__, __LINE__);
            break;
        default:
            break;
    }
    return IR_MATCH_NOT_MATCH;
}

xmedia_void rc5_out_process(ir_priv *ir, ir_protocol *ip, rc5_ir *rc5, ir_buffer *wr, xmedia_s32 *pcnt)
{
    rc5->has_last_key = 1;
    osal_memcpy(&rc5->last_key, &rc5->this_key, sizeof(key_attr));

    if (g_time_out_flag == XMEDIA_TRUE) {
        g_time_out_flag = XMEDIA_FALSE;
        rc5->last_key.key_stat = KEY_STAT_UP;
        if (ir->key_up_event) {
            ir_insert_key_tail(wr, &rc5->last_key);
        }
        *pcnt = *pcnt + 1;
    } else {
        if (ip->key_hold_timeout_time == 0) {
            g_rc5_timer[ip->priv].rc5_timer_list.expires = jiffies +
                                          msecs_to_jiffies(ir->key_hold_timeout_time);
        } else {
            g_rc5_timer[ip->priv].rc5_timer_list.expires = jiffies +
                                          msecs_to_jiffies(ip->key_hold_timeout_time);
        }

        g_rc5_timer[ip->priv].index = ip->priv;
        add_timer(&g_rc5_timer[ip->priv].rc5_timer_list);
    }

    return;
}


xmedia_s32 parse_rc5(ir_priv *ir, ir_protocol *ip,
                 ir_buffer *rd, ir_buffer *wr)
{
    ir_signal ir_pulse;
    ir_signal ir_space;
    rc5_ir *rc5 = NULL;
    key_attr *symbol = NULL;
    xmedia_s32 ret;
    xmedia_s32 i;
    xmedia_s32 fail;
    xmedia_s32 cnt = 0;
    xmedia_s32 flag;
    xmedia_s32 flag2;

    if (ip->priv >= MAX_RC5_INFR_NR) {
        ir_error("ip->pirv > MAX_RC5_INFR_NR!\n");
        return -1;
    }
    rc5 = &g_rc5_data[ip->priv];
    symbol = &rd->buf[rd->reader];
    fail = i = 0;
    rc5->state = STATE_INACTIVE;
    while (symbol != NULL && symbol->lower && symbol->upper && !fail) {
        ir_debug("%s->%d, parse symbol [l, u]:[%d, %d] at %d\n",
                   __func__, __LINE__,
                   (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper,
                   rd->reader);

        ir_pulse.duration = symbol->lower;
        ir_pulse.pulse = 1;
        ret = ir_rc5_decode(rc5, ir_pulse, ip);
        if (ret) {
            fail++;
        }
        rc5->prev_signal = ir_pulse;
        ir_space.duration = symbol->upper;
        ir_space.pulse = 0;
        ret = ir_rc5_decode(rc5, ir_space, ip);
        if (ret) {
            fail++;
        }
        rc5->prev_signal = ir_space;
        symbol = ir_next_reader_clr_inc(rd);
        if (rc5->state == STATE_FINISHED ||
            rc5->state == STATE_INACTIVE) {
            break;
        }
    }
    if (fail) {
        ir_info("errors occured while decod rc5 frame,"\
                  " discard this frame!\n");
        return -1;
    }

    osal_memcpy(rc5->this_key.protocol_name, ip->ir_code_name, PROTOCOL_NAME_SZ);

    del_timer_sync(&g_rc5_timer[ip->priv].rc5_timer_list);
    /* if a repeat key. */
    flag = rc5->has_last_key &&
           (rc5->this_key.lower == rc5->last_key.lower && rc5->this_key.upper == rc5->last_key.upper) &&
           (rc5->last_key.key_stat != KEY_STAT_UP);
    if (flag) {
        if (ir->key_repeat_event &&
            time_after(jiffies, g_rc5_repeat_next_time[ip->priv])) {
            rc5->last_key.key_stat = KEY_STAT_HOLD;
            ir_insert_key_tail(wr, &rc5->last_key);
            g_rc5_repeat_next_time[ip->priv] = jiffies +
                                             msecs_to_jiffies(ir->key_repeat_interval);
            cnt++;
        }
        goto out;
    }
    /* if a new key recevied, send a key up event of last key. */
    flag2 = rc5->has_last_key &&
            rc5->last_key.key_stat != KEY_STAT_UP &&
            (rc5->last_key.lower != rc5->this_key.lower ||
            rc5->last_key.upper != rc5->this_key.upper);
    if (flag2) {
        rc5->last_key.key_stat = KEY_STAT_UP;
        if (ir->key_up_event) {
            ir_insert_key_tail(wr, &rc5->last_key);
        }
        cnt++;
    }
    /* the new key */
    rc5->this_key.key_stat = KEY_STAT_DOWN;
    ir_insert_key_tail(wr, &rc5->this_key);
    cnt++;
    g_rc5_repeat_next_time[ip->priv] = jiffies +
                                     msecs_to_jiffies(ir->key_repeat_interval);
out:
    rc5_out_process(ir, ip, rc5, wr, &cnt);

    return cnt ? 0 : -1;
}

xmedia_void extended_rc5_out_process(ir_priv *ir, ir_protocol *ip, rc5_ir *rc5, ir_buffer *wr, xmedia_s32 *pcnt)
{
    rc5->has_last_key = 1;
    osal_memcpy(&rc5->last_key, &rc5->this_key, sizeof(key_attr));

    if (g_time_out_flag == XMEDIA_TRUE) {
        g_time_out_flag = XMEDIA_FALSE;
        rc5->last_key.key_stat = KEY_STAT_UP;
        if (ir->key_up_event) {
            ir_insert_key_tail(wr, &rc5->last_key);
        }
        *pcnt = *pcnt + 1;
    } else {
        if (ip->key_hold_timeout_time == 0) {
            g_rc5_timer[ip->priv].rc5_timer_list.expires = jiffies +
                                          msecs_to_jiffies(ir->key_hold_timeout_time);
        } else {
            g_rc5_timer[ip->priv].rc5_timer_list.expires = jiffies +
                                          msecs_to_jiffies(ip->key_hold_timeout_time);
        }

        g_rc5_timer[ip->priv].index = ip->priv;
        add_timer(&g_rc5_timer[ip->priv].rc5_timer_list);
    }

    return;
}

/* extended rc5 handles */
xmedia_s32 parse_extended_rc5(ir_priv *ir, ir_protocol *ip,
                          ir_buffer *rd, ir_buffer *wr)
{
    ir_signal ir_pulse;
    ir_signal ir_space;
    rc5_ir *rc5 = NULL;
    key_attr *symbol = NULL;
    xmedia_s32 ret;
    xmedia_s32 i;
    xmedia_s32 fail;
    xmedia_s32 cnt = 0;
    xmedia_s32 flag;
    xmedia_s32 flag2;

    if (ip->priv >= MAX_RC5_INFR_NR) {
        ir_error("ip->pirv > MAX_RC5_INFR_NR!\n");
        return -1;
    }

    rc5 = &g_rc5_data[ip->priv];
    symbol = &rd->buf[rd->reader];
    fail = i = 0;
    rc5->state = STATE_INACTIVE;
    flag = symbol && symbol->lower && symbol->upper && !fail;
    while (flag) {
        ir_debug("%s->%d, parse symbol [l, u]:[%d, %d] at %d\n",
                   __func__, __LINE__,
                   (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper,
                   rd->reader);

        ir_pulse.duration = symbol->lower;
        ir_pulse.pulse = 1;
        ret = ir_rc5_decode(rc5, ir_pulse, ip);
        if (ret) {
            fail++;
        }
        rc5->prev_signal  = ir_pulse;
        ir_space.duration = symbol->upper;
        ir_space.pulse = 0;
        ret = ir_rc5_decode(rc5, ir_space, ip);
        if (ret) {
            fail++;
        }
        rc5->prev_signal = ir_space;
        symbol = ir_next_reader_clr_inc(rd);
        if ((rc5->state == STATE_FINISHED) ||
                (rc5->state == STATE_INACTIVE)) {
            break;
        }
        flag = symbol && symbol->lower && symbol->upper && !fail;
    }

    if (fail) {
        ir_info("errors occured while decod rc5 frame," \
                  " discard this frame!\n");
        return -1;
    }

    osal_memcpy(rc5->this_key.protocol_name, ip->ir_code_name, PROTOCOL_NAME_SZ);

    del_timer_sync(&g_rc5_timer[ip->priv].rc5_timer_list);

    /* if a repeat key. */
    flag2 = rc5->has_last_key &&
            ((rc5->this_key.lower == rc5->last_key.lower) &&
            (rc5->this_key.upper == rc5->last_key.upper)) &&
            (rc5->last_key.key_stat != KEY_STAT_UP);
    if (flag2) {
        if (ir->key_repeat_event &&
                time_after(jiffies,
                           g_rc5_repeat_next_time[ip->priv])) {
            rc5->last_key.key_stat = KEY_STAT_HOLD;
            ir_insert_key_tail(wr, &rc5->last_key);
            g_rc5_repeat_next_time[ip->priv] = jiffies +
                                             msecs_to_jiffies(ir->key_repeat_interval);
            cnt++;
        }

        goto out;
    }

    /* if a new key recevied, send a key up event of last key. */
    if (rc5->has_last_key &&
            (rc5->last_key.key_stat != KEY_STAT_UP) &&
            ((rc5->last_key.lower != rc5->this_key.lower) ||
            (rc5->last_key.upper != rc5->this_key.upper))) {
        rc5->last_key.key_stat = KEY_STAT_UP;
        if (ir->key_up_event) {
            ir_insert_key_tail(wr, &rc5->last_key);
        }
        cnt++;
    }

    /* the new key */
    rc5->this_key.key_stat = KEY_STAT_DOWN;
    ir_insert_key_tail(wr, &rc5->this_key);
    cnt++;
    g_rc5_repeat_next_time[ip->priv] = jiffies +
                                     msecs_to_jiffies(ir->key_repeat_interval);
out:
    extended_rc5_out_process(ir, ip, rc5, wr, &cnt);

    return cnt ? 0 : -1;
}

ir_match_result extended_rc5_match(ir_match_type type,
                                   ir_buffer *head,
                                   const ir_protocol *ip)
{
    key_attr *symbol;
    xmedia_s32 n;

    symbol = &head->buf[head->reader];
    if (!symbol->upper && !symbol->lower) {
        return IR_MATCH_NOT_MATCH;
    }

    switch (type) {
        case IR_MTT_HEADER:
            ir_debug("rc5, header matching. symbol[l,u]:[%d, %d]," \
                       "header:[p, s, f]:[%d, %d, %d]\n",
                       (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper,
                       ip->attr.header.pluse, ip->attr.header.space,
                       ip->attr.header.factor);

            /* extended rc5's header may show up as [1750, 1750, 20%] or [1750, 889, 20%] */
            /* check first part 1750(20%) */
            if (data_fallin((xmedia_u32)symbol->lower, (xmedia_u32)ip->attr.header.minp, (xmedia_u32)ip->attr.header.maxp) &&
                    (data_fallin(symbol->upper, ip->attr.header.minp, ip->attr.header.maxp) ||
                     data_fallin(symbol->upper, RC5_UNIT * (SCALE_FACTOR - ip->attr.header.factor) / SCALE_FACTOR,
                                 RC5_UNIT * (SCALE_FACTOR + ip->attr.header.factor) / SCALE_FACTOR))) {
                ir_debug("rc5, header matching: match!\n");
                return IR_MATCH_MATCH;
            }

            ir_debug("rc5, header matching: header mismatch!\n");
            break;
        case IR_MTT_FRAME:
            ir_debug("rc5, frame matching. symbol[l,u]:[%d, %d]," \
                       "header:[p, s, f]:[%d, %d, %d]\n",
                       (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper,
                       ip->attr.header.pluse, ip->attr.header.space,
                       ip->attr.header.factor);

            /* extended rc5's header may show up as [1750, 1750, 20%] or [1750, 889, 20%] */
            /* check first part 1750(20%) */
            if (!data_fallin(symbol->lower, ip->attr.header.minp, ip->attr.header.maxp) ||
                    (!data_fallin(symbol->upper, ip->attr.header.minp, ip->attr.header.maxp) &&
                     !data_fallin(symbol->upper, RC5_UNIT * (SCALE_FACTOR - ip->attr.header.factor) / SCALE_FACTOR,
                                  RC5_UNIT * (SCALE_FACTOR + ip->attr.header.factor) / SCALE_FACTOR))) {
                ir_debug("rc5, header matching: match!\n");
                return IR_MATCH_NOT_MATCH;
            }

            ir_debug("rc5, frame matching, header match at:%d, [l, u]:[%d, %d]\n",
                       head->reader, (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper);

            /* try find burst. */
            n = head->reader + ip->attr.burst_offset + 1;
            if (n >= MAX_SYMBOL_NUM) {
                n -= MAX_SYMBOL_NUM;
            }
            symbol = &head->buf[n];

            /* ignore lower symbol. */
            if ((symbol->upper > ip->attr.burst.maxs) ||
                    data_fallin(symbol->upper,
                                ip->attr.burst.mins,
                                ip->attr.burst.maxs)) {
                ir_debug("rc5, frame matching: burst match at %d." \
                           " symbol[l,u]:[%d, %d]," \
                           "burst:[p, s, f]:[%d, %d, %d]\n", head->reader,
                           (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper,
                           ip->attr.burst.pluse, ip->attr.burst.space,
                           ip->attr.burst.factor);

                return IR_MATCH_MATCH;
            }

            ir_debug("%s->%d, burst not found!\n", __func__, __LINE__);
            break;
        default:
            break;
    }

    return IR_MATCH_NOT_MATCH;
}

/*
 * call condition:
 * if extended_rc5_match return not match, this routine will be called.
 */
ir_match_result extended_rc5_match_error_handle(ir_match_type  type,
                                                ir_buffer   *head,
                                                ir_protocol *ip)
{
    key_attr *symbol;
    xmedia_s32 ret;

    symbol = &head->buf[head->reader];
    if (!symbol->upper && !symbol->lower) {
        return IR_MATCH_NOT_MATCH;
    }

    switch (type) {
        case IR_MTT_HEADER:
            ir_debug("rc5, header matching. symbol[l,u]:[%d, %d]," \
                       "header:[p, s, f]:[%d, %d, %d]\n",
                       (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper,
                       ip->attr.header.pluse, ip->attr.header.space,
                       ip->attr.header.factor);

            /* extended rc5's header may show up as [1750, 1750, 20%] or [1750, 889, 20%] */
            /* check first part 1750(20%) */
            if (data_fallin((xmedia_u32)symbol->lower, (xmedia_u32)ip->attr.header.minp, (xmedia_u32)ip->attr.header.maxp) &&
                (data_fallin((xmedia_u32)symbol->upper, (xmedia_u32)ip->attr.header.minp, (xmedia_u32)ip->attr.header.maxp) ||
                data_fallin((xmedia_u32)symbol->upper, RC5_UNIT * (SCALE_FACTOR - ip->attr.header.factor) / SCALE_FACTOR,
                            RC5_UNIT * (SCALE_FACTOR + ip->attr.header.factor) / SCALE_FACTOR))) {
                ir_debug("rc5, header matching: match!\n");
                return IR_MATCH_MATCH;
            }

            ir_debug("rc5, header matching: header mismatch!\n");
            break;
        case IR_MTT_FRAME:
            ir_debug("rc5, frame matching. symbol[l,u]:[%d, %d]," \
                       "header:[p, s, f]:[%d, %d, %d]\n",
                       (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper,
                       ip->attr.header.pluse, ip->attr.header.space,
                       ip->attr.header.factor);

            /* extended rc5's header may show up as [1750, 1750, 20%] or [1750, 889, 20%] */
            /* check first part 1750(20%) */
            if (!data_fallin((xmedia_u32)symbol->lower, (xmedia_u32)ip->attr.header.minp, (xmedia_u32)ip->attr.header.maxp) ||
                (data_fallin((xmedia_u32)symbol->upper, (xmedia_u32)ip->attr.header.minp, (xmedia_u32)ip->attr.header.maxp) &&
                data_fallin((xmedia_u32)symbol->upper, RC5_UNIT * (SCALE_FACTOR - ip->attr.header.factor) / SCALE_FACTOR,
                            RC5_UNIT * (SCALE_FACTOR + ip->attr.header.factor) / SCALE_FACTOR))) {
                ir_debug("rc5, header matching: match!\n");
                return IR_MATCH_NOT_MATCH;
            }

            ir_debug("rc5, frame matching, header match at:%d, [l, u]:[%d, %d]\n",
                       head->reader, (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper);

            /* try find burst. */
            ret = rc5_match_find_burst(head, ip, symbol);
            if (ret == 0) {
                return IR_MATCH_NEED_MORE_DATA;
            } else if (ret == 1) {
                return IR_MATCH_MATCH;
            } else if (ret == 2) { /* 2:rc5_match_find_burst result is IR_MATCH_NOT_MATCH */
                return IR_MATCH_NOT_MATCH;
            }

            ir_debug("%s->%d, burst not found!\n", __func__, __LINE__);
            break;
        case IR_MTT_BURST:
            break;
    }

    return IR_MATCH_NOT_MATCH;
}

/*
 * call condition:
 * if extended_rc5_match returns !0, this routine can be called.
 */
xmedia_void extended_rc5_parse_error_handle(ir_priv *ir, ir_protocol *ip,
                                        ir_buffer *symb_head, ir_buffer *key_head)
{
    key_attr *symbol;

    symbol = &symb_head->buf[symb_head->reader];
    while ((symbol->upper || symbol->lower)) {
        /* clear symbols till burst appears. */
        ir_debug("%s->%d, process symbol:[l,u] at %d:[%d, %d]\n",
                   __func__, __LINE__, symb_head->reader,
                   (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper);
        if ((symbol->upper > ip->attr.burst.maxs) ||
             data_fallin(symbol->upper,
                         ip->attr.burst.mins,
                         ip->attr.burst.maxs)) {
            (xmedia_void)ir_next_reader_clr_inc(symb_head);
            break;
        }

        symbol = ir_next_reader_clr_inc(symb_head);
    }
}

EXPORT_SYMBOL(rc5_match);
EXPORT_SYMBOL(parse_rc5);
EXPORT_SYMBOL(rc5_parse_error_handle);
EXPORT_SYMBOL(rc5_match_error_handle);