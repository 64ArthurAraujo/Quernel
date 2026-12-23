#include <quernel/printk.h>
#include <quernel/dev.h>
#include <fs/ext.h>
#include <fs/fat12.h>
#include <fs/hfs.h>

#include "fs.h"

/**
 * mount():
 * 
 * Attempts to mount the filesystem of the specified partition and
 * writes which filesystem was mounted into the success_fs pointer.
 * Returns -1 if failed
 */
int mount(void *fs, partition_t *part, fs_t *success_fs)
{
    int r = -1;

    if ((r = ext2_mount(fs, part)) == 0)
    {
        *success_fs = EXT2_T;
        return r;
    }
    if ((r = fat12_mount(fs, part)) == 0)
    {
        *success_fs = FAT12_T;
        return r;
    }
    if ((r = hfsplus_mount(fs, part)) == 0)
    {
        *success_fs = HFSP_T;
        return r;
    }

    return r;
}