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

struct tc9012_timer{
    xmedia_u32 index;
    struct timer_list tc9012_timer_list;
};

static xmedia_ulong g_tc9012_repeat_next_time[MAX_TC9012_INFR_NR];
static key_attr g_tc9012_last_key[MAX_TC9012_INFR_NR];
static struct tc9012_timer g_tc9012_timer[MAX_TC9012_INFR_NR];
static xmedia_u32 g_tc9012_redundant_frame_flag = 0;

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

static xmedia_s32 data_either_smaller(xmedia_u32 lower, xmedia_u32 upper,
                                  xmedia_u64 minp, xmedia_u64 maxp,
                                  xmedia_u64 mins, xmedia_u64 maxs)
{
    xmedia_s32 ret = (!data_fallin(lower, minp, maxp) ||
                 (!data_fallin(upper, mins, maxs) && upper < maxs));
    return ret;
}

static xmedia_s32 data_margin_bigger(xmedia_u32 lower, xmedia_u32 upper,
                                 xmedia_u64 minp, xmedia_u64 maxp,
                                 xmedia_u64 mins, xmedia_u64 maxs)
{
    xmedia_s32 ret = (data_fallin(lower, minp, maxp) &&
                 (data_fallin(upper, mins, maxs) || upper > maxs));
    return ret;
}

static xmedia_s32 check_repeat_key(key_attr *last_key, key_attr key)
{
    xmedia_s32 ret = (xmedia_s32) ((last_key->upper || last_key->lower) &&
                           (last_key->upper == key.upper) &&
                           (last_key->lower == key.lower) &&
                           (last_key->key_stat != KEY_STAT_UP));
    return ret;
}

static xmedia_s32 last_key_exist(key_attr *last_key, key_attr key)
{
    xmedia_s32 ret = (xmedia_s32) ((last_key->upper || last_key->lower) &&
                           (last_key->key_stat != KEY_STAT_UP) &&
                           ((last_key->upper != key.upper) ||
                           (last_key->lower != key.lower)));
    return ret;
}

static xmedia_s32 check_last_key(xmedia_u32 idx)
{
    xmedia_s32 ret = (xmedia_s32) ((g_tc9012_last_key[idx].lower || g_tc9012_last_key[idx].upper) &&
                          (g_tc9012_last_key[idx].key_stat != KEY_STAT_UP));
    return ret;
}

static xmedia_s32 key_stat_time(xmedia_s32 fail, key_attr *key, xmedia_s32 event, xmedia_u32 idx)
{
    xmedia_s32 ret = (xmedia_s32) (!fail && (key->upper || key->lower) &&
                           event && time_after(jiffies,
                                               g_tc9012_repeat_next_time[idx]));
    return ret;
}

static xmedia_s32 check_null(xmedia_u32 first, xmedia_u32 second)
{
    xmedia_s32 ret = (xmedia_s32) (!first && !second);
    return ret;
}

static xmedia_void tc9012_keyup_proc(struct timer_list *ptimer)
{
    key_attr *last_key = NULL;
    struct tc9012_timer *curtimer = from_timer(curtimer,ptimer,tc9012_timer_list);
    if (curtimer->index >= MAX_TC9012_INFR_NR) {
        ir_error("tc9012 keyup timer, index > MAX_TC9012_INFR_NR!\n");
        return;
    }

    last_key = &g_tc9012_last_key[curtimer->index];
    if ((last_key->lower || last_key->upper) &&
        last_key->key_stat != KEY_STAT_UP) {
        last_key->key_stat = KEY_STAT_UP;
        g_tc9012_redundant_frame_flag = 0;
        if (g_ir_local.key_up_event) {
            ir_insert_key_tail(g_ir_local.key_buf, last_key);
            wake_up_interruptible(&g_ir_local.read_wait);
        }
        last_key->lower = last_key->upper = 0;
    }
}

