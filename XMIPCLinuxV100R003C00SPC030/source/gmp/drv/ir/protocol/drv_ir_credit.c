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

xmedia_void credit_init(xmedia_void)
{
}

xmedia_void credit_exit(xmedia_void)
{
}

#define print_mm_sp(phase, name) do { \
        ir_debug("%s: minp:%d, maxp:%d, mins:%d, maxp:%d\n", \
            name,(phase)->minp, (phase)->maxp, (phase)->mins, \
            (phase)->maxs); \
    } while (0)

static xmedia_s32 check_null(xmedia_u64 first, xmedia_u64 second)
{
    xmedia_s32  ret = (xmedia_s32) (!first && !second);
    return ret;
}

ir_match_result credit_check_header(ir_buffer *buf, const ir_protocol *ip, key_attr *key)
{
    if (check_null(key->upper, key->lower)) {
        return IR_MATCH_NOT_MATCH;
    }
    ir_debug("%s->%d, checking header at %d[%d, %d]!\n", __func__, __LINE__,
               buf->reader, (xmedia_u32)key->lower, (xmedia_u32)key->upper);
    /* is a frame header? */
    if (key_match_phase(key, &ip->attr.header) == 0) {
        return IR_MATCH_MATCH;
    }
    ir_debug("%s->%d, header at %d [%d, %d] not match [%d, %d, %d]!\n", __func__, __LINE__,
               buf->reader, (xmedia_u32)key->lower, (xmedia_u32)key->upper, ip->attr.header.pluse,
               ip->attr.header.space, ip->attr.header.factor);
    return IR_MATCH_NOT_MATCH;
}

