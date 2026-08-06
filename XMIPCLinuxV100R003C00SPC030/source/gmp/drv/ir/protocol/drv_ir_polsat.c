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

struct polsat_timer{
    xmedia_u32 index;
    struct timer_list polsat_timer_list;
};

/* store the max & min value of pluse and space to minx and maxx */
#if 1
#define mm_ps(phase, minp, maxp, mins, maxs)    \
    do \
    {                 \
        (minp) = (phase)->minp;       \
        (maxp) = (phase)->maxp;       \
        (mins) = (phase)->mins;       \
        (maxs) = (phase)->maxs;       \
    } while (0)
#else
#define mm_ps(phase, minp, maxp, mins, maxs)
#endif

static xmedia_ulong g_polsat_repeat_next_time;
static key_attr g_polsat_last_key;
static struct polsat_timer g_polsat_timer;

static xmedia_s32 data_both_margin(xmedia_u32 lower, xmedia_u32 upper,
                               xmedia_u64 minp, xmedia_u64 maxp,
                               xmedia_u64 mins, xmedia_u64 maxs)
{
    return (data_fallin(lower, minp, maxp) &&
            data_fallin(upper, mins, maxs));
}

static xmedia_s32 data_margin_space(xmedia_u32 lower, xmedia_u32 upper, const ir_protocol *ip,
                                xmedia_u64 minp, xmedia_u64 maxp,
                                xmedia_u64 mins, xmedia_u64 maxs)
{
    return (data_fallin(lower, minp, maxp) &&
            (data_fallin(upper, mins, maxs) || upper > ip->attr.burst.space));
}

static xmedia_s32 check_null(xmedia_u32 first, xmedia_u32 second)
{
    return (!first && !second);
}

static xmedia_s32 check_last_key(void)
{
    return (g_polsat_last_key.lower || g_polsat_last_key.upper) &&
            (g_polsat_last_key.key_stat != KEY_STAT_UP);
}

static xmedia_s32 check_repeat_key(key_attr *last_key, key_attr key)
{
    return (last_key->upper || last_key->lower) &&
           (last_key->upper == key.upper) &&
           (last_key->lower == key.lower) &&
           (last_key->key_stat != KEY_STAT_UP);
}

static xmedia_s32 last_key_exist(key_attr *last_key, key_attr key)
{
    return (last_key->upper || last_key->lower) &&
           (last_key->key_stat != KEY_STAT_UP) &&
           ((last_key->upper != key.upper) ||
            (last_key->lower != key.lower));
}

static xmedia_s32 check_skip_burst(key_attr *key, const ir_protocol *ip)
{
    return key->lower && key->upper && ip->attr.repeat.pluse && ip->attr.repeat.space;
}

static xmedia_void polsat_keyup_proc(struct timer_list *ptimer)
{
    key_attr *last_key = NULL;
    struct polsat_timer *curtimer = from_timer(curtimer,ptimer,polsat_timer_list);
    if (curtimer->index >= MAX_NEC_INFR_NR) {
        ir_info("nec keyup timer, i > MAX_NEC_INFR_NR!\n");
        return;
    }
    last_key = &g_polsat_last_key;
    if ((last_key->lower || last_key->upper) &&
        (last_key->key_stat != KEY_STAT_UP)) {
        last_key->key_stat = KEY_STAT_UP;
        if (g_ir_local.key_up_event) {
            ir_insert_key_tail(g_ir_local.key_buf, last_key);
            wake_up_interruptible(&g_ir_local.read_wait);
        }

        last_key->lower = last_key->upper = 0;
    }
}

xmedia_void polsat_init(xmedia_void)
{
    timer_setup(&g_polsat_timer.polsat_timer_list,polsat_keyup_proc,0);

    osal_memset(&g_polsat_last_key, 0, sizeof(key_attr));
}

xmedia_void polsat_exit(xmedia_void)
{
    del_timer_sync(&g_polsat_timer.polsat_timer_list);
}

#define print_mm_sp(phase, name)        \
    do \
    {                         \
        ir_debug("%s: minp:%d, maxp:%d, mins:%d, maxp:%d\n",  \
                   name, (phase)->minp, (phase)->maxp, (phase)->mins, \
                   (phase)->maxs); \
    } while (0)

