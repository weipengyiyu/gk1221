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
/* store the max & min value of pluse and space to minx and maxx */
#define mm_ps(phase, minp, maxp, mins, maxs) do { \
        minp = (phase)->minp; \
        maxp = (phase)->maxp; \
        mins = (phase)->mins; \
        maxs = (phase)->maxs; \
    } while (0)

struct sony_timer{
    xmedia_u32 index;
    struct timer_list sony_timer_list;
};

static xmedia_ulong g_sony_repeat_next_time[MAX_SONY_INFR_NR];
static key_attr g_sony_last_key[MAX_SONY_INFR_NR];
static struct sony_timer g_sony_timer[MAX_SONY_INFR_NR];

static xmedia_s32 data_neither_margin(xmedia_u32 lower, xmedia_u32 upper,
                                  xmedia_u64 minp, xmedia_u64 maxp,
                                  xmedia_u64 mins, xmedia_u64 maxs)
{
    xmedia_s32 ret = (!data_fallin(lower, minp, maxp) ||
                  !data_fallin(upper, mins, maxs));
    return ret;
}

static xmedia_s32 data_both_margin(xmedia_u32 lower, xmedia_u32 upper,
                               xmedia_u64 minp, xmedia_u64 maxp,
                               xmedia_u64 mins, xmedia_u64 maxs)
{
    xmedia_s32 ret = (data_fallin(lower, minp, maxp) &&
                  data_fallin(upper, mins, maxs));
    return ret;
}

static xmedia_s32 data_margin_burst(xmedia_s32 fail, xmedia_u32 lower, xmedia_u32 upper,
                                ir_protocol *ip,
                                xmedia_u64 mins, xmedia_u64 maxs)
{
    xmedia_s32 ret = (xmedia_s32) (!fail && ((!data_fallin(lower, ip->attr.b0.minp, ip->attr.b0.maxp) &&
                           !data_fallin(lower, ip->attr.b1.minp, ip->attr.b1.maxp)) ||
                           (upper < maxs && !data_fallin(upper, mins, maxs))));
    return ret;
}

static xmedia_s32 check_null(xmedia_u32 first, xmedia_u32 second)
{
    xmedia_s32 ret = (xmedia_s32) (!first && !second);
    return ret;
}

static xmedia_s32 check_repeat_key(key_attr *last_key, key_attr key)
{
    xmedia_s32 ret = (xmedia_s32) ((last_key->upper || last_key->lower) &&
                           last_key->upper == key.upper &&
                           last_key->lower == key.lower &&
                           last_key->key_stat != KEY_STAT_UP);
    return ret;
}

static xmedia_s32 last_key_exist(key_attr *last_key, key_attr key)
{
    xmedia_s32 ret = (xmedia_s32) ((last_key->upper || last_key->lower) &&
                            last_key->key_stat != KEY_STAT_UP &&
                            (last_key->upper != key.upper ||
                            last_key->lower != key.lower));
    return ret;
}

static xmedia_void sony_keyup_proc(struct timer_list *ptimer)
{
    key_attr *last_key = NULL;
    struct sony_timer *curtimer = from_timer(curtimer,ptimer,sony_timer_list);
    if (curtimer->index >= MAX_SONY_INFR_NR) {
        ir_info("sony keyup timer, i > MAX_SONY_INFR_NR!\n");
        return;
    }

    last_key = &g_sony_last_key[curtimer->index];
    if ((last_key->lower || last_key->upper) &&
         last_key->key_stat != KEY_STAT_UP) {
        last_key->key_stat = KEY_STAT_UP;
        if (g_ir_local.key_up_event) {
            ir_insert_key_tail(g_ir_local.key_buf, last_key);
            wake_up_interruptible(&g_ir_local.read_wait);
        }
        last_key->lower = last_key->upper = 0;
    }
}

xmedia_void sony_init(xmedia_void)
{
    xmedia_s32 i;
    for (i = 0; i < MAX_SONY_INFR_NR; i++) {
        timer_setup(&g_sony_timer[i].sony_timer_list,sony_keyup_proc,0);
    }

    osal_memset(g_sony_last_key, 0, MAX_SONY_INFR_NR * sizeof(key_attr));
}

xmedia_void sony_exit(xmedia_void)
{
    xmedia_s32 i;
    for (i = 0; i < MAX_SONY_INFR_NR; i++) {
        del_timer_sync(&g_sony_timer[i].sony_timer_list);
    }
}

