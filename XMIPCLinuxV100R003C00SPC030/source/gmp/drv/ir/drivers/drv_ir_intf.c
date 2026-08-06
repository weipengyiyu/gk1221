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
#include <linux/slab.h>
#include <linux/miscdevice.h>
#include <linux/platform_device.h>
#include <linux/of_platform.h>

#include "drv_ir.h"
#include "drv_ir_ioctl.h"
#include "drv_ir_protocol.h"
#include "drv_ir_utils.h"
#include "drv_ir_register.h"

#define READER_MIN     3
#define WRITER_MAX     497
#define READER_WRITER_MINGAP 5
#define SYMBOL_WIDTH_VAL 0x2701
/* public parameters */
/* chip work mode, key or symbol. */
static xmedia_u32 g_ir_work_mode = IR_MODE_SYMBOL; /* default mode symbol. */

static xmedia_u32 g_ir_frequence = DFT_FREQ;
module_param_named(freq, g_ir_frequence, uint, S_IRUGO);

static xmedia_u32 g_ir_keyhold_timeout = 300;  /* ms */
module_param_named(key_hold_timeout, g_ir_keyhold_timeout, uint, S_IRUGO);

/* ************************* symbol mode parameters *************** */
/* reserve the parameter names. */
static xmedia_u32 g_ir_symbol_width = SYMBOL_WIDTH_VAL;
module_param_named(symbol_width, g_ir_symbol_width, uint, S_IRUGO);

static xmedia_u32 g_ir_symbol_format = DFT_SYMBOL_FMT;
module_param_named(symbol_format, g_ir_symbol_format, uint, S_IRUGO);

static xmedia_u32 g_ir_int_level = 0;
module_param_named(int_level, g_ir_int_level, uint, S_IRUGO);

/* for raw symbol read, specify this parameter. */
static xmedia_u32 g_ir_key_fetch_raw = 0;
module_param_named(key_fetch, g_ir_key_fetch_raw, uint, S_IRUGO);

/* ************************************************************************ */
ir_priv g_ir_local = {0};
key_attr *g_last_key_state = XMEDIA_NULL;
static bool g_is_matched = 0;
xmedia_u32 g_time_out_flag = XMEDIA_FALSE;

static inline xmedia_void ir_enable(const ir_priv *ir)
{
    writel(0x1, ir->base + IR_EN);
}

static inline xmedia_void ir_disable(const ir_priv *ir)
{
    writel(0, ir->base + IR_EN);
}

static inline xmedia_void ir_start(const ir_priv *ir)
{
    writel(1, ir->base + IR_START);
}

ir_priv *get_ir_buf(void)
{
    return &g_ir_local;
}

static xmedia_void ir_set_clk(bool flag)
{
    xmedia_u32 *pir_rest = XMEDIA_NULL;
    xmedia_u32 reg_val;

    pir_rest = osal_ioremap(IR_CLK, 0x4);
    if (pir_rest == XMEDIA_NULL) {
        ir_error("osal_ioremap_nocache IR reset err! \n");
        return;
    }

    reg_val = readl(pir_rest);
    if (flag == XMEDIA_TRUE) {
        /* open clk */
        reg_val |= 0x800;
        reg_val &= 0xfffffbff;
    } else {
        /* close clk */
        reg_val |= 0x400;
        reg_val &= 0xfffff7ff;
    }

    writel(reg_val, pir_rest);
    osal_iounmap(pir_rest);
    return;
}

static xmedia_void ir_set_pinmux(xmedia_void)
{
    xmedia_u32 *pin_mux = XMEDIA_NULL;
    xmedia_u32 reg_val;

    pin_mux = osal_ioremap(IR_PINMUX_ADDR, 0x4);
    if (pin_mux == XMEDIA_NULL) {
        ir_error("osal_ioremap_nocache IR pinmux err! \n");
        return;
    }

    reg_val = readl(pin_mux);
    /* set pinmux: 0x02 = IR_IN */
    reg_val &= 0xfffffff0;
    reg_val |= IR_PINMUX_FUNC;

    writel(reg_val, pin_mux);
    osal_iounmap(pin_mux);
    return;
}

static xmedia_void ir_clear_fifo(const ir_priv *ir)
{
    xmedia_u32 cnt;
    xmedia_u32 i;

    cnt = readl(ir->base + IR_DATAH);
    for (i = 0; i < cnt; i++) {
        readl(ir->base + IR_DATAL);
    }
}

static xmedia_s32 ir_config(const ir_priv *ir)
{
    xmedia_u32 val = 0;

    ir_enable(ir);
    while (((xmedia_u32)(readl(ir->base + IR_BUSY)) & 0x1) && val++ < 1000) { /* 1000:value max */
        (xmedia_void)schedule_timeout(10); /* 10:timer out value 10 ms */
    }

    if (val >= 1000) { /* 1000:value max */
        ir_info("ir module is busy!\n");
        return -EBUSY;
    }

    if (ir->chip_param.work_mode == IR_MODE_KEY) {
        return -EINVAL;
    } else {
        val = ((ir->chip_param.ir_max_symbol << 16) | /* 16:val sixteenth bit */
               (ir->chip_param.ir_format << 14) | /* 14:val fourteenth bit */
               (ir->chip_param.ir_max_bits << 8) | /* 8:val eighth bit */
               ((xmedia_u32)ir->chip_param.work_mode << 7) | /* 7:val seventh bit */
               (ir->chip_param.ir_freq));
    }

    ir_debug("IR work at %s mode, config value: 0x%08x\n",
               ir->chip_param.work_mode == IR_MODE_KEY ?
               "key" : "symbol",
               val);

    writel(val, ir->base + IR_CFG);
    g_is_matched = 0;
    return 0;
}