/* to see a frame is a full frame or a repeat frame */
xmedia_void polsat_process_timeout(ir_priv *ir, ir_protocol *ip, key_attr *last_key,
                               ir_buffer *wr, xmedia_s32 *pcnt)
{
    del_timer_sync(&g_polsat_timer.polsat_timer_list);

    if (g_time_out_flag == XMEDIA_TRUE) {
        g_time_out_flag = XMEDIA_FALSE;
        last_key->key_stat = KEY_STAT_UP;

        if (ir->key_up_event) {
            ir_insert_key_tail(wr, last_key);
        }
        *pcnt = *pcnt + 1;
    } else {
        if (ip->key_hold_timeout_time == 0) {
            g_polsat_timer.polsat_timer_list.expires = jiffies +
                                     msecs_to_jiffies(ir->key_hold_timeout_time);
        } else {
            g_polsat_timer.polsat_timer_list.expires = jiffies +
                                     msecs_to_jiffies(ip->key_hold_timeout_time);
        }
        add_timer(&g_polsat_timer.polsat_timer_list);
    }

    return;
}

static xmedia_s32 polsat_match_first_header(ir_buffer   *buf, const ir_protocol *ip,
                                        const key_attr *key)
{
    key_attr *key2 = NULL;
    xmedia_s32 n;
    xmedia_s32 ret;

    if (!key_match_phase(key, &ip->attr.header) &&
        !key_match_phase(key, &ip->attr.repeat)) {
        xmedia_u64 minp, maxp, mins, maxs;
        n = buf->reader + 1;
        n %= MAX_SYMBOL_NUM;

        /* check repeat. */
        key2 = &buf->buf[n];
        ir_debug("%s->%d, checking repeat burst at %d [%d, %d].\n",
                   __func__, __LINE__,  n, (xmedia_u32)key->lower, (xmedia_u32)key->upper);
        if (check_null(key2->upper, key2->lower)) {
            ir_debug("%s->%d, repeat burst not appear. need more symbols!\n",
                       __func__, __LINE__);

            return IR_MATCH_NEED_MORE_DATA;
        }

        /* this is a repeat frame. */
        mm_ps(&ip->attr.burst, minp, maxp, mins, maxs);
        if (data_margin_space(key2->lower, key2->upper, ip,
                              minp, maxp, mins, maxs)) {
            if ((g_polsat_last_key.lower || g_polsat_last_key.upper) &&
                (g_polsat_last_key.key_stat != KEY_STAT_UP)) {
                ir_debug("%s->%d,  repeat burst match. this is repeat frame!\n",
                           __func__, __LINE__);

                return IR_MATCH_MATCH;
            } else {
                ir_debug("%s->%d, repeat burst match. but no last key, this frame is not mine.!\n",
                           __func__, __LINE__);

                return IR_MATCH_NOT_MATCH;
            }
        }
    }
    ret = IR_MATCH_NOT_MATCH + 1;
    return ret;
}

static xmedia_s32 polsat_match_second_header(const ir_protocol *ip, const key_attr *key2)
{
    xmedia_s32 ret;

    if (check_null(key2->upper, key2->lower)) {
        if (check_null(ip->attr.repeat.pluse, ip->attr.repeat.space)) {
            return IR_MATCH_NEED_MORE_DATA;
        }

        /* if some protocol's repeat phase is the same as the header,
         * we need to check if this is a repeat here.
         */
        if (!key_match_phase(key2, &ip->attr.repeat)) {
            ir_debug("%s->%d  checking repeat.\n", __func__, __LINE__);
            if (check_last_key()) {
                ir_debug("%s->%d , repeat match.\n", __func__, __LINE__);
                return IR_MATCH_MATCH;
            } else {
                ir_debug("%s->%d , repeat not match.\n", __func__, __LINE__);
                return IR_MATCH_NOT_MATCH;
            }
        }
        ir_debug("%s->%d,need more data to check second header\n",
                   __func__, __LINE__);
        /* if this is not a repeat frame, we should report symbols not enough. */
        return IR_MATCH_NEED_MORE_DATA;
    }

    ir_debug("%s->%d,checking second header key[l, u] : [%d, %d]\n",
               __func__, __LINE__,
               (xmedia_u32)key2->lower, (xmedia_u32)key2->upper);

    if (!key_match_phase(key2, &ip->attr.second_header)) {
        return IR_MATCH_MATCH;
    }

    ret = IR_MATCH_NOT_MATCH + 1;
    return ret;
}

