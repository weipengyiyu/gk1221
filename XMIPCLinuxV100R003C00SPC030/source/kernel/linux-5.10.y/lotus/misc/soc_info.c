
// SPDX-License-Identifier: GPL-2.0

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/io.h>
#include <linux/seq_file.h>
#include <linux/proc_fs.h>
#include <linux/delay.h>
#include <mach/platform.h>
#include <linux/lotus/soc_chip.h>
#include <linux/memblock.h> // 核心头文件

#define _SOC_INFO_PROC_NAME "soc_info"
#define SYSTEM_SIZE_ADDR   0x120200c4

static int mem_info_get(void)
{
	struct memblock_region *reg;
	phys_addr_t start, end;
	static void __iomem *addr;
	int i = 0;

	addr = ioremap(SYSTEM_SIZE_ADDR, 0x4);

	// 遍历所有 memblock.memory 中的区域
	for_each_mem_region(reg) {
		i++;
		start = reg->base;
		end = reg->base + reg->size - 1;
		if (i == 1) {
			pr_info("Region %d: %pa - %pa, Size: %lu MB\n",
				i, &start, &end, (unsigned long)(reg->size) / (1024*1024));
			writel(reg->size, addr);
			break;
		}
	}
	iounmap(addr);
	return 0;
}

static int proc_show(struct seq_file *m, void *v)
{
	seq_printf(m, "ChipID      : 0x%8X\n", get_chipid());

	return 0;
}

static int __init lotus_soc_info_init(void)
{
	pr_info("ChipID: 0x%8X\n", get_chipid());

	if (!proc_create_single(_SOC_INFO_PROC_NAME, 0, NULL, proc_show)) {
		pr_err("Fail to create proc "_SOC_INFO_PROC_NAME"!\n");
		return -ENOMEM;
	}

	mem_info_get();

	return 0;
}

early_initcall(lotus_soc_info_init);

MODULE_LICENSE("GPL v2");
MODULE_AUTHOR("Lotus");
