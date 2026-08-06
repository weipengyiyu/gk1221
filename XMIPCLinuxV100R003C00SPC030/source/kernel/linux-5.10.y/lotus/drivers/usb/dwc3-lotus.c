// SPDX-License-Identifier: GPL-2.0
#include <linux/clk-provider.h>
#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/dma-mapping.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/of_irq.h>
#include <linux/of_platform.h>
#include <linux/phy/phy.h>
#include <linux/platform_device.h>
#include <linux/pm_runtime.h>
#include <linux/reset.h>
#include <linux/slab.h>
#include <linux/usb/ch9.h>
#include <mach/platform.h>

#include "dwc3-lotus.h"

#define GUSB2PHYCFG_OFFSET 0xc200
#define GCTL_OFFSET        0xc110
#define GUCTL_OFFSET       0xc12C
#define GFLADJ_OFFSET      0xc630

#define U2_FREECLK_EXISTS  (0x1 << 30)
#define SOFITPSYNC        (0x1 << 10)
#define REFCLKPER_MASK    0xffc00000
#define REFCLKPER_VAL	0x29
#define set_refclkper(a)  (((a) << 22) & REFCLKPER_MASK)

#define PLS1        (0x1 << 31)
#define DECR_MASK   0x7f000000
#define DECR_VAL	0xa
#define set_decr(a) (((a) << 24) & DECR_MASK)

#define LPM_SEL      (0x1 << 23)
#define FLADJ_MASK   0x003fff00
#define FLADJ_VAL	0x7f0
#define set_fladj(a) (((a) << 8) & FLADJ_MASK)

#define CRG_OFFSET	0x140

/* SYSBOOT1[2:2]: usb scene select */
#define SYSBOOT1		0x12020134
#define SYSBOOT1_SEL_USB_SCENE_MASK		(1 << 2)

static void control_free_clk_config(struct dwc3_host *host)
{
	unsigned int reg;

	if (host == NULL)
		return;

	reg = readl(host->ctrl_base + GUSB2PHYCFG_OFFSET);
	reg &= ~U2_FREECLK_EXISTS;
	writel(reg, host->ctrl_base + GUSB2PHYCFG_OFFSET);

	reg = readl(host->ctrl_base + GCTL_OFFSET);
	reg &= ~SOFITPSYNC;
	writel(reg, host->ctrl_base + GCTL_OFFSET);

	reg = readl(host->ctrl_base + GUCTL_OFFSET);
	reg &= ~REFCLKPER_MASK;
	reg |= set_refclkper(REFCLKPER_VAL);
	writel(reg, host->ctrl_base + GUCTL_OFFSET);

	reg = readl(host->ctrl_base + GFLADJ_OFFSET);
	reg &= ~PLS1;
	writel(reg, host->ctrl_base + GFLADJ_OFFSET);

	reg = readl(host->ctrl_base + GFLADJ_OFFSET);
	reg &= ~DECR_MASK;
	reg |= set_decr(DECR_VAL);
	writel(reg, host->ctrl_base + GFLADJ_OFFSET);

	reg = readl(host->ctrl_base + GFLADJ_OFFSET);
	reg |= LPM_SEL;
	writel(reg, host->ctrl_base + GFLADJ_OFFSET);

	reg = readl(host->ctrl_base + GFLADJ_OFFSET);
	reg &= ~FLADJ_MASK;
	reg |= set_fladj(FLADJ_VAL);
	writel(reg, host->ctrl_base + GFLADJ_OFFSET);
}

static int dwc3_lotus_iomap(struct device_node *np, struct dwc3_host *host)
{
	if ((np == NULL) || (host == NULL))
		return -EINVAL;

	host->ctrl_base = of_iomap(np, DEV_NODE_FLAG0);
	if (IS_ERR(host->ctrl_base)) {
		pr_err("%s: ctrl_base map fail\n", __func__);
		return -ENOMEM;
	}

	host->crg_base = of_iomap(np, DEV_NODE_FLAG1);
	if (IS_ERR(host->crg_base)) {
		iounmap(host->ctrl_base);
		pr_err("%s: crg_base map fail\n", __func__);
		return -ENOMEM;
	}

	host->misc_base = of_iomap(np, DEV_NODE_FLAG2);
	if (IS_ERR(host->misc_base)) {
		iounmap(host->ctrl_base);
		iounmap(host->crg_base);
		pr_err("%s: misc_base map fail\n", __func__);
		return -ENOMEM;
	}

	return 0;
}