static ir_match_result polsat_match_header(ir_buffer   *buf, const ir_protocol *ip)
{
    key_attr *key = NULL;
    key_attr *key2 = NULL;
    xmedia_s32 n, idx, ret;

    idx = ip->priv;
    if (idx >= MAX_NEC_INFR_NR) {
        ir_info("nec , private data error!\n");
        return IR_MATCH_NOT_MATCH;
    }

    key = &buf->buf[buf->reader];
    if (check_null(key->upper, key->lower)) {
        return IR_MATCH_NOT_MATCH;
    }

    ir_debug("%s->%d,idx:%d, checking header key[l, u] at:%d: [%d, %d]\n",
               __func__, __LINE__, idx,
               buf->reader, (xmedia_u32)key->lower, (xmedia_u32)key->upper);

    /* if the protocol's header and second header and repeat is the same.
     * we should check out which phase this key is.
     */
    ret = polsat_match_first_header(buf, ip, key);
    if (ret != (IR_MATCH_NOT_MATCH + 1)) {
        return ret;
    }

    /* checking second header */
    n = buf->reader + ip->attr.second_header_at;
    n %= MAX_SYMBOL_NUM;

    key2 = &buf->buf[n];

    if (!key_match_phase(key, &ip->attr.header)) {
        ret = polsat_match_second_header(ip, key2);
        if (ret != (IR_MATCH_NOT_MATCH + 1)) {
            return ret;
        }
    }

    /* repeate frame match? */
    if (check_null(ip->attr.repeat.pluse, ip->attr.repeat.space)) {
        return IR_MATCH_NOT_MATCH;
    }

    if (!key_match_phase(key, &ip->attr.repeat)) {
        if (check_last_key()) {
            ir_debug("%s->%d, repeat match.\n", __func__, __LINE__);
            return IR_MATCH_MATCH;
        } else {
            ir_debug("%s->%d , repeat not match.\n", __func__, __LINE__);
            return IR_MATCH_NOT_MATCH;
        }
    }

    return IR_MATCH_NOT_MATCH;
}

static ir_match_result polsat_match_frame_data(ir_buffer *buf, const ir_protocol *ip, xmedia_s32 n, key_attr **key)
{
    xmedia_s32 i, j;

    for (i = 1, j = i + buf->reader; i <= ip->attr.wanna_bits && j != n;
         i++, j++) {
        j %= MAX_SYMBOL_NUM;

        if (j == n) {
            break;
        }

        (*key) = &buf->buf[j];

        if (check_null((*key)->lower, (*key)->upper)) {
            ir_info("%s->%d, need more symbols BUT BURST appears!\n",
                      __func__, __LINE__);
            return IR_MATCH_NEED_MORE_DATA;
        }

        if (i == ip->attr.second_header_at) {
            ir_debug("%s->%d, match second_header! i:%d, ip->attr.second_header_at:%d, " \
                       "symbol:[l, u] at:%d: [%d, %d]\n",
                       __func__, __LINE__,
                       i, ip->attr.second_header_at,
                       j,
                       (xmedia_u32)(*key)->lower, (xmedia_u32)(*key)->upper);
            if (key_match_phase((*key), &ip->attr.second_header)) {
                return IR_MATCH_NOT_MATCH;
            }

            continue;
        }

        /* check data phase is exceed or not */
        if (key_match_phase((*key), &ip->attr.b0) &&
            key_match_phase((*key), &ip->attr.b1)) {
            return IR_MATCH_NOT_MATCH;
        }
    }

    /* try check repeat
     *
     * This check is specially for protocols which have the same
     * header, second header, and the same position of the second header,
     * and the same bit numbers. But the repeat header is not the same.
     *
     * So ugly check...
     *
     * If some key press do not constains repeat frame, the first protocol
     * meats will be used to parse the frame.
     * skip burst */
    j += 2; /* 2 bit */
    j %= MAX_SYMBOL_NUM;

    (*key) = &buf->buf[j];
    ir_debug("Checking repeat header at:%d,[%d, %d]\n", j, (xmedia_u32)(*key)->lower, (xmedia_u32)(*key)->upper);

    if (check_skip_burst((*key), ip)) {
        if (!key_match_phase((*key), &ip->attr.repeat)) {
            return IR_MATCH_MATCH;
        }

        if (data_fallin((*key)->lower, ip->attr.repeat.minp, ip->attr.repeat.maxp) ||
            data_fallin((*key)->upper, ip->attr.repeat.mins, ip->attr.repeat.maxs)) {
            return IR_MATCH_NOT_MATCH;
        }
    }
    return IR_MATCH_MATCH;
}

