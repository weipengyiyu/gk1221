// SPDX-License-Identifier: GPL-2.0
#include <linux/usb/ch9.h>
#include <linux/io.h>
#include <linux/of.h>
#include <linux/delay.h>
#include <linux/printk.h>

#include "phy-lotus-usb.h"
#include "../dwc3-lotus.h"

/* CRG cleard noly one time. We use crg_cleard to aviod
 * phy and ctrl clear crg together.
 *
 * crg_cleard: whether crg is cleard by phy or ctrl.
 */
static volatile int crg_cleard;
static volatile int u3_crg_cleard;

struct chip_param {
	unsigned int reg_offset;
	unsigned int val;
};

struct chip_param_index {
	const struct chip_param *index;
	unsigned int size;
};

/* According to IC, config step as follows:
 * STEP-1: config MISC(phy/ctrl)
 * STEP-2: config CRG(phy/ctrl), enable clk and reset
 *
 * Attention:
 * 1.crg_base = 0x12010000
 * 2.misc_base = 0x12028000
 */

/* scene-1: U3 + U2
 * config: U3 CTRL/U2 CTRL/U3 PHY/U2 PHY
 *
 * scene-2: U3 compact to U2
 * config: U3 CTRL/U3 PHY/U2 PHY
 */

static const struct chip_param u3_ctrl_misc1[] = {
	/* Pull up U3 and U2 vbus valid for both host and device */
	{0x1110, 0xc1107a0f},	/* MISC: U3 CTRL control */
};

static const struct chip_param u3_ctrl_misc2[] = {
	/* Pull up U3 vbus valid for both host and device */
	{0x1110, 0x81107a0f},	/* MISC: U3 CTRL control */
};

#define USB_CRG_ARRAY_SIZE	3
#define USB_CRG_RESET_INDX	0
#define USB_CRG_CLK_INDX	1
#define USB_CRG_UNDO_RESET_INDX	2

static const struct chip_param u3_ctrl_crg[] = {
	/* enable U3 ctrl clk and do U3 VCC reset */
	{0x13c, 0x40},	/* U3 ctrl reset */
	{0x13c, 0x3f},	/* U3 ctrl clk */
	/* undo reset U3 ctrl and set U3 suspend clk
	 * to 24M.
	 */
	{0x13c, 0x640},	/* U3 ctrl reset & U3 suspend clk */
};

static const struct chip_param u3_phy_crg[] = {
	{0x13c, 0x100},	/* U3 phy reset */
	{0x13c, 0x80},	/* U3 phy clk */
	/* undo reset u3phy */
	{0x13c, 0x900},	/* U3 phy reset & test reset */
};

static const struct chip_param u3_phy_misc[] = {
	/* adjust pi_current_trim and close slew_assist_dis */
	{0x112c, 0x11},	/* pi_current_trim */
	{0x112c, 0x4211},
	{0x112c, 0x11},
	{0x112c, 0x2},	/* slew_assist_dis */
	{0x112c, 0x100202},
	{0x112c, 0x2},
};

static const struct chip_param u2_ctrl_misc[] = {
	{0x24, 0x400ff},	/* MISC: U2 CTRL control */
	/* Pull up U2 vbus valid for both host and device */
	{0x1110, 0x40000000},	/* MISC: U3 CTRL control */
};

static const struct chip_param u2_ctrl_crg[] = {
	/* enable U2 ctrl clk and do ctrl VCC reset */
	{0x140, 0x8},	/* U2 ctrl reset */
	{0x140, 0x1300},/* U2 ctrl clk */
	/* undo reset U2 ctrl */
	{0x140, 0x8},	/* U2 ctrl reset */
};

static const struct chip_param u2_out_phy_crg[] = {
	/* enable U2 outer phy clk and do phy reset */
	{0x140, 0x1},	/* U2 phy reset */
	{0x140, 0x4},	/* U2 phy clk */
	/* undo reset U2 phy */
	{0x140, 0x1},	/* U2 phy reset */
};

static const struct chip_param u2_out_phy_misc[] = {
	{0x2c, 0x11100},
};

static const struct chip_param u2_out_phy_eye[] = {
	{0x8988, 0x20},
};

static const struct chip_param usb_scene_config[] = {
	{0x28, 0x1},	/* usb scene2, U3 CTRL only */
	{0x28, 0x0},	/* usb scene1, U3 CTRL and U2 CTRL */
};

