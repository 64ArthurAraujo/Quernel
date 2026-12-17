#include <quernel/printk.h>
#include <drivers/rtc.h>
#include <stdint.h>
#include <memory.h>
#include <errno.h>

#include "qprocfs.h"

/**
 * Mounts the filesystem and allocates it in memory and writes the pointer to the fs into the out_buf.
 */
int mount_qprocfs(uint8_t *out_buf)
{
    uint8_t *buf = kmalloc(QPROCFS_FSSIZE);
    if (!buf)
        return -ENOMEM;

    qprocfs_super_block *sb = (qprocfs_super_block *)buf;

    int ino_perblk = per_blk(qprocfs_inode);
    int dentry_perblk = per_blk(qprocfs_dir_entry);
    int dataent_perblk = per_blk(qprocfs_data_entry);

    sb->n_free_inodes = ino_perblk * QPROCFS_SECTION_SIZE;
    sb->n_free_dir_entries = dentry_perblk * QPROCFS_SECTION_SIZE;
    sb->n_free_data_entries = dataent_perblk * QPROCFS_SECTION_SIZE;
    sb->signature = QPROCFS_SIGNATURE;
    sb->version = QPROCFS_VERSION;
    sb->inodes_block_start = 2;
    sb->dir_entries_block_start = section_after(sb->inodes_block_start);
    sb->data_entries_block_start = section_after(sb->dir_entries_block_start);
    sb->mount_time = sb->write_time = unix_time_now();
    sb->root_ino = QPROCFS_ROOT_INO;

    memcpy(out_buf, buf, QPROCFS_FSSIZE);
    kfree(buf);
    
    return 0;
}