static xmedia_s32 symbol_find_match(ir_priv *ir, ir_protocol *ip, xmedia_s32 *matchs, xmedia_ulong flag)
{
    ir_match_result r;
    xmedia_s32 ret;

    r = ip->match(IR_MTT_FRAME, ir->symbol_buf, ip);
    if ((r != IR_MATCH_MATCH) &&
       ((xmedia_u32)ip->flag & INFR_HAS_ERR_HANDLE)) {
        r = ip->match_error(IR_MTT_FRAME, ir->symbol_buf, ip);
    }

    if (r == IR_MATCH_MATCH) {
        g_is_matched = 1;
        mod_timer(&ir->symbol_timer, jiffies + msecs_to_jiffies(1));
        /* if match, parse this frame */
        ret = ip->handle(ir, ip, ir->symbol_buf, ir->key_buf);
        if (ret == 0) {
            wake_up_interruptible(&ir->read_wait);
        }

        if ((ret != 0) && ((xmedia_u32)ip->flag & INFR_HAS_ERR_HANDLE)) {
            ip->parse_error(ir, ip, ir->symbol_buf, ir->key_buf);
        }
        spin_unlock_irqrestore(&g_irlock, flag);
        return 1;
    } else if (r == IR_MATCH_NEED_MORE_DATA) {
        (*matchs)++;
    }
    return 0;
}

static xmedia_s32 ir_symbol_proc(ir_priv *ir)
{
    ir_protocol *ip = NULL;
    key_attr *key = NULL;
    xmedia_s32 matchs;
    xmedia_ulong flag;
    ir_match_result r;

    /*
     * 1. find out which is a infrared code match the head symbol.
     * 2. if no, parse from this head symbol.
     * 3. if yes, we should check the whole frame to get a
     * accurate match infrared code for this key.
     */
    key = ir_first_read_key(ir->symbol_buf);
    while (key && (!key->upper || !key->lower)) {
        if (!key->upper && !key->lower) {
            if (((ir->symbol_buf->reader > ir->symbol_buf->writer) &&
                (ir->symbol_buf->reader - ir->symbol_buf->writer < READER_WRITER_MINGAP)) ||
                ((ir->symbol_buf->reader < READER_MIN) &&
                (ir->symbol_buf->writer > WRITER_MAX))) {
                ir_error("first break w = %d r = %d l=%lld,up=%lld\n",
                    ir->symbol_buf->writer, ir->symbol_buf->reader, key->lower, key->upper);
                break;
            }
        }
        ir_error("first w = %d r = %d l=%lld,up=%lld\n",
            ir->symbol_buf->writer, ir->symbol_buf->reader, key->lower, key->upper);
        ir_next_reader_clr_inc(ir->symbol_buf);
        key = ir_first_read_key(ir->symbol_buf);
    }

    while (key != NULL && key->upper && key->lower) {
        ir_debug("header key at(%d): key->lower:%lld, key->upper:%lld",
            ir->symbol_buf->reader, key->lower, key->upper);

        spin_lock_irqsave(&g_irlock, flag);
        ip = ir_prot_first();
        matchs = 0;
        while (ir_prot_valid(ip)) {
            if (ip->match == NULL || ip->disabled) {
                ip = ir_prot_next(ip);
                continue;
            }

            /* try find header first! */
            r = ip->match(IR_MTT_HEADER, ir->symbol_buf, ip);
            if (r != IR_MATCH_MATCH) {
                if (r == IR_MATCH_NEED_MORE_DATA) {
                    matchs++;
                    ip = ir_prot_next(ip);
                    continue;
                }

                if ((xmedia_u32)ip->flag & INFR_HAS_ERR_HANDLE) {
                    r = ip->match_error(IR_MTT_HEADER, ir->symbol_buf, ip);
                    if (r != IR_MATCH_MATCH) {
                        if (r == IR_MATCH_NEED_MORE_DATA) {
                            matchs++;
                        }

                        ip = ir_prot_next(ip);
                        continue;
                    }
                } else {
                    ip = ir_prot_next(ip);
                    continue;
                }
            }

            /* find a match. */
            if (symbol_find_match(ir, ip, &matchs, flag)) {
                goto next_frame;
            }

            ip = ir_prot_next(ip);
        }
        spin_unlock_irqrestore(&g_irlock, flag);

        /* if no match, discard this symbol. */
        if (matchs == 0) {
            key = ir_next_reader_clr_inc(ir->symbol_buf);
            continue;
        }

        /*
         * if some infrared code match, do not discard,
         * wait timer expires and try again.
         */
        if (ir_prot_valid(ip) == 0) {
            return -1;
        }

next_frame:
        key = ir_first_read_key(ir->symbol_buf);
    }

    return 0;
}