static inline bool is_usb_scene_one(struct dwc3_host *host)
{
	return (host->usb_scene == LOTUS_USB_SCENE1) ? false : true;
}

static inline void lotus_usb_clear_bits(void __iomem *addr, u32 mask)
{
	u32 reg;

	reg = readl(addr) & ~mask;
	writel(reg, addr);
}

static inline void lotus_usb_set_bits(void __iomem *addr, u32 mask)
{
	u32 reg;

	reg = readl(addr) | mask;
	writel(reg, addr);
}

static void lotus_u2_phy_eye_get(struct device *dev,
	struct lotus_usb_priv *priv)
{
	unsigned int ret;

	if (!dev || !priv)
		return;

	/* define outer phy eye diagram param exist */
	priv->u2_outer_phy_eye_flag = 1;
	/* acquire outer phy eye diagram param */
	ret = of_property_read_u32(dev->of_node, "u2_outer_phy_eye_val",
					   &(priv->u2_outer_phy_eye_val));
	if (ret)
		priv->u2_outer_phy_eye_val = 0x20;

	ret = of_property_read_u32(dev->of_node, "u2_outer_phy_eye_offset",
					   &(priv->u2_outer_phy_eye_offset));
	if (ret)
		priv->u2_outer_phy_eye_offset = 0x988;
}

/* U2 outer phy eye config */
static void lotus_u2_phy_eye_config(struct lotus_usb_priv *priv)
{
	if (!priv)
		return;

	/* outer phy eye diagram config */
	if (priv->u2_outer_phy_eye_flag)
		writel(priv->u2_outer_phy_eye_val, priv->misc_base +
			priv->u2_outer_phy_eye_offset);
}

/* U2 phy config in system control reg */
static void lotus_u2_phy_misc_config(struct lotus_usb_priv *priv)
{
	u32 reg, offset;
	const struct chip_param *config_val;
	int i;

	pr_debug("%s: enter\n", __func__);

	if (!priv)
		return;

	if (ARRAY_SIZE(u2_out_phy_misc) < 1) {
		pr_err("%s: U2 phy misc param invalid!\n", __func__);
		return;
	}

	config_val = &u2_out_phy_misc[0];
	if (!config_val) {
		pr_err("%s: misc param not exist!\n", __func__);
		return;
	}

	for (i = 0; i < ARRAY_SIZE(u2_out_phy_misc); i++, config_val++) {
		offset = config_val->reg_offset;
		reg = config_val->val;
		writel(reg, priv->misc_base + offset);
	}
	pr_debug("%s: MISC_CTRL(0x2c) expect:0x11100,real:0x%x!\n", __func__, readl(priv->misc_base + offset));
	pr_debug("%s: ok\n", __func__);
}

int lotus_u2_phy_clk_exit(struct lotus_usb_priv *priv)
{
	u32 mask, offset;
	const struct chip_param *config_val;

	if (!priv)
		return -1;

	if (ARRAY_SIZE(u2_out_phy_crg) < USB_CRG_ARRAY_SIZE) {
		pr_err("%s: U2 phy crg param invalid!\n", __func__);
		return -EINVAL;
	}

	/* disable U2 phy clk */
	config_val = &u2_out_phy_crg[USB_CRG_CLK_INDX];
	offset = config_val->reg_offset;
	mask = config_val->val;
	lotus_usb_clear_bits(priv->crg_base + offset, mask);
	pr_debug("%s: after clk_ex, U2 CRG(0x140)=0x%x!\n", __func__, readl(priv->crg_base + offset));
	return 0;
}

int lotus_u2_phy_clk_resume(struct lotus_usb_priv *priv)
{
	u32 mask, offset;
	const struct chip_param *config_val;

	pr_debug("%s: enter\n", __func__);

	if (!priv)
		return -EINVAL;

	if (ARRAY_SIZE(u2_out_phy_crg) < USB_CRG_ARRAY_SIZE) {
		pr_err("%s: U2 phy param invalid!\n", __func__);
		return -EINVAL;
	}

	/* enable U2 phy clk and undo reset */
	config_val = &u2_out_phy_crg[USB_CRG_CLK_INDX];
	offset = config_val->reg_offset;
	mask = config_val->val;
	pr_debug("%s: before clken, U2 CRG(0x140)=0x%x!\n", __func__, readl(priv->crg_base + offset));
	lotus_usb_set_bits(priv->crg_base + offset, mask);
	pr_debug("%s: after clken, U2 CRG(0x140)=0x%x!\n", __func__, readl(priv->crg_base + offset));

	config_val++;

	offset = config_val->reg_offset;
	mask = config_val->val;
	lotus_usb_clear_bits(priv->crg_base + offset, mask);
	pr_debug("%s: after undo reset, U2 CRG(0x140)=0x%x!\n", __func__, readl(priv->crg_base + offset));
	pr_debug("%s: ok\n", __func__);

	return 0;
}