xmedia_void tc9012_init(xmedia_void)
{
    xmedia_s32 i;
    for (i = 0; i < MAX_TC9012_INFR_NR; i++) {
        timer_setup(&g_tc9012_timer[i].tc9012_timer_list,tc9012_keyup_proc,0);
    }

    osal_memset(g_tc9012_last_key, 0, MAX_TC9012_INFR_NR * sizeof(key_attr));
}

xmedia_void tc9012_exit(xmedia_void)
{
    xmedia_s32 i;
    for (i = 0; i < MAX_TC9012_INFR_NR; i++) {
        del_timer_sync(&g_tc9012_timer[i].tc9012_timer_list);
    }
}

#define print_mm_sp(phase, name) do { \
        ir_debug("%s: minp:%d, maxp:%d, mins:%d, maxp:%d\n", \
            name,(phase)->minp, (phase)->maxp, (phase)->mins, \
            (phase)->maxs); \
    } while (0)

ir_match_result tc9012_check_header(ir_buffer *buf, const ir_protocol *ip, key_attr *key)
{
    if (check_null(key->upper, key->lower)) {
        return IR_MATCH_NOT_MATCH;
    }
    /* is a frame header? */
    if (key_match_phase(key, &ip->attr.header) == 0) {
        return IR_MATCH_MATCH;
    }
    ir_debug("%s->%d, header not match! ip at:%p"\
               " header[p, s, f]: [%d, %d, %d],"\
               " key[l, u]:[%d, %d]\n",
               __func__, __LINE__, ip,
               ip->attr.header.pluse,
               ip->attr.header.space,
               ip->attr.header.factor,
               (xmedia_u32)key->lower, (xmedia_u32)key->upper);
    print_mm_sp(&ip->attr.header, "header");
    /* repeate frame match? */
    if (check_null(ip->attr.repeat.pluse, ip->attr.repeat.space)) {
        return IR_MATCH_NOT_MATCH;
    }
    if (key_match_phase(key, &ip->attr.repeat) == 0) {
        return IR_MATCH_MATCH;
    }
    ir_debug("%s->%d, repeat not match! ip at:%p"\
               " repeat[p, s, f]: [%d, %d, %d],"\
               " key[l, u]:[%d, %d]\n",
               __func__, __LINE__, ip,
               ip->attr.repeat.pluse,
               ip->attr.repeat.space,
               ip->attr.repeat.factor,
               (xmedia_u32)key->lower, (xmedia_u32)key->upper);

    print_mm_sp(&ip->attr.repeat, "repeat");
    return IR_MATCH_NOT_MATCH;
}