static xmedia_s32 ir_symbol_prot_macth(ir_priv *ir, ir_protocol *ip, xmedia_ulong flag, xmedia_ulong *deadline)
{
    ir_match_result r;

    while (ir_prot_valid(ip)) {
        if (ip->match == NULL || ip->disabled) {
            ip = ir_prot_next(ip);
            continue;
        }

        r = ip->match(IR_MTT_HEADER, ir->symbol_buf, ip);
        if (r == IR_MATCH_MATCH) {
            r = ip->match(IR_MTT_FRAME, ir->symbol_buf, ip);
            if ((r != IR_MATCH_MATCH) &&
               ((xmedia_u32)ip->flag & INFR_HAS_ERR_HANDLE)) {
                r = ip->match_error(IR_MTT_FRAME, ir->symbol_buf, ip);
            }

            if (r == IR_MATCH_MATCH) {
                spin_unlock_irqrestore(&g_irlock, flag);
                (xmedia_void)ir_symbol_proc(ir);
                (*deadline) = 0;
                return 0;
            }

            if ((*deadline) && time_after_eq(jiffies, (*deadline))) {
                ip = ir_prot_next(ip);
                continue;
            } else {
                (*deadline) = jiffies+msecs_to_jiffies(SYMBOL_PARSE_TIMEOUT);
            }
            /* A new frame start. abort */
            ir->symbol_timer.expires = jiffies+msecs_to_jiffies(SYMBOL_PARSE_TIMEOUT);
            mod_timer(&ir->symbol_timer, ir->symbol_timer.expires);
            spin_unlock_irqrestore(&g_irlock, flag);
            return 1;
        } else if (r == IR_MATCH_NEED_MORE_DATA) {
            /*
             * - For infrared code rc5, which header phase
             * may constain two symbols,
             * and the 2th is not appear yet,
             * we will check after 200ms to see
             * whether the 2th header key received
             * or not. If still not received, discard
             * the 1st key.
             * - While a frame received not integrated,
             * we need to conditional wait for a while,
             * after timeout, and the frame still cannot
             * be parsed, delete the frame.
             *
             * Another case is there are more infra code
             * in protocol array, and some of them have
             * more than one header bits.
             * When the first loop of this timer returned
             * needs more data, but take into account of
             * 200ms after the first check,
             * the follow symbol will be received,
             * if not, we do discard the symbols
             * for we have escaped 200ms!
             */
            if ((*deadline) && time_after_eq(jiffies, (*deadline))) {
                ip = ir_prot_next(ip);
                continue;
            } else {
                (*deadline) = jiffies + msecs_to_jiffies(SYMBOL_PARSE_TIMEOUT);
                ir->symbol_timer.expires = jiffies + msecs_to_jiffies(SYMBOL_PARSE_TIMEOUT);
                mod_timer(&ir->symbol_timer, ir->symbol_timer.expires);
                spin_unlock_irqrestore(&g_irlock, flag);
                return 1;
            }
        }
        ip = ir_prot_next(ip);
    }
    return 2; /* 2:return Continue execution */
}

static xmedia_void ir_symbol_timer_proc(struct timer_list *data)
{
    ir_priv *ir = &g_ir_local;
    key_attr *key = NULL;
    ir_protocol *ip = NULL;
    static xmedia_ulong deadline;
    xmedia_ulong flag;
    xmedia_s32 ret;

    if (g_is_matched) {
        g_is_matched = 0;
        return;
    }

    if (ir_symbol_proc(ir) == 0) {
        goto out;
    }

    ir_debug("symbols cannot be parsed. abandon them till frame header appear or buffer empty!\n");

    /*
     * case symbol cannot be parsed, ignore symbols until
     * new frame start symbol appears or buffer empty.
     */
    key = ir_first_read_key(ir->symbol_buf);
    while (key && (!key->upper || !key->lower)) {
        if (!key->upper && !key->lower) {
            if (((ir->symbol_buf->reader > ir->symbol_buf->writer) &&
                (ir->symbol_buf->reader - ir->symbol_buf->writer < READER_WRITER_MINGAP)) ||
                ((ir->symbol_buf->reader < READER_MIN) && (ir->symbol_buf->writer > WRITER_MAX))) {
                ir_error("first break w = %d r = %d l=%lld,up=%lld\n",
                    ir->symbol_buf->writer, ir->symbol_buf->reader, key->lower, key->upper);
                break;
            }
        }
        ir_error("first w = %d r = %d l=%lld,up=%lld\n",
            ir->symbol_buf->writer, ir->symbol_buf->reader, key->lower, key->upper);
        ir_next_reader_clr_inc(ir->symbol_buf);
        key = ir_first_read_key(ir->symbol_buf);
    }

    while (key != NULL && key->upper && key->lower) {
        spin_lock_irqsave(&g_irlock, flag);
        ip = ir_prot_first();
        ret = ir_symbol_prot_macth(ir, ip, flag, &deadline);
        if (ret == 1) {
            goto out;
        } else if (ret == 0) {
            return;
        }

        spin_unlock_irqrestore(&g_irlock, flag);

        /*
         * clear the header symbol first!
         * think about there are symbols sequence like this:
         * header,data,but no burst.
         * we should destroy header first to avoid dead loop!
         */
        osal_memset(key, 0, sizeof(*key));

        ir->symbol_buf->reader++;
        if (ir->symbol_buf->reader == MAX_SYMBOL_NUM) {
            ir->symbol_buf->reader = 0;
        }

        /* for we increased 'reader' cursor, so get next '0' */
        key = ir_get_read_key_n(ir->symbol_buf, 0);
    }
    /*
     * all symbols are discarded, clear deadline,
     * no need to restart this timer.
     */
    deadline = 0;
out:
    return;
}

static xmedia_void ir_bh_symbol(xmedia_ulong data)
{
    ir_priv *ir = &g_ir_local;
    /*
     * if frame cannot be parsed this time,
     * we will try again after symbol_timer expires.
     */
    if (ir_symbol_proc(&g_ir_local)) {
        del_timer(&ir->symbol_timer);
        ir->symbol_timer.expires = jiffies + msecs_to_jiffies(SYMBOL_PARSE_TIMEOUT);
        add_timer(&ir->symbol_timer);
    }

    return;
}

static xmedia_s32 ir_isr_symbol_rcv(ir_priv *ir, xmedia_u32 stat)
{
    if (stat & IR_INTMS_SYMB_RCV) {
        writel(IR_INTC_SYMB_RCV, ir->base + IR_INT_CLR);
    } else {
        writel(IR_INTC_TIME_OUT, ir->base + IR_INT_CLR);
        g_time_out_flag = XMEDIA_TRUE;
        if ((g_last_key_state != XMEDIA_NULL) &&
            (g_last_key_state->lower || g_last_key_state->upper) &&
            (g_last_key_state->key_stat != KEY_STAT_UP) &&
            (ir->key_fetch == KEY_FETCH_PARSED)) {
            g_last_key_state->key_stat = KEY_STAT_UP;
            g_redundant_frame_flag = 0;
            if (ir->key_up_event) {
                ir_insert_key_tail(ir->key_buf, g_last_key_state);
                wake_up_interruptible(&ir->read_wait);
            }
            g_time_out_flag = XMEDIA_FALSE;
            g_last_key_state = XMEDIA_NULL;
            return 1;
        }
    }
    return 0;
}

