#include <quernel/printk.h>
#include <quernel/dev.h>
#include <fs/ext.h>
#include <fs/fat12.h>
#include <fs/hfs.h>

#include "fs.h"

static struct super_operations_t ext2_superops = {
    .mount = ext2_mount,
};
static struct super_operations_t fat12_superops = {
    .mount = fat12_mount,
};
static struct super_operations_t hfsp_superops = {
    .mount = hfsplus_mount,
};

int mount(void *fs, partition_t *part, fs_t fs_type)
{
    struct super_operations_t superops = {};

    switch (fs_type)
    {
    case EXT2_T: superops = ext2_superops; break;
    case FAT12_T: superops = fat12_superops; break;
    case HFSP_T: superops = hfsp_superops; break;
    default:
        pr_err("mount: Invalid filesystem type specified (%i)\n", fs_type);
        return -EINVAL;
    }

    return superops.mount(fs, part);
}