ir_match_result credit_check_frame(ir_buffer *buf, const ir_protocol *ip, key_attr *key, xmedia_s32 idx)
{
    xmedia_s32 i;
    xmedia_s32 j;
    xmedia_s32 n;
    xmedia_u64 minp;
    xmedia_u64 maxp;
    xmedia_u64 mins;
    xmedia_u64 maxs;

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
        n = ip->attr.wanna_bits + 1;
    }
    /* checking stop bit. */
    ir_debug("%s->%d,idx:%d checking stop bit!\n", __func__, __LINE__, idx);

    n = buf->reader + n;
    n %= MAX_SYMBOL_NUM;
    key = &buf->buf[n];
    if (check_null(key->upper, key->lower)) {
        ir_debug("%s->%d, idx:%d, needs more data\n",
                   __func__, __LINE__, idx);
        return IR_MATCH_NEED_MORE_DATA;
    }

    if (key_match_phase(key, &ip->attr.b1)) {
        ir_debug("%s->%d, stop bit not match!\n", __func__, __LINE__);
        return IR_MATCH_NOT_MATCH;
    }
    /* try find burst. */
    ir_debug("%s->%d,idx:%d header match!\n", __func__, __LINE__, idx);
    n = ip->attr.wanna_bits + 2; /* 2:attr.wanna_bits + 2 is frame bit */
    n = buf->reader + n;
    n %= MAX_SYMBOL_NUM;
    key = &buf->buf[n];
    ir_debug("%s->%d, checking burst at(%d) [%d, %d]!\n",
               __func__, __LINE__, n, (xmedia_u32)key->lower, (xmedia_u32)key->upper);
    if (!key->upper && !key->lower) {
        ir_debug("%s->%d, idx:%d, needs more data\n",
                   __func__, __LINE__, idx);
        return IR_MATCH_NEED_MORE_DATA;
    }

    /*
     * burst match?
     * CREDIT frame burst may fall in [space ,8%],
     * but it still can greater than space !
     */
    mm_ps(&ip->attr.burst, minp, maxp, mins, maxs);
    ir_debug("%s->%d, mins:%llu, maxs:%llu !\n", __func__, __LINE__, mins, maxs);
    if ((key_match_phase(key, &ip->attr.burst) == 0) ||
        (data_fallin((xmedia_u32)key->lower, minp, maxp) &&
        key->upper >= 20000)) { /* 20000: frame burst judge */
        ir_debug("%s->%d, idx:%d, frame burst match!\n",
                   __func__, __LINE__, idx);
        /* check frame symbols */
        for (i = 0, j = i + buf->reader + 1; i < ip->attr.wanna_bits && j != n;
                i++, j++) {
            j %= MAX_SYMBOL_NUM;
            if (j == n) {
                break;
            }
            key = &buf->buf[j];

            if (check_null(key->upper, key->lower)) {
                ir_error("%s->%d, need more symbols !\n",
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
ir_match_result credit_match(ir_match_type type,
                             ir_buffer *buf, const ir_protocol *ip)
{
    xmedia_s32 idx;
    key_attr *key = NULL;
    ir_match_result ret = 0;

    idx = ip->priv;
    if (idx >= MAX_CREDIT_INFR_NR) {
        ir_error("credit, private data error!\n");
        return IR_MATCH_NOT_MATCH;
    }
    key = &buf->buf[buf->reader];
    switch (type) {
        case IR_MTT_HEADER: {
            ret = credit_check_header(buf, ip, key);
            return ret;
        }
        case IR_MTT_FRAME: {
            ret = credit_check_frame(buf, ip, key, idx);
            return ret;
        }
        case IR_MTT_BURST:
        /* fall though */
        default:
            return IR_MATCH_NOT_MATCH;
    }
}
xmedia_s32 credit_frame_parse(ir_priv *ir,   ir_protocol *ip,
                          ir_buffer *rd, ir_buffer *wr)
{
    xmedia_s32 cnt = 0;
    xmedia_s32 fail = 0;
    xmedia_u32 i;
    key_attr *symbol = NULL;
    key_attr key;
    xmedia_u64 minp;
    xmedia_u64 maxp;
    xmedia_u64 mins;
    xmedia_u64 maxs;
    xmedia_u32 idx = ip->priv;
    if (idx >= MAX_CREDIT_INFR_NR) {
        ir_error("credit, private data error!\n");
        goto out;
    }
    /* header phase */
    osal_memset(&key, 0, sizeof(key_attr));
    ir_debug("try parse header(at %d)!\n", rd->reader);
    symbol = &rd->buf[rd->reader];
    mm_ps(&ip->attr.header, minp, maxp, mins, maxs);
    /* frame start? */
    if ((data_fallin((xmedia_u32)symbol->lower, minp, maxp) == 0) ||
        (data_fallin((xmedia_u32)symbol->upper, mins, maxs) == 0)) {
        ir_debug("CREDIT : cannot parse!!!" \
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

    /* data phase */
    osal_memcpy(key.protocol_name, ip->ir_code_name, PROTOCOL_NAME_SZ);

    symbol = ir_next_reader_clr_inc(rd);
    ir_debug("try parse data(at %d)!\n", rd->reader);
    i = 0;
    /* + 1 to skip stop bits */
    while (symbol->upper && symbol->lower && i < ip->attr.wanna_bits + 1) {
        /* skip stop bit */
        if (i == ip->attr.wanna_bits) {
            symbol = ir_next_reader_clr_inc(rd);
            break;
        }

        mm_ps(&ip->attr.b0, minp, maxp, mins, maxs);
        if (data_fallin((xmedia_u32)symbol->upper, mins, maxs) &&
            data_fallin((xmedia_u32)symbol->lower, minp, maxp)) {
            symbol = ir_next_reader_clr_inc(rd);
            i++;
            continue;
        }

        mm_ps(&ip->attr.b1, minp, maxp, mins, maxs);
        if (data_fallin((xmedia_u32)symbol->upper, mins, maxs) &&
            data_fallin((xmedia_u32)symbol->lower, minp, maxp)) {
            if (i < 64) { /* 64:lower max bit */
                key.lower |= (xmedia_u64)(((xmedia_u64)1) << i);
            } else {
                key.upper |= (xmedia_u64)(((xmedia_u64)1) << (i - 64)); /* 64:lower max bit */
            }
            symbol = ir_next_reader_clr_inc(rd);
            i++;
            continue;
        }
        ir_info("%s->%d, CREDIT : unkown symbol[l, u]: [%d, %d]," \
                  " b0[p, s, f]: [%d, %d, %d]," \
                  " b1[p, s, f]: [%d, %d, %d]. assume to 0!\n",
                  __func__, __LINE__,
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
    if ((data_fallin((xmedia_u32)symbol->lower, minp, maxp) == 0) ||
       (symbol->upper < maxs &&
       (data_fallin((xmedia_u32)symbol->upper, mins, maxs) == 0))) {

        ir_info("%s->%d, CREDIT : unkown symbol[l, u]: [%d, %d]," \
                  " burst[p, s, f]: [%d, %d, %d].\n",
                  __func__, __LINE__,
                  (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper,
                  ip->attr.burst.pluse, ip->attr.burst.space,
                  ip->attr.burst.factor);
        fail++;
        goto out;
    } else {
        if (fail) {
            symbol = ir_next_reader_clr_inc(rd);
            goto out;
        }

        key.key_stat = KEY_STAT_DOWN;

        osal_memcpy(key.protocol_name, ip->ir_code_name, PROTOCOL_NAME_SZ);

        ir_debug("key parsed:[l:%llu, u:%llu, s:%d, p:%s]!\n",
                   key.lower, key.upper, key.key_stat, key.protocol_name);
        ir_insert_key_tail(wr, &key);
        symbol = ir_next_reader_clr_inc(rd);
        cnt++;
    }
out:
    return fail ? -1 : (cnt ? 0 : -1);
}
EXPORT_SYMBOL(credit_match);
EXPORT_SYMBOL(credit_frame_parse);