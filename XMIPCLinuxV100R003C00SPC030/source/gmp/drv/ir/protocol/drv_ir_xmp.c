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
#if 1
#define mm_ps(phase, minp, maxp, mins, maxs) do { \
        minp = (phase)->minp; \
        maxp = (phase)->maxp; \
        mins = (phase)->mins; \
        maxs = (phase)->maxs; \
    } while (0)
#else
#define mm_ps(phase, minp, maxp, mins, maxs)
#endif

#define XMP_UNIT              150   /* us */
#define XMP_LEADER            210   /* us */
#define XMP_NIBBLE_PREFIX     760   /* us */
#define XMP_DIVIDER_UNIT      1540  /* us */
#define XMP_HALFFRAME_SPACE   12000 /* us */
#define XMP_TRAILER_SPACE     20000 /* should be 80ms but not all dureation supliers can go that high */
#define MAX_XMP_INFR_NR       2

typedef struct {
    xmedia_u32 toggle;
    xmedia_u32 count;
    xmedia_u32 durations[16]; /* 16:durations[] max */
    xmedia_u32 scancode;
} xmp_dec;

struct xmp_timer{
    xmedia_u32 index;
    struct timer_list xmp_timer_list;
};

xmp_dec g_xmp_dec_info;
static xmedia_u32 g_deal_1st_pulse_group = 0;
static xmedia_ulong g_xmp_repeat_next_time[MAX_XMP_INFR_NR];
static key_attr g_xmp_last_key[MAX_XMP_INFR_NR];
static struct xmp_timer g_xmp_timer[MAX_XMP_INFR_NR];
static xmedia_u32 g_xmp_redundant_frame_flag = 0;

static xmedia_void xmp_keyup_proc(struct timer_list *ptimer)
{
    key_attr *last_key = NULL;
    struct xmp_timer *curtimer = from_timer(curtimer,ptimer,xmp_timer_list);
    if (curtimer->index >= MAX_XMP_INFR_NR) {
        ir_info("xmp keyup timer, index > MAX_XMP_INFR_NR!\n");
        return;
    }

    last_key = &g_xmp_last_key[curtimer->index];
    if ((last_key->lower || last_key->upper) && last_key->key_stat != KEY_STAT_UP) {
        last_key->key_stat = KEY_STAT_UP;
        g_deal_1st_pulse_group = 0;
        g_xmp_redundant_frame_flag = 0;

        if (g_ir_local.key_up_event) {
            ir_insert_key_tail(g_ir_local.key_buf, last_key);
            wake_up_interruptible(&g_ir_local.read_wait);
        }
        last_key->lower = last_key->upper = 0;

        osal_memset(&g_xmp_dec_info, 0, sizeof(xmp_dec));
    }
    return;
}

xmedia_void xmp_init(xmedia_void)
{
    xmedia_s32 i;
    for (i = 0; i < MAX_XMP_INFR_NR; i++) {
        timer_setup(&g_xmp_timer[i].xmp_timer_list,xmp_keyup_proc,0);
    }

    osal_memset(g_xmp_last_key, 0, MAX_XMP_INFR_NR * sizeof(key_attr));

    osal_memset(&g_xmp_dec_info, 0, sizeof(xmp_dec));
}

xmedia_void xmp_exit(xmedia_void)
{
    xmedia_s32 i;
    for (i = 0; i < MAX_XMP_INFR_NR; i++) {
        del_timer_sync(&g_xmp_timer[i].xmp_timer_list);
    }
}

#define print_mm_sp(phase, name) do { \
        ir_debug("%s: minp:%d, maxp:%d, mins:%d, maxp:%d\n", \
            name,(phase)->minp, (phase)->maxp, (phase)->mins, \
            (phase)->maxs); \
    } while (0)

