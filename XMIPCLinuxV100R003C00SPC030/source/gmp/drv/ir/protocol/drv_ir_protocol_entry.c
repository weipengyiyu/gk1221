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
#include <linux/list.h>

#include "drv_ir.h"
#include "drv_ir_protocol.h"
#include "drv_ir_utils.h"
#include "drv_ir_protocols_descript.h"

static struct list_head g_ir_prot_head;
DEFINE_SPINLOCK(g_irlock);

/* store the max & min value of pluse and space to minx and maxx */
#define mm_ps(phase, minp, maxp, mins, maxs) do { \
        xmedia_u32 pluse, space, factor; \
        pluse  = (xmedia_u32)(phase)->pluse; \
        space  = (xmedia_u32)(phase)->space; \
        factor = (phase)->factor; \
        minp = (pluse) * (100 - (factor)) / 100; \
        maxp = (pluse) * (100 + (factor)) / 100; \
        mins = (space) * (100 - (factor)) / 100; \
        maxs = (space) * (100 + (factor)) / 100; \
    } while (0)


xmedia_s32 ir_protocol_check(ir_protocol *ip)
{
    struct list_head *c = NULL;
    ir_protocol *ci = NULL;

    if (((ip->node.next != NULL) && (ip->node.prev != NULL)) &&
        ((ip->node.next != &ip->node) &&
        (ip->node.prev != &ip->node))) {
        ir_info("protocol may be link to somewhere," \
                  "ip->node.next:%p,ip->node.prev:%p!\n",
                  ip->node.next, ip->node.prev);
        return -1;
    }

    if (ip->ir_code_name == NULL || ip->match == NULL || ip->handle == NULL ||
        (ip->idx >= IR_PROT_MAX)) {
        return -1;
    }

    if (((xmedia_u32)ip->flag & INFR_HAS_ERR_HANDLE) &&
         (ip->match_error == NULL || ip->parse_error == NULL)) {
        return -1;
    }

    if (list_empty(&g_ir_prot_head)) {
        return 0;
    }

    list_for_each(c, &g_ir_prot_head) {
        ci = list_entry(c, ir_protocol, node);
        if (((ci->idx == ip->idx) && (ci->priv == ip->priv))) {
            ir_info("protocol(%s)'s private data have been used by %s!\n",
                      ip->ir_code_name,
                      ci->ir_code_name);
            return -1;
        }

        if (!strncmp(ci->ir_code_name, ip->ir_code_name, strlen(ip->ir_code_name))) {
            ir_info("%s have been registered or used!\n", ip->ir_code_name);
            return -1;
        }
    }

    return 0;
}

static xmedia_void inline init_mmps(ir_protocol *ip)
{
    mm_ps(&ip->attr.header, ip->attr.header.minp,
          ip->attr.header.maxp, ip->attr.header.mins,
          ip->attr.header.maxs);

    if (ip->attr.second_header.pluse || ip->attr.second_header.space) {
        mm_ps(&ip->attr.second_header, ip->attr.second_header.minp,
              ip->attr.second_header.maxp,
              ip->attr.second_header.mins,
              ip->attr.second_header.maxs);
    }

    mm_ps(&ip->attr.b0, ip->attr.b0.minp,
          ip->attr.b0.maxp, ip->attr.b0.mins,
          ip->attr.b0.maxs);

    mm_ps(&ip->attr.b1, ip->attr.b1.minp,
          ip->attr.b1.maxp, ip->attr.b1.mins,
          ip->attr.b1.maxs);

    mm_ps(&ip->attr.burst, ip->attr.burst.minp,
          ip->attr.burst.maxp, ip->attr.burst.mins,
          ip->attr.burst.maxs);

    if (ip->attr.repeat.pluse || ip->attr.repeat.space) {
        mm_ps(&ip->attr.repeat, ip->attr.repeat.minp,
              ip->attr.repeat.maxp, ip->attr.repeat.mins,
              ip->attr.repeat.maxs);
    }
}