/* enable phy clk and do reset, not including ctrl clk.
 * ctrl clk enable in function 'lotus_u2_ctrl_clk_init'.
 */
int lotus_u2_phy_clk_init(struct lotus_usb_priv *priv)
{
	u32 mask, offset;
	const struct chip_param *config_val;

	pr_debug("%s: enter\n", __func__);

	if (!priv)
		return -EINVAL;

	if (ARRAY_SIZE(u2_out_phy_crg) < USB_CRG_ARRAY_SIZE) {
		pr_err("%s: U2 phy param invalid!\n", __func__);
		return -EINVAL;
	}

	/* enable U2 phy clk and do reset */
	config_val = &u2_out_phy_crg[USB_CRG_RESET_INDX];
	offset = config_val->reg_offset;
	mask = config_val->val;
	/* if crg is not cleard, clear it */
	if (crg_cleard == 0) {
		pr_debug("%s: clear crg!\n", __func__);
		writel(0, priv->crg_base + offset);
		crg_cleard = 1;
	}
	pr_debug("%s: before reset, U2 CRG(0x140)=0x%x!\n", __func__, readl(priv->crg_base + offset));
	lotus_usb_set_bits(priv->crg_base + offset, mask);
	pr_debug("%s: after reset, U2 CRG(0x140)=0x%x!\n", __func__, readl(priv->crg_base + offset));

	config_val++;
	offset = config_val->reg_offset;
	mask = config_val->val;
	lotus_usb_set_bits(priv->crg_base + offset, mask);
	pr_debug("%s: after clken, U2 CRG(0x140)=0x%x!\n", __func__, readl(priv->crg_base + offset));
	udelay(200);

	config_val++;
	/* undo U2 phy utmi reset */
	offset = config_val->reg_offset;
	mask = config_val->val;
	lotus_usb_clear_bits(priv->crg_base + offset, mask);

	pr_debug("%s: undo reset, U2 CRG(0x140)=0x%x!\n", __func__, readl(priv->crg_base + offset));
	pr_debug("%s: ok\n", __func__);

	return 0;
}

/* U2 ctrl config in system control reg */
void lotus_u2_ctrl_misc_config(struct dwc3_host *host)
{
	u32 reg, offset;
	const struct chip_param *config_val;
	int i;

	pr_debug("%s: enter\n", __func__);

	if (!host || !host->misc_base) {
		pr_err("%s: param invalid\n", __func__);
		return;
	}

	if (ARRAY_SIZE(u2_ctrl_misc) < 2) {
		pr_err("%s: misc param invalid!\n", __func__);
		return;
	}

	config_val = &u2_ctrl_misc[0];
	for (i = 0; i < ARRAY_SIZE(u2_ctrl_misc); i++, config_val++) {
		offset = config_val->reg_offset;
		pr_debug("%s: brfore writel 0x%x-->0x%x\n", __func__, config_val->val, offset);
		reg = readl(host->misc_base + offset);
		reg |= config_val->val;
		writel(reg, host->misc_base + offset);
		pr_debug("%s: MISC_CTRL(0x%x)=0x%x!\n", __func__, offset,
			readl(host->misc_base + offset));
	}
	pr_debug("%s: ok\n", __func__);
}
EXPORT_SYMBOL(lotus_u2_ctrl_misc_config);

/*
 * lotus_u2_ctrl_clk_resume: recovery clk and undo reset.
 *
 * The difference between lotus_u2_ctrl_clk_resume and
 * lotus_u2_ctrl_clk_init is DO RESET.
 */