static xmedia_s32 ir_isr_symbol(xmedia_s32 irq, xmedia_void *dev_id)
{
    xmedia_u32 stat;
    xmedia_u32 stat1;
    xmedia_u32 i;
    xmedia_u32 cnt;
    xmedia_u32 v;
    ir_priv *ir = &g_ir_local;
    key_attr key = {0};

    stat = readl(ir->base + IR_INT_STATUS);
    ir_debug("irq stat:0x%x\n", stat);
    stat1 = (stat & IR_KEY_STAT_MASK);
    if (stat1) {
        ir_debug("unkown interrupt 0x%x\n", stat1);

        if (stat1 & IR_INTMS_RCV) {
            v = readl(ir->base + IR_DATAL);
            writel(IR_INTC_RCV, ir->base + IR_INT_CLR);
        }

        if (stat1 & IR_INTMS_FRAMERR) {
            writel(IR_INTC_FRAMERR, ir->base + IR_INT_CLR);
        }

        if (stat1 & IR_INTMS_OVERFLOW) {
            writel(IR_INTC_OVERFLOW, ir->base + IR_INT_CLR);
        }

        if (stat1 & IR_INTMS_RELEASE) {
            writel(IR_INTC_RELEASE, ir->base + IR_INT_CLR);
        }
    }

    g_time_out_flag = XMEDIA_FALSE;
    stat &= IR_SYMBOL_STAT_MASK;
    if (stat & (IR_INTMS_OVERRUN)) {
        ir_clear_fifo(ir);
        stat &= ~(IR_INTMS_OVERRUN);
        writel(IR_INTC_OVERRUN, ir->base + IR_INT_CLR);

        if ((ir->chip_param.ir_max_bits >= 1) &&
            (ir->chip_param.ir_max_bits < 0x1f)) {
            ir->chip_param.ir_max_bits--;
            v  = readl(ir->base + IR_CFG);
            v &= 0xFFFFC0FF; /* 0xFFFFC0FF:get some bit value */
            v |= (ir->chip_param.ir_max_bits << 8); /* 8:val eighth bit */
            writel(v, ir->base + IR_CFG);
        }

        ir_debug("int overrun!\n");
    }

    if (stat & (IR_INTMS_SYMB_RCV | IR_INTMS_TIME_OUT)) {
        cnt = readl(ir->base + IR_DATAH);
        for (i = 0; i < cnt; i++) {
            v = readl(ir->base + IR_DATAL);
            /* 0xffff0000 16 10:get high 16bit *10 = upper timer val */
            key.upper = (xmedia_u64)((v & 0xffff0000) >> 16) * 10;
            /* 0xffff 10:get lower 16bit*10 = lower timer val */
            key.lower = (xmedia_u64)(v & 0xffff) * 10;
            if (ir->key_fetch == KEY_FETCH_RAW) {
                ir_insert_key_tail(ir->key_buf, &key);
            } else {
                ir_insert_key_tail(ir->symbol_buf, &key);
            }
        }

        if (ir_isr_symbol_rcv(ir, stat)) {
            ir_debug("ir_isr_symbol_rcv\n");
            return  OSAL_IRQ_HANDLED;;
        }

        stat &= ~(IR_INTMS_SYMB_RCV | IR_INTMS_TIME_OUT);
        if (ir->key_fetch == KEY_FETCH_PARSED) {
            tasklet_schedule(&ir->ir_bh);
        } else {
            wake_up_interruptible(&ir->read_wait);
        }
    }

    if (stat) {
        ir_error("unkown interrupt 0x%x\n", stat);
    }
    ir_debug("OSAL_IRQ_HANDLED\n");

    return OSAL_IRQ_HANDLED;
}

static xmedia_void ir_init_prot(xmedia_void)
{
    polsat_init();
#ifdef NEC_SUPPORT
    nec_init();
#endif

#ifdef RC6_SUPPORT
    rc6_init();
#endif

#ifdef RC5_SUPPORT
    rc5_init();
#endif

#ifdef RSTEP_SUPPORT
    rstep_init();
#endif

#ifdef SONY_SUPPORT
    sony_init();
#endif

#ifdef TC9012_SUPPORT
    tc9012_init();
#endif

#ifdef CREDIT_SUPPORT
    credit_init();
#endif

#ifdef XMP_SUPPORT
    xmp_init();
#endif
}

static xmedia_void ir_deinit_prot(xmedia_void)
{
    polsat_exit();
#ifdef NEC_SUPPORT
    nec_exit();
#endif

#ifdef RC6_SUPPORT
    rc6_exit();
#endif

#ifdef RC5_SUPPORT
    rc5_exit();
#endif

#ifdef RSTEP_SUPPORT
    rstep_exit();
#endif

#ifdef SONY_SUPPORT
    sony_exit();
#endif

#ifdef TC9012_SUPPORT
    tc9012_exit();
#endif

#ifdef CREDIT_SUPPORT
    credit_exit();
#endif

#ifdef XMP_SUPPORT
    xmp_exit();
#endif
}

xmedia_s32 ir_open(struct inode *inode, struct file *filp)
{
    xmedia_s32 ret;
    ir_priv *ir = &g_ir_local;

    if (atomic_inc_return(&ir->refcnt) == 1) {
        ir_set_clk(XMEDIA_TRUE);
        ir_init_prot();
        ret = ir_config(ir);
        if (ret) {
            return ret;
        }

        ir_clear_fifo(ir);
        writel((xmedia_u32) ~0, ir->base + IR_INT_CLR);
        writel(IR_INT_MASK_SYMBOL, ir->base + IR_INT_MASK);
        init_waitqueue_head(&ir->read_wait);
        ir_start(ir);
    }
    return 0;
}

