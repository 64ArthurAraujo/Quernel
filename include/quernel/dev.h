#pragma once
#include <drivers/ata.h>
#include <fs/fat12.h>
#include <fs/ext.h>
#include <fs/hfs.h>
#include <stddef.h>

/* The maximum supported number of partitions of a disk */
#define DEV_MAXVOLUMES 8

typedef enum
{
    FAT12_T,
    HFSP_T,
    EXT2_T,
} fs_t;

typedef struct
{
    void *fs;        /* The pointer to this partition's filesystem */
    fs_t fs_type;    /* The type filesystem type of the fs field */
    int mount_order; /* The order that this partition was mounted (incremental 1..2..3..) */
} dev_volume_t;

/**
 * The root device of quernel
 */
typedef struct
{
    ata_drive_t drive;
    dev_volume_t volumes[DEV_MAXVOLUMES];
    int n_mounted_volumes; /* The total number of mounted partitions within this drive */
} root_dev;

/**
 * fs_name():
 * 
 * Returns the pretty name of the filesystem.
 */
static inline const char* fs_name(fs_t fs) {
    switch (fs) {
        case FAT12_T: return "fat12";
        case HFSP_T:  return "hfs+";
        case EXT2_T:  return "ext2";
        default:      return "";
    }
}

/**
 * fs_name():
 * 
 * Returns the sizeof the specified filesystem.
 */
static inline const size_t fs_size(fs_t fs)
{
    if (fs == EXT2_T)
        return sizeof(ext2_t);
    if (fs == FAT12_T)
        return sizeof(hfsplus_t);
    if (fs == HFSP_T)
        return sizeof(hfsplus_t);
}

#define vol(n) (n > 0 ? n-1 : 0) /* "Translate" a volume number to an array position */