/* to see a frame is a full frame or a repeat frame */
ir_match_result xmp_match(ir_match_type type,
                          ir_buffer *buf, const ir_protocol *ip)
{
    key_attr *key = NULL;
    xmedia_s32 idx;
    idx = ip->priv;
    if (idx >= MAX_XMP_INFR_NR) {
        ir_error("xmp , private data error!\n");
        return IR_MATCH_NOT_MATCH;
    }
    key = &buf->buf[buf->reader];
    switch (type) {
        case IR_MTT_HEADER: {
            if (!key->upper && !key->lower) {
                return IR_MATCH_NOT_MATCH;
            }

            /* is a frame header? */
            if (key_match_phase(key, &ip->attr.header) ||
               (key->lower + key->upper - XMP_LEADER) < (4 * XMP_LEADER - 40)) { /* 4 40:header phase */
                return IR_MATCH_NOT_MATCH;
            }

            if ((key_match_phase(key, &ip->attr.header) == 0) && (key->upper < 5 * XMP_LEADER)) { /* 5:headerphase */
                ir_debug("xmp header match ok!\n");
                return IR_MATCH_MATCH;
            }
            ir_debug("%s->%d, header not match! ip at:%p" \
                " header[p, s, f]: [%d, %d, %d], key[l, u]:[%d, %d]\n",
                __func__, __LINE__, ip, ip->attr.header.pluse,
                ip->attr.header.space, ip->attr.header.factor,
                (xmedia_u32)key->lower, (xmedia_u32)key->upper);
            print_mm_sp(&ip->attr.header, "header");

            return IR_MATCH_NOT_MATCH;
        }

        case IR_MTT_FRAME: {
            xmedia_s32 i;
            xmedia_s32 j;
            xmedia_s32 n;
            ir_debug("idx:%d, checking symbol(at %d)[%d, %d]!\n",
                idx, buf->reader, (xmedia_u32)buf->buf[buf->reader].lower,
                (xmedia_u32)buf->buf[buf->reader].upper);

            if (!key->upper && !key->lower) {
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

            ir_debug("%s->%d,idx:%d header match!\n", __func__, __LINE__, idx);
            n = buf->reader + ip->attr.wanna_bits;
            n %= MAX_SYMBOL_NUM;

            key = &buf->buf[n];
            if (!key->upper && !key->lower) {
                ir_debug("%s->%d, idx:%d, needs more data\n", __func__, __LINE__, idx);
                return IR_MATCH_NEED_MORE_DATA;
            }

            /* check frame symbols */
            for (i = 0, j = i + buf->reader; i < ip->attr.wanna_bits + 1; i++, j++) {
                if (j >= MAX_SYMBOL_NUM) {
                    j -= MAX_SYMBOL_NUM;
                }
                key = &buf->buf[j];

                if (!key->lower && !key->upper) {
                    return IR_MATCH_NEED_MORE_DATA;
                }

                if (eq_margin((xmedia_u32)key->lower, XMP_LEADER, XMP_UNIT) == 0) {
                    return IR_MATCH_NOT_MATCH;
                }

                if (((i == 3) && ((key->lower + key->upper - XMP_LEADER) < (XMP_LEADER * 10))) /* 3:3bit,10:phase */
                  || ((i == 8) && (key->upper < 8000))) { /* 8:eighth bit,8000:upper max */
                    return IR_MATCH_NOT_MATCH;
                }
            }
            return IR_MATCH_MATCH;
        }
        case IR_MTT_BURST:
        /* fall though */
        default:
            return IR_MATCH_NOT_MATCH;
    }
}

static xmedia_s32 ir_xmp_decode(xmp_dec *data)
{
    xmedia_u32 divider;
    xmedia_u8 i;
    xmedia_u8 addr;
    xmedia_u8 subaddr;
    xmedia_u8 subaddr2;
    xmedia_u8 toggle;
    xmedia_u8 oem;
    xmedia_u8 obc1;
    xmedia_u8 obc2;
    xmedia_u8 sum1;
    xmedia_u8 sum2;
    xmedia_u32 *n;
    xmedia_u32 scancode;
    xmedia_u32 tmp1;

    n = data->durations;

    if (data->count != 16 || n[3] < 10 * XMP_LEADER) { /* 16:data->durations[] max. 3:n third value.10:cardinality */
        ir_debug("frame error!\n");
        return -EINVAL;
    }

    /*
     * the 4th nibble should be 15 so base the divider on this
     * to transform durations into nibbles. substract 2000 from
     * the divider to compensate for fluctuations in the signal
     */
    divider = (n[3] - XMP_NIBBLE_PREFIX) / 15 - 2; /* 3 15 2: divider value calculation method */
    if (divider < 50) { /* 50:divider min */
        ir_debug("divider(%d) too small n[3]:%d\n", divider, n[3]); /* 3:the third n array */
    }

    ir_debug("devider:%d\n", divider);

    for (i = 0; i < 16; i++) { /* 16:data->durations[] max */
        tmp1 = n[i];
        if (n[i] < 850) { /* 850:data->durations[] val max */
            n[i] = 0;
            continue;
        }
        if (((n[i] - XMP_NIBBLE_PREFIX) % divider) >= (divider * 74 / 100)) { /* 74 100:divider verification */
            n[i] = (n[i] - XMP_NIBBLE_PREFIX) / divider + 1;
            ir_debug("changed n[%d]:%d divider:%d tmp1:%d \n", i, n[i], divider, tmp1);
        } else {
            n[i] = (n[i] - XMP_NIBBLE_PREFIX) / divider;
        }
    }

    sum1 = (15 + n[0] + n[1] + n[2] + n[3] + /* 15 2 3:sum1 calculation method */
            n[4] + n[5] + n[6] + n[7]) % 16; /* 16 4 5 6 7:sum1 calculation method */
    sum2 = (15 + n[8] + n[9] + n[10] + n[11] + /* 15 8 9 10 11: sum2 calculation method */
            n[12] + n[13] + n[14] + n[15]) % 16; /* 16 15 14 13 12: sum2 calculation method */
    for (i = 0; i < 16; i++) { /* 16:data->durations[] max */
        ir_debug("n[%d]:%d \n", i, n[i]);
    }

    if (sum1 != 15 || sum2 != 15) { /* 15:sum1 sum2 verification */
        ir_debug("checksum errors sum1=0x%X sum2=0x%X\n", sum1, sum2);

        return -EINVAL;
    }

    subaddr  = (n[0] << 4) | n[2]; /* 0:n[0] is high 4bit,2:n[2] low 4bit */
    subaddr2 = (n[8] << 4) | n[11]; /* 8:n[8] is high 4bit,11:n[11] low 4bit */
    oem      = (n[4] << 4) | n[5]; /* 4:n[4] is high 4bit,5:n[5] low 4bit */
    addr     = (n[6] << 4) | n[7]; /* 6:n[6] is high 4bit,7:n[7] low 4bit */
    toggle   = n[10]; /* 10:data->durations[10] val */
    obc1 = (n[12] << 4) | n[13]; /* 12:n[12] is high 4bit,13:n[13] low 4bit */
    obc2 = (n[14] << 4) | n[15]; /* 14:n[14] is high 4bit,15:n[15] low 4bit */
    if (subaddr != subaddr2) {
        ir_debug("subaddress nibbles mismatch 0x%02X != 0x%02X\n", subaddr, subaddr2);

        ir_info("3f 0x%02X != 0x%02X\n", subaddr, subaddr2);

        for (i = 0; i < 16; ++i) { /* 16:data->durations[] max */
            ir_info("n[%d]==%d\n", i, n[i]);
        }

        return -EINVAL;
    }
    if (oem != 0x44) {
        ir_debug("warning: OEM nibbles 0x%02X. expected 0x44\n", oem);
    }

    scancode = (addr << 24) | (subaddr << 16) | (obc1 << 8) | obc2; /* 8 16 24:transfer corresponding bit */
    g_xmp_dec_info.scancode = scancode;

    data->toggle = toggle;

    return 0;
}

xmedia_s32 xmp_parse(ir_priv *ir, ir_protocol *ip, ir_buffer *rd, ir_buffer *wr)
{
    key_attr *symbol = NULL;
    key_attr key;
    xmedia_u32 i;
    xmedia_u32 cnt = 0;
    xmedia_s32 fail = 0;
    key_attr *last_key = NULL;
    xmedia_u32 idx = ip->priv;
    xmp_dec *data = &g_xmp_dec_info;
    xmedia_s32 ret;

    if (idx >= MAX_XMP_INFR_NR) {
        ir_error("xmp , private data error!\n");
        return -1;
    }

    del_timer_sync(&g_xmp_timer[idx].xmp_timer_list);
    last_key = &g_xmp_last_key[idx];

    /* header phase */
    osal_memset(&key, 0, sizeof(key_attr));

    osal_memset(data, 0, sizeof(xmp_dec));

    symbol = &rd->buf[rd->reader];

    /* data phase */
    osal_memcpy(key.protocol_name, ip->ir_code_name, PROTOCOL_NAME_SZ);

    i = 0;
    while (symbol->upper && symbol->lower && i < ip->attr.wanna_bits) {
        if (symbol->upper < 8000) { /* 8000:upper max */
            data->durations[data->count++] = (xmedia_u32)symbol->upper + (xmedia_u32)symbol->lower - XMP_LEADER;
            i++;
        }
        symbol = ir_next_reader_clr_inc(rd);
    }
    ir_debug("count = %d, i = %d [%d,%d]\n", data->count, i, (xmedia_u32)symbol->lower, (xmedia_u32)symbol->upper);

    ret = ir_xmp_decode(data);
    if (ret == 0) {
        key.upper = 0;
        key.lower = g_xmp_dec_info.scancode;

        if ((last_key->upper || last_key->lower) &&
            (g_deal_1st_pulse_group == 1) &&
            (g_xmp_dec_info.toggle == 9) && /* 9:toggle count */
            (last_key->key_stat != KEY_STAT_UP)) {
            last_key->key_stat = KEY_STAT_UP;
            if (ir->key_up_event) {
                ir_insert_key_tail(wr, last_key);
            }

            cnt++;
            g_deal_1st_pulse_group = 0;
            g_xmp_redundant_frame_flag = 0;

            goto start_timer_out;
        }

        if ((last_key->upper || last_key->lower) &&
            (g_xmp_dec_info.toggle != 9) && /* 9:toggle count */
            (last_key->upper == key.upper) &&
            (last_key->lower == key.lower) &&
            (last_key->key_stat != KEY_STAT_UP)) {
            g_xmp_redundant_frame_flag++;
            /* should i send a repeat key? */
            if (time_after(jiffies, g_xmp_repeat_next_time[idx]) &&
                ir->key_repeat_event && (g_xmp_redundant_frame_flag > 1)) {
                last_key->key_stat = KEY_STAT_HOLD;
                ir_insert_key_tail(wr, last_key);
                g_xmp_repeat_next_time[idx] = jiffies +
                                            msecs_to_jiffies(ir->key_repeat_interval);
            }
            cnt++;
            goto start_timer_out;
        }

        if ((g_xmp_dec_info.toggle != 0) && (g_deal_1st_pulse_group == 0)
            && (last_key->key_stat != KEY_STAT_DOWN) && (last_key->key_stat != KEY_STAT_HOLD)) {
            key.key_stat = KEY_STAT_DOWN;

            ir_insert_key_tail(wr, &key);
            g_xmp_repeat_next_time[idx] = jiffies + msecs_to_jiffies(ir->key_repeat_interval);

            osal_memcpy(last_key, &key, sizeof(key));
            cnt++;

            goto start_timer_out;
        }

       /*
        * a new key received.
        * send a up event of last key if exist.
        */
        if ((last_key->upper || last_key->lower) &&
            (g_xmp_dec_info.toggle == 9 || g_xmp_dec_info.toggle == 0) && /* 9:toggle count */
             last_key->key_stat != KEY_STAT_UP &&
            (last_key->upper != key.upper || last_key->lower != key.lower)) {
            last_key->key_stat = KEY_STAT_UP;
            g_deal_1st_pulse_group = 0;
            g_xmp_redundant_frame_flag = 0;
            if (ir->key_up_event) {
                ir_insert_key_tail(wr, last_key);
            }
            cnt++;
        }

        ir_debug("key parsed:[l:%llu, u:%llu, s:%d, p:%s]!\n",
            key.lower, key.upper, key.key_stat, key.protocol_name);

        if (g_xmp_dec_info.toggle != 9) { /* 9:toggle count */
            key.key_stat = KEY_STAT_DOWN;
            ir_insert_key_tail(wr, &key);
            g_xmp_repeat_next_time[idx] = jiffies + msecs_to_jiffies(ir->key_repeat_interval);

            osal_memcpy(last_key, &key, sizeof(key));

            g_deal_1st_pulse_group = 1;
            cnt++;
        } else {
            g_xmp_dec_info.toggle = 0;
        }

        goto start_timer_out;
    } else {
        fail++;
    }
start_timer_out:
    osal_memset(&g_xmp_dec_info, 0, sizeof(xmp_dec));

    del_timer_sync(&g_xmp_timer[idx].xmp_timer_list);
    if (g_time_out_flag == XMEDIA_TRUE) {
        g_time_out_flag = XMEDIA_FALSE;
        if ((last_key->key_stat != KEY_STAT_UP) && (last_key->upper || last_key->lower)) {
            last_key->key_stat = KEY_STAT_UP;
            g_deal_1st_pulse_group = 0;
            g_xmp_redundant_frame_flag = 0;
            if (ir->key_up_event) {
                ir_insert_key_tail(wr, last_key);
            }
            cnt++;
        }
    } else {
        if (ip->key_hold_timeout_time == 0) {
            g_xmp_timer[idx].xmp_timer_list.expires = jiffies
                + msecs_to_jiffies(ir->key_hold_timeout_time);
        } else {
            g_xmp_timer[idx].xmp_timer_list.expires = jiffies
                + msecs_to_jiffies(ip->key_hold_timeout_time);
        }

        g_xmp_timer[idx].index = idx;
        add_timer(&g_xmp_timer[idx].xmp_timer_list);
    }

    return fail ? -1 : (cnt ? 0 : -1);
}

EXPORT_SYMBOL(xmp_match);
EXPORT_SYMBOL(xmp_parse);