static xmedia_s32 ir_close(struct inode *inode, struct file *filp)
{
    ir_priv *ir = &g_ir_local;

    if (down_interruptible(&ir->sem)) {
        ir_info("fail to hold read semaphore!\n");
    }

    if (atomic_dec_and_test(&ir->refcnt)) {
        ir_clear_fifo(ir);
        writel((xmedia_u32) ~0, ir->base + IR_INT_CLR);
        writel((xmedia_u32) ~0, ir->base + IR_INT_MASK);
        ir_disable(ir);

        osal_memset(ir->key_buf, 0, sizeof(ir_buffer));
        if (ir->chip_param.work_mode == IR_MODE_SYMBOL) {
            osal_memset(ir->symbol_buf, 0, sizeof(ir_buffer));
        }
        ir_deinit_prot();
        ir_set_clk(XMEDIA_FALSE);
    }

    up(&ir->sem);
    return 0;
}

static xmedia_void ir_reset(ir_priv *ir)
{
    ir_enable(ir);

    writel(0, ir->base + IR_INT_MASK);
    osal_memset(ir->key_buf, 0, sizeof(ir_buffer));

    if (ir->chip_param.work_mode == IR_MODE_SYMBOL) {
        osal_memset(ir->symbol_buf, 0, sizeof(ir_buffer));
    }

    ir_clear_fifo(ir);
    ir_disable(ir);
}

static xmedia_void ir_setwork(xmedia_ulong arg, ir_priv *ir)
{
    xmedia_s32 ret;
    /*
     * config ir_cfg register and set enable,
     * enable interrupt.
     */
    if (!arg) {
        ir_reset(ir);
        ir_deinit_prot();
        ir_set_clk(XMEDIA_FALSE);
        return;
    }

    ir_set_clk(XMEDIA_TRUE);
    ir_init_prot();
    ret = ir_config(ir);
    if (ret) {
        return;
    }

    ir_clear_fifo(ir);
    if (ir->chip_param.work_mode == IR_MODE_SYMBOL) {
        writel(IR_INT_MASK_SYMBOL, ir->base + IR_INT_MASK);
    }

    ir_start(ir);
    return;

}

static xmedia_s32 ir_set_protocol_enable(xmedia_ulong arg)
{
    ir_protocol *ip = NULL;
    xmedia_char name[PROTOCOL_NAME_SZ] = {0};
    xmedia_void *tmp = NULL;

    tmp = (xmedia_void *)(uintptr_t)arg;
    if (tmp == NULL) {
        ir_info("invalid parameter\n");
        return -EINVAL;
    }

    if (copy_from_user((xmedia_void *)name, tmp, PROTOCOL_NAME_SZ - 1)) {
        return -EFAULT;
    }
    name[PROTOCOL_NAME_SZ - 1] = '\0';

    ip = ir_prot_first();
    while (ip != NULL && ip->ir_code_name && ip->idx != IR_PROT_MAX) {
        if (!strncmp(ip->ir_code_name, name, strlen(ip->ir_code_name))) {
            ip->disabled = 0;
            return 0;
        }

        ir_info("\n ip->ir_code_name = %s, name = %s  \n", ip->ir_code_name, name);
        ip = ir_prot_next(ip);
    }

    return -EINVAL;
}

static xmedia_s32 ir_set_protocol_disable(xmedia_ulong arg)
{
    ir_protocol *ip = NULL;
    xmedia_char name[PROTOCOL_NAME_SZ] = {0};
    xmedia_void *tmp = NULL;

    tmp = (xmedia_void *)(uintptr_t)arg;
    if (tmp == NULL) {
        ir_info("invalid parameter\n");
        return -EINVAL;
    }

    if (copy_from_user((xmedia_void *)name, tmp, PROTOCOL_NAME_SZ - 1)) {
        return -EFAULT;
    }
    name[PROTOCOL_NAME_SZ - 1] = '\0';

    ip = ir_prot_first();
    while (ip != NULL && ip->ir_code_name && ip->idx != IR_PROT_MAX) {
        if (!strncmp(ip->ir_code_name, name, strlen(ip->ir_code_name))) {
            ip->disabled = 1;
            return 0;
        }

        ip = ir_prot_next(ip);
    }

    return -EINVAL;
}

static xmedia_s32 ir_get_protocol_status(xmedia_ulong arg)
{
    ir_protocol *ip = NULL;
    xmedia_char name[PROTOCOL_NAME_SZ] = {0};
    xmedia_void *tmp = NULL;

    tmp = (xmedia_void *)(uintptr_t)arg;
    if (tmp == NULL) {
        ir_info("invalid parameter\n");
        return -EINVAL;
    }

    if (copy_from_user((xmedia_void *)name, tmp, PROTOCOL_NAME_SZ - 1)) {
        return -EFAULT;
    }
    name[PROTOCOL_NAME_SZ - 1] = '\0';

    ip = ir_prot_first();
    while (ip != NULL && ip->ir_code_name && ip->idx != IR_PROT_MAX) {
        if (!strncmp(ip->ir_code_name, name, strlen(ip->ir_code_name))) {
            if (copy_to_user(tmp, &ip->disabled, sizeof(xmedia_s32))) {
                return -EFAULT;
            }

            return 0;
        }

        ip = ir_prot_next(ip);
    }

    return -EINVAL;
}

