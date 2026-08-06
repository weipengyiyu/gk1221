// SPDX-License-Identifier: GPL-2.0
#include <linux/clk-provider.h>
#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/module.h>
#include <linux/of_address.h>
#include <linux/phy/phy.h>
#include <linux/platform_device.h>
#include <linux/reset.h>
#include <linux/usb/ch9.h>
#include <linux/printk.h>

#include "phy-lotus-usb.h"

static int lotus_usb_iomap(struct device_node *np,
		  struct lotus_usb_priv *priv)
{
	if ((np == NULL) || (priv == NULL))
		return -EINVAL;

	priv->crg_base = of_iomap(np, 0);
	if (IS_ERR(priv->crg_base)) {
		return -ENOMEM;
	}

	priv->misc_base = of_iomap(np, 1);
	if (IS_ERR(priv->misc_base)) {
		iounmap(priv->crg_base);
		return -ENOMEM;
	}

	return 0;
}

static const struct phy_ops lotus_usb2_phy_ops = {
	.owner = THIS_MODULE,
};

static const struct phy_ops lotus_usb3_phy_ops = {
	.owner = THIS_MODULE,
};

/**
 * lotus_get_phy_name - identify whether PHY type is U3.
 *
 * @is_usb3_phy: 0-U2, 1-U3.
 */
static int lotus_get_phy_name(struct device *dev,
			struct lotus_usb_priv *priv)
{
	const char *type;
	int res;

	pr_debug("%s-%d: enter\n", __func__, __LINE__);
	if ((dev == NULL) || (priv == NULL)) {
		pr_err("%s: param invalid\n", __func__);
		return -EINVAL;
	}

	res = device_property_read_string(dev, "compatible", &type);
	if (res < 0) {
		pr_err("%s: device_property_read_string fail, ret=%d\n", __func__, res);
		return -EINVAL;
	}

	res = match_string(usb_phy_names, ARRAY_SIZE(usb_phy_names), type);
	priv->is_usb3_phy = res;
	pr_debug("%s: match_string ret=%d\n", __func__, res);
	return 0;
}

static int lotus_usb_phy_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct phy *phy = NULL;
	struct lotus_usb_priv *priv = NULL;
	struct device_node *np = pdev->dev.of_node;
	struct phy_provider *phy_provider = NULL;
	unsigned int ret;

	pr_debug("%s: enter\n", __func__);

	priv = devm_kzalloc(dev, sizeof(*priv), GFP_KERNEL);
	if (priv == NULL)
		return -ENOMEM;

	ret = lotus_get_phy_name(dev, priv);
	if (ret) {
		pr_err("%s: get phy name err\n", __func__);
		return ret;
	}

	if (priv->is_usb3_phy)
		phy = devm_phy_create(dev, dev->of_node, &lotus_usb3_phy_ops);
	else
		phy = devm_phy_create(dev, dev->of_node, &lotus_usb2_phy_ops);
	if (IS_ERR(phy))
		return PTR_ERR(phy);

	ret = lotus_usb_iomap(np, priv);
	if (ret) {
		devm_kfree(dev, priv);
		priv = NULL;

		return -ENOMEM;
	}

	platform_set_drvdata(pdev, priv);
	priv->dev = dev;

	phy_set_drvdata(phy, priv);

	if (priv->is_usb3_phy) {
		ret = lotus_u3_phy_clk_init(priv->crg_base);
		lotus_chip_u3_phy_config(priv);
	} else {
		lotus_chip_u2_phy_para_get(dev, priv);
		lotus_chip_u2_phy_config(priv);
		ret = lotus_u2_phy_clk_init(priv);
	}
	if (ret) {
		ret = -EINVAL;
		goto xvp_unmap;
	}

	phy_provider = devm_of_phy_provider_register(dev, of_phy_simple_xlate);
	if (IS_ERR(phy_provider)) {
		ret = PTR_ERR(phy_provider);
		goto xvp_unmap;
	}
	pr_debug("%s: ok\n", __func__);
	return 0;

xvp_unmap:
	iounmap(priv->crg_base);
	iounmap(priv->misc_base);

	devm_kfree(dev, priv);
	priv = NULL;

	return ret;
}

static int lotus_usb_phy_remove(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct lotus_usb_priv *priv = platform_get_drvdata(pdev);

	if (priv->is_usb3_phy)
		lotus_u3_phy_clk_exit(priv->crg_base);
	else
		lotus_u2_phy_clk_exit(priv);

	iounmap(priv->crg_base);
	iounmap(priv->misc_base);

	devm_kfree(dev, priv);
	priv = NULL;

	return 0;
}

#ifdef CONFIG_PM_SLEEP
static int lotus_usb_phy_suspend(struct device *dev)
{
	struct lotus_usb_priv *priv = dev_get_drvdata(dev);
	int ret = 0;

	if (priv->is_usb3_phy)
		ret = lotus_u3_phy_clk_exit(priv->crg_base);
	else
		ret = lotus_u2_phy_clk_exit(priv);
	if (ret) {
		pr_err("%s: usb phy clk exit fail!\n", __func__);
		return ret;
	}

	return 0;
}

static int lotus_usb_phy_resume(struct device *dev)
{
	struct lotus_usb_priv *priv = dev_get_drvdata(dev);
	int ret = 0;

	if (priv->is_usb3_phy) {
		ret = lotus_u3_phy_clk_init(priv->crg_base);
		lotus_chip_u3_phy_config(priv);
	} else {
		lotus_chip_u2_phy_config(priv);
		ret = lotus_u2_phy_clk_init(priv);
	}

	if (ret) {
		pr_err("%s: usb phy clk init fail!\n", __func__);
		return -1;
	}

	return 0;
}
#endif /* CONFIG_PM_SLEEP */

static SIMPLE_DEV_PM_OPS(lotus_usb_phy_pm_ops, lotus_usb_phy_suspend,
			lotus_usb_phy_resume);

static const struct of_device_id lotus_usb_phy_of_match[] = {
	{ .compatible = "lotus,usb2-phy" },
	{ .compatible = "lotus,usb3-phy" },
	{},
};

static struct platform_driver lotus_usb_phy_driver = {
	.probe = lotus_usb_phy_probe,
	.remove = lotus_usb_phy_remove,
	.driver = {
		.name = "lotus-usb-phy",
		.pm = &lotus_usb_phy_pm_ops,
		.of_match_table = lotus_usb_phy_of_match,
	}
};
module_platform_driver(lotus_usb_phy_driver);
MODULE_DESCRIPTION("LOTUS USB PHY driver");
MODULE_ALIAS("platform:usb-phy");
MODULE_LICENSE("GPL v2");