static ir_match_result polsat_match_frame(ir_buffer   *buf, const ir_protocol *ip)
{
    xmedia_u64 minp, maxp, mins, maxs;
    xmedia_s32 flag = 0;
    xmedia_s32 n;
    key_attr *key = NULL;
    key_attr *key2 = NULL;

    key = &buf->buf[buf->reader];
    if (check_null(key->upper, key->lower)) {
        return IR_MATCH_NOT_MATCH;
    }

    /* checking second header */
    n = buf->reader + ip->attr.second_header_at;
    n %= MAX_SYMBOL_NUM;

    key2 = &buf->buf[n];

    if (key_match_phase(key, &ip->attr.header) || key_match_phase(key2, &ip->attr.second_header)) {
        /* repeate frame match? */
        if (check_null(ip->attr.repeat.pluse, ip->attr.repeat.space)) {
            return IR_MATCH_NOT_MATCH;
        }

        if (key_match_phase(key, &ip->attr.repeat)) {
            ir_debug("%s->%d, repeat not match!\n", __func__, __LINE__);
            return IR_MATCH_NOT_MATCH;
        } else {
            n = 1;
        }
    } else {
        n = ip->attr.wanna_bits + 2; /* wanna_bits +2 is frame */
    }

    /* try find burst. */
    n = buf->reader + n;
    n %= MAX_SYMBOL_NUM;

    ir_debug("%s->%d, checking burst at(%d)!\n", __func__, __LINE__, n);

    key = &buf->buf[n];
    if (check_null(key->upper, key->lower)) {
        ir_debug("%s->%d, needs more data\n", __func__, __LINE__);
        return IR_MATCH_NEED_MORE_DATA;
    }

    /* burst match?
     * NEC frame burst may fall in [space ,8%],
     * but it still can greater than space !
     * 此协议快按，长按，短按结束位宽度为不同的值。
     */
    mm_ps(&ip->attr.burst, minp, maxp, mins, maxs);
    if (data_margin_space(key->lower, key->upper, ip, minp, maxp, mins, maxs)) {
        flag = 1;
    }

    mm_ps(&ip->attr.repeat, minp, maxp, mins, maxs);
    if (data_margin_space(key->lower, key->upper, ip, minp, maxp, mins, maxs)) {
        flag = 1;
    }

    if (flag || (key->upper > mins)) {
        ir_debug("%s->%d, checking frame!\n", __func__, __LINE__);

        /* check frame symbols */
        return polsat_match_frame_data(buf, ip, n, &key);
    } else {
        return IR_MATCH_NOT_MATCH;
    }
}

/* to see a frame is a full frame or a repeat frame */
ir_match_result polsat_match(ir_match_type type,
                             ir_buffer *buf, const ir_protocol *ip)
{
    switch (type) {
        case IR_MTT_HEADER:
            return polsat_match_header(buf, ip);
        case IR_MTT_FRAME:
            return polsat_match_frame(buf, ip);
        case IR_MTT_BURST:

        /* fall though */
        default:
            return IR_MATCH_NOT_MATCH;
    }
}