ir_match_result tc9012_check_frame(ir_buffer *buf, const ir_protocol *ip, key_attr *key, xmedia_s32 idx)
{
    xmedia_u64 minp;
    xmedia_u64 maxp;
    xmedia_u64 mins;
    xmedia_u64 maxs;
    xmedia_s32 i;
    xmedia_s32 j;
    xmedia_s32 n;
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
    }
    /* repeate frame match? */
    if (check_null(ip->attr.repeat.pluse, ip->attr.repeat.space)) {
        return IR_MATCH_NOT_MATCH;
    }
    ir_debug("%s->%d, idx:%d, checking repeat!\n", __func__, __LINE__, idx);
    if (key_match_phase(key, &ip->attr.repeat)) {
        ir_debug("%s->%d, idx:%d, repeat not match!\n",
                   __func__, __LINE__, idx);
        return IR_MATCH_NOT_MATCH;
    } else {
        /* if this is repeate key, then check burst here. */
        n = 2; /* 2:checking burst. if a repeat frame, burst will appear at current pos + 2. */
        n = buf->reader + n;
        n %= MAX_SYMBOL_NUM;

        key = &buf->buf[n];
        ir_debug("%s->%d, idx:%d, checking repeat burst(at %d)[%d, %d]!\n",
                   __func__, __LINE__, idx, n, (xmedia_u32)key->lower, (xmedia_u32)key->upper);
        if (check_null(key->upper, key->lower)) {
            ir_debug("%s->%d, checking repeat burst, need more symbols!\n",
                       __func__, __LINE__);
            return IR_MATCH_NEED_MORE_DATA;
        }
        mm_ps(&ip->attr.burst, minp, maxp, mins, maxs);
        if (data_margin_bigger((xmedia_u32)key->lower, (xmedia_u32)key->upper,
                               minp, maxp, mins, maxs)) {
            /*
             * case a frame only constains repeate key, no first frame,
             * we cannot recognize the key value, so dicard this repeat key.
             */
            if (check_last_key(idx)) {
                ir_debug("%s->%d, idx:%d, repeat burst match!\n",
                           __func__, __LINE__, idx);
                return IR_MATCH_MATCH;
            } else {
                ir_debug("%s->%d, idx:%d, repeat burst not match!\n",
                           __func__, __LINE__, idx);
                return IR_MATCH_NOT_MATCH;
            }
        }
    }
    /* the first frame */
    n = ip->attr.wanna_bits + 1;
    /* try find burst. */
    ir_debug("%s->%d,idx:%d header match!\n", __func__, __LINE__, idx);
    n = buf->reader + n;
    n %= MAX_SYMBOL_NUM;

    ir_debug("%s->%d, checking burst at(%d)!\n",
               __func__, __LINE__, n);
    key = &buf->buf[n];
    if (check_null(key->upper, key->lower)) {
        ir_debug("%s->%d, idx:%d, needs more data\n",
                   __func__, __LINE__, idx);
        return IR_MATCH_NEED_MORE_DATA;
    }

    /*
     * burst match?
     * TC9012 frame burst may fall in [space ,8%],
     * but it still can greater than space !
     */
    mm_ps(&ip->attr.burst, minp, maxp, mins, maxs);
    if (data_margin_bigger((xmedia_u32)key->lower, (xmedia_u32)key->upper,
                           minp, maxp, mins, maxs)) {
        ir_debug("%s->%d, checking frame!\n",
                   __func__, __LINE__);
        /* check frame symbols */
        for (i = 0, j = i + buf->reader + 1; i < ip->attr.wanna_bits && j != n;
                i++, j++) {
            j %= MAX_SYMBOL_NUM;
            if (j == n) {
                break;
            }
            key = &buf->buf[j];

            if (check_null(key->lower, key->upper)) {
                ir_error("%s->%d, need more symbols BUT BURST appears!\n",
                           __func__, __LINE__);
                return IR_MATCH_NEED_MORE_DATA;
            }

            /* check data phase is exceed or not */
            if (key_match_phase(key, &ip->attr.b0) &&
                key_match_phase(key, &ip->attr.b1)) {
                ir_debug("%s->%d, symbol[%d, %d] not exceed"\
                           " b0 or b1's max space or pluse!\n",
                           __func__, __LINE__,
                           (xmedia_u32)key->upper, (xmedia_u32)key->lower);
                return IR_MATCH_NOT_MATCH;
            }
        }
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
ir_match_result tc9012_match(ir_match_type type,
                             ir_buffer *buf, const ir_protocol *ip)
{
    key_attr *key = NULL;
    xmedia_s32 idx;
    ir_match_result ret = 0;
    idx = ip->priv;
    if (idx >= MAX_TC9012_INFR_NR) {
        ir_error("tc9012 , private data error!\n");
        return IR_MATCH_NOT_MATCH;
    }
    key = &buf->buf[buf->reader];
    switch (type) {
        case IR_MTT_HEADER: {
            ret = tc9012_check_header(buf, ip, key);
            return ret;
        }
        case IR_MTT_FRAME: {
            ret = tc9012_check_frame(buf, ip, key, idx);
            return ret;
        }
        case IR_MTT_BURST:
        /* fall though */
        default:
            return IR_MATCH_NOT_MATCH;
    }
}

xmedia_void tc9012_process_timeout(ir_priv *ir, ir_protocol *ip, key_attr *last_key,
                               ir_buffer *wr, xmedia_u32 idx, xmedia_s32 *pcnt)
{

    del_timer_sync(&g_tc9012_timer[idx].tc9012_timer_list);

    if (g_time_out_flag == XMEDIA_TRUE) {
        g_time_out_flag = XMEDIA_FALSE;
        last_key->key_stat = KEY_STAT_UP;
        g_tc9012_redundant_frame_flag = 0;
        if (ir->key_up_event) {
            ir_insert_key_tail(wr, last_key);
        }
        *pcnt = *pcnt + 1;
    } else {
        if (ip->key_hold_timeout_time == 0) {
            g_tc9012_timer[idx].tc9012_timer_list.expires = jiffies +
                                        msecs_to_jiffies(ir->key_hold_timeout_time);
        } else {
            g_tc9012_timer[idx].tc9012_timer_list.expires = jiffies +
                                        msecs_to_jiffies(ip->key_hold_timeout_time);
        }

        g_tc9012_timer[idx].index = idx;
        add_timer(&g_tc9012_timer[idx].tc9012_timer_list);
    }
    return;
}

xmedia_s32 tc9012_frame_simple_parse(ir_priv *ir, ir_protocol *ip,
                                 ir_buffer *rd, ir_buffer *wr)
{
    key_attr *symbol = NULL;
    key_attr *symbol2 = NULL;
    key_attr key;
    xmedia_u64 minp;
    xmedia_u64 maxp;
    xmedia_u64 mins;
    xmedia_u64 maxs;
    xmedia_u32 i;
    xmedia_u32 n;
    key_attr *last_key = NULL;
    xmedia_s32 cnt = 0;
    xmedia_s32 fail = 0;
    xmedia_s32 flsg;
    xmedia_s32 flag2 = 0;
    xmedia_u32 idx = ip->priv;
    if (idx >= MAX_TC9012_INFR_NR) {
        ir_error("tc9012 , private data error!\n");
        goto out;
    }
    del_timer_sync(&g_tc9012_timer[idx].tc9012_timer_list);
    last_key = &g_tc9012_last_key[idx];

    /* header phase */
    osal_memset(&key, 0, sizeof(key_attr));

    ir_debug("try parse header(at %d)!\n", rd->reader);
    symbol = &rd->buf[rd->reader];

    mm_ps(&ip->attr.header, minp, maxp, mins, maxs);
    /* frame start? */
    if (data_neither_margin((xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper, minp, maxp, mins, maxs)) {
        /* repeate key? */
        mm_ps(&ip->attr.repeat, minp, maxp, mins, maxs);
        if (data_both_margin((xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper, minp, maxp, mins, maxs)) {
            goto repeat_key;
        }
        ir_error("TC9012 : cannot parse!!!"\
                   " header phase not match. symbol[l,u]: [%d, %d]," \
                   " header phase[p, s, f]: [%d, %d, %d]." \
                   " repeat phase[p, s, f]: [%d, %d, %d].\n",
                   (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper,
                   ip->attr.header.pluse, ip->attr.header.space,
                   ip->attr.header.factor,
                   ip->attr.repeat.pluse, ip->attr.repeat.space,
                   ip->attr.repeat.factor);
        goto out;
    }
    /* checking burst. if a repeat frame, burst will appear at current pos + 2. */
    n = (rd->reader + 2) % MAX_SYMBOL_NUM; /* 2:pos + 2 */
    symbol2 = &rd->buf[n];
    ir_debug("%s->%d, checking burst at %d [%d, %d]\n",
               __func__, __LINE__, n, (xmedia_u32)symbol2->lower, (xmedia_u32)symbol2->upper);

    mm_ps(&ip->attr.burst, minp, maxp, mins, maxs);
    if (data_margin_bigger((xmedia_u32)symbol2->lower, (xmedia_u32)symbol2->upper, minp, maxp, mins, maxs)) {
        goto repeat_key;
    }

    /* data phase */
    osal_memcpy(key.protocol_name, ip->ir_code_name, PROTOCOL_NAME_SZ);

    symbol = ir_next_reader_clr_inc(rd);
    ir_debug("try parse data(at %d)!\n", rd->reader);
    i = 0;

    flsg = symbol->upper && symbol->lower && i < ip->attr.wanna_bits;
    while (flsg) {
        /* bit 0? */
        mm_ps(&ip->attr.b0, minp, maxp, mins, maxs);
        if (data_both_margin((xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper, minp, maxp, mins, maxs)) {
            symbol = ir_next_reader_clr_inc(rd);
            i++;
            flsg = symbol->upper && symbol->lower && i < ip->attr.wanna_bits;
            continue;
        }
        /* bit 1? */
        mm_ps(&ip->attr.b1, minp, maxp, mins, maxs);
        if (data_both_margin((xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper, minp, maxp, mins, maxs)) {
            key.lower |= (xmedia_u64)(((xmedia_u64)1) << i);
            symbol = ir_next_reader_clr_inc(rd);
            i++;
            flsg = symbol->upper && symbol->lower && i < ip->attr.wanna_bits;
            continue;
        }
        ir_info("%s->%d, i:%d,TC9012 : unkown symbol[l, u]: [%d, %d],"\
                  " b0[p, s, f]: [%d, %d, %d],"\
                  " b1[p, s, f]: [%d, %d, %d]. discard this frame!\n",
                  __func__, __LINE__, i,
                  (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper,
                  ip->attr.b0.pluse, ip->attr.b0.space,
                  ip->attr.b0.factor,
                  ip->attr.b1.pluse, ip->attr.b1.space,
                  ip->attr.b1.factor);
        i++;
        symbol = ir_next_reader_clr_inc(rd);
        fail++;
        flsg = symbol->upper && symbol->lower && i < ip->attr.wanna_bits;
    }
    /* burst */
    ir_debug("try parse burst(at %d)!\n", rd->reader);
    mm_ps(&ip->attr.burst, minp, maxp, mins, maxs);
    if (data_either_smaller((xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper, minp, maxp, mins, maxs)) {
        ir_info("%s->%d, TC9012 : unkown symbol[l, u]: [%d, %d],"\
                  " burst[p, s, f]: [%d, %d, %d].\n",
                  __func__, __LINE__,
                  (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper,
                  ip->attr.burst.pluse, ip->attr.burst.space,
                  ip->attr.burst.factor);
        fail++;
        goto out;
    } else {
        if (fail) {
            goto out;
        }

        /* if a repeat key. */
        if (check_repeat_key(last_key, key)) {
            /* should i send a repeat key? */
            g_tc9012_redundant_frame_flag++;
            if (ir->key_repeat_event &&
                time_after(jiffies, g_tc9012_repeat_next_time[idx]) &&
                (g_tc9012_redundant_frame_flag > 1)) {
                last_key->key_stat = KEY_STAT_HOLD;
                ir_insert_key_tail(wr, last_key);
                g_tc9012_repeat_next_time[idx] = jiffies +
                                               msecs_to_jiffies(ir->key_repeat_interval);

                cnt++;
            }

            goto start_timer_out;
        }

        /*
         * a new key received.
         * send a up event of last key if exist.
         */
        if (last_key_exist(last_key, key)) {
            last_key->key_stat = KEY_STAT_UP;
            g_tc9012_redundant_frame_flag = 0;
            if (ir->key_up_event) {
                ir_insert_key_tail(wr, last_key);
            }
            cnt++;
        }
        key.key_stat = KEY_STAT_DOWN;

        ir_debug("key parsed:[l:0x%llx, u:0x%llx, s:%d, p:%s]!\n",
                   key.lower, key.upper, key.key_stat, key.protocol_name);
        if (fail == 0) {
            ir_insert_key_tail(wr, &key);
            cnt++;
            g_tc9012_repeat_next_time[idx] = jiffies +
                                           msecs_to_jiffies(ir->key_repeat_interval);

            osal_memcpy(last_key, &key, sizeof(key));

            ir_debug("idx:%d, key parsed ,last_key[l,u,s] [0x%x,0x%x,%d],idx:%d\n",
                       idx, (xmedia_u32)last_key->lower, (xmedia_u32)last_key->upper,
                       last_key->key_stat,
                       idx);
        }
        symbol = ir_next_reader_clr_inc(rd);
    }
repeat_key:
    /* repeat? */
    do {
        ir_match_result r;
        ir_debug("idx:%d,try parse repeat header(at %d)[%d, %d]!\n",
                   idx, rd->reader,
                   (xmedia_u32)ir->symbol_buf->buf[rd->reader].lower,
                   (xmedia_u32)ir->symbol_buf->buf[rd->reader].upper);

        flag2 = symbol->upper && symbol->lower;
        /* checking a full repeat frame received or not. */
        r = ip->match(IR_MTT_FRAME, ir->symbol_buf, ip);
        if (r != IR_MATCH_MATCH) {
            ir_debug("%s->%d, idx:%d repeat frame not match\n",
                       __func__, __LINE__, idx);
            goto start_timer_out;
        }
        mm_ps(&ip->attr.repeat, minp, maxp, mins, maxs);
        if (data_neither_margin((xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper, minp, maxp, mins, maxs)) {
            ir_debug("%s->%d, repeat burst not match!\n",
                       __func__, __LINE__);
            goto start_timer_out;
        }

        /* clear repeat header */
        (xmedia_void)ir_next_reader_clr_inc(rd);
        /* skip C0 bit in the repeat frame. */
        symbol = ir_get_read_key_n(rd, 1);
        /* burst */
        ir_debug("%s->%d,idx:%d, try parse repeat burst(at %d)[%d, %d]!\n",
                   __func__, __LINE__,
                   idx, rd->reader, (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper);
        /*
         * TC9012 burst's space may fallin [space, 8%], but it also
         * may greate than maxp.
         */
        mm_ps(&ip->attr.burst, minp, maxp, mins, maxs);
        if (data_either_smaller((xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper, minp, maxp, mins, maxs)) {
            ir_debug("TC9012 : repeat burst not match"\
                       "[l, u]: [%d, %d],"\
                       " burst[p, s, f]: [%d, %d, %d].\n",
                       (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper,
                       ip->attr.burst.pluse, ip->attr.burst.space,
                       ip->attr.burst.factor);
            /* clear C0 bit in the repeat frame. */
            (xmedia_void)ir_next_reader_clr_inc(rd);
        } else {
            /* clear C0 bit in the repeat frame. */
            (xmedia_void)ir_next_reader_clr_inc(rd);
            ir_debug("repeat parsed ,last_key[l,u,s] [0x%x,0x%x,%d],"
                       "time_after:%d,idx:%d!\n",
                       (xmedia_u32)last_key->lower, (xmedia_u32)last_key->upper,
                       last_key->key_stat,
                       time_after(jiffies, g_tc9012_repeat_next_time[idx]),
                       idx);
            g_tc9012_redundant_frame_flag++;
            if (key_stat_time(fail, last_key, ir->key_repeat_event, idx) && (g_tc9012_redundant_frame_flag > 1)) {
                ir_debug("insert repeat parsed !\n");

                last_key->key_stat =
                    last_key->key_stat == KEY_STAT_UP ?
                    KEY_STAT_DOWN : KEY_STAT_HOLD;

                ir_insert_key_tail(wr, last_key);
                g_tc9012_repeat_next_time[idx] = jiffies +
                                               msecs_to_jiffies(
                                                   ir->key_repeat_interval);
                cnt++;
            }
        }
        symbol = ir_next_reader_clr_inc(rd);
        flag2 = symbol->upper && symbol->lower;
    } while (flag2);
start_timer_out:
    tc9012_process_timeout(ir, ip, last_key, wr, idx, &cnt);
out:
    return fail ? -1 : (cnt ? 0 : -1);
}
EXPORT_SYMBOL(tc9012_frame_simple_parse);
EXPORT_SYMBOL(tc9012_match);