void lotus_u2_ctrl_clk_resume(void __iomem *crg_base)
{
	u32 mask, offset;
	const struct chip_param *config_val;

	pr_debug("%s: enter\n", __func__);
	if (!crg_base)
		return;

	if (ARRAY_SIZE(u2_ctrl_crg) < USB_CRG_ARRAY_SIZE) {
		pr_err("%s: U2 ctrl param invalid!\n", __func__);
		return;
	}

	config_val = &u2_ctrl_crg[USB_CRG_CLK_INDX];
	offset = config_val->reg_offset;
	mask = config_val->val;
	pr_debug("%s: U2 CRG(0x140)=0x%x!\n", __func__, readl(crg_base + offset));
	lotus_usb_set_bits(crg_base + offset, mask); /* clken */
	pr_debug("%s: after clken, U2 CRG(0x140)=0x%x!\n", __func__, readl(crg_base + offset));

	config_val++;
	offset = config_val->reg_offset;
	mask = config_val->val;
	lotus_usb_clear_bits(crg_base + offset, mask); /* undo reset */
	pr_debug("%s: after undo reset, U2 CRG(0x140)=0x%x!\n", __func__, readl(crg_base + offset));
}
EXPORT_SYMBOL(lotus_u2_ctrl_clk_resume);

/* enable U2 controller clk and do reset, phy clk enable
 * see lotus_u2_phy_clk_init.
 */
void lotus_u2_ctrl_clk_init(void __iomem *crg_base)
{
	u32 mask, offset;
	const struct chip_param *config_val;

	pr_debug("%s: enter\n", __func__);
	if (!crg_base)
		return;

	if (ARRAY_SIZE(u2_ctrl_crg) < USB_CRG_ARRAY_SIZE) {
		pr_err("%s: U2 ctrl param invalid!\n", __func__);
		return;
	}

	config_val = &u2_ctrl_crg[USB_CRG_RESET_INDX];
	offset = config_val->reg_offset;
	mask = config_val->val;

	/* if crg is not cleard, clear it */
	if (crg_cleard == 0) {
		pr_debug("%s: clear crg!\n", __func__);
		writel(0, crg_base + offset);
		crg_cleard = 1;
	}

	/* enable U2 controller clk and do reset */
	lotus_usb_set_bits(crg_base + offset, mask);
	pr_debug("%s: after reset, U2 CRG(0x140)=0x%x!\n", __func__, readl(crg_base + offset));

	config_val++;
	offset = config_val->reg_offset;
	mask = config_val->val;
	lotus_usb_set_bits(crg_base + offset, mask);
	pr_debug("%s: after clken, U2 CRG(0x140)=0x%x!\n", __func__, readl(crg_base + offset));

	udelay(200);

	/* undo U2 controller VCC reset */
	config_val++;
	offset = config_val->reg_offset;
	mask = config_val->val;
	lotus_usb_clear_bits(crg_base + offset, mask);
	pr_debug("%s: after undo reset, U2 CRG(0x140)=0x%x!\n", __func__, readl(crg_base + offset));
	pr_debug("%s: ok\n", __func__);
}
EXPORT_SYMBOL(lotus_u2_ctrl_clk_init);

void lotus_u2_ctrl_clk_exit(void __iomem *crg_base)
{
	u32 mask, offset;
	const struct chip_param *config_val;

	pr_debug("%s: enter\n", __func__);

	if (!crg_base)
		return;

	if (ARRAY_SIZE(u2_ctrl_crg) < USB_CRG_ARRAY_SIZE) {
		pr_err("%s: U2 ctrl param invalid!\n", __func__);
		return;
	}
	/* disable U2 controller clk */
	config_val = &u2_ctrl_crg[USB_CRG_CLK_INDX];
	offset = config_val->reg_offset;
	mask = config_val->val;
	lotus_usb_clear_bits(crg_base + offset, mask); /* clk disable */
	pr_debug("%s: after clk_ex, U2 CRG(0x140)=0x%x!\n", __func__, readl(crg_base + offset));
	pr_debug("%s: ok\n", __func__);
}
EXPORT_SYMBOL(lotus_u2_ctrl_clk_exit);

/* step-1: get U2 phy param */
void lotus_chip_u2_phy_para_get(struct device *dev,
	struct lotus_usb_priv *priv)
{
	if (!dev || !priv)
		return;

	lotus_u2_phy_eye_get(dev, priv);
}

/* step-2: config U2 phy */
void lotus_chip_u2_phy_config(struct lotus_usb_priv *priv)
{
	if (!priv)
		return;
	
	pr_debug("%s: enter\n", __func__);
	lotus_u2_phy_misc_config(priv);
	lotus_u2_phy_eye_config(priv);

	pr_debug("%s: ok\n", __func__);
}