#define print_mm_sp(phase, name) do { \
        ir_debug("%s: minp:%d, maxp:%d, mins:%d, maxp:%d\n", \
            name,(phase)->minp, (phase)->maxp, (phase)->mins, \
            (phase)->maxs); \
    } while (0)

ir_match_result sony_check_header(ir_buffer *buf, const ir_protocol *ip, key_attr *key)
{
    if (check_null(key->upper, key->lower)) {
        return IR_MATCH_NOT_MATCH;
    }
    /* is a frame header? */
    if (key_match_phase(key, &ip->attr.header) == 0) {
        return IR_MATCH_MATCH;
    }
    ir_debug("%s->%d, header not match! ip at:%p" \
               " header[p, s, f]: [%d, %d, %d]," \
               " key[l, u]:[%d, %d]\n",
               __func__, __LINE__, ip,
               ip->attr.header.pluse,
               ip->attr.header.space,
               ip->attr.header.factor,
               (xmedia_u32)key->lower, (xmedia_u32)key->upper);
    print_mm_sp(&ip->attr.header, "header");
    return IR_MATCH_NOT_MATCH;
}

ir_match_result sony_check_frame(ir_buffer *buf, const ir_protocol *ip, key_attr *key, xmedia_s32 idx)
{
    xmedia_u64            minp;
    xmedia_u64            maxp;
    xmedia_s32            i;
    xmedia_s32            j;
    xmedia_s32            n;
    ir_debug("idx:%d, checking symbol(at %d)[%d, %d]!\n",
               idx, buf->reader,
               (xmedia_u32)buf->buf[buf->reader].lower,
               (xmedia_u32)buf->buf[buf->reader].upper);

    if (check_null(key->upper, key->lower)) {
        ir_debug("%s->%d, idx:%d, key empty!\n", __func__, __LINE__, idx);
        return IR_MATCH_NOT_MATCH;
    }
    /* header match? */
    ir_debug("%s->%d, idx:%d, checking header!\n", __func__, __LINE__, idx);
    if (key_match_phase(key, &ip->attr.header)) {
        ir_debug("%s->%d, header not match! ip at:%p"\
                   " header[p, s, f]: [%d, %d, %d],"\
                   " key[l, u]:[%d, %d]\n",
                   __func__, __LINE__, ip,
                   ip->attr.header.pluse,
                   ip->attr.header.space,
                   ip->attr.header.factor,
                   (xmedia_u32)key->lower, (xmedia_u32)key->upper);
        return IR_MATCH_NOT_MATCH;
    } else {
        n = ip->attr.burst_offset;
    }
    /* try find burst. */
    ir_debug("%s->%d,idx:%d header match!\n", __func__, __LINE__, idx);
    n = buf->reader + n;
    if (n >= MAX_SYMBOL_NUM) {
        n -= MAX_SYMBOL_NUM;
    }
    /* check frame symbols */
    for (i = 0, j = i + buf->reader + 1; i < ip->attr.wanna_bits && j != n;
            i++, j++) {

        if (j >= MAX_SYMBOL_NUM) {
            j -= MAX_SYMBOL_NUM;
        }

        if (j == n) {
            break;
        }

        key = &buf->buf[j];

        if (check_null(key->upper, key->lower)) {
            return IR_MATCH_NEED_MORE_DATA;
        }

        /* check data phase is exceed or not */
        if (key_match_phase(key, &ip->attr.b0)
                && key_match_phase(key, &ip->attr.b1)) {
            return IR_MATCH_NOT_MATCH;
        }
    }

    ir_debug("%s->%d, checking burst at(%d)!\n",
               __func__, __LINE__, n);
    key = &buf->buf[n];
    if (check_null(key->upper, key->lower)) {
        ir_debug("%s->%d, idx:%d, needs more data\n",
                   __func__, __LINE__, idx);
        return IR_MATCH_NEED_MORE_DATA;
    }

    /* burst match? */
    /*
     * SONY frame burst may constains b0's pluse or b1's pluse
     * and space will > 20000.
     */
    minp = ip->attr.b0.minp;
    maxp = ip->attr.b1.maxp;
    if (((xmedia_u32)key->lower >= minp && (xmedia_u32)key->lower <= maxp) &&
         (xmedia_u32)key->upper > ip->attr.burst.space) {

        ir_debug("%s->%d, idx:%d, frame burst match!\n",
                   __func__, __LINE__, idx);
        return IR_MATCH_MATCH;
    } else {
        ir_debug("%s->%d, idx:%d. burst not match!"
                   " key[l, u][%d, %d],"
                   " burst[p, s, f]: [%d, %d, %d]\n",
                   __func__, __LINE__, idx,
                   (xmedia_u32)key->lower, (xmedia_u32)key->upper,
                   ip->attr.burst.pluse,
                   ip->attr.burst.space,
                   ip->attr.burst.factor);

        return IR_MATCH_NOT_MATCH;
    }
}