xmedia_s32 polsat_parse(ir_priv *ir, ir_protocol *ip,
                    ir_buffer *rd, ir_buffer *wr)
{
    key_attr *symbol = NULL;
    key_attr *symbol2 = NULL;
    key_attr key;
    xmedia_u32 i, n;
    xmedia_u64 minp, maxp, mins, maxs;
    key_attr *last_key = NULL;
    xmedia_s32 cnt = 0;
    xmedia_s32 fail = 0;
    xmedia_s32 flag = 0;
    xmedia_s32 flag2 = 0;
    xmedia_u32 idx = ip->priv;

    if (idx >= MAX_NEC_INFR_NR) {
        ir_info("nec , private data error!\n");
        goto out;
    }

    del_timer_sync(&g_polsat_timer.polsat_timer_list);
    last_key = &g_polsat_last_key;

    /* header phase */
    osal_memset(&key, 0, sizeof(key_attr));

    ir_debug("try parse header(at %d)!\n", rd->reader);
    symbol = &rd->buf[rd->reader];

    /* try get second header */
    n = rd->reader + ip->attr.second_header_at;
    n %= MAX_SYMBOL_NUM;

    symbol2 = &rd->buf[n];

    /* frame start? */
    if (key_match_phase(symbol, &ip->attr.header) ||
            key_match_phase(symbol2, &ip->attr.second_header)) {
        goto out;
    }

    /* data phase */
    osal_memcpy(key.protocol_name, ip->ir_code_name, PROTOCOL_NAME_SZ);

    symbol = ir_next_reader_clr_inc(rd);
    ir_debug("try parse data(at %d)!\n", rd->reader);
    i = 1;
    flag = symbol->upper && symbol->lower && i <= ip->attr.wanna_bits;
    while (flag) {
        mm_ps(&ip->attr.b0, minp, maxp, mins, maxs);
        if (data_both_margin((xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper, minp, maxp, mins, maxs)) {
            symbol = ir_next_reader_clr_inc(rd);
            i++;
            flag = symbol->upper && symbol->lower && i <= ip->attr.wanna_bits;
            continue;
        }

        mm_ps(&ip->attr.b1, minp, maxp, mins, maxs);
        if (data_both_margin((xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper, minp, maxp, mins, maxs)) {
            if (i - 1 < 64) { /* max 64 bit */
                key.lower |= (xmedia_u64)(((xmedia_u64)1) << (i - 1));
            } else {
                key.upper |= (xmedia_u64)(((xmedia_u64)1) << (i - 64 - 1)); /* max 64 bit */
            }

            symbol = ir_next_reader_clr_inc(rd);
            i++;
            flag = symbol->upper && symbol->lower && i <= ip->attr.wanna_bits;
            continue;
        }

        if (i == ip->attr.second_header_at) {
            symbol = ir_next_reader_clr_inc(rd);
            flag = symbol->upper && symbol->lower && i <= ip->attr.wanna_bits;
            continue;
        }

        ir_info("%s->%d, NEC : unkown symbol[l, u]: [%d, %d]," \
                  " b0[p, s, f]: [%d, %d, %d]," \
                  " b1[p, s, f]: [%d, %d, %d]. Assume to 0!\n",
                  __func__, __LINE__,
                  (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper,
                  ip->attr.b0.pluse, ip->attr.b0.space,
                  ip->attr.b0.factor,
                  ip->attr.b1.pluse, ip->attr.b1.space,
                  ip->attr.b1.factor);
        i++;
        symbol = ir_next_reader_clr_inc(rd);
        flag = symbol->upper && symbol->lower && i <= ip->attr.wanna_bits;
        fail++;
    }

    if (fail) {
        (xmedia_void)ir_next_reader_clr_inc(rd);
        goto out;
    }

    /* if a repeat key. */
    if (check_repeat_key(last_key, key)) {
        /* should i send a repeat key? */
        flag2 = ir->key_repeat_event && (XMEDIA_FALSE == g_time_out_flag)
                && time_after(jiffies, g_polsat_repeat_next_time);
        if (flag2) {
            last_key->key_stat = KEY_STAT_HOLD;
            ir_insert_key_tail(wr, last_key);

            g_polsat_repeat_next_time = jiffies + msecs_to_jiffies(ir->key_repeat_interval);
            mm_ps(&ip->attr.burst, minp, maxp, mins, maxs);
            if (ir->key_up_event &&
                    (data_both_margin((xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper, minp, maxp, mins, maxs) ||
                     (symbol->upper > 70000))) { /* 70000 快按和短按结束位电平大于此阀值 */
                last_key->key_stat = KEY_STAT_UP;
                ir_insert_key_tail(wr, last_key);
                (xmedia_void)ir_next_reader_clr_inc(rd);
                cnt++;
                goto out;
            }
            (xmedia_void)ir_next_reader_clr_inc(rd);
            cnt++;
        }
        goto start_timer_out;
    }

    /* a new key received.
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
    g_polsat_repeat_next_time = jiffies + msecs_to_jiffies(ir->key_repeat_interval);
    mm_ps(&ip->attr.burst, minp, maxp, mins, maxs);
    if (ir->key_up_event &&
            (data_both_margin((xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper, minp, maxp, mins, maxs) ||
             (symbol->upper > 70000))) { /* 70000 快按和短按结束位电平大于此阀值 */
        key.key_stat = KEY_STAT_UP;
        ir_insert_key_tail(wr, &key);
        (xmedia_void)ir_next_reader_clr_inc(rd);

        osal_memcpy(last_key, &key, sizeof(key));

        cnt++;
        goto out;
    }
    (xmedia_void)ir_next_reader_clr_inc(rd);

    osal_memcpy(last_key, &key, sizeof(key));

    cnt++;

start_timer_out:
    polsat_process_timeout(ir, ip, last_key, wr, &cnt);
out:
    return fail ? -1 : (cnt ? 0 : -1);
}

EXPORT_SYMBOL(polsat_match);
EXPORT_SYMBOL(polsat_parse);
