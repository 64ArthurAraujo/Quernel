#pragma once
#include <drivers/ata.h>
#include <quernel/dev.h> // for fs_t

struct super_operations_t {
    int (*mount)(void *fs, partition_t *part);
};

int mount(void *fs, partition_t *part, fs_t fs_type);