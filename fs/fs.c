#include <quernel/printk.h>
#include <quernel/dev.h>
#include <fs/ext.h>
#include <fs/fat12.h>
#include <fs/hfs.h>

#include "fs.h"

int mount(void *fs, partition_t *part, fs_t fs_type)
{
    int r = -EINVAL;
    switch (fs_type)
    {
    case EXT2_T:
        return ext2_mount(fs, part);
    case FAT12_T:
        return fat12_mount(fs, part);
    case HFSP_T:
        return hfsplus_mount(fs, part);
    default:
        pr_err("mount: Invalid filesystem type specified (%i)\n", fs_type);
    }
    return r;
}