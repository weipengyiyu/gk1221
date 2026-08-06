// SPDX-License-Identifier: GPL-2.0

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/io.h>
#include <linux/seq_file.h>
#include <linux/proc_fs.h>
#include <linux/delay.h>
#include <linux/atomic.h>
#include <mach/platform.h>
#include <linux/pm.h>
#include <linux/of.h>
#include <linux/platform_device.h>

#define TSENOR_PERIOD 0x1
#define REG_SIZE (4 * 7)


/* Tsensor value otp_address*/
#define OTP_TSENSOR_VALUE_REG   0x1202023c
#define OTP_SENSOR_T0_MASK		GENMASK(11, 0)
#define OTP_SENSOR_T0_SHIFT		0
#define OTP_SENSOR_Y0_MASK		GENMASK(22, 12)
#define OTP_SENSOR_Y0_SHIFT		12


#define TESENSOR_TO    2100
#define TESENSOR_Y0    580

int y = 0;
int t = 0;
static atomic_t g_tsensor_init = ATOMIC_INIT(0);
static atomic_t g_tsensor_suspend = ATOMIC_INIT(0);

static void __iomem *g_tsensor_addr;

/* temperature T=(Y-Y0)*0.241+T0 */
int get_chip_temperature(void)
{
	unsigned int value = 0;
	int temp;
	int timeout = 500;

	while ((atomic_read(&g_tsensor_init) == 0) && timeout--) {
		msleep(2);
	}
	if (timeout == -1) {
		pr_err("tsensor is not init finish\n");
		return -100;
	}

	timeout = 500;
	while (timeout --) {
		value = readl(g_tsensor_addr + MISC_CTRL47_OFFSET);
		value = value & 0x3ff;
		if (value != 0) {
			temp = ((((int)value - y) * 987) + t * 4096/100) >> 12;
			return temp;
		} else {
			pr_debug("Waiting Tsensor ready\n");
			msleep(3);
		}
	}
	return -100;

}
EXPORT_SYMBOL(get_chip_temperature);

void get_tsensor_verf(void)
{
	static void __iomem *otp_addr;
	unsigned int data;

	otp_addr = ioremap(OTP_TSENSOR_VALUE_REG, 0x4);
	data = readl(otp_addr);
	y = (data & OTP_SENSOR_Y0_MASK) >> OTP_SENSOR_Y0_SHIFT;
	t = (data & OTP_SENSOR_T0_MASK) >> OTP_SENSOR_T0_SHIFT;
	pr_info("Y0:%d T0:%d\n", y, t);
	if ((t == 0) || (y == 0)) {
		t = TESENSOR_TO;
		y = TESENSOR_Y0;
	}
	iounmap(otp_addr);
}

static void reg_write32(unsigned long value, unsigned long mask, void __iomem *addr)
{
	unsigned long t;

	t = readl(addr);
	t &= ~mask;
	t |= value & mask;
	writel(t, addr);
}

static int proc_show(struct seq_file *m, void *v)
{
	seq_printf(m, "Temperature      : %d\n", get_chip_temperature());

	return 0;
}


static int lotus_tsensor_init(void)
{
	g_tsensor_addr = ioremap(REG_TSENSOR_BASE, REG_SIZE);
	if (g_tsensor_addr == NULL) {
		pr_err("ioremap failed\n");
		return -EINVAL;
	}

	proc_create_single("temperature", 0, NULL, proc_show);

	get_tsensor_verf();

	reg_write32(0x0, 0xffffffff, g_tsensor_addr);

	/* 2.048ms, en bypass */
	reg_write32(TSENOR_PERIOD << 20, 0xff << 20, g_tsensor_addr);

	/* set mode: oneshot circulation */
	reg_write32(0x1 << 30, 0x1 << 30, g_tsensor_addr);

	/* set vref_cal to 0xf,the max */
	reg_write32(0xf << 24, 0x1f << 24, g_tsensor_addr + MISC_CTRL46_OFFSET);

	/* en tsensor */
	reg_write32(0x1 << 31, 0x1 << 31, g_tsensor_addr);

	atomic_set(&g_tsensor_init, 1);

	return 0;
}


static void lotus_tsensor_exit(void)
{
	if ((atomic_read(&g_tsensor_init) == 0) || (g_tsensor_addr == NULL)) {
		return;
	}
	atomic_set(&g_tsensor_init, 0);

	iounmap(g_tsensor_addr);
	g_tsensor_addr = NULL;

	remove_proc_entry("temperature", NULL);
	return;
}

static int lotus_tsensor_probe(struct platform_device *pdev)
{
	return lotus_tsensor_init();
}
static int lotus_tsensor_remove(struct platform_device *pdev)
{
	lotus_tsensor_exit();

	return 0;
}

#ifdef CONFIG_PM_SLEEP
unsigned int tsensor_value0, tsensor_value1;
static int lotus_tsensor_suspend(struct device *dev)
{
	if ((atomic_read(&g_tsensor_init) == 0) || (g_tsensor_addr == NULL)) {
		return 0;
	}
	/* disable tsensor */
	reg_write32(0x0, 0x1 << 31, g_tsensor_addr);

	tsensor_value0 = readl(g_tsensor_addr);
	tsensor_value1 = readl(g_tsensor_addr + MISC_CTRL46_OFFSET);

	atomic_set(&g_tsensor_init, 0);
	atomic_set(&g_tsensor_suspend, 1);

	return 0;
}

static int lotus_tsensor_resume(struct device *dev)
{
	if ((atomic_read(&g_tsensor_suspend) == 0) || (g_tsensor_addr == NULL)) {
		return 0;
	}
	reg_write32(tsensor_value0, 0xffffffff, g_tsensor_addr);
	reg_write32(tsensor_value1, 0xffffffff, g_tsensor_addr + MISC_CTRL46_OFFSET);
	/* en tsensor */
	reg_write32(0x1 << 31, 0x1 << 31, g_tsensor_addr);

	atomic_set(&g_tsensor_init, 1);
	atomic_set(&g_tsensor_suspend, 0);

	return 0;

}
static const struct dev_pm_ops tsensor_pm_ops = {
	.suspend        = lotus_tsensor_suspend,
	.resume         = lotus_tsensor_resume,
};
#endif


static const struct of_device_id lotus_tsensor_match[] = {
	{ .compatible = "lotus,lotus-tsensor" },
	{},
};
MODULE_DEVICE_TABLE(of, lotus_tsensor_match);

static struct platform_driver lotus_tsensor_driver = {
	.driver = {
		.name	= "lotus-tsensor",
		.of_match_table = lotus_tsensor_match,
#ifdef CONFIG_PM_SLEEP
		.pm	= &tsensor_pm_ops,
#endif
	},
	.probe = lotus_tsensor_probe,
	.remove		= lotus_tsensor_remove,
};

module_platform_driver(lotus_tsensor_driver);

MODULE_AUTHOR("Lotus");
MODULE_DESCRIPTION("LOTUS IPC Tesnsor driver");
MODULE_LICENSE("GPL v2");

