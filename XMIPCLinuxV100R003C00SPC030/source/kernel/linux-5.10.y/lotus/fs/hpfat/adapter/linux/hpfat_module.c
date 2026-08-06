// SPDX-License-Identifier: APACHE-2.0

#include <linux/module.h>
#include <linux/fsnotify.h>
#include <linux/mount.h>

extern int hpfat_sb_setting(struct super_block *sb, void *data, int silent);

extern int inode_pool_init(void);

extern int inode_pool_deinit(void);


static struct dentry *vfs_fat_mount(struct file_system_type *fs_type,
				    int flags, const char *dev_name, void *data)
{
	return mount_bdev(fs_type, flags, dev_name, data, hpfat_sb_setting);
}

/*hpfat means hot plug fat file system*/
static struct file_system_type hpfat_type = {
	.owner	    = THIS_MODULE,
	.name	    = "hpfat",
	.mount	    = vfs_fat_mount,
	.kill_sb	    = kill_block_super,
	.fs_flags	    = FS_REQUIRES_DEV,
};
MODULE_ALIAS_FS("hpfat");


static int __init init_hpfat_fs(void)
{
	inode_pool_init();
	return register_filesystem(&hpfat_type);
}

static void __exit exit_hpfat_fs(void)
{
	inode_pool_deinit();
	unregister_filesystem(&hpfat_type);
}

MODULE_LICENSE("Proprietary");
module_init(init_hpfat_fs)
module_exit(exit_hpfat_fs)