/* U3 phy config in system control reg */
static void lotus_u3_phy_misc_config(struct lotus_usb_priv *priv)
{
	u32 reg, offset, delay = 1;
	const struct chip_param *config_val;
	int i;

	pr_debug("%s: enter\n", __func__);

	if (!priv || !priv->misc_base)
		return;

	if (ARRAY_SIZE(u3_phy_misc) < 6) {
		pr_err("%s: U3 phy misc param invalid!\n", __func__);
		return;
	}

	/* config U3 phy inner reg, insure U3 phy CRG already open. */
	config_val = &u3_phy_misc[0];
	for (i = 0; i < ARRAY_SIZE(u3_phy_misc); i++, config_val++) {
		offset = config_val->reg_offset;
		reg = config_val->val;
		pr_debug("%s: brfore writel 0x%x-->0x%x\n", __func__, reg, offset);
		writel(reg, priv->misc_base + offset);
		udelay(delay);	/* asic say delay 10ns, we delay 1us */
	}

	pr_debug("%s: MISC_CTRL(0x112c) expect:0x0,real:0x%x!\n", __func__, readl(priv->misc_base + offset));
	pr_debug("%s: ok\n", __func__);
}

int lotus_u3_phy_clk_resume(void __iomem *crg_base)
{
	u32 mask, offset;
	const struct chip_param *config_val;

	pr_debug("%s: enter\n", __func__);
	if (!crg_base)
		return -EINVAL;

	if (ARRAY_SIZE(u3_phy_crg) < USB_CRG_ARRAY_SIZE) {
		pr_err("%s: U3 phy crg param invalid!\n", __func__);
		return -EINVAL;
	}

	/* enable U3 phy clk and undo reset */
	config_val = &u3_phy_crg[USB_CRG_CLK_INDX];
	offset = config_val->reg_offset;
	mask = config_val->val;
	pr_debug("%s: U3 CRG(0x13c)=0x%x!\n", __func__, readl(crg_base + offset));
	lotus_usb_set_bits(crg_base + offset, mask); /* clken */
	pr_debug("%s: after clken, U3 CRG(0x13c)=0x%x!\n", __func__, readl(crg_base + offset));

	config_val++;
	offset = config_val->reg_offset;
	mask = config_val->val;
	lotus_usb_clear_bits(crg_base + offset, mask); /* undo reset */
	pr_debug("%s: after undo reset, U3 CRG(0x13c)=0x%x!\n", __func__, readl(crg_base + offset));
	pr_debug("%s: ok\n", __func__);

	return 0;
}

/* enable U3 phy clk and do reset, ctrl clk enable
 * see lotus_u3_ctrl_clk_init.
 */
int lotus_u3_phy_clk_init(void __iomem *crg_base)
{
	u32 mask, offset;
	const struct chip_param *config_val;

	pr_debug("%s: enter\n", __func__);
	if (!crg_base)
		return -EINVAL;

	if (ARRAY_SIZE(u3_phy_crg) < USB_CRG_ARRAY_SIZE) {
		pr_err("%s: U3 phy crg param invalid!\n", __func__);
		return -EINVAL;
	}

	/* enable U3 phy clk and do reset */
	config_val = &u3_phy_crg[USB_CRG_RESET_INDX];
	offset = config_val->reg_offset;
	mask = config_val->val;

	/* if U3 crg is not cleard, clear it */
	if (!u3_crg_cleard) {
		pr_debug("%s: clear U3 crg!\n", __func__);
		writel(0, crg_base + offset);
		u3_crg_cleard = 1;
	}
	pr_debug("%s: U3 CRG(0x13c)=0x%x!\n", __func__, readl(crg_base + offset));
	lotus_usb_set_bits(crg_base + offset, mask); /* do reset */
	pr_debug("%s: after reset, U3 CRG(0x13c)=0x%x!\n", __func__, readl(crg_base + offset));

	config_val++;
	offset = config_val->reg_offset;
	mask = config_val->val;
	lotus_usb_set_bits(crg_base + offset, mask); /* clken */
	pr_debug("%s: after clken, U3 CRG(0x13c)=0x%x!\n", __func__, readl(crg_base + offset));

	udelay(200);

	config_val++;
	offset = config_val->reg_offset;
	mask = config_val->val;
	/* undo U3 phy reset and U3 phy test_reset */
	lotus_usb_clear_bits(crg_base + offset, mask);
	pr_debug("%s: after undo reset, U3 CRG(0x13c)=0x%x!\n", __func__, readl(crg_base + offset));
	pr_debug("%s: ok\n", __func__);

	return 0;
}

