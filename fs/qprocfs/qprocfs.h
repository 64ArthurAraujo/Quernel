#pragma once
#include <stdint.h>

#define QPROCFS_BLOCK_SIZE 1024
#define QPROCFS_TOTAL_BLOCKS 35
#define QPROCFS_FSSIZE (QPROCFS_BLOCK_SIZE * QPROCFS_TOTAL_BLOCKS)
#define QPROCFS_SECTION_SIZE 10
#define QPROCFS_VERSION 1
#define QPROCFS_SIGNATURE 0x64AA
#define QPROCFS_ROOT_INO 1
#define QPROCFS_DATA_ENTRY_MAXSIZE 16


#define per_blk(s) (QPROCFS_BLOCK_SIZE / sizeof(s))         /* How many structs can we fit inside a block */
#define section_after(sec) (sec + QPROCFS_SECTION_SIZE + 1) /* Calculates the index of the next section */

typedef struct
{
    uint32_t n_free_inodes;           /* Amount of free inodes (depend on how many inodes we can fit in a block multiplied by the section size)  */
    uint32_t n_free_dir_entries;      /* Amount of free dir entries (depend on how many dirs we can fit in a block multiplied by the section size) */
    uint32_t n_free_data_entries;     /* Amount of free data entries (depend on how many entries we can fit in a block multiplied by the section size) */
    int signature;                    /* The signature of qprocfs */
    uint8_t version;                  /* The version of the filesystem */
    uint8_t inodes_block_start;       /* The block where the inodes section start */
    uint8_t dir_entries_block_start;  /* The block where the dir entries section start */
    uint8_t data_entries_block_start; /* The block where the data entries section start */
    uint32_t mount_time;              /* The time when the filesystem was mounted (in unix timestamp) */
    uint32_t write_time;              /* The time when the filesystem was last written to (in unix timestamp) */
    uint32_t root_ino;                /* The number of the root folder's inode */
} qprocfs_super_block;

typedef struct
{
    uint32_t ino;    /* The number of this inode */
    uint32_t mode;   /* The access mode of the inode */
    uint32_t c_time; /* Creation time (in unix timestamp) */
    uint32_t m_time; /* Modification time (in unix timestamp) */
    uint32_t a_time; /* Access time (in unix timestamp) */
    uint32_t d_time; /* Deletion time (in unix timestamp) */

    qprocfs_super_block *sb; /* A pointer to the superblock. This is more of an easy of life but if we ever have qprocfs write to the disk itself this should be removed before writing to the disk */
} qprocfs_inode;

typedef struct
{
    uint32_t inode_ino; /* The inode that this dir is associated with */
    uint16_t rec_len;   /* The size of the dir entry */
    uint8_t file_type;  /* The type of this entry */
    char name[];        /* The name of this entry */
} qprocfs_dir_entry;

typedef struct
{
    uint32_t inode_ino;                        /* The inode that this data associated with */
    uint16_t data[QPROCFS_DATA_ENTRY_MAXSIZE]; /* The data itself */
} qprocfs_data_entry;

int mount_qprocfs(uint8_t *out_buf);