/**
 * lotus_get_usbctrl_type - identify whether CTRL type is U3.
 *
 * @usb_ctrl_type: 0-U2, 1-U3.
 */
static int lotus_get_usbctrl_type(struct device *dev,
			struct dwc3_host *host)
{
	const char *usbctrl_type;
	int res;
	pr_debug("%s-%d: enter\n", __func__, __LINE__);
	if ((dev == NULL) || (host == NULL)) {
		pr_err("%s: param invalid\n", __func__);
		return -EINVAL;
	}

	res = device_property_read_string(dev, "compatible", &usbctrl_type);
	if (res < 0) {
		pr_err("%s: device_property_read_string fail, ret=%d\n", __func__, res);
		return -EINVAL;
	}

	res = match_string(usb_ctrl_names, ARRAY_SIZE(usb_ctrl_names), usbctrl_type);
	host->usb_ctrl_type = res;
	pr_debug("%s: match_string ret=%d\n", __func__, res);
	return 0;
}

/**
 * lotus_get_u3ctrl_mode - get U3 CTRL dr_mode.
 *
 * @return:
 * 1: host mode.
 * 0: device mode.
 * -1: error.
 */
static int lotus_get_u3ctrl_mode(struct device *dev,
			struct dwc3_host *host)
{
	const char *u3_drmode;
	struct device_node *np = dev->of_node;
	struct device_node *child_np;
	struct fwnode_handle *fwnode;
	int res;

	if ((dev == NULL) || (host == NULL)) {
		pr_err("%s: param invalid\n", __func__);
		return -EINVAL;
	}

	if (host->usb_ctrl_type != LOTUS_DWC_USB3)
		return 0;

	pr_debug("%s: begin find dwc3 node\n", __func__);
	child_np = of_find_node_by_name(np, "dwc3");
	if (!child_np) {
		pr_err("%s: can't find child np\n", __func__);
		return -EINVAL;
	}
	pr_debug("%s: find dwc3 node ok\n", __func__);
	if (IS_ENABLED(CONFIG_OF) && dev->of_node) {
		pr_debug("%s-%d: CONFIG_OF is enable\n", __func__, __LINE__);
		fwnode = &(child_np->fwnode);
		res = fwnode_property_read_string(fwnode, "dr_mode", &u3_drmode);
		if (res < 0) {
			pr_err("%s: fwnode_property_read_string fail, ret=%d\n", __func__, res);
			return -EINVAL;
		}
	} else {
		pr_debug("%s-%d: CONFIG_OF not enable\n", __func__, __LINE__);
		fwnode = dev->fwnode;
		res = fwnode_property_read_string(fwnode, "dr_mode", &u3_drmode);
		if (res < 0) {
			pr_err("%s: fwnode_property_read_string fail, ret=%d\n", __func__, res);
			return -EINVAL;
		}
	}

	if (!strcmp(u3_drmode, "host"))
		host->is_usb_host = 1;
	else if (!strcmp(u3_drmode, "peripheral"))
		host->is_usb_host = 0;
	else
		host->is_usb_host = -1;

	return host->is_usb_host < 0 ? -EINVAL : 0;
}

/**
 * get_usb_scene - get USB application scenarious.
 * We have two USB ctrls: U2 ctrl, U3 ctrl; two USB
 * PHY: U2 PHY, U3 PHY.
 *
 * For SCENE1: U3 CTRL and U2 CTRL work together,
 * U3 CTRL connect U3 PHY and U2 CTRL connect U2 PHY.
 *
 * For SCENE2: only U3 CTRL work, U3 CTRL connect
 * U3/U2 PHY.
 */
static void usb_scene_select(struct dwc3_host *host)
{
	void __iomem *sysboot_base;
	unsigned int reg;

	if (!host || !host->misc_base) {
		pr_err("%s: param invalid\n", __func__);
		return;
	}

	sysboot_base = ioremap(SYSBOOT1, 0x4);
	if (!sysboot_base) {
		pr_err("%s: sysboot_base ioremap fail\n", __func__);
		return;
	}

	reg = readl(sysboot_base);
	if (reg & SYSBOOT1_SEL_USB_SCENE_MASK) {
		host->usb_scene = LOTUS_USB_SCENE1;
		pr_info("%s: select U3 only + U2\n", __func__);
	} else {
		host->usb_scene = LOTUS_USB_SCENE2;
		pr_info("%s: select U3(compatible to U2)\n", __func__);
	}

	lotus_usb_scene_select(host);

	iounmap(sysboot_base);
}