/* disable U3 controller clk */
int lotus_u3_phy_clk_exit(void __iomem *crg_base)
{
	u32 mask, offset;
	const struct chip_param *config_val;

	if (!crg_base)
		return -EINVAL;

	if (ARRAY_SIZE(u3_phy_crg) < USB_CRG_ARRAY_SIZE) {
		pr_err("%s: U3 phy crg param invalid!\n", __func__);
		return -EINVAL;
	}

	config_val = &u3_phy_crg[USB_CRG_CLK_INDX];
	offset = config_val->reg_offset;
	mask = config_val->val;
	lotus_usb_clear_bits(crg_base + offset, mask);
	pr_debug("%s: after clk_ex, U3 CRG(0x13c)=0x%x!\n", __func__, readl(crg_base + 0x13c));

	return 0;
}

int lotus_u3_ctrl_clk_resume(void __iomem *crg_base)
{
	u32 mask, offset;
	const struct chip_param *config_val;

	pr_debug("%s: enter\n", __func__);
	if (!crg_base)
		return -EINVAL;

	if (ARRAY_SIZE(u3_ctrl_crg) < USB_CRG_ARRAY_SIZE) {
		pr_err("%s: U3 ctrl crg param invalid!\n", __func__);
		return -EINVAL;
	}

	/* enable U3 phy clk and undo reset */
	config_val = &u3_ctrl_crg[USB_CRG_CLK_INDX];
	offset = config_val->reg_offset;
	mask = config_val->val;
	pr_debug("%s: U3 CRG(0x13c)=0x%x!\n", __func__, readl(crg_base + offset));
	lotus_usb_set_bits(crg_base + offset, mask); /* clken */
	pr_debug("%s: after clken, U3 CRG(0x13c)=0x%x!\n", __func__, readl(crg_base + offset));

	config_val++;
	offset = config_val->reg_offset;
	mask = config_val->val;
	lotus_usb_clear_bits(crg_base + offset, mask); /* undo reset */
	pr_debug("%s: after undo reset, U3 CRG(0x13c)=0x%x!\n", __func__, readl(crg_base + offset));
	pr_debug("%s: ok\n", __func__);

	return 0;
}
EXPORT_SYMBOL(lotus_u3_ctrl_clk_resume);

/* enable U3 controller clk and do reset, phy clk enable
 * see lotus_u3_phy_clk_init.
 */
void lotus_u3_ctrl_clk_init(void __iomem *crg_base)
{
	u32 mask, offset;
	const struct chip_param *config_val;

	pr_debug("%s: enter\n", __func__);
	if (!crg_base)
		return;

	if (ARRAY_SIZE(u3_ctrl_crg) < USB_CRG_ARRAY_SIZE) {
		pr_err("%s: U3 ctrl crg param invalid!\n", __func__);
		return;
	}

	/* enable U3 controller clk and do reset */
	config_val = &u3_ctrl_crg[USB_CRG_RESET_INDX];
	offset = config_val->reg_offset;
	mask = config_val->val;

	/* if U3 crg is not cleard, clear it */
	if (!u3_crg_cleard) {
		pr_debug("%s: clear U3 crg!\n", __func__);
		writel(0, crg_base + offset);
		u3_crg_cleard = 1;
	}
	pr_debug("%s: U3 CTRL CRG(0x13c)=0x%x!\n", __func__, readl(crg_base + offset));
	lotus_usb_set_bits(crg_base + offset, mask);
	pr_debug("%s: after do reset, U3 CTRL CRG(0x13c)=0x%x!\n", __func__, readl(crg_base + offset));

	config_val++;
	offset = config_val->reg_offset;
	mask = config_val->val; /* clken */
	lotus_usb_set_bits(crg_base + offset, mask);
	pr_debug("%s: after clken, U3 CTRL CRG(0x13c)=0x%x!\n", __func__, readl(crg_base + offset));

	config_val++;
	/* undo U3 controller VCC reset and set suspend clk to 24M */
	offset = config_val->reg_offset;
	mask = config_val->val;
	lotus_usb_clear_bits(crg_base + offset, mask);
	pr_debug("%s: after undo reset, U3 CTRL CRG(0x13c)=0x%x!\n", __func__, readl(crg_base + offset));
	pr_debug("%s: ok\n", __func__);
}
EXPORT_SYMBOL(lotus_u3_ctrl_clk_init);

