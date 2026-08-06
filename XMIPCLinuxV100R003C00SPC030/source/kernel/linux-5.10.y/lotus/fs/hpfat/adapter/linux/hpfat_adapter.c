// SPDX-License-Identifier: APACHE-2.0

#include <linux/module.h>
#include <linux/fsnotify.h>
#include <linux/mount.h>
#include <linux/rcupdate.h>
#ifdef CONFIG_TINY_LINUX
#include <linux/rcutiny.h>
#endif

void hpfat_notify_change(struct dentry *dentry, unsigned int ia_valid)
{
	fsnotify_change(dentry, ia_valid);
}
EXPORT_SYMBOL(hpfat_notify_change);

int hpfat_want_write_file(struct file *file)
{
	return mnt_want_write_file(file);
}
EXPORT_SYMBOL(hpfat_want_write_file);

void hpfat_rcu_sched(struct rcu_head *head, rcu_callback_t func)
{
	call_rcu(head, func);
}
EXPORT_SYMBOL(hpfat_rcu_sched);

void hpfat_rcu_barrier(void)
{
	rcu_barrier();
}
EXPORT_SYMBOL(hpfat_rcu_barrier);

unsigned long hpfat_get_seconds(void)
{
	return get_seconds();
}
EXPORT_SYMBOL(hpfat_get_seconds);