static xmedia_slong ir_ioctl(struct file *filp, xmedia_u32 cmd, xmedia_ulong arg)
{
    xmedia_slong ret = 0;
    ir_priv *ir = &g_ir_local;

    switch (cmd) {
        case CMD_IR_ENABLE_KEYUP:
            ir->key_up_event = arg;
            break;

        case CMD_IR_ENABLE_REPKEY:
            ir->key_repeat_event = arg;
            if (!ir->key_repeat_event) {
                ir_info("You have disabled key hold event," \
                        " which will cause some crazy key press" \
                        " action not recevied.!\n" \
                        " For some protocol like nec full," \
                        " press twice the same key very quickly will be" \
                        " recoginzed as a hold event.\n");
            }

            break;

        case CMD_IR_SET_REPKEY_TIMEOUT:
            ir->key_repeat_interval = arg;
            break;

        case CMD_IR_SET_ENABLE:
            ir_setwork(arg, ir);
            break;

        case CMD_IR_RESET:

            /*
             * disable interrupt,
             * clear key & symbol buf and more what?
             */
            writel(0, ir->base + IR_INT_MASK);
            osal_memset(ir->key_buf, 0, sizeof(ir_buffer));
            if (ir->chip_param.work_mode == IR_MODE_SYMBOL) {
                osal_memset(ir->symbol_buf, 0, sizeof(ir_buffer));
            }

            ir_clear_fifo(ir);
            writel(IR_INT_MASK_SYMBOL, ir->base + IR_INT_MASK);
            break;

        case CMD_IR_SET_BLOCKTIME:
            /* set read time out */
            ir->key_read_timeout = arg;
            break;

        case CMD_IR_SET_FORMAT:
            /*
             * I think this command is not necessary under both mode.
             * so, abandon it.
             */
            break;

        case CMD_IR_SET_BUF:
            /*
             * Current buffer is large enough,
             * and in this driver, buffer size is fix.
             * abandon it.
             */
            break;

        case CMD_IR_SET_FETCH_METHOD:
            ir->key_fetch = (key_fetch_mode)arg;
            break;

        case CMD_IR_SET_PROT_ENABLE:
            ret = ir_set_protocol_enable(arg);
            break;

        case CMD_IR_SET_PROT_DISABLE:
            ret = ir_set_protocol_disable(arg);
            break;

        case CMD_IR_GET_PROT_ENABLED:
            ret = ir_get_protocol_status(arg);
            break;

        default:
            ret = -EINVAL;
            break;
    }

    return ret;
}

static xmedia_u32 ir_poll(struct file *filp, struct poll_table_struct *wait)
{
    ir_priv *ir = &g_ir_local;

    if (down_interruptible(&ir->sem)) {
        return -EAGAIN;
    }

    if (ir->key_buf->writer != ir->key_buf->reader) {
        up(&ir->sem);
        return POLLIN | POLLRDNORM;
    }

    poll_wait(filp, &ir->read_wait, wait);

    up(&ir->sem);
    return 0;
}

static ssize_t ir_read(struct file *filp, xmedia_char __user *buf,
                       size_t count, loff_t *f_pos)
{
    ir_priv *ir = &g_ir_local;
    xmedia_s32 ret = 0;
    key_attr *key = NULL;

    if (atomic_read(&ir->refcnt) == 0) {
        FATAL_IR("not open!\n");
        return -1;
    }

    if (down_interruptible(&ir->sem)) {
        return -EAGAIN;
    }

    ir->key_debug_trycount++;

    /*
     * NOTE: writer may run over reader,
     * in these case should increase buffer more large.
     * because ir module may not generate so many data
     * at the same time in normal case, so here simply check cursor..
     */
    while (ir->key_buf->writer == ir->key_buf->reader) {
        if (filp->f_flags & O_NONBLOCK) {
            ret = -EAGAIN;
            goto out;
        }

        if (ir->key_read_timeout == (xmedia_u32)~0) {
            ir->key_read_timeout = 200;
        }

        ret = wait_event_interruptible_timeout(ir->read_wait,
                                               ir->key_buf->writer != ir->key_buf->reader,
                                               msecs_to_jiffies(ir->key_read_timeout));
        if (ret < 0) {
            ret = -EAGAIN;
            goto out;
        } else if (ret == 0) {
            ret = -ETIME;
            goto out;
        } else {
            break;
        }
    }

    ret = 0;
    while (ir->key_buf->writer != ir->key_buf->reader && ret < count) {
        key = ir_reader_inc(ir->key_buf);
        if (copy_to_user(buf + ret, key, sizeof(*key))) {
            ret = -EFAULT;
            goto out;
        }
        ir->key_debug_succeed_count++;
        osal_memset(key, 0, sizeof(*key));
        ret += sizeof(*key);
    }

out:
    up(&ir->sem);
    return ret;
}

static ssize_t ir_write(struct file *f, const xmedia_char __user *b, size_t c, loff_t *o)
{
    return 0;
}

static struct file_operations g_ir_fops = {
    .owner           =     THIS_MODULE,
    .open            =     ir_open,
    .write           =     ir_write,
    .unlocked_ioctl  =     ir_ioctl,
#ifdef CONFIG_COMPAT
    .compat_ioctl    =     ir_ioctl,
#endif
    .poll            =     ir_poll,
    .read            =     ir_read,
    .release         =     ir_close
};
static xmedia_void ir_init_callbacks(ir_priv *ir)
{
    ir->callbacks.isr_handle  = ir_isr_symbol;
    ir->callbacks.data_handle = ir_bh_symbol;
}

static xmedia_s32 ir_request_resource(ir_priv *ir)
{
    xmedia_s32 ret = -ENOMEM;
    ir_set_pinmux();
    if (ir->chip_param.work_mode == IR_MODE_SYMBOL) {
        ir->symbol_buf = kmalloc(sizeof(ir_buffer), GFP_KERNEL);
        if (!ir->symbol_buf) {
            goto symbol_buf;
        }

        osal_memset(ir->symbol_buf, 0, sizeof(ir_buffer));

        tasklet_init(&ir->ir_bh, ir->callbacks.data_handle, (xmedia_ulong)(uintptr_t)ir);
    }

    ir->key_buf = kmalloc(sizeof(ir_buffer), GFP_KERNEL);
    if (!ir->key_buf) {
        goto key_buf;
    }

    osal_memset(ir->key_buf, 0, sizeof(ir_buffer));

    timer_setup(&ir->symbol_timer, ir_symbol_timer_proc, 0);
    sema_init(&ir->sem, 1);
    ret = -EFAULT;

    if (osal_request_irq(ir->irq, ir->callbacks.isr_handle, XMEDIA_NULL, "ir", (xmedia_void*)ir)) {
        ir_info("err: request irq failed");
        goto irq;
    }
    return 0;

irq:
    kfree(ir->key_buf);
key_buf:
    if (ir->chip_param.work_mode == IR_MODE_SYMBOL) {
        kfree(ir->symbol_buf);
    }
symbol_buf:
    return ret;
}