/**
 * lotus_chip_u3_ability - whether current chip support u3.
 *
 * @return:
 * 1: support u3.
 * 0: only support u2.
 */
static int lotus_chip_u3_ability(void)
{
	u32 id = get_chipid();

	pr_info("%s: chid id 0x%x\n", __func__, id);

	if (id == CHIPID_RW605V11 || id == CHIPID_XM7605V11)
		return 0;

	/* if id == 0, consider chip support U3. */
	return 1;
}

static int dwc3_lotus_probe(struct platform_device *pdev)
{
	struct dwc3_host *host = NULL;
	struct device *dev = &pdev->dev;
	struct device_node *np = dev->of_node;
	int ret;

	pr_debug("%s: enter\n", __func__);

	host = devm_kzalloc(dev, sizeof(*host), GFP_KERNEL);
	if (host == NULL) {
		ret = -ENOMEM;
		goto exit;
	}

	ret = dwc3_lotus_iomap(np, host);
	if (ret) {
		ret = -ENOMEM;
		goto dwc3_free;
	}

	ret = lotus_get_usbctrl_type(dev, host);
	if (ret) {
		pr_err("%s: lotus_get_usbctrl_type fail, ret=%d\n", __func__, ret);
		goto dwc3_iounmap;
	}

	usb_scene_select(host);

	/* scene2: U2 don't work, not need init
	 * 7605v11 chip & scene1: U3 don't work, not need init
	 */
	if (host->usb_scene == LOTUS_USB_SCENE2) {
		if (host->usb_ctrl_type == LOTUS_DWC_USB2) {
			ret = 0;
			goto dwc3_iounmap;
		}
	} else if (host->usb_scene == LOTUS_USB_SCENE1) {
		if (host->usb_ctrl_type == LOTUS_DWC_USB3 &&
			!lotus_chip_u3_ability()) {
			ret = 0;
			goto dwc3_iounmap;
		}
	}

	platform_set_drvdata(pdev, host);
	host->dev = dev;

	ret = lotus_get_u3ctrl_mode(dev, host);
	if (ret) {
		pr_err("%s: lotus_get_u3ctrl_mode fail, ret=%d\n", __func__, ret);
		goto dwc3_iounmap;
	}

	if (host->usb_ctrl_type == LOTUS_DWC_USB3) {
		lotus_u3_ctrl_misc_config(host);
		lotus_u3_ctrl_clk_init(host->crg_base);
	} else if (host->usb_ctrl_type == LOTUS_DWC_USB2) {
		lotus_u2_ctrl_misc_config(host);
		lotus_u2_ctrl_clk_init(host->crg_base);
	} else
		pr_err("%s: ctrl_type err, clk init fail\n", __func__);

	control_free_clk_config(host);

	udelay(200);

	ret = of_platform_populate(np, NULL, NULL, dev);
	if (ret) {
		pr_err("%s: of_platform_populate fail, ret=%d\n", __func__, ret);
		goto dwc3_disable_clk;
	}

	if (host->usb_ctrl_type == LOTUS_DWC_USB3)
		pr_debug("%s-%d: U3 CRG=0x%x.\n", __func__, __LINE__, readl(host->crg_base + 0x13c));
	else if (host->usb_ctrl_type == LOTUS_DWC_USB2)
		pr_debug("%s-%d: U2 CRG=0x%x.\n", __func__, __LINE__, readl(host->crg_base + 0x140));

	pr_debug("%s: ok\n", __func__);

	return 0;

dwc3_disable_clk:
	pr_debug("%s-%d: dwc3_disable_clk\n", __func__, __LINE__);
	if (host->usb_ctrl_type == LOTUS_DWC_USB3)
		lotus_u3_ctrl_clk_exit(host->crg_base);
	else if (host->usb_ctrl_type == LOTUS_DWC_USB2)
		lotus_u2_ctrl_clk_exit(host->crg_base);

dwc3_iounmap:
	pr_debug("%s-%d: dwc3_iounmap\n", __func__, __LINE__);
	iounmap(host->ctrl_base);
	iounmap(host->crg_base);
	iounmap(host->misc_base);

dwc3_free:
	pr_debug("%s-%d: dwc3_free\n", __func__, __LINE__);
	devm_kfree(dev, host);
	host = NULL;

exit:
	return ret;
}