void lotus_u3_ctrl_clk_exit(void __iomem *crg_base)
{
	u32 mask, offset;
	const struct chip_param *config_val;

	pr_debug("%s: enter\n", __func__);

	if (!crg_base)
		return;

	if (ARRAY_SIZE(u3_ctrl_crg) < USB_CRG_ARRAY_SIZE) {
		pr_err("%s: U3 ctrl crg param invalid!\n", __func__);
		return;
	}
	/* disable U3 controller clk */
	config_val = &u3_ctrl_crg[USB_CRG_CLK_INDX];
	offset = config_val->reg_offset;
	mask = config_val->val;
	lotus_usb_clear_bits(crg_base + offset, mask);
	pr_debug("%s: after clk_ex, U3 CTRL CRG(0x13c)=0x%x!\n", __func__, readl(crg_base + offset));
	pr_debug("%s: ok\n", __func__);
}
EXPORT_SYMBOL(lotus_u3_ctrl_clk_exit);

/* U3 ctrl config in system control reg */
void lotus_u3_ctrl_misc_config(struct dwc3_host *host)
{
	u32 reg, offset;
	const struct chip_param *config_val;
	int i, size;

	pr_debug("%s: enter\n", __func__);
	if (!host || !host->misc_base) {
		pr_err("%s: host or misc_base invalid\n", __func__);
		return;
	}

	if (ARRAY_SIZE(u3_ctrl_misc1) < 1 || ARRAY_SIZE(u3_ctrl_misc2) < 1) {
		pr_err("%s: u3 ctrl misc param invalid!\n", __func__);
		return;
	}

	/* Both host and device mode need set usb3_vbus_host */
	if (host->usb_scene == LOTUS_USB_SCENE1) {
		/* SCENE1: enable u3 and u2 vbus valid */
		config_val = &u3_ctrl_misc1[0];
		size = ARRAY_SIZE(u3_ctrl_misc1);
		pr_debug("%s: MISC_CTRL(0x1110) expect: 0xc1107a0f!\n", __func__);
	} else {
		/* SCENE2: disable u2 vbus valid, enable u3 vbus valid */
		config_val = &u3_ctrl_misc2[0];
		size = ARRAY_SIZE(u3_ctrl_misc2);
		pr_debug("%s: MISC_CTRL(0x1110) expect: 0x81107a0f!\n", __func__);
	}

	for (i = 0; i < size; i++, config_val++) {
		offset = config_val->reg_offset;
		reg = config_val->val;
		pr_debug("%s: brfore writel 0x%x-->0x%x\n", __func__, reg, offset);
		writel(reg, host->misc_base + offset);
	}

	pr_debug("%s: MISC_CTRL(0x1110) real:0x%x!\n", __func__, readl(host->misc_base + offset));
	pr_debug("%s: ok\n", __func__);
}
EXPORT_SYMBOL(lotus_u3_ctrl_misc_config);

void lotus_chip_u3_phy_config(struct lotus_usb_priv *priv)
{
	lotus_u3_phy_misc_config(priv);
}

void lotus_usb_scene_select(struct dwc3_host *host)
{
	u32 reg, offset;
	const struct chip_param *config_val;

	if (!host || !host->misc_base) {
		pr_err("%s: param invalid\n", __func__);
		return;
	}

	if (ARRAY_SIZE(usb_scene_config) < 2) {
		pr_err("%s: usb_scene_config param invalid!\n", __func__);
		return;
	}

	pr_debug("%s: usb_scene=%d\n", __func__, host->usb_scene);
	config_val = &usb_scene_config[host->usb_scene];
	offset = config_val->reg_offset;
	reg = config_val->val;
	pr_debug("%s: brfore writel 0x%x-->0x%x\n", __func__, reg, offset);
	writel(reg, host->misc_base + offset);

	pr_debug("%s: MISC_CTRL(0x28)=0x%x!\n", __func__, readl(host->misc_base + offset));
}
EXPORT_SYMBOL(lotus_usb_scene_select);