static xmedia_void ir_adjust_freq(xmedia_void)
{
    g_ir_frequence = DFT_FREQ;

    return;
}

static xmedia_void ir_free_resource(ir_priv *ir)
{
    del_timer_sync(&ir->symbol_timer);
    osal_free_irq(ir->irq, (xmedia_void *)ir);
    kfree(ir->symbol_buf);
    kfree(ir->key_buf);
}

static inline xmedia_void parameter_helper_symbol(xmedia_void)
{
    ir_info("available parameters under symbol mode are: \n" \
            "\t- freq: frequence control.\n" \
            "\t- symbol_width: max pluse + space width\n" \
            "\t- int_level: how many symbols to generate a interrupt.\n" \
            "\t- key_fetch: key fetch mode, set 1 to fetch raw symbol\n");
}

static xmedia_s32 ir_check_module_param(xmedia_void)
{
    if ((g_ir_keyhold_timeout >= 1000) || (g_ir_frequence > 0x7f)) { /* 1000:hold timer max,0x7f:frequence max */
        ir_info("key hold timeout >= 0x1000 or frequence > 0x7f!\n");
        return -EINVAL;
    }

    if (g_ir_keyhold_timeout < 150) { /* 150:key hold time min */
        ir_info("key hold time too small," \
                "may due to subsequence of 'DOWN,HOLD,,,UP,DOWN,UP'" \
                "while a key being press for a while\n");
    }

    /* now we don't support key mode */
    if (g_ir_work_mode == IR_MODE_SYMBOL) {
        if ((g_ir_symbol_width > 0xffff) ||
            (g_ir_symbol_format > 1) ||
            (g_ir_int_level > 0x1f) ||
            (g_ir_frequence > 0x7f) ||
            (g_ir_key_fetch_raw > 1)) {
            parameter_helper_symbol();
            return -EINVAL;
        }

        return 0;
    }

    return -EINVAL;
}

static struct miscdevice g_ir_misc = {
    .minor = MISC_DYNAMIC_MINOR,
    .name  = IR_DEVICE_NAME,
    .fops  = &g_ir_fops,
};

static xmedia_s32 ir_plat_driver_probe(struct platform_device *pdev)
{
    xmedia_s32 ret;
    ir_priv *ir = &g_ir_local;

    ir_set_clk(XMEDIA_FALSE);
    ir_adjust_freq();

    if (ir_check_module_param()) {
        ir_info("invalid module parameters!\n");
        return -EINVAL;
    }

    osal_memset(ir, 0, sizeof(ir_priv));

    if (g_ir_work_mode == IR_MODE_SYMBOL) {
        ir->chip_param.ir_max_symbol = g_ir_symbol_width;
        ir->chip_param.ir_max_bits = g_ir_int_level;
        ir->key_fetch = g_ir_key_fetch_raw;
        ir->chip_param.ir_format = g_ir_symbol_format;
        ir->chip_param.ir_freq = g_ir_frequence;
    }

    ir->chip_param.work_mode = IR_MODE_SYMBOL;

    ret = ir_protocol_init();
    if (ret) {
        goto prot;
    }

    ir_init_callbacks(ir);

    osal_strncpy(ir->dev_name, IR_DEVICE_NAME,
        strlen(IR_DEVICE_NAME) >= (IR_DEVICE_NAME_SZ - 1) ?
        IR_DEVICE_NAME_SZ : (strlen(IR_DEVICE_NAME) + 1));

    ir->irq  = platform_get_irq_byname(pdev, "ir");
    ir->base = osal_ioremap_nocache(IR_IO_BASE, IR_ADDR_SIZE);
    if (ir->base == XMEDIA_NULL) {
        ir_info("ir osal_ioremap_nocache err! \n");
        return -EINVAL;
    }

    ir->key_hold_timeout_time = g_ir_keyhold_timeout;
    ir->key_read_timeout = (xmedia_u32) ~0;
    ir->key_up_event = 1;
    ir->key_repeat_event = 1;
    ir->key_repeat_interval = 90; /* 90:set key repeat interval */
    ret = ir_request_resource(ir);
    if (ret) {
        goto res;
    }

    ret = misc_register(&g_ir_misc);
    if (ret) {
        goto reg_dev;
    }

    atomic_set(&ir->refcnt, 0);

#ifdef CONFIG_DEVFS_FS
    devfs_mk_cdev(MKDEV(ir->major, 0),
                  S_IFCHR | S_IRUGO | S_IWUSR, ir->dev_name);
#endif

    return 0;

reg_dev:
    ir_free_resource(ir);
res:
prot:
    ir_error("Load xmedia_ir.ko fail(0x%x)!\n", ret);
    return ret;
}

static xmedia_s32 ir_plat_driver_remove(struct platform_device *pdev)
{
    ir_priv *ir = &g_ir_local;

#ifdef CONFIG_DEVFS_FS
    devfs_remove(ir->dev_name);
#endif
    misc_deregister(&g_ir_misc);
    ir_free_resource(ir);
    iounmap(ir->base);
    ir_protocol_exit();
    return 0;
}