static int dwc3_lotus_remove(struct platform_device *pdev)
{
	struct dwc3_host *host = platform_get_drvdata(pdev);
	struct device *dev = &pdev->dev;
	int ret = 0;

	if (!host) {
		ret = -EINVAL;
		pr_err("%s: dwc3_host is NULL\n", __func__);
		goto exit;
	}

	/* scene2: U2 don't work, not need exit */
	if (host->usb_scene == LOTUS_USB_SCENE2) {
		if (host->usb_ctrl_type == LOTUS_DWC_USB2)
			goto exit;
	}

	if (host->usb_ctrl_type == LOTUS_DWC_USB3)
		lotus_u3_ctrl_clk_exit(host->crg_base);
	else if (host->usb_ctrl_type == LOTUS_DWC_USB2)
		lotus_u2_ctrl_clk_exit(host->crg_base);
	else
		pr_err("%s: ctrl_type err, clk exit fail\n", __func__);

	of_platform_depopulate(dev);

	iounmap(host->ctrl_base);
	iounmap(host->crg_base);
	iounmap(host->misc_base);

	devm_kfree(dev, host);
	host = NULL;

exit:
	return ret;
}

#ifdef CONFIG_PM_SLEEP
static int lotus_usb_ctrl_suspend(struct device *dev)
{
	struct dwc3_host *host = dev_get_drvdata(dev);

	pr_debug("%s: enter!\n", __func__);

	/*
	 * U3(compatible to U2) scene, don't suspend U2.
	 * U3 only + U2 scene, and chip is 7605v11, don't suspend U3.
	 */
	if (!host)
		return 0;

	if (host->usb_ctrl_type == LOTUS_DWC_USB3)
		lotus_u3_ctrl_clk_exit(host->crg_base);
	else if (host->usb_ctrl_type == LOTUS_DWC_USB2)
		lotus_u2_ctrl_clk_exit(host->crg_base);

	pr_debug("%s: ok!\n", __func__);
	return 0;
}

static int lotus_usb_ctrl_resume(struct device *dev)
{
	struct dwc3_host *host = dev_get_drvdata(dev);

	pr_debug("%s: enter!\n", __func__);

	/*
	 * U3(compatible to U2) scene, don't resume U2.
	 * U3 only + U2 scene, and chip is 7605v11, don't suspend U3.
	 */
	if (!host)
		return 0;

	if (host->usb_ctrl_type == LOTUS_DWC_USB3) {
		usb_scene_select(host);
		lotus_u3_ctrl_misc_config(host);
		lotus_u3_ctrl_clk_resume(host->crg_base);
	} else if (host->usb_ctrl_type == LOTUS_DWC_USB2) {
		lotus_u2_ctrl_misc_config(host);
		lotus_u2_ctrl_clk_resume(host->crg_base);
	}
	control_free_clk_config(host);

	pr_debug("%s: ok!\n", __func__);

	return 0;
}
#endif /* CONFIG_PM_SLEEP */

static SIMPLE_DEV_PM_OPS(lotus_dwc3_pm_ops, lotus_usb_ctrl_suspend,
			lotus_usb_ctrl_resume);

static const struct of_device_id lotus_dwc3_match[] = {
	{ .compatible = "lotus,dwcusb2" },
	{ .compatible = "lotus,dwcusb3" },
	{},
};
MODULE_DEVICE_TABLE(of, lotus_dwc3_match);

static struct platform_driver dwc3_lotus_driver = {
	.probe = dwc3_lotus_probe,
	.remove = dwc3_lotus_remove,
	.driver = {
		.name = "lotus-dwc3",
		.pm = &lotus_dwc3_pm_ops,
		.of_match_table = lotus_dwc3_match,
	},
};
module_platform_driver(dwc3_lotus_driver);

MODULE_LICENSE("GPL v2");
MODULE_DESCRIPTION("DesignWare USB3 of Lotus");
MODULE_AUTHOR("Lotus Technologies Co., Ltd..>");
