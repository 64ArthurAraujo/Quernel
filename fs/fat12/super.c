#include <quernel/printk.h>
#include <drivers/ata.h>
#include <string.h>

#include "fat.h"

/**
 * Performs checks and returns 1 if valid, 0 on error.
 */
int is_bootsect_valid(const struct fat12_bpb *b_sec)
{
    if (b_sec->bytes_per_sector != 512)
    {
        pr_err("Invalid size of bytes per sector, not 512!\n");
        return 0;
    }

    if (b_sec->sectors_per_cluster == 0 || (b_sec->sectors_per_cluster & (b_sec->sectors_per_cluster - 1)))
    {
        pr_err("Invalid number of sectors per cluster!\n");
        return 0;
    }

    return 1;
}

/**
 * Attempts to mount a fat12 file system from the partition
 * and returns the following status codes:
 * `-1` read error, `-2` no boot signature, `-3` bad or unsupported BPB, `-4` FAT too large for the buffer, `-5` not FAT12.
 */
int fat12_mount(void *fs, partition_t *part)
{
    uint8_t sec[512] __aligned(2);

    if (read_partition(part, 0, sec) != 0)
    {
        pr_err("Failed to read partition!\n");
        return -1;
    }

    if (sec[510] != 0x55 || sec[511] != 0xAA)
        return -2;

    const struct fat12_bpb *b = (const struct fat12_bpb *)sec;

    if (is_bootsect_valid(b) == 0)
    {
        pr_err("Failed to validate the boot sector!\n");
        return -3;
    }

    fat12_t *fat12_fs = (fat12_t *)fs;  

    uint32_t total = b->total_sectors_16 ? b->total_sectors_16 : b->total_sectors_32;

    fat12_fs->part = part;
    fat12_fs->sectors_per_cluster = b->sectors_per_cluster;
    fat12_fs->fat_start = b->reserved_sectors;
    fat12_fs->root_start = fat12_fs->fat_start + b->num_fats * b->sectors_per_fat;
    fat12_fs->root_sectors = (b->root_entry_count * 32 + 511) / 512;
    fat12_fs->data_start = fat12_fs->root_start + fat12_fs->root_sectors;

    if (total <= fat12_fs->data_start)
    {
        pr_err("Total of sectors is less or equal to the data_start!\n");
        return -3;
    }

    fat12_fs->cluster_count = (total - fat12_fs->data_start) / fat12_fs->sectors_per_cluster;

    if (fat12_fs->cluster_count >= 4085)
    {
        pr_err("Cluster count exceeds 4085, this partition is likely not a FAT12 partition!\n");
        return -5;
    }

    for (uint32_t i = 0; i < b->sectors_per_fat; i++)
    {
        // Load the data into fat12_fs->fat
        if (read_partition(part, fat12_fs->fat_start + i, fat12_fs->fat + i * 512) != 0)
        {
            pr_err("Failed to read filesys data!\n");
            return -1;
        }
    }

    return 0;
}