xmedia_s32 ir_register_protocol(ir_protocol *ip)
{
    struct list_head *curr = NULL;
    struct list_head *prev = NULL;
    ir_protocol *p = NULL;
    xmedia_ulong flag;

    if (ir_protocol_check(ip)) {
        return -1;
    }

    spin_lock_irqsave(&g_irlock, flag);
    INIT_LIST_HEAD(&ip->node);
    init_mmps(ip);

    if (strlen(ip->ir_code_name) >= PROTOCOL_NAME_SZ) {
        ip->ir_code_name[PROTOCOL_NAME_SZ - 1 ] = '\0';
    }

    if (list_empty_careful(&g_ir_prot_head)) {
        list_add(&ip->node, &g_ir_prot_head);
        goto out;
    }

    /*
     * we need to do some sort.
     * sort rules:
     * 1. some protocol has obvious header/burst and
     * fix number of bits data, and has second header, will be set
     * in the first part of the list.
     *
     * 2. some protocol has obvious header/burst and
     * fix number of bits data, will be insert in the second part
     * of the list.
     *
     * 3. rc6 will be insert in the third part.
     * 4. rc5 at the last.
     * 5. others at the end.
     */
    if (ip->idx < IR_PROT_RC5) {
        if (ip->attr.second_header.pluse ||
            ip->attr.second_header.space) {
            list_add(&ip->node, &g_ir_prot_head);
        } else {
            prev = g_ir_prot_head.next;
            list_for_each(curr, &g_ir_prot_head) {
                p = list_entry(curr, ir_protocol, node);
                if (!p->attr.second_header.pluse &&
                    !p->attr.second_header.space) {
                    break;
                }
                prev = curr;
            }
            list_add(&ip->node, prev);
        }
    } else if (ip->idx == IR_PROT_RC6) {
        prev = g_ir_prot_head.next;
        list_for_each(curr, &g_ir_prot_head) {
            p = list_entry(curr, ir_protocol, node);
            if (p->idx < IR_PROT_RC5) {
                continue;
            }

            if (((p->idx == IR_PROT_RC6) && (p->attr.wanna_bits <= ip->attr.wanna_bits)) ||
                ((p->idx == IR_PROT_RC5) || (p->idx == IR_PROT_RC5X))) {
                break;
            }
            prev = curr;
        }
        list_add(&ip->node, prev);
    } else if ((ip->idx == IR_PROT_RC5) || (ip->idx == IR_PROT_RC5X)) {
        prev = g_ir_prot_head.next;
        list_for_each(curr, &g_ir_prot_head) {
            p = list_entry(curr, ir_protocol, node);
            if ((p->idx != IR_PROT_RC5) && (p->idx != IR_PROT_RC5X)) {
                continue;
            }

            if (p->attr.wanna_bits <= ip->attr.wanna_bits) {
                break;
            }
            prev = curr;
        }
        list_add(&ip->node, prev);
    } else {
        list_add_tail(&ip->node, &g_ir_prot_head);
    }

    if (strlen(ip->ir_code_name) >= PROTOCOL_NAME_SZ) {
        ip->ir_code_name[PROTOCOL_NAME_SZ - 1 ] = '\0';
    }

out:
    spin_unlock_irqrestore(&g_irlock, flag);
    return 0;
}

xmedia_s32 ir_unregister_protocol(ir_protocol *ip)
{
    xmedia_ulong flag;
    spin_lock_irqsave(&g_irlock, flag);
    list_del(&ip->node);
    spin_unlock_irqrestore(&g_irlock, flag);
    return 0;
}

xmedia_s32 ir_protocol_init(xmedia_void)
{
    xmedia_s32 i;
    xmedia_s32 cnt;
    ir_protocol *ip = NULL;

    INIT_LIST_HEAD(&g_ir_prot_head);
    cnt = ARRAY_SIZE(g_ir_protocols);
    for (i = 0 ; i < cnt; i++) {
        ip = &g_ir_protocols[i];
        if (ip->ir_code_name == NULL || ip->match == NULL || ip->handle == NULL ||
           (ip->idx == IR_PROT_MAX)) {
            break;
        }

        if (ir_register_protocol(ip)) {
            ir_error("fail to regist protocol %s\n", ip->ir_code_name);
        }
    }

    if (!i) {
        ir_info("no protocols registered!\n");
        return -1;
    }

    return 0;
}

xmedia_s32 ir_protocol_exit(xmedia_void)
{
    ir_protocol *ip = NULL;
    while (!list_empty_careful(&g_ir_prot_head)) {
        ip = list_first_entry(&g_ir_prot_head, ir_protocol, node);
        (xmedia_void)ir_unregister_protocol(ip);
    }

    return 0;
}

ir_protocol *ir_prot_first(xmedia_void)
{
    ir_protocol *ip = NULL;
    if (list_empty_careful(&g_ir_prot_head)) {
        return NULL;
    }

    ip = list_first_entry(&g_ir_prot_head, ir_protocol, node);
    return ip;
}

ir_protocol *ir_prot_next(const ir_protocol *curr)
{
    const struct list_head *c = &curr->node;
    ir_protocol *ip = NULL;
    if (list_is_last(c, &g_ir_prot_head)) {
        return NULL;
    }

    c  = curr->node.next;
    ip = list_entry(c, ir_protocol, node);
    return ip;
}

xmedia_s32 ir_prot_valid(ir_protocol *ip)
{
    return (ip && ip->ir_code_name && ip->idx != IR_PROT_MAX);
}

/*
 * simply check the pluse and space of this key
 * is fall in the special phase's pluse and space.
 * return 0 while match, others not match.
 * NOTE: call this routine is not correct
 * if phase is not exist or is not completely exist
 * (both pluse and space) in a symbol sequence.
 */
xmedia_s32 key_match_phase(const key_attr *key, const phase_attr *phase)
{
    xmedia_u32 min;
    xmedia_u32 max;

    min = phase->minp;
    max = phase->maxp;
    if (data_fallin((xmedia_u32)key->lower, min, max)) {
        min = phase->mins;
        max = phase->maxs;
        if (data_fallin((xmedia_u32)key->upper, min, max)) {
            return 0;
        }
    }

    return 1;
}

EXPORT_SYMBOL(ir_register_protocol);
EXPORT_SYMBOL(ir_unregister_protocol);