/* to see a frame is a full frame or a repeat frame */
ir_match_result sony_match(ir_match_type type,
                                   ir_buffer *buf, const ir_protocol *ip)
{
    key_attr *key = NULL;
    xmedia_s32 idx;
    ir_match_result ret = 0;

    idx = ip->priv;
    if (idx >= MAX_SONY_INFR_NR) {
        ir_error("sony , private data error!\n");
        return IR_MATCH_NOT_MATCH;
    }
    key = &buf->buf[buf->reader];
    switch (type) {
        case IR_MTT_HEADER: {
            ret = sony_check_header(buf, ip, key);
            return ret;
        }
        case IR_MTT_FRAME: {
            ret = sony_check_frame(buf, ip, key, idx);
            return ret;
        }
        case IR_MTT_BURST:
        /* fall though */
        default:
            return IR_MATCH_NOT_MATCH;
    }
}

xmedia_void sony_frame_full_bitoperation(key_attr *key, xmedia_u32 j)
{
    if (j < 64) { /* 64:lower max bit */
        key->lower |= (xmedia_u64)(((xmedia_u64)1) << j);
    } else {
        key->upper |= (xmedia_u64)(((xmedia_u64)1) << (j - 64)); /* 64:lower max bit */
    }
}

xmedia_s32 sony_frame_full_parse(ir_priv *ir, ir_protocol *ip,
                             ir_buffer *rd, ir_buffer *wr)
{
    key_attr *symbol = NULL;
    key_attr key;
    xmedia_u32 i;
    xmedia_u64 minp;
    xmedia_u64 maxp;
    xmedia_u64 mins;
    xmedia_u64 maxs;
    key_attr *last_key = NULL;
    xmedia_s32 cnt = 0;
    xmedia_s32 fail = 0;
    xmedia_s32 idx = ip->priv;
    if (idx >= MAX_SONY_INFR_NR) {
        ir_error("sony , private data error!\n");
        goto out;
    }
    del_timer_sync(&g_sony_timer[idx].sony_timer_list);
    last_key = &g_sony_last_key[idx];

    /* header phase */
    osal_memset(&key, 0, sizeof(key_attr));

    ir_debug("try parse header(at %d)!\n", rd->reader);
    symbol = &rd->buf[rd->reader];
    mm_ps(&ip->attr.header, minp, maxp, mins, maxs);
    /* frame start? */
    if (data_neither_margin((xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper,
                            minp, maxp, mins, maxs)) {
        ir_error("SONY : cannot parse!!!"\
                   " header phase not match. symbol[l,u]: [%d, %d],"\
                   " header phase[p, s, f]: [%d, %d, %d]."\
                   " repeat phase[p, s, f]: [%d, %d, %d].\n",
                   (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper,
                   ip->attr.header.pluse, ip->attr.header.space,
                   ip->attr.header.factor,
                   ip->attr.repeat.pluse, ip->attr.repeat.space,
                   ip->attr.repeat.factor);
        goto out;
    }

    /* data phase */
    osal_memcpy(key.protocol_name, ip->ir_code_name, PROTOCOL_NAME_SZ);

    symbol = ir_next_reader_clr_inc(rd);
    ir_debug("try parse data(at %d)!\n", rd->reader);
    i = 0;
    while (symbol->upper && symbol->lower && i < ip->attr.wanna_bits) {
        mm_ps(&ip->attr.b0, minp, maxp, mins, maxs);
        if (data_both_margin((xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper, minp, maxp, mins, maxs)) {
            symbol = ir_next_reader_clr_inc(rd);
            i++;
            continue;
        }

        mm_ps(&ip->attr.b1, minp, maxp, mins, maxs);
        if (data_both_margin((xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper, minp, maxp, mins, maxs)) {
            sony_frame_full_bitoperation(&key, i);
            symbol = ir_next_reader_clr_inc(rd);
            i++;
            continue;
        }
        /* meets burst. */
        if (i + 1 == ip->attr.wanna_bits) {
            symbol = &rd->buf[rd->reader];
            ir_debug("%s->%d, meets burst, i:%d, ip->attr.wanna_bits:%d, rd->reader:%d!\n",
                       __func__, __LINE__, i, ip->attr.wanna_bits, rd->reader);
            mm_ps(&ip->attr.b1, minp, maxp, mins, maxs);
            if (data_fallin((xmedia_u32)symbol->lower, minp, maxp)) {
                ir_debug("%s->%d, burst constains bit1!\n", __func__, __LINE__);
                sony_frame_full_bitoperation(&key, i);
                i++;
                break;
            }
            mm_ps(&ip->attr.b0, minp, maxp, mins, maxs);
            if (data_fallin((xmedia_u32)symbol->lower, minp, maxp)) {
                ir_debug("%s->%d, burst constains bit0!\n", __func__, __LINE__);
                i++;
                break;
            }
        }
        ir_info("SONY : unkown symbol[l, u]: [%d, %d],"\
                  " b0[p, s, f]: [%d, %d, %d],"\
                  " b1[p, s, f]: [%d, %d, %d]. assume to 0!\n",
                  (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper,
                  ip->attr.b0.pluse, ip->attr.b0.space,
                  ip->attr.b0.factor,
                  ip->attr.b1.pluse, ip->attr.b1.space,
                  ip->attr.b1.factor);
        i++;
        symbol = ir_next_reader_clr_inc(rd);
        fail++;
    }
    /* burst */
    ir_debug("try parse burst(at %d)!\n", rd->reader);
    mm_ps(&ip->attr.burst, minp, maxp, mins, maxs);
    if (data_margin_burst(fail, (xmedia_u32)symbol->lower,
                          (xmedia_u32)symbol->upper, ip, mins, maxs)) {
        ir_info("SONY : unkown symbol[l, u]: [%d, %d],"\
                  " burst[p, s, f]: [%d, %d, %d].\n",
                  (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper,
                  ip->attr.burst.pluse, ip->attr.burst.space,
                  ip->attr.burst.factor);
        fail++;
        goto out;
    } else {
        if (fail) {
            (xmedia_void)ir_next_reader_clr_inc(rd);
            goto out;
        }
        /* if a repeat key. */
        if (check_repeat_key(last_key, key)) {
            /* should i send a repeat key? */
            if (ir->key_repeat_event && time_after(jiffies,
                                                   g_sony_repeat_next_time[idx])) {
                last_key->key_stat = KEY_STAT_HOLD;
                ir_insert_key_tail(wr, last_key);
                (xmedia_void)ir_next_reader_clr_inc(rd);
                g_sony_repeat_next_time[idx] = jiffies +
                                               msecs_to_jiffies(
                                                 ir->key_repeat_interval);
            }
            cnt++;
            goto start_timer_out;
        }
        /*
         * a new key received.
         * send a up event of last key if exist.
         */
        if (last_key_exist(last_key, key)) {
            last_key->key_stat = KEY_STAT_UP;
            if (ir->key_up_event) {
                ir_insert_key_tail(wr, last_key);
            }
            cnt++;
        }

        ir_debug("key parsed:[l:%llu, u:%llu, s:%d, p:%s]!\n",
                   key.lower, key.upper, key.key_stat, key.protocol_name);

        key.key_stat = KEY_STAT_DOWN;
        ir_insert_key_tail(wr, &key);
        (xmedia_void)ir_next_reader_clr_inc(rd);
        g_sony_repeat_next_time[idx] = jiffies +
                                       msecs_to_jiffies(ir->key_repeat_interval);

        osal_memcpy(last_key, &key, sizeof(key));

        cnt++;
    }
start_timer_out:
    del_timer_sync(&g_sony_timer[idx].sony_timer_list);

    if (g_time_out_flag == XMEDIA_TRUE) {
        g_time_out_flag = XMEDIA_FALSE;
        last_key->key_stat = KEY_STAT_UP;
        if (ir->key_up_event) {
            ir_insert_key_tail(wr, last_key);
        }
        cnt++;
    } else {
        if (ip->key_hold_timeout_time == 0) {
            g_sony_timer[idx].sony_timer_list.expires = jiffies +
                                      msecs_to_jiffies(ir->key_hold_timeout_time);
        } else {
            g_sony_timer[idx].sony_timer_list.expires = jiffies +
                                      msecs_to_jiffies(ip->key_hold_timeout_time);
        }

        g_sony_timer[idx].index = idx;
        add_timer(&g_sony_timer[idx].sony_timer_list);
    }

out:
    return fail ? -1 : (cnt ? 0 : -1);
}
EXPORT_SYMBOL(sony_match);
EXPORT_SYMBOL(sony_frame_full_parse);