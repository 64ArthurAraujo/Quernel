#include <quernel/printk.h>
#include <quernel/config.h>
#include <drivers/rtc.h>
#include <drivers/ata.h>

#include "ext2.h"

int ext2_write_block(ext2_t *fs, uint32_t block, uint16_t *buf)
{
    uint32_t spb = fs->block_size / 512;
    for (uint32_t i = 0; i < spb; i++)
        if (write_partition(&fs->part, block * spb + i, (uint8_t *)buf + i * 512) != 0)
            return -1;
    return 0;
}

int ext2_read_block(ext2_t *fs, uint32_t block, void *buf)
{
    uint32_t spb = fs->block_size / 512;
    for (uint32_t i = 0; i < spb; i++)
        if (read_partition(&fs->part, block * spb + i, (uint8_t *)buf + i * 512) != 0)
            return -1;

    return 0;
}

/**
 * ext2_write_bgdt
 * @fs: the ext2 filesystem
 * @group: the group to save
 *
 * Writes the changes of group to the fs's group descriptor table.
 */
int ext2_write_bgdt(ext2_t *fs, uint32_t group)
{
    uint32_t bgdt_start_blk = (fs->block_size == 1024) ? 2 : 1;
    uint32_t desc_size = sizeof(ext2_group_desc);

    uint32_t target_blk = bgdt_start_blk + ((group * desc_size) / fs->block_size);
    uint32_t offset_in_blk = (group * desc_size) % fs->block_size;

    uint8_t *buf = kmalloc(fs->block_size);
    ext2_read_block(fs, target_blk, buf);

    memcpy(buf + offset_in_blk, (uint8_t *)&fs->bgd[group], desc_size);

    int r = ext2_write_block(fs, target_blk, (uint16_t *)buf);
    kfree(buf);
    return r;
}

/**
 * ext2_write_super_block
 * @fs: the ext2 filesystem
 *
 * Writes the changes of fs->sb to the disk.
 */
int ext2_write_super_block(ext2_t *fs)
{
    uint32_t sb_blk = (fs->block_size == 1024) ? 1 : 0;
    uint32_t offset_in_blk = (fs->block_size == 1024) ? 0 : 1024;

    uint8_t *buf = kmalloc(fs->block_size);
    ext2_read_block(fs, sb_blk, buf);

    memcpy(buf + offset_in_blk, (uint8_t *)&fs->sb, sizeof(ext2_super_block));

    int r = ext2_write_block(fs, sb_blk, (uint16_t *)buf);
    kfree(buf);
    return r;
}

int ext2_mount(void *fs, partition_t *part)
{
    if (!fs || !part)
        return -EINVAL;

    uint8_t sec[1024] __aligned(2);

    if (read_partition(part, 2, sec) != 0)
    {
        pr_err("Failed to read the superblock!\n");
        return -EIO;
    }

    const ext2_super_block *sb = (const ext2_super_block *)sec;

    if (sb->signature != EXT2_SIG)
        return -EINVSIG;

    ext2_t *ext2_fs = (ext2_t *)fs;

    ext2_fs->block_size = 1024u << sb->log_block_size;
    ext2_fs->group_count = (sb->blocks_count + sb->blocks_per_group - 1) / sb->blocks_per_group;
    ext2_fs->inode_size = (sb->rev_level == 0) ? 128 : sb->s_inode_size;
    ext2_fs->part = *part;
    ext2_fs->sb = *sb;

    if (ext2_fs->group_count > EXT2_MAX_GROUPS)
    {
        pr_err("ext2: too many block groups (%i)\n", ext2_fs->group_count);
        return -EBADFS;
    }

    uint32_t start_block = ext2_fs->sb.first_data_block + 1;
    uint32_t table_bytes = ext2_fs->group_count * sizeof(ext2_group_desc);
    uint32_t table_blocks = (table_bytes + ext2_fs->block_size - 1) / ext2_fs->block_size;

    ext2_fs->bgd = kmalloc(table_blocks * ext2_fs->block_size + 64);
    if (!ext2_fs->bgd)
        return -ENOMEM;
    memset(ext2_fs->bgd, 0xAA, table_blocks * ext2_fs->block_size);

    for (uint32_t i = 0; i < table_blocks; i++)
    {
        if (ext2_read_block(fs, start_block + i, (uint8_t *)ext2_fs->bgd + i * ext2_fs->block_size) != 0)
        {
            kfree(ext2_fs->bgd);
            return -EIO;
        }
    }

    // Pre read the root inode
    ext2_iget(ext2_fs, EXT2_ROOT_INO, &(ext2_fs->root_inode));

    // Increasing the mount_time, write_time and mount_count each time this function
    // is called causes objects to be actually different in the ext2 test, for that
    // reason we disable this behaviour when the tests are enabled so they can pass.
#if !QUER_QTEST
    ext2_fs->sb.mount_time = unix_time_now();
    ext2_fs->sb.write_time = unix_time_now();
    ext2_fs->sb.mount_count += 1;

    ext2_write_super_block(ext2_fs);
#endif

    return 0;
}