#ifdef XMEDIA_PROC_SUPPORT
static xmedia_s32 ir_proc_read(struct osal_proc_dir_entry *p)
{
    ir_priv *ir = &g_ir_local;
    ir_protocol *ip = NULL;
    xmedia_u8 i = 0;
    xmedia_ulong flag;

    if (p == XMEDIA_NULL) {
        ir_error("p is null pointer!\n");
        return XMEDIA_FAILURE;
    }

    osal_seq_printf(p, "---------Goke IR Info---------\n");
    osal_seq_printf(p,
                  "IR   Code               \t :%s\n"
                  "IR   WorkMode           \t :%s\n"
                  "IR   FetchMode          \t :%s\n"
                  "IR   KeyUpEnable        \t :%s\n"
                  "IR   UpEventDelay       \t :%d(ms)\n"
                  "IR   RepeatkeyEnable    \t :%s\n"
                  "IR   RepkeyDelayTime    \t :%d(ms)\n"
                  "IR   ReportKeyBlockTime \t :%d(ms)\n"
                  "IR   ModuleFrequence    \t :%d(MHz)\n",

                  "IR_S2",
                  (ir->chip_param.work_mode == 0) ? "Chip Report Keys" : "Chip Report Symbols",
                  (ir->key_fetch) ? "Drive Report Raw Symbols" : "Drive Report Parsed Symbols",
                  (ir->key_up_event) ? "Enable" : "Disable",
                  ir->key_hold_timeout_time,
                  (ir->key_repeat_event) ? "Enable" : "Disable",
                  ir->key_repeat_interval,
                  ir->key_read_timeout,
                  (ir->chip_param.ir_freq + 1));

    osal_seq_printf(p, "\nRegistered Protocols info:\n");

    spin_lock_irqsave(&g_irlock, flag);
    ip = ir_prot_first();
    while (ir_prot_valid(ip)) {
        osal_seq_printf(p, "no.%d:\tStatus:%12s, \tName: \t%s \n",
            i++, ip->disabled ? "Disabled" : "Enabled", ip->ir_code_name);
        ip = ir_prot_next(ip);
    }

    spin_unlock_irqrestore(&g_irlock, flag);

    osal_seq_printf(p, "\nKey getting info:\n");
    osal_seq_printf(p, "Get(Try/OK) \t :%d/%d\n",
        ir->key_debug_trycount, ir->key_debug_succeed_count);

    if (ir->key_buf) {
        osal_seq_printf(p, "\nKey buffer info:\n");
        osal_seq_printf(p, "\tBuffer size:  \t%d keys \n", MAX_SYMBOL_NUM);
        osal_seq_printf(p, "\tReader at:  \t%d\n", ir->key_buf->reader);
        osal_seq_printf(p, "\tWriter at:  \t%d\n", ir->key_buf->writer);
    }

    if ((ir->chip_param.work_mode == IR_MODE_SYMBOL) && ir->symbol_buf) {
        osal_seq_printf(p, "\nSymbol buffer info:\n");
        osal_seq_printf(p, "\tBuffer size: \t%d symbols\n", MAX_SYMBOL_NUM);
        osal_seq_printf(p, "\tReader at: \t%d\n", ir->symbol_buf->reader);
        osal_seq_printf(p, "\tWriter at: \t%d\n", ir->symbol_buf->writer);
    }

    return XMEDIA_SUCCESS;
}
#endif

static xmedia_s32 ir_plat_driver_suspend(struct platform_device *pdev,
                                     pm_message_t state)
{
    ir_priv *ir = &g_ir_local;

    ir_set_clk(XMEDIA_FALSE);
    ir_disable(ir);
    return 0;
}

static xmedia_s32 ir_plat_driver_resume(struct platform_device *pdev)
{
    ir_priv *ir = &g_ir_local;
    xmedia_s32 ret;

    ir_set_clk(XMEDIA_TRUE);
    ir_reset(ir);
    ir_set_pinmux();
    if (atomic_read(&ir->refcnt) > 0) {
        ret = ir_config(ir);
        if (ret) {
            ir_error("Fail to set ir configuration. ret = 0x%x \n", ret);
        }

        writel(IR_INT_MASK_SYMBOL, ir->base + IR_INT_MASK);
        ir_start(ir);
    }

    return 0;
}

static const struct of_device_id vendor_ir_match[] = {
    { .compatible = "lotus,ir" },
    {},
};
MODULE_DEVICE_TABLE(of, vendor_ir_match);

static struct platform_driver g_ir_platform_driver = {
    .probe   = ir_plat_driver_probe,
    .remove  = ir_plat_driver_remove,
    .suspend = ir_plat_driver_suspend,
    .resume  = ir_plat_driver_resume,
    .driver         = {
        .name   = IR_DEVICE_NAME,
        .of_match_table = vendor_ir_match,
    },
};

xmedia_s32 ir_drv_module_init(xmedia_void)
{
    xmedia_s32 ret;
#ifdef XMEDIA_PROC_SUPPORT
    /* create proc interface */
    osal_proc_entry_t *sub_proc;

    sub_proc = osal_create_proc_entry(MPP_MOD_IR, NULL);
    if (sub_proc == NULL) {
        return XMEDIA_FAILURE;
    }
    sub_proc->read = ir_proc_read;

#endif
    ret = osal_platform_driver_register(&g_ir_platform_driver);
    if (ret) {
        ir_info("register platform driver failed!");
        goto error_register_driver;
    }

    return ret;

error_register_driver:
    return -1;
}

xmedia_void ir_drv_module_exit(xmedia_void)
{
#ifdef XMEDIA_PROC_SUPPORT
    osal_remove_proc_entry(MPP_MOD_IR,NULL);
#endif
    platform_driver_unregister(&g_ir_platform_driver);
}

#ifdef MODULE

module_init(ir_drv_module_init);
module_exit(ir_drv_module_exit);
MODULE_LICENSE("GPL");

#else

int __init ir_driver_init(void)
{
    return ir_drv_module_init();
}

#endif



EXPORT_SYMBOL(get_ir_buf);
EXPORT_SYMBOL(ir_open);
